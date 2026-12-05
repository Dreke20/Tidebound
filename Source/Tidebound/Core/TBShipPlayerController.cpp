#include "Core/TBShipPlayerController.h"
#include "Core/TBGameMode.h"
#include "Ships/TBShip.h"
#include "Characters/TBCharacter.h"
#include "Ships/TBRudderComponent.h"
#include "Ships/TBSailComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "UI/TBShipHUDWidget.h"
#include "UI/TBOnFootHUDWidget.h"
#include "UI/TBChartWidget.h"
#include "UI/TBPrologueWidget.h"
#include "UI/TBPvPHUDWidget.h"
#include "UI/TBFrontEndWidget.h"
#include "Core/TBPlayerState.h"
#include "Core/TBPvPSettings.h"
#include "Core/TBPvP.h"
#include "EngineUtils.h"
#include "Interaction/TBHelmComponent.h"
#include "Building/TBBuildComponent.h"
#include "Interaction/TBAnchorComponent.h"
#include "Ships/TBShipData.h"
#include "Core/TBTestCommands.h"
#include "Tidebound.h"

ATBShipPlayerController::ATBShipPlayerController()
{
	bShowMouseCursor = false;
	HUDWidgetClass = UTBShipHUDWidget::StaticClass();
	OnFootHUDWidgetClass = UTBOnFootHUDWidget::StaticClass();
	ChartWidgetClass = UTBChartWidget::StaticClass();
	PrologueWidgetClass = UTBPrologueWidget::StaticClass();
	PvPHUDWidgetClass = UTBPvPHUDWidget::StaticClass();
}

void ATBShipPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!ShipMappingContext || !OnFootMappingContext)
	{
		UE_LOG(LogTidebound, Warning, TEXT("%s: ShipMappingContext / OnFootMappingContext not set - use BP_ShipPlayerController."), *GetName());
	}
	OnPossessedPawnChanged.AddUniqueDynamic(this, &ATBShipPlayerController::HandlePossessedPawnChanged);
	ApplyMappingContexts();

	SetInputMode(FInputModeGameOnly());

	if (IsLocalController() && HUDWidgetClass)
	{
		HUDWidget = CreateWidget<UTBShipHUDWidget>(this, HUDWidgetClass);
		if (HUDWidget)
		{
			HUDWidget->AddToViewport();
		}
		if (OnFootHUDWidgetClass)
		{
			OnFootHUDWidget = CreateWidget<UTBOnFootHUDWidget>(this, OnFootHUDWidgetClass);
			if (OnFootHUDWidget)
			{
				OnFootHUDWidget->SetInteractAction(InteractAction);
				OnFootHUDWidget->AddToViewport();
			}
		}
		if (ChartWidgetClass)
		{
			ChartWidget = CreateWidget<UTBChartWidget>(this, ChartWidgetClass);
			if (ChartWidget)
			{
				ChartWidget->AddToViewport(10); // above the HUDs; collapsed until opened
			}
		}
		if (PrologueWidgetClass)
		{
			PrologueWidget = CreateWidget<UTBPrologueWidget>(this, PrologueWidgetClass);
			if (PrologueWidget)
			{
				PrologueWidget->AddToViewport(5); // over the HUDs, under the chart
			}
		}
		if (PvPHUDWidgetClass)
		{
			PvPHUDWidget = CreateWidget<UTBPvPHUDWidget>(this, PvPHUDWidgetClass);
			if (PvPHUDWidget)
			{
				PvPHUDWidget->AddToViewport(1); // over the HUDs (nameplates under the prompts would be fine too)
			}
		}
	}
}

