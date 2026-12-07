#include "UI/BattleCampWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Campaign/AscendantCampaignSubsystem.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WrapBox.h"
#include "Components/WrapBoxSlot.h"
#include "Data/BattleCampaignDefinitions.h"
#include "Data/BattleDefinitions.h"
#include "UI/BattleHudViewModel.h"
#include "UI/BattleText.h"
#include "UI/BattleUIStyle.h"

namespace
{
	FText ResolveHeroDisplayName(const UCampaignDefinition* CampaignDef, int32 HeroIndex, FName FallbackId)
	{
		if (CampaignDef && CampaignDef->Heroes.IsValidIndex(HeroIndex) && CampaignDef->Heroes[HeroIndex].Hero)
		{
			const UCombatantDefinition* HeroDef = CampaignDef->Heroes[HeroIndex].Hero.Get();
			if (!HeroDef->DisplayName.IsEmpty())
			{
				return HeroDef->DisplayName;
			}
		}
		return FText::FromName(FallbackId);
	}

	FText ResolveChainDisplayName(const UCampaignDefinition* CampaignDef, int32 HeroIndex, FName ChainId)
	{
		if (CampaignDef)
		{
			if (const UChainStrikeDefinition* ChainDef = CampaignDef->FindChainDefinition(HeroIndex, ChainId))
			{
				if (!ChainDef->DisplayName.IsEmpty())
				{
					return ChainDef->DisplayName;
				}
			}
		}
		return FText::FromName(ChainId);
	}

	FText ResolveSpellDisplayName(const UCampaignDefinition* CampaignDef, int32 HeroIndex, FName SpellId)
	{
		if (CampaignDef)
		{
			if (const UBattleSpellDefinition* SpellDef = CampaignDef->FindSpellDefinition(HeroIndex, SpellId))
			{
				if (!SpellDef->DisplayName.IsEmpty())
				{
					return SpellDef->DisplayName;
				}
			}
		}
		return FText::FromName(SpellId);
	}

	FText ResolveItemDisplayName(const UCampaignDefinition* CampaignDef, FName ItemId)
	{
		if (CampaignDef)
		{
			if (const UBattleItemDefinition* ItemDef = CampaignDef->FindItemDefinition(ItemId))
			{
				if (!ItemDef->DisplayName.IsEmpty())
				{
					return ItemDef->DisplayName;
				}
			}
		}
		return FText::FromName(ItemId);
	}

	FText ResolveGearDisplayName(const UCampaignDefinition* CampaignDef, FName GearId)
	{
		if (CampaignDef)
		{
			if (const UBattleGearDefinition* GearDef = CampaignDef->FindGearDefinition(GearId))
			{
				if (!GearDef->DisplayName.IsEmpty())
				{
					return GearDef->DisplayName;
				}
			}
		}
		return FText::FromName(GearId);
	}

	FText ResolveGearSlotDisplayName(EBattleGearSlot InSlot)
	{
		switch (InSlot)
		{
		case EBattleGearSlot::Weapon:
			return BattleText::Get(TEXT("Gear_Slot_Weapon"));
		case EBattleGearSlot::Armor:
			return BattleText::Get(TEXT("Gear_Slot_Armor"));
		case EBattleGearSlot::Relic:
			return BattleText::Get(TEXT("Gear_Slot_Relic"));
		}
		return FText::GetEmpty();
	}

	FText TitleCaseStatusName(EBattleStatus InStatus)
	{
		FString Plain = FBattleHudViewModel::StatusPlainName(InStatus).ToString();
		if (!Plain.IsEmpty())
		{
			Plain = Plain.ToLower();
			Plain[0] = FChar::ToUpper(Plain[0]);
		}
		return FText::FromString(MoveTemp(Plain));
	}

	FText FormatArmoryStatDelta(int32 CurrentVal, int32 CandidateVal)
	{
		const int32 Delta = CandidateVal - CurrentVal;
		if (Delta > 0)
		{
			return FText::FromString(FString::Printf(TEXT("%d -> %d (+%d)"), CurrentVal, CandidateVal, Delta));
		}
		if (Delta < 0)
		{
			return FText::FromString(FString::Printf(TEXT("%d -> %d (%d)"), CurrentVal, CandidateVal, Delta));
		}
		return FText::FromString(FString::Printf(TEXT("%d"), CurrentVal));
	}

	FText ResolveEncounterDisplayName(const UCampaignDefinition* CampaignDef, int32 EncounterIndex, FName FallbackId)
	{
		if (CampaignDef && CampaignDef->Encounters.IsValidIndex(EncounterIndex))
		{
			const FCampaignEncounterEntry& Entry = CampaignDef->Encounters[EncounterIndex];
			if (!Entry.DisplayName.IsEmpty())
			{
				return Entry.DisplayName;
			}
		}
		return FText::FromName(FallbackId);
	}
}

bool UBattleCampWidget::Initialize()
{
	const bool bSuperOk = Super::Initialize();
	if (bSuperOk && !HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) && (!WidgetTree || !WidgetTree->RootWidget))
	{
		NativeOnInitialized();
	}
	return bSuperOk;
}

