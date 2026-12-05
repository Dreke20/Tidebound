#include "UI/TBOnFootHUDWidget.h"
#include "Characters/TBCharacter.h"
#include "Characters/TBCharacterMovementComponent.h"
#include "Interaction/TBInteractableComponent.h"
#include "Characters/TBCharacterData.h"
#include "Resources/TBInventoryComponent.h"
#include "Resources/TBResourceData.h"
#include "Survival/TBVitalsComponent.h"
#include "Building/TBBuildComponent.h"
#include "Building/TBBuildableData.h"
#include "Interaction/TBAnchorComponent.h"
#include "World/TBChartSubsystem.h"
#include "World/TBIsland.h"
#include "Ships/TBShip.h"
#include "Ships/TBHullComponent.h"
#include "Ships/TBBroadsideComponent.h"
#include "Ships/TBShipLashComponent.h"
#include "Core/TBPlayerState.h"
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
	PaintResourceRow(*Character, AllottedGeometry, OutDrawElements, Layer);
	PaintVitals(*Character, AllottedGeometry, OutDrawElements, Layer);
	PaintCampToast(*Character, AllottedGeometry, OutDrawElements, Layer);
	PaintSpyglass(*Character, AllottedGeometry, OutDrawElements, Layer);
	if (const UTBBuildComponent* Build = Character->GetBuild(); Build && Build->IsBuilding())
	{
		PaintBuild(*Character, AllottedGeometry, OutDrawElements, Layer);
		return Layer + 2;
	}

	if (!Focus)
	{
		return Layer + 1;
	}

	// Prompt: "[E]  Take the helm", centred under the crosshair.
	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", FontSize);
	const float HoldProgress = Character->GetHoldProgress();
	const bool bHold = Focus->GetHoldTime(Character) > 0.f;
	const bool bBlocked = Focus->IsBlocked(Character); // a reason, not a use: no key
	const FString Key = bBlocked ? FString() : (bHold ? TEXT("Hold [") : TEXT("[")) + GetInteractKeyText().ToString() + TEXT("]  ");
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

	// Hold progress: a bar along the bottom edge of the prompt box.
	if (HoldProgress >= 0.f)
	{
		const float Width = KeySize.X + TextSize.X + Pad.X * 2.f;
		const FVector2f BarPos(Centre.X - Width * 0.5f, Pen.Y + KeySize.Y + Pad.Y);
		FSlateDrawElement::MakeBox(OutDrawElements, Layer + 1, AllottedGeometry.ToPaintGeometry(FVector2f(Width * HoldProgress, HoldBarHeight),
			FSlateLayoutTransform(BarPos)), White, ESlateDrawEffect::None, HoldColor);
	}
	return Layer + 1;
}

