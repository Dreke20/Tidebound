#include "Core/TBPvP.h"
#include "Core/TBPlayerState.h"
#include "Characters/TBCharacter.h"
#include "Characters/TBCharacterMovementComponent.h"
#include "Ships/TBShip.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"

namespace TBPvP
{
	ATBPlayerState* GetPlayer(const AActor* PawnOrController)
	{
		if (const APawn* Pawn = Cast<APawn>(PawnOrController))
		{
			if (const ATBShip* Ship = Cast<ATBShip>(Pawn))
			{
				return GetShipCommander(Ship);
			}
			return GetCharacterPlayer(Cast<ATBCharacter>(Pawn));
		}
		if (const AController* Controller = Cast<AController>(PawnOrController))
		{
			return Controller->GetPlayerState<ATBPlayerState>();
		}
		return nullptr;
	}

	ATBPlayerState* GetShipCommander(const ATBShip* Ship)
	{
		// A player at the wheel possesses the ship, so the ship pawn carries their player state (an AI controller has none).
		return Ship ? Ship->GetPlayerState<ATBPlayerState>() : nullptr;
	}

	ATBPlayerState* GetCharacterPlayer(const ATBCharacter* Character)
	{
		if (!Character)
		{
			return nullptr;
		}
		if (ATBPlayerState* Player = Character->GetPlayerState<ATBPlayerState>())
		{
			return Player;
		}
		const ATBShip* Ship = Cast<ATBShip>(Character->GetAttachParentActor());
		return Ship && Ship->GetHelmsman() == Character ? Ship->GetPlayerState<ATBPlayerState>() : nullptr;
	}

	ATBShip* GetShipUnder(const ATBCharacter* Character)
	{
		if (!Character)
		{
			return nullptr;
		}
		if (ATBShip* Ship = Character->GetCurrentShip())
		{
			return Ship; // the server tracks it (with a grace for a moment's hop)
		}
		if (ATBShip* Ship = Cast<ATBShip>(Character->GetAttachParentActor()))
		{
			return Ship; // at a helm: parked on the ship
		}
		const UTBCharacterMovementComponent* Move = Character->GetTBMovement();
		if (!Move)
		{
			return nullptr;
		}
		return Move->GetClimbShip() ? Move->GetClimbShip() : Move->GetBaseShip();
	}

	bool AreAllies(const ATBPlayerState* A, const ATBPlayerState* B)
	{
		if (!A || !B)
		{
			return false;
		}
		if (A == B)
		{
			return true;
		}
		UWorld* World = A->GetWorld();
		if (!World)
		{
			return false;
		}
		for (TActorIterator<ATBShip> It(World); It; ++It)
		{
			if (It->IsOwnerOrCrew(A) && It->IsOwnerOrCrew(B))
			{
				return true;
			}
		}
		return false;
	}

	void GetShipPlayers(const ATBShip* Ship, TArray<ATBPlayerState*>& OutPlayers)
	{
		OutPlayers.Reset();
		if (!Ship)
		{
			return;
		}
		if (ATBPlayerState* Owner = Ship->GetOwnerPlayer())
		{
			OutPlayers.Add(Owner);
		}
		UWorld* World = Ship->GetWorld();
		if (!World)
		{
			return;
		}
		for (TActorIterator<ATBCharacter> It(World); It; ++It)
		{
			ATBPlayerState* Player = GetCharacterPlayer(*It);
			if (Player && GetShipUnder(*It) == Ship)
			{
				OutPlayers.AddUnique(Player);
			}
		}
	}

	bool MayHarmPlayer(const ATBPlayerState* Attacker, const ATBPlayerState* Victim)
	{
		if (!Attacker || !Victim)
		{
			return true; // the AI, or something no player owns
		}
		if (AreAllies(Attacker, Victim))
		{
			return false;
		}
		return Attacker->IsFlagged() && Victim->IsFlagged();
	}

	ETBHarm CheckShip(const ATBPlayerState* Attacker, const ATBShip* Ship)
	{
		if (!Ship)
		{
			return ETBHarm::Allowed;
		}
		if (Attacker && Ship->IsOwnerOrCrew(Attacker))
		{
			return ETBHarm::Friendly;
		}
		if (!Attacker || Ship->IsAISailed())
		{
			return ETBHarm::Allowed; // AI ships are always hostile and always fair game
		}
		TArray<ATBPlayerState*> Players;
		GetShipPlayers(Ship, Players);
		for (const ATBPlayerState* Player : Players)
		{
			if (Player != Attacker && !AreAllies(Attacker, Player) && !(Attacker->IsFlagged() && Player->IsFlagged()))
			{
				return ETBHarm::Protected;
			}
		}
		return ETBHarm::Allowed;
	}

	void NoteShipHarmed(ATBPlayerState* Attacker, const ATBShip* Ship)
	{
		if (!Attacker || !Ship || !Attacker->HasAuthority())
		{
			return;
		}
		TArray<ATBPlayerState*> Players;
		GetShipPlayers(Ship, Players);
		bool bAnyone = false;
		for (ATBPlayerState* Player : Players)
		{
			if (Player != Attacker && !AreAllies(Attacker, Player))
			{
				Player->NoteCombat();
				bAnyone = true;
			}
		}
		if (bAnyone)
		{
			Attacker->NoteCombat();
		}
	}
}
