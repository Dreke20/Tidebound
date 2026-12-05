#include "Building/TBCampPieces.h"
#include "Net/UnrealNetwork.h"
#include "Characters/TBCharacter.h"
#include "Characters/TBCharacterData.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Resources/TBInventoryComponent.h"
#include "Resources/TBResourceData.h"
#include "Survival/TBVitalsComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Tidebound.h"

#define LOCTEXT_NAMESPACE "TBCamp"

// ---- Fire pit ----

ATBFirePit::ATBFirePit()
{
	PrimaryActorTick.bCanEverTick = true;
	Kind = ETBCampPieceKind::FirePit;
	DefaultFootprintRadius = 90.f;

	CookUse = CreateDefaultSubobject<UTBCampActionComponent>(TEXT("CookUse"));
	CookUse->SetupAttachment(Mesh);
	CookUse->SetRelativeLocation(FVector(0.f, 0.f, 40.f));
	CookUse->Action = ETBCampAction::Cook;

	FireLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FireLight"));
	FireLight->SetupAttachment(Mesh);
	FireLight->SetRelativeLocation(FVector(0.f, 0.f, 60.f));
	FireLight->SetLightColor(FLinearColor(1.f, 0.55f, 0.2f));
	FireLight->SetIntensityUnits(ELightUnits::Candelas);
	FireLight->SetIntensity(40.f);
	FireLight->SetAttenuationRadius(900.f);
	FireLight->SetCastShadows(false);
}

void ATBFirePit::BeginPlay()
{
	Super::BeginPlay();
	BaseIntensity = FireLight->Intensity;
	FlickerTime = FMath::FRand() * 100.f;
}

void ATBFirePit::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsGhost())
	{
		return;
	}
	const bool bFlooded = UpdateFlooded();
	FireLight->SetVisibility(!bFlooded); // the sea put it out
	if (bFlooded)
	{
		return;
	}
	FlickerTime += DeltaSeconds * FlickerSpeed;
	const float Flicker = FMath::PerlinNoise1D(FlickerTime) * 2.f; // roughly -1..1
	FireLight->SetIntensity(BaseIntensity * (1.f + FlickerAmount * Flicker));

	if (!HasAuthority())
	{
		return;
	}
	TArray<ATBCharacter*> Near;
	GetCharactersNear(GetActorLocation(), FireWarmRadius, Near);
	for (ATBCharacter* Character : Near)
	{
		const UTBCharacterData* Data = Character->GetCharacterData();
		if (UTBVitalsComponent* Vitals = Character->GetVitals(); Vitals && Data)
		{
			Vitals->AddHeat(Data->FireWarmRate, Data->FireDryScale);
		}
	}
}

UTBResourceData* ATBFirePit::FindRaw(const ATBCharacter* Character) const
{
	const UTBInventoryComponent* Inventory = Character ? Character->GetInventory() : nullptr;
	if (!Inventory)
	{
		return nullptr;
	}
	for (const TPair<TObjectPtr<UTBResourceData>, int32>& Pair : Inventory->GetCounts())
	{
		if (Pair.Key && Pair.Key->CookedResult && Pair.Value > 0)
		{
			return Pair.Key;
		}
	}
	return nullptr;
}

bool ATBFirePit::CanUseAction(ETBCampAction Action, const ATBCharacter* Character) const
{
	return Action == ETBCampAction::Cook && !IsFlooded() && FindRaw(Character) != nullptr;
}

FText ATBFirePit::GetActionPrompt(ETBCampAction Action, const ATBCharacter* Character) const
{
	const UTBResourceData* Raw = FindRaw(Character);
	if (!Raw)
	{
		return FText::GetEmpty();
	}
	return FText::Format(LOCTEXT("Cook", "Cook {0} ({1} left)"), Raw->GetDisplayNameOrName().ToLower(),
		FText::AsNumber(Character->GetInventory()->GetCount(Raw)));
}

