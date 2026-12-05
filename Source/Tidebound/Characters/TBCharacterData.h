#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "TBCharacterData.generated.h"

class UTBResourceData;
class UTBBuildableData;
class UMaterialInterface;

/**
 * On-foot tuning for a player character (Phase 2 spec section 8). DA_Character_Player.
 * Later tasks add their own fields (interaction, swimming, climbing) as they are built.
 */
UCLASS(BlueprintType)
class TIDEBOUND_API UTBCharacterData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// ---------- Movement ----------

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float WalkSpeed = 400.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float SprintSpeed = 650.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float JumpZVelocity = 420.f;

	/** Steering while airborne (0 = none, 1 = full). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0", ClampMax = "1"))
	float AirControl = 0.35f;

	/** While jumping, stay based on (and carried by) the deck below if it is within this height. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0", Units = "Centimeters"))
	float StayBasedInAirHeight = 300.f;

	/** Off every deck for this long before the character stops counting as aboard its ship (so hops don't flicker). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0", Units = "Seconds"))
	float LeaveShipGraceTime = 0.5f;

	// ---------- Overboard (spec 6) ----------

	/** Falling (or walking off a ship) with the feet this far below the calm sea level means you are in the sea. Negative = below. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Overboard", meta = (Units = "Centimeters"))
	float EnterWaterDepth = -50.f;

	/** While swimming the feet stay this far below the wave surface (the head stays above water). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Overboard", meta = (ClampMin = "0", Units = "Centimeters"))
	float SwimDepth = 120.f;

	/** Ground under water shallower than this is waded (walking); deeper, you swim (Phase 3: shallows round islands). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Overboard", meta = (ClampMin = "0", Units = "Centimeters"))
	float WadeDepth = 110.f;

	/** A swimmer stands up once the ground under them is this much shallower than WadeDepth (stops flicking at the edge). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Overboard", meta = (ClampMin = "0", Units = "Centimeters"))
	float WadeExitMargin = 15.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Overboard", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float SwimSpeed = 250.f;

	/** How tightly the swimmer follows the waves up and down (higher = stiffer). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Overboard", meta = (ClampMin = "0"))
	float SwimHeightInterpSpeed = 4.f;

	/** Water drag on swimming (higher = turns and stops quicker). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Overboard", meta = (ClampMin = "0"))
	float SwimFriction = 2.f;

	/** How quickly a swimmer stops when you let go of the stick. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Overboard", meta = (ClampMin = "0", Units = "CentimetersPerSecondSquared"))
	float SwimBraking = 300.f;

	/** Time to climb a boarding net from the water onto the deck. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Overboard", meta = (ClampMin = "0.05", Units = "Seconds"))
	float ClimbTime = 1.2f;

	/** The climb goes straight up the hull side to this far above the deck point, then in over the gangway. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Overboard", meta = (ClampMin = "0", Units = "Centimeters"))
	float ClimbOverHeight = 20.f;

	/** Share of ClimbTime spent going up (the rest is stepping in over the rail). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Overboard", meta = (ClampMin = "0.1", ClampMax = "0.95"))
	float ClimbUpShare = 0.7f;

	/** In the water farther than this from every ship ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Overboard", meta = (ClampMin = "0", Units = "Centimeters"))
	float StrandedDistance = 6000.f;

	/** ... for this long (and no island near either), and you wake up at the nearer of your land respawn and your home ship (Phase 3 spec 1.7). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Overboard", meta = (ClampMin = "0", Units = "Seconds"))
	float StrandedTime = 20.f;

	// ---------- Interaction ----------

	/** How far from the eyes the character can use things (helm, nets, grapples). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction", meta = (ClampMin = "0", Units = "Centimeters"))
	float InteractRange = 250.f;

	// ---------- Survival (Phase 3 spec 4.1) ----------

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival", meta = (ClampMin = "1"))
	float MaxHealth = 100.f;

	/** Hunger lost per second (100 -> 0 in about 20 minutes). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival", meta = (ClampMin = "0"))
	float HungerDecay = 0.0833f;

	/** Thirst lost per second (100 -> 0 in about 12 minutes). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival", meta = (ClampMin = "0"))
	float ThirstDecay = 0.139f;

	/** Hunger and thirst decay multiplier while sprinting or swimming. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival", meta = (ClampMin = "1"))
	float ExertionScale = 1.5f;

	/** Health lost per second at 0 Hunger. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival", meta = (ClampMin = "0"))
	float StarveDamage = 0.5f;

	/** Health lost per second at 0 Thirst. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival", meta = (ClampMin = "0"))
	float ThirstDamage = 0.7f;

	/** Health lost per second at 0 Warmth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival", meta = (ClampMin = "0"))
	float ColdDamage = 0.8f;

	/** Health regenerates while Hunger, Thirst and Warmth are all at least this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival", meta = (ClampMin = "0", ClampMax = "100"))
	float RegenThreshold = 60.f;

	/** Health regained per second above RegenThreshold. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival", meta = (ClampMin = "0"))
	float HealthRegen = 0.5f;

	/** Eating or drinking is refused while hunger / thirst is at least this (you are full). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival", meta = (ClampMin = "0", ClampMax = "100"))
	float FullAbove = 99.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival", meta = (ClampMin = "0", ClampMax = "100"))
	float RespawnHunger = 50.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival", meta = (ClampMin = "0", ClampMax = "100"))
	float RespawnThirst = 50.f;

	/** Seconds you stay wet after leaving the water (shorter by a fire). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Warmth", meta = (ClampMin = "0", Units = "Seconds"))
	float DryTime = 90.f;

	/** Warmth lost per second in the water. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Warmth", meta = (ClampMin = "0"))
	float SwimChill = 0.8f;

	/** Warmth lost per second while wet out of the water. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Warmth", meta = (ClampMin = "0"))
	float WetChill = 0.25f;

	/** Warmth regained per second while dry. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Warmth", meta = (ClampMin = "0"))
	float DryWarmRecovery = 0.3f;

	/** T4: Warmth per second near a fire pit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Warmth", meta = (ClampMin = "0"))
	float FireWarmRate = 2.f;

	/** T4: drying speed multiplier near a fire pit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Warmth", meta = (ClampMin = "1"))
	float FireDryScale = 4.f;

	/** T4: Warmth per second while resting in the lean-to. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Warmth", meta = (ClampMin = "0"))
	float RestWarmRate = 1.5f;

	// ---------- Death and respawn (Phase 3 spec 1.7, 4.1) ----------

	/** Fade to black, then respawn after this long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Death", meta = (ClampMin = "0", Units = "Seconds"))
	float RespawnDelay = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Death", meta = (ClampMin = "0", Units = "Seconds"))
	float DeathFadeTime = 1.f;

	/** Dropped where you die with everything you carried (BP_Node_Satchel). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Death")
	TSubclassOf<AActor> SatchelClass;

	/** Without a lean-to you respawn on the actor with this tag (the start beach). None found: the home ship. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Death")
	FName StartBeachTag = TEXT("OnFootStart");

	/** A respawn spot must stand at least this far above the calm sea. If the island sank it under, you wake on the first
	 *  dry ground found walking from it toward the island's middle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Death", meta = (Units = "Centimeters"))
	float RespawnMinAboveSea = 60.f;

	/** Spacing of that search for dry ground. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Death", meta = (ClampMin = "10", Units = "Centimeters"))
	float RespawnSearchStep = 250.f;

	/** Ground steeper than this is passed over in that search. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival|Death", meta = (ClampMin = "0", ClampMax = "89", Units = "Degrees"))
	float RespawnMaxSlopeDeg = 40.f;

	/** Seconds to hold the interact key to gather from a resource node (Phase 3 spec 4.2), unless the node sets its own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction", meta = (ClampMin = "0", Units = "Seconds"))
	float GatherTime = 1.5f;

	/** Resources in HUD row order; also the names tb.Give knows (Phase 3 T2). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction")
	TArray<TObjectPtr<UTBResourceData>> Resources;

	// ---------- Building (Phase 3 spec 5) ----------

	/** The build list, in order (B cycles through it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building")
	TArray<TObjectPtr<UTBBuildableData>> Buildables;

	/** How far from the character (2D) a piece may be placed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building", meta = (ClampMin = "0", Units = "Centimeters"))
	float BuildRange = 600.f;

	/** Translucent material for the placement ghost, with a "Color" vector parameter (M_BuildGhost). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building")
	TObjectPtr<UMaterialInterface> BuildGhostMaterial;

	/** View blend between the character's eyes and the ship's chase camera when taking or leaving the helm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction", meta = (ClampMin = "0", Units = "Seconds"))
	float HelmViewBlendTime = 0.5f;

	// ---------- Camera ----------

	/** Degrees of view rotation per unit of look input. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0"))
	float LookSensitivity = 1.f;

	/** Camera height above the capsule centre in first person. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (Units = "Centimeters"))
	float EyeHeight = 64.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0", Units = "Centimeters"))
	float ThirdPersonArmLength = 350.f;

	/** Third-person camera offset from the arm end (Y: over the shoulder). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	FVector ThirdPersonSocketOffset = FVector(0.0, 40.0, 20.0);

	/** Time to blend between first and third person. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0.01", Units = "Seconds"))
	float ViewBlendTime = 0.25f;

	/** Below this arm length the body is hidden from its owner (the camera is inside the head). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0", Units = "Centimeters"))
	float HideBodyArmLength = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "5", ClampMax = "170", Units = "Degrees"))
	float FieldOfView = 90.f;

	// ---------- Spyglass and sighting (Phase 3 spec 8) ----------

	/** Field of view while the spyglass is up (hold RMB / LT on foot). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spyglass", meta = (ClampMin = "1", ClampMax = "90", Units = "Degrees"))
	float SpyglassFOV = 12.f;

	/** Time to zoom in or out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spyglass", meta = (ClampMin = "0.01", Units = "Seconds"))
	float SpyglassZoomTime = 0.2f;

	/** An island this far away (to its nearest edge) or nearer can be charted through the spyglass. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spyglass", meta = (ClampMin = "0", Units = "Centimeters"))
	float SpyglassRange = 300000.f;

	/** Hold the spyglass on an island this long to chart it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spyglass", meta = (ClampMin = "0", Units = "Seconds"))
	float SightTime = 1.f;

	/** Start in third person instead of first (Phase 2 decision: first person by default). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	bool bStartInThirdPerson = false;
};
