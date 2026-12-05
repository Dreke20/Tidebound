#include "Core/TBPlayerState.h"
#include "Core/TBGameMode.h"
#include "Characters/TBCharacter.h"
#include "Characters/TBCharacterData.h"
#include "Core/TBGameState.h"
#include "Core/TBPvP.h"
#include "Core/TBPvPSettings.h"
#include "Core/TBShipPlayerController.h"
#include "Ships/TBShip.h"
#include "Interaction/TBHelmComponent.h"
#include "Interaction/TBGrappleComponent.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Core/TBTestCommands.h"
#include "GameFramework/PlayerController.h"
#include "World/TBIsland.h"
#include "World/TBIslandData.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "Tidebound.h"

void ATBPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATBPlayerState, PlayerColor);
	DOREPLIFETIME(ATBPlayerState, FlagState);
	DOREPLIFETIME(ATBPlayerState, FlagChangeEndTime);
	DOREPLIFETIME_CONDITION(ATBPlayerState, ChartEntries, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ATBPlayerState, bHasCourse, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ATBPlayerState, CourseFrom, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ATBPlayerState, CourseTo, COND_OwnerOnly);
}

#define LOCTEXT_NAMESPACE "TBPlayerState"

namespace
{
	/** The character a player is (at a helm their pawn is the ship; the character stands at the wheel). */
	ATBCharacter* GetBody(const APlayerState* Player)
	{
		APawn* Pawn = Player ? Player->GetPawn() : nullptr;
		if (const ATBShip* Ship = Cast<ATBShip>(Pawn))
		{
			return Ship->GetHelmsman();
		}
		return Cast<ATBCharacter>(Pawn);
	}
}

namespace
{
	TBTestCommands::FAutoRegister CmdFlag(
		TEXT("tb.Flag"),
		TEXT("Test: `tb.Flag 1` / `tb.Flag 0` sets your PvP flag up or down at once (no timer, no combat lock), `tb.Flag 1 all` everyone's; `tb.Flag` presses the flag key."),
		[](APlayerController& Player, const TArray<FString>& Args)
		{
			ATBPlayerState* State = Player.GetPlayerState<ATBPlayerState>();
			if (!State)
			{
				return;
			}
			if (Args.Num() > 1 && Args[1] == TEXT("all"))
			{
				for (FConstPlayerControllerIterator It = Player.GetWorld()->GetPlayerControllerIterator(); It; ++It)
				{
					if (ATBPlayerState* Each = It->Get() ? It->Get()->GetPlayerState<ATBPlayerState>() : nullptr)
					{
						Each->SetFlagNow(FCString::Atoi(*Args[0]) != 0);
					}
				}
			}
			else if (Args.Num() > 0)
			{
				State->SetFlagNow(FCString::Atoi(*Args[0]) != 0);
			}
			else
			{
				State->ServerToggleFlag_Implementation();
			}
		});

