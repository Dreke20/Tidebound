#include "Ships/TBHullComponent.h"
#include "Ships/TBShip.h"
#include "Ships/TBShipData.h"
#include "Ships/TBShipMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "Tidebound.h"

UTBHullComponent::UTBHullComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics; // flood effects reach movement this frame
	SetIsReplicatedByDefault(true);
}

void UTBHullComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UTBHullComponent, HullHP);
	DOREPLIFETIME(UTBHullComponent, Flooding);
	DOREPLIFETIME(UTBHullComponent, Leaks);
	DOREPLIFETIME(UTBHullComponent, State);
	DOREPLIFETIME(UTBHullComponent, RepairLeakIndex);
	DOREPLIFETIME(UTBHullComponent, RepairElapsed);
}

void UTBHullComponent::MulticastHullHit_Implementation(FVector_NetQuantize10 LocalLocation, float Damage, bool bOpenedLeak)
{
	// Runs on the server too (in standalone, only there).
	const AActor* Owner = GetOwner();
	if (Owner && HasBegunPlay())
	{
		OnHullHit.Broadcast(this, Owner->GetActorTransform().TransformPosition(LocalLocation), Damage, bOpenedLeak);
	}
}

void UTBHullComponent::OnRep_State(ETBHullState OldState)
{
	ATBShip* Ship = GetShip();
	if (!Ship || !HasBegunPlay())
	{
		return;
	}
	// Collision isn't replicated: a sunk hull waiting to respawn mustn't block players or shots on this machine.
	Ship->SetActorEnableCollision(State != ETBHullState::Sunk);
	if (State == ETBHullState::Sinking && OldState == ETBHullState::Afloat)
	{
		Ship->SetAiming(false);
		OnSinkingStarted.Broadcast(this);
	}
	else if (State == ETBHullState::Sunk)
	{
		OnSunk.Broadcast(this);
	}
	else if (State == ETBHullState::Afloat && OldState != ETBHullState::Afloat)
	{
		OnRespawned.Broadcast(this);
	}
}

ATBShip* UTBHullComponent::GetShip() const
{
	return Cast<ATBShip>(GetOwner());
}

const UTBShipData* UTBHullComponent::GetShipData() const
{
	const ATBShip* Ship = GetShip();
	return Ship ? Ship->GetShipData() : nullptr;
}

bool UTBHullComponent::HasHullAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

float UTBHullComponent::GetMaxHullHP() const
{
	const UTBShipData* Data = GetShipData();
	return Data ? Data->MaxHullHP : 0.f;
}

void UTBHullComponent::BeginPlay()
{
	Super::BeginPlay();
	HullHP = GetMaxHullHP();
	if (const AActor* Owner = GetOwner())
	{
		SpawnTransform = Owner->GetActorTransform();
	}
}

float UTBHullComponent::GetTotalLeakRate() const
{
	float Total = 0.f;
	for (const FTBLeak& Leak : Leaks)
	{
		Total += Leak.Rate;
	}
	return Total;
}

float UTBHullComponent::GetRepairProgress() const
{
	const UTBShipData* Data = GetShipData();
	if (!IsRepairing() || !Data || Data->RepairTime <= 0.f)
	{
		return 0.f;
	}
	return FMath::Clamp(RepairElapsed / Data->RepairTime, 0.f, 1.f);
}

void UTBHullComponent::ApplyHit(FVector WorldLocation, FVector WorldNormal, float Damage, bool bCanLeak)
{
	const UTBShipData* Data = GetShipData();
	ATBShip* Ship = GetShip();
	if (!HasHullAuthority() || !Data || !Ship || State != ETBHullState::Afloat)
	{
		return;
	}

	HullHP = FMath::Max(0.f, HullHP - Damage);

	// Leak if the hole is at or below LeakHeight above the local wave surface.
	const UTBShipMovementComponent* Movement = Ship->GetShipMovement();
	const float SeaZ = Movement ? Movement->GetWaterHeightAt(WorldLocation) : Ship->GetActorLocation().Z;
	const bool bLeak = bCanLeak && WorldLocation.Z <= SeaZ + Data->LeakHeight;
	if (bLeak)
	{
		AddLeak(Ship->GetActorTransform().InverseTransformPosition(WorldLocation), *Data);
	}

	UE_LOG(LogTidebound, Log, TEXT("%s hull hit: -%.0f HP (%.0f/%.0f)%s, %d leak(s), flooding %.0f%%"),
		*GetNameSafe(Ship), Damage, HullHP, Data->MaxHullHP, bLeak ? TEXT(", leak") : TEXT(""), Leaks.Num(), Flooding * 100.f);
	MulticastHullHit(Ship->GetActorTransform().InverseTransformPosition(WorldLocation), Damage, bLeak); // OnHullHit everywhere

	if (HullHP <= 0.f)
	{
		StartSinking();
	}
}

