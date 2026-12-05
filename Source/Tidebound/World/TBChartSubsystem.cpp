#include "World/TBChartSubsystem.h"
#include "World/TBIsland.h"
#include "World/TBIslandData.h"
#include "Characters/TBCharacter.h"
#include "Characters/TBCharacterData.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Tidebound.h"

namespace TBChartDebug
{
	static void ChartAllCommand(const TArray<FString>& Args, UWorld* World)
	{
		UTBChartSubsystem* Chart = World ? World->GetSubsystem<UTBChartSubsystem>() : nullptr;
		if (!Chart)
		{
			return;
		}
		for (TActorIterator<ATBIsland> It(World); It; ++It)
		{
			Chart->Sight(*It);
		}
	}

	static void ChartForgetCommand(const TArray<FString>& Args, UWorld* World)
	{
		if (UTBChartSubsystem* Chart = World ? World->GetSubsystem<UTBChartSubsystem>() : nullptr)
		{
			Chart->Forget();
		}
	}

	FAutoConsoleCommandWithWorldAndArgs CmdChartAll(
		TEXT("tb.ChartAll"),
		TEXT("Test: chart every island now, where it is."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ChartAllCommand),
		ECVF_Cheat);

	FAutoConsoleCommandWithWorldAndArgs CmdChartForget(
		TEXT("tb.ChartForget"),
		TEXT("Test: forget every charted island and the course line."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ChartForgetCommand),
		ECVF_Cheat);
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

const FTBChartEntry* UTBChartSubsystem::FindEntry(const ATBIsland* Island) const
{
	return Island ? Entries.FindByPredicate([Island](const FTBChartEntry& E) { return E.Island.Get() == Island; }) : nullptr;
}

bool UTBChartSubsystem::Sight(ATBIsland* Island)
{
	UWorld* World = GetWorld();
	if (!Island || !World || World->GetNetMode() == NM_Client)
	{
		return false;
	}
	FVector Origin, Extent;
	Island->GetActorBounds(/*bOnlyCollidingComponents*/ true, Origin, Extent);
	const float Now = World->GetTimeSeconds();
	LastInSight.Add(Island, Now);

	FTBChartEntry* Entry = Entries.FindByPredicate([Island](const FTBChartEntry& E) { return E.Island.Get() == Island; });
	const bool bNew = Entry == nullptr;
	if (bNew)
	{
		Entry = &Entries.AddDefaulted_GetRef();
		Entry->Island = Island;
		Entry->Name = Island->GetDisplayName();
		LastNewName = Entry->Name;
		LastNewTime = Now;
		UE_LOG(LogTidebound, Log, TEXT("Charted %s at %s"), *Entry->Name.ToString(), *Origin.ToCompactString());
	}
	Entry->Location = Origin;
	Entry->HalfSize = FVector2D(Extent.X, Extent.Y);
	Entry->SeenTime = Now;
	return bNew;
}

void UTBChartSubsystem::Forget()
{
	Entries.Reset();
	LastInSight.Reset();
	ClearCourse();
	SightingTarget.Reset();
	SightingProgress = 0.f;
}

void UTBChartSubsystem::SetCourse(const FVector& From, const FVector& To)
{
	if (FVector::DistSquared2D(From, To) < 1.f)
	{
		return;
	}
	CourseFrom = From;
	CourseTo = To;
	bHasCourse = true;
}

void UTBChartSubsystem::ClearCourse()
{
	bHasCourse = false;
}

float UTBChartSubsystem::CompassBearing(const FVector& Direction)
{
	// +X north, +Y east: the bearing turns from +X toward +Y, the same way as actor yaw.
	return FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X)) + 360.f, 360.f);
}

float UTBChartSubsystem::GetCourseBearing() const
{
	return bHasCourse ? CompassBearing(CourseTo - CourseFrom) : 0.f;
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
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get(); PC && PC->IsLocalController() && PC->PlayerCameraManager)
		{
			UpdateSighting(PC, DeltaTime);
			break; // single player (see the class comment)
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