	TBTestCommands::FAutoRegister CmdPvPCheck(
		TEXT("tb.PvPCheck"),
		TEXT("Test: log the flags, every ship's owner and crew, and what the PvP rules say about you shooting, grappling and taking each helm."),
		[](APlayerController& Player, const TArray<FString>& Args)
		{
			ATBPlayerState* State = Player.GetPlayerState<ATBPlayerState>();
			UWorld* World = Player.GetWorld();
			if (!State || !World)
			{
				return;
			}
			for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
			{
				if (const ATBPlayerState* Each = It->Get() ? It->Get()->GetPlayerState<ATBPlayerState>() : nullptr)
				{
					UE_LOG(LogTidebound, Log, TEXT("PvPCheck player %s flag %s (%.0f s left, lock %.0f s)"), *Each->GetPlayerName(),
						*UEnum::GetValueAsString(Each->GetFlagState()), Each->GetFlagSecondsLeft(), Each->GetCombatLockLeft());
				}
			}
			const ATBCharacter* Me = GetBody(State);
			static const TCHAR* HarmNames[] = { TEXT("Allowed"), TEXT("Friendly"), TEXT("Protected") };
			for (TActorIterator<ATBShip> It(World); It; ++It)
			{
				FText Why;
				const bool bHelm = Me ? It->MayTakeHelm(Me, &Why) : false;
				UE_LOG(LogTidebound, Log, TEXT("PvPCheck %s: ship %s owner %s [%s] AI %d -> harm %s, helm %s %s"), *State->GetPlayerName(), *It->GetName(),
					It->GetOwnerPlayer() ? *It->GetOwnerPlayer()->GetPlayerName() : TEXT("nobody"), *It->GetOwnerText(nullptr), It->IsAISailed() ? 1 : 0,
					HarmNames[static_cast<int32>(TBPvP::CheckShip(State, *It))], bHelm ? TEXT("yes") : TEXT("no"), *Why.ToString());
			}
			// The grapple points of the ship you stand on or steer: what they would throw at, and whether the flags allow it.
			if (const ATBShip* MyShip = TBPvP::GetShipUnder(Me))
			{
				for (const ETBBroadsideSide Side : { ETBBroadsideSide::Port, ETBBroadsideSide::Starboard })
				{
					const UTBGrappleComponent* Grapple = MyShip->GetGrapple(Side);
					const ATBShip* Target = Grapple ? Grapple->FindGrappleTarget() : nullptr;
					if (Grapple && Target)
					{
						UE_LOG(LogTidebound, Log, TEXT("PvPCheck %s: grapple %s -> %s blocked %d prompt \"%s\""), *State->GetPlayerName(), *Grapple->GetName(),
							*Target->GetName(), Grapple->IsBlocked(Me) ? 1 : 0, *Grapple->GetPrompt(Me).ToString());
					}
				}
			}
		});

	TBTestCommands::FAutoRegister CmdTakeHelm(
		TEXT("tb.TakeHelm"),
		TEXT("Test: on foot, use the helm of the nearest ship as if pressing E at it (the ownership and flag rules apply; reach doesn't)."),
		[](APlayerController& Player, const TArray<FString>& Args)
		{
			ATBPlayerState* State = Player.GetPlayerState<ATBPlayerState>();
			ATBCharacter* Me = Cast<ATBCharacter>(Player.GetPawn());
			UWorld* World = Player.GetWorld();
			if (!State || !Me || !World)
			{
				return;
			}
			ATBShip* Best = nullptr;
			double BestDist = TNumericLimits<double>::Max();
			for (TActorIterator<ATBShip> It(World); It; ++It)
			{
				const double D = FVector::DistSquared(It->GetActorLocation(), Me->GetActorLocation());
				if (It->GetHelm() && D < BestDist)
				{
					Best = *It;
					BestDist = D;
				}
			}
			UTBHelmComponent* Helm = Best ? Best->GetHelm() : nullptr;
			if (!Helm)
			{
				return;
			}
			const bool bCan = Helm->CanInteract(Me);
			const bool bBlocked = Helm->IsBlocked(Me);
			const FString Prompt = Helm->GetPrompt(Me).ToString();
			const bool bTook = Helm->Interact(Me);
			UE_LOG(LogTidebound, Log, TEXT("tb.TakeHelm %s at %s: can %d blocked %d prompt \"%s\" -> %s"), *State->GetPlayerName(), *Best->GetName(),
				bCan ? 1 : 0, bBlocked ? 1 : 0, *Prompt, bTook ? TEXT("took it") : TEXT("refused"));
		});

	TBTestCommands::FAutoRegister CmdCrew(
		TEXT("tb.Crew"),
		TEXT("Test: the crew key on the nearest other player (no aiming; the range still applies)."),
		[](APlayerController& Player, const TArray<FString>& Args)
		{
			ATBPlayerState* State = Player.GetPlayerState<ATBPlayerState>();
			const ATBCharacter* Me = GetBody(State);
			UWorld* World = Player.GetWorld();
			if (!State || !Me || !World)
			{
				return;
			}
			ATBPlayerState* Best = nullptr;
			double BestDist = TNumericLimits<double>::Max();
			for (TActorIterator<ATBCharacter> It(World); It; ++It)
			{
				ATBPlayerState* Other = TBPvP::GetCharacterPlayer(*It);
				const double D = FVector::DistSquared(It->GetActorLocation(), Me->GetActorLocation());
				if (Other && Other != State && D < BestDist)
				{
					Best = Other;
					BestDist = D;
				}
			}
			State->ServerToggleCrew_Implementation(Best);
		});
}

