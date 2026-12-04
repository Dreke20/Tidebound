#include "Resources/TBInventoryComponent.h"
#include "GameFramework/Actor.h"

UTBInventoryComponent::UTBInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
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
	OnInventoryChanged.Broadcast(this);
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
	OnInventoryChanged.Broadcast(this);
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
	OnInventoryChanged.Broadcast(this);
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
	OnInventoryChanged.Broadcast(this);
	return Taken;
}
