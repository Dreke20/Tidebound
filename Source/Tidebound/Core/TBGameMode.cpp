#include "Core/TBGameMode.h"
#include "Core/TBShipPlayerController.h"
#include "Ships/TBShip.h"
#include "Characters/TBCharacter.h"
#include "EngineUtils.h"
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

	void OnFootCommand(const TArray<FString>& Args, UWorld* World)
	{
		if (ATBGameMode* GameMode = World ? World->GetAuthGameMode<ATBGameMode>() : nullptr)
		{
			GameMode->ToggleOnFoot();
		}
	}

	FAutoConsoleCommandWithWorldAndArgs CmdOnFoot(
		TEXT("tb.OnFoot"),
		TEXT("Test: leave the ship as the on-foot character (at the actor tagged OnFootStart), or return to the ship."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&OnFootCommand),
		ECVF_Cheat);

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

APawn* ATBGameMode::ToggleOnFoot()
{
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	APawn* Current = PC ? PC->GetPawn() : nullptr;
	if (!PC || !Current)
	{
		return nullptr;
	}

	if (ATBCharacter* Character = Cast<ATBCharacter>(Current))
	{
		if (!OnFootReturnShip)
		{
			UE_LOG(LogTidebound, Warning, TEXT("tb.OnFoot: no ship to return to."));
			return Current;
		}
		PC->Possess(OnFootReturnShip);
		Character->Destroy();
		return OnFootReturnShip;
	}

	ATBShip* Ship = Cast<ATBShip>(Current);
	if (!Ship || !OnFootCharacterClass)
	{
		UE_LOG(LogTidebound, Warning, TEXT("tb.OnFoot: not on a ship, or no OnFootCharacterClass on %s."), *GetNameSafe(this));
		return Current;
	}

	FTransform Start(FRotator(0.f, Ship->GetActorRotation().Yaw, 0.f), Ship->GetActorLocation() + FVector(0.f, 0.f, 1000.f));
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->ActorHasTag(OnFootStartTag))
		{
			// Stand on top of the tagged actor (a pier, a deck): centre of its bounds, just above the top face.
			FVector Origin, Extent;
			It->GetActorBounds(/*bOnlyCollidingComponents*/ true, Origin, Extent);
			const float HalfHeight = OnFootCharacterClass->GetDefaultObject<ATBCharacter>()->GetDefaultHalfHeight();
			Start = FTransform(FRotator(0.f, It->GetActorRotation().Yaw, 0.f), Origin + FVector(0.f, 0.f, Extent.Z + HalfHeight + 5.f));
			break;
		}
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	ATBCharacter* Character = World->SpawnActor<ATBCharacter>(OnFootCharacterClass, Start, Params);
	if (!Character)
	{
		return Current;
	}
	OnFootReturnShip = Ship;
	PC->Possess(Character);
	PC->SetControlRotation(Start.Rotator());
	UE_LOG(LogTidebound, Log, TEXT("tb.OnFoot: %s at %s"), *GetNameSafe(Character), *Start.GetLocation().ToCompactString());
	return Character;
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
