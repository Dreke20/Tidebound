#include "Resources/TBResourceNode.h"
#include "Resources/TBResourceNodeComponent.h"
#include "Components/StaticMeshComponent.h"

ATBResourceNode::ATBResourceNode()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetMobility(EComponentMobility::Movable); // rides its island
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->CanCharacterStepUpOn = ECB_No;

	Node = CreateDefaultSubobject<UTBResourceNodeComponent>(TEXT("Node"));
	Node->SetupAttachment(Mesh);
	Node->SetRelativeLocation(FVector(0.f, 0.f, 30.f));
}
