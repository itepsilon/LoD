#include "UI/BattleHUDWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "HAL/PlatformTime.h"
#include "Widgets/Layout/Anchors.h"
#include "Arena/BattleCombatantActor.h"
#include "Battle/BattleDirector.h"
#include "UI/BattleBossBannerWidget.h"
#include "UI/BattleCalibrationWidget.h"
#include "UI/BattleCampModel.h"
#include "UI/BattleCampWidget.h"
#include "UI/BattleChainRingWidget.h"
#include "UI/BattleCombatantStatusWidget.h"
#include "UI/BattleCommandMenuWidget.h"
#include "UI/BattleDialWidget.h"
#include "UI/BattleHudViewModel.h"
#include "UI/BattleOptionsWidget.h"
#include "UI/BattlePopupLayerWidget.h"
#include "UI/BattlePopupQueue.h"
#include "UI/BattleResultsWidget.h"
#include "UI/BattleText.h"
#include "UI/BattleTurnOrderWidget.h"
#include "UI/BattleUIStyle.h"

namespace
{
	void FillCanvasLayer(UCanvasPanel& Canvas, UWidget* LayerWidget, int32 LayerZOrder)
	{
		if (UCanvasPanelSlot* CanvasSlot = Canvas.AddChildToCanvas(LayerWidget))
		{
			CanvasSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
			CanvasSlot->SetOffsets(FMargin(0.0f));
			CanvasSlot->SetZOrder(LayerZOrder);
		}
	}

	void CenterInModalOverlay(UOverlay& ModalOverlay, UWidget* Child)
	{
		if (UOverlaySlot* ModalSlot = ModalOverlay.AddChildToOverlay(Child))
		{
			ModalSlot->SetHorizontalAlignment(HAlign_Center);
			ModalSlot->SetVerticalAlignment(VAlign_Center);
		}
	}
}

bool UBattleHUDWidget::Initialize()
{
	const bool bSuperOk = Super::Initialize();
	if (bSuperOk && !HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) && (!WidgetTree || !WidgetTree->RootWidget))
	{
		NativeOnInitialized();
	}
	return bSuperOk;
}

