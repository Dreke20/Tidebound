#pragma once

#include "CoreMinimal.h"

class UWaterBodyComponent;
class UWorld;

/** Shared Water plugin queries, so ships, shots and the arc preview all agree on where the surface is. */
namespace TBWater
{
	/** The ocean water body in the world, or the first water body if there is no ocean. Null if none. */
	TIDEBOUND_API UWaterBodyComponent* FindOceanBody(const UWorld* World);

	/**
	 * Water surface height (cm) at a world XY, including waves.
	 * Returns Fallback when Body is null or the query fails; inside an exclusion volume returns the calm water plane.
	 */
	TIDEBOUND_API float SampleHeight(const UWaterBodyComponent* Body, const FVector& WorldLocation, bool bSimpleWaves, float Fallback);

	/** Calm sea level (cm) at a world XY: the water plane without waves (wading depth in the shallows). Fallback if none. */
	TIDEBOUND_API float SampleCalmHeight(const UWaterBodyComponent* Body, const FVector& WorldLocation, float Fallback);
}
