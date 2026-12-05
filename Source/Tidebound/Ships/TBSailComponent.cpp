#include "Ships/TBSailComponent.h"
#include "Ships/TBShip.h"
#include "Ships/TBShipData.h"
#include "Ships/TBShipMovementComponent.h"
#include "World/TBWindManager.h"
#include "Net/UnrealNetwork.h"
#include "Tidebound.h"

UTBSailComponent::UTBSailComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	SetIsReplicatedByDefault(true);
}

void UTBSailComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UTBSailComponent, TargetSailLevel);
}

void UTBSailComponent::BeginPlay()
{
	Super::BeginPlay();

	WindManager = ATBWindManager::Find(this);
	if (const ATBShip* Ship = Cast<ATBShip>(GetOwner()))
	{
		Movement = Ship->GetShipMovement();
	}

	// Sails must be evaluated before movement integrates them; wind before sails.
	if (Movement.IsValid())
	{
		Movement->AddTickPrerequisiteComponent(this);
	}
	if (WindManager.IsValid())
	{
		AddTickPrerequisiteActor(WindManager.Get());
	}

	if (HasSailAuthority())
	{
		TargetSailLevel = FMath::Clamp(FMath::RoundToFloat(InitialSailLevel * 2.f) * 0.5f, 0.f, 1.f);
	}
	SailLevel = TargetSailLevel;
}

bool UTBSailComponent::HasSailAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

void UTBSailComponent::SetSailLevel(float NewLevel)
{
	if (HasSailAuthority())
	{
		TargetSailLevel = FMath::Clamp(FMath::RoundToFloat(NewLevel * 2.f) * 0.5f, 0.f, 1.f);
	}
}

void UTBSailComponent::StepSail(int32 Dir)
{
	SetSailLevel(TargetSailLevel + 0.5f * FMath::Sign(Dir));
}

void UTBSailComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const ATBShip* Ship = Cast<ATBShip>(GetOwner());
	const UTBShipData* Data = Ship ? Ship->GetShipData() : nullptr;
	if (!Data)
	{
		return;
	}

	// Ease the sail level: a full 0 -> 1 change takes 2 x SailChangeTime (0 -> 0.5 -> 1).
	const float Rate = 0.5f / FMath::Max(0.01f, Data->SailChangeTime);
	SailLevel = FMath::FInterpConstantTo(SailLevel, TargetSailLevel, DeltaTime, Rate);

	if (!WindManager.IsValid())
	{
		WindManager = ATBWindManager::Find(this);
		if (!WindManager.IsValid())
		{
			if (!bWarnedNoWind)
			{
				UE_LOG(LogTidebound, Warning, TEXT("%s: no ATBWindManager in the level, sails give no drive."), *GetNameSafe(GetOwner()));
				bWarnedNoWind = true;
			}
			if (Movement.IsValid() && HasSailAuthority()) { Movement->SetDriveForce(0.f); Movement->SetLeewayAccel(0.f); }
			return;
		}
	}

	FVector WindDir;
	WindManager->GetWindAt(Ship->GetActorLocation(), WindDir, WindStrength);

	const FVector Forward = FRotator(0.f, Ship->GetActorRotation().Yaw, 0.f).Vector();
	const FVector Right = FRotator(0.f, Ship->GetActorRotation().Yaw + 90.f, 0.f).Vector();
	const FVector WindFrom = -WindDir.GetSafeNormal2D();

	WindAngleDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Forward, WindFrom), -1.f, 1.f)));
	bWindFromStarboard = FVector::DotProduct(WindFrom, Right) > 0.f;
	Efficiency = Data->GetSailEfficiency(WindAngleDeg);

	DriveForce = SailLevel * Data->SailArea * WindStrength * Efficiency;

	// Leeway pushes the ship downwind sideways: toward port when the wind is from starboard.
	const float LeewaySign = bWindFromStarboard ? -1.f : 1.f;
	const float Leeway = LeewaySign * LeewayAccel * SailLevel * WindStrength * FMath::Sin(FMath::DegreesToRadians(WindAngleDeg));

	if (Movement.IsValid() && HasSailAuthority())
	{
		Movement->SetDriveForce(DriveForce);
		Movement->SetLeewayAccel(Leeway);
	}
}
