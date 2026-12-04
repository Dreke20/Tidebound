#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TBCharacterMovementComponent.generated.h"

class UTBCharacterData;
class UWaterBodyComponent;
class ATBShip;

/** Custom movement modes (MOVE_Custom + this value). */
UENUM(BlueprintType)
enum class ETBCustomMove : uint8
{
	None = 0,
	/** At the wave surface, head above water (spec 6). */
	Swim = 1,
	/** Being lifted from the water up a boarding net onto a deck (spec 6). */
	Climb = 2,
};

/**
 * Player character movement. Applies UTBCharacterData at BeginPlay and owns sprinting.
 * Moving-ship settings (staying based in air, inheriting the deck's velocity) are set here so the
 * character rides kinematic ships with the engine's based movement (Phase 2 spec 4.1).
 * Overboard (spec 6): falling below the sea surface (EnterWaterDepth) while not standing on a ship switches to the custom
 * Swim mode, which holds the character at the wave surface (TBWater::SampleHeight). Climb lifts it onto a deck.
 */
UCLASS()
class TIDEBOUND_API UTBCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UTBCharacterMovementComponent();

	/** Copies the data asset's values onto the movement settings. Called at BeginPlay; call again after editing the data live. */
	void ApplyCharacterData(const UTBCharacterData* Data);

	/** Command: sprint while held. */
	UFUNCTION(BlueprintCallable, Category = "Character|Movement")
	void SetSprinting(bool bNewSprinting);

	UFUNCTION(BlueprintPure, Category = "Character|Movement")
	bool IsSprinting() const { return bSprinting; }

	UFUNCTION(BlueprintPure, Category = "Character|Movement")
	bool IsInCustomMode(ETBCustomMove Mode) const { return MovementMode == MOVE_Custom && CustomMovementMode == static_cast<uint8>(Mode); }

	/** In the sea (swimming at the surface). */
	UFUNCTION(BlueprintPure, Category = "Character|Movement")
	bool IsOverboard() const { return IsInCustomMode(ETBCustomMove::Swim); }

	/** Standing on (based on) any part of a ship. */
	ATBShip* GetBaseShip() const;

	/** The ship being climbed onto, while climbing. */
	ATBShip* GetClimbShip() const { return IsInCustomMode(ETBCustomMove::Climb) ? ClimbShip.Get() : nullptr; }

	/** Command (authority): climb from the water to TargetLocation (capsule centre) on Ship's Deck over ClimbTime. */
	bool StartClimb(ATBShip* Ship, const FVector& TargetLocation, UPrimitiveComponent* Deck);

	/** Sea surface height (cm) under a world location, waves included. */
	UFUNCTION(BlueprintPure, Category = "Character|Movement")
	float SampleWaterHeight(const FVector& Location) const;

	/** Calm sea level (cm) under a world location, without waves. */
	float SampleCalmWaterHeight(const FVector& Location) const;

	virtual float GetMaxSpeed() const override;

protected:
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
	virtual void PhysCustom(float DeltaTime, int32 Iterations) override;

private:
	void PhysSwim(float DeltaTime, int32 Iterations);
	void PhysClimb(float DeltaTime, int32 Iterations);

	/** Ground (not a ship) under Location within reach of a wader, found by a trace straight down. */
	bool FindWadeGround(const FVector& Location, FHitResult& OutHit) const;

	bool bSprinting = false;
	float DataWalkSpeed = 400.f;
	float DataSprintSpeed = 650.f;
	float EnterWaterDepth = -50.f;
	float SwimDepth = 120.f;
	float WadeDepth = 110.f;
	float WadeExitMargin = 15.f;
	float SwimSpeed = 250.f;
	float SwimHeightInterpSpeed = 4.f;
	float SwimFriction = 2.f;
	float ClimbTime = 1.2f;
	float ClimbOverHeight = 20.f;
	float ClimbUpShare = 0.7f;

	mutable TWeakObjectPtr<UWaterBodyComponent> OceanBody;

	// Climb: hull-local start and end of the lift (local so the moving ship carries the climber).
	TWeakObjectPtr<ATBShip> ClimbShip;
	TWeakObjectPtr<UPrimitiveComponent> ClimbDeck;
	FVector ClimbStartLocal = FVector::ZeroVector;
	FVector ClimbEndLocal = FVector::ZeroVector;
	float ClimbAlpha = 0.f;
};
