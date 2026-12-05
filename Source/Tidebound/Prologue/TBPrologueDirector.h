#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TBPrologueData.h"
#include "TBPrologueDirector.generated.h"

class ATBCharacter;
class ATBIsland;
class ATBShip;

/**
 * Runs the prologue (Phase 3 spec 9) when the game mode has PrologueData (L_Wreckfall's BP_TBGameMode_Prologue):
 * - one objective at a time; each completes when its conditions are met, in order, for the local player;
 * - sinking islands hold still until TremorStartObjective, then a first tremor (with a line) and their own clock;
 * - the wake-up fade, and the end card when the last objective is done.
 * The HUD (UTBPrologueWidget) reads it. Console: tb.Objective <n> skips to objective n (1-based).
 */
UCLASS()
class TIDEBOUND_API UTBPrologueDirector : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	static UTBPrologueDirector* Get(const UObject* WorldContextObject);

	/** Skip to objective Index (0-based); conditions start over. Past the last = end. */
	UFUNCTION(BlueprintCallable, Category = "Prologue")
	void SetObjective(int32 Index);

	UFUNCTION(BlueprintPure, Category = "Prologue")
	bool IsRunning() const { return Data != nullptr; }

	/** 0-based; equals the objective count once ended. */
	UFUNCTION(BlueprintPure, Category = "Prologue")
	int32 GetObjectiveIndex() const { return ObjectiveIndex; }

	const UTBPrologueData* GetData() const { return Data; }

	/** The objective to show (the finished one for DoneShowTime, then the next), or null. bOutDone: show it ticked. */
	const FTBObjective* GetShownObjective(bool& bOutDone) const;

	/** A message line ("The island is sinking"), empty when none; and its age in seconds. */
	FText GetMessage(float& OutAge) const;

	UFUNCTION(BlueprintPure, Category = "Prologue")
	bool HasEnded() const { return bEnded; }

	/** Seconds since the end (for the card's fade). */
	float GetTimeSinceEnd() const;

	/** Time played (m:ss) and how you arrived, frozen at the end. */
	FText GetEndTimeText() const { return EndTimeText; }
	FText GetEndArrivalText() const { return EndArrivalText; }

	/** The local player's character, on foot or at a helm. */
	ATBCharacter* GetPlayerCharacter() const;

private:
	bool IsConditionMet(const FTBObjectiveCondition& Condition, const ATBCharacter& Character);
	ATBIsland* FindIsland(const UTBIslandData* IslandData) const;
	void SetTremorsActive(bool bActive);
	void UpdateTremors();
	void Complete();
	void ShowMessage(const FText& Text);

	UPROPERTY()
	TObjectPtr<const UTBPrologueData> Data;

	int32 ObjectiveIndex = 0;
	int32 ConditionIndex = 0;
	float StartTime = 0.f;
	bool bWokeUp = false;

	int32 DoneIndex = INDEX_NONE;
	float DoneTime = -1000.f;

	bool bTremorsStarted = false;
	float TremorStepStartTime = -1.f;

	FText Message;
	float MessageTime = -1000.f;

	bool bEnded = false;
	float EndTime = 0.f;
	FText EndTimeText;
	FText EndArrivalText;

	/** Resource nodes counted as gathered (kept if the node is destroyed). */
	TSet<TWeakObjectPtr<AActor>> GatheredNodes;
};
