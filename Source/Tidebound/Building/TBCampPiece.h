#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/TBInteractableComponent.h"
#include "TBCampPiece.generated.h"

class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UTBBuildableData;
class ATBCharacter;
class APawn;

/** What a piece counts as for the camp tier (Phase 3 spec 5). */
UENUM(BlueprintType)
enum class ETBCampPieceKind : uint8
{
	Other,
	FirePit,
	LeanTo,
	Chest,
	RainCatcher
};

/** The uses a camp piece offers through its UTBCampActionComponents. */
UENUM(BlueprintType)
enum class ETBCampAction : uint8
{
	Cook,
	Rest,
	Stow,
	Take,
	TakeWater
};

/**
 * A placed tier-1 camp piece (Phase 3 spec 5). The Mesh root is set in the Blueprint child (BP_Camp_FirePit, ...),
 * which may add more greybox meshes. Placed pieces are attached to the island they stand on, so they ride its drift
 * and tremors. The same class is spawned as the build ghost (SetGhost before FinishSpawning): no collision, no use,
 * no ticking, every mesh drawn with the ghost material.
 */
UCLASS(Abstract)
class TIDEBOUND_API ATBCampPiece : public AActor
{
	GENERATED_BODY()

public:
	ATBCampPiece();

	ETBCampPieceKind GetKind() const { return Kind; }

	/** The build list entry it was placed from (null if placed in the editor). */
	UTBBuildableData* GetBuildable() const { return Buildable; }
	void SetBuildable(UTBBuildableData* InBuildable) { Buildable = InBuildable; }

	/** Footprint for spacing checks: the buildable's, else DefaultFootprintRadius. */
	float GetFootprintRadius() const;

	/** Call before FinishSpawning: make this a placement ghost drawn with GhostMaterial (parameter "Color"). */
	void SetGhost(UMaterialInterface* GhostMaterial);
	bool IsGhost() const { return bGhost; }

	/** Ghost colour (valid / invalid). */
	void SetGhostColor(const FLinearColor& Color);

	// ---- Uses (called by UTBCampActionComponent) ----
	virtual bool CanUseAction(ETBCampAction Action, const ATBCharacter* Character) const { return false; }
	virtual FText GetActionPrompt(ETBCampAction Action, const ATBCharacter* Character) const { return FText::GetEmpty(); }
	virtual float GetActionHoldTime(ETBCampAction Action, const ATBCharacter* Character) const { return 0.f; }
	/** Authority. */
	virtual bool UseAction(ETBCampAction Action, ATBCharacter* Character) { return false; }

	/**
	 * Under the sea: the calm sea stands more than FloodDepth above the piece's base (the island sank under it). A flooded
	 * fire pit is out, a flooded lean-to is no shelter or respawn point, a flooded rain catcher catches nothing.
	 */
	UFUNCTION(BlueprintPure, Category = "Camp")
	bool IsFlooded() const;

	/**
	 * True when a fire pit has a lean-to, chest and rain catcher within its CampRadius (tier 1). OutCentre = that fire pit.
	 * Builder: only a fire pit that pawn built counts (Phase 4: tier 1 is per builder); null = any fire pit.
	 */
	static bool FindTier1Camp(const UWorld* World, FVector* OutCentre = nullptr, const APawn* Builder = nullptr);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camp")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camp")
	ETBCampPieceKind Kind = ETBCampPieceKind::Other;

	/** Used when the piece has no buildable (placed in the editor). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camp", meta = (ClampMin = "0", Units = "Centimeters"))
	float DefaultFootprintRadius = 100.f;

	/** How far the calm sea may stand above the base before the piece counts as flooded. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camp", meta = (Units = "Centimeters"))
	float FloodDepth = 0.f;

	/** Logs the change once when the piece floods or dries (call from Tick). Returns IsFlooded(). */
	bool UpdateFlooded();

	/** Characters within Radius of Point (warmth from the fire and the lean-to). */
	void GetCharactersNear(const FVector& Point, float Radius, TArray<ATBCharacter*>& Out) const;

	UPROPERTY(Transient, Replicated)
	TObjectPtr<UTBBuildableData> Buildable;

private:
	/** Ghost look on every component, including the Blueprint's (they exist only after construction). */
	void ApplyGhost();

	bool bGhost = false;
	bool bWasFlooded = false;

	mutable TWeakObjectPtr<class UWaterBodyComponent> OceanBody;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> GhostMaterialBase;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> GhostMID;
};

/** A use of a camp piece ("Hold E Cook", "E Rest", "E Stow all"): forwards to the owning ATBCampPiece. */
UCLASS(ClassGroup = (Tidebound), meta = (BlueprintSpawnableComponent))
class TIDEBOUND_API UTBCampActionComponent : public UTBInteractableComponent
{
	GENERATED_BODY()

public:
	UTBCampActionComponent();

	virtual bool CanInteract(const ATBCharacter* Character) const override;
	virtual FText GetPrompt(const ATBCharacter* Character) const override;
	virtual bool Interact(ATBCharacter* Character) override;
	virtual float GetHoldTime(const ATBCharacter* Character) const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camp")
	ETBCampAction Action = ETBCampAction::Rest;

private:
	ATBCampPiece* GetPiece() const;
};
