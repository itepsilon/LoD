#include "UI/FieldHUDWidget.h"
#include "BattleProgression.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Campaign/AscendantCampaignSubsystem.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Data/BattleCampaignDefinitions.h"
#include "Data/BattleDefinitions.h"
#include "UI/BattleCalibrationWidget.h"
#include "UI/BattleCampModel.h"
#include "UI/BattleCampWidget.h"
#include "UI/BattleCommandMenuWidget.h"
#include "UI/BattleHudViewModel.h"
#include "UI/BattleOptionsModel.h"
#include "UI/BattleOptionsWidget.h"
#include "UI/BattleText.h"
#include "UI/BattleUIStyle.h"
#include "Widgets/Layout/Anchors.h"

namespace
{
	void FillFieldCanvasLayer(UCanvasPanel& InCanvas, UWidget* InLayerWidget, int32 InZOrder)
	{
		if (UCanvasPanelSlot* CanvasSlot = InCanvas.AddChildToCanvas(InLayerWidget))
		{
			CanvasSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
			CanvasSlot->SetOffsets(FMargin(0.0f));
			CanvasSlot->SetZOrder(InZOrder);
		}
	}

	void CenterInFieldModalOverlay(UOverlay& InOverlay, UWidget* InChild)
	{
		if (UOverlaySlot* OverlaySlot = InOverlay.AddChildToOverlay(InChild))
		{
			OverlaySlot->SetHorizontalAlignment(HAlign_Center);
			OverlaySlot->SetVerticalAlignment(VAlign_Center);
		}
	}

	const TCHAR* ThreatTierLocalizationKey(EFieldThreatTier InTier)
	{
		switch (InTier)
		{
		case EFieldThreatTier::Imminent:
			return TEXT("Field_Threat_Imminent");
		case EFieldThreatTier::Rising:
			return TEXT("Field_Threat_Rising");
		case EFieldThreatTier::Low:
			return TEXT("Field_Threat_Low");
		case EFieldThreatTier::Safe:
		default:
			return TEXT("Field_Threat_Safe");
		}
	}

	void ResolveThreatBadgeStyle(
		EFieldThreatTier InTier,
		EBattleMarkerShape& OutShape,
		FLinearColor& OutAccentColor)
	{
		switch (InTier)
		{
		case EFieldThreatTier::Imminent:
			OutShape = EBattleMarkerShape::RightTriangle;
			OutAccentColor = BattleUIStyle::EnemyColor();
			break;
		case EFieldThreatTier::Rising:
			OutShape = EBattleMarkerShape::Diamond;
			OutAccentColor = FLinearColor(0.98f, 0.68f, 0.18f, 1.0f);
			break;
		case EFieldThreatTier::Low:
			OutShape = EBattleMarkerShape::Square;
			OutAccentColor = BattleUIStyle::PartyColor();
			break;
		case EFieldThreatTier::Safe:
		default:
			OutShape = EBattleMarkerShape::Square;
			OutAccentColor = BattleUIStyle::MutedTextColor();
			break;
		}
	}
}

bool UFieldHUDWidget::Initialize()
{
	const bool bSuperOk = Super::Initialize();
	if (bSuperOk && !HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) && (!WidgetTree || !WidgetTree->RootWidget))
	{
		NativeOnInitialized();
	}
	return bSuperOk;
}

