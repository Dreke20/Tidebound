#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TBChartSubsystem.generated.h"

class ATBIsland;
class APlayerController;

/** One charted island, as it was when last seen. */
USTRUCT(BlueprintType)
struct FTBChartEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Chart")
	TWeakObjectPtr<ATBIsland> Island;

	UPROPERTY(BlueprintReadOnly, Category = "Chart")
	FText Name;

	/** Centre of the island's bounds when last seen (world). */
	UPROPERTY(BlueprintReadOnly, Category = "Chart")
	FVector Location = FVector::ZeroVector;

	/** Half size of the island's bounds (X north, Y east), cm. */
	UPROPERTY(BlueprintReadOnly, Category = "Chart")
	FVector2D HalfSize = FVector2D::ZeroVector;

	/** World time when last seen. */
	UPROPERTY(BlueprintReadOnly, Category = "Chart")
	float SeenTime = 0.f;
};

/**
 * The chart (Phase 3 spec 8): which islands you have sighted, where each was when last seen, and the course line.
 * - Sighting (checked every frame from each local player's camera; no line-of-sight trace):
 *   unaided, an island within its SightRange and in the view cone is charted at once;
 *   through the spyglass (on foot, zoomed), one within SpyglassRange held near the centre of view for SightTime.
 *   Sighting again moves the marker to where the island is now.
 * - North is world +X, east +Y (the editor's top view). Bearings are compass degrees: 0 north, 90 east.
 * - Phase 3 is single player: the chart is the world's, not per player (Phase 4 moves it to the player state).
 * Console: tb.ChartAll (chart every island now), tb.ChartForget.
 */
UCLASS()
class TIDEBOUND_API UTBChartSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	static UTBChartSubsystem* Get(const UObject* WorldContextObject);

	// ---- Commands (authority) ----

	/** Chart Island where it is now (or update its marker). Returns true if it was not charted before. */
	UFUNCTION(BlueprintCallable, Category = "Chart")
	bool Sight(ATBIsland* Island);

	/** Forget everything charted (tb.ChartForget). */
	void Forget();

	/** The player's course line, from one point to another (world; Z ignored). */
	UFUNCTION(BlueprintCallable, Category = "Chart")
	void SetCourse(const FVector& From, const FVector& To);

	UFUNCTION(BlueprintCallable, Category = "Chart")
	void ClearCourse();

	// ---- State ----

	const TArray<FTBChartEntry>& GetEntries() const { return Entries; }
	const FTBChartEntry* FindEntry(const ATBIsland* Island) const;

	UFUNCTION(BlueprintPure, Category = "Chart")
	bool IsCharted(const ATBIsland* Island) const { return FindEntry(Island) != nullptr; }

	/** True if a player has had the island in sight within the last SeenRecentlyTime (it doesn't drift while watched). */
	bool IsBeingWatched(const ATBIsland* Island) const;

	UFUNCTION(BlueprintPure, Category = "Chart")
	bool HasCourse() const { return bHasCourse; }

	FVector GetCourseFrom() const { return CourseFrom; }
	FVector GetCourseTo() const { return CourseTo; }

	/** Compass bearing of the course line, 0..360 (0 = north). */
	UFUNCTION(BlueprintPure, Category = "Chart")
	float GetCourseBearing() const;

	/** Compass bearing (0 = north = +X, 90 = east = +Y) of a horizontal direction. */
	static float CompassBearing(const FVector& Direction);

	/** The island the spyglass is held on (null if none) and how far the sighting has got (0..1). */
	ATBIsland* GetSightingTarget() const { return SightingTarget.Get(); }
	float GetSightingProgress() const { return SightingProgress; }

	/** The island most recently charted for the first time, and when (for the "Charted ..." line). */
	FText GetLastNewlyChartedName() const { return LastNewName; }
	float GetLastNewlyChartedTime() const { return LastNewTime; }

	/** An island counts as watched for this long after it was last in sight. */
	float SeenRecentlyTime = 2.f;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void UpdateSighting(APlayerController* PC, float DeltaTime);

	TArray<FTBChartEntry> Entries;
	TMap<TWeakObjectPtr<ATBIsland>, float> LastInSight; // world time

	bool bHasCourse = false;
	FVector CourseFrom = FVector::ZeroVector;
	FVector CourseTo = FVector::ZeroVector;

	TWeakObjectPtr<ATBIsland> SightingTarget;
	float SightingProgress = 0.f;

	FText LastNewName;
	float LastNewTime = -1000.f;
};
