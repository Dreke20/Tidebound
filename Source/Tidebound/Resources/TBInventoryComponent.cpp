#include "Resources/TBInventoryComponent.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"

UTBInventoryComponent::UTBInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UTBInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UTBInventoryComponent, OwnerItems, COND_OwnerOnly);
	DOREPLIFETIME(UTBInventoryComponent, PublicItems);
}

void UTBInventoryComponent::Changed()
{
	TArray<FTBResourceAmount> Items;
	Items.Reserve(Counts.Num());
	for (const TPair<TObjectPtr<UTBResourceData>, int32>& Pair : Counts)
	{
		FTBResourceAmount& Amount = Items.AddDefaulted_GetRef();
		Amount.Resource = Pair.Key;
		Amount.Count = Pair.Value;
	}
	(bReplicateToOwnerOnly ? OwnerItems : PublicItems) = MoveTemp(Items);
	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
	OnInventoryChanged.Broadcast(this);
}

void UTBInventoryComponent::OnRep_Items()
{
	Counts.Reset();
	for (const FTBResourceAmount& Amount : bReplicateToOwnerOnly ? OwnerItems : PublicItems)
	{
		if (Amount.Resource && Amount.Count > 0)
		{
			Counts.Add(Amount.Resource, Amount.Count);
		}
	}
	OnInventoryChanged.Broadcast(this);
}

void UTBInventoryComponent::BeginPlay()
{
	Super::BeginPlay();
	for (const FTBResourceAmount& Amount : StartingContents)
	{
		Add(Amount.Resource, Amount.Count);
	}
}

bool UTBInventoryComponent::CanWrite() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

int32 UTBInventoryComponent::GetCount(const UTBResourceData* Resource) const
{
	const int32* Found = Resource ? Counts.Find(Resource) : nullptr;
	return Found ? *Found : 0;
}

bool UTBInventoryComponent::HasAll(const TArray<FTBResourceAmount>& Costs) const
{
	for (const FTBResourceAmount& Cost : Costs)
	{
		if (Cost.Resource && !Has(Cost.Resource, Cost.Count))
		{
			return false;
		}
	}
	return true;
}

int32 UTBInventoryComponent::Add(UTBResourceData* Resource, int32 Count)
{
	if (!Resource || Count <= 0 || !CanWrite())
	{
		return 0;
	}
	Counts.FindOrAdd(Resource) += Count;
	Changed();
	return Count;
}

bool UTBInventoryComponent::Remove(UTBResourceData* Resource, int32 Count)
{
	if (!Resource || Count <= 0 || !CanWrite())
	{
		return false;
	}
	int32* Found = Counts.Find(Resource);
	if (!Found || *Found < Count)
	{
		return false;
	}
	*Found -= Count;
	if (*Found <= 0)
	{
		Counts.Remove(Resource);
	}
	Changed();
	return true;
}

int32 UTBInventoryComponent::TransferAll(UTBInventoryComponent* To)
{
	if (!To || To == this || !CanWrite() || !To->CanWrite() || Counts.Num() == 0)
	{
		return 0;
	}
	int32 Moved = 0;
	for (const TPair<TObjectPtr<UTBResourceData>, int32>& Pair : Counts)
	{
		Moved += To->Add(Pair.Key, Pair.Value);
	}
	Counts.Reset();
	Changed();
	return Moved;
}

TArray<FTBResourceAmount> UTBInventoryComponent::TakeAll()
{
	TArray<FTBResourceAmount> Taken;
	if (!CanWrite() || Counts.Num() == 0)
	{
		return Taken;
	}
	for (const TPair<TObjectPtr<UTBResourceData>, int32>& Pair : Counts)
	{
		FTBResourceAmount& Amount = Taken.AddDefaulted_GetRef();
		Amount.Resource = Pair.Key;
		Amount.Count = Pair.Value;
	}
	Counts.Reset();
	Changed();
	return Taken;
}
