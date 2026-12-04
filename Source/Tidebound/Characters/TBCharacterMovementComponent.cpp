#include "Characters/TBCharacterMovementComponent.h"
#include "Characters/TBCharacterData.h"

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
	return Super::GetMaxSpeed();
}
