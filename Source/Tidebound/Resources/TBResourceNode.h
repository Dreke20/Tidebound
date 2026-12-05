#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TBResourceNode.generated.h"

class UStaticMeshComponent;
class UTBResourceNodeComponent;

/**
 * A placed gather point (Phase 3 spec 4.2): a greybox mesh plus a UTBResourceNodeComponent. Kinds are Blueprint
 * children (BP_Node_Driftwood, BP_Node_Shellfish, BP_Node_FruitBush, BP_Node_Crate, BP_Node_WaterCask, BP_Node_Satchel) that set the
 * mesh, yield and charges. Placed nodes are attached to their island so they ride its drift and tremors.
 * Phase 4: nodes replicate (charges and yield are shared: a node one player empties is empty for everyone); a satchel
 * floating at sea rides the waves on every machine.
 */
UCLASS()
class TIDEBOUND_API ATBResourceNode : public AActor
{
	GENERATED_BODY()

public:
	ATBResourceNode();

	UTBResourceNodeComponent* GetNode() const { return Node; }

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Authority: ride the wave surface from now on (a satchel dropped at sea). */
	void StartFloating();

	/** Height of the actor origin above the wave surface while floating. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resource Node", meta = (Units = "Centimeters"))
	float FloatHeight = 5.f;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Resource Node")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Resource Node")
	TObjectPtr<UTBResourceNodeComponent> Node;

private:
	UFUNCTION()
	void OnRep_Floating();

	UPROPERTY(ReplicatedUsing = OnRep_Floating)
	bool bFloating = false;

	TWeakObjectPtr<class UWaterBodyComponent> FloatBody;
};
