#include "Characters/TBCharacterMovementComponent.h"
#include "Characters/TBCharacter.h"
#include "Characters/TBCharacterData.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "Ships/TBShip.h"
#include "World/TBWaterQuery.h"
#include "WaterBodyComponent.h"
#include "Core/TBNetSettings.h"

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

	// Overboard: feet below the sea level (plus EnterWaterDepth) while not standing on a ship, unless there is ground under
	// the water shallow enough to wade (Phase 3: island shallows).
	// Other players' characters (simulated proxies) take their mode from the server, splash included.
	if (!CharacterOwner || !UpdatedComponent || CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy
		|| (MovementMode != MOVE_Falling && MovementMode != MOVE_Walking) || GetBaseShip())
	{
		return;
	}
	// Measured against the calm sea level, not the passing wave (Phase 4 T3): the calm level is the same on every machine at
	// every moment, so the server and the falling player's client switch to swimming on the same move. PhysSwim then eases
	// the swimmer onto the wave surface.
	const FVector Location = UpdatedComponent->GetComponentLocation();
	const float Feet = Location.Z - CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Surface = SampleCalmWaterHeight(Location);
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

bool UTBCharacterMovementComponent::ComputeClimb(const ATBShip* Ship, const FVector& TargetLocation, FVector& OutStartLocal, FVector& OutEndLocal) const
{
	if (!Ship || !UpdatedComponent)
	{
		return false;
	}
	const FTransform& Xf = Ship->GetActorTransform();
	OutStartLocal = Xf.InverseTransformPosition(UpdatedComponent->GetComponentLocation());
	OutEndLocal = Xf.InverseTransformPosition(TargetLocation);
	return true;
}

bool UTBCharacterMovementComponent::StartClimb(ATBShip* Ship, const FVector& StartLocal, const FVector& EndLocal, UPrimitiveComponent* Deck)
{
	if (!Ship || !UpdatedComponent || !CharacterOwner || !(CharacterOwner->HasAuthority() || CharacterOwner->IsLocallyControlled()))
	{
		return false;
	}
	ClimbShip = Ship;
	ClimbDeck = Deck;
	ClimbStartLocal = StartLocal;
	ClimbEndLocal = EndLocal;
	ClimbAlpha = 0.f;
	StopMovementImmediately();
	SetMovementMode(MOVE_Custom, static_cast<uint8>(ETBCustomMove::Climb));
	if (Deck)
	{
		// Based on the deck while climbing (the mode change cleared the base): client and server then compare the climber's
		// position in the ship's frame, which they agree on, not in the world, where each sees the ship at its own time.
		FMovementBaseInterfaceData DeckBase{TObjectPtr<UObject>(Deck)};
		CharacterOwner->SetBase(&DeckBase);
	}
	if (ATBCharacter* Character = Cast<ATBCharacter>(CharacterOwner))
	{
		Character->PlaceAboard(Ship); // the hull's sweep ignores us from now on (authority; clients don't sweep hulls)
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

void UTBCharacterMovementComponent::OnMovementUpdated(float DeltaSeconds, const FVector& OldLocation, const FVector& OldVelocity)
{
	Super::OnMovementUpdated(DeltaSeconds, OldLocation, OldVelocity);
	if (GetBaseShip() || GetClimbShip())
	{
		if (const UWorld* World = GetWorld())
		{
			LastShipBaseTime = World->GetTimeSeconds();
		}
	}
}

void UTBCharacterMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);
	bSprinting = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
}

FNetworkPredictionData_Client* UTBCharacterMovementComponent::GetPredictionData_Client() const
{
	if (!ClientPredictionData)
	{
		UTBCharacterMovementComponent* MutableThis = const_cast<UTBCharacterMovementComponent*>(this);
		MutableThis->ClientPredictionData = new FNetworkPredictionData_Client_TB(*this);
	}
	return ClientPredictionData;
}

