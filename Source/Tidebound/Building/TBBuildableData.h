#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Resources/TBResourceData.h"
#include "TBBuildableData.generated.h"

/** Where a piece may stand (Phase 3 spec 5, 6). */
UENUM(BlueprintType)
enum class ETBPlacement : uint8
{
	/** On an island surface, above the sea. */
	Land,
	/** At the waterline off an island (the raft, T5). */
	Waterline
};

/**
 * One entry in the build list (Phase 3 spec 5): DA_Build_FirePit, DA_Build_LeanTo, DA_Build_Chest, DA_Build_RainCatcher
 * (T5: DA_Build_Raft). UTBCharacterData::Buildables sets which ones the player can build and their order.
 */
UCLASS(BlueprintType)
class TIDEBOUND_API UTBBuildableData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Name in the build list ("Fire pit"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buildable")
	FText DisplayName;

	/** Spawned when placed (an ATBCampPiece child, or a ship for the raft). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buildable")
	TSubclassOf<AActor> PieceClass;

	/** Shown as the placement ghost. Empty = PieceClass itself, spawned as a ghost (ATBCampPiece only). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buildable")
	TSubclassOf<AActor> GhostClass;

	/** Taken from the builder when placed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buildable")
	TArray<FTBResourceAmount> Cost;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buildable")
	ETBPlacement Placement = ETBPlacement::Land;

	/** Radius kept clear of other pieces (2D, both pieces' radii add up). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buildable", meta = (ClampMin = "0", Units = "Centimeters"))
	float FootprintRadius = 100.f;

	/** Steepest ground it can stand on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buildable|Land", meta = (ClampMin = "0", ClampMax = "90", Units = "Degrees"))
	float MaxSlopeDeg = 25.f;

	/** The ground must be at least this far above the current (wave) sea. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buildable|Land", meta = (Units = "Centimeters"))
	float MinHeightAboveWater = 60.f;

	/** Waterline placement (T5): the water under the footprint must be at least this deep... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buildable|Waterline", meta = (ClampMin = "0", Units = "Centimeters"))
	float RaftMinDepth = 80.f;

	/** ...and no deeper than this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buildable|Waterline", meta = (ClampMin = "0", Units = "Centimeters"))
	float RaftMaxDepth = 300.f;

	/** Waterline placement: within this distance of the island. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buildable|Waterline", meta = (ClampMin = "0", Units = "Centimeters"))
	float RaftShoreDistance = 1000.f;

	FText GetDisplayNameOrName() const { return DisplayName.IsEmpty() ? FText::FromString(GetName()) : DisplayName; }

	/** "4 Wood, 1 Rope". */
	FString GetCostString() const;
};
