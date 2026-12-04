#include "UI/TBShipHUDWidget.h"
#include "Ships/TBShip.h"
#include "Ships/TBSailComponent.h"
#include "Ships/TBShipMovementComponent.h"
#include "Ships/TBHullComponent.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

#define LOCTEXT_NAMESPACE "TBShipHUD"

namespace
{
	constexpr float MpsToKnots = 1.94384f;

	FVector2f BearingDir(float BearingDeg)
	{
		// Screen space: up = bow (-Y), right = starboard (+X).
		const float Rad = FMath::DegreesToRadians(BearingDeg);
		return FVector2f(FMath::Sin(Rad), -FMath::Cos(Rad));
	}
}

void UTBShipHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

ATBShip* UTBShipHUDWidget::GetShip() const
{
	return Cast<ATBShip>(GetOwningPlayerPawn());
}

float UTBShipHUDWidget::GetRelativeWindBearing() const
{
	const ATBShip* Ship = GetShip();
	const UTBSailComponent* Sails = Ship ? Ship->GetSails() : nullptr;
	if (!Sails)
	{
		return 0.f;
	}
	return Sails->IsWindFromStarboard() ? Sails->GetWindAngle() : -Sails->GetWindAngle();
}

FText UTBShipHUDWidget::GetPointOfSailText() const
{
	const ATBShip* Ship = GetShip();
	const UTBSailComponent* Sails = Ship ? Ship->GetSails() : nullptr;
	if (!Sails)
	{
		return FText::GetEmpty();
	}
	const float Angle = Sails->GetWindAngle();
	if (Angle < 90.f && Sails->GetEfficiency() < IronsEfficiency) return LOCTEXT("Irons", "In irons");
	if (Angle < 70.f)  return LOCTEXT("Close", "Close-hauled");
	if (Angle < 115.f) return LOCTEXT("Beam", "Beam reach");
	if (Angle < 155.f) return LOCTEXT("Broad", "Broad reach");
	return LOCTEXT("Run", "Running");
}

