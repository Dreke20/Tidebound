#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "TBResourceData.generated.h"

/**
 * One kind of resource (Phase 3 spec 1.5): Wood, Rope, Cloth, raw and cooked Food, Water. DA_Res_*.
 * Resources are counts, not items: inventories hold a number per resource and nothing else.
 */
UCLASS(BlueprintType)
class TIDEBOUND_API UTBResourceData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resource")
	FText DisplayName;

	/** Colour of its count in the HUD resource row. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resource")
	FLinearColor HudColor = FLinearColor(1.f, 0.97f, 0.9f);

	/** Consumables (T3): Hunger restored by eating one. 0 = not food. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resource|Consumable", meta = (ClampMin = "0"))
	float HungerRestore = 0.f;

	/** Consumables (T3): Thirst restored by drinking one. 0 = not drink. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resource|Consumable", meta = (ClampMin = "0"))
	float ThirstRestore = 0.f;

	/** What one of this becomes when cooked at a fire pit (T4). Null = can't be cooked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resource|Consumable")
	TObjectPtr<UTBResourceData> CookedResult;

	FText GetDisplayNameOrName() const { return DisplayName.IsEmpty() ? FText::FromString(GetName()) : DisplayName; }
};

/** A resource and a count (node yields, costs, starting contents). */
USTRUCT(BlueprintType)
struct TIDEBOUND_API FTBResourceAmount
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resource")
	TObjectPtr<UTBResourceData> Resource;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resource", meta = (ClampMin = "1"))
	int32 Count = 1;
};
