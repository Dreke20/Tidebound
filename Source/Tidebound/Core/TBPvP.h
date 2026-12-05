#pragma once

#include "CoreMinimal.h"

class AActor;
class ATBShip;
class ATBCharacter;
class ATBPlayerState;
class UWorld;

/** What an act by one player against a ship would be (Phase 4 spec 7). */
enum class ETBHarm : uint8
{
	Allowed,   // fair game: an AI ship, or every player involved has their flag up (and so does the attacker)
	Friendly,  // the ship is the attacker's own or one they crew: never harmed by them
	Protected  // a player involved (the owner, or someone aboard) isn't flagged, or the attacker isn't
};

/**
 * The mutual-flag rules (Phase 4 spec 1.5, 7), in one place for the guns, the grapples and the helm.
 * A null player is the AI: AI ships are always hostile and always fair game.
 * Runs on any machine (clients use it for prompts); the server's answer is the one that counts.
 */
namespace TBPvP
{
	/** The player behind a pawn or controller (a character, a ship at whose helm a player stands), or null. */
	TIDEBOUND_API ATBPlayerState* GetPlayer(const AActor* PawnOrController);

	/**
	 * The player a character is: its own player state, or for a helmsman (whose controller possesses the ship, leaving the
	 * character without one) the ship's.
	 */
	TIDEBOUND_API ATBPlayerState* GetCharacterPlayer(const ATBCharacter* Character);

	/** The player firing a ship's guns: whoever possesses it from the helm, or null for an AI or an unmanned ship. */
	TIDEBOUND_API ATBPlayerState* GetShipCommander(const ATBShip* Ship);

	/** The ship a character is on, at the helm of or climbing (the server's aboard tracking, else the movement base). */
	TIDEBOUND_API ATBShip* GetShipUnder(const ATBCharacter* Character);

	/** A and B are on one side: the same player, or owner and crew (or crewmates) of one ship. */
	TIDEBOUND_API bool AreAllies(const ATBPlayerState* A, const ATBPlayerState* B);

	/** The players a ship's harm reaches: its owner and every player aboard. */
	TIDEBOUND_API void GetShipPlayers(const ATBShip* Ship, TArray<ATBPlayerState*>& OutPlayers);

	/** Whether Attacker may harm Victim: allies never; otherwise both flags must be up. A null on either side (AI) may. */
	TIDEBOUND_API bool MayHarmPlayer(const ATBPlayerState* Attacker, const ATBPlayerState* Victim);

	/** What Attacker firing on, ramming, grappling or capturing Ship would be. */
	TIDEBOUND_API ETBHarm CheckShip(const ATBPlayerState* Attacker, const ATBShip* Ship);

	/** Server: Attacker has harmed Ship. Starts the combat lock for the attacker and every other player involved. */
	TIDEBOUND_API void NoteShipHarmed(ATBPlayerState* Attacker, const ATBShip* Ship);
}
