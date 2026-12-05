#include "Prologue/TBPrologueDirector.h"
#include "Engine/Engine.h"
#include "Core/TBGameMode.h"
#include "Characters/TBCharacter.h"
#include "Ships/TBShip.h"
#include "Ships/TBShipData.h"
#include "Interaction/TBAnchorComponent.h"
#include "Resources/TBInventoryComponent.h"
#include "Resources/TBResourceData.h"
#include "Resources/TBResourceNode.h"
#include "Resources/TBResourceNodeComponent.h"
#include "Survival/TBVitalsComponent.h"
#include "Building/TBBuildComponent.h"
#include "Building/TBCampPiece.h"
#include "World/TBIsland.h"
#include "World/TBIslandData.h"
#include "World/TBChartSubsystem.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Tidebound.h"

#define LOCTEXT_NAMESPACE "TBPrologue"

namespace TBPrologueDebug
{
	static void ObjectiveCommand(const TArray<FString>& Args, UWorld* World)
	{
		UTBPrologueDirector* Director = World ? World->GetSubsystem<UTBPrologueDirector>() : nullptr;
		if (!Director || !Director->IsRunning())
		{
			UE_LOG(LogTidebound, Warning, TEXT("tb.Objective: no prologue in this level."));
			return;
		}
		const int32 N = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : Director->GetObjectiveIndex() + 2;
		Director->SetObjective(FMath::Max(1, N) - 1);
	}

	FAutoConsoleCommandWithWorldAndArgs CmdObjective(
		TEXT("tb.Objective"),
		TEXT("Test: skip to prologue objective <n> (1-based; no argument = the next one; past the last = the end card)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ObjectiveCommand),
		ECVF_Cheat);
}

UTBPrologueDirector* UTBPrologueDirector::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UTBPrologueDirector>() : nullptr;
}

TStatId UTBPrologueDirector::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UTBPrologueDirector, STATGROUP_Tickables);
}

void UTBPrologueDirector::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	// The prologue is single-player (Phase 4 spec 1.8): it runs only in standalone play.
	const ATBGameMode* GameMode = InWorld.GetAuthGameMode<ATBGameMode>();
	Data = GameMode && InWorld.GetNetMode() == NM_Standalone ? GameMode->PrologueData.Get() : nullptr;
	if (!Data)
	{
		return;
	}
	StartTime = InWorld.GetTimeSeconds();
	SetTremorsActive(false);
	UE_LOG(LogTidebound, Log, TEXT("Prologue %s: %d objectives"), *Data->GetName(), Data->Objectives.Num());
}

ATBCharacter* UTBPrologueDirector::GetPlayerCharacter() const
{
	const APlayerController* PC = GetWorld() && GEngine ? GEngine->GetFirstLocalPlayerController(GetWorld()) : nullptr;
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (ATBCharacter* Character = Cast<ATBCharacter>(Pawn))
	{
		return Character;
	}
	const ATBShip* Ship = Cast<ATBShip>(Pawn);
	return Ship ? Ship->GetHelmsman() : nullptr;
}

ATBIsland* UTBPrologueDirector::FindIsland(const UTBIslandData* IslandData) const
{
	for (TActorIterator<ATBIsland> It(GetWorld()); It && IslandData; ++It)
	{
		if (It->GetIslandData() == IslandData)
		{
			return *It;
		}
	}
	return nullptr;
}

void UTBPrologueDirector::SetTremorsActive(bool bActive)
{
	for (TActorIterator<ATBIsland> It(GetWorld()); It; ++It)
	{
		if (It->GetIslandData() && It->GetIslandData()->bSinks)
		{
			It->SetTremorsActive(bActive);
		}
	}
}

void UTBPrologueDirector::ShowMessage(const FText& Text)
{
	Message = Text;
	MessageTime = GetWorld()->GetTimeSeconds();
}

FText UTBPrologueDirector::GetMessage(float& OutAge) const
{
	OutAge = GetWorld() ? GetWorld()->GetTimeSeconds() - MessageTime : 0.f;
	return Data && OutAge <= Data->MessageTime ? Message : FText::GetEmpty();
}

const FTBObjective* UTBPrologueDirector::GetShownObjective(bool& bOutDone) const
{
	bOutDone = false;
	if (!Data || !GetWorld())
	{
		return nullptr;
	}
	if (Data->Objectives.IsValidIndex(DoneIndex) && GetWorld()->GetTimeSeconds() - DoneTime < Data->DoneShowTime)
	{
		bOutDone = true;
		return &Data->Objectives[DoneIndex];
	}
	return !bEnded && Data->Objectives.IsValidIndex(ObjectiveIndex) ? &Data->Objectives[ObjectiveIndex] : nullptr;
}

