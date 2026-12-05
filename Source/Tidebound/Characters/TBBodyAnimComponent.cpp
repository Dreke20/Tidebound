#include "Characters/TBBodyAnimComponent.h"
#include "Characters/TBCharacterMovementComponent.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/BlendSpace.h"
#include "Components/SkeletalMeshComponent.h"
#include "Characters/TBCharacter.h"

UTBBodyAnimComponent::UTBBodyAnimComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UTBBodyAnimComponent::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer || !GetBody())
	{
		SetComponentTickEnabled(false); // nobody draws it here
	}
}

USkeletalMeshComponent* UTBBodyAnimComponent::GetBody() const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
	return Mesh && Mesh->GetSkeletalMeshAsset() ? Mesh : nullptr;
}

void UTBBodyAnimComponent::Play(UAnimationAsset* Asset, bool bLooping)
{
	USkeletalMeshComponent* Mesh = GetBody();
	if (!Mesh || !Asset || Playing.Get() == Asset)
	{
		return;
	}
	Playing = Asset;
	Mesh->PlayAnimation(Asset, bLooping);
}

void UTBBodyAnimComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UCharacterMovementComponent* Move = Character ? Character->GetCharacterMovement() : nullptr;
	USkeletalMeshComponent* Mesh = GetBody();
	if (!Move || !Mesh)
	{
		return;
	}

	// Velocity is the character's own motion; a moving deck's carry is applied as base movement, not velocity.
	const FVector Velocity = Character->GetAttachParentActor() ? FVector::ZeroVector : Move->Velocity;
	const bool bInAir = Move->IsFalling();
	AirTime = bInAir ? AirTime + DeltaTime : 0.f;

	if (bInAir && (AirTime >= MinAirTime || Velocity.Z > JumpRiseSpeed))
	{
		if (Velocity.Z > 0.f && JumpAnim)
		{
			Play(JumpAnim, false);
		}
		else
		{
			Play(FallAnim, true);
		}
		return;
	}

	if (!Locomotion)
	{
		return;
	}
	Play(Locomotion, true);

	const UTBCharacterMovementComponent* TBMove = Cast<UTBCharacterMovementComponent>(Move);
	const bool bClimbing = TBMove && TBMove->IsInCustomMode(ETBCustomMove::Climb);
	const bool bSwimming = TBMove && TBMove->IsOverboard();

	FVector Flat = bClimbing ? FVector(Velocity.Size(), 0.f, 0.f) : FVector(Velocity.X, Velocity.Y, 0.f);
	float Speed = Flat.Size() * (bSwimming ? SwimSpeedScale : 1.f);
	float Direction = 0.f;
	if (Speed < IdleSpeed)
	{
		Speed = 0.f;
	}
	else if (!bClimbing)
	{
		const FVector Forward = Character->GetActorForwardVector();
		const FVector Right = Character->GetActorRightVector();
		Direction = FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(Flat, Right), FVector::DotProduct(Flat, Forward)));
	}
	if (UAnimSingleNodeInstance* Single = Mesh->GetSingleNodeInstance())
	{
		Single->SetBlendSpacePosition(FVector(Direction, Speed, 0.f));
	}
}
