#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TBGameMode.generated.h"

class ATBShip;
class ATBCharacter;

/**
 * Spawns the player sloop with the ship player controller.
 * Console:
 * - `tb.SpawnTarget [metres]` spawns TargetShipClass abeam of the player (starboard side).
 * - `tb.OnFoot` (Phase 2 test, until T5's helm): leave the ship as the on-foot character at the actor tagged
 *   OnFootStartTag (else beside the ship); run it again to return to the ship.
 */
UCLASS()
class TIDEBOUND_API ATBGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATBGameMode();

	/** Spawns a target ship DistanceCm to the player's starboard, on the same heading. Returns it, or null. */
	UFUNCTION(BlueprintCallable, Category = "Tidebound|Debug")
	ATBShip* SpawnTargetShip(float DistanceCm);

	/** Ship spawned by tb.SpawnTarget (BP_Ship_Target; it possesses its own AI). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tidebound|Debug")
	TSubclassOf<ATBShip> TargetShipClass;

	/** Test: toggle between the ship and an on-foot character (tb.OnFoot). Returns the pawn now possessed. */
	UFUNCTION(BlueprintCallable, Category = "Tidebound|Debug")
	APawn* ToggleOnFoot();

	/** Character spawned by tb.OnFoot (BP_TBCharacter). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tidebound|Debug")
	TSubclassOf<ATBCharacter> OnFootCharacterClass;

	/** tb.OnFoot spawns the character standing on top of the first actor with this tag (e.g. the test pier). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tidebound|Debug")
	FName OnFootStartTag = TEXT("OnFootStart");

	/** tb.SpawnTarget distance when no argument is given. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tidebound|Debug", meta = (ClampMin = "0", Units = "Centimeters"))
	float DefaultSpawnTargetDistance = 25000.f;

private:
	UPROPERTY(Transient)
	TObjectPtr<ATBShip> OnFootReturnShip;
};
