#include "Core/TBGameInstance.h"
#include "Core/TBNetSettings.h"
#include "Engine/Engine.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Tidebound.h"

#define LOCTEXT_NAMESPACE "TBGameInstance"

void UTBGameInstance::Init()
{
	Super::Init();
	if (PlayerName.IsEmpty())
	{
		PlayerName = FPlatformProcess::ComputerName();
	}
	if (GEngine)
	{
		NetworkFailureHandle = GEngine->OnNetworkFailure().AddUObject(this, &UTBGameInstance::HandleNetworkFailure);
		TravelFailureHandle = GEngine->OnTravelFailure().AddUObject(this, &UTBGameInstance::HandleTravelFailure);
	}
}

void UTBGameInstance::Shutdown()
{
	if (GEngine)
	{
		GEngine->OnNetworkFailure().Remove(NetworkFailureHandle);
		GEngine->OnTravelFailure().Remove(TravelFailureHandle);
	}
	Super::Shutdown();
}

void UTBGameInstance::LoadComplete(const float LoadTime, const FString& MapName)
{
	Super::LoadComplete(LoadTime, MapName);
	const UWorld* World = GetWorld();
	if (World && World->GetNetMode() == NM_Client)
	{
		bJoining = false;
		ReconnectAttemptsLeft = 0;
		ReconnectAddress.Reset();
		Status = FText::GetEmpty();
	}
}

FString UTBGameInstance::CleanName(const FString& InPlayerName)
{
	// Spaces, '?', '=' and '#' would break the URL options; the server's player name comes from Name= (20 characters).
	FString Clean = InPlayerName.TrimStartAndEnd();
	for (const TCHAR* Bad : { TEXT("?"), TEXT("="), TEXT("#"), TEXT("/") })
	{
		Clean.ReplaceInline(Bad, TEXT(""));
	}
	Clean.ReplaceInline(TEXT(" "), TEXT("_"));
	return Clean.Left(20);
}

FString UTBGameInstance::MakeOptions(const FString& InPlayerName)
{
	const FString Clean = CleanName(InPlayerName);
	return Clean.IsEmpty() ? FString() : FString::Printf(TEXT("?Name=%s"), *Clean);
}

void UTBGameInstance::Remember(const FString& Address, const FString& InPlayerName)
{
	if (!CleanName(InPlayerName).IsEmpty())
	{
		PlayerName = InPlayerName.TrimStartAndEnd();
		bNameChosen = true;
	}
	if (!Address.IsEmpty())
	{
		LastAddress = Address;
	}
	SaveConfig();
}

void UTBGameInstance::Host(const FString& InPlayerName)
{
	Remember(FString(), InPlayerName);
	ReconnectAttemptsLeft = 0;
	Status = LOCTEXT("Hosting", "Setting sail...");
	const FString Map = HostMap.GetLongPackageName();
	UE_LOG(LogTidebound, Log, TEXT("Hosting %s as %s"), *Map, *PlayerName);
	UGameplayStatics::OpenLevel(this, FName(*Map), true, TEXT("listen") + MakeOptions(PlayerName));
}

void UTBGameInstance::Join(const FString& Address, const FString& InPlayerName)
{
	const FString Where = Address.TrimStartAndEnd();
	if (Where.IsEmpty())
	{
		Status = LOCTEXT("NoAddress", "Enter the server's address (host or host:port).");
		return;
	}
	Remember(Where, InPlayerName);
	APlayerController* PC = GetFirstLocalPlayerController();
	if (!PC)
	{
		return;
	}
	bJoining = true;
	if (!IsReconnecting())
	{
		Status = LOCTEXT("Waiting", "Waiting for server...");
	}
	UE_LOG(LogTidebound, Log, TEXT("Joining %s as %s"), *Where, *PlayerName);
	PC->ClientTravel(Where + MakeOptions(PlayerName), TRAVEL_Absolute);
}

void UTBGameInstance::LeaveToFrontEnd()
{
	ReconnectAttemptsLeft = 0;
	Status = FText::GetEmpty();
	UGameplayStatics::OpenLevel(this, FName(*FrontEndMap.GetLongPackageName()), true);
}

void UTBGameInstance::QuitGame()
{
	UKismetSystemLibrary::QuitGame(this, GetFirstLocalPlayerController(), EQuitPreference::Quit, false);
}

void UTBGameInstance::HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& Error)
{
	if (!NetDriver || NetDriver->IsServer() || (World && World->GetGameInstance() != this))
	{
		return; // a server losing one client is the game mode's business (disconnect grace)
	}
	UE_LOG(LogTidebound, Warning, TEXT("Network failure (%s): %s"), ENetworkFailure::ToString(FailureType), *Error);
	ConnectionFailed(Error);
}

void UTBGameInstance::HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& Error)
{
	if (World && World->GetGameInstance() != this)
	{
		return;
	}
	UE_LOG(LogTidebound, Warning, TEXT("Travel failure (%s): %s"), ETravelFailure::ToString(FailureType), *Error);
	ConnectionFailed(Error);
}

void UTBGameInstance::ConnectionFailed(const FString& Error)
{
	const UTBNetSettings* Net = GetDefault<UTBNetSettings>();
	const bool bWasInGame = !bJoining || IsReconnecting();
	bJoining = false;
	if (Error.Contains(TEXT("full")))
	{
		ReconnectAttemptsLeft = 0;
		Status = FText::FromString(Error);
		return;
	}
	if (!IsReconnecting() && bWasInGame && Net->ReconnectAttempts > 0 && !LastAddress.IsEmpty())
	{
		// Dropped out of a game: try to get back in (the server holds our character for the grace time).
		ReconnectAddress = LastAddress;
		ReconnectAttemptsLeft = Net->ReconnectAttempts;
	}
	if (IsReconnecting())
	{
		ReconnectAt = FPlatformTime::Seconds() + Net->ReconnectDelay;
		Status = FText::Format(LOCTEXT("Reconnecting", "Connection lost - reconnecting ({0} tries left)"), ReconnectAttemptsLeft);
		return;
	}
	Status = FText::Format(LOCTEXT("Failed", "Couldn't reach the server: {0}"), FText::FromString(Error));
}

void UTBGameInstance::TickReconnect()
{
	if (!IsReconnecting() || bJoining || FPlatformTime::Seconds() < ReconnectAt)
	{
		return;
	}
	--ReconnectAttemptsLeft;
	const FString Address = ReconnectAddress;
	if (ReconnectAttemptsLeft <= 0)
	{
		ReconnectAddress.Reset(); // this is the last try: a failure now is final
	}
	Status = LOCTEXT("Rejoining", "Connection lost - reconnecting...");
	bJoining = true;
	if (APlayerController* PC = GetFirstLocalPlayerController())
	{
		UE_LOG(LogTidebound, Log, TEXT("Reconnecting to %s as %s"), *Address, *PlayerName);
		PC->ClientTravel(Address + MakeOptions(PlayerName), TRAVEL_Absolute);
	}
}

#undef LOCTEXT_NAMESPACE
