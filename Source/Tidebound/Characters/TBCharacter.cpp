#include "Characters/TBCharacter.h"
#include "Characters/TBCharacterData.h"
#include "Characters/TBCharacterMovementComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Ships/TBShip.h"
#include "Interaction/TBInteractableComponent.h"
#include "Interaction/TBInteractionSubsystem.h"
#include "Interaction/TBHelmComponent.h"
#include "Resources/TBInventoryComponent.h"
#include "Resources/TBResourceData.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
// UE 5.8's own Niagara headers trip C4996 (GetAssetRegistryTags overrides); not our code.
PRAGMA_DISABLE_DEPRECATION_WARNINGS
#include "NiagaraFunctionLibrary.h"
PRAGMA_ENABLE_DEPRECATION_WARNINGS
#include "HAL/IConsoleManager.h"
#include "Tidebound.h"

namespace TBCharacterDebug
{
	TAutoConsoleVariable<int32> CVarShowBase(
		TEXT("tb.ShowBase"),
		0,
		TEXT("1 = draw each on-foot character's movement base (line to the base component) and its current ship."),
		ECVF_Cheat);

	TAutoConsoleVariable<int32> CVarShowInteract(
		TEXT("tb.ShowInteract"),
		0,
		TEXT("1 = draw interactables near the player: green = focus, yellow = usable, red = not usable now. Shows the reach ray."),
		ECVF_Cheat);
}

namespace TBCharacterCommands
{
	/** tb.Give <resource> <count>: add (or, negative, remove) resources on the first player's character. */
	void GiveCommand(const TArray<FString>& Args, UWorld* World)
	{
		const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		ATBCharacter* Character = PC ? Cast<ATBCharacter>(PC->GetPawn()) : nullptr;
		const UTBCharacterData* Data = Character ? Character->GetCharacterData() : nullptr;
		if (!Character || !Data || Args.Num() < 1)
		{
			UE_LOG(LogTidebound, Warning, TEXT("tb.Give <resource> [count]: needs a player on foot and a resource name."));
			return;
		}
		const int32 Count = Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 1;
		for (UTBResourceData* Resource : Data->Resources)
		{
			// "Wood" matches DA_Res_Wood or the display name.
			if (Resource && (Resource->GetName().EndsWith(TEXT("_") + Args[0]) || Resource->GetName().Equals(Args[0], ESearchCase::IgnoreCase)
				|| Resource->GetDisplayNameOrName().ToString().Equals(Args[0], ESearchCase::IgnoreCase)))
			{
				UTBInventoryComponent* Inventory = Character->GetInventory();
				const bool bOk = Count >= 0 ? Inventory->Add(Resource, Count) == Count
					: Inventory->Remove(Resource, FMath::Min(-Count, Inventory->GetCount(Resource)));
				UE_LOG(LogTidebound, Log, TEXT("tb.Give %s %d -> %s, now %d"), *Resource->GetName(), Count, bOk ? TEXT("ok") : TEXT("refused"), Inventory->GetCount(Resource));
				return;
			}
		}
		UE_LOG(LogTidebound, Warning, TEXT("tb.Give: no resource '%s' in the character data's Resources list."), *Args[0]);
	}

	FAutoConsoleCommandWithWorldAndArgs CmdGive(
		TEXT("tb.Give"),
		TEXT("Test: tb.Give <resource> [count]. Adds resources to the player (negative count removes). Names: Wood, Rope, Cloth, FoodRaw, FoodCooked, Water."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GiveCommand),
		ECVF_Cheat);
}

ATBCharacter::ATBCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UTBCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;

	// Face where the player looks (first person); the camera pitches, the body only yaws.
	bUseControllerRotationYaw = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	GetCapsuleComponent()->InitCapsuleSize(35.f, 90.f);

	CameraArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
	CameraArm->SetupAttachment(GetCapsuleComponent());
	CameraArm->SetRelativeLocation(FVector(0.f, 0.f, 64.f)); // eye height; replaced from data at BeginPlay
	CameraArm->TargetArmLength = 0.f;
	CameraArm->bUsePawnControlRotation = true;
	CameraArm->bDoCollisionTest = true;
	CameraArm->bEnableCameraLag = false; // lag reads as the deck sliding under you

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraArm, USpringArmComponent::SocketName);
	Camera->bUsePawnControlRotation = false;

	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(GetCapsuleComponent());
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BodyMesh->SetCastShadow(true);

	HeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadMesh"));
	HeadMesh->SetupAttachment(GetCapsuleComponent());
	HeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Inventory = CreateDefaultSubobject<UTBInventoryComponent>(TEXT("Inventory"));
}

