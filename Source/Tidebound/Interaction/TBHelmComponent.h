#pragma once

#include "CoreMinimal.h"
#include "Interaction/TBInteractableComponent.h"
#include "TBHelmComponent.generated.h"

class ATBShip;
class AController;

/**
 * A ship's wheel (Phase 2 spec 5). Every ATBShip has one ("Helm"); each ship Blueprint places it at its wheel.
 * - TakeHelm: the character is parked standing behind the wheel (attached to the hull, movement off), its controller
 *   possesses the ship (Phase 1 sailing, aiming and HUD unchanged), the view blends to the chase camera, and an AI
 *   sailing the ship steps aside.
 * - LeaveHelm (E at the helm): the character stands on the deck again and is possessed; sails stay as set, the rudder
 *   recentres (UTBRudderComponent, unmanned) and the guns can't fire until someone takes the helm.
 */
UCLASS(ClassGroup = (Tidebound), meta = (BlueprintSpawnableComponent))
class TIDEBOUND_API UTBHelmComponent : public UTBInteractableComponent
{
	GENERATED_BODY()

public:
	UTBHelmComponent();

	virtual bool CanInteract(const ATBCharacter* Character) const override;
	virtual FText GetPrompt(const ATBCharacter* Character) const override;
	virtual bool Interact(ATBCharacter* Character) override;
	/** Someone else's ship (Phase 4 T6): the prompt says whose, and the helm refuses unless it is a flagged capture. */
	virtual bool IsBlocked(const ATBCharacter* Character) const override;

	/** Command (authority): Character takes the wheel; Controller (its player) then sails the ship. */
	bool TakeHelm(ATBCharacter* Character, AController* Controller, bool bBlendView = true);

	/** Command (authority): the helmsman steps away from the wheel and is possessed again. */
	bool LeaveHelm(bool bBlendView = true);

	ATBShip* GetShip() const;

	/** Where a character of HalfHeight stands at the wheel (on the deck, facing the bow). */
	bool GetStandTransform(float HalfHeight, FTransform& OutStand, UPrimitiveComponent** OutBase = nullptr) const;

protected:
	/** Stand point relative to this component, in ship space (X aft of the wheel is negative). Height comes from the deck. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Helm")
	FVector StandOffset = FVector(-60.0, 0.0, 0.0);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Helm")
	FText TakePrompt;
};
