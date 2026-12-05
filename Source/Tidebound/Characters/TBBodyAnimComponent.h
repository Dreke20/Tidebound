#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TBBodyAnimComponent.generated.h"

class UAnimationAsset;
class UAnimSequenceBase;
class UBlendSpace;
class USkeletalMeshComponent;

/**
 * Plays the character's skeletal body from its movement, without an Anim Blueprint: the mesh runs in single-node mode and
 * this picks the asset each frame (placeholder animation for the placeholder Gilded Charter model, Phase 4 T7).
 * - on deck, ashore, swimming, climbing or at the helm: the idle/walk/run blend space (Direction, Speed);
 * - in the air for longer than MinAirTime: the jump while rising, then the fall loop.
 * Switching assets cuts without a blend. Runs wherever the body is drawn (not on a dedicated server).
 */
UCLASS(ClassGroup = (Tidebound), meta = (BlueprintSpawnableComponent))
class TIDEBOUND_API UTBBodyAnimComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTBBodyAnimComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

	/** 2D blend space: X = Direction (degrees, -180..180), Y = Speed (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body Animation")
	TObjectPtr<UBlendSpace> Locomotion;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body Animation")
	TObjectPtr<UAnimSequenceBase> JumpAnim;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body Animation")
	TObjectPtr<UAnimSequenceBase> FallAnim;

	/** Short hops (a wave lifting the deck, a step down) stay in the locomotion pose for this long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body Animation", meta = (ClampMin = "0", Units = "Seconds"))
	float MinAirTime = 0.25f;

	/** Rising faster than this when leaving the ground counts as a jump straight away. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body Animation", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float JumpRiseSpeed = 150.f;

	/** Speeds below this read as standing still (the blend space's idle). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body Animation", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float IdleSpeed = 10.f;

	/** Swimming plays the locomotion at this speed scale, so a slow swim doesn't read as a sprint. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body Animation", meta = (ClampMin = "0"))
	float SwimSpeedScale = 0.5f;

private:
	USkeletalMeshComponent* GetBody() const;
	void Play(UAnimationAsset* Asset, bool bLooping);

	TWeakObjectPtr<UAnimationAsset> Playing;
	float AirTime = 0.f;
};
