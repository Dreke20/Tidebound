#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Curves/CurveFloat.h"
#include "TBShipData.generated.h"

class ATBCannonball;

/**
 * The hull's inside, in hull-local cm (before actor scale), for hiding the sea there (UTBHullWaterMaskSubsystem).
 * Plan view: straight sides from the stern to TaperStartX, then tapering to a point at BowX.
 * The outline is given at the deck and at the keel and blended linearly between them; above the deck it stays at the deck outline.
 */
USTRUCT(BlueprintType)
struct FTBHullWaterMask
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Water Mask")
	bool bEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Water Mask", meta = (Units = "Centimeters"))
	float DeckSternX = -600.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Water Mask", meta = (Units = "Centimeters"))
	float DeckBowX = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Water Mask", meta = (Units = "Centimeters"))
	float DeckTaperStartX = 350.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Water Mask", meta = (ClampMin = "0", Units = "Centimeters"))
	float DeckHalfBeam = 200.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Water Mask", meta = (Units = "Centimeters"))
	float KeelSternX = -560.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Water Mask", meta = (Units = "Centimeters"))
	float KeelBowX = 560.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Water Mask", meta = (Units = "Centimeters"))
	float KeelTaperStartX = 330.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Water Mask", meta = (ClampMin = "0", Units = "Centimeters"))
	float KeelHalfBeam = 110.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Water Mask", meta = (Units = "Centimeters"))
	float KeelZ = -150.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Water Mask", meta = (Units = "Centimeters"))
	float DeckZ = 180.f;

	/** Top of the masked volume: the rail top. Waves higher than this come over the side and show. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Water Mask", meta = (Units = "Centimeters"))
	float TopZ = 280.f;

	/** Shrinks the volume inside the hull skin so no gap of missing water shows along the outside of the hull. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Water Mask", meta = (ClampMin = "0", Units = "Centimeters"))
	float Inset = 3.f;
};

/**
 * All per-class ship tuning (Phase 1 spec, section 6). One asset per ship class: DA_Ship_Sloop, DA_Ship_Target.
 *
 * Units: distances/offsets in cm (UE units), speeds in m/s, angles in degrees, times in seconds.
 * Mass, SailArea, Drag and the flood values are tuning units, not real-world quantities:
 *   DriveForce = SailLevel x SailArea x WindStrength x Efficiency(WindAngle)
 *   dSpeed/dt  = (DriveForce - Drag x Speed^2) / Mass
 * so top speed on a beam reach at full sail = sqrt(SailArea x WindStrength / Drag).
 */
