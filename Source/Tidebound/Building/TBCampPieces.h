#pragma once

#include "CoreMinimal.h"
#include "Building/TBCampPiece.h"
#include "TBCampPieces.generated.h"

class UPointLightComponent;
class USceneComponent;
class UTBInventoryComponent;
class UTBResourceData;

/**
 * Fire pit (Phase 3 spec 5): "Hold E Cook" turns one raw food into cooked each hold. Characters within FireWarmRadius
 * warm at UTBCharacterData::FireWarmRate and dry FireDryScale times faster. The first fire pit is the camp centre.
 */
UCLASS()
class TIDEBOUND_API ATBFirePit : public ATBCampPiece
{
	GENERATED_BODY()

public:
	ATBFirePit();

	virtual void Tick(float DeltaSeconds) override;

	float GetCampRadius() const { return CampRadius; }

	virtual bool CanUseAction(ETBCampAction Action, const ATBCharacter* Character) const override;
	virtual FText GetActionPrompt(ETBCampAction Action, const ATBCharacter* Character) const override;
	virtual float GetActionHoldTime(ETBCampAction Action, const ATBCharacter* Character) const override { return CookTime; }
	virtual bool UseAction(ETBCampAction Action, ATBCharacter* Character) override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fire Pit")
	TObjectPtr<UTBCampActionComponent> CookUse;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fire Pit")
	TObjectPtr<UPointLightComponent> FireLight;

	/** Warmth and drying reach. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fire Pit", meta = (ClampMin = "0", Units = "Centimeters"))
	float FireWarmRadius = 400.f;

	/** The lean-to, chest and rain catcher must stand within this of a fire pit for tier 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fire Pit", meta = (ClampMin = "0", Units = "Centimeters"))
	float CampRadius = 2000.f;

	/** Hold time to cook one raw food. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fire Pit", meta = (ClampMin = "0", Units = "Seconds"))
	float CookTime = 2.f;

	/** Firelight flicker, as a share of the light's intensity. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fire Pit", meta = (ClampMin = "0", ClampMax = "1"))
	float FlickerAmount = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fire Pit", meta = (ClampMin = "0"))
	float FlickerSpeed = 9.f;

private:
	/** The raw resource Character carries that cooks (null if none). */
	UTBResourceData* FindRaw(const ATBCharacter* Character) const;

	float BaseIntensity = 0.f;
	float FlickerTime = 0.f;
};

/** Lean-to (Phase 3 spec 5): "E Rest" makes it your respawn point; it warms whoever shelters under it. */
UCLASS()
class TIDEBOUND_API ATBLeanTo : public ATBCampPiece
{
	GENERATED_BODY()

public:
	ATBLeanTo();

	virtual void Tick(float DeltaSeconds) override;

	/** Where a character respawns (feet), and facing. */
	FTransform GetRespawnTransform() const;

	virtual bool CanUseAction(ETBCampAction Action, const ATBCharacter* Character) const override;
	virtual FText GetActionPrompt(ETBCampAction Action, const ATBCharacter* Character) const override;
	virtual bool UseAction(ETBCampAction Action, ATBCharacter* Character) override;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lean-to")
	TObjectPtr<UTBCampActionComponent> RestUse;

	/** Under the roof, on the ground: the respawn spot. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lean-to")
	TObjectPtr<USceneComponent> RespawnSpot;

	/** Sheltering within this of RespawnSpot warms at UTBCharacterData::RestWarmRate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lean-to", meta = (ClampMin = "0", Units = "Centimeters"))
	float RestRadius = 200.f;

	/** How much faster you dry while sheltering. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lean-to", meta = (ClampMin = "1"))
	float RestDryScale = 2.f;
};

/** Chest (Phase 3 spec 5): an inventory. "E Stow all" on the front, "E Take all" on the lid. */
UCLASS()
class TIDEBOUND_API ATBChest : public ATBCampPiece
{
	GENERATED_BODY()

public:
	ATBChest();

	UTBInventoryComponent* GetInventory() const { return Inventory; }

	virtual bool CanUseAction(ETBCampAction Action, const ATBCharacter* Character) const override;
	virtual FText GetActionPrompt(ETBCampAction Action, const ATBCharacter* Character) const override;
	virtual bool UseAction(ETBCampAction Action, ATBCharacter* Character) override;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Chest")
	TObjectPtr<UTBInventoryComponent> Inventory;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Chest")
	TObjectPtr<UTBCampActionComponent> StowUse;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Chest")
	TObjectPtr<UTBCampActionComponent> TakeUse;
};

/** Rain catcher (Phase 3 spec 5): gathers 1 Water every RainCatchInterval, up to RainCatchCap. "E Take water". */
UCLASS()
class TIDEBOUND_API ATBRainCatcher : public ATBCampPiece
{
	GENERATED_BODY()

public:
	ATBRainCatcher();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	int32 GetStored() const { return Stored; }

	virtual bool CanUseAction(ETBCampAction Action, const ATBCharacter* Character) const override;
	virtual FText GetActionPrompt(ETBCampAction Action, const ATBCharacter* Character) const override;
	virtual bool UseAction(ETBCampAction Action, ATBCharacter* Character) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rain Catcher")
	TObjectPtr<UTBCampActionComponent> TakeWaterUse;

	/** What it collects (DA_Res_Water). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rain Catcher")
	TObjectPtr<UTBResourceData> WaterResource;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rain Catcher", meta = (ClampMin = "1", Units = "Seconds"))
	float RainCatchInterval = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rain Catcher", meta = (ClampMin = "1"))
	int32 RainCatchCap = 3;

private:
	void Collect();

	UPROPERTY(Replicated)
	int32 Stored = 0;
	FTimerHandle CollectTimer;
};
