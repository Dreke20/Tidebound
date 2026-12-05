#pragma once

#include "CoreMinimal.h"
// UE 5.8's ACharacter overrides APawn::GetMovementBase, which 5.8 itself deprecates (C4996 in Character.h); not our code.
PRAGMA_DISABLE_DEPRECATION_WARNINGS
#include "GameFramework/Character.h"
PRAGMA_ENABLE_DEPRECATION_WARNINGS
#include "TBCharacter.generated.h"

class UCameraComponent;
class USpringArmComponent;
class UStaticMeshComponent;
class UTBCharacterData;
class UTBCharacterMovementComponent;
class ATBShip;
class UTBInteractableComponent;
class UTBClimbPointComponent;
class UTBInventoryComponent;
class UTBVitalsComponent;
class UTBBuildComponent;
class UTBBodyAnimComponent;
class UTBBuildableData;
class UNiagaraSystem;
class USoundBase;

/**
 * The player on foot (Phase 2). Walks decks, later takes helms, swims and boards.
 * One camera on a spring arm from eye height: arm length 0 = first person, ThirdPersonArmLength = third person,
 * blended by ToggleView. The body (the skeletal Mesh, or the greybox BodyMesh + HeadMesh when no skeletal mesh is set,
 * all set in BP_TBCharacter) is hidden from its owner
 * in first person. Input arrives as commands from ATBShipPlayerController.
 */