void UBattleHUDWidget::NativeOnInitialized()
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

	UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = RootCanvas;

	// Full-screen world popup layer
	PopupLayer = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("PopupLayer"));
	PopupLayer->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	FillCanvasLayer(*RootCanvas, PopupLayer, 10);

	PopupLayerWidget = WidgetTree->ConstructWidget<UBattlePopupLayerWidget>(UBattlePopupLayerWidget::StaticClass(), TEXT("PopupLayerWidget"));
	if (UOverlaySlot* PopupSlot = PopupLayer->AddChildToOverlay(PopupLayerWidget))
	{
		PopupSlot->SetHorizontalAlignment(HAlign_Fill);
		PopupSlot->SetVerticalAlignment(VAlign_Fill);
	}

	// Top-center turn order strip
	TurnOrderWidget = WidgetTree->ConstructWidget<UBattleTurnOrderWidget>(UBattleTurnOrderWidget::StaticClass(), TEXT("TurnOrderWidget"));
	if (UCanvasPanelSlot* TurnSlot = RootCanvas->AddChildToCanvas(TurnOrderWidget))
	{
		TurnSlot->SetAnchors(FAnchors(0.5f, 0.0f, 0.5f, 0.0f));
		TurnSlot->SetAlignment(FVector2D(0.5f, 0.0f));
		TurnSlot->SetPosition(FVector2D(0.0f, 20.0f));
		TurnSlot->SetAutoSize(true);
		TurnSlot->SetZOrder(20);
	}

	// Top-center boss banner (collapsed unless an active boss combatant is present)
	BossBannerWidget = WidgetTree->ConstructWidget<UBattleBossBannerWidget>(UBattleBossBannerWidget::StaticClass(), TEXT("BossBannerWidget"));
	BossBannerWidget->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* BossSlot = RootCanvas->AddChildToCanvas(BossBannerWidget))
	{
		BossSlot->SetAnchors(FAnchors(0.5f, 0.0f, 0.5f, 0.0f));
		BossSlot->SetAlignment(FVector2D(0.5f, 0.0f));
		BossSlot->SetPosition(FVector2D(0.0f, 76.0f));
		BossSlot->SetAutoSize(true);
		BossSlot->SetZOrder(22);
	}

	// Top-right enemy status stack
	EnemyStatusBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("EnemyStatusBox"));
	EnemyStatusBox->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* EnemySlot = RootCanvas->AddChildToCanvas(EnemyStatusBox))
	{
		EnemySlot->SetAnchors(FAnchors(1.0f, 0.0f, 1.0f, 0.0f));
		EnemySlot->SetAlignment(FVector2D(1.0f, 0.0f));
		EnemySlot->SetPosition(FVector2D(-28.0f, 24.0f));
		EnemySlot->SetAutoSize(true);
		EnemySlot->SetZOrder(20);
	}

	// Bottom-left party status stack
	PartyStatusBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PartyStatusBox"));
	PartyStatusBox->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* PartySlot = RootCanvas->AddChildToCanvas(PartyStatusBox))
	{
		PartySlot->SetAnchors(FAnchors(0.0f, 1.0f, 0.0f, 1.0f));
		PartySlot->SetAlignment(FVector2D(0.0f, 1.0f));
		PartySlot->SetPosition(FVector2D(28.0f, -28.0f));
		PartySlot->SetAutoSize(true);
		PartySlot->SetZOrder(20);
	}

	PartyRows.Reserve(MaxCombatantsPerSide);
	EnemyRows.Reserve(MaxCombatantsPerSide);
	for (int32 Index = 0; Index < MaxCombatantsPerSide; ++Index)
	{
		UBattleCombatantStatusWidget* PartyCard = WidgetTree->ConstructWidget<UBattleCombatantStatusWidget>(UBattleCombatantStatusWidget::StaticClass());
		PartyCard->SetVisibility(ESlateVisibility::Collapsed);
		if (UVerticalBoxSlot* CardSlot = PartyStatusBox->AddChildToVerticalBox(PartyCard))
		{
			CardSlot->SetPadding(FMargin(0.0f, 4.0f));
		}
		PartyRows.Add(PartyCard);

		UBattleCombatantStatusWidget* EnemyCard = WidgetTree->ConstructWidget<UBattleCombatantStatusWidget>(UBattleCombatantStatusWidget::StaticClass());
		EnemyCard->SetVisibility(ESlateVisibility::Collapsed);
		if (UVerticalBoxSlot* CardSlot = EnemyStatusBox->AddChildToVerticalBox(EnemyCard))
		{
			CardSlot->SetPadding(FMargin(0.0f, 4.0f));
		}
		EnemyRows.Add(EnemyCard);
	}

	// Bottom-right command menu
	CommandMenu = WidgetTree->ConstructWidget<UBattleCommandMenuWidget>(UBattleCommandMenuWidget::StaticClass(), TEXT("CommandMenu"));
	if (UCanvasPanelSlot* MenuSlot = RootCanvas->AddChildToCanvas(CommandMenu))
	{
		MenuSlot->SetAnchors(FAnchors(1.0f, 1.0f, 1.0f, 1.0f));
		MenuSlot->SetAlignment(FVector2D(1.0f, 1.0f));
		MenuSlot->SetPosition(FVector2D(-36.0f, -36.0f));
		MenuSlot->SetSize(FVector2D(280.0f, 0.0f));
		MenuSlot->SetAutoSize(true);
		MenuSlot->SetZOrder(30);
	}

	// Strike prompt layer (ring / dial)
	PromptLayer = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("PromptLayer"));
	PromptLayer->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	FillCanvasLayer(*RootCanvas, PromptLayer, 40);

	ChainRingWidget = WidgetTree->ConstructWidget<UBattleChainRingWidget>(UBattleChainRingWidget::StaticClass(), TEXT("ChainRingWidget"));
	ChainRingWidget->SetVisibility(ESlateVisibility::Collapsed);
	if (UOverlaySlot* RingSlot = PromptLayer->AddChildToOverlay(ChainRingWidget))
	{
		RingSlot->SetHorizontalAlignment(HAlign_Center);
		RingSlot->SetVerticalAlignment(VAlign_Center);
		RingSlot->SetPadding(FMargin(0.0f, 120.0f, 0.0f, 0.0f));
	}

	DialWidget = WidgetTree->ConstructWidget<UBattleDialWidget>(UBattleDialWidget::StaticClass(), TEXT("DialWidget"));
	DialWidget->SetVisibility(ESlateVisibility::Collapsed);
	if (UOverlaySlot* DialSlot = PromptLayer->AddChildToOverlay(DialWidget))
	{
		DialSlot->SetHorizontalAlignment(HAlign_Center);
		DialSlot->SetVerticalAlignment(VAlign_Center);
		DialSlot->SetPadding(FMargin(0.0f, 120.0f, 0.0f, 0.0f));
	}

	// Cinematic letterbox layer (ZOrder 45: above battle HUD & prompts, below modal dialogs)
	LetterboxLayer = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("LetterboxLayer"));
	LetterboxLayer->SetVisibility(ESlateVisibility::Collapsed);
	FillCanvasLayer(*RootCanvas, LetterboxLayer, 45);

	const FLinearColor LetterboxColor(0.0f, 0.0f, 0.0f, 0.96f);
	LetterboxTopBar = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("LetterboxTopBar"));
	LetterboxTopBar->SetBrush(FSlateColorBrush(LetterboxColor));
	LetterboxTopBar->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* TopSlot = LetterboxLayer->AddChildToCanvas(LetterboxTopBar))
	{
		TopSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 0.0f));
		TopSlot->SetAlignment(FVector2D(0.0f, 0.0f));
		TopSlot->SetOffsets(FMargin(0.0f, 0.0f, 0.0f, 96.0f));
	}

	LetterboxBottomBar = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("LetterboxBottomBar"));
	LetterboxBottomBar->SetBrush(FSlateColorBrush(LetterboxColor));
	LetterboxBottomBar->SetPadding(FMargin(36.0f, 0.0f));
	LetterboxBottomBar->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* BottomSlot = LetterboxLayer->AddChildToCanvas(LetterboxBottomBar))
	{
		BottomSlot->SetAnchors(FAnchors(0.0f, 1.0f, 1.0f, 1.0f));
		BottomSlot->SetAlignment(FVector2D(0.0f, 1.0f));
		BottomSlot->SetOffsets(FMargin(0.0f, 0.0f, 0.0f, 96.0f));
	}

	LetterboxSkipHintText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("LetterboxSkipHintText"));
	LetterboxSkipHintText->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, false));
	LetterboxSkipHintText->SetColorAndOpacity(FSlateColor(BattleUIStyle::MutedTextColor()));
	LetterboxSkipHintText->SetJustification(ETextJustify::Right);
	LetterboxSkipHintText->SetText(BattleText::Get(TEXT("Hint_SkipCinematic")));
	LetterboxBottomBar->SetContent(LetterboxSkipHintText);
	if (UBorderSlot* HintSlot = Cast<UBorderSlot>(LetterboxSkipHintText->Slot))
	{
		HintSlot->SetHorizontalAlignment(HAlign_Right);
		HintSlot->SetVerticalAlignment(VAlign_Center);
	}

	// Topmost modal layer (results / options / calibration)
	ModalLayer = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("ModalLayer"));
	ModalLayer->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	FillCanvasLayer(*RootCanvas, ModalLayer, 50);

	ModalBackdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ModalBackdrop"));
	ModalBackdrop->SetBrush(FSlateColorBrush(BattleUIStyle::ModalBackdropColor()));
	ModalBackdrop->SetVisibility(ESlateVisibility::Collapsed);
	if (UOverlaySlot* BackdropSlot = ModalLayer->AddChildToOverlay(ModalBackdrop))
	{
		BackdropSlot->SetHorizontalAlignment(HAlign_Fill);
		BackdropSlot->SetVerticalAlignment(VAlign_Fill);
	}

	OptionsWidget = WidgetTree->ConstructWidget<UBattleOptionsWidget>(UBattleOptionsWidget::StaticClass(), TEXT("OptionsWidget"));
	OptionsWidget->SetVisibility(ESlateVisibility::Collapsed);
	CenterInModalOverlay(*ModalLayer, OptionsWidget);

	CalibrationWidget = WidgetTree->ConstructWidget<UBattleCalibrationWidget>(UBattleCalibrationWidget::StaticClass(), TEXT("CalibrationWidget"));
	CalibrationWidget->SetVisibility(ESlateVisibility::Collapsed);
	CenterInModalOverlay(*ModalLayer, CalibrationWidget);

	ResultsWidget = WidgetTree->ConstructWidget<UBattleResultsWidget>(UBattleResultsWidget::StaticClass(), TEXT("ResultsWidget"));
	ResultsWidget->SetVisibility(ESlateVisibility::Collapsed);
	CenterInModalOverlay(*ModalLayer, ResultsWidget);

	CampWidget = WidgetTree->ConstructWidget<UBattleCampWidget>(UBattleCampWidget::StaticClass(), TEXT("CampWidget"));
	CampWidget->SetVisibility(ESlateVisibility::Collapsed);
	CenterInModalOverlay(*ModalLayer, CampWidget);

	// Full-screen HitTestInvisible arrival transition overlay (topmost on RootCanvas)
	TransitionOverlay = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BattleTransitionOverlay"));
	TransitionOverlay->SetBrush(FSlateColorBrush(FLinearColor(1.0f, 0.96f, 0.86f, 0.0f)));
	TransitionOverlay->SetVisibility(ESlateVisibility::Collapsed);
	FillCanvasLayer(*RootCanvas, TransitionOverlay, 100);
}

void UBattleHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	UpdateStrikePrompts();
	AdvanceArrivalFade(InDeltaTime);

	if (CalibrationWidget && CalibrationWidget->GetVisibility() != ESlateVisibility::Collapsed)
	{
		const ABattleDirector* ActiveDirector = BoundDirector.Get();
		const double NowSeconds = ActiveDirector ? ActiveDirector->GetNow() : FPlatformTime::Seconds();
		CalibrationWidget->SetClock(NowSeconds);
	}
}

void UBattleHUDWidget::NativeDestruct()
{
	UnbindDirector();
	Super::NativeDestruct();
}

void UBattleHUDWidget::BindDirector(ABattleDirector* InDirector)
{
	if (BoundDirector.Get() == InDirector)
	{
		if (InDirector)
		{
			const bool bUseLive = (InDirector->GetFlowState() == EBattleFlowState::AwaitingCommand);
			if (LastKnownMP.IsEmpty())
			{
				SyncInitialMP(bUseLive);
			}
			if (!bBossPresentationSynced)
			{
				SyncInitialBossPresentation(bUseLive);
			}
		}
		RefreshAll();
		UpdateStrikePrompts();
		return;
	}

	UnbindDirector();
	if (!InDirector)
	{
		UpdateStrikePrompts();
		return;
	}

	BoundDirector = InDirector;
	PresentEventHandle = InDirector->OnPresentEvent.AddUObject(this, &UBattleHUDWidget::HandlePresentEvent);
	FlowStateHandle = InDirector->OnFlowStateChanged.AddUObject(this, &UBattleHUDWidget::HandleFlowStateChanged);
	CinematicStateHandle = InDirector->OnCinematicStateChanged.AddUObject(this, &UBattleHUDWidget::SetCinematicMode);
	const bool bUseLive = (InDirector->GetFlowState() == EBattleFlowState::AwaitingCommand);
	if (LastKnownMP.IsEmpty())
	{
		SyncInitialMP(bUseLive);
	}
	if (!bBossPresentationSynced)
	{
		SyncInitialBossPresentation(bUseLive);
	}
	SetCinematicMode(InDirector->IsCinematicActive());
	RefreshAll();
	UpdateStrikePrompts();
}

