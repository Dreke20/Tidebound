#include "UI/TBChartWidget.h"
#include "World/TBChartSubsystem.h"
#include "Core/TBGameState.h"
#include "World/TBCurrentManager.h"
#include "World/TBIsland.h"
#include "Characters/TBCharacter.h"
#include "Ships/TBShip.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "TBChart"

FVector2f UTBChartWidget::FView::ToScreen(const FVector& World) const
{
	const FVector2f Mid = (MapMin + MapMax) * 0.5f;
	return FVector2f(Mid.X + float(World.Y - Centre.Y) * Scale, Mid.Y - float(World.X - Centre.X) * Scale);
}

FVector UTBChartWidget::FView::ToWorld(const FVector2f& Screen) const
{
	const FVector2f Mid = (MapMin + MapMax) * 0.5f;
	return FVector(Centre.X - (Screen.Y - Mid.Y) / Scale, Centre.Y + (Screen.X - Mid.X) / Scale, 0.0);
}

void UTBChartWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::Collapsed); // the player controller shows it
}

const ATBShip* UTBChartWidget::GetOwnShip() const
{
	const APawn* Pawn = GetOwningPlayerPawn();
	if (const ATBShip* Ship = Cast<ATBShip>(Pawn))
	{
		return Ship;
	}
	const ATBCharacter* Char = Cast<ATBCharacter>(Pawn);
	if (!Char)
	{
		return nullptr;
	}
	return Char->GetCurrentShip() ? Char->GetCurrentShip() : Char->GetHomeShip();
}

UTBChartWidget::FView UTBChartWidget::ComputeView(const FGeometry& Geometry) const
{
	FView View;
	const FVector2f Size = FVector2f(Geometry.GetLocalSize());
	View.PanelMin = FVector2f(ScreenMargin, ScreenMargin);
	View.PanelMax = Size - FVector2f(ScreenMargin, ScreenMargin);
	View.MapMin = View.PanelMin + FVector2f(InnerMargin, InnerMargin);
	View.MapMax = View.PanelMax - FVector2f(InnerMargin, InnerMargin);

	// Everything to show: charted islands as last seen, you, your ship, the course line.
	FBox2D Box(ForceInit);
	if (const UTBChartSubsystem* Chart = UTBChartSubsystem::Get(this))
	{
		for (const FTBChartEntry& E : Chart->GetEntries())
		{
			Box += FVector2D(E.Location.X - E.HalfSize.X, E.Location.Y - E.HalfSize.Y);
			Box += FVector2D(E.Location.X + E.HalfSize.X, E.Location.Y + E.HalfSize.Y);
		}
		if (Chart->HasCourse())
		{
			Box += FVector2D(Chart->GetCourseFrom());
			Box += FVector2D(Chart->GetCourseTo());
		}
	}
	if (const APawn* Pawn = GetOwningPlayerPawn())
	{
		Box += FVector2D(Pawn->GetActorLocation());
	}
	if (const ATBShip* Ship = GetOwnShip())
	{
		Box += FVector2D(Ship->GetActorLocation());
	}
	if (!Box.bIsValid)
	{
		Box += FVector2D::ZeroVector;
	}
	const FVector2D Extent = Box.GetExtent() * (1.0 + ViewPadding);
	const double HalfSpan = FMath::Max3(Extent.X, Extent.Y, double(MinSpan) * 0.5);
	View.Centre = Box.GetCenter();
	const FVector2f MapSize = View.MapMax - View.MapMin;
	View.Scale = FMath::Min(MapSize.X, MapSize.Y) * 0.5f / float(HalfSpan);
	return View;
}

FReply UTBChartWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	UTBChartSubsystem* Chart = UTBChartSubsystem::Get(this);
	if (!Chart)
	{
		return FReply::Handled();
	}
	if (InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
	{
		Chart->ClearCourse();
		bHasPending = false;
		return FReply::Handled();
	}
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		const FView View = ComputeView(InGeometry);
		const FVector2f Local = FVector2f(InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition()));
		const FVector Point = View.ToWorld(Local);
		if (!bHasPending)
		{
			PendingFrom = Point;
			bHasPending = true;
		}
		else
		{
			Chart->SetCourse(PendingFrom, Point);
			bHasPending = false;
		}
	}
	return FReply::Handled();
}

