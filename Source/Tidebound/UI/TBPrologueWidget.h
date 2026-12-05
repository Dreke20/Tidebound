#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TBPrologueWidget.generated.h"

/**
 * The prologue's screen layer (Phase 3 spec 9), drawn in NativePaint over the HUDs; reads UTBPrologueDirector:
 * - the objective on a parchment slip at the top left (KF14 parchment and brass), ticked for a moment when done, with its hint;
 * - a message line in the upper middle ("The island is sinking");
 * - the end card: the screen darkens, then the title, the time played and how you arrived.
 * Shows nothing when the level has no prologue. WBP_Prologue is an empty child for later styling.
 */
UCLASS()
class TIDEBOUND_API UTBPrologueWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	/** Top-left corner of the objective slip. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prologue|Layout")
	FVector2D ObjectiveOffset = FVector2D(30.0, 30.0);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prologue|Layout", meta = (ClampMin = "6"))
	int32 ObjectiveFontSize = 17;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prologue|Layout", meta = (ClampMin = "6"))
	int32 HintFontSize = 13;

	/** Small heading over the objective. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prologue")
	FText ObjectiveHeading = NSLOCTEXT("TBPrologue", "Heading", "OBJECTIVE");

	/** The message line's distance from the top of the screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prologue|Layout", meta = (ClampMin = "0"))
	float MessageOffsetY = 180.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prologue|Layout", meta = (ClampMin = "6"))
	int32 MessageFontSize = 28;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prologue|Layout", meta = (ClampMin = "6"))
	int32 EndTitleFontSize = 44;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prologue|Layout", meta = (ClampMin = "6"))
	int32 EndLineFontSize = 20;

	/** How dark the screen goes behind the end card. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prologue|Colours", meta = (ClampMin = "0", ClampMax = "1"))
	float EndDarkness = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prologue|Colours")
	FLinearColor ParchmentColor = FLinearColor(0.80f, 0.68f, 0.47f, 0.92f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prologue|Colours")
	FLinearColor BrassColor = FLinearColor(0.45f, 0.3f, 0.1f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prologue|Colours")
	FLinearColor InkColor = FLinearColor(0.16f, 0.1f, 0.05f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prologue|Colours")
	FLinearColor DoneColor = FLinearColor(0.15f, 0.4f, 0.12f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prologue|Colours")
	FLinearColor MessageColor = FLinearColor(1.f, 0.85f, 0.6f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prologue|Colours")
	FLinearColor EndTextColor = FLinearColor(1.f, 0.93f, 0.8f, 1.f);
};
