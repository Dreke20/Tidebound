#include "World/TBIsland.h"
#include "World/TBIslandData.h"
#include "World/TBChartSubsystem.h"
#include "World/TBCurrentManager.h"
#include "Ships/TBShip.h"
#include "Ships/TBShipMovementComponent.h"
#include "Interaction/TBAnchorComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Camera/CameraShakeBase.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Core/TBTestCommands.h"
#include "Kismet/GameplayStatics.h"
#include "Tidebound.h"

namespace
{
	void SinkStepCommand(APlayerController& Player, const TArray<FString>& Args)
	{
		UWorld* World = Player.GetWorld();
		const float Depth = Args.Num() > 0 ? FCString::Atof(*Args[0]) : 0.f;
		int32 Count = 0;
		for (TActorIterator<ATBIsland> It(World); It; ++It)
		{
			const UTBIslandData* Data = It->GetIslandData();
			if (It->HasAuthority() && Data && Data->bSinks)
			{
				It->Tremor(Depth);
				++Count;
			}
		}
		if (Count == 0)
		{
			UE_LOG(LogTidebound, Warning, TEXT("tb.SinkStep: no sinking island."));
		}
	}

	void DriftStepCommand(APlayerController& Player, const TArray<FString>& Args)
	{
		UWorld* World = Player.GetWorld();
		const int32 Steps = Args.Num() > 0 ? FMath::Max(1, FCString::Atoi(*Args[0])) : 1;
		for (TActorIterator<ATBIsland> It(World); It; ++It)
		{
			if (It->HasAuthority())
			{
				It->DriftNow(Steps);
			}
		}
	}

	TBTestCommands::FAutoRegister CmdSinkStep(
		TEXT("tb.SinkStep"),
		TEXT("Test: a tremor now on every sinking island. Optional argument: drop in cm (default: the island's SinkStep)."),
		&SinkStepCommand);

	TBTestCommands::FAutoRegister CmdDriftStep(
		TEXT("tb.DriftStep"),
		TEXT("Test: every island drifts now, even if watched. Optional argument: number of steps (default 1)."),
		&DriftStepCommand);
}

ATBIsland::ATBIsland()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.5f; // only timers: drift and tremors are steps, never per-frame motion

	Ground = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ground"));
	SetRootComponent(Ground);
	Ground->SetMobility(EComponentMobility::Movable);
	Ground->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	Ground->SetCanEverAffectNavigation(false);
	Ground->CanCharacterStepUpOn = ECB_Yes;

	bReplicates = true;
	bAlwaysRelevant = true; // few and huge; the spyglass sights them from far off
	SetReplicatingMovement(true);
	SetNetUpdateFrequency(1.f); // it only moves in steps, and each step forces an update
}

void ATBIsland::BeginPlay()
{
	Super::BeginPlay();
	if (!IslandData)
	{
		UE_LOG(LogTidebound, Warning, TEXT("%s: no UTBIslandData set; it will neither drift nor sink."), *GetName());
	}
}

FText ATBIsland::GetDisplayName() const
{
	return IslandData && !IslandData->DisplayName.IsEmpty() ? IslandData->DisplayName : FText::FromString(GetName());
}

bool ATBIsland::IsWatched() const
{
	const UWorld* World = GetWorld();
	if (!World || !IslandData)
	{
		return false;
	}
	// Seen right now (the spyglass reaches past DriftFreezeRadius): you never see an island move.
	if (const UTBChartSubsystem* Chart = World->GetSubsystem<UTBChartSubsystem>(); Chart && Chart->IsBeingWatched(this))
	{
		return true;
	}
	const float RadiusSq = FMath::Square(IslandData->DriftFreezeRadius);
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		if (Pawn && FVector::DistSquared2D(Pawn->GetActorLocation(), GetActorLocation()) < RadiusSq)
		{
			return true;
		}
	}
	return false;
}

void ATBIsland::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority() || !IslandData)
	{
		return;
	}

	if (IslandData->DriftFactor > 0.f)
	{
		DriftTimer += DeltaSeconds;
		if (DriftTimer >= IslandData->DriftStepInterval)
		{
			DriftTimer = 0.f;
			if (!IsWatched())
			{
				DriftNow(1);
			}
		}
	}

	if (IslandData->bSinks && bTremorsActive && SunkDepth < IslandData->MaxSinkDepth)
	{
		TremorTimer += DeltaSeconds;
		if (TremorTimer >= IslandData->TremorInterval)
		{
			TremorTimer = 0.f;
			Tremor(0.f);
		}
	}
}

