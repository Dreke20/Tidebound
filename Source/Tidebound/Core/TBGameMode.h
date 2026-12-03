#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TBGameMode.generated.h"

/** Phase 1 game mode: spawns the player sloop with the ship player controller. */
UCLASS()
class TIDEBOUND_API ATBGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATBGameMode();
};