void UBattleCampWidget::NativeOnInitialized()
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

	USizeBox* CardSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("CampCardSize"));
	CardSize->SetWidthOverride(840.0f);
	WidgetTree->RootWidget = CardSize;

	UBorder* CardBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("CampCardBorder"));
	CardBorder->SetBrush(FSlateColorBrush(BattleUIStyle::PanelColor()));
	CardBorder->SetPadding(FMargin(22.0f, 18.0f));
	CardSize->SetContent(CardBorder);

	UVerticalBox* OuterBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("OuterBox"));
	CardBorder->SetContent(OuterBox);

	// Header row: Camp title + Pouch X / 32
	UHorizontalBox* HeaderBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HeaderBox"));
	if (UVerticalBoxSlot* HeaderSlot = OuterBox->AddChildToVerticalBox(HeaderBox))
	{
		HeaderSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 10.0f));
	}

	TitleLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TitleLabel"));
	TitleLabel->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeHeading, true));
	TitleLabel->SetColorAndOpacity(FSlateColor(BattleUIStyle::PerfectColor()));
	TitleLabel->SetText(BattleText::Get(TEXT("Camp_Title")));
	if (UHorizontalBoxSlot* TitleSlot = HeaderBox->AddChildToHorizontalBox(TitleLabel))
	{
		TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		TitleSlot->SetVerticalAlignment(VAlign_Center);
	}

	PouchCapacityLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PouchCapacityLabel"));
	PouchCapacityLabel->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, false));
	PouchCapacityLabel->SetColorAndOpacity(FSlateColor(BattleUIStyle::PartyColor()));
	if (UHorizontalBoxSlot* CapSlot = HeaderBox->AddChildToHorizontalBox(PouchCapacityLabel))
	{
		CapSlot->SetVerticalAlignment(VAlign_Center);
	}

	// 5 Tab buttons
	UHorizontalBox* TabBar = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("TabBar"));
	if (UVerticalBoxSlot* TabBarSlot = OuterBox->AddChildToVerticalBox(TabBar))
	{
		TabBarSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 10.0f));
	}

	static const TCHAR* TabKeys[FBattleCampModel::NumTabs] = {
		TEXT("Camp_Tab_Party"),
		TEXT("Camp_Tab_Armory"),
		TEXT("Camp_Tab_Pouch"),
		TEXT("Camp_Tab_Encounters"),
		TEXT("Camp_Tab_SaveLoad")
	};

	TabWidgets.SetNum(FBattleCampModel::NumTabs);
	for (int32 TabIdx = 0; TabIdx < FBattleCampModel::NumTabs; ++TabIdx)
	{
		const FName TabBtnName(*FString::Printf(TEXT("CampTabButton_%d"), TabIdx));
		UBattleClickButton* TabBtn = WidgetTree->ConstructWidget<UBattleClickButton>(UBattleClickButton::StaticClass(), TabBtnName);
		TabBtn->BindClickIndex(TabIdx);
		TabBtn->OnIndexClicked.AddUObject(this, &UBattleCampWidget::HandleTabButtonClicked);
		TabBtn->SetStyle(BattleUIStyle::RowButtonStyle(TabIdx == 0, true));
		if (UHorizontalBoxSlot* TabSlot = TabBar->AddChildToHorizontalBox(TabBtn))
		{
			TabSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			TabSlot->SetPadding(FMargin(TabIdx == 0 ? 0.0f : 4.0f, 0.0f, 0.0f, 0.0f));
		}

		UHorizontalBox* TabContent = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		TabBtn->SetContent(TabContent);

		UBattleShapeMarkerWidget* TabMarker = WidgetTree->ConstructWidget<UBattleShapeMarkerWidget>(UBattleShapeMarkerWidget::StaticClass());
		TabMarker->SetMarker(TabIdx == 0 ? EBattleMarkerShape::Diamond : EBattleMarkerShape::None, BattleUIStyle::PerfectColor(), 12.0f);
		if (UHorizontalBoxSlot* MarkerSlot = TabContent->AddChildToHorizontalBox(TabMarker))
		{
			MarkerSlot->SetVerticalAlignment(VAlign_Center);
			MarkerSlot->SetPadding(FMargin(0.0f, 0.0f, 6.0f, 0.0f));
		}

		UTextBlock* TabLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		TabLabel->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, TabIdx == 0));
		TabLabel->SetColorAndOpacity(FSlateColor(BattleUIStyle::TextColor()));
		TabLabel->SetText(BattleText::Get(TabKeys[TabIdx]));
		if (UHorizontalBoxSlot* LabelSlot = TabContent->AddChildToHorizontalBox(TabLabel))
		{
			LabelSlot->SetVerticalAlignment(VAlign_Center);
		}

		TabWidgets[TabIdx].Button = TabBtn;
		TabWidgets[TabIdx].Marker = TabMarker;
		TabWidgets[TabIdx].Label = TabLabel;
	}

	// Status banner (hidden when empty)
	StatusBannerText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("StatusBannerText"));
	StatusBannerText->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, true));
	StatusBannerText->SetColorAndOpacity(FSlateColor(BattleUIStyle::GoodColor()));
	StatusBannerText->SetAutoWrapText(true);
	StatusBannerText->SetVisibility(ESlateVisibility::Collapsed);
	if (UVerticalBoxSlot* StatusSlot = OuterBox->AddChildToVerticalBox(StatusBannerText))
	{
		StatusSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
	}

	// Dynamic rows container
	RowsBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("RowsBox"));
	if (UVerticalBoxSlot* RowsSlot = OuterBox->AddChildToVerticalBox(RowsBox))
	{
		RowsSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 10.0f));
	}
	EnsureRowPoolSize(InitialPooledRows);

	// Detail summary text
	DetailText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("DetailText"));
	DetailText->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, false));
	DetailText->SetColorAndOpacity(FSlateColor(BattleUIStyle::MutedTextColor()));
	DetailText->SetAutoWrapText(true);
	if (UVerticalBoxSlot* DetailSlot = OuterBox->AddChildToVerticalBox(DetailText))
	{
		DetailSlot->SetPadding(FMargin(4.0f, 4.0f, 4.0f, 8.0f));
	}

	// Sub-action buttons (chains / gear candidates / ally targets / Save & Load)
	SubActionsBox = WidgetTree->ConstructWidget<UWrapBox>(UWrapBox::StaticClass(), TEXT("SubActionsBox"));
	SubActionsBox->SetInnerSlotPadding(FVector2D(6.0f, 4.0f));
	if (UVerticalBoxSlot* SubSlot = OuterBox->AddChildToVerticalBox(SubActionsBox))
	{
		SubSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 10.0f));
	}
	EnsureSubActionPoolSize(InitialPooledSubActions);

	// Footer: hints + Close button
	UHorizontalBox* FooterBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("FooterBox"));
	if (UVerticalBoxSlot* FooterSlot = OuterBox->AddChildToVerticalBox(FooterBox))
	{
		FooterSlot->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f));
	}

	FooterHintText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("FooterHintText"));
	FooterHintText->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, false));
	FooterHintText->SetColorAndOpacity(FSlateColor(BattleUIStyle::MutedTextColor()));
	FooterHintText->SetText(BattleText::Get(TEXT("Camp_FooterHints")));
	if (UHorizontalBoxSlot* HintSlot = FooterBox->AddChildToHorizontalBox(FooterHintText))
	{
		HintSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		HintSlot->SetVerticalAlignment(VAlign_Center);
	}

	CloseButton = WidgetTree->ConstructWidget<UBattleClickButton>(UBattleClickButton::StaticClass(), TEXT("CampCloseButton"));
	CloseButton->BindClickIndex(0);
	CloseButton->OnIndexClicked.AddUObject(this, &UBattleCampWidget::HandleCloseButtonClicked);
	CloseButton->SetStyle(BattleUIStyle::RowButtonStyle(false, true));
	if (UHorizontalBoxSlot* CloseSlot = FooterBox->AddChildToHorizontalBox(CloseButton))
	{
		CloseSlot->SetVerticalAlignment(VAlign_Center);
	}

	CloseLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("CloseLabel"));
	CloseLabel->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, true));
	CloseLabel->SetColorAndOpacity(FSlateColor(BattleUIStyle::TextColor()));
	CloseLabel->SetText(BattleText::Get(TEXT("Hint_Back")));
	CloseButton->SetContent(CloseLabel);
}