UTBCharacterMovementComponent* ATBCharacter::GetTBMovement() const
{
	return Cast<UTBCharacterMovementComponent>(GetCharacterMovement());
}

void ATBCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (!CharacterData)
	{
		UE_LOG(LogTidebound, Warning, TEXT("%s: no UTBCharacterData set (use BP_TBCharacter); using class defaults."), *GetName());
		CharacterData = NewObject<UTBCharacterData>(this);
	}
	if (UTBCharacterMovementComponent* Move = GetTBMovement())
	{
		Move->ApplyCharacterData(CharacterData);
	}
	CameraArm->SetRelativeLocation(FVector(0.f, 0.f, CharacterData->EyeHeight));
	CameraArm->SocketOffset = FVector::ZeroVector;
	Camera->SetFieldOfView(CharacterData->FieldOfView);

	bThirdPerson = CharacterData->bStartInThirdPerson;
	ViewAlpha = bThirdPerson ? 1.f : 0.f;
	bBodyHidden = false;
	UpdateCamera(0.f);
}

void ATBCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetCurrentShip(nullptr);
	Super::EndPlay(EndPlayReason);
}

void ATBCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority())
	{
		UpdateAboard(DeltaSeconds);
		UpdateStranded(DeltaSeconds);
	}
	UpdateCamera(DeltaSeconds);
	if (IsLocallyControlled())
	{
		UpdateInteractFocus();
		UpdateHold(DeltaSeconds);
	}
	else
	{
		InteractFocus.Reset();
		HoldTarget.Reset();
	}
#if ENABLE_DRAW_DEBUG
	if (TBCharacterDebug::CVarShowBase.GetValueOnGameThread() != 0)
	{
		DrawBaseDebug();
	}
#endif
}

void ATBCharacter::EnterHelm(ATBShip* Ship, const FTransform& Stand)
{
	if (!HasAuthority() || !Ship)
	{
		return;
	}
	SetSprinting(false);
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->StopMovementImmediately();
	Move->DisableMovement();
	SetActorLocationAndRotation(Stand.GetLocation(), Stand.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
	AttachToComponent(Ship->GetRootComponent(), FAttachmentTransformRules::KeepWorldTransform);
	HelmShip = Ship;
	HomeShip = Ship;
	PlaceAboard(Ship);
}

void ATBCharacter::ExitHelm(const FTransform& Stand, UPrimitiveComponent* Deck)
{
	if (!HasAuthority())
	{
		return;
	}
	ATBShip* Ship = HelmShip.Get();
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	HelmShip.Reset();
	SetActorLocationAndRotation(Stand.GetLocation(), FRotator(0.f, Stand.Rotator().Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (Deck)
	{
		// Standing on the deck from the first frame: walking and based, so the moving ship doesn't slide out from under us.
		Move->SetMovementMode(MOVE_Walking);
		FMovementBaseInterfaceData DeckBase{TObjectPtr<UObject>(Deck)};
		SetBase(&DeckBase);
	}
	else
	{
		Move->SetMovementMode(MOVE_Falling);
	}
	if (Ship)
	{
		PlaceAboard(Ship);
	}
}

void ATBCharacter::UpdateAboard(float DeltaSeconds)
{
	const UTBCharacterMovementComponent* Move = GetTBMovement();
	ATBShip* BaseShip = HelmShip.Get();
	if (!BaseShip && Move)
	{
		BaseShip = Move->GetClimbShip() ? Move->GetClimbShip() : Move->GetBaseShip();
	}
	if (BaseShip)
	{
		OffShipTime = 0.f;
		SetCurrentShip(BaseShip);
		return;
	}
	if (CurrentShip.IsValid())
	{
		OffShipTime += DeltaSeconds;
		const float Grace = CharacterData ? CharacterData->LeaveShipGraceTime : 0.5f;
		if (OffShipTime >= Grace)
		{
			SetCurrentShip(nullptr);
		}
	}
}

void ATBCharacter::OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PrevMovementMode, PreviousCustomMode);
	const UTBCharacterMovementComponent* Move = GetTBMovement();
	const bool bWasSwimming = PrevMovementMode == MOVE_Custom && PreviousCustomMode == static_cast<uint8>(ETBCustomMove::Swim);
	if (Move && Move->IsOverboard() && !bWasSwimming)
	{
		StrandedTime = 0.f;
		if (PrevMovementMode == MOVE_Walking)
		{
			UE_LOG(LogTidebound, Log, TEXT("%s: waded out of its depth"), *GetName()); // no splash for walking in
			return;
		}
		const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		const FVector At(Feet.X, Feet.Y, Move->SampleWaterHeight(Feet));
		if (SplashSystem)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, SplashSystem, At, FRotator::ZeroRotator, FVector(SplashScale), /*bAutoDestroy*/ true);
		}
		if (SplashSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, SplashSound, At, FRotator::ZeroRotator, SplashVolume);
		}
		UE_LOG(LogTidebound, Log, TEXT("%s: overboard at %s"), *GetName(), *At.ToCompactString());
	}
}

