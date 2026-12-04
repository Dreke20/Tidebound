#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TBShipHUDWidget.generated.h"

class ATBShip;

/**
 * Minimal ship HUD, drawn in NativePaint so it needs no widget layout:
 * - wind dial (ship points up, arrow shows where the wind blows from, coloured by sail efficiency)
 * - point-of-sail label, speed
 * - sail level (target step + current level bar)
 * WBP_ShipHUD is an empty child for later styling. Reload / hull / flooding bars come in T15.
 */
UCLASS()
class TIDEBOUND_API UTBShipHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Ship-relative bearing the wind blows FROM, degrees: 0 = bow, +90 = starboard, -90 = port. */
	UFUNCTION(BlueprintPure, Category = "HUD")
	float GetRelativeWindBearing() const;

	/** "In irons", "Close-hauled", "Beam reach", "Broad reach" or "Running". */
	UFUNCTION(BlueprintPure, Category = "HUD")
	FText GetPointOfSailText() const;

protected:
	virtual void NativeConstruct() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	UFUNCTION(BlueprintPure, Category = "HUD")
	ATBShip* GetShip() const;

	/** Dial centre, measured from the bottom-left corner of the screen (Y up). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Layout")
	FVector2D DialOffset = FVector2D(130.0, 150.0);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Layout", meta = (ClampMin = "10"))
	float DialRadius = 70.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Layout", meta = (ClampMin = "6"))
	int32 FontSize = 16;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Layout")
	FVector2D SailBarSize = FVector2D(160.0, 12.0);

	/** Arrow colour when the sails can't draw (in irons). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Colours")
	FLinearColor IronsColor = FLinearColor(0.9f, 0.15f, 0.1f);

	/** Arrow colour at peak efficiency (reaching). Blended from IronsColor by efficiency. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Colours")
	FLinearColor ReachColor = FLinearColor(0.2f, 0.9f, 0.3f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Colours")
	FLinearColor DialColor = FLinearColor(1.f, 1.f, 1.f, 0.6f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Colours")
	FLinearColor TextColor = FLinearColor(1.f, 0.97f, 0.9f);

	/** Colour of the aim-mode line (side and gun elevation). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Colours")
	FLinearColor AimTextColor = FLinearColor(1.f, 0.8f, 0.35f);

	/** Below this efficiency the ship counts as in irons (when the wind is forward of the beam). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD", meta = (ClampMin = "0", ClampMax = "1"))
	float IronsEfficiency = 0.05f;
};
