#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "TBShip.generated.h"

class UStaticMeshComponent;
class UTBShipData;
class UTBShipMovementComponent;
class UTBSailComponent;
class UTBRudderComponent;

/**
 * Root actor of a ship. Owns the hull mesh (root) and, from later tasks, all ship components.
 * Per-class variants are Blueprint children: BP_Ship_Sloop, BP_Ship_Target.
 * Ships move kinematically (UTBShipMovementComponent, T4) - the hull never simulates physics.
 */
UCLASS()
class TIDEBOUND_API ATBShip : public APawn
{
	GENERATED_BODY()

public:
	ATBShip();

	UStaticMeshComponent* GetHullMesh() const { return HullMesh; }
	const UTBShipData* GetShipData() const { return ShipData; }
	UTBShipMovementComponent* GetShipMovement() const { return ShipMovement; }
	UTBSailComponent* GetSails() const { return Sails; }
	UTBRudderComponent* GetRudder() const { return Rudder; }

protected:
	/** Per-class tuning. Set in each Blueprint child (BP_Ship_Sloop -> DA_Ship_Sloop). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UTBShipData> ShipData;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UStaticMeshComponent> HullMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UTBShipMovementComponent> ShipMovement;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UTBSailComponent> Sails;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UTBRudderComponent> Rudder;
};
