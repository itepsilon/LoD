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

namespace
{
	FLinearColor ColorForStatusChip(EBattleStatus InStatus)
	{
		switch (InStatus)
		{
		case EBattleStatus::Burn:
			return BattleUIStyle::WeakColor();
		case EBattleStatus::Barrier:
			return BattleUIStyle::PartyColor();
		case EBattleStatus::Sunder:
			return BattleUIStyle::StatusColor();
		case EBattleStatus::Haste:
			return BattleUIStyle::GoodColor();
		case EBattleStatus::None:
		default:
			return BattleUIStyle::StatusColor();
		}
	}
}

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

	ElementBadge = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ElementBadge"));
	ElementBadge->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, true));
	ElementBadge->SetColorAndOpacity(FSlateColor(BattleUIStyle::MutedTextColor()));
	ElementBadge->SetVisibility(ESlateVisibility::Collapsed);
	if (UHorizontalBoxSlot* ElemSlot = HeaderBox->AddChildToHorizontalBox(ElementBadge))
	{
		ElemSlot->SetVerticalAlignment(VAlign_Center);
		ElemSlot->SetPadding(FMargin(6.0f, 0.0f, 0.0f, 0.0f));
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

	// MP row (shown when MaxMP > 0)
	MPRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("MPRow"));
	MPRow->SetVisibility(ESlateVisibility::Collapsed);
	if (UVerticalBoxSlot* MPSlot = Stack->AddChildToVerticalBox(MPRow))
	{
		MPSlot->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 0.0f));
	}

	UTextBlock* MPLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("MPLabel"));
	MPLabel->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, true));
	MPLabel->SetColorAndOpacity(FSlateColor(BattleUIStyle::MutedTextColor()));
	MPLabel->SetText(BattleText::Get(TEXT("Label_MP")));
	MPLabel->SetMinDesiredWidth(28.0f);
	if (UHorizontalBoxSlot* MPLabelSlot = MPRow->AddChildToHorizontalBox(MPLabel))
	{
		MPLabelSlot->SetVerticalAlignment(VAlign_Center);
	}

	USizeBox* MPBarSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("MPBarSize"));
	MPBarSize->SetWidthOverride(140.0f);
	MPBarSize->SetHeightOverride(8.0f);
	if (UHorizontalBoxSlot* MPBarSlot = MPRow->AddChildToHorizontalBox(MPBarSize))
	{
		MPBarSlot->SetVerticalAlignment(VAlign_Center);
		MPBarSlot->SetPadding(FMargin(4.0f, 0.0f, 8.0f, 0.0f));
	}

	MPBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("MPBar"));
	MPBar->SetWidgetStyle(BattleUIStyle::FlatBarStyle(FLinearColor::White));
	MPBar->SetFillColorAndOpacity(BattleUIStyle::MPColor());
	MPBar->SetPercent(1.0f);
	MPBarSize->SetContent(MPBar);

	MPValueText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("MPValueText"));
	MPValueText->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, false));
	MPValueText->SetColorAndOpacity(FSlateColor(BattleUIStyle::TextColor()));
	MPValueText->SetMinDesiredWidth(44.0f);
	if (UHorizontalBoxSlot* MPValSlot = MPRow->AddChildToHorizontalBox(MPValueText))
	{
		MPValSlot->SetVerticalAlignment(VAlign_Center);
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

	// Status chips row (4 pooled chips, collapsed when unused)
	StatusChipsBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("StatusChipsBox"));
	StatusChipsBox->SetVisibility(ESlateVisibility::Collapsed);
	if (UVerticalBoxSlot* ChipsSlot = Stack->AddChildToVerticalBox(StatusChipsBox))
	{
		ChipsSlot->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f));
	}

	StatusChips.Reserve(MaxStatusChips);
	for (int32 ChipIdx = 0; ChipIdx < MaxStatusChips; ++ChipIdx)
	{
		const FName ChipName(*FString::Printf(TEXT("StatusChip_%d"), ChipIdx));
		UTextBlock* Chip = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), ChipName);
		Chip->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, true));
		Chip->SetColorAndOpacity(FSlateColor(BattleUIStyle::StatusColor()));
		Chip->SetVisibility(ESlateVisibility::Collapsed);
		if (UHorizontalBoxSlot* ChipSlot = StatusChipsBox->AddChildToHorizontalBox(Chip))
		{
			ChipSlot->SetVerticalAlignment(VAlign_Center);
			ChipSlot->SetPadding(FMargin(ChipIdx == 0 ? 0.0f : 8.0f, 0.0f, 0.0f, 0.0f));
		}
		StatusChips.Add(Chip);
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

	if (ElementBadge)
	{
		if (Row.Element != EBattleElement::None)
		{
			ElementBadge->SetText(FBattleHudViewModel::ElementTag(Row.Element));
			ElementBadge->SetColorAndOpacity(FSlateColor(Row.bAlive ? BattleUIStyle::ElementColor(Row.Element) : BattleUIStyle::DisabledColor()));
			ElementBadge->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			ElementBadge->SetText(FText::GetEmpty());
			ElementBadge->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	AscendedBadge->SetVisibility(Row.bAscended ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	DefendingBadge->SetVisibility(Row.bDefending ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	HPBar->SetPercent(FBattleHudViewModel::Fraction(Row.HP, Row.MaxHP));
	HPBar->SetFillColorAndOpacity(Row.bAlive ? SideAccent : BattleUIStyle::DisabledColor());
	HPValueText->SetText(FText::AsNumber(Row.HP));
	HPValueText->SetColorAndOpacity(FSlateColor(Row.bAlive ? BattleUIStyle::TextColor() : BattleUIStyle::DisabledColor()));

	if (MPRow && MPBar && MPValueText)
	{
		if (Row.MaxMP > 0)
		{
			MPRow->SetVisibility(ESlateVisibility::HitTestInvisible);
			MPBar->SetPercent(FBattleHudViewModel::Fraction(Row.MP, Row.MaxMP));
			MPBar->SetFillColorAndOpacity(Row.bAlive ? BattleUIStyle::MPColor() : BattleUIStyle::DisabledColor());
			MPValueText->SetText(FText::Format(
				FTextFormat::FromString(TEXT("{0}/{1}")),
				{ FText::AsNumber(Row.MP), FText::AsNumber(Row.MaxMP) }));
			MPValueText->SetColorAndOpacity(FSlateColor(Row.bAlive ? BattleUIStyle::TextColor() : BattleUIStyle::DisabledColor()));
		}
		else
		{
			MPRow->SetVisibility(ESlateVisibility::Collapsed);
			MPValueText->SetText(FText::GetEmpty());
		}
	}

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

	if (StatusChipsBox)
	{
		int32 VisibleChips = 0;
		for (const FActiveStatus& Status : Row.ActiveStatuses)
		{
			if (VisibleChips >= StatusChips.Num())
			{
				break;
			}
			if (Status.Type == EBattleStatus::None || Status.TurnsRemaining <= 0)
			{
				continue;
			}
			if (UTextBlock* Chip = StatusChips[VisibleChips])
			{
				const FText Tag = FBattleHudViewModel::StatusTag(Status.Type);
				Chip->SetText(FText::Format(
					FTextFormat::FromString(TEXT("{0} {1}")),
					{ Tag, FText::AsNumber(Status.TurnsRemaining) }));
				Chip->SetColorAndOpacity(FSlateColor(Row.bAlive ? ColorForStatusChip(Status.Type) : BattleUIStyle::DisabledColor()));
				Chip->SetVisibility(ESlateVisibility::HitTestInvisible);
				++VisibleChips;
			}
		}

		for (int32 ChipIdx = VisibleChips; ChipIdx < StatusChips.Num(); ++ChipIdx)
		{
			if (UTextBlock* Chip = StatusChips[ChipIdx])
			{
				Chip->SetText(FText::GetEmpty());
				Chip->SetVisibility(ESlateVisibility::Collapsed);
			}
		}

		StatusChipsBox->SetVisibility(VisibleChips > 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

FText UBattleCombatantStatusWidget::GetMPText() const
{
	return MPValueText ? MPValueText->GetText() : FText::GetEmpty();
}

FText UBattleCombatantStatusWidget::GetElementBadgeText() const
{
	return ElementBadge ? ElementBadge->GetText() : FText::GetEmpty();
}

int32 UBattleCombatantStatusWidget::GetVisibleStatusChipCount() const
{
	if (!StatusChipsBox || StatusChipsBox->GetVisibility() == ESlateVisibility::Collapsed)
	{
		return 0;
	}
	int32 Count = 0;
	for (const TObjectPtr<UTextBlock>& Chip : StatusChips)
	{
		if (Chip && Chip->GetVisibility() != ESlateVisibility::Collapsed)
		{
			++Count;
		}
	}
	return Count;
}