void ATBShipPlayerController::PawnLeavingGame()
{
	ATBGameMode* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode<ATBGameMode>() : nullptr;
	if (GameMode && GameMode->KeepAway(this))
	{
		return;
	}
	Super::PawnLeavingGame();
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
	if (WeighAnchorAction)
	{
		EIC->BindAction(WeighAnchorAction, ETriggerEvent::Started, this, &ATBShipPlayerController::OnWeighAnchor);
		EIC->BindAction(WeighAnchorAction, ETriggerEvent::Completed, this, &ATBShipPlayerController::OnWeighAnchorReleased);
		EIC->BindAction(WeighAnchorAction, ETriggerEvent::Canceled, this, &ATBShipPlayerController::OnWeighAnchorReleased);
	}

	// On foot. Only IMC_OnFoot maps these, so they never fire at the helm.
	if (MoveAction)
	{
		EIC->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ATBShipPlayerController::OnMove);
	}
	if (JumpAction)
	{
		EIC->BindAction(JumpAction, ETriggerEvent::Started, this, &ATBShipPlayerController::OnJumpStarted);
		EIC->BindAction(JumpAction, ETriggerEvent::Completed, this, &ATBShipPlayerController::OnJumpCompleted);
	}
	if (SprintAction)
	{
		EIC->BindAction(SprintAction, ETriggerEvent::Started, this, &ATBShipPlayerController::OnSprintStarted);
		EIC->BindAction(SprintAction, ETriggerEvent::Completed, this, &ATBShipPlayerController::OnSprintCompleted);
		EIC->BindAction(SprintAction, ETriggerEvent::Canceled, this, &ATBShipPlayerController::OnSprintCompleted);
	}
	if (EatAction)
	{
		EIC->BindAction(EatAction, ETriggerEvent::Started, this, &ATBShipPlayerController::OnEat);
	}
	if (DrinkAction)
	{
		EIC->BindAction(DrinkAction, ETriggerEvent::Started, this, &ATBShipPlayerController::OnDrink);
	}
	if (BuildAction)
	{
		EIC->BindAction(BuildAction, ETriggerEvent::Started, this, &ATBShipPlayerController::OnBuild);
	}
	if (BuildRotateAction)
	{
		EIC->BindAction(BuildRotateAction, ETriggerEvent::Triggered, this, &ATBShipPlayerController::OnBuildRotate);
	}
	if (PlaceAction)
	{
		EIC->BindAction(PlaceAction, ETriggerEvent::Started, this, &ATBShipPlayerController::OnPlace);
	}
	if (CancelAction)
	{
		EIC->BindAction(CancelAction, ETriggerEvent::Started, this, &ATBShipPlayerController::OnCancel);
	}
	if (SpyglassAction)
	{
		EIC->BindAction(SpyglassAction, ETriggerEvent::Started, this, &ATBShipPlayerController::OnSpyglassStarted);
		EIC->BindAction(SpyglassAction, ETriggerEvent::Completed, this, &ATBShipPlayerController::OnSpyglassCompleted);
		EIC->BindAction(SpyglassAction, ETriggerEvent::Canceled, this, &ATBShipPlayerController::OnSpyglassCompleted);
	}
	if (ChartAction)
	{
		EIC->BindAction(ChartAction, ETriggerEvent::Started, this, &ATBShipPlayerController::OnChart);
	}
	if (ToggleViewAction)
	{
		EIC->BindAction(ToggleViewAction, ETriggerEvent::Started, this, &ATBShipPlayerController::OnToggleView);
	}
	if (MenuAction)
	{
		EIC->BindAction(MenuAction, ETriggerEvent::Started, this, &ATBShipPlayerController::OnMenu);
	}
	if (FlagAction)
	{
		EIC->BindAction(FlagAction, ETriggerEvent::Started, this, &ATBShipPlayerController::OnFlag);
	}
	if (AddCrewAction)
	{
		EIC->BindAction(AddCrewAction, ETriggerEvent::Started, this, &ATBShipPlayerController::OnAddCrew);
	}
	if (InteractAction)
	{
		EIC->BindAction(InteractAction, ETriggerEvent::Started, this, &ATBShipPlayerController::OnInteract);
		EIC->BindAction(InteractAction, ETriggerEvent::Completed, this, &ATBShipPlayerController::OnInteractReleased);
		EIC->BindAction(InteractAction, ETriggerEvent::Canceled, this, &ATBShipPlayerController::OnInteractReleased);
	}
}

