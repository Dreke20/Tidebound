#include "Core/TBPlayerState.h"
#include "Characters/TBCharacter.h"
#include "Characters/TBCharacterData.h"
#include "World/TBIsland.h"
#include "World/TBIslandData.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "Tidebound.h"

void ATBPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATBPlayerState, PlayerColor);
	DOREPLIFETIME_CONDITION(ATBPlayerState, ChartEntries, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ATBPlayerState, bHasCourse, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ATBPlayerState, CourseFrom, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ATBPlayerState, CourseTo, COND_OwnerOnly);
}

const FTBChartEntry* ATBPlayerState::FindChartEntry(const ATBIsland* Island) const
{
	return Island ? ChartEntries.FindByPredicate([Island](const FTBChartEntry& E) { return E.Island.Get() == Island; }) : nullptr;
}

bool ATBPlayerState::RecordSighting(ATBIsland* Island)
{
	UWorld* World = GetWorld();
	if (!HasAuthority() || !Island || !World)
	{
		return false;
	}
	if (UTBChartSubsystem* Chart = World->GetSubsystem<UTBChartSubsystem>())
	{
		Chart->MarkInSight(Island); // held still while anyone watches it
	}
	FVector Origin, Extent;
	Island->GetActorBounds(/*bOnlyCollidingComponents*/ true, Origin, Extent);
	FTBChartEntry* Entry = ChartEntries.FindByPredicate([Island](const FTBChartEntry& E) { return E.Island.Get() == Island; });
	const bool bNew = Entry == nullptr;
	if (bNew)
	{
		Entry = &ChartEntries.AddDefaulted_GetRef();
		Entry->Island = Island;
		Entry->Name = Island->GetDisplayName();
		UE_LOG(LogTidebound, Log, TEXT("%s charted %s at %s"), *GetPlayerName(), *Entry->Name.ToString(), *Origin.ToCompactString());
	}
	else if (Entry->Location.Equals(Origin, 1.f) && World->GetTimeSeconds() - Entry->SeenTime < 10.f)
	{
		return false; // nothing new to send
	}
	Entry->Location = Origin;
	Entry->HalfSize = FVector2D(Extent.X, Extent.Y);
	Entry->SeenTime = World->GetTimeSeconds(); // the server's clock: clients compare it with the synced time
	ForceNetUpdate();
	return bNew;
}

void ATBPlayerState::ForgetChart()
{
	if (HasAuthority())
	{
		ChartEntries.Reset();
		ClearCourse();
	}
}

void ATBPlayerState::SetCourse(const FVector& From, const FVector& To)
{
	if (HasAuthority() && FVector::DistSquared2D(From, To) >= 1.f)
	{
		CourseFrom = From;
		CourseTo = To;
		bHasCourse = true;
		ForceNetUpdate();
	}
}

void ATBPlayerState::ClearCourse()
{
	if (HasAuthority())
	{
		bHasCourse = false;
		ForceNetUpdate();
	}
}

void ATBPlayerState::ServerReportSighting_Implementation(ATBIsland* Island)
{
	const ATBCharacter* Char = Cast<ATBCharacter>(GetPawn());
	const UTBIslandData* Data = Island ? Island->GetIslandData() : nullptr;
	if (!Char || !Data)
	{
		return;
	}
	FVector Origin, Extent;
	Island->GetActorBounds(true, Origin, Extent);
	const FVector Eye = Char->GetActorLocation();
	const float DX = FMath::Max(FMath::Abs(Eye.X - Origin.X) - Extent.X, 0.f);
	const float DY = FMath::Max(FMath::Abs(Eye.Y - Origin.Y) - Extent.Y, 0.f);
	const UTBCharacterData* CharData = Char->GetCharacterData();
	const float Range = FMath::Max(Data->SightRange, CharData ? CharData->SpyglassRange : 0.f) + SightingReportSlack;
	if (DX * DX + DY * DY > Range * Range)
	{
		UE_LOG(LogTidebound, Warning, TEXT("%s reported sighting %s from too far; ignored."), *GetPlayerName(), *Island->GetName());
		return;
	}
	RecordSighting(Island);
}

void ATBPlayerState::ServerSetCourse_Implementation(FVector_NetQuantize From, FVector_NetQuantize To)
{
	SetCourse(From, To);
}

void ATBPlayerState::ServerClearCourse_Implementation()
{
	ClearCourse();
}

void ATBPlayerState::SetPlayerColor(const FLinearColor& Color)
{
	if (HasAuthority())
	{
		PlayerColor = Color;
		ForceNetUpdate();
	}
}

void ATBPlayerState::CopyProperties(APlayerState* PlayerState)
{
	Super::CopyProperties(PlayerState);
	if (ATBPlayerState* Other = Cast<ATBPlayerState>(PlayerState))
	{
		Other->PlayerColor = PlayerColor;
		Other->ChartEntries = ChartEntries;
		Other->bHasCourse = bHasCourse;
		Other->CourseFrom = CourseFrom;
		Other->CourseTo = CourseTo;
	}
}
