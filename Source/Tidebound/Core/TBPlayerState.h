#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "TBPlayerState.generated.h"

/**
 * Per-player state that everyone can see (Phase 4 spec 2). T1: the player's colour (for nameplates and the ship
 * pennant later). The PvP flag (T6) and the chart (T5) move here in their tasks. The name is APlayerState's.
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

protected:
	virtual void CopyProperties(APlayerState* PlayerState) override;

	UPROPERTY(Replicated, VisibleAnywhere, BlueprintReadOnly, Category = "Tidebound|Player")
	FLinearColor PlayerColor = FLinearColor::White;
};