void UTBOnFootHUDWidget::PaintVitals(const ATBCharacter& Character, const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements,
	int32 Layer) const
{
	const UTBVitalsComponent* Vitals = Character.GetVitals();
	if (!Vitals || !Vitals->bVitalsActive)
	{
		return;
	}
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("GenericWhiteBox");
	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", GaugeFontSize);
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const FVector2f Screen = FVector2f(AllottedGeometry.GetLocalSize());
	const FVector2f Plate(GaugeSize);
	const float LabelH = GaugeFontSize * 1.5f;

	auto Box = [&](const FVector2f& Pos, const FVector2f& Size, const FLinearColor& Col, int32 L)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, L, AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(Pos)), White, ESlateDrawEffect::None, Col);
	};
	auto Label = [&](const FString& Text, const FVector2f& CentreTop, const FLinearColor& Col)
	{
		const FVector2f Size = Measure->Measure(Text, Font);
		FSlateDrawElement::MakeText(OutDrawElements, Layer + 2, AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(FVector2f(CentreTop.X - Size.X * 0.5f, CentreTop.Y))),
			Text, Font, ESlateDrawEffect::None, Col);
	};

	struct FGauge { const TCHAR* Name; float Share; };
	const FGauge Gauges[] = {
		{ TEXT("Health"), Vitals->GetMaxHealth() > 0.f ? Vitals->GetHealth() / Vitals->GetMaxHealth() : 0.f },
		{ TEXT("Hunger"), Vitals->GetHunger() / 100.f },
		{ TEXT("Thirst"), Vitals->GetThirst() / 100.f },
		{ TEXT("Warmth"), Vitals->GetWarmth() / 100.f },
	};
	const int32 Count = UE_ARRAY_COUNT(Gauges);
	const float RowW = Count * Plate.X + (Count - 1) * GaugeSpacing;
	FVector2f Pen(Screen.X - VitalsOffset.X - RowW, Screen.Y - VitalsOffset.Y - Plate.Y);
	const float Border = 2.f;
	for (const FGauge& G : Gauges)
	{
		const float Share = FMath::Clamp(G.Share, 0.f, 1.f);
		// Engraved plate: a brass frame round parchment.
		Box(Pen - FVector2f(Border, Border), Plate + FVector2f(Border, Border) * 2.f, BrassColor, Layer);
		Box(Pen, Plate, ParchmentColor, Layer + 1);
		// Scale: ten ticks, the half and the ends taller.
		const float Inset = 8.f;
		const float ScaleW = Plate.X - Inset * 2.f;
		const float Base = Pen.Y + Plate.Y - 6.f;
		Box(FVector2f(Pen.X + Inset, Base), FVector2f(ScaleW, 1.f), InkColor, Layer + 2);
		for (int32 i = 0; i <= 10; ++i)
		{
			const float Tall = (i % 5 == 0) ? 9.f : 5.f;
			Box(FVector2f(Pen.X + Inset + ScaleW * i / 10.f - 0.5f, Base - Tall), FVector2f(1.f, Tall), InkColor, Layer + 2);
		}
		// Needle.
		const FLinearColor NeedleCol = Share < DangerShare ? DangerColor : InkColor;
		const float NeedleX = Pen.X + Inset + ScaleW * Share;
		Box(FVector2f(NeedleX - 1.5f, Pen.Y + 3.f), FVector2f(3.f, Plate.Y - 6.f), NeedleCol, Layer + 3);
		Box(FVector2f(NeedleX - 4.f, Pen.Y + 2.f), FVector2f(8.f, 3.f), NeedleCol, Layer + 3);
		Label(G.Name, FVector2f(Pen.X + Plate.X * 0.5f, Pen.Y - LabelH - 1.f), TextColor);
		Pen.X += Plate.X + GaugeSpacing;
	}

	// Wet mark over the Warmth gauge.
	if (Vitals->IsWet())
	{
		const FString Text = Vitals->IsInWater() ? TEXT("WET") : TEXT("Damp");
		const FVector2f Size = Measure->Measure(Text, Font);
		const FVector2f Pos(Screen.X - VitalsOffset.X - Plate.X * 0.5f - Size.X * 0.5f - 6.f, Screen.Y - VitalsOffset.Y - Plate.Y - LabelH * 2.f - 6.f);
		Box(Pos - FVector2f(Border, Border), Size + FVector2f(12.f, 4.f) + FVector2f(Border, Border) * 2.f, BrassColor, Layer);
		Box(Pos, Size + FVector2f(12.f, 4.f), WetColor, Layer + 1);
		FSlateDrawElement::MakeText(OutDrawElements, Layer + 2, AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(Pos + FVector2f(6.f, 2.f))),
			Text, Font, ESlateDrawEffect::None, FLinearColor::White);
	}
}