void UFieldHUDWidget::NativeOnInitialized()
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

	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("FieldRootCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = RootCanvas;

	// 1. Top-left Zone Banner + Controls Hint
	ZonePanelBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ZonePanelBorder"));
	ZonePanelBorder->SetBrush(FSlateColorBrush(BattleUIStyle::PanelColor()));
	ZonePanelBorder->SetPadding(FMargin(16.0f, 10.0f));
	ZonePanelBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* ZoneSlot = RootCanvas->AddChildToCanvas(ZonePanelBorder))
	{
		ZoneSlot->SetAnchors(FAnchors(0.0f, 0.0f, 0.0f, 0.0f));
		ZoneSlot->SetAlignment(FVector2D(0.0f, 0.0f));
		ZoneSlot->SetPosition(FVector2D(28.0f, 24.0f));
		ZoneSlot->SetAutoSize(true);
		ZoneSlot->SetZOrder(20);
	}

	ZonePanelBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ZonePanelBox"));
	ZonePanelBorder->SetContent(ZonePanelBox);

	ZoneBannerText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ZoneBannerText"));
	ZoneBannerText->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeHeading, true));
	ZoneBannerText->SetColorAndOpacity(FSlateColor(BattleUIStyle::PerfectColor()));
	ZoneBannerText->SetText(BattleText::Get(TEXT("Field_Zone_Forecourt")));
	if (UVerticalBoxSlot* BannerSlot = ZonePanelBox->AddChildToVerticalBox(ZoneBannerText))
	{
		BannerSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 4.0f));
	}

	ControlsHintText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ControlsHintText"));
	ControlsHintText->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, false));
	ControlsHintText->SetColorAndOpacity(FSlateColor(BattleUIStyle::MutedTextColor()));
	ControlsHintText->SetText(BattleText::Get(TEXT("Field_ControlsHint")));
	ZonePanelBox->AddChildToVerticalBox(ControlsHintText);

	// 2. Top-center Threat Sigil Badge + Fill Bar
	ThreatPanelBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ThreatPanelBorder"));
	ThreatPanelBorder->SetBrush(FSlateColorBrush(BattleUIStyle::PanelColor()));
	ThreatPanelBorder->SetPadding(FMargin(16.0f, 8.0f));
	ThreatPanelBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* ThreatSlot = RootCanvas->AddChildToCanvas(ThreatPanelBorder))
	{
		ThreatSlot->SetAnchors(FAnchors(0.5f, 0.0f, 0.5f, 0.0f));
		ThreatSlot->SetAlignment(FVector2D(0.5f, 0.0f));
		ThreatSlot->SetPosition(FVector2D(0.0f, 24.0f));
		ThreatSlot->SetAutoSize(true);
		ThreatSlot->SetZOrder(20);
	}

	ThreatPanelBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ThreatPanelBox"));
	ThreatPanelBorder->SetContent(ThreatPanelBox);

	ThreatHeaderBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ThreatHeaderBox"));
	if (UVerticalBoxSlot* HeaderSlot = ThreatPanelBox->AddChildToVerticalBox(ThreatHeaderBox))
	{
		HeaderSlot->SetHorizontalAlignment(HAlign_Center);
		HeaderSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 5.0f));
	}

	ThreatMarkerWidget = WidgetTree->ConstructWidget<UBattleShapeMarkerWidget>(UBattleShapeMarkerWidget::StaticClass(), TEXT("ThreatMarkerWidget"));
	ThreatMarkerWidget->SetMarker(EBattleMarkerShape::Square, BattleUIStyle::MutedTextColor(), 14.0f);
	if (UHorizontalBoxSlot* MarkerSlot = ThreatHeaderBox->AddChildToHorizontalBox(ThreatMarkerWidget))
	{
		MarkerSlot->SetVerticalAlignment(VAlign_Center);
		MarkerSlot->SetPadding(FMargin(0.0f, 0.0f, 8.0f, 0.0f));
	}

	ThreatTierText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ThreatTierText"));
	ThreatTierText->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, true));
	ThreatTierText->SetColorAndOpacity(FSlateColor(BattleUIStyle::MutedTextColor()));
	ThreatTierText->SetText(BattleText::Get(TEXT("Field_Threat_Safe")));
	if (UHorizontalBoxSlot* TierSlot = ThreatHeaderBox->AddChildToHorizontalBox(ThreatTierText))
	{
		TierSlot->SetVerticalAlignment(VAlign_Center);
	}

	ThreatBarSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ThreatBarSize"));
	ThreatBarSize->SetWidthOverride(180.0f);
	ThreatBarSize->SetHeightOverride(8.0f);
	ThreatPanelBox->AddChildToVerticalBox(ThreatBarSize);

	ThreatProgressBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("ThreatProgressBar"));
	ThreatProgressBar->SetWidgetStyle(BattleUIStyle::FlatBarStyle(FLinearColor::White));
	ThreatProgressBar->SetFillColorAndOpacity(BattleUIStyle::MutedTextColor());
	ThreatProgressBar->SetPercent(0.0f);
	ThreatBarSize->SetContent(ThreatProgressBar);

	// 3. Top-right 3-Hero Party Status Strip
	PartyStripBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PartyStripBorder"));
	PartyStripBorder->SetBrush(FSlateColorBrush(BattleUIStyle::PanelColor()));
	PartyStripBorder->SetPadding(FMargin(12.0f, 10.0f));
	PartyStripBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* PartySlot = RootCanvas->AddChildToCanvas(PartyStripBorder))
	{
		PartySlot->SetAnchors(FAnchors(1.0f, 0.0f, 1.0f, 0.0f));
		PartySlot->SetAlignment(FVector2D(1.0f, 0.0f));
		PartySlot->SetPosition(FVector2D(-28.0f, 24.0f));
		PartySlot->SetAutoSize(true);
		PartySlot->SetZOrder(20);
	}

	PartyStripBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PartyStripBox"));
	PartyStripBorder->SetContent(PartyStripBox);
	EnsurePartyRowPoolSize(InitialPartyRows);

	// 4. Bottom-center Toast Banner + Contextual Interact Prompt
	BottomPromptBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("BottomPromptBox"));
	BottomPromptBox->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* BottomSlot = RootCanvas->AddChildToCanvas(BottomPromptBox))
	{
		BottomSlot->SetAnchors(FAnchors(0.5f, 1.0f, 0.5f, 1.0f));
		BottomSlot->SetAlignment(FVector2D(0.5f, 1.0f));
		BottomSlot->SetPosition(FVector2D(0.0f, -36.0f));
		BottomSlot->SetAutoSize(true);
		BottomSlot->SetZOrder(30);
	}

	ToastBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ToastBorder"));
	ToastBorder->SetBrush(FSlateColorBrush(BattleUIStyle::PanelColor()));
	ToastBorder->SetPadding(FMargin(18.0f, 8.0f));
	ToastBorder->SetVisibility(ESlateVisibility::Collapsed);
	if (UVerticalBoxSlot* ToastSlot = BottomPromptBox->AddChildToVerticalBox(ToastBorder))
	{
		ToastSlot->SetHorizontalAlignment(HAlign_Center);
		ToastSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
	}

	ToastText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ToastText"));
	ToastText->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, true));
	ToastText->SetColorAndOpacity(FSlateColor(BattleUIStyle::GoodColor()));
	ToastText->SetJustification(ETextJustify::Center);
	ToastBorder->SetContent(ToastText);

	InteractPromptBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("InteractPromptBorder"));
	InteractPromptBorder->SetBrush(FSlateColorBrush(BattleUIStyle::RowSelectedColor()));
	InteractPromptBorder->SetPadding(FMargin(20.0f, 10.0f));
	InteractPromptBorder->SetVisibility(ESlateVisibility::Collapsed);
	if (UVerticalBoxSlot* PromptSlot = BottomPromptBox->AddChildToVerticalBox(InteractPromptBorder))
	{
		PromptSlot->SetHorizontalAlignment(HAlign_Center);
	}

	InteractPromptText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("InteractPromptText"));
	InteractPromptText->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, true));
	InteractPromptText->SetColorAndOpacity(FSlateColor(BattleUIStyle::TextColor()));
	InteractPromptText->SetJustification(ETextJustify::Center);
	InteractPromptBorder->SetContent(InteractPromptText);

	// 5. Modal Layer (Camp / Options / Calibration)
	ModalLayer = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("FieldModalLayer"));
	ModalLayer->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	FillFieldCanvasLayer(*RootCanvas, ModalLayer, 50);

	ModalBackdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("FieldModalBackdrop"));
	ModalBackdrop->SetBrush(FSlateColorBrush(BattleUIStyle::ModalBackdropColor()));
	ModalBackdrop->SetVisibility(ESlateVisibility::Collapsed);
	if (UOverlaySlot* BackdropSlot = ModalLayer->AddChildToOverlay(ModalBackdrop))
	{
		BackdropSlot->SetHorizontalAlignment(HAlign_Fill);
		BackdropSlot->SetVerticalAlignment(VAlign_Fill);
	}

	CampWidget = WidgetTree->ConstructWidget<UBattleCampWidget>(UBattleCampWidget::StaticClass(), TEXT("FieldCampWidget"));
	CampWidget->SetVisibility(ESlateVisibility::Collapsed);
	CenterInFieldModalOverlay(*ModalLayer, CampWidget);

	OptionsWidget = WidgetTree->ConstructWidget<UBattleOptionsWidget>(UBattleOptionsWidget::StaticClass(), TEXT("FieldOptionsWidget"));
	OptionsWidget->SetVisibility(ESlateVisibility::Collapsed);
	CenterInFieldModalOverlay(*ModalLayer, OptionsWidget);

	CalibrationWidget = WidgetTree->ConstructWidget<UBattleCalibrationWidget>(UBattleCalibrationWidget::StaticClass(), TEXT("FieldCalibrationWidget"));
	CalibrationWidget->SetVisibility(ESlateVisibility::Collapsed);
	CenterInFieldModalOverlay(*ModalLayer, CalibrationWidget);

	// 6. Full-screen HitTestInvisible Transition Overlay
	TransitionOverlay = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("FieldTransitionOverlay"));
	TransitionOverlay->SetBrush(FSlateColorBrush(FLinearColor(1.0f, 0.96f, 0.86f, 0.0f)));
	TransitionOverlay->SetVisibility(ESlateVisibility::Collapsed);
	FillFieldCanvasLayer(*RootCanvas, TransitionOverlay, 100);
}

