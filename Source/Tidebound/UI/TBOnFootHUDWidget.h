#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TBOnFootHUDWidget.generated.h"

class ATBCharacter;
class UInputAction;

/**
 * On-foot HUD (Phase 2 spec 10), drawn in NativePaint like the ship HUD: a crosshair dot and the interaction prompt
 * ("E  Take the helm") for the character's focus. Draws nothing unless the owning player possesses an ATBCharacter.
 * T10 adds the ship status strip. WBP_OnFootHUD is an empty child for later styling.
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

private:
	UPROPERTY(Transient)
	TObjectPtr<const UInputAction> InteractAction;
};
