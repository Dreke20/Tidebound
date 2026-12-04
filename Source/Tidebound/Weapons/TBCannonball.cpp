#include "Weapons/TBCannonball.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"
#include "World/TBWaterQuery.h"
#include "Ships/TBHullComponent.h"
#include "WaterBodyComponent.h"
#include "Kismet/GameplayStatics.h"
// UE 5.8's own Niagara headers trip C4996 (GetAssetRegistryTags overrides); not our code.
PRAGMA_DISABLE_DEPRECATION_WARNINGS
#include "NiagaraFunctionLibrary.h"
PRAGMA_ENABLE_DEPRECATION_WARNINGS
#include "Tidebound.h"

namespace
{
	TAutoConsoleVariable<int32> CVarShowShots(
		TEXT("tb.ShowShots"),
		0,
		TEXT("1 = draw where each cannonball ends (red = hit, blue = splash) and log it."),
		ECVF_Cheat);
}

ATBCannonball::ATBCannonball()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics; // after the projectile has moved this frame

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(10.f); // spec ~10 cm; tune SphereRadius on BP_Cannonball's Collision
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Ignore); // other shots in the same volley
	Collision->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	Collision->SetCanEverAffectNavigation(false);
	SetRootComponent(Collision);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);

	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	ProjectileMovement->SetUpdatedComponent(Collision);
	ProjectileMovement->InitialSpeed = 0.f;             // InitShot supplies the full velocity
	ProjectileMovement->MaxSpeed = 0.f;                 // no limit
	ProjectileMovement->bInitialVelocityInLocalSpace = false;
	ProjectileMovement->bShouldBounce = false;
	ProjectileMovement->ProjectileGravityScale = 1.f;
	ProjectileMovement->bRotationFollowsVelocity = false;
}

void ATBCannonball::InitShot(const FVector& LaunchVelocity, float InDamage, AActor* InFiringShip)
{
	ProjectileMovement->Velocity = LaunchVelocity;
	Damage = InDamage;
	FiringShip = InFiringShip;
	LaunchLocation = GetActorLocation();
	LaunchPitchDeg = LaunchVelocity.Rotation().Pitch;
	if (InFiringShip)
	{
		Collision->IgnoreActorWhenMoving(InFiringShip, true);
	}
}

float ATBCannonball::GetCollisionRadius() const
{
	return Collision ? Collision->GetScaledSphereRadius() : 0.f;
}

void ATBCannonball::BeginPlay()
{
	Super::BeginPlay();
	SetLifeSpan(MaxLifetime);
	WaterBody = TBWater::FindOceanBody(GetWorld());
	ProjectileMovement->OnProjectileStop.AddDynamic(this, &ATBCannonball::HandleProjectileStop);
}

void ATBCannonball::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bFinished)
	{
		return;
	}
	const FVector Location = GetActorLocation();
	const float SeaZ = TBWater::SampleHeight(WaterBody.Get(), Location, bUseSimpleWaves, 0.f);
	if (Location.Z <= SeaZ && ProjectileMovement->Velocity.Z < 0.f)
	{
		FHitResult Hit;
		Hit.Location = Hit.ImpactPoint = FVector(Location.X, Location.Y, SeaZ);
		Hit.Normal = Hit.ImpactNormal = FVector::UpVector;
		FinishShot(ETBShotResult::HitWater, Hit);
	}
}

void ATBCannonball::HandleProjectileStop(const FHitResult& ImpactResult)
{
	if (!bFinished)
	{
		FinishShot(ETBShotResult::HitActor, ImpactResult);
	}
}

void ATBCannonball::LifeSpanExpired()
{
	if (!bFinished)
	{
		FHitResult Hit;
		Hit.Location = Hit.ImpactPoint = GetActorLocation();
		FinishShot(ETBShotResult::Expired, Hit);
	}
	Super::LifeSpanExpired();
}

void ATBCannonball::FinishShot(ETBShotResult Result, const FHitResult& Hit)
{
	bFinished = true;
	ProjectileMovement->StopMovementImmediately();
	SetActorEnableCollision(false);

#if ENABLE_DRAW_DEBUG
	if (CVarShowShots.GetValueOnGameThread() != 0)
	{
		const FColor Color = Result == ETBShotResult::HitActor ? FColor::Red : (Result == ETBShotResult::HitWater ? FColor::Blue : FColor::White);
		DrawDebugSphere(GetWorld(), Hit.ImpactPoint, 60.f, 12, Color, false, 5.f, 0, 3.f);
		UE_LOG(LogTidebound, Log, TEXT("Shot ended: %s at %s (%s), %.0f m from the muzzle (launched at %s, pitch %.1f deg), %.1f s"),
			*UEnum::GetValueAsString(Result), *Hit.ImpactPoint.ToCompactString(), *GetNameSafe(Hit.GetActor()),
			FVector::Dist2D(LaunchLocation, Hit.ImpactPoint) / 100.f, *LaunchLocation.ToCompactString(), LaunchPitchDeg,
			GetGameTimeSinceCreation());
	}
#endif

	if (Result == ETBShotResult::HitWater)
	{
		if (SplashSystem)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, SplashSystem, Hit.ImpactPoint, FRotator::ZeroRotator, FVector::OneVector, /*bAutoDestroy*/ true);
		}
		if (SplashSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, SplashSound, Hit.ImpactPoint, FRotator::ZeroRotator, SplashVolume,
				FMath::FRandRange(SplashPitchRange.X, SplashPitchRange.Y));
		}
	}

	if (Result == ETBShotResult::HitActor && HasAuthority())
	{
		AActor* Struck = Hit.GetActor();
		UTBHullComponent* Hull = Struck && Struck != FiringShip.Get() ? Struck->FindComponentByClass<UTBHullComponent>() : nullptr;
		if (Hull)
		{
			Hull->ApplyHit(Hit.ImpactPoint, Hit.ImpactNormal, Damage);
		}
	}
	OnImpact.Broadcast(this, Result, Hit);

	if (Result != ETBShotResult::Expired)
	{
		Destroy();
	}
}
