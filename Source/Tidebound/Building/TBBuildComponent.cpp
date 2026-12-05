#include "Building/TBBuildComponent.h"
#include "Building/TBBuildableData.h"
#include "Building/TBCampPiece.h"
#include "Characters/TBCharacter.h"
#include "Characters/TBCharacterData.h"
#include "Characters/TBCharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Resources/TBInventoryComponent.h"
#include "World/TBIsland.h"
#include "World/TBWaterQuery.h"
#include "Ships/TBShip.h"
#include "Interaction/TBAnchorComponent.h"
#include "Core/TBPlayerState.h"
#include "WaterBodyComponent.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Tidebound.h"

#define LOCTEXT_NAMESPACE "TBBuild"

UTBBuildComponent::UTBBuildComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

ATBCharacter* UTBBuildComponent::GetCharacter() const
{
	return Cast<ATBCharacter>(GetOwner());
}

const TArray<TObjectPtr<UTBBuildableData>>& UTBBuildComponent::GetBuildables() const
{
	static const TArray<TObjectPtr<UTBBuildableData>> None;
	const ATBCharacter* Character = GetCharacter();
	const UTBCharacterData* Data = Character ? Character->GetCharacterData() : nullptr;
	return Data ? Data->Buildables : None;
}

UTBBuildableData* UTBBuildComponent::GetSelected() const
{
	const TArray<TObjectPtr<UTBBuildableData>>& List = GetBuildables();
	return List.IsValidIndex(SelectedIndex) ? List[SelectedIndex].Get() : nullptr;
}

bool UTBBuildComponent::CanAfford(const UTBBuildableData* Buildable) const
{
	const ATBCharacter* Character = GetCharacter();
	const UTBInventoryComponent* Inventory = Character ? Character->GetInventory() : nullptr;
	return Buildable && Inventory && Inventory->HasAll(Buildable->Cost);
}

void UTBBuildComponent::CycleBuildMode()
{
	const int32 Num = GetBuildables().Num();
	if (Num == 0)
	{
		UE_LOG(LogTidebound, Warning, TEXT("%s: nothing to build (UTBCharacterData::Buildables is empty)"), *GetNameSafe(GetOwner()));
		return;
	}
	if (!IsBuilding())
	{
		SelectPiece(0);
	}
	else if (SelectedIndex + 1 < Num)
	{
		SelectPiece(SelectedIndex + 1);
	}
	else
	{
		CancelBuild();
	}
}

void UTBBuildComponent::SelectPiece(int32 Index)
{
	const ATBCharacter* Character = GetCharacter();
	if (!GetBuildables().IsValidIndex(Index) || !Character || Character->IsDead() || Character->IsAtHelm())
	{
		return;
	}
	if (!IsBuilding())
	{
		GhostYaw = 0.f;
	}
	SelectedIndex = Index;
	DestroyGhost();
	SpawnGhost();
	UpdateGhost();
}

void UTBBuildComponent::CancelBuild()
{
	SelectedIndex = INDEX_NONE;
	bHasSpot = false;
	bPlacementValid = false;
	InvalidReason = FText::GetEmpty();
	DestroyGhost();
}

void UTBBuildComponent::RotateGhost(float Steps)
{
	if (IsBuilding())
	{
		GhostYaw = FRotator::NormalizeAxis(GhostYaw + FMath::Sign(Steps) * RotateStep);
	}
}

bool UTBBuildComponent::ConfirmPlace()
{
	if (!IsBuilding() || !bHasSpot || !bPlacementValid)
	{
		return false;
	}
	ATBCharacter* Character = GetCharacter();
	if (Character && !Character->HasAuthority())
	{
		// Phase 4: the server checks the spot, range and cost again and builds it; the ghost stays ours.
		Character->ServerPlacePiece(GetSelected(), GhostLocation, GhostWorldYaw);
		if (bExitAfterPlace)
		{
			CancelBuild();
		}
		return true;
	}
	const AActor* Piece = PlacePiece(GetSelected(), GhostLocation, GhostWorldYaw);
	if (Piece && bExitAfterPlace)
	{
		CancelBuild();
	}
	return Piece != nullptr;
}

