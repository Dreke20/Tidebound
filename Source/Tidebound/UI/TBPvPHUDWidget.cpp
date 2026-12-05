#include "UI/TBPvPHUDWidget.h"
#include "Core/TBPlayerState.h"
#include "Core/TBShipPlayerController.h"
#include "Core/TBPvP.h"
#include "Core/TBNetSettings.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Characters/TBCharacter.h"
#include "Survival/TBVitalsComponent.h"
#include "Components/CapsuleComponent.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Camera/PlayerCameraManager.h"
#include "EngineUtils.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

#define LOCTEXT_NAMESPACE "TBPvPHUD"

void UTBPvPHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

int32 UTBPvPHUDWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	const APlayerController* PC = GetOwningPlayer();
	const ATBPlayerState* Player = PC ? PC->GetPlayerState<ATBPlayerState>() : nullptr;
	if (!Player || !PC->GetPawn())
	{
		return LayerId;
	}
	const int32 Layer = LayerId + 1;
	PaintNameplates(AllottedGeometry, OutDrawElements, Layer);
	PaintFlagPlate(*Player, AllottedGeometry, OutDrawElements, Layer);
	PaintNotice(AllottedGeometry, OutDrawElements, Layer);
	return Layer + 3;
}

void UTBPvPHUDWidget::PaintPennant(const ATBPlayerState& Player, const FVector2f& TopLeft, const FVector2f& Size, float Alpha,
	const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 Layer) const
{
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("GenericWhiteBox");
	const ETBFlagState State = Player.GetFlagState();
	const bool bChanging = State == ETBFlagState::Raising || State == ETBFlagState::Lowering;
	auto WithAlpha = [Alpha](FLinearColor C) { C.A *= Alpha; return C; };

	// Staff, then the fly: columns shrinking toward the tip make the triangle.
	FSlateDrawElement::MakeBox(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(FVector2f(2.f, Size.Y + 6.f),
		FSlateLayoutTransform(TopLeft - FVector2f(2.f, 2.f))), White, ESlateDrawEffect::None, WithAlpha(InkColor));
	const float Step = 1.f;
	for (float X = 0.f; X < Size.X; X += Step)
	{
		const float H = Size.Y * (1.f - X / Size.X);
		FLinearColor Col = State == ETBFlagState::Up ? FlagUpColor : FlagDownColor;
		if (bChanging)
		{
			Col = (FMath::FloorToInt(X / StripeWidth) % 2 == 0) ? FlagUpColor : FlagDownColor;
		}
		FSlateDrawElement::MakeBox(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(FVector2f(Step, FMath::Max(H, 1.f)),
			FSlateLayoutTransform(TopLeft + FVector2f(X, (Size.Y - H) * 0.5f))), White, ESlateDrawEffect::None, WithAlpha(Col));
	}
}

