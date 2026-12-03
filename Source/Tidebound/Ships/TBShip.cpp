#include "Ships/TBShip.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Ships/TBShipMovementComponent.h"
#include "Ships/TBSailComponent.h"
#include "Ships/TBRudderComponent.h"
#include "Ships/TBShipEffectsComponent.h"
#include "Ships/TBShipData.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/SpringArmComponent.h"

ATBShip::ATBShip()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics; // camera after the ship has moved

	HullMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HullMesh"));
	HullMesh->SetSimulatePhysics(false); // kinematic ships only - see CLAUDE.md
	HullMesh->SetCollisionProfileName(UCollisionProfile::Pawn_ProfileName);
	SetRootComponent(HullMesh);

	ShipMovement = CreateDefaultSubobject<UTBShipMovementComponent>(TEXT("ShipMovement"));
	ShipMovement->SetUpdatedComponent(HullMesh);

	Sails = CreateDefaultSubobject<UTBSailComponent>(TEXT("Sails"));
	Rudder = CreateDefaultSubobject<UTBRudderComponent>(TEXT("Rudder"));
	Effects = CreateDefaultSubobject<UTBShipEffectsComponent>(TEXT("Effects"));

	CameraArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
	CameraArm->SetupAttachment(HullMesh);
	CameraArm->SetUsingAbsoluteRotation(true); // steady horizon: rotation is set in UpdateChaseCamera
	CameraArm->TargetArmLength = ChaseArmLength;
	CameraArm->TargetOffset = FVector(0.f, 0.f, 350.f); // aim at the rig, not the waterline
	CameraArm->bUsePawnControlRotation = false;
	CameraArm->bInheritPitch = false;
	CameraArm->bInheritYaw = false;
	CameraArm->bInheritRoll = false;
	CameraArm->bEnableCameraLag = true;
	CameraArm->CameraLagSpeed = 4.f;
	CameraArm->bDoCollisionTest = true;

	ChaseCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ChaseCamera"));
	ChaseCamera->SetupAttachment(CameraArm, USpringArmComponent::SocketName);
	ChaseCamera->bUsePawnControlRotation = false;
	ChaseCamera->SetFieldOfView(BaseFOV);

	LookPitch = DefaultLookPitch;

	AutoPossessPlayer = EAutoReceiveInput::Disabled;
}

void ATBShip::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	LookYawOffset = 0.f;
	LookPitch = DefaultLookPitch;
}

void ATBShip::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateChaseCamera(DeltaSeconds);
}

void ATBShip::AddLookInput(FVector2D LookDelta)
{
	LookYawOffset = FRotator::NormalizeAxis(LookYawOffset + LookDelta.X * LookSensitivity);
	LookPitch = FMath::Clamp(LookPitch + LookDelta.Y * LookSensitivity, MinLookPitch, MaxLookPitch);
}

void ATBShip::UpdateChaseCamera(float DeltaSeconds)
{
	if (!CameraArm || !ChaseCamera)
	{
		return;
	}

	const FRotator ShipRot = GetActorRotation();

	// Steady horizon: no roll, only a share of the ship's pitch.
	const FRotator ArmRot(LookPitch + ShipRot.Pitch * CameraPitchFollow, ShipRot.Yaw + LookYawOffset, 0.f);
	CameraArm->SetWorldRotation(ArmRot);

	float SpeedFraction = 0.f;
	if (ShipMovement && ShipData && ShipData->MaxSpeed > 0.f)
	{
		SpeedFraction = FMath::Clamp(ShipMovement->GetForwardSpeed() / ShipData->MaxSpeed, 0.f, 1.f);
	}

	const float TargetArm = ChaseArmLength * (1.f + ArmLengthBoostAtTopSpeed * SpeedFraction);
	const float TargetFOV = BaseFOV + FOVBoostAtTopSpeed * SpeedFraction;
	CameraArm->TargetArmLength = FMath::FInterpTo(CameraArm->TargetArmLength, TargetArm, DeltaSeconds, SpeedEffectInterpSpeed);
	ChaseCamera->SetFieldOfView(FMath::FInterpTo(ChaseCamera->FieldOfView, TargetFOV, DeltaSeconds, SpeedEffectInterpSpeed));

	// Keep the controller's view rotation in step with the camera (used by aiming later).
	if (AController* C = GetController())
	{
		C->SetControlRotation(ArmRot);
	}
}
