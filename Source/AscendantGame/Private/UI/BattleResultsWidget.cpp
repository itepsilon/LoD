#include "UI/BattleResultsWidget.h"
#include "BattleProgression.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Data/BattleCampaignDefinitions.h"
#include "Data/BattleDefinitions.h"
#include "UI/BattleText.h"
#include "UI/BattleUIStyle.h"

namespace
{
	FText FindHeroDisplayNameForResults(const UCampaignDefinition* InCampaignDef, FName HeroId, int32& OutHeroIndex)
	{
		OutHeroIndex = INDEX_NONE;
		if (InCampaignDef)
		{
			for (int32 Idx = 0; Idx < InCampaignDef->Heroes.Num(); ++Idx)
			{
				const UCombatantDefinition* HeroDef = InCampaignDef->Heroes[Idx].Hero.Get();
				if (!HeroDef)
				{
					continue;
				}
				const FName EffectiveId = HeroDef->CombatantId.IsNone() ? HeroDef->GetFName() : HeroDef->CombatantId;
				if (EffectiveId == HeroId)
				{
					OutHeroIndex = Idx;
					if (!HeroDef->DisplayName.IsEmpty())
					{
						return HeroDef->DisplayName;
					}
					break;
				}
			}
		}
		return FText::FromName(HeroId);
	}

	FText FindChainDisplayNameForResults(const UCampaignDefinition* InCampaignDef, int32 HeroIndex, FName ChainId)
	{
		if (InCampaignDef && HeroIndex != INDEX_NONE)
		{
			if (const UChainStrikeDefinition* ChainDef = InCampaignDef->FindChainDefinition(HeroIndex, ChainId))
			{
				if (!ChainDef->DisplayName.IsEmpty())
				{
					return ChainDef->DisplayName;
				}
			}
		}
		return FText::FromName(ChainId);
	}

	FText FindSpellDisplayNameForResults(const UCampaignDefinition* InCampaignDef, int32 HeroIndex, FName SpellId)
	{
		if (InCampaignDef && HeroIndex != INDEX_NONE)
		{
			if (const UBattleSpellDefinition* SpellDef = InCampaignDef->FindSpellDefinition(HeroIndex, SpellId))
			{
				if (!SpellDef->DisplayName.IsEmpty())
				{
					return SpellDef->DisplayName;
				}
			}
		}
		return FText::FromName(SpellId);
	}

	FText FindItemDisplayNameForResults(const UCampaignDefinition* InCampaignDef, FName ItemId)
	{
		if (InCampaignDef)
		{
			if (const UBattleItemDefinition* ItemDef = InCampaignDef->FindItemDefinition(ItemId))
			{
				if (!ItemDef->DisplayName.IsEmpty())
				{
					return ItemDef->DisplayName;
				}
			}
		}
		return FText::FromName(ItemId);
	}
}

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
	CardSize->SetWidthOverride(440.0f);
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
		XPSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
	}

	DetailsLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("DetailsLabel"));
	DetailsLabel->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, false));
	DetailsLabel->SetColorAndOpacity(FSlateColor(BattleUIStyle::GoodColor()));
	DetailsLabel->SetJustification(ETextJustify::Center);
	DetailsLabel->SetAutoWrapText(true);
	DetailsLabel->SetVisibility(ESlateVisibility::Collapsed);
	if (UVerticalBoxSlot* DetailsSlot = OuterBox->AddChildToVerticalBox(DetailsLabel))
	{
		DetailsSlot->SetHorizontalAlignment(HAlign_Fill);
		DetailsSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 14.0f));
	}

	ActionButtons.Reserve(MaxActionButtons);
	ActionCursors.Reserve(MaxActionButtons);
	ActionLabels.Reserve(MaxActionButtons);

	for (int32 BtnIdx = 0; BtnIdx < MaxActionButtons; ++BtnIdx)
	{
		UBattleClickButton* Btn = WidgetTree->ConstructWidget<UBattleClickButton>(UBattleClickButton::StaticClass());
		Btn->BindClickIndex(BtnIdx);
		Btn->OnIndexClicked.AddUObject(this, &UBattleResultsWidget::HandleActionClicked);
		Btn->SetStyle(BattleUIStyle::RowButtonStyle(BtnIdx == 0, BtnIdx == 0));
		if (UVerticalBoxSlot* BtnSlot = OuterBox->AddChildToVerticalBox(Btn))
		{
			BtnSlot->SetHorizontalAlignment(HAlign_Fill);
			BtnSlot->SetPadding(FMargin(0.0f, BtnIdx == 0 ? 0.0f : 4.0f, 0.0f, 0.0f));
		}

		UHorizontalBox* BtnContent = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Btn->SetContent(BtnContent);

		UBattleShapeMarkerWidget* Cursor = WidgetTree->ConstructWidget<UBattleShapeMarkerWidget>(UBattleShapeMarkerWidget::StaticClass());
		Cursor->SetMarker(BtnIdx == 0 ? EBattleMarkerShape::RightTriangle : EBattleMarkerShape::None, BattleUIStyle::PerfectColor(), 14.0f);
		if (UHorizontalBoxSlot* CursorSlot = BtnContent->AddChildToHorizontalBox(Cursor))
		{
			CursorSlot->SetVerticalAlignment(VAlign_Center);
			CursorSlot->SetPadding(FMargin(0.0f, 0.0f, 8.0f, 0.0f));
		}

		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Label->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, BtnIdx == 0));
		Label->SetColorAndOpacity(FSlateColor(BattleUIStyle::TextColor()));
		if (UHorizontalBoxSlot* LabelSlot = BtnContent->AddChildToHorizontalBox(Label))
		{
			LabelSlot->SetVerticalAlignment(VAlign_Center);
		}

		ActionButtons.Add(Btn);
		ActionCursors.Add(Cursor);
		ActionLabels.Add(Label);
	}
}