// ---- PvP flag ----

float ATBPlayerState::GetFlagSecondsLeft() const
{
	if (FlagState != ETBFlagState::Raising && FlagState != ETBFlagState::Lowering)
	{
		return 0.f;
	}
	return FMath::Max(0.f, static_cast<float>(FlagChangeEndTime - ATBGameState::GetSyncedTime(this)));
}

float ATBPlayerState::GetCombatLockLeft() const
{
	const UWorld* World = GetWorld();
	const float Lock = GetDefault<UTBPvPSettings>()->FlagCombatLock;
	return World ? FMath::Max(0.f, static_cast<float>(LastCombatTime + Lock - World->GetTimeSeconds())) : 0.f;
}

void ATBPlayerState::NoteCombat()
{
	if (HasAuthority() && GetWorld())
	{
		LastCombatTime = GetWorld()->GetTimeSeconds();
	}
}

bool ATBPlayerState::ToggleFlag(FText* OutWhy)
{
	UWorld* World = GetWorld();
	if (!HasAuthority() || !World)
	{
		return false;
	}
	const UTBPvPSettings* Settings = GetDefault<UTBPvPSettings>();
	ETBFlagState Next = FlagState;
	float Time = 0.f;
	switch (FlagState)
	{
	case ETBFlagState::Down:
		Next = ETBFlagState::Raising;
		Time = Settings->FlagRaiseTime;
		break;
	case ETBFlagState::Raising:
		Next = ETBFlagState::Down; // changed your mind: it comes back down at once
		break;
	case ETBFlagState::Up:
		if (GetCombatLockLeft() > 0.f)
		{
			if (OutWhy)
			{
				*OutWhy = LOCTEXT("CombatLock", "Can't strike your colours in a fight");
			}
			return false;
		}
		Next = ETBFlagState::Lowering;
		Time = Settings->FlagLowerTime;
		break;
	case ETBFlagState::Lowering:
		Next = ETBFlagState::Up; // keep flying them
		break;
	}
	World->GetTimerManager().ClearTimer(FlagTimer);
	FlagState = Next;
	FlagChangeEndTime = ATBGameState::GetSyncedTime(this) + Time;
	if (Next == ETBFlagState::Raising || Next == ETBFlagState::Lowering)
	{
		if (Time > 0.f)
		{
			World->GetTimerManager().SetTimer(FlagTimer, this, &ATBPlayerState::FinishFlagChange, Time, false);
		}
		else
		{
			FinishFlagChange();
		}
	}
	UE_LOG(LogTidebound, Log, TEXT("%s flag: %s"), *GetPlayerName(), *UEnum::GetValueAsString(FlagState));
	ForceNetUpdate();
	return true;
}

void ATBPlayerState::FinishFlagChange()
{
	if (!HasAuthority())
	{
		return;
	}
	if (FlagState == ETBFlagState::Raising)
	{
		FlagState = ETBFlagState::Up;
		Notify(LOCTEXT("Raised", "Your colours fly: you can fight other flagged players"));
	}
	else if (FlagState == ETBFlagState::Lowering)
	{
		FlagState = ETBFlagState::Down;
		Notify(LOCTEXT("Lowered", "Colours struck: other players can't harm you"));
	}
	UE_LOG(LogTidebound, Log, TEXT("%s flag: %s"), *GetPlayerName(), *UEnum::GetValueAsString(FlagState));
	ForceNetUpdate();
}

void ATBPlayerState::SetFlagNow(bool bUp)
{
	if (HasAuthority())
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(FlagTimer);
		}
		FlagState = bUp ? ETBFlagState::Up : ETBFlagState::Down;
		ForceNetUpdate();
	}
}

void ATBPlayerState::ServerToggleFlag_Implementation()
{
	FText Why;
	if (!ToggleFlag(&Why) && !Why.IsEmpty())
	{
		Notify(Why);
	}
}

