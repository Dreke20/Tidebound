#include "Ships/TBShip.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Ships/TBShipMovementComponent.h"
#include "Ships/TBSailComponent.h"
#include "Ships/TBRudderComponent.h"
#include "Ships/TBShipEffectsComponent.h"
#include "Ships/TBHullComponent.h"
#include "Ships/TBShipData.h"
#include "Interaction/TBHelmComponent.h"
#include "Interaction/TBClimbPointComponent.h"
#include "Interaction/TBGrappleComponent.h"
#include "Interaction/TBAnchorComponent.h"
#include "Ships/TBShipLashComponent.h"
#include "Characters/TBCharacter.h"
#include "World/TBIsland.h"
#include "AI/TBShipAIController.h"
#include "Engine/World.h"
#include "Ships/TBRudderComponent.h"
#include "Core/TBNetSettings.h"
#include "Core/TBPlayerState.h"
#include "Core/TBPvP.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "Tidebound.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/SpringArmComponent.h"

ATBShip::ATBShip()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics; // camera after the ship has moved

	HullMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HullMesh"));
	HullMesh->SetSimulatePhysics(false); // kinematic ships only - see CLAUDE.md
	HullMesh->SetCollisionProfileName(UCollisionProfile::Pawn_ProfileName);
	SetRootComponent(HullMesh);

	ShipMovement = CreateDefaultSubobject<UTBShipMovementComponent>(TEXT("ShipMovement"));
	ShipMovement->SetUpdatedComponent(HullMesh);

	Sails = CreateDefaultSubobject<UTBSailComponent>(TEXT("Sails"));
	Rudder = CreateDefaultSubobject<UTBRudderComponent>(TEXT("Rudder"));
	Effects = CreateDefaultSubobject<UTBShipEffectsComponent>(TEXT("Effects"));
	Hull = CreateDefaultSubobject<UTBHullComponent>(TEXT("Hull"));

	PortBroadside = CreateDefaultSubobject<UTBBroadsideComponent>(TEXT("PortBroadside"));
	PortBroadside->SetupAttachment(HullMesh);
	PortBroadside->Side = ETBBroadsideSide::Port;

	StarboardBroadside = CreateDefaultSubobject<UTBBroadsideComponent>(TEXT("StarboardBroadside"));
	StarboardBroadside->SetupAttachment(HullMesh);
	StarboardBroadside->Side = ETBBroadsideSide::Starboard;

	Helm = CreateDefaultSubobject<UTBHelmComponent>(TEXT("Helm"));
	Helm->SetupAttachment(HullMesh);

	Anchor = CreateDefaultSubobject<UTBAnchorComponent>(TEXT("Anchor"));
	Anchor->SetupAttachment(HullMesh);

	// Boarding nets, one each side under the gangway, forward of the mast (hull-local; each ship Blueprint can move them).
	ClimbPort = CreateDefaultSubobject<UTBClimbPointComponent>(TEXT("ClimbPort"));
	ClimbPort->SetupAttachment(HullMesh);
	ClimbPort->SetRelativeLocation(FVector(230.0, -185.0, 60.0));
	ClimbPort->DeckPoint = FVector2D(230.0, -120.0);
	ClimbStarboard = CreateDefaultSubobject<UTBClimbPointComponent>(TEXT("ClimbStarboard"));
	ClimbStarboard->SetupAttachment(HullMesh);
	ClimbStarboard->SetRelativeLocation(FVector(230.0, 185.0, 60.0));
	ClimbStarboard->DeckPoint = FVector2D(230.0, 120.0);

	// Grapple points on the rail posts at the aft end of each gangway (the sloop's; BP_Ship_Target moves them).
	GrapplePort = CreateDefaultSubobject<UTBGrappleComponent>(TEXT("GrapplePort"));
	GrapplePort->SetupAttachment(HullMesh);
	GrapplePort->Side = ETBBroadsideSide::Port;
	GrapplePort->SetRelativeLocation(FVector(118.0, -195.0, 298.0));
	GrappleStarboard = CreateDefaultSubobject<UTBGrappleComponent>(TEXT("GrappleStarboard"));
	GrappleStarboard->SetupAttachment(HullMesh);
	GrappleStarboard->Side = ETBBroadsideSide::Starboard;
	GrappleStarboard->SetRelativeLocation(FVector(118.0, 195.0, 298.0));

	Lash = CreateDefaultSubobject<UTBShipLashComponent>(TEXT("Lash"));

	Pennant = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pennant"));
	Pennant->SetupAttachment(HullMesh);
	Pennant->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Pennant->SetCanEverAffectNavigation(false);
	Pennant->SetCastShadow(false);

	CameraArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
	CameraArm->SetupAttachment(HullMesh);
	CameraArm->SetUsingAbsoluteRotation(true); // steady horizon: rotation is set in UpdateChaseCamera
	CameraArm->TargetArmLength = ChaseArmLength;
	CameraArm->TargetOffset = FVector(0.f, 0.f, ChaseTargetHeight); // set every tick in UpdateChaseCamera
	CameraArm->bUsePawnControlRotation = false;
	CameraArm->bInheritPitch = false;
	CameraArm->bInheritYaw = false;
	CameraArm->bInheritRoll = false;
	CameraArm->bEnableCameraLag = true;
	CameraArm->CameraLagSpeed = ChaseCameraLagSpeed;
	CameraArm->bDoCollisionTest = true;

	ChaseCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ChaseCamera"));
	ChaseCamera->SetupAttachment(CameraArm, USpringArmComponent::SocketName);
	ChaseCamera->bUsePawnControlRotation = false;
	ChaseCamera->SetFieldOfView(BaseFOV);

	LookPitch = DefaultLookPitch;
	ChaseArmCurrent = ChaseArmLength;
	ChaseFOVCurrent = BaseFOV;

	AutoPossessPlayer = EAutoReceiveInput::Disabled;

	// Network (Phase 4 spec 3): the movement component sends its own compact state and clients smooth it, so the engine's
	// movement replication is off.
	SetReplicatingMovement(false);
}