void UBattleResultsWidget::HandleActionClicked(int32 ButtonIndex)
{
	if (ButtonIndex < 0 || ButtonIndex >= MaxActionButtons || !bButtonVisible[ButtonIndex] || !bButtonEnabled[ButtonIndex])
	{
		return;
	}
	SelectedActionIndex = ButtonIndex;
	RefreshActionButtons();
	OnIndexClicked.Broadcast(ButtonIndex);
}

void UBattleResultsWidget::RefreshActionButtons()
{
	for (int32 BtnIdx = 0; BtnIdx < ActionButtons.Num() && BtnIdx < MaxActionButtons; ++BtnIdx)
	{
		const bool bVisible = bButtonVisible[BtnIdx];
		const bool bEnabled = bButtonEnabled[BtnIdx];
		const bool bSelected = bVisible && bEnabled && (BtnIdx == SelectedActionIndex);

		if (UBattleClickButton* Btn = ActionButtons[BtnIdx])
		{
			Btn->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
			Btn->SetIsEnabled(bEnabled);
			Btn->SetStyle(BattleUIStyle::RowButtonStyle(bSelected, bEnabled));
		}
		if (UBattleShapeMarkerWidget* Cursor = ActionCursors[BtnIdx])
		{
			Cursor->SetMarker(
				bSelected ? EBattleMarkerShape::RightTriangle : EBattleMarkerShape::None,
				BattleUIStyle::PerfectColor(),
				14.0f);
		}
		if (UTextBlock* Label = ActionLabels[BtnIdx])
		{
			Label->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, bSelected));
			Label->SetColorAndOpacity(FSlateColor(bEnabled ? BattleUIStyle::TextColor() : BattleUIStyle::DisabledColor()));
		}
	}
}

void UBattleResultsWidget::MoveSelection(int32 Delta)
{
	if (Delta == 0)
	{
		return;
	}

	bool bAnyEnabled = false;
	for (int32 Idx = 0; Idx < MaxActionButtons; ++Idx)
	{
		if (bButtonVisible[Idx] && bButtonEnabled[Idx])
		{
			bAnyEnabled = true;
			break;
		}
	}
	if (!bAnyEnabled)
	{
		return;
	}

	int32 Current = FMath::Clamp(SelectedActionIndex, 0, MaxActionButtons - 1);
	const int32 Direction = (Delta > 0) ? 1 : -1;
	const int32 Steps = FMath::Abs(Delta);
	for (int32 Step = 0; Step < Steps; ++Step)
	{
		for (int32 Attempt = 0; Attempt < MaxActionButtons; ++Attempt)
		{
			Current = (Current + Direction + MaxActionButtons) % MaxActionButtons;
			if (bButtonVisible[Current] && bButtonEnabled[Current])
			{
				break;
			}
		}
	}
	SelectedActionIndex = Current;
	RefreshActionButtons();
}

