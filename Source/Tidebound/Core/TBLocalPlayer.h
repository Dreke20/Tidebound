#pragma once

#include "CoreMinimal.h"
#include "Engine/LocalPlayer.h"
#include "TBLocalPlayer.generated.h"

/**
 * The engine puts the local player's nickname into the join URL as Name=, over any Name= the game gave it. This returns
 * the name typed in the front-end (UTBGameInstance::PlayerName) once one has been chosen this run, so the server sees it
 * (and a returning player gets their character back by it, spec 8). Until then the online nickname, as before.
 */
UCLASS()
class TIDEBOUND_API UTBLocalPlayer : public ULocalPlayer
{
	GENERATED_BODY()

public:
	virtual FString GetNickname() const override;
};