bool ATBShip::IsHelmCommandAllowed() const
{
	return HasAuthority() && IsAfloat() && GetController() && GetController()->IsPlayerController();
}

void ATBShip::ServerSetRudder_Implementation(float NewRudder)
{
	if (IsHelmCommandAllowed() && Rudder)
	{
		Rudder->SetRudder(FMath::Clamp(NewRudder, -1.f, 1.f));
	}
}

void ATBShip::ServerStepSail_Implementation(int8 Dir)
{
	if (IsHelmCommandAllowed() && Sails)
	{
		Sails->StepSail(FMath::Sign(Dir));
	}
}

void ATBShip::ServerSetHelmWeighing_Implementation(bool bWeighing)
{
	bHelmWeighing = bWeighing && IsHelmCommandAllowed();
}

void ATBShip::ServerLeaveHelm_Implementation()
{
	if (HasAuthority() && Helm && GetController() && GetController()->IsPlayerController())
	{
		Helm->LeaveHelm();
	}
}

void ATBShip::ServerFireSide_Implementation(ETBBroadsideSide InSide, float ElevationDeg)
{
	UTBBroadsideComponent* Broadside = GetBroadside(InSide);
	if (IsHelmCommandAllowed() && Broadside && Broadside->IsLoaded())
	{
		Broadside->SetElevation(ElevationDeg); // clamped to the ship's range
		FireSide(InSide);
	}
}

void ATBShip::ServerRepairWorstLeak_Implementation()
{
	if (IsHelmCommandAllowed())
	{
		RepairWorstLeak();
	}
}

void ATBShip::RequestFireSide(ETBBroadsideSide InSide)
{
	if (HasAuthority())
	{
		FireSide(InSide);
	}
	else if (const UTBBroadsideComponent* Broadside = GetBroadside(InSide); Broadside && Broadside->HasGuns() && IsAfloat())
	{
		ServerFireSide(InSide, Broadside->GetElevation());
	}
}

void ATBShip::RequestRepairWorstLeak()
{
	if (HasAuthority())
	{
		RepairWorstLeak();
	}
	else
	{
		ServerRepairWorstLeak();
	}
}

void ATBShip::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		const UTBNetSettings* Net = GetDefault<UTBNetSettings>();
		SetNetUpdateFrequency(Net->ShipNetSendRate);
		SetNetCullDistanceSquared(FMath::Square(Net->ShipNetCullDistance));
	}
	if (Hull)
	{
		Hull->OnRespawned.AddUniqueDynamic(this, &ATBShip::HandleHullRespawned);
		Hull->OnSinkingStarted.AddUniqueDynamic(this, &ATBShip::HandleSinkingStarted);
	}
	if (ShipMovement)
	{
		ShipMovement->OnShipCollision.AddUniqueDynamic(this, &ATBShip::HandleShipCollision);
	}
}

