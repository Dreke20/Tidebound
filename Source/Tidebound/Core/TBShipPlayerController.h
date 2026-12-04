#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "TBShipPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
struct FInputActionValue;
class ATBShip;
class UTBShipHUDWidget;

/**
 * Translates Enhanced Input into ship component commands (StepSail, SetRudder, look).
 * Assets are assigned in BP_ShipPlayerController: IMC_Ship and the IA_ actions.
 */
UCLASS()
class TIDEBOUND_API ATBShipPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ATBShipPlayerController();

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> ShipMappingContext;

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

	/** Plug the worst leak (R, gamepad Y / Triangle). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> RepairAction;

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

private:
	ATBShip* GetShip() const;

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
};