float UTBPrologueDirector::GetTimeSinceEnd() const
{
	return bEnded && GetWorld() ? GetWorld()->GetTimeSeconds() - EndTime : -1.f;
}

void UTBPrologueDirector::SetObjective(int32 Index)
{
	if (!Data)
	{
		return;
	}
	bEnded = false;
	DoneIndex = INDEX_NONE;
	ObjectiveIndex = FMath::Clamp(Index, 0, Data->Objectives.Num());
	ConditionIndex = 0;
	UE_LOG(LogTidebound, Log, TEXT("Prologue: objective %d"), ObjectiveIndex + 1);
	if (ObjectiveIndex >= Data->Objectives.Num())
	{
		ObjectiveIndex = Data->Objectives.Num() - 1;
		Complete();
	}
}

void UTBPrologueDirector::Complete()
{
	UWorld* World = GetWorld();
	const float Now = World->GetTimeSeconds();
	DoneIndex = ObjectiveIndex;
	DoneTime = Now;
	UE_LOG(LogTidebound, Log, TEXT("Prologue: objective %d done (%s)"), ObjectiveIndex + 1,
		Data->Objectives.IsValidIndex(ObjectiveIndex) ? *Data->Objectives[ObjectiveIndex].Text.ToString() : TEXT(""));
	++ObjectiveIndex;
	ConditionIndex = 0;
	if (ObjectiveIndex < Data->Objectives.Num())
	{
		return;
	}

	// The end card: time played and the ship you arrived in.
	bEnded = true;
	EndTime = Now;
	const int32 Seconds = FMath::FloorToInt(Now - StartTime);
	EndTimeText = FText::Format(Data->EndTimeFormat, FText::FromString(FString::Printf(TEXT("%d:%02d"), Seconds / 60, Seconds % 60)));
	const ATBCharacter* Character = GetPlayerCharacter();
	const ATBShip* Home = Character ? Character->GetHomeShip() : nullptr;
	const UTBShipData* ShipData = Home ? Home->GetShipData() : nullptr;
	FText Arrival = ShipData && !ShipData->ArrivalText.IsEmpty() ? ShipData->ArrivalText
		: (Home ? FText::Format(LOCTEXT("Aboard", "aboard the {0}"), Home->GetShipDisplayName()) : LOCTEXT("Swam", "by swimming"));
	EndArrivalText = FText::Format(Data->EndArrivalFormat, Arrival);
	UE_LOG(LogTidebound, Log, TEXT("Prologue ended: %s, %s"), *EndTimeText.ToString(), *EndArrivalText.ToString());
}

void UTBPrologueDirector::UpdateTremors()
{
	if (bTremorsStarted || ObjectiveIndex + 1 < Data->TremorStartObjective)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (TremorStepStartTime < 0.f)
	{
		TremorStepStartTime = Now;
	}
	if (Now - TremorStepStartTime < Data->FirstTremorDelay)
	{
		return;
	}
	bTremorsStarted = true;
	for (TActorIterator<ATBIsland> It(GetWorld()); It; ++It)
	{
		if (It->GetIslandData() && It->GetIslandData()->bSinks)
		{
			It->Tremor(0.f);
			It->SetTremorsActive(true); // from here, the island's own TremorInterval
		}
	}
	ShowMessage(Data->FirstTremorText);
}

void UTBPrologueDirector::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UWorld* World = GetWorld();
	if (!Data || !World || World->GetNetMode() == NM_Client)
	{
		return;
	}
	ATBCharacter* Character = GetPlayerCharacter();
	if (!Character)
	{
		return;
	}
	if (!bWokeUp)
	{
		bWokeUp = true;
		StartTime = World->GetTimeSeconds();
		if (APlayerController* PC = GEngine ? GEngine->GetFirstLocalPlayerController(World) : nullptr; PC && PC->PlayerCameraManager && Data->WakeFadeTime > 0.f)
		{
			PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, Data->WakeFadeTime, FLinearColor::Black, false, false);
		}
	}
	UpdateTremors();
	if (bEnded || !Data->Objectives.IsValidIndex(ObjectiveIndex))
	{
		return;
	}
	const FTBObjective& Objective = Data->Objectives[ObjectiveIndex];
	while (Objective.Conditions.IsValidIndex(ConditionIndex) && IsConditionMet(Objective.Conditions[ConditionIndex], *Character))
	{
		++ConditionIndex; // met once is met: the next one is checked from here
	}
	if (ConditionIndex >= Objective.Conditions.Num())
	{
		Complete();
	}
}

