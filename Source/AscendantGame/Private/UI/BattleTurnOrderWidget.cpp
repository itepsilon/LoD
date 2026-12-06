#include "UI/BattleTurnOrderWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "UI/BattleCommandMenuWidget.h"
#include "UI/BattleText.h"
#include "UI/BattleUIStyle.h"

bool UBattleTurnOrderWidget::Initialize()
{
	const bool bSuperOk = Super::Initialize();
	if (bSuperOk && !HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) && (!WidgetTree || !WidgetTree->RootWidget))
	{
		NativeOnInitialized();
	}
	return bSuperOk;
}

void UBattleTurnOrderWidget::NativeOnInitialized()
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

	UBorder* FrameBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TurnOrderBorder"));
	FrameBorder->SetBrush(FSlateColorBrush(BattleUIStyle::PanelColor()));
	FrameBorder->SetPadding(FMargin(12.0f, 8.0f));
	WidgetTree->RootWidget = FrameBorder;

	UVerticalBox* OuterBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("OuterBox"));
	FrameBorder->SetContent(OuterBox);

	UTextBlock* HeaderText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("HeaderText"));
	HeaderText->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, true));
	HeaderText->SetColorAndOpacity(FSlateColor(BattleUIStyle::MutedTextColor()));
	HeaderText->SetText(BattleText::Get(TEXT("Label_TurnOrder")));
	if (UVerticalBoxSlot* HeaderSlot = OuterBox->AddChildToVerticalBox(HeaderText))
	{
		HeaderSlot->SetHorizontalAlignment(HAlign_Center);
		HeaderSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 4.0f));
	}

	StripBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("StripBox"));
	OuterBox->AddChildToVerticalBox(StripBox);

	Chips.SetNum(BattleRules::TurnPreviewLength);
	for (int32 ChipIndex = 0; ChipIndex < BattleRules::TurnPreviewLength; ++ChipIndex)
	{
		UBorder* ChipBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		ChipBorder->SetBrush(FSlateColorBrush(BattleUIStyle::RowNormalColor()));
		ChipBorder->SetPadding(FMargin(8.0f, 4.0f));
		if (UHorizontalBoxSlot* ChipSlot = StripBox->AddChildToHorizontalBox(ChipBorder))
		{
			ChipSlot->SetPadding(FMargin(3.0f, 0.0f));
			ChipSlot->SetVerticalAlignment(VAlign_Center);
		}

		UHorizontalBox* ChipRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		ChipBorder->SetContent(ChipRow);

		UBattleShapeMarkerWidget* Marker = WidgetTree->ConstructWidget<UBattleShapeMarkerWidget>(UBattleShapeMarkerWidget::StaticClass());
		Marker->SetMarker(EBattleMarkerShape::Square, BattleUIStyle::PartyColor(), 12.0f);
		if (UHorizontalBoxSlot* MarkerSlot = ChipRow->AddChildToHorizontalBox(Marker))
		{
			MarkerSlot->SetVerticalAlignment(VAlign_Center);
			MarkerSlot->SetPadding(FMargin(0.0f, 0.0f, 5.0f, 0.0f));
		}

		UTextBlock* NameLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		NameLabel->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, ChipIndex == 0));
		NameLabel->SetColorAndOpacity(FSlateColor(BattleUIStyle::TextColor()));
		if (UHorizontalBoxSlot* LabelSlot = ChipRow->AddChildToHorizontalBox(NameLabel))
		{
			LabelSlot->SetVerticalAlignment(VAlign_Center);
		}

		Chips[ChipIndex].ChipBorder = ChipBorder;
		Chips[ChipIndex].Marker = Marker;
		Chips[ChipIndex].NameLabel = NameLabel;
		ChipBorder->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UBattleTurnOrderWidget::SetEntries(const TArray<FBattleTurnEntry>& Entries)
{
	for (int32 ChipIndex = 0; ChipIndex < Chips.Num(); ++ChipIndex)
	{
		FTurnChipWidgets& Chip = Chips[ChipIndex];
		if (ChipIndex >= Entries.Num())
		{
			Chip.ChipBorder->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}

		const FBattleTurnEntry& Entry = Entries[ChipIndex];
		const bool bIsParty = (Entry.Side == EBattleSide::Party);
		const FLinearColor Accent = bIsParty ? BattleUIStyle::PartyColor() : BattleUIStyle::EnemyColor();

		Chip.ChipBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
		Chip.ChipBorder->SetBrushColor(ChipIndex == 0 ? BattleUIStyle::RowSelectedColor() : BattleUIStyle::RowNormalColor());
		Chip.Marker->SetMarker(
			bIsParty ? EBattleMarkerShape::Square : EBattleMarkerShape::Diamond,
			Accent,
			12.0f);
		Chip.NameLabel->SetText(Entry.Name);
		Chip.NameLabel->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, ChipIndex == 0));
	}
}
