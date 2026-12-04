#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TBCurrentManager.generated.h"

class UArrowComponent;
class UBillboardComponent;

/**
 * The sea current (Phase 3 spec 1.3), placed once per level like ATBWindManager. No manager = no current.
 * Islands drift with it while unwatched (ATBIsland); ships add it to their velocity (UTBShipData::CurrentScale).
 * Its direction wanders slowly around BaseDirectionDeg, over time and from place to place, so islands far apart drift a
 * little differently. Debug: tb.ShowCurrent 1 draws it at the player.
 */
UCLASS()
class TIDEBOUND_API ATBCurrentManager : public AActor
{
	GENERATED_BODY()

public:
	ATBCurrentManager();

	virtual void Tick(float DeltaSeconds) override;

	/** First current manager in the world, or null. */
	static ATBCurrentManager* Find(const UObject* WorldContextObject);

	/** Current velocity at a world location, m/s, horizontal. */
	UFUNCTION(BlueprintPure, Category = "Current")
	FVector GetCurrentAt(const FVector& Location) const;

	/** Yaw in degrees the current flows toward (0 = +X). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Current")
	float BaseDirectionDeg = 45.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Current", meta = (ClampMin = "0", Units = "MetersPerSecond"))
	float BaseSpeed = 0.4f;

	/** Direction wanders up to +/- this many degrees around BaseDirectionDeg. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Current|Noise", meta = (ClampMin = "0", Units = "Degrees"))
	float NoiseScale = 30.f;

	/** Rough time for one full wander. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Current|Noise", meta = (ClampMin = "1", Units = "Seconds"))
	float NoisePeriod = 600.f;

	/** Distance over which the direction changes as much as it does in one NoisePeriod. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Current|Noise", meta = (ClampMin = "100", Units = "Centimeters"))
	float NoiseDistance = 500000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Current|Noise")
	float NoiseSeed = 41.7f;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

protected:
	virtual void OnConstruction(const FTransform& Transform) override;

private:
	void UpdateEditorArrow();

	UPROPERTY(VisibleAnywhere, Category = "Current")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, Category = "Current")
	TObjectPtr<UArrowComponent> DirectionArrow;

#if WITH_EDITORONLY_DATA
	UPROPERTY()
	TObjectPtr<UBillboardComponent> Sprite;
#endif
};
