#include "UI/BattleResultsWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "UI/BattleText.h"
#include "UI/BattleUIStyle.h"

bool UBattleResultsWidget::Initialize()
{
	const bool bSuperOk = Super::Initialize();
	if (bSuperOk && !HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) && (!WidgetTree || !WidgetTree->RootWidget))
	{
		NativeOnInitialized();
	}
	return bSuperOk;
}

void UBattleResultsWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(false);

	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	if (WidgetTree->RootWidget)
	{
		return;
	}

	USizeBox* CardSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ResultsCardSize"));
	CardSize->SetWidthOverride(360.0f);
	WidgetTree->RootWidget = CardSize;

	UBorder* CardBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ResultsCardBorder"));
	CardBorder->SetBrush(FSlateColorBrush(BattleUIStyle::PanelColor()));
	CardBorder->SetPadding(FMargin(24.0f, 22.0f));
	CardSize->SetContent(CardBorder);

	UVerticalBox* OuterBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("OuterBox"));
	CardBorder->SetContent(OuterBox);

	TitleLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TitleLabel"));
	TitleLabel->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeTitle, true));
	TitleLabel->SetColorAndOpacity(FSlateColor(BattleUIStyle::PerfectColor()));
	if (UVerticalBoxSlot* TitleSlot = OuterBox->AddChildToVerticalBox(TitleLabel))
	{
		TitleSlot->SetHorizontalAlignment(HAlign_Center);
		TitleSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
	}

	XPLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("XPLabel"));
	XPLabel->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, false));
	XPLabel->SetColorAndOpacity(FSlateColor(BattleUIStyle::TextColor()));
	if (UVerticalBoxSlot* XPSlot = OuterBox->AddChildToVerticalBox(XPLabel))
	{
		XPSlot->SetHorizontalAlignment(HAlign_Center);
		XPSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 16.0f));
	}

	RestartButton = WidgetTree->ConstructWidget<UBattleClickButton>(UBattleClickButton::StaticClass(), TEXT("RestartButton"));
	RestartButton->BindClickIndex(0);
	RestartButton->OnIndexClicked.AddUObject(this, &UBattleResultsWidget::HandleRestartClicked);
	RestartButton->SetStyle(BattleUIStyle::RowButtonStyle(true, true));
	if (UVerticalBoxSlot* BtnSlot = OuterBox->AddChildToVerticalBox(RestartButton))
	{
		BtnSlot->SetHorizontalAlignment(HAlign_Fill);
	}

	UHorizontalBox* BtnContent = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("BtnContent"));
	RestartButton->SetContent(BtnContent);

	UBattleShapeMarkerWidget* Cursor = WidgetTree->ConstructWidget<UBattleShapeMarkerWidget>(UBattleShapeMarkerWidget::StaticClass(), TEXT("BtnCursor"));
	Cursor->SetMarker(EBattleMarkerShape::RightTriangle, BattleUIStyle::PerfectColor(), 14.0f);
	if (UHorizontalBoxSlot* CursorSlot = BtnContent->AddChildToHorizontalBox(Cursor))
	{
		CursorSlot->SetVerticalAlignment(VAlign_Center);
		CursorSlot->SetPadding(FMargin(0.0f, 0.0f, 8.0f, 0.0f));
	}

	RestartLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("RestartLabel"));
	RestartLabel->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, true));
	RestartLabel->SetColorAndOpacity(FSlateColor(BattleUIStyle::TextColor()));
	if (UHorizontalBoxSlot* LabelSlot = BtnContent->AddChildToHorizontalBox(RestartLabel))
	{
		LabelSlot->SetVerticalAlignment(VAlign_Center);
	}
}

void UBattleResultsWidget::HandleRestartClicked(int32 ButtonIndex)
{
	OnIndexClicked.Broadcast(ButtonIndex);
}

void UBattleResultsWidget::ShowVictory(int32 TotalXP)
{
	if (TitleLabel)
	{
		TitleLabel->SetText(BattleText::Get(TEXT("Victory_Title")));
		TitleLabel->SetColorAndOpacity(FSlateColor(BattleUIStyle::PerfectColor()));
	}
	if (XPLabel)
	{
		XPLabel->SetText(BattleText::Format(TEXT("Victory_XP"), { FText::AsNumber(TotalXP) }));
		XPLabel->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	if (RestartLabel)
	{
		RestartLabel->SetText(BattleText::Get(TEXT("Victory_PlayAgain")));
	}
}

void UBattleResultsWidget::ShowDefeat()
{
	if (TitleLabel)
	{
		TitleLabel->SetText(BattleText::Get(TEXT("Defeat_Title")));
		TitleLabel->SetColorAndOpacity(FSlateColor(BattleUIStyle::EnemyColor()));
	}
	if (XPLabel)
	{
		XPLabel->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (RestartLabel)
	{
		RestartLabel->SetText(BattleText::Get(TEXT("Defeat_Retry")));
	}
}
