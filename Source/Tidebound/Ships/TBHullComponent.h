#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TBHullComponent.generated.h"

class ATBShip;
class UTBShipData;

/** One hole in the hull. Position is in hull (actor) space so it moves with the ship. */
USTRUCT(BlueprintType)
struct FTBLeak
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hull")
	FVector LocalPosition = FVector::ZeroVector;

	/** Water per second. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hull")
	float Rate = 0.f;
};

UENUM(BlueprintType)
enum class ETBHullState : uint8
{
	Afloat,
	Sinking,
	Sunk // hidden, waiting to respawn
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FTBHullHitEvent, UTBHullComponent*, Hull, FVector, WorldLocation, float, Damage, bool, bOpenedLeak);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTBHullEvent, UTBHullComponent*, Hull);

/**
 * Hull HP, leaks, flooding, list, sinking and repair (Phase 1 spec 5.2).
 * - ApplyHit: removes HP; hits at or below LeakHeight above the local water surface open (or widen) a leak.
 * - Flooding (0..1) rises by total leak rate / FloodCapacity per second and falls by PumpRate / FloodCapacity.
 * - The flood effects (extra draft, speed loss, list toward the leakier side) are pushed to the movement component.
 * - Flooding >= 1 or HP <= 0 starts the sink: control is cut and the hull settles, pitches and rolls toward the
 *   flooded end/side over SinkDuration, then hides. With bRespawnAfterSinking it returns, repaired, where it started.
 * Only the authority changes hull state.
 * Network (Phase 4 T4): HP, flooding, leaks, the repair and the state replicate. Clients get each hit through
 * MulticastHullHit (in hull space, so the splinters land on the hull as they see it) and the sinking, sunk and
 * respawned events from the state. The hull's pose while flooding and sinking comes with the ship's net state.
 */
UCLASS(ClassGroup = (Tidebound), meta = (BlueprintSpawnableComponent))
class TIDEBOUND_API UTBHullComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTBHullComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// ---- Commands (authority only) ----

	/** A shot (or a grounding) struck the hull. bCanLeak false: damage only, no hole even below the waterline. */
	UFUNCTION(BlueprintCallable, Category = "Ship|Hull")
	void ApplyHit(FVector WorldLocation, FVector WorldNormal, float Damage, bool bCanLeak = true);

	/** Starts plugging the largest leak; it closes after RepairTime. False if there is nothing to repair or a repair is running. */
	UFUNCTION(BlueprintCallable, Category = "Ship|Hull")
	bool RepairWorstLeak();

	// ---- Queries ----

	UFUNCTION(BlueprintPure, Category = "Ship|Hull")
	float GetHullHP() const { return HullHP; }

	UFUNCTION(BlueprintPure, Category = "Ship|Hull")
	float GetMaxHullHP() const;

	/** 0 dry .. 1 foundering. */
	UFUNCTION(BlueprintPure, Category = "Ship|Hull")
	float GetFlooding() const { return Flooding; }

	UFUNCTION(BlueprintPure, Category = "Ship|Hull")
	const TArray<FTBLeak>& GetLeaks() const { return Leaks; }

	UFUNCTION(BlueprintPure, Category = "Ship|Hull")
	float GetTotalLeakRate() const;

	UFUNCTION(BlueprintPure, Category = "Ship|Hull")
	bool IsRepairing() const { return RepairLeakIndex != INDEX_NONE; }

	/** 0..1 progress of the running repair, 0 when idle. */
	UFUNCTION(BlueprintPure, Category = "Ship|Hull")
	float GetRepairProgress() const;

	UFUNCTION(BlueprintPure, Category = "Ship|Hull")
	ETBHullState GetHullState() const { return State; }

	UFUNCTION(BlueprintPure, Category = "Ship|Hull")
	bool IsAfloat() const { return State == ETBHullState::Afloat; }

	// ---- Events ----

	UPROPERTY(BlueprintAssignable, Category = "Ship|Hull")
	FTBHullHitEvent OnHullHit;

	/** Flooding reached 1 or HP reached 0. */
	UPROPERTY(BlueprintAssignable, Category = "Ship|Hull")
	FTBHullEvent OnSinkingStarted;

	/** The sink finished and the ship is gone. */
	UPROPERTY(BlueprintAssignable, Category = "Ship|Hull")
	FTBHullEvent OnSunk;

	UPROPERTY(BlueprintAssignable, Category = "Ship|Hull")
	FTBHullEvent OnRespawned;

	/** Bring the ship back, repaired, at its starting transform after it sinks. Otherwise it is destroyed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Hull")
	bool bRespawnAfterSinking = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Hull", meta = (ClampMin = "0", Units = "Seconds", EditCondition = "bRespawnAfterSinking"))
	float RespawnDelay = 10.f;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastHullHit(FVector_NetQuantize10 LocalLocation, float Damage, bool bOpenedLeak);

	UFUNCTION()
	void OnRep_State(ETBHullState OldState);

	ATBShip* GetShip() const;
	const UTBShipData* GetShipData() const;
	bool HasHullAuthority() const;

	void AddLeak(const FVector& LocalPosition, const UTBShipData& Data);
	void UpdateFlooding(float DeltaTime, const UTBShipData& Data);
	void UpdateRepair(float DeltaTime, const UTBShipData& Data);
	void UpdateSinking(float DeltaTime, const UTBShipData& Data);
	void PushFloodEffects(const UTBShipData& Data) const;
	void StartSinking();
	void FinishSinking();
	void Respawn();

	/** -1 (all port) .. +1 (all starboard), weighted by leak rate. */
	float GetLeakSideBalance() const;
	/** -1 (all aft) .. +1 (all forward), weighted by leak rate. */
	float GetLeakEndBalance() const;

	UPROPERTY(VisibleInstanceOnly, Replicated, Category = "Ship|Hull")
	float HullHP = 0.f;

	UPROPERTY(VisibleInstanceOnly, Replicated, Category = "Ship|Hull")
	float Flooding = 0.f;

	UPROPERTY(VisibleInstanceOnly, Replicated, Category = "Ship|Hull")
	TArray<FTBLeak> Leaks;

	UPROPERTY(VisibleInstanceOnly, ReplicatedUsing = OnRep_State, Category = "Ship|Hull")
	ETBHullState State = ETBHullState::Afloat;

	UPROPERTY(Replicated)
	int32 RepairLeakIndex = INDEX_NONE;

	UPROPERTY(Replicated)
	float RepairElapsed = 0.f;

	float SinkElapsed = 0.f;
	float SinkPitchSign = -1.f; // bow down by default
	float SinkRollSign = 1.f;
	float RespawnTimer = 0.f;
	FTransform SpawnTransform;
};
