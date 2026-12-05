#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TBShipEffectsComponent.generated.h"

class ATBShip;
class UNiagaraSystem;
class UNiagaraComponent;
class USoundBase;
class UAudioComponent;
class UStaticMeshComponent;
class UTBBroadsideComponent;
class UTBHullComponent;

/**
 * Cosmetic ship feedback, driven only by reading ship state (never writes it), so it runs the same on every machine:
 * - Niagara bow wave and wake, scaled by speed through a float user parameter (IntensityParameter, 0..1),
 * - a one-shot bow spray when the bow drops sharply into a wave,
 * - sail visual: the sail mesh shortens with SailLevel (keeping its foot on the boom), bellies out with Efficiency and flutters
 *   when luffing; extra sails (a jib) shrink toward their own origin (the tack) as the sail comes in,
 * - sounds: wind loop scaled by speed, random hull creaks (more often in a seaway), sail flap loop when luffing,
 * - per gun: muzzle flash + smoke and a cannon boom (from the broadsides' OnGunFired),
 * - per hull hit: wood splinters and a crunch (from the hull's OnHullHit),
 * - camera shake when this ship fires or is hit, only on the machine that controls it.
 * Every asset is optional; missing ones are skipped.
 */
UCLASS(ClassGroup = (Tidebound), meta = (BlueprintSpawnableComponent))
class TIDEBOUND_API UTBShipEffectsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTBShipEffectsComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// ---- Water effects ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Water")
	TObjectPtr<UNiagaraSystem> BowWaveSystem;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Water")
	TObjectPtr<UNiagaraSystem> WakeSystem;

	/** One-shot burst at the bow when it slams into a wave. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Water")
	TObjectPtr<UNiagaraSystem> SpraySystem;

	/** Float user parameter (0..1) each system reads to scale itself. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Water")
	FName IntensityParameter = TEXT("Intensity");

	/** Bow wave / spray position relative to the hull (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Water")
	FVector BowOffset = FVector(560.0, 0.0, 0.0);

	/** Wake position relative to the hull (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Water")
	FVector SternOffset = FVector(-560.0, 0.0, 0.0);

	/** Below this speed the bow wave and wake are switched off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Water", meta = (ClampMin = "0", Units = "MetersPerSecond"))
	float MinEffectSpeed = 0.5f;

	/** Bow must drop at least this fast (deg/s of pitch) to throw spray. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Water", meta = (ClampMin = "0"))
	float SprayPitchRate = 5.f;

	/** Spray also needs this fraction of top speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Water", meta = (ClampMin = "0", ClampMax = "1"))
	float SprayMinSpeedFraction = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Water", meta = (ClampMin = "0", Units = "Seconds"))
	float SprayCooldown = 1.2f;

	// ---- Sail visual ----

	/** Name of the sail mesh component on the ship Blueprint. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Sail")
	FName SailComponentName = TEXT("SailMesh");

	/**
	 * Other sails that set and furl with the main (a jib). Each is a scene component (a pivot placed at the sail's tack, with
	 * the sail mesh under it): it scales uniformly toward its origin as the sail comes in, and bellies like the main.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Sail")
	TArray<FName> ExtraSailComponentNames;

	/** Sail height scale when furled (the sail shrinks down onto the boom). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Sail", meta = (ClampMin = "0.01", ClampMax = "1"))
	float FurledHeightScale = 0.12f;

	/** Sail thickness multiplier at full Efficiency (the "belly"); 1 = flat. A flat greybox sail needs a big one; a modelled sail already has its belly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Sail", meta = (ClampMin = "1"))
	float FullBellyScale = 15.f;

	/** Below this Efficiency with sail up, the sail luffs (flutters and flaps). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Sail", meta = (ClampMin = "0", ClampMax = "1"))
	float LuffEfficiency = 0.1f;

	/** Sail must be raised past this level to luff (a furled sail can't flap). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Sail", meta = (ClampMin = "0", ClampMax = "1"))
	float LuffMinSailLevel = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Sail", meta = (ClampMin = "0", Units = "Degrees"))
	float LuffFlutterDeg = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Sail", meta = (ClampMin = "0"))
	float LuffFlutterHz = 5.f;

	/** How fast the sail shape follows its target (1/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Sail", meta = (ClampMin = "0"))
	float SailShapeInterpSpeed = 4.f;

	// ---- Sound ----

	/** Looping wind/rush sound (mark the sound wave as looping). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Sound")
	TObjectPtr<USoundBase> WindLoopSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Sound", meta = (ClampMin = "0"))
	float WindMinVolume = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Sound", meta = (ClampMin = "0"))
	float WindMaxVolume = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Sound", meta = (ClampMin = "0.1"))
	float WindMinPitch = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Sound", meta = (ClampMin = "0.1"))
	float WindMaxPitch = 1.25f;

	/** One-shot hull creak, played at random intervals. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Sound")
	TObjectPtr<USoundBase> CreakSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Sound", meta = (ClampMin = "0.1", Units = "Seconds"))
	float CreakIntervalMin = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Sound", meta = (ClampMin = "0.1", Units = "Seconds"))
	float CreakIntervalMax = 7.f;

	/** Roll/pitch motion (deg/s) at which creaks come twice as often. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Sound", meta = (ClampMin = "0.1"))
	float CreakMotionRef = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Sound", meta = (ClampMin = "0"))
	float CreakVolume = 0.7f;

	/** Each creak's volume is CreakVolume times a random value in this range. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Sound", meta = (ClampMin = "0"))
	FVector2D CreakVolumeJitter = FVector2D(0.7, 1.0);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Sound", meta = (ClampMin = "0.1"))
	FVector2D CreakPitchRange = FVector2D(0.85, 1.15);

	/** Looping canvas flap while luffing (mark the sound wave as looping). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Sound")
	TObjectPtr<USoundBase> SailFlapSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Sound", meta = (ClampMin = "0", Units = "Seconds"))
	float SailFlapFadeTime = 0.4f;

	/** Where the flap sound sits, relative to the hull (cm): up in the rig. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Sound")
	FVector SailFlapOffset = FVector(0.0, 0.0, 600.0);

	// ---- Guns ----

	/** One-shot flash + smoke spawned at the muzzle, pointing along the barrel (+X). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Guns")
	TObjectPtr<UNiagaraSystem> MuzzleSystem;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Guns")
	TObjectPtr<USoundBase> CannonFireSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Guns", meta = (ClampMin = "0"))
	float CannonVolume = 1.f;

	/** Random pitch range so a ripple of guns doesn't sound like one sample repeated. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Guns", meta = (ClampMin = "0.1"))
	FVector2D CannonPitchRange = FVector2D(0.85, 1.1);

	// ---- Hits ----

	/** One-shot wood splinters at the hit point, pointing out of the hull (+X). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Hits")
	TObjectPtr<UNiagaraSystem> SplinterSystem;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Hits")
	TObjectPtr<USoundBase> HitCrunchSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Hits", meta = (ClampMin = "0"))
	float HitCrunchVolume = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Hits", meta = (ClampMin = "0.1"))
	FVector2D HitCrunchPitchRange = FVector2D(0.85, 1.15);

	/** Splinters leave the hull angled this far above horizontal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Hits", meta = (Units = "Degrees"))
	float SplinterUpAngle = 20.f;

	// ---- Camera shake (only for the locally controlled ship) ----

	/** Shake added per gun fired (a full broadside ripples several of these). See ATBShip::AddCameraShake. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Shake", meta = (ClampMin = "0", ClampMax = "1"))
	float FireShakePerGun = 0.15f;

	/** Shake added per hit taken. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Shake", meta = (ClampMin = "0", ClampMax = "1"))
	float HitShake = 0.6f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	ATBShip* GetShip() const;
	void UpdateWater(const ATBShip& Ship, float SpeedFraction, float PitchRate, float DeltaTime);
	void UpdateSail(const ATBShip& Ship, float DeltaTime);
	void UpdateSound(float SpeedFraction, float MotionRate, bool bLuffing, float DeltaTime);

	UFUNCTION()
	void HandleGunFired(UTBBroadsideComponent* Broadside, USceneComponent* GunPort, FVector LaunchVelocity);

	UFUNCTION()
	void HandleHullHit(UTBHullComponent* Hull, FVector WorldLocation, float Damage, bool bOpenedLeak);

	/** Kicks the camera if this ship is the local player's. */
	void ShakeLocalCamera(float Strength) const;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> BowWaveComponent;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> WakeComponent;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> WindComponent;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> FlapComponent;

	struct FSailVisual
	{
		TWeakObjectPtr<USceneComponent> Component;
		FVector BaseLocation = FVector::ZeroVector;
		FVector BaseScale = FVector::OneVector;
		FRotator BaseRotation = FRotator::ZeroRotator;
		float FootZ = 0.f; // the mesh's lowest point, in its own space (cm): kept fixed as the main sail shortens
		bool bUniformFurl = false;
	};
	TArray<FSailVisual> SailVisuals;
	float SailHeightScale = 1.f;
	float SailBelly = 0.f;
	float LuffAlpha = 0.f;
	float LuffPhase = 0.f;

	float LastPitch = 0.f;
	float LastRoll = 0.f;
	bool bHasLastAttitude = false;
	float SprayTimer = 0.f;
	float CreakTimer = 0.f;
	bool bFlapPlaying = false;
};