void UTBHullComponent::AddLeak(const FVector& LocalPosition, const UTBShipData& Data)
{
	for (int32 i = 0; i < Leaks.Num(); ++i)
	{
		if (FVector::DistSquared(Leaks[i].LocalPosition, LocalPosition) <= FMath::Square(Data.LeakMergeRadius))
		{
			Leaks[i].Rate += Data.LeakRate; // the hole gets bigger
			return;
		}
	}
	FTBLeak& Leak = Leaks.AddDefaulted_GetRef();
	Leak.LocalPosition = LocalPosition;
	Leak.Rate = Data.LeakRate;
}

bool UTBHullComponent::RepairWorstLeak()
{
	if (!HasHullAuthority() || State != ETBHullState::Afloat || IsRepairing() || Leaks.Num() == 0)
	{
		return false;
	}
	int32 Worst = 0;
	for (int32 i = 1; i < Leaks.Num(); ++i)
	{
		if (Leaks[i].Rate > Leaks[Worst].Rate)
		{
			Worst = i;
		}
	}
	RepairLeakIndex = Worst;
	RepairElapsed = 0.f;
	return true;
}

float UTBHullComponent::GetLeakSideBalance() const
{
	float Total = 0.f;
	float Weighted = 0.f;
	for (const FTBLeak& Leak : Leaks)
	{
		Total += Leak.Rate;
		Weighted += Leak.Rate * FMath::Sign(Leak.LocalPosition.Y);
	}
	return Total > 0.f ? Weighted / Total : 0.f;
}

float UTBHullComponent::GetLeakEndBalance() const
{
	float Total = 0.f;
	float Weighted = 0.f;
	for (const FTBLeak& Leak : Leaks)
	{
		Total += Leak.Rate;
		Weighted += Leak.Rate * FMath::Sign(Leak.LocalPosition.X);
	}
	return Total > 0.f ? Weighted / Total : 0.f;
}

void UTBHullComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const UTBShipData* Data = GetShipData();
	if (!Data || !HasHullAuthority() || DeltaTime <= 0.f)
	{
		return;
	}

	switch (State)
	{
	case ETBHullState::Afloat:
		UpdateRepair(DeltaTime, *Data);
		UpdateFlooding(DeltaTime, *Data);
		PushFloodEffects(*Data);
		if (Flooding >= 1.f)
		{
			StartSinking();
		}
		break;
	case ETBHullState::Sinking:
		UpdateSinking(DeltaTime, *Data);
		break;
	case ETBHullState::Sunk:
		if (bRespawnAfterSinking)
		{
			RespawnTimer -= DeltaTime;
			if (RespawnTimer <= 0.f)
			{
				Respawn();
			}
		}
		break;
	}
}

void UTBHullComponent::UpdateRepair(float DeltaTime, const UTBShipData& Data)
{
	if (!IsRepairing())
	{
		return;
	}
	RepairElapsed += DeltaTime;
	if (RepairElapsed >= Data.RepairTime)
	{
		if (Leaks.IsValidIndex(RepairLeakIndex))
		{
			Leaks.RemoveAt(RepairLeakIndex);
		}
		RepairLeakIndex = INDEX_NONE;
		RepairElapsed = 0.f;
		UE_LOG(LogTidebound, Log, TEXT("%s: leak repaired, %d left, flooding %.0f%%"), *GetNameSafe(GetOwner()), Leaks.Num(), Flooding * 100.f);
	}
}

void UTBHullComponent::UpdateFlooding(float DeltaTime, const UTBShipData& Data)
{
	const float NetInflow = GetTotalLeakRate() - Data.PumpRate;
	Flooding = FMath::Clamp(Flooding + NetInflow / Data.FloodCapacity * DeltaTime, 0.f, 1.f);
}