void ATBCharacter::UpdateStranded(float DeltaSeconds)
{
	const UTBCharacterMovementComponent* Move = GetTBMovement();
	if (!Move || !Move->IsOverboard() || !CharacterData)
	{
		StrandedTime = 0.f;
		return;
	}
	// Any afloat ship within reach resets the clock.
	const float MaxDistSq = FMath::Square(CharacterData->StrandedDistance);
	for (TActorIterator<ATBShip> It(GetWorld()); It; ++It)
	{
		if (It->IsAfloat() && FVector::DistSquared2D(It->GetActorLocation(), GetActorLocation()) < MaxDistSq)
		{
			StrandedTime = 0.f;
			return;
		}
	}
	StrandedTime += DeltaSeconds;
	ATBShip* Ship = HomeShip.Get();
	if (Ship && !Ship->IsAfloat())
	{
		return; // the home ship is sinking or waiting to respawn: keep treading water until it is back
	}
	if (StrandedTime >= CharacterData->StrandedTime)
	{
		StrandedTime = 0.f;
		if (!Ship)
		{
			// Never held a helm: the nearest afloat ship will do.
			double Best = TNumericLimits<double>::Max();
			for (TActorIterator<ATBShip> It(GetWorld()); It; ++It)
			{
				const double D = FVector::DistSquared(It->GetActorLocation(), GetActorLocation());
				if (It->IsAfloat() && D < Best)
				{
					Best = D;
					Ship = *It;
				}
			}
		}
		if (Ship)
		{
			UE_LOG(LogTidebound, Log, TEXT("%s: stranded"), *GetName());
			RespawnAboard(Ship);
		}
	}
}

