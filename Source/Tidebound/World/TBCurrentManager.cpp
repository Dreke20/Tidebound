#include "World/TBCurrentManager.h"
#include "Core/TBGameState.h"
#include "Engine/Engine.h"
#include "Components/ArrowComponent.h"
#include "Components/BillboardComponent.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarTBShowCurrent(
	TEXT("tb.ShowCurrent"),
	0,
	TEXT("1 = draw the sea current (direction and speed) at the player."),
	ECVF_Cheat);

ATBCurrentManager::ATBCurrentManager()
{
	PrimaryActorTick.bCanEverTick = true; // only for the debug draw

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	DirectionArrow = CreateDefaultSubobject<UArrowComponent>(TEXT("DirectionArrow"));
	DirectionArrow->SetupAttachment(SceneRoot);
	DirectionArrow->ArrowSize = 4.f;
	DirectionArrow->ArrowColor = FColor(40, 160, 255);
	DirectionArrow->SetUsingAbsoluteRotation(true);
	DirectionArrow->bIsScreenSizeScaled = true;

#if WITH_EDITORONLY_DATA
	Sprite = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Sprite"));
	if (Sprite)
	{
		Sprite->SetupAttachment(SceneRoot);
	}
#endif
}

ATBCurrentManager* ATBCurrentManager::Find(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<ATBCurrentManager> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

FVector ATBCurrentManager::GetCurrentAt(const FVector& Location) const
{
	const UWorld* World = GetWorld();
	const float Time = static_cast<float>(ATBGameState::GetSyncedTime(World)); // same on every machine
	const float Along = static_cast<float>((Location.X + Location.Y) / FMath::Max(100.f, NoiseDistance));
	// PerlinNoise1D is smooth and roughly in [-1, 1]; scale up a little so the full range is reachable (as the wind does).
	const float Noise = FMath::Clamp(FMath::PerlinNoise1D(NoiseSeed + Time / FMath::Max(1.f, NoisePeriod) + Along) * 1.6f, -1.f, 1.f);
	return FRotator(0.f, BaseDirectionDeg + NoiseScale * Noise, 0.f).Vector() * BaseSpeed;
}

void ATBCurrentManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

#if ENABLE_DRAW_DEBUG
	if (CVarTBShowCurrent.GetValueOnGameThread() != 0)
	{
		const UWorld* World = GetWorld();
		const APlayerController* PC = World && GEngine ? GEngine->GetFirstLocalPlayerController(World) : nullptr; // the viewer here
		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		const FVector Anchor = (Pawn ? Pawn->GetActorLocation() : GetActorLocation()) + FVector(0.f, 0.f, 1200.f);
		const FVector Current = GetCurrentAt(Anchor);
		const FVector Dir = Current.GetSafeNormal();
		const float Length = 300.f + 1500.f * static_cast<float>(Current.Size());
		DrawDebugDirectionalArrow(World, Anchor - Dir * Length * 0.5f, Anchor + Dir * Length * 0.5f, 200.f, FColor(40, 160, 255), false, -1.f, 0, 10.f);
		DrawDebugString(World, Anchor + Dir * Length * 0.5f + FVector(0.f, 0.f, 80.f),
			FString::Printf(TEXT("current %.0f deg  %.2f m/s"), Current.Rotation().Yaw, Current.Size()), nullptr, FColor::White, -1.f, true);
	}
#endif
}

void ATBCurrentManager::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	UpdateEditorArrow();
}

#if WITH_EDITOR
void ATBCurrentManager::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	UpdateEditorArrow();
}
#endif

void ATBCurrentManager::UpdateEditorArrow()
{
	if (DirectionArrow)
	{
		DirectionArrow->SetWorldRotation(FRotator(0.f, BaseDirectionDeg, 0.f));
	}
}