bool UBattleResultsWidget::SelectButtonIndex(int32 ButtonIndex)
{
	if (ButtonIndex < 0 || ButtonIndex >= MaxActionButtons || !bButtonVisible[ButtonIndex] || !bButtonEnabled[ButtonIndex])
	{
		return false;
	}
	SelectedActionIndex = ButtonIndex;
	RefreshActionButtons();
	return true;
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
	if (DetailsLabel)
	{
		DetailsLabel->SetVisibility(ESlateVisibility::Collapsed);
	}

	bButtonVisible[0] = true;
	bButtonVisible[1] = false;
	bButtonVisible[2] = false;
	bButtonEnabled[0] = true;
	bButtonEnabled[1] = false;
	bButtonEnabled[2] = false;

	if (ActionLabels.IsValidIndex(0) && ActionLabels[0])
	{
		ActionLabels[0]->SetText(BattleText::Get(TEXT("Victory_PlayAgain")));
	}
	SelectedActionIndex = 0;
	RefreshActionButtons();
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
	if (DetailsLabel)
	{
		DetailsLabel->SetVisibility(ESlateVisibility::Collapsed);
	}

	bButtonVisible[0] = true;
	bButtonVisible[1] = false;
	bButtonVisible[2] = false;
	bButtonEnabled[0] = true;
	bButtonEnabled[1] = false;
	bButtonEnabled[2] = false;

	if (ActionLabels.IsValidIndex(0) && ActionLabels[0])
	{
		ActionLabels[0]->SetText(BattleText::Get(TEXT("Defeat_Retry")));
	}
	SelectedActionIndex = 0;
	RefreshActionButtons();
}

