#include "Core/TBFrontEnd.h"
#include "UI/TBFrontEndWidget.h"
#include "Blueprint/UserWidget.h"

ATBFrontEndGameMode::ATBFrontEndGameMode()
{
	DefaultPawnClass = nullptr;
	PlayerControllerClass = ATBFrontEndController::StaticClass();
}

void ATBFrontEndController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController())
	{
		return;
	}
	const TSubclassOf<UTBFrontEndWidget> WidgetClass = FrontEndWidgetClass ? FrontEndWidgetClass : TSubclassOf<UTBFrontEndWidget>(UTBFrontEndWidget::StaticClass());
	FrontEndWidget = CreateWidget<UTBFrontEndWidget>(this, WidgetClass);
	if (FrontEndWidget)
	{
		FrontEndWidget->AddToViewport();
		SetInputMode(FInputModeUIOnly());
		SetShowMouseCursor(true);
	}
}