void UFieldHUDWidget::EnsurePartyRowPoolSize(int32 InNeededCount)
{
	if (!WidgetTree || !PartyStripBox)
	{
		return;
	}

	while (PartyRows.Num() < InNeededCount)
	{
		const int32 RowIndex = PartyRows.Num();
		FFieldPartyStripRowWidgets& Row = PartyRows.AddDefaulted_GetRef();

		Row.RowBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Row.RowBorder->SetBrush(FSlateColorBrush(BattleUIStyle::RowNormalColor()));
		Row.RowBorder->SetPadding(FMargin(10.0f, 6.0f));
		Row.RowBorder->SetVisibility(ESlateVisibility::Collapsed);
		if (UVerticalBoxSlot* RowSlot = PartyStripBox->AddChildToVerticalBox(Row.RowBorder))
		{
			RowSlot->SetPadding(FMargin(0.0f, RowIndex == 0 ? 0.0f : 4.0f, 0.0f, 0.0f));
		}

		Row.RowStack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Row.RowBorder->SetContent(Row.RowStack);

		Row.HeaderBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		if (UVerticalBoxSlot* HeaderSlot = Row.RowStack->AddChildToVerticalBox(Row.HeaderBox))
		{
			HeaderSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 3.0f));
		}

		Row.NameLevelText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Row.NameLevelText->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, true));
		Row.NameLevelText->SetColorAndOpacity(FSlateColor(BattleUIStyle::TextColor()));
		if (UHorizontalBoxSlot* NameSlot = Row.HeaderBox->AddChildToHorizontalBox(Row.NameLevelText))
		{
			NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			NameSlot->SetVerticalAlignment(VAlign_Center);
			NameSlot->SetPadding(FMargin(0.0f, 0.0f, 10.0f, 0.0f));
		}

		Row.SPText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Row.SPText->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, true));
		Row.SPText->SetColorAndOpacity(FSlateColor(BattleUIStyle::SpiritColor()));
		if (UHorizontalBoxSlot* SPSlot = Row.HeaderBox->AddChildToHorizontalBox(Row.SPText))
		{
			SPSlot->SetVerticalAlignment(VAlign_Center);
		}

		Row.MPText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Row.MPText->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, true));
		Row.MPText->SetColorAndOpacity(FSlateColor(BattleUIStyle::MPColor()));
		Row.MPText->SetVisibility(ESlateVisibility::Collapsed);
		if (UHorizontalBoxSlot* MPSlot = Row.HeaderBox->AddChildToHorizontalBox(Row.MPText))
		{
			MPSlot->SetVerticalAlignment(VAlign_Center);
			MPSlot->SetPadding(FMargin(8.0f, 0.0f, 0.0f, 0.0f));
		}

		Row.HPBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Row.RowStack->AddChildToVerticalBox(Row.HPBox);

		Row.HPBarSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Row.HPBarSize->SetWidthOverride(120.0f);
		Row.HPBarSize->SetHeightOverride(7.0f);
		if (UHorizontalBoxSlot* BarSlot = Row.HPBox->AddChildToHorizontalBox(Row.HPBarSize))
		{
			BarSlot->SetVerticalAlignment(VAlign_Center);
			BarSlot->SetPadding(FMargin(0.0f, 0.0f, 8.0f, 0.0f));
		}

		Row.HPBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
		Row.HPBar->SetWidgetStyle(BattleUIStyle::FlatBarStyle(FLinearColor::White));
		Row.HPBar->SetFillColorAndOpacity(BattleUIStyle::PartyColor());
		Row.HPBar->SetPercent(1.0f);
		Row.HPBarSize->SetContent(Row.HPBar);

		Row.HPValueText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Row.HPValueText->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, false));
		Row.HPValueText->SetColorAndOpacity(FSlateColor(BattleUIStyle::MutedTextColor()));
		Row.HPValueText->SetMinDesiredWidth(64.0f);
		if (UHorizontalBoxSlot* HPValSlot = Row.HPBox->AddChildToHorizontalBox(Row.HPValueText))
		{
			HPValSlot->SetVerticalAlignment(VAlign_Center);
		}
	}
}

