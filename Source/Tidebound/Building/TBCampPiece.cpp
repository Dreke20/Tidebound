#include "Building/TBCampPiece.h"
#include "Building/TBBuildableData.h"
#include "Building/TBCampPieces.h"
#include "Characters/TBCharacter.h"
#include "Components/LightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "World/TBWaterQuery.h"
#include "WaterBodyComponent.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"
#include "Tidebound.h"

ATBCampPiece::ATBCampPiece()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetMobility(EComponentMobility::Movable); // rides its island
	Mesh->SetCanEverAffectNavigation(false);

	// Phase 4: placed pieces are shared; they ride their island through the replicated attachment.
	bReplicates = true;
	SetReplicatingMovement(false);
}

void ATBCampPiece::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ATBCampPiece, Buildable, COND_InitialOnly);
}

void ATBCampPiece::BeginPlay()
{
	Super::BeginPlay();
	if (bGhost)
	{
		SetActorTickEnabled(false);
	}
}

float ATBCampPiece::GetFootprintRadius() const
{
	return Buildable ? Buildable->FootprintRadius : DefaultFootprintRadius;
}

void ATBCampPiece::SetGhost(UMaterialInterface* GhostMaterial)
{
	bGhost = true;
	SetReplicates(false); // the ghost is the builder's own
	GhostMaterialBase = GhostMaterial;
	ApplyGhost(); // native components now; OnConstruction catches the Blueprint's
}

void ATBCampPiece::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (bGhost)
	{
		ApplyGhost();
	}
}

void ATBCampPiece::ApplyGhost()
{
	SetActorEnableCollision(false);
	SetActorTickEnabled(false);
	if (!GhostMID && GhostMaterialBase)
	{
		GhostMID = UMaterialInstanceDynamic::Create(GhostMaterialBase, this);
	}
	TInlineComponentArray<UActorComponent*> Components(this);
	for (UActorComponent* Component : Components)
	{
		if (UMeshComponent* MeshComp = Cast<UMeshComponent>(Component))
		{
			MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			MeshComp->SetCastShadow(false);
			if (GhostMID)
			{
				for (int32 i = 0; i < MeshComp->GetNumMaterials(); ++i)
				{
					MeshComp->SetMaterial(i, GhostMID);
				}
			}
		}
		else if (UTBInteractableComponent* Use = Cast<UTBInteractableComponent>(Component))
		{
			Use->bInteractionEnabled = false;
		}
		else if (ULightComponent* Light = Cast<ULightComponent>(Component))
		{
			Light->SetVisibility(false);
		}
		Component->SetComponentTickEnabled(false);
	}
}

void ATBCampPiece::SetGhostColor(const FLinearColor& Color)
{
	if (GhostMID)
	{
		GhostMID->SetVectorParameterValue(TEXT("Color"), Color);
	}
}

bool ATBCampPiece::IsFlooded() const
{
	if (bGhost)
	{
		return false;
	}
	if (!OceanBody.IsValid())
	{
		OceanBody = TBWater::FindOceanBody(GetWorld());
	}
	const FVector Base = GetActorLocation();
	return TBWater::SampleCalmHeight(OceanBody.Get(), Base, -1.e6f) > Base.Z + FloodDepth;
}

bool ATBCampPiece::UpdateFlooded()
{
	const bool bFlooded = IsFlooded();
	if (bFlooded != bWasFlooded)
	{
		bWasFlooded = bFlooded;
		UE_LOG(LogTidebound, Log, TEXT("%s is %s"), *GetName(), bFlooded ? TEXT("flooded: the sea has reached it") : TEXT("clear of the sea again"));
	}
	return bFlooded;
}

void ATBCampPiece::GetCharactersNear(const FVector& Point, float Radius, TArray<ATBCharacter*>& Out) const
{
	for (TActorIterator<ATBCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead() && FVector::DistSquared(It->GetActorLocation(), Point) <= FMath::Square(Radius))
		{
			Out.Add(*It);
		}
	}
}

bool ATBCampPiece::FindTier1Camp(const UWorld* World, FVector* OutCentre, const APawn* Builder)
{
	if (!World)
	{
		return false;
	}
	for (TActorIterator<ATBFirePit> Fire(World); Fire; ++Fire)
	{
		if (Fire->IsGhost() || Fire->IsFlooded() || (Builder && Fire->GetInstigator() != Builder))
		{
			continue;
		}
		const FVector Centre = Fire->GetActorLocation();
		const float RadiusSq = FMath::Square(Fire->GetCampRadius());
		bool bLeanTo = false, bChest = false, bRain = false;
		for (TActorIterator<ATBCampPiece> It(World); It; ++It)
		{
			if (It->IsGhost() || It->IsFlooded() || FVector::DistSquared(It->GetActorLocation(), Centre) > RadiusSq)
			{
				continue;
			}
			bLeanTo |= It->GetKind() == ETBCampPieceKind::LeanTo;
			bChest |= It->GetKind() == ETBCampPieceKind::Chest;
			bRain |= It->GetKind() == ETBCampPieceKind::RainCatcher;
		}
		if (bLeanTo && bChest && bRain)
		{
			if (OutCentre)
			{
				*OutCentre = Centre;
			}
			return true;
		}
	}
	return false;
}

// ---------------------------------------------------------------------------------------------------------------------

UTBCampActionComponent::UTBCampActionComponent()
{
	FocusRadius = 70.f;
}

ATBCampPiece* UTBCampActionComponent::GetPiece() const
{
	return Cast<ATBCampPiece>(GetOwner());
}

bool UTBCampActionComponent::CanInteract(const ATBCharacter* Character) const
{
	const ATBCampPiece* Piece = GetPiece();
	return Super::CanInteract(Character) && Piece && !Piece->IsGhost() && Piece->CanUseAction(Action, Character);
}

FText UTBCampActionComponent::GetPrompt(const ATBCharacter* Character) const
{
	const ATBCampPiece* Piece = GetPiece();
	const FText Text = Piece ? Piece->GetActionPrompt(Action, Character) : FText::GetEmpty();
	return Text.IsEmpty() ? Prompt : Text;
}

float UTBCampActionComponent::GetHoldTime(const ATBCharacter* Character) const
{
	const ATBCampPiece* Piece = GetPiece();
	return HoldTime > 0.f ? HoldTime : (Piece ? Piece->GetActionHoldTime(Action, Character) : 0.f);
}

bool UTBCampActionComponent::Interact(ATBCharacter* Character)
{
	ATBCampPiece* Piece = GetPiece();
	if (!Piece || !Super::Interact(Character)) // authority + CanInteract, broadcasts OnInteracted
	{
		return false;
	}
	return Piece->UseAction(Action, Character);
}
