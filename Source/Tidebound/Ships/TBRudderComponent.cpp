#include "Ships/TBRudderComponent.h"
#include "Ships/TBShip.h"
#include "Ships/TBShipData.h"
#include "Ships/TBShipMovementComponent.h"
#include "Net/UnrealNetwork.h"

UTBRudderComponent::UTBRudderComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	SetIsReplicatedByDefault(true);
}

void UTBRudderComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UTBRudderComponent, TargetRudder);
	DOREPLIFETIME(UTBRudderComponent, bManned);
}

void UTBRudderComponent::BeginPlay()
{
	Super::BeginPlay();

	if (const ATBShip* Ship = Cast<ATBShip>(GetOwner()))
	{
		Movement = Ship->GetShipMovement();
	}
	if (Movement.IsValid())
	{
		Movement->AddTickPrerequisiteComponent(this); // rudder before movement integrates
	}
}

bool UTBRudderComponent::HasRudderAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

void UTBRudderComponent::SetRudder(float NewRudder)
{
	if (HasRudderAuthority())
	{
		TargetRudder = FMath::Clamp(NewRudder, -1.f, 1.f);
	}
}

void UTBRudderComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const ATBShip* Ship = Cast<ATBShip>(GetOwner());
	const UTBShipData* Data = Ship ? Ship->GetShipData() : nullptr;
	if (!Data || !Movement.IsValid())
	{
		return;
	}

	// Nobody at the helm (spec 5): the wheel swings back to centre. DebugRudderInput still applies (test aid).
	// Clients ease the replicated command the same way; only the server feeds the movement (its setters check).
	if (HasRudderAuthority())
	{
		bManned = Ship->GetController() != nullptr;
		if (!bManned)
		{
			TargetRudder = 0.f;
		}
	}
	const bool bUnmanned = !bManned;
	const float Commanded = FMath::Clamp(TargetRudder + DebugRudderInput, -1.f, 1.f);
	Rudder = FMath::FInterpConstantTo(Rudder, Commanded, DeltaTime, bUnmanned ? Data->UnmannedRudderReturnSpeed : Data->RudderSpeed);

	const float SpeedFraction = Data->MaxSpeed > 0.f ? FMath::Clamp(Movement->GetForwardSpeed() / Data->MaxSpeed, 0.f, 1.f) : 0.f;

	YawRateDeg = Rudder * Data->MaxTurnRate * Data->GetTurnBySpeed(SpeedFraction);
	HeelDeg = -Rudder * Data->HeelPerTurn * SpeedFraction;

	Movement->SetYawRate(YawRateDeg);
	Movement->SetHeelRoll(HeelDeg);
}