void ATBShipPlayerController::HandlePossessedPawnChanged(APawn* PreviousPawn, APawn* NewPawn)
{
	LastSentRudder = 0.f;
	ApplyMappingContexts();
}

void ATBShipPlayerController::ApplyMappingContexts()
{
	UEnhancedInputLocalPlayerSubsystem* Subsystem = IsLocalController() ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()) : nullptr;
	if (!Subsystem)
	{
		return;
	}
	const bool bOnFoot = GetCharacter() != nullptr;
	UInputMappingContext* Wanted = bOnFoot ? OnFootMappingContext.Get() : ShipMappingContext.Get();
	UInputMappingContext* Other = bOnFoot ? ShipMappingContext.Get() : OnFootMappingContext.Get();
	if (Other)
	{
		Subsystem->RemoveMappingContext(Other);
	}
	if (Wanted && !Subsystem->HasMappingContext(Wanted))
	{
		Subsystem->AddMappingContext(Wanted, 0);
	}
}

ATBCharacter* ATBShipPlayerController::GetCharacter() const
{
	return Cast<ATBCharacter>(GetPawn());
}

void ATBShipPlayerController::OnMove(const FInputActionValue& Value)
{
	if (ATBCharacter* Char = GetCharacter())
	{
		Char->MoveInput(Value.Get<FVector2D>());
	}
}

void ATBShipPlayerController::OnJumpStarted(const FInputActionValue& Value)
{
	if (ATBCharacter* Char = GetCharacter())
	{
		Char->Jump();
	}
}

void ATBShipPlayerController::OnJumpCompleted(const FInputActionValue& Value)
{
	if (ATBCharacter* Char = GetCharacter())
	{
		Char->StopJumping();
	}
}

void ATBShipPlayerController::OnSprintStarted(const FInputActionValue& Value)
{
	if (ATBCharacter* Char = GetCharacter())
	{
		Char->SetSprinting(true);
	}
}

void ATBShipPlayerController::OnSprintCompleted(const FInputActionValue& Value)
{
	if (ATBCharacter* Char = GetCharacter())
	{
		Char->SetSprinting(false);
	}
}

void ATBShipPlayerController::OnToggleView(const FInputActionValue& Value)
{
	if (ATBCharacter* Char = GetCharacter())
	{
		Char->ToggleView();
	}
}

void ATBShipPlayerController::OnInteract(const FInputActionValue& Value)
{
	if (ATBCharacter* Char = GetCharacter())
	{
		Char->BeginInteract(); // a tap uses it now; a hold interactable starts its hold
	}
	else if (ATBShip* Ship = GetShip())
	{
		// At the helm, E steps away from the wheel (IMC_Ship maps IA_Interact too). Helm commands go to the server.
		Ship->ServerLeaveHelm();
	}
}

void ATBShipPlayerController::OnMenu(const FInputActionValue& Value)
{
	ToggleMenu();
}

void ATBShipPlayerController::ToggleMenu()
{
	if (!IsLocalController())
	{
		return;
	}
	const bool bOpen = !(MenuWidget && MenuWidget->IsInViewport());
	if (bOpen)
	{
		if (bChartOpen)
		{
			SetChartOpen(false); // one cursor user at a time
		}
		if (!MenuWidget)
		{
			const TSubclassOf<UTBFrontEndWidget> WidgetClass = MenuWidgetClass ? MenuWidgetClass : TSubclassOf<UTBFrontEndWidget>(UTBFrontEndWidget::StaticClass());
			MenuWidget = CreateWidget<UTBFrontEndWidget>(this, WidgetClass);
			if (!MenuWidget)
			{
				return;
			}
			MenuWidget->bInGameMenu = true;
		}
		MenuWidget->AddToViewport(10);
		FInputModeGameAndUI Mode; // keys still reach the game, so the menu key closes it again
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		SetInputMode(Mode);
		SetShowMouseCursor(true);
	}
	else
	{
		MenuWidget->RemoveFromParent();
		SetInputMode(FInputModeGameOnly());
		SetShowMouseCursor(false);
	}
}

