#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "TBNetSettings.generated.h"

/** Project Settings > Game > Tidebound Net (Phase 4 spec 9). Network tuning shared by every ship and player. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Tidebound Net"))
class TIDEBOUND_API UTBNetSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** Ship state updates the server sends per second. */
	UPROPERTY(Config, EditAnywhere, Category = "Ships", meta = (ClampMin = "1", ClampMax = "60"))
	float ShipNetSendRate = 20.f;

	/**
	 * Clients show each ship this far behind the latest server state, interpolating between received states.
	 * Bigger hides more lag and packet loss; smaller is more responsive. Keep it above 1 / ShipNetSendRate.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Ships", meta = (ClampMin = "0", Units = "Seconds"))
	float ShipNetInterpDelay = 0.1f;

	/** When states stop arriving, a client carries a ship on along its last motion for at most this long, then holds it. */
	UPROPERTY(Config, EditAnywhere, Category = "Ships", meta = (ClampMin = "0", Units = "Seconds"))
	float ShipNetExtrapolateMax = 0.25f;

	/** States kept per ship on a client (about a second's worth is plenty). */
	UPROPERTY(Config, EditAnywhere, Category = "Ships", meta = (ClampMin = "2", ClampMax = "64"))
	int32 ShipNetBufferSize = 24;

	/** Ships stay relevant (sent) to players within this distance: the spyglass range, so a far sail can be sighted. */
	UPROPERTY(Config, EditAnywhere, Category = "Ships", meta = (ClampMin = "0", Units = "Centimeters"))
	float ShipNetCullDistance = 300000.f;

	virtual FName GetCategoryName() const override { return TEXT("Game"); }
};
