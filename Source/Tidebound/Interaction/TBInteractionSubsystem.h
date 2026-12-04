#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TBInteractionSubsystem.generated.h"

class UTBInteractableComponent;

/** Registry of the interactables in a game world, so characters can pick a focus without tracing for colliders. */
UCLASS()
class TIDEBOUND_API UTBInteractionSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void Register(UTBInteractableComponent* Interactable) { Interactables.AddUnique(Interactable); }
	void Unregister(UTBInteractableComponent* Interactable) { Interactables.Remove(Interactable); }

	/** May hold stale entries for a frame; check IsValid. */
	const TArray<TWeakObjectPtr<UTBInteractableComponent>>& GetInteractables() const { return Interactables; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override
	{
		return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
	}

private:
	TArray<TWeakObjectPtr<UTBInteractableComponent>> Interactables;
};
