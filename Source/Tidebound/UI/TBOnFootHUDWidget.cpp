#include "UI/TBOnFootHUDWidget.h"
#include "Characters/TBCharacter.h"
#include "Interaction/TBInteractableComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

#define LOCTEXT_NAMESPACE "TBOnFootHUD"

void UTBOnFootHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

ATBCharacter* UTBOnFootHUDWidget::GetCharacter() const
{
	return Cast<ATBCharacter>(GetOwningPlayerPawn());
}

FText UTBOnFootHUDWidget::GetInteractKeyText() const
{
	const ULocalPlayer* Player = GetOwningLocalPlayer();
	const UEnhancedInputLocalPlayerSubsystem* Subsystem = Player ? Player->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (!Subsystem || !InteractAction)
	{
		return LOCTEXT("NoKey", "?");
	}
	const TArray<FKey> Keys = Subsystem->QueryKeysMappedToAction(InteractAction);
	for (const FKey& Key : Keys)
	{
		if (!Key.IsGamepadKey())
		{
			return Key.GetDisplayName();
		}
	}
	return Keys.Num() > 0 ? Keys[0].GetDisplayName() : LOCTEXT("NoKey", "?");
}

int32 UTBOnFootHUDWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	const ATBCharacter* Character = GetCharacter();
	if (!Character)
	{
		return LayerId;
	}

	const int32 Layer = LayerId + 1;
	const FVector2f Centre = FVector2f(AllottedGeometry.GetLocalSize()) * 0.5f;
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("GenericWhiteBox");
	const UTBInteractableComponent* Focus = Character->GetInteractFocus();

	// Crosshair dot.
	const FVector2f Dot(CrosshairSize, CrosshairSize);
	FSlateDrawElement::MakeBox(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(Dot, FSlateLayoutTransform(Centre - Dot * 0.5f)), White,
		ESlateDrawEffect::None, Focus ? CrosshairFocusColor : CrosshairColor);

	if (!Focus)
	{
		return Layer;
	}

	// Prompt: "[E]  Take the helm", centred under the crosshair.
	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", FontSize);
	const FString Key = FString::Printf(TEXT("[%s]  "), *GetInteractKeyText().ToString());
	const FString Text = Focus->GetPrompt(Character).ToString();
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const FVector2f KeySize = Measure->Measure(Key, Font);
	const FVector2f TextSize = Measure->Measure(Text, Font);
	FVector2f Pen(Centre.X - (KeySize.X + TextSize.X) * 0.5f, Centre.Y + PromptOffsetY);

	const FVector2f Pad(10.f, 4.f);
	FSlateDrawElement::MakeBox(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(FVector2f(KeySize.X + TextSize.X, KeySize.Y) + Pad * 2.f,
		FSlateLayoutTransform(Pen - Pad)), White, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.45f));
	FSlateDrawElement::MakeText(OutDrawElements, Layer + 1, AllottedGeometry.ToPaintGeometry(KeySize, FSlateLayoutTransform(Pen)), Key, Font,
		ESlateDrawEffect::None, KeyColor);
	Pen.X += KeySize.X;
	FSlateDrawElement::MakeText(OutDrawElements, Layer + 1, AllottedGeometry.ToPaintGeometry(TextSize, FSlateLayoutTransform(Pen)), Text, Font,
		ESlateDrawEffect::None, TextColor);
	return Layer + 1;
}

#undef LOCTEXT_NAMESPACE
