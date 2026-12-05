#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TBGameMode.generated.h"

class ATBShip;
class ATBCharacter;
class ATBPlayerState;

/** A player who dropped out, whose character waits in the world for them (Phase 4 spec 8). */
USTRUCT()
struct FTBAwayPlayer
{
	GENERATED_BODY()

	/** Their player state, kept inactive: ships still name it as owner or crew. */
	UPROPERTY()
	TObjectPtr<ATBPlayerState> Player;

	UPROPERTY()
	TObjectPtr<ATBCharacter> Body;

	FString Name;
	FTimerHandle GraceTimer;
};

/**
 * Spawns the player sloop with the ship player controller.
 * Console:
 * - `tb.SpawnTarget [metres]` spawns TargetShipClass abeam of the player (starboard side).
 * - `tb.OnFoot [near|pier]` (test): leave the helm (no argument, same as E), or leave it and appear on the nearest
 *   other ship's deck (`near`) or on the actor tagged OnFootStartTag (`pier`). On foot, run it again to go back to
 *   your ship's helm.
 * - `tb.Grapple` (test): instantly lash your ship to the nearest other ship, or cut the lines if already lashed.
 * - `tb.TeleportAboard` (test): on foot, stand on the nearest ship's deck by its wheel.
 * - `tb.Away` (test): log the players whose characters wait out the disconnect grace.
 * Players who drop out keep their character in the world for UTBNetSettings::DisconnectGraceTime; rejoining with the same
 * name puts them back in it (spec 8).
 * With bStartAtHelm the player starts as its character standing at the ship's wheel, already sailing.
 */