void UTBOnFootHUDWidget::PaintBuild(const ATBCharacter& Character, const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements,
	int32 Layer) const
{
	const UTBBuildComponent* Build = Character.GetBuild();
	const TArray<TObjectPtr<UTBBuildableData>>& List = Build->GetBuildables();
	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", BuildFontSize);
	const FSlateFontInfo SmallFont = FCoreStyle::GetDefaultFontStyle("Regular", FMath::Max(8, BuildFontSize - 3));
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("GenericWhiteBox");
	const FVector2f Size = FVector2f(AllottedGeometry.GetLocalSize());

	// The list: "Build" title, one row per piece ("Fire pit  4 Wood"), the selected one marked, then the key hint.
	TArray<FString> Rows;
	float Width = Measure->Measure(BuildHint.ToString(), SmallFont).X;
	for (const UTBBuildableData* Buildable : List)
	{
		Rows.Add(Buildable ? FString::Printf(TEXT("%s   %s"), *Buildable->GetDisplayNameOrName().ToString(), *Buildable->GetCostString()) : FString());
		Width = FMath::Max(Width, Measure->Measure(TEXT("> ") + Rows.Last(), Font).X);
	}
	const float RowH = BuildFontSize * 1.5f;
	const float Height = RowH * (Rows.Num() + 1) + BuildFontSize * 1.6f;
	FVector2f Pen(BuildListOffset.X, Size.Y * 0.5f + BuildListOffset.Y - Height * 0.5f);
	const FVector2f Pad(12.f, 8.f);
	FSlateDrawElement::MakeBox(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(FVector2f(Width, Height) + Pad * 2.f, FSlateLayoutTransform(Pen - Pad)),
		White, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.45f));
	FSlateDrawElement::MakeText(OutDrawElements, Layer + 1, AllottedGeometry.ToPaintGeometry(FVector2f(Width, RowH), FSlateLayoutTransform(Pen)),
		NSLOCTEXT("TBOnFootHUD", "Build", "Build").ToString(), Font, ESlateDrawEffect::None, KeyColor);
	Pen.Y += RowH;
	for (int32 i = 0; i < Rows.Num(); ++i)
	{
		const bool bSelected = i == Build->GetSelectedIndex();
		const FLinearColor Color = !Build->CanAfford(List[i]) ? UnaffordableColor : (bSelected ? KeyColor : TextColor);
		const FString Row = (bSelected ? TEXT("> ") : TEXT("   ")) + Rows[i];
		FSlateDrawElement::MakeText(OutDrawElements, Layer + 1, AllottedGeometry.ToPaintGeometry(FVector2f(Width, RowH), FSlateLayoutTransform(Pen)),
			Row, Font, ESlateDrawEffect::None, Color);
		Pen.Y += RowH;
	}
	Pen.Y += BuildFontSize * 0.3f;
	FSlateDrawElement::MakeText(OutDrawElements, Layer + 1, AllottedGeometry.ToPaintGeometry(FVector2f(Width, RowH), FSlateLayoutTransform(Pen)),
		BuildHint.ToString(), SmallFont, ESlateDrawEffect::None, TextColor);

	// Under the crosshair: "Place fire pit" or why not.
	const UTBBuildableData* Selected = Build->GetSelected();
	const FString Status = Build->IsPlacementValid() && Selected
		? FString::Printf(TEXT("Place %s"), *Selected->GetDisplayNameOrName().ToString().ToLower())
		: Build->GetInvalidReason().ToString();
	if (Status.IsEmpty())
	{
		return;
	}
	const FSlateFontInfo PromptFont = FCoreStyle::GetDefaultFontStyle("Bold", FontSize);
	const FVector2f StatusSize = Measure->Measure(Status, PromptFont);
	const FVector2f StatusPos(Size.X * 0.5f - StatusSize.X * 0.5f, Size.Y * 0.5f + PromptOffsetY);
	const FVector2f StatusPad(10.f, 4.f);
	FSlateDrawElement::MakeBox(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(StatusSize + StatusPad * 2.f, FSlateLayoutTransform(StatusPos - StatusPad)),
		White, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.45f));
	FSlateDrawElement::MakeText(OutDrawElements, Layer + 1, AllottedGeometry.ToPaintGeometry(StatusSize, FSlateLayoutTransform(StatusPos)), Status, PromptFont,
		ESlateDrawEffect::None, Build->IsPlacementValid() ? TextColor : InvalidColor);
}

void UTBOnFootHUDWidget::PaintCampToast(const ATBCharacter& Character, const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements,
	int32 Layer) const
{
	const UTBBuildComponent* Build = Character.GetBuild();
	const UWorld* World = GetWorld();
	const float Since = Build && World && Build->GetCampEstablishedTime() >= 0.f ? World->GetTimeSeconds() - Build->GetCampEstablishedTime() : -1.f;
	if (Since < 0.f || Since > CampToastTime)
	{
		return;
	}
	const float Alpha = FMath::Clamp((CampToastTime - Since) / 1.f, 0.f, 1.f); // fades out over the last second
	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", CampToastFontSize);
	const FString Text = NSLOCTEXT("TBOnFootHUD", "Camp", "Camp established").ToString();
	const FVector2f TextSize = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Font);
	const FVector2f Pos(AllottedGeometry.GetLocalSize().X * 0.5f - TextSize.X * 0.5f, CampToastOffsetY);
	FSlateDrawElement::MakeText(OutDrawElements, Layer + 1, AllottedGeometry.ToPaintGeometry(TextSize, FSlateLayoutTransform(Pos + FVector2f(2.f, 2.f))), Text, Font,
		ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.6f * Alpha));
	FSlateDrawElement::MakeText(OutDrawElements, Layer + 2, AllottedGeometry.ToPaintGeometry(TextSize, FSlateLayoutTransform(Pos)), Text, Font,
		ESlateDrawEffect::None, KeyColor.CopyWithNewOpacity(Alpha));
}

