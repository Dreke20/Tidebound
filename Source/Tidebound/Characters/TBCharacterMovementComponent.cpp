#include "Characters/TBCharacterMovementComponent.h"
#include "Characters/TBCharacter.h"
#include "Characters/TBCharacterData.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "Ships/TBShip.h"
#include "World/TBWaterQuery.h"
#include "WaterBodyComponent.h"

UTBCharacterMovementComponent::UTBCharacterMovementComponent()
{
	// Riding ships (Phase 2 spec 4.1): follow the deck's full transform, keep yawing with it,
	// and carry its velocity when stepping or jumping off.
	bIgnoreBaseRotation = false;
	bStayBasedInAir = true;
	bImpartBaseVelocityX = true;
	bImpartBaseVelocityY = true;
	bImpartBaseVelocityZ = true;
	bImpartBaseAngularVelocity = true;
	bOrientRotationToMovement = false;
}

void UTBCharacterMovementComponent::ApplyCharacterData(const UTBCharacterData* Data)
{
	if (!Data)
	{
		return;
	}
	DataWalkSpeed = Data->WalkSpeed;
	DataSprintSpeed = Data->SprintSpeed;
	MaxWalkSpeed = DataWalkSpeed;
	JumpZVelocity = Data->JumpZVelocity;
	AirControl = Data->AirControl;
	StayBasedInAirHeight = Data->StayBasedInAirHeight;
	EnterWaterDepth = Data->EnterWaterDepth;
	SwimDepth = Data->SwimDepth;
	WadeDepth = Data->WadeDepth;
	WadeExitMargin = Data->WadeExitMargin;
	SwimSpeed = Data->SwimSpeed;
	SwimHeightInterpSpeed = Data->SwimHeightInterpSpeed;
	SwimFriction = Data->SwimFriction;
	BrakingDecelerationSwimming = Data->SwimBraking; // swimming slows to a stop when you let go
	ClimbTime = Data->ClimbTime;
	ClimbOverHeight = Data->ClimbOverHeight;
	ClimbUpShare = FMath::Clamp(Data->ClimbUpShare, 0.1f, 0.95f);
}

void UTBCharacterMovementComponent::SetSprinting(bool bNewSprinting)
{
	bSprinting = bNewSprinting;
}

float UTBCharacterMovementComponent::GetMaxSpeed() const
{
	if (MovementMode == MOVE_Walking || MovementMode == MOVE_NavWalking)
	{
		return bSprinting ? DataSprintSpeed : DataWalkSpeed;
	}
	if (IsOverboard())
	{
		return SwimSpeed;
	}
	return Super::GetMaxSpeed();
}

ATBShip* UTBCharacterMovementComponent::GetBaseShip() const
{
	const UPrimitiveComponent* Base = Cast<UPrimitiveComponent>(GetMovementBaseObject());
	return Base ? Cast<ATBShip>(Base->GetOwner()) : nullptr;
}

float UTBCharacterMovementComponent::SampleWaterHeight(const FVector& Location) const
{
	if (!OceanBody.IsValid())
	{
		OceanBody = TBWater::FindOceanBody(GetWorld());
	}
	return TBWater::SampleHeight(OceanBody.Get(), Location, /*bSimpleWaves*/ false, 0.f);
}

float UTBCharacterMovementComponent::SampleCalmWaterHeight(const FVector& Location) const
{
	if (!OceanBody.IsValid())
	{
		OceanBody = TBWater::FindOceanBody(GetWorld());
	}
	return TBWater::SampleCalmHeight(OceanBody.Get(), Location, 0.f);
}

void UTBCharacterMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);

	// Overboard: feet below the surface (plus EnterWaterDepth) while not standing on a ship, unless there is ground under
	// the water shallow enough to wade (Phase 3: island shallows).
	if (!CharacterOwner || !UpdatedComponent || (MovementMode != MOVE_Falling && MovementMode != MOVE_Walking) || GetBaseShip())
	{
		return;
	}
	const FVector Location = UpdatedComponent->GetComponentLocation();
	const float Feet = Location.Z - CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Surface = SampleWaterHeight(Location);
	if (Feet >= Surface + EnterWaterDepth)
	{
		return;
	}
	// Depth is measured from the calm sea level, not the passing wave: a crest washing up the beach doesn't sweep you off
	// your feet, and the wade/swim line doesn't flicker with every wave.
	FHitResult Ground;
	if (FindWadeGround(Location, Ground) && SampleCalmWaterHeight(Location) - Ground.ImpactPoint.Z < WadeDepth)
	{
		return; // wading
	}
	SetMovementMode(MOVE_Custom, static_cast<uint8>(ETBCustomMove::Swim));
}

bool UTBCharacterMovementComponent::FindWadeGround(const FVector& Location, FHitResult& OutHit) const
{
	if (!CharacterOwner)
	{
		return false;
	}
	// Far enough down to find the bottom under a swimmer (feet SwimDepth under the surface) in water up to WadeDepth deep.
	const float HalfHeight = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector End = Location - FVector(0.f, 0.f, HalfHeight + WadeDepth + SwimDepth);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TBWadeGround), false, CharacterOwner);
	FCollisionResponseParams Response;
	InitCollisionParams(Params, Response);
	if (!GetWorld()->LineTraceSingleByChannel(OutHit, Location, End, UpdatedComponent->GetCollisionObjectType(), Params, Response))
	{
		return false;
	}
	// Ships aren't ground: a swimmer alongside a hull stays a swimmer (they climb the nets).
	return IsWalkable(OutHit) && !Cast<ATBShip>(OutHit.GetActor());
}