void ATBShip::HandleShipCollision(const FHitResult& Hit, float ImpactSpeed)
{
	const UTBShipData* Data = GetShipData();
	if (!HasAuthority() || !Hull || !Data || Data->GroundingDamagePerSpeed <= 0.f || !Cast<ATBIsland>(Hit.GetActor()))
	{
		return;
	}
	const float Over = ImpactSpeed - Data->GroundingDamageMinSpeed;
	const float Now = GetWorld()->GetTimeSeconds();
	if (Over <= 0.f || Now - LastGroundingDamageTime < Data->GroundingDamageCooldown)
	{
		return;
	}
	LastGroundingDamageTime = Now;
	const float Damage = Over * Data->GroundingDamagePerSpeed;
	UE_LOG(LogTidebound, Log, TEXT("%s ran aground on %s at %.1f m/s: %.0f hull damage"), *GetName(), *Hit.GetActor()->GetName(), ImpactSpeed, Damage);
	Hull->ApplyHit(Hit.ImpactPoint, Hit.ImpactNormal, Damage, /*bCanLeak*/ Damage >= Data->GroundingLeakMinDamage);
}

void ATBShip::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATBShip, Helmsman);
	DOREPLIFETIME(ATBShip, OwnerPlayer);
	DOREPLIFETIME(ATBShip, Crew);
	DOREPLIFETIME(ATBShip, bAISailed);
}

void ATBShip::SetHelmsman(ATBCharacter* NewHelmsman)
{
	if (HasAuthority())
	{
		Helmsman = NewHelmsman;
		ForceNetUpdate();
	}
}

void ATBShip::YieldController()
{
	AController* Current = GetController();
	if (!HasAuthority() || !Current || Current->IsPlayerController())
	{
		return;
	}
	if (const ATBShipAIController* AI = Cast<ATBShipAIController>(Current); AI && AI->IsStruck())
	{
		// Spec 7.3: the struck ship is taken. Its AI goes for good, so a respawn doesn't hand the ship back.
		Current->UnPossess();
		Current->Destroy();
		YieldedController.Reset();
		UE_LOG(LogTidebound, Log, TEXT("%s is taken: %s removed"), *GetName(), *GetNameSafe(AI));
		return;
	}
	YieldedController = Current;
	Current->UnPossess();
	UE_LOG(LogTidebound, Log, TEXT("%s: %s yields the helm"), *GetName(), *Current->GetName());
}

void ATBShip::HandleSinkingStarted(UTBHullComponent* InHull)
{
	// Spec 7.2: a sinking ship's lines are cut.
	if (HasAuthority() && Lash && Lash->IsLashed())
	{
		Lash->CutLines(TEXT("sinking"));
	}
	// Spec 6: whoever holds the helm of a sinking ship is put back on foot, on its deck.
	if (HasAuthority() && Helmsman.IsValid() && Helm)
	{
		Helm->LeaveHelm();
	}
}

void ATBShip::HandleHullRespawned(UTBHullComponent* InHull)
{
	if (HasAuthority() && Anchor)
	{
		Anchor->StowAnchor(); // a respawned ship comes back with its anchor up
	}
	// The AI that stepped aside takes its ship back when it respawns, unless a player holds the helm.
	AController* Yielded = YieldedController.Get();
	if (HasAuthority() && Yielded && !GetController() && !Helmsman.IsValid() && !Yielded->GetPawn())
	{
		Yielded->Possess(this);
		YieldedController.Reset();
		SetOwnerPlayer(nullptr); // the AI's again
	}
}

bool ATBShip::FindDeckPoint(const FVector& WorldPoint, float HalfHeight, FVector& OutLocation, UPrimitiveComponent** OutBase) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	FCollisionQueryParams Query(SCENE_QUERY_STAT(TBDeckPoint), /*bTraceComplex*/ false);
	TArray<FHitResult> Hits;
	World->LineTraceMultiByChannel(Hits, WorldPoint + FVector(0.0, 0.0, 2000.0), WorldPoint - FVector(0.0, 0.0, 1000.0), ECC_Visibility, Query);
	for (const FHitResult& Hit : Hits)
	{
		if (Hit.GetActor() == this)
		{
			OutLocation = Hit.ImpactPoint + FVector(0.0, 0.0, HalfHeight + 2.0);
			if (OutBase)
			{
				*OutBase = Hit.GetComponent();
			}
			return true;
		}
	}
	return false;
}