void ATBPlayerState::RequestToggleFlag()
{
	if (HasAuthority())
	{
		ServerToggleFlag_Implementation();
	}
	else
	{
		ServerToggleFlag();
	}
}

void ATBPlayerState::Notify(const FText& Text) const
{
	if (ATBShipPlayerController* PC = Cast<ATBShipPlayerController>(GetOwningController()))
	{
		PC->ClientNotice(Text);
	}
}

// ---- Crew ----

bool ATBPlayerState::ToggleCrew(ATBPlayerState* Target, FText* OutWhy)
{
	auto Fail = [OutWhy](const FText& Why)
	{
		if (OutWhy)
		{
			*OutWhy = Why;
		}
		return false;
	};
	UWorld* World = GetWorld();
	const ATBCharacter* Me = GetBody(this);
	const ATBCharacter* Them = GetBody(Target);
	if (!HasAuthority() || !World || !Me || !Them || Target == this)
	{
		return false;
	}
	const float Range = GetDefault<UTBPvPSettings>()->AddCrewRange + 200.f; // ships are drawn slightly behind on clients
	if (FVector::Dist(Me->GetActorLocation(), Them->GetActorLocation()) > Range)
	{
		return Fail(LOCTEXT("TooFar", "Too far away to sign on"));
	}

	// Your ship: the one you stand on if it is yours, else the nearest you own.
	ATBShip* Ship = TBPvP::GetShipUnder(Me);
	if (!Ship || Ship->GetOwnerPlayer() != this)
	{
		Ship = nullptr;
		double Best = TNumericLimits<double>::Max();
		for (TActorIterator<ATBShip> It(World); It; ++It)
		{
			const double D = FVector::DistSquared(It->GetActorLocation(), Me->GetActorLocation());
			if (It->GetOwnerPlayer() == this && D < Best)
			{
				Ship = *It;
				Best = D;
			}
		}
	}
	if (!Ship)
	{
		return Fail(LOCTEXT("NoShip", "You have no ship to crew"));
	}

	const FText ShipName = Ship->GetShipDisplayName();
	const FText TheirName = FText::FromString(Target->GetPlayerName());
	const FText MyName = FText::FromString(GetPlayerName());
	if (Ship->IsCrew(Target))
	{
		Ship->RemoveCrew(Target);
		Notify(FText::Format(LOCTEXT("Removed", "{0} is no longer crew on your {1}"), TheirName, ShipName));
		Target->Notify(FText::Format(LOCTEXT("YouRemoved", "You are no longer crew on {0}'s {1}"), MyName, ShipName));
	}
	else
	{
		Ship->AddCrew(Target);
		Notify(FText::Format(LOCTEXT("Added", "{0} signs on as crew of your {1}"), TheirName, ShipName));
		Target->Notify(FText::Format(LOCTEXT("YouAdded", "You are crew on {0}'s {1}"), MyName, ShipName));
	}
	return true;
}

void ATBPlayerState::ServerToggleCrew_Implementation(ATBPlayerState* Target)
{
	FText Why;
	if (!ToggleCrew(Target, &Why) && !Why.IsEmpty())
	{
		Notify(Why);
	}
}

void ATBPlayerState::RequestToggleCrew(ATBPlayerState* Target)
{
	if (HasAuthority())
	{
		ServerToggleCrew_Implementation(Target);
	}
	else
	{
		ServerToggleCrew(Target);
	}
}

#undef LOCTEXT_NAMESPACE

// ---- Chart ----

const FTBChartEntry* ATBPlayerState::FindChartEntry(const ATBIsland* Island) const
{
	return Island ? ChartEntries.FindByPredicate([Island](const FTBChartEntry& E) { return E.Island.Get() == Island; }) : nullptr;
}