void UBattleHUDWidget::UnbindDirector()
{
	if (BoundDirector.IsValid())
	{
		if (PresentEventHandle.IsValid())
		{
			BoundDirector->OnPresentEvent.Remove(PresentEventHandle);
		}
		if (FlowStateHandle.IsValid())
		{
			BoundDirector->OnFlowStateChanged.Remove(FlowStateHandle);
		}
		if (CinematicStateHandle.IsValid())
		{
			BoundDirector->OnCinematicStateChanged.Remove(CinematicStateHandle);
		}
	}
	PresentEventHandle.Reset();
	FlowStateHandle.Reset();
	CinematicStateHandle.Reset();
	BoundDirector.Reset();
	CurrentDialHits = 0;
	CurrentDialMaxPresses = 0;
	LastKnownMP.Reset();
	PresentedBossIndex = INDEX_NONE;
	PresentedBossPhase = 1;
	PresentedBossElement = EBattleElement::None;
	PresentedBossHP = 0;
	PresentedBossMaxHP = 1;
	bPresentedBossWindup = false;
	bBossPresentationSynced = false;
	RefreshBossBannerPresentation();
	SetCinematicMode(false);
}

void UBattleHUDWidget::SyncInitialMP(bool bUseLiveMP)
{
	LastKnownMP.Reset();
	const ABattleDirector* ActiveDirector = BoundDirector.Get();
	if (!ActiveDirector)
	{
		return;
	}

	const FBattleSimulation& Sim = ActiveDirector->GetSimulation();
	if (Sim.GetPhase() == EBattlePhase::NotStarted)
	{
		return;
	}

	const int32 NumCombatants = Sim.NumCombatants();
	LastKnownMP.Reserve(NumCombatants);
	for (int32 Index = 0; Index < NumCombatants; ++Index)
	{
		const FCombatantState& Combatant = Sim.GetCombatant(Index);
		int32 TrackedMP = 0;
		if (Combatant.Setup.Side == EBattleSide::Party)
		{
			TrackedMP = bUseLiveMP
				? Combatant.MP
				: (Combatant.Setup.InitialMP != INDEX_NONE ? Combatant.Setup.InitialMP : Combatant.Setup.Stats.MaxMP);
		}
		LastKnownMP.Add(TrackedMP);
	}
}

void UBattleHUDWidget::SyncInitialBossPresentation(bool bUseLiveState)
{
	PresentedBossIndex = INDEX_NONE;
	PresentedBossPhase = 1;
	PresentedBossElement = EBattleElement::None;
	PresentedBossHP = 0;
	PresentedBossMaxHP = 1;
	bPresentedBossWindup = false;
	bBossPresentationSynced = false;

	const ABattleDirector* ActiveDirector = BoundDirector.Get();
	if (!ActiveDirector)
	{
		RefreshBossBannerPresentation();
		return;
	}

	const FBattleSimulation& Sim = ActiveDirector->GetSimulation();
	if (Sim.GetPhase() == EBattlePhase::NotStarted)
	{
		RefreshBossBannerPresentation();
		return;
	}

	bBossPresentationSynced = true;
	for (int32 Index = 0; Index < Sim.NumCombatants(); ++Index)
	{
		const FCombatantState& Combatant = Sim.GetCombatant(Index);
		if (Combatant.Setup.Side == EBattleSide::Enemy && Combatant.Setup.IsBoss())
		{
			PresentedBossIndex = Index;
			PresentedBossMaxHP = FMath::Max(1, Combatant.Setup.Stats.MaxHP);
			if (bUseLiveState)
			{
				PresentedBossPhase = Combatant.BossPhaseIndex + 1;
				PresentedBossElement = Combatant.GetActiveElement();
				PresentedBossHP = FMath::Clamp(Combatant.HP, 0, PresentedBossMaxHP);
				bPresentedBossWindup = Combatant.bJudgmentCharged;
			}
			else
			{
				PresentedBossPhase = 1;
				PresentedBossElement = Combatant.Setup.BossPhases.IsValidIndex(0)
					? Combatant.Setup.BossPhases[0].Element
					: Combatant.Setup.Element;
				PresentedBossHP = PresentedBossMaxHP;
				bPresentedBossWindup = false;
			}
			break;
		}
	}

	RefreshBossBannerPresentation();
}

