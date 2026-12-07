#include "Game/BattlePlayerController.h"
#include "Blueprint/UserWidget.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "InputTriggers.h"
#include "Arena/BattleCameraRig.h"
#include "Audio/BattleAudioPlayer.h"
#include "Battle/BattleDirector.h"
#include "Campaign/AscendantCampaignSubsystem.h"
#include "Data/BattleCampaignDefinitions.h"
#include "Data/BattleDefinitions.h"
#include "Data/BattleJuiceTheme.h"
#include "Field/FieldSanctumLayout.h"
#include "Game/AscendantBattleGameMode.h"
#include "Input/AscendantInputSettings.h"
#include "Input/BattleInputConfig.h"
#include "Kismet/GameplayStatics.h"
#include "Settings/AscendantUserSettings.h"
#include "UI/BattleCalibrationWidget.h"
#include "UI/BattleCampWidget.h"
#include "UI/BattleCommandMenuWidget.h"
#include "UI/BattleHUDWidget.h"
#include "UI/BattleOptionsWidget.h"
#include "UI/BattleResultsWidget.h"
#include "UI/BattleText.h"

namespace
{
	void ExtractCampaignCoreSpecs(
		const UAscendantCampaignSubsystem* InSub,
		TArray<FHeroCampaignSpec>& OutHeroes,
		TArray<FBattleItemSpec>& OutCatalog,
		TArray<FEncounterCampaignSpec>& OutEncounters,
		TArray<FBattleGearSpec>& OutGearCatalog)
	{
		OutHeroes.Reset();
		OutCatalog.Reset();
		OutEncounters.Reset();
		OutGearCatalog.Reset();
		if (!InSub)
		{
			return;
		}
		if (const UCampaignDefinition* Def = InSub->GetCampaignDefinition())
		{
			TArray<FBattleInventorySlot> UnusedStartingInv;
			TArray<FBattleArmorySlot> UnusedStartingArmory;
			Def->BuildCoreSpecs(OutHeroes, OutCatalog, UnusedStartingInv, OutEncounters, OutGearCatalog, UnusedStartingArmory);
		}
	}
}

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
	if (UBattleCalibrationWidget* CalibWidget = HUDWidget->GetCalibrationWidget())
	{
		CalibWidget->OnPulseCrossed.AddUObject(this, &ABattlePlayerController::HandleCalibrationPulseCrossed);
	}
	if (UBattleResultsWidget* ResWidget = HUDWidget->GetResultsWidget())
	{
		ResWidget->OnIndexClicked.AddUObject(this, &ABattlePlayerController::HandleResultsIndexClicked);
	}
	if (UBattleCampWidget* CampWdg = HUDWidget->GetCampWidget())
	{
		CampWdg->OnTabClicked.AddUObject(this, &ABattlePlayerController::HandleCampTabClicked);
		CampWdg->OnRowClicked.AddUObject(this, &ABattlePlayerController::HandleCampRowClicked);
		CampWdg->OnSubActionClicked.AddUObject(this, &ABattlePlayerController::HandleCampSubActionClicked);
		CampWdg->OnCloseClicked.AddUObject(this, &ABattlePlayerController::HandleCampCloseClicked);
	}

	if (LocalPlayer && World->GetGameViewport())
	{
		HUDWidget->AddToViewport(0);
	}

	if (IsFieldEncounterActive())
	{
		HUDWidget->StartArrivalFadeIn(0.35f);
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
			ShowOptionsModalInHUD();
		}
		else if (ActiveModal == EActiveModal::Calibration)
		{
			HUDWidget->ShowCalibration(CurrentClockSeconds());
		}
		else if (ActiveModal == EActiveModal::Camp)
		{
			RefreshCampModal();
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

UAscendantCampaignSubsystem* ABattlePlayerController::GetCampaignSubsystem() const
{
	const UWorld* GameWorld = GetWorld();
	UGameInstance* GI = GameWorld ? GameWorld->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UAscendantCampaignSubsystem>() : nullptr;
}

bool ABattlePlayerController::IsCampaignResultsActive(const ABattleDirector* ActiveDirector) const
{
	if (!ActiveDirector || !ActiveDirector->bUseCampaignState)
	{
		return false;
	}
	const UAscendantCampaignSubsystem* CampaignSub = GetCampaignSubsystem();
	return CampaignSub != nullptr && CampaignSub->GetCampaignDefinition() != nullptr;
}

bool ABattlePlayerController::IsFieldEncounterActive() const
{
	const UAscendantCampaignSubsystem* CampaignSub = GetCampaignSubsystem();
	return CampaignSub != nullptr && CampaignSub->HasActiveFieldEncounter();
}

void ABattlePlayerController::SetTravelToFieldOverride(TFunction<void()> InOverride)
{
	TravelToFieldOverride = MoveTemp(InOverride);
}

void ABattlePlayerController::TravelToFieldLevel()
{
	if (TravelToFieldOverride)
	{
		TravelToFieldOverride();
		return;
	}
	if (UWorld* World = GetWorld())
	{
		UGameplayStatics::OpenLevel(World, TEXT("/Game/Maps/L_SanctumApproach"));
	}
}

void ABattlePlayerController::ShowOptionsModalInHUD()
{
	if (HUDWidget)
	{
		HUDWidget->ShowOptions(OptionsModel, IsFieldEncounterActive());
	}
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
				if (!FoundDirector->IsCinematicActive() && GetViewTarget() != Rig)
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
		if (!FoundDirector->IsCinematicActive())
		{
			SetViewTarget(Rig);
		}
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

	InputComponent->BindKey(EKeys::Q, IE_Pressed, this, &ABattlePlayerController::OnCampPrevTab).bConsumeInput = false;
	InputComponent->BindKey(EKeys::E, IE_Pressed, this, &ABattlePlayerController::OnCampNextTab).bConsumeInput = false;
	InputComponent->BindKey(EKeys::Gamepad_LeftShoulder, IE_Pressed, this, &ABattlePlayerController::OnCampPrevTab).bConsumeInput = false;
	InputComponent->BindKey(EKeys::Gamepad_RightShoulder, IE_Pressed, this, &ABattlePlayerController::OnCampNextTab).bConsumeInput = false;
	InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ABattlePlayerController::OnMouseStrike).bConsumeInput = false;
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

	if (HUDWidget && !HUDWidget->IsInViewport())
	{
		HUDWidget->AdvanceArrivalFade(DeltaTime);
	}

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

void ABattlePlayerController::PlayUISound(EBattleSoundCue InCue)
{
	if (ABattleDirector* ActiveDirector = GetDirector())
	{
		if (UBattleAudioPlayer* Audio = ActiveDirector->GetAudioPlayer())
		{
			Audio->PlayUICue(InCue);
		}
	}
}

void ABattlePlayerController::SyncLiveAudioOptions()
{
	if (ABattleDirector* ActiveDirector = GetDirector())
	{
		if (UBattleAudioPlayer* Audio = ActiveDirector->GetAudioPlayer())
		{
			Audio->SetUserAudioSettings(
				OptionsModel.GetMusicVolumePercent(),
				OptionsModel.GetSfxVolumePercent(),
				OptionsModel.IsAudioBeatGuideEnabled());
		}
	}
}

void ABattlePlayerController::HandleCalibrationPulseCrossed(int32 InPulseIndex)
{
	(void)InPulseIndex;
	PlayUISound(EBattleSoundCue::CalibrationPulse);
}

void ABattlePlayerController::OpenOptionsModal()
{
	ABattleDirector* ActiveDirector = ResolveAndBindDirector();
	float InitialLatencyMs = 0.0f;
	bool bInitialAssist = false;
	bool bInitialAuto = false;
	bool bInitialAudioBeatGuide = true;
	EAscendCinematicMode InitialAscendCinematicMode = EAscendCinematicMode::Full;
	int32 InitialMusicVolumePercent = UAscendantUserSettings::DefaultMusicVolumePercent;
	int32 InitialSfxVolumePercent = UAscendantUserSettings::DefaultSfxVolumePercent;

	if (const UAscendantUserSettings* UserSettings = UAscendantUserSettings::Get())
	{
		InitialLatencyMs = UserSettings->GetInputLatencyOffsetMs();
		bInitialAssist = UserSettings->IsTimingAssistEnabled();
		bInitialAuto = UserSettings->IsAutoStrikeEnabled();
		bInitialAudioBeatGuide = UserSettings->IsAudioBeatGuideEnabled();
		InitialAscendCinematicMode = UserSettings->GetAscendCinematicMode();
		InitialMusicVolumePercent = UserSettings->GetMusicVolumePercent();
		InitialSfxVolumePercent = UserSettings->GetSfxVolumePercent();
	}
	else if (ActiveDirector)
	{
		const FBattleSettings& SimSettings = ActiveDirector->GetSimulation().GetSettings();
		InitialLatencyMs = static_cast<float>(SimSettings.InputLatencyOffset * 1000.0);
		bInitialAssist = SimSettings.bTimingAssist;
		bInitialAuto = SimSettings.bAutoStrike;
		if (const UBattleAudioPlayer* Audio = ActiveDirector->GetAudioPlayer())
		{
			bInitialAudioBeatGuide = Audio->IsAudioBeatGuideEnabled();
			InitialMusicVolumePercent = Audio->GetMusicVolumePercent();
			InitialSfxVolumePercent = Audio->GetSfxVolumePercent();
		}
	}

	const bool bCanRetreatToCamp = IsCampaignResultsActive(ActiveDirector)
		&& ActiveDirector->GetFlowState() != EBattleFlowState::Finished;

	OptionsModel.Open(
		InitialLatencyMs,
		bInitialAssist,
		bInitialAuto,
		bInitialAudioBeatGuide,
		InitialMusicVolumePercent,
		InitialSfxVolumePercent,
		InitialAscendCinematicMode,
		bCanRetreatToCamp);
	ActiveModal = EActiveModal::Options;
	OnMenuChanged();
	ShowOptionsModalInHUD();
	PlayUISound(EBattleSoundCue::MenuConfirm);
}

void ABattlePlayerController::ApplyOptionsSettings()
{
	ABattleDirector* ActiveDirector = ResolveAndBindDirector();

	if (UAscendantUserSettings* UserSettings = UAscendantUserSettings::Get())
	{
		UserSettings->SetInputLatencyOffsetMs(OptionsModel.GetLatencyOffsetMs());
		UserSettings->SetTimingAssistEnabled(OptionsModel.IsTimingAssistEnabled());
		UserSettings->SetAutoStrikeEnabled(OptionsModel.IsAutoStrikeEnabled());
		UserSettings->SetAudioBeatGuideEnabled(OptionsModel.IsAudioBeatGuideEnabled());
		UserSettings->SetAscendCinematicMode(OptionsModel.GetAscendCinematicMode());
		UserSettings->SetMusicVolumePercent(OptionsModel.GetMusicVolumePercent());
		UserSettings->SetSfxVolumePercent(OptionsModel.GetSfxVolumePercent());
		if (OptionsModel.IsDirty())
		{
			UserSettings->SaveSettings();
		}
	}

	SyncLiveAudioOptions();
	if (ActiveDirector)
	{
		ActiveDirector->RefreshAudioSettings();
	}

	if (ActiveDirector && ActiveDirector->GetFlowState() == EBattleFlowState::AwaitingCommand)
	{
		ActiveDirector->ApplyAccessibility(
			OptionsModel.GetLatencyOffsetMs(),
			OptionsModel.IsTimingAssistEnabled(),
			OptionsModel.IsAutoStrikeEnabled());
	}
}

void ABattlePlayerController::CloseOptionsAndApply()
{
	ApplyOptionsSettings();

	const ABattleDirector* ActiveDirector = ResolveAndBindDirector();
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

void ABattlePlayerController::OpenCampModal()
{
	const UAscendantCampaignSubsystem* CampaignSub = GetCampaignSubsystem();
	if (!CampaignSub || !CampaignSub->GetCampaignDefinition())
	{
		return;
	}

	bCampStateMutatedWhileOpen = false;
	bCampReplacedCampaignWhileOpen = false;
	bCampOpenedFromFieldEncounter = CampaignSub->HasActiveFieldEncounter();
	CampModel.Open();
	ActiveModal = EActiveModal::Camp;
	OnMenuChanged();
	RefreshCampModal();
}

void ABattlePlayerController::CloseCampModal()
{
	ABattleDirector* ActiveDirector = ResolveAndBindDirector();
	UAscendantCampaignSubsystem* CampaignSub = GetCampaignSubsystem();
	const bool bIsFieldCamp = bCampOpenedFromFieldEncounter
		|| (CampaignSub != nullptr && CampaignSub->HasActiveFieldEncounter());
	const bool bWasReplaced = bCampReplacedCampaignWhileOpen;
	const bool bHasActiveCampaign = ActiveDirector
		&& ActiveDirector->bUseCampaignState
		&& CampaignSub != nullptr
		&& CampaignSub->GetCampaignDefinition() != nullptr;
	const bool bShouldRelaunch = bHasActiveCampaign
		&& (bCampReplacedCampaignWhileOpen
			|| (ActiveDirector->GetFlowState() != EBattleFlowState::Finished && bCampStateMutatedWhileOpen));

	bCampStateMutatedWhileOpen = false;
	bCampReplacedCampaignWhileOpen = false;
	bCampOpenedFromFieldEncounter = false;

	if (bIsFieldCamp && bWasReplaced && CampaignSub)
	{
		ActiveModal = EActiveModal::None;
		if (HUDWidget)
		{
			HUDWidget->CloseModal();
		}
		OnMenuChanged();
		CampaignSub->RequestReturnToField();
		TravelToFieldLevel();
		return;
	}

	if (bShouldRelaunch)
	{
		ActiveModal = EActiveModal::None;
		if (HUDWidget)
		{
			HUDWidget->CloseModal();
		}
		OnMenuChanged();
		ActiveDirector->LaunchCampaignEncounter(CampaignSub->GetState().ActiveEncounterIndex);
		return;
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

void ABattlePlayerController::RefreshCampModal()
{
	if (!HUDWidget)
	{
		return;
	}
	if (const UAscendantCampaignSubsystem* CampaignSub = GetCampaignSubsystem())
	{
		HUDWidget->ShowCamp(CampModel, *CampaignSub);
	}
}

void ABattlePlayerController::ExecuteCampAction(const FBattleCampAction& Action)
{
	UAscendantCampaignSubsystem* CampaignSub = GetCampaignSubsystem();
	if (!CampaignSub)
	{
		return;
	}
	const UCampaignDefinition* CampaignDef = CampaignSub->GetCampaignDefinition();
	if (!CampaignDef)
	{
		return;
	}

	TArray<FHeroCampaignSpec> Heroes;
	TArray<FBattleItemSpec> Catalog;
	TArray<FEncounterCampaignSpec> Encounters;
	TArray<FBattleGearSpec> GearCatalog;
	ExtractCampaignCoreSpecs(CampaignSub, Heroes, Catalog, Encounters, GearCatalog);

	switch (Action.Type)
	{
	case EBattleCampActionType::EquipChain:
		if (CampaignSub->EquipHeroChainStrike(Action.PrimaryIndex, Action.TargetId))
		{
			bCampStateMutatedWhileOpen = true;
			const UChainStrikeDefinition* ChainDef = CampaignDef->FindChainDefinition(Action.PrimaryIndex, Action.TargetId);
			const FText ChainName = (ChainDef && !ChainDef->DisplayName.IsEmpty())
				? ChainDef->DisplayName
				: FText::FromName(Action.TargetId);
			CampModel.SetStatusMessage(BattleText::Format(TEXT("Camp_EquippedChain"), { ChainName }));
			RefreshCampModal();
			PlayUISound(EBattleSoundCue::MenuConfirm);
		}
		break;

	case EBattleCampActionType::EquipGear:
	{
		const EBattleGearSlot TargetSlot = static_cast<EBattleGearSlot>(Action.SecondaryIndex);
		if (CampaignSub->EquipHeroGear(Action.PrimaryIndex, TargetSlot, Action.TargetId))
		{
			bCampStateMutatedWhileOpen = true;
			if (Action.TargetId.IsNone())
			{
				CampModel.SetStatusMessage(BattleText::Get(TEXT("Camp_UnequippedGear")));
			}
			else
			{
				const UBattleGearDefinition* GearDef = CampaignDef->FindGearDefinition(Action.TargetId);
				const FText GearName = (GearDef && !GearDef->DisplayName.IsEmpty())
					? GearDef->DisplayName
					: FText::FromName(Action.TargetId);
				CampModel.SetStatusMessage(BattleText::Format(TEXT("Camp_EquippedGear"), { GearName }));
			}
			RefreshCampModal();
			PlayUISound(EBattleSoundCue::MenuConfirm);
		}
		break;
	}

	case EBattleCampActionType::UseCampItem:
		if (CampaignSub->UseCampItem(Action.PrimaryIndex, Action.SecondaryIndex))
		{
			bCampStateMutatedWhileOpen = true;
			const UBattleItemDefinition* ItemDef = CampaignDef->FindItemDefinition(Action.TargetId);
			const FText ItemName = (ItemDef && !ItemDef->DisplayName.IsEmpty())
				? ItemDef->DisplayName
				: FText::FromName(Action.TargetId);
			CampModel.ClampSelection(CampaignSub->GetState(), Heroes, Catalog, Encounters, GearCatalog);
			CampModel.SetStatusMessage(BattleText::Format(TEXT("Camp_UsedItem"), { ItemName }));
			RefreshCampModal();
			PlayUISound(EBattleSoundCue::Heal);
		}
		break;

	case EBattleCampActionType::RestAtCamp:
		CampaignSub->RestAtCamp();
		bCampStateMutatedWhileOpen = true;
		CampModel.SetStatusMessage(BattleText::Get(TEXT("Camp_RestDone")));
		RefreshCampModal();
		PlayUISound(EBattleSoundCue::Heal);
		break;

	case EBattleCampActionType::LaunchEncounter:
	{
		ABattleDirector* ActiveDirector = ResolveAndBindDirector();
		if (ActiveDirector && CampaignSub->IsEncounterIndexUnlocked(Action.PrimaryIndex))
		{
			if (bCampOpenedFromFieldEncounter || CampaignSub->HasActiveFieldEncounter())
			{
				const FFieldWorldState& FieldState = CampaignSub->GetFieldState();
				const bool bHasValidTransform = FieldState.bHasSavedFieldTransform
					&& FFieldSanctumLayout::IsLocationWithinPlayableBounds(FieldState.PlayerLocation);
				const FVector ReturnLoc = bHasValidTransform
					? FieldState.PlayerLocation
					: FFieldSanctumLayout::GetShrineSpawnLocation();
				const float ReturnYaw = bHasValidTransform
					? FieldState.PlayerYaw
					: FFieldSanctumLayout::GetShrineSpawnYaw();
				CampaignSub->BeginFieldEncounter(Action.PrimaryIndex, NAME_None, false, ReturnLoc, ReturnYaw);
			}
			if (ActiveDirector->LaunchCampaignEncounter(Action.PrimaryIndex))
			{
				bCampStateMutatedWhileOpen = false;
				bCampReplacedCampaignWhileOpen = false;
				bCampOpenedFromFieldEncounter = false;
				PlayUISound(EBattleSoundCue::MenuConfirm);
				if (ActiveModal == EActiveModal::Camp)
				{
					ActiveModal = EActiveModal::None;
					if (HUDWidget)
					{
						HUDWidget->CloseModal();
					}
					OnMenuChanged();
				}
				break;
			}
		}
		PlayUISound(EBattleSoundCue::MenuBack);
		break;
	}

	case EBattleCampActionType::SaveSlot:
		if (CampaignSub->SaveToSlot(Action.PrimaryIndex))
		{
			CampModel.SetStatusMessage(BattleText::Format(TEXT("Camp_SavedSlot"), { FText::AsNumber(Action.PrimaryIndex + 1) }));
			RefreshCampModal();
			PlayUISound(EBattleSoundCue::MenuConfirm);
		}
		break;

	case EBattleCampActionType::LoadSlot:
		if (CampaignSub->LoadFromSlot(Action.PrimaryIndex))
		{
			bCampStateMutatedWhileOpen = true;
			bCampReplacedCampaignWhileOpen = true;
			CampModel.ClampSelection(CampaignSub->GetState(), Heroes, Catalog, Encounters, GearCatalog);
			CampModel.SetStatusMessage(BattleText::Format(TEXT("Camp_LoadedSlot"), { FText::AsNumber(Action.PrimaryIndex + 1) }));
			RefreshCampModal();
			PlayUISound(EBattleSoundCue::MenuConfirm);
		}
		else
		{
			CampModel.SetStatusMessage(BattleText::Format(TEXT("Camp_LoadFailed"), { FText::AsNumber(Action.PrimaryIndex + 1) }));
			RefreshCampModal();
			PlayUISound(EBattleSoundCue::MenuBack);
		}
		break;

	case EBattleCampActionType::StartNewCampaign:
		CampaignSub->StartNewCampaign();
		bCampStateMutatedWhileOpen = true;
		bCampReplacedCampaignWhileOpen = true;
		CampModel.ClampSelection(CampaignSub->GetState(), Heroes, Catalog, Encounters, GearCatalog);
		CampModel.SetStatusMessage(BattleText::Get(TEXT("Camp_NewCampaignDone")));
		RefreshCampModal();
		PlayUISound(EBattleSoundCue::MenuConfirm);
		break;

	case EBattleCampActionType::CloseCamp:
		CloseCampModal();
		PlayUISound(EBattleSoundCue::MenuBack);
		break;

	case EBattleCampActionType::None:
	default:
		break;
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

	if (IsCampaignResultsActive(ActiveDirector))
	{
		if (const UAscendantCampaignSubsystem* CampaignSub = GetCampaignSubsystem())
		{
			if (const UCampaignDefinition* CampaignDef = CampaignSub->GetCampaignDefinition())
			{
				const bool bReturnToField = CampaignSub->HasActiveFieldEncounter();
				if (bVictory && ActiveDirector->HasCampaignVictorySummary())
				{
					TArray<FHeroCampaignSpec> Heroes;
					TArray<FBattleItemSpec> Catalog;
					TArray<FEncounterCampaignSpec> Encounters;
					TArray<FBattleGearSpec> GearCatalog;
					ExtractCampaignCoreSpecs(CampaignSub, Heroes, Catalog, Encounters, GearCatalog);

					const int32 ActiveIdx = CampaignSub->GetState().ActiveEncounterIndex;
					const bool bHasNext = CampaignDef->Encounters.IsValidIndex(ActiveIdx + 1)
						&& CampaignDef->Encounters[ActiveIdx + 1].Encounter != nullptr
						&& FBattleProgression::IsEncounterUnlocked(CampaignSub->GetState(), Encounters, ActiveIdx + 1);
					SelectedResultsButton = (bReturnToField || bHasNext) ? 0 : 1;
					HUDWidget->ShowCampaignResults(
						true,
						ActiveDirector->GetLastVictorySummary(),
						CampaignDef,
						bHasNext,
						SelectedResultsButton,
						bReturnToField);
					return;
				}
				if (!bVictory)
				{
					SelectedResultsButton = 0;
					HUDWidget->ShowCampaignResults(
						false,
						FVictorySummary(),
						CampaignDef,
						false,
						SelectedResultsButton,
						bReturnToField);
					return;
				}
			}
		}
	}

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

	SelectedResultsButton = 0;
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
	const EBattleMenuStep Step = MenuModel.GetStep();
	const bool bSelectionAccepted =
		(Step == EBattleMenuStep::ChooseCommand && MenuModel.GetSelectedOption() == Index)
		|| (Step == EBattleMenuStep::ChooseItem && MenuModel.GetSelectedItemRow() == Index)
		|| (Step == EBattleMenuStep::ChooseSpell && MenuModel.GetSelectedSpellRow() == Index)
		|| ((Step == EBattleMenuStep::ChooseTarget || Step == EBattleMenuStep::ChooseAllyTarget)
			&& MenuModel.GetSelectedTargetSlot() == Index);

	OnMenuChanged();
	if (bSelectionAccepted)
	{
		HandleConfirm();
	}
}

void ABattlePlayerController::HandleOptionsIndexClicked(int32 Index)
{
	if (ActiveModal != EActiveModal::Options || !OptionsModel.IsRowEnabled(Index))
	{
		return;
	}

	OptionsModel.SelectIndex(Index);
	HandleConfirm();
}

void ABattlePlayerController::HandleResultsIndexClicked(int32 Index)
{
	if (ActiveModal != EActiveModal::Results)
	{
		return;
	}

	if (HUDWidget && HUDWidget->GetResultsWidget())
	{
		if (!HUDWidget->GetResultsWidget()->SelectButtonIndex(Index))
		{
			return;
		}
		SelectedResultsButton = HUDWidget->GetResultsWidget()->GetSelectedActionIndex();
	}
	else
	{
		SelectedResultsButton = Index;
	}
	HandleConfirm();
}

void ABattlePlayerController::HandleCampTabClicked(int32 TabIndex)
{
	if (ActiveModal != EActiveModal::Camp || TabIndex < 0 || TabIndex >= FBattleCampModel::NumTabs)
	{
		return;
	}
	const EBattleCampTab TargetTab = static_cast<EBattleCampTab>(TabIndex);
	if (CampModel.GetActiveTab() != TargetTab)
	{
		CampModel.SetTab(TargetTab);
		RefreshCampModal();
		PlayUISound(EBattleSoundCue::MenuNavigate);
	}
}

void ABattlePlayerController::HandleCampRowClicked(int32 RowIndex)
{
	if (ActiveModal != EActiveModal::Camp)
	{
		return;
	}

	const UAscendantCampaignSubsystem* CampaignSub = GetCampaignSubsystem();
	if (!CampaignSub)
	{
		return;
	}
	TArray<FHeroCampaignSpec> Heroes;
	TArray<FBattleItemSpec> Catalog;
	TArray<FEncounterCampaignSpec> Encounters;
	TArray<FBattleGearSpec> GearCatalog;
	ExtractCampaignCoreSpecs(CampaignSub, Heroes, Catalog, Encounters, GearCatalog);

	const int32 PrevRow = CampModel.GetSelectedRow();
	CampModel.SelectRow(RowIndex, CampaignSub->GetState(), Heroes, Catalog, Encounters, GearCatalog);
	const int32 SubCount = CampModel.GetSubOptionCount(CampModel.GetSelectedRow(), CampaignSub->GetState(), Heroes, Catalog, GearCatalog);
	if (SubCount == 0 || PrevRow == RowIndex)
	{
		HandleConfirm();
	}
	else
	{
		RefreshCampModal();
		PlayUISound(EBattleSoundCue::MenuNavigate);
	}
}

void ABattlePlayerController::HandleCampSubActionClicked(int32 SubIndex)
{
	if (ActiveModal != EActiveModal::Camp)
	{
		return;
	}

	const UAscendantCampaignSubsystem* CampaignSub = GetCampaignSubsystem();
	if (!CampaignSub)
	{
		return;
	}
	TArray<FHeroCampaignSpec> Heroes;
	TArray<FBattleItemSpec> Catalog;
	TArray<FEncounterCampaignSpec> Encounters;
	TArray<FBattleGearSpec> GearCatalog;
	ExtractCampaignCoreSpecs(CampaignSub, Heroes, Catalog, Encounters, GearCatalog);

	CampModel.SelectSubOption(SubIndex, CampaignSub->GetState(), Heroes, Catalog, GearCatalog);
	HandleConfirm();
}

void ABattlePlayerController::HandleCampCloseClicked()
{
	if (ActiveModal == EActiveModal::Camp)
	{
		HandleBack();
	}
}

void ABattlePlayerController::SwitchCampTab(int32 Delta)
{
	if (ActiveModal != EActiveModal::Camp || Delta == 0)
	{
		return;
	}
	const EBattleCampTab PrevTab = CampModel.GetActiveTab();
	CampModel.SwitchTab(Delta);
	if (CampModel.GetActiveTab() != PrevTab)
	{
		RefreshCampModal();
		PlayUISound(EBattleSoundCue::MenuNavigate);
	}
}

void ABattlePlayerController::OnCampPrevTab()
{
	SwitchCampTab(-1);
}

void ABattlePlayerController::OnCampNextTab()
{
	SwitchCampTab(1);
}

void ABattlePlayerController::HandleConfirm()
{
	ABattleDirector* ActiveDirector = ResolveAndBindDirector();

	if (ActiveModal == EActiveModal::None && ActiveDirector && ActiveDirector->IsCinematicActive())
	{
		ActiveDirector->SkipActiveCinematic();
		PlayUISound(EBattleSoundCue::MenuBack);
		return;
	}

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
			ShowOptionsModalInHUD();
			PlayUISound(EBattleSoundCue::MenuConfirm);
		}
		else
		{
			CalibWidget->StartCalibration(CurrentClockSeconds());
			PlayUISound(EBattleSoundCue::MenuConfirm);
		}
		return;
	}

	if (ActiveModal == EActiveModal::Options)
	{
		const EBattleOptionRow SelectedRow = OptionsModel.GetSelectedRow();
		const EBattleOptionsAction Action = OptionsModel.Confirm();
		SyncLiveAudioOptions();
		if (Action == EBattleOptionsAction::OpenCalibration)
		{
			ActiveModal = EActiveModal::Calibration;
			if (HUDWidget)
			{
				HUDWidget->ShowCalibration(CurrentClockSeconds());
			}
			PlayUISound(EBattleSoundCue::MenuConfirm);
		}
		else if (Action == EBattleOptionsAction::RetreatToCamp)
		{
			ApplyOptionsSettings();
			if (UAscendantCampaignSubsystem* CampaignSub = GetCampaignSubsystem())
			{
				if (CampaignSub->HasActiveFieldEncounter())
				{
					CampaignSub->CompleteFieldBattleDefeatOrRetreat(false);
					CampaignSub->RequestReturnToField();
					MenuModel.Close();
					ActiveModal = EActiveModal::None;
					if (HUDWidget)
					{
						HUDWidget->CloseModal();
					}
					OnMenuChanged();
					PlayUISound(EBattleSoundCue::MenuConfirm);
					TravelToFieldLevel();
					return;
				}
			}
			OpenCampModal();
			PlayUISound(EBattleSoundCue::MenuConfirm);
		}
		else if (Action == EBattleOptionsAction::Close)
		{
			CloseOptionsAndApply();
			PlayUISound(EBattleSoundCue::MenuConfirm);
		}
		else
		{
			if (SelectedRow == EBattleOptionRow::TimingAssist
				|| SelectedRow == EBattleOptionRow::AutoStrike
				|| SelectedRow == EBattleOptionRow::AudioBeatGuide
				|| SelectedRow == EBattleOptionRow::AscendCinematics)
			{
				PlayUISound(EBattleSoundCue::MenuConfirm);
			}
			ShowOptionsModalInHUD();
		}
		return;
	}

	if (ActiveModal == EActiveModal::Camp)
	{
		const UAscendantCampaignSubsystem* CampaignSub = GetCampaignSubsystem();
		if (!CampaignSub)
		{
			return;
		}
		TArray<FHeroCampaignSpec> Heroes;
		TArray<FBattleItemSpec> Catalog;
		TArray<FEncounterCampaignSpec> Encounters;
		TArray<FBattleGearSpec> GearCatalog;
		ExtractCampaignCoreSpecs(CampaignSub, Heroes, Catalog, Encounters, GearCatalog);

		const FBattleCampAction Action = CampModel.Confirm(CampaignSub->GetState(), Heroes, Catalog, Encounters, GearCatalog);
		ExecuteCampAction(Action);
		return;
	}

	if (ActiveModal == EActiveModal::Results)
	{
		const int32 ChosenBtn = (HUDWidget && HUDWidget->GetResultsWidget())
			? HUDWidget->GetResultsWidget()->GetSelectedActionIndex()
			: SelectedResultsButton;
		PlayUISound(EBattleSoundCue::MenuConfirm);

		if (ActiveDirector && IsCampaignResultsActive(ActiveDirector))
		{
			UAscendantCampaignSubsystem* CampaignSub = GetCampaignSubsystem();
			const bool bVictory = (ActiveDirector->GetSimulation().GetPhase() == EBattlePhase::Victory);
			const bool bFieldEncounter = (CampaignSub != nullptr && CampaignSub->HasActiveFieldEncounter());

			if (bFieldEncounter)
			{
				if (ChosenBtn == 0)
				{
					CampaignSub->RequestReturnToField();
					ActiveModal = EActiveModal::None;
					if (HUDWidget)
					{
						HUDWidget->CloseModal();
					}
					OnMenuChanged();
					TravelToFieldLevel();
					return;
				}
				if (ChosenBtn == 1)
				{
					OpenCampModal();
					return;
				}
				return;
			}

			if (bVictory && ActiveDirector->HasCampaignVictorySummary())
			{
				if (ChosenBtn == 0)
				{
					if (CampaignSub)
					{
						const int32 NextIdx = CampaignSub->GetState().ActiveEncounterIndex + 1;
						if (ActiveDirector->LaunchCampaignEncounter(NextIdx))
						{
							return;
						}
					}
					ShowResultsForCurrentBattle();
					return;
				}
				if (ChosenBtn == 1)
				{
					OpenCampModal();
					return;
				}
			}
			else if (!bVictory && ChosenBtn == 1)
			{
				OpenCampModal();
				return;
			}
		}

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
			PlayUISound(EBattleSoundCue::MenuConfirm);
			return;
		}

		const EBattleMenuStep PrevStep = MenuModel.GetStep();
		const TOptional<FBattleCommandChoice> Choice = MenuModel.Confirm(ActiveDirector->GetSimulation());
		OnMenuChanged();
		if (Choice.IsSet() || MenuModel.GetStep() != PrevStep)
		{
			PlayUISound(EBattleSoundCue::MenuConfirm);
		}
		if (Choice.IsSet())
		{
			if (Choice->Command == EBattleCommand::Item)
			{
				ActiveDirector->SubmitItemCommand(Choice->ItemSlotIndex, Choice->TargetIndex);
			}
			else if (Choice->Command == EBattleCommand::Magic)
			{
				ActiveDirector->SubmitSpellCommand(Choice->SpellIndex, Choice->TargetIndex);
			}
			else
			{
				ActiveDirector->SubmitCommand(Choice->Command, Choice->TargetIndex);
			}
		}
	}
	else if (FlowState == EBattleFlowState::Finished)
	{
		PlayUISound(EBattleSoundCue::MenuConfirm);
		ActiveDirector->RestartBattle();
	}
}

void ABattlePlayerController::HandleBack()
{
	if (ActiveModal == EActiveModal::Calibration)
	{
		ActiveModal = EActiveModal::Options;
		ShowOptionsModalInHUD();
		PlayUISound(EBattleSoundCue::MenuBack);
		return;
	}

	if (ActiveModal == EActiveModal::Options)
	{
		CloseOptionsAndApply();
		PlayUISound(EBattleSoundCue::MenuBack);
		return;
	}

	if (ActiveModal == EActiveModal::Camp)
	{
		const FBattleCampAction Action = CampModel.Back();
		ExecuteCampAction(Action);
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

	if (ActiveDirector->IsCinematicActive())
	{
		ActiveDirector->SkipActiveCinematic();
		PlayUISound(EBattleSoundCue::MenuBack);
		return;
	}

	if (ActiveDirector->GetFlowState() == EBattleFlowState::AwaitingCommand)
	{
		if (MenuModel.Back())
		{
			OnMenuChanged();
			PlayUISound(EBattleSoundCue::MenuBack);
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

void ABattlePlayerController::OnMouseStrike()
{
	if (ActiveModal != EActiveModal::None)
	{
		return;
	}

	ABattleDirector* ActiveDirector = ResolveAndBindDirector();
	if (ActiveDirector && ActiveDirector->GetFlowState() == EBattleFlowState::Striking)
	{
		OnStrike();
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
					const int32 PrevButton = CalibWidget->GetSelectedPostRunButton();
					CalibWidget->MovePostRunSelection(StepDelta);
					if (CalibWidget->GetSelectedPostRunButton() != PrevButton)
					{
						PlayUISound(EBattleSoundCue::MenuNavigate);
					}
				}
			}
		}
		return;
	}

	if (ActiveModal == EActiveModal::Results)
	{
		if (UBattleResultsWidget* ResWidget = HUDWidget ? HUDWidget->GetResultsWidget() : nullptr)
		{
			const int32 StepDelta = (DeltaX != 0) ? DeltaX : DeltaY;
			if (StepDelta != 0)
			{
				const int32 PrevButton = ResWidget->GetSelectedActionIndex();
				ResWidget->MoveSelection(StepDelta);
				SelectedResultsButton = ResWidget->GetSelectedActionIndex();
				if (SelectedResultsButton != PrevButton)
				{
					PlayUISound(EBattleSoundCue::MenuNavigate);
				}
			}
		}
		return;
	}

	if (ActiveModal == EActiveModal::Camp)
	{
		const UAscendantCampaignSubsystem* CampaignSub = GetCampaignSubsystem();
		if (!CampaignSub)
		{
			return;
		}
		TArray<FHeroCampaignSpec> Heroes;
		TArray<FBattleItemSpec> Catalog;
		TArray<FEncounterCampaignSpec> Encounters;
		TArray<FBattleGearSpec> GearCatalog;
		ExtractCampaignCoreSpecs(CampaignSub, Heroes, Catalog, Encounters, GearCatalog);

		bool bChanged = false;
		if (DeltaY != 0)
		{
			const int32 PrevRow = CampModel.GetSelectedRow();
			const int32 PrevSub = CampModel.GetSelectedSubIndex();
			CampModel.MoveRow(DeltaY, CampaignSub->GetState(), Heroes, Catalog, Encounters, GearCatalog);
			bChanged = (CampModel.GetSelectedRow() != PrevRow) || (CampModel.GetSelectedSubIndex() != PrevSub);
		}
		else if (DeltaX != 0)
		{
			const int32 PrevSub = CampModel.GetSelectedSubIndex();
			CampModel.MoveSubOption(DeltaX, CampaignSub->GetState(), Heroes, Catalog, Encounters, GearCatalog);
			bChanged = (CampModel.GetSelectedSubIndex() != PrevSub);
		}

		if (bChanged)
		{
			PlayUISound(EBattleSoundCue::MenuNavigate);
			RefreshCampModal();
		}
		return;
	}

	if (ActiveModal == EActiveModal::Options)
	{
		bool bChanged = false;
		if (DeltaY != 0)
		{
			const int32 PrevIndex = OptionsModel.GetSelectedIndex();
			OptionsModel.MoveSelection(DeltaY);
			bChanged = (OptionsModel.GetSelectedIndex() != PrevIndex);
		}
		else if (DeltaX != 0)
		{
			const bool bPrevAssist = OptionsModel.IsTimingAssistEnabled();
			const bool bPrevAuto = OptionsModel.IsAutoStrikeEnabled();
			const bool bPrevBeatGuide = OptionsModel.IsAudioBeatGuideEnabled();
			const EAscendCinematicMode PrevCineMode = OptionsModel.GetAscendCinematicMode();
			const int32 PrevMusic = OptionsModel.GetMusicVolumePercent();
			const int32 PrevSfx = OptionsModel.GetSfxVolumePercent();
			const float PrevLatency = OptionsModel.GetLatencyOffsetMs();

			OptionsModel.Adjust(DeltaX);
			bChanged = (OptionsModel.IsTimingAssistEnabled() != bPrevAssist)
				|| (OptionsModel.IsAutoStrikeEnabled() != bPrevAuto)
				|| (OptionsModel.IsAudioBeatGuideEnabled() != bPrevBeatGuide)
				|| (OptionsModel.GetAscendCinematicMode() != PrevCineMode)
				|| (OptionsModel.GetMusicVolumePercent() != PrevMusic)
				|| (OptionsModel.GetSfxVolumePercent() != PrevSfx)
				|| !FMath::IsNearlyEqual(OptionsModel.GetLatencyOffsetMs(), PrevLatency, 1e-3f);

			if (bChanged)
			{
				SyncLiveAudioOptions();
			}
		}
		if (bChanged)
		{
			PlayUISound(EBattleSoundCue::MenuNavigate);
		}
		ShowOptionsModalInHUD();
		return;
	}

	ABattleDirector* ActiveDirector = ResolveAndBindDirector();
	if (!ActiveDirector || ActiveDirector->GetFlowState() != EBattleFlowState::AwaitingCommand)
	{
		return;
	}

	const EBattleMenuStep Step = MenuModel.GetStep();
	if (Step == EBattleMenuStep::ChooseCommand)
	{
		if (DeltaY != 0)
		{
			const int32 PrevOption = MenuModel.GetSelectedOption();
			MenuModel.MoveSelection(DeltaY);
			OnMenuChanged();
			if (MenuModel.GetSelectedOption() != PrevOption)
			{
				PlayUISound(EBattleSoundCue::MenuNavigate);
			}
		}
	}
	else if (Step == EBattleMenuStep::ChooseItem)
	{
		if (DeltaY != 0)
		{
			const int32 PrevItemRow = MenuModel.GetSelectedItemRow();
			MenuModel.MoveSelection(DeltaY);
			OnMenuChanged();
			if (MenuModel.GetSelectedItemRow() != PrevItemRow)
			{
				PlayUISound(EBattleSoundCue::MenuNavigate);
			}
		}
	}
	else if (Step == EBattleMenuStep::ChooseSpell)
	{
		if (DeltaY != 0)
		{
			const int32 PrevSpellRow = MenuModel.GetSelectedSpellRow();
			MenuModel.MoveSelection(DeltaY);
			OnMenuChanged();
			if (MenuModel.GetSelectedSpellRow() != PrevSpellRow)
			{
				PlayUISound(EBattleSoundCue::MenuNavigate);
			}
		}
	}
	else if (Step == EBattleMenuStep::ChooseTarget || Step == EBattleMenuStep::ChooseAllyTarget)
	{
		const int32 StepDelta = (DeltaY != 0) ? DeltaY : DeltaX;
		if (StepDelta != 0)
		{
			const int32 PrevTarget = MenuModel.GetSelectedTargetSlot();
			MenuModel.MoveSelection(StepDelta);
			OnMenuChanged();
			if (MenuModel.GetSelectedTargetSlot() != PrevTarget)
			{
				PlayUISound(EBattleSoundCue::MenuNavigate);
			}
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
		ShowOptionsModalInHUD();
		PlayUISound(EBattleSoundCue::MenuBack);
		return;
	}

	if (ActiveModal == EActiveModal::Options)
	{
		CloseOptionsAndApply();
		PlayUISound(EBattleSoundCue::MenuBack);
		return;
	}

	if (ActiveModal == EActiveModal::Camp)
	{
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