bool ATBPlayerState::RecordSighting(ATBIsland* Island)
{
	UWorld* World = GetWorld();
	if (!HasAuthority() || !Island || !World)
	{
		return false;
	}
	if (UTBChartSubsystem* Chart = World->GetSubsystem<UTBChartSubsystem>())
	{
		Chart->MarkInSight(Island); // held still while anyone watches it
	}
	FVector Origin, Extent;
	Island->GetActorBounds(/*bOnlyCollidingComponents*/ true, Origin, Extent);
	FTBChartEntry* Entry = ChartEntries.FindByPredicate([Island](const FTBChartEntry& E) { return E.Island.Get() == Island; });
	const bool bNew = Entry == nullptr;
	if (bNew)
	{
		Entry = &ChartEntries.AddDefaulted_GetRef();
		Entry->Island = Island;
		Entry->Name = Island->GetDisplayName();
		UE_LOG(LogTidebound, Log, TEXT("%s charted %s at %s"), *GetPlayerName(), *Entry->Name.ToString(), *Origin.ToCompactString());
	}
	else if (Entry->Location.Equals(Origin, 1.f) && World->GetTimeSeconds() - Entry->SeenTime < 10.f)
	{
		return false; // nothing new to send
	}
	Entry->Location = Origin;
	Entry->HalfSize = FVector2D(Extent.X, Extent.Y);
	Entry->SeenTime = World->GetTimeSeconds(); // the server's clock: clients compare it with the synced time
	ForceNetUpdate();
	return bNew;
}

void ATBPlayerState::ForgetChart()
{
	if (HasAuthority())
	{
		ChartEntries.Reset();
		ClearCourse();
	}
}

void ATBPlayerState::SetCourse(const FVector& From, const FVector& To)
{
	if (HasAuthority() && FVector::DistSquared2D(From, To) >= 1.f)
	{
		CourseFrom = From;
		CourseTo = To;
		bHasCourse = true;
		ForceNetUpdate();
	}
}

void ATBPlayerState::ClearCourse()
{
	if (HasAuthority())
	{
		bHasCourse = false;
		ForceNetUpdate();
	}
}

void ATBPlayerState::ServerReportSighting_Implementation(ATBIsland* Island)
{
	const ATBCharacter* Char = Cast<ATBCharacter>(GetPawn());
	const UTBIslandData* Data = Island ? Island->GetIslandData() : nullptr;
	if (!Char || !Data)
	{
		return;
	}
	FVector Origin, Extent;
	Island->GetActorBounds(true, Origin, Extent);
	const FVector Eye = Char->GetActorLocation();
	const float DX = FMath::Max(FMath::Abs(Eye.X - Origin.X) - Extent.X, 0.f);
	const float DY = FMath::Max(FMath::Abs(Eye.Y - Origin.Y) - Extent.Y, 0.f);
	const UTBCharacterData* CharData = Char->GetCharacterData();
	const float Range = FMath::Max(Data->SightRange, CharData ? CharData->SpyglassRange : 0.f) + SightingReportSlack;
	if (DX * DX + DY * DY > Range * Range)
	{
		UE_LOG(LogTidebound, Warning, TEXT("%s reported sighting %s from too far; ignored."), *GetPlayerName(), *Island->GetName());
		return;
	}
	RecordSighting(Island);
}

void ATBPlayerState::ServerSetCourse_Implementation(FVector_NetQuantize From, FVector_NetQuantize To)
{
	SetCourse(From, To);
}

void ATBPlayerState::ServerClearCourse_Implementation()
{
	ClearCourse();
}

void ATBPlayerState::SetPlayerColor(const FLinearColor& Color)
{
	if (HasAuthority())
	{
		PlayerColor = Color;
		ForceNetUpdate();
	}
}

void ATBPlayerState::OnDeactivated()
{
	const ATBGameMode* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode<ATBGameMode>() : nullptr;
	if (GameMode && GameMode->IsAway(this))
	{
		SetIsInactive(true);
		SetOwner(nullptr);
		return;
	}
	Super::OnDeactivated();
}

void ATBPlayerState::CopyProperties(APlayerState* PlayerState)
{
	Super::CopyProperties(PlayerState);
	if (ATBPlayerState* Other = Cast<ATBPlayerState>(PlayerState))
	{
		Other->PlayerColor = PlayerColor;
		Other->ChartEntries = ChartEntries;
		Other->bHasCourse = bHasCourse;
		Other->CourseFrom = CourseFrom;
		Other->CourseTo = CourseTo;
	}
}