UCLASS(BlueprintType)
class TIDEBOUND_API UTBShipData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UTBShipData();

	/** Replace SailEfficiencyCurve with the fore-and-aft rig keys (retuned at Checkpoint 1) (sloop, schooner). */
	UFUNCTION(CallInEditor, Category = "Sailing")
	void ResetSailCurveToForeAft();

	/** Replace SailEfficiencyCurve with the square rig keys from the spec (weaker upwind, stronger downwind). */
	UFUNCTION(CallInEditor, Category = "Sailing")
	void ResetSailCurveToSquare();

	/** Efficiency 0..1 at a wind angle in degrees. */
	float GetSailEfficiency(float WindAngleDeg) const;

	/** Turn-rate multiplier at a speed fraction (ForwardSpeed / MaxSpeed). */
	float GetTurnBySpeed(float SpeedFraction) const;

	/** Ship class name shown on the HUD ("Sloop"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "General")
	FText DisplayName;

	/** How the prologue's end card names the ship you arrived in: "on a raft", "in a Free Captains sloop". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "General")
	FText ArrivalText;

	// ---------- Sailing ----------

	/** Inertia: higher = slower to speed up and slow down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sailing", meta = (ClampMin = "1"))
	float Mass = 50.f;

	/** Drive force per unit of sail level, wind strength and efficiency. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sailing", meta = (ClampMin = "0"))
	float SailArea = 100.f;

	/** Hard speed cap; also normalizes TurnBySpeedCurve and heel. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sailing", meta = (ClampMin = "0", Units = "MetersPerSecond"))
	float MaxSpeed = 12.f;

	/** Quadratic water drag coefficient. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sailing", meta = (ClampMin = "0"))
	float Drag = 0.6f;

	/** Fraction of sideways velocity removed per second (ships carve, not slide). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sailing", meta = (ClampMin = "0"))
	float KeelGrip = 6.f;

	/** Share of the sea current (ATBCurrentManager) added to the ship's velocity (Phase 3 spec 1.3). 1 = drifts with it fully. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sailing", meta = (ClampMin = "0"))
	float CurrentScale = 1.f;

	/**
	 * Efficiency (0..1) vs wind angle in degrees (0 = into the wind, 180 = dead downwind).
	 * Edit inline, or point External Curve at a shared UCurveFloat asset.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sailing", meta = (XAxisName = "Wind angle (deg)", YAxisName = "Efficiency"))
	FRuntimeFloatCurve SailEfficiencyCurve;

	/** Time to move between sail levels. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sailing", meta = (ClampMin = "0", Units = "Seconds"))
	float SailChangeTime = 1.5f;

	// ---------- Steering ----------

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Steering", meta = (ClampMin = "0", Units = "DegreesPerSecond"))
	float MaxTurnRate = 14.f;

	/** Turn-rate multiplier vs ForwardSpeed / MaxSpeed (spec keys 0->0.1, 0.5->1.0, 1.0->0.8). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Steering", meta = (XAxisName = "Speed fraction", YAxisName = "Turn multiplier"))
	FRuntimeFloatCurve TurnBySpeedCurve;

	/** How fast the rudder follows input (rudder units per second). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Steering", meta = (ClampMin = "0"))
	float RudderSpeed = 1.5f;

	/** With nobody at the helm (no controller), the rudder swings back to centre at this rate (rudder units per second). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Steering", meta = (ClampMin = "0"))
	float UnmannedRudderReturnSpeed = 1.f;

	/** Roll at full rudder and top speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Steering", meta = (ClampMin = "0", Units = "Degrees"))
	float HeelPerTurn = 8.f;

	// ---------- Buoyancy ----------

	/** Added to the mean wave height; negative = sits lower. Hull pivot is at the design waterline. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buoyancy", meta = (Units = "Centimeters"))
	float DraftOffset = 0.f;

	/** Local-space wave sample points. Order: bow, stern, port, starboard (extra points allowed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buoyancy")
	TArray<FVector> SamplePoints = {
		FVector(550.f, 0.f, 0.f),   // bow
		FVector(-550.f, 0.f, 0.f),  // stern
		FVector(0.f, -180.f, 0.f),  // port
		FVector(0.f, 180.f, 0.f)    // starboard
	};

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buoyancy", meta = (ClampMin = "0"))
	float HeightInterpSpeed = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buoyancy", meta = (ClampMin = "0"))
	float TiltInterpSpeed = 2.5f;

	/**
	 * Share of the wave slope across the beam the hull follows as roll (1 = all of it).
	 * A loaded hull doesn't heel to every short wave; lower values steady the gun platform.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buoyancy", meta = (ClampMin = "0", ClampMax = "1"))
	float WaveRollScale = 0.4f;

	/** How fast the hull settles into a flooding list (slower than wave tilt, so a list creeps in). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Buoyancy", meta = (ClampMin = "0"))
	float ListInterpSpeed = 1.25f;

	// ---------- Anchoring (Phase 3 spec 7) ----------

	/** The anchor can only be let go below this speed through the water. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anchoring", meta = (ClampMin = "0", Units = "MetersPerSecond"))
	float AnchorMaxSpeed = 2.f;

	/** The anchor needs an island's sea bed within this depth below the bow; deeper, it won't reach. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anchoring", meta = (ClampMin = "0", Units = "Centimeters"))
	float AnchorMaxDepth = 1500.f;

	/** Furthest the ship's pivot may swing from the anchor point. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anchoring", meta = (ClampMin = "100", Units = "Centimeters"))
	float RodeLength = 2500.f;

	/** How fast an anchored ship turns to lie bow-to-current. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anchoring", meta = (ClampMin = "0", Units = "DegreesPerSecond"))
	float AnchorSwingSpeed = 4.f;

	/** Time to haul the anchor in by hand at the bow (from all the way down). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anchoring", meta = (ClampMin = "0.1", Units = "Seconds"))
	float WeighTime = 8.f;

	/** Weighing at a capstan takes WeighTime times this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anchoring", meta = (ClampMin = "0.05"))
	float CapstanWeighScale = 0.5f;

	/** Weighing from the helm (T) takes WeighTime times this: slower, it's done shorthanded. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anchoring", meta = (ClampMin = "0.05"))
	float HelmWeighScale = 1.5f;

	// ---------- Grounding (Phase 3 spec 6: soft grounding on island shelves) ----------

	/** How deep the hull reaches below the waterline (the hull pivot). 0 = no soft grounding, only the hard stop of the sweep. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grounding", meta = (ClampMin = "0", Units = "Centimeters"))
	float KeelDepth = 0.f;

	/** Speed starts to drain when an island's sea bed is closer than this under the keel (bow or midships). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grounding", meta = (ClampMin = "1", Units = "Centimeters"))
	float GroundingSoftDepth = 150.f;

	/** Share of speed lost per second with the keel on the bottom (scaled down with the water left under it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grounding", meta = (ClampMin = "0"))
	float GroundingDrag = 2.5f;

	/** Running aground (hitting an island's shore or shelf) faster than this damages the hull. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grounding", meta = (ClampMin = "0", Units = "MetersPerSecond"))
	float GroundingDamageMinSpeed = 1.5f;

	/** Hull HP lost per m/s of impact speed above GroundingDamageMinSpeed. Below the waterline the hit also leaks. 0 = none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grounding", meta = (ClampMin = "0"))
	float GroundingDamagePerSpeed = 20.f;

	/** After a damaging grounding, further hits within this long do no damage (one grounding, not one per frame). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grounding", meta = (ClampMin = "0", Units = "Seconds"))
	float GroundingDamageCooldown = 1.f;

	/** A grounding only holes the hull (a leak, if below the waterline) when it does at least this much damage; a scrape doesn't. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grounding", meta = (ClampMin = "0"))
	float GroundingLeakMinDamage = 15.f;

	// ---------- Broadsides ----------

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Broadsides", meta = (ClampMin = "0"))
	int32 GunsPerSide = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Broadsides", meta = (ClampMin = "0", Units = "MetersPerSecond"))
	float MuzzleSpeed = 90.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Broadsides", meta = (ClampMin = "0", Units = "Seconds"))
	float ReloadTime = 8.f;

	/** Delay between guns in one broadside. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Broadsides", meta = (ClampMin = "0", Units = "Seconds"))
	float FireStagger = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Broadsides", meta = (ClampMin = "0", Units = "Degrees"))
	float SpreadDeg = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Broadsides", meta = (Units = "Degrees"))
	float MinElevation = -5.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Broadsides", meta = (Units = "Degrees"))
	float MaxElevation = 15.f;

	/** Hull HP removed per cannonball hit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Broadsides", meta = (ClampMin = "0"))
	float CannonDamage = 25.f;

	/** Shot the guns fire (BP_Cannonball for the visible ball). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Broadsides")
	TSubclassOf<ATBCannonball> CannonballClass;

	/** Shots spawn this far out along the barrel from the gun port, clear of the hull. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Broadsides", meta = (ClampMin = "0", Units = "Centimeters"))
	float MuzzleOffset = 40.f;

	// ---------- Hull ----------

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull", meta = (ClampMin = "1"))
	float MaxHullHP = 400.f;

	/** Hits within this height above the waterline (or below it) open a leak. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull", meta = (ClampMin = "0", Units = "Centimeters"))
	float LeakHeight = 100.f;

	/** Water per second added by one leak. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull", meta = (ClampMin = "0"))
	float LeakRate = 0.5f;

	/** Water needed to reach Flooding = 1 (sinking). One leak alone sinks the ship in FloodCapacity / LeakRate seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull", meta = (ClampMin = "0.01"))
	float FloodCapacity = 60.f;

	/** Extra draft at Flooding = 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull", meta = (ClampMin = "0", Units = "Centimeters"))
	float MaxFloodSink = 150.f;

	/** List toward the leakier side at Flooding = 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull", meta = (ClampMin = "0", Units = "Degrees"))
	float MaxListDeg = 12.f;

	/** Time to repair the worst leak. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull", meta = (ClampMin = "0", Units = "Seconds"))
	float RepairTime = 4.f;

	/** Fraction of speed lost at Flooding = 1 (speed multiplier = 1 - Flooding x FloodSpeedLoss). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull", meta = (ClampMin = "0", ClampMax = "1"))
	float FloodSpeedLoss = 0.6f;

	/**
	 * Water per second the crew pumps out. Not in the original spec: without it flooding never drops, so repairs could
	 * only slow a sinking. Keep it below LeakRate so one open leak still floods the ship.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull", meta = (ClampMin = "0"))
	float PumpRate = 0.3f;

	/** A hit this close to an existing leak widens it (adds LeakRate) instead of opening a new one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull", meta = (ClampMin = "0", Units = "Centimeters"))
	float LeakMergeRadius = 150.f;

	// ---------- Sinking ----------

	/** How long the sink takes once the ship founders (spec: 20-30 s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sinking", meta = (ClampMin = "1", Units = "Seconds"))
	float SinkDuration = 25.f;

	/** How far below its floating height the hull ends up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sinking", meta = (ClampMin = "0", Units = "Centimeters"))
	float SinkDepth = 1500.f;

	/** Pitch toward the more-flooded end by the end of the sink. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sinking", meta = (ClampMin = "0", Units = "Degrees"))
	float SinkPitchDeg = 25.f;

	/** Extra roll toward the more-flooded side by the end of the sink. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sinking", meta = (ClampMin = "0", Units = "Degrees"))
	float SinkRollDeg = 35.f;

	/** Ease-in exponent of the sink depth: higher = longer slow start, then a faster plunge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sinking", meta = (ClampMin = "1"))
	float SinkDepthEaseExponent = 2.5f;

	/** Ease-in-out exponent of the sink pitch/roll. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sinking", meta = (ClampMin = "1"))
	float SinkTiltEaseExponent = 2.f;

	// ---------- Decks ----------

	/** Where the sea is hidden inside this hull (it must match the hull mesh). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decks")
	FTBHullWaterMask WaterMask;

	// ---------- Boarding (Phase 2 spec 7; the thrower's values are used for a grapple) ----------

	/** Furthest a grapple reaches: from the grapple point on the rail to the other ship's hull. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boarding", meta = (ClampMin = "0", Units = "Centimeters"))
	float GrappleRange = 2000.f;

	/** Ships moving apart or past each other faster than this can't be grappled. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boarding", meta = (ClampMin = "0", Units = "MetersPerSecond"))
	float GrappleMaxRelativeSpeed = 4.f;

	/** How far from parallel (or anti-parallel) the two headings may be. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boarding", meta = (ClampMin = "0", ClampMax = "90", Units = "Degrees"))
	float GrappleMaxHeadingDeg = 35.f;

	/** Time for the lines to pull the other ship from where it was into the lashed pose. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boarding", meta = (ClampMin = "0.1", Units = "Seconds"))
	float PullTime = 6.f;

	/** Gap between the two rails once lashed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boarding", meta = (ClampMin = "0", Units = "Centimeters"))
	float BoardingGap = 150.f;

	/** Lines part when the grapple points are further apart than this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boarding", meta = (ClampMin = "0", Units = "Centimeters"))
	float GrappleBreakDistance = 3000.f;

	/**
	 * A lashed follower holds its place and heading beside the leader but floats on its own: pitch and roll are always its
	 * own. For height it follows a wave height this share its own and the rest the leader's, so the pair doesn't look welded
	 * while the decks stay close to level with each other (0 = same heave as the leader, 1 = fully independent).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boarding", meta = (ClampMin = "0", ClampMax = "1"))
	float LashedBobScale = 0.3f;

	/** Hull-local X of the gangway centre (the gap in the rails; forward of the mast, clear of the sail). Lashed ships line their gangways up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boarding", meta = (Units = "Centimeters"))
	float GangwayX = 230.f;

	/** Hull-local half-beam at the outside of the rails, at the gangway. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boarding", meta = (ClampMin = "0", Units = "Centimeters"))
	float RailHalfBeam = 200.f;
};
