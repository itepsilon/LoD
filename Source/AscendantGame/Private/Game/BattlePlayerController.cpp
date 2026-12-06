#include "Game/BattlePlayerController.h"
#include "Blueprint/UserWidget.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "HAL/PlatformTime.h"
#include "InputTriggers.h"
#include "Arena/BattleCameraRig.h"
#include "Battle/BattleDirector.h"
#include "Game/AscendantBattleGameMode.h"
#include "Input/AscendantInputSettings.h"
#include "Input/BattleInputConfig.h"
#include "Settings/AscendantUserSettings.h"
#include "UI/BattleCalibrationWidget.h"
#include "UI/BattleCommandMenuWidget.h"
#include "UI/BattleHUDWidget.h"
#include "UI/BattleOptionsWidget.h"
#include "UI/BattleResultsWidget.h"

ABattlePlayerController::ABattlePlayerController()
{
	bShowMouseCursor = true;
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;
}

void ABattlePlayerController::EnsureInputConfig()
{
	if (!InputConfig)
	{
		const UAscendantInputSettings* Settings = GetDefault<UAscendantInputSettings>();
		InputConfig = UBattleInputConfig::Create(this, *Settings);
	}
}

void ABattlePlayerController::EnsureHUD()
{
	if (HUDWidget)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const bool bCanCreateHUD = (LocalPlayer != nullptr) || (Player == nullptr && World->GetNetMode() == NM_Standalone);
	if (!bCanCreateHUD)
	{
		return;
	}

	HUDWidget = LocalPlayer
		? CreateWidget<UBattleHUDWidget>(this, UBattleHUDWidget::StaticClass())
		: CreateWidget<UBattleHUDWidget>(World, UBattleHUDWidget::StaticClass());
	if (!HUDWidget)
	{
		return;
	}

	if (UBattleCommandMenuWidget* MenuWidget = HUDWidget->GetCommandMenu())
	{
		MenuWidget->OnIndexClicked.AddUObject(this, &ABattlePlayerController::HandleMenuIndexClicked);
	}
	if (UBattleOptionsWidget* OptsWidget = HUDWidget->GetOptionsWidget())
	{
		OptsWidget->OnIndexClicked.AddUObject(this, &ABattlePlayerController::HandleOptionsIndexClicked);
	}
	if (UBattleResultsWidget* ResWidget = HUDWidget->GetResultsWidget())
	{
		ResWidget->OnIndexClicked.AddUObject(this, &ABattlePlayerController::HandleResultsIndexClicked);
	}

	if (LocalPlayer && World->GetGameViewport())
	{
		HUDWidget->AddToViewport(0);
	}

	if (ABattleDirector* ExistingDirector = BoundDirector.Get())
	{
		HUDWidget->BindDirector(ExistingDirector);
		OnMenuChanged();
		if (ActiveModal == EActiveModal::Results)
		{
			ShowResultsForCurrentBattle();
		}
		else if (ActiveModal == EActiveModal::Options)
		{
			HUDWidget->ShowOptions(OptionsModel);
		}
		else if (ActiveModal == EActiveModal::Calibration)
		{
			HUDWidget->ShowCalibration(CurrentClockSeconds());
		}
	}
}

ABattleDirector* ABattlePlayerController::GetDirector() const
{
	if (BoundDirector.IsValid())
	{
		return BoundDirector.Get();
	}

	const UWorld* GameWorld = GetWorld();
	if (!GameWorld)
	{
		return nullptr;
	}

	if (const AAscendantBattleGameMode* BattleGM = GameWorld->GetAuthGameMode<AAscendantBattleGameMode>())
	{
		if (ABattleDirector* GMDirector = BattleGM->GetDirector())
		{
			return GMDirector;
		}
	}

	for (TActorIterator<ABattleDirector> It(GameWorld); It; ++It)
	{
		if (IsValid(*It))
		{
			return *It;
		}
	}

	return nullptr;
}

