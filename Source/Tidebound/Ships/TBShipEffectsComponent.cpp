#include "Ships/TBShipEffectsComponent.h"
#include "Ships/TBShip.h"
#include "Ships/TBShipData.h"
#include "Ships/TBSailComponent.h"
#include "Ships/TBShipMovementComponent.h"
#include "Ships/TBBroadsideComponent.h"
#include "Ships/TBHullComponent.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
// UE 5.8's own Niagara/particle headers trip C4996 (GetAssetRegistryTags overrides); not our code.
PRAGMA_DISABLE_DEPRECATION_WARNINGS
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
PRAGMA_ENABLE_DEPRECATION_WARNINGS
#include "Tidebound.h"

UTBShipEffectsComponent::UTBShipEffectsComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics; // after the ship has moved this frame
}

ATBShip* UTBShipEffectsComponent::GetShip() const
{
	return Cast<ATBShip>(GetOwner());
}

void UTBShipEffectsComponent::BeginPlay()
{
	Super::BeginPlay();

	ATBShip* Ship = GetShip();
	USceneComponent* Hull = Ship ? Ship->GetRootComponent() : nullptr;
	if (!Hull)
	{
		return;
	}

	if (BowWaveSystem)
	{
		BowWaveComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(BowWaveSystem, Hull, NAME_None, BowOffset, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, /*bAutoDestroy*/ false, /*bAutoActivate*/ false);
	}
	if (WakeSystem)
	{
		WakeComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(WakeSystem, Hull, NAME_None, SternOffset, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, false, false);
	}
	if (WindLoopSound)
	{
		WindComponent = UGameplayStatics::SpawnSoundAttached(WindLoopSound, Hull, NAME_None, FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset,
			/*bStopWhenAttachedToDestroyed*/ true, WindMinVolume, WindMinPitch, 0.f, nullptr, nullptr, /*bAutoDestroy*/ false);
	}
	if (SailFlapSound)
	{
		FlapComponent = UGameplayStatics::SpawnSoundAttached(SailFlapSound, Hull, NAME_None, SailFlapOffset, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset,
			true, 1.f, 1.f, 0.f, nullptr, nullptr, false);
		if (FlapComponent)
		{
			FlapComponent->Stop();
		}
	}

	// Find the sails added in the Blueprint and remember their rest shapes.
	auto AddSail = [this, Ship](FName Name, bool bUniformFurl)
	{
		TArray<USceneComponent*> Components;
		Ship->GetComponents(Components);
		USceneComponent* const* Found = Components.FindByPredicate([Name](const USceneComponent* C) { return C && C->GetFName() == Name; });
		if (!Found)
		{
			UE_LOG(LogTidebound, Warning, TEXT("%s: no component named '%s' for the sail visual."), *GetNameSafe(Ship), *Name.ToString());
			return;
		}
		FSailVisual& Sail = SailVisuals.AddDefaulted_GetRef();
		Sail.Component = *Found;
		Sail.BaseLocation = (*Found)->GetRelativeLocation();
		Sail.BaseRotation = (*Found)->GetRelativeRotation();
		Sail.BaseScale = (*Found)->GetRelativeScale3D();
		Sail.bUniformFurl = bUniformFurl;
		if (const UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(*Found); Mesh && Mesh->GetStaticMesh())
		{
			const FBoxSphereBounds Bounds = Mesh->GetStaticMesh()->GetBounds();
			Sail.FootZ = Bounds.Origin.Z - Bounds.BoxExtent.Z;
		}
	};
	if (!SailComponentName.IsNone())
	{
		AddSail(SailComponentName, false);
	}
	for (const FName Name : ExtraSailComponentNames)
	{
		AddSail(Name, true);
	}

	CreakTimer = FMath::FRandRange(CreakIntervalMin, CreakIntervalMax);

	for (const ETBBroadsideSide BroadsideSide : { ETBBroadsideSide::Port, ETBBroadsideSide::Starboard })
	{
		if (UTBBroadsideComponent* Broadside = Ship->GetBroadside(BroadsideSide))
		{
			Broadside->OnGunFired.AddDynamic(this, &UTBShipEffectsComponent::HandleGunFired);
		}
	}
	if (UTBHullComponent* ShipHull = Ship->GetHull())
	{
		ShipHull->OnHullHit.AddDynamic(this, &UTBShipEffectsComponent::HandleHullHit);
	}
}

void UTBShipEffectsComponent::HandleGunFired(UTBBroadsideComponent* Broadside, USceneComponent* GunPort, FVector LaunchVelocity)
{
	if (!Broadside || !GunPort)
	{
		return;
	}
	const FVector Barrel = Broadside->GetGunDirection(GunPort);
	const FVector Muzzle = GunPort->GetComponentLocation();
	if (MuzzleSystem)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, MuzzleSystem, Muzzle, Barrel.Rotation(), FVector::OneVector, /*bAutoDestroy*/ true);
	}
	if (CannonFireSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, CannonFireSound, Muzzle, FRotator::ZeroRotator, CannonVolume,
			FMath::FRandRange(CannonPitchRange.X, CannonPitchRange.Y), 0.f, nullptr, nullptr, GetOwner());
	}
	ShakeLocalCamera(FireShakePerGun);
}

