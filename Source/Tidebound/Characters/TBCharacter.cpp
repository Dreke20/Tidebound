#include "Characters/TBCharacter.h"
#include "Characters/TBCharacterData.h"
#include "Characters/TBCharacterMovementComponent.h"
#include "Characters/TBBodyAnimComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Ships/TBShip.h"
#include "Interaction/TBInteractableComponent.h"
#include "Interaction/TBInteractionSubsystem.h"
#include "Interaction/TBHelmComponent.h"
#include "Interaction/TBClimbPointComponent.h"
#include "Core/TBNetSettings.h"
#include "Core/TBShipPlayerController.h"
#include "Resources/TBInventoryComponent.h"
#include "Resources/TBResourceData.h"
#include "Resources/TBResourceNode.h"
#include "Resources/TBResourceNodeComponent.h"
#include "Survival/TBVitalsComponent.h"
#include "Building/TBBuildComponent.h"
#include "Building/TBCampPieces.h"
#include "World/TBIsland.h"
#include "World/TBWaterQuery.h"
#include "Camera/PlayerCameraManager.h"
#include "TimerManager.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
// UE 5.8's own Niagara headers trip C4996 (GetAssetRegistryTags overrides); not our code.
PRAGMA_DISABLE_DEPRECATION_WARNINGS
#include "NiagaraFunctionLibrary.h"
PRAGMA_ENABLE_DEPRECATION_WARNINGS
#include "HAL/IConsoleManager.h"
#include "Core/TBTestCommands.h"
#include "Net/UnrealNetwork.h"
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
	/** The player's character: their pawn on foot, or the helmsman of the ship they steer. */
	ATBCharacter* GetPlayerCharacter(const APlayerController& Player)
	{
		APawn* Pawn = Player.GetPawn();
		if (ATBCharacter* Character = Cast<ATBCharacter>(Pawn))
		{
			return Character;
		}
		const ATBShip* Ship = Cast<ATBShip>(Pawn);
		return Ship ? Ship->GetHelmsman() : nullptr;
	}

	/** tb.Give <resource> <count>: add (or, negative, remove) resources on the player's character. */
	void GiveCommand(APlayerController& Player, const TArray<FString>& Args)
	{
		ATBCharacter* Character = GetPlayerCharacter(Player);
		const UTBCharacterData* Data = Character ? Character->GetCharacterData() : nullptr;
		if (!Character || !Data || Args.Num() < 1)
		{
			UE_LOG(LogTidebound, Warning, TEXT("tb.Give <resource> [count]: needs a player character and a resource name."));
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

	/** tb.Vitals <hunger> <thirst> <warmth> [health]: set the player's vitals (negative = leave as is). */
	void VitalsCommand(APlayerController& Player, const TArray<FString>& Args)
	{
		ATBCharacter* Character = GetPlayerCharacter(Player);
		UTBVitalsComponent* Vitals = Character ? Character->GetVitals() : nullptr;
		if (!Vitals)
		{
			UE_LOG(LogTidebound, Warning, TEXT("tb.Vitals: no character."));
			return;
		}
		auto Arg = [&Args](int32 i) { return Args.IsValidIndex(i) ? FCString::Atof(*Args[i]) : -1.f; };
		Vitals->SetVitals(Arg(0), Arg(1), Arg(2), Arg(3));
		UE_LOG(LogTidebound, Log, TEXT("tb.Vitals: health %.0f hunger %.0f thirst %.0f warmth %.0f"), Vitals->GetHealth(), Vitals->GetHunger(), Vitals->GetThirst(), Vitals->GetWarmth());
	}

	TBTestCommands::FAutoRegister CmdVitals(
		TEXT("tb.Vitals"),
		TEXT("Test: tb.Vitals <hunger> <thirst> <warmth> [health]. Sets the player's vitals; a negative value leaves one as it is."),
		&VitalsCommand);

	TBTestCommands::FAutoRegister CmdGive(
		TEXT("tb.Give"),
		TEXT("Test: tb.Give <resource> [count]. Adds resources to the player (negative count removes). Names: Wood, Rope, Cloth, FoodRaw, FoodCooked, Water."),
		&GiveCommand);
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

	// The greybox body hangs off ACharacter's (empty) skeletal mesh component, not the capsule: the movement component smooths
	// that component for other players' characters between network updates (Phase 4 T3), so the body moves smoothly too.
	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(GetMesh());
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BodyMesh->SetCastShadow(true);

	HeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadMesh"));
	HeadMesh->SetupAttachment(GetMesh());
	HeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Inventory = CreateDefaultSubobject<UTBInventoryComponent>(TEXT("Inventory"));
	Inventory->bReplicateToOwnerOnly = true;
	Vitals = CreateDefaultSubobject<UTBVitalsComponent>(TEXT("Vitals"));
	Build = CreateDefaultSubobject<UTBBuildComponent>(TEXT("Build"));
	BodyAnim = CreateDefaultSubobject<UTBBodyAnimComponent>(TEXT("BodyAnim"));

	// The skeletal body is only drawn: the capsule is what collides and what shots hit.
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ATBCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ATBCharacter, bSpyglass, COND_SkipOwner);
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

	if (GetMesh()->GetSkeletalMeshAsset())
	{
		BodyMesh->SetHiddenInGame(true); // the skeletal body replaces the greybox
		HeadMesh->SetHiddenInGame(true);
	}

	Vitals->OnDied.AddDynamic(this, &ATBCharacter::HandleDied);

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
		if (HasAuthority())
		{
			UpdateHold(DeltaSeconds); // a remote player's hold is timed here, on the server
		}
		else
		{
			HoldTarget.Reset();
		}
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
	// bClientUpdating: replaying moves after a server correction, which can pass through the same change again; splash once.
	if (Move && Move->IsOverboard() && !bWasSwimming && !bClientUpdating)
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
	if (!Move || !Move->IsOverboard() || !CharacterData || IsDead())
	{
		StrandedTime = 0.f;
		return;
	}
	// Any afloat ship or any island within reach resets the clock (Phase 3: swimming out to the wreck is fine).
	const float MaxDistSq = FMath::Square(CharacterData->StrandedDistance);
	for (TActorIterator<ATBShip> It(GetWorld()); It; ++It)
	{
		if (It->IsAfloat() && FVector::DistSquared2D(It->GetActorLocation(), GetActorLocation()) < MaxDistSq)
		{
			StrandedTime = 0.f;
			return;
		}
	}
	if (IsNearIsland(CharacterData->StrandedDistance))
	{
		StrandedTime = 0.f;
		return;
	}
	StrandedTime += DeltaSeconds;
	if (StrandedTime < CharacterData->StrandedTime)
	{
		return;
	}

	// Phase 3 spec 1.7: wake up at the nearer of your land respawn (lean-to, else the start beach) and your home ship.
	ATBShip* Ship = HomeShip.Get();
	if (Ship && !Ship->IsAfloat())
	{
		Ship = nullptr; // sinking or waiting to respawn
	}
	FVector Land;
	float LandYaw = 0.f;
	const bool bHasLand = FindLandRespawn(Land, LandYaw);
	if (!Ship && !bHasLand)
	{
		if (HomeShip.IsValid())
		{
			return; // keep treading water until the home ship is back
		}
		// Never held a helm and no land: the nearest afloat ship will do.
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
	StrandedTime = 0.f;
	const bool bShipNearer = Ship && (!bHasLand || FVector::DistSquared(Ship->GetActorLocation(), GetActorLocation()) < FVector::DistSquared(Land, GetActorLocation()));
	UE_LOG(LogTidebound, Log, TEXT("%s: stranded"), *GetName());
	if (bShipNearer)
	{
		RespawnAboard(Ship);
	}
	else if (bHasLand)
	{
		PlaceOnLand(Land, LandYaw);
	}
}

bool ATBCharacter::IsNearIsland(float Distance) const
{
	const FVector2D Here(GetActorLocation());
	for (TActorIterator<ATBIsland> It(GetWorld()); It; ++It)
	{
		FVector Origin, Extent;
		It->GetActorBounds(/*bOnlyCollidingComponents*/ true, Origin, Extent);
		const FBox2D Box(FVector2D(Origin - Extent), FVector2D(Origin + Extent));
		if (Box.ComputeSquaredDistanceToPoint(Here) < FMath::Square(Distance))
		{
			return true;
		}
	}
	return false;
}

bool ATBCharacter::FindLandRespawn(FVector& OutLocation, float& OutYaw) const
{
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const AActor* Point = RespawnPoint.Get();
	if (const ATBLeanTo* Flooded = Cast<ATBLeanTo>(Point); Flooded && Flooded->IsFlooded())
	{
		UE_LOG(LogTidebound, Log, TEXT("%s: the lean-to %s is flooded; waking at the start beach instead"), *GetName(), *Flooded->GetName());
		Point = nullptr;
	}
	if (!Point && CharacterData && !CharacterData->StartBeachTag.IsNone())
	{
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			if (It->ActorHasTag(CharacterData->StartBeachTag))
			{
				Point = *It;
				break;
			}
		}
	}
	if (!Point)
	{
		return false;
	}
	// A lean-to gives its own spot under the roof (feet there).
	if (const ATBLeanTo* LeanTo = Cast<ATBLeanTo>(Point))
	{
		const FTransform Spot = LeanTo->GetRespawnTransform();
		OutLocation = Spot.GetLocation() + FVector(0.f, 0.f, HalfHeight + 5.f);
		OutYaw = Spot.Rotator().Yaw;
		return true;
	}
	// Otherwise on top of it (the beach log).
	FVector Origin, Extent;
	Point->GetActorBounds(/*bOnlyCollidingComponents*/ true, Origin, Extent);
	OutLocation = Origin + FVector(0.f, 0.f, Extent.Z + HalfHeight + 5.f);
	OutYaw = Point->GetActorRotation().Yaw;
	FindDryGround(*Point, OutLocation);
	return true;
}