bool ATBFirePit::UseAction(ETBCampAction Action, ATBCharacter* Character)
{
	UTBResourceData* Raw = FindRaw(Character);
	UTBInventoryComponent* Inventory = Character ? Character->GetInventory() : nullptr;
	if (Action != ETBCampAction::Cook || !Raw || !Inventory || !Inventory->Remove(Raw, 1))
	{
		return false;
	}
	Inventory->Add(Raw->CookedResult, 1);
	UE_LOG(LogTidebound, Log, TEXT("%s cooked %s -> %s at %s"), *Character->GetName(), *Raw->GetName(), *Raw->CookedResult->GetName(), *GetName());
	return true;
}

// ---- Lean-to ----

ATBLeanTo::ATBLeanTo()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;
	Kind = ETBCampPieceKind::LeanTo;
	DefaultFootprintRadius = 160.f;

	RespawnSpot = CreateDefaultSubobject<USceneComponent>(TEXT("RespawnSpot"));
	RespawnSpot->SetupAttachment(Mesh);

	RestUse = CreateDefaultSubobject<UTBCampActionComponent>(TEXT("RestUse"));
	RestUse->SetupAttachment(Mesh);
	RestUse->SetRelativeLocation(FVector(0.f, 0.f, 90.f));
	RestUse->Action = ETBCampAction::Rest;
}

void ATBLeanTo::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsGhost() || !HasAuthority() || UpdateFlooded())
	{
		return;
	}
	TArray<ATBCharacter*> Near;
	GetCharactersNear(RespawnSpot->GetComponentLocation(), RestRadius, Near);
	for (ATBCharacter* Character : Near)
	{
		const UTBCharacterData* Data = Character->GetCharacterData();
		if (UTBVitalsComponent* Vitals = Character->GetVitals(); Vitals && Data)
		{
			Vitals->AddHeat(Data->RestWarmRate, RestDryScale);
		}
	}
}

FTransform ATBLeanTo::GetRespawnTransform() const
{
	return FTransform(FRotator(0.f, RespawnSpot->GetComponentRotation().Yaw, 0.f), RespawnSpot->GetComponentLocation());
}

bool ATBLeanTo::CanUseAction(ETBCampAction Action, const ATBCharacter* Character) const
{
	return Action == ETBCampAction::Rest && Character && !IsFlooded();
}

FText ATBLeanTo::GetActionPrompt(ETBCampAction Action, const ATBCharacter* Character) const
{
	return Character && Character->GetRespawnPoint() == this ? LOCTEXT("Rested", "Rest (you wake here)")
		: LOCTEXT("Rest", "Rest (wake here when you die)");
}

bool ATBLeanTo::UseAction(ETBCampAction Action, ATBCharacter* Character)
{
	if (Action != ETBCampAction::Rest || !Character)
	{
		return false;
	}
	Character->SetRespawnPoint(this);
	UE_LOG(LogTidebound, Log, TEXT("%s rests at %s: respawn point set"), *Character->GetName(), *GetName());
	return true;
}

// ---- Chest ----

ATBChest::ATBChest()
{
	Kind = ETBCampPieceKind::Chest;
	DefaultFootprintRadius = 70.f;

	Inventory = CreateDefaultSubobject<UTBInventoryComponent>(TEXT("Inventory"));

	StowUse = CreateDefaultSubobject<UTBCampActionComponent>(TEXT("StowUse"));
	StowUse->SetupAttachment(Mesh);
	StowUse->SetRelativeLocation(FVector(35.f, 0.f, 25.f)); // front face
	StowUse->Action = ETBCampAction::Stow;
	StowUse->Prompt = LOCTEXT("Stow", "Stow all");

	TakeUse = CreateDefaultSubobject<UTBCampActionComponent>(TEXT("TakeUse"));
	TakeUse->SetupAttachment(Mesh);
	TakeUse->SetRelativeLocation(FVector(0.f, 0.f, 60.f)); // lid
	TakeUse->Action = ETBCampAction::Take;
}

