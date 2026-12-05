#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TBFrontEndWidget.generated.h"

class UButton;
class UEditableTextBox;
class UTextBlock;
class UVerticalBox;
class UTBGameInstance;

/**
 * The front-end (L_FrontEnd, spec 8) and the in-game menu (IA_Menu, spec 11), one KF14 parchment-and-brass plate built in
 * C++ (no WBP needed):
 * - front-end: the player's name, the server address (both remembered), Host, Join, Quit and a status line
 *   ("Waiting for server", "Connection lost - reconnecting", errors);
 * - in game (bInGameMenu): Resume, Leave (back to the front-end; the server keeps your character for the grace time), Quit.
 */
UCLASS()
class TIDEBOUND_API UTBFrontEndWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Set before the widget is first shown (the plate is built then): the in-game menu instead of the front-end. */
	bool bInGameMenu = false;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(EditAnywhere, Category = "Front End")
	FText Title = NSLOCTEXT("TBFrontEnd", "Title", "TIDEBOUND");

	UPROPERTY(EditAnywhere, Category = "Front End", meta = (ClampMin = "100"))
	float PlateWidth = 440.f;

	UPROPERTY(EditAnywhere, Category = "Front End", meta = (ClampMin = "6"))
	int32 TitleFontSize = 40;

	UPROPERTY(EditAnywhere, Category = "Front End", meta = (ClampMin = "6"))
	int32 FontSize = 16;

	// ---- Colours (KF14 parchment and brass, as the HUD) ----

	/** Behind the plate: the deep teal of the sea at dusk. */
	UPROPERTY(EditAnywhere, Category = "Front End|Colours")
	FLinearColor BackdropColor = FLinearColor(0.01f, 0.05f, 0.06f, 1.f);

	/** Behind the in-game menu: the game shows through. */
	UPROPERTY(EditAnywhere, Category = "Front End|Colours")
	FLinearColor InGameBackdropColor = FLinearColor(0.f, 0.f, 0.f, 0.45f);

	UPROPERTY(EditAnywhere, Category = "Front End|Colours")
	FLinearColor ParchmentColor = FLinearColor(0.78f, 0.66f, 0.45f, 0.96f);

	UPROPERTY(EditAnywhere, Category = "Front End|Colours")
	FLinearColor BrassColor = FLinearColor(0.45f, 0.3f, 0.1f, 1.f);

	UPROPERTY(EditAnywhere, Category = "Front End|Colours")
	FLinearColor InkColor = FLinearColor(0.12f, 0.08f, 0.04f, 1.f);

	UPROPERTY(EditAnywhere, Category = "Front End|Colours")
	FLinearColor ButtonTextColor = FLinearColor(1.f, 0.95f, 0.85f, 1.f);

private:
	UFUNCTION() void OnHost();
	UFUNCTION() void OnJoin();
	UFUNCTION() void OnQuit();
	UFUNCTION() void OnResume();
	UFUNCTION() void OnLeave();

	void BuildPlate();
	UTBGameInstance* GetTBGameInstance() const;
	UTextBlock* MakeText(const FText& Text, int32 Size, const FLinearColor& Color) const;
	UButton* AddButton(UVerticalBox* Box, const FText& Label);
	UEditableTextBox* AddField(UVerticalBox* Box, const FText& Label, const FText& Hint, const FString& Value);

	UPROPERTY() TObjectPtr<UEditableTextBox> NameBox;
	UPROPERTY() TObjectPtr<UEditableTextBox> AddressBox;
	UPROPERTY() TObjectPtr<UTextBlock> StatusText;
};
