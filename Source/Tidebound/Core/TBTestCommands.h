#pragma once

#include "CoreMinimal.h"

class APlayerController;
class IConsoleObject;

/**
 * Test console commands that change game state (tb.Give, tb.OnFoot, tb.SinkStep, ...), per player and server-side
 * (Phase 4 T1). Typed on any machine, the command goes to the server through the typing player's controller
 * (ATBShipPlayerController::ServerTestCommand) and runs there for that player. In standalone play it runs at once.
 * Not in shipping builds.
 */
namespace TBTestCommands
{
	using FHandler = TFunction<void(APlayerController& Player, const TArray<FString>& Args)>;

	/** Server: run the command Name for Player. False if there is no such command. */
	bool Run(APlayerController& Player, FName Name, const TArray<FString>& Args);

	/** Registers a test command and its console command for the lifetime of the module. */
	struct FAutoRegister
	{
		FAutoRegister(const TCHAR* Name, const TCHAR* Help, FHandler Handler);
		~FAutoRegister();

	private:
		FName CommandName;
		IConsoleObject* ConsoleObject = nullptr;
	};
}
