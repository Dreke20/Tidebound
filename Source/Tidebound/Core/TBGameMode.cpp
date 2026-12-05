#include "Core/TBGameMode.h"
#include "Core/TBShipPlayerController.h"
#include "Ships/TBShip.h"
#include "Characters/TBCharacter.h"
#include "Interaction/TBHelmComponent.h"
#include "Ships/TBShipLashComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EngineUtils.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerStart.h"
#include "Core/TBGameState.h"
#include "Core/TBPlayerState.h"
#include "Core/TBTestCommands.h"
#include "Tidebound.h"

namespace
{
	ATBGameMode* GetGameMode(const APlayerController& Player, const TCHAR* Command)
	{
		UWorld* World = Player.GetWorld();
		ATBGameMode* GameMode = World ? World->GetAuthGameMode<ATBGameMode>() : nullptr;
		if (!GameMode)
		{
			UE_LOG(LogTidebound, Warning, TEXT("%s: needs a running game using ATBGameMode."), Command);
		}
		return GameMode;
	}

	TBTestCommands::FAutoRegister CmdGrapple(
		TEXT("tb.Grapple"),
		TEXT("Test: instantly lash your ship to the nearest other ship (no range checks, no pull), or cut the lines if it is already lashed."),
		[](APlayerController& Player, const TArray<FString>& Args)
		{
			if (ATBGameMode* GameMode = GetGameMode(Player, TEXT("tb.Grapple")))
			{
				GameMode->ToggleGrapple(&Player);
			}
		});

	TBTestCommands::FAutoRegister CmdTeleportAboard(
		TEXT("tb.TeleportAboard"),
		TEXT("Test: on foot, stand on the nearest afloat ship's deck, by its wheel. `tb.TeleportAboard free`: the nearest with no player at its helm."),
		[](APlayerController& Player, const TArray<FString>& Args)
		{
			if (ATBGameMode* GameMode = GetGameMode(Player, TEXT("tb.TeleportAboard")))
			{
				GameMode->TeleportAboard(&Player, Args.Num() > 0 && Args[0] == TEXT("free"));
			}
		});

	TBTestCommands::FAutoRegister CmdOnFoot(
		TEXT("tb.OnFoot"),
		TEXT("Test: leave the helm (same as E); 'near' = then stand on the nearest other ship's deck, 'pier' = on the OnFootStart actor. On foot: back to your helm."),
		[](APlayerController& Player, const TArray<FString>& Args)
		{
			if (ATBGameMode* GameMode = GetGameMode(Player, TEXT("tb.OnFoot")))
			{
				GameMode->ToggleOnFoot(&Player, Args.Num() > 0 ? Args[0] : FString());
			}
		});

	TBTestCommands::FAutoRegister CmdMuster(
		TEXT("tb.Muster"),
		TEXT("Test: every other player leaves their helm and stands on the deck of your ship (the one you steer or stand on)."),
		[](APlayerController& Player, const TArray<FString>& Args)
		{
			if (ATBGameMode* GameMode = GetGameMode(Player, TEXT("tb.Muster")))
			{
				GameMode->MusterAboard(&Player);
			}
		});

	TBTestCommands::FAutoRegister CmdSpawnTarget(
		TEXT("tb.SpawnTarget"),
		TEXT("Spawn a target ship to the player's starboard. Optional argument: distance in metres (default from the game mode)."),
		[](APlayerController& Player, const TArray<FString>& Args)
		{
			if (ATBGameMode* GameMode = GetGameMode(Player, TEXT("tb.SpawnTarget")))
			{
				const float DistanceCm = Args.Num() > 0 ? FCString::Atof(*Args[0]) * 100.f : GameMode->DefaultSpawnTargetDistance;
				GameMode->SpawnTargetShip(&Player, DistanceCm);
			}
		});
}

ATBGameMode::ATBGameMode()
{
	// Blueprint children (BP_Ship_Sloop) can override these in a BP game mode later.
	DefaultPawnClass = ATBShip::StaticClass();
	PlayerControllerClass = ATBShipPlayerController::StaticClass();
	GameStateClass = ATBGameState::StaticClass();
	PlayerStateClass = ATBPlayerState::StaticClass();
}

void ATBGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	if (ATBPlayerState* State = NewPlayer ? NewPlayer->GetPlayerState<ATBPlayerState>() : nullptr; State && PlayerColors.Num() > 0)
	{
		// The first colour no one has yet, else round the palette.
		TSet<FLinearColor> Used;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			const ATBPlayerState* Other = It->Get() && It->Get() != NewPlayer ? It->Get()->GetPlayerState<ATBPlayerState>() : nullptr;
			if (Other)
			{
				Used.Add(Other->GetPlayerColor());
			}
		}
		const FLinearColor* Free = PlayerColors.FindByPredicate([&Used](const FLinearColor& C) { return !Used.Contains(C); });
		State->SetPlayerColor(Free ? *Free : PlayerColors[(GetNumPlayers() - 1) % PlayerColors.Num()]);
	}
	UE_LOG(LogTidebound, Log, TEXT("%s joined (%d players)."), *GetNameSafe(NewPlayer ? NewPlayer->PlayerState : nullptr), GetNumPlayers());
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

APawn* ATBGameMode::ToggleOnFoot(APlayerController* PC, const FString& Where)
{
	UWorld* World = GetWorld();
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
bool ATBGameMode::ToggleGrapple(APlayerController* Player)
{
	UWorld* World = GetWorld();
	APawn* Pawn = Player ? Player->GetPawn() : nullptr;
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

AActor* ATBGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	UWorld* World = GetWorld();
	TArray<APlayerStart*> Free;
	for (TActorIterator<APlayerStart> Start(World); Start; ++Start)
	{
		bool bClear = true;
		for (TActorIterator<APawn> Pawn(World); Pawn && bClear; ++Pawn)
		{
			bClear = FVector::DistSquared(Pawn->GetActorLocation(), Start->GetActorLocation()) > FMath::Square(PlayerStartClearance);
		}
		if (bClear)
		{
			Free.Add(*Start);
		}
	}
	if (Free.Num() > 0)
	{
		return Free[FMath::RandRange(0, Free.Num() - 1)];
	}
	return Super::ChoosePlayerStart_Implementation(Player);
}

int32 ATBGameMode::MusterAboard(APlayerController* Player)
{
	UWorld* World = GetWorld();
	APawn* Pawn = Player ? Player->GetPawn() : nullptr;
	ATBShip* Ship = Cast<ATBShip>(Pawn);
	if (const ATBCharacter* Own = Cast<ATBCharacter>(Pawn))
	{
		Ship = Own->GetCurrentShip();
	}
	UTBHelmComponent* Helm = Ship ? Ship->GetHelm() : nullptr;
	if (!World || !Helm || !Ship->IsAfloat())
	{
		UE_LOG(LogTidebound, Warning, TEXT("tb.Muster: you need to be at a helm or on a ship's deck."));
		return 0;
	}
	int32 Count = 0;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* Other = It->Get();
		if (!Other || Other == Player || !Other->GetPawn())
		{
			continue;
		}
		if (Cast<ATBShip>(Other->GetPawn()))
		{
			ToggleOnFoot(Other, FString()); // leave their own helm first
		}
		ATBCharacter* Character = Cast<ATBCharacter>(Other->GetPawn());
		if (!Character || Character->IsDead() || !Character->RespawnAboard(Ship))
		{
			continue;
		}
		// Then line them up fore and aft from OnFootDeckPoint (clear of the boom, which swings) so nobody stands in anybody else.
		const float HalfHeight = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const FVector Point = Ship->GetActorTransform().TransformPosition(FVector(OnFootDeckPoint.X + MusterSpacing * Count, OnFootDeckPoint.Y, 0.0));
		FVector Location;
		UPrimitiveComponent* Deck = nullptr;
		if (Ship->FindDeckPoint(Point, HalfHeight, Location, &Deck))
		{
			Character->SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
			if (Deck)
			{
				FMovementBaseInterfaceData DeckBase{TObjectPtr<UObject>(Deck)};
				Character->SetBase(&DeckBase);
			}
		}
		++Count;
		UE_LOG(LogTidebound, Log, TEXT("tb.Muster: %s aboard %s"), *Character->GetName(), *Ship->GetName());
	}
	return Count;
}

bool ATBGameMode::TeleportAboard(APlayerController* Player, bool bFreeHelmOnly)
{
	UWorld* World = GetWorld();
	ATBCharacter* Character = Player ? Cast<ATBCharacter>(Player->GetPawn()) : nullptr;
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
		if (It->IsAfloat() && DistSq < BestDistSq && !(bFreeHelmOnly && It->GetHelmsman()))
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

ATBShip* ATBGameMode::SpawnTargetShip(APlayerController* PlayerController, float DistanceCm)
{
	UWorld* World = GetWorld();
	const APawn* Player = PlayerController ? PlayerController->GetPawn() : nullptr;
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
