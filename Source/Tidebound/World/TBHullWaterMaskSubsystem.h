#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TBHullWaterMaskSubsystem.generated.h"

/**
 * Hides the sea inside ship hulls, so waves never show over a deck.
 *
 * Every frame it writes the hulls nearest the camera (transform + UTBShipData::WaterMask shape) into the
 * MPC_TBHullMask slots. M_TBWater tests each water pixel against those hulls and clips the ones inside.
 * A ship that is sinking is left out, so the sea floods its deck.
 */
UCLASS()
class TIDEBOUND_API UTBHullWaterMaskSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
};
