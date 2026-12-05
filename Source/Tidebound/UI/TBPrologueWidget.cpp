#include "UI/TBPrologueWidget.h"
#include "Prologue/TBPrologueDirector.h"
#include "Prologue/TBPrologueData.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

void UTBPrologueWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

int32 UTBPrologueWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	const UTBPrologueDirector* Director = UTBPrologueDirector::Get(this);
	const UTBPrologueData* Data = Director ? Director->GetData() : nullptr;
	if (!Data)
	{
		return LayerId;
	}
	const int32 Layer = LayerId + 1;
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("GenericWhiteBox");
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const FVector2f Screen = AllottedGeometry.GetLocalSize();

	auto Box = [&](int32 L, const FVector2f& Pos, const FVector2f& Size, const FLinearColor& Colour)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, L, AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(Pos)), White,
			ESlateDrawEffect::None, Colour);
	};
	auto Text = [&](int32 L, const FVector2f& Pos, const FString& String, const FSlateFontInfo& Font, const FLinearColor& Colour)
	{
		FSlateDrawElement::MakeText(OutDrawElements, L, AllottedGeometry.ToPaintGeometry(Measure->Measure(String, Font), FSlateLayoutTransform(Pos)),
			String, Font, ESlateDrawEffect::None, Colour);
	};
	auto Centred = [&](int32 L, float Y, const FString& String, const FSlateFontInfo& Font, const FLinearColor& Colour)
	{
		Text(L, FVector2f(Screen.X * 0.5f - Measure->Measure(String, Font).X * 0.5f, Y), String, Font, Colour);
	};

	// ---- Objective slip ----
	bool bDone = false;
	if (const FTBObjective* Objective = Director->GetShownObjective(bDone))
	{
		const FSlateFontInfo HeadFont = FCoreStyle::GetDefaultFontStyle("Bold", HintFontSize - 2);
		const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", ObjectiveFontSize);
		const FSlateFontInfo HintFont = FCoreStyle::GetDefaultFontStyle("Italic", HintFontSize);
		const FString Line = (bDone ? TEXT("✓ ") : TEXT("• ")) + Objective->Text.ToString();
		const FString Hint = bDone ? FString() : Objective->Hint.ToString();
		const FString Head = ObjectiveHeading.ToString();
		const FVector2f HeadSize = Measure->Measure(Head, HeadFont);
		const FVector2f LineSize = Measure->Measure(Line, Font);
		const FVector2f HintSize = Hint.IsEmpty() ? FVector2f::ZeroVector : Measure->Measure(Hint, HintFont);
		const FVector2f Origin(ObjectiveOffset);
		const FVector2f Pad(14.f, 10.f);
		const float Gap = 4.f;
		const FVector2f Inner(FMath::Max3(HeadSize.X, LineSize.X, HintSize.X),
			HeadSize.Y + Gap + LineSize.Y + (Hint.IsEmpty() ? 0.f : Gap + HintSize.Y));
		const FVector2f Size = Inner + Pad * 2.f;
		Box(Layer, Origin - FVector2f(2.f, 2.f), Size + FVector2f(4.f, 4.f), BrassColor); // brass rim
		Box(Layer + 1, Origin, Size, ParchmentColor);
		FVector2f Pen = Origin + Pad;
		Text(Layer + 2, Pen, Head, HeadFont, BrassColor);
		Pen.Y += HeadSize.Y + Gap;
		Text(Layer + 2, Pen, Line, Font, bDone ? DoneColor : InkColor);
		if (!Hint.IsEmpty())
		{
			Pen.Y += LineSize.Y + Gap;
			Text(Layer + 2, Pen, Hint, HintFont, InkColor * FLinearColor(1.f, 1.f, 1.f, 0.8f));
		}
	}

	// ---- Message line ----
	float MessageAge = 0.f;
	const FText Message = Director->GetMessage(MessageAge);
	if (!Message.IsEmpty())
	{
		const float Alpha = FMath::Clamp(MessageAge / 0.5f, 0.f, 1.f) * FMath::Clamp((Data->MessageTime - MessageAge) / 1.f, 0.f, 1.f);
		const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", MessageFontSize);
		const FString String = Message.ToString();
		Centred(Layer + 2, MessageOffsetY + 2.f, String, Font, FLinearColor(0.f, 0.f, 0.f, 0.7f * Alpha)); // shadow
		Centred(Layer + 3, MessageOffsetY, String, Font, MessageColor * FLinearColor(1.f, 1.f, 1.f, Alpha));
	}

	// ---- End card ----
	const float Since = Director->GetTimeSinceEnd();
	if (Since >= 0.f)
	{
		const float Fade = Data->EndFadeTime;
		const float In = Fade > 0.f ? FMath::Clamp(Since / Fade, 0.f, 1.f) : 1.f;
		const float Out = Fade > 0.f ? FMath::Clamp((Fade * 2.f + Data->EndHoldTime - Since) / Fade, 0.f, 1.f) : (Since <= Data->EndHoldTime ? 1.f : 0.f);
		const float Alpha = FMath::Min(In, Out);
		if (Alpha > 0.f)
		{
			Box(Layer + 4, FVector2f::ZeroVector, Screen, FLinearColor(0.f, 0.f, 0.f, EndDarkness * Alpha));
			const FSlateFontInfo TitleFont = FCoreStyle::GetDefaultFontStyle("Bold", EndTitleFontSize);
			const FSlateFontInfo LineFont = FCoreStyle::GetDefaultFontStyle("Regular", EndLineFontSize);
			const FLinearColor Colour = EndTextColor * FLinearColor(1.f, 1.f, 1.f, Alpha);
			const float Y = Screen.Y * 0.38f;
			Centred(Layer + 5, Y, Data->EndTitle.ToString(), TitleFont, Colour);
			const float TitleH = Measure->Measure(TEXT("A"), TitleFont).Y;
			const float LineH = Measure->Measure(TEXT("A"), LineFont).Y;
			Box(Layer + 5, FVector2f(Screen.X * 0.5f - 120.f, Y + TitleH + 10.f), FVector2f(240.f, 2.f), BrassColor * FLinearColor(1.f, 1.f, 1.f, Alpha));
			Centred(Layer + 5, Y + TitleH + 24.f, Director->GetEndTimeText().ToString(), LineFont, Colour);
			Centred(Layer + 5, Y + TitleH + 30.f + LineH, Director->GetEndArrivalText().ToString(), LineFont, Colour);
		}
	}
	return Layer + 5;
}
