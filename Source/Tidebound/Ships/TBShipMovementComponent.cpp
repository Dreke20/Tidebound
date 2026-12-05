#include "Ships/TBShipMovementComponent.h"
#include "Weapons/TBCannonball.h"
#include "Ships/TBShip.h"
#include "Ships/TBShipData.h"
#include "Ships/TBShipLashComponent.h"
#include "Interaction/TBAnchorComponent.h"
#include "Tidebound.h"
// UE 5.8's Character.h trips C4996 on its own GetMovementBase override; not our code.
PRAGMA_DISABLE_DEPRECATION_WARNINGS
#include "GameFramework/Character.h"
PRAGMA_ENABLE_DEPRECATION_WARNINGS
#include "World/TBWaterQuery.h"
#include "World/TBCurrentManager.h"
#include "WaterBodyComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"
#include "Core/TBTestCommands.h"
#include "Core/TBGameState.h"
#include "Ships/TBRudderComponent.h"
#include "GameFramework/PlayerState.h"
#include "Engine/Engine.h"
#include "Core/TBNetSettings.h"
#include "Net/UnrealNetwork.h"
#include "Misc/ScopeExit.h"

namespace
{
	/** Things a hull sweeps through rather than stopping at: people and cannonballs. */
	bool NeverStopsShip(const AActor* Actor)
	{
		return Cast<ACharacter>(Actor) || Cast<ATBCannonball>(Actor);
	}
}

namespace TBShipMovement
{
	constexpr float CmPerMeter = 100.f;

	TAutoConsoleVariable<int32> CVarShowSamples(
		TEXT("tb.ShowSamples"),
		0,
		TEXT("1 = draw each ship's wave sample points: a sphere at the sampled water height (bow red, stern blue, port green, starboard yellow) joined to the hull."),
		ECVF_Cheat);

	TAutoConsoleVariable<int32> CVarShowNet(
		TEXT("tb.ShowNet"),
		0,
		TEXT("1 = on clients, draw each ship's newest server state (red) joined to where it is shown (green), with the buffer, delay and ping."),
		ECVF_Cheat);

	/** The ship Player sails or stands on; else the nearest ship to them. */
	ATBShip* FindPlayerShip(const APlayerController& Player)
	{
		UWorld* World = Player.GetWorld();
		const APawn* Pawn = Player.GetPawn();
		if (!World || !Pawn)
		{
			return nullptr;
		}
		if (ATBShip* Possessed = Cast<ATBShip>(const_cast<APawn*>(Pawn)))
		{
			return Possessed;
		}
		if (const ACharacter* Character = Cast<ACharacter>(Pawn))
		{
			if (const UPrimitiveComponent* Base = Cast<UPrimitiveComponent>(Character->GetMovementBaseObject()))
			{
				if (ATBShip* Ship = Cast<ATBShip>(Base->GetOwner()))
				{
					return Ship;
				}
			}
		}
		ATBShip* Nearest = nullptr;
		double Best = TNumericLimits<double>::Max();
		for (TActorIterator<ATBShip> It(World); It; ++It)
		{
			const double D = FVector::DistSquared(It->GetActorLocation(), Pawn->GetActorLocation());
			if (D < Best)
			{
				Best = D;
				Nearest = *It;
			}
		}
		return Nearest;
	}

	void RefloatCommand(APlayerController& Player, const TArray<FString>& Args)
	{
		ATBShip* Ship = FindPlayerShip(Player);
		UTBShipMovementComponent* Move = Ship ? Ship->GetShipMovement() : nullptr;
		if (!Move)
		{
			UE_LOG(LogTidebound, Warning, TEXT("tb.Refloat: no ship."));
			return;
		}
		const FVector Before = Ship->GetActorLocation();
		const bool bOk = Move->Refloat();
		UE_LOG(LogTidebound, Log, TEXT("tb.Refloat %s: %s (moved %.1f m)"), *Ship->GetName(), bOk ? TEXT("afloat") : TEXT("no open water found"),
			FVector::Dist2D(Before, Ship->GetActorLocation()) / CmPerMeter);
	}

	TBTestCommands::FAutoRegister CmdRefloat(
		TEXT("tb.Refloat"),
		TEXT("Debug: move the player's ship (sailed, stood on, or nearest) off the ground to the nearest open water."),
		&RefloatCommand);
}

UTBShipMovementComponent::UTBShipMovementComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	bUpdateOnlyIfRendered = false;
	bAutoActivate = true;
	SetIsReplicatedByDefault(true);
}

void UTBShipMovementComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UTBShipMovementComponent, NetState);
}

void UTBShipMovementComponent::NotifyTeleported()
{
	if (HasMovementAuthority())
	{
		++NetTeleportCount;
	}
}