void UFieldHUDWidget::RefreshZone(const FText& InZoneName)
{
	if (ZoneBannerText)
	{
		ZoneBannerText->SetText(InZoneName);
	}
}

void UFieldHUDWidget::RefreshThreat(EFieldThreatTier InTier, float InNormalizedThreat, bool bInCampaignCleared)
{
	if (bInCampaignCleared)
	{
		CurrentThreatPercent = 0.0f;
		const FLinearColor TriumphColor = BattleUIStyle::PerfectColor();
		if (ThreatMarkerWidget)
		{
			ThreatMarkerWidget->SetMarker(EBattleMarkerShape::Diamond, TriumphColor, 14.0f);
		}
		if (ThreatTierText)
		{
			ThreatTierText->SetText(BattleText::Get(TEXT("Field_Threat_Pacified")));
			ThreatTierText->SetColorAndOpacity(FSlateColor(TriumphColor));
		}
		if (ThreatProgressBar)
		{
			ThreatProgressBar->SetPercent(0.0f);
			ThreatProgressBar->SetFillColorAndOpacity(TriumphColor);
		}
		return;
	}

	CurrentThreatPercent = FMath::Clamp(InNormalizedThreat, 0.0f, 1.0f);

	EBattleMarkerShape MarkerShape = EBattleMarkerShape::Square;
	FLinearColor AccentColor = BattleUIStyle::MutedTextColor();
	ResolveThreatBadgeStyle(InTier, MarkerShape, AccentColor);

	if (ThreatMarkerWidget)
	{
		ThreatMarkerWidget->SetMarker(MarkerShape, AccentColor, 14.0f);
	}
	if (ThreatTierText)
	{
		ThreatTierText->SetText(BattleText::Get(ThreatTierLocalizationKey(InTier)));
		ThreatTierText->SetColorAndOpacity(FSlateColor(AccentColor));
	}
	if (ThreatProgressBar)
	{
		ThreatProgressBar->SetPercent(CurrentThreatPercent);
		ThreatProgressBar->SetFillColorAndOpacity(AccentColor);
	}
}