void ATBShipPlayerController::OnFlag(const FInputActionValue& Value)
{
	if (ATBPlayerState* State = GetPlayerState<ATBPlayerState>())
	{
		State->RequestToggleFlag();
	}
}

void ATBShipPlayerController::OnAddCrew(const FInputActionValue& Value)
{
	ATBPlayerState* State = GetPlayerState<ATBPlayerState>();
	const ATBCharacter* Target = FindLookedAtPlayer();
	if (ATBPlayerState* TargetPlayer = TBPvP::GetCharacterPlayer(Target); State && TargetPlayer)
	{
		State->RequestToggleCrew(TargetPlayer);
	}
}

ATBCharacter* ATBShipPlayerController::FindLookedAtPlayer() const
{
	const ATBCharacter* Me = GetCharacter();
	UWorld* World = GetWorld();
	if (!Me || !World)
	{
		return nullptr;
	}
	FVector Eye, Dir;
	Me->GetEyes(Eye, Dir);
	const float Range = GetDefault<UTBPvPSettings>()->AddCrewRange;
	const float MinCos = FMath::Cos(FMath::DegreesToRadians(AddCrewAimAngle));
	ATBCharacter* Best = nullptr;
	float BestCos = MinCos;
	for (TActorIterator<ATBCharacter> It(World); It; ++It)
	{
		ATBCharacter* Other = *It;
		if (Other == Me || !TBPvP::GetCharacterPlayer(Other))
		{
			continue;
		}
		const FVector To = Other->GetActorLocation() - Eye;
		const float Dist = To.Size();
		const float Cos = Dist > KINDA_SMALL_NUMBER ? FVector::DotProduct(To / Dist, Dir) : 1.f;
		if (Dist <= Range && Cos >= BestCos)
		{
			Best = Other;
			BestCos = Cos;
		}
	}
	return Best;
}

void ATBShipPlayerController::ClientNotice_Implementation(const FText& Text)
{
	Notice = Text;
	NoticeTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	UE_LOG(LogTidebound, Log, TEXT("%s notice: %s"), *GetName(), *Text.ToString());
}

void ATBShipPlayerController::OnEat(const FInputActionValue& Value)
{
	if (ATBCharacter* Char = GetCharacter())
	{
		Char->Eat();
	}
}

void ATBShipPlayerController::OnBuild(const FInputActionValue& Value)
{
	if (ATBCharacter* Char = GetCharacter())
	{
		Char->SetSpyglass(false);
		Char->GetBuild()->CycleBuildMode();
	}
}

void ATBShipPlayerController::OnBuildRotate(const FInputActionValue& Value)
{
	const float Steps = Value.Get<float>();
	ATBCharacter* Char = GetCharacter();
	if (Char && !FMath::IsNearlyZero(Steps))
	{
		Char->GetBuild()->RotateGhost(Steps);
	}
}

void ATBShipPlayerController::OnPlace(const FInputActionValue& Value)
{
	if (ATBCharacter* Char = GetCharacter())
	{
		Char->GetBuild()->ConfirmPlace();
	}
}

void ATBShipPlayerController::OnCancel(const FInputActionValue& Value)
{
	if (ATBCharacter* Char = GetCharacter())
	{
		if (Char->GetBuild()->IsBuilding())
		{
			bSpyglassBlockedUntilRelease = true; // the same RMB press raises the spyglass
		}
		Char->GetBuild()->CancelBuild();
	}
}

void ATBShipPlayerController::OnDrink(const FInputActionValue& Value)
{
	if (ATBCharacter* Char = GetCharacter())
	{
		Char->Drink();
	}
}

void ATBShipPlayerController::OnInteractReleased(const FInputActionValue& Value)
{
	if (ATBCharacter* Char = GetCharacter())
	{
		Char->EndInteract();
	}
}

ATBShip* ATBShipPlayerController::GetShip() const
{
	return Cast<ATBShip>(GetPawn());
}