void UBattleCampWidget::EnsureRowPoolSize(int32 NeededCount)
{
	if (!WidgetTree || !RowsBox)
	{
		return;
	}
	while (RowWidgets.Num() < NeededCount)
	{
		const int32 RowIndex = RowWidgets.Num();
		FBattleCampRowWidgets& Row = RowWidgets.AddDefaulted_GetRef();

		Row.Button = WidgetTree->ConstructWidget<UBattleClickButton>(UBattleClickButton::StaticClass());
		Row.Button->BindClickIndex(RowIndex);
		Row.Button->OnIndexClicked.AddUObject(this, &UBattleCampWidget::HandleRowButtonClicked);
		Row.Button->SetStyle(BattleUIStyle::RowButtonStyle(false, true));
		Row.Button->SetVisibility(ESlateVisibility::Collapsed);
		if (UVerticalBoxSlot* RowSlot = RowsBox->AddChildToVerticalBox(Row.Button))
		{
			RowSlot->SetPadding(FMargin(0.0f, 2.0f));
			RowSlot->SetHorizontalAlignment(HAlign_Fill);
		}

		UHorizontalBox* RowContent = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Row.Button->SetContent(RowContent);

		Row.CursorMarker = WidgetTree->ConstructWidget<UBattleShapeMarkerWidget>(UBattleShapeMarkerWidget::StaticClass());
		Row.CursorMarker->SetMarker(EBattleMarkerShape::None, BattleUIStyle::PerfectColor(), 14.0f);
		if (UHorizontalBoxSlot* MarkerSlot = RowContent->AddChildToHorizontalBox(Row.CursorMarker))
		{
			MarkerSlot->SetVerticalAlignment(VAlign_Center);
			MarkerSlot->SetPadding(FMargin(0.0f, 0.0f, 8.0f, 0.0f));
		}

		Row.Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Row.Label->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, false));
		Row.Label->SetColorAndOpacity(FSlateColor(BattleUIStyle::TextColor()));
		if (UHorizontalBoxSlot* LabelSlot = RowContent->AddChildToHorizontalBox(Row.Label))
		{
			LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			LabelSlot->SetVerticalAlignment(VAlign_Center);
		}

		Row.DetailBadge = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Row.DetailBadge->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, true));
		Row.DetailBadge->SetColorAndOpacity(FSlateColor(BattleUIStyle::PartyColor()));
		if (UHorizontalBoxSlot* BadgeSlot = RowContent->AddChildToHorizontalBox(Row.DetailBadge))
		{
			BadgeSlot->SetVerticalAlignment(VAlign_Center);
		}
	}
}

void UBattleCampWidget::EnsureSubActionPoolSize(int32 NeededCount)
{
	if (!WidgetTree || !SubActionsBox)
	{
		return;
	}
	while (SubActionWidgets.Num() < NeededCount)
	{
		const int32 SubIndex = SubActionWidgets.Num();
		FBattleCampRowWidgets& Sub = SubActionWidgets.AddDefaulted_GetRef();

		Sub.Button = WidgetTree->ConstructWidget<UBattleClickButton>(UBattleClickButton::StaticClass());
		Sub.Button->BindClickIndex(SubIndex);
		Sub.Button->OnIndexClicked.AddUObject(this, &UBattleCampWidget::HandleSubButtonClicked);
		Sub.Button->SetStyle(BattleUIStyle::RowButtonStyle(false, true));
		Sub.Button->SetVisibility(ESlateVisibility::Collapsed);
		if (UWrapBoxSlot* SubSlot = SubActionsBox->AddChildToWrapBox(Sub.Button))
		{
			SubSlot->SetVerticalAlignment(VAlign_Center);
		}

		UHorizontalBox* SubContent = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Sub.Button->SetContent(SubContent);

		Sub.CursorMarker = WidgetTree->ConstructWidget<UBattleShapeMarkerWidget>(UBattleShapeMarkerWidget::StaticClass());
		Sub.CursorMarker->SetMarker(EBattleMarkerShape::None, BattleUIStyle::PerfectColor(), 12.0f);
		if (UHorizontalBoxSlot* MarkerSlot = SubContent->AddChildToHorizontalBox(Sub.CursorMarker))
		{
			MarkerSlot->SetVerticalAlignment(VAlign_Center);
			MarkerSlot->SetPadding(FMargin(0.0f, 0.0f, 6.0f, 0.0f));
		}

		Sub.Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Sub.Label->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, false));
		Sub.Label->SetColorAndOpacity(FSlateColor(BattleUIStyle::TextColor()));
		if (UHorizontalBoxSlot* LabelSlot = SubContent->AddChildToHorizontalBox(Sub.Label))
		{
			LabelSlot->SetVerticalAlignment(VAlign_Center);
		}

		Sub.DetailBadge = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Sub.DetailBadge->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, false));
		Sub.DetailBadge->SetColorAndOpacity(FSlateColor(BattleUIStyle::MutedTextColor()));
		if (UHorizontalBoxSlot* BadgeSlot = SubContent->AddChildToHorizontalBox(Sub.DetailBadge))
		{
			BadgeSlot->SetVerticalAlignment(VAlign_Center);
			BadgeSlot->SetPadding(FMargin(6.0f, 0.0f, 0.0f, 0.0f));
		}
	}
}

void UBattleCampWidget::HandleTabButtonClicked(int32 TabIndex)
{
	OnTabClicked.Broadcast(TabIndex);
}

void UBattleCampWidget::HandleRowButtonClicked(int32 RowIndex)
{
	OnRowClicked.Broadcast(RowIndex);
}

void UBattleCampWidget::HandleSubButtonClicked(int32 SubIndex)
{
	OnSubActionClicked.Broadcast(SubIndex);
}

void UBattleCampWidget::HandleCloseButtonClicked(int32 ButtonIndex)
{
	(void)ButtonIndex;
	OnCloseClicked.Broadcast();
}