ABattleDirector* ABattlePlayerController::ResolveAndBindDirector()
{
	ABattleDirector* FoundDirector = GetDirector();
	if (FoundDirector == BoundDirector.Get())
	{
		if (FoundDirector)
		{
			if (ABattleCameraRig* Rig = FoundDirector->GetCameraRig())
			{
				if (GetViewTarget() != Rig)
				{
					SetViewTarget(Rig);
				}
			}
		}
		return FoundDirector;
	}

	UnbindDirector();
	if (!FoundDirector)
	{
		return nullptr;
	}

	BoundDirector = FoundDirector;
	FlowStateChangedHandle = FoundDirector->OnFlowStateChanged.AddUObject(this, &ABattlePlayerController::HandleFlowStateChanged);
	PresentEventHandle = FoundDirector->OnPresentEvent.AddUObject(this, &ABattlePlayerController::HandlePresentEvent);

	if (HUDWidget)
	{
		HUDWidget->BindDirector(FoundDirector);
	}

	if (ABattleCameraRig* Rig = FoundDirector->GetCameraRig())
	{
		SetViewTarget(Rig);
	}

	HandleFlowStateChanged(FoundDirector->GetFlowState());
	return FoundDirector;
}

void ABattlePlayerController::UnbindDirector()
{
	if (BoundDirector.IsValid())
	{
		if (FlowStateChangedHandle.IsValid())
		{
			BoundDirector->OnFlowStateChanged.Remove(FlowStateChangedHandle);
		}
		if (PresentEventHandle.IsValid())
		{
			BoundDirector->OnPresentEvent.Remove(PresentEventHandle);
		}
	}
	FlowStateChangedHandle.Reset();
	PresentEventHandle.Reset();
	BoundDirector.Reset();
	CachedVictoryXP = 0;
}

void ABattlePlayerController::HandlePresentEvent(const FBattleEvent& Event, bool bLive)
{
	(void)bLive;
	if (Event.Type == EBattleEventType::BattleStarted)
	{
		CachedVictoryXP = 0;
	}
	else if (Event.Type == EBattleEventType::Victory)
	{
		CachedVictoryXP = Event.Amount;
	}
}

double ABattlePlayerController::CurrentClockSeconds() const
{
	if (const ABattleDirector* ActiveDirector = GetDirector())
	{
		return ActiveDirector->GetNow();
	}
	return FPlatformTime::Seconds();
}

void ABattlePlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	EnsureInputConfig();

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EnhancedInput || !InputConfig)
	{
		return;
	}

	// Bind Strike first so shared keys (SpaceBar / Gamepad_FaceButton_Bottom) evaluate Strike before Confirm.
	EnhancedInput->BindAction(InputConfig->Strike, ETriggerEvent::Started, this, &ABattlePlayerController::OnStrike);
	EnhancedInput->BindAction(InputConfig->Confirm, ETriggerEvent::Started, this, &ABattlePlayerController::HandleConfirm);
	EnhancedInput->BindAction(InputConfig->Cancel, ETriggerEvent::Started, this, &ABattlePlayerController::HandleBack);
	EnhancedInput->BindAction(InputConfig->NavigateUp, ETriggerEvent::Started, this, &ABattlePlayerController::OnNavigateUp);
	EnhancedInput->BindAction(InputConfig->NavigateDown, ETriggerEvent::Started, this, &ABattlePlayerController::OnNavigateDown);
	EnhancedInput->BindAction(InputConfig->NavigateLeft, ETriggerEvent::Started, this, &ABattlePlayerController::OnNavigateLeft);
	EnhancedInput->BindAction(InputConfig->NavigateRight, ETriggerEvent::Started, this, &ABattlePlayerController::OnNavigateRight);
	EnhancedInput->BindAction(InputConfig->Options, ETriggerEvent::Started, this, &ABattlePlayerController::OnOptions);
}

void ABattlePlayerController::BeginPlay()
{
	Super::BeginPlay();
	EnsureInputConfig();

	if (ULocalPlayer* LocalPlayer = GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer))
		{
			if (InputConfig && InputConfig->Context)
			{
				Subsystem->AddMappingContext(InputConfig->Context, 0);
			}
		}

		FInputModeGameAndUI InputMode;
		InputMode.SetHideCursorDuringCapture(false);
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(InputMode);
	}

	bShowMouseCursor = true;
	EnsureHUD();
	ResolveAndBindDirector();
}

void ABattlePlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	ResolveAndBindDirector();

	if (ActiveModal == EActiveModal::Calibration && HUDWidget)
	{
		if (UBattleCalibrationWidget* CalibWidget = HUDWidget->GetCalibrationWidget())
		{
			CalibWidget->SetClock(CurrentClockSeconds());
		}
	}
}

void ABattlePlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HUDWidget)
	{
		HUDWidget->RemoveFromParent();
		HUDWidget = nullptr;
	}

	if (ULocalPlayer* LocalPlayer = GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer))
		{
			if (InputConfig && InputConfig->Context)
			{
				Subsystem->RemoveMappingContext(InputConfig->Context);
			}
		}
	}

	UnbindDirector();
	Super::EndPlay(EndPlayReason);
}

