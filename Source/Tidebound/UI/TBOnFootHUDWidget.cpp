#include "UI/TBOnFootHUDWidget.h"
#include "Characters/TBCharacter.h"
#include "Characters/TBCharacterMovementComponent.h"
#include "Interaction/TBInteractableComponent.h"
#include "Ships/TBShip.h"
#include "Ships/TBHullComponent.h"
#include "Ships/TBBroadsideComponent.h"
#include "Ships/TBShipLashComponent.h"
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

	PaintShipStrip(*Character, AllottedGeometry, OutDrawElements, Layer);

	if (!Focus)
	{
		return Layer + 1;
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

int32 UTBOnFootHUDWidget::PaintShipStrip(const ATBCharacter& Character, const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements,
	int32 Layer) const
{
	const UTBCharacterMovementComponent* Move = Character.GetTBMovement();
	const bool bInWater = Move && Move->IsOverboard();
	const ATBShip* Ship = bInWater ? Character.GetHomeShip() : (Character.GetCurrentShip() ? Character.GetCurrentShip() : nullptr);
	if (!Ship)
	{
		return Layer;
	}

	const FSlateBrush* White = FCoreStyle::Get().GetBrush("GenericWhiteBox");
	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", StripFontSize);
	const FVector2f Bar(StripBarSize);
	const float RowH = FMath::Max(Bar.Y, StripFontSize * 1.4f) + 3.f;
	FVector2f Pen(StripOffset.X, AllottedGeometry.GetLocalSize().Y - StripOffset.Y);

	auto Text = [&](const FString& S, const FVector2f& Pos, const FLinearColor& Col)
	{
		FSlateDrawElement::MakeText(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(FVector2f(400.f, RowH), FSlateLayoutTransform(Pos)), S, Font,
			ESlateDrawEffect::None, Col);
	};
	auto Row = [&](const FString& Label, float Fraction, const FLinearColor& Fill, const FString& After)
	{
		Text(Label, Pen, TextColor);
		const FVector2f BarPos = Pen + FVector2f(StripLabelWidth, (RowH - Bar.Y) * 0.5f);
		FSlateDrawElement::MakeBox(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(Bar, FSlateLayoutTransform(BarPos)), White,
			ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.45f));
		FSlateDrawElement::MakeBox(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(FVector2f(Bar.X * FMath::Clamp(Fraction, 0.f, 1.f), Bar.Y),
			FSlateLayoutTransform(BarPos)), White, ESlateDrawEffect::None, Fill);
		if (!After.IsEmpty())
		{
			Text(After, Pen + FVector2f(StripLabelWidth + Bar.X + 8.f, 0.f), TextColor);
		}
		Pen.Y += RowH;
	};

	const FString Name = Ship->GetShipDisplayName().ToString();
	Text(bInWater ? FString::Printf(TEXT("In the water - your %s"), *Name) : FString::Printf(TEXT("Aboard: %s"), *Name), Pen, TextColor);
	Pen.Y += RowH;

	if (const UTBHullComponent* Hull = Ship->GetHull())
	{
		const float HP = Hull->GetMaxHullHP() > 0.f ? Hull->GetHullHP() / Hull->GetMaxHullHP() : 0.f;
		Row(TEXT("Hull"), HP, FLinearColor::LerpUsingHSV(HullLowColor, HullColor, FMath::Clamp(HP, 0.f, 1.f)), FString::Printf(TEXT("%.0f"), Hull->GetHullHP()));
		FString FloodNote;
		if (!Hull->IsAfloat())
		{
			FloodNote = Hull->GetHullState() == ETBHullState::Sinking ? TEXT("SINKING") : TEXT("Sunk - respawning");
		}
		else if (Hull->GetLeaks().Num() > 0)
		{
			FloodNote = FString::Printf(TEXT("%d leak(s)"), Hull->GetLeaks().Num());
		}
		Row(TEXT("Flood"), Hull->GetFlooding(), FloodColor, FloodNote);
	}
	for (const ETBBroadsideSide Side : { ETBBroadsideSide::Port, ETBBroadsideSide::Starboard })
	{
		if (const UTBBroadsideComponent* Broadside = Ship->GetBroadside(Side))
		{
			const bool bReady = Broadside->IsLoaded();
			Row(Side == ETBBroadsideSide::Port ? TEXT("Port") : TEXT("Stbd"), bReady ? 1.f : Broadside->GetReloadFraction(),
				bReady ? ReloadReadyColor : ReloadingColor, bReady ? TEXT("ready") : FString());
		}
	}

	// Spec 10: "Lashed to ..." while your ship is lashed (or still hauling the other alongside).
	const UTBShipLashComponent* Lash = Ship->GetLash();
	if (const ATBShip* Partner = Lash ? Lash->GetPartner() : nullptr)
	{
		const FString PartnerName = Partner->GetShipDisplayName().ToString();
		Text(Lash->IsPulling()
			? FString::Printf(TEXT("Hauling alongside: %s  %d%%"), *PartnerName, FMath::RoundToInt(Lash->GetPullAlpha() * 100.f))
			: FString::Printf(TEXT("Lashed to %s"), *PartnerName), Pen, LashedColor);
	}
	return Layer;
}

#undef LOCTEXT_NAMESPACE