void UTBPvPHUDWidget::PaintFlagPlate(const ATBPlayerState& Player, const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements,
	int32 Layer) const
{
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("GenericWhiteBox");
	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", FlagFontSize);
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();

	FString Text;
	const int32 Seconds = FMath::CeilToInt(Player.GetFlagSecondsLeft());
	switch (Player.GetFlagState())
	{
	case ETBFlagState::Down:     Text = LOCTEXT("Down", "Colours down").ToString(); break;
	case ETBFlagState::Raising:  Text = FText::Format(LOCTEXT("Raising", "Raising flag {0} s"), Seconds).ToString(); break;
	case ETBFlagState::Up:       Text = LOCTEXT("Up", "Colours flying").ToString(); break;
	case ETBFlagState::Lowering: Text = FText::Format(LOCTEXT("Lowering", "Lowering flag {0} s"), Seconds).ToString(); break;
	}

	const FVector2f TextSize = Measure->Measure(Text, Font);
	const FVector2f Pennant(FlagPennantSize);
	const FVector2f Pad(10.f, 6.f);
	const float Gap = 10.f;
	const FVector2f Plate(Pad.X * 2.f + Pennant.X + Gap + TextSize.X, Pad.Y * 2.f + FMath::Max(Pennant.Y + 4.f, TextSize.Y));
	const FVector2f Screen = FVector2f(AllottedGeometry.GetLocalSize());
	const FVector2f Pos(Screen.X - FlagPlateOffset.X - Plate.X, Screen.Y - FlagPlateOffset.Y - Plate.Y);
	const float Border = 2.f;

	FSlateDrawElement::MakeBox(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(Plate + FVector2f(Border, Border) * 2.f,
		FSlateLayoutTransform(Pos - FVector2f(Border, Border))), White, ESlateDrawEffect::None, BrassColor);
	FSlateDrawElement::MakeBox(OutDrawElements, Layer + 1, AllottedGeometry.ToPaintGeometry(Plate, FSlateLayoutTransform(Pos)), White,
		ESlateDrawEffect::None, ParchmentColor);
	PaintPennant(Player, Pos + FVector2f(Pad.X + 2.f, (Plate.Y - Pennant.Y) * 0.5f), Pennant, 1.f, AllottedGeometry, OutDrawElements, Layer + 2);
	FSlateDrawElement::MakeText(OutDrawElements, Layer + 2, AllottedGeometry.ToPaintGeometry(TextSize,
		FSlateLayoutTransform(Pos + FVector2f(Pad.X + Pennant.X + Gap, (Plate.Y - TextSize.Y) * 0.5f))), Text, Font, ESlateDrawEffect::None, InkColor);
}

void UTBPvPHUDWidget::PaintNameplates(const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 Layer) const
{
	const APlayerController* PC = GetOwningPlayer();
	UWorld* World = GetWorld();
	if (!PC || !World || !PC->PlayerCameraManager)
	{
		return;
	}
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("GenericWhiteBox");
	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", NameplateFontSize);
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const FVector Camera = PC->PlayerCameraManager->GetCameraLocation();
	const ATBCharacter* Me = Cast<ATBCharacter>(PC->GetPawn());
	const bool bSpyglass = Me && Me->IsSpyglassZoomed();
	const FVector2f Screen = FVector2f(AllottedGeometry.GetLocalSize());

	for (TActorIterator<ATBCharacter> It(World); It; ++It)
	{
		const ATBCharacter* Other = *It;
		const ATBPlayerState* Player = TBPvP::GetCharacterPlayer(Other);
		const UTBVitalsComponent* Vitals = Other->GetVitals();
		if (!Player || Player == PC->PlayerState || Other->IsHidden() || (Vitals && Vitals->IsDead()))
		{
			continue;
		}
		const float HalfHeight = Other->GetCapsuleComponent() ? Other->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
		const FVector Head = Other->GetActorLocation() + FVector(0.0, 0.0, HalfHeight + NameplateHeight);
		const float Dist = FVector::Dist(Camera, Head);
		float Alpha = 1.f;
		if (!bSpyglass)
		{
			const float FadeFrom = NameplateRange * NameplateFadeStart;
			Alpha = Dist <= FadeFrom ? 1.f : 1.f - FMath::Clamp((Dist - FadeFrom) / FMath::Max(NameplateRange - FadeFrom, 1.f), 0.f, 1.f);
		}
		FVector2D ScreenPos;
		if (Alpha <= 0.01f || !UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, Head, ScreenPos, /*bPlayerViewportRelative*/ true))
		{
			continue;
		}
		const FVector2f At(ScreenPos);
		if (At.X < -100.f || At.Y < -50.f || At.X > Screen.X + 100.f || At.Y > Screen.Y + 50.f)
		{
			continue;
		}

		// Name in the player's colour, with a flag mark before it; the health bar under.
		const FString Name = Player->GetPlayerName();
		const FVector2f NameSize = Measure->Measure(Name, Font);
		const FVector2f Mark(NameplateFontSize * 1.2f, NameplateFontSize * 0.75f);
		const float Gap = 4.f;
		const float RowW = Mark.X + Gap + NameSize.X;
		const FVector2f RowPos(At.X - RowW * 0.5f, At.Y - NameSize.Y - NameplateBarSize.Y - 3.f);
		PaintPennant(*Player, RowPos + FVector2f(2.f, (NameSize.Y - Mark.Y) * 0.5f), Mark, Alpha, AllottedGeometry, OutDrawElements, Layer);
		FLinearColor Shadow(0.f, 0.f, 0.f, 0.7f * Alpha);
		FLinearColor NameCol = Player->GetPlayerColor();
		NameCol.A = Alpha;
		const FVector2f NamePos = RowPos + FVector2f(Mark.X + Gap, 0.f);
		FSlateDrawElement::MakeText(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(NameSize, FSlateLayoutTransform(NamePos + FVector2f(1.f, 1.f))),
			Name, Font, ESlateDrawEffect::None, Shadow);
		FSlateDrawElement::MakeText(OutDrawElements, Layer + 1, AllottedGeometry.ToPaintGeometry(NameSize, FSlateLayoutTransform(NamePos)),
			Name, Font, ESlateDrawEffect::None, NameCol);

		if (Vitals && Vitals->GetMaxHealth() > 0.f)
		{
			const FVector2f Bar(NameplateBarSize);
			const FVector2f BarPos(At.X - Bar.X * 0.5f, RowPos.Y + NameSize.Y + 2.f);
			FLinearColor Back = InkColor;
			Back.A = 0.75f * Alpha;
			FLinearColor Fill = NameplateHealthColor;
			Fill.A *= Alpha;
			const float Share = FMath::Clamp(Vitals->GetHealth() / Vitals->GetMaxHealth(), 0.f, 1.f);
			FSlateDrawElement::MakeBox(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(Bar + FVector2f(2.f, 2.f), FSlateLayoutTransform(BarPos - FVector2f(1.f, 1.f))),
				White, ESlateDrawEffect::None, Back);
			FSlateDrawElement::MakeBox(OutDrawElements, Layer + 1, AllottedGeometry.ToPaintGeometry(FVector2f(Bar.X * Share, Bar.Y), FSlateLayoutTransform(BarPos)),
				White, ESlateDrawEffect::None, Fill);
		}
	}
}