void ATBCharacter::FindDryGround(const AActor& Point, FVector& InOutLocation) const
{
	if (!CharacterData)
	{
		return;
	}
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const UWaterBodyComponent* Ocean = TBWater::FindOceanBody(GetWorld());
	auto IsDry = [&](const FVector& Feet) { return Feet.Z - TBWater::SampleCalmHeight(Ocean, Feet, -1.e6f) >= CharacterData->RespawnMinAboveSea; };
	if (IsDry(InOutLocation - FVector(0.f, 0.f, HalfHeight + 5.f)))
	{
		return;
	}
	// The island under the spot: the one it rides, else the nearest.
	const ATBIsland* Island = nullptr;
	for (const AActor* Parent = &Point; Parent && !Island; Parent = Parent->GetAttachParentActor())
	{
		Island = Cast<ATBIsland>(Parent);
	}
	float BestSq = UE_BIG_NUMBER;
	for (TActorIterator<ATBIsland> It(GetWorld()); It && !Island; ++It)
	{
		const float DistSq = FVector::DistSquared2D(It->GetActorLocation(), InOutLocation);
		if (DistSq < BestSq)
		{
			BestSq = DistSq;
			Island = *It;
		}
	}
	if (!Island)
	{
		return;
	}
	// Walk from the spot toward the island's middle; the first ground on the island high enough is it.
	FVector Origin, Extent;
	Island->GetActorBounds(/*bOnlyCollidingComponents*/ true, Origin, Extent);
	const FVector2D From(InOutLocation), To(Island->GetActorLocation());
	const float Length = FVector2D::Distance(From, To);
	const int32 Steps = FMath::CeilToInt(Length / CharacterData->RespawnSearchStep);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TBDryGround), false, this);
	for (int32 i = 1; i <= Steps; ++i)
	{
		const FVector2D XY = FMath::Lerp(From, To, FMath::Min(1.f, static_cast<float>(i) / Steps));
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByChannel(Hit, FVector(XY, Origin.Z + Extent.Z + 100.f), FVector(XY, Origin.Z - Extent.Z), ECC_Visibility, Params))
		{
			continue;
		}
		const AActor* Ground = Hit.GetActor();
		const bool bOnIsland = Ground == Island || (Ground && Ground->GetAttachParentActor() == Island);
		if (bOnIsland && Hit.ImpactNormal.Z >= FMath::Cos(FMath::DegreesToRadians(CharacterData->RespawnMaxSlopeDeg)) && IsDry(Hit.ImpactPoint))
		{
			UE_LOG(LogTidebound, Log, TEXT("%s: %s is under the sea; waking %.0f m inland"), *GetName(), *Point.GetName(),
				FVector::Dist2D(InOutLocation, Hit.ImpactPoint) / 100.f);
			InOutLocation = Hit.ImpactPoint + FVector(0.f, 0.f, HalfHeight + 5.f);
			return;
		}
	}
	UE_LOG(LogTidebound, Warning, TEXT("%s: no dry ground on %s for the respawn"), *GetName(), *Island->GetName());
}