void UTBShipEffectsComponent::HandleHullHit(UTBHullComponent* Hull, FVector WorldLocation, float Damage, bool bOpenedLeak)
{
	const ATBShip* Ship = GetShip();
	if (!Ship)
	{
		return;
	}
	if (SplinterSystem)
	{
		// The hit event carries no normal: point the splinters straight out from the keel line, a little upward.
		FVector Out = WorldLocation - Ship->GetActorLocation();
		Out -= FVector::DotProduct(Out, Ship->GetActorForwardVector()) * Ship->GetActorForwardVector();
		Out.Z = 0.f;
		const FVector Dir = Out.IsNearlyZero() ? Ship->GetActorRightVector() : Out.GetSafeNormal();
		FRotator Rotation = Dir.Rotation();
		Rotation.Pitch = SplinterUpAngle;
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, SplinterSystem, WorldLocation, Rotation, FVector::OneVector, /*bAutoDestroy*/ true);
	}
	if (HitCrunchSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, HitCrunchSound, WorldLocation, FRotator::ZeroRotator, HitCrunchVolume,
			FMath::FRandRange(HitCrunchPitchRange.X, HitCrunchPitchRange.Y), 0.f, nullptr, nullptr, GetOwner());
	}
	ShakeLocalCamera(HitShake);
}

void UTBShipEffectsComponent::ShakeLocalCamera(float Strength) const
{
	if (ATBShip* Ship = GetShip(); Ship && Ship->IsLocallyControlled() && Strength > 0.f)
	{
		Ship->AddCameraShake(Strength);
	}
}

void UTBShipEffectsComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (UNiagaraComponent* Fx : { BowWaveComponent.Get(), WakeComponent.Get() })
	{
		if (Fx) { Fx->DestroyComponent(); }
	}
	for (UAudioComponent* Audio : { WindComponent.Get(), FlapComponent.Get() })
	{
		if (Audio) { Audio->DestroyComponent(); }
	}
	Super::EndPlay(EndPlayReason);
}

void UTBShipEffectsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const ATBShip* Ship = GetShip();
	const UTBShipData* Data = Ship ? Ship->GetShipData() : nullptr;
	if (!Ship || !Data || DeltaTime <= 0.f)
	{
		return;
	}

	const float Speed = Ship->GetShipMovement() ? Ship->GetShipMovement()->GetForwardSpeed() : 0.f;
	const float SpeedFraction = Data->MaxSpeed > 0.f ? FMath::Clamp(Speed / Data->MaxSpeed, 0.f, 1.f) : 0.f;

	// Attitude rates (deg/s) from the hull's actual motion.
	const FRotator Attitude = Ship->GetActorRotation();
	float PitchRate = 0.f;
	float RollRate = 0.f;
	if (bHasLastAttitude)
	{
		PitchRate = FMath::FindDeltaAngleDegrees(LastPitch, Attitude.Pitch) / DeltaTime;
		RollRate = FMath::FindDeltaAngleDegrees(LastRoll, Attitude.Roll) / DeltaTime;
	}
	LastPitch = Attitude.Pitch;
	LastRoll = Attitude.Roll;
	bHasLastAttitude = true;

	const UTBSailComponent* Sails = Ship->GetSails();
	const bool bLuffingNow = Sails && Sails->GetSailLevel() > LuffMinSailLevel && Sails->GetEfficiency() < LuffEfficiency;

	UpdateWater(*Ship, SpeedFraction, PitchRate, DeltaTime);
	UpdateSail(*Ship, DeltaTime);
	UpdateSound(SpeedFraction, FMath::Abs(PitchRate) + FMath::Abs(RollRate), bLuffingNow, DeltaTime);
}

