#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "TBPrologueData.generated.h"

class UTBResourceData;
class UTBIslandData;

/** What an objective waits for (Phase 3 spec 9). Checked each frame by UTBPrologueDirector for the local player. */
UENUM(BlueprintType)
enum class ETBObjectiveType : uint8
{
	/** Drunk at least Count times. */
	Drink,
	/** Carrying at least Count of Resource. */
	CarryResource,
	/** At least Count actors of ActorClass exist (a fire pit, a raft). */
	ActorExists,
	/** At least Count different resource nodes of ActorClass gathered from (salvage crates opened). */
	NodesGathered,
	/** Dry, and Warmth at least Value. */
	DryAndWarm,
	/** The tier-1 camp is established. */
	CampEstablished,
	/** Island is on the chart. */
	IslandCharted,
	/** At the helm of your home ship (of ActorClass, if set) with its anchor up. */
	HomeShipUnderWay,
	/** Your home ship is anchored off Island. */
	HomeShipAnchoredOff,
	/** Aboard your home ship, carrying at least Count food and Count2 drink (any resource that restores hunger / thirst). */
	CarryStores,
	/** You (or your home ship, if nearer) within Value cm of Island's nearest edge. */
	NearIsland,
};

USTRUCT(BlueprintType)
struct FTBObjectiveCondition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	ETBObjectiveType Type = ETBObjectiveType::Drink;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = "0"))
	int32 Count = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = "0"))
	int32 Count2 = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	float Value = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	TObjectPtr<UTBResourceData> Resource;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	TSubclassOf<AActor> ActorClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	TObjectPtr<UTBIslandData> Island;
};

/** One line of the objective list. Its conditions are met in order; each stays met once it has been. */
USTRUCT(BlueprintType)
struct FTBObjective
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FText Text;

	/** Smaller line under the objective (the spyglass key at the look-out step). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FText Hint;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	TArray<FTBObjectiveCondition> Conditions;
};

/**
 * The Wreckfall prologue (Phase 3 spec 9): objectives in order, the tremor schedule, the wake-up and the end card.
 * DA_Prologue, set on BP_TBGameMode_Prologue.
 */
UCLASS(BlueprintType)
class TIDEBOUND_API UTBPrologueData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prologue")
	TArray<FTBObjective> Objectives;

	/** Fade in from black when you wake. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prologue", meta = (ClampMin = "0", Units = "Seconds"))
	float WakeFadeTime = 3.f;

	/** A finished objective stays on screen, ticked, this long before the next one shows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prologue", meta = (ClampMin = "0", Units = "Seconds"))
	float DoneShowTime = 2.f;

	// ---- Tremors ----

	/** Sinking islands hold still until this objective (1-based) starts; then the first tremor comes after FirstTremorDelay. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tremors", meta = (ClampMin = "1"))
	int32 TremorStartObjective = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tremors", meta = (ClampMin = "0", Units = "Seconds"))
	float FirstTremorDelay = 20.f;

	/** Shown at the first tremor. After it, each island's own TremorInterval runs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tremors")
	FText FirstTremorText;

	/** How long a message line ("The island is sinking") stays. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prologue", meta = (ClampMin = "0", Units = "Seconds"))
	float MessageTime = 6.f;

	// ---- End card ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "End Card")
	FText EndTitle;

	/** {0} = time played (m:ss). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "End Card")
	FText EndTimeFormat;

	/** {0} = the home ship's ArrivalText ("on a raft"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "End Card")
	FText EndArrivalFormat;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "End Card", meta = (ClampMin = "0", Units = "Seconds"))
	float EndFadeTime = 2.f;

	/** The card stays this long, then fades and the game carries on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "End Card", meta = (ClampMin = "0", Units = "Seconds"))
	float EndHoldTime = 12.f;
};
