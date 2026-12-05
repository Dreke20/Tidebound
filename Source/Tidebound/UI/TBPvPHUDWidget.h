#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TBPvPHUDWidget.generated.h"

class ATBPlayerState;

/**
 * Phase 4 HUD for playing with others (spec 10), drawn in NativePaint like the other HUDs, on foot and at the helm:
 * - the flag plate by the vitals: a small pennant, white (down), red (flying) or striped (raising or lowering) with the
 *   seconds left, on the KF14 parchment-and-brass plate;
 * - nameplates over other players: name in their colour, a flag mark and a thin health bar, fading out toward
 *   NameplateRange; through a raised spyglass they show at any range;
 * - the notice line (ATBShipPlayerController::ClientNotice): "They fly no colours", crew changes, the flag refused.
 * The controller creates it from the C++ class; no WBP needed.
 */
UCLASS()
class TIDEBOUND_API UTBPvPHUDWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	// ---- Flag plate ----

	/** Bottom-right corner of the plate, measured in from the bottom-right of the screen (above the vitals gauges). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Flag")
	FVector2D FlagPlateOffset = FVector2D(40.0, 150.0);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Flag")
	FVector2D FlagPennantSize = FVector2D(34.0, 18.0);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Flag", meta = (ClampMin = "6"))
	int32 FlagFontSize = 12;

	/** Width of each stripe while the flag is going up or down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Flag", meta = (ClampMin = "1"))
	float StripeWidth = 4.f;

	// ---- Nameplates ----

	/** Nameplates fade out toward this distance from the camera (spec 10: 50 m), and are gone past it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Nameplates", meta = (ClampMin = "0", Units = "Centimeters"))
	float NameplateRange = 5000.f;

	/** Share of NameplateRange at which the fade starts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Nameplates", meta = (ClampMin = "0", ClampMax = "1"))
	float NameplateFadeStart = 0.7f;

	/** Height of the plate above the top of the player's capsule. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Nameplates", meta = (Units = "Centimeters"))
	float NameplateHeight = 35.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Nameplates", meta = (ClampMin = "6"))
	int32 NameplateFontSize = 12;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Nameplates")
	FVector2D NameplateBarSize = FVector2D(64.0, 4.0);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Nameplates")
	FLinearColor NameplateHealthColor = FLinearColor(0.72f, 0.12f, 0.08f, 1.f);

	// ---- Notice line ----

	/** How long a notice stays up (it fades over the last second). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Notice", meta = (ClampMin = "0", Units = "Seconds"))
	float NoticeTime = 4.f;

	/** Below the screen centre (under the interaction prompt). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Notice")
	float NoticeOffsetY = 105.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Notice", meta = (ClampMin = "6"))
	int32 NoticeFontSize = 18;

	// ---- Colours (KF14 parchment and brass) ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Colours")
	FLinearColor ParchmentColor = FLinearColor(0.78f, 0.66f, 0.45f, 0.92f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Colours")
	FLinearColor BrassColor = FLinearColor(0.45f, 0.3f, 0.1f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Colours")
	FLinearColor InkColor = FLinearColor(0.12f, 0.08f, 0.04f, 1.f);

	/** The flag flying (also the ship pennants' red). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Colours")
	FLinearColor FlagUpColor = FLinearColor(0.75f, 0.04f, 0.02f, 1.f);

	/** The flag down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Colours")
	FLinearColor FlagDownColor = FLinearColor(0.95f, 0.93f, 0.88f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Colours")
	FLinearColor TextColor = FLinearColor(1.f, 0.97f, 0.9f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Colours")
	FLinearColor NoticeColor = FLinearColor(1.f, 0.8f, 0.35f);

private:
	void PaintFlagPlate(const ATBPlayerState& Player, const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 Layer) const;
	void PaintNameplates(const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 Layer) const;
	void PaintNotice(const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 Layer) const;

	/** A pennant (a triangle flying to the right of a staff at TopLeft), coloured for Player's flag. */
	void PaintPennant(const ATBPlayerState& Player, const FVector2f& TopLeft, const FVector2f& Size, float Alpha,
		const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 Layer) const;
};
