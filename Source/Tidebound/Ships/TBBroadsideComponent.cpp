#include "Ships/TBBroadsideComponent.h"
#include "Ships/TBShip.h"
#include "Ships/TBShipData.h"
#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"
#include "Tidebound.h"

namespace
{
	TAutoConsoleVariable<int32> CVarShowGuns(
		TEXT("tb.ShowGuns"),
		0,
		TEXT("1 = draw each gun port's barrel direction (with elevation) on every ship."),
		ECVF_Cheat);
}

UTBBroadsideComponent::UTBBroadsideComponent()
{
	PrimaryComponentTick.bCanEverTick = true; // only for the tb.ShowGuns debug draw
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UTBBroadsideComponent::BeginPlay()
{
	Super::BeginPlay();

	CollectGunPorts();
	ElevationDeg = InitialElevation;
	if (const UTBShipData* Data = GetShipData())
	{
		ElevationDeg = FMath::Clamp(ElevationDeg, Data->MinElevation, Data->MaxElevation);
		if (GunPorts.Num() != Data->GunsPerSide)
		{
			UE_LOG(LogTidebound, Warning, TEXT("%s %s: %d gun ports found, ship data says GunsPerSide = %d."),
				*GetNameSafe(GetOwner()), *GetName(), GunPorts.Num(), Data->GunsPerSide);
		}
	}
}

void UTBBroadsideComponent::CollectGunPorts()
{
	GunPorts.Reset();
	for (USceneComponent* Child : GetAttachChildren())
	{
		if (Child)
		{
			GunPorts.Add(Child);
		}
	}
	// Bow to stern, so staggered fire (T12) ripples down the side.
	GunPorts.Sort([](const USceneComponent& A, const USceneComponent& B)
	{
		return A.GetRelativeLocation().X > B.GetRelativeLocation().X;
	});
	GunPortRefs.Reset();
	GunPortRefs.Append(GunPorts);
}

const UTBShipData* UTBBroadsideComponent::GetShipData() const
{
	const ATBShip* Ship = Cast<ATBShip>(GetOwner());
	return Ship ? Ship->GetShipData() : nullptr;
}

bool UTBBroadsideComponent::HasBroadsideAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

void UTBBroadsideComponent::SetElevation(float NewElevationDeg)
{
	if (!HasBroadsideAuthority())
	{
		return;
	}
	const UTBShipData* Data = GetShipData();
	ElevationDeg = Data ? FMath::Clamp(NewElevationDeg, Data->MinElevation, Data->MaxElevation) : NewElevationDeg;
}

void UTBBroadsideComponent::AdjustElevation(float DeltaDeg)
{
	SetElevation(ElevationDeg + DeltaDeg);
}

USceneComponent* UTBBroadsideComponent::GetMiddleGunPort() const
{
	return GunPorts.Num() > 0 ? GunPorts[GunPorts.Num() / 2] : nullptr;
}

FVector UTBBroadsideComponent::GetGunDirection(const USceneComponent* GunPort) const
{
	if (!GunPort)
	{
		return FVector::ZeroVector;
	}
	// Raise the barrel about the port's own right axis; the port's world rotation already carries the ship's roll.
	const FQuat Barrel = GunPort->GetComponentQuat() * FRotator(ElevationDeg, 0.f, 0.f).Quaternion();
	return Barrel.GetForwardVector();
}

void UTBBroadsideComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

#if ENABLE_DRAW_DEBUG
	if (CVarShowGuns.GetValueOnGameThread() != 0)
	{
		const FColor Color = Side == ETBBroadsideSide::Port ? FColor::Red : FColor::Green; // port red, starboard green
		for (const USceneComponent* Port : GunPorts)
		{
			const FVector Start = Port->GetComponentLocation();
			DrawDebugLine(GetWorld(), Start, Start + GetGunDirection(Port) * 1500.f, Color, false, -1.f, 0, 3.f);
			DrawDebugSphere(GetWorld(), Start, 15.f, 8, Color, false, -1.f, 0, 1.f);
		}
	}
#endif
}
