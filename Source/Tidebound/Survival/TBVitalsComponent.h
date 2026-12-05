#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TBVitalsComponent.generated.h"

class ATBCharacter;
class UTBCharacterData;
class UTBVitalsComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTBDiedEvent, UTBVitalsComponent*, Vitals);

/**
 * Survival vitals (Phase 3 spec 4.1) on ATBCharacter: Health, Hunger, Thirst and Warmth (0 to 100) and the Wet state.
 * - Hunger and Thirst run down (faster while sprinting or swimming).
 * - Wet: in the sea, or awash (feet below the wave surface: wading, a low raft deck), and for DryTime after.
 *   Warmth falls in the water and while wet, and recovers when dry. T4 adds fire and resting.
 * - Health drains while Hunger, Thirst or Warmth is empty and regenerates while all three are high. At 0 the owner
 *   dies (OnDied; ATBCharacter handles the satchel and respawn).
 * Tuning lives in UTBCharacterData. Only the authority changes vitals.
 * Phase 4: Health, Wet and dead replicate to everyone (nameplates); Hunger, Thirst and Warmth to the owning player.
 */
UCLASS(ClassGroup = (Tidebound), meta = (BlueprintSpawnableComponent))
class TIDEBOUND_API UTBVitalsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTBVitalsComponent();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// ---- Commands (authority) ----

	/** Eat the best food carried (most Hunger restored; cooked before raw). Returns false if there is none or you are full. */
	UFUNCTION(BlueprintCallable, Category = "Vitals")
	bool Eat();

	/** Drink the best drink carried. Returns false if there is none or you aren't thirsty. */
	UFUNCTION(BlueprintCallable, Category = "Vitals")
	bool Drink();

	/** Set the vitals outright (tb.Vitals). Negative = leave as is. */
	UFUNCTION(BlueprintCallable, Category = "Vitals")
	void SetVitals(float NewHunger, float NewThirst, float NewWarmth, float NewHealth = -1.f);

	/** Back to life after a respawn: full Health and Warmth, dry, Hunger and Thirst from the data. */
	void ResetForRespawn();

	/** Warm and dry from outside (T4: fire pit, lean-to). Per second, this tick only. */
	void AddHeat(float WarmPerSecond, float DryScale);

	// ---- State ----

	UFUNCTION(BlueprintPure, Category = "Vitals")
	float GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "Vitals")
	float GetHunger() const { return Hunger; }

	UFUNCTION(BlueprintPure, Category = "Vitals")
	float GetThirst() const { return Thirst; }

	UFUNCTION(BlueprintPure, Category = "Vitals")
	float GetWarmth() const { return Warmth; }

	UFUNCTION(BlueprintPure, Category = "Vitals")
	float GetMaxHealth() const;

	UFUNCTION(BlueprintPure, Category = "Vitals")
	bool IsWet() const { return bWet; }

	/** In the sea or awash right now (not just still damp). */
	UFUNCTION(BlueprintPure, Category = "Vitals")
	bool IsInWater() const { return bInWater; }

	UFUNCTION(BlueprintPure, Category = "Vitals")
	bool IsDead() const { return bDead; }

	/** Times eaten / drunk so far (the prologue's "drink once"). */
	int32 GetMealCount() const { return MealCount; }
	int32 GetDrinkCount() const { return DrinkCount; }

	UPROPERTY(BlueprintAssignable, Category = "Vitals")
	FTBDiedEvent OnDied;

	/** Off = vitals hold still (L_SailTest, cutscenes). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vitals")
	bool bVitalsActive = true;

protected:
	virtual void BeginPlay() override;

private:
	const UTBCharacterData* GetData() const;
	ATBCharacter* GetCharacter() const;
	bool Consume(bool bFood);

	UPROPERTY(Replicated)
	float Health = 100.f;

	UPROPERTY(Replicated)
	float Hunger = 100.f;

	UPROPERTY(Replicated)
	float Thirst = 100.f;

	UPROPERTY(Replicated)
	float Warmth = 100.f;

	float DryLeft = 0.f;

	UPROPERTY(Replicated)
	bool bWet = false;

	UPROPERTY(Replicated)
	bool bInWater = false;

	UPROPERTY(Replicated)
	bool bDead = false;

	UPROPERTY(Replicated)
	int32 MealCount = 0;

	UPROPERTY(Replicated)
	int32 DrinkCount = 0;

	float HeatWarm = 0.f;
	float HeatDryScale = 1.f;
};
