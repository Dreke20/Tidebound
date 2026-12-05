#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "Ships/TBBroadsideComponent.h"
#include "TBShip.generated.h"

class UStaticMeshComponent;
class USpringArmComponent;
class UCameraComponent;
class UTBShipData;
class UTBShipMovementComponent;
class UTBSailComponent;
class UTBRudderComponent;
class UTBShipEffectsComponent;
class UTBHullComponent;
class UTBHelmComponent;
class UTBClimbPointComponent;
class UTBGrappleComponent;
class UTBShipLashComponent;
class UTBAnchorComponent;
class ATBCharacter;
class ATBPlayerState;
class UMaterialInstanceDynamic;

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
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void UnPossessed() override;

	/** Orbit the chase camera around the ship (mouse / right stick). X = yaw, Y = pitch. */
	UFUNCTION(BlueprintCallable, Category = "Ship|Camera")
	void AddLookInput(FVector2D LookDelta);

	/** Aim mode (local camera state). Entering picks the side the camera is looking toward. */
	UFUNCTION(BlueprintCallable, Category = "Ship|Camera")
	void SetAiming(bool bNewAiming);

	UFUNCTION(BlueprintPure, Category = "Ship|Camera")
	bool IsAiming() const { return bAiming; }
	ETBBroadsideSide GetAimSide() const { return AimSide; }

	/** Command: fire one side's broadside (authority; ignored while that side is reloading). */
	UFUNCTION(BlueprintCallable, Category = "Ship|Broadside")
	bool FireSide(ETBBroadsideSide InSide);

	// ---- Helm commands from the player at the wheel (Phase 4 T2): sent to the server, run there as the commands ----

	/** Rudder, -1 (hard to port) .. +1 (hard to starboard). */
	UFUNCTION(Server, Reliable)
	void ServerSetRudder(float NewRudder);

	/** Sail up (+1) or down (-1) one step. */
	UFUNCTION(Server, Reliable)
	void ServerStepSail(int8 Dir);

	/** T held at the helm: weigh the anchor while true (UTBShipData::HelmWeighScale x the hand-hauling time). */
	UFUNCTION(Server, Reliable)
	void ServerSetHelmWeighing(bool bWeighing);

	/** Step away from the wheel (E). */
	UFUNCTION(Server, Reliable)
	void ServerLeaveHelm();

	/** Fire one side at the elevation the helmsman aimed (Phase 4 T4). The server checks the reload. */
	UFUNCTION(Server, Reliable)
	void ServerFireSide(ETBBroadsideSide InSide, float ElevationDeg);

	/** Start plugging the worst leak (R at the helm). */
	UFUNCTION(Server, Reliable)
	void ServerRepairWorstLeak();

	/** The local helmsman fires a side: at once on the server, otherwise through ServerFireSide with the local aim. */
	void RequestFireSide(ETBBroadsideSide InSide);

	/** The local helmsman starts a repair: at once on the server, otherwise through ServerRepairWorstLeak. */
	void RequestRepairWorstLeak();

	/** Command: start plugging the worst leak (authority). */
	UFUNCTION(BlueprintCallable, Category = "Ship|Hull")
	bool RepairWorstLeak();

	/** Test helper: hit the hull at a hull-space point, as a cannonball would. e.g. `ke * DebugHullHit 0 200 -50 25`. */
	UFUNCTION(BlueprintCallable, Category = "Ship|Debug")
	void DebugHullHit(float LocalX, float LocalY, float LocalZ, float Damage);

	/**
	 * Cosmetic, local: kick the camera. Strength adds to a 0..1 "trauma" value that decays over time;
	 * the shake angle grows with trauma squared, so small kicks stay subtle and big ones stack.
	 */
	UFUNCTION(BlueprintCallable, Category = "Ship|Camera")
	void AddCameraShake(float Strength);

	UTBBroadsideComponent* GetBroadside(ETBBroadsideSide InSide) const;
	UTBBroadsideComponent* GetAimedBroadside() const { return GetBroadside(AimSide); }

	/** Any gun on either side (the raft has none: no aiming, no reload rows). */
	bool HasGuns() const;

	/** Camera yaw relative to the bow, degrees (-180..180). 0 = looking forward from behind. */
	UFUNCTION(BlueprintPure, Category = "Ship|Camera")
	float GetLookYawOffset() const { return LookYawOffset; }

	UStaticMeshComponent* GetHullMesh() const { return HullMesh; }
	const UTBShipData* GetShipData() const { return ShipData; }
	UTBShipMovementComponent* GetShipMovement() const { return ShipMovement; }
	UTBSailComponent* GetSails() const { return Sails; }
	UTBRudderComponent* GetRudder() const { return Rudder; }
	UTBShipEffectsComponent* GetEffects() const { return Effects; }
	UTBHullComponent* GetHull() const { return Hull; }

	/** False while sinking or sunk: commands are ignored. */
	bool IsAfloat() const;

	/** Characters may stand on any part of a ship (Phase 2): the deck is a moving base. */
	virtual bool CanBeBaseForCharacter(APawn* Pawn) const override { return true; }

	/**
	 * Aboard tracking (authority). A pawn standing on this ship is added; the hull's own movement sweep then ignores
	 * it, or the hull would stop against the feet of its own crew. One-way: the pawn still collides with the deck.
	 */
	void AddAboard(APawn* Pawn);
	void RemoveAboard(APawn* Pawn);
	int32 GetNumAboard() const { return Aboard.Num(); }

	// ---- Helm (Phase 2 spec 5) ----

	UTBHelmComponent* GetHelm() const { return Helm; }

	/** The bow anchor (Phase 3 spec 7). */
	UTBAnchorComponent* GetAnchor() const { return Anchor; }

	/** Anchored: the anchor is down and holding. */
	UFUNCTION(BlueprintPure, Category = "Ship|Anchor")
	bool IsAnchored() const;

	/** The player character standing at the wheel (null when unmanned or AI-sailed). */
	UFUNCTION(BlueprintPure, Category = "Ship|Helm")
	ATBCharacter* GetHelmsman() const { return Helmsman.Get(); }

	/** Authority, called by UTBHelmComponent. */
	void SetHelmsman(ATBCharacter* NewHelmsman);

	/**
	 * Authority: the controller sailing this ship (an AI) steps aside for a player; it takes the ship back when it respawns.
	 * A struck AI (grappled, spec 7.3) is removed instead: whoever takes the helm has taken the ship.
	 */
	void YieldController();

	/**
	 * Where a character of HalfHeight would stand on this ship's deck above/below WorldPoint (downward trace against this
	 * ship only). OutBase is the deck part found. False if there is no deck there.
	 */
	bool FindDeckPoint(const FVector& WorldPoint, float HalfHeight, FVector& OutLocation, UPrimitiveComponent** OutBase = nullptr) const;

	// ---- Grappling (Phase 2 spec 7) ----

	UTBShipLashComponent* GetLash() const { return Lash; }
	UTBGrappleComponent* GetGrapple(ETBBroadsideSide InSide) const { return InSide == ETBBroadsideSide::Port ? GrapplePort : GrappleStarboard; }

	// ---- Owner and crew (Phase 4 spec 1.6, T6) ----

	/** The player whose ship this is: who built it (the raft) or took it at the helm. Null = nobody's (an AI's, or adrift). */
	UFUNCTION(BlueprintPure, Category = "Ship|Owner")
	ATBPlayerState* GetOwnerPlayer() const { return OwnerPlayer; }

	const TArray<TObjectPtr<ATBPlayerState>>& GetCrew() const { return Crew; }
	bool IsCrew(const ATBPlayerState* Player) const;
	bool IsOwnerOrCrew(const ATBPlayerState* Player) const;

	/** An AI controller sails it (replicated, for clients' rules and the pennant): always fair game. */
	bool IsAISailed() const { return bAISailed; }

	/** Authority: a new owner (null = nobody). The crew list is the old owner's, so it is cleared. */
	void SetOwnerPlayer(ATBPlayerState* NewOwner);

	/** Authority: the owner's crew list. */
	void AddCrew(ATBPlayerState* Player);
	void RemoveCrew(ATBPlayerState* Player);

	/**
	 * Whether Character may take this helm (spec 1.6): an unowned ship, its owner or crew, or a flagged capture (both flagged,
	 * nobody at the helm). False with OutWhy when not. Doesn't check that the helm is free; UTBHelmComponent does.
	 */
	bool MayTakeHelm(const ATBCharacter* Character, FText* OutWhy = nullptr) const;

	/** "Rod's (crew: Sam)" for the HUD, or "yours (crew: Sam)" when Viewer owns it; empty when nobody owns it. */
	FString GetOwnerText(const ATBPlayerState* Viewer) const;

	/** The ship class name for the HUD (UTBShipData::DisplayName), or "Ship". */
	UFUNCTION(BlueprintPure, Category = "Ship")
	FText GetShipDisplayName() const;