bool ATBCharacter::RespawnAboard(ATBShip* Ship)
{
	UTBHelmComponent* Helm = Ship ? Ship->GetHelm() : nullptr;
	FTransform Stand;
	UPrimitiveComponent* Deck = nullptr;
	if (!HasAuthority() || !Helm || !Helm->GetStandTransform(GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), Stand, &Deck))
	{
		return false;
	}
	// Wake up by the wheel, standing on the deck.
	GetCharacterMovement()->StopMovementImmediately();
	SetActorLocationAndRotation(Stand.GetLocation(), FRotator(0.f, Stand.Rotator().Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	if (Deck)
	{
		FMovementBaseInterfaceData DeckBase{TObjectPtr<UObject>(Deck)};
		SetBase(&DeckBase);
	}
	PlaceAboard(Ship);
	if (Controller)
	{
		Controller->SetControlRotation(FRotator(0.f, Stand.Rotator().Yaw, 0.f));
	}
	UE_LOG(LogTidebound, Log, TEXT("%s: back aboard %s, by the wheel"), *GetName(), *Ship->GetName());
	return true;
}

void ATBCharacter::PlaceAboard(ATBShip* Ship)
{
	if (HasAuthority())
	{
		OffShipTime = 0.f;
		SetCurrentShip(Ship);
	}
}

void ATBCharacter::SetCurrentShip(ATBShip* NewShip)
{
	ATBShip* OldShip = CurrentShip.Get();
	if (OldShip == NewShip)
	{
		return;
	}
	if (OldShip)
	{
		OldShip->RemoveAboard(this);
	}
	CurrentShip = NewShip;
	if (NewShip)
	{
		NewShip->AddAboard(this);
	}
	UE_LOG(LogTidebound, Log, TEXT("%s: %s -> %s"), *GetName(), OldShip ? *OldShip->GetName() : TEXT("ashore"), NewShip ? *NewShip->GetName() : TEXT("ashore"));
}

void ATBCharacter::GetEyes(FVector& OutLocation, FVector& OutDirection) const
{
	OutLocation = CameraArm->GetComponentLocation(); // the arm pivots at eye height
	OutDirection = (Controller ? Controller->GetControlRotation() : GetActorRotation()).Vector();
}

void ATBCharacter::UpdateInteractFocus()
{
	UWorld* World = GetWorld();
	const UTBInteractionSubsystem* Subsystem = World ? World->GetSubsystem<UTBInteractionSubsystem>() : nullptr;
	const float Reach = CharacterData ? CharacterData->InteractRange : 250.f;
	if (!Subsystem)
	{
		InteractFocus.Reset();
		return;
	}
	FVector Eye, Dir;
	GetEyes(Eye, Dir);
#if ENABLE_DRAW_DEBUG
	const bool bDebug = TBCharacterDebug::CVarShowInteract.GetValueOnGameThread() != 0;
	if (bDebug)
	{
		DrawDebugLine(World, Eye + Dir * 20.f, Eye + Dir * Reach, FColor::White, false, -1.f, 0, 0.5f);
	}
#endif

	// Score by how far off the view ray each candidate is, as a share of its focus radius; nearest to the ray wins.
	UTBInteractableComponent* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	for (const TWeakObjectPtr<UTBInteractableComponent>& Weak : Subsystem->GetInteractables())
	{
		UTBInteractableComponent* It = Weak.Get();
		if (!It)
		{
			continue;
		}
		const FVector Point = It->GetComponentLocation();
		const FVector ToPoint = Point - Eye;
		const float Radius = It->GetFocusRadius();
		const float Along = FVector::DotProduct(ToPoint, Dir);
		if (Along < 0.f || ToPoint.SizeSquared() > FMath::Square(Reach + Radius))
		{
			continue;
		}
		const float OffRay = (ToPoint - Dir * Along).Size();
		const bool bUsable = It->CanInteract(this);
		bool bCandidate = bUsable && OffRay <= Radius;
		if (bCandidate)
		{
			// In plain sight: nothing other than the interactable's own actor in the way (it may be part of a mesh).
			FHitResult Hit;
			FCollisionQueryParams Query(SCENE_QUERY_STAT(TBInteractSight), false, this);
			if (World->LineTraceSingleByChannel(Hit, Eye, Point, ECC_Visibility, Query) && Hit.GetActor() != It->GetOwner()
				&& Hit.Distance < ToPoint.Size() - Radius)
			{
				bCandidate = false;
			}
		}
		const float Score = OffRay / Radius;
		if (bCandidate && Score < BestScore)
		{
			BestScore = Score;
			Best = It;
		}
#if ENABLE_DRAW_DEBUG
		if (bDebug)
		{
			DrawDebugSphere(World, Point, Radius, 12, bUsable ? FColor::Yellow : FColor::Red, false, -1.f, 0, 0.5f);
			DrawDebugString(World, Point, It->GetPrompt(this).ToString(), nullptr, FColor::White, 0.f, true);
		}
#endif
	}
	InteractFocus = Best;
#if ENABLE_DRAW_DEBUG
	if (bDebug && Best)
	{
		DrawDebugSphere(World, Best->GetComponentLocation(), Best->GetFocusRadius() + 2.f, 12, FColor::Green, false, -1.f, 0, 1.5f);
	}
#endif
}

bool ATBCharacter::TryInteract()
{
	UTBInteractableComponent* Focus = InteractFocus.Get();
	const bool bDone = HasAuthority() && Focus && Focus->CanInteract(this) && Focus->Interact(this);
	UE_LOG(LogTidebound, Log, TEXT("%s interact: %s -> %s"), *GetName(),
		Focus ? *FString::Printf(TEXT("%s.%s"), *GetNameSafe(Focus->GetOwner()), *Focus->GetName()) : TEXT("nothing"), bDone ? TEXT("done") : TEXT("refused"));
	return bDone;
}

void ATBCharacter::BeginInteract()
{
	UTBInteractableComponent* Focus = InteractFocus.Get();
	if (!Focus)
	{
		return;
	}
	const float Hold = Focus->GetHoldTime(this);
	if (Hold <= 0.f)
	{
		TryInteract();
		return;
	}
	HoldTarget = Focus;
	HoldElapsed = 0.f;
	HoldDuration = Hold;
}

void ATBCharacter::EndInteract()
{
	HoldTarget.Reset();
}

float ATBCharacter::GetHoldProgress() const
{
	return HoldTarget.IsValid() && HoldDuration > 0.f ? FMath::Clamp(HoldElapsed / HoldDuration, 0.f, 1.f) : -1.f;
}

void ATBCharacter::UpdateHold(float DeltaSeconds)
{
	UTBInteractableComponent* Target = HoldTarget.Get();
	if (!Target)
	{
		return;
	}
	// Looking away or it becoming unusable (emptied, someone else took it) cancels the hold.
	if (InteractFocus.Get() != Target || !Target->CanInteract(this))
	{
		HoldTarget.Reset();
		return;
	}
	HoldElapsed += DeltaSeconds;
	if (HoldElapsed < HoldDuration)
	{
		return;
	}
	TryInteract();
	// Key still down: go again (gather on) if it can still be used; UpdateHold drops it next tick otherwise.
	HoldElapsed = 0.f;
	HoldDuration = Target->GetHoldTime(this);
}

void ATBCharacter::DrawBaseDebug() const
{
#if ENABLE_DRAW_DEBUG
	const UWorld* World = GetWorld();
	const UPrimitiveComponent* Base = Cast<UPrimitiveComponent>(GetCharacterMovement()->GetMovementBaseObject());
	const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	if (Base)
	{
		DrawDebugLine(World, Feet, Base->GetComponentLocation(), FColor::Cyan, false, -1.f, 0, 2.f);
		DrawDebugPoint(World, Feet, 12.f, FColor::Cyan, false, -1.f);
	}
	const ATBShip* Ship = CurrentShip.Get();
	const FString Text = FString::Printf(TEXT("base: %s\nship: %s (%d aboard)\n%s"),
		Base ? *FString::Printf(TEXT("%s.%s"), *GetNameSafe(Base->GetOwner()), *Base->GetName()) : TEXT("none"),
		Ship ? *Ship->GetName() : TEXT("none"), Ship ? Ship->GetNumAboard() : 0,
		*UEnum::GetValueAsString(GetCharacterMovement()->MovementMode.GetValue()));
	DrawDebugString(World, GetActorLocation() + FVector(0.f, 0.f, 120.f), Text, nullptr, Ship ? FColor::Green : FColor::Orange, 0.f, true);
#endif
}

void ATBCharacter::MoveInput(FVector2D Input)
{
	if (!Controller || Input.IsNearlyZero())
	{
		return;
	}
	const FRotator YawOnly(0.f, Controller->GetControlRotation().Yaw, 0.f);
	AddMovementInput(YawOnly.RotateVector(FVector::ForwardVector), Input.Y);
	AddMovementInput(YawOnly.RotateVector(FVector::RightVector), Input.X);
}

void ATBCharacter::LookInput(FVector2D Input)
{
	const float Sensitivity = CharacterData ? CharacterData->LookSensitivity : 1.f;
	AddControllerYawInput(Input.X * Sensitivity);
	AddControllerPitchInput(-Input.Y * Sensitivity);
}

void ATBCharacter::SetSprinting(bool bNewSprinting)
{
	if (UTBCharacterMovementComponent* Move = GetTBMovement())
	{
		Move->SetSprinting(bNewSprinting);
	}
}

void ATBCharacter::ToggleView()
{
	bThirdPerson = !bThirdPerson;
}

void ATBCharacter::UpdateCamera(float DeltaSeconds)
{
	if (!CharacterData)
	{
		return;
	}
	const float Step = DeltaSeconds / FMath::Max(0.01f, CharacterData->ViewBlendTime);
	ViewAlpha = FMath::Clamp(ViewAlpha + (bThirdPerson ? Step : -Step), 0.f, 1.f);
	const float Blend = FMath::InterpEaseInOut(0.f, 1.f, ViewAlpha, 2.f);

	CameraArm->TargetArmLength = CharacterData->ThirdPersonArmLength * Blend;
	CameraArm->SocketOffset = CharacterData->ThirdPersonSocketOffset * Blend;

	const bool bHide = CameraArm->TargetArmLength < CharacterData->HideBodyArmLength;
	if (bHide != bBodyHidden)
	{
		bBodyHidden = bHide;
		BodyMesh->SetOwnerNoSee(bHide);
		HeadMesh->SetOwnerNoSee(bHide);
	}
}
