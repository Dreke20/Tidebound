#include "Core/TBTestCommands.h"
#include "Core/TBShipPlayerController.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Tidebound.h"

namespace TBTestCommands
{
	static TMap<FName, FHandler>& Registry()
	{
		static TMap<FName, FHandler> Handlers;
		return Handlers;
	}

	bool Run(APlayerController& Player, FName Name, const TArray<FString>& Args)
	{
		const FHandler* Handler = Registry().Find(Name);
		if (!Handler)
		{
			UE_LOG(LogTidebound, Warning, TEXT("Unknown test command %s from %s."), *Name.ToString(), *Player.GetName());
			return false;
		}
		(*Handler)(Player, Args);
		return true;
	}

	/** Console side: send the command to the server as the player of this world's local controller. */
	static void Send(FName Name, const TArray<FString>& Args, UWorld* World)
	{
		ATBShipPlayerController* Player = World && GEngine ? Cast<ATBShipPlayerController>(GEngine->GetFirstLocalPlayerController(World)) : nullptr;
		if (!Player)
		{
			UE_LOG(LogTidebound, Warning, TEXT("%s: needs a local player (not on a dedicated server's console)."), *Name.ToString());
			return;
		}
		Player->ServerTestCommand(Name, Args);
	}

	FAutoRegister::FAutoRegister(const TCHAR* Name, const TCHAR* Help, FHandler Handler)
		: CommandName(Name)
	{
		Registry().Add(CommandName, MoveTemp(Handler));
		const FName Captured = CommandName;
		ConsoleObject = IConsoleManager::Get().RegisterConsoleCommand(Name, Help,
			FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([Captured](const TArray<FString>& Args, UWorld* World) { Send(Captured, Args, World); }),
			ECVF_Cheat);
	}

	FAutoRegister::~FAutoRegister()
	{
		if (ConsoleObject)
		{
			IConsoleManager::Get().UnregisterConsoleObject(ConsoleObject);
		}
		Registry().Remove(CommandName);
	}
}