AActor* UTBBuildComponent::PlacePiece(UTBBuildableData* Buildable, FVector Location, float Yaw)
{
	ATBCharacter* Character = GetCharacter();
	if (!Character || !Character->HasAuthority() || !Buildable || !Buildable->PieceClass)
	{
		return nullptr;
	}
	FVector Ground;
	ATBIsland* Island = nullptr;
	FText Reason;
	if (!CheckPlacement(Buildable, Location, Ground, Island, Reason))
	{
		UE_LOG(LogTidebound, Log, TEXT("%s can't place %s: %s"), *Character->GetName(), *Buildable->GetName(), *Reason.ToString());
		return nullptr;
	}
	UTBInventoryComponent* Inventory = Character->GetInventory();
	for (const FTBResourceAmount& Amount : Buildable->Cost)
	{
		if (Amount.Resource && Amount.Count > 0)
		{
			Inventory->Remove(Amount.Resource, Amount.Count);
		}
	}
	const FTransform Transform(FRotator(0.f, Yaw, 0.f), Ground);
	AActor* Piece = GetWorld()->SpawnActorDeferred<AActor>(Buildable->PieceClass, Transform, nullptr, Character,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Piece)
	{
		return nullptr;
	}
	if (ATBCampPiece* CampPiece = Cast<ATBCampPiece>(Piece))
	{
		CampPiece->SetBuildable(Buildable);
	}
	Piece->FinishSpawning(Transform);
	if (ATBShip* Ship = Cast<ATBShip>(Piece))
	{
		Ship->SetOwnerPlayer(Character->GetPlayerState<ATBPlayerState>()); // Phase 4 spec 1.6: a ship you build is yours
		// The raft (spec 6) floats free with its anchor already let go, so it doesn't drift off before you board.
		UTBAnchorComponent* Anchor = Ship->GetAnchor();
		if (!Anchor || !Anchor->LetGoAnchor(/*bForce*/ true))
		{
			UE_LOG(LogTidebound, Warning, TEXT("%s: built without its anchor down (no anchor, or no sea bed under the bow)"), *Ship->GetName());
		}
	}
	else
	{
		Piece->AttachToActor(Island, FAttachmentTransformRules::KeepWorldTransform); // rides the island's drift and tremors
	}
	UE_LOG(LogTidebound, Log, TEXT("%s built %s (%s) on %s at %s"), *Character->GetName(), *Piece->GetName(), *Buildable->GetCostString(),
		*Island->GetName(), *Ground.ToCompactString());
	OnPiecePlaced.Broadcast(Buildable, Piece);
	CheckCamp();
	return Piece;
}

void UTBBuildComponent::CheckCamp()
{
	// Tier 1 is per builder (Phase 4): a camp counts as yours if you built its fire pit.
	if (!bCampEstablished && ATBCampPiece::FindTier1Camp(GetWorld(), nullptr, GetCharacter()))
	{
		bCampEstablished = true;
		CampEstablishedTime = GetWorld()->GetTimeSeconds();
		UE_LOG(LogTidebound, Log, TEXT("%s: camp established (tier 1)"), *GetNameSafe(GetOwner()));
	}
}

