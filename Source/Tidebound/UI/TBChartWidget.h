#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TBChartWidget.generated.h"

class UTBChartSubsystem;

/**
 * The chart (Phase 3 spec 8, KF14 parchment style), full screen over the running game; M opens and closes it
 * (ATBShipPlayerController). Drawn in NativePaint like the HUDs; WBP_Chart is an empty child for later styling.
 * - Charted islands where they were last seen, with the time since; after StaleTime the outline turns dashed and faded,
 *   since islands drift while unwatched.
 * - Your ship and yourself, exactly. A north arrow and the current arrow.
 * - Course line: click two points (LMB); right click clears it. The helm compass shows its bearing as a tick.
 * North is up (world +X), east right (+Y). The view fits everything charted plus you, at least MinSpan across.
 */
UCLASS()
class TIDEBOUND_API UTBChartWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Forget a half-drawn course line (the chart was closed). */
	void ResetPending() { bHasPending = false; }

protected:
	virtual void NativeConstruct() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	/** A marker this old is drawn stale (dashed, faded): the island has probably drifted. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chart", meta = (ClampMin = "0", Units = "Seconds"))
	float StaleTime = 600.f;

	/** Seen within this long: "in sight". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chart", meta = (ClampMin = "0", Units = "Seconds"))
	float InSightTime = 3.f;

	/** The chart shows at least this much sea across. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chart", meta = (ClampMin = "1000", Units = "Centimeters"))
	float MinSpan = 200000.f;

	/** Extra sea around what is shown, as a share of its size. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chart", meta = (ClampMin = "0"))
	float ViewPadding = 0.25f;

	/** Grid line spacing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chart", meta = (ClampMin = "1000", Units = "Centimeters"))
	float GridStep = 50000.f;

	/** Space between the screen edge and the parchment. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chart|Layout", meta = (ClampMin = "0"))
	float ScreenMargin = 50.f;

	/** Space between the parchment edge and the drawn sea. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chart|Layout", meta = (ClampMin = "0"))
	float InnerMargin = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chart|Layout", meta = (ClampMin = "6"))
	int32 FontSize = 15;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chart|Layout", meta = (ClampMin = "6"))
	int32 TitleFontSize = 26;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chart|Colours")
	FLinearColor ParchmentColor = FLinearColor(0.80f, 0.68f, 0.47f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chart|Colours")
	FLinearColor BrassColor = FLinearColor(0.45f, 0.3f, 0.1f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chart|Colours")
	FLinearColor InkColor = FLinearColor(0.16f, 0.1f, 0.05f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chart|Colours")
	FLinearColor GridColor = FLinearColor(0.3f, 0.2f, 0.1f, 0.18f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chart|Colours")
	FLinearColor StaleColor = FLinearColor(0.3f, 0.2f, 0.1f, 0.55f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chart|Colours")
	FLinearColor CourseColor = FLinearColor(0.6f, 0.08f, 0.04f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chart|Colours")
	FLinearColor CurrentColor = FLinearColor(0.05f, 0.3f, 0.35f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chart")
	FText Title = NSLOCTEXT("TBChart", "Title", "Chart");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chart")
	FText Hint = NSLOCTEXT("TBChart", "Hint", "[LMB] two points: course    [RMB] clear course    [M] close");

private:
	/** World (X north, Y east) <-> chart screen mapping for the current contents. */
	struct FView
	{
		FVector2f PanelMin, PanelMax;   // parchment, local px
		FVector2f MapMin, MapMax;       // drawn sea, local px
		FVector2D Centre = FVector2D::ZeroVector; // world X, Y at the map centre
		float Scale = 1.f;              // px per cm
		FVector2f ToScreen(const FVector& World) const;
		FVector ToWorld(const FVector2f& Screen) const;
	};
	FView ComputeView(const FGeometry& Geometry) const;

	/** The ship to mark: the one possessed, stood on, or the home ship. */
	const class ATBShip* GetOwnShip() const;

	bool bHasPending = false;
	FVector PendingFrom = FVector::ZeroVector;
};
