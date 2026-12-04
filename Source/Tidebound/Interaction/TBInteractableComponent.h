#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "TBInteractableComponent.generated.h"

class ATBCharacter;
class UTBInteractableComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTBInteractedEvent, UTBInteractableComponent*, Interactable, ATBCharacter*, Character);

/**
 * Something an on-foot character can use (Phase 2 spec 5): the helm, a boarding net, a grapple point.
 * Phase 3: with a hold time, the key must be held (ATBCharacter::BeginInteract / EndInteract) before Interact runs.
 * The component's location is the point the player looks at; FocusRadius is how big a target it is, so things
 * without collision (nets, grapple posts) can still be picked. The character picks its focus each tick
 * (ATBCharacter::UpdateInteractFocus) and the HUD shows GetPrompt. IA_Interact calls Interact.
 *
 * Subclasses override CanInteract / GetPrompt / Interact. The base class is usable on its own from a Blueprint:
 * it shows Prompt and broadcasts OnInteracted.
 */
UCLASS(ClassGroup = (Tidebound), meta = (BlueprintSpawnableComponent))
class TIDEBOUND_API UTBInteractableComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UTBInteractableComponent();

	/** Whether Character may use this now (it is then eligible as the focus). */
	virtual bool CanInteract(const ATBCharacter* Character) const;

	/** HUD text after the key, e.g. "Take the helm". */
	virtual FText GetPrompt(const ATBCharacter* Character) const;

	/** Command (authority): use it. Returns true if something happened. */
	virtual bool Interact(ATBCharacter* Character);

	/** Seconds the interact key must be held to use this (Phase 3 spec 2). 0 = a tap, as in Phase 2. */
	virtual float GetHoldTime(const ATBCharacter* Character) const { return HoldTime; }

	/** Radius around this component's location that counts as looking at it. */
	float GetFocusRadius() const { return FocusRadius; }

	/** Fired by the base Interact (subclasses call Super to keep it). */
	UPROPERTY(BlueprintAssignable, Category = "Interaction")
	FTBInteractedEvent OnInteracted;

	/** Shown in the HUD prompt when a subclass doesn't build its own. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
	FText Prompt;

	/** Hold time in seconds; 0 = tap. Subclasses may use their own default (resource nodes: the character's GatherTime). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction", meta = (ClampMin = "0", Units = "Seconds"))
	float HoldTime = 0.f;

	/** Off = never the focus. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
	bool bInteractionEnabled = true;

protected:
	virtual void OnRegister() override;
	virtual void OnUnregister() override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction", meta = (ClampMin = "1", Units = "Centimeters"))
	float FocusRadius = 50.f;
};