UCLASS()
class TIDEBOUND_API ATBGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATBGameMode();

	/** Spawns a target ship DistanceCm to Player's starboard, on the same heading. Returns it, or null. */
	UFUNCTION(BlueprintCallable, Category = "Tidebound|Debug")
	ATBShip* SpawnTargetShip(APlayerController* Player, float DistanceCm);

	/** Ship spawned by tb.SpawnTarget (BP_Ship_Target; it possesses its own AI). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tidebound|Debug")
	TSubclassOf<ATBShip> TargetShipClass;

	/**
	 * Test: toggle Player between the ship and an on-foot character (tb.OnFoot). Where: "" = own deck, "near" = nearest
	 * other ship's deck, "pier" = the OnFootStartTag actor. Returns the pawn now possessed.
	 */
	UFUNCTION(BlueprintCallable, Category = "Tidebound|Debug")
	APawn* ToggleOnFoot(APlayerController* Player, const FString& Where);

	/**
	 * Test (tb.Grapple): lash Player's ship (the one at whose helm or on whose deck they are, else their home ship)
	 * straight into the lashed pose with the nearest other afloat ship, skipping range checks and the pull.
	 * If it is already lashed, cut the lines instead. Returns true if something changed.
	 */
	UFUNCTION(BlueprintCallable, Category = "Tidebound|Debug")
	bool ToggleGrapple(APlayerController* Player);

	/** Test (tb.TeleportAboard): put Player's on-foot character on the nearest afloat ship's deck, by its wheel (`free`: no player at its helm). */
	UFUNCTION(BlueprintCallable, Category = "Tidebound|Debug")
	bool TeleportAboard(APlayerController* Player, bool bFreeHelmOnly = false);

	/**
	 * Test (tb.Muster, Phase 4 T3): every other player leaves their helm (or wherever they are on foot) and stands on the deck
	 * of Player's ship (the one Player steers or stands on), in a line forward from OnFootDeckPoint. Returns how many came aboard.
	 */
	UFUNCTION(BlueprintCallable, Category = "Tidebound|Debug")
	int32 MusterAboard(APlayerController* Player);

	/** tb.Muster: fore-and-aft gap between the players it stands on the deck. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tidebound|Debug", meta = (ClampMin = "50", Units = "Centimeters"))
	float MusterSpacing = 150.f;

	/** Colours handed to joining players in order (ATBPlayerState; nameplates and pennants later). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tidebound|Players")
	TArray<FLinearColor> PlayerColors = {
		FLinearColor(0.80f, 0.20f, 0.15f), FLinearColor(0.15f, 0.45f, 0.80f), FLinearColor(0.20f, 0.65f, 0.25f), FLinearColor(0.90f, 0.70f, 0.15f),
		FLinearColor(0.60f, 0.30f, 0.70f), FLinearColor(0.95f, 0.50f, 0.20f), FLinearColor(0.30f, 0.75f, 0.75f), FLinearColor(0.85f, 0.85f, 0.85f) };

	/**
	 * Phase 3 prologue start (BP_TBGameMode_Prologue, L_Wreckfall): the player's pawn is the on-foot character
	 * (DefaultPawnClass), with no ship and no home ship, and it wakes at the start beach (UTBCharacterData::StartBeachTag)
	 * whatever the player start.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tidebound|Prologue")
	bool bStartOnBeach = false;

	/** The prologue the director runs in this mode (DA_Prologue). None = no prologue (L_SailTest). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tidebound|Prologue")
	TObjectPtr<class UTBPrologueData> PrologueData;

	/** Spawn the player's character at its ship's wheel and give it the helm (Phase 2). Off = Phase 1 style, ship only. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tidebound")
	bool bStartAtHelm = true;

	/** Hull-local point (X, Y) where tb.OnFoot near stands the character on a deck; the deck height is found by a trace. Keep clear of the boom. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tidebound|Debug")
	FVector2D OnFootDeckPoint = FVector2D(-200.0, 120.0);

	/** The player's on-foot character (BP_TBCharacter). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tidebound|Debug")
	TSubclassOf<ATBCharacter> OnFootCharacterClass;

	/** tb.OnFoot spawns the character standing on top of the first actor with this tag (e.g. the test pier). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tidebound|Debug")
	FName OnFootStartTag = TEXT("OnFootStart");

	/** tb.SpawnTarget distance when no argument is given. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tidebound|Debug", meta = (ClampMin = "0", Units = "Centimeters"))
	float DefaultSpawnTargetDistance = 25000.f;

	/**
	 * A player start counts as taken while any pawn is within this distance of it (Phase 4 T3). The engine's own check uses
	 * the default pawn's collision, which a ship's doesn't give it, so two players joining together could get the same start
	 * and the second ship would fail to spawn. If every start is taken, the engine's choice stands.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tidebound|Players", meta = (ClampMin = "0", Units = "Centimeters"))
	float PlayerStartClearance = 1500.f;

	/**
	 * Server, as Player's controller goes (ATBShipPlayerController::PawnLeavingGame): keep their character in the world for
	 * the grace time. At a helm they let go of it first and the ship furls its sails. False if there is no character to keep.
	 */
	bool KeepAway(APlayerController* Player);

	/** Player's player state belongs to a character waiting out the grace (so it isn't destroyed with its controller). */
	bool IsAway(const ATBPlayerState* Player) const;

	/** tb.Away: logs the waiting characters and their grace left. */
	void LogAway() const;

protected:
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual void FinishRestartPlayer(AController* NewPlayer, const FRotator& StartRotation) override;

private:
	/** A player rejoining with an away player's name: give them back that player state and, if it still lives, the character. */
	bool ResumeAway(APlayerController* NewPlayer);

	/** The grace ran out: the character drops its satchel and goes; the player state leaves its ships and goes. */
	void ExpireAway(ATBPlayerState* Player);

	UPROPERTY()
	TArray<FTBAwayPlayer> Away;

	/** Spawns OnFootCharacterClass at Ship's wheel and hands it the helm for Controller (no view blend). */
	ATBCharacter* SpawnHelmsman(ATBShip* Ship, AController* Controller);
};
