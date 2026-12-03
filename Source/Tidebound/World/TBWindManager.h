#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TBWindManager.generated.h"

class UArrowComponent;
class UBillboardComponent;

/**
 * Global wind source, placed once per level.
 * T2: static wind only (placeable, queryable). T5 adds drift, gusts and the tb.ShowWind debug arrow.
 */
UCLASS()
class TIDEBOUND_API ATBWindManager : public AActor
{
	GENERATED_BODY()

public:
	ATBWindManager();

	/**
	 * Wind at a world location. Same everywhere for now; the signature allows regional wind later.
	 * @param OutDirection  Unit vector the wind blows TO (horizontal).
	 * @param OutStrength   0..1.
	 */
	UFUNCTION(BlueprintPure, Category = "Wind")
	void GetWindAt(const FVector& Location, FVector& OutDirection, float& OutStrength) const;

	/** Yaw in degrees the wind blows toward (0 = +X). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wind")
	float BaseDirectionDeg = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wind", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BaseStrength = 0.7f;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

protected:
	virtual void OnConstruction(const FTransform& Transform) override;

private:
	void UpdateEditorArrow();

	UPROPERTY(VisibleAnywhere, Category = "Wind")
	TObjectPtr<USceneComponent> SceneRoot;

	/** Editor-only visual of the base wind direction. */
	UPROPERTY(VisibleAnywhere, Category = "Wind")
	TObjectPtr<UArrowComponent> DirectionArrow;

#if WITH_EDITORONLY_DATA
	UPROPERTY()
	TObjectPtr<UBillboardComponent> Sprite;
#endif
};
