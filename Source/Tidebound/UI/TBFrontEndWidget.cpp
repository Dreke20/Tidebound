#include "UI/TBFrontEndWidget.h"
#include "Core/TBGameInstance.h"
#include "Core/TBShipPlayerController.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

#define LOCTEXT_NAMESPACE "TBFrontEnd"

UTBGameInstance* UTBFrontEndWidget::GetTBGameInstance() const
{
	return GetWorld() ? GetWorld()->GetGameInstance<UTBGameInstance>() : nullptr;
}

UTextBlock* UTBFrontEndWidget::MakeText(const FText& Text, int32 Size, const FLinearColor& Color) const
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>();
	Block->SetText(Text);
	FSlateFontInfo Font = Block->GetFont();
	Font.Size = Size;
	Block->SetFont(Font);
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetJustification(ETextJustify::Center);
	return Block;
}

UButton* UTBFrontEndWidget::AddButton(UVerticalBox* Box, const FText& Label)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>();
	Button->SetBackgroundColor(BrassColor);
	Button->AddChild(MakeText(Label, FontSize, ButtonTextColor));
	if (UVerticalBoxSlot* BoxSlot = Box->AddChildToVerticalBox(Button))
	{
		BoxSlot->SetPadding(FMargin(0.f, 6.f));
		BoxSlot->SetHorizontalAlignment(HAlign_Fill);
	}
	return Button;
}

UEditableTextBox* UTBFrontEndWidget::AddField(UVerticalBox* Box, const FText& Label, const FText& Hint, const FString& Value)
{
	UTextBlock* Caption = MakeText(Label, FontSize - 2, InkColor);
	Caption->SetJustification(ETextJustify::Left);
	if (UVerticalBoxSlot* BoxSlot = Box->AddChildToVerticalBox(Caption))
	{
		BoxSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 2.f));
	}
	UEditableTextBox* Field = WidgetTree->ConstructWidget<UEditableTextBox>();
	FEditableTextBoxStyle Style = Field->GetWidgetStyle();
	Style.SetForegroundColor(FSlateColor(InkColor));
	Style.TextStyle.Font.Size = FontSize;
	Field->SetWidgetStyle(Style);
	Field->SetHintText(Hint);
	Field->SetText(FText::FromString(Value));
	Box->AddChildToVerticalBox(Field);
	return Field;
}

TSharedRef<SWidget> UTBFrontEndWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildPlate();
	}
	return Super::RebuildWidget();
}

void UTBFrontEndWidget::BuildPlate()
{
	const UTBGameInstance* GameInstance = GetTBGameInstance();

	UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>();
	Backdrop->SetBrushColor(bInGameMenu ? InGameBackdropColor : BackdropColor);
	Backdrop->SetHorizontalAlignment(HAlign_Center);
	Backdrop->SetVerticalAlignment(VAlign_Center);
	WidgetTree->RootWidget = Backdrop;

	USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
	Size->SetWidthOverride(PlateWidth);
	Backdrop->SetContent(Size);

	UBorder* Brass = WidgetTree->ConstructWidget<UBorder>(); // the brass rim
	Brass->SetBrushColor(BrassColor);
	Brass->SetPadding(FMargin(4.f));
	Size->SetContent(Brass);

	UBorder* Plate = WidgetTree->ConstructWidget<UBorder>();
	Plate->SetBrushColor(ParchmentColor);
	Plate->SetPadding(FMargin(28.f, 20.f));
	Brass->SetContent(Plate);

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
	Plate->SetContent(Box);
	if (UVerticalBoxSlot* BoxSlot = Box->AddChildToVerticalBox(MakeText(Title, TitleFontSize, InkColor)))
	{
		BoxSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	}

	if (bInGameMenu)
	{
		AddButton(Box, LOCTEXT("Resume", "Resume"))->OnClicked.AddDynamic(this, &UTBFrontEndWidget::OnResume);
		AddButton(Box, LOCTEXT("Leave", "Leave to the front-end"))->OnClicked.AddDynamic(this, &UTBFrontEndWidget::OnLeave);
		AddButton(Box, LOCTEXT("QuitGame", "Quit"))->OnClicked.AddDynamic(this, &UTBFrontEndWidget::OnQuit);
		return;
	}

	NameBox = AddField(Box, LOCTEXT("Name", "Your name"), LOCTEXT("NameHint", "Captain"), GameInstance ? GameInstance->PlayerName : FString());
	AddressBox = AddField(Box, LOCTEXT("Address", "Server address"), LOCTEXT("AddressHint", "host or host:port"),
		GameInstance ? GameInstance->LastAddress : FString());
	Box->AddChildToVerticalBox(WidgetTree->ConstructWidget<USpacer>())->SetPadding(FMargin(0.f, 6.f));
	AddButton(Box, LOCTEXT("Host", "Host a game"))->OnClicked.AddDynamic(this, &UTBFrontEndWidget::OnHost);
	AddButton(Box, LOCTEXT("Join", "Join by address"))->OnClicked.AddDynamic(this, &UTBFrontEndWidget::OnJoin);
	AddButton(Box, LOCTEXT("Quit", "Quit"))->OnClicked.AddDynamic(this, &UTBFrontEndWidget::OnQuit);
	StatusText = MakeText(FText::GetEmpty(), FontSize - 2, InkColor);
	StatusText->SetAutoWrapText(true);
	if (UVerticalBoxSlot* BoxSlot = Box->AddChildToVerticalBox(StatusText))
	{
		BoxSlot->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
	}
}

void UTBFrontEndWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	UTBGameInstance* GameInstance = GetTBGameInstance();
	if (!GameInstance || bInGameMenu)
	{
		return;
	}
	GameInstance->TickReconnect();
	if (StatusText)
	{
		StatusText->SetText(GameInstance->GetStatus());
	}
}

void UTBFrontEndWidget::OnHost()
{
	if (UTBGameInstance* GameInstance = GetTBGameInstance())
	{
		GameInstance->Host(NameBox ? NameBox->GetText().ToString() : FString());
	}
}

void UTBFrontEndWidget::OnJoin()
{
	if (UTBGameInstance* GameInstance = GetTBGameInstance())
	{
		GameInstance->Join(AddressBox ? AddressBox->GetText().ToString() : FString(), NameBox ? NameBox->GetText().ToString() : FString());
	}
}

void UTBFrontEndWidget::OnQuit()
{
	if (UTBGameInstance* GameInstance = GetTBGameInstance())
	{
		GameInstance->QuitGame();
	}
}

void UTBFrontEndWidget::OnResume()
{
	if (ATBShipPlayerController* PC = Cast<ATBShipPlayerController>(GetOwningPlayer()))
	{
		PC->ToggleMenu();
	}
}

void UTBFrontEndWidget::OnLeave()
{
	if (UTBGameInstance* GameInstance = GetTBGameInstance())
	{
		GameInstance->LeaveToFrontEnd();
	}
}

#undef LOCTEXT_NAMESPACE
