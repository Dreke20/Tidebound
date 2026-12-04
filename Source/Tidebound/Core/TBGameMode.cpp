#include "Core/TBGameMode.h"
#include "Core/TBShipPlayerController.h"
#include "Ships/TBShip.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Tidebound.h"

namespace
{
	void SpawnTargetCommand(const TArray<FString>& Args, UWorld* World)
	{
		ATBGameMode* GameMode = World ? World->GetAuthGameMode<ATBGameMode>() : nullptr;
		if (!GameMode)
		{
			UE_LOG(LogTidebound, Warning, TEXT("tb.SpawnTarget: needs a running game using ATBGameMode."));
			return;
		}
		const float DistanceCm = Args.Num() > 0 ? FCString::Atof(*Args[0]) * 100.f : GameMode->DefaultSpawnTargetDistance;
		GameMode->SpawnTargetShip(DistanceCm);
	}

	FAutoConsoleCommandWithWorldAndArgs CmdSpawnTarget(
		TEXT("tb.SpawnTarget"),
		TEXT("Spawn a target ship to the player's starboard. Optional argument: distance in metres (default from the game mode)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SpawnTargetCommand),
		ECVF_Cheat);
}

ATBGameMode::ATBGameMode()
{
	// Blueprint children (BP_Ship_Sloop) can override these in a BP game mode later.
	DefaultPawnClass = ATBShip::StaticClass();
	PlayerControllerClass = ATBShipPlayerController::StaticClass();
}

ATBShip* ATBGameMode::SpawnTargetShip(float DistanceCm)
{
	UWorld* World = GetWorld();
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!World || !Player || !TargetShipClass)
	{
		UE_LOG(LogTidebound, Warning, TEXT("tb.SpawnTarget: no player ship or no TargetShipClass on %s."), *GetNameSafe(this));
		return nullptr;
	}
	const FRotator Heading(0.f, Player->GetActorRotation().Yaw, 0.f);
	const FVector Location = Player->GetActorLocation() + Heading.RotateVector(FVector::RightVector) * DistanceCm;

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	ATBShip* Ship = World->SpawnActor<ATBShip>(TargetShipClass, Location, Heading, Params);
	UE_LOG(LogTidebound, Log, TEXT("tb.SpawnTarget: %s at %.0f m to starboard"), *GetNameSafe(Ship), DistanceCm / 100.f);
	return Ship;
}