void ATBIsland::SetTremorsActive(bool bActive)
{
	bTremorsActive = bActive;
	TremorTimer = 0.f;
}

float ATBIsland::DriftNow(int32 Steps)
{
	const ATBCurrentManager* Current = ATBCurrentManager::Find(this);
	if (!HasAuthority() || !IslandData || !Current || Steps <= 0)
	{
		return 0.f;
	}
	// m/s x s x 100 = cm per step.
	const FVector Offset = Current->GetCurrentAt(GetActorLocation()) * IslandData->DriftFactor * IslandData->DriftStepInterval * 100.f * Steps;
	Step(FVector(Offset.X, Offset.Y, 0.f));
	if (bLogSteps)
	{
		UE_LOG(LogTidebound, Log, TEXT("%s drifted %.1f m (%d step%s) to %s"), *GetName(), Offset.Size2D() / 100.f, Steps, Steps == 1 ? TEXT("") : TEXT("s"), *GetActorLocation().ToCompactString());
	}
	return static_cast<float>(Offset.Size2D());
}

float ATBIsland::Tremor(float DepthCm)
{
	if (!HasAuthority() || !IslandData)
	{
		return 0.f;
	}
	const float Wanted = DepthCm > 0.f ? DepthCm : IslandData->SinkStep;
	const float Drop = FMath::Min(Wanted, FMath::Max(0.f, IslandData->MaxSinkDepth - SunkDepth));
	if (Drop <= 0.f)
	{
		return 0.f;
	}
	Step(FVector(0.f, 0.f, -Drop));
	SunkDepth += Drop;

	// Felt by every player near enough. Phase 4: the shake is client-side, so it goes through ClientStartCameraShake.
	UWorld* World = GetWorld();
	const float FeltSq = FMath::Square(IslandData->TremorFeltRadius);
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		if (Pawn && IslandData->TremorShake && FVector::DistSquared2D(Pawn->GetActorLocation(), GetActorLocation()) < FeltSq)
		{
			PC->ClientStartCameraShake(IslandData->TremorShake, IslandData->TremorShakeScale);
		}
	}
	MulticastTremorSound();
	if (bLogSteps)
	{
		UE_LOG(LogTidebound, Log, TEXT("%s: tremor, sank %.0f cm (%.0f cm in all)"), *GetName(), Drop, SunkDepth);
	}
	return Drop;
}

void ATBIsland::MulticastTremorSound_Implementation()
{
	if (IslandData && IslandData->TremorSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, IslandData->TremorSound, GetActorLocation());
	}
}

void ATBIsland::Step(const FVector& Offset)
{
	// No sweep: the island goes where the sea takes it. Characters standing on it follow it as their movement base;
	// attached camp pieces and props move with the root.
	SetActorLocation(GetActorLocation() + Offset, /*bSweep*/ false, nullptr, ETeleportType::None);
	ForceNetUpdate();

	// Ships anchored off it keep their place on the rode: a drift step takes them along, so the island can't land on a
	// hull and the rode doesn't have to haul the ship back across the step. A tremor (straight down) leaves them afloat.
	const FVector Flat(Offset.X, Offset.Y, 0.f);
	if (Flat.IsNearlyZero())
	{
		return;
	}
	for (TActorIterator<ATBShip> It(GetWorld()); It; ++It)
	{
		const UTBAnchorComponent* Anchor = It->GetAnchor();
		if (Anchor && Anchor->IsAnchored() && Anchor->GetAnchorIsland() == this)
		{
			It->SetActorLocation(It->GetActorLocation() + Flat, /*bSweep*/ false, nullptr, ETeleportType::TeleportPhysics);
			if (UTBShipMovementComponent* Move = It->GetShipMovement())
			{
				Move->NotifyTeleported(); // clients jump with it rather than glide
			}
			if (bLogSteps)
			{
				UE_LOG(LogTidebound, Log, TEXT("%s: %s, anchored off it, moves with it"), *GetName(), *It->GetName());
			}
		}
	}
}
