#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "TBBroadsideComponent.generated.h"

class ATBShip;
class UTBShipData;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMesh;

UENUM(BlueprintType)
enum class ETBBroadsideSide : uint8
{
	Port,
	Starboard
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTBBroadsideEvent, UTBBroadsideComponent*, Broadside);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FTBGunFiredEvent, UTBBroadsideComponent*, Broadside, USceneComponent*, GunPort, FVector, LaunchVelocity);

/**
 * One side's battery of guns. Gun ports are child USceneComponents placed in the ship Blueprint
 * (forward vector pointing out of the hull); this component collects them and owns the side's elevation.
 * Ports are attached to the hull, so a gun's world direction already includes the ship's roll and pitch.
 * Fire() ripples the guns bow to stern FireStagger apart, each shot with random spread, then the side reloads.
 * While the local player aims this side, the predicted path of the middle gun is drawn as markers.
 * Network (Phase 4 T4): the elevation is set on the machine that aims (the owning client, or the server for the AI) and
 * sent with the fire command (ATBShip::ServerFireSide). Only the server fires shots. Clients see a volley through the
 * replicated VolleyCount: they ripple the same guns for the muzzle effects (no shots) and run the reload timer themselves,
 * snapping to loaded when the server says so.
 */
UCLASS(ClassGroup = (Tidebound), meta = (BlueprintSpawnableComponent))
class TIDEBOUND_API UTBBroadsideComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UTBBroadsideComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// ---- Commands ----

	/**
	 * Sets the gun elevation in degrees, clamped to the ship data's MinElevation..MaxElevation. On the server, or on the
	 * client that controls the ship (its aim is local and goes to the server with the fire command).
	 */
	UFUNCTION(BlueprintCallable, Category = "Ship|Broadside")
	void SetElevation(float NewElevationDeg);

	UFUNCTION(BlueprintCallable, Category = "Ship|Broadside")
	void AdjustElevation(float DeltaDeg);

	/** Authority only: fires the side if it is loaded. Returns true if a volley started. */
	UFUNCTION(BlueprintCallable, Category = "Ship|Broadside")
	bool Fire();

	// ---- Queries ----

	UFUNCTION(BlueprintPure, Category = "Ship|Broadside")
	ETBBroadsideSide GetSide() const { return Side; }

	UFUNCTION(BlueprintPure, Category = "Ship|Broadside")
	float GetElevation() const { return ElevationDeg; }

	/** Gun ports ordered bow to stern. */
	UFUNCTION(BlueprintPure, Category = "Ship|Broadside")
	const TArray<USceneComponent*>& GetGunPorts() const { return GunPorts; }

	/** False on a ship with no gun ports on this side (the raft): it can't aim or fire, and the HUD hides its reload row. */
	bool HasGuns() const { return GunPorts.Num() > 0; }

	/** Port used for the arc preview (middle of the battery). Null if the side has no ports. */
	UFUNCTION(BlueprintPure, Category = "Ship|Broadside")
	USceneComponent* GetMiddleGunPort() const;

	/** World-space barrel direction of a port: its forward vector raised by the current elevation. */
	UFUNCTION(BlueprintPure, Category = "Ship|Broadside")
	FVector GetGunDirection(const USceneComponent* GunPort) const;

	/** Loaded and not mid-volley: Fire() will work. */
	UFUNCTION(BlueprintPure, Category = "Ship|Broadside")
	bool IsLoaded() const { return bLoaded && !IsFiring(); }

	/** A volley is rippling down the side. */
	UFUNCTION(BlueprintPure, Category = "Ship|Broadside")
	bool IsFiring() const { return NextGunIndex != INDEX_NONE; }

	/** 0 just fired .. 1 loaded. */
	UFUNCTION(BlueprintPure, Category = "Ship|Broadside")
	float GetReloadFraction() const;

	/** Shot start velocity (cm/s) for a barrel direction: direction x MuzzleSpeed + ship velocity. */
	UFUNCTION(BlueprintPure, Category = "Ship|Broadside")
	FVector GetLaunchVelocity(const FVector& BarrelDirection) const;

	/**
	 * Predicts the middle gun's shot (no spread) until it hits something or drops into the sea.
	 * Returns false if the side has no ports or no ship data. OutLanding is the end of the path.
	 */
	UFUNCTION(BlueprintCallable, Category = "Ship|Broadside")
	bool PredictArc(TArray<FVector>& OutPoints, FVector& OutLanding) const;

	/** The first gun of a volley fired. */
	UPROPERTY(BlueprintAssignable, Category = "Ship|Broadside")
	FTBBroadsideEvent OnSideFired;

	/** The side finished reloading. */
	UPROPERTY(BlueprintAssignable, Category = "Ship|Broadside")
	FTBBroadsideEvent OnSideReloaded;

	/** One gun fired (muzzle effects, sound). */
	UPROPERTY(BlueprintAssignable, Category = "Ship|Broadside")
	FTBGunFiredEvent OnGunFired;

	/** Which side of the ship this battery fires toward. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Broadside")
	ETBBroadsideSide Side = ETBBroadsideSide::Starboard;

	/** Elevation the guns start at. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Broadside", meta = (Units = "Degrees"))
	float InitialElevation = 2.f;

	// ---- Arc preview ----

	/** Marker drawn along the predicted path. Defaults to the engine sphere. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Broadside|Arc Preview")
	TObjectPtr<UStaticMesh> ArcMarkerMesh;

	/** Marker material; needs a vector parameter named ArcColorParameter. Defaults to the engine basic-shape material. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Broadside|Arc Preview")
	TObjectPtr<UMaterialInterface> ArcMarkerMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Broadside|Arc Preview")
	FName ArcColorParameter = TEXT("Color");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Broadside|Arc Preview")
	FLinearColor ArcLoadedColor = FLinearColor(1.f, 0.75f, 0.2f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Broadside|Arc Preview")
	FLinearColor ArcReloadingColor = FLinearColor(0.35f, 0.35f, 0.35f);

	/** Marker size along the path (the engine sphere is 1 m across at scale 1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Broadside|Arc Preview", meta = (ClampMin = "0.01"))
	float ArcMarkerScale = 0.35f;

	/** Marker size where the shot lands. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Broadside|Arc Preview", meta = (ClampMin = "0.01"))
	float ArcLandingMarkerScale = 2.f;

	/** Markers keep their size up to this distance from the gun, then grow with distance so far ones stay readable. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Broadside|Arc Preview", meta = (ClampMin = "1", Units = "Centimeters"))
	float ArcMarkerGrowthDistance = 8000.f;

	/** Path points per second of flight; with ~90 m/s shots, 8 gives a marker every ~11 m. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Broadside|Arc Preview", meta = (ClampMin = "1", ClampMax = "60"))
	float ArcPointsPerSecond = 8.f;

	/** Longest flight time predicted. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Broadside|Arc Preview", meta = (ClampMin = "0.5", Units = "Seconds"))
	float ArcMaxFlightTime = 8.f;

	/** Skip markers this close to the gun, so they don't clutter the rail. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Broadside|Arc Preview", meta = (ClampMin = "0", Units = "Centimeters"))
	float ArcMinMarkerDistance = 800.f;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	const UTBShipData* GetShipData() const;
	bool HasBroadsideAuthority() const;
	bool CanSetElevation() const;
	void StartVolley();

	UFUNCTION()
	void OnRep_VolleyCount();

	UFUNCTION()
	void OnRep_Loaded();
	void CollectGunPorts();
	void UpdateVolley(float DeltaTime);
	void FireGun(USceneComponent* GunPort);
	FVector GetMuzzleLocation(const USceneComponent* GunPort, const FVector& BarrelDirection) const;
	bool ShouldShowArc() const;
	void UpdateArcPreview();
	void HideArcPreview();

	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> GunPortRefs; // keeps GunPorts referenced for GC

	TArray<USceneComponent*> GunPorts;

	/** Sent to everyone but the aiming player (who sets it locally), so their muzzle flashes point the right way. */
	UPROPERTY(Replicated)
	float ElevationDeg = 0.f;

	/** Bumped by the server for each volley. */
	UPROPERTY(ReplicatedUsing = OnRep_VolleyCount)
	uint8 VolleyCount = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Loaded)
	bool bLoaded = true;
	int32 NextGunIndex = INDEX_NONE; // next gun to fire in the current volley
	float StaggerTimer = 0.f;
	float ReloadRemaining = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> ArcMarkers;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ArcMaterial;

	bool bArcShowingLoaded = false;
};
