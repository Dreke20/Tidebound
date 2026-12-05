#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "World/TBChartSubsystem.h"
#include "TBPlayerState.generated.h"

class ATBIsland;

/**
 * Per-player state (Phase 4 spec 2). The name is APlayerState's.
 * - T1: the player's colour (for nameplates and the ship pennant later), seen by everyone.
 * - T5: the player's chart (islands sighted, where each was when last seen, the course line), sent only to its player.
 *   Each client works out its own sightings (UTBChartSubsystem) and reports them; the server charts the island where it
 *   is now. The PvP flag comes in T6.
 */
UCLASS()
class TIDEBOUND_API ATBPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category = "Tidebound|Player")
	FLinearColor GetPlayerColor() const { return PlayerColor; }

	/** Server only. */
	void SetPlayerColor(const FLinearColor& Color);

	// ---- Chart (T5) ----

	const TArray<FTBChartEntry>& GetChartEntries() const { return ChartEntries; }
	const FTBChartEntry* FindChartEntry(const ATBIsland* Island) const;

	bool HasCourse() const { return bHasCourse; }
	FVector GetCourseFrom() const { return CourseFrom; }
	FVector GetCourseTo() const { return CourseTo; }

	/** Server: chart Island where it is now (or move its marker). Returns true if it was not charted before. */
	bool RecordSighting(ATBIsland* Island);

	/** Server: forget the whole chart and the course (tb.ChartForget). */
	void ForgetChart();

	/** Server: the course line (world; Z ignored). */
	void SetCourse(const FVector& From, const FVector& To);
	void ClearCourse();

	/** Client to server: this player has Island in sight. Checked against the pawn's sight range. */
	UFUNCTION(Server, Reliable)
	void ServerReportSighting(ATBIsland* Island);

	UFUNCTION(Server, Reliable)
	void ServerSetCourse(FVector_NetQuantize From, FVector_NetQuantize To);

	UFUNCTION(Server, Reliable)
	void ServerClearCourse();

	/** A client's sighting is accepted if the island's edge is within this of the pawn (cm, past the spyglass range). */
	UPROPERTY(EditDefaultsOnly, Category = "Tidebound|Chart", meta = (ClampMin = "0", Units = "Centimeters"))
	float SightingReportSlack = 5000.f;

protected:
	virtual void CopyProperties(APlayerState* PlayerState) override;

	UPROPERTY(Replicated, VisibleAnywhere, BlueprintReadOnly, Category = "Tidebound|Player")
	FLinearColor PlayerColor = FLinearColor::White;

	UPROPERTY(Replicated)
	TArray<FTBChartEntry> ChartEntries;

	UPROPERTY(Replicated)
	bool bHasCourse = false;

	UPROPERTY(Replicated)
	FVector_NetQuantize CourseFrom = FVector::ZeroVector;

	UPROPERTY(Replicated)
	FVector_NetQuantize CourseTo = FVector::ZeroVector;
};
