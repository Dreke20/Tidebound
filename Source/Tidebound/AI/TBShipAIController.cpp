#include "AI/TBShipAIController.h"
#include "Characters/TBCharacter.h"
#include "Ships/TBShip.h"
#include "Ships/TBShipData.h"
#include "Ships/TBSailComponent.h"
#include "Ships/TBRudderComponent.h"
#include "Ships/TBBroadsideComponent.h"
#include "Ships/TBHullComponent.h"
#include "Ships/TBShipLashComponent.h"
#include "Interaction/TBAnchorComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Tidebound.h"

ATBShipAIController::ATBShipAIController()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics; // commands land before the ship components tick
}

ATBShip* ATBShipAIController::GetShip() const
{
	return Cast<ATBShip>(GetPawn());
}

void ATBShipAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	if (InPawn && !bHasCenter)
	{
		// Start on the circle, already heading along it (clockwise = turning to starboard).
		CircleCenter = InPawn->GetActorLocation() + InPawn->GetActorRightVector() * CircleRadius;
		CircleCenter.Z = InPawn->GetActorLocation().Z;
		bHasCenter = true;
	}
	FireCheckTimer = FireCheckInterval;
	if (const ATBShip* Ship = GetShip(); Ship && Ship->GetHull())
	{
		Ship->GetHull()->OnRespawned.AddUniqueDynamic(this, &ATBShipAIController::HandleHullRespawned);
	}
}

void ATBShipAIController::HandleHullRespawned(UTBHullComponent* Hull)
{
	bStruck = false;
	bTriedAnchor = false; // the respawned hull stowed its anchor: let it go again
}

void ATBShipAIController::Strike(ATBShip& Ship)
{
	bStruck = true;
	UE_LOG(LogTidebound, Log, TEXT("%s strikes: grappled"), *Ship.GetName());
}

void ATBShipAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	ATBShip* Ship = GetShip();
	if (!Ship || !HasAuthority() || !Ship->IsAfloat())
	{
		return;
	}

	if (!bStruck && Ship->GetLash() && Ship->GetLash()->IsLashed())
	{
		Strike(*Ship);
	}
	if (bStruck)
	{
		// Struck: sails furled, wheel centred, guns quiet.
		if (UTBSailComponent* Sails = Ship->GetSails())
		{
			Sails->SetSailLevel(0.f);
		}
		if (UTBRudderComponent* Rudder = Ship->GetRudder())
		{
			Rudder->SetRudder(0.f);
		}
		return;
	}

	if (bHoldAtAnchor)
	{
		HoldAtAnchor(*Ship);
	}
	else
	{
		Steer(*Ship);
	}

	if (bFireBack)
	{
		FireCheckTimer -= DeltaSeconds;
		if (FireCheckTimer <= 0.f)
		{
			FireCheckTimer = FireCheckInterval;
			TryFireBack(*Ship);
		}
	}
}

void ATBShipAIController::Steer(ATBShip& Ship)
{
	if (UTBSailComponent* Sails = Ship.GetSails())
	{
		Sails->SetSailLevel(SailLevel);
	}

	FVector Radial = Ship.GetActorLocation() - CircleCenter;
	Radial.Z = 0.f;
	const float Distance = Radial.Size();
	if (Distance < 1.f)
	{
		return;
	}
	// Clockwise tangent (seen from above, UE yaw grows clockwise): radial rotated +90 degrees.
	const float RadialYaw = Radial.Rotation().Yaw;
	const float TangentYaw = RadialYaw + 90.f;
	// Too far out -> turn further to starboard (inward); too close -> ease out.
	const float Correction = FMath::Clamp((Distance - CircleRadius) / CircleRadius * RadialCorrectionDeg, -MaxCorrectionDeg, MaxCorrectionDeg);
	const float HeadingError = FMath::FindDeltaAngleDegrees(Ship.GetActorRotation().Yaw, TangentYaw + Correction);

	if (UTBRudderComponent* Rudder = Ship.GetRudder())
	{
		Rudder->SetRudder(FMath::Clamp(HeadingError / FullRudderErrorDeg, -1.f, 1.f));
	}
}