UCLASS()
class TIDEBOUND_API ATBCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ATBCharacter(const FObjectInitializer& ObjectInitializer);

	virtual void Tick(float DeltaSeconds) override;

	// ---- Commands (from the player controller) ----

	/** X = right, Y = forward, relative to where the camera looks (yaw only). */
	UFUNCTION(BlueprintCallable, Category = "Character")
	void MoveInput(FVector2D Input);

	/** X = yaw, Y = pitch, in degrees. */
	UFUNCTION(BlueprintCallable, Category = "Character")
	void LookInput(FVector2D Input);

	UFUNCTION(BlueprintCallable, Category = "Character")
	void SetSprinting(bool bNewSprinting);

	/** Switch between first and third person (blended). */
	UFUNCTION(BlueprintCallable, Category = "Character|Camera")
	void ToggleView();

	UFUNCTION(BlueprintPure, Category = "Character|Camera")
	bool IsThirdPerson() const { return bThirdPerson; }

	/** Raise or lower the spyglass (Phase 3 spec 8; held on RMB / LT). Refused in build mode or while dead. Local view only. */
	UFUNCTION(BlueprintCallable, Category = "Character|Spyglass")
	void SetSpyglass(bool bRaise);

	UFUNCTION(BlueprintPure, Category = "Character|Spyglass")
	bool IsSpyglassRaised() const { return bSpyglass; }

	/** Fully zoomed in (sighting through the glass counts from here). */
	UFUNCTION(BlueprintPure, Category = "Character|Spyglass")
	bool IsSpyglassZoomed() const { return bSpyglass && SpyglassAlpha >= 0.95f; }

	/** 0 = no spyglass .. 1 = fully zoomed (for the HUD's glass mask). */
	float GetSpyglassAlpha() const { return SpyglassAlpha; }

	UTBCharacterMovementComponent* GetTBMovement() const;
	const UTBCharacterData* GetCharacterData() const { return CharacterData; }

	/** The ship whose deck the character is on (kept through short hops; LeaveShipGraceTime). Null on land or in the water. */
	UFUNCTION(BlueprintPure, Category = "Character")
	ATBShip* GetCurrentShip() const { return CurrentShip.Get(); }

	/**
	 * Authority: count as aboard Ship right away, before landing on its deck (spawning or teleporting onto a deck),
	 * so the hull's sweep ignores the character from the first frame. Undone after LeaveShipGraceTime if it never lands.
	 */
	void PlaceAboard(ATBShip* Ship);

	// ---- Interaction (spec 5) ----

	/** What the player is looking at and could use now (null if nothing). Picked each tick on the local player. */
	UFUNCTION(BlueprintPure, Category = "Character|Interaction")
	UTBInteractableComponent* GetInteractFocus() const { return InteractFocus.Get(); }

	/** Command: use the current focus now, whatever its hold time. Returns true if something happened. */
	UFUNCTION(BlueprintCallable, Category = "Character|Interaction")
	bool TryInteract();

	/**
	 * Command: the interact key went down. A tap interactable is used now; one with a hold time starts a hold that
	 * uses it once the time is up, and again each further hold time while the key stays down (gather on).
	 */
	UFUNCTION(BlueprintCallable, Category = "Character|Interaction")
	void BeginInteract();

	/** Command: the interact key came up. Cancels a hold. */
	UFUNCTION(BlueprintCallable, Category = "Character|Interaction")
	void EndInteract();

	/** Hold progress 0..1 for the HUD, or -1 when not holding. */
	UFUNCTION(BlueprintPure, Category = "Character|Interaction")
	float GetHoldProgress() const;

	/** Within reach (plus the network slack) to use Target: the server's check on what a client asks to use. */
	bool IsInReach(const UTBInteractableComponent* Target) const;

	// ---- Survival (Phase 3 spec 4.1) ----

	UFUNCTION(BlueprintPure, Category = "Character")
	UTBVitalsComponent* GetVitals() const { return Vitals; }

	/** Command: eat the best food carried. */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Client to server (Phase 4 T5): place a piece; the server checks the spot, range and cost again. */
	UFUNCTION(Server, Reliable)
	void ServerPlacePiece(UTBBuildableData* Buildable, FVector_NetQuantize10 Location, float Yaw);

	UFUNCTION(BlueprintCallable, Category = "Character|Survival")
	bool Eat();

	/** Command: drink the best drink carried. */
	UFUNCTION(BlueprintCallable, Category = "Character|Survival")
	bool Drink();

	UFUNCTION(BlueprintPure, Category = "Character|Survival")
	bool IsDead() const;

	/** Authority: where you respawn on land (T4: the lean-to). Null = the start beach. */
	UFUNCTION(BlueprintCallable, Category = "Character|Survival")
	void SetRespawnPoint(AActor* Point) { RespawnPoint = Point; }

	UFUNCTION(BlueprintPure, Category = "Character|Survival")
	AActor* GetRespawnPoint() const { return RespawnPoint.Get(); }

	/** Build mode (Phase 3 spec 5). */
	UFUNCTION(BlueprintPure, Category = "Character")
	UTBBuildComponent* GetBuild() const { return Build; }

	/** Authority: stand at the start beach (the prologue's wake-up), or the respawn point if one is set. False if neither exists. */
	UFUNCTION(BlueprintCallable, Category = "Character|Survival")
	bool WakeOnBeach();

	/** Authority: respawn now (on land if there is a respawn point or start beach, otherwise aboard the home ship). */
	UFUNCTION(BlueprintCallable, Category = "Character|Survival")
	void Respawn();

	/** Resources carried (Phase 3 spec 1.5). */
	UFUNCTION(BlueprintPure, Category = "Character")
	UTBInventoryComponent* GetInventory() const { return Inventory; }

	/** Eye position and look direction used for interaction (independent of the third-person camera). */
	void GetEyes(FVector& OutLocation, FVector& OutDirection) const;

	// ---- Helm (spec 5; driven by UTBHelmComponent) ----

	/** True while standing at a ship's wheel (the player then possesses the ship). */
	UFUNCTION(BlueprintPure, Category = "Character|Helm")
	bool IsAtHelm() const { return HelmShip.IsValid(); }

	/** The ship whose helm the player last held (respawn point, HUD in the water). */
	UFUNCTION(BlueprintPure, Category = "Character|Helm")
	ATBShip* GetHomeShip() const { return HomeShip.Get(); }

	/** Server: a disconnected player's body whose grace ran out (spec 8): drops a satchel with what it carried, then goes. */
	void LeaveWorld();

	/** Authority: park at the wheel. Teleports to Stand, stops moving and rides attached to the hull. */
	void EnterHelm(ATBShip* Ship, const FTransform& Stand);

	/** Authority: step away from the wheel onto Deck (if found) at Stand, upright, walking. */
	void ExitHelm(const FTransform& Stand, UPrimitiveComponent* Deck);

	/** Authority: put the character on Ship's deck by the wheel (stranded in the sea, or tb.TeleportAboard). */
	UFUNCTION(BlueprintCallable, Category = "Character")
	bool RespawnAboard(ATBShip* Ship);

	virtual void OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode = 0) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** On-foot tuning. BP_TBCharacter -> DA_Character_Player. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character")
	TObjectPtr<UTBCharacterData> CharacterData;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Camera")
	TObjectPtr<USpringArmComponent> CameraArm;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Camera")
	TObjectPtr<UCameraComponent> Camera;

	/** Greybox body (meshes set in the Blueprint). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character")
	TObjectPtr<UStaticMeshComponent> HeadMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character")
	TObjectPtr<UTBInventoryComponent> Inventory;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character")
	TObjectPtr<UTBVitalsComponent> Vitals;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character")
	TObjectPtr<UTBBuildComponent> Build;

	/** Animates the skeletal body (ACharacter's Mesh, set in the Blueprint). With no skeletal mesh set, the greybox shows. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character")
	TObjectPtr<UTBBodyAnimComponent> BodyAnim;

	/** Played where the character falls into the sea (BP_TBCharacter: NS_Splash, S_Splash). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character|Effects")
	TObjectPtr<UNiagaraSystem> SplashSystem;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character|Effects")
	TObjectPtr<USoundBase> SplashSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character|Effects", meta = (ClampMin = "0"))
	float SplashScale = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character|Effects", meta = (ClampMin = "0"))
	float SplashVolume = 0.7f;

private:
	void UpdateCamera(float DeltaSeconds);

	/** Authority: follow the movement base to find the current ship (spec 4.2). */
	void UpdateAboard(float DeltaSeconds);

	/** Authority: in the sea far from every ship for too long -> back aboard the home ship (spec 6). */
	void UpdateStranded(float DeltaSeconds);
	float StrandedTime = 0.f;
	void SetCurrentShip(ATBShip* NewShip);
	void DrawBaseDebug() const;

	/** Pick the interactable nearest the view ray within reach and in plain sight (tb.ShowInteract draws it). */
	void UpdateInteractFocus();

	UFUNCTION()
	void HandleDied(UTBVitalsComponent* DeadVitals);

	/** Authority: leave everything carried in a satchel where the character died (floating if at sea). */
	void DropSatchel();

	/** The land respawn spot (respawn point, else the start beach). False if there is none in this level. */
	bool FindLandRespawn(FVector& OutLocation, float& OutYaw) const;

	/** If InOutLocation (capsule centre) is under the sea or too near it, move it to dry ground inland of Point. */
	void FindDryGround(const AActor& Point, FVector& InOutLocation) const;

	/** Authority: stand at Location (a land respawn or stranded wake-up). */
	void PlaceOnLand(const FVector& Location, float Yaw);

	/** True if an island is within Distance (2D) of the character (the stranded clock waits). */
	bool IsNearIsland(float Distance) const;

	TWeakObjectPtr<AActor> RespawnPoint;
	FTimerHandle RespawnTimer;

	/** Advance a held interaction; cancel it if the focus moved off it or it can't be used. */
	void UpdateHold(float DeltaSeconds);

	/** Authority: start using Target (a tap uses it now; a hold starts the hold, timed here). */
	void BeginInteractOn(UTBInteractableComponent* Target);
	/** Authority: use Target now, if it can be used. */
	bool TryInteractWith(UTBInteractableComponent* Target);

	/** Client to server (Phase 4 T3): the player pressed E on Target. The server checks reach and runs it. */
	UFUNCTION(Server, Reliable)
	void ServerBeginInteract(UTBInteractableComponent* Target);

	/** Client to server: E released (or the hold was cancelled on the client). */
	UFUNCTION(Server, Reliable)
	void ServerEndInteract();

	/**
	 * Client to server: the player started climbing Net (the client predicts the climb; see UTBCharacterMovementComponent).
	 * The server checks the climb against its own and starts the same one; if it refuses, the next move's check corrects the client.
	 */
	UFUNCTION(Server, Reliable)
	void ServerStartClimb(UTBClimbPointComponent* Net, FVector_NetQuantize100 StartLocal, FVector_NetQuantize100 EndLocal);

	/** Client to server (Phase 4 T5): eat or drink the best food or drink carried. */
	UFUNCTION(Server, Reliable)
	void ServerEat();

	UFUNCTION(Server, Reliable)
	void ServerDrink();

	/** Client to server: the spyglass went up or down (others see it raised). */
	UFUNCTION(Server, Reliable)
	void ServerSetSpyglass(bool bRaise);

	/** Server to the owning client: you died (close the chart, drop the build ghost and the spyglass, stop moving). */
	UFUNCTION(Client, Reliable)
	void ClientDied();

	/** Server to the owning client: you are back (move again). */
	UFUNCTION(Client, Reliable)
	void ClientRespawned();

	TWeakObjectPtr<UTBInteractableComponent> InteractFocus;
	TWeakObjectPtr<UTBInteractableComponent> HoldTarget;
	float HoldElapsed = 0.f;
	float HoldDuration = 0.f;
	TWeakObjectPtr<ATBShip> CurrentShip;
	TWeakObjectPtr<ATBShip> HelmShip;
	TWeakObjectPtr<ATBShip> HomeShip;
	float OffShipTime = 0.f;

	bool bThirdPerson = false;

	/** Raised spyglass; sent to the other players (the owner has its own). */
	UPROPERTY(Replicated)
	bool bSpyglass = false;
	float SpyglassAlpha = 0.f;
	float ViewAlpha = 0.f; // 0 = first person, 1 = third person (linear; eased when applied)
	bool bBodyHidden = false;
};
