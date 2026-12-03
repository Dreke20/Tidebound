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
 * Aim / fire / repair bindings arrive with T11-T13.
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
};