bool UTBCharacterMovementComponent::UseNetSlack(const FVector& ClientWorldLocation, const FMovementBaseInterfaceData* ClientBase, uint8 ClientMovementMode, bool& bOutWithin) const
{
	bOutWithin = false;
	if (!UpdatedComponent)
	{
		return false;
	}
	const UTBNetSettings* Settings = GetDefault<UTBNetSettings>();
	const FVector LocDiff = UpdatedComponent->GetComponentLocation() - ClientWorldLocation;
	const UWorld* World = GetWorld();
	const UPrimitiveComponent* ServerBase = Cast<UPrimitiveComponent>(GetMovementBaseObject());
	const UPrimitiveComponent* ClientBasePart = ClientBase ? Cast<UPrimitiveComponent>(ClientBase->GetMovementBaseObject()) : nullptr;
	const ATBShip* ServerShip = ServerBase ? Cast<ATBShip>(ServerBase->GetOwner()) : nullptr;
	const ATBShip* ClientShip = ClientBasePart ? Cast<ATBShip>(ClientBasePart->GetOwner()) : nullptr;

	// Boarding: the client has landed on (or stepped across onto) a ship's deck while the server still has them in the air or
	// on another ship. Each machine draws the ships a little differently, so the moment of landing differs; take the client's
	// landing (ClientWorldLocation is their spot on that deck, in this machine's frame) if it is near. The engine then takes
	// the client's mode and base with it.
	TEnumAsByte<EMovementMode> ClientMode;
	TEnumAsByte<EMovementMode> ClientGroundMode;
	uint8 ClientCustomMode = 0;
	UnpackNetworkMovementMode(ClientMovementMode, ClientMode, ClientCustomMode, ClientGroundMode);
	if (ClientShip && ClientShip != ServerShip && ClientMode == MOVE_Walking
		&& (IsMovingOnGround() || IsFalling()) && (ServerShip || (World && World->GetTimeSeconds() - LastShipBaseTime <= Settings->OffShipNetGraceTime)))
	{
		bOutWithin = LocDiff.SizeSquared() <= FMath::Square(Settings->OffShipNetTolerance);
		return true;
	}

	// Leaving: the client has stepped or jumped off the ship the server still has them on (the same timing difference).
	if (ServerShip && !ClientBasePart && ClientMode == MOVE_Falling && IsMovingOnGround())
	{
		bOutWithin = LocDiff.SizeSquared() <= FMath::Square(Settings->OffShipNetTolerance);
		return true;
	}

	if (PackNetworkMovementMode() != ClientMovementMode)
	{
		return false; // otherwise a different mode is always a correction
	}

	// Both on the same ship (walking, jumping or climbing; maybe on different parts of it as they step from one to the next):
	// slack all round.
	if (ServerShip && ClientShip == ServerShip)
	{
		bOutWithin = LocDiff.SizeSquared() <= FMath::Square(Settings->ShipDeckNetTolerance);
		return true;
	}

	// Just off a ship, falling, on neither side based on anything: slack until they land or reach the water.
	if (!ServerBase && IsFalling() && (!ClientBase || !ClientBase->GetMovementBaseObject()) && World
		&& World->GetTimeSeconds() - LastShipBaseTime <= Settings->OffShipNetGraceTime)
	{
		bOutWithin = LocDiff.SizeSquared() <= FMath::Square(Settings->OffShipNetTolerance);
		return true;
	}

	// Both swimming: some slack across the water (hulls push swimmers), more in height (the waves).
	if (IsOverboard())
	{
		bOutWithin = LocDiff.SizeSquared2D() <= FMath::Square(Settings->SwimNetTolerance)
			&& FMath::Abs(LocDiff.Z) <= Settings->SwimNetHeightTolerance;
		return true;
	}
	return false;
}

bool UTBCharacterMovementComponent::ServerExceedsAllowablePositionError(float ClientTimeStamp, float DeltaTime, const FVector& Accel,
	const FVector& ClientWorldLocation, const FVector& RelativeClientLocation, FMovementBaseInterfaceData* ClientMovementBaseInterfaceData,
	FName ClientBaseBoneName, uint8 ClientMovementMode)
{
	bool bWithin = false;
	if (UseNetSlack(ClientWorldLocation, ClientMovementBaseInterfaceData, ClientMovementMode, bWithin))
	{
		if (!bWithin)
		{
			bNetworkLargeClientCorrection |= FVector::DistSquared(UpdatedComponent->GetComponentLocation(), ClientWorldLocation)
				> FMath::Square(NetworkLargeClientCorrectionDistance);
		}
		return !bWithin;
	}
	return Super::ServerExceedsAllowablePositionError(ClientTimeStamp, DeltaTime, Accel, ClientWorldLocation, RelativeClientLocation,
		ClientMovementBaseInterfaceData, ClientBaseBoneName, ClientMovementMode);
}

bool UTBCharacterMovementComponent::ServerShouldUseAuthoritativePosition(float ClientTimeStamp, float DeltaTime, const FVector& Accel,
	const FVector& ClientWorldLocation, const FVector& RelativeClientLocation, FMovementBaseInterfaceData* ClientMovementBaseInterfaceData,
	FName ClientBaseBoneName, uint8 ClientMovementMode)
{
	// Within the slack: take the client's position, so the two stay together instead of drifting to the slack's edge.
	bool bWithin = false;
	if (UseNetSlack(ClientWorldLocation, ClientMovementBaseInterfaceData, ClientMovementMode, bWithin) && bWithin)
	{
		return true;
	}
	return Super::ServerShouldUseAuthoritativePosition(ClientTimeStamp, DeltaTime, Accel, ClientWorldLocation, RelativeClientLocation,
		ClientMovementBaseInterfaceData, ClientBaseBoneName, ClientMovementMode);
}

// ---- Saved moves ----

void FSavedMove_TB::Clear()
{
	Super::Clear();
	bSavedSprinting = false;
	SavedClimbAlpha = 0.f;
}

void FSavedMove_TB::SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData)
{
	Super::SetMoveFor(C, InDeltaTime, NewAccel, ClientData);
	if (const UTBCharacterMovementComponent* Move = C ? Cast<UTBCharacterMovementComponent>(C->GetCharacterMovement()) : nullptr)
	{
		bSavedSprinting = Move->IsSprinting();
		SavedClimbAlpha = Move->GetClimbAlpha();
	}
}

void FSavedMove_TB::PrepMoveFor(ACharacter* C)
{
	Super::PrepMoveFor(C);
	if (UTBCharacterMovementComponent* Move = C ? Cast<UTBCharacterMovementComponent>(C->GetCharacterMovement()) : nullptr)
	{
		Move->SetClimbAlpha(SavedClimbAlpha); // replaying after a correction: the climb resumes from where this move began
	}
}

bool FSavedMove_TB::CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const
{
	const FSavedMove_TB* Other = static_cast<const FSavedMove_TB*>(NewMove.Get());
	if (bSavedSprinting != Other->bSavedSprinting)
	{
		return false;
	}
	return Super::CanCombineWith(NewMove, InCharacter, MaxDelta);
}

uint8 FSavedMove_TB::GetCompressedFlags() const
{
	uint8 Flags = Super::GetCompressedFlags();
	if (bSavedSprinting)
	{
		Flags |= FLAG_Custom_0;
	}
	return Flags;
}

FSavedMovePtr FNetworkPredictionData_Client_TB::AllocateNewMove()
{
	return FSavedMovePtr(new FSavedMove_TB());
}
