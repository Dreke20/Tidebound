#include "Ships/TBShip.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"

ATBShip::ATBShip()
{
	PrimaryActorTick.bCanEverTick = false;

	HullMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HullMesh"));
	HullMesh->SetSimulatePhysics(false); // kinematic ships only - see CLAUDE.md
	HullMesh->SetCollisionProfileName(UCollisionProfile::Pawn_ProfileName);
	SetRootComponent(HullMesh);

	AutoPossessPlayer = EAutoReceiveInput::Disabled;
}