void UTBOnFootHUDWidget::PaintResourceRow(const ATBCharacter& Character, const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements,
	int32 Layer) const
{
	const UTBInventoryComponent* Inventory = Character.GetInventory();
	const UTBCharacterData* Data = Character.GetCharacterData();
	if (!Inventory || !Data || Inventory->IsEmpty())
	{
		return;
	}
	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", ResourceFontSize);
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();

	// Data->Resources gives the order; anything carried that isn't listed goes at the end.
	TArray<const UTBResourceData*> Order;
	for (const UTBResourceData* Resource : Data->Resources)
	{
		if (Resource && Inventory->GetCount(Resource) > 0)
		{
			Order.Add(Resource);
		}
	}
	for (const TPair<TObjectPtr<UTBResourceData>, int32>& Pair : Inventory->GetCounts())
	{
		if (Pair.Key && !Order.Contains(Pair.Key))
		{
			Order.Add(Pair.Key);
		}
	}
	TArray<FString> Labels;
	float Total = 0.f;
	for (const UTBResourceData* Resource : Order)
	{
		Labels.Add(FString::Printf(TEXT("%s %d"), *Resource->GetDisplayNameOrName().ToString(), Inventory->GetCount(Resource)));
		Total += Measure->Measure(Labels.Last(), Font).X;
	}
	Total += ResourceSpacing * (Labels.Num() - 1);

	const FVector2f Size = FVector2f(AllottedGeometry.GetLocalSize());
	const float RowH = ResourceFontSize * 1.4f;
	FVector2f Pen(Size.X * 0.5f - Total * 0.5f, Size.Y - ResourceRowOffsetY - RowH * 0.5f);
	const FVector2f Pad(10.f, 3.f);
	FSlateDrawElement::MakeBox(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(FVector2f(Total, RowH) + Pad * 2.f, FSlateLayoutTransform(Pen - Pad)),
		FCoreStyle::Get().GetBrush("GenericWhiteBox"), ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.35f));
	for (int32 i = 0; i < Labels.Num(); ++i)
	{
		const FVector2f LabelSize = Measure->Measure(Labels[i], Font);
		FSlateDrawElement::MakeText(OutDrawElements, Layer + 1, AllottedGeometry.ToPaintGeometry(LabelSize, FSlateLayoutTransform(Pen)), Labels[i], Font,
			ESlateDrawEffect::None, Order[i]->HudColor);
		Pen.X += LabelSize.X + ResourceSpacing;
	}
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
	// Phase 4 spec 10: whose ship it is, "Sloop - Rod's (crew: Sam)".
	const FString Owner = Ship->GetOwnerText(Character.GetPlayerState<ATBPlayerState>());
	const FString Named = Owner.IsEmpty() ? Name : FString::Printf(TEXT("%s - %s"), *Name, *Owner);
	Text(bInWater ? FString::Printf(TEXT("In the water - your %s"), *Name) : FString::Printf(TEXT("Aboard: %s"), *Named), Pen, TextColor);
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
		if (const UTBBroadsideComponent* Broadside = Ship->GetBroadside(Side); Broadside && Broadside->HasGuns())
		{
			const bool bReady = Broadside->IsLoaded();
			Row(Side == ETBBroadsideSide::Port ? TEXT("Port") : TEXT("Stbd"), bReady ? 1.f : Broadside->GetReloadFraction(),
				bReady ? ReloadReadyColor : ReloadingColor, bReady ? TEXT("ready") : FString());
		}
	}

	// Phase 3 spec 7: "Anchored off Wreckfall" / "Weighing anchor n%".
	if (const UTBAnchorComponent* Anchor = Ship->GetAnchor(); Anchor && Anchor->IsAnchored())
	{
		Text(Anchor->GetWeighProgress() > 0.f
			? FString::Printf(TEXT("Weighing anchor %d%%"), FMath::RoundToInt(Anchor->GetWeighProgress() * 100.f))
			: Anchor->GetAnchoredText().ToString(), Pen, TextColor);
		Pen.Y += RowH;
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

void UTBOnFootHUDWidget::PaintSpyglass(const ATBCharacter& Character, const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements,
	int32 Layer) const
{
	const UTBChartSubsystem* Chart = UTBChartSubsystem::Get(&Character);
	const UWorld* World = GetWorld();
	if (!Chart || !World)
	{
		return;
	}
	const FVector2f Size = FVector2f(AllottedGeometry.GetLocalSize());
	const FVector2f Centre = Size * 0.5f;
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("GenericWhiteBox");
	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", FontSize);
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	auto CentredText = [&](const FString& S, float Y, const FLinearColor& Col)
	{
		const FVector2f TS = Measure->Measure(S, Font);
		FSlateDrawElement::MakeText(OutDrawElements, Layer + 2, AllottedGeometry.ToPaintGeometry(TS, FSlateLayoutTransform(FVector2f(Centre.X - TS.X * 0.5f, Y))),
			S, Font, ESlateDrawEffect::None, Col);
	};

	const float Alpha = Character.GetSpyglassAlpha();
	if (Alpha > 0.01f)
	{
		// Dark surround outside the glass's circle (boxes either side, a ring of lines filling the corners), brass rim.
		const float R = Size.Y * SpyglassCircle * 0.5f;
		FLinearColor Dark = SpyglassSurroundColor;
		Dark.A *= Alpha;
		auto Box = [&](const FVector2f& Pos, const FVector2f& BoxSize)
		{
			FSlateDrawElement::MakeBox(OutDrawElements, Layer + 1, AllottedGeometry.ToPaintGeometry(BoxSize, FSlateLayoutTransform(Pos)), White, ESlateDrawEffect::None, Dark);
		};
		Box(FVector2f(0.f, 0.f), FVector2f(Centre.X - R, Size.Y));
		Box(FVector2f(Centre.X + R, 0.f), FVector2f(Size.X - Centre.X - R, Size.Y));
		Box(FVector2f(Centre.X - R, 0.f), FVector2f(2.f * R, FMath::Max(0.f, Centre.Y - R)));
		Box(FVector2f(Centre.X - R, Centre.Y + R), FVector2f(2.f * R, FMath::Max(0.f, Size.Y - Centre.Y - R)));
		// Corners between the square and the circle: concentric rings out to the square's corner.
		constexpr int32 Segs = 64;
		const float Thick = 8.f;
		for (float Ring = R + Thick * 0.5f; Ring < R * 1.42f + Thick; Ring += Thick * 0.9f)
		{
			TArray<FVector2f> Pts;
			for (int32 i = 0; i <= Segs; ++i)
			{
				const float A = UE_TWO_PI * i / Segs;
				Pts.Add(Centre + FVector2f(FMath::Cos(A), FMath::Sin(A)) * Ring);
			}
			FSlateDrawElement::MakeLines(OutDrawElements, Layer + 1, AllottedGeometry.ToPaintGeometry(), Pts, ESlateDrawEffect::None, Dark, true, Thick);
		}
		TArray<FVector2f> Rim;
		for (int32 i = 0; i <= Segs; ++i)
		{
			const float A = UE_TWO_PI * i / Segs;
			Rim.Add(Centre + FVector2f(FMath::Cos(A), FMath::Sin(A)) * R);
		}
		FLinearColor RimColor = BrassColor;
		RimColor.A *= Alpha;
		FSlateDrawElement::MakeLines(OutDrawElements, Layer + 2, AllottedGeometry.ToPaintGeometry(), Rim, ESlateDrawEffect::None, RimColor, true, 4.f);

		// Sighting progress under the glass.
		if (const ATBIsland* Target = Chart->GetSightingTarget(); Target && Character.IsSpyglassZoomed())
		{
			const float P = Chart->GetSightingProgress();
			const FString S = P >= 1.f
				? FText::Format(NSLOCTEXT("TBOnFootHUD", "InGlass", "{0} - charted"), Target->GetDisplayName()).ToString()
				: FText::Format(NSLOCTEXT("TBOnFootHUD", "Sighting", "Sighting {0}..."), Target->GetDisplayName()).ToString();
			CentredText(S, Centre.Y + R * 0.75f, TextColor);
			if (P < 1.f)
			{
				const FVector2f Bar(160.f, HoldBarHeight);
				FSlateDrawElement::MakeBox(OutDrawElements, Layer + 2, AllottedGeometry.ToPaintGeometry(FVector2f(Bar.X * P, Bar.Y),
					FSlateLayoutTransform(FVector2f(Centre.X - Bar.X * 0.5f, Centre.Y + R * 0.75f + FontSize * 1.6f))), White, ESlateDrawEffect::None, HoldColor);
			}
		}
	}

	// "Charted Tidewright isle", under the camp toast's place (the glass says so itself while it is up).
	const float Since = World->GetTimeSeconds() - Chart->GetLastNewlyChartedTime();
	if (Alpha <= 0.01f && Since >= 0.f && Since < ChartedToastTime)
	{
		CentredText(FText::Format(NSLOCTEXT("TBOnFootHUD", "Charted", "Charted {0}"), Chart->GetLastNewlyChartedName()).ToString(),
			CampToastOffsetY + CampToastFontSize * 1.8f, KeyColor);
	}
}


#undef LOCTEXT_NAMESPACE
