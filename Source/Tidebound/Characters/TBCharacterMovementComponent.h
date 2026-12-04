#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TBCharacterMovementComponent.generated.h"

class UTBCharacterData;

/**
 * Player character movement. Applies UTBCharacterData at BeginPlay and owns sprinting.
 * Moving-ship settings (staying based in air, inheriting the deck's velocity) are set here so the
 * character rides kinematic ships with the engine's based movement (Phase 2 spec 4.1).
 * T6 adds the custom swim mode.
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

	virtual float GetMaxSpeed() const override;

private:
	bool bSprinting = false;
	float DataWalkSpeed = 400.f;
	float DataSprintSpeed = 650.f;
};
