#include "Resources/TBResourceNode.h"
#include "Resources/TBResourceNodeComponent.h"
#include "Components/StaticMeshComponent.h"
#include "World/TBWaterQuery.h"
#include "WaterBodyComponent.h"

ATBResourceNode::ATBResourceNode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // only while floating

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetMobility(EComponentMobility::Movable); // rides its island
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->CanCharacterStepUpOn = ECB_No;

	Node = CreateDefaultSubobject<UTBResourceNodeComponent>(TEXT("Node"));
	Node->SetupAttachment(Mesh);
	Node->SetRelativeLocation(FVector(0.f, 0.f, 30.f));
}

void ATBResourceNode::StartFloating()
{
	FloatBody = TBWater::FindOceanBody(GetWorld());
	SetActorTickEnabled(FloatBody.IsValid());
}

void ATBResourceNode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UWaterBodyComponent* Body = FloatBody.Get();
	if (!Body)
	{
		SetActorTickEnabled(false);
		return;
	}
	FVector Location = GetActorLocation();
	Location.Z = TBWater::SampleHeight(Body, Location, /*bSimpleWaves*/ false, Location.Z) + FloatHeight;
	SetActorLocation(Location);
}
