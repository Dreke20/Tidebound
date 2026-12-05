#pragma once

#include "CoreMinimal.h"
#include "Interaction/TBInteractableComponent.h"
#include "Ships/TBBroadsideComponent.h"
#include "TBGrappleComponent.generated.h"

class ATBShip;

/**
 * Grapple point on a ship's rail at the gangway (Phase 2 spec 7.1). One each side.
 * "E  Throw grapples" when another ship is in reach on this side: its hull within GrappleRange of this point, the
 * relative speed below GrappleMaxRelativeSpeed and the headings within GrappleMaxHeadingDeg of parallel or
 * anti-parallel (the owning ship's UTBShipData). Throwing lashes the two ships (UTBShipLashComponent).
 * While lashed, the grapple point facing the other ship shows "E  Cut lines" (either ship's).
 */
UCLASS(ClassGroup = (Tidebound), meta = (BlueprintSpawnableComponent))
class TIDEBOUND_API UTBGrappleComponent : public UTBInteractableComponent
{
	GENERATED_BODY()

public:
	UTBGrappleComponent();

	virtual bool CanInteract(const ATBCharacter* Character) const override;
	virtual FText GetPrompt(const ATBCharacter* Character) const override;
	virtual bool Interact(ATBCharacter* Character) override;
	/** Phase 4 T6: the ship in reach belongs to (or carries) a player who, or whose thrower, flies no colours. */
	virtual bool IsBlocked(const ATBCharacter* Character) const override;

	/** The nearest ship that can be grappled from this point now, or null. */
	UFUNCTION(BlueprintPure, Category = "Ship|Grapple")
	ATBShip* FindGrappleTarget() const;

	/** Whether Target can be grappled from this point now. OutWhy says why not (for logs and tests). */
	bool CanGrapple(const ATBShip* Target, FString* OutWhy = nullptr) const;

	/** Command (authority): throw at Target and start the pull. */
	UFUNCTION(BlueprintCallable, Category = "Ship|Grapple")
	bool ThrowGrapple(ATBShip* Target);

	/** Command (authority): cut the lines this point holds. */
	UFUNCTION(BlueprintCallable, Category = "Ship|Grapple")
	bool CutLines();

	/** This point faces the ship it is lashed to. */
	UFUNCTION(BlueprintPure, Category = "Ship|Grapple")
	bool IsHoldingLines() const;

	ATBShip* GetShip() const;

	/** Which rail this point is on: it throws to that side only. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Grapple")
	ETBBroadsideSide Side = ETBBroadsideSide::Starboard;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship|Grapple")
	FText ThrowPrompt;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship|Grapple")
	FText CutPrompt;

	/** Shown instead of the throw when the flag rules forbid it (spec 7). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship|Grapple")
	FText NoColoursPrompt;
};
