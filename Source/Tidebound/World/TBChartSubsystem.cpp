#include "World/TBChartSubsystem.h"
#include "World/TBIsland.h"
#include "World/TBIslandData.h"
#include "Characters/TBCharacter.h"
#include "Characters/TBCharacterData.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Core/TBPlayerState.h"
#include "Core/TBTestCommands.h"
#include "Tidebound.h"

namespace TBChartDebug
{
	static void ChartAllCommand(APlayerController& Player, const TArray<FString>& Args)
	{
		ATBPlayerState* PS = Player.GetPlayerState<ATBPlayerState>();
		for (TActorIterator<ATBIsland> It(Player.GetWorld()); PS && It; ++It)
		{
			PS->RecordSighting(*It);
		}
	}

	static void ChartForgetCommand(APlayerController& Player, const TArray<FString>& Args)
	{
		if (ATBPlayerState* PS = Player.GetPlayerState<ATBPlayerState>())
		{
			PS->ForgetChart();
		}
	}

	TBTestCommands::FAutoRegister CmdChartAll(
		TEXT("tb.ChartAll"),
		TEXT("Test: chart every island now, where it is (for the player who typed it)."),
		&ChartAllCommand);

	TBTestCommands::FAutoRegister CmdChartForget(
		TEXT("tb.ChartForget"),
		TEXT("Test: forget every charted island and the course line (for the player who typed it)."),
		&ChartForgetCommand);
}

UTBChartSubsystem* UTBChartSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UTBChartSubsystem>() : nullptr;
}

bool UTBChartSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UTBChartSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UTBChartSubsystem, STATGROUP_Tickables);
}

ATBPlayerState* UTBChartSubsystem::GetLocalPlayerState() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (const APlayerController* PC = It->Get(); PC && PC->IsLocalController())
		{
			return PC->GetPlayerState<ATBPlayerState>();
		}
	}
	return nullptr;
}

const TArray<FTBChartEntry>& UTBChartSubsystem::GetEntries() const
{
	static const TArray<FTBChartEntry> None;
	const ATBPlayerState* PS = GetLocalPlayerState();
	return PS ? PS->GetChartEntries() : None;
}

const FTBChartEntry* UTBChartSubsystem::FindEntry(const ATBIsland* Island) const
{
	const ATBPlayerState* PS = GetLocalPlayerState();
	return PS ? PS->FindChartEntry(Island) : nullptr;
}

bool UTBChartSubsystem::HasCourse() const
{
	const ATBPlayerState* PS = GetLocalPlayerState();
	return PS && PS->HasCourse();
}

FVector UTBChartSubsystem::GetCourseFrom() const
{
	const ATBPlayerState* PS = GetLocalPlayerState();
	return PS ? PS->GetCourseFrom() : FVector::ZeroVector;
}

FVector UTBChartSubsystem::GetCourseTo() const
{
	const ATBPlayerState* PS = GetLocalPlayerState();
	return PS ? PS->GetCourseTo() : FVector::ZeroVector;
}

void UTBChartSubsystem::MarkInSight(const ATBIsland* Island)
{
	if (const UWorld* World = GetWorld(); World && Island)
	{
		LastInSight.Add(const_cast<ATBIsland*>(Island), World->GetTimeSeconds());
	}
}

bool UTBChartSubsystem::Sight(ATBIsland* Island)
{
	UWorld* World = GetWorld();
	ATBPlayerState* PS = GetLocalPlayerState();
	if (!Island || !World || !PS)
	{
		return false;
	}
	const float Now = World->GetTimeSeconds();
	const bool bNew = !PS->FindChartEntry(Island) && !LastReported.Contains(Island);
	if (PS->HasAuthority())
	{
		PS->RecordSighting(Island);
	}
	else
	{
		// Report it now if it's new, then at most every SightingReportInterval while it stays in sight.
		const float* Last = LastReported.Find(Island);
		if (!Last || Now - *Last >= SightingReportInterval)
		{
			LastReported.Add(Island, Now);
			PS->ServerReportSighting(Island);
		}
	}
	if (bNew)
	{
		LastNewName = Island->GetDisplayName();
		LastNewTime = Now;
	}
	return bNew;
}

void UTBChartSubsystem::SetCourse(const FVector& From, const FVector& To)
{
	ATBPlayerState* PS = GetLocalPlayerState();
	if (!PS || FVector::DistSquared2D(From, To) < 1.f)
	{
		return;
	}
	if (PS->HasAuthority())
	{
		PS->SetCourse(From, To);
	}
	else
	{
		PS->ServerSetCourse(From, To);
	}
}