void ATBShip::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	LookYawOffset = 0.f;
	LookPitch = DefaultLookPitch;
	ChaseArmCurrent = ChaseArmLength;
	ChaseFOVCurrent = BaseFOV;
	bAiming = false;
	AimAlpha = 0.f;
	if (HasAuthority())
	{
		bAISailed = NewController && !NewController->IsPlayerController();
		ForceNetUpdate();
	}
}

void ATBShip::UnPossessed()
{
	Super::UnPossessed();
	if (HasAuthority())
	{
		bAISailed = false;
		ForceNetUpdate();
	}
}

// ---- Owner and crew ----

bool ATBShip::IsCrew(const ATBPlayerState* Player) const
{
	return Player && Crew.Contains(Player);
}

bool ATBShip::IsOwnerOrCrew(const ATBPlayerState* Player) const
{
	return Player && (OwnerPlayer == Player || Crew.Contains(Player));
}

void ATBShip::SetOwnerPlayer(ATBPlayerState* NewOwner)
{
	if (!HasAuthority() || OwnerPlayer == NewOwner)
	{
		return;
	}
	UE_LOG(LogTidebound, Log, TEXT("%s: owner %s -> %s"), *GetName(), OwnerPlayer ? *OwnerPlayer->GetPlayerName() : TEXT("nobody"),
		NewOwner ? *NewOwner->GetPlayerName() : TEXT("nobody"));
	OwnerPlayer = NewOwner;
	Crew.Reset();
	ForceNetUpdate();
}

void ATBShip::AddCrew(ATBPlayerState* Player)
{
	if (HasAuthority() && Player && Player != OwnerPlayer && !Crew.Contains(Player))
	{
		Crew.Add(Player);
		ForceNetUpdate();
		UE_LOG(LogTidebound, Log, TEXT("%s: %s joins the crew"), *GetName(), *Player->GetPlayerName());
	}
}

void ATBShip::RemoveCrew(ATBPlayerState* Player)
{
	if (HasAuthority() && Crew.Remove(Player) > 0)
	{
		ForceNetUpdate();
		UE_LOG(LogTidebound, Log, TEXT("%s: %s leaves the crew"), *GetName(), *GetNameSafe(Player));
	}
}

bool ATBShip::MayTakeHelm(const ATBCharacter* Character, FText* OutWhy) const
{
	const ATBPlayerState* Player = TBPvP::GetCharacterPlayer(Character);
	if (!OwnerPlayer || !Player || IsOwnerOrCrew(Player))
	{
		return true; // nobody's ship (an AI's or adrift) is anyone's to take; the AI's own pawn has no player
	}
	// Someone else's: only a flagged capture (both flagged; the helm being free is the helm's own check).
	if (TBPvP::CheckShip(Player, this) == ETBHarm::Allowed)
	{
		return true;
	}
	if (OutWhy)
	{
		*OutWhy = FText::Format(NSLOCTEXT("TBShip", "NotYourHelm", "{0}'s helm - not your ship"), FText::FromString(OwnerPlayer->GetPlayerName()));
	}
	return false;
}

FString ATBShip::GetOwnerText(const ATBPlayerState* Viewer) const
{
	if (!OwnerPlayer)
	{
		return FString();
	}
	FString Text = OwnerPlayer == Viewer ? TEXT("yours") : OwnerPlayer->GetPlayerName() + TEXT("'s");
	TArray<FString> Names;
	for (const ATBPlayerState* Member : Crew)
	{
		if (Member)
		{
			Names.Add(Member == Viewer ? TEXT("you") : Member->GetPlayerName());
		}
	}
	if (Names.Num() > 0)
	{
		Text += FString::Printf(TEXT(" (crew: %s)"), *FString::Join(Names, TEXT(", ")));
	}
	return Text;
}

void ATBShip::UpdatePennant()
{
	if (!Pennant || !Pennant->GetStaticMesh())
	{
		return;
	}
	const bool bFlagged = bAISailed || (OwnerPlayer && OwnerPlayer->IsFlagged());
	if (bPennantSet && bFlagged == bPennantFlagged)
	{
		return;
	}
	if (!PennantMaterial)
	{
		PennantMaterial = Pennant->CreateAndSetMaterialInstanceDynamic(0);
	}
	if (PennantMaterial)
	{
		PennantMaterial->SetVectorParameterValue(PennantColorParameter, bFlagged ? PennantFlaggedColor : PennantUnflaggedColor);
	}
	bPennantFlagged = bFlagged;
	bPennantSet = true;
}

