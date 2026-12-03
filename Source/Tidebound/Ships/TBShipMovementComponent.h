#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PawnMovementComponent.h"
#include "TBShipMovementComponent.generated.h"

class UTBShipData;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTBShipCollisionSignature, const FHitResult&, Hit, float, ImpactSpeed);

/**
 * Kinematic ship movement. Never simulates physics: each tick it
 *   1. samples the water (flat water until T9),
 *   2. settles the hull (height / pitch / roll interpolate toward the water),
 *   3. applies drive (sail), leeway and yaw rate (rudder) supplied by other components,
 *   4. integrates and sweeps the hull to the new transform.
 *
 * Speeds are m/s, distances cm. Tuning comes from the owning ATBShip's UTBShipData.
 * Only the authority writes movement state.
 */
UCLASS(ClassGroup = (Tidebound), meta = (BlueprintSpawnableComponent))
class TIDEBOUND_API UTBShipMovementComponent : public UPawnMovementComponent
{
	GENERATED_BODY()

public:
	UTBShipMovementComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual float GetMaxSpeed() const override;

	// ---- Inputs from other ship components (set every tick by their owners) ----

	/** Forward drive force from the sails (UTBSailComponent, T5). */
	UFUNCTION(BlueprintCallable, Category = "Ship|Movement")
	void SetDriveForce(float NewDriveForce);

	/** Sideways push from the wind, m/s^2, + = starboard (UTBSailComponent, T5). */
	UFUNCTION(BlueprintCallable, Category = "Ship|Movement")
	void SetLeewayAccel(float NewLeewayAccel);

	/** Turn rate in deg/s, + = turn to starboard (UTBRudderComponent, T6). */
	UFUNCTION(BlueprintCallable, Category = "Ship|Movement")
	void SetYawRate(float NewYawRateDeg);

	/** Heel from turning (UTBRudderComponent), degrees, + = roll to starboard. Added on top of the wave roll. */
	UFUNCTION(BlueprintCallable, Category = "Ship|Movement")
	void SetHeelRoll(float NewHeelRollDeg);

	/** List from flooding (UTBHullComponent, T13), degrees, + = roll to starboard. Added on top of the wave roll. */
	UFUNCTION(BlueprintCallable, Category = "Ship|Movement")
	void SetListRoll(float NewListRollDeg);

	/** Current heel + list, degrees. */
	UFUNCTION(BlueprintPure, Category = "Ship|Movement")
	float GetExtraRoll() const { return HeelRollDeg + ListRollDeg; }

	// ---- State ----

	UFUNCTION(BlueprintPure, Category = "Ship|Movement")
	float GetForwardSpeed() const { return ForwardSpeed; }

	UFUNCTION(BlueprintPure, Category = "Ship|Movement")
	float GetSidewaysSpeed() const { return SidewaysSpeed; }

	/** Fired on a blocking hit while moving. ImpactSpeed (m/s) is the speed into the surface; used for ramming later. */
	UPROPERTY(BlueprintAssignable, Category = "Ship|Movement")
	FTBShipCollisionSignature OnShipCollision;

	// ---- Settings ----

	/** Ignore the Water plugin and treat the sea as a flat plane at FlatWaterZ. On until T9 adds wave sampling. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Water")
	bool bUseFlatWater = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Water", meta = (Units = "Centimeters"))
	float FlatWaterZ = 0.f;

	/** How far the hull is pushed back off a surface it hits. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Collision", meta = (ClampMin = "0", Units = "Centimeters"))
	float CollisionPushBack = 20.f;

	/** Fraction of the into-surface speed kept as a bounce (0 = dead stop against the surface). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Collision", meta = (ClampMin = "0", ClampMax = "1"))
	float CollisionRestitution = 0.1f;

	/** Test-only drive force added to the sail drive. Lets the ship move before the sails exist (T4); leave 0 in play. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship|Debug")
	float DebugDriveForce = 0.f;

	/** Test-only yaw rate in deg/s added to the rudder's. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship|Debug")
	float DebugYawRate = 0.f;

	/** Log speed and position once per second. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship|Debug")
	bool bLogMovement = false;

protected:
	virtual void BeginPlay() override;

private:
	const UTBShipData* GetShipData() const;
	bool HasMovementAuthority() const;

	/** Water surface height at a world XY. Flat water until T9. */
	float SampleWaterHeight(const FVector& WorldLocation) const;

	void HandleBlockingHit(const FHitResult& Hit, const FVector& Forward, const FVector& Right);

	float ForwardSpeed = 0.f;  // m/s
	float SidewaysSpeed = 0.f; // m/s, + = starboard

	float DriveForce = 0.f;
	float LeewayAccel = 0.f;
	float YawRateDeg = 0.f;
	float HeelRollDeg = 0.f;
	float ListRollDeg = 0.f;

	float CurrentPitch = 0.f;
	float CurrentWaveRoll = 0.f;

	float LogTimer = 0.f;
};
