#include "Core/TBShipPlayerController.h"
#include "Ships/TBShip.h"
#include "Ships/TBRudderComponent.h"
#include "Ships/TBSailComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "UI/TBShipHUDWidget.h"
#include "Tidebound.h"

ATBShipPlayerController::ATBShipPlayerController()
{
	bShowMouseCursor = false;
	HUDWidgetClass = UTBShipHUDWidget::StaticClass();
}

void ATBShipPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		if (ShipMappingContext)
		{
			Subsystem->AddMappingContext(ShipMappingContext, 0);
		}
		else
		{
			UE_LOG(LogTidebound, Warning, TEXT("%s: ShipMappingContext not set - use BP_ShipPlayerController."), *GetName());
		}
	}

	SetInputMode(FInputModeGameOnly());

	if (IsLocalController() && HUDWidgetClass)
	{
		HUDWidget = CreateWidget<UTBShipHUDWidget>(this, HUDWidgetClass);
		if (HUDWidget)
		{
			HUDWidget->AddToViewport();
		}
	}
}

void ATBShipPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EIC)
	{
		UE_LOG(LogTidebound, Error, TEXT("Input component is not an UEnhancedInputComponent; check DefaultInput.ini."));
		return;
	}

	if (RudderAction)
	{
		EIC->BindAction(RudderAction, ETriggerEvent::Triggered, this, &ATBShipPlayerController::OnRudder);
		EIC->BindAction(RudderAction, ETriggerEvent::Completed, this, &ATBShipPlayerController::OnRudderReleased);
	}
	if (SailUpAction)
	{
		EIC->BindAction(SailUpAction, ETriggerEvent::Started, this, &ATBShipPlayerController::OnSailUp);
	}
	if (SailDownAction)
	{
		EIC->BindAction(SailDownAction, ETriggerEvent::Started, this, &ATBShipPlayerController::OnSailDown);
	}
	if (LookAction)
	{
		EIC->BindAction(LookAction, ETriggerEvent::Triggered, this, &ATBShipPlayerController::OnLook);
	}
	if (AimAction)
	{
		EIC->BindAction(AimAction, ETriggerEvent::Started, this, &ATBShipPlayerController::OnAimStarted);
		EIC->BindAction(AimAction, ETriggerEvent::Completed, this, &ATBShipPlayerController::OnAimCompleted);
		EIC->BindAction(AimAction, ETriggerEvent::Canceled, this, &ATBShipPlayerController::OnAimCompleted);
	}
	if (AimElevationAction)
	{
		EIC->BindAction(AimElevationAction, ETriggerEvent::Triggered, this, &ATBShipPlayerController::OnAimElevation);
	}
	if (FireAction)
	{
		EIC->BindAction(FireAction, ETriggerEvent::Started, this, &ATBShipPlayerController::OnFire);
	}
	if (RepairAction)
	{
		EIC->BindAction(RepairAction, ETriggerEvent::Started, this, &ATBShipPlayerController::OnRepair);
	}
}

ATBShip* ATBShipPlayerController::GetShip() const
{
	return Cast<ATBShip>(GetPawn());
}

void ATBShipPlayerController::OnRudder(const FInputActionValue& Value)
{
	if (ATBShip* Ship = GetShip())
	{
		Ship->GetRudder()->SetRudder(Value.Get<float>());
	}
}

void ATBShipPlayerController::OnRudderReleased(const FInputActionValue& Value)
{
	if (ATBShip* Ship = GetShip())
	{
		Ship->GetRudder()->SetRudder(0.f);
	}
}

void ATBShipPlayerController::OnSailUp(const FInputActionValue& Value)
{
	if (ATBShip* Ship = GetShip())
	{
		Ship->GetSails()->StepSail(+1);
	}
}

void ATBShipPlayerController::OnSailDown(const FInputActionValue& Value)
{
	if (ATBShip* Ship = GetShip())
	{
		Ship->GetSails()->StepSail(-1);
	}
}

void ATBShipPlayerController::OnLook(const FInputActionValue& Value)
{
	ATBShip* Ship = GetShip();
	if (!Ship)
	{
		return;
	}

	FVector2D Look = Value.Get<FVector2D>();

	// Gamepad sticks report a rate (-1..1) every frame; scale it by time. Mouse reports a per-frame delta.
	const bool bFromGamepad = GetInputAnalogKeyState(EKeys::Gamepad_RightX) != 0.f || GetInputAnalogKeyState(EKeys::Gamepad_RightY) != 0.f;
	if (bFromGamepad)
	{
		Look *= GamepadLookRate * GetWorld()->GetDeltaSeconds();
	}

	Ship->AddLookInput(Look);
}

void ATBShipPlayerController::OnAimStarted(const FInputActionValue& Value)
{
	if (ATBShip* Ship = GetShip())
	{
		Ship->SetAiming(true);
	}
}

void ATBShipPlayerController::OnAimCompleted(const FInputActionValue& Value)
{
	if (ATBShip* Ship = GetShip())
	{
		Ship->SetAiming(false);
	}
}

void ATBShipPlayerController::OnAimElevation(const FInputActionValue& Value)
{
	ATBShip* Ship = GetShip();
	if (!Ship || !Ship->IsAiming())
	{
		return;
	}

	// Same rate-vs-delta split as look: sticks report a rate, the mouse a per-frame delta.
	const bool bFromGamepad = GetInputAnalogKeyState(EKeys::Gamepad_RightY) != 0.f;
	const float Delta = Value.Get<float>() * (bFromGamepad ? AimElevationGamepadRate * GetWorld()->GetDeltaSeconds() : AimElevationMouseSensitivity);
	if (UTBBroadsideComponent* Broadside = Ship->GetAimedBroadside())
	{
		Broadside->AdjustElevation(Delta);
	}
}

void ATBShipPlayerController::OnFire(const FInputActionValue& Value)
{
	ATBShip* Ship = GetShip();
	if (Ship && Ship->IsAiming())
	{
		Ship->FireSide(Ship->GetAimSide());
	}
}

void ATBShipPlayerController::OnRepair(const FInputActionValue& Value)
{
	if (ATBShip* Ship = GetShip())
	{
		Ship->RepairWorstLeak();
	}
}
