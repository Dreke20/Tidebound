#pragma once

#include "CoreMinimal.h"
#include "Interaction/TBInteractableComponent.h"
#include "TBAnchorComponent.generated.h"

class ATBShip;
class ATBIsland;
class UTBShipData;

/**
 * A ship's anchor at the bow (Phase 3 spec 7). Place it at the bow in each ship Blueprint.
 * - Up: "E Let go anchor" when the ship is slow enough and an island's sea bed is within AnchorMaxDepth below the bow;
 *   otherwise the prompt says why ("Too deep to anchor", "Too fast to anchor"). The anchor point is stored relative to
 *   the island it bit, so it moves with the island.
 * - Down: the ship swings on its rode (UTBShipMovementComponent). Weigh progress (0..1) is kept between holds and shared
 *   by every way of weighing: "Hold E Haul in anchor" here (ships without a capstan), the capstan, and T at the helm.
 */
UCLASS(ClassGroup = (Tidebound), meta = (BlueprintSpawnableComponent))
class TIDEBOUND_API UTBAnchorComponent : public UTBInteractableComponent
{
	GENERATED_BODY()

public:
	UTBAnchorComponent();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;

	virtual bool CanInteract(const ATBCharacter* Character) const override;
	virtual FText GetPrompt(const ATBCharacter* Character) const override;
	virtual bool Interact(ATBCharacter* Character) override;
	virtual float GetHoldTime(const ATBCharacter* Character) const override;
	virtual float GetHoldStartFraction(const ATBCharacter* Character) const override { return WeighProgress; }
	virtual void OnHoldProgress(ATBCharacter* Character, float Fraction) override;
	virtual bool IsBlocked(const ATBCharacter* Character) const override;

	// ---- Commands (authority) ----

	/** Let go the anchor. bForce skips the speed check (a raft built at the waterline starts anchored). */
	UFUNCTION(BlueprintCallable, Category = "Anchor")
	bool LetGoAnchor(bool bForce = false);

	/** Add to the weigh progress (a share of the whole job, 0..1); at 1 the anchor is up. */
	UFUNCTION(BlueprintCallable, Category = "Anchor")
	void AddWeighProgress(float Fraction);

	/** Raise progress to at least Fraction (holds report their progress so far); at 1 the anchor is up. */
	void SetWeighProgressAtLeast(float Fraction);

	/** Anchor up now (weighing done, or the ship respawned). */
	UFUNCTION(BlueprintCallable, Category = "Anchor")
	void StowAnchor();

	// ---- State ----

	UFUNCTION(BlueprintPure, Category = "Anchor")
	bool IsAnchored() const { return bAnchored; }

	/** 0..1 while being weighed (kept when weighing stops part way). */
	UFUNCTION(BlueprintPure, Category = "Anchor")
	float GetWeighProgress() const { return WeighProgress; }

	/** Where the anchor lies (world), following its island. */
	UFUNCTION(BlueprintPure, Category = "Anchor")
	FVector GetAnchorPoint() const;

	UFUNCTION(BlueprintPure, Category = "Anchor")
	ATBIsland* GetAnchorIsland() const { return Island.Get(); }

	/** RodeLength from the ship data (cm). */
	float GetRodeLength() const;

	/** "Anchored off Wreckfall". */
	FText GetAnchoredText() const;

	/** Why the anchor can't be let go now (empty if it can). OutPoint / OutIsland: where it would bite. */
	FText GetLetGoProblem(FVector* OutPoint = nullptr, ATBIsland** OutIsland = nullptr, bool bIgnoreSpeed = false) const;

	ATBShip* GetShip() const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anchor")
	FText LetGoPrompt;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anchor")
	FText HaulPrompt;

	/** Optional: a component on the ship showing the anchor stowed at the bow. It is hidden while the anchor is down. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anchor")
	FName StowedAnchorComponentName;

private:
	const UTBShipData* GetShipData() const;
	bool HasCapstan() const;

	UFUNCTION()
	void OnRep_Anchored();

	/** Shows the stowed anchor while the anchor is up (every machine). */
	void UpdateStowedAnchor();

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> StowedAnchor;

	// Replicated for the HUD, the prompts and the rode (Phase 4 T2); only the server writes them.
	UPROPERTY(ReplicatedUsing = OnRep_Anchored)
	bool bAnchored = false;

	UPROPERTY(Replicated)
	float WeighProgress = 0.f;

	UPROPERTY(Replicated)
	TWeakObjectPtr<ATBIsland> Island;

	UPROPERTY(Replicated)
	FVector AnchorLocal = FVector::ZeroVector; // island-local (or world, if the island is gone)
};