void UTBShipMovementComponent::WriteNetState()
{
	if (!UpdatedComponent)
	{
		return;
	}
	FTBShipNetState State;
	State.Time = ATBGameState::GetSyncedTime(this);
	State.Location = UpdatedComponent->GetComponentLocation();
	State.Yaw = UpdatedComponent->GetComponentRotation().Yaw;
	State.ForwardSpeed = ForwardSpeed;
	State.SidewaysSpeed = SidewaysSpeed;
	State.Lowered = FloodDraft + SinkDepth;
	State.ListRoll = CurrentListRoll;
	State.SinkPitch = SinkPitch;
	State.SinkRoll = SinkRoll;
	State.Grounding = static_cast<uint8>(FMath::RoundToInt(FMath::Clamp(Grounding, 0.f, 1.f) * 255.f));
	State.TeleportCount = NetTeleportCount;
	State.bControlEnabled = bControlEnabled;
	NetState = State;
}

void UTBShipMovementComponent::OnRep_NetState()
{
	if (NetState.TeleportCount != LastClientTeleportCount)
	{
		LastClientTeleportCount = NetState.TeleportCount;
		NetBuffer.Reset();
		bNetSnap = true;
	}
	if (NetBuffer.Num() > 0 && NetState.Time <= NetBuffer.Last().Time)
	{
		return; // out of date
	}
	NetBuffer.Add(NetState);
	const int32 Max = FMath::Max(2, GetDefault<UTBNetSettings>()->ShipNetBufferSize);
	if (NetBuffer.Num() > Max)
	{
		NetBuffer.RemoveAt(0, NetBuffer.Num() - Max, EAllowShrinking::No);
	}
}

void UTBShipMovementComponent::SampleWaves(const FVector& Location, float Yaw, const UTBShipData& Data, float& OutMeanHeight, float& OutPitch, float& OutRoll)
{
	float SumHeight = 0.f;
	TArray<float, TInlineAllocator<8>> Heights;
	const FRotator YawOnly(0.f, Yaw, 0.f);
	for (const FVector& LocalPoint : Data.SamplePoints)
	{
		const FVector WorldPoint = Location + YawOnly.RotateVector(LocalPoint);
		const float H = GetWaterHeightAt(WorldPoint);
		Heights.Add(H);
		SumHeight += H;
#if ENABLE_DRAW_DEBUG
		if (TBShipMovement::CVarShowSamples.GetValueOnGameThread() != 0)
		{
			static const FColor SampleColors[] = { FColor::Red, FColor::Blue, FColor::Green, FColor::Yellow };
			const FColor Color = SampleColors[(Heights.Num() - 1) % UE_ARRAY_COUNT(SampleColors)];
			const FVector OnWater(WorldPoint.X, WorldPoint.Y, H);
			DrawDebugSphere(GetWorld(), OnWater, 40.f, 8, Color, false, -1.f, SDPG_Foreground, 2.f);
			DrawDebugLine(GetWorld(), FVector(WorldPoint.X, WorldPoint.Y, Location.Z), OnWater, Color, false, -1.f, SDPG_Foreground, 2.f);
		}
#endif
	}
	const int32 NumSamples = Heights.Num();
	OutMeanHeight = NumSamples > 0 ? SumHeight / NumSamples : GetWaterHeightAt(Location);
	OutPitch = 0.f;
	OutRoll = 0.f;
	if (NumSamples >= 4)
	{
		// Order: bow, stern, port, starboard.
		const float BowStern = FMath::Max(1.f, FMath::Abs(Data.SamplePoints[0].X - Data.SamplePoints[1].X));
		const float Beam = FMath::Max(1.f, FMath::Abs(Data.SamplePoints[3].Y - Data.SamplePoints[2].Y));
		OutPitch = FMath::RadiansToDegrees(FMath::Atan2(Heights[0] - Heights[1], BowStern));
		// UE roll is positive when the starboard (+Y) side goes down, so higher water to starboard
		// means negative roll (spec 2.1 writes the slope as Starboard - Port; sign adapted to UE).
		OutRoll = FMath::RadiansToDegrees(FMath::Atan2(Heights[2] - Heights[3], Beam)) * Data.WaveRollScale;
	}
}

