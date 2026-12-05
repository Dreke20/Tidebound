#pragma once

#include "CoreMinimal.h"
#include "Interaction/TBInteractableComponent.h"
#include "TBClimbPointComponent.generated.h"

class ATBShip;

/**
 * A boarding net on a hull side (Phase 2 spec 6). From the water, "E  Climb aboard" lifts the character up the side
 * and over the gangway onto the deck at DeckPoint over ClimbTime (UTBCharacterMovementComponent::StartClimb).
 * Every ATBShip has two, ClimbPort and ClimbStarboard; place them at the nets in the ship Blueprint.
 */
UCLASS(ClassGroup = (Tidebound), meta = (BlueprintSpawnableComponent))
class TIDEBOUND_API UTBClimbPointComponent : public UTBInteractableComponent
{
	GENERATED_BODY()

public:
	UTBClimbPointComponent();

	virtual bool CanInteract(const ATBCharacter* Character) const override;
	virtual bool Interact(ATBCharacter* Character) override;

	/** Command (authority): climb Character onto the deck. */
	bool Climb(ATBCharacter* Character);

	/**
	 * Works out Character's climb from where it is now: hull-local start and end points and the deck it ends on. Runs on
	 * the server and on the climbing player's client, which predicts the climb (Phase 4 T3). False if there is no deck.
	 */
	bool ComputeClimb(const ATBCharacter* Character, FVector& OutStartLocal, FVector& OutEndLocal, UPrimitiveComponent*& OutDeck) const;

	ATBShip* GetShip() const;

	/** Hull-local point (X, Y) on the deck where the climb ends; the height comes from the deck. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climb")
	FVector2D DeckPoint = FVector2D(-100.0, 120.0);
};
