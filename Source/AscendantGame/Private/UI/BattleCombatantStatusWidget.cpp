#include "UI/BattleCombatantStatusWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "UI/BattleCommandMenuWidget.h"
#include "UI/BattleText.h"
#include "UI/BattleUIStyle.h"

bool UBattleCombatantStatusWidget::Initialize()
{
	const bool bSuperOk = Super::Initialize();
	if (bSuperOk && !HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) && (!WidgetTree || !WidgetTree->RootWidget))
	{
		NativeOnInitialized();
	}
	return bSuperOk;
}

void UBattleCombatantStatusWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(false);
	SetVisibility(ESlateVisibility::HitTestInvisible);

	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	if (WidgetTree->RootWidget)
	{
		return;
	}

	CardBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("CardBorder"));
	CardBorder->SetBrush(FSlateColorBrush(BattleUIStyle::PanelColor()));
	CardBorder->SetPadding(FMargin(10.0f, 7.0f));
	WidgetTree->RootWidget = CardBorder;

	UVerticalBox* Stack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Stack"));
	CardBorder->SetContent(Stack);

	// Header row: active arrow + side marker + combatant name + status badges
	UHorizontalBox* HeaderBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HeaderBox"));
	if (UVerticalBoxSlot* HeaderSlot = Stack->AddChildToVerticalBox(HeaderBox))
	{
		HeaderSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 4.0f));
	}

	ActiveMarker = WidgetTree->ConstructWidget<UBattleShapeMarkerWidget>(UBattleShapeMarkerWidget::StaticClass(), TEXT("ActiveMarker"));
	ActiveMarker->SetMarker(EBattleMarkerShape::None, BattleUIStyle::PerfectColor(), 12.0f);
	if (UHorizontalBoxSlot* ActiveSlot = HeaderBox->AddChildToHorizontalBox(ActiveMarker))
	{
		ActiveSlot->SetVerticalAlignment(VAlign_Center);
		ActiveSlot->SetPadding(FMargin(0.0f, 0.0f, 4.0f, 0.0f));
	}

	SideMarker = WidgetTree->ConstructWidget<UBattleShapeMarkerWidget>(UBattleShapeMarkerWidget::StaticClass(), TEXT("SideMarker"));
	SideMarker->SetMarker(EBattleMarkerShape::Square, BattleUIStyle::PartyColor(), 12.0f);
	if (UHorizontalBoxSlot* SideSlot = HeaderBox->AddChildToHorizontalBox(SideMarker))
	{
		SideSlot->SetVerticalAlignment(VAlign_Center);
		SideSlot->SetPadding(FMargin(0.0f, 0.0f, 6.0f, 0.0f));
	}

	NameText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("NameText"));
	NameText->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, true));
	NameText->SetColorAndOpacity(FSlateColor(BattleUIStyle::TextColor()));
	if (UHorizontalBoxSlot* NameSlot = HeaderBox->AddChildToHorizontalBox(NameText))
	{
		NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		NameSlot->SetVerticalAlignment(VAlign_Center);
	}

	AscendedBadge = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("AscendedBadge"));
	AscendedBadge->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, true));
	AscendedBadge->SetColorAndOpacity(FSlateColor(BattleUIStyle::PerfectColor()));
	AscendedBadge->SetText(BattleText::Get(TEXT("Label_Ascended")));
	AscendedBadge->SetVisibility(ESlateVisibility::Collapsed);
	if (UHorizontalBoxSlot* AscSlot = HeaderBox->AddChildToHorizontalBox(AscendedBadge))
	{
		AscSlot->SetVerticalAlignment(VAlign_Center);
		AscSlot->SetPadding(FMargin(6.0f, 0.0f, 0.0f, 0.0f));
	}

	DefendingBadge = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("DefendingBadge"));
	DefendingBadge->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, true));
	DefendingBadge->SetColorAndOpacity(FSlateColor(BattleUIStyle::PartyColor()));
	DefendingBadge->SetText(BattleText::Get(TEXT("Label_Defending")));
	DefendingBadge->SetVisibility(ESlateVisibility::Collapsed);
	if (UHorizontalBoxSlot* DefSlot = HeaderBox->AddChildToHorizontalBox(DefendingBadge))
	{
		DefSlot->SetVerticalAlignment(VAlign_Center);
		DefSlot->SetPadding(FMargin(6.0f, 0.0f, 0.0f, 0.0f));
	}

	// HP row
	UHorizontalBox* HPRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HPRow"));
	if (UVerticalBoxSlot* HPSlot = Stack->AddChildToVerticalBox(HPRow))
	{
		HPSlot->SetPadding(FMargin(0.0f, 2.0f));
	}

	UTextBlock* HPLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("HPLabel"));
	HPLabel->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, true));
	HPLabel->SetColorAndOpacity(FSlateColor(BattleUIStyle::MutedTextColor()));
	HPLabel->SetText(BattleText::Get(TEXT("Label_HP")));
	HPLabel->SetMinDesiredWidth(28.0f);
	if (UHorizontalBoxSlot* HPLabelSlot = HPRow->AddChildToHorizontalBox(HPLabel))
	{
		HPLabelSlot->SetVerticalAlignment(VAlign_Center);
	}

	USizeBox* HPBarSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("HPBarSize"));
	HPBarSize->SetWidthOverride(140.0f);
	HPBarSize->SetHeightOverride(10.0f);
	if (UHorizontalBoxSlot* HPBarSlot = HPRow->AddChildToHorizontalBox(HPBarSize))
	{
		HPBarSlot->SetVerticalAlignment(VAlign_Center);
		HPBarSlot->SetPadding(FMargin(4.0f, 0.0f, 8.0f, 0.0f));
	}

	HPBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("HPBar"));
	HPBar->SetWidgetStyle(BattleUIStyle::FlatBarStyle(FLinearColor::White));
	HPBar->SetFillColorAndOpacity(BattleUIStyle::PartyColor());
	HPBar->SetPercent(1.0f);
	HPBarSize->SetContent(HPBar);

	HPValueText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("HPValueText"));
	HPValueText->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, false));
	HPValueText->SetColorAndOpacity(FSlateColor(BattleUIStyle::TextColor()));
	HPValueText->SetMinDesiredWidth(44.0f);
	if (UHorizontalBoxSlot* HPValSlot = HPRow->AddChildToHorizontalBox(HPValueText))
	{
		HPValSlot->SetVerticalAlignment(VAlign_Center);
	}

	// Spirit row (Party only)
	SpiritRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("SpiritRow"));
	if (UVerticalBoxSlot* SPSlot = Stack->AddChildToVerticalBox(SpiritRow))
	{
		SPSlot->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 0.0f));
	}

	UTextBlock* SPLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SPLabel"));
	SPLabel->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, true));
	SPLabel->SetColorAndOpacity(FSlateColor(BattleUIStyle::MutedTextColor()));
	SPLabel->SetText(BattleText::Get(TEXT("Label_SP")));
	SPLabel->SetMinDesiredWidth(28.0f);
	if (UHorizontalBoxSlot* SPLabelSlot = SpiritRow->AddChildToHorizontalBox(SPLabel))
	{
		SPLabelSlot->SetVerticalAlignment(VAlign_Center);
	}

	USizeBox* SPBarSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("SPBarSize"));
	SPBarSize->SetWidthOverride(140.0f);
	SPBarSize->SetHeightOverride(8.0f);
	if (UHorizontalBoxSlot* SPBarSlot = SpiritRow->AddChildToHorizontalBox(SPBarSize))
	{
		SPBarSlot->SetVerticalAlignment(VAlign_Center);
		SPBarSlot->SetPadding(FMargin(4.0f, 0.0f, 8.0f, 0.0f));
	}

	SpiritBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("SpiritBar"));
	SpiritBar->SetWidgetStyle(BattleUIStyle::FlatBarStyle(FLinearColor::White));
	SpiritBar->SetFillColorAndOpacity(BattleUIStyle::SpiritColor());
	SpiritBar->SetPercent(0.0f);
	SPBarSize->SetContent(SpiritBar);

	SpiritValueText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SpiritValueText"));
	SpiritValueText->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, false));
	SpiritValueText->SetColorAndOpacity(FSlateColor(BattleUIStyle::TextColor()));
	SpiritValueText->SetMinDesiredWidth(44.0f);
	if (UHorizontalBoxSlot* SPValSlot = SpiritRow->AddChildToHorizontalBox(SpiritValueText))
	{
		SPValSlot->SetVerticalAlignment(VAlign_Center);
	}
}

