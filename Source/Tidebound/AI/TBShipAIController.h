#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Controller.h"
#include "TBShipAIController.generated.h"

class ATBShip;
class UTBHullComponent;

/**
 * Phase 1 target-ship brain (spec 5.3). Drives the ship only through its commands (SetSailLevel, SetRudder, FireSide),
 * exactly like the player controller.
 * - Circles CircleCenter at CircleRadius, turning to starboard, at SailLevel (half sail).
 * - With bFireBack, fires the broadside that bears on the nearest player ship within FireRange and FireArcDeg of the
 *   beam, at the elevation that lands a shot at their range (plus AimErrorDeg of noise), corrected for the hull's
 *   current roll. Elevation is clamped to the ship data's range, so a hard roll away from the player can still miss.
 * The circle centre is taken from where the ship is first possessed, CircleRadius to its starboard.
 */
UCLASS(Blueprintable) // AController is NotBlueprintable; BP children hold per-ship AI settings (BP_TargetShipAI)
class TIDEBOUND_API ATBShipAIController : public AController
{
	GENERATED_BODY()

public:
	ATBShipAIController();

	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship AI|Circle", meta = (ClampMin = "1000", Units = "Centimeters"))
	float CircleRadius = 15000.f;

	/** Sail step used while circling (0, 0.5, 1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship AI|Circle", meta = (ClampMin = "0", ClampMax = "1"))
	float SailLevel = 0.5f;

	/** Heading correction per unit of radial error (error / radius); larger pulls back onto the circle harder. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship AI|Circle", meta = (ClampMin = "0", Units = "Degrees"))
	float RadialCorrectionDeg = 90.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship AI|Circle", meta = (ClampMin = "0", ClampMax = "89", Units = "Degrees"))
	float MaxCorrectionDeg = 60.f;

	/** Heading error that gives full rudder. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship AI|Circle", meta = (ClampMin = "1", Units = "Degrees"))
	float FullRudderErrorDeg = 30.f;

	/**
	 * Lie at anchor instead of circling (Phase 3, the Free Captains sloop): lets go the anchor on the first tick (it
	 * must be placed over an island's shelf), keeps sails furled and the wheel centred, and swings to the current.
	 * Its broadsides bear only as it swings. Fire back still works.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship AI")
	bool bHoldAtAnchor = false;

	/** Fire at the nearest player ship (one a player steers or stands on) when it is in a broadside's arc and range. Not at swimmers, people ashore, or its own deck. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship AI|Fire Back")
	bool bFireBack = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship AI|Fire Back", meta = (ClampMin = "0", Units = "Centimeters", EditCondition = "bFireBack"))
	float FireRange = 30000.f;

	/** How far either side of the beam the player may be and still be shot at. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship AI|Fire Back", meta = (ClampMin = "0", ClampMax = "90", Units = "Degrees", EditCondition = "bFireBack"))
	float FireArcDeg = 25.f;

	/** Random elevation error per volley so the AI doesn't hit every time. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship AI|Fire Back", meta = (ClampMin = "0", Units = "Degrees", EditCondition = "bFireBack"))
	float AimErrorDeg = 1.5f;

	/** Seconds between fire decisions (reaction time). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship AI|Fire Back", meta = (ClampMin = "0.1", Units = "Seconds", EditCondition = "bFireBack"))
	float FireCheckInterval = 0.5f;

	/** Struck (spec 7.1): grappled, so sails furled and rudder centred until the ship respawns. */
	UFUNCTION(BlueprintPure, Category = "Ship AI")
	bool IsStruck() const { return bStruck; }

protected:
	virtual void OnPossess(APawn* InPawn) override;

private:
	ATBShip* GetShip() const;
	void Strike(ATBShip& Ship);

	UFUNCTION()
	void HandleHullRespawned(UTBHullComponent* Hull);

	bool bStruck = false;
	bool bTriedAnchor = false;
	void Steer(ATBShip& Ship);
	void HoldAtAnchor(ATBShip& Ship);
	void TryFireBack(ATBShip& Ship);

	FVector CircleCenter = FVector::ZeroVector;
	bool bHasCenter = false;
	float FireCheckTimer = 0.f;
};