protected:
	virtual void BeginPlay() override;

	/** The wheel: take or leave the helm (E). Place it at the helm wheel in each ship Blueprint. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UTBHelmComponent> Helm;

	/** The anchor at the bow (let go / haul in). Place it at the bow in each ship Blueprint. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UTBAnchorComponent> Anchor;

	/** Boarding nets: climb from the water onto the deck (E). Place them at the nets in each ship Blueprint. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UTBClimbPointComponent> ClimbPort;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UTBClimbPointComponent> ClimbStarboard;

	/** Grapple points on the rails at the gangway (E: throw grapples / cut lines). Place them on the posts in each ship Blueprint. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UTBGrappleComponent> GrapplePort;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UTBGrappleComponent> GrappleStarboard;

	/** Lashed to another ship: leader or follower, the pull-in, the lines. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UTBShipLashComponent> Lash;

	/** Per-class tuning. Set in each Blueprint child (BP_Ship_Sloop -> DA_Ship_Sloop). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UTBShipData> ShipData;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UStaticMeshComponent> HullMesh;

	/**
	 * Greybox pennant at the masthead (spec 7): PennantFlaggedColor when the owner's flag flies (and on AI ships, always fair
	 * game), PennantUnflaggedColor when not. Mesh, material and place are set in each ship Blueprint; the material needs a
	 * vector parameter named PennantColorParameter.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship|Owner")
	TObjectPtr<UStaticMeshComponent> Pennant;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Owner")
	FName PennantColorParameter = TEXT("Color");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Owner")
	FLinearColor PennantFlaggedColor = FLinearColor(0.75f, 0.04f, 0.02f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Owner")
	FLinearColor PennantUnflaggedColor = FLinearColor(0.9f, 0.88f, 0.82f);

	/** Chase camera arm. Uses absolute rotation so the ship's roll never reaches the camera. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship|Camera")
	TObjectPtr<USpringArmComponent> CameraArm;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship|Camera")
	TObjectPtr<UCameraComponent> ChaseCamera;

	// ---- Chase camera tuning ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Camera", meta = (ClampMin = "0", Units = "Centimeters"))
	float ChaseArmLength = 1800.f;

	/** Spring-arm camera lag: higher follows the ship more tightly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Camera", meta = (ClampMin = "0"))
	float ChaseCameraLagSpeed = 4.f;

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

	/** Height above the hull origin the chase camera looks at (the rig, not the waterline). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Camera", meta = (Units = "Centimeters"))
	float ChaseTargetHeight = 350.f;

	// ---- Camera shake (AddCameraShake) ----

	/** Largest shake angle (pitch/yaw/roll) at full trauma. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Camera|Shake", meta = (ClampMin = "0", Units = "Degrees"))
	float CameraShakeMaxDeg = 3.5f;

	/** Speed of the shake noise. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Camera|Shake", meta = (ClampMin = "0"))
	float CameraShakeFrequency = 14.f;

	/** Trauma lost per second (1 = a full-strength shake dies out in a second). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Camera|Shake", meta = (ClampMin = "0.01"))
	float CameraShakeDecay = 1.25f;

	// ---- Aim camera (low over-the-rail view on the aimed side) ----

	/** Time to blend between the chase and aim views. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Camera|Aim", meta = (ClampMin = "0.01", Units = "Seconds"))
	float AimBlendTime = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Camera|Aim", meta = (ClampMin = "0", Units = "Centimeters"))
	float AimArmLength = 450.f;

	/**
	 * Arm pivot for the aim camera, in ship space for the starboard side (Y is mirrored for port).
	 * Y minus AimArmLength is where the camera sits: keep it outboard of the mast and the swinging boom,
	 * or the leeward-side view ends up inside the sail.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Camera|Aim")
	FVector AimRailOffset = FVector(-100.0, 550.0, 320.0);

	/** Aim camera pitch at zero gun elevation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Camera|Aim", meta = (Units = "Degrees"))
	float AimCameraPitch = -3.f;

	/** Camera pitch added per degree of gun elevation, so raising the guns visibly lifts the view. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Camera|Aim", meta = (ClampMin = "0"))
	float AimPitchPerElevation = 0.6f;

	/** How far the player can look fore and aft of the beam while aiming. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Camera|Aim", meta = (ClampMin = "0", ClampMax = "90", Units = "Degrees"))
	float AimYawRange = 35.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Camera|Aim", meta = (ClampMin = "5", ClampMax = "170", Units = "Degrees"))
	float AimFOV = 75.f;

	/** Test-only: hold aim mode on DebugAimSide without input (automated checks). Leave off in play. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship|Debug")
	bool bDebugHoldAim = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship|Debug")
	ETBBroadsideSide DebugAimSide = ETBBroadsideSide::Starboard;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UTBShipMovementComponent> ShipMovement;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UTBSailComponent> Sails;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UTBRudderComponent> Rudder;

	/** Cosmetic wake, spray, sail shape and sounds (T10). Assets set in the ship Blueprint. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UTBShipEffectsComponent> Effects;

	/** HP, leaks, flooding, sinking, repair (T13). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UTBHullComponent> Hull;

	/** Port battery: gun ports are child scene components added in the ship Blueprint. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UTBBroadsideComponent> PortBroadside;

	/** Starboard battery: gun ports are child scene components added in the ship Blueprint. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UTBBroadsideComponent> StarboardBroadside;

private:
	void UpdateChaseCamera(float DeltaSeconds);

	float LookYawOffset = 0.f;
	float LookPitch = 0.f;

	bool bAiming = false;
	ETBBroadsideSide AimSide = ETBBroadsideSide::Starboard;
	float AimAlpha = 0.f;      // 0 = chase view, 1 = aim view (linear; eased when applied)
	float AimYawOffset = 0.f;  // look fore/aft of the beam while aiming
	float ChaseArmCurrent = 0.f;
	float ChaseFOVCurrent = 0.f;
	float ShakeTrauma = 0.f;
	float ShakeTime = 0.f;

	TArray<TWeakObjectPtr<APawn>> Aboard;

	UFUNCTION()
	void HandleHullRespawned(UTBHullComponent* InHull);

	UFUNCTION()
	void HandleSinkingStarted(UTBHullComponent* InHull);

	/** Running aground: hull damage by impact speed (UTBShipData > Grounding). */
	UFUNCTION()
	void HandleShipCollision(const FHitResult& Hit, float ImpactSpeed);

	float LastGroundingDamageTime = -1000.f;

	/** Server: T is held at the helm. */
	bool bHelmWeighing = false;

	/** The helm commands come only from the player controller possessing this ship. */
	bool IsHelmCommandAllowed() const;

	UPROPERTY(Replicated)
	TObjectPtr<ATBPlayerState> OwnerPlayer;

	UPROPERTY(Replicated)
	TArray<TObjectPtr<ATBPlayerState>> Crew;

	UPROPERTY(Replicated)
	bool bAISailed = false;

	/** Local: colour the pennant for the owner's flag (cheap; only sets the material when it changes). */
	void UpdatePennant();

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PennantMaterial;

	bool bPennantFlagged = false;
	bool bPennantSet = false;

	/** Replicated so other players' clients don't offer the helm while someone stands at it. */
	UPROPERTY(Replicated)
	TWeakObjectPtr<ATBCharacter> Helmsman;

	TWeakObjectPtr<AController> YieldedController;
};