void ABattlePlayerController::OnMenuChanged()
{
	if (!HUDWidget)
	{
		return;
	}

	if (ActiveModal != EActiveModal::None || MenuModel.GetStep() == EBattleMenuStep::Hidden)
	{
		HUDWidget->HideCommandMenu();
	}
	else
	{
		HUDWidget->ShowCommandMenu(MenuModel);
	}
}

void ABattlePlayerController::OpenOptionsModal()
{
	ABattleDirector* ActiveDirector = ResolveAndBindDirector();
	float InitialLatencyMs = 0.0f;
	bool bInitialAssist = false;
	bool bInitialAuto = false;

	if (const UAscendantUserSettings* UserSettings = UAscendantUserSettings::Get())
	{
		InitialLatencyMs = UserSettings->GetInputLatencyOffsetMs();
		bInitialAssist = UserSettings->IsTimingAssistEnabled();
		bInitialAuto = UserSettings->IsAutoStrikeEnabled();
	}
	else if (ActiveDirector)
	{
		const FBattleSettings& SimSettings = ActiveDirector->GetSimulation().GetSettings();
		InitialLatencyMs = static_cast<float>(SimSettings.InputLatencyOffset * 1000.0);
		bInitialAssist = SimSettings.bTimingAssist;
		bInitialAuto = SimSettings.bAutoStrike;
	}

	OptionsModel.Open(InitialLatencyMs, bInitialAssist, bInitialAuto);
	ActiveModal = EActiveModal::Options;
	OnMenuChanged();
	if (HUDWidget)
	{
		HUDWidget->ShowOptions(OptionsModel);
	}
}

void ABattlePlayerController::CloseOptionsAndApply()
{
	ABattleDirector* ActiveDirector = ResolveAndBindDirector();

	if (UAscendantUserSettings* UserSettings = UAscendantUserSettings::Get())
	{
		UserSettings->SetInputLatencyOffsetMs(OptionsModel.GetLatencyOffsetMs());
		UserSettings->SetTimingAssistEnabled(OptionsModel.IsTimingAssistEnabled());
		UserSettings->SetAutoStrikeEnabled(OptionsModel.IsAutoStrikeEnabled());
		if (OptionsModel.IsDirty())
		{
			UserSettings->SaveSettings();
		}
	}

	if (ActiveDirector && ActiveDirector->GetFlowState() == EBattleFlowState::AwaitingCommand)
	{
		ActiveDirector->ApplyAccessibility(
			OptionsModel.GetLatencyOffsetMs(),
			OptionsModel.IsTimingAssistEnabled(),
			OptionsModel.IsAutoStrikeEnabled());
	}

	if (ActiveDirector && ActiveDirector->GetFlowState() == EBattleFlowState::Finished)
	{
		ActiveModal = EActiveModal::Results;
		ShowResultsForCurrentBattle();
	}
	else
	{
		ActiveModal = EActiveModal::None;
		if (HUDWidget)
		{
			HUDWidget->CloseModal();
		}
		OnMenuChanged();
	}
}

void ABattlePlayerController::ShowResultsForCurrentBattle()
{
	const ABattleDirector* ActiveDirector = GetDirector();
	if (!ActiveDirector || !HUDWidget)
	{
		return;
	}

	const FBattleSimulation& Sim = ActiveDirector->GetSimulation();
	const bool bVictory = (Sim.GetPhase() == EBattlePhase::Victory);
	int32 TotalXP = CachedVictoryXP;
	if (bVictory && TotalXP <= 0)
	{
		for (int32 Index = 0; Index < Sim.NumCombatants(); ++Index)
		{
			const FCombatantState& State = Sim.GetCombatant(Index);
			if (State.Setup.Side == EBattleSide::Enemy && !State.IsAlive())
			{
				TotalXP += State.Setup.XPReward;
			}
		}
	}

	HUDWidget->ShowResults(bVictory, TotalXP);
}

void ABattlePlayerController::HandleMenuIndexClicked(int32 Index)
{
	if (ActiveModal != EActiveModal::None)
	{
		return;
	}

	ABattleDirector* ActiveDirector = ResolveAndBindDirector();
	if (!ActiveDirector || ActiveDirector->GetFlowState() != EBattleFlowState::AwaitingCommand)
	{
		return;
	}

	MenuModel.SelectIndex(Index);
	const bool bSelectionAccepted =
		(MenuModel.GetStep() == EBattleMenuStep::ChooseCommand && MenuModel.GetSelectedOption() == Index) ||
		(MenuModel.GetStep() == EBattleMenuStep::ChooseTarget && MenuModel.GetSelectedTargetSlot() == Index);

	OnMenuChanged();
	if (bSelectionAccepted)
	{
		HandleConfirm();
	}
}

