#include "Interaction/TBCapstanComponent.h"
#include "Interaction/TBAnchorComponent.h"
#include "Characters/TBCharacter.h"
#include "Ships/TBShip.h"
#include "Ships/TBShipData.h"

#define LOCTEXT_NAMESPACE "TBCapstan"

UTBCapstanComponent::UTBCapstanComponent()
{
	FocusRadius = 70.f;
	WeighPrompt = LOCTEXT("Weigh", "Weigh anchor");
}

UTBAnchorComponent* UTBCapstanComponent::GetAnchor() const
{
	const ATBShip* Ship = Cast<ATBShip>(GetOwner());
	return Ship ? Ship->GetAnchor() : nullptr;
}

bool UTBCapstanComponent::CanInteract(const ATBCharacter* Character) const
{
	const UTBAnchorComponent* Anchor = GetAnchor();
	const ATBShip* Ship = Cast<ATBShip>(GetOwner());
	return Super::CanInteract(Character) && Anchor && Anchor->IsAnchored() && Ship && Ship->IsAfloat() && !Character->IsAtHelm();
}

FText UTBCapstanComponent::GetPrompt(const ATBCharacter* Character) const
{
	const UTBAnchorComponent* Anchor = GetAnchor();
	const float Progress = Anchor ? Anchor->GetWeighProgress() : 0.f;
	return Progress > 0.f ? FText::Format(LOCTEXT("WeighPct", "{0} ({1}%)"), WeighPrompt, FText::AsNumber(FMath::RoundToInt(Progress * 100.f))) : WeighPrompt;
}

float UTBCapstanComponent::GetHoldTime(const ATBCharacter* Character) const
{
	const ATBShip* Ship = Cast<ATBShip>(GetOwner());
	const UTBShipData* Data = Ship ? Ship->GetShipData() : nullptr;
	return Data ? Data->WeighTime * Data->CapstanWeighScale : 0.f;
}

float UTBCapstanComponent::GetHoldStartFraction(const ATBCharacter* Character) const
{
	const UTBAnchorComponent* Anchor = GetAnchor();
	return Anchor ? Anchor->GetWeighProgress() : 0.f;
}

void UTBCapstanComponent::OnHoldProgress(ATBCharacter* Character, float Fraction)
{
	if (UTBAnchorComponent* Anchor = GetAnchor())
	{
		Anchor->SetWeighProgressAtLeast(FMath::Min(Fraction, 0.999f)); // Interact finishes it
	}
}

bool UTBCapstanComponent::Interact(ATBCharacter* Character)
{
	UTBAnchorComponent* Anchor = GetAnchor();
	if (!CanInteract(Character) || !Anchor)
	{
		return false;
	}
	Anchor->StowAnchor();
	Super::Interact(Character);
	return true;
}

#undef LOCTEXT_NAMESPACE