int32 UTBChartWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	const UTBChartSubsystem* Chart = UTBChartSubsystem::Get(this);
	const UWorld* World = GetWorld();
	if (!Chart || !World)
	{
		return LayerId;
	}

	const int32 Layer = LayerId + 1;
	const FView View = ComputeView(AllottedGeometry);
	const FPaintGeometry Geo = AllottedGeometry.ToPaintGeometry();
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("GenericWhiteBox");
	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Regular", FontSize);
	const FSlateFontInfo Bold = FCoreStyle::GetDefaultFontStyle("Bold", FontSize);
	const FSlateFontInfo TitleFont = FCoreStyle::GetDefaultFontStyle("Bold", TitleFontSize);
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const float Now = static_cast<float>(ATBGameState::GetSyncedTime(World)); // entries carry the server's time

	auto Box = [&](const FVector2f& Pos, const FVector2f& Size, const FLinearColor& Col, int32 L)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, L, AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(Pos)), White, ESlateDrawEffect::None, Col);
	};
	auto Lines = [&](const TArray<FVector2f>& Pts, const FLinearColor& Col, float Thickness)
	{
		FSlateDrawElement::MakeLines(OutDrawElements, Layer + 1, Geo, Pts, ESlateDrawEffect::None, Col, true, Thickness);
	};
	// Text at Pos; Align 0 = left, 0.5 = centred.
	auto Text = [&](const FString& S, FVector2f Pos, const FSlateFontInfo& F, const FLinearColor& Col, float Align = 0.f)
	{
		const FVector2f Size = Measure->Measure(S, F);
		Pos.X -= Size.X * Align;
		FSlateDrawElement::MakeText(OutDrawElements, Layer + 2, AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(Pos)), S, F, ESlateDrawEffect::None, Col);
	};
	auto Arrow = [&](const FVector2f& From, const FVector2f& To, const FLinearColor& Col, float Thickness)
	{
		Lines({ From, To }, Col, Thickness);
		const FVector2f Dir = (To - From).GetSafeNormal();
		const FVector2f Perp(-Dir.Y, Dir.X);
		Lines({ To - Dir * 12.f + Perp * 7.f, To, To - Dir * 12.f - Perp * 7.f }, Col, Thickness);
	};

	// --- Parchment and brass frame ---------------------------------------------------
	Box(View.PanelMin, View.PanelMax - View.PanelMin, ParchmentColor, Layer);
	for (const float Inset : { 6.f, 14.f })
	{
		const FVector2f A = View.PanelMin + FVector2f(Inset, Inset), B = View.PanelMax - FVector2f(Inset, Inset);
		Lines({ A, FVector2f(B.X, A.Y), B, FVector2f(A.X, B.Y), A }, BrassColor, Inset < 10.f ? 3.f : 1.5f);
	}
	Text(Title.ToString(), FVector2f((View.PanelMin.X + View.PanelMax.X) * 0.5f, View.PanelMin.Y + 18.f), TitleFont, InkColor, 0.5f);
	Text(Hint.ToString(), FVector2f((View.PanelMin.X + View.PanelMax.X) * 0.5f, View.PanelMax.Y - 40.f), Font, InkColor, 0.5f);

	// --- Grid --------------------------------------------------------------------------
	{
		const FVector WorldMin = View.ToWorld(FVector2f(View.MapMin.X, View.MapMax.Y)); // south-west
		const FVector WorldMax = View.ToWorld(FVector2f(View.MapMax.X, View.MapMin.Y)); // north-east
		for (double X = FMath::CeilToDouble(WorldMin.X / GridStep) * GridStep; X <= WorldMax.X; X += GridStep)
		{
			const float Y = View.ToScreen(FVector(X, 0.0, 0.0)).Y;
			Lines({ FVector2f(View.MapMin.X, Y), FVector2f(View.MapMax.X, Y) }, GridColor, 1.f);
		}
		for (double Y = FMath::CeilToDouble(WorldMin.Y / GridStep) * GridStep; Y <= WorldMax.Y; Y += GridStep)
		{
			const float X = View.ToScreen(FVector(0.0, Y, 0.0)).X;
			Lines({ FVector2f(X, View.MapMin.Y), FVector2f(X, View.MapMax.Y) }, GridColor, 1.f);
		}
		// Scale bar: one grid step.
		const FVector2f S0(View.MapMin.X, View.MapMax.Y - 8.f);
		const FVector2f S1 = S0 + FVector2f(GridStep * View.Scale, 0.f);
		Lines({ S0 - FVector2f(0.f, 5.f), S0, S1, S1 - FVector2f(0.f, 5.f) }, InkColor, 2.f);
		Text(FString::Printf(TEXT("%.0f m"), GridStep / 100.f), S1 + FVector2f(8.f, -10.f), Font, InkColor);
	}

	// --- Islands, as last seen -----------------------------------------------------------
	for (const FTBChartEntry& E : Chart->GetEntries())
	{
		const float Age = Now - E.SeenTime;
		const bool bStale = Age > StaleTime;
		const FVector2f C = View.ToScreen(E.Location);
		const FVector2f R(FMath::Max(4.f, float(E.HalfSize.Y) * View.Scale), FMath::Max(4.f, float(E.HalfSize.X) * View.Scale));
		constexpr int32 Segs = 40;
		const FLinearColor Col = bStale ? StaleColor : InkColor;
		auto Rim = [&](int32 i) { const float A = UE_TWO_PI * i / Segs; return C + FVector2f(FMath::Cos(A) * R.X, FMath::Sin(A) * R.Y); };
		if (bStale)
		{
			for (int32 i = 0; i < Segs; i += 2)
			{
				Lines({ Rim(i), Rim(i + 1) }, Col, 1.5f); // dashed: the island has likely drifted from here
			}
		}
		else
		{
			TArray<FVector2f> Outline;
			for (int32 i = 0; i <= Segs; ++i)
			{
				Outline.Add(Rim(i));
			}
			Lines(Outline, Col, 2.5f);
		}
		FString When;
		if (Age <= InSightTime)
		{
			When = LOCTEXT("InSight", "in sight").ToString();
		}
		else if (Age < 60.f)
		{
			When = FText::Format(LOCTEXT("SecsAgo", "seen {0} s ago"), FText::AsNumber(FMath::FloorToInt(Age))).ToString();
		}
		else
		{
			When = FText::Format(LOCTEXT("MinsAgo", "seen {0} min ago"), FText::AsNumber(FMath::FloorToInt(Age / 60.f))).ToString();
		}
		if (bStale)
		{
			When += LOCTEXT("Drifted", " - it will have drifted").ToString();
		}
		Text(E.Name.ToString(), C + FVector2f(0.f, R.Y + 4.f), Bold, Col, 0.5f);
		Text(When, C + FVector2f(0.f, R.Y + 4.f + FontSize * 1.4f), Font, Col, 0.5f);
	}

	// --- Course line ------------------------------------------------------------------------
	if (Chart->HasCourse())
	{
		const FVector2f A = View.ToScreen(Chart->GetCourseFrom()), B = View.ToScreen(Chart->GetCourseTo());
		Arrow(A, B, CourseColor, 2.5f);
		Text(FString::Printf(TEXT("Course %03d°"), FMath::RoundToInt(Chart->GetCourseBearing()) % 360), (A + B) * 0.5f + FVector2f(10.f, -FontSize * 1.6f), Bold, CourseColor);
	}
	if (bHasPending)
	{
		const FVector2f P = View.ToScreen(PendingFrom);
		Lines({ P + FVector2f(-6.f, 0.f), P + FVector2f(6.f, 0.f) }, CourseColor, 2.f);
		Lines({ P + FVector2f(0.f, -6.f), P + FVector2f(0.f, 6.f) }, CourseColor, 2.f);
	}

	// --- Your ship and you ---------------------------------------------------------------------
	if (const ATBShip* Ship = GetOwnShip())
	{
		const FVector2f C = View.ToScreen(Ship->GetActorLocation());
		const float Yaw = FMath::DegreesToRadians(Ship->GetActorRotation().Yaw);
		const FVector2f Fwd(FMath::Sin(Yaw), -FMath::Cos(Yaw)); // yaw 0 = north = up
		const FVector2f Side(-Fwd.Y, Fwd.X);
		Lines({ C + Fwd * 14.f, C - Fwd * 9.f + Side * 6.f, C - Fwd * 9.f - Side * 6.f, C + Fwd * 14.f }, BrassColor, 2.5f);
		Text(Ship->GetShipDisplayName().ToString(), C + FVector2f(12.f, 4.f), Font, BrassColor);
	}
	if (const ATBCharacter* Char = Cast<ATBCharacter>(GetOwningPlayerPawn()))
	{
		const FVector2f C = View.ToScreen(Char->GetActorLocation());
		Box(C - FVector2f(4.f, 4.f), FVector2f(8.f, 8.f), CourseColor, Layer + 1);
		Text(LOCTEXT("You", "You").ToString(), C + FVector2f(8.f, -FontSize * 1.5f), Font, CourseColor);
	}

	// --- North arrow and current (top right) ------------------------------------------------
	const FVector2f Rose(View.PanelMax.X - InnerMargin - 70.f, View.PanelMin.Y + InnerMargin + 40.f);
	Arrow(Rose + FVector2f(0.f, 28.f), Rose - FVector2f(0.f, 28.f), InkColor, 3.f);
	Text(TEXT("N"), Rose - FVector2f(0.f, 28.f + TitleFontSize * 1.4f), TitleFont, InkColor, 0.5f);
	if (const ATBCurrentManager* Current = ATBCurrentManager::Find(this))
	{
		const APawn* Pawn = GetOwningPlayerPawn();
		const FVector V = Current->GetCurrentAt(Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector);
		if (V.SizeSquared2D() > KINDA_SMALL_NUMBER)
		{
			const FVector2f Dir = FVector2f(float(V.Y), -float(V.X)).GetSafeNormal();
			const FVector2f CC = Rose + FVector2f(0.f, 110.f);
			Arrow(CC - Dir * 30.f, CC + Dir * 30.f, CurrentColor, 3.f);
			Text(FString::Printf(TEXT("Current %.1f m/s"), V.Size2D()), CC + FVector2f(0.f, 38.f), Font, CurrentColor, 0.5f);
		}
	}
	return Layer + 3;
}

#undef LOCTEXT_NAMESPACE
