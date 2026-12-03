#include "World/TBWindManager.h"
#include "Components/ArrowComponent.h"
#include "Components/BillboardComponent.h"

ATBWindManager::ATBWindManager()
{
	PrimaryActorTick.bCanEverTick = false;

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
}

void ATBWindManager::GetWindAt(const FVector& Location, FVector& OutDirection, float& OutStrength) const
{
	OutDirection = FRotator(0.f, BaseDirectionDeg, 0.f).Vector();
	OutStrength = FMath::Clamp(BaseStrength, 0.f, 1.f);
}

void ATBWindManager::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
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
