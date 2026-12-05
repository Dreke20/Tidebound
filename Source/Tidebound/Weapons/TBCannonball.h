#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TBCannonball.generated.h"

class UProjectileMovementComponent;
class USphereComponent;
class UStaticMeshComponent;
class UWaterBodyComponent;
class UNiagaraSystem;
class USoundBase;

UENUM(BlueprintType)
enum class ETBShotResult : uint8
{
	HitActor,  // struck something solid (a ship, a rock)
	HitWater,  // fell into the sea
	Expired    // lifespan ran out in the air
};

/** A shot's launch, sent once to clients (Phase 4 T4). */
USTRUCT()
struct FTBShotNet
{
	GENERATED_BODY()

	UPROPERTY()
	FVector_NetQuantize10 Start = FVector::ZeroVector;

	UPROPERTY()
	FVector_NetQuantize10 Velocity = FVector::ZeroVector;

	/** Synced server time (ATBGameState) of the launch. */
	UPROPERTY()
	double LaunchTime = 0.0;

	/**
	 * Ships and players the shot passes through without a hit or a splash (Phase 4 spec 7): the flag rules forbid the firer
	 * to harm them. Worked out once by the server at the launch, so every machine flies the same shot.
	 */
	UPROPERTY()
	TArray<TObjectPtr<AActor>> PassThrough;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FTBCannonballImpactEvent, ATBCannonball*, Cannonball, ETBShotResult, Result, const FHitResult&, Hit);

/**
 * Ballistic round shot. Spawned by UTBBroadsideComponent with a world-space launch velocity (gun direction x muzzle
 * speed + ship velocity). Gravity, no bounce. Ignores the ship that fired it. Lands in the sea when it dips below the
 * wave surface at its position.
 * A hit on an actor with a UTBHullComponent calls its ApplyHit (the ship's effects component plays the splinters).
 * A miss into the sea plays SplashSystem / SplashSound here.
 * Network (Phase 4 T4): only the server spawns shots. Each client gets the launch once (FTBShotNet) and flies its own
 * copy, timed like the ships it sees (UTBNetSettings::ShipNetInterpDelay behind the server), so a shot strikes the hull
 * where it looks to. A client's copy never does damage: it stops at what it hits and splashes in the sea itself. When
 * the server's shot ends it is torn off rather than destroyed, so each client's copy can finish its own flight.
 * PvP (Phase 4 T6): a shot fired by a player passes through ships and players the flag rules protect from them (TBPvP).
 */
UCLASS()
class TIDEBOUND_API ATBCannonball : public AActor
{
	GENERATED_BODY()

public:
	ATBCannonball();

	/** Call between SpawnActorDeferred and FinishSpawning. */
	void InitShot(const FVector& LaunchVelocity, float InDamage, AActor* FiringShip);

	UFUNCTION(BlueprintPure, Category = "Cannonball")
	float GetDamage() const { return Damage; }

	UFUNCTION(BlueprintPure, Category = "Cannonball")
	AActor* GetFiringShip() const { return FiringShip.Get(); }

	/** Collision radius (cm). The broadside's arc preview traces with the same radius. */
	UFUNCTION(BlueprintPure, Category = "Cannonball")
	float GetCollisionRadius() const;

	/** Fired once when the shot ends (hit, splash or expiry), before it is destroyed. */
	UPROPERTY(BlueprintAssignable, Category = "Cannonball")
	FTBCannonballImpactEvent OnImpact;

	virtual void Tick(float DeltaSeconds) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PostNetInit() override;
	virtual void TornOff() override;

protected:
	virtual void BeginPlay() override;
	virtual void LifeSpanExpired() override;

	/** The server keeps an ended shot this long (hidden) after tearing it off, so the tear-off reaches every client. */
	UPROPERTY(EditDefaultsOnly, Category = "Cannonball", meta = (ClampMin = "0.1", Units = "Seconds"))
	float TearOffLinger = 1.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cannonball")
	TObjectPtr<USphereComponent> Collision;

	/** Visual; the mesh is set in BP_Cannonball. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cannonball")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cannonball")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

	/** Seconds before an airborne shot removes itself. */
	UPROPERTY(EditDefaultsOnly, Category = "Cannonball", meta = (ClampMin = "0.1", Units = "Seconds"))
	float MaxLifetime = 10.f;

	/** Water column where the shot lands in the sea (points up, +Z). Set in BP_Cannonball. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cannonball|Effects")
	TObjectPtr<UNiagaraSystem> SplashSystem;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cannonball|Effects")
	TObjectPtr<USoundBase> SplashSound;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cannonball|Effects", meta = (ClampMin = "0"))
	float SplashVolume = 0.8f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cannonball|Effects", meta = (ClampMin = "0.1"))
	FVector2D SplashPitchRange = FVector2D(0.85, 1.15);

	/** Use the cheaper simple-wave water query for the splash test. */
	UPROPERTY(EditDefaultsOnly, Category = "Cannonball")
	bool bUseSimpleWaves = true;

private:
	UFUNCTION()
	void HandleProjectileStop(const FHitResult& ImpactResult);

	void FinishShot(ETBShotResult Result, const FHitResult& Hit);

	/** Removes the shot where this machine may (the server, or a client once the server's shot is torn off). */
	void RemoveShot();

	UPROPERTY(Replicated)
	FTBShotNet ShotNet;

	/** Ignore every actor in ShotNet.PassThrough (both the server's shot and the clients' copies). */
	void ApplyPassThrough();

	TWeakObjectPtr<AActor> FiringShip;

	/** Server: the player who fired (null for the AI), for the combat lock on a hit. */
	TWeakObjectPtr<class ATBPlayerState> Firer;
	TWeakObjectPtr<UWaterBodyComponent> WaterBody;
	float Damage = 0.f;
	FVector LaunchLocation = FVector::ZeroVector; // debug log only
	float LaunchPitchDeg = 0.f;               // debug log only
	bool bFinished = false;
};
