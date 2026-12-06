#include "Game/BattlePlayerController.h"
#include "Blueprint/UserWidget.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputTriggers.h"
#include "Arena/BattleCameraRig.h"
#include "Battle/BattleDirector.h"
#include "Game/AscendantBattleGameMode.h"
#include "Input/AscendantInputSettings.h"
#include "Input/BattleInputConfig.h"
#include "UI/BattleCommandMenuWidget.h"
#include "UI/BattleHUDWidget.h"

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
	if (HUDWidget || !IsLocalController() || !GetLocalPlayer())
	{
		return;
	}

	HUDWidget = CreateWidget<UBattleHUDWidget>(this, UBattleHUDWidget::StaticClass());
	if (!HUDWidget)
	{
		return;
	}

	if (UBattleCommandMenuWidget* MenuWidget = HUDWidget->GetCommandMenu())
	{
		MenuWidget->OnIndexClicked.AddUObject(this, &ABattlePlayerController::HandleMenuIndexClicked);
	}

	HUDWidget->AddToViewport(0);

	if (ABattleDirector* ExistingDirector = BoundDirector.Get())
	{
		HUDWidget->BindDirector(ExistingDirector);
		OnMenuChanged();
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
	if (BoundDirector.IsValid() && FlowStateChangedHandle.IsValid())
	{
		BoundDirector->OnFlowStateChanged.Remove(FlowStateChangedHandle);
	}
	FlowStateChangedHandle.Reset();
	BoundDirector.Reset();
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

	if (MenuModel.GetStep() == EBattleMenuStep::Hidden)
	{
		HUDWidget->HideCommandMenu();
	}
	else
	{
		HUDWidget->ShowCommandMenu(MenuModel);
	}
}

void ABattlePlayerController::HandleMenuIndexClicked(int32 Index)
{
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

void ABattlePlayerController::HandleConfirm()
{
	ABattleDirector* ActiveDirector = ResolveAndBindDirector();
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
	ABattleDirector* ActiveDirector = ResolveAndBindDirector();
	if (ActiveDirector && ActiveDirector->GetFlowState() == EBattleFlowState::Striking)
	{
		ActiveDirector->StrikePressedAt(ActiveDirector->GetNow());
	}
}

void ABattlePlayerController::OnNavigate(int32 DeltaX, int32 DeltaY)
{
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
}

void ABattlePlayerController::HandleFlowStateChanged(EBattleFlowState NewState)
{
	ABattleDirector* ActiveDirector = BoundDirector.Get();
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