void UTBShipMovementComponent::TickClient(float DeltaTime, const UTBShipData& Data)
{
	if (NetBuffer.Num() == 0)
	{
		return;
	}
	const UTBNetSettings* Net = GetDefault<UTBNetSettings>();
	const double RenderTime = ATBGameState::GetSyncedTime(this) - Net->ShipNetInterpDelay;

	// Position and heading at RenderTime: between the two states around it, before the oldest = the oldest, after the
	// newest = carried on along the last motion for at most ShipNetExtrapolateMax.
	FTBShipNetState Shown = NetBuffer.Last();
	FVector XY = Shown.Location;
	float Yaw = Shown.Yaw;
	const FTBShipNetState& Newest = NetBuffer.Last();
	if (RenderTime <= NetBuffer[0].Time)
	{
		Shown = NetBuffer[0];
		XY = Shown.Location;
		Yaw = Shown.Yaw;
	}
	else if (RenderTime >= Newest.Time)
	{
		if (NetBuffer.Num() >= 2)
		{
			const FTBShipNetState& Prev = NetBuffer[NetBuffer.Num() - 2];
			const double Span = Newest.Time - Prev.Time;
			const double Ahead = FMath::Min(RenderTime - Newest.Time, static_cast<double>(Net->ShipNetExtrapolateMax));
			if (Span > UE_KINDA_SMALL_NUMBER)
			{
				const double A = Ahead / Span;
				XY = FVector(Newest.Location) + (FVector(Newest.Location) - FVector(Prev.Location)) * A;
				Yaw = Newest.Yaw + FMath::FindDeltaAngleDegrees(Prev.Yaw, Newest.Yaw) * static_cast<float>(A);
			}
		}
	}
	else
	{
		int32 i = 0;
		while (i + 1 < NetBuffer.Num() && NetBuffer[i + 1].Time < RenderTime)
		{
			++i;
		}
		const FTBShipNetState& From = NetBuffer[i];
		const FTBShipNetState& To = NetBuffer[i + 1];
		const float A = static_cast<float>((RenderTime - From.Time) / FMath::Max(To.Time - From.Time, 1e-4));
		XY = FMath::Lerp(FVector(From.Location), FVector(To.Location), A);
		Yaw = From.Yaw + FMath::FindDeltaAngleDegrees(From.Yaw, To.Yaw) * A;
		Shown = A < 0.5f ? From : To;
		Shown.ForwardSpeed = FMath::Lerp(From.ForwardSpeed, To.ForwardSpeed, A);
		Shown.SidewaysSpeed = FMath::Lerp(From.SidewaysSpeed, To.SidewaysSpeed, A);
		Shown.Lowered = FMath::Lerp(From.Lowered, To.Lowered, A);
		Shown.ListRoll = FMath::Lerp(From.ListRoll, To.ListRoll, A);
		Shown.SinkPitch = FMath::Lerp(From.SinkPitch, To.SinkPitch, A);
		Shown.SinkRoll = FMath::Lerp(From.SinkRoll, To.SinkRoll, A);
	}

	// Height, pitch and roll from this machine's waves, settled as the server does.
	float MeanHeight, TargetPitch, TargetRoll;
	SampleWaves(XY, Yaw, Data, MeanHeight, TargetPitch, TargetRoll);
	const FVector Old = UpdatedComponent->GetComponentLocation();
	const float TargetZ = MeanHeight + Data.DraftOffset - Shown.Lowered;
	float NewZ;
	if (bNetSnap)
	{
		NewZ = TargetZ;
		CurrentPitch = TargetPitch;
		CurrentWaveRoll = TargetRoll;
	}
	else
	{
		NewZ = FMath::FInterpTo(static_cast<float>(Old.Z), TargetZ, DeltaTime, Data.HeightInterpSpeed);
		CurrentPitch = FMath::FInterpTo(CurrentPitch, TargetPitch, DeltaTime, Data.TiltInterpSpeed);
		CurrentWaveRoll = FMath::FInterpTo(CurrentWaveRoll, TargetRoll, DeltaTime, Data.TiltInterpSpeed);
	}
	CurrentListRoll = Shown.ListRoll;
	LastMeanWaveHeight = MeanHeight;
	ForwardSpeed = Shown.ForwardSpeed;
	SidewaysSpeed = Shown.SidewaysSpeed;
	Grounding = Shown.Grounding / 255.f;
	bControlEnabled = Shown.bControlEnabled;
	SinkPitch = Shown.SinkPitch;
	SinkRoll = Shown.SinkRoll;

	// The heel is worked out here from the rudder (replicated) and the speed, as on the server.
	const ATBShip* Ship = Cast<ATBShip>(GetOwner());
	const float Heel = bControlEnabled && Ship && Ship->GetRudder() ? Ship->GetRudder()->GetHeelRoll() : 0.f;
	const FRotator NewRotation(CurrentPitch + Shown.SinkPitch, Yaw, CurrentWaveRoll + Heel + CurrentListRoll + Shown.SinkRoll);
	const FVector NewLocation(XY.X, XY.Y, NewZ);
	UpdatedComponent->SetWorldLocationAndRotation(NewLocation, NewRotation, /*bSweep*/ false, nullptr,
		bNetSnap ? ETeleportType::TeleportPhysics : ETeleportType::None);

	// Velocity for characters standing on the deck (they inherit it when they jump), horizontal like the server's.
	Velocity = bNetSnap || DeltaTime <= 0.f ? FVector::ZeroVector : (NewLocation - Old) / DeltaTime;
	Velocity.Z = 0.0;
	UpdateComponentVelocity();
	bNetSnap = false;

#if ENABLE_DRAW_DEBUG
	if (TBShipMovement::CVarShowNet.GetValueOnGameThread() != 0)
	{
		UWorld* World = GetWorld();
		const FVector Latest(Newest.Location.X, Newest.Location.Y, NewZ + 600.f);
		const FVector Here(NewLocation.X, NewLocation.Y, NewZ + 600.f);
		DrawDebugSphere(World, Latest, 60.f, 8, FColor::Red, false, -1.f, SDPG_Foreground, 3.f);
		DrawDebugSphere(World, Here, 60.f, 8, FColor::Green, false, -1.f, SDPG_Foreground, 3.f);
		DrawDebugLine(World, Latest, Here, FColor::Yellow, false, -1.f, SDPG_Foreground, 3.f);
		const APlayerController* Viewer = GEngine ? GEngine->GetFirstLocalPlayerController(World) : nullptr;
		const APlayerState* PS = Viewer ? Viewer->PlayerState.Get() : nullptr;
		const double Behind = (ATBGameState::GetSyncedTime(this) - Newest.Time) * 1000.0;
		DrawDebugString(World, Here + FVector(0.f, 0.f, 150.f), FString::Printf(TEXT("%s  buf %d  newest %.0f ms old  %s  ping %.0f ms"),
			*GetNameSafe(GetOwner()), NetBuffer.Num(), Behind, RenderTime > Newest.Time ? TEXT("EXTRAP") : TEXT("interp"),
			PS ? PS->GetPingInMilliseconds() : 0.f), nullptr, FColor::White, 0.f, true);
	}
#endif
}

void UTBShipMovementComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!GetShipData())
	{
		UE_LOG(LogTidebound, Warning, TEXT("%s: no UTBShipData set on the ship, movement disabled."), *GetNameSafe(GetOwner()));
	}

	if (!bUseFlatWater)
	{
		FindWaterBody();
		if (!WaterBody.IsValid())
		{
			UE_LOG(LogTidebound, Warning, TEXT("%s: no water body found, using flat water at Z=%.0f."), *GetNameSafe(GetOwner()), FlatWaterZ);
		}
	}
}

void UTBShipMovementComponent::FindWaterBody()
{
	WaterBody = TBWater::FindOceanBody(GetWorld());
}

const UTBShipData* UTBShipMovementComponent::GetShipData() const
{
	const ATBShip* Ship = Cast<ATBShip>(GetOwner());
	return Ship ? Ship->GetShipData() : nullptr;
}

bool UTBShipMovementComponent::HasMovementAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

float UTBShipMovementComponent::GetMaxSpeed() const
{
	const UTBShipData* Data = GetShipData();
	return Data ? Data->MaxSpeed * TBShipMovement::CmPerMeter : 0.f;
}

void UTBShipMovementComponent::SetDriveForce(float NewDriveForce)
{
	if (HasMovementAuthority()) { DriveForce = NewDriveForce; }
}

void UTBShipMovementComponent::SetLeewayAccel(float NewLeewayAccel)
{
	if (HasMovementAuthority()) { LeewayAccel = NewLeewayAccel; }
}

void UTBShipMovementComponent::SetYawRate(float NewYawRateDeg)
{
	if (HasMovementAuthority()) { YawRateDeg = NewYawRateDeg; }
}

void UTBShipMovementComponent::SetHeelRoll(float NewHeelRollDeg)
{
	if (HasMovementAuthority()) { HeelRollDeg = NewHeelRollDeg; }
}

void UTBShipMovementComponent::SetListRoll(float NewListRollDeg)
{
	if (HasMovementAuthority()) { ListRollDeg = NewListRollDeg; }
}

void UTBShipMovementComponent::SetFloodEffects(float ExtraDraftCm, float SpeedMultiplier)
{
	if (HasMovementAuthority())
	{
		FloodDraft = FMath::Max(0.f, ExtraDraftCm);
		FloodSpeedMultiplier = FMath::Clamp(SpeedMultiplier, 0.f, 1.f);
	}
}

void UTBShipMovementComponent::SetSinkPose(float PitchDeg, float RollDeg, float DepthCm)
{
	if (HasMovementAuthority())
	{
		SinkPitch = PitchDeg;
		SinkRoll = RollDeg;
		SinkDepth = FMath::Max(0.f, DepthCm);
	}
}

void UTBShipMovementComponent::SetControlEnabled(bool bEnabled)
{
	if (HasMovementAuthority()) { bControlEnabled = bEnabled; }
}

bool UTBShipMovementComponent::FindSeaBed(const FVector& WorldPoint, float TopZ, float BottomZ, float& OutZ) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TBSeaBed), /*bTraceComplex*/ true, GetOwner());
	TArray<FHitResult> Hits;
	GetWorld()->LineTraceMultiByChannel(Hits, FVector(WorldPoint.X, WorldPoint.Y, TopZ), FVector(WorldPoint.X, WorldPoint.Y, BottomZ), ECC_Visibility, Params);
	for (const FHitResult& Hit : Hits)
	{
		const AActor* Actor = Hit.GetActor();
		if (Hit.bBlockingHit && !Cast<APawn>(Actor))
		{
			OutZ = Hit.ImpactPoint.Z;
			return true;
		}
	}
	return false;
}

