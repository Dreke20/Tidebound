#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "TBGameState.generated.h"

/**
 * Shared world state (Phase 4 spec 2). Holds the synced clock: the server's world time, smoothed on clients.
 * - Waves: each tick it sets the Water plugin's wave time to the synced time, so every machine sees the same sea and a
 *   ship's wave pose can be worked out locally.
 * - Wind and current are worked out from their level settings (seed, base, periods) and the synced time, so they
 *   match on every machine without sending them.
 */
UCLASS()
class TIDEBOUND_API ATBGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	ATBGameState();

	virtual void Tick(float DeltaSeconds) override;

	/** The synced clock in seconds: the server's world time (smoothed on clients). */
	double GetSyncedTime() const;

	/** The synced clock of WorldContextObject's world; its own world time if the game state isn't an ATBGameState. */
	static double GetSyncedTime(const UObject* WorldContextObject);

protected:
	/**
	 * How fast a client's clock offset eases toward the latest server time, per second (0 = never, large = jump).
	 * Smoothing hides the small jumps from each time update so waves don't twitch.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tidebound|Net", meta = (ClampMin = "0"))
	float ClockSmoothingRate = 2.f;

	/** An offset error bigger than this (seconds) is snapped at once instead of eased (on join, after a hitch). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tidebound|Net", meta = (ClampMin = "0", Units = "Seconds"))
	float ClockSnapError = 0.5f;

private:
	/** Client: synced time minus local world time, eased toward the server's. */
	double ClockOffset = 0.0;
	bool bClockOffsetValid = false;
};
