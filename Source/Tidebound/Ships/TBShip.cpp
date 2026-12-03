#include "Ships/TBShip.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Ships/TBShipMovementComponent.h"
#include "Ships/TBSailComponent.h"
#include "Ships/TBRudderComponent.h"

ATBShip::ATBShip()
{
	PrimaryActorTick.bCanEverTick = false;

	HullMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HullMesh"));
	HullMesh->SetSimulatePhysics(false); // kinematic ships only - see CLAUDE.md
	HullMesh->SetCollisionProfileName(UCollisionProfile::Pawn_ProfileName);
	SetRootComponent(HullMesh);

	ShipMovement = CreateDefaultSubobject<UTBShipMovementComponent>(TEXT("ShipMovement"));
	ShipMovement->SetUpdatedComponent(HullMesh);

	Sails = CreateDefaultSubobject<UTBSailComponent>(TEXT("Sails"));
	Rudder = CreateDefaultSubobject<UTBRudderComponent>(TEXT("Rudder"));

	AutoPossessPlayer = EAutoReceiveInput::Disabled;
}