void UBattleCampWidget::ShowCamp(const FBattleCampModel& Model, const UAscendantCampaignSubsystem& Subsystem)
{
	const UCampaignDefinition* CampaignDef = Subsystem.GetCampaignDefinition();
	const FCampaignState& State = Subsystem.GetState();

	TArray<FHeroCampaignSpec> Heroes;
	TArray<FBattleItemSpec> Catalog;
	TArray<FBattleInventorySlot> UnusedStartingInv;
	TArray<FEncounterCampaignSpec> Encounters;
	TArray<FBattleGearSpec> GearCatalog;
	TArray<FBattleArmorySlot> UnusedStartingArmory;
	if (CampaignDef)
	{
		CampaignDef->BuildCoreSpecs(Heroes, Catalog, UnusedStartingInv, Encounters, GearCatalog, UnusedStartingArmory);
	}

	// Tabs
	const int32 ActiveTabIdx = static_cast<int32>(Model.GetActiveTab());
	for (int32 TabIdx = 0; TabIdx < TabWidgets.Num(); ++TabIdx)
	{
		const bool bSelectedTab = (TabIdx == ActiveTabIdx);
		FBattleCampTabWidgets& Tab = TabWidgets[TabIdx];
		if (Tab.Button)
		{
			Tab.Button->SetStyle(BattleUIStyle::RowButtonStyle(bSelectedTab, true));
		}
		if (Tab.Marker)
		{
			Tab.Marker->SetMarker(
				bSelectedTab ? EBattleMarkerShape::Diamond : EBattleMarkerShape::None,
				BattleUIStyle::PerfectColor(),
				12.0f);
		}
		if (Tab.Label)
		{
			Tab.Label->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, bSelectedTab));
		}
	}

	// Title header (updated on every ShowCamp so Save/Load & New Campaign reflect clear status live)
	if (TitleLabel)
	{
		const FText BaseTitle = BattleText::Get(TEXT("Camp_Title"));
		if (Subsystem.IsCampaignCleared())
		{
			TitleLabel->SetText(FText::FromString(FString::Printf(
				TEXT("%s  —  %s"),
				*BaseTitle.ToString(),
				*BattleText::Get(TEXT("Camp_CampaignClearBadge")).ToString())));
		}
		else
		{
			TitleLabel->SetText(BaseTitle);
		}
	}

	// Pouch capacity header
	if (PouchCapacityLabel)
	{
		const int32 TotalPouch = FBattleProgression::TotalPouchCount(State.Inventory);
		PouchCapacityLabel->SetText(BattleText::Format(
			TEXT("Camp_PouchCapacity"),
			{ FText::AsNumber(TotalPouch), FText::AsNumber(BattleRules::MaxPouchItems) }));
	}

	// Status banner
	if (StatusBannerText)
	{
		const FText& StatusMsg = Model.GetStatusMessage();
		if (StatusMsg.IsEmpty())
		{
			StatusBannerText->SetVisibility(ESlateVisibility::Collapsed);
		}
		else
		{
			StatusBannerText->SetText(StatusMsg);
			StatusBannerText->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
	}

	const int32 RowCount = Model.GetRowCount(State, Heroes, Encounters);
	const int32 SelectedRow = (RowCount > 0) ? FMath::Clamp(Model.GetSelectedRow(), 0, RowCount - 1) : 0;
	EnsureRowPoolSize(RowCount);

	struct FDisplayRowData
	{
		FText Label;
		FText Badge;
		bool bEnabled = true;
	};
	TArray<FDisplayRowData> DisplayRows;
	DisplayRows.Reserve(RowCount);

	struct FDisplaySubData
	{
		FText Label;
		FText Badge;
		bool bEnabled = true;
	};
	TArray<FDisplaySubData> DisplaySubs;
	FText ComputedDetailText = FText::GetEmpty();

	switch (Model.GetActiveTab())
	{
	case EBattleCampTab::PartyChains:
	{
		for (int32 HeroIdx = 0; HeroIdx < RowCount; ++HeroIdx)
		{
			const FHeroProgressState& HeroState = State.Party[HeroIdx];
			const FHeroCampaignSpec& HeroSpec = Heroes[HeroIdx];
			const FCombatantStats ScaledStats = FBattleProgression::ComputeEffectiveStats(
				HeroSpec.BaseStats,
				HeroState.Level,
				HeroState.EquippedGear,
				GearCatalog);
			const FText HeroName = ResolveHeroDisplayName(CampaignDef, HeroIdx, HeroState.HeroId);
			const FText EquippedName = ResolveChainDisplayName(CampaignDef, HeroIdx, HeroState.EquippedChainId);

			FDisplayRowData& RowData = DisplayRows.AddDefaulted_GetRef();
			RowData.Label = BattleText::Format(
				TEXT("Camp_HeroRow"),
				{ HeroName, FText::AsNumber(HeroState.Level), EquippedName });
			if (ScaledStats.MaxMP > 0)
			{
				RowData.Badge = FText::Format(
					FTextFormat::FromString(TEXT("{0}/{1} {2}  |  {3}/{4} {5}")),
					{
						FText::AsNumber(HeroState.CurrentHP),
						FText::AsNumber(ScaledStats.MaxHP),
						BattleText::Get(TEXT("Label_HP")),
						FText::AsNumber(HeroState.CurrentMP),
						FText::AsNumber(ScaledStats.MaxMP),
						BattleText::Get(TEXT("Label_MP"))
					});
			}
			else
			{
				RowData.Badge = FText::Format(
					FTextFormat::FromString(TEXT("{0} / {1} {2}")),
					{ FText::AsNumber(HeroState.CurrentHP), FText::AsNumber(ScaledStats.MaxHP), BattleText::Get(TEXT("Label_HP")) });
			}
			RowData.bEnabled = true;
		}

		if (State.Party.IsValidIndex(SelectedRow) && Heroes.IsValidIndex(SelectedRow))
		{
			const FHeroProgressState& SelHero = State.Party[SelectedRow];
			const FHeroCampaignSpec& SelSpec = Heroes[SelectedRow];
			const FCombatantStats Stats = FBattleProgression::ComputeEffectiveStats(
				SelSpec.BaseStats,
				SelHero.Level,
				SelHero.EquippedGear,
				GearCatalog);
			const FText StatsLine = BattleText::Format(
				TEXT("Camp_HeroStats"),
				{
					FText::AsNumber(SelHero.Level),
					FText::AsNumber(SelHero.XP),
					FText::AsNumber(SelHero.CurrentHP),
					FText::AsNumber(Stats.MaxHP),
					FText::AsNumber(SelHero.CurrentSpirit),
					FText::AsNumber(Stats.Attack),
					FText::AsNumber(Stats.Defense),
					FText::AsNumber(Stats.Speed)
				});

			const int32 SubCount = SelSpec.Chains.Num();
			const int32 SelSub = (SubCount > 0) ? FMath::Clamp(Model.GetSelectedSubIndex(), 0, SubCount - 1) : 0;
			FName FocusChainId = SelHero.EquippedChainId;
			if (SelSpec.Chains.IsValidIndex(SelSub))
			{
				FocusChainId = SelSpec.Chains[SelSub].ChainId;
			}
			const FText FocusChainName = ResolveChainDisplayName(CampaignDef, SelectedRow, FocusChainId);
			const int32 Completions = SelHero.ChainCompletions.FindRef(FocusChainId);
			const int32 MasteryRank = FBattleProgression::GetMasteryRank(Completions);
			const int32 NextThreshold = FBattleProgression::NextMasteryThreshold(Completions);
			const FText MasteryLine = (NextThreshold > 0)
				? BattleText::Format(
					TEXT("Camp_ChainMasteryNext"),
					{ FocusChainName, FText::AsNumber(MasteryRank), FText::AsNumber(Completions), FText::AsNumber(NextThreshold) })
				: BattleText::Format(
					TEXT("Camp_ChainMastery"),
					{ FocusChainName, FText::AsNumber(MasteryRank), FText::AsNumber(Completions) });

			FString DetailString = FString::Printf(TEXT("%s\n%s"), *StatsLine.ToString(), *MasteryLine.ToString());
			if (!SelSpec.Spells.IsEmpty())
			{
				TArray<FString> SpellParts;
				SpellParts.Reserve(SelSpec.Spells.Num());
				for (const FSpellUnlockEntry& SpellEntry : SelSpec.Spells)
				{
					const FText SpellName = ResolveSpellDisplayName(CampaignDef, SelectedRow, SpellEntry.SpellId);
					if (FBattleProgression::IsSpellUnlocked(SelSpec, SelHero, SpellEntry.SpellId))
					{
						SpellParts.Add(SpellName.ToString());
					}
					else
					{
						const FText LockedTag = BattleText::Format(TEXT("Camp_SpellLocked"), { FText::AsNumber(SpellEntry.UnlockLevel) });
						SpellParts.Add(FString::Printf(TEXT("%s (%s)"), *SpellName.ToString(), *LockedTag.ToString()));
					}
				}
				const FText SpellsHeader = BattleText::Get(TEXT("Camp_SpellsHeader"));
				DetailString += FString::Printf(TEXT("\n%s: %s"), *SpellsHeader.ToString(), *FString::Join(SpellParts, TEXT(", ")));
			}
			ComputedDetailText = FText::FromString(MoveTemp(DetailString));

			for (const FChainUnlockEntry& ChainEntry : SelSpec.Chains)
			{
				const bool bUnlocked = FBattleProgression::IsChainUnlocked(SelSpec, SelHero, ChainEntry.ChainId);
				const bool bEquipped = (SelHero.EquippedChainId == ChainEntry.ChainId);
				FDisplaySubData& SubData = DisplaySubs.AddDefaulted_GetRef();
				SubData.Label = ResolveChainDisplayName(CampaignDef, SelectedRow, ChainEntry.ChainId);
				SubData.bEnabled = bUnlocked;
				if (bEquipped)
				{
					SubData.Badge = BattleText::Get(TEXT("Camp_Equipped"));
				}
				else if (!bUnlocked)
				{
					SubData.Badge = BattleText::Format(TEXT("Camp_UnlocksAtLv"), { FText::AsNumber(ChainEntry.UnlockLevel) });
				}
			}
		}
		break;
	}

	case EBattleCampTab::Armory:
	{
		for (int32 RowIdx = 0; RowIdx < RowCount; ++RowIdx)
		{
			const int32 HeroIdx = RowIdx / 3;
			const EBattleGearSlot GearSlot = static_cast<EBattleGearSlot>(RowIdx % 3);
			const FHeroProgressState& HeroState = State.Party[HeroIdx];
			const FText HeroName = ResolveHeroDisplayName(CampaignDef, HeroIdx, HeroState.HeroId);
			const FText SlotName = ResolveGearSlotDisplayName(GearSlot);
			const FName EquippedGearId = HeroState.EquippedGear.GetSlot(GearSlot);

			FDisplayRowData& RowData = DisplayRows.AddDefaulted_GetRef();
			RowData.Label = BattleText::Format(TEXT("Camp_ArmoryRow"), { HeroName, SlotName });
			RowData.Badge = EquippedGearId.IsNone()
				? BattleText::Get(TEXT("Camp_GearEmpty"))
				: ResolveGearDisplayName(CampaignDef, EquippedGearId);
			RowData.bEnabled = true;
		}

		if (RowCount > 0)
		{
			const int32 HeroIdx = SelectedRow / 3;
			const EBattleGearSlot GearSlot = static_cast<EBattleGearSlot>(SelectedRow % 3);
			if (State.Party.IsValidIndex(HeroIdx) && Heroes.IsValidIndex(HeroIdx))
			{
				const FHeroProgressState& HeroState = State.Party[HeroIdx];
				const FHeroCampaignSpec& HeroSpec = Heroes[HeroIdx];
				const FName CurrentEquippedId = HeroState.EquippedGear.GetSlot(GearSlot);
				const TArray<FName> SubOptions = FBattleCampModel::BuildArmorySubOptions(SelectedRow, State, Heroes, GearCatalog);

				for (const FName OptGearId : SubOptions)
				{
					FDisplaySubData& SubData = DisplaySubs.AddDefaulted_GetRef();
					if (OptGearId.IsNone())
					{
						SubData.Label = BattleText::Get(TEXT("Camp_GearUnequip"));
						SubData.bEnabled = !HeroState.EquippedGear.RelicId.IsNone();
					}
					else
					{
						SubData.Label = ResolveGearDisplayName(CampaignDef, OptGearId);
						if (OptGearId == CurrentEquippedId)
						{
							SubData.Badge = BattleText::Get(TEXT("Camp_Equipped"));
							SubData.bEnabled = true;
						}
						else if (FBattleProgression::GetAvailableGearCount(State, OptGearId, HeroIdx) <= 0)
						{
							SubData.Badge = BattleText::Get(TEXT("Camp_GearInUse"));
							SubData.bEnabled = false;
						}
						else
						{
							SubData.bEnabled = true;
						}
					}
				}

				if (!SubOptions.IsEmpty())
				{
					const int32 SelSub = FMath::Clamp(Model.GetSelectedSubIndex(), 0, SubOptions.Num() - 1);
					const FName CandidateId = SubOptions[SelSub];

					FString Line1;
					if (CandidateId.IsNone())
					{
						Line1 = BattleText::Get(TEXT("Camp_GearUnequip")).ToString();
					}
					else
					{
						const UBattleGearDefinition* GearDef = CampaignDef ? CampaignDef->FindGearDefinition(CandidateId) : nullptr;
						Line1 = (GearDef && !GearDef->Description.IsEmpty())
							? GearDef->Description.ToString()
							: ResolveGearDisplayName(CampaignDef, CandidateId).ToString();

						TArray<FString> PassiveParts;
						if (const FBattleGearSpec* GearSpec = GearCatalog.FindByPredicate(
							[CandidateId](const FBattleGearSpec& S) { return S.Id == CandidateId; }))
						{
							if (GearSpec->WardElement != EBattleElement::None)
							{
								PassiveParts.Add(BattleText::Format(
									TEXT("Passive_ElemWard"),
									{ FBattleHudViewModel::ElementDisplayName(GearSpec->WardElement) }).ToString());
							}
							if (GearSpec->ImmuneStatus != EBattleStatus::None)
							{
								PassiveParts.Add(BattleText::Format(
									TEXT("Passive_StatusImmune"),
									{ TitleCaseStatusName(GearSpec->ImmuneStatus) }).ToString());
							}
							if (GearSpec->SpiritGainBonus > KINDA_SMALL_NUMBER)
							{
								const int32 SpiritPct = FMath::RoundToInt(GearSpec->SpiritGainBonus * 100.0f);
								PassiveParts.Add(BattleText::Format(
									TEXT("Passive_SpiritSurge"),
									{ FText::AsNumber(SpiritPct) }).ToString());
							}
							if (GearSpec->SpellPowerBonus > KINDA_SMALL_NUMBER)
							{
								const int32 SpellPct = FMath::RoundToInt(GearSpec->SpellPowerBonus * 100.0f);
								PassiveParts.Add(BattleText::Format(
									TEXT("Passive_SpellFocus"),
									{ FText::AsNumber(SpellPct) }).ToString());
							}
						}
						if (!PassiveParts.IsEmpty())
						{
							Line1 += FString::Printf(TEXT("  |  %s"), *FString::Join(PassiveParts, TEXT(", ")));
						}
					}

					const FCombatantStats CurStats = FBattleProgression::ComputeEffectiveStats(
						HeroSpec.BaseStats,
						HeroState.Level,
						HeroState.EquippedGear,
						GearCatalog);
					FHeroGearLoadout PreviewLoadout = HeroState.EquippedGear;
					PreviewLoadout.SetSlot(GearSlot, CandidateId);
					const FCombatantStats CandStats = FBattleProgression::ComputeEffectiveStats(
						HeroSpec.BaseStats,
						HeroState.Level,
						PreviewLoadout,
						GearCatalog);

					const FText Line2 = BattleText::Format(
						TEXT("Camp_ArmoryPreview"),
						{
							FormatArmoryStatDelta(CurStats.MaxHP, CandStats.MaxHP),
							FormatArmoryStatDelta(CurStats.MaxMP, CandStats.MaxMP),
							FormatArmoryStatDelta(CurStats.Attack, CandStats.Attack),
							FormatArmoryStatDelta(CurStats.Defense, CandStats.Defense),
							FormatArmoryStatDelta(CurStats.Speed, CandStats.Speed)
						});
					ComputedDetailText = FText::FromString(FString::Printf(TEXT("%s\n%s"), *Line1, *Line2.ToString()));
				}
			}
		}
		break;
	}

	case EBattleCampTab::PouchRest:
	{
		// Row 0: Rest at Camp
		{
			FDisplayRowData& RestRow = DisplayRows.AddDefaulted_GetRef();
			RestRow.Label = BattleText::Get(TEXT("Camp_RestButton"));
			RestRow.Badge = FText::GetEmpty();
			RestRow.bEnabled = true;
		}

		for (int32 SlotIdx = 0; SlotIdx < State.Inventory.Num(); ++SlotIdx)
		{
			const FBattleInventorySlot& Slot = State.Inventory[SlotIdx];
			const FText ItemName = ResolveItemDisplayName(CampaignDef, Slot.ItemId);

			bool bAnyUsable = false;
			const FBattleItemSpec* Spec = Catalog.FindByPredicate([&Slot](const FBattleItemSpec& S) { return S.Id == Slot.ItemId; });
			if (Spec && Spec->Effect == EBattleItemEffect::PartyHealHP)
			{
				bAnyUsable = FBattleProgression::CanUseCampItem(State, Heroes, Catalog, SlotIdx, INDEX_NONE, GearCatalog);
			}
			else if (Spec && (Spec->Effect == EBattleItemEffect::HealHP || Spec->Effect == EBattleItemEffect::RestoreMP))
			{
				for (int32 HeroIdx = 0; HeroIdx < State.Party.Num(); ++HeroIdx)
				{
					if (FBattleProgression::CanUseCampItem(State, Heroes, Catalog, SlotIdx, HeroIdx, GearCatalog))
					{
						bAnyUsable = true;
						break;
					}
				}
			}

			FDisplayRowData& ItemRow = DisplayRows.AddDefaulted_GetRef();
			ItemRow.Label = BattleText::Format(TEXT("Camp_ItemRow"), { ItemName, FText::AsNumber(Slot.Quantity) });
			ItemRow.bEnabled = bAnyUsable;
		}

		if (SelectedRow == 0)
		{
			ComputedDetailText = BattleText::Get(TEXT("Camp_RestDetail"));
		}
		else
		{
			const int32 SlotIdx = SelectedRow - 1;
			if (State.Inventory.IsValidIndex(SlotIdx))
			{
				const FBattleInventorySlot& Slot = State.Inventory[SlotIdx];
				const UBattleItemDefinition* ItemDef = CampaignDef ? CampaignDef->FindItemDefinition(Slot.ItemId) : nullptr;
				ComputedDetailText = (ItemDef && !ItemDef->Description.IsEmpty())
					? ItemDef->Description
					: ResolveItemDisplayName(CampaignDef, Slot.ItemId);

				const FBattleItemSpec* Spec = Catalog.FindByPredicate([&Slot](const FBattleItemSpec& S) { return S.Id == Slot.ItemId; });
				if (Spec && Spec->Effect == EBattleItemEffect::HealHP)
				{
					for (int32 HeroIdx = 0; HeroIdx < State.Party.Num() && HeroIdx < Heroes.Num(); ++HeroIdx)
					{
						const FHeroProgressState& HeroState = State.Party[HeroIdx];
						const FCombatantStats Stats = FBattleProgression::ComputeEffectiveStats(
							Heroes[HeroIdx].BaseStats,
							HeroState.Level,
							HeroState.EquippedGear,
							GearCatalog);
						const FText HeroName = ResolveHeroDisplayName(CampaignDef, HeroIdx, HeroState.HeroId);

						FDisplaySubData& SubData = DisplaySubs.AddDefaulted_GetRef();
						SubData.Label = BattleText::Format(
							TEXT("Camp_ItemHealTarget"),
							{ HeroName, FText::AsNumber(HeroState.CurrentHP), FText::AsNumber(Stats.MaxHP) });
						SubData.bEnabled = FBattleProgression::CanUseCampItem(State, Heroes, Catalog, SlotIdx, HeroIdx, GearCatalog);
					}
				}
				else if (Spec && Spec->Effect == EBattleItemEffect::RestoreMP)
				{
					for (int32 HeroIdx = 0; HeroIdx < State.Party.Num() && HeroIdx < Heroes.Num(); ++HeroIdx)
					{
						const FHeroProgressState& HeroState = State.Party[HeroIdx];
						const FCombatantStats Stats = FBattleProgression::ComputeEffectiveStats(
							Heroes[HeroIdx].BaseStats,
							HeroState.Level,
							HeroState.EquippedGear,
							GearCatalog);
						const FText HeroName = ResolveHeroDisplayName(CampaignDef, HeroIdx, HeroState.HeroId);

						FDisplaySubData& SubData = DisplaySubs.AddDefaulted_GetRef();
						SubData.Label = BattleText::Format(
							TEXT("Camp_ItemRestoreMPTarget"),
							{ HeroName, FText::AsNumber(HeroState.CurrentMP), FText::AsNumber(Stats.MaxMP) });
						SubData.bEnabled = FBattleProgression::CanUseCampItem(State, Heroes, Catalog, SlotIdx, HeroIdx, GearCatalog);
					}
				}
			}
		}
		break;
	}

	case EBattleCampTab::Encounters:
	{
		for (int32 EncIdx = 0; EncIdx < Encounters.Num(); ++EncIdx)
		{
			const FEncounterCampaignSpec& EncSpec = Encounters[EncIdx];
			const bool bUnlocked = FBattleProgression::IsEncounterUnlocked(State, Encounters, EncIdx);
			const bool bCleared = State.ClearedEncounters.Contains(EncSpec.EncounterId);
			const bool bActive = (State.ActiveEncounterIndex == EncIdx);
			const FText EncName = ResolveEncounterDisplayName(CampaignDef, EncIdx, EncSpec.EncounterId);

			FDisplayRowData& EncRow = DisplayRows.AddDefaulted_GetRef();
			EncRow.Label = BattleText::Format(
				TEXT("Camp_EncounterRow"),
				{ EncName, FText::AsNumber(EncSpec.RecommendedLevel) });
			EncRow.bEnabled = bUnlocked;
			if (!bUnlocked)
			{
				EncRow.Badge = BattleText::Get(TEXT("Camp_Locked"));
			}
			else if (bCleared)
			{
				EncRow.Badge = BattleText::Get(TEXT("Camp_Cleared"));
			}
			else if (bActive)
			{
				EncRow.Badge = BattleText::Get(TEXT("Camp_ActiveEncounter"));
			}
		}

		if (Encounters.IsValidIndex(SelectedRow))
		{
			const FEncounterCampaignSpec& SelEnc = Encounters[SelectedRow];
			TArray<FString> DropParts;
			for (const FEncounterDropSpec& Drop : SelEnc.GuaranteedDrops)
			{
				const FText DropName = ResolveItemDisplayName(CampaignDef, Drop.ItemId);
				DropParts.Add(BattleText::Format(TEXT("Victory_DropItem"), { FText::AsNumber(Drop.Quantity), DropName }).ToString());
			}
			if (!State.ClearedEncounters.Contains(SelEnc.EncounterId))
			{
				for (const FName GearId : SelEnc.FirstClearGearDrops)
				{
					if (!GearId.IsNone())
					{
						DropParts.Add(ResolveGearDisplayName(CampaignDef, GearId).ToString());
					}
				}
			}
			const FText SelEncName = ResolveEncounterDisplayName(CampaignDef, SelectedRow, SelEnc.EncounterId);
			const FString StatusStr = !FBattleProgression::IsEncounterUnlocked(State, Encounters, SelectedRow)
				? BattleText::Get(TEXT("Camp_Locked")).ToString()
				: (State.ClearedEncounters.Contains(SelEnc.EncounterId)
					? BattleText::Get(TEXT("Camp_Cleared")).ToString()
					: BattleText::Get(TEXT("Camp_ActiveEncounter")).ToString());
			ComputedDetailText = FText::FromString(DropParts.IsEmpty()
				? FString::Printf(TEXT("%s  |  %s"), *SelEncName.ToString(), *StatusStr)
				: FString::Printf(TEXT("%s  |  %s  |  %s"), *SelEncName.ToString(), *StatusStr, *FString::Join(DropParts, TEXT(", "))));
		}
		break;
	}

	case EBattleCampTab::SaveLoad:
	{
		for (int32 SlotIdx = 0; SlotIdx < FBattleCampModel::NumSaveSlots; ++SlotIdx)
		{
			const FAscendantSaveSlotSummary Summary = Subsystem.GetSlotSummary(SlotIdx);
			FDisplayRowData& SlotRow = DisplayRows.AddDefaulted_GetRef();
			SlotRow.Label = BattleText::Format(TEXT("Camp_SlotLabel"), { FText::AsNumber(SlotIdx + 1) });
			SlotRow.bEnabled = true;
			if (Summary.bOccupied)
			{
				FString BadgeStr = BattleText::Format(
					TEXT("Camp_SlotSummary"),
					{
						FText::AsNumber(Summary.LeadHeroLevel),
						FText::AsNumber(Summary.ClearedEncounterCount),
						FText::AsNumber(Summary.PouchItemCount),
						Summary.ActiveEncounterName
					}).ToString();
				if (Summary.bCampaignCleared)
				{
					BadgeStr += TEXT("  ") + BattleText::Get(TEXT("Camp_SlotClearedTag")).ToString();
				}
				SlotRow.Badge = FText::FromString(MoveTemp(BadgeStr));
			}
			else
			{
				SlotRow.Badge = BattleText::Get(TEXT("Camp_SlotEmpty"));
			}
		}

		// Row 3: New Campaign
		{
			FDisplayRowData& NewRow = DisplayRows.AddDefaulted_GetRef();
			NewRow.Label = BattleText::Get(TEXT("Camp_NewCampaign"));
			NewRow.bEnabled = true;
		}

		if (SelectedRow >= 0 && SelectedRow < FBattleCampModel::NumSaveSlots)
		{
			const FAscendantSaveSlotSummary Summary = Subsystem.GetSlotSummary(SelectedRow);
			if (Summary.bOccupied)
			{
				ComputedDetailText = FText::FromString(FString::Printf(
					TEXT("%s  (%s)"),
					*DisplayRows[SelectedRow].Badge.ToString(),
					*Summary.SavedTimestampUtc));
			}
			else
			{
				ComputedDetailText = BattleText::Get(TEXT("Camp_SlotEmpty"));
			}

			FDisplaySubData& SaveSub = DisplaySubs.AddDefaulted_GetRef();
			SaveSub.Label = BattleText::Get(TEXT("Camp_Save"));
			SaveSub.bEnabled = true;

			FDisplaySubData& LoadSub = DisplaySubs.AddDefaulted_GetRef();
			LoadSub.Label = BattleText::Get(TEXT("Camp_Load"));
			LoadSub.bEnabled = Summary.bOccupied;
		}
		else
		{
			ComputedDetailText = BattleText::Get(TEXT("Camp_NewCampaign"));
		}
		break;
	}
	}

	// Render rows
	for (int32 RowIdx = 0; RowIdx < RowWidgets.Num(); ++RowIdx)
	{
		FBattleCampRowWidgets& RowWidget = RowWidgets[RowIdx];
		if (!RowWidget.Button)
		{
			continue;
		}
		if (RowIdx >= DisplayRows.Num())
		{
			RowWidget.Button->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}

		const FDisplayRowData& Data = DisplayRows[RowIdx];
		const bool bIsSelected = (RowIdx == SelectedRow);
		RowWidget.Button->SetVisibility(ESlateVisibility::Visible);
		RowWidget.Button->SetIsEnabled(Data.bEnabled);
		RowWidget.Button->SetStyle(BattleUIStyle::RowButtonStyle(bIsSelected, Data.bEnabled));
		if (RowWidget.CursorMarker)
		{
			RowWidget.CursorMarker->SetMarker(
				bIsSelected ? EBattleMarkerShape::RightTriangle : EBattleMarkerShape::None,
				BattleUIStyle::PerfectColor(),
				14.0f);
		}
		if (RowWidget.Label)
		{
			RowWidget.Label->SetText(Data.Label);
			RowWidget.Label->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, bIsSelected));
			RowWidget.Label->SetColorAndOpacity(FSlateColor(Data.bEnabled ? BattleUIStyle::TextColor() : BattleUIStyle::DisabledColor()));
		}
		if (RowWidget.DetailBadge)
		{
			RowWidget.DetailBadge->SetText(Data.Badge);
			RowWidget.DetailBadge->SetColorAndOpacity(FSlateColor(Data.bEnabled ? BattleUIStyle::PartyColor() : BattleUIStyle::DisabledColor()));
		}
	}

	if (DetailText)
	{
		if (ComputedDetailText.IsEmpty())
		{
			DetailText->SetVisibility(ESlateVisibility::Collapsed);
		}
		else
		{
			DetailText->SetText(ComputedDetailText);
			DetailText->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
	}

	// Render sub-actions
	EnsureSubActionPoolSize(DisplaySubs.Num());
	const int32 SelectedSub = DisplaySubs.IsEmpty() ? 0 : FMath::Clamp(Model.GetSelectedSubIndex(), 0, DisplaySubs.Num() - 1);
	if (SubActionsBox)
	{
		SubActionsBox->SetVisibility(DisplaySubs.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	}
	for (int32 SubIdx = 0; SubIdx < SubActionWidgets.Num(); ++SubIdx)
	{
		FBattleCampRowWidgets& SubWidget = SubActionWidgets[SubIdx];
		if (!SubWidget.Button)
		{
			continue;
		}
		if (SubIdx >= DisplaySubs.Num())
		{
			SubWidget.Button->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}

		const FDisplaySubData& SubData = DisplaySubs[SubIdx];
		const bool bSubSelected = (SubIdx == SelectedSub);
		SubWidget.Button->SetVisibility(ESlateVisibility::Visible);
		SubWidget.Button->SetIsEnabled(SubData.bEnabled);
		SubWidget.Button->SetStyle(BattleUIStyle::RowButtonStyle(bSubSelected, SubData.bEnabled));
		if (SubWidget.CursorMarker)
		{
			SubWidget.CursorMarker->SetMarker(
				bSubSelected ? EBattleMarkerShape::RightTriangle : EBattleMarkerShape::None,
				BattleUIStyle::PerfectColor(),
				12.0f);
		}
		if (SubWidget.Label)
		{
			SubWidget.Label->SetText(SubData.Label);
			SubWidget.Label->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, bSubSelected));
			SubWidget.Label->SetColorAndOpacity(FSlateColor(SubData.bEnabled ? BattleUIStyle::TextColor() : BattleUIStyle::DisabledColor()));
		}
		if (SubWidget.DetailBadge)
		{
			if (SubData.Badge.IsEmpty())
			{
				SubWidget.DetailBadge->SetVisibility(ESlateVisibility::Collapsed);
			}
			else
			{
				SubWidget.DetailBadge->SetText(SubData.Badge);
				SubWidget.DetailBadge->SetVisibility(ESlateVisibility::HitTestInvisible);
				SubWidget.DetailBadge->SetColorAndOpacity(FSlateColor(SubData.bEnabled ? BattleUIStyle::PerfectColor() : BattleUIStyle::DisabledColor()));
			}
		}
	}
}