void UBattleResultsWidget::ShowCampaignVictory(
	const FVictorySummary& InSummary,
	const UCampaignDefinition* InCampaignDef,
	bool bInHasNextEncounter,
	int32 InSelectedButton,
	bool bInReturnToField)
{
	if (TitleLabel)
	{
		TitleLabel->SetText(BattleText::Get(
			InSummary.bCampaignCleared ? TEXT("Victory_CampaignClearTitle") : TEXT("Victory_Title")));
		TitleLabel->SetColorAndOpacity(FSlateColor(BattleUIStyle::PerfectColor()));
	}
	if (XPLabel)
	{
		XPLabel->SetText(BattleText::Format(TEXT("Victory_XP"), { FText::AsNumber(InSummary.EarnedXP) }));
		XPLabel->SetVisibility(ESlateVisibility::HitTestInvisible);
	}

	TArray<FString> Lines;
	if (InSummary.bCampaignCleared)
	{
		Lines.Add(BattleText::Get(TEXT("Victory_CampaignClearSubtitle")).ToString());
	}
	for (const FHeroVictoryDelta& Delta : InSummary.HeroDeltas)
	{
		int32 HeroIdx = INDEX_NONE;
		const FText HeroName = FindHeroDisplayNameForResults(InCampaignDef, Delta.HeroId, HeroIdx);

		if (Delta.NewLevel > Delta.OldLevel)
		{
			FString LevelUpLine = BattleText::Format(
				TEXT("Victory_LevelUp"),
				{ HeroName, FText::AsNumber(Delta.OldLevel), FText::AsNumber(Delta.NewLevel) }).ToString();
			const int32 DeltaHP = FMath::Max(0, Delta.NewStats.MaxHP - Delta.OldStats.MaxHP);
			const int32 DeltaAtk = FMath::Max(0, Delta.NewStats.Attack - Delta.OldStats.Attack);
			const int32 DeltaDef = FMath::Max(0, Delta.NewStats.Defense - Delta.OldStats.Defense);
			const int32 DeltaSpd = FMath::Max(0, Delta.NewStats.Speed - Delta.OldStats.Speed);
			if (DeltaHP > 0 || DeltaAtk > 0 || DeltaDef > 0 || DeltaSpd > 0)
			{
				LevelUpLine += TEXT(" ") + BattleText::Format(
					TEXT("Victory_StatGains"),
					{
						FText::AsNumber(DeltaHP),
						FText::AsNumber(DeltaAtk),
						FText::AsNumber(DeltaDef),
						FText::AsNumber(DeltaSpd)
					}).ToString();
			}
			Lines.Add(MoveTemp(LevelUpLine));
		}
		for (const FName UnlockedChain : Delta.UnlockedChains)
		{
			const FText ChainName = FindChainDisplayNameForResults(InCampaignDef, HeroIdx, UnlockedChain);
			Lines.Add(BattleText::Format(TEXT("Victory_ChainUnlock"), { HeroName, ChainName }).ToString());
		}
		for (const FName UnlockedSpell : Delta.UnlockedSpells)
		{
			const FText SpellName = FindSpellDisplayNameForResults(InCampaignDef, HeroIdx, UnlockedSpell);
			Lines.Add(BattleText::Format(TEXT("Victory_SpellUnlock"), { HeroName, SpellName }).ToString());
		}
		if (Delta.NewMasteryRank > Delta.OldMasteryRank)
		{
			const FText UsedChainName = FindChainDisplayNameForResults(InCampaignDef, HeroIdx, Delta.UsedChainId);
			Lines.Add(BattleText::Format(
				TEXT("Victory_MasteryUp"),
				{ HeroName, UsedChainName, FText::AsNumber(Delta.NewMasteryRank) }).ToString());
		}
	}

	for (const FGrantedItemDrop& Drop : InSummary.GrantedDrops)
	{
		if (Drop.GrantedQuantity > 0)
		{
			const FText ItemName = FindItemDisplayNameForResults(InCampaignDef, Drop.ItemId);
			Lines.Add(BattleText::Format(TEXT("Victory_DropItem"), { FText::AsNumber(Drop.GrantedQuantity), ItemName }).ToString());
		}
	}

	for (const FName GearId : InSummary.GrantedGearIds)
	{
		if (!GearId.IsNone())
		{
			FText GearName = FText::FromName(GearId);
			if (InCampaignDef)
			{
				if (const UBattleGearDefinition* GearDef = InCampaignDef->FindGearDefinition(GearId))
				{
					if (!GearDef->DisplayName.IsEmpty())
					{
						GearName = GearDef->DisplayName;
					}
				}
			}
			Lines.Add(BattleText::Format(TEXT("Victory_GearDrop"), { GearName }).ToString());
		}
	}

	if (InSummary.OverflowItemCount > 0)
	{
		Lines.Add(BattleText::Format(TEXT("Victory_PouchFull"), { FText::AsNumber(InSummary.OverflowItemCount) }).ToString());
	}

	if (DetailsLabel)
	{
		if (Lines.IsEmpty())
		{
			DetailsLabel->SetVisibility(ESlateVisibility::Collapsed);
		}
		else
		{
			DetailsLabel->SetText(FText::FromString(FString::Join(Lines, TEXT("\n"))));
			DetailsLabel->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
	}

	if (bInReturnToField)
	{
		bButtonVisible[0] = true;
		bButtonVisible[1] = true;
		bButtonVisible[2] = false;
		bButtonEnabled[0] = true;
		bButtonEnabled[1] = true;
		bButtonEnabled[2] = false;

		if (ActionLabels.IsValidIndex(0) && ActionLabels[0])
		{
			ActionLabels[0]->SetText(BattleText::Get(TEXT("Victory_ReturnField")));
		}
		if (ActionLabels.IsValidIndex(1) && ActionLabels[1])
		{
			ActionLabels[1]->SetText(BattleText::Get(TEXT("Victory_CampParty")));
		}
	}
	else
	{
		bButtonVisible[0] = bInHasNextEncounter;
		bButtonVisible[1] = true;
		bButtonVisible[2] = true;
		bButtonEnabled[0] = bInHasNextEncounter;
		bButtonEnabled[1] = true;
		bButtonEnabled[2] = true;

		if (ActionLabels.IsValidIndex(0) && ActionLabels[0])
		{
			ActionLabels[0]->SetText(BattleText::Get(TEXT("Victory_NextEncounter")));
		}
		if (ActionLabels.IsValidIndex(1) && ActionLabels[1])
		{
			ActionLabels[1]->SetText(BattleText::Get(TEXT("Victory_CampParty")));
		}
		if (ActionLabels.IsValidIndex(2) && ActionLabels[2])
		{
			ActionLabels[2]->SetText(BattleText::Get(TEXT("Victory_Replay")));
		}
	}

	if (InSelectedButton >= 0 && InSelectedButton < MaxActionButtons && bButtonVisible[InSelectedButton] && bButtonEnabled[InSelectedButton])
	{
		SelectedActionIndex = InSelectedButton;
	}
	else
	{
		SelectedActionIndex = (bInReturnToField || bInHasNextEncounter) ? 0 : 1;
	}
	RefreshActionButtons();
}

void UBattleResultsWidget::ShowCampaignDefeat(int32 InSelectedButton, bool bInReturnToField)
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
	if (DetailsLabel)
	{
		DetailsLabel->SetVisibility(ESlateVisibility::Collapsed);
	}

	bButtonVisible[0] = true;
	bButtonVisible[1] = true;
	bButtonVisible[2] = false;
	bButtonEnabled[0] = true;
	bButtonEnabled[1] = true;
	bButtonEnabled[2] = false;

	if (ActionLabels.IsValidIndex(0) && ActionLabels[0])
	{
		ActionLabels[0]->SetText(BattleText::Get(bInReturnToField ? TEXT("Defeat_ReturnShrine") : TEXT("Defeat_Retry")));
	}
	if (ActionLabels.IsValidIndex(1) && ActionLabels[1])
	{
		ActionLabels[1]->SetText(BattleText::Get(TEXT("Defeat_CampParty")));
	}

	SelectedActionIndex = FMath::Clamp(InSelectedButton, 0, 1);
	RefreshActionButtons();
}

FText UBattleResultsWidget::GetTitleText() const
{
	return TitleLabel ? TitleLabel->GetText() : FText::GetEmpty();
}

FText UBattleResultsWidget::GetDetailsText() const
{
	return DetailsLabel ? DetailsLabel->GetText() : FText::GetEmpty();
}