void ABattlePlayerController::HandleOptionsIndexClicked(int32 Index)
{
	if (ActiveModal != EActiveModal::Options)
	{
		return;
	}

	OptionsModel.MoveSelection(Index - OptionsModel.GetSelectedIndex());
	HandleConfirm();
}

void ABattlePlayerController::HandleResultsIndexClicked(int32 Index)
{
	(void)Index;
	if (ActiveModal == EActiveModal::Results)
	{
		HandleConfirm();
	}
}

void ABattlePlayerController::HandleConfirm()
{
	ABattleDirector* ActiveDirector = ResolveAndBindDirector();

	if (ActiveModal == EActiveModal::Calibration)
	{
		UBattleCalibrationWidget* CalibWidget = HUDWidget ? HUDWidget->GetCalibrationWidget() : nullptr;
		if (!CalibWidget || !CalibWidget->IsComplete())
		{
			return;
		}

		if (CalibWidget->GetSelectedPostRunButton() == 0 && CalibWidget->GetCalibration().HasResult())
		{
			const float SuggestedMs = FMath::RoundToFloat(
				static_cast<float>(CalibWidget->GetCalibration().SuggestedOffsetSeconds() * 1000.0));
			OptionsModel.SetLatencyOffsetMs(SuggestedMs);
			ActiveModal = EActiveModal::Options;
			if (HUDWidget)
			{
				HUDWidget->ShowOptions(OptionsModel);
			}
		}
		else
		{
			CalibWidget->StartCalibration(CurrentClockSeconds());
		}
		return;
	}

	if (ActiveModal == EActiveModal::Options)
	{
		const EBattleOptionsAction Action = OptionsModel.Confirm();
		if (Action == EBattleOptionsAction::OpenCalibration)
		{
			ActiveModal = EActiveModal::Calibration;
			if (HUDWidget)
			{
				HUDWidget->ShowCalibration(CurrentClockSeconds());
			}
		}
		else if (Action == EBattleOptionsAction::Close)
		{
			CloseOptionsAndApply();
		}
		else if (HUDWidget)
		{
			HUDWidget->ShowOptions(OptionsModel);
		}
		return;
	}

	if (ActiveModal == EActiveModal::Results)
	{
		ActiveModal = EActiveModal::None;
		if (HUDWidget)
		{
			HUDWidget->CloseModal();
		}
		if (ActiveDirector)
		{
			ActiveDirector->RestartBattle();
		}
		return;
	}

	if (!ActiveDirector)
	{
		return;
	}

	const EBattleFlowState FlowState = ActiveDirector->GetFlowState();
	if (FlowState == EBattleFlowState::AwaitingCommand)
	{
		if (MenuModel.GetStep() == EBattleMenuStep::Hidden)
		{
			MenuModel.Open(ActiveDirector->GetSimulation());
			OnMenuChanged();
			return;
		}

		const TOptional<FBattleCommandChoice> Choice = MenuModel.Confirm(ActiveDirector->GetSimulation());
		OnMenuChanged();
		if (Choice.IsSet())
		{
			ActiveDirector->SubmitCommand(Choice->Command, Choice->TargetIndex);
		}
	}
	else if (FlowState == EBattleFlowState::Finished)
	{
		ActiveDirector->RestartBattle();
	}
}

void ABattlePlayerController::HandleBack()
{
	if (ActiveModal == EActiveModal::Calibration)
	{
		ActiveModal = EActiveModal::Options;
		if (HUDWidget)
		{
			HUDWidget->ShowOptions(OptionsModel);
		}
		return;
	}

	if (ActiveModal == EActiveModal::Options)
	{
		CloseOptionsAndApply();
		return;
	}

	if (ActiveModal == EActiveModal::Results)
	{
		return;
	}

	ABattleDirector* ActiveDirector = ResolveAndBindDirector();
	if (!ActiveDirector)
	{
		return;
	}

	if (ActiveDirector->GetFlowState() == EBattleFlowState::AwaitingCommand)
	{
		if (MenuModel.Back())
		{
			OnMenuChanged();
		}
	}
}