void ATBShipAIController::HoldAtAnchor(ATBShip& Ship)
{
	if (UTBSailComponent* Sails = Ship.GetSails())
	{
		Sails->SetSailLevel(0.f);
	}
	if (UTBRudderComponent* Rudder = Ship.GetRudder())
	{
		Rudder->SetRudder(0.f);
	}
	UTBAnchorComponent* Anchor = Ship.GetAnchor();
	if (!bTriedAnchor && Anchor && !Anchor->IsAnchored())
	{
		bTriedAnchor = true;
		if (!Anchor->LetGoAnchor(/*bForce*/ true))
		{
			UE_LOG(LogTidebound, Warning, TEXT("%s (hold at anchor) found no bottom: place it over an island's shelf."), *Ship.GetName());
		}
	}
}

void ATBShipAIController::TryFireBack(ATBShip& Ship)
{
	const UTBShipData* Data = Ship.GetShipData();
	UWorld* World = GetWorld();
	if (!Data || Data->MuzzleSpeed <= 0.f || !World)
	{
		return;
	}
	// Targets are players' ships: the one a player steers, or the deck they stand on (on foot on the raft). Not a
	// swimmer, not someone ashore, and never its own deck (a player has boarded it). The nearest one a loaded
	// broadside bears on, within range, is fired at.
	const ATBShip* Player = nullptr;
	UTBBroadsideComponent* Broadside = nullptr;
	ETBBroadsideSide Side = ETBBroadsideSide::Port;
	float Range = FireRange;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APawn* PlayerPawn = It->Get() ? It->Get()->GetPawn() : nullptr;
		const ATBShip* PlayerShip = Cast<ATBShip>(PlayerPawn);
		if (const ATBCharacter* OnFoot = Cast<ATBCharacter>(PlayerPawn))
		{
			PlayerShip = OnFoot->GetCurrentShip();
		}
		if (!PlayerShip || PlayerShip == &Ship || PlayerShip == Player || !PlayerShip->IsAfloat())
		{
			continue;
		}
		FVector ToShip = PlayerShip->GetActorLocation() - Ship.GetActorLocation();
		ToShip.Z = 0.f;
		const float ShipRange = ToShip.Size();
		if (ShipRange > Range || ShipRange < 1.f)
		{
			continue;
		}
		// Bearing relative to the bow: +90 = dead abeam to starboard, -90 = to port.
		const float Bearing = FMath::FindDeltaAngleDegrees(Ship.GetActorRotation().Yaw, ToShip.Rotation().Yaw);
		ETBBroadsideSide ShipSide;
		if (FMath::Abs(Bearing - 90.f) <= FireArcDeg)
		{
			ShipSide = ETBBroadsideSide::Starboard;
		}
		else if (FMath::Abs(Bearing + 90.f) <= FireArcDeg)
		{
			ShipSide = ETBBroadsideSide::Port;
		}
		else
		{
			continue;
		}
		UTBBroadsideComponent* Guns = Ship.GetBroadside(ShipSide);
		if (!Guns || !Guns->IsLoaded())
		{
			continue;
		}
		Player = PlayerShip;
		Broadside = Guns;
		Side = ShipSide;
		Range = ShipRange;
	}
	if (!Player || !Broadside)
	{
		return;
	}

	// Flat-ground ballistic elevation for this range: R = v^2 sin(2a) / g.
	const float Gravity = FMath::Abs(GetWorld()->GetGravityZ()) / 100.f; // m/s^2
	const float Speed = Data->MuzzleSpeed;
	const float RangeM = Range / 100.f;
	const float SinTwoA = FMath::Clamp(Gravity * RangeM / (Speed * Speed), -1.f, 1.f);
	const float WantedPitch = 0.5f * FMath::RadiansToDegrees(FMath::Asin(SinTwoA)) + FMath::FRandRange(-AimErrorDeg, AimErrorDeg);

	// The guns roll with the hull: take out the battery's current roll/pitch so the barrel's world pitch is WantedPitch.
	float HullTilt = 0.f;
	if (const USceneComponent* Port = Broadside->GetMiddleGunPort())
	{
		const float BarrelPitch = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Broadside->GetGunDirection(Port).Z, -1.f, 1.f)));
		HullTilt = BarrelPitch - Broadside->GetElevation();
	}
	Broadside->SetElevation(WantedPitch - HullTilt);
	if (Ship.FireSide(Side))
	{
		UE_LOG(LogTidebound, Log, TEXT("%s fires %s at %s: range %.0f m, barrel %.1f deg (guns %.1f, hull tilt %.1f)"), *GetNameSafe(&Ship),
			Side == ETBBroadsideSide::Port ? TEXT("port") : TEXT("starboard"), *GetNameSafe(Player), RangeM, WantedPitch, Broadside->GetElevation(), HullTilt);
	}
}
