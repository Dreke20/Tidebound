#include "Survival/TBVitalsComponent.h"
#include "Characters/TBCharacter.h"
#include "Characters/TBCharacterData.h"
#include "Characters/TBCharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Resources/TBInventoryComponent.h"
#include "Resources/TBResourceData.h"
#include "Net/UnrealNetwork.h"
#include "Tidebound.h"

UTBVitalsComponent::UTBVitalsComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

void UTBVitalsComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UTBVitalsComponent, Health);
	DOREPLIFETIME(UTBVitalsComponent, bWet);
	DOREPLIFETIME(UTBVitalsComponent, bDead);
	DOREPLIFETIME_CONDITION(UTBVitalsComponent, Hunger, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UTBVitalsComponent, Thirst, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UTBVitalsComponent, Warmth, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UTBVitalsComponent, bInWater, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UTBVitalsComponent, MealCount, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UTBVitalsComponent, DrinkCount, COND_OwnerOnly);
}

void UTBVitalsComponent::BeginPlay()
{
	Super::BeginPlay();
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		Health = GetMaxHealth(); // clients get it from the server
	}
}

ATBCharacter* UTBVitalsComponent::GetCharacter() const
{
	return Cast<ATBCharacter>(GetOwner());
}

const UTBCharacterData* UTBVitalsComponent::GetData() const
{
	const ATBCharacter* Character = GetCharacter();
	return Character ? Character->GetCharacterData() : nullptr;
}

float UTBVitalsComponent::GetMaxHealth() const
{
	const UTBCharacterData* Data = GetData();
	return Data ? Data->MaxHealth : 100.f;
}

void UTBVitalsComponent::AddHeat(float WarmPerSecond, float DryScale)
{
	HeatWarm = FMath::Max(HeatWarm, WarmPerSecond);
	HeatDryScale = FMath::Max(HeatDryScale, DryScale);
}

void UTBVitalsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	ATBCharacter* Character = GetCharacter();
	const UTBCharacterData* Data = GetData();
	const float Warm = HeatWarm;
	const float DryScale = HeatDryScale;
	HeatWarm = 0.f; // heat sources refresh it every tick
	HeatDryScale = 1.f;
	if (!Character || !Data || !Character->HasAuthority() || bDead || !bVitalsActive)
	{
		return;
	}

	// In the water: swimming, or awash (feet below the passing wave: wading, a low raft deck - at its steering oar too;
	// the sloop's deck stands well clear of the waves).
	const UTBCharacterMovementComponent* Move = Character->GetTBMovement();
	const bool bSwimming = Move && Move->IsOverboard();
	bool bAwash = false;
	if (Move && !bSwimming)
	{
		const FVector Location = Character->GetActorLocation();
		const float Feet = Location.Z - Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		bAwash = Feet < Move->SampleWaterHeight(Location);
	}
	bInWater = bSwimming || bAwash;

	const float Exertion = (bSwimming || (Move && Move->IsSprinting() && Move->Velocity.SizeSquared2D() > 100.f)) ? Data->ExertionScale : 1.f;
	Hunger = FMath::Clamp(Hunger - Data->HungerDecay * Exertion * DeltaTime, 0.f, 100.f);
	Thirst = FMath::Clamp(Thirst - Data->ThirstDecay * Exertion * DeltaTime, 0.f, 100.f);

	if (bInWater)
	{
		DryLeft = Data->DryTime;
	}
	else
	{
		DryLeft = FMath::Max(0.f, DryLeft - DeltaTime * DryScale);
	}
	bWet = DryLeft > 0.f;

	float WarmthRate = bSwimming ? -Data->SwimChill : (IsWet() ? -Data->WetChill : Data->DryWarmRecovery);
	if (!bInWater)
	{
		WarmthRate += Warm; // a fire warms you even while you dry off
	}
	Warmth = FMath::Clamp(Warmth + WarmthRate * DeltaTime, 0.f, 100.f);

	const float MaxHealth = GetMaxHealth();
	float Damage = 0.f;
	Damage += Hunger <= 0.f ? Data->StarveDamage : 0.f;
	Damage += Thirst <= 0.f ? Data->ThirstDamage : 0.f;
	Damage += Warmth <= 0.f ? Data->ColdDamage : 0.f;
	if (Damage > 0.f)
	{
		Health -= Damage * DeltaTime;
	}
	else if (Hunger >= Data->RegenThreshold && Thirst >= Data->RegenThreshold && Warmth >= Data->RegenThreshold)
	{
		Health += Data->HealthRegen * DeltaTime;
	}
	Health = FMath::Clamp(Health, 0.f, MaxHealth);

	if (Health <= 0.f)
	{
		bDead = true;
		UE_LOG(LogTidebound, Log, TEXT("%s died (hunger %.0f, thirst %.0f, warmth %.0f)"), *Character->GetName(), Hunger, Thirst, Warmth);
		OnDied.Broadcast(this);
	}
}

bool UTBVitalsComponent::Consume(bool bFood)
{
	ATBCharacter* Character = GetCharacter();
	UTBInventoryComponent* Inventory = Character ? Character->GetInventory() : nullptr;
	if (!Inventory || !Character->HasAuthority() || bDead)
	{
		return false;
	}
	float& Stat = bFood ? Hunger : Thirst;
	const UTBCharacterData* Data = GetData();
	if (Stat >= (Data ? Data->FullAbove : 99.f)) // too full to eat or drink
	{
		return false;
	}
	UTBResourceData* Best = nullptr;
	float BestRestore = 0.f;
	for (const TPair<TObjectPtr<UTBResourceData>, int32>& Pair : Inventory->GetCounts())
	{
		const float Restore = Pair.Key ? (bFood ? Pair.Key->HungerRestore : Pair.Key->ThirstRestore) : 0.f;
		if (Pair.Value > 0 && Restore > BestRestore)
		{
			BestRestore = Restore;
			Best = Pair.Key;
		}
	}
	if (!Best || !Inventory->Remove(Best, 1))
	{
		return false;
	}
	Stat = FMath::Min(100.f, Stat + BestRestore);
	++(bFood ? MealCount : DrinkCount);
	UE_LOG(LogTidebound, Log, TEXT("%s %s %s: %s %.0f"), *Character->GetName(), bFood ? TEXT("ate") : TEXT("drank"), *Best->GetName(),
		bFood ? TEXT("hunger") : TEXT("thirst"), Stat);
	return true;
}

bool UTBVitalsComponent::Eat()
{
	return Consume(true);
}

bool UTBVitalsComponent::Drink()
{
	return Consume(false);
}

void UTBVitalsComponent::SetVitals(float NewHunger, float NewThirst, float NewWarmth, float NewHealth)
{
	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return;
	}
	Hunger = NewHunger >= 0.f ? FMath::Min(NewHunger, 100.f) : Hunger;
	Thirst = NewThirst >= 0.f ? FMath::Min(NewThirst, 100.f) : Thirst;
	Warmth = NewWarmth >= 0.f ? FMath::Min(NewWarmth, 100.f) : Warmth;
	Health = NewHealth >= 0.f ? FMath::Min(NewHealth, GetMaxHealth()) : Health;
}

void UTBVitalsComponent::ResetForRespawn()
{
	const UTBCharacterData* Data = GetData();
	Health = GetMaxHealth();
	Warmth = 100.f;
	Hunger = Data ? Data->RespawnHunger : 50.f;
	Thirst = Data ? Data->RespawnThirst : 50.f;
	DryLeft = 0.f;
	bWet = false;
	bInWater = false;
	bDead = false;
}