FText ATBShip::GetShipDisplayName() const
{
	return ShipData && !ShipData->DisplayName.IsEmpty() ? ShipData->DisplayName : NSLOCTEXT("TBShip", "Ship", "Ship");
}

bool ATBShip::IsAfloat() const
{
	return !Hull || Hull->IsAfloat();
}

void ATBShip::AddAboard(APawn* Pawn)
{
	if (!HasAuthority() || !Pawn || Aboard.Contains(Pawn))
	{
		return;
	}
	Aboard.Add(Pawn);
	HullMesh->IgnoreActorWhenMoving(Pawn, true);
}

void ATBShip::RemoveAboard(APawn* Pawn)
{
	if (!HasAuthority() || !Pawn)
	{
		return;
	}
	Aboard.Remove(Pawn);
	HullMesh->IgnoreActorWhenMoving(Pawn, false);
}

bool ATBShip::FireSide(ETBBroadsideSide InSide)
{
	UTBBroadsideComponent* Broadside = GetBroadside(InSide);
	// Broadsides need someone at the helm (a player or the AI): an unmanned ship can't fire (spec 5).
	return HasAuthority() && IsAfloat() && GetController() && Broadside && Broadside->Fire();
}

bool ATBShip::RepairWorstLeak()
{
	return HasAuthority() && Hull && Hull->RepairWorstLeak();
}

void ATBShip::DebugHullHit(float LocalX, float LocalY, float LocalZ, float Damage)
{
	if (Hull)
	{
		const FVector Local(LocalX, LocalY, LocalZ);
		Hull->ApplyHit(GetActorTransform().TransformPosition(Local), GetActorQuat().RotateVector(Local.GetSafeNormal()), Damage);
	}
}

UTBBroadsideComponent* ATBShip::GetBroadside(ETBBroadsideSide InSide) const
{
	return InSide == ETBBroadsideSide::Port ? PortBroadside : StarboardBroadside;
}

bool ATBShip::IsAnchored() const
{
	return Anchor && Anchor->IsAnchored();
}

bool ATBShip::HasGuns() const
{
	return (PortBroadside && PortBroadside->HasGuns()) || (StarboardBroadside && StarboardBroadside->HasGuns());
}

void ATBShip::SetAiming(bool bNewAiming)
{
	if (bNewAiming && (!IsAfloat() || !GetController() || !HasGuns()))
	{
		bNewAiming = false;
	}
	if (bNewAiming && !bAiming)
	{
		// Aim toward whichever beam the camera is facing: looking right of the bow = starboard.
		AimSide = FRotator::NormalizeAxis(LookYawOffset) >= 0.f ? ETBBroadsideSide::Starboard : ETBBroadsideSide::Port;
		AimYawOffset = 0.f;
	}
	bAiming = bNewAiming;
}

void ATBShip::AddCameraShake(float Strength)
{
	ShakeTrauma = FMath::Clamp(ShakeTrauma + Strength, 0.f, 1.f);
}

void ATBShip::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (GetNetMode() != NM_DedicatedServer)
	{
		UpdatePennant();
	}
	// T held at the helm: weigh at HelmWeighScale times the hand-hauling time (slower than the bow or the capstan).
	if (bHelmWeighing)
	{
		if (!IsHelmCommandAllowed() || !Anchor || !Anchor->IsAnchored() || !ShipData)
		{
			bHelmWeighing = false;
		}
		else
		{
			Anchor->AddWeighProgress(DeltaSeconds / FMath::Max(ShipData->WeighTime * ShipData->HelmWeighScale, 0.1f));
		}
	}
	if (bDebugHoldAim)
	{
		bAiming = true;
		AimSide = DebugAimSide;
	}
	UpdateChaseCamera(DeltaSeconds);
}

void ATBShip::AddLookInput(FVector2D LookDelta)
{
	if (bAiming)
	{
		// While aiming, X looks fore/aft along the side; Y belongs to gun elevation (IA_AimElevation).
		AimYawOffset = FMath::Clamp(AimYawOffset + LookDelta.X * LookSensitivity, -AimYawRange, AimYawRange);
		return;
	}
	LookYawOffset = FRotator::NormalizeAxis(LookYawOffset + LookDelta.X * LookSensitivity);
	LookPitch = FMath::Clamp(LookPitch + LookDelta.Y * LookSensitivity, MinLookPitch, MaxLookPitch);
}