void UTBShipEffectsComponent::UpdateWater(const ATBShip& Ship, float SpeedFraction, float PitchRate, float DeltaTime)
{
	const float Speed = Ship.GetShipMovement() ? Ship.GetShipMovement()->GetForwardSpeed() : 0.f;
	const bool bMoving = Speed >= MinEffectSpeed;

	for (UNiagaraComponent* Fx : { BowWaveComponent.Get(), WakeComponent.Get() })
	{
		if (!Fx)
		{
			continue;
		}
		Fx->SetVariableFloat(IntensityParameter, SpeedFraction);
		if (bMoving && !Fx->IsActive())
		{
			Fx->Activate();
		}
		else if (!bMoving && Fx->IsActive())
		{
			Fx->Deactivate(); // lets live particles finish
		}
	}

	SprayTimer = FMath::Max(0.f, SprayTimer - DeltaTime);
	if (SpraySystem && SprayTimer <= 0.f && SpeedFraction >= SprayMinSpeedFraction && PitchRate <= -SprayPitchRate)
	{
		const float Intensity = FMath::Clamp(0.5f * SpeedFraction + 0.5f * (-PitchRate / (2.f * SprayPitchRate)), 0.f, 1.f);
		if (UNiagaraComponent* Spray = UNiagaraFunctionLibrary::SpawnSystemAttached(SpraySystem, Ship.GetRootComponent(), NAME_None, BowOffset, FRotator::ZeroRotator,
			EAttachLocation::KeepRelativeOffset, /*bAutoDestroy*/ true, /*bAutoActivate*/ false))
		{
			Spray->SetVariableFloat(IntensityParameter, Intensity);
			Spray->Activate();
		}
		SprayTimer = SprayCooldown;
	}
}

void UTBShipEffectsComponent::UpdateSail(const ATBShip& Ship, float DeltaTime)
{
	const UTBSailComponent* Sails = Ship.GetSails();
	if (SailVisuals.IsEmpty() || !Sails)
	{
		return;
	}

	const float Level = FMath::Clamp(Sails->GetSailLevel(), 0.f, 1.f);
	const bool bLuffingNow = Level > LuffMinSailLevel && Sails->GetEfficiency() < LuffEfficiency;

	const float TargetHeight = FMath::Lerp(FurledHeightScale, 1.f, Level);
	const float TargetBelly = bLuffingNow ? 0.f : FMath::Clamp(Sails->GetEfficiency(), 0.f, 1.f) * Level;
	SailHeightScale = FMath::FInterpTo(SailHeightScale, TargetHeight, DeltaTime, SailShapeInterpSpeed);
	SailBelly = FMath::FInterpTo(SailBelly, TargetBelly, DeltaTime, SailShapeInterpSpeed);
	LuffAlpha = FMath::FInterpTo(LuffAlpha, bLuffingNow ? 1.f : 0.f, DeltaTime, SailShapeInterpSpeed);
	LuffPhase = FMath::Fmod(LuffPhase + DeltaTime * LuffFlutterHz * UE_TWO_PI, UE_TWO_PI);
	const float BellyScale = FMath::Lerp(1.f, FullBellyScale, SailBelly);
	const float FlutterYaw = FMath::Sin(LuffPhase) * LuffFlutterDeg * LuffAlpha;

	for (const FSailVisual& Sail : SailVisuals)
	{
		USceneComponent* Component = Sail.Component.Get();
		if (!Component)
		{
			continue;
		}
		FVector Scale = Sail.BaseScale;
		FVector Location = Sail.BaseLocation;
		if (Sail.bUniformFurl)
		{
			Scale *= SailHeightScale; // shrinks toward its origin, the tack
		}
		else
		{
			// Shorten the sail but keep its foot on the boom.
			Scale.Z *= SailHeightScale;
			Location.Z += Sail.BaseScale.Z * Sail.FootZ * (1.f - SailHeightScale);
		}
		Scale.Y *= BellyScale;

		FRotator Rotation = Sail.BaseRotation;
		Rotation.Yaw += FlutterYaw;

		Component->SetRelativeLocationAndRotation(Location, Rotation);
		Component->SetRelativeScale3D(Scale);
	}
}

void UTBShipEffectsComponent::UpdateSound(float SpeedFraction, float MotionRate, bool bLuffingNow, float DeltaTime)
{
	if (WindComponent)
	{
		WindComponent->SetVolumeMultiplier(FMath::Lerp(WindMinVolume, WindMaxVolume, SpeedFraction));
		WindComponent->SetPitchMultiplier(FMath::Lerp(WindMinPitch, WindMaxPitch, SpeedFraction));
	}

	if (FlapComponent)
	{
		if (bLuffingNow && !bFlapPlaying)
		{
			FlapComponent->FadeIn(SailFlapFadeTime);
			bFlapPlaying = true;
		}
		else if (!bLuffingNow && bFlapPlaying)
		{
			FlapComponent->FadeOut(SailFlapFadeTime, 0.f);
			bFlapPlaying = false;
		}
	}

	if (CreakSound)
	{
		CreakTimer -= DeltaTime * (1.f + MotionRate / CreakMotionRef);
		if (CreakTimer <= 0.f)
		{
			const AActor* Owner = GetOwner();
			UGameplayStatics::PlaySoundAtLocation(this, CreakSound, Owner->GetActorLocation(), FRotator::ZeroRotator,
				CreakVolume * FMath::FRandRange(CreakVolumeJitter.X, CreakVolumeJitter.Y), FMath::FRandRange(CreakPitchRange.X, CreakPitchRange.Y), 0.f, nullptr, nullptr, Owner);
			CreakTimer = FMath::FRandRange(CreakIntervalMin, CreakIntervalMax);
		}
	}
}