void UTBHullComponent::PushFloodEffects(const UTBShipData& Data) const
{
	const ATBShip* Ship = GetShip();
	UTBShipMovementComponent* Movement = Ship ? Ship->GetShipMovement() : nullptr;
	if (!Movement)
	{
		return;
	}
	Movement->SetFloodEffects(Flooding * Data.MaxFloodSink, 1.f - Flooding * Data.FloodSpeedLoss);
	// Positive UE roll lowers starboard, so starboard leaks give positive list.
	Movement->SetListRoll(GetLeakSideBalance() * Data.MaxListDeg * Flooding);
}

void UTBHullComponent::StartSinking()
{
	if (State != ETBHullState::Afloat)
	{
		return;
	}
	State = ETBHullState::Sinking;
	SinkElapsed = 0.f;
	RepairLeakIndex = INDEX_NONE;

	// Go down by the end that took the water; with no leaks (HP ran out above the waterline) the bow goes first.
	const float EndBalance = GetLeakEndBalance();
	SinkPitchSign = EndBalance < 0.f ? 1.f : -1.f; // aft-heavy = bow rises (positive pitch)
	const float SideBalance = GetLeakSideBalance();
	SinkRollSign = SideBalance < 0.f ? -1.f : 1.f;

	if (ATBShip* Ship = GetShip())
	{
		if (UTBShipMovementComponent* Movement = Ship->GetShipMovement())
		{
			Movement->SetControlEnabled(false);
		}
		Ship->SetAiming(false);
	}
	UE_LOG(LogTidebound, Log, TEXT("%s is sinking (HP %.0f, flooding %.0f%%)"), *GetNameSafe(GetOwner()), HullHP, Flooding * 100.f);
	OnSinkingStarted.Broadcast(this);
}

void UTBHullComponent::UpdateSinking(float DeltaTime, const UTBShipData& Data)
{
	SinkElapsed += DeltaTime;
	const float Alpha = FMath::Clamp(SinkElapsed / Data.SinkDuration, 0.f, 1.f);
	// Slow start, then the hull goes quickly once it has lost its buoyancy.
	const float Depth = FMath::InterpEaseIn(0.f, 1.f, Alpha, Data.SinkDepthEaseExponent);
	const float Tilt = FMath::InterpEaseInOut(0.f, 1.f, Alpha, Data.SinkTiltEaseExponent);

	if (ATBShip* Ship = GetShip())
	{
		if (UTBShipMovementComponent* Movement = Ship->GetShipMovement())
		{
			Movement->SetSinkPose(SinkPitchSign * Data.SinkPitchDeg * Tilt, SinkRollSign * Data.SinkRollDeg * Tilt, Data.SinkDepth * Depth);
		}
	}

	if (Alpha >= 1.f)
	{
		FinishSinking();
	}
}

void UTBHullComponent::FinishSinking()
{
	State = ETBHullState::Sunk;
	UE_LOG(LogTidebound, Log, TEXT("%s sank"), *GetNameSafe(GetOwner()));
	OnSunk.Broadcast(this);

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}
	if (!bRespawnAfterSinking)
	{
		Owner->Destroy();
		return;
	}
	// Wait out the respawn delay hidden at the spawn point, so the camera isn't left on the sea floor.
	Owner->SetActorHiddenInGame(true);
	Owner->SetActorEnableCollision(false);
	Owner->TeleportTo(SpawnTransform.GetLocation(), SpawnTransform.Rotator(), /*bIsATest*/ false, /*bNoCheck*/ true);
	if (ATBShip* Ship = GetShip())
	{
		if (UTBShipMovementComponent* Movement = Ship->GetShipMovement())
		{
			Movement->ResetMotion();
			Movement->SetSinkPose(0.f, 0.f, 0.f);
			Movement->SetFloodEffects(0.f, 1.f);
			Movement->SetListRoll(0.f);
		}
	}
	RespawnTimer = RespawnDelay;
}

void UTBHullComponent::Respawn()
{
	ATBShip* Ship = GetShip();
	const UTBShipData* Data = GetShipData();
	if (!Ship || !Data)
	{
		return;
	}

	HullHP = Data->MaxHullHP;
	Flooding = 0.f;
	Leaks.Reset();
	RepairLeakIndex = INDEX_NONE;
	State = ETBHullState::Afloat;

	if (UTBShipMovementComponent* Movement = Ship->GetShipMovement())
	{
		Movement->SetControlEnabled(true);
	}
	PushFloodEffects(*Data);
	Ship->SetActorHiddenInGame(false);
	Ship->SetActorEnableCollision(true);

	UE_LOG(LogTidebound, Log, TEXT("%s respawned"), *GetNameSafe(Ship));
	OnRespawned.Broadcast(this);
}
