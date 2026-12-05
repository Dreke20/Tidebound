#include "Core/TBGameState.h"
#include "Engine/World.h"
#include "WaterSubsystem.h"

ATBGameState::ATBGameState()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics; // before ships sample the waves
}

void ATBGameState::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (!HasAuthority())
	{
		const double Local = World->GetTimeSeconds();
		const double Wanted = GetServerWorldTimeSeconds() - Local;
		if (!bClockOffsetValid || FMath::Abs(Wanted - ClockOffset) > ClockSnapError)
		{
			ClockOffset = Wanted;
			bClockOffsetValid = true;
		}
		else
		{
			ClockOffset += (Wanted - ClockOffset) * FMath::Clamp(ClockSmoothingRate * DeltaSeconds, 0.f, 1.f);
		}
	}
	if (UWaterSubsystem* Water = UWaterSubsystem::GetWaterSubsystem(World))
	{
		Water->SetSmoothedWorldTimeSeconds(static_cast<float>(GetSyncedTime()));
	}
}

double ATBGameState::GetSyncedTime() const
{
	const UWorld* World = GetWorld();
	const double Local = World ? World->GetTimeSeconds() : 0.0;
	return HasAuthority() || !bClockOffsetValid ? Local : Local + ClockOffset;
}

double ATBGameState::GetSyncedTime(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return 0.0;
	}
	if (const ATBGameState* GameState = World->GetGameState<ATBGameState>())
	{
		return GameState->GetSyncedTime();
	}
	return World->GetTimeSeconds();
}