bool ATBChest::CanUseAction(ETBCampAction Action, const ATBCharacter* Character) const
{
	const UTBInventoryComponent* Carried = Character ? Character->GetInventory() : nullptr;
	if (Action == ETBCampAction::Stow)
	{
		return Carried && !Carried->IsEmpty();
	}
	return Action == ETBCampAction::Take && Carried && !Inventory->IsEmpty();
}

FText ATBChest::GetActionPrompt(ETBCampAction Action, const ATBCharacter* Character) const
{
	if (Action != ETBCampAction::Take)
	{
		return LOCTEXT("StowAll", "Stow all");
	}
	TArray<FString> Parts;
	for (const TPair<TObjectPtr<UTBResourceData>, int32>& Pair : Inventory->GetCounts())
	{
		if (Pair.Key)
		{
			Parts.Add(FString::Printf(TEXT("%d %s"), Pair.Value, *Pair.Key->GetDisplayNameOrName().ToString()));
		}
	}
	return FText::Format(LOCTEXT("TakeAll", "Take all ({0})"), FText::FromString(FString::Join(Parts, TEXT(", "))));
}

bool ATBChest::UseAction(ETBCampAction Action, ATBCharacter* Character)
{
	UTBInventoryComponent* Carried = Character ? Character->GetInventory() : nullptr;
	if (!Carried)
	{
		return false;
	}
	const int32 Moved = Action == ETBCampAction::Stow ? Carried->TransferAll(Inventory) : Inventory->TransferAll(Carried);
	UE_LOG(LogTidebound, Log, TEXT("%s %s %d at %s"), *Character->GetName(), Action == ETBCampAction::Stow ? TEXT("stowed") : TEXT("took"), Moved, *GetName());
	return Moved > 0;
}

// ---- Rain catcher ----

ATBRainCatcher::ATBRainCatcher()
{
	Kind = ETBCampPieceKind::RainCatcher;
	DefaultFootprintRadius = 90.f;

	TakeWaterUse = CreateDefaultSubobject<UTBCampActionComponent>(TEXT("TakeWaterUse"));
	TakeWaterUse->SetupAttachment(Mesh);
	TakeWaterUse->SetRelativeLocation(FVector(0.f, 0.f, 60.f));
	TakeWaterUse->Action = ETBCampAction::TakeWater;
}

void ATBRainCatcher::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATBRainCatcher, Stored);
}

void ATBRainCatcher::BeginPlay()
{
	Super::BeginPlay();
	if (!IsGhost() && HasAuthority())
	{
		GetWorldTimerManager().SetTimer(CollectTimer, this, &ATBRainCatcher::Collect, RainCatchInterval, /*bLoop*/ true);
	}
}

void ATBRainCatcher::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(CollectTimer);
	Super::EndPlay(EndPlayReason);
}

void ATBRainCatcher::Collect()
{
	if (!UpdateFlooded())
	{
		Stored = FMath::Min(Stored + 1, RainCatchCap);
	}
}

bool ATBRainCatcher::CanUseAction(ETBCampAction Action, const ATBCharacter* Character) const
{
	return Action == ETBCampAction::TakeWater && Stored > 0 && WaterResource && Character && Character->GetInventory();
}

FText ATBRainCatcher::GetActionPrompt(ETBCampAction Action, const ATBCharacter* Character) const
{
	return FText::Format(LOCTEXT("TakeWater", "Take water (+{0})"), FText::AsNumber(Stored));
}

bool ATBRainCatcher::UseAction(ETBCampAction Action, ATBCharacter* Character)
{
	if (!CanUseAction(Action, Character))
	{
		return false;
	}
	const int32 Added = Character->GetInventory()->Add(WaterResource, Stored);
	Stored -= Added;
	UE_LOG(LogTidebound, Log, TEXT("%s took %d water from %s"), *Character->GetName(), Added, *GetName());
	return Added > 0;
}

#undef LOCTEXT_NAMESPACE