void UBattleHUDWidget::RefreshBossBannerPresentation()
{
	if (!BossBannerWidget)
	{
		return;
	}

	if (bCinematicModeActive || PresentedBossIndex == INDEX_NONE)
	{
		BossBannerWidget->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	BossBannerWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
	BossBannerWidget->RefreshBossBanner(
		ResolveCombatantName(PresentedBossIndex),
		PresentedBossPhase,
		PresentedBossElement,
		PresentedBossHP,
		PresentedBossMaxHP,
		bPresentedBossWindup);
}

void UBattleHUDWidget::HandlePresentEvent(const FBattleEvent& Event, bool bLive)
{
	(void)bLive;
	switch (Event.Type)
	{
	case EBattleEventType::BattleStarted:
		SyncInitialMP(false);
		SyncInitialBossPresentation(false);
		break;

	case EBattleEventType::DamageDealt:
		if (PresentedBossIndex != INDEX_NONE && Event.Target == PresentedBossIndex)
		{
			PresentedBossHP = FMath::Max(0, PresentedBossHP - Event.Amount);
		}
		break;

	case EBattleEventType::Healed:
	{
		const int32 Recipient = (Event.Target != INDEX_NONE) ? Event.Target : Event.Source;
		if (PresentedBossIndex != INDEX_NONE && Recipient == PresentedBossIndex)
		{
			PresentedBossHP = FMath::Clamp(PresentedBossHP + Event.Amount, 0, PresentedBossMaxHP);
		}
		break;
	}

	case EBattleEventType::CombatantDefeated:
		if (PresentedBossIndex != INDEX_NONE && Event.Target == PresentedBossIndex)
		{
			PresentedBossHP = 0;
			bPresentedBossWindup = false;
		}
		break;

	case EBattleEventType::BossPhaseShifted:
		if (Event.Source != INDEX_NONE && (PresentedBossIndex == INDEX_NONE || Event.Source == PresentedBossIndex))
		{
			PresentedBossIndex = Event.Source;
			PresentedBossPhase = FMath::Max(1, Event.Amount);
			PresentedBossElement = Event.Element;
			bPresentedBossWindup = false;
		}
		break;

	case EBattleEventType::BossJudgmentWindup:
		if (PresentedBossIndex != INDEX_NONE && Event.Source == PresentedBossIndex)
		{
			bPresentedBossWindup = true;
		}
		break;

	case EBattleEventType::BossJudgmentUnleashed:
		if (PresentedBossIndex != INDEX_NONE && Event.Source == PresentedBossIndex)
		{
			bPresentedBossWindup = false;
		}
		break;

	default:
		break;
	}

	SpawnPopupForEvent(Event);
	RefreshAll();
	UpdateStrikePrompts();
}

void UBattleHUDWidget::HandleFlowStateChanged(EBattleFlowState NewState)
{
	if (NewState != EBattleFlowState::AwaitingCommand)
	{
		HideCommandMenu();
	}
	RefreshAll();
	UpdateStrikePrompts();
}

void UBattleHUDWidget::UpdateStrikePrompts()
{
	const ABattleDirector* ActiveDirector = BoundDirector.Get();
	if (!ActiveDirector || ActiveDirector->GetFlowState() != EBattleFlowState::Striking)
	{
		if (ChainRingWidget)
		{
			ChainRingWidget->SetState(nullptr, 0.0);
			ChainRingWidget->SetVisibility(ESlateVisibility::Collapsed);
		}
		if (DialWidget)
		{
			DialWidget->SetState(nullptr, 0.0);
			DialWidget->SetVisibility(ESlateVisibility::Collapsed);
		}
		return;
	}

	const FBattleSimulation& Sim = ActiveDirector->GetSimulation();
	const double DisplayTime = ActiveDirector->GetFlow().GetStrikeElapsed(ActiveDirector->GetNow());

	if (Sim.GetPhase() == EBattlePhase::ChainStrike && Sim.GetActiveChainRun() != nullptr)
	{
		if (ChainRingWidget)
		{
			ChainRingWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
			ChainRingWidget->SetState(Sim.GetActiveChainRun(), DisplayTime);
		}
		if (DialWidget)
		{
			DialWidget->SetState(nullptr, 0.0);
			DialWidget->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	else if (Sim.GetPhase() == EBattlePhase::AscendedStrike && Sim.GetActiveDialRun() != nullptr)
	{
		if (DialWidget)
		{
			DialWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
			DialWidget->SetState(Sim.GetActiveDialRun(), DisplayTime);
		}
		if (ChainRingWidget)
		{
			ChainRingWidget->SetState(nullptr, 0.0);
			ChainRingWidget->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	else
	{
		if (ChainRingWidget)
		{
			ChainRingWidget->SetState(nullptr, 0.0);
			ChainRingWidget->SetVisibility(ESlateVisibility::Collapsed);
		}
		if (DialWidget)
		{
			DialWidget->SetState(nullptr, 0.0);
			DialWidget->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}

FVector UBattleHUDWidget::CombatantFocusLocation(int32 CombatantIndex, double ZOffset) const
{
	if (const ABattleDirector* ActiveDirector = BoundDirector.Get())
	{
		if (const ABattleCombatantActor* Actor = ActiveDirector->GetCombatantActor(CombatantIndex))
		{
			return Actor->GetFocusLocation() + FVector(0.0, 0.0, ZOffset);
		}
	}
	return FVector(0.0, 0.0, ZOffset);
}

void UBattleHUDWidget::SpawnPopupForEvent(const FBattleEvent& Event)
{
	if (!PopupLayerWidget)
	{
		return;
	}

	switch (Event.Type)
	{
	case EBattleEventType::AscendedStrikeBegan:
		CurrentDialHits = 0;
		CurrentDialMaxPresses = Event.Amount;
		break;

	case EBattleEventType::BeatJudged:
	{
		const FVector Loc = CombatantFocusLocation(Event.Target, 44.0);
		if (Event.BeatResult == EBeatResult::Perfect)
		{
			PopupLayerWidget->AddPopup(BattleText::Get(TEXT("Result_Perfect")), Loc, EBattlePopupStyle::Perfect);
		}
		else if (Event.BeatResult == EBeatResult::Good)
		{
			PopupLayerWidget->AddPopup(BattleText::Get(TEXT("Result_Good")), Loc, EBattlePopupStyle::Good);
		}
		else if (Event.bFlag)
		{
			PopupLayerWidget->AddPopup(BattleText::Get(TEXT("Result_Counter")), Loc, EBattlePopupStyle::Counter);
		}
		else
		{
			PopupLayerWidget->AddPopup(BattleText::Get(TEXT("Result_Miss")), Loc, EBattlePopupStyle::Miss);
		}
		break;
	}

	case EBattleEventType::DialJudged:
	{
		const FVector Loc = CombatantFocusLocation(Event.Target, 44.0);
		if (Event.bFlag)
		{
			++CurrentDialHits;
			int32 MaxPresses = CurrentDialMaxPresses;
			if (MaxPresses <= 0)
			{
				if (const ABattleDirector* ActiveDirector = BoundDirector.Get())
				{
					const FBattleSimulation& Sim = ActiveDirector->GetSimulation();
					if (Event.Source >= 0 && Event.Source < Sim.NumCombatants())
					{
						MaxPresses = Sim.GetCombatant(Event.Source).Setup.AscendedStrike.MaxPresses;
					}
				}
			}
			const FText HitText = BattleText::Format(
				TEXT("Label_DialHits"),
				{ FText::AsNumber(CurrentDialHits), FText::AsNumber(MaxPresses) });
			PopupLayerWidget->AddPopup(HitText, Loc, EBattlePopupStyle::DialHit);
		}
		else
		{
			PopupLayerWidget->AddPopup(BattleText::Get(TEXT("Result_Miss")), Loc, EBattlePopupStyle::Miss);
		}
		break;
	}

	case EBattleEventType::DamageDealt:
	{
		const FVector Loc = CombatantFocusLocation(Event.Target, 0.0);
		switch (Event.Affinity)
		{
		case EAffinityResult::Weak:
			PopupLayerWidget->AddPopup(
				BattleText::Format(TEXT("Result_Weak"), { FText::AsNumber(Event.Amount) }),
				Loc,
				EBattlePopupStyle::Weak);
			break;
		case EAffinityResult::Resist:
			PopupLayerWidget->AddPopup(
				BattleText::Format(TEXT("Result_Resist"), { FText::AsNumber(Event.Amount) }),
				Loc,
				EBattlePopupStyle::Resist);
			break;
		case EAffinityResult::Neutral:
		default:
			PopupLayerWidget->AddPopup(
				FText::AsNumber(Event.Amount),
				Loc,
				EBattlePopupStyle::Damage);
			break;
		}
		break;
	}

	case EBattleEventType::SpellCast:
	{
		if (const ABattleDirector* ActiveDirector = BoundDirector.Get())
		{
			const FBattleSimulation& Sim = ActiveDirector->GetSimulation();
			if (Event.Source >= 0 && Event.Source < Sim.NumCombatants())
			{
				const FCombatantState& Caster = Sim.GetCombatant(Event.Source);
				if (Caster.Setup.Spells.IsValidIndex(Event.Index))
				{
					const FName SpellId = Caster.Setup.Spells[Event.Index].Id;
					const FText SpellName = ActiveDirector->GetSpellDisplayName(SpellId);
					if (!SpellName.IsEmpty())
					{
						PopupLayerWidget->AddPopup(
							SpellName,
							CombatantFocusLocation(Event.Source, 52.0),
							EBattlePopupStyle::Status);
					}
				}
			}
		}
		break;
	}

	case EBattleEventType::StatusApplied:
	{
		const FText StatusName = FBattleHudViewModel::StatusDisplayName(static_cast<EBattleStatus>(Event.Index));
		if (!StatusName.IsEmpty())
		{
			PopupLayerWidget->AddPopup(
				StatusName,
				CombatantFocusLocation(Event.Target, 36.0),
				EBattlePopupStyle::Status);
		}
		break;
	}

	case EBattleEventType::StatusResisted:
	{
		const EBattleStatus ResistedStatus = static_cast<EBattleStatus>(Event.Index);
		const FText PlainName = FBattleHudViewModel::StatusPlainName(ResistedStatus);
		if (!PlainName.IsEmpty())
		{
			PopupLayerWidget->AddPopup(
				BattleText::Format(TEXT("Popup_StatusImmune"), { PlainName }),
				CombatantFocusLocation(Event.Target, 36.0),
				EBattlePopupStyle::Resist);
		}
		break;
	}

	case EBattleEventType::MPChanged:
	{
		if (Event.Source < 0)
		{
			break;
		}
		if (!LastKnownMP.IsValidIndex(Event.Source))
		{
			SyncInitialMP(false);
		}
		if (LastKnownMP.IsValidIndex(Event.Source))
		{
			const int32 PrevMP = LastKnownMP[Event.Source];
			const int32 Delta = Event.Amount - PrevMP;
			LastKnownMP[Event.Source] = Event.Amount;
			if (Delta > 0)
			{
				PopupLayerWidget->AddPopup(
					BattleText::Format(TEXT("Result_RestoreMP"), { FText::AsNumber(Delta) }),
					CombatantFocusLocation(Event.Source, 24.0),
					EBattlePopupStyle::Heal);
			}
		}
		break;
	}

	case EBattleEventType::Healed:
	{
		const int32 Recipient = (Event.Target != INDEX_NONE) ? Event.Target : Event.Source;
		PopupLayerWidget->AddPopup(
			BattleText::Format(TEXT("Result_Heal"), { FText::AsNumber(Event.Amount) }),
			CombatantFocusLocation(Recipient, 16.0),
			EBattlePopupStyle::Heal);
		break;
	}

	case EBattleEventType::Revived:
	{
		const int32 Recipient = (Event.Target != INDEX_NONE) ? Event.Target : Event.Source;
		PopupLayerWidget->AddPopup(
			BattleText::Format(TEXT("Popup_Revived"), { FText::AsNumber(Event.Amount) }),
			CombatantFocusLocation(Recipient, 24.0),
			EBattlePopupStyle::Heal);
		break;
	}

	case EBattleEventType::MasteryLevelUp:
		PopupLayerWidget->AddPopup(
			BattleText::Format(TEXT("Label_MasteryUp"), { FText::AsNumber(Event.Amount) }),
			CombatantFocusLocation(Event.Source, 52.0),
			EBattlePopupStyle::Mastery);
		break;

	case EBattleEventType::EnemyBuffed:
		PopupLayerWidget->AddPopup(
			BattleText::Get(TEXT("Label_PowerUp")),
			CombatantFocusLocation(Event.Source, 38.0),
			EBattlePopupStyle::PowerUp);
		break;

	case EBattleEventType::BossPhaseShifted:
		PopupLayerWidget->AddPopup(
			BattleText::Format(
				TEXT("Popup_BossPhaseShift"),
				{ FBattleHudViewModel::RomanNumeral(Event.Amount), FBattleHudViewModel::ElementDisplayName(Event.Element) }),
			CombatantFocusLocation(Event.Source, 56.0),
			EBattlePopupStyle::Weak);
		break;

	case EBattleEventType::BossJudgmentWindup:
		PopupLayerWidget->AddPopup(
			BattleText::Get(TEXT("Popup_BossWindup")),
			CombatantFocusLocation(Event.Source, 56.0),
			EBattlePopupStyle::Weak);
		break;

	case EBattleEventType::BossJudgmentUnleashed:
		PopupLayerWidget->AddPopup(
			BattleText::Get(TEXT("Popup_BossJudgment")),
			CombatantFocusLocation(Event.Source, 56.0),
			EBattlePopupStyle::Weak);
		break;

	default:
		break;
	}
}

FText UBattleHUDWidget::ResolveCombatantName(int32 CombatantIndex) const
{
	if (const ABattleDirector* ActiveDirector = BoundDirector.Get())
	{
		return ActiveDirector->GetCombatantName(CombatantIndex);
	}
	return FText::AsNumber(CombatantIndex);
}

void UBattleHUDWidget::ShowCommandMenu(const FBattleCommandMenuModel& Model)
{
	if (!CommandMenu)
	{
		return;
	}
	CommandMenu->ShowModel(
		Model,
		[this](int32 CombatantIndex)
		{
			return ResolveCombatantName(CombatantIndex);
		},
		[this](FName ItemId)
		{
			if (const ABattleDirector* ActiveDirector = BoundDirector.Get())
			{
				return ActiveDirector->GetItemDisplayName(ItemId);
			}
			return FText::FromName(ItemId);
		},
		[this](FName SpellId)
		{
			if (const ABattleDirector* ActiveDirector = BoundDirector.Get())
			{
				return ActiveDirector->GetSpellDisplayName(SpellId);
			}
			return FText::FromName(SpellId);
		});
}

void UBattleHUDWidget::HideCommandMenu()
{
	if (CommandMenu)
	{
		CommandMenu->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UBattleHUDWidget::CollapseModalWidgets()
{
	if (OptionsWidget)
	{
		OptionsWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (CalibrationWidget)
	{
		CalibrationWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (ResultsWidget)
	{
		ResultsWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (CampWidget)
	{
		CampWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UBattleHUDWidget::ShowResults(bool bVictory, int32 TotalXP)
{
	if (ModalBackdrop)
	{
		ModalBackdrop->SetVisibility(ESlateVisibility::Visible);
	}
	CollapseModalWidgets();
	if (ResultsWidget)
	{
		ResultsWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		if (bVictory)
		{
			ResultsWidget->ShowVictory(TotalXP);
		}
		else
		{
			ResultsWidget->ShowDefeat();
		}
	}
}

void UBattleHUDWidget::ShowCampaignResults(
	bool bVictory,
	const FVictorySummary& InSummary,
	const UCampaignDefinition* InCampaignDef,
	bool bInHasNextEncounter,
	int32 InSelectedButton,
	bool bInReturnToField)
{
	if (ModalBackdrop)
	{
		ModalBackdrop->SetVisibility(ESlateVisibility::Visible);
	}
	CollapseModalWidgets();
	if (ResultsWidget)
	{
		ResultsWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		if (bVictory)
		{
			ResultsWidget->ShowCampaignVictory(InSummary, InCampaignDef, bInHasNextEncounter, InSelectedButton, bInReturnToField);
		}
		else
		{
			ResultsWidget->ShowCampaignDefeat(InSelectedButton, bInReturnToField);
		}
	}
}

void UBattleHUDWidget::ShowOptions(const FBattleOptionsModel& Model, bool bInFieldEncounter)
{
	if (ModalBackdrop)
	{
		ModalBackdrop->SetVisibility(ESlateVisibility::Visible);
	}
	CollapseModalWidgets();
	if (OptionsWidget)
	{
		OptionsWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		OptionsWidget->ShowModel(Model, bInFieldEncounter);
	}
}

void UBattleHUDWidget::ShowCalibration(double NowSeconds)
{
	if (ModalBackdrop)
	{
		ModalBackdrop->SetVisibility(ESlateVisibility::Visible);
	}
	CollapseModalWidgets();
	if (CalibrationWidget)
	{
		CalibrationWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		CalibrationWidget->StartCalibration(NowSeconds);
	}
}

void UBattleHUDWidget::ShowCamp(const FBattleCampModel& Model, const UAscendantCampaignSubsystem& Subsystem)
{
	if (ModalBackdrop)
	{
		ModalBackdrop->SetVisibility(ESlateVisibility::Visible);
	}
	CollapseModalWidgets();
	if (CampWidget)
	{
		CampWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		CampWidget->ShowCamp(Model, Subsystem);
	}
}

void UBattleHUDWidget::HideCamp()
{
	if (CampWidget)
	{
		CampWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
	const bool bAnyOtherVisible =
		(OptionsWidget && OptionsWidget->GetVisibility() != ESlateVisibility::Collapsed)
		|| (CalibrationWidget && CalibrationWidget->GetVisibility() != ESlateVisibility::Collapsed)
		|| (ResultsWidget && ResultsWidget->GetVisibility() != ESlateVisibility::Collapsed);
	if (!bAnyOtherVisible && ModalBackdrop)
	{
		ModalBackdrop->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UBattleHUDWidget::CloseModal()
{
	if (ModalBackdrop)
	{
		ModalBackdrop->SetVisibility(ESlateVisibility::Collapsed);
	}
	CollapseModalWidgets();
}

void UBattleHUDWidget::SetCinematicMode(bool bInActive)
{
	bCinematicModeActive = bInActive;
	if (LetterboxLayer)
	{
		LetterboxLayer->SetVisibility(bInActive ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (TurnOrderWidget)
	{
		TurnOrderWidget->SetVisibility(bInActive ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (BossBannerWidget && bInActive)
	{
		BossBannerWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (PartyStatusBox)
	{
		PartyStatusBox->SetVisibility(bInActive ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (EnemyStatusBox)
	{
		EnemyStatusBox->SetVisibility(bInActive ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (PopupLayer)
	{
		PopupLayer->SetVisibility(bInActive ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	}
	if (bInActive)
	{
		HideCommandMenu();
	}
	else
	{
		RefreshAll();
	}
}

void UBattleHUDWidget::ApplyTransitionOverlayVisual()
{
	if (!TransitionOverlay)
	{
		return;
	}

	if (TransitionOverlayAlpha <= 0.001f)
	{
		TransitionOverlayAlpha = 0.0f;
		ArrivalFadeDurationSeconds = 0.0f;
		ArrivalFadeRemainingSeconds = 0.0f;
		TransitionOverlay->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	FLinearColor EffectiveColor = TransitionOverlayColor;
	EffectiveColor.A = TransitionOverlayAlpha;
	TransitionOverlay->SetBrushColor(EffectiveColor);
	TransitionOverlay->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UBattleHUDWidget::StartArrivalFadeIn(float DurationSeconds)
{
	const FLinearColor GoldenWhite(1.0f, 0.96f, 0.86f, 1.0f);
	if (DurationSeconds <= 0.0f)
	{
		SetTransitionOverlay(GoldenWhite, 0.0f);
		return;
	}

	SetTransitionOverlay(GoldenWhite, 1.0f);
	ArrivalFadeDurationSeconds = DurationSeconds;
	ArrivalFadeRemainingSeconds = DurationSeconds;
}

void UBattleHUDWidget::SetTransitionOverlay(const FLinearColor& InColor, float InAlpha)
{
	ArrivalFadeDurationSeconds = 0.0f;
	ArrivalFadeRemainingSeconds = 0.0f;
	TransitionOverlayColor = InColor;
	TransitionOverlayAlpha = FMath::Clamp(InAlpha, 0.0f, 1.0f);
	ApplyTransitionOverlayVisual();
}

void UBattleHUDWidget::AdvanceArrivalFade(float InDeltaTime)
{
	if (ArrivalFadeRemainingSeconds <= 0.0f)
	{
		return;
	}

	ArrivalFadeRemainingSeconds = FMath::Max(0.0f, ArrivalFadeRemainingSeconds - FMath::Max(0.0f, InDeltaTime));
	TransitionOverlayAlpha = (ArrivalFadeDurationSeconds > 0.0f)
		? FMath::Clamp(ArrivalFadeRemainingSeconds / ArrivalFadeDurationSeconds, 0.0f, 1.0f)
		: 0.0f;
	ApplyTransitionOverlayVisual();
}

void UBattleHUDWidget::RefreshAll()
{
	const ABattleDirector* ActiveDirector = BoundDirector.Get();
	if (!ActiveDirector)
	{
		return;
	}

	const FBattleSimulation& Sim = ActiveDirector->GetSimulation();
	if (Sim.GetPhase() == EBattlePhase::NotStarted)
	{
		return;
	}

	auto NameLookup = [this](int32 CombatantIndex) -> FText
	{
		return ResolveCombatantName(CombatantIndex);
	};

	const TArray<FBattleStatusRow> BuiltParty = FBattleHudViewModel::BuildStatusRows(Sim, EBattleSide::Party, NameLookup);
	for (int32 Index = 0; Index < PartyRows.Num(); ++Index)
	{
		if (Index < BuiltParty.Num())
		{
			PartyRows[Index]->SetVisibility(ESlateVisibility::HitTestInvisible);
			PartyRows[Index]->SetRow(BuiltParty[Index]);
		}
		else
		{
			PartyRows[Index]->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	const TArray<FBattleStatusRow> BuiltEnemies = FBattleHudViewModel::BuildStatusRows(Sim, EBattleSide::Enemy, NameLookup);
	for (int32 Index = 0; Index < EnemyRows.Num(); ++Index)
	{
		if (Index < BuiltEnemies.Num())
		{
			EnemyRows[Index]->SetVisibility(ESlateVisibility::HitTestInvisible);
			EnemyRows[Index]->SetRow(BuiltEnemies[Index]);
		}
		else
		{
			EnemyRows[Index]->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	if (TurnOrderWidget)
	{
		TurnOrderWidget->SetEntries(FBattleHudViewModel::BuildTurnOrder(Sim, NameLookup));
	}

	RefreshBossBannerPresentation();
}
