#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "TBShip.generated.h"

class UStaticMeshComponent;
class USpringArmComponent;
class UCameraComponent;
class UTBShipData;
class UTBShipMovementComponent;
class UTBSailComponent;
class UTBRudderComponent;
class UTBShipEffectsComponent;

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

	virtual void Tick(float DeltaSeconds) override;
	virtual void PossessedBy(AController* NewController) override;

	/** Orbit the chase camera around the ship (mouse / right stick). X = yaw, Y = pitch. */
	UFUNCTION(BlueprintCallable, Category = "Ship|Camera")
	void AddLookInput(FVector2D LookDelta);

	/** Camera yaw relative to the bow, degrees (-180..180). 0 = looking forward from behind. */
	UFUNCTION(BlueprintPure, Category = "Ship|Camera")
	float GetLookYawOffset() const { return LookYawOffset; }

	UStaticMeshComponent* GetHullMesh() const { return HullMesh; }
	const UTBShipData* GetShipData() const { return ShipData; }
	UTBShipMovementComponent* GetShipMovement() const { return ShipMovement; }
	UTBSailComponent* GetSails() const { return Sails; }
	UTBRudderComponent* GetRudder() const { return Rudder; }
	UTBShipEffectsComponent* GetEffects() const { return Effects; }

protected:
	/** Per-class tuning. Set in each Blueprint child (BP_Ship_Sloop -> DA_Ship_Sloop). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UTBShipData> ShipData;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UStaticMeshComponent> HullMesh;

	/** Chase camera arm. Uses absolute rotation so the ship's roll never reaches the camera. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship|Camera")
	TObjectPtr<USpringArmComponent> CameraArm;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship|Camera")
	TObjectPtr<UCameraComponent> ChaseCamera;

	// ---- Chase camera tuning ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Camera", meta = (ClampMin = "0", Units = "Centimeters"))
	float ChaseArmLength = 1800.f;

	/** Extra arm length at top speed, as a fraction (0.2 = +20%). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Camera", meta = (ClampMin = "0"))
	float ArmLengthBoostAtTopSpeed = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Camera", meta = (ClampMin = "5", ClampMax = "170", Units = "Degrees"))
	float BaseFOV = 90.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Camera", meta = (ClampMin = "0", Units = "Degrees"))
	float FOVBoostAtTopSpeed = 5.f;

	/** How fast arm length and FOV follow speed changes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Camera", meta = (ClampMin = "0"))
	float SpeedEffectInterpSpeed = 1.5f;

	/** Share of the ship's pitch the camera follows (roll is never followed: steady horizon). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Camera", meta = (ClampMin = "0", ClampMax = "1"))
	float CameraPitchFollow = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Camera", meta = (Units = "Degrees"))
	float DefaultLookPitch = -12.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Camera", meta = (Units = "Degrees"))
	float MinLookPitch = -60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Camera", meta = (Units = "Degrees"))
	float MaxLookPitch = 10.f;

	/** Degrees of camera rotation per unit of look input. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Camera", meta = (ClampMin = "0"))
	float LookSensitivity = 1.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UTBShipMovementComponent> ShipMovement;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UTBSailComponent> Sails;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UTBRudderComponent> Rudder;

	/** Cosmetic wake, spray, sail shape and sounds (T10). Assets set in the ship Blueprint. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UTBShipEffectsComponent> Effects;

private:
	void UpdateChaseCamera(float DeltaSeconds);

	float LookYawOffset = 0.f;
	float LookPitch = 0.f;
};
