#include "Resources/TBResourceNode.h"
#include "Resources/TBResourceNodeComponent.h"
#include "Components/StaticMeshComponent.h"
#include "World/TBWaterQuery.h"
#include "WaterBodyComponent.h"
#include "Net/UnrealNetwork.h"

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

	bReplicates = true;
	SetReplicatingMovement(false); // attached to its island, or floating on the same waves everywhere
}

void ATBResourceNode::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATBResourceNode, bFloating);
}

void ATBResourceNode::OnRep_Floating()
{
	if (bFloating)
	{
		StartFloating();
	}
}

void ATBResourceNode::StartFloating()
{
	bFloating = true;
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