bool ATBCharacter::WakeOnBeach()
{
	FVector Land;
	float Yaw = 0.f;
	if (!HasAuthority() || !FindLandRespawn(Land, Yaw))
	{
		return false;
	}
	PlaceOnLand(Land, Yaw);
	return true;
}

void ATBCharacter::PlaceOnLand(const FVector& Location, float Yaw)
{
	if (!HasAuthority())
	{
		return;
	}
	SetCurrentShip(nullptr);
	GetCharacterMovement()->StopMovementImmediately();
	SetActorLocationAndRotation(Location, FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	if (Controller)
	{
		Controller->SetControlRotation(FRotator(0.f, Yaw, 0.f));
	}
	UE_LOG(LogTidebound, Log, TEXT("%s: wakes ashore at %s"), *GetName(), *Location.ToCompactString());
}

bool ATBCharacter::Eat()
{
	if (!HasAuthority())
	{
		ServerEat();
		return true; // the server decides
	}
	return Vitals && Vitals->Eat();
}

bool ATBCharacter::Drink()
{
	if (!HasAuthority())
	{
		ServerDrink();
		return true;
	}
	return Vitals && Vitals->Drink();
}

void ATBCharacter::ServerEat_Implementation()
{
	Eat();
}

void ATBCharacter::ServerDrink_Implementation()
{
	Drink();
}

void ATBCharacter::ServerPlacePiece_Implementation(UTBBuildableData* Buildable, FVector_NetQuantize10 Location, float Yaw)
{
	if (!IsDead() && Build)
	{
		Build->PlacePiece(Buildable, Location, Yaw); // checks the spot, range and cost again
	}
}

void ATBCharacter::ServerSetSpyglass_Implementation(bool bRaise)
{
	SetSpyglass(bRaise);
}

void ATBCharacter::ClientDied_Implementation()
{
	Build->CancelBuild();
	bSpyglass = false;
	HoldTarget.Reset();
	if (ATBShipPlayerController* PC = Cast<ATBShipPlayerController>(Controller))
	{
		PC->SetChartOpen(false); // dying with the chart open (at the helm) would leave it over the fade
	}
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
}

void ATBCharacter::ClientRespawned_Implementation()
{
	if (GetCharacterMovement()->MovementMode == MOVE_None)
	{
		GetCharacterMovement()->SetMovementMode(MOVE_Falling); // the server's correction puts us where it placed us
	}
}

bool ATBCharacter::IsDead() const
{
	return Vitals && Vitals->IsDead();
}

void ATBCharacter::HandleDied(UTBVitalsComponent* DeadVitals)
{
	if (!HasAuthority())
	{
		return;
	}
	Build->CancelBuild();
	if (ATBShip* Ship = HelmShip.Get())
	{
		if (UTBHelmComponent* Helm = Ship->GetHelm())
		{
			Helm->LeaveHelm(/*bBlendView*/ false); // the player is possessing the ship: give them the character back
		}
	}
	HoldTarget.Reset();
	bSpyglass = false;
	DropSatchel();
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	ClientDied(); // the owning player's side (runs here for a local player)

	const float Fade = CharacterData ? CharacterData->DeathFadeTime : 1.f;
	if (APlayerController* PC = Cast<APlayerController>(Controller))
	{
		PC->ClientSetCameraFade(true, FColor::Black, FVector2D(0.f, 1.f), Fade, /*bFadeAudio*/ false, /*bHoldWhenFinished*/ true);
	}
	GetWorldTimerManager().SetTimer(RespawnTimer, this, &ATBCharacter::Respawn, FMath::Max(Fade, CharacterData ? CharacterData->RespawnDelay : 2.5f), false);
}

void ATBCharacter::LeaveWorld()
{
	if (!HasAuthority())
	{
		return;
	}
	if (!IsDead())
	{
		DropSatchel();
	}
	Destroy();
}

void ATBCharacter::DropSatchel()
{
	if (!Inventory || Inventory->IsEmpty() || !CharacterData || !CharacterData->SatchelClass)
	{
		return;
	}
	const UTBCharacterMovementComponent* Move = GetTBMovement();
	const bool bAtSea = Move && Move->IsOverboard();
	FVector Where = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	if (bAtSea && Move)
	{
		Where.Z = Move->SampleWaterHeight(Where);
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ATBResourceNode* Satchel = GetWorld()->SpawnActor<ATBResourceNode>(CharacterData->SatchelClass, FTransform(FRotator(0.f, GetActorRotation().Yaw, 0.f), Where), Params);
	if (!Satchel || !Satchel->GetNode())
	{
		UE_LOG(LogTidebound, Warning, TEXT("%s: SatchelClass must be an ATBResourceNode; nothing dropped."), *GetName());
		if (Satchel)
		{
			Satchel->Destroy();
		}
		return;
	}
	Satchel->GetNode()->SetYield(Inventory->TakeAll());
	if (bAtSea)
	{
		Satchel->StartFloating();
	}
	else if (UPrimitiveComponent* Base = Cast<UPrimitiveComponent>(GetCharacterMovement()->GetMovementBaseObject()))
	{
		// Lies on the island or deck you died on, and rides it.
		Satchel->AttachToComponent(Base, FAttachmentTransformRules::KeepWorldTransform);
	}
	UE_LOG(LogTidebound, Log, TEXT("%s dropped a satchel at %s%s"), *GetName(), *Where.ToCompactString(), bAtSea ? TEXT(" (floating)") : TEXT(""));
}

void ATBCharacter::Respawn()
{
	if (!HasAuthority())
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(RespawnTimer);
	FVector Land;
	float Yaw = 0.f;
	bool bPlaced = false;
	if (FindLandRespawn(Land, Yaw))
	{
		PlaceOnLand(Land, Yaw);
		bPlaced = true;
	}
	else
	{
		ATBShip* Ship = HomeShip.Get();
		for (TActorIterator<ATBShip> It(GetWorld()); !Ship && It; ++It)
		{
			Ship = It->IsAfloat() ? *It : nullptr;
		}
		bPlaced = Ship && RespawnAboard(Ship);
	}
	if (!bPlaced)
	{
		GetCharacterMovement()->SetMovementMode(MOVE_Falling); // nowhere to go: get up where you fell
	}
	Vitals->ResetForRespawn();
	ClientRespawned();
	const float Fade = CharacterData ? CharacterData->DeathFadeTime : 1.f;
	if (APlayerController* PC = Cast<APlayerController>(Controller))
	{
		PC->ClientSetCameraFade(true, FColor::Black, FVector2D(1.f, 0.f), Fade);
	}
	UE_LOG(LogTidebound, Log, TEXT("%s respawned"), *GetName());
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
	if (!Subsystem || Build->IsBuilding()) // build mode: the ghost, not the focus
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
	return TryInteractWith(InteractFocus.Get());
}

bool ATBCharacter::TryInteractWith(UTBInteractableComponent* Target)
{
	const bool bDone = HasAuthority() && !IsDead() && Target && Target->CanInteract(this) && Target->Interact(this);
	UE_LOG(LogTidebound, Log, TEXT("%s interact: %s -> %s"), *GetName(),
		Target ? *FString::Printf(TEXT("%s.%s"), *GetNameSafe(Target->GetOwner()), *Target->GetName()) : TEXT("nothing"), bDone ? TEXT("done") : TEXT("refused"));
	return bDone;
}

bool ATBCharacter::IsInReach(const UTBInteractableComponent* Target) const
{
	if (!Target)
	{
		return false;
	}
	FVector Eye, Dir;
	GetEyes(Eye, Dir);
	const float Reach = (CharacterData ? CharacterData->InteractRange : 250.f) + Target->GetFocusRadius() + GetDefault<UTBNetSettings>()->InteractReachSlack;
	return FVector::DistSquared(Eye, Target->GetComponentLocation()) <= FMath::Square(Reach);
}

void ATBCharacter::BeginInteract()
{
	UTBInteractableComponent* Focus = InteractFocus.Get();
	if (!Focus || IsDead() || Build->IsBuilding())
	{
		return;
	}
	if (HasAuthority())
	{
		BeginInteractOn(Focus);
		return;
	}

	// Client. A climb is predicted here, at once, so the climber doesn't wait a round trip in the water; the server checks it.
	if (UTBClimbPointComponent* Net = Cast<UTBClimbPointComponent>(Focus))
	{
		UTBCharacterMovementComponent* Move = GetTBMovement();
		FVector StartLocal, EndLocal;
		UPrimitiveComponent* Deck = nullptr;
		if (Move && Net->GetShip() && Net->CanInteract(this) && Net->ComputeClimb(this, StartLocal, EndLocal, Deck))
		{
			// Send what is queued first: the server must start the climb between the same two moves as this client.
			Move->FlushServerMoves();
			const FVector_NetQuantize100 SentStart(StartLocal);
			const FVector_NetQuantize100 SentEnd(EndLocal);
			ServerStartClimb(Net, SentStart, SentEnd);
			Move->StartClimb(Net->GetShip(), SentStart, SentEnd, Deck);
		}
		return;
	}

	// Everything else is the server's to do. The hold is shown here meanwhile (the server times the real one).
	ServerBeginInteract(Focus);
	const float Hold = Focus->GetHoldTime(this);
	if (Hold > 0.f)
	{
		HoldTarget = Focus;
		HoldDuration = Hold;
		HoldElapsed = Hold * FMath::Clamp(Focus->GetHoldStartFraction(this), 0.f, 0.99f);
	}
}

void ATBCharacter::BeginInteractOn(UTBInteractableComponent* Target)
{
	if (!Target || IsDead() || Build->IsBuilding())
	{
		return;
	}
	const float Hold = Target->GetHoldTime(this);
	if (Hold <= 0.f)
	{
		TryInteractWith(Target);
		return;
	}
	HoldTarget = Target;
	HoldDuration = Hold;
	HoldElapsed = Hold * FMath::Clamp(Target->GetHoldStartFraction(this), 0.f, 0.99f); // kept progress (hauling an anchor)
}

void ATBCharacter::EndInteract()
{
	HoldTarget.Reset();
	if (!HasAuthority())
	{
		ServerEndInteract();
	}
}

void ATBCharacter::ServerBeginInteract_Implementation(UTBInteractableComponent* Target)
{
	if (!IsInReach(Target))
	{
		UE_LOG(LogTidebound, Log, TEXT("%s interact: %s out of reach"), *GetName(), *GetNameSafe(Target));
		return;
	}
	BeginInteractOn(Target);
}

void ATBCharacter::ServerEndInteract_Implementation()
{
	HoldTarget.Reset();
}

void ATBCharacter::ServerStartClimb_Implementation(UTBClimbPointComponent* Net, FVector_NetQuantize100 StartLocal, FVector_NetQuantize100 EndLocal)
{
	UTBCharacterMovementComponent* Move = GetTBMovement();
	FVector ServerStart, ServerEnd;
	UPrimitiveComponent* Deck = nullptr;
	const float Tolerance = GetDefault<UTBNetSettings>()->ClimbNetTolerance;
	if (!Net || !Move || IsDead() || !Net->CanInteract(this) || !IsInReach(Net) || !Net->ComputeClimb(this, ServerStart, ServerEnd, Deck)
		|| FVector::Dist(ServerStart, StartLocal) > Tolerance || FVector::Dist(ServerEnd, EndLocal) > Tolerance)
	{
		UE_LOG(LogTidebound, Log, TEXT("%s: climb at %s refused"), *GetName(), *GetNameSafe(Net));
		return;
	}
	// The client's own points, so both lift the climber along the same path in the hull's frame.
	if (Move->StartClimb(Net->GetShip(), StartLocal, EndLocal, Deck))
	{
		UE_LOG(LogTidebound, Log, TEXT("%s climbs aboard %s (%s)"), *GetName(), *GetNameSafe(Net->GetShip()), *Net->GetName());
		Net->OnInteracted.Broadcast(Net, this);
	}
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
	// Looking away (or, for a remote player on the server, walking out of reach) or it becoming unusable (emptied, someone
	// else took it) cancels the hold.
	const bool bStillOn = IsLocallyControlled() ? InteractFocus.Get() == Target : IsInReach(Target);
	if (!bStillOn || !Target->CanInteract(this))
	{
		HoldTarget.Reset();
		if (!HasAuthority())
		{
			ServerEndInteract();
		}
		return;
	}
	HoldElapsed += DeltaSeconds;
	if (HasAuthority())
	{
		Target->OnHoldProgress(this, FMath::Clamp(HoldElapsed / FMath::Max(HoldDuration, UE_KINDA_SMALL_NUMBER), 0.f, 1.f));
	}
	if (HoldElapsed < HoldDuration)
	{
		return;
	}
	if (HasAuthority())
	{
		TryInteractWith(Target); // a client only shows the hold; the server uses it
	}
	// Key still down: go again (gather on) if it can still be used; UpdateHold drops it next tick otherwise. A use that is
	// now a tap (an anchor just hauled in, which a tap would let go again) ends the hold instead.
	HoldDuration = Target->GetHoldTime(this);
	HoldElapsed = HoldDuration * FMath::Clamp(Target->GetHoldStartFraction(this), 0.f, 0.99f);
	if (HoldDuration <= 0.f)
	{
		HoldTarget.Reset();
	}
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

void ATBCharacter::SetSpyglass(bool bRaise)
{
	const bool bWas = bSpyglass;
	// The server doesn't know a remote player's build mode (the ghost is theirs), so only the owner checks it.
	bSpyglass = bRaise && !IsDead() && !(IsLocallyControlled() && Build && Build->IsBuilding());
	if (bSpyglass != bWas && IsLocallyControlled() && !HasAuthority())
	{
		ServerSetSpyglass(bSpyglass);
	}
}

void ATBCharacter::LookInput(FVector2D Input)
{
	// Through the spyglass the view turns slower, in step with the zoom.
	const float Zoom = CharacterData
		? FMath::Lerp(1.f, CharacterData->SpyglassFOV / FMath::Max(1.f, CharacterData->FieldOfView), FMath::InterpEaseInOut(0.f, 1.f, SpyglassAlpha, 2.f))
		: 1.f;
	const float Sensitivity = (CharacterData ? CharacterData->LookSensitivity : 1.f) * Zoom;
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
	// Spyglass: zoom the field of view, and look from the eyes while it is up.
	if (bSpyglass && (IsDead() || (Build && Build->IsBuilding())))
	{
		bSpyglass = false;
	}
	const float ZoomStep = DeltaSeconds / FMath::Max(0.01f, CharacterData->SpyglassZoomTime);
	SpyglassAlpha = FMath::Clamp(SpyglassAlpha + (bSpyglass ? ZoomStep : -ZoomStep), 0.f, 1.f);
	Camera->SetFieldOfView(FMath::Lerp(CharacterData->FieldOfView, CharacterData->SpyglassFOV, FMath::InterpEaseInOut(0.f, 1.f, SpyglassAlpha, 2.f)));

	const float Step = DeltaSeconds / FMath::Max(0.01f, CharacterData->ViewBlendTime);
	ViewAlpha = FMath::Clamp(ViewAlpha + (bThirdPerson && !bSpyglass ? Step : -Step), 0.f, 1.f);
	const float Blend = FMath::InterpEaseInOut(0.f, 1.f, ViewAlpha, 2.f);

	CameraArm->TargetArmLength = CharacterData->ThirdPersonArmLength * Blend;
	CameraArm->SocketOffset = CharacterData->ThirdPersonSocketOffset * Blend;

	const bool bHide = CameraArm->TargetArmLength < CharacterData->HideBodyArmLength;
	if (bHide != bBodyHidden)
	{
		bBodyHidden = bHide;
		GetMesh()->SetOwnerNoSee(bHide);
		BodyMesh->SetOwnerNoSee(bHide);
		HeadMesh->SetOwnerNoSee(bHide);
	}
}
