#include "UI/BattleHUDWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Overlay.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Widgets/Layout/Anchors.h"
#include "Battle/BattleDirector.h"
#include "UI/BattleCombatantStatusWidget.h"
#include "UI/BattleCommandMenuWidget.h"
#include "UI/BattleHudViewModel.h"
#include "UI/BattleTurnOrderWidget.h"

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

	// Full-screen world popup layer (under HUD panels)
	PopupLayer = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("PopupLayer"));
	PopupLayer->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	FillCanvasLayer(*RootCanvas, PopupLayer, 10);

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

	// Topmost modal layer (results / options / calibration)
	ModalLayer = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("ModalLayer"));
	ModalLayer->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	FillCanvasLayer(*RootCanvas, ModalLayer, 50);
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
		RefreshAll();
		return;
	}

	UnbindDirector();
	if (!InDirector)
	{
		return;
	}

	BoundDirector = InDirector;
	PresentEventHandle = InDirector->OnPresentEvent.AddUObject(this, &UBattleHUDWidget::HandlePresentEvent);
	FlowStateHandle = InDirector->OnFlowStateChanged.AddUObject(this, &UBattleHUDWidget::HandleFlowStateChanged);
	RefreshAll();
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
	}
	PresentEventHandle.Reset();
	FlowStateHandle.Reset();
	BoundDirector.Reset();
}

void UBattleHUDWidget::HandlePresentEvent(const FBattleEvent& Event, bool bLive)
{
	(void)Event;
	(void)bLive;
	RefreshAll();
}

void UBattleHUDWidget::HandleFlowStateChanged(EBattleFlowState NewState)
{
	if (NewState != EBattleFlowState::AwaitingCommand)
	{
		HideCommandMenu();
	}
	RefreshAll();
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
	CommandMenu->ShowModel(Model, [this](int32 CombatantIndex)
	{
		return ResolveCombatantName(CombatantIndex);
	});
}

void UBattleHUDWidget::HideCommandMenu()
{
	if (CommandMenu)
	{
		CommandMenu->SetVisibility(ESlateVisibility::Collapsed);
	}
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
}
