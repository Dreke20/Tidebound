#include "Core/TBPlayerState.h"
#include "Net/UnrealNetwork.h"

void ATBPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATBPlayerState, PlayerColor);
}

void ATBPlayerState::SetPlayerColor(const FLinearColor& Color)
{
	if (HasAuthority())
	{
		PlayerColor = Color;
		ForceNetUpdate();
	}
}

void ATBPlayerState::CopyProperties(APlayerState* PlayerState)
{
	Super::CopyProperties(PlayerState);
	if (ATBPlayerState* Other = Cast<ATBPlayerState>(PlayerState))
	{
		Other->PlayerColor = PlayerColor;
	}
}
