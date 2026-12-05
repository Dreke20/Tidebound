#include "Interaction/TBHelmComponent.h"
#include "Characters/TBCharacter.h"
#include "Characters/TBCharacterData.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/PlayerController.h"
#include "Ships/TBShip.h"
#include "Ships/TBRudderComponent.h"
#include "Core/TBPlayerState.h"
#include "Core/TBPvP.h"
#include "Tidebound.h"

#define LOCTEXT_NAMESPACE "TBHelm"

namespace
{
	float HelmBlendTime(const ATBCharacter* Character)
	{
		const UTBCharacterData* Data = Character ? Character->GetCharacterData() : nullptr;
		return Data ? Data->HelmViewBlendTime : 0.f;
	}
}

UTBHelmComponent::UTBHelmComponent()
{
	FocusRadius = 60.f;
	TakePrompt = LOCTEXT("Take", "Take the helm");
	SetRelativeLocation(FVector(-478.0, 0.0, 293.0)); // the sloop's wheel; each ship Blueprint sets its own
}

ATBShip* UTBHelmComponent::GetShip() const
{
	return Cast<ATBShip>(GetOwner());
}

bool UTBHelmComponent::CanInteract(const ATBCharacter* Character) const
{
	const ATBShip* Ship = GetShip();
	return Super::CanInteract(Character) && Ship && Ship->IsAfloat() && !Ship->GetHelmsman() && !Character->IsAtHelm()
		&& Cast<APlayerController>(Character->GetController());
}

FText UTBHelmComponent::GetPrompt(const ATBCharacter* Character) const
{
	FText Why;
	const ATBShip* Ship = GetShip();
	if (Ship && !Ship->MayTakeHelm(Character, &Why))
	{
		return Why;
	}
	return TakePrompt;
}

bool UTBHelmComponent::IsBlocked(const ATBCharacter* Character) const
{
	const ATBShip* Ship = GetShip();
	return Ship && !Ship->MayTakeHelm(Character);
}

bool UTBHelmComponent::Interact(ATBCharacter* Character)
{
	return CanInteract(Character) && !IsBlocked(Character) && TakeHelm(Character, Character->GetController());
}

bool UTBHelmComponent::GetStandTransform(float HalfHeight, FTransform& OutStand, UPrimitiveComponent** OutBase) const
{
	const ATBShip* Ship = GetShip();
	if (!Ship)
	{
		return false;
	}
	const FTransform& ShipXf = Ship->GetActorTransform();
	const FVector Point = GetComponentLocation() + ShipXf.TransformVector(StandOffset);
	FVector Location;
	if (!Ship->FindDeckPoint(Point, HalfHeight, Location, OutBase))
	{
		return false;
	}
	OutStand = FTransform(Ship->GetActorQuat(), Location);
	return true;
}

bool UTBHelmComponent::TakeHelm(ATBCharacter* Character, AController* Controller, bool bBlendView)
{
	ATBShip* Ship = GetShip();
	if (!Ship || !Ship->HasAuthority() || !Ship->IsAfloat() || !Character || !Controller || Character->IsAtHelm()
		|| (Ship->GetHelmsman() && Ship->GetHelmsman() != Character))
	{
		return false;
	}
	const float HalfHeight = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FTransform Stand;
	if (!GetStandTransform(HalfHeight, Stand))
	{
		Stand = FTransform(Ship->GetActorQuat(), GetComponentLocation());
		UE_LOG(LogTidebound, Warning, TEXT("%s: no deck under the helm stand point; standing at the wheel."), *Ship->GetName());
	}

	// An AI sailing the ship steps aside for the player, who starts with the wheel centred (sails stay as they are).
	if (Ship->GetController() && Ship->GetController() != Controller)
	{
		Ship->YieldController();
	}
	if (UTBRudderComponent* Rudder = Ship->GetRudder())
	{
		Rudder->SetRudder(0.f);
	}

	// Phase 4 spec 1.6: a ship taken at the helm (adrift, from an AI, or a flagged capture) becomes the player's.
	if (ATBPlayerState* Player = Controller->IsPlayerController() ? Controller->GetPlayerState<ATBPlayerState>() : nullptr;
		Player && !Ship->IsOwnerOrCrew(Player))
	{
		if (Ship->GetOwnerPlayer())
		{
			TBPvP::NoteShipHarmed(Player, Ship); // a capture is harm: both sides are in the fight
		}
		Ship->SetOwnerPlayer(Player);
	}

	Character->EnterHelm(Ship, Stand);
	Ship->SetHelmsman(Character);
	if (Controller->GetPawn() != Ship)
	{
		Controller->Possess(Ship);
	}

	// Possess snapped the view to the ship: start from the character's eyes and blend out to the chase camera.
	APlayerController* PC = Cast<APlayerController>(Controller);
	const float Blend = bBlendView ? HelmBlendTime(Character) : 0.f;
	if (PC && Blend > 0.f)
	{
		PC->SetViewTarget(Character);
		PC->SetViewTargetWithBlend(Ship, Blend, VTBlend_EaseInOut, 2.f);
	}
	UE_LOG(LogTidebound, Log, TEXT("%s takes the helm of %s"), *Character->GetName(), *Ship->GetName());
	return true;
}

bool UTBHelmComponent::LeaveHelm(bool bBlendView)
{
	ATBShip* Ship = GetShip();
	ATBCharacter* Character = Ship ? Ship->GetHelmsman() : nullptr;
	if (!Ship || !Ship->HasAuthority() || !Character)
	{
		return false;
	}
	AController* Controller = Ship->GetController();

	Ship->SetAiming(false);
	if (UTBRudderComponent* Rudder = Ship->GetRudder())
	{
		Rudder->SetRudder(0.f); // decision 13.3: the wheel recentres when you let go
	}
	Ship->SetHelmsman(nullptr);

	const float HalfHeight = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FTransform Stand = Character->GetActorTransform();
	UPrimitiveComponent* Deck = nullptr;
	GetStandTransform(HalfHeight, Stand, &Deck);
	Character->ExitHelm(Stand, Deck);

	if (Controller)
	{
		Controller->Possess(Character);
		Controller->SetControlRotation(FRotator(0.f, Ship->GetActorRotation().Yaw, 0.f));
		APlayerController* PC = Cast<APlayerController>(Controller);
		const float Blend = bBlendView ? HelmBlendTime(Character) : 0.f;
		if (PC && Blend > 0.f)
		{
			PC->SetViewTarget(Ship);
			PC->SetViewTargetWithBlend(Character, Blend, VTBlend_EaseInOut, 2.f);
		}
	}
	UE_LOG(LogTidebound, Log, TEXT("%s leaves the helm of %s"), *Character->GetName(), *Ship->GetName());
	return true;
}

#undef LOCTEXT_NAMESPACE
