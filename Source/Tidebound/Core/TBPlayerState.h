#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "World/TBChartSubsystem.h"
#include "TBPlayerState.generated.h"

class ATBIsland;
class ATBCharacter;

/** The PvP flag (Phase 4 spec 7). Raising and Lowering take time; the flag counts as flying while Up or Lowering. */
UENUM(BlueprintType)
enum class ETBFlagState : uint8
{
	Down,
	Raising,
	Up,
	Lowering
};

/**
 * Per-player state (Phase 4 spec 2). The name is APlayerState's.
 * - T1: the player's colour (for nameplates and the ship pennant later), seen by everyone.
 * - T5: the player's chart (islands sighted, where each was when last seen, the course line), sent only to its player.
 *   Each client works out its own sightings (UTBChartSubsystem) and reports them; the server charts the island where it
 *   is now.
 * - T6: the PvP flag (spec 7), seen by everyone: raising and lowering take UTBPvPSettings' times, and it can't be lowered
 *   within FlagCombatLock of harming or being harmed by another player (TBPvP). Crew (G) is added through ServerToggleCrew.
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

	// ---- PvP flag (T6) ----

	UFUNCTION(BlueprintPure, Category = "Tidebound|PvP")
	ETBFlagState GetFlagState() const { return FlagState; }

	/** The flag flies: Up, or still Lowering. Harm between players needs both flags flying. */
	UFUNCTION(BlueprintPure, Category = "Tidebound|PvP")
	bool IsFlagged() const { return FlagState == ETBFlagState::Up || FlagState == ETBFlagState::Lowering; }

	/** Seconds until a raise or lower finishes (0 when Up or Down). Uses the synced clock, so it reads right on clients. */
	UFUNCTION(BlueprintPure, Category = "Tidebound|PvP")
	float GetFlagSecondsLeft() const;

	/**
	 * Command (authority): the flag key. Down starts raising, Up starts lowering (refused in the combat lock); pressed again
	 * mid-way it goes back. Returns false if refused; OutWhy then says why.
	 */
	bool ToggleFlag(FText* OutWhy = nullptr);

	/** Command (authority): set the flag at once, no timer (tests: tb.Flag). */
	void SetFlagNow(bool bUp);

	/** Server: this player has harmed, or been harmed by, another player now (the combat lock). */
	void NoteCombat();

	/** Server: seconds left in the combat lock (0 = free to lower). */
	float GetCombatLockLeft() const;

	UFUNCTION(Server, Reliable)
	void ServerToggleFlag();

	/** The flag key on the owning client: at once on the server, otherwise through ServerToggleFlag. */
	void RequestToggleFlag();

	// ---- Crew (T6) ----

	/**
	 * Server: add Target to the crew of this player's ship, or take them off it if they are crew already. The ship is the one
	 * this player stands on if they own it, else the nearest ship they own. Target must be within UTBPvPSettings::AddCrewRange.
	 */
	bool ToggleCrew(ATBPlayerState* Target, FText* OutWhy = nullptr);

	UFUNCTION(Server, Reliable)
	void ServerToggleCrew(ATBPlayerState* Target);

	/** The crew key on the owning client, with the player looked at. */
	void RequestToggleCrew(ATBPlayerState* Target);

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

	/** Its player left: kept (inactive) while their character waits out the disconnect grace, else destroyed as usual. */
	virtual void OnDeactivated() override;

	UPROPERTY(Replicated, VisibleAnywhere, BlueprintReadOnly, Category = "Tidebound|PvP")
	ETBFlagState FlagState = ETBFlagState::Down;

	/** Synced server time (ATBGameState) the current raise or lower finishes. */
	UPROPERTY(Replicated)
	double FlagChangeEndTime = 0.0;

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

private:
	/** Server: a raise or lower ran its time. */
	void FinishFlagChange();

	/** Tell the owning player something (the HUD's notice line). */
	void Notify(const FText& Text) const;

	FTimerHandle FlagTimer;

	/** Server world time of the last harm given or taken (the combat lock). */
	double LastCombatTime = -1.0e9;
};
