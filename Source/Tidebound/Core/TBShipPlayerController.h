#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "TBShipPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
struct FInputActionValue;
class ATBShip;
class UTBShipHUDWidget;
class UTBOnFootHUDWidget;
class UTBChartWidget;
class UTBPrologueWidget;
class UTBPvPHUDWidget;
class UTBFrontEndWidget;
class ATBCharacter;

/**
 * Translates Enhanced Input into commands on whatever the player possesses:
 * - a ship (IMC_Ship): StepSail, SetRudder, aim, fire, repair, camera orbit;
 * - the on-foot character (IMC_OnFoot, Phase 2): move, look, jump, sprint, view toggle.
 * The active mapping context follows possession. Assets are assigned in BP_ShipPlayerController.
 */
UCLASS()
class TIDEBOUND_API ATBShipPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ATBShipPlayerController();

	/** A test console command typed by this player, run on the server for them (TBTestCommands). Not in shipping builds. */
	UFUNCTION(Server, Reliable)
	void ServerTestCommand(FName Name, const TArray<FString>& Args);

	/** A line for this player's HUD ("They fly no colours", "Sam signs on as crew of your Sloop"). Shows for NoticeTime. */
	UFUNCTION(Client, Reliable)
	void ClientNotice(const FText& Text);

	/** The latest notice and the local world time it arrived (for the HUD). */
	const FText& GetNotice() const { return Notice; }
	double GetNoticeTime() const { return NoticeTime; }

	/** The other player the local character is looking at, within UTBPvPSettings::AddCrewRange (for the crew key). */
	ATBCharacter* FindLookedAtPlayer() const;

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	/** The player dropped out: their character stays in the world for the disconnect grace (ATBGameMode) instead of going. */
	virtual void PawnLeavingGame() override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> ShipMappingContext;

	/** Active while possessing the on-foot character. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|On Foot")
	TObjectPtr<UInputMappingContext> OnFootMappingContext;

	/** Axis2D: X = right, Y = forward (WASD, left stick). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|On Foot")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|On Foot")
	TObjectPtr<UInputAction> JumpAction;

	/** Hold to sprint (Left Shift, left stick click). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|On Foot")
	TObjectPtr<UInputAction> SprintAction;

	/** Use what the player looks at on foot; at the helm (T5), leave it (E, gamepad X / Square). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> InteractAction;

	/** Eat the best food carried (1, D-pad left). Phase 3. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|On Foot")
	TObjectPtr<UInputAction> EatAction;

	/** Drink the best drink carried (2, D-pad right). Phase 3. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|On Foot")
	TObjectPtr<UInputAction> DrinkAction;

	/** Open build mode / next piece / close after the last (B, D-pad up). Phase 3. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|Build")
	TObjectPtr<UInputAction> BuildAction;

	/** Axis1D, with a Pressed trigger: turn the ghost one step (mouse wheel, bumpers). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|Build")
	TObjectPtr<UInputAction> BuildRotateAction;

	/** Place the ghost's piece in build mode (LMB, right trigger). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|Build")
	TObjectPtr<UInputAction> PlaceAction;

	/** Leave build mode (RMB, B / Circle). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|Build")
	TObjectPtr<UInputAction> CancelAction;

	/** Hold to raise the spyglass on foot (RMB outside build mode, LT). Phase 3. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|On Foot")
	TObjectPtr<UInputAction> SpyglassAction;

	/** Open / close the chart (M, gamepad View); mapped in both IMC_OnFoot and IMC_Ship. Phase 3. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> ChartAction;

	/** First / third person (V, right stick click). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|On Foot")
	TObjectPtr<UInputAction> ToggleViewAction;

	/** Axis1D: -1 port .. +1 starboard (A / D, left stick X). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> RudderAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> SailUpAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> SailDownAction;

	/** Axis2D: camera orbit (mouse XY, right stick). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> LookAction;

	/** Hold to aim the broadside on the side the camera faces (right mouse, left trigger). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> AimAction;

	/** Axis1D: raise/lower the aimed side's guns while aiming (mouse Y, right stick Y). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> AimElevationAction;

	/** Fire the aimed side while aiming (left mouse, right trigger). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> FireAction;

	/** Hold to weigh the anchor from the helm (T, D-pad down), slower than at the bow or capstan. Phase 3. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> WeighAnchorAction;

	/** Plug the worst leak (R, gamepad Y / Triangle). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> RepairAction;

	/** Raise or lower your PvP flag (F1); mapped in both IMC_OnFoot and IMC_Ship. Phase 4 T6. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> FlagAction;

	/** Open or close the in-game menu: resume, leave, quit (Esc / gamepad Start). Phase 4 T7. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> MenuAction;

	/** Add the player you look at to your ship's crew, or take them off it (G). Phase 4 T6. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|On Foot")
	TObjectPtr<UInputAction> AddCrewAction;

	/** Looking at a player for the crew key: within this angle of the view's centre. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|On Foot", meta = (ClampMin = "0", ClampMax = "45", Units = "Degrees"))
	float AddCrewAimAngle = 10.f;

	/** Degrees of elevation per unit of mouse movement. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input", meta = (ClampMin = "0"))
	float AimElevationMouseSensitivity = 0.1f;

	/** Degrees per second of elevation change at full stick deflection. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input", meta = (ClampMin = "0"))
	float AimElevationGamepadRate = 8.f;

	/** Multiplier for gamepad look (stick values are rates, not mouse deltas). Degrees per second at full deflection. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input", meta = (ClampMin = "0"))
	float GamepadLookRate = 120.f;

	/** HUD created for the local player on BeginPlay. BP_ShipPlayerController sets WBP_ShipHUD. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HUD")
	TSubclassOf<UTBShipHUDWidget> HUDWidgetClass;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "HUD")
	TObjectPtr<UTBShipHUDWidget> HUDWidget;

	/** On-foot HUD (crosshair, interaction prompt). BP_ShipPlayerController sets WBP_OnFootHUD. Draws only while on foot. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HUD")
	TSubclassOf<UTBOnFootHUDWidget> OnFootHUDWidgetClass;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "HUD")
	TObjectPtr<UTBOnFootHUDWidget> OnFootHUDWidget;

	/** The chart (WBP_Chart), full screen over the running game while open. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HUD")
	TSubclassOf<UTBChartWidget> ChartWidgetClass;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "HUD")
	TObjectPtr<UTBChartWidget> ChartWidget;

	/** The prologue's objective line, messages and end card (WBP_Prologue); draws nothing outside the prologue. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HUD")
	TSubclassOf<UTBPrologueWidget> PrologueWidgetClass;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "HUD")
	TObjectPtr<UTBPrologueWidget> PrologueWidget;

	/** Flag pennant, nameplates and notices (Phase 4 T6), on foot and at the helm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HUD")
	TSubclassOf<UTBPvPHUDWidget> PvPHUDWidgetClass;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "HUD")
	TObjectPtr<UTBPvPHUDWidget> PvPHUDWidget;

	/** The in-game menu (the front-end plate in its in-game form). None = UTBFrontEndWidget. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HUD")
	TSubclassOf<UTBFrontEndWidget> MenuWidgetClass;

	UPROPERTY(Transient)
	TObjectPtr<UTBFrontEndWidget> MenuWidget;

public:
	/** Open or close the in-game menu (the game keeps running underneath: it's a shared world). */
	UFUNCTION(BlueprintCallable, Category = "Tidebound|UI")
	void ToggleMenu();

	/** Open or close the chart: shows the cursor for drawing a course; the game keeps running. */
	UFUNCTION(BlueprintCallable, Category = "HUD")
	void SetChartOpen(bool bOpen);

	UFUNCTION(BlueprintPure, Category = "HUD")
	bool IsChartOpen() const { return bChartOpen; }

