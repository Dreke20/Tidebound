#include "World/TBWaterQuery.h"
#include "EngineUtils.h"
#include "WaterBodyActor.h"
#include "WaterBodyComponent.h"

UWaterBodyComponent* TBWater::FindOceanBody(const UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	UWaterBodyComponent* Found = nullptr;
	for (TActorIterator<AWaterBody> It(World); It; ++It)
	{
		UWaterBodyComponent* Component = It->GetWaterBodyComponent();
		if (!Component)
		{
			continue;
		}
		if (It->GetWaterBodyType() == EWaterBodyType::Ocean)
		{
			return Component;
		}
		if (!Found)
		{
			Found = Component; // keep searching for an ocean
		}
	}
	return Found;
}

float TBWater::SampleHeight(const UWaterBodyComponent* Body, const FVector& WorldLocation, bool bSimpleWaves, float Fallback)
{
	if (!Body)
	{
		return Fallback;
	}

	EWaterBodyQueryFlags Flags = EWaterBodyQueryFlags::ComputeLocation | EWaterBodyQueryFlags::IncludeWaves;
	if (bSimpleWaves)
	{
		Flags |= EWaterBodyQueryFlags::SimpleWaves;
	}

	const TValueOrError<FWaterBodyQueryResult, EWaterBodyQueryError> Result = Body->TryQueryWaterInfoClosestToWorldLocation(WorldLocation, Flags);
	if (!Result.HasValue())
	{
		return Fallback;
	}
	const FWaterBodyQueryResult& Query = Result.GetValue();
	// Inside an exclusion volume the wave data is invalid: use the calm water plane there.
	return Query.IsInExclusionVolume() ? Query.GetWaterPlaneLocation().Z : Query.GetWaterSurfaceLocation().Z;
}

float TBWater::SampleCalmHeight(const UWaterBodyComponent* Body, const FVector& WorldLocation, float Fallback)
{
	if (!Body)
	{
		return Fallback;
	}
	const TValueOrError<FWaterBodyQueryResult, EWaterBodyQueryError> Result = Body->TryQueryWaterInfoClosestToWorldLocation(WorldLocation, EWaterBodyQueryFlags::ComputeLocation);
	return Result.HasValue() ? Result.GetValue().GetWaterPlaneLocation().Z : Fallback;
}
