#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Engine/EngineBaseTypes.h"
#include "TBGameInstance.generated.h"

class UNetDriver;

/**
 * Host, join and reconnect (Phase 4 spec 8, T7). Lives for the whole run, so it remembers the player's name and the
 * last address (saved to GameUserSettings.ini) and, when a connection drops, rejoins that address a few times
 * (UTBNetSettings::ReconnectAttempts) from the front-end before giving up.
 */
UCLASS(Config = GameUserSettings)
class TIDEBOUND_API UTBGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;
	virtual void Shutdown() override;
	/** A map finished loading: arriving in a server's world ends any join or reconnect in progress. */
	virtual void LoadComplete(const float LoadTime, const FString& MapName) override;

	/** Start a listen server on HostMap as PlayerName. */
	UFUNCTION(BlueprintCallable, Category = "Tidebound|Net")
	void Host(const FString& InPlayerName);

	/** Join a server at Address ("host" or "host:port") as PlayerName. */
	UFUNCTION(BlueprintCallable, Category = "Tidebound|Net")
	void Join(const FString& Address, const FString& InPlayerName);

	/** Leave the game for the front-end (the server keeps your character for the disconnect grace). */
	UFUNCTION(BlueprintCallable, Category = "Tidebound|Net")
	void LeaveToFrontEnd();

	UFUNCTION(BlueprintCallable, Category = "Tidebound|Net")
	void QuitGame();

	/** Called by the front-end each frame: runs a pending reconnect when its delay is up. */
	void TickReconnect();

	/** The line the front-end shows under its buttons ("Waiting for server", "Connection lost - reconnecting", errors). */
	const FText& GetStatus() const { return Status; }
	bool IsReconnecting() const { return ReconnectAttemptsLeft > 0 && !ReconnectAddress.IsEmpty(); }

	/** The name to join as (URL-safe), once the player has hosted or joined from the front-end this run; else empty. */
	FString GetChosenName() const { return bNameChosen ? CleanName(PlayerName) : FString(); }

	UPROPERTY(Config, BlueprintReadOnly, Category = "Tidebound|Net")
	FString PlayerName;

	UPROPERTY(Config, BlueprintReadOnly, Category = "Tidebound|Net")
	FString LastAddress = TEXT("127.0.0.1");

	/** The map Host opens (listen server). */
	UPROPERTY(EditDefaultsOnly, Category = "Tidebound|Net", meta = (AllowedClasses = "/Script/Engine.World"))
	FSoftObjectPath HostMap = FSoftObjectPath(TEXT("/Game/Tidebound/Environment/Maps/L_Wreckfall_MP.L_Wreckfall_MP"));

	/** The front-end map (Leave goes here). */
	UPROPERTY(EditDefaultsOnly, Category = "Tidebound|Net", meta = (AllowedClasses = "/Script/Engine.World"))
	FSoftObjectPath FrontEndMap = FSoftObjectPath(TEXT("/Game/Tidebound/Environment/Maps/L_FrontEnd.L_FrontEnd"));

private:
	void HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& Error);
	void HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& Error);
	void ConnectionFailed(const FString& Error);
	void Remember(const FString& Address, const FString& InPlayerName);
	static FString MakeOptions(const FString& InPlayerName);
	static FString CleanName(const FString& InPlayerName);

	FText Status;
	FString ReconnectAddress;
	int32 ReconnectAttemptsLeft = 0;
	double ReconnectAt = 0.0;
	bool bJoining = false;
	bool bNameChosen = false;
	FDelegateHandle NetworkFailureHandle;
	FDelegateHandle TravelFailureHandle;
};
