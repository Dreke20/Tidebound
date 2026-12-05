#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PawnMovementComponent.h"
#include "TBShipMovementComponent.generated.h"

class UTBShipData;
class UWaterBodyComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTBShipCollisionSignature, const FHitResult&, Hit, float, ImpactSpeed);

/**
 * A ship's movement as the server last saw it (Phase 4 spec 3), sent to clients about ShipNetSendRate times a second.
 * Clients place the hull on the sea themselves (the waves match on every machine), so only where it is on the sea,
 * how fast it goes and how it is weighed down are sent.
 */
USTRUCT()
struct FTBShipNetState
{
	GENERATED_BODY()

	/** Server (synced) time this state was taken, seconds. */
	UPROPERTY()
	double Time = 0.0;

	/** Hull position, cm (clients use X and Y; they float the hull on their own waves). */
	UPROPERTY()
	FVector_NetQuantize Location = FVector::ZeroVector;

	UPROPERTY()
	float Yaw = 0.f;

	/** m/s, as UTBShipMovementComponent::GetForwardSpeed / GetSidewaysSpeed (the HUD, effects). */
	UPROPERTY()
	float ForwardSpeed = 0.f;

	UPROPERTY()
	float SidewaysSpeed = 0.f;

	/** How far below its floating height the hull sits: flooding plus sinking, cm. */
	UPROPERTY()
	float Lowered = 0.f;

	/** List from flooding (smoothed) and the sinking pose, degrees. */
	UPROPERTY()
	float ListRoll = 0.f;

	UPROPERTY()
	float SinkPitch = 0.f;

	UPROPERTY()
	float SinkRoll = 0.f;

	/** Soft grounding 0..1, as 0..255. */
	UPROPERTY()
	uint8 Grounding = 0;

	/** Bumped on every server teleport (respawn, refloat, an island step carrying it): clients snap instead of gliding. */
	UPROPERTY()
	uint8 TeleportCount = 0;

	UPROPERTY()
	bool bControlEnabled = true;
};

/**
 * Kinematic ship movement. Never simulates physics: each tick it
 *   1. samples the water surface at UTBShipData::SamplePoints (Water plugin waves, or a flat plane),
 *   2. settles the hull (height / pitch / roll interpolate toward the water),
 *   3. applies drive (sail), leeway and yaw rate (rudder) supplied by other components,
 *   4. integrates and sweeps the hull to the new transform.
 *
 * Speeds are m/s, distances cm. Tuning comes from the owning ATBShip's UTBShipData.
 * Only the authority writes movement state.
 *
 * Network (Phase 4 spec 3): the server integrates as above and writes NetState each tick (sent at ShipNetSendRate).
 * Clients never integrate or sweep: they show the hull ShipNetInterpDelay behind the newest state, interpolating its
 * position and heading, and work out its height, pitch and roll from their own wave sampling (same waves, synced clock).
 */
UCLASS(ClassGroup = (Tidebound), meta = (BlueprintSpawnableComponent))
class TIDEBOUND_API UTBShipMovementComponent : public UPawnMovementComponent
{
	GENERATED_BODY()

public:
	UTBShipMovementComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual float GetMaxSpeed() const override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server: the hull was moved by a jump (respawn, refloat, an island step), so clients snap to it instead of gliding. */
	void NotifyTeleported();

	/** Client: states held for smoothing (tb.ShowNet). */
	int32 GetNetBufferNum() const { return NetBuffer.Num(); }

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

	/** Flooding (UTBHullComponent): ship sits ExtraDraftCm lower and its drive and top speed scale by SpeedMultiplier. */
	UFUNCTION(BlueprintCallable, Category = "Ship|Movement")
	void SetFloodEffects(float ExtraDraftCm, float SpeedMultiplier);

	/** Sinking (UTBHullComponent): extra pitch / roll (degrees) and depth below the floating height (cm). */
	UFUNCTION(BlueprintCallable, Category = "Ship|Movement")
	void SetSinkPose(float PitchDeg, float RollDeg, float DepthCm);

	/** False while sinking: sail drive, leeway and rudder are ignored and the ship coasts to a stop. */
	UFUNCTION(BlueprintCallable, Category = "Ship|Movement")
	void SetControlEnabled(bool bEnabled);

	UFUNCTION(BlueprintPure, Category = "Ship|Movement")
	bool IsControlEnabled() const { return bControlEnabled; }

	/** Current sink depth below the floating height, cm. */
	UFUNCTION(BlueprintPure, Category = "Ship|Movement")
	float GetSinkDepth() const { return SinkDepth; }

