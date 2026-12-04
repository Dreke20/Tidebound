#include "Interaction/TBInteractableComponent.h"
#include "Interaction/TBInteractionSubsystem.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "TBInteract"

UTBInteractableComponent::UTBInteractableComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	Prompt = LOCTEXT("Use", "Use");
}

void UTBInteractableComponent::OnRegister()
{
	Super::OnRegister();
	if (UWorld* World = GetWorld(); World && World->IsGameWorld())
	{
		if (UTBInteractionSubsystem* Subsystem = World->GetSubsystem<UTBInteractionSubsystem>())
		{
			Subsystem->Register(this);
		}
	}
}

void UTBInteractableComponent::OnUnregister()
{
	if (UWorld* World = GetWorld())
	{
		if (UTBInteractionSubsystem* Subsystem = World->GetSubsystem<UTBInteractionSubsystem>())
		{
			Subsystem->Unregister(this);
		}
	}
	Super::OnUnregister();
}

bool UTBInteractableComponent::CanInteract(const ATBCharacter* Character) const
{
	return bInteractionEnabled && Character && IsVisible();
}

FText UTBInteractableComponent::GetPrompt(const ATBCharacter* Character) const
{
	return Prompt;
}

bool UTBInteractableComponent::Interact(ATBCharacter* Character)
{
	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority() || !CanInteract(Character))
	{
		return false;
	}
	OnInteracted.Broadcast(this, Character);
	return true;
}

#undef LOCTEXT_NAMESPACE
