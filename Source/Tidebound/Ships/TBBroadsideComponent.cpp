#include "Ships/TBBroadsideComponent.h"
#include "Ships/TBShip.h"
#include "Ships/TBShipData.h"
#include "Ships/TBShipMovementComponent.h"
#include "Weapons/TBCannonball.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "Tidebound.h"

namespace
{
	TAutoConsoleVariable<int32> CVarShowGuns(
		TEXT("tb.ShowGuns"),
		0,
		TEXT("1 = draw each gun port's barrel direction (with elevation) on every ship."),
		ECVF_Cheat);
}

UTBBroadsideComponent::UTBBroadsideComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics; // guns and arc use this frame's hull pose
	SetIsReplicatedByDefault(true);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	ArcMarkerMesh = SphereMesh.Object;
	ArcMarkerMaterial = ShapeMaterial.Object;
}

void UTBBroadsideComponent::BeginPlay()
{
	Super::BeginPlay();

	CollectGunPorts();
	ElevationDeg = InitialElevation;
	if (const UTBShipData* Data = GetShipData())
	{
		ElevationDeg = FMath::Clamp(ElevationDeg, Data->MinElevation, Data->MaxElevation);
		if (GunPorts.Num() != Data->GunsPerSide)
		{
			UE_LOG(LogTidebound, Warning, TEXT("%s %s: %d gun ports found, ship data says GunsPerSide = %d."),
				*GetNameSafe(GetOwner()), *GetName(), GunPorts.Num(), Data->GunsPerSide);
		}
	}
}

void UTBBroadsideComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ArcMarkers)
	{
		ArcMarkers->DestroyComponent();
		ArcMarkers = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void UTBBroadsideComponent::CollectGunPorts()
{
	GunPorts.Reset();
	for (USceneComponent* Child : GetAttachChildren())
	{
		if (Child)
		{
			GunPorts.Add(Child);
		}
	}
	// Bow to stern, so staggered fire (T12) ripples down the side.
	GunPorts.Sort([](const USceneComponent& A, const USceneComponent& B)
	{
		return A.GetRelativeLocation().X > B.GetRelativeLocation().X;
	});
	GunPortRefs.Reset();
	GunPortRefs.Append(GunPorts);
}

const UTBShipData* UTBBroadsideComponent::GetShipData() const
{
	const ATBShip* Ship = Cast<ATBShip>(GetOwner());
	return Ship ? Ship->GetShipData() : nullptr;
}

bool UTBBroadsideComponent::HasBroadsideAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

bool UTBBroadsideComponent::CanSetElevation() const
{
	const APawn* Ship = Cast<APawn>(GetOwner());
	return HasBroadsideAuthority() || (Ship && Ship->IsLocallyControlled());
}

void UTBBroadsideComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UTBBroadsideComponent, ElevationDeg, COND_SkipOwner);
	DOREPLIFETIME(UTBBroadsideComponent, VolleyCount);
	DOREPLIFETIME(UTBBroadsideComponent, bLoaded);
}

void UTBBroadsideComponent::SetElevation(float NewElevationDeg)
{
	if (!CanSetElevation())
	{
		return;
	}
	const UTBShipData* Data = GetShipData();
	ElevationDeg = Data ? FMath::Clamp(NewElevationDeg, Data->MinElevation, Data->MaxElevation) : NewElevationDeg;
}

void UTBBroadsideComponent::AdjustElevation(float DeltaDeg)
{
	SetElevation(ElevationDeg + DeltaDeg);
}

USceneComponent* UTBBroadsideComponent::GetMiddleGunPort() const
{
	return GunPorts.Num() > 0 ? GunPorts[GunPorts.Num() / 2] : nullptr;
}

FVector UTBBroadsideComponent::GetGunDirection(const USceneComponent* GunPort) const
{
	if (!GunPort)
	{
		return FVector::ZeroVector;
	}
	// Raise the barrel about the port's own right axis; the port's world rotation already carries the ship's roll.
	const FQuat Barrel = GunPort->GetComponentQuat() * FRotator(ElevationDeg, 0.f, 0.f).Quaternion();
	return Barrel.GetForwardVector();
}

float UTBBroadsideComponent::GetReloadFraction() const
{
	if (IsLoaded())
	{
		return 1.f;
	}
	if (IsFiring())
	{
		return 0.f;
	}
	const UTBShipData* Data = GetShipData();
	return Data && Data->ReloadTime > 0.f ? FMath::Clamp(1.f - ReloadRemaining / Data->ReloadTime, 0.f, 1.f) : 1.f;
}

FVector UTBBroadsideComponent::GetLaunchVelocity(const FVector& BarrelDirection) const
{
	const UTBShipData* Data = GetShipData();
	const AActor* Owner = GetOwner();
	const float MuzzleSpeedCm = Data ? Data->MuzzleSpeed * 100.f : 0.f; // m/s -> cm/s
	return BarrelDirection * MuzzleSpeedCm + (Owner ? Owner->GetVelocity() : FVector::ZeroVector);
}

