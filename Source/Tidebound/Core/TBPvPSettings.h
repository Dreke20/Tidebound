#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "TBPvPSettings.generated.h"

/**
 * Project Settings > Game > Tidebound PvP (Phase 4 spec 7, 9). The flag's timers, shared by every player.
 * Developer settings like UTBNetSettings rather than a DA_ asset: one set of rules for the whole server, kept in
 * Config/DefaultGame.ini.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Tidebound PvP"))
class TIDEBOUND_API UTBPvPSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** Seconds from pressing the flag key to flying your colours. */
	UPROPERTY(Config, EditAnywhere, Category = "Flag", meta = (ClampMin = "0", Units = "Seconds"))
	float FlagRaiseTime = 10.f;

	/** Seconds from pressing the flag key to striking your colours. The flag still flies (you can be harmed) until then. */
	UPROPERTY(Config, EditAnywhere, Category = "Flag", meta = (ClampMin = "0", Units = "Seconds"))
	float FlagLowerTime = 60.f;

	/** The flag can't be lowered within this long of harming another player or being harmed by one. */
	UPROPERTY(Config, EditAnywhere, Category = "Flag", meta = (ClampMin = "0", Units = "Seconds"))
	float FlagCombatLock = 60.f;

	/** A player adds crew (G) by looking at another player within this distance. */
	UPROPERTY(Config, EditAnywhere, Category = "Crew", meta = (ClampMin = "0", Units = "Centimeters"))
	float AddCrewRange = 600.f;

	virtual FName GetCategoryName() const override { return TEXT("Game"); }
};
