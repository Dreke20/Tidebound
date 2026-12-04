#include "Interaction/TBClimbPointComponent.h"
#include "Characters/TBCharacter.h"
#include "Characters/TBCharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Ships/TBShip.h"
#include "Tidebound.h"

#define LOCTEXT_NAMESPACE "TBClimb"

UTBClimbPointComponent::UTBClimbPointComponent()
{
	FocusRadius = 110.f; // the whole net, not a point
	Prompt = LOCTEXT("Climb", "Climb aboard");
}

ATBShip* UTBClimbPointComponent::GetShip() const
{
	return Cast<ATBShip>(GetOwner());
}

bool UTBClimbPointComponent::CanInteract(const ATBCharacter* Character) const
{
	const ATBShip* Ship = GetShip();
	const UTBCharacterMovementComponent* Move = Character ? Character->GetTBMovement() : nullptr;
	return Super::CanInteract(Character) && Ship && Ship->IsAfloat() && Move && Move->IsOverboard();
}

bool UTBClimbPointComponent::Interact(ATBCharacter* Character)
{
	return CanInteract(Character) && Climb(Character);
}

bool UTBClimbPointComponent::Climb(ATBCharacter* Character)
{
	ATBShip* Ship = GetShip();
	UTBCharacterMovementComponent* Move = Character ? Character->GetTBMovement() : nullptr;
	if (!Ship || !Ship->HasAuthority() || !Move)
	{
		return false;
	}
	const FVector Point = Ship->GetActorTransform().TransformPosition(FVector(DeckPoint.X, DeckPoint.Y, 0.0));
	FVector Target;
	UPrimitiveComponent* Deck = nullptr;
	if (!Ship->FindDeckPoint(Point, Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), Target, &Deck))
	{
		UE_LOG(LogTidebound, Warning, TEXT("%s.%s: no deck at the climb's DeckPoint."), *Ship->GetName(), *GetName());
		return false;
	}
	const bool bClimbing = Move->StartClimb(Ship, Target, Deck);
	if (bClimbing)
	{
		UE_LOG(LogTidebound, Log, TEXT("%s climbs aboard %s (%s)"), *Character->GetName(), *Ship->GetName(), *GetName());
		OnInteracted.Broadcast(this, Character);
	}
	return bClimbing;
}

#undef LOCTEXT_NAMESPACE
