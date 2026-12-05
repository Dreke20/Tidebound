#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TBOnFootHUDWidget.generated.h"

class ATBCharacter;
class UInputAction;

/**
 * On-foot HUD (Phase 2 spec 10), drawn in NativePaint like the ship HUD: a crosshair dot and the interaction prompt
 * ("E  Take the helm") for the character's focus, and a compact strip for the ship you are on (or your home ship while
 * you are in the water): hull, flooding, reload, and "Lashed to ..." while it is lashed.
 * Draws nothing unless the owning player possesses an ATBCharacter. WBP_OnFootHUD is an empty child for later styling.
 */
UCLASS()
class TIDEBOUND_API UTBOnFootHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** The action whose key is shown in the prompt (set by the player controller). */
	void SetInteractAction(const UInputAction* Action) { InteractAction = Action; }

protected:
	virtual void NativeConstruct() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	UFUNCTION(BlueprintPure, Category = "HUD")
	ATBCharacter* GetCharacter() const;

	/** Name of the key mapped to the interact action in the active contexts ("E"), keyboard first. */
	FText GetInteractKeyText() const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Layout", meta = (ClampMin = "0"))
	float CrosshairSize = 4.f;

	/** Prompt position below the screen centre. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Layout")
	float PromptOffsetY = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Layout", meta = (ClampMin = "6"))
	int32 FontSize = 18;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Colours")
	FLinearColor CrosshairColor = FLinearColor(1.f, 1.f, 1.f, 0.7f);

	/** Crosshair colour while something can be used. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Colours")
	FLinearColor CrosshairFocusColor = FLinearColor(1.f, 0.8f, 0.35f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Colours")
	FLinearColor TextColor = FLinearColor(1.f, 0.97f, 0.9f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Colours")
	FLinearColor KeyColor = FLinearColor(1.f, 0.8f, 0.35f);

	// ---- Ship strip (spec 10): your current ship, or your home ship while in the water ----

	/** Top-left of the strip, measured from the bottom-left corner of the screen (Y up). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Strip")
	FVector2D StripOffset = FVector2D(40.0, 170.0);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Strip", meta = (ClampMin = "6"))
	int32 StripFontSize = 13;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Strip")
	FVector2D StripBarSize = FVector2D(110.0, 7.0);

	/** Space for the label left of each bar. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Strip", meta = (ClampMin = "0"))
	float StripLabelWidth = 50.f;

	/** Hull bar at full HP (blends toward HullLowColor as HP drops). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Strip")
	FLinearColor HullColor = FLinearColor(0.85f, 0.8f, 0.7f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Strip")
	FLinearColor HullLowColor = FLinearColor(0.9f, 0.15f, 0.1f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Strip")
	FLinearColor FloodColor = FLinearColor(0.15f, 0.55f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Strip")
	FLinearColor ReloadReadyColor = FLinearColor(1.f, 0.75f, 0.2f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Strip")
	FLinearColor ReloadingColor = FLinearColor(0.55f, 0.55f, 0.55f);

	/** "Lashed to ..." line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Strip")
	FLinearColor LashedColor = FLinearColor(1.f, 0.8f, 0.35f);

	/** Hold progress bar under the prompt (Phase 3). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Colours")
	FLinearColor HoldColor = FLinearColor(1.f, 0.8f, 0.35f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Layout", meta = (ClampMin = "1"))
	float HoldBarHeight = 4.f;

	// ---- Resource row (Phase 3 spec 12): counts carried, in UTBCharacterData::Resources order ----

	/** Centre of the row, measured up from the bottom-centre of the screen (above the vitals gauges). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Resources")
	float ResourceRowOffsetY = 105.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Resources", meta = (ClampMin = "6"))
	int32 ResourceFontSize = 14;

	/** Gap between entries. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Resources", meta = (ClampMin = "0"))
	float ResourceSpacing = 22.f;

	// ---- Vitals (Phase 3 spec 12): period gauges (KF14 parchment and brass), bottom right ----

	/** Bottom-right corner of the gauge row, measured in from the bottom-right of the screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Vitals")
	FVector2D VitalsOffset = FVector2D(40.0, 40.0);

	/** One gauge plate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Vitals")
	FVector2D GaugeSize = FVector2D(118.0, 26.0);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Vitals", meta = (ClampMin = "0"))
	float GaugeSpacing = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Vitals", meta = (ClampMin = "6"))
	int32 GaugeFontSize = 12;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Vitals")
	FLinearColor ParchmentColor = FLinearColor(0.78f, 0.66f, 0.45f, 0.92f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Vitals")
	FLinearColor BrassColor = FLinearColor(0.45f, 0.3f, 0.1f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Vitals")
	FLinearColor InkColor = FLinearColor(0.12f, 0.08f, 0.04f, 1.f);

	/** Needle colour when a vital is low. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Vitals")
	FLinearColor DangerColor = FLinearColor(0.7f, 0.08f, 0.04f, 1.f);

	/** Below this share a needle turns DangerColor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Vitals", meta = (ClampMin = "0", ClampMax = "1"))
	float DangerShare = 0.25f;

	/** The Wet mark. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Vitals")
	FLinearColor WetColor = FLinearColor(0.1f, 0.35f, 0.75f, 1.f);

	// ---- Build mode (Phase 3 spec 5, 12) ----

	/** Left edge and vertical centre of the build list, from the left-middle of the screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Build")
	FVector2D BuildListOffset = FVector2D(40.0, 0.0);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Build", meta = (ClampMin = "6"))
	int32 BuildFontSize = 15;

	/** A piece you can't pay for. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Build")
	FLinearColor UnaffordableColor = FLinearColor(0.6f, 0.55f, 0.5f, 0.8f);

	/** The reason under the crosshair when the ghost is red. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Build")
	FLinearColor InvalidColor = FLinearColor(1.f, 0.4f, 0.3f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Build")
	FText BuildHint = NSLOCTEXT("TBOnFootHUD", "BuildHint", "[B] next piece   [Wheel] turn   [LMB] place   [RMB] stop");

	/** "Camp established" stays up this long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Build", meta = (ClampMin = "0", Units = "Seconds"))
	float CampToastTime = 6.f;

	/** "Charted Tidewright isle" shows this long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Chart", meta = (ClampMin = "0", Units = "Seconds"))
	float ChartedToastTime = 5.f;

	/** The spyglass's view circle, as a share of the screen height. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Chart", meta = (ClampMin = "0.1", ClampMax = "1"))
	float SpyglassCircle = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Chart")
	FLinearColor SpyglassSurroundColor = FLinearColor(0.02f, 0.015f, 0.01f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Build", meta = (ClampMin = "6"))
	int32 CampToastFontSize = 26;

	/** Toast position below the top of the screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Build")
	float CampToastOffsetY = 120.f;

private:
	/** Draws the build list, and the ghost's status under the crosshair. */
	void PaintBuild(const ATBCharacter& Character, const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 Layer) const;

	/** "Camp established" for a while after tier 1 is reached. */
	void PaintCampToast(const ATBCharacter& Character, const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 Layer) const;

	/** Spyglass (Phase 3 spec 8): the glass's rim and dark surround, and "Sighting ..." progress; "Charted ..." after. */
	void PaintSpyglass(const ATBCharacter& Character, const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 Layer) const;

	/** Draws the vitals gauges and the Wet mark. */
	void PaintVitals(const ATBCharacter& Character, const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 Layer) const;

	/** Draws the resource row (resources with a count above zero). */
	void PaintResourceRow(const ATBCharacter& Character, const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 Layer) const;

	/** Draws the ship strip; returns the layer used. */
	int32 PaintShipStrip(const ATBCharacter& Character, const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 Layer) const;

	UPROPERTY(Transient)
	TObjectPtr<const UInputAction> InteractAction;
};
