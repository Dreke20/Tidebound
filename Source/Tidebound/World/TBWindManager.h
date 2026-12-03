#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TBWindManager.generated.h"

class UArrowComponent;
class UBillboardComponent;

/**
 * Global wind source, placed once per level.
 * Direction drifts slowly around BaseDirectionDeg; strength gusts around BaseStrength.
 * Debug: console variable tb.ShowWind 1 draws the wind above the player's ship.
 */
UCLASS()
class TIDEBOUND_API ATBWindManager : public AActor
{
	GENERATED_BODY()

public:
	ATBWindManager();

	virtual void Tick(float DeltaSeconds) override;

	/** First wind manager in the world (cached per call site by callers). */
	static ATBWindManager* Find(const UObject* WorldContextObject);

	/**
	 * Wind at a world location. Same everywhere for now; the signature allows regional wind later.
	 * @param OutDirection  Unit vector the wind blows TO (horizontal).
	 * @param OutStrength   0..1 (gusts can briefly exceed BaseStrength, clamped to 1).
	 */
	UFUNCTION(BlueprintPure, Category = "Wind")
	void GetWindAt(const FVector& Location, FVector& OutDirection, float& OutStrength) const;

	/** Current wind yaw in degrees (direction the wind blows toward, 0 = +X). */
	UFUNCTION(BlueprintPure, Category = "Wind")
	float GetCurrentDirectionDeg() const { return CurrentDirectionDeg; }

	/** Yaw in degrees the wind blows toward (0 = +X). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wind")
	float BaseDirectionDeg = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wind", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BaseStrength = 0.7f;

	/** Direction wanders up to +/- this many degrees around BaseDirectionDeg. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wind|Drift", meta = (ClampMin = "0", Units = "Degrees"))
	float DriftRangeDeg = 40.f;

	/** Rough time for one full drift swing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wind|Drift", meta = (ClampMin = "1", Units = "Seconds"))
	float DriftPeriod = 180.f;

	/** Strength varies by up to +/- this fraction. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wind|Gusts", meta = (ClampMin = "0", ClampMax = "1"))
	float GustAmount = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wind|Gusts", meta = (ClampMin = "0.1", Units = "Seconds"))
	float GustPeriod = 8.f;

	/** Offsets the noise so different levels or sessions get different weather. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wind")
	float NoiseSeed = 17.3f;

	/** Freeze drift and gusts (useful when tuning sails). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind")
	bool bFreezeWind = false;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;

private:
	void UpdateWind(float TimeSeconds);
	void UpdateEditorArrow();
	void DrawDebugWind() const;

	float CurrentDirectionDeg = 0.f;
	float CurrentStrength = 0.f;

	UPROPERTY(VisibleAnywhere, Category = "Wind")
	TObjectPtr<USceneComponent> SceneRoot;

	/** Visual of the base wind direction in the editor. */
	UPROPERTY(VisibleAnywhere, Category = "Wind")
	TObjectPtr<UArrowComponent> DirectionArrow;

#if WITH_EDITORONLY_DATA
	UPROPERTY()
	TObjectPtr<UBillboardComponent> Sprite;
#endif
};
