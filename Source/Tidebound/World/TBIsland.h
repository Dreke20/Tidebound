#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TBIsland.generated.h"

class UStaticMeshComponent;
class UTBIslandData;

/**
 * An island (Phase 3 spec 1.1, 1.2): a movable mesh, not landscape, so it can drift and sink.
 * - Characters walk on it as a movement base, as they ride ships; camp pieces and props are attached to it.
 * - Ships ground on its shelf through their normal sweep.
 * - It never moves per frame. Drift: while no player is within DriftFreezeRadius, it jumps along the current every
 *   DriftStepInterval. Sinking (bSinks): a tremor every TremorInterval drops it SinkStep, with a camera shake and a rumble.
 * Ground is the root mesh; the Blueprint (BP_Island_*) adds more meshes under it. Only the authority moves islands.
 * Console: tb.SinkStep [cm], tb.DriftStep [steps].
 * Phase 4: islands move only on the server; each step is sent at once as replicated movement (always relevant), and
 * everything attached to the island, or standing on it, follows it on every machine. The tremor's rumble plays everywhere.
 */
UCLASS()
class TIDEBOUND_API ATBIsland : public AActor
{
	GENERATED_BODY()

public:
	ATBIsland();

	virtual void Tick(float DeltaSeconds) override;

	// ---- Commands (authority only) ----

	/** Drop the island DepthCm now, as a tremor (shake and rumble). DepthCm <= 0 uses SinkStep. Returns the drop made. */
	UFUNCTION(BlueprintCallable, Category = "Island")
	float Tremor(float DepthCm = 0.f);

	/** Start or stop the tremor clock (the prologue starts it at its tremor step). Restarts the interval. */
	UFUNCTION(BlueprintCallable, Category = "Island")
	void SetTremorsActive(bool bActive);

	UFUNCTION(BlueprintPure, Category = "Island")
	bool AreTremorsActive() const { return bTremorsActive; }

	/** Drift Steps steps along the current now, even if a player is near. Returns the distance moved, cm. */
	UFUNCTION(BlueprintCallable, Category = "Island")
	float DriftNow(int32 Steps = 1);

	// ---- State ----

	UFUNCTION(BlueprintPure, Category = "Island")
	const UTBIslandData* GetIslandData() const { return IslandData; }

	UFUNCTION(BlueprintPure, Category = "Island")
	FText GetDisplayName() const;

	/** Total sunk so far, cm. */
	UFUNCTION(BlueprintPure, Category = "Island")
	float GetSunkDepth() const { return SunkDepth; }

	/** True if a player is close enough to hold the island still, or has it in sight (UTBChartSubsystem). */
	UFUNCTION(BlueprintPure, Category = "Island")
	bool IsWatched() const;

	/** Tremors run on their own clock (a sinking island). The prologue turns this off until its tremor step. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Island")
	bool bTremorsActive = true;

	/** Log each drift step and tremor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Island|Debug")
	bool bLogSteps = true;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Island")
	TObjectPtr<UTBIslandData> IslandData;

	/** Ground and shallows shelf (greybox; mesh set in the Blueprint). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Island")
	TObjectPtr<UStaticMeshComponent> Ground;

private:
	/** The tremor's rumble, on every machine. */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastTremorSound();

	/** Move by Offset without a sweep (an island goes where the sea takes it); attached pieces and riders follow. */
	void Step(const FVector& Offset);

	float DriftTimer = 0.f;
	float TremorTimer = 0.f;
	float SunkDepth = 0.f;
};