void UTBPvPHUDWidget::PaintNotice(const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 Layer) const
{
	const ATBShipPlayerController* PC = Cast<ATBShipPlayerController>(GetOwningPlayer());
	const UWorld* World = GetWorld();
	if (!PC || !World)
	{
		return;
	}
	FString Text;
	float Alpha = 1.f;
	// Nothing heard from the server for a while: say so (the engine gives up after its connection timeout, and the
	// front-end then rejoins).
	const UNetDriver* Driver = World->GetNetDriver();
	const UNetConnection* Server = World->GetNetMode() == NM_Client && Driver ? Driver->ServerConnection.Get() : nullptr;
	if (Server && FPlatformTime::Seconds() - Server->LastReceiveRealtime > GetDefault<UTBNetSettings>()->ConnectionQuietNotice)
	{
		Text = LOCTEXT("ConnectionLost", "Connection lost - reconnecting").ToString();
	}
	else
	{
		const float Age = static_cast<float>(World->GetTimeSeconds() - PC->GetNoticeTime());
		if (PC->GetNotice().IsEmpty() || Age < 0.f || Age > NoticeTime)
		{
			return;
		}
		Alpha = FMath::Clamp(NoticeTime - Age, 0.f, 1.f);
		Text = PC->GetNotice().ToString();
	}
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("GenericWhiteBox");
	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", NoticeFontSize);
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const FVector2f Size = Measure->Measure(Text, Font);
	const FVector2f Screen = FVector2f(AllottedGeometry.GetLocalSize());
	const FVector2f Pos(Screen.X * 0.5f - Size.X * 0.5f, Screen.Y * 0.5f + NoticeOffsetY);
	const FVector2f Pad(12.f, 4.f);
	FSlateDrawElement::MakeBox(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(Size + Pad * 2.f, FSlateLayoutTransform(Pos - Pad)), White,
		ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.45f * Alpha));
	FLinearColor Col = NoticeColor;
	Col.A *= Alpha;
	FSlateDrawElement::MakeText(OutDrawElements, Layer + 1, AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(Pos)), Text, Font,
		ESlateDrawEffect::None, Col);
}

#undef LOCTEXT_NAMESPACE
