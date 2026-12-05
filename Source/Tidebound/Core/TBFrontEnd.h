#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "TBFrontEnd.generated.h"

class UTBFrontEndWidget;

/** L_FrontEnd's game mode (spec 8): no pawn, just the front-end controller and its widget. */
UCLASS()
class TIDEBOUND_API ATBFrontEndGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATBFrontEndGameMode();
};

/** Shows the front-end widget with the mouse, UI input only. */
UCLASS()
class TIDEBOUND_API ATBFrontEndController : public APlayerController
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, Category = "Front End")
	TSubclassOf<UTBFrontEndWidget> FrontEndWidgetClass;

	UPROPERTY(Transient)
	TObjectPtr<UTBFrontEndWidget> FrontEndWidget;
};