namespace
{
	/** 2D distance from Point to the island's bounds. */
	float EdgeDistance(const ATBIsland& Island, const FVector& Point)
	{
		FVector Origin, Extent;
		Island.GetActorBounds(true, Origin, Extent);
		const FBox2D Box(FVector2D(Origin - Extent), FVector2D(Origin + Extent));
		return FMath::Sqrt(Box.ComputeSquaredDistanceToPoint(FVector2D(Point)));
	}
}

bool UTBPrologueDirector::IsConditionMet(const FTBObjectiveCondition& C, const ATBCharacter& Character)
{
	UWorld* World = GetWorld();
	const UTBInventoryComponent* Inventory = Character.GetInventory();
	const UTBVitalsComponent* Vitals = Character.GetVitals();
	ATBShip* Home = Character.GetHomeShip();
	switch (C.Type)
	{
	case ETBObjectiveType::Drink:
		return Vitals && Vitals->GetDrinkCount() >= C.Count;

	case ETBObjectiveType::CarryResource:
		return Inventory && C.Resource && Inventory->GetCount(C.Resource) >= C.Count;

	case ETBObjectiveType::ActorExists:
	{
		int32 Found = 0;
		for (TActorIterator<AActor> It(World, C.ActorClass ? C.ActorClass.Get() : AActor::StaticClass()); It && C.ActorClass; ++It)
		{
			Found += IsValid(*It) ? 1 : 0;
		}
		return C.ActorClass && Found >= FMath::Max(1, C.Count);
	}

	case ETBObjectiveType::NodesGathered:
	{
		for (TActorIterator<ATBResourceNode> It(World); It; ++It)
		{
			if ((!C.ActorClass || It->IsA(C.ActorClass)) && It->GetNode() && It->GetNode()->WasEverGathered())
			{
				GatheredNodes.Add(*It);
			}
		}
		int32 Found = 0;
		for (const TWeakObjectPtr<AActor>& Node : GatheredNodes)
		{
			// A node destroyed when emptied still counts (it was gathered); its class can't be checked then.
			Found += (!Node.IsValid() || !C.ActorClass || Node->IsA(C.ActorClass)) ? 1 : 0;
		}
		return Found >= C.Count;
	}

	case ETBObjectiveType::DryAndWarm:
		return Vitals && !Vitals->IsWet() && Vitals->GetWarmth() >= C.Value;

	case ETBObjectiveType::CampEstablished:
		return (Character.GetBuild() && Character.GetBuild()->IsCampEstablished()) || ATBCampPiece::FindTier1Camp(World);

	case ETBObjectiveType::IslandCharted:
	{
		const UTBChartSubsystem* Chart = UTBChartSubsystem::Get(World);
		return Chart && Chart->IsCharted(FindIsland(C.Island));
	}

	case ETBObjectiveType::HomeShipUnderWay:
		return Home && (!C.ActorClass || Home->IsA(C.ActorClass)) && Character.IsAtHelm() && !Home->IsAnchored();

	case ETBObjectiveType::HomeShipAnchoredOff:
	{
		const UTBAnchorComponent* Anchor = Home ? Home->GetAnchor() : nullptr;
		const ATBIsland* Island = FindIsland(C.Island);
		return Anchor && Anchor->IsAnchored() && Island && Anchor->GetAnchorIsland() == Island;
	}

	case ETBObjectiveType::CarryStores:
	{
		if (!Home || !Inventory || (Character.GetCurrentShip() != Home && !Character.IsAtHelm()))
		{
			return false;
		}
		int32 Food = 0, Drink = 0;
		for (const TPair<TObjectPtr<UTBResourceData>, int32>& Pair : Inventory->GetCounts())
		{
			Food += Pair.Key && Pair.Key->HungerRestore > 0.f ? Pair.Value : 0;
			Drink += Pair.Key && Pair.Key->ThirstRestore > 0.f ? Pair.Value : 0;
		}
		return Food >= C.Count && Drink >= C.Count2;
	}

	case ETBObjectiveType::NearIsland:
	{
		const ATBIsland* Island = FindIsland(C.Island);
		if (!Island)
		{
			return false;
		}
		const float Mine = EdgeDistance(*Island, Character.GetActorLocation());
		const float Ships = Home ? EdgeDistance(*Island, Home->GetActorLocation()) : UE_BIG_NUMBER;
		return FMath::Min(Mine, Ships) <= C.Value;
	}
	}
	return false;
}

#undef LOCTEXT_NAMESPACE
