#include "Resources/TBResourceNodeComponent.h"
#include "Resources/TBInventoryComponent.h"
#include "Characters/TBCharacter.h"
#include "Characters/TBCharacterData.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"
#include "Tidebound.h"

#define LOCTEXT_NAMESPACE "TBResourceNode"

UTBResourceNodeComponent::UTBResourceNodeComponent()
{
	Verb = LOCTEXT("Gather", "Gather");
	NodeName = LOCTEXT("Something", "it");
	FocusRadius = 80.f;
	SetIsReplicatedByDefault(true);
}

void UTBResourceNodeComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UTBResourceNodeComponent, Charges);
	DOREPLIFETIME(UTBResourceNodeComponent, Yield); // a satchel's yield is set when it is dropped
}

void UTBResourceNodeComponent::BeginPlay()
{
	Super::BeginPlay();
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		Charges = MaxCharges;
	}
}

void UTBResourceNodeComponent::OnRep_Charges()
{
	SetOwnerShown(Charges > 0);
}

void UTBResourceNodeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RegrowTimer);
	}
	Super::EndPlay(EndPlayReason);
}

bool UTBResourceNodeComponent::CanInteract(const ATBCharacter* Character) const
{
	return Super::CanInteract(Character) && Charges > 0 && Character->GetInventory() != nullptr;
}

float UTBResourceNodeComponent::GetHoldTime(const ATBCharacter* Character) const
{
	if (HoldTime > 0.f)
	{
		return HoldTime;
	}
	const UTBCharacterData* Data = Character ? Character->GetCharacterData() : nullptr;
	return Data ? Data->GatherTime : 1.5f;
}

FText UTBResourceNodeComponent::GetPrompt(const ATBCharacter* Character) const
{
	FString Text = FString::Printf(TEXT("%s %s"), *Verb.ToString(), *NodeName.ToString());
	if (bShowYield && Yield.Num() > 0)
	{
		TArray<FString> Parts;
		for (const FTBResourceAmount& Amount : Yield)
		{
			if (Amount.Resource)
			{
				Parts.Add(FString::Printf(TEXT("+%d %s"), Amount.Count, *Amount.Resource->GetDisplayNameOrName().ToString()));
			}
		}
		Text += FString::Printf(TEXT("  (%s)"), *FString::Join(Parts, TEXT(", ")));
	}
	return FText::FromString(Text);
}

bool UTBResourceNodeComponent::Interact(ATBCharacter* Character)
{
	if (!Super::Interact(Character)) // authority, CanInteract, OnInteracted
	{
		return false;
	}
	UTBInventoryComponent* Inventory = Character->GetInventory();
	for (const FTBResourceAmount& Amount : Yield)
	{
		Inventory->Add(Amount.Resource, Amount.Count);
	}
	--Charges;
	bEverGathered = true;
	UE_LOG(LogTidebound, Log, TEXT("%s gathered %s (%d charge%s left)"), *Character->GetName(), *GetNameSafe(GetOwner()), Charges, Charges == 1 ? TEXT("") : TEXT("s"));
	OnGathered.Broadcast(this, Character);

	UWorld* World = GetWorld();
	if (RegrowTime > 0.f && World && !World->GetTimerManager().IsTimerActive(RegrowTimer))
	{
		World->GetTimerManager().SetTimer(RegrowTimer, this, &UTBResourceNodeComponent::Regrow, RegrowTime, /*bLoop*/ true);
	}
	if (Charges <= 0)
	{
		if (RegrowTime <= 0.f && bDestroyOwnerWhenEmpty)
		{
			GetOwner()->Destroy();
		}
		else
		{
			SetOwnerShown(false);
		}
	}
	return true;
}

void UTBResourceNodeComponent::Regrow()
{
	if (Charges <= 0)
	{
		SetOwnerShown(true);
	}
	Charges = FMath::Min(Charges + 1, MaxCharges);
	if (Charges >= MaxCharges)
	{
		GetWorld()->GetTimerManager().ClearTimer(RegrowTimer);
	}
}

void UTBResourceNodeComponent::SetOwnerShown(bool bShown)
{
	if (AActor* Owner = GetOwner())
	{
		Owner->SetActorHiddenInGame(!bShown);
		Owner->SetActorEnableCollision(bShown);
	}
}

#undef LOCTEXT_NAMESPACE
