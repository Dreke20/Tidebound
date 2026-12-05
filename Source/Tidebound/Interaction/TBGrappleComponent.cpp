#include "Interaction/TBGrappleComponent.h"
#include "Characters/TBCharacter.h"
#include "Characters/TBCharacterMovementComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Ships/TBShip.h"
#include "Ships/TBShipData.h"
#include "Ships/TBShipLashComponent.h"
#include "Core/TBPlayerState.h"
#include "Core/TBPvP.h"
#include "Tidebound.h"

#define LOCTEXT_NAMESPACE "TBGrapple"

UTBGrappleComponent::UTBGrappleComponent()
{
	FocusRadius = 60.f;
	ThrowPrompt = LOCTEXT("Throw", "Throw grapples");
	CutPrompt = LOCTEXT("Cut", "Cut lines");
	NoColoursPrompt = LOCTEXT("NoColours", "They fly no colours");
}

ATBShip* UTBGrappleComponent::GetShip() const
{
	return Cast<ATBShip>(GetOwner());
}

bool UTBGrappleComponent::IsHoldingLines() const
{
	const ATBShip* Ship = GetShip();
	const UTBShipLashComponent* Lash = Ship ? Ship->GetLash() : nullptr;
	return Lash && Lash->IsLashed() && Lash->GetFacingSide() == Side;
}

bool UTBGrappleComponent::CanGrapple(const ATBShip* Target, FString* OutWhy) const
{
	auto Fail = [OutWhy](const TCHAR* Why)
	{
		if (OutWhy)
		{
			*OutWhy = Why;
		}
		return false;
	};
	const ATBShip* Ship = GetShip();
	const UTBShipData* Data = Ship ? Ship->GetShipData() : nullptr;
	if (!Data || !Target || Target == Ship)
	{
		return Fail(TEXT("no ship"));
	}
	if (!Ship->IsAfloat() || !Target->IsAfloat())
	{
		return Fail(TEXT("sinking"));
	}
	if (Ship->GetLash()->IsLashed() || Target->GetLash()->IsLashed())
	{
		return Fail(TEXT("already lashed"));
	}

	// Beam side facing: the target must be on this rail's side.
	const FTransform ShipXf(Ship->GetActorQuat(), Ship->GetActorLocation());
	const double SideSign = Side == ETBBroadsideSide::Starboard ? 1.0 : -1.0;
	if (ShipXf.InverseTransformPosition(Target->GetActorLocation()).Y * SideSign <= 0.0)
	{
		return Fail(TEXT("wrong side"));
	}

	// Range: from this point on the rail to the target's hull.
	FVector OnHull;
	float Distance = Target->GetHullMesh()->GetClosestPointOnCollision(GetComponentLocation(), OnHull);
	if (Distance < 0.f)
	{
		Distance = FVector::Dist(GetComponentLocation(), Target->GetActorLocation()); // no simple collision: centre distance
	}
	if (Distance > Data->GrappleRange)
	{
		return Fail(TEXT("out of range"));
	}

	const float RelativeSpeed = (Ship->GetVelocity() - Target->GetVelocity()).Size2D() / 100.f;
	if (RelativeSpeed > Data->GrappleMaxRelativeSpeed)
	{
		return Fail(TEXT("too fast"));
	}

	const float HeadingDelta = FMath::Abs(FMath::FindDeltaAngleDegrees(Ship->GetActorRotation().Yaw, Target->GetActorRotation().Yaw));
	if (FMath::Min(HeadingDelta, 180.f - HeadingDelta) > Data->GrappleMaxHeadingDeg)
	{
		return Fail(TEXT("heading"));
	}
	return true;
}

ATBShip* UTBGrappleComponent::FindGrappleTarget() const
{
	const ATBShip* Ship = GetShip();
	UWorld* World = GetWorld();
	if (!Ship || !World)
	{
		return nullptr;
	}
	ATBShip* Best = nullptr;
	double BestDist = TNumericLimits<double>::Max();
	for (TActorIterator<ATBShip> It(World); It; ++It)
	{
		ATBShip* Other = *It;
		const double Dist = FVector::DistSquared(Other->GetActorLocation(), GetComponentLocation());
		if (Other != Ship && Dist < BestDist && CanGrapple(Other))
		{
			Best = Other;
			BestDist = Dist;
		}
	}
	return Best;
}

bool UTBGrappleComponent::CanInteract(const ATBCharacter* Character) const
{
	const ATBShip* Ship = GetShip();
	const UTBCharacterMovementComponent* Move = Character ? Character->GetTBMovement() : nullptr;
	if (!Super::CanInteract(Character) || !Ship || !Ship->IsAfloat() || !Move || Move->IsOverboard())
	{
		return false;
	}
	if (Ship->GetLash()->IsLashed())
	{
		return IsHoldingLines();
	}
	return FindGrappleTarget() != nullptr;
}

FText UTBGrappleComponent::GetPrompt(const ATBCharacter* Character) const
{
	if (IsHoldingLines())
	{
		return CutPrompt;
	}
	return IsBlocked(Character) ? NoColoursPrompt : ThrowPrompt;
}

bool UTBGrappleComponent::IsBlocked(const ATBCharacter* Character) const
{
	if (IsHoldingLines())
	{
		return false; // cutting is always allowed
	}
	const ATBShip* Target = FindGrappleTarget();
	const ATBPlayerState* Player = TBPvP::GetCharacterPlayer(Character);
	return Target && TBPvP::CheckShip(Player, Target) == ETBHarm::Protected;
}

bool UTBGrappleComponent::Interact(ATBCharacter* Character)
{
	if (!CanInteract(Character))
	{
		return false;
	}
	if (IsBlocked(Character))
	{
		return false;
	}
	ATBShip* Target = IsHoldingLines() ? nullptr : FindGrappleTarget();
	const bool bDone = IsHoldingLines() ? CutLines() : ThrowGrapple(Target);
	if (bDone && Target)
	{
		TBPvP::NoteShipHarmed(TBPvP::GetCharacterPlayer(Character), Target); // grappling another player's ship is harm
	}
	if (bDone)
	{
		OnInteracted.Broadcast(this, Character);
	}
	return bDone;
}

bool UTBGrappleComponent::ThrowGrapple(ATBShip* Target)
{
	ATBShip* Ship = GetShip();
	FString Why;
	if (!Ship || !Ship->HasAuthority() || !CanGrapple(Target, &Why))
	{
		UE_LOG(LogTidebound, Log, TEXT("%s.%s: can't grapple %s (%s)"), *GetNameSafe(Ship), *GetName(), *GetNameSafe(Target), *Why);
		return false;
	}
	return UTBShipLashComponent::Lash(Ship, Side, Target);
}

bool UTBGrappleComponent::CutLines()
{
	ATBShip* Ship = GetShip();
	if (!Ship || !Ship->HasAuthority() || !IsHoldingLines())
	{
		return false;
	}
	Ship->GetLash()->CutLines(FString::Printf(TEXT("cut at %s"), *GetName()));
	return true;
}

#undef LOCTEXT_NAMESPACE