void ATBShip::UpdateChaseCamera(float DeltaSeconds)
{
	if (!CameraArm || !ChaseCamera)
	{
		return;
	}

	const FRotator ShipRot = GetActorRotation();
	const FRotator YawOnly(0.f, ShipRot.Yaw, 0.f);

	// Chase view. Steady horizon: no roll, only a share of the ship's pitch.
	const FRotator ChaseRot(LookPitch + ShipRot.Pitch * CameraPitchFollow, ShipRot.Yaw + LookYawOffset, 0.f);
	const FVector ChaseOffset(0.f, 0.f, ChaseTargetHeight);

	// Aim view: low over the aimed rail, looking out along the beam; pitch follows gun elevation.
	const float SideSign = AimSide == ETBBroadsideSide::Starboard ? 1.f : -1.f;
	const UTBBroadsideComponent* Aimed = GetAimedBroadside();
	const float Elevation = Aimed ? Aimed->GetElevation() : 0.f;
	const FRotator AimRot(AimCameraPitch + Elevation * AimPitchPerElevation, ShipRot.Yaw + 90.f * SideSign + AimYawOffset, 0.f);
	const FVector AimOffset = YawOnly.RotateVector(FVector(AimRailOffset.X, AimRailOffset.Y * SideSign, AimRailOffset.Z));

	AimAlpha = FMath::FInterpConstantTo(AimAlpha, bAiming ? 1.f : 0.f, DeltaSeconds, 1.f / AimBlendTime);
	const float Blend = FMath::SmoothStep(0.f, 1.f, AimAlpha);

	FRotator ArmRot = FQuat::Slerp(ChaseRot.Quaternion(), AimRot.Quaternion(), Blend).Rotator();
	ArmRot.Roll = 0.f;
	CameraArm->SetWorldRotation(ArmRot);
	// While sinking, hold the camera at the surface instead of following the hull down.
	const float SinkLift = ShipMovement ? ShipMovement->GetSinkDepth() : 0.f;
	CameraArm->TargetOffset = FMath::Lerp(ChaseOffset, AimOffset, Blend) + FVector(0.f, 0.f, SinkLift);

	float SpeedFraction = 0.f;
	if (ShipMovement && ShipData && ShipData->MaxSpeed > 0.f)
	{
		SpeedFraction = FMath::Clamp(ShipMovement->GetForwardSpeed() / ShipData->MaxSpeed, 0.f, 1.f);
	}

	const float TargetArm = ChaseArmLength * (1.f + ArmLengthBoostAtTopSpeed * SpeedFraction);
	const float TargetFOV = BaseFOV + FOVBoostAtTopSpeed * SpeedFraction;
	ChaseArmCurrent = FMath::FInterpTo(ChaseArmCurrent, TargetArm, DeltaSeconds, SpeedEffectInterpSpeed);
	ChaseFOVCurrent = FMath::FInterpTo(ChaseFOVCurrent, TargetFOV, DeltaSeconds, SpeedEffectInterpSpeed);
	CameraArm->TargetArmLength = FMath::Lerp(ChaseArmCurrent, AimArmLength, Blend);
	CameraArm->CameraLagSpeed = ChaseCameraLagSpeed;
	ChaseCamera->SetFieldOfView(FMath::Lerp(ChaseFOVCurrent, AimFOV, Blend));

	// Shake: noise offsets on the camera itself (relative to the arm), so it never fights the arm's own rotation.
	ShakeTrauma = FMath::Max(0.f, ShakeTrauma - CameraShakeDecay * DeltaSeconds);
	if (ShakeTrauma > 0.f)
	{
		ShakeTime += DeltaSeconds * CameraShakeFrequency;
		const float Amp = CameraShakeMaxDeg * ShakeTrauma * ShakeTrauma;
		ChaseCamera->SetRelativeRotation(FRotator(FMath::PerlinNoise1D(ShakeTime) * Amp,
			FMath::PerlinNoise1D(ShakeTime + 37.1f) * Amp, FMath::PerlinNoise1D(ShakeTime + 91.7f) * Amp * 0.5f));
	}
	else if (!ChaseCamera->GetRelativeRotation().IsNearlyZero())
	{
		ChaseCamera->SetRelativeRotation(FRotator::ZeroRotator);
	}

	// Keep the controller's view rotation in step with the camera.
	if (AController* C = GetController())
	{
		C->SetControlRotation(ArmRot);
	}
}
