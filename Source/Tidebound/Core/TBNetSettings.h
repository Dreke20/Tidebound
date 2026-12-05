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

	/**
	 * Players standing on a ship (Phase 4 T3): the server takes the client's position if it is within this of its own and both
	 * have them on the same part of the same ship. Each client works out a ship's pitch and roll itself, so its deck is tilted
	 * a little differently from the server's at any moment, which moves an upright capsule a few centimetres in the deck's frame.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Characters", meta = (ClampMin = "0", Units = "Centimeters"))
	float ShipDeckNetTolerance = 25.f;

	/**
	 * Just off a ship (stepped or jumped over the side, falling): for this long the server takes the client's position within
	 * OffShipNetTolerance. Clients draw ships a little in the past, so in the world's frame a falling player is up to a ship's
	 * speed times that delay away from where the server has them, until they land or reach the water.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Characters", meta = (ClampMin = "0", Units = "Seconds"))
	float OffShipNetGraceTime = 1.5f;

	/** See OffShipNetGraceTime. About a fast ship's speed times (ShipNetInterpDelay + the worst one-way lag). */
	UPROPERTY(Config, EditAnywhere, Category = "Characters", meta = (ClampMin = "0", Units = "Centimeters"))
	float OffShipNetTolerance = 400.f;

	/**
	 * Swimmers: the server takes the client's height if it is within this of its own. Client and server sample the waves
	 * a few tenths of a second apart, so their surfaces differ a little; a tight check would correct every swimmer constantly.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Characters", meta = (ClampMin = "0", Units = "Centimeters"))
	float SwimNetHeightTolerance = 100.f;

	/**
	 * Swimmers: the server takes the client's position across the water if it is within this of its own. A swimmer brushing a
	 * moving hull is pushed by it, and each client draws that hull a little behind the server, so the push differs slightly.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Characters", meta = (ClampMin = "0", Units = "Centimeters"))
	float SwimNetTolerance = 50.f;

	/**
	 * The server lets a player use something this much further away than their reach (ships are drawn slightly behind
	 * the server on clients, so a target on another ship can look nearer than it is).
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Characters", meta = (ClampMin = "0", Units = "Centimeters"))
	float InteractReachSlack = 200.f;

	/** A climb a client starts is accepted if its start and end points are within this of the server's (in the hull's frame). */
	UPROPERTY(Config, EditAnywhere, Category = "Characters", meta = (ClampMin = "0", Units = "Centimeters"))
	float ClimbNetTolerance = 300.f;

	/**
	 * A player who drops out leaves their character in the world this long (spec 8). Rejoining with the same name within it
	 * puts them back in it; after it, the character drops a satchel with what it carried and is removed.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Players", meta = (ClampMin = "0", Units = "Seconds"))
	float DisconnectGraceTime = 60.f;

	/** Players the server lets in at once. */
	UPROPERTY(Config, EditAnywhere, Category = "Players", meta = (ClampMin = "1", ClampMax = "64"))
	int32 MaxPlayers = 8;

	/** A client that hears nothing from the server for this long shows "Connection lost - reconnecting". */
	UPROPERTY(Config, EditAnywhere, Category = "Players", meta = (ClampMin = "0", Units = "Seconds"))
	float ConnectionQuietNotice = 2.f;

	/** After the connection drops, the front-end rejoins the last address this many times before giving up. */
	UPROPERTY(Config, EditAnywhere, Category = "Players", meta = (ClampMin = "0", ClampMax = "20"))
	int32 ReconnectAttempts = 3;

	/** Seconds between those attempts. */
	UPROPERTY(Config, EditAnywhere, Category = "Players", meta = (ClampMin = "0", Units = "Seconds"))
	float ReconnectDelay = 3.f;

	virtual FName GetCategoryName() const override { return TEXT("Game"); }
};