float UTBShipMovementComponent::ComputeGrounding(const FVector& Location, float Yaw, float MeanHeight, const UTBShipData& Data) const
{
	if (Data.KeelDepth <= 0.f)
	{
		return 0.f;
	}
	const float Keel = MeanHeight + Data.DraftOffset - Data.KeelDepth;
	const float Soft = FMath::Max(1.f, Data.GroundingSoftDepth);
	// Bow (where a ship meets a shelf head on) and midships (beached broadside).
	const FVector Points[] = {
		Location + FRotator(0.f, Yaw, 0.f).RotateVector(Data.SamplePoints.Num() > 0 ? FVector(Data.SamplePoints[0].X, 0.f, 0.f) : FVector::ZeroVector),
		Location };
	float Result = 0.f;
	for (const FVector& Point : Points)
	{
		float BedZ;
		if (FindSeaBed(Point, MeanHeight + 50.f, Keel - Soft, BedZ))
		{
			Result = FMath::Max(Result, FMath::Clamp(1.f - (Keel - BedZ) / Soft, 0.f, 1.f));
		}
	}
	return Result;
}

bool UTBShipMovementComponent::Refloat()
{
	const UTBShipData* Data = GetShipData();
	if (!HasMovementAuthority() || !Data || !UpdatedComponent || !UpdatedPrimitive)
	{
		return false;
	}
	const FVector Start = UpdatedComponent->GetComponentLocation();
	const FQuat Rotation = FRotator(0.f, UpdatedComponent->GetComponentRotation().Yaw, 0.f).Quaternion();
	const float Need = Data->KeelDepth + RefloatClearance;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TBRefloat), false, GetOwner());
	const FCollisionShape Shape = UpdatedPrimitive->GetCollisionShape(5.f);
	for (float Radius = 0.f; Radius <= RefloatMaxDistance; Radius += RefloatStep)
	{
		const int32 Steps = Radius <= 0.f ? 1 : FMath::Max(8, FMath::CeilToInt(UE_TWO_PI * Radius / RefloatStep));
		for (int32 i = 0; i < Steps; ++i)
		{
			const float Angle = UE_TWO_PI * i / Steps;
			FVector Candidate = Start + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Radius;
			const float Water = GetWaterHeightAt(Candidate);
			Candidate.Z = Water + Data->DraftOffset;
			float BedZ;
			if (FindSeaBed(Candidate, Water + 50.f, Water - Need, BedZ))
			{
				continue; // too shallow here
			}
			if (GetWorld()->OverlapBlockingTestByChannel(Candidate, Rotation, UpdatedPrimitive->GetCollisionObjectType(), Shape, Params))
			{
				continue;
			}
			UpdatedComponent->SetWorldLocationAndRotation(Candidate, Rotation, false, nullptr, ETeleportType::TeleportPhysics);
			ResetMotion();
			Grounding = 0.f;
			return true;
		}
	}
	return false;
}

void UTBShipMovementComponent::ResetMotion()
{
	if (!HasMovementAuthority())
	{
		return;
	}
	NotifyTeleported();
	ForwardSpeed = 0.f;
	SidewaysSpeed = 0.f;
	CurrentPitch = 0.f;
	CurrentWaveRoll = 0.f;
	CurrentListRoll = 0.f;
	Velocity = FVector::ZeroVector;
	UpdateComponentVelocity();
}

float UTBShipMovementComponent::GetWaterHeightAt(const FVector& WorldLocation) const
{
	return bUseFlatWater ? FlatWaterZ : TBWater::SampleHeight(WaterBody.Get(), WorldLocation, bUseSimpleWaves, FlatWaterZ);
}

void UTBShipMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const UTBShipData* Data = GetShipData();
	if (!Data || !UpdatedComponent || ShouldSkipUpdate(DeltaTime) || DeltaTime <= 0.f)
	{
		return;
	}

	// Water body can stream in after BeginPlay: retry the search once a second while missing.
	if (!bUseFlatWater && !WaterBody.IsValid())
	{
		WaterSearchTimer -= DeltaTime;
		if (WaterSearchTimer <= 0.f)
		{
			WaterSearchTimer = 1.f;
			FindWaterBody();
		}
	}

	if (!HasMovementAuthority())
	{
		TickClient(DeltaTime, *Data);
		return;
	}
	ON_SCOPE_EXIT { WriteNetState(); }; // every way out of the server's tick

	const FTransform Xform = UpdatedComponent->GetComponentTransform();
	const FVector Location = Xform.GetLocation();
	const float Yaw = UpdatedComponent->GetComponentRotation().Yaw;

	// 1. Sample water at each point (flat water: all equal, so pitch/roll targets are 0).
	const double SampleStart = bLogMovement ? FPlatformTime::Seconds() : 0.0;
	float MeanHeight, TargetPitch, TargetRoll;
	SampleWaves(Location, Yaw, *Data, MeanHeight, TargetPitch, TargetRoll);
	if (bLogMovement)
	{
		SampleTimeAccum += FPlatformTime::Seconds() - SampleStart;
		++SampleTickCount;
	}

	// 2. Settle hull.
	const float TargetZ = MeanHeight + Data->DraftOffset - FloodDraft - SinkDepth;
	const float NewZ = FMath::FInterpTo(Location.Z, TargetZ, DeltaTime, Data->HeightInterpSpeed);
	CurrentPitch = FMath::FInterpTo(CurrentPitch, TargetPitch, DeltaTime, Data->TiltInterpSpeed);
	CurrentWaveRoll = FMath::FInterpTo(CurrentWaveRoll, TargetRoll, DeltaTime, Data->TiltInterpSpeed);
	CurrentListRoll = FMath::FInterpTo(CurrentListRoll, ListRollDeg, DeltaTime, Data->ListInterpSpeed);

	// Lashed follower (spec 7.2): carried by the leader, keeping a share of its own wave motion.
	const ATBShip* Ship = Cast<ATBShip>(GetOwner());
	const UTBShipLashComponent* Lash = Ship ? Ship->GetLash() : nullptr;
	LastMeanWaveHeight = MeanHeight;
	FTransform Follow;
	if (Lash && Lash->GetFollowTransform(Follow))
	{
		const UTBShipMovementComponent* LeaderMove = Lash->GetPartner() ? Lash->GetPartner()->GetShipMovement() : nullptr;
		const float LeaderMean = LeaderMove ? LeaderMove->GetMeanWaveHeight() : MeanHeight;
		TickFollower(Follow, TargetZ + (1.f - Data->LashedBobScale) * (LeaderMean - MeanHeight), DeltaTime);
		return;
	}

	// 3. Sail + rudder.
	const float Mass = FMath::Max(1.f, Data->Mass);
	// Flooding slows the ship; once it founders (control off) it only coasts.
	// Anchored (spec 7): the sails only strain against the rode; the ship swings on it instead (below).
	const UTBAnchorComponent* Anchor = Ship ? Ship->GetAnchor() : nullptr;
	const bool bAnchored = Anchor && Anchor->IsAnchored();
	const float TotalDrive = bControlEnabled && !bAnchored ? (DriveForce + DebugDriveForce) * FloodSpeedMultiplier : 0.f;
	ForwardSpeed += (TotalDrive - Data->Drag * ForwardSpeed * FMath::Abs(ForwardSpeed)) / Mass * DeltaTime;
	ForwardSpeed = FMath::Clamp(ForwardSpeed, 0.f, Data->MaxSpeed * FloodSpeedMultiplier); // no reversing under sail

	SidewaysSpeed *= FMath::Max(0.f, 1.f - Data->KeelGrip * DeltaTime);
	SidewaysSpeed += (bControlEnabled ? LeewayAccel : 0.f) * DeltaTime;

	// Soft grounding (Phase 3 spec 6): the shoaling sea bed drains way before the hull's sweep meets the shelf.
	Grounding = bControlEnabled ? ComputeGrounding(Location, Yaw, MeanHeight, *Data) : 0.f;
	if (Grounding > 0.f)
	{
		const float Keep = FMath::Max(0.f, 1.f - Data->GroundingDrag * Grounding * DeltaTime);
		ForwardSpeed *= Keep;
		SidewaysSpeed *= Keep;
	}

	// The sea current carries the ship on top of its own way (Phase 3 spec 1.3); it stays out of Forward/SidewaysSpeed.
	CurrentDrift = SampleCurrent(Location, *Data);

	float YawRate = bControlEnabled ? YawRateDeg + DebugYawRate : 0.f;
	if (bAnchored)
	{
		// Lie bow-to-current: the bow turns to point up-current.
		YawRate = 0.f;
		if (CurrentDrift.SizeSquared2D() > FMath::Square(AnchorSwingMinCurrent))
		{
			const float Target = FMath::RadiansToDegrees(FMath::Atan2(-CurrentDrift.Y, -CurrentDrift.X));
			YawRate = FMath::Clamp(FMath::FindDeltaAngleDegrees(Yaw, Target) * AnchorSwingGain, -Data->AnchorSwingSpeed, Data->AnchorSwingSpeed);
		}
	}
	const float NewYaw = Yaw + YawRate * DeltaTime;

	// 4. Integrate and sweep.
	const float Heel = bControlEnabled ? HeelRollDeg : 0.f;
	const FRotator NewRotation(CurrentPitch + SinkPitch, NewYaw, CurrentWaveRoll + Heel + CurrentListRoll + SinkRoll);
	const FVector Forward = FRotator(0.f, NewYaw, 0.f).Vector();
	const FVector Right = FRotator(0.f, NewYaw + 90.f, 0.f).Vector();

	FVector Move = Forward * ForwardSpeed + Right * SidewaysSpeed + CurrentDrift; // m/s
	if (bAnchored)
	{
		// The rode (spec 7, risk table): a velocity clamp before the move, not a position snap after it. At the end of the
		// rode the outward part of the motion is removed; beyond it (the island stepped) the ship is drawn back.
		FVector Off = Location - Anchor->GetAnchorPoint();
		Off.Z = 0.0;
		const float Dist = Off.Size();
		const float Rode = Anchor->GetRodeLength();
		if (Dist > 1.f && Dist >= Rode)
		{
			const FVector Out = Off / Dist;
			const float Outward = FVector::DotProduct(Move, Out);
			if (Outward > 0.f)
			{
				Move -= Out * Outward;
			}
			Move -= Out * FMath::Min((Dist - Rode) / TBShipMovement::CmPerMeter * RodePullBackRate, RodeMaxPullBack);
			// What the hull keeps as its own way after the rode took up the strain.
			const FVector Own = Move - CurrentDrift;
			ForwardSpeed = FMath::Max(0.f, static_cast<float>(FVector::DotProduct(Own, Forward)));
			SidewaysSpeed = static_cast<float>(FVector::DotProduct(Own, Right));
		}
	}
	FVector Delta = Move * TBShipMovement::CmPerMeter * DeltaTime;
	Delta.Z = NewZ - Location.Z;

	FHitResult Hit;
	// A foundering hull goes straight down: no sweep, so the water body's collision or the sea floor can't hold it up.
	SafeMoveUpdatedComponent(Delta, NewRotation, /*bSweep*/ bControlEnabled, Hit);
	if (Hit.IsValidBlockingHit() && NeverStopsShip(Hit.GetActor()))
	{
		// A person (a swimmer alongside, someone on a pier) never stops a ship: ignore them from now on and finish the
		// move. The character's own movement pushes it out of the hull. Nor does a cannonball passing through a hull the
		// flag rules protect (Phase 4 T6); a ball that strikes a hull ends there and stops colliding.
		UpdatedPrimitive->IgnoreActorWhenMoving(Hit.GetActor(), true);
		const FVector Rest = Delta * (1.f - Hit.Time);
		Hit = FHitResult();
		SafeMoveUpdatedComponent(Rest, NewRotation, /*bSweep*/ true, Hit);
	}
	const bool bBlocked = Hit.IsValidBlockingHit();
	if (bBlocked)
	{
		HandleBlockingHit(Hit, Forward, Right);
		// Slide along a shore, never up it: a hull meeting a sloping shelf would otherwise ride up the slope.
		FVector SlideNormal(Hit.Normal.X, Hit.Normal.Y, 0.0);
		SlideNormal = SlideNormal.GetSafeNormal();
		if (!SlideNormal.IsNearlyZero())
		{
			FVector Flat = Delta;
			Flat.Z = 0.0;
			SlideAlongSurface(Flat, 1.f - Hit.Time, SlideNormal, Hit, /*bHandleImpact*/ false);
		}
	}

	if (bControlEnabled)
	{
		// No climbing: a frame's move may not leave the hull higher than both where it started and where the sea holds it.
		// Aground, pushing out of a sloping shelf (and slides along it) lift the hull a little every frame, so without
		// this it ratchets up the slope. It is never pushed down, which would bury the bow and hide the bed from grounding.
		const FVector Now = UpdatedComponent->GetComponentLocation();
		const float Ceiling = FMath::Max(static_cast<float>(Location.Z), NewZ) + GroundedLiftTolerance;
		if (Now.Z > Ceiling)
		{
			UpdatedComponent->SetWorldLocation(FVector(Now.X, Now.Y, Ceiling), /*bSweep*/ false, nullptr, ETeleportType::None);
		}
	}

	// After a hit, HandleBlockingHit has taken the into-surface speed off the hull's own way.
	Velocity = (bBlocked ? Forward * ForwardSpeed + Right * SidewaysSpeed + CurrentDrift : Move) * TBShipMovement::CmPerMeter;
	Velocity.Z = 0.0;
	UpdateComponentVelocity();

	if (bLogMovement)
	{
		LogTimer += DeltaTime;
		if (LogTimer >= 1.f)
		{
			LogTimer = 0.f;
			const FVector L = UpdatedComponent->GetComponentLocation();
			UE_LOG(LogTidebound, Log, TEXT("%s: fwd %.2f m/s side %.2f m/s yaw %.1f pitch %.1f roll %.1f pos (%.1f, %.1f, %.1f) m, wave sampling %.1f us/tick"),
				*GetNameSafe(GetOwner()), ForwardSpeed, SidewaysSpeed, NewYaw, NewRotation.Pitch, NewRotation.Roll, L.X / 100.f, L.Y / 100.f, L.Z / 100.f,
				SampleTickCount > 0 ? SampleTimeAccum / SampleTickCount * 1.0e6 : 0.0);
			SampleTimeAccum = 0.0;
			SampleTickCount = 0;
		}
	}
}

