#include "Ships/TBShipLashComponent.h"
#include "Ships/TBShip.h"
#include "Ships/TBShipData.h"
#include "Ships/TBShipMovementComponent.h"
#include "Interaction/TBGrappleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Controller.h"
#include "Net/UnrealNetwork.h"
#include "Tidebound.h"

namespace
{
	/** Location and rotation only: ship actors can be scaled (BP_Ship_Target is 1.4), relative offsets must not be. */
	FTransform RigidTransform(const AActor* Actor)
	{
		return FTransform(Actor->GetActorQuat(), Actor->GetActorLocation());
	}

	/**
	 * Heading frame: location and yaw only. The follower is held in the leader's heading frame, not its full frame:
	 * with roll in it, the leader's heel would lever a ship 6 m alongside up and down by a metre.
	 */
	FTransform HeadingFrame(const AActor* Actor)
	{
		return FTransform(FRotator(0.0, Actor->GetActorRotation().Yaw, 0.0), Actor->GetActorLocation());
	}

	bool IsPlayerHelmed(const ATBShip* Ship)
	{
		const AController* Controller = Ship ? Ship->GetController() : nullptr;
		return Controller && Controller->IsPlayerController();
	}

	ETBBroadsideSide SideOf(const AActor* From, const AActor* Toward)
	{
		return RigidTransform(From).InverseTransformPosition(Toward->GetActorLocation()).Y >= 0.0 ? ETBBroadsideSide::Starboard : ETBBroadsideSide::Port;
	}

	FVector GrapplePoint(const ATBShip* Ship, ETBBroadsideSide Side)
	{
		const UTBGrappleComponent* Grapple = Ship->GetGrapple(Side);
		return Grapple ? Grapple->GetComponentLocation() : Ship->GetActorLocation();
	}
}

UTBShipLashComponent::UTBShipLashComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics; // after both ships have moved
	SetIsReplicatedByDefault(true);
}

void UTBShipLashComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UTBShipLashComponent, LashNet);
}

void UTBShipLashComponent::WriteLashNet()
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return;
	}
	LashNet.Partner = Partner.Get();
	LashNet.bThrower = bThrower;
	LashNet.bFollower = bFollower;
	LashNet.FacingSide = FacingSide;
	Owner->ForceNetUpdate();
}

void UTBShipLashComponent::OnRep_LashNet()
{
	Partner = LashNet.Partner;
	bThrower = LashNet.bThrower;
	bFollower = LashNet.bFollower;
	FacingSide = LashNet.FacingSide;
	if (bThrower && Partner.IsValid())
	{
		if (Lines.IsEmpty())
		{
			CreateLines();
		}
	}
	else
	{
		DestroyLines();
	}
}

ATBShip* UTBShipLashComponent::GetShip() const
{
	return Cast<ATBShip>(GetOwner());
}

const UTBShipLashComponent* UTBShipLashComponent::GetPairOwner() const
{
	if (bThrower)
	{
		return this;
	}
	const ATBShip* Other = Partner.Get();
	return Other ? Other->GetLash() : nullptr;
}

ATBShip* UTBShipLashComponent::GetLeader() const
{
	return bFollower ? Partner.Get() : GetShip();
}

ATBShip* UTBShipLashComponent::GetFollower() const
{
	return bFollower ? GetShip() : Partner.Get();
}

bool UTBShipLashComponent::IsPulling() const
{
	return IsLashed() && GetPullAlpha() < 1.f;
}

float UTBShipLashComponent::GetPullAlpha() const
{
	const UTBShipLashComponent* PairOwner = IsLashed() ? GetPairOwner() : nullptr;
	return PairOwner ? PairOwner->PullAlpha : 0.f;
}

