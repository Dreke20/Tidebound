#include "Interaction/TBAnchorComponent.h"
#include "Interaction/TBCapstanComponent.h"
#include "Characters/TBCharacter.h"
#include "Ships/TBShip.h"
#include "Ships/TBShipData.h"
#include "Ships/TBShipMovementComponent.h"
#include "World/TBIsland.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "Tidebound.h"

#define LOCTEXT_NAMESPACE "TBAnchor"

UTBAnchorComponent::UTBAnchorComponent()
{
	FocusRadius = 70.f;
	LetGoPrompt = LOCTEXT("LetGo", "Let go anchor");
	HaulPrompt = LOCTEXT("Haul", "Haul in anchor");
	SetRelativeLocation(FVector(560.0, 0.0, 200.0)); // the sloop's bow; each ship Blueprint sets its own
	SetIsReplicatedByDefault(true);
}

void UTBAnchorComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UTBAnchorComponent, bAnchored);
	DOREPLIFETIME(UTBAnchorComponent, WeighProgress);
	DOREPLIFETIME(UTBAnchorComponent, Island);
	DOREPLIFETIME(UTBAnchorComponent, AnchorLocal);
}

ATBShip* UTBAnchorComponent::GetShip() const
{
	return Cast<ATBShip>(GetOwner());
}

const UTBShipData* UTBAnchorComponent::GetShipData() const
{
	const ATBShip* Ship = GetShip();
	return Ship ? Ship->GetShipData() : nullptr;
}

bool UTBAnchorComponent::HasCapstan() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->FindComponentByClass<UTBCapstanComponent>() != nullptr;
}

float UTBAnchorComponent::GetRodeLength() const
{
	const UTBShipData* Data = GetShipData();
	return Data ? Data->RodeLength : 2500.f;
}

FVector UTBAnchorComponent::GetAnchorPoint() const
{
	const ATBIsland* Bed = Island.Get();
	return Bed ? Bed->GetActorTransform().TransformPosition(AnchorLocal) : AnchorLocal;
}

FText UTBAnchorComponent::GetAnchoredText() const
{
	const ATBIsland* Bed = Island.Get();
	return Bed ? FText::Format(LOCTEXT("AnchoredOff", "Anchored off {0}"), Bed->GetDisplayName()) : LOCTEXT("Anchored", "Anchored");
}

FText UTBAnchorComponent::GetLetGoProblem(FVector* OutPoint, ATBIsland** OutIsland, bool bIgnoreSpeed) const
{
	const ATBShip* Ship = GetShip();
	const UTBShipData* Data = GetShipData();
	const UTBShipMovementComponent* Move = Ship ? Ship->GetShipMovement() : nullptr;
	if (!Ship || !Data || !Move || !Ship->IsAfloat())
	{
		return LOCTEXT("NoShip", "Can't anchor now");
	}
	if (bAnchored)
	{
		return LOCTEXT("Down", "The anchor is down");
	}
	if (!bIgnoreSpeed && FVector2D(Move->GetForwardSpeed(), Move->GetSidewaysSpeed()).Size() > Data->AnchorMaxSpeed)
	{
		return LOCTEXT("TooFast", "Too fast to anchor");
	}
	// Straight down from the bow to AnchorMaxDepth below the sea: the first thing that isn't a ship or a person.
	const FVector From = GetComponentLocation();
	const float Sea = Move->GetWaterHeightAt(From);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TBAnchorBottom), /*bTraceComplex*/ true, Ship);
	TArray<FHitResult> Hits;
	GetWorld()->LineTraceMultiByChannel(Hits, From, FVector(From.X, From.Y, Sea - Data->AnchorMaxDepth), ECC_Visibility, Params);
	for (const FHitResult& Hit : Hits)
	{
		if (!Hit.bBlockingHit || Cast<APawn>(Hit.GetActor()))
		{
			continue;
		}
		ATBIsland* Bed = Cast<ATBIsland>(Hit.GetActor());
		if (!Bed)
		{
			break; // a wreck or the deep sea bed: nothing for the anchor to hold
		}
		if (OutPoint)
		{
			*OutPoint = Hit.ImpactPoint;
		}
		if (OutIsland)
		{
			*OutIsland = Bed;
		}
		return FText::GetEmpty();
	}
	return LOCTEXT("TooDeep", "Too deep to anchor");
}

bool UTBAnchorComponent::CanInteract(const ATBCharacter* Character) const
{
	const ATBShip* Ship = GetShip();
	// A ship with a capstan weighs its anchor there, so the bow has nothing to offer while the anchor is down.
	return Super::CanInteract(Character) && Ship && Ship->IsAfloat() && !Character->IsAtHelm() && !(bAnchored && HasCapstan());
}

