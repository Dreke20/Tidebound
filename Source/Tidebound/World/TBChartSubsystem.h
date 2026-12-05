#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TBChartSubsystem.generated.h"

class ATBIsland;
class APlayerController;
class ATBPlayerState;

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
 * - Phase 4: the chart is per player and lives in the local player's ATBPlayerState. This subsystem works out the local
 *   player's sightings, reports them to the server (which charts the island where it is then) and reads the chart back.
 *   On the server it also remembers which islands anyone has in sight, so they don't drift while watched.
 * Console: tb.ChartAll (chart every island now), tb.ChartForget (both run on the server for the player who typed them).
 */
UCLASS()
class TIDEBOUND_API UTBChartSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	static UTBChartSubsystem* Get(const UObject* WorldContextObject);

	// ---- Commands (the local player) ----

	/** The local player sights Island: chart it where it is now (or update its marker). True if it was not charted before. */
	UFUNCTION(BlueprintCallable, Category = "Chart")
	bool Sight(ATBIsland* Island);

	/** Server: someone has Island in sight now (it holds still for SeenRecentlyTime). */
	void MarkInSight(const ATBIsland* Island);

	/** The player's course line, from one point to another (world; Z ignored). */
	UFUNCTION(BlueprintCallable, Category = "Chart")
	void SetCourse(const FVector& From, const FVector& To);

	UFUNCTION(BlueprintCallable, Category = "Chart")
	void ClearCourse();

	// ---- State (the local player's chart) ----

	const TArray<FTBChartEntry>& GetEntries() const;
	const FTBChartEntry* FindEntry(const ATBIsland* Island) const;

	UFUNCTION(BlueprintPure, Category = "Chart")
	bool IsCharted(const ATBIsland* Island) const { return FindEntry(Island) != nullptr; }

	/** True if a player has had the island in sight within the last SeenRecentlyTime (it doesn't drift while watched). */
	bool IsBeingWatched(const ATBIsland* Island) const;

	UFUNCTION(BlueprintPure, Category = "Chart")
	bool HasCourse() const;

	FVector GetCourseFrom() const;
	FVector GetCourseTo() const;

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

	/** A client reports an island it keeps in sight at most this often (s). */
	float SightingReportInterval = 1.f;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void UpdateSighting(APlayerController* PC, float DeltaTime);

	/** The local player's state (null on a dedicated server, or before it has replicated). */
	ATBPlayerState* GetLocalPlayerState() const;

	TMap<TWeakObjectPtr<ATBIsland>, float> LastInSight; // world time (server: anyone's sighting)
	TMap<TWeakObjectPtr<ATBIsland>, float> LastReported; // world time (client: last report sent)

	TWeakObjectPtr<ATBIsland> SightingTarget;
	float SightingProgress = 0.f;

	FText LastNewName;
	float LastNewTime = -1000.f;
};