void UTBCharacterMovementComponent::PhysCustom(float DeltaTime, int32 Iterations)
{
	if (IsInCustomMode(ETBCustomMove::Swim))
	{
		PhysSwim(DeltaTime, Iterations);
	}
	else if (IsInCustomMode(ETBCustomMove::Climb))
	{
		PhysClimb(DeltaTime, Iterations);
	}
	else
	{
		Super::PhysCustom(DeltaTime, Iterations);
	}
}

void UTBCharacterMovementComponent::PhysSwim(float DeltaTime, int32 Iterations)
{
	if (DeltaTime < MIN_TICK_TIME || !CharacterOwner)
	{
		return;
	}
	// Shallow enough to stand: wade out (fall the last few cm onto the bottom, then walk).
	{
		FHitResult Ground;
		const FVector Here = UpdatedComponent->GetComponentLocation();
		if (FindWadeGround(Here, Ground) && SampleCalmWaterHeight(Here) - Ground.ImpactPoint.Z < WadeDepth - WadeExitMargin)
		{
			SetMovementMode(MOVE_Falling);
			StartNewPhysics(DeltaTime, Iterations);
			return;
		}
	}

	// Horizontal: input acceleration up to SwimSpeed, no sprint, no jump.
	Acceleration.Z = 0.f;
	Velocity.Z = 0.f;
	CalcVelocity(DeltaTime, SwimFriction, /*bFluid*/ true, BrakingDecelerationSwimming);

	// Vertical: ease toward the wave surface, feet SwimDepth below it (head above water).
	const FVector Location = UpdatedComponent->GetComponentLocation();
	const float HalfHeight = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float TargetZ = SampleWaterHeight(Location) - SwimDepth + HalfHeight;
	Velocity.Z = (TargetZ - Location.Z) * SwimHeightInterpSpeed;

	const FVector Delta = Velocity * DeltaTime;
	FHitResult Hit;
	SafeMoveUpdatedComponent(Delta, UpdatedComponent->GetComponentQuat(), /*bSweep*/ true, Hit);
	if (Hit.IsValidBlockingHit())
	{
		HandleImpact(Hit, DeltaTime, Delta);
		SlideAlongSurface(Delta, 1.f - Hit.Time, Hit.Normal, Hit, /*bHandleImpact*/ true);
	}
}

bool UTBCharacterMovementComponent::StartClimb(ATBShip* Ship, const FVector& TargetLocation, UPrimitiveComponent* Deck)
{
	if (!Ship || !UpdatedComponent || !CharacterOwner || !CharacterOwner->HasAuthority())
	{
		return false;
	}
	const FTransform& Xf = Ship->GetActorTransform();
	ClimbShip = Ship;
	ClimbDeck = Deck;
	ClimbStartLocal = Xf.InverseTransformPosition(UpdatedComponent->GetComponentLocation());
	ClimbEndLocal = Xf.InverseTransformPosition(TargetLocation);
	ClimbAlpha = 0.f;
	StopMovementImmediately();
	SetMovementMode(MOVE_Custom, static_cast<uint8>(ETBCustomMove::Climb));
	if (ATBCharacter* Character = Cast<ATBCharacter>(CharacterOwner))
	{
		Character->PlaceAboard(Ship); // the hull's sweep ignores us from now on
	}
	return true;
}

void UTBCharacterMovementComponent::PhysClimb(float DeltaTime, int32 Iterations)
{
	ATBShip* Ship = ClimbShip.Get();
	if (!Ship)
	{
		SetMovementMode(MOVE_Falling);
		return;
	}
	ClimbAlpha = FMath::Min(1.f, ClimbAlpha + DeltaTime / FMath::Max(0.05f, ClimbTime));

	// Straight up the hull side to just above the deck, then in over the gangway (no animation: a simple lerp, spec 6).
	const FVector Over(ClimbStartLocal.X, ClimbStartLocal.Y, ClimbEndLocal.Z + ClimbOverHeight);
	const float UpShare = ClimbUpShare;
	const FVector Local = ClimbAlpha < UpShare
		? FMath::Lerp(ClimbStartLocal, Over, FMath::InterpEaseInOut(0.f, 1.f, ClimbAlpha / UpShare, 2.f))
		: FMath::Lerp(Over, ClimbEndLocal, FMath::InterpEaseInOut(0.f, 1.f, (ClimbAlpha - UpShare) / (1.f - UpShare), 2.f));
	UpdatedComponent->SetWorldLocation(Ship->GetActorTransform().TransformPosition(Local), false, nullptr, ETeleportType::TeleportPhysics);
	Velocity = FVector::ZeroVector;

	if (ClimbAlpha >= 1.f)
	{
		SetMovementMode(MOVE_Walking);
		if (UPrimitiveComponent* Deck = ClimbDeck.Get())
		{
			FMovementBaseInterfaceData DeckBase{TObjectPtr<UObject>(Deck)};
			CharacterOwner->SetBase(&DeckBase);
		}
		ClimbShip.Reset();
		ClimbDeck.Reset();
	}
}
