#include "World/TBHullWaterMaskSubsystem.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"

#include "World/TBWaterSettings.h"
#include "Ships/TBShip.h"
#include "Ships/TBShipData.h"
#include "Camera/PlayerCameraManager.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"

namespace TBHullMask
{
	// Must match the slots in M_TBWater's TBHullWaterMask node.
	constexpr int32 MaterialSlots = 4;

	FName ParamName(int32 Slot, const TCHAR* Field)
	{
		return FName(*FString::Printf(TEXT("Hull%d_%s"), Slot, Field));
	}
}

bool UTBHullWaterMaskSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UTBHullWaterMaskSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UTBHullWaterMaskSubsystem, STATGROUP_Tickables);
}

void UTBHullWaterMaskSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UWorld* World = GetWorld();
	const UTBWaterSettings* Settings = GetDefault<UTBWaterSettings>();
	const UMaterialParameterCollection* Collection = Settings->HullMaskCollection.LoadSynchronous();
	UMaterialParameterCollectionInstance* Params = (World && Collection) ? World->GetParameterCollectionInstance(Collection) : nullptr;
	if (!Params || World->GetNetMode() == NM_DedicatedServer)
	{
		return; // nothing is drawn on a dedicated server
	}

	// The local camera decides which hulls matter: the ones it can see up close.
	FVector ViewLocation = FVector::ZeroVector;
	const APlayerController* Viewer = GEngine ? GEngine->GetFirstLocalPlayerController(World) : nullptr;
	if (const APlayerCameraManager* Camera = Viewer ? Viewer->PlayerCameraManager.Get() : nullptr)
	{
		ViewLocation = Camera->GetCameraLocation();
	}

	struct FCandidate
	{
		const ATBShip* Ship;
		double DistSq;
	};
	TArray<FCandidate, TInlineAllocator<16>> Candidates;
	const double MaxDistSq = FMath::Square(static_cast<double>(Settings->MaxMaskDistance));
	for (TActorIterator<ATBShip> It(World); It; ++It)
	{
		const ATBShip* Ship = *It;
		const UTBShipData* Data = Ship->GetShipData();
		if (!Data || !Data->WaterMask.bEnabled || !Ship->IsAfloat())
		{
			continue; // a sinking ship floods: let the sea over its deck
		}
		const double DistSq = FVector::DistSquared(Ship->GetActorLocation(), ViewLocation);
		if (DistSq <= MaxDistSq)
		{
			Candidates.Add({ Ship, DistSq });
		}
	}
	Candidates.Sort([](const FCandidate& A, const FCandidate& B) { return A.DistSq < B.DistSq; });

	const int32 NumSlots = FMath::Min(Settings->MaxMaskedHulls, TBHullMask::MaterialSlots);
	for (int32 Slot = 0; Slot < TBHullMask::MaterialSlots; ++Slot)
	{
		if (Slot >= NumSlots || !Candidates.IsValidIndex(Slot))
		{
			Params->SetVectorParameterValue(TBHullMask::ParamName(Slot, TEXT("Origin")), FLinearColor(0.f, 0.f, 0.f, 0.f));
			continue;
		}

		const ATBShip* Ship = Candidates[Slot].Ship;
		const FTBHullWaterMask& Mask = Ship->GetShipData()->WaterMask;
		const FTransform& Xf = Ship->GetActorTransform();
		const FVector Origin = Xf.GetLocation();
		const FVector AxisX = Xf.GetUnitAxis(EAxis::X);
		const FVector AxisY = Xf.GetUnitAxis(EAxis::Y);
		const float InvScale = 1.f / FMath::Max(static_cast<float>(Xf.GetScale3D().X), UE_KINDA_SMALL_NUMBER);

		Params->SetVectorParameterValue(TBHullMask::ParamName(Slot, TEXT("Origin")), FLinearColor(Origin.X, Origin.Y, Origin.Z, 1.f));
		Params->SetVectorParameterValue(TBHullMask::ParamName(Slot, TEXT("AxisX")), FLinearColor(AxisX.X, AxisX.Y, AxisX.Z, InvScale));
		Params->SetVectorParameterValue(TBHullMask::ParamName(Slot, TEXT("AxisY")), FLinearColor(AxisY.X, AxisY.Y, AxisY.Z, 0.f));
		Params->SetVectorParameterValue(TBHullMask::ParamName(Slot, TEXT("Deck")), FLinearColor(Mask.DeckSternX, Mask.DeckBowX, Mask.DeckTaperStartX, Mask.DeckHalfBeam));
		Params->SetVectorParameterValue(TBHullMask::ParamName(Slot, TEXT("Keel")), FLinearColor(Mask.KeelSternX, Mask.KeelBowX, Mask.KeelTaperStartX, Mask.KeelHalfBeam));
		Params->SetVectorParameterValue(TBHullMask::ParamName(Slot, TEXT("Heights")), FLinearColor(Mask.KeelZ, Mask.DeckZ, Mask.TopZ, Mask.Inset));
	}
}
