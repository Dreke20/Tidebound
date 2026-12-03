#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "TBShipPlayerController.generated.h"

/**
 * Translates Enhanced Input into ship component commands (SetSailLevel, SetRudder, FireSide...).
 * Input bindings and aim-mode camera switching arrive in T7 / T11.
 */
UCLASS()
class TIDEBOUND_API ATBShipPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ATBShipPlayerController();
};
