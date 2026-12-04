#pragma once

#include "CoreMinimal.h"
#include "Interaction/TBInteractableComponent.h"
#include "TBCapstanComponent.generated.h"

class UTBAnchorComponent;

/**
 * A capstan (Phase 3 spec 7): "Hold E Weigh anchor", CapstanWeighScale times the hand-hauling time. Added in the Blueprint
 * of ships that have one (BP_Ship_Sloop, BP_Ship_Target; not the raft). Its ship's anchor is then weighed here, not at the bow.
 */
UCLASS(ClassGroup = (Tidebound), meta = (BlueprintSpawnableComponent))
class TIDEBOUND_API UTBCapstanComponent : public UTBInteractableComponent
{
	GENERATED_BODY()

public:
	UTBCapstanComponent();

	virtual bool CanInteract(const ATBCharacter* Character) const override;
	virtual FText GetPrompt(const ATBCharacter* Character) const override;
	virtual bool Interact(ATBCharacter* Character) override;
	virtual float GetHoldTime(const ATBCharacter* Character) const override;
	virtual float GetHoldStartFraction(const ATBCharacter* Character) const override;
	virtual void OnHoldProgress(ATBCharacter* Character, float Fraction) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Capstan")
	FText WeighPrompt;

private:
	UTBAnchorComponent* GetAnchor() const;
};
