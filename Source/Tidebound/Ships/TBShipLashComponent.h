#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Ships/TBBroadsideComponent.h"
#include "TBShipLashComponent.generated.h"

class ATBShip;
class UStaticMesh;
class UMaterialInterface;
class UStaticMeshComponent;

/** What clients need of a lash (Phase 4 T3): who with, which side, who throws (draws the lines) and who follows. */
USTRUCT()
struct FTBLashNet
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<ATBShip> Partner = nullptr;

	UPROPERTY()
	bool bThrower = false;

	UPROPERTY()
	bool bFollower = false;

	UPROPERTY()
	ETBBroadsideSide FacingSide = ETBBroadsideSide::Starboard;
};

/**
 * Lashing between two ships (Phase 2 spec 7.2). Every ship has one.
 *
 * A grapple (UTBGrappleComponent) calls Lash(). From then on one ship leads and the other follows:
 * the follower's movement component stops integrating and takes GetFollowTransform() each tick, which is the leader's
 * transform times a relative offset. Over PullTime the offset eases from where the follower was to the lashed pose:
 * alongside, parallel or anti-parallel, rails BoardingGap apart, gangways lined up.
 * The leader is the ship with a player at its helm, or else the thrower.
 *
 * The thrower's component holds the pair's state and draws the lines. Either side can cut (CutLines). The lines also
 * part when either ship starts sinking or the grapple points end up further apart than GrappleBreakDistance.
 * Only the server lashes and cuts; clients get the pairing (FTBLashNet) to draw the lines and show the prompts. The ships'
 * poses reach clients as usual (UTBShipMovementComponent's net state).
 */
UCLASS(ClassGroup = (Tidebound), meta = (BlueprintSpawnableComponent))
class TIDEBOUND_API UTBShipLashComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTBShipLashComponent();

	/**
	 * Command (authority): lash Target to Thrower, whose ThrowerSide faces it. Checks nothing about range: see UTBGrappleComponent.
	 * bInstant (tb.Grapple): skip the pull and put the follower straight into the lashed pose.
	 */
	static bool Lash(ATBShip* Thrower, ETBBroadsideSide ThrowerSide, ATBShip* Target, bool bInstant = false);

	/** Command (authority): cut the lines, from either ship. Reason goes to the log. */
	UFUNCTION(BlueprintCallable, Category = "Ship|Lash")
	void CutLines(const FString& Reason);

	UFUNCTION(BlueprintPure, Category = "Ship|Lash")
	bool IsLashed() const { return Partner.IsValid(); }

	UFUNCTION(BlueprintPure, Category = "Ship|Lash")
	ATBShip* GetPartner() const { return Partner.Get(); }

	/** This ship is being carried by its partner. */
	UFUNCTION(BlueprintPure, Category = "Ship|Lash")
	bool IsFollower() const { return IsLashed() && bFollower; }

	/** Still being pulled in (not yet in the lashed pose). */
	UFUNCTION(BlueprintPure, Category = "Ship|Lash")
	bool IsPulling() const;

	/** 0 at the throw, 1 once in the lashed pose. */
	UFUNCTION(BlueprintPure, Category = "Ship|Lash")
	float GetPullAlpha() const;

	/** The side of this ship that faces its partner. */
	ETBBroadsideSide GetFacingSide() const { return FacingSide; }

	/** Follower only: where the hull should be this tick. Only XY and yaw are meant (heading frame); height, pitch and roll are its own. */
	bool GetFollowTransform(FTransform& OutTransform) const;

	// ---- Lines (greybox cables between the grapple points; cosmetic) ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Lash|Lines")
	TObjectPtr<UStaticMesh> LineMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Lash|Lines")
	TObjectPtr<UMaterialInterface> LineMaterial;

	/** The mesh's size along its Z axis (the engine cylinder is 100), so a line can be stretched to length. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Lash|Lines", meta = (ClampMin = "1", Units = "Centimeters"))
	float LineMeshLength = 100.f;

	/** The mesh's diameter (the engine cylinder is 100). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Lash|Lines", meta = (ClampMin = "1", Units = "Centimeters"))
	float LineMeshDiameter = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Lash|Lines", meta = (ClampMin = "0", ClampMax = "8"))
	int32 LineCount = 3;

	/** Spacing between lines, fore and aft along the rail. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Lash|Lines", meta = (ClampMin = "0", Units = "Centimeters"))
	float LineSpacing = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Lash|Lines", meta = (ClampMin = "0.1", Units = "Centimeters"))
	float LineDiameter = 4.f;

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	ATBShip* GetShip() const;
	/** The component that holds the pair's state (the thrower's). */
	const UTBShipLashComponent* GetPairOwner() const;
	ATBShip* GetLeader() const;
	ATBShip* GetFollower() const;

	/** Thrower only: make the ship with a player at its helm the leader, once the pull is done. */
	void UpdateRoles();
	/** Thrower only: cut when a ship sinks or the lines are stretched too far. */
	void CheckBreak();
	void CreateLines();
	void UpdateLines();
	void DestroyLines();

	/** Server: copy the pairing into LashNet for clients. */
	void WriteLashNet();

	UFUNCTION()
	void OnRep_LashNet();

	UPROPERTY(ReplicatedUsing = OnRep_LashNet)
	FTBLashNet LashNet;
	/** Ends of line Index, in world space. */
	void GetLineEnds(int32 Index, FVector& OutA, FVector& OutB) const;

	/** Leader movement ticks before the follower's (and the lines after both). */
	static void SetTickOrder(ATBShip* Leader, ATBShip* Follower, bool bAdd);
	static void Clear(UTBShipLashComponent* Lash);

	TWeakObjectPtr<ATBShip> Partner;
	bool bFollower = false;
	bool bThrower = false;
	ETBBroadsideSide FacingSide = ETBBroadsideSide::Starboard;

	// Pair state (thrower only). Rel* = the follower's transform in the leader's frame (unscaled).
	FTransform RelStart;
	FTransform RelTarget;
	float PullAlpha = 1.f;
	float PullTime = 1.f;
	float BreakDistance = 0.f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Lines;
};