	/** Zero speeds and settle the hull instantly (respawn). */
	UFUNCTION(BlueprintCallable, Category = "Ship|Movement")
	void ResetMotion();

	/** Share (0..1) of the soft-grounding drag acting now: 0 = clear water under the keel, 1 = on the bottom. */
	UFUNCTION(BlueprintPure, Category = "Ship|Movement")
	float GetGrounding() const { return Grounding; }

	/**
	 * Debug fallback (tb.Refloat): move the ship to the nearest spot within RefloatMaxDistance with RefloatClearance of
	 * water under the keel and nothing in the way, keeping its heading, and stop it. False if none was found.
	 */
	UFUNCTION(BlueprintCallable, Category = "Ship|Movement")
	bool Refloat();

	/** Current heel + list, degrees. */
	UFUNCTION(BlueprintPure, Category = "Ship|Movement")
	float GetExtraRoll() const { return HeelRollDeg + CurrentListRoll; }

	// ---- State ----

	UFUNCTION(BlueprintPure, Category = "Ship|Movement")
	float GetForwardSpeed() const { return ForwardSpeed; }

	UFUNCTION(BlueprintPure, Category = "Ship|Movement")
	float GetSidewaysSpeed() const { return SidewaysSpeed; }

	/** Mean sea height under the sample points, as sampled this tick (cm). */
	UFUNCTION(BlueprintPure, Category = "Ship|Movement")
	float GetMeanWaveHeight() const { return LastMeanWaveHeight; }

	/** Fired on a blocking hit while moving. ImpactSpeed (m/s) is the speed into the surface; used for ramming later. */
	UPROPERTY(BlueprintAssignable, Category = "Ship|Movement")
	FTBShipCollisionSignature OnShipCollision;

	// ---- Settings ----

	/** Ignore the Water plugin and treat the sea as a flat plane at FlatWaterZ (testing). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Water")
	bool bUseFlatWater = false;

	/** Sea level used with bUseFlatWater, and as the fallback when no water body is found. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Water", meta = (Units = "Centimeters"))
	float FlatWaterZ = 0.f;

	/** Use the Water plugin's cheaper "simple waves" evaluation (fewer wave components). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Water")
	bool bUseSimpleWaves = false;

	/** How far the hull is pushed back off a surface it hits. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Collision", meta = (ClampMin = "0", Units = "Centimeters"))
	float CollisionPushBack = 20.f;

	/** Fraction of the into-surface speed kept as a bounce (0 = dead stop against the surface). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Collision", meta = (ClampMin = "0", ClampMax = "1"))
	float CollisionRestitution = 0.1f;

	/** Slower contacts (a ship resting against a shore, pressed by the current) are not collisions: no push-back, log or OnShipCollision. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Collision", meta = (ClampMin = "0", Units = "MetersPerSecond"))
	float MinImpactSpeed = 0.2f;

	/** A frame's move may lift the hull at most this far above both its start height and its float height (no climbing a shelf). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Collision", meta = (ClampMin = "0", Units = "Centimeters"))
	float GroundedLiftTolerance = 5.f;

	/** An anchored ship further than its rode from the anchor (the island stepped, or it was moved) is pulled back at this many m/s per m too far. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Anchor", meta = (ClampMin = "0"))
	float RodePullBackRate = 0.5f;

	/** Cap on that pull-back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Anchor", meta = (ClampMin = "0", Units = "MetersPerSecond"))
	float RodeMaxPullBack = 2.f;

	/** Swing toward bow-to-current at this many deg/s per degree off (capped by AnchorSwingSpeed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Anchor", meta = (ClampMin = "0"))
	float AnchorSwingGain = 0.3f;

	/** Below this current an anchored ship doesn't swing (no clear up-current direction). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Anchor", meta = (ClampMin = "0", Units = "MetersPerSecond"))
	float AnchorSwingMinCurrent = 0.02f;

	/** Seconds between looks for the level's current manager while none is found. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Current", meta = (ClampMin = "0.1", Units = "Seconds"))
	float CurrentSearchInterval = 5.f;

	/** tb.Refloat searches this far from the ship for open water. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Grounding", meta = (ClampMin = "0", Units = "Centimeters"))
	float RefloatMaxDistance = 8000.f;

	/** tb.Refloat: ring spacing of the search. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Grounding", meta = (ClampMin = "50", Units = "Centimeters"))
	float RefloatStep = 500.f;

	/** tb.Refloat: water wanted under the keel, on top of KeelDepth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Grounding", meta = (ClampMin = "0", Units = "Centimeters"))
	float RefloatClearance = 200.f;

	/** Sea current added to the ship's motion this tick (current x CurrentScale), m/s. */
	UFUNCTION(BlueprintPure, Category = "Ship|Movement")
	FVector GetCurrentDrift() const { return CurrentDrift; }

