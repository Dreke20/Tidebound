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
#include "Core/TBGameState.h"
#include "Core/TBNetSettings.h"
#include "Net/UnrealNetwork.h"
#include "Core/TBPlayerState.h"
#include "Core/TBPvP.h"
#include "Characters/TBCharacter.h"
#include "Ships/TBShip.h"
#include "EngineUtils.h"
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

	bReplicates = true;
	SetReplicatingMovement(false); // each client flies its own copy from the launch
	SetNetUpdateFrequency(10.f);   // only the launch (initial) and the tear-off are ever sent
}

void ATBCannonball::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ATBCannonball, ShotNet, COND_InitialOnly);
}

void ATBCannonball::PostNetInit()
{
	Super::PostNetInit();

	// Client: fly from the launch, as far along as the ships this client sees (they are shown ShipNetInterpDelay behind).
	FiringShip = GetOwner();
	if (AActor* Ship = FiringShip.Get())
	{
		Collision->IgnoreActorWhenMoving(Ship, true);
	}
	ApplyPassThrough();
	const double ShownTime = ATBGameState::GetSyncedTime(this) - GetDefault<UTBNetSettings>()->ShipNetInterpDelay;
	const float Age = FMath::Clamp(static_cast<float>(ShownTime - ShotNet.LaunchTime), 0.f, MaxLifetime);
	const FVector Gravity(0.0, 0.0, ProjectileMovement->GetGravityZ());
	const FVector Start = FVector(ShotNet.Start) + FVector(ShotNet.Velocity) * Age + 0.5 * Gravity * Age * Age;
	SetActorLocation(Start, false, nullptr, ETeleportType::TeleportPhysics);
	ProjectileMovement->Velocity = FVector(ShotNet.Velocity) + Gravity * Age;
	LaunchLocation = ShotNet.Start;
	LaunchPitchDeg = FVector(ShotNet.Velocity).Rotation().Pitch;
}

void ATBCannonball::TornOff()
{
	Super::TornOff();
	// Client: the server's shot has ended. This copy is ours now; it ends when its own flight does.
	if (bFinished)
	{
		Destroy();
	}
	else
	{
		SetLifeSpan(MaxLifetime); // a client can't time out a replicated actor, only a torn-off one
	}
}

void ATBCannonball::RemoveShot()
{
	if (GetLocalRole() != ROLE_Authority)
	{
		return; // a client's copy waits for the tear-off (TornOff)
	}
	if (GetNetMode() != NM_Standalone && GetIsReplicated() && !GetTearOff())
	{
		// Server: let each client's copy finish its own flight instead of vanishing where the server's shot ended.
		// (Hide only the mesh: the actor's hidden flag would replicate with the tear-off and hide the clients' copies.)
		TearOff();
		ForceNetUpdate();
		SetLifeSpan(TearOffLinger);
		return;
	}
	Destroy();
}

void ATBCannonball::InitShot(const FVector& LaunchVelocity, float InDamage, AActor* InFiringShip)
{
	ProjectileMovement->Velocity = LaunchVelocity;
	ShotNet.Start = GetActorLocation();
	ShotNet.Velocity = LaunchVelocity;
	ShotNet.LaunchTime = ATBGameState::GetSyncedTime(this);
	Damage = InDamage;
	FiringShip = InFiringShip;
	LaunchLocation = GetActorLocation();
	LaunchPitchDeg = LaunchVelocity.Rotation().Pitch;
	if (InFiringShip)
	{
		Collision->IgnoreActorWhenMoving(InFiringShip, true);
	}

	// Phase 4 spec 7: a player's shot passes through whatever the flag rules protect from them. The AI's harms anyone.
	ATBPlayerState* Player = TBPvP::GetShipCommander(Cast<ATBShip>(InFiringShip));
	Firer = Player;
	ShotNet.PassThrough.Reset();
	if (UWorld* World = Player ? GetWorld() : nullptr)
	{
		for (TActorIterator<ATBShip> It(World); It; ++It)
		{
			if (*It != InFiringShip && TBPvP::CheckShip(Player, *It) != ETBHarm::Allowed)
			{
				ShotNet.PassThrough.Add(*It);
			}
		}
		for (TActorIterator<ATBCharacter> It(World); It; ++It)
		{
			const ATBPlayerState* Other = TBPvP::GetCharacterPlayer(*It);
			if (Other && !TBPvP::MayHarmPlayer(Player, Other))
			{
				ShotNet.PassThrough.Add(*It);
			}
		}
	}
	ApplyPassThrough();
}

void ATBCannonball::ApplyPassThrough()
{
	for (AActor* Actor : ShotNet.PassThrough)
	{
		if (Actor)
		{
			Collision->IgnoreActorWhenMoving(Actor, true);
		}
	}
}

float ATBCannonball::GetCollisionRadius() const
{
	return Collision ? Collision->GetScaledSphereRadius() : 0.f;
}

void ATBCannonball::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		SetLifeSpan(MaxLifetime); // a client's copy sets its own in PostNetInit
		if (const UTBNetSettings* Net = GetDefault<UTBNetSettings>())
		{
			SetNetCullDistanceSquared(FMath::Square(Net->ShipNetCullDistance)); // seen as far as the ships are
		}
	}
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
	if (GetLocalRole() != ROLE_Authority)
	{
		return; // a client's copy waits for the tear-off (TornOff)
	}
	if (GetTearOff())
	{
		Super::LifeSpanExpired(); // a torn-off shot: the server's has lingered long enough, or a client's copy ran out
		return;
	}
	RemoveShot();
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
			TBPvP::NoteShipHarmed(Firer.Get(), Cast<ATBShip>(Struck)); // a hit on a player's ship starts the combat lock
		}
	}
	OnImpact.Broadcast(this, Result, Hit);

	Mesh->SetVisibility(false); // local only (see RemoveShot)
	if (Result != ETBShotResult::Expired)
	{
		RemoveShot();
	}
}
