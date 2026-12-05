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
 * Overboard (spec 6): falling below the calm sea level (EnterWaterDepth) while not standing on a ship switches to the custom
 * Swim mode, which holds the character at the wave surface (TBWater::SampleHeight). Climb lifts it onto a deck.
 *
 * Networking (Phase 4 T3): the engine's client prediction, with ships as movement bases, so a player on a deck is checked
 * against the server in the deck's frame. Sprint travels with each move (FSavedMove_TB). A climb is started by the
 * climbing player's own client and confirmed by the server (ATBCharacter::ServerStartClimb); the climber is based on the
 * deck while climbing, and the climb's progress is part of each saved move so corrections replay it correctly. On a ship's
 * deck the server accepts the client's position within ShipDeckNetTolerance (each machine tilts the deck itself), and
 * swimming accepts the client's height within SwimNetHeightTolerance (each samples the waves at a slightly different time).
 * Just after leaving a deck, a falling player gets OffShipNetTolerance for OffShipNetGraceTime (ships are drawn in the past).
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

	/**
	 * The climb from where the character is now to TargetLocation (capsule centre, on a deck), as hull-local start and end
	 * points of Ship. False without a ship.
	 */
	bool ComputeClimb(const ATBShip* Ship, const FVector& TargetLocation, FVector& OutStartLocal, FVector& OutEndLocal) const;

	/**
	 * Command (authority, or the controlling client predicting its own climb): climb from StartLocal to EndLocal (hull-local,
	 * see ComputeClimb) onto Ship's Deck over ClimbTime.
	 */
	bool StartClimb(ATBShip* Ship, const FVector& StartLocal, const FVector& EndLocal, UPrimitiveComponent* Deck);

	/** Climb progress 0..1 (saved with each move). */
	float GetClimbAlpha() const { return ClimbAlpha; }
	void SetClimbAlpha(float Alpha) { ClimbAlpha = Alpha; }

	/** Sea surface height (cm) under a world location, waves included. */
	UFUNCTION(BlueprintPure, Category = "Character|Movement")
	float SampleWaterHeight(const FVector& Location) const;

	/** Calm sea level (cm) under a world location, without waves. */
	float SampleCalmWaterHeight(const FVector& Location) const;

	virtual float GetMaxSpeed() const override;
	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;

protected:
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
	virtual void PhysCustom(float DeltaTime, int32 Iterations) override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	virtual void OnMovementUpdated(float DeltaSeconds, const FVector& OldLocation, const FVector& OldVelocity) override;
	virtual bool ServerExceedsAllowablePositionError(float ClientTimeStamp, float DeltaTime, const FVector& Accel, const FVector& ClientWorldLocation,
		const FVector& RelativeClientLocation, FMovementBaseInterfaceData* ClientMovementBaseInterfaceData, FName ClientBaseBoneName, uint8 ClientMovementMode) override;
	virtual bool ServerShouldUseAuthoritativePosition(float ClientTimeStamp, float DeltaTime, const FVector& Accel, const FVector& ClientWorldLocation,
		const FVector& RelativeClientLocation, FMovementBaseInterfaceData* ClientMovementBaseInterfaceData, FName ClientBaseBoneName, uint8 ClientMovementMode) override;

private:
	void PhysSwim(float DeltaTime, int32 Iterations);
	void PhysClimb(float DeltaTime, int32 Iterations);

	/**
	 * Server: the client's position is close enough to take as it is (spec 4: swimmers and players on decks get some slack,
	 * see UTBNetSettings). bOutWithin = within that slack. False if the usual check applies.
	 */
	bool UseNetSlack(const FVector& ClientWorldLocation, const FMovementBaseInterfaceData* ClientBase, uint8 ClientMovementMode, bool& bOutWithin) const;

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

	/** World time this character last stood on (or climbed) a ship: the off-ship slack runs from here. */
	double LastShipBaseTime = -1.0e9;
};

/** A saved move (client prediction) with Tidebound's extra state: sprint (a compressed flag) and the climb's progress. */
class FSavedMove_TB : public FSavedMove_Character
{
public:
	using Super = FSavedMove_Character;

	virtual void Clear() override;
	virtual void SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override;
	virtual void PrepMoveFor(ACharacter* C) override;
	virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override;
	virtual uint8 GetCompressedFlags() const override;

	bool bSavedSprinting = false;
	float SavedClimbAlpha = 0.f;
};

class FNetworkPredictionData_Client_TB : public FNetworkPredictionData_Client_Character
{
public:
	explicit FNetworkPredictionData_Client_TB(const UCharacterMovementComponent& ClientMovement)
		: FNetworkPredictionData_Client_Character(ClientMovement)
	{
	}

	virtual FSavedMovePtr AllocateNewMove() override;
};