void ABattlePlayerController::OnStrike()
{
	if (ActiveModal == EActiveModal::Calibration)
	{
		if (HUDWidget)
		{
			if (UBattleCalibrationWidget* CalibWidget = HUDWidget->GetCalibrationWidget())
			{
				const double NowSeconds = CurrentClockSeconds();
				CalibWidget->SetClock(NowSeconds);
				CalibWidget->RecordPress(NowSeconds);
			}
		}
		return;
	}

	if (ActiveModal != EActiveModal::None)
	{
		return;
	}

	ABattleDirector* ActiveDirector = ResolveAndBindDirector();
	if (ActiveDirector && ActiveDirector->GetFlowState() == EBattleFlowState::Striking)
	{
		ActiveDirector->StrikePressedAt(ActiveDirector->GetNow());
	}
}

void ABattlePlayerController::OnNavigate(int32 DeltaX, int32 DeltaY)
{
	if (ActiveModal == EActiveModal::Calibration)
	{
		if (UBattleCalibrationWidget* CalibWidget = HUDWidget ? HUDWidget->GetCalibrationWidget() : nullptr)
		{
			if (CalibWidget->IsComplete())
			{
				const int32 StepDelta = (DeltaX != 0) ? DeltaX : DeltaY;
				if (StepDelta != 0)
				{
					CalibWidget->MovePostRunSelection(StepDelta);
				}
			}
		}
		return;
	}

	if (ActiveModal == EActiveModal::Results)
	{
		return;
	}

	if (ActiveModal == EActiveModal::Options)
	{
		if (DeltaY != 0)
		{
			OptionsModel.MoveSelection(DeltaY);
		}
		else if (DeltaX != 0)
		{
			OptionsModel.Adjust(DeltaX);
		}
		if (HUDWidget)
		{
			HUDWidget->ShowOptions(OptionsModel);
		}
		return;
	}

	ABattleDirector* ActiveDirector = ResolveAndBindDirector();
	if (!ActiveDirector || ActiveDirector->GetFlowState() != EBattleFlowState::AwaitingCommand)
	{
		return;
	}

	if (MenuModel.GetStep() == EBattleMenuStep::ChooseCommand)
	{
		if (DeltaY != 0)
		{
			MenuModel.MoveSelection(DeltaY);
			OnMenuChanged();
		}
	}
	else if (MenuModel.GetStep() == EBattleMenuStep::ChooseTarget)
	{
		const int32 StepDelta = (DeltaY != 0) ? DeltaY : DeltaX;
		if (StepDelta != 0)
		{
			MenuModel.MoveSelection(StepDelta);
			OnMenuChanged();
		}
	}
}

void ABattlePlayerController::OnNavigateUp()
{
	OnNavigate(0, -1);
}

void ABattlePlayerController::OnNavigateDown()
{
	OnNavigate(0, 1);
}

void ABattlePlayerController::OnNavigateLeft()
{
	OnNavigate(-1, 0);
}

void ABattlePlayerController::OnNavigateRight()
{
	OnNavigate(1, 0);
}

void ABattlePlayerController::OnOptions()
{
	if (ActiveModal == EActiveModal::Calibration)
	{
		ActiveModal = EActiveModal::Options;
		if (HUDWidget)
		{
			HUDWidget->ShowOptions(OptionsModel);
		}
		return;
	}

	if (ActiveModal == EActiveModal::Options)
	{
		CloseOptionsAndApply();
		return;
	}

	ABattleDirector* ActiveDirector = ResolveAndBindDirector();
	if (!ActiveDirector)
	{
		return;
	}

	const EBattleFlowState FlowState = ActiveDirector->GetFlowState();
	if (FlowState == EBattleFlowState::AwaitingCommand || FlowState == EBattleFlowState::Finished)
	{
		OpenOptionsModal();
	}
}

void ABattlePlayerController::HandleFlowStateChanged(EBattleFlowState NewState)
{
	ABattleDirector* ActiveDirector = BoundDirector.Get();
	if (NewState == EBattleFlowState::Finished)
	{
		MenuModel.Close();
		ActiveModal = EActiveModal::Results;
		OnMenuChanged();
		ShowResultsForCurrentBattle();
		return;
	}

	ActiveModal = EActiveModal::None;
	if (HUDWidget)
	{
		HUDWidget->CloseModal();
	}

	if (NewState == EBattleFlowState::AwaitingCommand && ActiveDirector && !ActiveDirector->bAutoPlay)
	{
		MenuModel.Open(ActiveDirector->GetSimulation());
	}
	else
	{
		MenuModel.Close();
	}
	OnMenuChanged();
}