	/** Test-only drive force added to the sail drive. Lets the ship move before the sails exist (T4); leave 0 in play. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship|Debug")
	float DebugDriveForce = 0.f;

	/** Test-only yaw rate in deg/s added to the rudder's. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship|Debug")
	float DebugYawRate = 0.f;

	/** Log speed and position once per second. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship|Debug")
	bool bLogMovement = false;

	/** Water surface height (cm) at a world XY, including waves. FlatWaterZ when flat or no water body. */
	UFUNCTION(BlueprintPure, Category = "Ship|Water")
	float GetWaterHeightAt(const FVector& WorldLocation) const;

protected:
	virtual void BeginPlay() override;

private:
	const UTBShipData* GetShipData() const;

	/** Server: the latest movement, sent to clients. */
	UPROPERTY(ReplicatedUsing = OnRep_NetState)
	FTBShipNetState NetState;

	UFUNCTION()
	void OnRep_NetState();

	/** Server: copy this tick's movement into NetState. */
	void WriteNetState();

	/** Client: place the hull from the state buffer and the local waves. */
	void TickClient(float DeltaTime, const UTBShipData& Data);

	/** Water heights at the ship data's sample points: mean height and the pitch / roll the hull wants, degrees. */
	void SampleWaves(const FVector& Location, float Yaw, const UTBShipData& Data, float& OutMeanHeight, float& OutPitch, float& OutRoll);

	/** Client: received states, oldest first. */
	TArray<FTBShipNetState> NetBuffer;
	bool bNetSnap = true;
	uint8 NetTeleportCount = 0;
	uint8 LastClientTeleportCount = 0;
	bool HasMovementAuthority() const;

	/** Finds the ocean (or the first water body) in the world and caches it. */
	void FindWaterBody();

	TWeakObjectPtr<UWaterBodyComponent> WaterBody;

	/** Sea current at the ship x CurrentScale, m/s (zero without an ATBCurrentManager). */
	FVector SampleCurrent(const FVector& Location, const UTBShipData& Data);
	TWeakObjectPtr<class ATBCurrentManager> CurrentManager;
	float CurrentSearchTimer = 0.f;
	FVector CurrentDrift = FVector::ZeroVector;
	float WaterSearchTimer = 0.f;

	void HandleBlockingHit(const FHitResult& Hit, const FVector& Forward, const FVector& Right);

	/**
	 * Height of an island's sea bed below WorldPoint (traced down from TopZ to BottomZ), or false if none. Ships, characters and
	 * water are not sea bed.
	 */
	bool FindSeaBed(const FVector& WorldPoint, float TopZ, float BottomZ, float& OutZ) const;

	/** Soft grounding: 0..1 from the sea bed under the bow and midships. */
	float ComputeGrounding(const FVector& Location, float Yaw, float MeanHeight, const UTBShipData& Data) const;

	/** Lashed follower: XY and yaw from Follow (the leader's heading frame), floating toward TargetZ with its own pitch and roll. */
	void TickFollower(const FTransform& Follow, float TargetZ, float DeltaTime);

	float LastMeanWaveHeight = 0.f;

	float ForwardSpeed = 0.f;  // m/s
	float SidewaysSpeed = 0.f; // m/s, + = starboard

	float DriveForce = 0.f;
	float LeewayAccel = 0.f;
	float YawRateDeg = 0.f;
	float HeelRollDeg = 0.f;
	float ListRollDeg = 0.f;
	float CurrentListRoll = 0.f; // ListRollDeg, smoothed (a new leak on the other side shouldn't snap the hull over)
	float FloodDraft = 0.f;
	float FloodSpeedMultiplier = 1.f;
	float SinkPitch = 0.f;
	float SinkRoll = 0.f;
	float SinkDepth = 0.f;
	bool bControlEnabled = true;
	float Grounding = 0.f;

	float CurrentPitch = 0.f;
	float CurrentWaveRoll = 0.f;

	float LogTimer = 0.f;
	double SampleTimeAccum = 0.0; // seconds spent sampling waves since the last log line (bLogMovement)
	int32 SampleTickCount = 0;
};