void ATBShipPlayerController::OnRudder(const FInputActionValue& Value)
{
	const float NewRudder = Value.Get<float>();
	if (ATBShip* Ship = GetShip(); Ship && FMath::Abs(NewRudder - LastSentRudder) >= RudderSendThreshold)
	{
		LastSentRudder = NewRudder;
		Ship->ServerSetRudder(NewRudder);
	}
}

void ATBShipPlayerController::OnRudderReleased(const FInputActionValue& Value)
{
	if (ATBShip* Ship = GetShip())
	{
		LastSentRudder = 0.f;
		Ship->ServerSetRudder(0.f);
	}
}

void ATBShipPlayerController::OnSailUp(const FInputActionValue& Value)
{
	if (ATBShip* Ship = GetShip())
	{
		Ship->ServerStepSail(+1);
	}
}

void ATBShipPlayerController::OnSailDown(const FInputActionValue& Value)
{
	if (ATBShip* Ship = GetShip())
	{
		Ship->ServerStepSail(-1);
	}
}

void ATBShipPlayerController::OnLook(const FInputActionValue& Value)
{
	ATBShip* Ship = GetShip();
	ATBCharacter* Char = GetCharacter();
	if ((!Ship && !Char) || bChartOpen)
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

	if (Ship)
	{
		Ship->AddLookInput(Look);
	}
	else
	{
		Char->LookInput(Look);
	}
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
		Ship->RequestFireSide(Ship->GetAimSide());
	}
}

void ATBShipPlayerController::OnRepair(const FInputActionValue& Value)
{
	if (ATBShip* Ship = GetShip())
	{
		Ship->RequestRepairWorstLeak();
	}
}

void ATBShipPlayerController::OnWeighAnchor(const FInputActionValue& Value)
{
	// Held at the helm: the server weighs while it is held (ATBShip::Tick).
	if (ATBShip* Ship = GetShip(); Ship && Ship->IsAnchored())
	{
		Ship->ServerSetHelmWeighing(true);
	}
}

void ATBShipPlayerController::OnWeighAnchorReleased(const FInputActionValue& Value)
{
	if (ATBShip* Ship = GetShip())
	{
		Ship->ServerSetHelmWeighing(false);
	}
}

void ATBShipPlayerController::OnSpyglassStarted(const FInputActionValue& Value)
{
	ATBCharacter* Char = GetCharacter();
	if (Char && !bSpyglassBlockedUntilRelease && !bChartOpen && !Char->GetBuild()->IsBuilding())
	{
		Char->SetSpyglass(true);
	}
}

void ATBShipPlayerController::OnSpyglassCompleted(const FInputActionValue& Value)
{
	bSpyglassBlockedUntilRelease = false;
	if (ATBCharacter* Char = GetCharacter())
	{
		Char->SetSpyglass(false);
	}
}

void ATBShipPlayerController::OnChart(const FInputActionValue& Value)
{
	SetChartOpen(!bChartOpen);
}

void ATBShipPlayerController::SetChartOpen(bool bOpen)
{
	if (!ChartWidget || bOpen == bChartOpen)
	{
		return;
	}
	bChartOpen = bOpen;
	ChartWidget->ResetPending();
	ChartWidget->SetVisibility(bOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	for (UUserWidget* Hud : { static_cast<UUserWidget*>(HUDWidget.Get()), static_cast<UUserWidget*>(OnFootHUDWidget.Get()),
		static_cast<UUserWidget*>(PrologueWidget.Get()) })
	{
		if (Hud)
		{
			Hud->SetVisibility(bOpen ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		}
	}
	SetShowMouseCursor(bOpen);
	if (bOpen)
	{
		if (ATBCharacter* Char = GetCharacter())
		{
			Char->SetSpyglass(false);
		}
		// Keys still reach the game (M closes it, the ship keeps sailing); the mouse draws on the chart.
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		SetInputMode(Mode);
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
	}
}

void ATBShipPlayerController::ServerTestCommand_Implementation(FName Name, const TArray<FString>& Args)
{
#if !UE_BUILD_SHIPPING
	TBTestCommands::Run(*this, Name, Args);
#endif
}
