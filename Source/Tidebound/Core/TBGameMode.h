#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TBGameMode.generated.h"

class ATBShip;

/**
 * Phase 1 game mode: spawns the player sloop with the ship player controller.
 * Console: `tb.SpawnTarget [metres]` spawns TargetShipClass abeam of the player (starboard side).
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

	/** tb.SpawnTarget distance when no argument is given. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tidebound|Debug", meta = (ClampMin = "0", Units = "Centimeters"))
	float DefaultSpawnTargetDistance = 25000.f;
};
