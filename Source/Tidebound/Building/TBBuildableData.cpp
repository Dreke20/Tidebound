#include "Building/TBBuildableData.h"

FString UTBBuildableData::GetCostString() const
{
	TArray<FString> Parts;
	for (const FTBResourceAmount& Amount : Cost)
	{
		if (Amount.Resource && Amount.Count > 0)
		{
			Parts.Add(FString::Printf(TEXT("%d %s"), Amount.Count, *Amount.Resource->GetDisplayNameOrName().ToString()));
		}
	}
	return Parts.Num() > 0 ? FString::Join(Parts, TEXT(", ")) : FString(TEXT("free"));
}