void UTBShipMovementComponent::TickFollower(const FTransform& Follow, float TargetZ, float DeltaTime)
{
	const UTBShipData* Data = GetShipData();
	const FVector OldLocation = UpdatedComponent->GetComponentLocation();

	// XY and yaw from the leader's heading frame; height, pitch and roll are this hull's own (it floats on its own waves).
	FVector NewLocation = Follow.GetLocation();
	NewLocation.Z = FMath::FInterpTo(OldLocation.Z, static_cast<double>(TargetZ), static_cast<double>(DeltaTime), static_cast<double>(Data ? Data->HeightInterpSpeed : 3.f));
	const FRotator NewRotation(CurrentPitch + SinkPitch, Follow.Rotator().Yaw, CurrentWaveRoll + CurrentListRoll + SinkRoll);

	// Velocity from the intended move (characters aboard inherit it when they jump); keep the speeds so cutting free carries
	// on smoothly. Horizontal only, like a free ship's (the wave heave isn't velocity).
	const FVector Delta = NewLocation - OldLocation;
	Velocity = Delta / DeltaTime;
	Velocity.Z = 0.0;
	const FVector Forward = FRotator(0.f, NewRotation.Yaw, 0.f).Vector();
	const FVector Right = FRotator(0.f, NewRotation.Yaw + 90.f, 0.f).Vector();
	ForwardSpeed = FMath::Max(0.f, static_cast<float>(FVector::DotProduct(Velocity, Forward)) / TBShipMovement::CmPerMeter);
	SidewaysSpeed = static_cast<float>(FVector::DotProduct(Velocity, Right)) / TBShipMovement::CmPerMeter;

	// Swept like a free ship (the partner is ignored while lashed). People and shots never stop it, as in TickComponent.
	FHitResult Hit;
	SafeMoveUpdatedComponent(Delta, NewRotation, /*bSweep*/ true, Hit);
	if (Hit.IsValidBlockingHit() && NeverStopsShip(Hit.GetActor()))
	{
		UpdatedPrimitive->IgnoreActorWhenMoving(Hit.GetActor(), true);
		const FVector Rest = Delta * (1.f - Hit.Time);
		Hit = FHitResult();
		SafeMoveUpdatedComponent(Rest, NewRotation, /*bSweep*/ true, Hit);
	}
	if (Hit.IsValidBlockingHit())
	{
		// Fouled on a rock or a third ship: the lines part and this hull is free again (spec 7.2, decided at T10).
		// Holding it in place would let the leader drag it through; snapping it back would teleport it past the obstacle.
		if (ATBShip* Ship = Cast<ATBShip>(GetOwner()); Ship && Ship->GetLash())
		{
			Ship->GetLash()->CutLines(FString::Printf(TEXT("%s fouled on %s"), *Ship->GetName(), *GetNameSafe(Hit.GetActor())));
		}
		HandleBlockingHit(Hit, Forward, Right);
		SlideAlongSurface(Delta, 1.f - Hit.Time, Hit.Normal, Hit, /*bHandleImpact*/ false);
		Velocity = (Forward * ForwardSpeed + Right * SidewaysSpeed) * TBShipMovement::CmPerMeter;
	}
	UpdateComponentVelocity();
}