void UBattleCombatantStatusWidget::SetRow(const FBattleStatusRow& Row)
{
	if (!CardBorder)
	{
		return;
	}

	const bool bIsParty = (Row.Side == EBattleSide::Party);
	const FLinearColor SideAccent = bIsParty ? BattleUIStyle::PartyColor() : BattleUIStyle::EnemyColor();

	CardBorder->SetBrushColor(Row.bActive
		? FLinearColor(0.14f, 0.24f, 0.38f, 0.96f)
		: BattleUIStyle::PanelColor());

	ActiveMarker->SetMarker(
		Row.bActive ? EBattleMarkerShape::RightTriangle : EBattleMarkerShape::None,
		BattleUIStyle::PerfectColor(),
		12.0f);

	SideMarker->SetMarker(
		bIsParty ? EBattleMarkerShape::Square : EBattleMarkerShape::Diamond,
		Row.bAlive ? SideAccent : BattleUIStyle::DisabledColor(),
		12.0f);

	NameText->SetText(Row.Name);
	NameText->SetColorAndOpacity(FSlateColor(Row.bAlive ? BattleUIStyle::TextColor() : BattleUIStyle::DisabledColor()));

	AscendedBadge->SetVisibility(Row.bAscended ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	DefendingBadge->SetVisibility(Row.bDefending ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	HPBar->SetPercent(FBattleHudViewModel::Fraction(Row.HP, Row.MaxHP));
	HPBar->SetFillColorAndOpacity(Row.bAlive ? SideAccent : BattleUIStyle::DisabledColor());
	HPValueText->SetText(FText::AsNumber(Row.HP));
	HPValueText->SetColorAndOpacity(FSlateColor(Row.bAlive ? BattleUIStyle::TextColor() : BattleUIStyle::DisabledColor()));

	if (bIsParty)
	{
		SpiritRow->SetVisibility(ESlateVisibility::HitTestInvisible);
		SpiritBar->SetPercent(FBattleHudViewModel::Fraction(Row.Spirit, BattleRules::MaxSpirit));
		SpiritBar->SetFillColorAndOpacity((Row.Spirit >= BattleRules::MaxSpirit)
			? BattleUIStyle::PerfectColor()
			: BattleUIStyle::SpiritColor());
		SpiritValueText->SetText(FText::AsNumber(Row.Spirit));
	}
	else
	{
		SpiritRow->SetVisibility(ESlateVisibility::Collapsed);
	}
}
