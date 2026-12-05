#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "TBIslandData.generated.h"

class UCameraShakeBase;
class USoundBase;

/**
 * Per-island tuning (Phase 3 spec 1.2, 10): drift while unwatched and, for Wreckfall, sinking in tremors.
 * DA_Island_Wreckfall, DA_Island_Tidewright.
 */
UCLASS(BlueprintType)
class TIDEBOUND_API UTBIslandData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "General")
	FText DisplayName;

	/** Seen unaided within this distance (to the island's nearest edge, in the view cone; no line-of-sight trace), it is charted. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chart", meta = (ClampMin = "0", Units = "Centimeters"))
	float SightRange = 80000.f;

	// ---- Drift (only while no player is near) ----

	/** Share of the sea current (ATBCurrentManager) the island drifts with. 0 = never drifts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift", meta = (ClampMin = "0"))
	float DriftFactor = 1.f;

	/** The island jumps along its drift path once per this interval, by the distance drifted in it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift", meta = (ClampMin = "1", Units = "Seconds"))
	float DriftStepInterval = 30.f;

	/** No drift step while any player is within this distance of the island's origin. You never see an island move. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drift", meta = (ClampMin = "0", Units = "Centimeters"))
	float DriftFreezeRadius = 150000.f;

	// ---- Sinking (tremors) ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sinking")
	bool bSinks = false;

	/** Drop per tremor. Rod: tune in playtests. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sinking", meta = (ClampMin = "0", Units = "Centimeters", EditCondition = "bSinks"))
	float SinkStep = 25.f;

	/** Time between tremors. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sinking", meta = (ClampMin = "1", Units = "Seconds", EditCondition = "bSinks"))
	float TremorInterval = 240.f;

	/** The island stops sinking after this much in total (a safety cap). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sinking", meta = (ClampMin = "0", Units = "Centimeters", EditCondition = "bSinks"))
	float MaxSinkDepth = 600.f;

	/** Camera shake played for players within TremorFeltRadius at each tremor (optional). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sinking", meta = (EditCondition = "bSinks"))
	TSubclassOf<UCameraShakeBase> TremorShake;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sinking", meta = (ClampMin = "0", EditCondition = "bSinks"))
	float TremorShakeScale = 1.f;

	/** Rumble played at the island at each tremor (optional). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sinking", meta = (EditCondition = "bSinks"))
	TObjectPtr<USoundBase> TremorSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sinking", meta = (ClampMin = "0", Units = "Centimeters", EditCondition = "bSinks"))
	float TremorFeltRadius = 60000.f;
};