FVector UTBBroadsideComponent::GetMuzzleLocation(const USceneComponent* GunPort, const FVector& BarrelDirection) const
{
	const UTBShipData* Data = GetShipData();
	return GunPort->GetComponentLocation() + BarrelDirection * (Data ? Data->MuzzleOffset : 0.f);
}

bool UTBBroadsideComponent::Fire()
{
	if (!HasBroadsideAuthority() || !IsLoaded() || GunPorts.Num() == 0 || !GetShipData())
	{
		return false;
	}
	++VolleyCount;
	StartVolley();
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate(); // the volley shows on clients as soon as possible
	}
	return true;
}

void UTBBroadsideComponent::StartVolley()
{
	bLoaded = false;
	NextGunIndex = 0;
	StaggerTimer = 0.f;
	OnSideFired.Broadcast(this);
	UpdateVolley(0.f); // first gun this frame
}

void UTBBroadsideComponent::OnRep_VolleyCount()
{
	// A client's copy of a volley: muzzle effects and the reload timer, no shots. Not for the state a joining client receives.
	if (HasBegunPlay() && !HasBroadsideAuthority() && GunPorts.Num() > 0 && GetShipData())
	{
		StartVolley();
	}
}

void UTBBroadsideComponent::OnRep_Loaded()
{
	// The server's reload is the truth: a client still counting down snaps to loaded.
	if (bLoaded && !HasBroadsideAuthority())
	{
		const bool bWasReloading = NextGunIndex != INDEX_NONE || ReloadRemaining > 0.f;
		NextGunIndex = INDEX_NONE;
		ReloadRemaining = 0.f;
		if (bWasReloading && HasBegunPlay())
		{
			OnSideReloaded.Broadcast(this);
		}
	}
}

void UTBBroadsideComponent::UpdateVolley(float DeltaTime)
{
	const UTBShipData* Data = GetShipData();
	if (!Data)
	{
		return;
	}

	if (IsFiring())
	{
		StaggerTimer -= DeltaTime;
		while (StaggerTimer <= 0.f && IsFiring())
		{
			FireGun(GunPorts[NextGunIndex]);
			StaggerTimer += Data->FireStagger;
			if (++NextGunIndex >= GunPorts.Num())
			{
				NextGunIndex = INDEX_NONE;
				ReloadRemaining = Data->ReloadTime; // reload starts after the last gun
			}
		}
	}
	else if (!bLoaded)
	{
		ReloadRemaining -= DeltaTime;
		if (ReloadRemaining <= 0.f)
		{
			ReloadRemaining = 0.f;
			bLoaded = true;
			OnSideReloaded.Broadcast(this);
		}
	}
}

void UTBBroadsideComponent::FireGun(USceneComponent* GunPort)
{
	const UTBShipData* Data = GetShipData();
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!GunPort || !Data || !Owner || !World)
	{
		return;
	}

	const FVector Barrel = FMath::VRandCone(GetGunDirection(GunPort), FMath::DegreesToRadians(Data->SpreadDeg));
	const FVector LaunchVelocity = GetLaunchVelocity(Barrel);
	const FTransform SpawnTransform(Barrel.Rotation(), GetMuzzleLocation(GunPort, Barrel));

	if (Data->CannonballClass && HasBroadsideAuthority()) // clients only show the muzzle; the server's shot replicates
	{
		if (ATBCannonball* Ball = World->SpawnActorDeferred<ATBCannonball>(Data->CannonballClass, SpawnTransform, Owner, Cast<APawn>(Owner),
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			Ball->InitShot(LaunchVelocity, Data->CannonDamage, Owner);
			Ball->FinishSpawning(SpawnTransform);
		}
	}
	OnGunFired.Broadcast(this, GunPort, LaunchVelocity);
}

bool UTBBroadsideComponent::PredictArc(TArray<FVector>& OutPoints, FVector& OutLanding) const
{
	OutPoints.Reset();
	const USceneComponent* Port = GetMiddleGunPort();
	const ATBShip* Ship = Cast<ATBShip>(GetOwner());
	if (!Port || !Ship || !GetShipData())
	{
		return false;
	}

	const FVector Barrel = GetGunDirection(Port);
	const UTBShipData* Data = GetShipData();
	const ATBCannonball* Ball = Data->CannonballClass ? Data->CannonballClass->GetDefaultObject<ATBCannonball>() : nullptr;
	FPredictProjectilePathParams Params(Ball ? Ball->GetCollisionRadius() : 0.f, GetMuzzleLocation(Port, Barrel), GetLaunchVelocity(Barrel), ArcMaxFlightTime);
	Params.bTraceWithCollision = true;
	Params.bTraceWithChannel = false;
	Params.ObjectTypes = { UEngineTypes::ConvertToObjectType(ECC_WorldStatic), UEngineTypes::ConvertToObjectType(ECC_Pawn) };
	Params.ActorsToIgnore.Add(const_cast<ATBShip*>(Ship));
	Params.SimFrequency = ArcPointsPerSecond;

	FPredictProjectilePathResult Result;
	UGameplayStatics::PredictProjectilePath(this, Params, Result);

	// Cut the path where it dips below the waves (the sea itself is not a collision surface here).
	const UTBShipMovementComponent* Movement = Ship->GetShipMovement();
	for (int32 i = 0; i < Result.PathData.Num(); ++i)
	{
		const FVector Point = Result.PathData[i].Location;
		const float SeaZ = Movement ? Movement->GetWaterHeightAt(Point) : 0.f;
		if (i > 0 && Point.Z <= SeaZ)
		{
			const FVector Prev = OutPoints.Last();
			const float PrevSea = Movement ? Movement->GetWaterHeightAt(Prev) : 0.f;
			const float Above = Prev.Z - PrevSea;
			const float Below = SeaZ - Point.Z;
			OutLanding = FMath::Lerp(Prev, Point, Above + Below > 0.f ? Above / (Above + Below) : 1.f);
			OutPoints.Add(OutLanding);
			return true;
		}
		OutPoints.Add(Point);
	}
	OutLanding = Result.HitResult.bBlockingHit ? Result.HitResult.ImpactPoint : (OutPoints.Num() > 0 ? OutPoints.Last() : Port->GetComponentLocation());
	return true;
}