bool UTBAnchorComponent::IsBlocked(const ATBCharacter* Character) const
{
	return !bAnchored && !GetLetGoProblem().IsEmpty();
}

FText UTBAnchorComponent::GetPrompt(const ATBCharacter* Character) const
{
	if (bAnchored)
	{
		return WeighProgress > 0.f
			? FText::Format(LOCTEXT("HaulPct", "{0} ({1}%)"), HaulPrompt, FText::AsNumber(FMath::RoundToInt(WeighProgress * 100.f)))
			: HaulPrompt;
	}
	const FText Problem = GetLetGoProblem();
	return Problem.IsEmpty() ? LetGoPrompt : Problem;
}

float UTBAnchorComponent::GetHoldTime(const ATBCharacter* Character) const
{
	const UTBShipData* Data = GetShipData();
	return bAnchored && Data ? Data->WeighTime : 0.f;
}

void UTBAnchorComponent::OnHoldProgress(ATBCharacter* Character, float Fraction)
{
	// Report progress short of 1: Interact finishes the job, so a hold doesn't stow the anchor and then refuse its own use.
	if (bAnchored)
	{
		WeighProgress = FMath::Max(WeighProgress, FMath::Min(Fraction, 0.999f));
	}
}

bool UTBAnchorComponent::Interact(ATBCharacter* Character)
{
	if (!CanInteract(Character))
	{
		return false;
	}
	if (bAnchored)
	{
		StowAnchor();
		return true;
	}
	return LetGoAnchor(false);
}

void UTBAnchorComponent::BeginPlay()
{
	Super::BeginPlay();
	if (!StowedAnchorComponentName.IsNone() && GetOwner())
	{
		TArray<USceneComponent*> Components;
		GetOwner()->GetComponents(Components);
		for (USceneComponent* Component : Components)
		{
			if (Component && Component->GetFName() == StowedAnchorComponentName)
			{
				StowedAnchor = Component;
				break;
			}
		}
		if (!StowedAnchor)
		{
			UE_LOG(LogTidebound, Warning, TEXT("%s: no component named '%s' for the stowed anchor."), *GetNameSafe(GetOwner()), *StowedAnchorComponentName.ToString());
		}
	}
	UpdateStowedAnchor();
}

void UTBAnchorComponent::OnRep_Anchored()
{
	UpdateStowedAnchor();
}

void UTBAnchorComponent::UpdateStowedAnchor()
{
	if (StowedAnchor)
	{
		StowedAnchor->SetVisibility(!bAnchored, true);
	}
}

bool UTBAnchorComponent::LetGoAnchor(bool bForce)
{
	ATBShip* Ship = GetShip();
	if (!Ship || !Ship->HasAuthority() || bAnchored)
	{
		return false;
	}
	FVector Point;
	ATBIsland* Bed = nullptr;
	const FText Problem = GetLetGoProblem(&Point, &Bed, bForce);
	if (!Problem.IsEmpty())
	{
		UE_LOG(LogTidebound, Log, TEXT("%s can't let go its anchor: %s"), *Ship->GetName(), *Problem.ToString());
		return false;
	}
	bAnchored = true;
	WeighProgress = 0.f;
	Island = Bed;
	AnchorLocal = Bed->GetActorTransform().InverseTransformPosition(Point);
	UpdateStowedAnchor();
	UE_LOG(LogTidebound, Log, TEXT("%s: anchor down off %s, %.1f m below the bow"), *Ship->GetName(), *Bed->GetDisplayName().ToString(),
		(GetComponentLocation().Z - Point.Z) / 100.f);
	return true;
}

void UTBAnchorComponent::SetWeighProgressAtLeast(float Fraction)
{
	if (!bAnchored || !GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	WeighProgress = FMath::Max(WeighProgress, FMath::Clamp(Fraction, 0.f, 1.f));
	if (WeighProgress >= 1.f)
	{
		StowAnchor();
	}
}

void UTBAnchorComponent::AddWeighProgress(float Fraction)
{
	SetWeighProgressAtLeast(WeighProgress + FMath::Max(0.f, Fraction));
}

void UTBAnchorComponent::StowAnchor()
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	const bool bWasDown = bAnchored;
	bAnchored = false;
	WeighProgress = 0.f;
	Island.Reset();
	UpdateStowedAnchor();
	if (bWasDown)
	{
		UE_LOG(LogTidebound, Log, TEXT("%s: anchor up"), *GetNameSafe(GetOwner()));
	}
}

#undef LOCTEXT_NAMESPACE
