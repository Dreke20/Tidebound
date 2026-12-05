#include "Core/TBGameMode.h"
#include "Core/TBShipPlayerController.h"
#include "Ships/TBShip.h"
#include "Characters/TBCharacter.h"
#include "Interaction/TBHelmComponent.h"
#include "Ships/TBShipLashComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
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
			GameMode->ToggleOnFoot(Args.Num() > 0 ? Args[0] : FString());
		}
	}

	void GrappleCommand(const TArray<FString>& Args, UWorld* World)
	{
		if (ATBGameMode* GameMode = World ? World->GetAuthGameMode<ATBGameMode>() : nullptr)
		{
			GameMode->ToggleGrapple();
		}
	}

	FAutoConsoleCommandWithWorldAndArgs CmdGrapple(
		TEXT("tb.Grapple"),
		TEXT("Test: instantly lash your ship to the nearest other ship (no range checks, no pull), or cut the lines if it is already lashed."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GrappleCommand),
		ECVF_Cheat);

	void TeleportAboardCommand(const TArray<FString>& Args, UWorld* World)
	{
		if (ATBGameMode* GameMode = World ? World->GetAuthGameMode<ATBGameMode>() : nullptr)
		{
			GameMode->TeleportAboard();
		}
	}

	FAutoConsoleCommandWithWorldAndArgs CmdTeleportAboard(
		TEXT("tb.TeleportAboard"),
		TEXT("Test: on foot, stand on the nearest afloat ship's deck, by its wheel."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&TeleportAboardCommand),
		ECVF_Cheat);

	FAutoConsoleCommandWithWorldAndArgs CmdOnFoot(
		TEXT("tb.OnFoot"),
		TEXT("Test: leave the helm (same as E); 'near' = then stand on the nearest other ship's deck, 'pier' = on the OnFootStart actor. On foot: back to your helm."),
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

ATBCharacter* ATBGameMode::SpawnHelmsman(ATBShip* Ship, AController* Controller)
{
	UTBHelmComponent* Helm = Ship ? Ship->GetHelm() : nullptr;
	if (!Helm || !OnFootCharacterClass || !Controller)
	{
		return nullptr;
	}
	const float HalfHeight = OnFootCharacterClass->GetDefaultObject<ATBCharacter>()->GetDefaultHalfHeight();
	FTransform Stand(Ship->GetActorQuat(), Helm->GetComponentLocation());
	Helm->GetStandTransform(HalfHeight, Stand);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; // it is parked at the wheel at once
	ATBCharacter* Character = GetWorld()->SpawnActor<ATBCharacter>(OnFootCharacterClass, FTransform(FRotator(0.f, Ship->GetActorRotation().Yaw, 0.f), Stand.GetLocation()), Params);
	if (Character && !Helm->TakeHelm(Character, Controller, /*bBlendView*/ false))
	{
		UE_LOG(LogTidebound, Warning, TEXT("%s could not take the helm of %s."), *Character->GetName(), *Ship->GetName());
	}
	return Character;
}

void ATBGameMode::FinishRestartPlayer(AController* NewPlayer, const FRotator& StartRotation)
{
	Super::FinishRestartPlayer(NewPlayer, StartRotation);
	if (ATBCharacter* Character = NewPlayer ? Cast<ATBCharacter>(NewPlayer->GetPawn()) : nullptr; Character && bStartOnBeach)
	{
		if (!Character->WakeOnBeach())
		{
			UE_LOG(LogTidebound, Warning, TEXT("%s: no start beach (an actor tagged with the character data's StartBeachTag)."), *GetName());
		}
	}
	ATBShip* Ship = NewPlayer ? Cast<ATBShip>(NewPlayer->GetPawn()) : nullptr;
	if (bStartAtHelm && Ship && !Ship->GetHelmsman())
	{
		SpawnHelmsman(Ship, NewPlayer);
	}
}

APawn* ATBGameMode::ToggleOnFoot(const FString& Where)
{
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	APawn* Current = PC ? PC->GetPawn() : nullptr;
	if (!PC || !Current)
	{
		return nullptr;
	}

	// On foot: go straight back to the home ship's wheel.
	if (ATBCharacter* Character = Cast<ATBCharacter>(Current))
	{
		ATBShip* Home = Character->GetHomeShip();
		if (!Home || !Home->GetHelm() || !Home->GetHelm()->TakeHelm(Character, PC))
		{
			UE_LOG(LogTidebound, Warning, TEXT("tb.OnFoot: no helm to return to."));
			return Current;
		}
		return Home;
	}

	ATBShip* Ship = Cast<ATBShip>(Current);
	if (!Ship || !Ship->GetHelm())
	{
		return Current;
	}
	ATBCharacter* Character = Ship->GetHelmsman();
	if (!Character)
	{
		// Sailing without a character at the wheel (bStartAtHelm off): make one first.
		Character = SpawnHelmsman(Ship, PC);
	}
	if (!Character || !Ship->GetHelm()->LeaveHelm())
	{
		UE_LOG(LogTidebound, Warning, TEXT("tb.OnFoot: could not leave the helm (no OnFootCharacterClass on %s?)."), *GetNameSafe(this));
		return Current;
	}
	if (Where.IsEmpty())
	{
		return Character;
	}

	// Somewhere else: stand on the pier, or on the nearest other ship's deck.
	const float HalfHeight = Character->GetDefaultHalfHeight();
	FVector Start = FVector::ZeroVector;
	float Yaw = 0.f;
	ATBShip* DeckShip = nullptr;
	if (Where.Equals(TEXT("pier"), ESearchCase::IgnoreCase))
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(OnFootStartTag))
			{
				FVector Origin, Extent;
				It->GetActorBounds(/*bOnlyCollidingComponents*/ true, Origin, Extent);
				Start = Origin + FVector(0.f, 0.f, Extent.Z + HalfHeight + 5.f);
				Yaw = It->GetActorRotation().Yaw;
				break;
			}
		}
		if (Start.IsZero())
		{
			UE_LOG(LogTidebound, Warning, TEXT("tb.OnFoot pier: no actor tagged %s; staying aboard."), *OnFootStartTag.ToString());
			return Character;
		}
	}
	else if (Where.Equals(TEXT("near"), ESearchCase::IgnoreCase))
	{
		double BestDistSq = TNumericLimits<double>::Max();
		for (TActorIterator<ATBShip> It(World); It; ++It)
		{
			const double DistSq = FVector::DistSquared(It->GetActorLocation(), Ship->GetActorLocation());
			if (*It != Ship && It->IsAfloat() && DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				DeckShip = *It;
			}
		}
		const FVector Point = DeckShip ? DeckShip->GetActorTransform().TransformPosition(FVector(OnFootDeckPoint.X, OnFootDeckPoint.Y, 0.0)) : FVector::ZeroVector;
		if (!DeckShip || !DeckShip->FindDeckPoint(Point, HalfHeight, Start))
		{
			UE_LOG(LogTidebound, Warning, TEXT("tb.OnFoot near: no other ship's deck found; staying aboard."));
			return Character;
		}
		Yaw = DeckShip->GetActorRotation().Yaw;
	}
	else
	{
		UE_LOG(LogTidebound, Warning, TEXT("tb.OnFoot: unknown place '%s' (use near or pier)."), *Where);
		return Character;
	}
	Character->SetActorLocationAndRotation(Start, FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	Character->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	if (DeckShip)
	{
		// Aboard from the first frame, so the hull's sweep doesn't hit the character before it lands.
		Character->PlaceAboard(DeckShip);
	}
	PC->SetControlRotation(FRotator(0.f, Yaw, 0.f));
	UE_LOG(LogTidebound, Log, TEXT("tb.OnFoot %s: %s at %s"), *Where, *Character->GetName(), *Start.ToCompactString());
	return Character;
}
bool ATBGameMode::ToggleGrapple()
{
	UWorld* World = GetWorld();
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	ATBShip* Ship = Cast<ATBShip>(Pawn);
	if (const ATBCharacter* Character = Cast<ATBCharacter>(Pawn); !Ship && Character)
	{
		Ship = Character->GetCurrentShip() ? Character->GetCurrentShip() : Character->GetHomeShip();
	}
	UTBShipLashComponent* Lash = Ship ? Ship->GetLash() : nullptr;
	if (!World || !Lash)
	{
		UE_LOG(LogTidebound, Warning, TEXT("tb.Grapple: no player ship."));
		return false;
	}
	if (Lash->IsLashed())
	{
		Lash->CutLines(TEXT("tb.Grapple"));
		return true;
	}

	ATBShip* Nearest = nullptr;
	double BestDistSq = TNumericLimits<double>::Max();
	for (TActorIterator<ATBShip> It(World); It; ++It)
	{
		const double DistSq = FVector::DistSquared(It->GetActorLocation(), Ship->GetActorLocation());
		if (*It != Ship && It->IsAfloat() && It->GetLash() && !It->GetLash()->IsLashed() && DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Nearest = *It;
		}
	}
	if (!Nearest)
	{
		UE_LOG(LogTidebound, Warning, TEXT("tb.Grapple: no other unlashed ship afloat."));
		return false;
	}
	const ETBBroadsideSide Side = Ship->GetActorTransform().InverseTransformPositionNoScale(Nearest->GetActorLocation()).Y >= 0.0
		? ETBBroadsideSide::Starboard : ETBBroadsideSide::Port;
	return UTBShipLashComponent::Lash(Ship, Side, Nearest, /*bInstant*/ true);
}

bool ATBGameMode::TeleportAboard()
{
	UWorld* World = GetWorld();
	ATBCharacter* Character = Cast<ATBCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!World || !Character)
	{
		UE_LOG(LogTidebound, Warning, TEXT("tb.TeleportAboard: needs the player on foot (leave the helm first)."));
		return false;
	}
	ATBShip* Nearest = nullptr;
	double BestDistSq = TNumericLimits<double>::Max();
	for (TActorIterator<ATBShip> It(World); It; ++It)
	{
		const double DistSq = FVector::DistSquared(It->GetActorLocation(), Character->GetActorLocation());
		if (It->IsAfloat() && DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Nearest = *It;
		}
	}
	if (!Nearest || !Character->RespawnAboard(Nearest))
	{
		UE_LOG(LogTidebound, Warning, TEXT("tb.TeleportAboard: no afloat ship with a deck by its wheel."));
		return false;
	}
	UE_LOG(LogTidebound, Log, TEXT("tb.TeleportAboard: %s aboard %s"), *Character->GetName(), *Nearest->GetName());
	return true;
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