bool UTBBroadsideComponent::ShouldShowArc() const
{
	const ATBShip* Ship = Cast<ATBShip>(GetOwner());
	return Ship && Ship->IsLocallyControlled() && Ship->IsAiming() && Ship->GetAimSide() == Side && ArcMarkerMesh;
}

void UTBBroadsideComponent::UpdateArcPreview()
{
	TArray<FVector> Points;
	FVector Landing;
	if (!PredictArc(Points, Landing))
	{
		HideArcPreview();
		return;
	}

	if (!ArcMarkers)
	{
		ArcMarkers = NewObject<UInstancedStaticMeshComponent>(GetOwner(), TEXT("ArcMarkers"), RF_Transient);
		ArcMarkers->SetStaticMesh(ArcMarkerMesh);
		ArcMarkers->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ArcMarkers->SetCastShadow(false);
		ArcMarkers->SetCanEverAffectNavigation(false);
		if (ArcMarkerMaterial)
		{
			ArcMaterial = UMaterialInstanceDynamic::Create(ArcMarkerMaterial, this);
			ArcMarkers->SetMaterial(0, ArcMaterial);
		}
		ArcMarkers->RegisterComponent();
		ArcMarkers->SetWorldTransform(FTransform::Identity); // instances are placed in world space
		bArcShowingLoaded = !IsLoaded(); // force the first colour update
	}

	const bool bLoadedNow = IsLoaded();
	if (ArcMaterial && bLoadedNow != bArcShowingLoaded)
	{
		ArcMaterial->SetVectorParameterValue(ArcColorParameter, bLoadedNow ? ArcLoadedColor : ArcReloadingColor);
		bArcShowingLoaded = bLoadedNow;
	}

	const FVector Origin = Points.Num() > 0 ? Points[0] : Landing;
	const auto SizeAt = [this, &Origin](const FVector& Point, float BaseScale)
	{
		return BaseScale * FMath::Max(1.f, FVector::Dist(Point, Origin) / ArcMarkerGrowthDistance);
	};
	TArray<FTransform> Markers;
	Markers.Reserve(Points.Num() + 1);
	for (int32 i = 0; i + 1 < Points.Num(); ++i) // the last point is the landing
	{
		if (FVector::DistSquared(Points[i], Origin) >= FMath::Square(ArcMinMarkerDistance))
		{
			Markers.Emplace(FQuat::Identity, Points[i], FVector(SizeAt(Points[i], ArcMarkerScale)));
		}
	}
	const float LandingSize = SizeAt(Landing, ArcLandingMarkerScale);
	Markers.Emplace(FQuat::Identity, Landing, FVector(LandingSize)); // half-sunk ball: reads from the low aim camera, unlike a flat disc

	ArcMarkers->ClearInstances();
	ArcMarkers->AddInstances(Markers, /*bShouldReturnIndices*/ false, /*bWorldSpace*/ true, /*bUpdateNavigation*/ false);
	ArcMarkers->SetVisibility(true);
}

void UTBBroadsideComponent::HideArcPreview()
{
	if (ArcMarkers && ArcMarkers->IsVisible())
	{
		ArcMarkers->ClearInstances();
		ArcMarkers->SetVisibility(false);
	}
}

void UTBBroadsideComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	UpdateVolley(DeltaTime); // clients too: their copy of the volley and the reload

	if (ShouldShowArc())
	{
		UpdateArcPreview();
	}
	else
	{
		HideArcPreview();
	}

#if ENABLE_DRAW_DEBUG
	if (CVarShowGuns.GetValueOnGameThread() != 0)
	{
		const FColor Color = Side == ETBBroadsideSide::Port ? FColor::Red : FColor::Green; // port red, starboard green
		for (const USceneComponent* Port : GunPorts)
		{
			const FVector Start = Port->GetComponentLocation();
			DrawDebugLine(GetWorld(), Start, Start + GetGunDirection(Port) * 1500.f, Color, false, -1.f, 0, 3.f);
			DrawDebugSphere(GetWorld(), Start, 15.f, 8, Color, false, -1.f, 0, 1.f);
		}
	}
#endif
}