bool UTBBuildComponent::CheckPlacement(const UTBBuildableData* Buildable, const FVector& Location, FVector& OutGround, ATBIsland*& OutIsland,
	FText& OutReason) const
{
	OutIsland = nullptr;
	const ATBCharacter* Character = GetCharacter();
	const UTBCharacterData* Data = Character ? Character->GetCharacterData() : nullptr;
	if (!Buildable || !Data)
	{
		OutReason = LOCTEXT("Nothing", "Nothing to build");
		return false;
	}
	const UTBCharacterMovementComponent* Move = Character->GetTBMovement();
	if (Move && Move->IsOverboard())
	{
		OutReason = LOCTEXT("Swimming", "Can't build while swimming");
		return false;
	}
	if (Buildable->Placement == ETBPlacement::Waterline)
	{
		return CheckWaterline(Buildable, Location, OutGround, OutIsland, OutReason);
	}

	// The ground straight below the look point.
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TBBuildGround), false, Character);
	if (const AActor* GhostActor = Ghost.Get())
	{
		Params.AddIgnoredActor(GhostActor);
	}
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Location + FVector(0.f, 0.f, GroundProbeUp), Location - FVector(0.f, 0.f, GroundProbeDown), ECC_Visibility, Params))
	{
		OutReason = LOCTEXT("NoGround", "Look at the ground");
		return false;
	}
	OutGround = Hit.ImpactPoint;
	OutIsland = Cast<ATBIsland>(Hit.GetActor());
	if (!OutIsland)
	{
		OutReason = LOCTEXT("NotIsland", "Build on open ground");
		return false;
	}
	const float Dist2D = FVector::Dist2D(Character->GetActorLocation(), OutGround);
	if (Dist2D > Data->BuildRange)
	{
		OutReason = LOCTEXT("TooFar", "Too far away");
		return false;
	}
	if (Dist2D < Buildable->FootprintRadius + Character->GetCapsuleComponent()->GetScaledCapsuleRadius())
	{
		OutReason = LOCTEXT("TooNear", "Step back");
		return false;
	}
	if (Hit.ImpactNormal.Z < FMath::Cos(FMath::DegreesToRadians(Buildable->MaxSlopeDeg)))
	{
		OutReason = LOCTEXT("Steep", "Too steep");
		return false;
	}
	if (!OceanBody.IsValid())
	{
		OceanBody = TBWater::FindOceanBody(GetWorld());
	}
	const float Sea = TBWater::SampleHeight(OceanBody.Get(), OutGround, /*bSimpleWaves*/ false, -1.e6f);
	if (OutGround.Z - Sea < Buildable->MinHeightAboveWater)
	{
		OutReason = LOCTEXT("Sea", "Too close to the sea");
		return false;
	}
	for (TActorIterator<ATBCampPiece> It(GetWorld()); It; ++It)
	{
		if (It->IsGhost() || *It == Ghost.Get())
		{
			continue;
		}
		if (FVector::Dist2D(It->GetActorLocation(), OutGround) < Buildable->FootprintRadius + It->GetFootprintRadius())
		{
			const UTBBuildableData* Other = It->GetBuildable();
			OutReason = FText::Format(LOCTEXT("Crowded", "Too close to the {0}"),
				Other ? Other->GetDisplayNameOrName().ToLower() : FText::FromString(It->GetName()));
			return false;
		}
	}
	if (!CanAfford(Buildable))
	{
		OutReason = FText::Format(LOCTEXT("Cost", "Needs {0}"), FText::FromString(Buildable->GetCostString()));
		return false;
	}
	OutReason = FText::GetEmpty();
	return true;
}

float UTBBuildComponent::CalmSeaAt(const FVector& Location) const
{
	if (!OceanBody.IsValid())
	{
		OceanBody = TBWater::FindOceanBody(GetWorld());
	}
	return TBWater::SampleCalmHeight(OceanBody.Get(), Location, 0.f);
}