bool UTBShipLashComponent::Lash(ATBShip* Thrower, ETBBroadsideSide ThrowerSide, ATBShip* Target, bool bInstant)
{
	UTBShipLashComponent* ThrowerLash = Thrower ? Thrower->GetLash() : nullptr;
	UTBShipLashComponent* TargetLash = Target ? Target->GetLash() : nullptr;
	const UTBShipData* ThrowerData = Thrower ? Thrower->GetShipData() : nullptr;
	if (!ThrowerLash || !TargetLash || !ThrowerData || !Target->GetShipData() || Thrower == Target || !Thrower->HasAuthority()
		|| ThrowerLash->IsLashed() || TargetLash->IsLashed())
	{
		return false;
	}

	// Spec 7.2: the ship with a player at its helm leads, or else the thrower.
	const bool bTargetLeads = IsPlayerHelmed(Target) && !IsPlayerHelmed(Thrower);
	ATBShip* Leader = bTargetLeads ? Target : Thrower;
	ATBShip* Follower = bTargetLeads ? Thrower : Target;
	const UTBShipData* LeaderData = Leader->GetShipData();
	const UTBShipData* FollowerData = Follower->GetShipData();

	// Lashed pose, in the leader's frame: alongside on the side the follower is on, parallel or anti-parallel (whichever
	// is nearer), the rails BoardingGap apart and the gangways lined up. Only XY and yaw are held: each hull floats on its own.
	FTransform Start = HeadingFrame(Follower).GetRelativeTransform(HeadingFrame(Leader));
	Start.SetLocation(FVector(Start.GetLocation().X, Start.GetLocation().Y, 0.0));
	const double Dir = FMath::Abs(FMath::FindDeltaAngleDegrees(Leader->GetActorRotation().Yaw, Follower->GetActorRotation().Yaw)) <= 90.f ? 1.0 : -1.0;
	const double Side = Start.GetLocation().Y >= 0.0 ? 1.0 : -1.0;
	const FVector LeaderScale = Leader->GetActorScale3D();
	const FVector FollowerScale = Follower->GetActorScale3D();
	const double Beam = LeaderData->RailHalfBeam * LeaderScale.Y + ThrowerData->BoardingGap + FollowerData->RailHalfBeam * FollowerScale.Y;
	const FVector TargetLocation(LeaderData->GangwayX * LeaderScale.X - Dir * FollowerData->GangwayX * FollowerScale.X, Side * Beam, 0.0);

	ThrowerLash->RelTarget = FTransform(FRotator(0.0, Dir > 0.0 ? 0.0 : 180.0, 0.0), TargetLocation);
	ThrowerLash->RelStart = bInstant ? ThrowerLash->RelTarget : Start;
	ThrowerLash->PullAlpha = bInstant ? 1.f : 0.f;
	ThrowerLash->PullTime = ThrowerData->PullTime;
	ThrowerLash->BreakDistance = ThrowerData->GrappleBreakDistance;

	ThrowerLash->Partner = Target;
	ThrowerLash->bThrower = true;
	ThrowerLash->bFollower = Follower == Thrower;
	ThrowerLash->FacingSide = ThrowerSide;
	TargetLash->Partner = Thrower;
	TargetLash->bThrower = false;
	TargetLash->bFollower = Follower == Target;
	TargetLash->FacingSide = SideOf(Target, Thrower);

	// Lashed hulls never stop each other's sweeps (the follower doesn't sweep at all while it follows).
	Thrower->GetHullMesh()->IgnoreActorWhenMoving(Target, true);
	Target->GetHullMesh()->IgnoreActorWhenMoving(Thrower, true);
	SetTickOrder(Leader, Follower, true);

	ThrowerLash->CreateLines();
	ThrowerLash->WriteLashNet();
	TargetLash->WriteLashNet();

	UE_LOG(LogTidebound, Log, TEXT("%s grapples %s (%s side): %s leads, %s, pulling in over %.1f s"), *Thrower->GetName(), *Target->GetName(),
		ThrowerSide == ETBBroadsideSide::Port ? TEXT("port") : TEXT("starboard"), *Leader->GetName(),
		Dir > 0.0 ? TEXT("parallel") : TEXT("anti-parallel"), bInstant ? 0.f : ThrowerData->PullTime);
	return true;
}

void UTBShipLashComponent::CutLines(const FString& Reason)
{
	ATBShip* Ship = GetShip();
	ATBShip* Other = Partner.Get();
	if (!Ship || !Other || !Ship->HasAuthority())
	{
		return;
	}
	SetTickOrder(GetLeader(), GetFollower(), false);
	Ship->GetHullMesh()->IgnoreActorWhenMoving(Other, false);
	Other->GetHullMesh()->IgnoreActorWhenMoving(Ship, false);
	Clear(Other->GetLash());
	Clear(this);
	UE_LOG(LogTidebound, Log, TEXT("%s and %s: lines cut (%s)"), *Ship->GetName(), *Other->GetName(), *Reason);
}

void UTBShipLashComponent::Clear(UTBShipLashComponent* Lash)
{
	if (!Lash)
	{
		return;
	}
	Lash->Partner.Reset();
	Lash->bFollower = false;
	Lash->bThrower = false;
	Lash->PullAlpha = 1.f;
	Lash->DestroyLines();
	Lash->WriteLashNet();
}

void UTBShipLashComponent::SetTickOrder(ATBShip* Leader, ATBShip* Follower, bool bAdd)
{
	UTBShipMovementComponent* LeaderMove = Leader ? Leader->GetShipMovement() : nullptr;
	UTBShipMovementComponent* FollowerMove = Follower ? Follower->GetShipMovement() : nullptr;
	if (!LeaderMove || !FollowerMove)
	{
		return;
	}
	if (bAdd)
	{
		FollowerMove->AddTickPrerequisiteComponent(LeaderMove);
	}
	else
	{
		FollowerMove->RemoveTickPrerequisiteComponent(LeaderMove);
	}
}

bool UTBShipLashComponent::GetFollowTransform(FTransform& OutTransform) const
{
	const UTBShipLashComponent* PairOwner = IsFollower() ? GetPairOwner() : nullptr;
	const ATBShip* Leader = Partner.Get();
	if (!PairOwner || !Leader)
	{
		return false;
	}
	FTransform Rel;
	Rel.Blend(PairOwner->RelStart, PairOwner->RelTarget, FMath::SmoothStep(0.f, 1.f, PairOwner->PullAlpha));
	OutTransform = Rel * HeadingFrame(Leader);
	return true;
}

void UTBShipLashComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!Partner.IsValid())
	{
		if (!Partner.IsExplicitlyNull())
		{
			Clear(this); // the partner was destroyed
		}
		return;
	}
	if (!bThrower)
	{
		return;
	}
	if (GetOwner()->HasAuthority())
	{
		PullAlpha = FMath::Min(1.f, PullAlpha + DeltaTime / FMath::Max(PullTime, KINDA_SMALL_NUMBER));
		CheckBreak();
		if (!IsLashed())
		{
			return;
		}
		UpdateRoles();
	}
	UpdateLines();
}

void UTBShipLashComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsLashed())
	{
		CutLines(TEXT("removed"));
	}
	DestroyLines();
	Super::EndPlay(EndPlayReason);
}

void UTBShipLashComponent::CheckBreak()
{
	const ATBShip* Ship = GetShip();
	const ATBShip* Other = Partner.Get();
	if (!Ship->IsAfloat() || !Other->IsAfloat())
	{
		CutLines(TEXT("sinking"));
		return;
	}
	const UTBShipLashComponent* OtherLash = Other->GetLash();
	const double Stretch = FVector::Dist(GrapplePoint(Ship, FacingSide), GrapplePoint(Other, OtherLash->FacingSide));
	if (Stretch > BreakDistance)
	{
		CutLines(FString::Printf(TEXT("parted at %.0f m"), Stretch / 100.0));
	}
}

void UTBShipLashComponent::UpdateRoles()
{
	ATBShip* Leader = GetLeader();
	ATBShip* Follower = GetFollower();
	if (IsPulling() || !IsPlayerHelmed(Follower) || IsPlayerHelmed(Leader))
	{
		return;
	}
	// A player took the follower's helm: it leads from now on. Same pose, seen from the other ship.
	SetTickOrder(Leader, Follower, false);
	RelTarget = RelTarget.Inverse();
	RelStart = RelTarget;
	bFollower = !bFollower;
	if (UTBShipLashComponent* OtherLash = Partner->GetLash())
	{
		OtherLash->bFollower = !OtherLash->bFollower;
		OtherLash->WriteLashNet();
	}
	WriteLashNet();
	SetTickOrder(Follower, Leader, true);
	UE_LOG(LogTidebound, Log, TEXT("%s now leads %s"), *Follower->GetName(), *Leader->GetName());
}

void UTBShipLashComponent::GetLineEnds(int32 Index, FVector& OutA, FVector& OutB) const
{
	const ATBShip* Ship = GetShip();
	const ATBShip* Other = Partner.Get();
	const FVector Along = Ship->GetActorForwardVector() * ((Index - (LineCount - 1) * 0.5f) * LineSpacing);
	OutA = GrapplePoint(Ship, FacingSide) + Along;
	OutB = GrapplePoint(Other, Other->GetLash()->FacingSide) + Along;
}

void UTBShipLashComponent::UpdateLines()
{
	for (int32 i = 0; i < Lines.Num(); ++i)
	{
		UStaticMeshComponent* Line = Lines[i];
		if (!Line)
		{
			continue;
		}
		FVector A, B;
		GetLineEnds(i, A, B);
		const FVector Span = B - A;
		const double Length = Span.Size();
		if (Length < 1.0)
		{
			Line->SetVisibility(false);
			continue;
		}
		Line->SetVisibility(true);
		Line->SetWorldLocationAndRotation((A + B) * 0.5, FRotationMatrix::MakeFromZ(Span).ToQuat());
		const double Thickness = LineDiameter / LineMeshDiameter;
		Line->SetWorldScale3D(FVector(Thickness, Thickness, Length / LineMeshLength));
	}
}

void UTBShipLashComponent::CreateLines()
{
	ATBShip* Thrower = GetShip();
	if (!LineMesh || !Thrower)
	{
		return;
	}
	for (int32 i = 0; i < LineCount; ++i)
	{
		UStaticMeshComponent* Line = NewObject<UStaticMeshComponent>(Thrower, NAME_None, RF_Transient);
		Line->SetMobility(EComponentMobility::Movable);
		Line->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Line->SetStaticMesh(LineMesh);
		if (LineMaterial)
		{
			Line->SetMaterial(0, LineMaterial);
		}
		Line->SetupAttachment(Thrower->GetRootComponent());
		Line->SetUsingAbsoluteLocation(true);
		Line->SetUsingAbsoluteRotation(true);
		Line->SetUsingAbsoluteScale(true);
		Line->RegisterComponent();
		Lines.Add(Line);
	}
	UpdateLines();
}

void UTBShipLashComponent::DestroyLines()
{
	for (UStaticMeshComponent* Line : Lines)
	{
		if (Line)
		{
			Line->DestroyComponent();
		}
	}
	Lines.Reset();
}