int32 UTBShipHUDWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	const ATBShip* Ship = GetShip();
	const UTBSailComponent* Sails = Ship ? Ship->GetSails() : nullptr;
	if (!Sails)
	{
		return LayerId;
	}

	const int32 Layer = LayerId + 1;
	const FPaintGeometry Geo = AllottedGeometry.ToPaintGeometry();
	const FVector2f Size = FVector2f(AllottedGeometry.GetLocalSize());
	const FVector2f C(DialOffset.X, Size.Y - DialOffset.Y);
	const float R = DialRadius;
	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", FontSize);
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("GenericWhiteBox");

	auto Text = [&](const FString& S, const FVector2f& Pos, const FLinearColor& Col)
	{
		FSlateDrawElement::MakeText(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(FVector2f(400.f, FontSize * 1.6f), FSlateLayoutTransform(Pos)), S, Font, ESlateDrawEffect::None, Col);
	};
	auto Lines = [&](const TArray<FVector2f>& Pts, const FLinearColor& Col, float Thickness)
	{
		FSlateDrawElement::MakeLines(OutDrawElements, Layer, Geo, Pts, ESlateDrawEffect::None, Col, true, Thickness);
	};
	auto Box = [&](const FVector2f& Pos, const FVector2f& BoxSize, const FLinearColor& Col)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(BoxSize, FSlateLayoutTransform(Pos)), White, ESlateDrawEffect::None, Col);
	};

	// --- Wind dial ------------------------------------------------------------
	TArray<FVector2f> Ring;
	constexpr int32 Segments = 48;
	for (int32 i = 0; i <= Segments; ++i)
	{
		Ring.Add(C + BearingDir(360.f * i / Segments) * R);
	}
	Lines(Ring, DialColor, 2.f);

	// Bow tick and a little hull outline (ship always points up).
	Lines(TArray<FVector2f>{ C + FVector2f(0.f, -R), C + FVector2f(0.f, -R - 8.f) }, DialColor, 2.f);
	const float H = R * 0.32f, W = R * 0.11f;
	Lines(TArray<FVector2f>{ C + FVector2f(0.f, -H), C + FVector2f(W, -H * 0.3f), C + FVector2f(W, H), C + FVector2f(-W, H), C + FVector2f(-W, -H * 0.3f), C + FVector2f(0.f, -H) },
		DialColor, 2.f);

	// Wind arrow: from the rim (where the wind comes from) pointing in toward the ship.
	const float Eff = Sails->GetEfficiency();
	const FLinearColor ArrowColor = FLinearColor::LerpUsingHSV(IronsColor, ReachColor, FMath::Clamp(Eff, 0.f, 1.f));
	const FVector2f Dir = BearingDir(GetRelativeWindBearing());
	const FVector2f Tail = C + Dir * (R * 0.95f);
	const FVector2f Tip = C + Dir * (R * 0.45f);
	const FVector2f Back = Dir;                       // from tip back toward the tail
	const FVector2f Perp(-Dir.Y, Dir.X);
	Lines(TArray<FVector2f>{ Tail, Tip }, ArrowColor, 4.f);
	Lines(TArray<FVector2f>{ Tip + Back * 14.f + Perp * 9.f, Tip, Tip + Back * 14.f - Perp * 9.f }, ArrowColor, 4.f);

	// --- Text column right of the dial --------------------------------------
	const float LineH = FontSize * 1.6f;
	FVector2f Pen(C.X + R + 24.f, C.Y - R);

	Text(GetPointOfSailText().ToString(), Pen, ArrowColor);
	Pen.Y += LineH;

	const float Knots = Ship->GetShipMovement() ? Ship->GetShipMovement()->GetForwardSpeed() * MpsToKnots : 0.f;
	Text(FString::Printf(TEXT("%.1f kn"), Knots), Pen, TextColor);
	Pen.Y += LineH * 1.3f;

	// --- Sail level ------------------------------------------------------------
	const float Target = Sails->GetTargetSailLevel();
	const float Level = Sails->GetSailLevel();
	const TCHAR* StepName = Target < 0.25f ? TEXT("Furled") : (Target < 0.75f ? TEXT("Half") : TEXT("Full"));
	const TCHAR* Trend = FMath::IsNearlyEqual(Target, Level, 0.01f) ? TEXT("") : (Target > Level ? TEXT("  raising") : TEXT("  lowering"));
	Text(FString::Printf(TEXT("Sails: %s%s"), StepName, Trend), Pen, TextColor);
	Pen.Y += LineH;

	const FVector2f Bar(SailBarSize);
	Box(Pen, Bar, FLinearColor(0.f, 0.f, 0.f, 0.45f));
	Box(Pen, FVector2f(Bar.X * FMath::Clamp(Level, 0.f, 1.f), Bar.Y), TextColor);
	Box(Pen + FVector2f(Bar.X * 0.5f - 1.f, 0.f), FVector2f(2.f, Bar.Y), FLinearColor(0.f, 0.f, 0.f, 0.8f)); // half-sail mark

	Pen.Y += Bar.Y + LineH * 0.4f;

	// --- Hull (text for now; T15 turns this into bars) -----------------------------
	if (const UTBHullComponent* Hull = Ship->GetHull())
	{
		const bool bDamaged = Hull->GetHullHP() < Hull->GetMaxHullHP() || Hull->GetFlooding() > 0.f || Hull->GetLeaks().Num() > 0;
		if (!Hull->IsAfloat())
		{
			Text(Hull->GetHullState() == ETBHullState::Sinking ? TEXT("SINKING") : TEXT("Sunk - respawning"), Pen, IronsColor);
			Pen.Y += LineH;
		}
		else if (bDamaged)
		{
			const FString Repair = Hull->IsRepairing() ? FString::Printf(TEXT("  repairing %d%%"), FMath::RoundToInt(Hull->GetRepairProgress() * 100.f)) : FString();
			Text(FString::Printf(TEXT("Hull %.0f/%.0f  Flood %d%%  Leaks %d%s"), Hull->GetHullHP(), Hull->GetMaxHullHP(),
				FMath::RoundToInt(Hull->GetFlooding() * 100.f), Hull->GetLeaks().Num(), *Repair), Pen, TextColor);
			Pen.Y += LineH;
		}
	}

	// --- Aim mode -----------------------------------------------------------------
	if (Ship->IsAiming())
	{
		const UTBBroadsideComponent* Aimed = Ship->GetAimedBroadside();
		const TCHAR* SideName = Ship->GetAimSide() == ETBBroadsideSide::Port ? TEXT("Port") : TEXT("Starboard");
		const FString Ready = !Aimed ? FString() : Aimed->IsLoaded() ? FString(TEXT("  ready"))
			: FString::Printf(TEXT("  reloading %d%%"), FMath::RoundToInt(Aimed->GetReloadFraction() * 100.f));
		Text(FString::Printf(TEXT("Aiming %s  %+.1f deg%s"), SideName, Aimed ? Aimed->GetElevation() : 0.f, *Ready), Pen, AimTextColor);
	}

	return Layer;
}

#undef LOCTEXT_NAMESPACE