FVector UTBShipMovementComponent::SampleCurrent(const FVector& Location, const UTBShipData& Data)
{
	if (Data.CurrentScale <= 0.f)
	{
		return FVector::ZeroVector;
	}
	// Find the manager once, then retry every few seconds while there is none (most test maps have no current).
	if (!CurrentManager.IsValid())
	{
		CurrentSearchTimer -= GetWorld()->GetDeltaSeconds();
		if (CurrentSearchTimer > 0.f)
		{
			return FVector::ZeroVector;
		}
		CurrentSearchTimer = CurrentSearchInterval;
		CurrentManager = ATBCurrentManager::Find(this);
		if (!CurrentManager.IsValid())
		{
			return FVector::ZeroVector;
		}
	}
	FVector Current = CurrentManager->GetCurrentAt(Location) * Data.CurrentScale;
	Current.Z = 0.0;
	return Current;
}

void UTBShipMovementComponent::HandleBlockingHit(const FHitResult& Hit, const FVector& Forward, const FVector& Right)
{
	const FVector Normal = FVector(Hit.ImpactNormal.X, Hit.ImpactNormal.Y, 0.f).GetSafeNormal();
	if (Normal.IsNearlyZero())
	{
		return;
	}

	FVector Vel2D = Forward * ForwardSpeed + Right * SidewaysSpeed; // m/s
	const float IntoSurface = -FVector::DotProduct(Vel2D, Normal);
	if (IntoSurface > 0.f)
	{
		// Remove the into-surface component and keep a small bounce.
		Vel2D += Normal * IntoSurface * (1.f + CollisionRestitution);
	}
	ForwardSpeed = FMath::Max(0.f, FVector::DotProduct(Vel2D, Forward));
	SidewaysSpeed = FVector::DotProduct(Vel2D, Right);

	// Resting against a shore (the current pressing a drifting hull onto it) isn't a collision: no push-back or event.
	const float ImpactSpeed = FMath::Max(0.f, IntoSurface);
	if (ImpactSpeed < MinImpactSpeed)
	{
		return;
	}

	// Push the hull back off the surface so it does not grind along it.
	FHitResult PushHit;
	SafeMoveUpdatedComponent(Normal * CollisionPushBack, UpdatedComponent->GetComponentQuat(), true, PushHit);

	UE_LOG(LogTidebound, Log, TEXT("%s hit %s at %.2f m/s"), *GetNameSafe(GetOwner()), *GetNameSafe(Hit.GetActor()), ImpactSpeed);
	OnShipCollision.Broadcast(Hit, ImpactSpeed);
}