bool UTBBuildComponent::CheckWaterline(const UTBBuildableData* Buildable, const FVector& Location, FVector& OutGround, ATBIsland*& OutIsland,
	FText& OutReason) const
{
	const ATBCharacter* Character = GetCharacter();
	const UTBCharacterData* Data = Character ? Character->GetCharacterData() : nullptr;
	if (!Character || !Data)
	{
		return false;
	}
	const float Sea = CalmSeaAt(Location);
	OutGround = FVector(Location.X, Location.Y, Sea);

	const float Dist2D = FVector::Dist2D(Character->GetActorLocation(), OutGround);
	if (Dist2D > Data->BuildRange + Buildable->FootprintRadius)
	{
		OutReason = LOCTEXT("TooFar", "Too far away");
		return false;
	}
	if (Dist2D < Buildable->FootprintRadius + Character->GetCapsuleComponent()->GetScaledCapsuleRadius())
	{
		OutReason = LOCTEXT("TooNear", "Step back");
		return false;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(TBBuildWaterline), false, Character);
	if (const AActor* GhostActor = Ghost.Get())
	{
		Params.AddIgnoredActor(GhostActor);
	}
	// Sea bed below a point: false if there is none within RaftMaxDepth (open water); the island it belongs to, if any.
	auto SeaBed = [&](const FVector& Point, float& OutBedZ, AActor*& OutActor)
	{
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByChannel(Hit, FVector(Point.X, Point.Y, Sea + SeaBedProbeUp), FVector(Point.X, Point.Y, Sea - Buildable->RaftMaxDepth - 1.f),
			ECC_Visibility, Params))
		{
			return false;
		}
		OutBedZ = Hit.ImpactPoint.Z;
		OutActor = Hit.GetActor();
		return true;
	};

	// The footprint: its centre and a ring at FootprintRadius.
	const int32 Ring = FMath::Max(4, WaterlineSamples);
	for (int32 i = -1; i < Ring; ++i)
	{
		const float Angle = UE_TWO_PI * FMath::Max(0, i) / Ring;
		const FVector Point = i < 0 ? OutGround : OutGround + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Buildable->FootprintRadius;
		float BedZ = 0.f;
		AActor* Bed = nullptr;
		if (!SeaBed(Point, BedZ, Bed))
		{
			OutReason = LOCTEXT("TooDeep", "Too deep: build closer in");
			return false;
		}
		if (const ATBShip* Ship = Cast<ATBShip>(Bed))
		{
			OutReason = FText::Format(LOCTEXT("ShipInWay", "Too close to the {0}"), Ship->GetShipDisplayName());
			return false;
		}
		if (ATBIsland* Island = Cast<ATBIsland>(Bed); Island && !OutIsland)
		{
			OutIsland = Island;
		}
		if (Sea - BedZ < Buildable->RaftMinDepth)
		{
			OutReason = BedZ >= Sea ? LOCTEXT("OnLand", "Build it in the water") : LOCTEXT("TooShallow", "Too shallow: build further out");
			return false;
		}
	}
	if (!OutIsland)
	{
		OutReason = LOCTEXT("NoShore", "Build off an island's shore");
		return false;
	}

	// Ships afloat nearby (their hull outline, roughly).
	for (TActorIterator<ATBShip> It(GetWorld()); It; ++It)
	{
		const UPrimitiveComponent* Hull = It->GetHullMesh();
		const float Reach = Buildable->FootprintRadius + (Hull ? static_cast<float>(Hull->Bounds.BoxExtent.Size2D()) : 0.f);
		if (FVector::Dist2D(It->GetActorLocation(), OutGround) < Reach)
		{
			OutReason = FText::Format(LOCTEXT("ShipNear", "Too close to the {0}"), It->GetShipDisplayName());
			return false;
		}
	}

	// Dry land within RaftShoreDistance of the footprint's edge.
	bool bShore = false;
	const float Step = FMath::Max(50.f, ShoreSearchStep);
	for (float Out = Buildable->FootprintRadius + Step; Out <= Buildable->FootprintRadius + Buildable->RaftShoreDistance && !bShore; Out += Step)
	{
		for (int32 i = 0; i < Ring && !bShore; ++i)
		{
			const float Angle = UE_TWO_PI * i / Ring;
			const FVector Point = OutGround + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Out;
			FHitResult Hit;
			bShore = GetWorld()->LineTraceSingleByChannel(Hit, Point + FVector(0.f, 0.f, ShoreProbeUp), Point, ECC_Visibility, Params)
				&& Cast<ATBIsland>(Hit.GetActor()) != nullptr;
		}
	}
	if (!bShore)
	{
		OutReason = LOCTEXT("FarShore", "Too far from the shore");
		return false;
	}
	if (!CanAfford(Buildable))
	{
		OutReason = FText::Format(LOCTEXT("Cost", "Needs {0}"), FText::FromString(Buildable->GetCostString()));
		return false;
	}
	OutReason = FText::GetEmpty();
	return true;
}

