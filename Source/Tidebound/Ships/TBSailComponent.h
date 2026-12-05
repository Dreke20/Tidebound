#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TBSailComponent.generated.h"

class ATBWindManager;
class UTBShipMovementComponent;

/**
 * Sails: holds the sail level (0 / 0.5 / 1), eases toward it over SailChangeTime, reads the wind
 * and feeds drive force and leeway into UTBShipMovementComponent every tick.
 *   WindAngle  = angle between the bow and where the wind comes FROM (0 = in irons, 180 = running)
 *   DriveForce = SailLevel x SailArea x WindStrength x Efficiency(WindAngle)
 * Network: the commanded level is replicated; clients ease toward it and work out the wind values themselves (the wind
 * matches on every machine), for the sail shape and the HUD. Only the server feeds the movement.
 */
UCLASS(ClassGroup = (Tidebound), meta = (BlueprintSpawnableComponent))
class TIDEBOUND_API UTBSailComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTBSailComponent();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// ---- Commands (authority only) ----

	/** Target sail level, snapped to the nearest of 0, 0.5, 1. */
	UFUNCTION(BlueprintCallable, Category = "Ship|Sails")
	void SetSailLevel(float NewLevel);

	/** Step the sail level up (+1) or down (-1) by half. */
	UFUNCTION(BlueprintCallable, Category = "Ship|Sails")
	void StepSail(int32 Dir);

	// ---- State ----

	/** Commanded level: 0, 0.5 or 1. */
	UFUNCTION(BlueprintPure, Category = "Ship|Sails")
	float GetTargetSailLevel() const { return TargetSailLevel; }

	/** Actual level, easing toward the target. */
	UFUNCTION(BlueprintPure, Category = "Ship|Sails")
	float GetSailLevel() const { return SailLevel; }

	/** Degrees between the bow and the direction the wind comes from (0..180). */
	UFUNCTION(BlueprintPure, Category = "Ship|Sails")
	float GetWindAngle() const { return WindAngleDeg; }

	/** Sail efficiency 0..1 at the current wind angle. */
	UFUNCTION(BlueprintPure, Category = "Ship|Sails")
	float GetEfficiency() const { return Efficiency; }

	UFUNCTION(BlueprintPure, Category = "Ship|Sails")
	float GetWindStrength() const { return WindStrength; }

	/** True when the wind is on the starboard side (starboard tack). */
	UFUNCTION(BlueprintPure, Category = "Ship|Sails")
	bool IsWindFromStarboard() const { return bWindFromStarboard; }

	UFUNCTION(BlueprintPure, Category = "Ship|Sails")
	float GetDriveForce() const { return DriveForce; }

	// ---- Tuning ----

	/** Sideways acceleration (m/s^2) at full sail, full wind and the wind abeam. The keel removes most of it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Sails", meta = (ClampMin = "0"))
	float LeewayAccel = 1.2f;

	/** Sail level at spawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Sails", meta = (ClampMin = "0", ClampMax = "1"))
	float InitialSailLevel = 0.f;

protected:
	virtual void BeginPlay() override;

private:
	bool HasSailAuthority() const;

	TWeakObjectPtr<ATBWindManager> WindManager;
	TWeakObjectPtr<UTBShipMovementComponent> Movement;

	UPROPERTY(Replicated)
	float TargetSailLevel = 0.f;

	float SailLevel = 0.f;
	float WindAngleDeg = 0.f;
	float Efficiency = 0.f;
	float WindStrength = 0.f;
	float DriveForce = 0.f;
	bool bWindFromStarboard = false;
	bool bWarnedNoWind = false;
};
