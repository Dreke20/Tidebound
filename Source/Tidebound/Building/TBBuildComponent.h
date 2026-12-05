#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TBBuildComponent.generated.h"

class ATBCharacter;
class ATBIsland;
class UTBBuildableData;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTBPiecePlacedEvent, UTBBuildableData*, Buildable, AActor*, Piece);

/**
 * Build mode on the character (Phase 3 spec 5). B opens it with the first piece of UTBCharacterData::Buildables;
 * B again picks the next piece, and after the last one closes it. A ghost of the piece follows the look point,
 * green where it can stand and red (with the reason on the HUD) where it can't. The wheel turns it, LMB places it
 * (PlacePiece, which takes the cost and attaches the piece to the island), RMB closes build mode.
 * Placing the fourth kind of piece near a fire pit reaches tier 1 ("Camp established").
 */
UCLASS(ClassGroup = (Tidebound), meta = (BlueprintSpawnableComponent))
class TIDEBOUND_API UTBBuildComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTBBuildComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// ---- Commands (local player) ----

	/** B: open build mode, or pick the next piece; after the last piece, close. */
	UFUNCTION(BlueprintCallable, Category = "Build")
	void CycleBuildMode();

	/** Pick a piece by its index in the build list (opens build mode). */
	UFUNCTION(BlueprintCallable, Category = "Build")
	void SelectPiece(int32 Index);

	/** RMB / B (Circle): close build mode. */
	UFUNCTION(BlueprintCallable, Category = "Build")
	void CancelBuild();

	/** Wheel / bumpers: turn the ghost by Steps * RotateStep degrees. */
	UFUNCTION(BlueprintCallable, Category = "Build")
	void RotateGhost(float Steps);

	/** LMB: place the selected piece where the ghost stands, if it can stand there. */
	UFUNCTION(BlueprintCallable, Category = "Build")
	bool ConfirmPlace();

	/** Command (authority): place Buildable at Location (on the ground below it), turned to Yaw. Checks everything again. */
	UFUNCTION(BlueprintCallable, Category = "Build")
	AActor* PlacePiece(UTBBuildableData* Buildable, FVector Location, float Yaw);

	// ---- State for the HUD ----

	UFUNCTION(BlueprintPure, Category = "Build")
	bool IsBuilding() const { return SelectedIndex != INDEX_NONE; }

	UFUNCTION(BlueprintPure, Category = "Build")
	int32 GetSelectedIndex() const { return SelectedIndex; }

	UTBBuildableData* GetSelected() const;
	const TArray<TObjectPtr<UTBBuildableData>>& GetBuildables() const;

	/** Whether the character can pay for Buildable now. */
	bool CanAfford(const UTBBuildableData* Buildable) const;

	/** The ghost has a spot and it is valid. */
	UFUNCTION(BlueprintPure, Category = "Build")
	bool IsPlacementValid() const { return bPlacementValid; }

	/** Why the ghost is red (empty when valid). */
	UFUNCTION(BlueprintPure, Category = "Build")
	FText GetInvalidReason() const { return InvalidReason; }

	UFUNCTION(BlueprintPure, Category = "Build")
	bool IsCampEstablished() const { return bCampEstablished; }

	/** World time when tier 1 was reached, or -1. */
	float GetCampEstablishedTime() const { return CampEstablishedTime; }

	UPROPERTY(BlueprintAssignable, Category = "Build")
	FTBPiecePlacedEvent OnPiecePlaced;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Degrees per wheel notch or bumper press. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Build", meta = (ClampMin = "1", ClampMax = "180", Units = "Degrees"))
	float RotateStep = 15.f;

	/** Leave build mode after placing a piece. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Build")
	bool bExitAfterPlace = true;

	/** Waterline pieces: directions (around the footprint, and out from it toward the shore) checked for depth and dry land. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Build", meta = (ClampMin = "4", ClampMax = "32"))
	int32 WaterlineSamples = 8;

	/** Waterline pieces: step of the search for dry land within RaftShoreDistance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Build", meta = (ClampMin = "50", Units = "Centimeters"))
	float ShoreSearchStep = 250.f;

	/** The look trace reaches this much further than BuildRange (looking down a slope). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Build", meta = (ClampMin = "1"))
	float LookTraceScale = 2.f;

	/** Land pieces: the ground is looked for this far above and below the look point (a tremor may have dropped it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Build|Placement", meta = (ClampMin = "0", Units = "Centimeters"))
	float GroundProbeUp = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Build|Placement", meta = (ClampMin = "0", Units = "Centimeters"))
	float GroundProbeDown = 300.f;

	/** Waterline pieces: sea-bed traces start this far above the calm sea. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Build|Placement", meta = (ClampMin = "0", Units = "Centimeters"))
	float SeaBedProbeUp = 300.f;

	/** Waterline pieces: shore traces start this far above the sea (higher than any island). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Build|Placement", meta = (ClampMin = "0", Units = "Centimeters"))
	float ShoreProbeUp = 2000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Build")
	FLinearColor GhostValidColor = FLinearColor(0.2f, 0.9f, 0.3f, 0.45f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Build")
	FLinearColor GhostInvalidColor = FLinearColor(0.95f, 0.15f, 0.1f, 0.45f);

private:
	ATBCharacter* GetCharacter() const;

	/**
	 * Can Buildable stand at Location (the ground is found straight below it)? Fills OutGround (the ground point) and
	 * OutIsland; OutReason says why not.
	 */
	bool CheckPlacement(const UTBBuildableData* Buildable, const FVector& Location, FVector& OutGround, ATBIsland*& OutIsland, FText& OutReason) const;

	/**
	 * Waterline rule (the raft, spec 6): the water under the footprint (its centre and a ring at FootprintRadius) is between
	 * RaftMinDepth and RaftMaxDepth deep at calm sea level, dry land is within RaftShoreDistance, and no ship is in the way.
	 * OutGround is the centre at calm sea level; OutIsland the island whose shelf it is on.
	 */
	bool CheckWaterline(const UTBBuildableData* Buildable, const FVector& Location, FVector& OutGround, ATBIsland*& OutIsland, FText& OutReason) const;

	/** Calm sea level at a world XY (the ocean body's water plane). */
	float CalmSeaAt(const FVector& Location) const;

	/** Follow the look point with the ghost and recheck it. */
	void UpdateGhost();
	void SpawnGhost();
	void DestroyGhost();
	void CheckCamp();

	TWeakObjectPtr<AActor> Ghost;
	int32 SelectedIndex = INDEX_NONE;
	float GhostYaw = 0.f;      // turn added with the wheel
	float GhostWorldYaw = 0.f; // where the ghost faces now
	FVector GhostLocation = FVector::ZeroVector;
	bool bHasSpot = false;
	bool bPlacementValid = false;
	FText InvalidReason;
	bool bCampEstablished = false;
	float CampEstablishedTime = -1.f;
	mutable TWeakObjectPtr<class UWaterBodyComponent> OceanBody;
};