void UTBBuildComponent::SpawnGhost()
{
	const UTBBuildableData* Buildable = GetSelected();
	const ATBCharacter* Character = GetCharacter();
	const UTBCharacterData* Data = Character ? Character->GetCharacterData() : nullptr;
	UClass* Class = Buildable ? (Buildable->GhostClass ? Buildable->GhostClass.Get() : Buildable->PieceClass.Get()) : nullptr;
	if (!Class || !Data)
	{
		return;
	}
	const FTransform Transform(Character->GetActorLocation());
	AActor* NewGhost = GetWorld()->SpawnActorDeferred<AActor>(Class, Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!NewGhost)
	{
		return;
	}
	if (ATBCampPiece* Piece = Cast<ATBCampPiece>(NewGhost))
	{
		Piece->SetGhost(Data->BuildGhostMaterial);
	}
	else
	{
		NewGhost->SetActorEnableCollision(false);
	}
	NewGhost->FinishSpawning(Transform);
	NewGhost->SetActorHiddenInGame(true); // until it has a spot
	Ghost = NewGhost;
}

void UTBBuildComponent::DestroyGhost()
{
	if (AActor* Old = Ghost.Get())
	{
		Old->Destroy();
	}
	Ghost.Reset();
}

void UTBBuildComponent::UpdateGhost()
{
	ATBCharacter* Character = GetCharacter();
	const UTBCharacterData* Data = Character ? Character->GetCharacterData() : nullptr;
	const UTBBuildableData* Buildable = GetSelected();
	if (!Character || !Data || !Buildable)
	{
		return;
	}
	FVector Eye, Dir;
	Character->GetEyes(Eye, Dir);
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TBBuildLook), false, Character);
	if (const AActor* GhostActor = Ghost.Get())
	{
		Params.AddIgnoredActor(GhostActor);
	}
	const float Reach = Data->BuildRange * LookTraceScale;
	bHasSpot = GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Dir * Reach, ECC_Visibility, Params);
	if (Buildable->Placement == ETBPlacement::Waterline && Dir.Z < -UE_KINDA_SMALL_NUMBER)
	{
		// Waterline pieces stand on the sea: aim at the calm water surface unless something above it is nearer.
		const float Sea = CalmSeaAt(Eye);
		const float T = (Sea - Eye.Z) / Dir.Z;
		if (T > 0.f && T <= Reach + Buildable->FootprintRadius && (!bHasSpot || T < Hit.Distance))
		{
			Hit.ImpactPoint = Eye + Dir * T;
			bHasSpot = true;
		}
	}
	if (bHasSpot)
	{
		ATBIsland* Island = nullptr;
		FVector Ground;
		bPlacementValid = CheckPlacement(Buildable, Hit.ImpactPoint, Ground, Island, InvalidReason);
		// Land pieces face the builder (their front is +X); the raft's bow points away, out to sea. Plus the wheel's turn.
		const float Facing = Buildable->Placement == ETBPlacement::Waterline ? 0.f : 180.f;
		GhostWorldYaw = FRotator::NormalizeAxis(Dir.Rotation().Yaw + Facing + GhostYaw);
		GhostLocation = Hit.ImpactPoint;
		if (Island || bPlacementValid)
		{
			GhostLocation = Ground;
		}
	}
	else
	{
		bPlacementValid = false;
		InvalidReason = LOCTEXT("LookGround", "Look at the ground");
	}
	if (AActor* GhostActor = Ghost.Get())
	{
		GhostActor->SetActorHiddenInGame(!bHasSpot);
		GhostActor->SetActorLocationAndRotation(GhostLocation, FRotator(0.f, GhostWorldYaw, 0.f));
		if (ATBCampPiece* Piece = Cast<ATBCampPiece>(GhostActor))
		{
			Piece->SetGhostColor(bPlacementValid ? GhostValidColor : GhostInvalidColor);
		}
	}
}

void UTBBuildComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!IsBuilding())
	{
		return;
	}
	const ATBCharacter* Character = GetCharacter();
	if (!Character || Character->IsDead() || Character->IsAtHelm())
	{
		CancelBuild();
		return;
	}
	if (Character->IsLocallyControlled())
	{
		UpdateGhost();
	}
}

void UTBBuildComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	DestroyGhost();
	Super::EndPlay(EndPlayReason);
}

#undef LOCTEXT_NAMESPACE
