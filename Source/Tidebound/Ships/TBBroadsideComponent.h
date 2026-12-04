#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "TBBroadsideComponent.generated.h"

class ATBShip;
class UTBShipData;

UENUM(BlueprintType)
enum class ETBBroadsideSide : uint8
{
	Port,
	Starboard
};

/**
 * One side's battery of guns. Gun ports are child USceneComponents placed in the ship Blueprint
 * (forward vector pointing out of the hull); this component collects them and owns the side's elevation.
 * Ports are attached to the hull, so a gun's world direction already includes the ship's roll and pitch.
 * T11: ports, elevation. T12 adds the arc preview, staggered fire and reload.
 */
UCLASS(ClassGroup = (Tidebound), meta = (BlueprintSpawnableComponent))
class TIDEBOUND_API UTBBroadsideComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UTBBroadsideComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// ---- Commands (authority only) ----

	/** Sets the gun elevation in degrees, clamped to the ship data's MinElevation..MaxElevation. */
	UFUNCTION(BlueprintCallable, Category = "Ship|Broadside")
	void SetElevation(float NewElevationDeg);

	UFUNCTION(BlueprintCallable, Category = "Ship|Broadside")
	void AdjustElevation(float DeltaDeg);

	// ---- Queries ----

	UFUNCTION(BlueprintPure, Category = "Ship|Broadside")
	ETBBroadsideSide GetSide() const { return Side; }

	UFUNCTION(BlueprintPure, Category = "Ship|Broadside")
	float GetElevation() const { return ElevationDeg; }

	/** Gun ports ordered bow to stern. */
	UFUNCTION(BlueprintPure, Category = "Ship|Broadside")
	const TArray<USceneComponent*>& GetGunPorts() const { return GunPorts; }

	/** Port used for the arc preview (middle of the battery). Null if the side has no ports. */
	UFUNCTION(BlueprintPure, Category = "Ship|Broadside")
	USceneComponent* GetMiddleGunPort() const;

	/** World-space barrel direction of a port: its forward vector raised by the current elevation. */
	UFUNCTION(BlueprintPure, Category = "Ship|Broadside")
	FVector GetGunDirection(const USceneComponent* GunPort) const;

	/** Which side of the ship this battery fires toward. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Broadside")
	ETBBroadsideSide Side = ETBBroadsideSide::Starboard;

	/** Elevation the guns start at. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Broadside", meta = (Units = "Degrees"))
	float InitialElevation = 2.f;

protected:
	virtual void BeginPlay() override;

private:
	const UTBShipData* GetShipData() const;
	bool HasBroadsideAuthority() const;
	void CollectGunPorts();

	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> GunPortRefs; // keeps GunPorts referenced for GC

	TArray<USceneComponent*> GunPorts;
	float ElevationDeg = 0.f;
};
