#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "TBWaterSettings.generated.h"

class UMaterialParameterCollection;

/** Project Settings > Game > Tidebound Water. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Tidebound Water"))
class TIDEBOUND_API UTBWaterSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/**
	 * Collection the water material (M_TBWater) reads to hide the sea inside ship hulls.
	 * Written each frame by UTBHullWaterMaskSubsystem: Hull<N>_Origin/AxisX/AxisY/Deck/Keel/Heights.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Hull Mask")
	TSoftObjectPtr<UMaterialParameterCollection> HullMaskCollection;

	/** Hulls masked at once, nearest the camera first. M_TBWater has 4 slots; more are ignored. */
	UPROPERTY(Config, EditAnywhere, Category = "Hull Mask", meta = (ClampMin = "0", ClampMax = "4"))
	int32 MaxMaskedHulls = 4;

	/** Ships farther than this from the camera are not masked (their decks are too small on screen to matter). */
	UPROPERTY(Config, EditAnywhere, Category = "Hull Mask", meta = (ClampMin = "0", Units = "Centimeters"))
	float MaxMaskDistance = 30000.f;

	virtual FName GetCategoryName() const override { return TEXT("Game"); }
};
