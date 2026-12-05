#include "UI/TBShipHUDWidget.h"
#include "Ships/TBShip.h"
#include "Core/TBPlayerState.h"
#include "Ships/TBSailComponent.h"
#include "Ships/TBShipMovementComponent.h"
#include "Ships/TBHullComponent.h"
#include "Ships/TBShipLashComponent.h"
#include "Characters/TBCharacter.h"
#include "Survival/TBVitalsComponent.h"
#include "Interaction/TBAnchorComponent.h"
#include "World/TBChartSubsystem.h"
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

	// Course tick (Phase 3 spec 8): the chart's course bearing, relative to the bow, on the rim.
	const UTBChartSubsystem* Chart = UTBChartSubsystem::Get(Ship);
	if (Chart && Chart->HasCourse())
	{
		const FVector2f CDir = BearingDir(Chart->GetCourseBearing() - Ship->GetActorRotation().Yaw);
		Lines(TArray<FVector2f>{ C + CDir * (R - 10.f), C + CDir * (R + 12.f) }, CourseColor, 5.f);
	}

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

	// --- Notices, stacked upward above the text column so the rows below stay put ----------
	TArray<TPair<FString, FLinearColor>> Notices;
	// Phase 4 spec 10: at the helm of someone else's ship (as crew), whose it is.
	if (const ATBPlayerState* Me = GetOwningPlayerState<ATBPlayerState>(); Ship->GetOwnerPlayer() && Ship->GetOwnerPlayer() != Me)
	{
		Notices.Emplace(FString::Printf(TEXT("%s - %s"), *Ship->GetShipDisplayName().ToString(), *Ship->GetOwnerText(Me)), TextColor);
	}
	// Lashed (spec 10 asks for it on foot; at the helm it matters as much: the pair sails as one).
	const UTBShipLashComponent* Lash = Ship->GetLash();
	if (const ATBShip* Partner = Lash ? Lash->GetPartner() : nullptr)
	{
		const FString PartnerName = Partner->GetShipDisplayName().ToString();
		Notices.Emplace(Lash->IsPulling()
			? FString::Printf(TEXT("Hauling alongside: %s  %d%%"), *PartnerName, FMath::RoundToInt(Lash->GetPullAlpha() * 100.f))
			: FString::Printf(TEXT("Lashed to %s"), *PartnerName), AimTextColor);
	}

	// Anchor (spec 7 / 12): "Anchored off Wreckfall", the sails straining, weighing progress, the T hint.
	const UTBAnchorComponent* Anchor = Ship->GetAnchor();
	if (Anchor && Anchor->IsAnchored())
	{
		const FString Weigh = Anchor->GetWeighProgress() > 0.f
			? FString::Printf(TEXT("  weighing %d%%"), FMath::RoundToInt(Anchor->GetWeighProgress() * 100.f))
			: FString::Printf(TEXT("  (%s)"), *WeighHint.ToString());
		Notices.Emplace(Anchor->GetAnchoredText().ToString() + Weigh, AimTextColor);
		if (Sails->GetSailLevel() > 0.05f)
		{
			Notices.Emplace(TEXT("Sails straining at the anchor"), IronsColor);
		}
	}
	// Newly charted.
	if (Chart && Ship->GetWorld()->GetTimeSeconds() - Chart->GetLastNewlyChartedTime() < ChartedNoticeTime)
	{
		Notices.Emplace(FText::Format(NSLOCTEXT("TBShipHUD", "Charted", "Charted {0}"), Chart->GetLastNewlyChartedName()).ToString(), AimTextColor);
	}
	// Touching bottom.
	if (const UTBShipMovementComponent* Move = Ship->GetShipMovement())
	{
		if (Move->GetGrounding() >= 1.f)
		{
			Notices.Emplace(TEXT("Aground - sail off the slope"), IronsColor);
		}
		else if (Move->GetGrounding() > 0.f)
		{
			Notices.Emplace(TEXT("Shoaling"), AimTextColor);
		}
	}

	for (int32 i = 0; i < Notices.Num(); ++i)
	{
		Text(Notices[i].Key, FVector2f(Pen.X, Pen.Y - LineH * (Notices.Num() - i)), Notices[i].Value);
	}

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

	// --- Status bars: reload (both sides), hull, flooding ---------------------------
	FVector2f SBar(StatusBarSize); // narrowed for the vitals inset
	const FSlateFontInfo SmallFont = FCoreStyle::GetDefaultFontStyle("Bold", FMath::Max(8, FontSize - 4));
	const float RowH = FMath::Max(SBar.Y, SmallFont.Size * 1.4f) + 4.f;
	auto StatusRow = [&](const FString& Label, float Fraction, const FLinearColor& Fill, const FString& After)
	{
		FSlateDrawElement::MakeText(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(FVector2f(StatusLabelWidth, RowH), FSlateLayoutTransform(Pen)),
			Label, SmallFont, ESlateDrawEffect::None, TextColor);
		const FVector2f BarPos = Pen + FVector2f(StatusLabelWidth, (RowH - 4.f - SBar.Y) * 0.5f + 1.f);
		Box(BarPos, SBar, FLinearColor(0.f, 0.f, 0.f, 0.45f));
		Box(BarPos, FVector2f(SBar.X * FMath::Clamp(Fraction, 0.f, 1.f), SBar.Y), Fill);
		if (!After.IsEmpty())
		{
			FSlateDrawElement::MakeText(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(FVector2f(300.f, RowH), FSlateLayoutTransform(Pen + FVector2f(StatusLabelWidth + SBar.X + 8.f, 0.f))),
				After, SmallFont, ESlateDrawEffect::None, TextColor);
		}
		Pen.Y += RowH;
	};

	for (const ETBBroadsideSide BroadsideSide : { ETBBroadsideSide::Port, ETBBroadsideSide::Starboard })
	{
		if (const UTBBroadsideComponent* Broadside = Ship->GetBroadside(BroadsideSide); Broadside && Broadside->HasGuns())
		{
			const bool bReady = Broadside->IsLoaded();
			StatusRow(BroadsideSide == ETBBroadsideSide::Port ? TEXT("Port") : TEXT("Stbd"), bReady ? 1.f : Broadside->GetReloadFraction(),
				bReady ? ReloadReadyColor : ReloadingColor, bReady ? TEXT("ready") : FString());
		}
	}

	if (const UTBHullComponent* Hull = Ship->GetHull())
	{
		const float HP = Hull->GetMaxHullHP() > 0.f ? Hull->GetHullHP() / Hull->GetMaxHullHP() : 0.f;
		StatusRow(TEXT("Hull"), HP, FLinearColor::LerpUsingHSV(IronsColor, HullColor, FMath::Clamp(HP, 0.f, 1.f)),
			FString::Printf(TEXT("%.0f"), Hull->GetHullHP()));

		FString FloodNote;
		if (!Hull->IsAfloat())
		{
			FloodNote = Hull->GetHullState() == ETBHullState::Sinking ? TEXT("SINKING") : TEXT("Sunk - respawning");
		}
		else if (Hull->IsRepairing())
		{
			FloodNote = FString::Printf(TEXT("%d leak(s), repairing %d%%"), Hull->GetLeaks().Num(), FMath::RoundToInt(Hull->GetRepairProgress() * 100.f));
		}
		else if (Hull->GetLeaks().Num() > 0)
		{
			FloodNote = FString::Printf(TEXT("%d leak(s) - R to repair"), Hull->GetLeaks().Num());
		}
		StatusRow(TEXT("Flood"), Hull->GetFlooding(), FloodColor, FloodNote);
	}
	Pen.Y += LineH * 0.3f;

	// --- Vitals inset (the helmsman's) ---------------------------------------------
	const ATBCharacter* Helmsman = Ship->GetHelmsman();
	if (const UTBVitalsComponent* Vitals = Helmsman ? Helmsman->GetVitals() : nullptr)
	{
		const FVector2f Saved = SBar;
		SBar.X = VitalsBarWidth;
		auto Vital = [&](const TCHAR* Label, float Value, const FString& After)
		{
			const bool bDanger = Value <= VitalsDangerLevel;
			StatusRow(Label, Value / 100.f, bDanger ? VitalsDangerColor : VitalsColor, After);
		};
		Vital(TEXT("Health"), Vitals->GetHealth(), FString());
		Vital(TEXT("Hunger"), Vitals->GetHunger(), FString());
		Vital(TEXT("Thirst"), Vitals->GetThirst(), FString());
		Vital(TEXT("Warmth"), Vitals->GetWarmth(), Vitals->IsInWater() ? TEXT("WET") : (Vitals->IsWet() ? TEXT("Damp") : FString()));
		SBar = Saved;
		Pen.Y += LineH * 0.3f;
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