protected:

private:
	ATBShip* GetShip() const;
	ATBCharacter* GetCharacter() const;

	/** Swap IMC_Ship / IMC_OnFoot to match the possessed pawn. */
	UFUNCTION()
	void HandlePossessedPawnChanged(APawn* PreviousPawn, APawn* NewPawn);
	void ApplyMappingContexts();

	void OnMove(const FInputActionValue& Value);
	void OnJumpStarted(const FInputActionValue& Value);
	void OnJumpCompleted(const FInputActionValue& Value);
	void OnSprintStarted(const FInputActionValue& Value);
	void OnSprintCompleted(const FInputActionValue& Value);
	void OnToggleView(const FInputActionValue& Value);
	void OnInteract(const FInputActionValue& Value);
	void OnInteractReleased(const FInputActionValue& Value);
	void OnEat(const FInputActionValue& Value);
	void OnDrink(const FInputActionValue& Value);
	void OnBuild(const FInputActionValue& Value);
	void OnBuildRotate(const FInputActionValue& Value);
	void OnPlace(const FInputActionValue& Value);
	void OnCancel(const FInputActionValue& Value);

	void OnRudder(const FInputActionValue& Value);
	void OnRudderReleased(const FInputActionValue& Value);
	void OnSailUp(const FInputActionValue& Value);
	void OnSailDown(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);
	void OnAimStarted(const FInputActionValue& Value);
	void OnAimCompleted(const FInputActionValue& Value);
	void OnAimElevation(const FInputActionValue& Value);
	void OnFire(const FInputActionValue& Value);
	void OnRepair(const FInputActionValue& Value);
	void OnWeighAnchor(const FInputActionValue& Value);
	void OnWeighAnchorReleased(const FInputActionValue& Value);
	void OnSpyglassStarted(const FInputActionValue& Value);
	void OnSpyglassCompleted(const FInputActionValue& Value);
	void OnChart(const FInputActionValue& Value);
	void OnFlag(const FInputActionValue& Value);
	void OnMenu(const FInputActionValue& Value);
	void OnAddCrew(const FInputActionValue& Value);

	FText Notice;
	double NoticeTime = -1.0e9;

	bool bChartOpen = false;
	/** RMB both leaves build mode and raises the spyglass: the press that left build mode doesn't also raise it. */
	bool bSpyglassBlockedUntilRelease = false;

	/** The rudder last sent to the server, so a held key sends only changes. */
	float LastSentRudder = 0.f;

	/** Below this change the rudder isn't sent again. */
	UPROPERTY(EditDefaultsOnly, Category = "Input|Net", meta = (ClampMin = "0"))
	float RudderSendThreshold = 0.02f;
};