FText UBattleCampWidget::GetTitleText() const
{
	return TitleLabel ? TitleLabel->GetText() : FText::GetEmpty();
}

FText UBattleCampWidget::GetDetailText() const
{
	return DetailText ? DetailText->GetText() : FText::GetEmpty();
}

FText UBattleCampWidget::GetRowBadgeText(int32 RowIndex) const
{
	return (RowWidgets.IsValidIndex(RowIndex) && RowWidgets[RowIndex].DetailBadge)
		? RowWidgets[RowIndex].DetailBadge->GetText()
		: FText::GetEmpty();
}

FText UBattleCampWidget::GetSubActionLabelText(int32 SubIndex) const
{
	return (SubActionWidgets.IsValidIndex(SubIndex) && SubActionWidgets[SubIndex].Label)
		? SubActionWidgets[SubIndex].Label->GetText()
		: FText::GetEmpty();
}

FText UBattleCampWidget::GetSubActionBadgeText(int32 SubIndex) const
{
	return (SubActionWidgets.IsValidIndex(SubIndex) && SubActionWidgets[SubIndex].DetailBadge
			&& SubActionWidgets[SubIndex].DetailBadge->GetVisibility() != ESlateVisibility::Collapsed)
		? SubActionWidgets[SubIndex].DetailBadge->GetText()
		: FText::GetEmpty();
}
