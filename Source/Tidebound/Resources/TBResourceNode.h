#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TBResourceNode.generated.h"

class UStaticMeshComponent;
class UTBResourceNodeComponent;

/**
 * A placed gather point (Phase 3 spec 4.2): a greybox mesh plus a UTBResourceNodeComponent. Kinds are Blueprint
 * children (BP_Node_Driftwood, BP_Node_Shellfish, BP_Node_FruitBush, BP_Node_Crate, BP_Node_WaterCask) that set the
 * mesh, yield and charges. Placed nodes are attached to their island so they ride its drift and tremors.
 */
UCLASS()
class TIDEBOUND_API ATBResourceNode : public AActor
{
	GENERATED_BODY()

public:
	ATBResourceNode();

	UTBResourceNodeComponent* GetNode() const { return Node; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Resource Node")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Resource Node")
	TObjectPtr<UTBResourceNodeComponent> Node;
};
