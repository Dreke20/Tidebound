#include "Core/TBLocalPlayer.h"
#include "Core/TBGameInstance.h"

FString UTBLocalPlayer::GetNickname() const
{
	const UTBGameInstance* GameInstance = Cast<UTBGameInstance>(GetGameInstance());
	const FString Chosen = GameInstance ? GameInstance->GetChosenName() : FString();
	return Chosen.IsEmpty() ? Super::GetNickname() : Chosen;
}