void UTBChartSubsystem::ClearCourse()
{
	if (ATBPlayerState* PS = GetLocalPlayerState())
	{
		if (PS->HasAuthority())
		{
			PS->ClearCourse();
		}
		else
		{
			PS->ServerClearCourse();
		}
	}
}

float UTBChartSubsystem::CompassBearing(const FVector& Direction)
{
	// +X north, +Y east: the bearing turns from +X toward +Y, the same way as actor yaw.
	return FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X)) + 360.f, 360.f);
}

float UTBChartSubsystem::GetCourseBearing() const
{
	return HasCourse() ? CompassBearing(GetCourseTo() - GetCourseFrom()) : 0.f;
}

bool UTBChartSubsystem::IsBeingWatched(const ATBIsland* Island) const
{
	const UWorld* World = GetWorld();
	const float* Seen = Island ? LastInSight.Find(TWeakObjectPtr<ATBIsland>(const_cast<ATBIsland*>(Island))) : nullptr;
	return World && Seen && World->GetTimeSeconds() - *Seen <= SeenRecentlyTime;
}

void UTBChartSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get(); PC && PC->IsLocalController() && PC->PlayerCameraManager)
		{
			UpdateSighting(PC, DeltaTime);
			break; // the local player (each machine works out its own; a dedicated server has none)
		}
	}
}

void UTBChartSubsystem::UpdateSighting(APlayerController* PC, float DeltaTime)
{
	const APlayerCameraManager* Cam = PC->PlayerCameraManager;
	const FVector Eye = Cam->GetCameraLocation();
	const FVector Fwd = Cam->GetCameraRotation().Vector();
	const float HalfFOV = FMath::DegreesToRadians(Cam->GetFOVAngle() * 0.5f);

	const ATBCharacter* Char = Cast<ATBCharacter>(PC->GetPawn());
	const UTBCharacterData* CharData = Char ? Char->GetCharacterData() : nullptr;
	const bool bSpyglass = Char && CharData && Char->IsSpyglassZoomed();

	ATBIsland* BestSpy = nullptr;
	float BestSpyAngle = UE_BIG_NUMBER;

	for (TActorIterator<ATBIsland> It(GetWorld()); It; ++It)
	{
		ATBIsland* Island = *It;
		const UTBIslandData* Data = Island->GetIslandData();
		if (!Data)
		{
			continue;
		}
		FVector Origin, Extent;
		Island->GetActorBounds(true, Origin, Extent);
		// Distance to the island's nearest edge (2D), and the view angle to its centre.
		const float DX = FMath::Max(FMath::Abs(Eye.X - Origin.X) - Extent.X, 0.f);
		const float DY = FMath::Max(FMath::Abs(Eye.Y - Origin.Y) - Extent.Y, 0.f);
		const float EdgeDist = FMath::Sqrt(DX * DX + DY * DY);
		const FVector ToCentre = Origin - Eye;
		const float CentreDist = FMath::Max(ToCentre.Size(), 1.f);
		const float Angle = FMath::Acos(FMath::Clamp(FVector::DotProduct(Fwd, ToCentre / CentreDist), -1.f, 1.f));
		const float BigRadius = FMath::Atan2(FMath::Max(Extent.X, Extent.Y), CentreDist);
		const float SmallRadius = FMath::Atan2(FMath::Min(Extent.X, Extent.Y), CentreDist);

		if (EdgeDist <= Data->SightRange && Angle <= HalfFOV + BigRadius)
		{
			Sight(Island); // seen unaided
			continue;
		}
		if (bSpyglass && EdgeDist <= CharData->SpyglassRange && Angle <= HalfFOV + SmallRadius && Angle < BestSpyAngle)
		{
			BestSpy = Island;
			BestSpyAngle = Angle;
		}
	}

	if (BestSpy != SightingTarget.Get())
	{
		SightingTarget = BestSpy;
		SightingProgress = 0.f;
	}
	if (BestSpy)
	{
		const float Time = CharData->SightTime;
		SightingProgress = Time > 0.f ? FMath::Min(1.f, SightingProgress + DeltaTime / Time) : 1.f;
		if (SightingProgress >= 1.f)
		{
			Sight(BestSpy); // and keeps the marker current while it stays in the glass
		}
	}
}
