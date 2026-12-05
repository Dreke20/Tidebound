#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Resources/TBResourceData.h"
#include "TBInventoryComponent.generated.h"

class UTBInventoryComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTBInventoryChangedEvent, UTBInventoryComponent*, Inventory);

/**
 * Resource counts (Phase 3 spec 1.5): no slots, weight or durability. On the character, on chests (T4) and in the
 * death satchel (T3). Commands (Add, Remove, TransferAll) write on the authority only.
 * Phase 4: the counts replicate as a list of (resource, count) pairs (a map doesn't replicate): to the owning player only
 * on characters (bReplicateToOwnerOnly), to everyone on chests and satchels (their prompts show what is in them).
 */
UCLASS(ClassGroup = (Tidebound), meta = (BlueprintSpawnableComponent))
class TIDEBOUND_API UTBInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTBInventoryComponent();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Command (authority): add Count of Resource. Returns the number added. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	int32 Add(UTBResourceData* Resource, int32 Count);

	/** Command (authority): take Count of Resource, all or nothing. Returns false (and takes none) if there aren't enough. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	bool Remove(UTBResourceData* Resource, int32 Count);

	/** Command (authority): move everything into To. Returns the number of resources moved (all kinds). */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	int32 TransferAll(UTBInventoryComponent* To);

	/** Command (authority): empty it, returning what was in it (the death satchel). */
	TArray<FTBResourceAmount> TakeAll();

	UFUNCTION(BlueprintPure, Category = "Inventory")
	bool Has(const UTBResourceData* Resource, int32 Count = 1) const { return GetCount(Resource) >= Count; }

	/** Whether every amount in Costs is here (T4 building). */
	bool HasAll(const TArray<FTBResourceAmount>& Costs) const;

	UFUNCTION(BlueprintPure, Category = "Inventory")
	int32 GetCount(const UTBResourceData* Resource) const;

	UFUNCTION(BlueprintPure, Category = "Inventory")
	bool IsEmpty() const { return Counts.Num() == 0; }

	const TMap<TObjectPtr<UTBResourceData>, int32>& GetCounts() const { return Counts; }

	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FTBInventoryChangedEvent OnInventoryChanged;

	/** Added at BeginPlay (chests, test setups). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory")
	TArray<FTBResourceAmount> StartingContents;

	/** Send the contents only to the owning player (a character's own pockets). Set before play. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inventory")
	bool bReplicateToOwnerOnly = false;

protected:
	virtual void BeginPlay() override;

private:
	bool CanWrite() const;

	/** Server: copy Counts into the replicated list and tell listeners. */
	void Changed();

	/** Client: rebuild Counts from the replicated list. */
	UFUNCTION()
	void OnRep_Items();

	UPROPERTY(ReplicatedUsing = OnRep_Items)
	TArray<FTBResourceAmount> OwnerItems;

	UPROPERTY(ReplicatedUsing = OnRep_Items)
	TArray<FTBResourceAmount> PublicItems;

	/** Only counts above zero are kept. */
	UPROPERTY(VisibleInstanceOnly, Category = "Inventory")
	TMap<TObjectPtr<UTBResourceData>, int32> Counts;
};
