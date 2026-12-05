#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TBRudderComponent.generated.h"

class UTBShipMovementComponent;

/**
 * Rudder: smooths the commanded rudder (-1 port .. +1 starboard) at RudderSpeed and turns it into
 *   YawRate = Rudder x MaxTurnRate x TurnBySpeed(ForwardSpeed / MaxSpeed)
 *   Heel    = -Rudder x HeelPerTurn x (ForwardSpeed / MaxSpeed)   (ship leans out of the turn)
 * Both are fed to UTBShipMovementComponent every tick.
 * Network: the commanded rudder and whether anyone is at the wheel are replicated; clients ease the rudder and work out
 * the heel themselves (for the hull pose and the HUD).
 */
UCLASS(ClassGroup = (Tidebound), meta = (BlueprintSpawnableComponent))
class TIDEBOUND_API UTBRudderComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTBRudderComponent();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Commanded rudder, -1 (hard to port) .. +1 (hard to starboard). Authority only. */
	UFUNCTION(BlueprintCallable, Category = "Ship|Rudder")
	void SetRudder(float NewRudder);

	/** Commanded rudder. */
	UFUNCTION(BlueprintPure, Category = "Ship|Rudder")
	float GetRudderInput() const { return TargetRudder; }

	/** Actual (smoothed) rudder angle, -1..1. */
	UFUNCTION(BlueprintPure, Category = "Ship|Rudder")
	float GetRudder() const { return Rudder; }

	UFUNCTION(BlueprintPure, Category = "Ship|Rudder")
	float GetYawRate() const { return YawRateDeg; }

	/** Heel from the turn, degrees, + = roll to starboard. */
	UFUNCTION(BlueprintPure, Category = "Ship|Rudder")
	float GetHeelRoll() const { return HeelDeg; }

	/** Test-only rudder added to the commanded rudder (before controls exist). Leave 0 in play. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship|Debug", meta = (ClampMin = "-1", ClampMax = "1"))
	float DebugRudderInput = 0.f;

protected:
	virtual void BeginPlay() override;

private:
	bool HasRudderAuthority() const;

	TWeakObjectPtr<UTBShipMovementComponent> Movement;

	UPROPERTY(Replicated)
	float TargetRudder = 0.f;

	/** Someone (a player or the AI) is at the wheel; unmanned, it swings back to centre at its own speed. */
	UPROPERTY(Replicated)
	bool bManned = false;

	float Rudder = 0.f;
	float YawRateDeg = 0.f;
	float HeelDeg = 0.f;
};
