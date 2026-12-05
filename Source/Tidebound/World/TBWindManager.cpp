#include "World/TBWindManager.h"
#include "Core/TBGameState.h"
#include "Engine/Engine.h"
#include "Components/ArrowComponent.h"
#include "Components/BillboardComponent.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarTBShowWind(
	TEXT("tb.ShowWind"),
	0,
	TEXT("1 = draw the wind (direction and strength) above the player's ship."),
	ECVF_Cheat);

ATBWindManager::ATBWindManager()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics; // wind is ready before ships read it

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	DirectionArrow = CreateDefaultSubobject<UArrowComponent>(TEXT("DirectionArrow"));
	DirectionArrow->SetupAttachment(SceneRoot);
	DirectionArrow->ArrowSize = 4.f;
	DirectionArrow->SetUsingAbsoluteRotation(true);
	DirectionArrow->bIsScreenSizeScaled = true;

#if WITH_EDITORONLY_DATA
	Sprite = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Sprite"));
	if (Sprite)
	{
		Sprite->SetupAttachment(SceneRoot);
	}
#endif

	CurrentDirectionDeg = BaseDirectionDeg;
	CurrentStrength = BaseStrength;
}

ATBWindManager* ATBWindManager::Find(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<ATBWindManager> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

void ATBWindManager::BeginPlay()
{
	Super::BeginPlay();
	UpdateWind(static_cast<float>(ATBGameState::GetSyncedTime(this)));
}

void ATBWindManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Worked out on every machine from the same settings and the synced clock, so the wind matches without sending it.
	UpdateWind(static_cast<float>(ATBGameState::GetSyncedTime(this)));

	if (CVarTBShowWind.GetValueOnGameThread() != 0)
	{
		DrawDebugWind();
	}
}

void ATBWindManager::UpdateWind(float TimeSeconds)
{
	if (bFreezeWind)
	{
		CurrentDirectionDeg = BaseDirectionDeg;
		CurrentStrength = FMath::Clamp(BaseStrength, 0.f, 1.f);
		return;
	}

	// PerlinNoise1D is smooth and roughly in [-1, 1]; scale up a little so the full range is reachable.
	const float DriftNoise = FMath::Clamp(FMath::PerlinNoise1D(NoiseSeed + TimeSeconds / FMath::Max(1.f, DriftPeriod)) * 1.6f, -1.f, 1.f);
	const float GustNoise = FMath::Clamp(FMath::PerlinNoise1D(NoiseSeed * 3.7f + TimeSeconds / FMath::Max(0.1f, GustPeriod)) * 1.6f, -1.f, 1.f);

	CurrentDirectionDeg = BaseDirectionDeg + DriftRangeDeg * DriftNoise;
	CurrentStrength = FMath::Clamp(BaseStrength * (1.f + GustAmount * GustNoise), 0.f, 1.f);
}

void ATBWindManager::GetWindAt(const FVector& Location, FVector& OutDirection, float& OutStrength) const
{
	OutDirection = FRotator(0.f, CurrentDirectionDeg, 0.f).Vector();
	OutStrength = CurrentStrength;
}

void ATBWindManager::DrawDebugWind() const
{
	const UWorld* World = GetWorld();
	const APlayerController* PC = World && GEngine ? GEngine->GetFirstLocalPlayerController(World) : nullptr; // the viewer here
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const FVector Anchor = (Pawn ? Pawn->GetActorLocation() : GetActorLocation()) + FVector(0.f, 0.f, 1500.f);

	FVector Dir;
	float Strength;
	GetWindAt(Anchor, Dir, Strength);

	const float Length = 300.f + 1200.f * Strength;
	const FVector Start = Anchor - Dir * Length * 0.5f;
	const FVector End = Anchor + Dir * Length * 0.5f;
	DrawDebugDirectionalArrow(World, Start, End, 250.f, FColor::Cyan, false, -1.f, 0, 12.f);
	DrawDebugString(World, End + FVector(0.f, 0.f, 80.f), FString::Printf(TEXT("wind %.0f deg  %.2f"), CurrentDirectionDeg, Strength), nullptr, FColor::White, -1.f, true);
}

void ATBWindManager::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	CurrentDirectionDeg = BaseDirectionDeg;
	CurrentStrength = FMath::Clamp(BaseStrength, 0.f, 1.f);
	UpdateEditorArrow();
}

#if WITH_EDITOR
void ATBWindManager::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	UpdateEditorArrow();
}
#endif

void ATBWindManager::UpdateEditorArrow()
{
	if (DirectionArrow)
	{
		DirectionArrow->SetWorldRotation(FRotator(0.f, BaseDirectionDeg, 0.f));
	}
}
