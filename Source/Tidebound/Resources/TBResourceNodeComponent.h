#pragma once

#include "CoreMinimal.h"
#include "Interaction/TBInteractableComponent.h"
#include "Resources/TBResourceData.h"
#include "TBResourceNodeComponent.generated.h"

class UTBResourceNodeComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTBGatheredEvent, UTBResourceNodeComponent*, Node, ATBCharacter*, Character);

/**
 * Something to gather or salvage (Phase 3 spec 4.2): "Hold E  Gather driftwood (+2 Wood)".
 * - Each gather (a hold of the character's GatherTime, or HoldTime if set) gives Yield to the character's inventory
 *   and uses a charge.
 * - With RegrowTime > 0 a charge comes back every RegrowTime (driftwood, shellfish, fruit). With 0 it never does
 *   (salvage crates, the death satchel).
 * - Empty: the owning actor is hidden (and has no collision) until a charge regrows, or destroyed if
 *   bDestroyOwnerWhenEmpty.
 */
UCLASS(ClassGroup = (Tidebound), meta = (BlueprintSpawnableComponent))
class TIDEBOUND_API UTBResourceNodeComponent : public UTBInteractableComponent
{
	GENERATED_BODY()

public:
	UTBResourceNodeComponent();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	virtual bool CanInteract(const ATBCharacter* Character) const override;
	virtual FText GetPrompt(const ATBCharacter* Character) const override;
	virtual float GetHoldTime(const ATBCharacter* Character) const override;

	/** Command (authority): gather once into Character's inventory. */
	virtual bool Interact(ATBCharacter* Character) override;

	UFUNCTION(BlueprintPure, Category = "Resource Node")
	int32 GetCharges() const { return Charges; }

	/** Gathered from at least once (a salvage crate opened). */
	UFUNCTION(BlueprintPure, Category = "Resource Node")
	bool WasEverGathered() const { return bEverGathered; }

	/** Authority: replace what one gather gives (the death satchel fills itself this way). */
	void SetYield(const TArray<FTBResourceAmount>& NewYield) { Yield = NewYield; }

	UPROPERTY(BlueprintAssignable, Category = "Resource Node")
	FTBGatheredEvent OnGathered;

	/** Given per gather. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Resource Node")
	TArray<FTBResourceAmount> Yield;

	/** Prompt verb: "Gather", "Salvage", "Pick", "Open". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resource Node")
	FText Verb;

	/** Prompt object: "driftwood", "the crate". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resource Node")
	FText NodeName;

	/** Show the yield in the prompt ("(+2 Wood)"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resource Node")
	bool bShowYield = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resource Node", meta = (ClampMin = "1"))
	int32 MaxCharges = 3;

	/** Seconds for one charge to come back. 0 = never (salvage). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resource Node", meta = (ClampMin = "0", Units = "Seconds"))
	float RegrowTime = 0.f;

	/** Empty and never regrowing: destroy the owner instead of hiding it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resource Node")
	bool bDestroyOwnerWhenEmpty = false;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void Regrow();
	void SetOwnerShown(bool bShown);

	/** Client: show or hide the node as its charges come and go (hidden replicates; collision doesn't). */
	UFUNCTION()
	void OnRep_Charges();

	UPROPERTY(ReplicatedUsing = OnRep_Charges)
	int32 Charges = 0;
	bool bEverGathered = false;
	FTimerHandle RegrowTimer;
};
