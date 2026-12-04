#include "Characters/TBCharacter.h"
#include "Characters/TBCharacterData.h"
#include "Characters/TBCharacterMovementComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Tidebound.h"

ATBCharacter::ATBCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UTBCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;

	// Face where the player looks (first person); the camera pitches, the body only yaws.
	bUseControllerRotationYaw = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	GetCapsuleComponent()->InitCapsuleSize(35.f, 90.f);

	CameraArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
	CameraArm->SetupAttachment(GetCapsuleComponent());
	CameraArm->SetRelativeLocation(FVector(0.f, 0.f, 64.f)); // eye height; replaced from data at BeginPlay
	CameraArm->TargetArmLength = 0.f;
	CameraArm->bUsePawnControlRotation = true;
	CameraArm->bDoCollisionTest = true;
	CameraArm->bEnableCameraLag = false; // lag reads as the deck sliding under you

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraArm, USpringArmComponent::SocketName);
	Camera->bUsePawnControlRotation = false;

	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(GetCapsuleComponent());
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BodyMesh->SetCastShadow(true);

	HeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadMesh"));
	HeadMesh->SetupAttachment(GetCapsuleComponent());
	HeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

UTBCharacterMovementComponent* ATBCharacter::GetTBMovement() const
{
	return Cast<UTBCharacterMovementComponent>(GetCharacterMovement());
}

void ATBCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (!CharacterData)
	{
		UE_LOG(LogTidebound, Warning, TEXT("%s: no UTBCharacterData set (use BP_TBCharacter); using class defaults."), *GetName());
		CharacterData = NewObject<UTBCharacterData>(this);
	}
	if (UTBCharacterMovementComponent* Move = GetTBMovement())
	{
		Move->ApplyCharacterData(CharacterData);
	}
	CameraArm->SetRelativeLocation(FVector(0.f, 0.f, CharacterData->EyeHeight));
	CameraArm->SocketOffset = FVector::ZeroVector;
	Camera->SetFieldOfView(CharacterData->FieldOfView);

	bThirdPerson = CharacterData->bStartInThirdPerson;
	ViewAlpha = bThirdPerson ? 1.f : 0.f;
	bBodyHidden = false;
	UpdateCamera(0.f);
}

void ATBCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateCamera(DeltaSeconds);
}

void ATBCharacter::MoveInput(FVector2D Input)
{
	if (!Controller || Input.IsNearlyZero())
	{
		return;
	}
	const FRotator YawOnly(0.f, Controller->GetControlRotation().Yaw, 0.f);
	AddMovementInput(YawOnly.RotateVector(FVector::ForwardVector), Input.Y);
	AddMovementInput(YawOnly.RotateVector(FVector::RightVector), Input.X);
}

void ATBCharacter::LookInput(FVector2D Input)
{
	const float Sensitivity = CharacterData ? CharacterData->LookSensitivity : 1.f;
	AddControllerYawInput(Input.X * Sensitivity);
	AddControllerPitchInput(-Input.Y * Sensitivity);
}

void ATBCharacter::SetSprinting(bool bNewSprinting)
{
	if (UTBCharacterMovementComponent* Move = GetTBMovement())
	{
		Move->SetSprinting(bNewSprinting);
	}
}

void ATBCharacter::ToggleView()
{
	bThirdPerson = !bThirdPerson;
}

void ATBCharacter::UpdateCamera(float DeltaSeconds)
{
	if (!CharacterData)
	{
		return;
	}
	const float Step = DeltaSeconds / FMath::Max(0.01f, CharacterData->ViewBlendTime);
	ViewAlpha = FMath::Clamp(ViewAlpha + (bThirdPerson ? Step : -Step), 0.f, 1.f);
	const float Blend = FMath::InterpEaseInOut(0.f, 1.f, ViewAlpha, 2.f);

	CameraArm->TargetArmLength = CharacterData->ThirdPersonArmLength * Blend;
	CameraArm->SocketOffset = CharacterData->ThirdPersonSocketOffset * Blend;

	const bool bHide = CameraArm->TargetArmLength < CharacterData->HideBodyArmLength;
	if (bHide != bBodyHidden)
	{
		bBodyHidden = bHide;
		BodyMesh->SetOwnerNoSee(bHide);
		HeadMesh->SetOwnerNoSee(bHide);
	}
}