void UFieldHUDWidget::RefreshPartyStrip(const UAscendantCampaignSubsystem& InSubsystem)
{
	const FCampaignState& State = InSubsystem.GetState();
	const UCampaignDefinition* CampaignDef = InSubsystem.GetCampaignDefinition();

	TArray<FHeroCampaignSpec> HeroSpecs;
	TArray<FBattleItemSpec> UnusedCatalog;
	TArray<FBattleInventorySlot> UnusedStartInv;
	TArray<FEncounterCampaignSpec> UnusedEncounters;
	TArray<FBattleGearSpec> GearCatalog;
	TArray<FBattleArmorySlot> UnusedStartArmory;
	if (CampaignDef)
	{
		CampaignDef->BuildCoreSpecs(HeroSpecs, UnusedCatalog, UnusedStartInv, UnusedEncounters, GearCatalog, UnusedStartArmory);
	}

	EnsurePartyRowPoolSize(State.Party.Num());
	VisiblePartyRowCount = State.Party.Num();

	if (PartyStripBorder)
	{
		PartyStripBorder->SetVisibility(VisiblePartyRowCount > 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	const FText HPLabel = BattleText::Get(TEXT("Label_HP"));
	const FText MPLabel = BattleText::Get(TEXT("Label_MP"));
	const FText SPLabel = BattleText::Get(TEXT("Label_SP"));

	for (int32 Idx = 0; Idx < PartyRows.Num(); ++Idx)
	{
		FFieldPartyStripRowWidgets& Row = PartyRows[Idx];
		if (!Row.RowBorder)
		{
			continue;
		}
		if (Idx >= State.Party.Num())
		{
			Row.RowBorder->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}

		const FHeroProgressState& HeroState = State.Party[Idx];
		int32 MaxHP = FMath::Max(1, HeroState.CurrentHP);
		int32 MaxMP = FMath::Max(0, HeroState.CurrentMP);
		if (HeroSpecs.IsValidIndex(Idx))
		{
			const FCombatantStats EffectiveStats = FBattleProgression::ComputeEffectiveStats(
				HeroSpecs[Idx].BaseStats,
				HeroState.Level,
				HeroState.EquippedGear,
				GearCatalog);
			MaxHP = FMath::Max(1, EffectiveStats.MaxHP);
			MaxMP = FMath::Max(0, EffectiveStats.MaxMP);
		}

		FText HeroName = FText::FromName(HeroState.HeroId);
		if (CampaignDef && CampaignDef->Heroes.IsValidIndex(Idx) && CampaignDef->Heroes[Idx].Hero)
		{
			const UCombatantDefinition* HeroDef = CampaignDef->Heroes[Idx].Hero.Get();
			if (!HeroDef->DisplayName.IsEmpty())
			{
				HeroName = HeroDef->DisplayName;
			}
		}

		Row.RowBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (Row.NameLevelText)
		{
			Row.NameLevelText->SetText(FText::Format(
				FTextFormat::FromString(TEXT("{0}  Lv {1}")),
				{ HeroName, FText::AsNumber(HeroState.Level) }));
		}
		if (Row.SPText)
		{
			Row.SPText->SetText(FText::Format(
				FTextFormat::FromString(TEXT("{0} {1}")),
				{ FText::AsNumber(HeroState.CurrentSpirit), SPLabel }));
		}
		if (Row.MPText)
		{
			if (MaxMP > 0)
			{
				Row.MPText->SetText(FText::Format(
					FTextFormat::FromString(TEXT("{0}/{1} {2}")),
					{ FText::AsNumber(HeroState.CurrentMP), FText::AsNumber(MaxMP), MPLabel }));
				Row.MPText->SetVisibility(ESlateVisibility::HitTestInvisible);
			}
			else
			{
				Row.MPText->SetText(FText::GetEmpty());
				Row.MPText->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
		if (Row.HPBar)
		{
			Row.HPBar->SetPercent(FBattleHudViewModel::Fraction(HeroState.CurrentHP, MaxHP));
		}
		if (Row.HPValueText)
		{
			Row.HPValueText->SetText(FText::Format(
				FTextFormat::FromString(TEXT("{0}/{1} {2}")),
				{ FText::AsNumber(HeroState.CurrentHP), FText::AsNumber(MaxHP), HPLabel }));
		}
	}
}

void UFieldHUDWidget::SetInteractPrompt(const FText& InPrompt, bool bInVisible)
{
	if (!InteractPromptBorder || !InteractPromptText)
	{
		return;
	}

	if (bInVisible && !InPrompt.IsEmpty())
	{
		InteractPromptText->SetText(InPrompt);
		InteractPromptBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else
	{
		InteractPromptText->SetText(FText::GetEmpty());
		InteractPromptBorder->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UFieldHUDWidget::ShowToast(const FText& InMessage, float InDurationSeconds)
{
	if (!ToastBorder || !ToastText)
	{
		return;
	}

	if (InMessage.IsEmpty() || InDurationSeconds <= 0.0f)
	{
		ToastRemainingSeconds = 0.0f;
		ToastBorder->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	ToastText->SetText(InMessage);
	ToastBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
	ToastRemainingSeconds = InDurationSeconds;
}

void UFieldHUDWidget::AdvanceToast(float InDeltaSeconds)
{
	if (ToastRemainingSeconds <= 0.0f)
	{
		return;
	}
	ToastRemainingSeconds = FMath::Max(0.0f, ToastRemainingSeconds - FMath::Max(0.0f, InDeltaSeconds));
	if (ToastRemainingSeconds <= 0.0f && ToastBorder)
	{
		ToastBorder->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UFieldHUDWidget::SetTransitionOverlay(const FLinearColor& InColor, float InAlpha)
{
	TransitionOverlayAlpha = FMath::Clamp(InAlpha, 0.0f, 1.0f);
	if (!TransitionOverlay)
	{
		return;
	}

	if (TransitionOverlayAlpha <= 0.001f)
	{
		TransitionOverlay->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	FLinearColor EffectiveColor = InColor;
	EffectiveColor.A = TransitionOverlayAlpha;
	TransitionOverlay->SetBrushColor(EffectiveColor);
	TransitionOverlay->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UFieldHUDWidget::CollapseModalWidgets()
{
	if (CampWidget)
	{
		CampWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (OptionsWidget)
	{
		OptionsWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (CalibrationWidget)
	{
		CalibrationWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UFieldHUDWidget::ShowCamp(const FBattleCampModel& InModel, const UAscendantCampaignSubsystem& InSubsystem)
{
	if (ModalBackdrop)
	{
		ModalBackdrop->SetVisibility(ESlateVisibility::Visible);
	}
	CollapseModalWidgets();
	if (CampWidget)
	{
		CampWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		CampWidget->ShowCamp(InModel, InSubsystem);
	}
}

void UFieldHUDWidget::ShowOptions(const FBattleOptionsModel& InModel)
{
	if (ModalBackdrop)
	{
		ModalBackdrop->SetVisibility(ESlateVisibility::Visible);
	}
	CollapseModalWidgets();
	if (OptionsWidget)
	{
		OptionsWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		OptionsWidget->ShowModel(InModel);
	}
}

void UFieldHUDWidget::ShowCalibration(double InNowSeconds)
{
	if (ModalBackdrop)
	{
		ModalBackdrop->SetVisibility(ESlateVisibility::Visible);
	}
	CollapseModalWidgets();
	if (CalibrationWidget)
	{
		CalibrationWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		CalibrationWidget->StartCalibration(InNowSeconds);
	}
}

void UFieldHUDWidget::CloseModal()
{
	if (ModalBackdrop)
	{
		ModalBackdrop->SetVisibility(ESlateVisibility::Collapsed);
	}
	CollapseModalWidgets();
}

FText UFieldHUDWidget::GetZoneText() const
{
	return ZoneBannerText ? ZoneBannerText->GetText() : FText::GetEmpty();
}

FText UFieldHUDWidget::GetThreatTierText() const
{
	return ThreatTierText ? ThreatTierText->GetText() : FText::GetEmpty();
}

FText UFieldHUDWidget::GetInteractPromptText() const
{
	return InteractPromptText ? InteractPromptText->GetText() : FText::GetEmpty();
}

bool UFieldHUDWidget::IsInteractPromptVisible() const
{
	return InteractPromptBorder && InteractPromptBorder->GetVisibility() != ESlateVisibility::Collapsed;
}

FText UFieldHUDWidget::GetToastText() const
{
	return ToastText ? ToastText->GetText() : FText::GetEmpty();
}

bool UFieldHUDWidget::IsToastVisible() const
{
	return ToastBorder && ToastBorder->GetVisibility() != ESlateVisibility::Collapsed;
}

FText UFieldHUDWidget::GetPartyMPText(int32 RowIndex) const
{
	return (PartyRows.IsValidIndex(RowIndex) && PartyRows[RowIndex].MPText)
		? PartyRows[RowIndex].MPText->GetText()
		: FText::GetEmpty();
}
