#include "Battle/BattleDirector.h"
#include "Blueprint/WidgetTree.h"
#include "Campaign/AscendantCampaignSubsystem.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Data/BattleCampaignDefinitions.h"
#include "Data/BattleDefinitions.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EnhancedActionKeyMapping.h"
#include "Field/FieldGuardianActor.h"
#include "Field/FieldHeroCharacter.h"
#include "Field/FieldReliquaryActor.h"
#include "Field/FieldSanctumLayout.h"
#include "Field/FieldShrineActor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Game/AscendantFieldGameMode.h"
#include "Game/BattlePlayerController.h"
#include "Game/FieldPlayerController.h"
#include "Input/AscendantInputSettings.h"
#include "Input/FieldInputConfig.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Misc/AutomationTest.h"
#include "Settings/AscendantUserSettings.h"
#include "UI/BattleCalibrationWidget.h"
#include "UI/BattleCampModel.h"
#include "UI/BattleCampWidget.h"
#include "UI/BattleCommandMenuWidget.h"
#include "UI/BattleHUDWidget.h"
#include "UI/BattleOptionsModel.h"
#include "UI/BattleOptionsWidget.h"
#include "UI/BattleResultsWidget.h"
#include "UI/BattleText.h"
#include "UI/FieldHUDWidget.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FScopedFieldLoopWorld
	{
		UGameInstance* GameInstance = nullptr;
		UWorld* World = nullptr;
		uint64 SavedFrameCounter = 0;

		bool Create(const TCHAR* InUrlOptions = TEXT("?NoField"))
		{
			if (!GEngine)
			{
				return false;
			}
			GameInstance = NewObject<UGameInstance>(GEngine);
			World = UWorld::CreateWorld(EWorldType::Game, false);
			if (!GameInstance || !World)
			{
				return false;
			}
			World->bShouldSimulatePhysics = false;
			FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
			Ctx.OwningGameInstance = GameInstance;
			World->SetGameInstance(GameInstance);
			Ctx.SetCurrentWorld(World);
			GameInstance->Init();

			SavedFrameCounter = GFrameCounter;
			const FString UrlStr = FString::Printf(
				TEXT("/Engine/Maps/Entry?Game=/Script/AscendantGame.AscendantFieldGameMode%s"),
				InUrlOptions ? InUrlOptions : TEXT(""));
			FURL TravelURL(nullptr, *UrlStr, TRAVEL_Absolute);
			World->SetGameMode(TravelURL);
			World->InitializeActorsForPlay(TravelURL);
			World->BeginPlay();
			return World->HasBegunPlay();
		}

		void Tick(float DeltaSeconds)
		{
			if (World)
			{
				World->Tick(LEVELTICK_All, DeltaSeconds);
				++GFrameCounter;
			}
		}

		~FScopedFieldLoopWorld()
		{
			if (World)
			{
				if (World->HasBegunPlay())
				{
					World->BeginTearingDown();
					World->EndPlay(EEndPlayReason::Quit);
				}
				GFrameCounter = SavedFrameCounter;
				if (GameInstance)
				{
					GameInstance->Shutdown();
				}
				if (GEngine)
				{
					GEngine->DestroyWorldContext(World);
				}
				World->DestroyWorld(false);
				World = nullptr;
			}
		}
	};

	struct FScopedFieldSaveGuard
	{
		UAscendantCampaignSubsystem* Subsystem = nullptr;

		FScopedFieldSaveGuard(UAscendantCampaignSubsystem* InSub, const TCHAR* InPrefix)
			: Subsystem(InSub)
		{
			if (Subsystem)
			{
				Subsystem->SetSlotPrefixForTesting(InPrefix);
				CleanAll();
			}
		}

		void CleanAll() const
		{
			if (Subsystem)
			{
				for (int32 Slot = 0; Slot < UAscendantCampaignSubsystem::NumSaveSlots; ++Slot)
				{
					Subsystem->DeleteSlot(Slot);
				}
			}
		}

		~FScopedFieldSaveGuard()
		{
			CleanAll();
		}
	};

	struct FScopedFieldUserSettingsRestore
	{
		UAscendantUserSettings* Settings = nullptr;
		float SavedLatencyMs = 0.0f;
		bool bSavedTimingAssist = false;
		bool bSavedAutoStrike = false;
		int32 SavedMusicVolumePercent = UAscendantUserSettings::DefaultMusicVolumePercent;
		int32 SavedSfxVolumePercent = UAscendantUserSettings::DefaultSfxVolumePercent;
		bool bSavedAudioBeatGuide = true;
		EAscendCinematicMode SavedAscendCinematicMode = EAscendCinematicMode::Full;

		FScopedFieldUserSettingsRestore()
			: Settings(UAscendantUserSettings::Get())
		{
			if (Settings)
			{
				SavedLatencyMs = Settings->GetInputLatencyOffsetMs();
				bSavedTimingAssist = Settings->IsTimingAssistEnabled();
				bSavedAutoStrike = Settings->IsAutoStrikeEnabled();
				SavedMusicVolumePercent = Settings->GetMusicVolumePercent();
				SavedSfxVolumePercent = Settings->GetSfxVolumePercent();
				bSavedAudioBeatGuide = Settings->IsAudioBeatGuideEnabled();
				SavedAscendCinematicMode = Settings->GetAscendCinematicMode();
			}
		}

		~FScopedFieldUserSettingsRestore()
		{
			if (Settings)
			{
				Settings->SetInputLatencyOffsetMs(SavedLatencyMs);
				Settings->SetTimingAssistEnabled(bSavedTimingAssist);
				Settings->SetAutoStrikeEnabled(bSavedAutoStrike);
				Settings->SetMusicVolumePercent(SavedMusicVolumePercent);
				Settings->SetSfxVolumePercent(SavedSfxVolumePercent);
				Settings->SetAudioBeatGuideEnabled(bSavedAudioBeatGuide);
				Settings->SetAscendCinematicMode(SavedAscendCinematicMode);
				Settings->SaveSettings();
			}
		}
	};

	UCampaignDefinition* MakeFieldLoopCampaign()
	{
		using namespace AscendantTestFixtures;
		UBattleEncounterDefinition* Enc0 = MakeTransientEncounter(2, 1, 11);
		UBattleEncounterDefinition* Enc1 = MakeTransientEncounter(2, 1, 22);
		Enc1->Party = Enc0->Party;
		UBattleEncounterDefinition* Enc2 = MakeTransientEncounter(2, 1, 33);
		Enc2->Party = Enc0->Party;

		auto MakeItem = [](FName Id, const TCHAR* Name, EBattleConsumableEffect Eff, int32 Pot)
		{
			UBattleItemDefinition* Item = NewObject<UBattleItemDefinition>(GetTransientPackage());
			Item->ItemId = Id;
			Item->DisplayName = FText::FromString(Name);
			Item->Effect = Eff;
			Item->Potency = Pot;
			return Item;
		};

		UBattleItemDefinition* Tonic = MakeItem(TEXT("SunleafTonic"), TEXT("Sunleaf Tonic"), EBattleConsumableEffect::HealHP, 180);
		UBattleItemDefinition* Elixir = MakeItem(TEXT("StarwellElixir"), TEXT("Starwell Elixir"), EBattleConsumableEffect::HealHP, 420);
		UBattleItemDefinition* Draught = MakeItem(TEXT("CinderDraught"), TEXT("Cinder Draught"), EBattleConsumableEffect::RestoreSpirit, 50);
		UBattleItemDefinition* Balm = MakeItem(TEXT("DawnsparkBalm"), TEXT("Dawnspark Balm"), EBattleConsumableEffect::ReviveAlly, 50);

		UCampaignDefinition* Campaign = NewObject<UCampaignDefinition>(GetTransientPackage());
		Campaign->AddItem(Tonic);
		Campaign->AddItem(Elixir);
		Campaign->AddItem(Draught);
		Campaign->AddItem(Balm);
		Campaign->AddStartingItem(Tonic, 2);
		Campaign->AddHeroEntry(Enc0->Party[0], { Enc0->Party[0]->ChainStrikes[0] }, { 1 });
		Campaign->AddHeroEntry(Enc0->Party[1], { Enc0->Party[1]->ChainStrikes[0] }, { 1 });
		Campaign->AddEncounterEntry(TEXT("OuterSteps"), FText::FromString(TEXT("Outer Steps")), 1, Enc0, { Tonic }, { 1 });
		Campaign->AddEncounterEntry(TEXT("ColonnadeWardens"), FText::FromString(TEXT("Colonnade Wardens")), 2, Enc1, {}, {});
		Campaign->AddEncounterEntry(TEXT("ShatteredDaisVanguard"), FText::FromString(TEXT("Shattered Dais Vanguard")), 4, Enc2, {}, {});
		return Campaign;
	}
}

BEGIN_DEFINE_SPEC(FFieldWorldLoopSpec, "Ascendant.Game.Field.WorldLoop", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FFieldWorldLoopSpec)

void FFieldWorldLoopSpec::Define()
{
	It(TEXT("builds UFieldInputConfig with axis movement look sprint interact camp options and modal actions"), [this]()
	{
		const UAscendantInputSettings* Settings = GetDefault<UAscendantInputSettings>();
		if (!TestNotNull(TEXT("Settings CDO exists"), Settings))
		{
			return;
		}

		UFieldInputConfig* Config = UFieldInputConfig::Create(GetTransientPackage(), *Settings);
		if (!TestNotNull(TEXT("FieldInputConfig created"), Config) || !TestNotNull(TEXT("Field Context created"), Config->Context.Get()))
		{
			return;
		}

		TestNotNull(TEXT("Move action valid"), Config->Move.Get());
		TestNotNull(TEXT("Look action valid"), Config->Look.Get());
		TestNotNull(TEXT("LookStick action valid"), Config->LookStick.Get());
		TestNotNull(TEXT("Sprint action valid"), Config->Sprint.Get());
		TestNotNull(TEXT("Interact action valid"), Config->Interact.Get());
		TestNotNull(TEXT("OpenCamp action valid"), Config->OpenCamp.Get());
		TestNotNull(TEXT("OpenOptions action valid"), Config->OpenOptions.Get());
		TestNotNull(TEXT("Confirm action valid"), Config->Confirm.Get());
		TestNotNull(TEXT("Cancel action valid"), Config->Cancel.Get());
		TestNotNull(TEXT("NavigateUp action valid"), Config->NavigateUp.Get());
		TestNotNull(TEXT("NavigateDown action valid"), Config->NavigateDown.Get());
		TestNotNull(TEXT("NavigateLeft action valid"), Config->NavigateLeft.Get());
		TestNotNull(TEXT("NavigateRight action valid"), Config->NavigateRight.Get());

		if (Config->Move)
		{
			TestEqual(TEXT("Move is Axis2D"), Config->Move->ValueType, EInputActionValueType::Axis2D);
			TestFalse(TEXT("Move does not swallow shared Navigate keys"), Config->Move->bConsumeInput);
			TestTrue(TEXT("Move mapped in context"), Config->Context->HasMappingForInputAction(Config->Move));
		}
		if (Config->Look)
		{
			TestEqual(TEXT("Look is Axis2D"), Config->Look->ValueType, EInputActionValueType::Axis2D);
			TestTrue(TEXT("Look mapped in context"), Config->Context->HasMappingForInputAction(Config->Look));
		}
		if (Config->LookStick)
		{
			TestEqual(TEXT("LookStick is Axis2D"), Config->LookStick->ValueType, EInputActionValueType::Axis2D);
			TestFalse(TEXT("LookStick does not consume input"), Config->LookStick->bConsumeInput);
			TestTrue(TEXT("LookStick mapped in context"), Config->Context->HasMappingForInputAction(Config->LookStick));
		}
		bool bLookHasMouse2D = false;
		bool bLookHasGamepadRight2D = false;
		bool bLookStickHasGamepadRight2D = false;
		for (const FEnhancedActionKeyMapping& Mapping : Config->Context->GetMappings())
		{
			if (Mapping.Action == Config->Look)
			{
				bLookHasMouse2D |= (Mapping.Key == EKeys::Mouse2D);
				bLookHasGamepadRight2D |= (Mapping.Key == EKeys::Gamepad_Right2D);
			}
			else if (Mapping.Action == Config->LookStick)
			{
				bLookStickHasGamepadRight2D |= (Mapping.Key == EKeys::Gamepad_Right2D);
			}
		}
		TestTrue(TEXT("Look maps Mouse2D"), bLookHasMouse2D);
		TestFalse(TEXT("Look does not map Gamepad_Right2D"), bLookHasGamepadRight2D);
		TestTrue(TEXT("LookStick maps Gamepad_Right2D"), bLookStickHasGamepadRight2D);
		if (Config->Sprint)
		{
			TestEqual(TEXT("Sprint is Boolean"), Config->Sprint->ValueType, EInputActionValueType::Boolean);
			TestFalse(TEXT("Sprint does not swallow LeftShoulder"), Config->Sprint->bConsumeInput);
			TestTrue(TEXT("Sprint mapped in context"), Config->Context->HasMappingForInputAction(Config->Sprint));
		}
		if (Config->Interact)
		{
			TestFalse(TEXT("Interact does not swallow Camp tab E"), Config->Interact->bConsumeInput);
			TestTrue(TEXT("Interact mapped in context"), Config->Context->HasMappingForInputAction(Config->Interact));
		}
		if (Config->OpenCamp)
		{
			TestTrue(TEXT("OpenCamp mapped in context"), Config->Context->HasMappingForInputAction(Config->OpenCamp));
		}
		if (Config->OpenOptions)
		{
			TestFalse(TEXT("OpenOptions does not swallow Cancel Escape"), Config->OpenOptions->bConsumeInput);
			TestTrue(TEXT("OpenOptions mapped in context"), Config->Context->HasMappingForInputAction(Config->OpenOptions));
		}
	});

	It(TEXT("respects NoField URL option on AscendantFieldGameMode"), [this]()
	{
		FScopedFieldLoopWorld TestWorld;
		if (!TestTrue(TEXT("Created NoField world"), TestWorld.Create(TEXT("?NoField"))))
		{
			return;
		}
		AAscendantFieldGameMode* FieldGM = Cast<AAscendantFieldGameMode>(TestWorld.World->GetAuthGameMode());
		if (!TestNotNull(TEXT("AscendantFieldGameMode active"), FieldGM))
		{
			return;
		}
		TestNull(TEXT("Stage not spawned with NoField"), FieldGM->GetStage());
		TestNull(TEXT("Shrine not spawned with NoField"), FieldGM->GetShrine());
		TestEqual(TEXT("Reliquaries empty with NoField"), FieldGM->GetReliquaries().Num(), 0);
		TestEqual(TEXT("Guardians empty with NoField"), FieldGM->GetGuardians().Num(), 0);
	});

	It(TEXT("runs Shrine rest Reliquary pickup Field Camp Save Load Options and 0x55s Guardian engage transition"), [this]()
	{
		FScopedFieldLoopWorld TestWorld;
		if (!TestTrue(TEXT("Created field loop world"), TestWorld.Create(TEXT(""))))
		{
			return;
		}

		UAscendantCampaignSubsystem* Sub = TestWorld.GameInstance->GetSubsystem<UAscendantCampaignSubsystem>();
		if (!TestNotNull(TEXT("CampaignSubsystem valid"), Sub))
		{
			return;
		}
		FScopedFieldSaveGuard SaveGuard(Sub, TEXT("AscendantTest_FieldLoop_"));
		Sub->InitializeWithDefinition(MakeFieldLoopCampaign());

		AAscendantFieldGameMode* FieldGM = Cast<AAscendantFieldGameMode>(TestWorld.World->GetAuthGameMode());
		if (!TestNotNull(TEXT("AscendantFieldGameMode active"), FieldGM))
		{
			return;
		}
		FieldGM->RefreshWorldActorsFromCampaign();

		AFieldPlayerController* PC = TestWorld.World->SpawnActor<AFieldPlayerController>();
		AFieldHeroCharacter* Hero = TestWorld.World->SpawnActor<AFieldHeroCharacter>(
			FFieldSanctumLayout::GetShrineSpawnLocation(),
			FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("FieldPlayerController spawned"), PC) || !TestNotNull(TEXT("FieldHeroCharacter spawned"), Hero))
		{
			return;
		}
		PC->Possess(Hero);
		TestNotNull(TEXT("FieldHUDWidget initialized"), PC->GetHUDWidget());

		// 1. Injure Hero 0 then interact with Sanctum Rest Shrine
		const int32 MaxHP = Sub->GetState().Party[0].CurrentHP;
		Sub->GetMutableStateForTesting().Party[0].CurrentHP = 50;
		TestEqual(
			TEXT("Shrine prompt uses localized BattleText"),
			FieldGM->GetShrine()->GetInteractPrompt().ToString(),
			BattleText::Get(TEXT("Field_Prompt_Shrine")).ToString());
		PC->HandleShrineInteract(FieldGM->GetShrine());
		TestEqual(TEXT("Shrine restored full HP"), Sub->GetState().Party[0].CurrentHP, MaxHP);
		TestNearlyEqual(TEXT("Shrine reset Threat to zero"), PC->GetThreatModel().GetThreatMeter(), 0.0f);
		if (UFieldHUDWidget* HUD = PC->GetHUDWidget())
		{
			TestTrue(TEXT("Shrine rest toast visible"), HUD->IsToastVisible());
			TestEqual(TEXT("Party strip shows 2 heroes"), HUD->GetPartyRowCount(), 2);
		}

		// 2. Open Reliquary 0 -> grants 2x SunleafTonic
		TestTrue(TEXT("Has 3 reliquaries"), FieldGM->GetReliquaries().Num() == 3);
		PC->HandleReliquaryInteract(FieldGM->GetReliquaries()[0]);
		TestTrue(TEXT("Reliquary 0 marked opened in campaign"), Sub->HasOpenedReliquary(TEXT("Reliquary_Forecourt")));
		TestTrue(TEXT("Reliquary 0 actor marked opened"), FieldGM->GetReliquaries()[0]->IsOpened());
		TestEqual(TEXT("Pouch gained 2 Tonics to 4"), FBattleProgression::TotalPouchCount(Sub->GetState().Inventory), 4);

		// 3. Reliquary pouch-full guard preserves unopened state when pouch has insufficient capacity
		Sub->GetMutableStateForTesting().Inventory[0].Quantity = BattleRules::MaxPouchItems - 1;
		PC->HandleReliquaryInteract(FieldGM->GetReliquaries()[1]);
		TestFalse(TEXT("Reliquary 1 stays unopened when pouch lacks slots"), Sub->HasOpenedReliquary(TEXT("Reliquary_Colonnade")));
		TestFalse(TEXT("Reliquary 1 actor stays unopened"), FieldGM->GetReliquaries()[1]->IsOpened());
		Sub->GetMutableStateForTesting().Inventory[0].Quantity = 4;

		// 4. Field Camp Save & Load teleports hero and refreshes world actors
		const FVector SavedLoc(4100.0, 40.0, 240.0);
		Hero->SetActorLocationAndRotation(SavedLoc, FRotator(0.0, 45.0, 0.0));
		PC->AdvanceFieldSimulationForTesting(0.033f);
		// Walk 700 cm in OuterSteps to build Threat above 0
		Hero->SetActorLocation(SavedLoc + FVector(700.0, 0.0, 0.0));
		PC->AdvanceFieldSimulationForTesting(0.10f);
		const float SavedThreat = PC->GetThreatModel().GetThreatMeter();
		TestTrue(TEXT("Threat accumulated in OuterSteps before Save"), SavedThreat > 0.1f);

		PC->OpenCampModal();
		TestTrue(TEXT("Camp modal opened"), PC->IsCampModalOpen());
		TestTrue(TEXT("Hero frozen while Camp open"), Hero->IsMovementFrozen());
		// Switch to SaveLoad tab (PartyChains -> Armory -> PouchRest -> Encounters -> SaveLoad)
		PC->SwitchCampTab(1);
		PC->SwitchCampTab(1);
		PC->SwitchCampTab(1);
		PC->SwitchCampTab(1);
		TestEqual(TEXT("Camp on SaveLoad tab"), PC->GetCampModel().GetActiveTab(), EBattleCampTab::SaveLoad);
		// Row 0 Sub 0 = Save Slot 1
		PC->HandleConfirm();
		TestTrue(TEXT("Slot 0 occupied after Camp Save"), Sub->GetSlotSummary(0).bOccupied);
		// Close Camp, open Reliquary 1, move elsewhere, then StartNewCampaign via Camp and Load Slot 0
		PC->HandleBack();
		TestFalse(TEXT("Camp closed cleanly"), PC->IsCampModalOpen());

		PC->HandleReliquaryInteract(FieldGM->GetReliquaries()[1]);
		TestTrue(TEXT("Reliquary 1 opened prior to Load"), FieldGM->GetReliquaries()[1]->IsOpened());
		Hero->SetActorLocation(FFieldSanctumLayout::GetShrineSpawnLocation());

		PC->OpenCampModal();
		PC->SwitchCampTab(-1); // Back to SaveLoad tab
		PC->OnNavigate(1, 0); // Sub 1 = Load
		PC->HandleConfirm();
		TestTrue(TEXT("Hero teleported back to saved OuterSteps location"), Hero->GetActorLocation().Equals(SavedLoc + FVector(700.0, 0.0, 0.0), 1.0));
		TestTrue(TEXT("Reliquary 0 remains opened after Load"), FieldGM->GetReliquaries()[0]->IsOpened());
		TestFalse(TEXT("Reliquary 1 reverted to unopened after Load"), FieldGM->GetReliquaries()[1]->IsOpened());
		TestNearlyEqual(TEXT("Threat restored after Load"), PC->GetThreatModel().GetThreatMeter(), SavedThreat, 0.01f);
		TestTrue(TEXT("Post-load grace window active"), PC->GetThreatModel().IsInGracePeriod());
		PC->HandleBack();
		TestFalse(TEXT("Camp closed after Load"), PC->IsCampModalOpen());

		// 5. Options modal open/close without RetreatToCamp on field & mouse Apply from Calibration
		{
			FScopedFieldUserSettingsRestore UserSettingsGuard;
			PC->OpenOptionsModal();
			TestTrue(TEXT("Options modal opened"), PC->IsOptionsModalOpen());
			TestFalse(TEXT("RetreatToCamp row disabled on field"), PC->GetOptionsModel().IsRowEnabled(static_cast<int32>(EBattleOptionRow::RetreatToCamp)));
			const bool bInitialAssist = PC->GetOptionsModel().IsTimingAssistEnabled();
			PC->HandleConfirm(); // Toggle Timing Assist
			TestNotEqual(TEXT("Options confirm toggled Timing Assist"), PC->GetOptionsModel().IsTimingAssistEnabled(), bInitialAssist);
			PC->HandleConfirm(); // Restore original setting

			// Navigate to Calibrate (row 7) and verify OnApplyClicked + ApplyButton apply latency and return to Options
			PC->OnNavigate(0, 7);
			TestEqual(TEXT("Selected Calibrate row"), PC->GetOptionsModel().GetSelectedRow(), EBattleOptionRow::Calibrate);
			PC->HandleConfirm();
			TestTrue(TEXT("Calibration modal opened from Field Options"), PC->IsCalibrationModalOpen());

			if (UBattleCalibrationWidget* CalibWidget = PC->GetHUDWidget() ? PC->GetHUDWidget()->GetCalibrationWidget() : nullptr)
			{
				TestTrue(TEXT("Field Calibration OnApplyClicked delegate bound"), CalibWidget->OnApplyClicked.IsBound());

				const double BaseClock = 100.0;
				CalibWidget->StartCalibration(BaseClock);
				for (int32 PulseIdx = 0; PulseIdx < 5; ++PulseIdx)
				{
					CalibWidget->RecordPress(BaseClock + CalibWidget->GetCalibration().PulseTime(PulseIdx) + 0.025);
				}
				CalibWidget->SetClock(BaseClock + CalibWidget->GetCalibration().TotalDuration());
				TestTrue(TEXT("Field calibration completed with result"), CalibWidget->IsComplete() && CalibWidget->GetCalibration().HasResult());

				if (UBattleClickButton* ApplyBtn = CalibWidget->WidgetTree ? CalibWidget->WidgetTree->FindWidget<UBattleClickButton>(TEXT("ApplyButton")) : nullptr)
				{
					ApplyBtn->OnClicked.Broadcast();
				}
				else
				{
					CalibWidget->OnApplyClicked.ExecuteIfBound();
				}
				TestFalse(TEXT("Calibration modal closed after mouse Apply"), PC->IsCalibrationModalOpen());
				TestTrue(TEXT("Returned to Options modal after mouse Apply"), PC->IsOptionsModalOpen());
				TestNearlyEqual(TEXT("Calibrated 25 ms applied to OptionsModel"), PC->GetOptionsModel().GetLatencyOffsetMs(), 25.0f, 0.5f);

				// Also verify direct OnApplyClicked execution applies a new sample cleanly
				PC->HandleConfirm();
				TestTrue(TEXT("Re-entered Calibration modal"), PC->IsCalibrationModalOpen());
				CalibWidget->StartCalibration(BaseClock);
				for (int32 PulseIdx = 0; PulseIdx < 5; ++PulseIdx)
				{
					CalibWidget->RecordPress(BaseClock + CalibWidget->GetCalibration().PulseTime(PulseIdx) + 0.015);
				}
				CalibWidget->SetClock(BaseClock + CalibWidget->GetCalibration().TotalDuration());
				CalibWidget->OnApplyClicked.ExecuteIfBound();
				TestFalse(TEXT("Calibration modal closed after OnApplyClicked"), PC->IsCalibrationModalOpen());
				TestTrue(TEXT("Returned to Options modal after OnApplyClicked"), PC->IsOptionsModalOpen());
				TestNearlyEqual(TEXT("Calibrated 15 ms applied via OnApplyClicked"), PC->GetOptionsModel().GetLatencyOffsetMs(), 15.0f, 0.5f);
			}

			PC->HandleBack();
			TestFalse(TEXT("Options modal closed cleanly"), PC->IsOptionsModalOpen());
		}

		// 6. Locked Guardian 1 cannot be engaged before OuterSteps is cleared
		TestTrue(TEXT("Has 3 guardians"), FieldGM->GetGuardians().Num() == 3);
		TestEqual(
			TEXT("Locked guardian prompt matches BattleText"),
			FieldGM->GetGuardians()[1]->GetInteractPrompt().ToString(),
			BattleText::Get(TEXT("Field_Prompt_GuardianLocked")).ToString());
		bool bTraveledToBattle = false;
		PC->SetTravelToBattleOverride([&bTraveledToBattle]() { bTraveledToBattle = true; });
		PC->HandleGuardianInteract(FieldGM->GetGuardians()[1]);
		TestFalse(TEXT("Locked Guardian 1 does not start battle transition"), PC->IsBattleTransitionActive());

		// 7. Engaging unlocked Guardian 0 runs 0.55s transition and calls BeginFieldEncounter + travel
		Hero->SetActorLocation(FVector(4950.0, 0.0, 240.0));
		PC->HandleGuardianInteract(FieldGM->GetGuardians()[0]);
		TestTrue(TEXT("Battle transition started"), PC->IsBattleTransitionActive());
		TestTrue(TEXT("Hero movement frozen during transition"), Hero->IsMovementFrozen());
		for (int32 Step = 0; Step < 25 && !bTraveledToBattle; ++Step)
		{
			PC->AdvanceFieldSimulationForTesting(0.033f);
		}
		TestTrue(TEXT("Battle travel callback fired after 0x55s"), bTraveledToBattle);
		TestTrue(TEXT("CampaignSubsystem recorded active field encounter"), Sub->HasActiveFieldEncounter());
		TestEqual(TEXT("Active encounter index is 0"), Sub->GetState().ActiveEncounterIndex, 0);
	});

	It(TEXT("updates interact prompt on proximity dispatches HandleInteract expires toast and triggers roaming Threat encounter"), [this]()
	{
		FScopedFieldLoopWorld TestWorld;
		if (!TestTrue(TEXT("Created proximity and threat loop world"), TestWorld.Create(TEXT(""))))
		{
			return;
		}

		UAscendantCampaignSubsystem* Sub = TestWorld.GameInstance->GetSubsystem<UAscendantCampaignSubsystem>();
		if (!TestNotNull(TEXT("CampaignSubsystem valid"), Sub))
		{
			return;
		}
		FScopedFieldSaveGuard SaveGuard(Sub, TEXT("AscendantTest_FieldThreatLoop_"));
		Sub->InitializeWithDefinition(MakeFieldLoopCampaign());

		AAscendantFieldGameMode* FieldGM = Cast<AAscendantFieldGameMode>(TestWorld.World->GetAuthGameMode());
		if (!TestNotNull(TEXT("AscendantFieldGameMode active"), FieldGM))
		{
			return;
		}
		FieldGM->RefreshWorldActorsFromCampaign();

		AFieldPlayerController* PC = TestWorld.World->SpawnActor<AFieldPlayerController>();
		AFieldHeroCharacter* Hero = TestWorld.World->SpawnActor<AFieldHeroCharacter>(
			FFieldSanctumLayout::GetShrineLocation() + FVector(-140.0, 0.0, 92.0),
			FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("FieldPlayerController spawned"), PC) || !TestNotNull(TEXT("FieldHeroCharacter spawned"), Hero))
		{
			return;
		}
		PC->Possess(Hero);

		// Proximity to Shrine shows [E] prompt and HandleInteract restores HP
		const int32 MaxHP = Sub->GetState().Party[0].CurrentHP;
		Sub->GetMutableStateForTesting().Party[0].CurrentHP = 35;
		PC->AdvanceFieldSimulationForTesting(0.033f);
		if (UFieldHUDWidget* HUD = PC->GetHUDWidget())
		{
			TestTrue(TEXT("Interact prompt visible near Shrine"), HUD->IsInteractPromptVisible());
			TestEqual(
				TEXT("Interact prompt shows Shrine text"),
				HUD->GetInteractPromptText().ToString(),
				BattleText::Get(TEXT("Field_Prompt_Shrine")).ToString());
		}

		PC->HandleInteract();
		TestEqual(TEXT("HandleInteract healed Hero 0 via Shrine"), Sub->GetState().Party[0].CurrentHP, MaxHP);
		if (UFieldHUDWidget* HUD = PC->GetHUDWidget())
		{
			TestTrue(TEXT("Shrine toast visible after HandleInteract"), HUD->IsToastVisible());
			for (int32 Step = 0; Step < 30; ++Step)
			{
				PC->AdvanceFieldSimulationForTesting(0.10f);
			}
			TestFalse(TEXT("Toast expires after 2x6s duration"), HUD->IsToastVisible());
		}

		// Moving away hides prompt
		Hero->SetActorLocation(FFieldSanctumLayout::GetShrineSpawnLocation());
		PC->AdvanceFieldSimulationForTesting(0.033f);
		if (UFieldHUDWidget* HUD = PC->GetHUDWidget())
		{
			TestFalse(TEXT("Interact prompt hidden when out of range"), HUD->IsInteractPromptVisible());
		}

		// Walking in OuterSteps until Threat reaches 1.0 triggers roaming encounter transition
		bool bRoamingTravelFired = false;
		PC->SetTravelToBattleOverride([&bRoamingTravelFired]() { bRoamingTravelFired = true; });

		FVector WalkPos(2400.0, 0.0, 240.0);
		Hero->SetActorLocation(WalkPos);
		PC->AdvanceFieldSimulationForTesting(0.033f);
		for (int32 Step = 0; Step < 20 && !PC->IsBattleTransitionActive(); ++Step)
		{
			WalkPos.X += 200.0;
			Hero->SetActorLocation(WalkPos);
			PC->AdvanceFieldSimulationForTesting(0.05f);
		}
		TestTrue(TEXT("Roaming Threat 1x0 triggered battle engage transition"), PC->IsBattleTransitionActive());
		for (int32 Step = 0; Step < 25 && !bRoamingTravelFired; ++Step)
		{
			PC->AdvanceFieldSimulationForTesting(0.033f);
		}
		TestTrue(TEXT("Roaming transition completed travel after 0x55s"), bRoamingTravelFired);
		TestTrue(TEXT("Subsystem has active field encounter"), Sub->HasActiveFieldEncounter());
		TestFalse(TEXT("Roaming trigger is not marked as milestone guardian"), Sub->GetFieldReturnContext().bWasMilestoneGuardian);
	});

	It(TEXT("restores PreBattleLocation grace timer and defeated Guardian state when FieldGameMode consumes pending battle return"), [this]()
	{
		if (!GEngine)
		{
			return;
		}
		UGameInstance* GI = NewObject<UGameInstance>(GEngine);
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
		if (!TestNotNull(TEXT("GameInstance valid"), GI) || !TestNotNull(TEXT("World valid"), World))
		{
			return;
		}
		World->bShouldSimulatePhysics = false;
		FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
		Ctx.OwningGameInstance = GI;
		World->SetGameInstance(GI);
		Ctx.SetCurrentWorld(World);
		GI->Init();

		UAscendantCampaignSubsystem* Sub = GI->GetSubsystem<UAscendantCampaignSubsystem>();
		if (!TestNotNull(TEXT("CampaignSubsystem valid"), Sub))
		{
			GI->Shutdown();
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
			return;
		}
		Sub->InitializeWithDefinition(MakeFieldLoopCampaign());

		const FVector ReturnSpot(4600.0, 25.0, 240.0);
		TestTrue(TEXT("BeginFieldEncounter set"), Sub->BeginFieldEncounter(0, TEXT("Guardian_OuterSteps"), true, ReturnSpot, 45.0f));
		Sub->GetMutableStateForTesting().ClearedEncounters.Add(TEXT("OuterSteps"));
		Sub->CompleteFieldBattleVictory();
		Sub->RequestReturnToField();

		const uint64 SavedFrame = GFrameCounter;
		FURL TravelURL(nullptr, TEXT("/Engine/Maps/Entry?Game=/Script/AscendantGame.AscendantFieldGameMode"), TRAVEL_Absolute);
		World->SetGameMode(TravelURL);
		World->InitializeActorsForPlay(TravelURL);
		World->BeginPlay();

		AAscendantFieldGameMode* FieldGM = Cast<AAscendantFieldGameMode>(World->GetAuthGameMode());
		if (TestNotNull(TEXT("FieldGameMode active"), FieldGM))
		{
			TestTrue(TEXT("InitialSpawnLocation matches ReturnSpot"), FieldGM->GetInitialSpawnLocation().Equals(ReturnSpot, 1.0));
			TestTrue(TEXT("Guardian 0 marked defeated on arrival"), FieldGM->GetGuardians()[0]->IsDefeated());
			TestTrue(TEXT("Guardian 1 unlocked on arrival"), FieldGM->GetGuardians()[1]->IsUnlocked());

			AFieldPlayerController* PC = World->SpawnActor<AFieldPlayerController>();
			AFieldHeroCharacter* Hero = World->SpawnActor<AFieldHeroCharacter>(FieldGM->GetInitialSpawnLocation(), FRotator(0.0, 45.0, 0.0));
			if (TestNotNull(TEXT("PC spawned"), PC) && TestNotNull(TEXT("Hero spawned"), Hero))
			{
				PC->Possess(Hero);
				TestTrue(TEXT("Post-battle grace window active on arrival"), PC->GetThreatModel().IsInGracePeriod());
				TestNearlyEqual(TEXT("Grace remaining is 2x5s"), PC->GetThreatModel().GetGraceRemainingSeconds(), FFieldThreatModel::DefaultPostBattleGraceSeconds, 0.05f);
				if (UFieldHUDWidget* HUD = PC->GetHUDWidget())
				{
					TestTrue(TEXT("Arrival fade overlay initialized"), HUD->GetTransitionOverlayAlpha() > 0.5f);
					PC->AdvanceFieldSimulationForTesting(0.40f);
					TestNearlyEqual(TEXT("Arrival fade overlay clears after 0x35s"), HUD->GetTransitionOverlayAlpha(), 0.0f, 0.01f);
				}
			}
		}

		if (World->HasBegunPlay())
		{
			World->BeginTearingDown();
			World->EndPlay(EEndPlayReason::Quit);
		}
		GFrameCounter = SavedFrame;
		GI->Shutdown();
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	});

	It(TEXT("recovers Hero safely to Shrine spawn when falling below Z minus 200 out of bounds"), [this]()
	{
		FScopedFieldLoopWorld TestWorld;
		if (!TestTrue(TEXT("Created out-of-bounds recovery world"), TestWorld.Create(TEXT(""))))
		{
			return;
		}

		UAscendantCampaignSubsystem* Sub = TestWorld.GameInstance->GetSubsystem<UAscendantCampaignSubsystem>();
		if (!TestNotNull(TEXT("CampaignSubsystem valid"), Sub))
		{
			return;
		}
		Sub->InitializeWithDefinition(MakeFieldLoopCampaign());

		AFieldPlayerController* PC = TestWorld.World->SpawnActor<AFieldPlayerController>();
		AFieldHeroCharacter* Hero = TestWorld.World->SpawnActor<AFieldHeroCharacter>(
			FFieldSanctumLayout::GetShrineSpawnLocation(),
			FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("FieldPlayerController spawned"), PC) || !TestNotNull(TEXT("FieldHeroCharacter spawned"), Hero))
		{
			return;
		}
		PC->Possess(Hero);

		// Build Threat in OuterSteps before falling out of bounds
		const FVector OuterStepsPos(4000.0, 0.0, 240.0);
		Hero->SetActorLocation(OuterStepsPos);
		PC->AdvanceFieldSimulationForTesting(0.033f);
		Hero->SetActorLocation(OuterStepsPos + FVector(900.0, 0.0, 0.0));
		PC->AdvanceFieldSimulationForTesting(0.10f);
		TestTrue(TEXT("Threat accumulated before falling out of bounds"), PC->GetThreatModel().GetThreatMeter() > 0.1f);

		// Drop Hero below Z = -200 (e.g. off the Inner Sanctum Dais rim) with downward velocity
		if (UCharacterMovementComponent* MoveComp = Hero->GetCharacterMovement())
		{
			MoveComp->Velocity = FVector(120.0, 0.0, -850.0);
		}
		Hero->SetActorLocation(FVector(12200.0, 1600.0, -250.0));
		PC->AdvanceFieldSimulationForTesting(0.033f);

		TestTrue(
			TEXT("Out-of-bounds Hero recovered to Shrine spawn location"),
			Hero->GetActorLocation().Equals(FFieldSanctumLayout::GetShrineSpawnLocation(), 1.0));
		if (const UCharacterMovementComponent* MoveComp = Hero->GetCharacterMovement())
		{
			TestTrue(TEXT("Recovered Hero velocity stopped"), MoveComp->Velocity.IsNearlyZero());
		}
		TestNearlyEqual(TEXT("Recovered Hero Threat reset to zero"), PC->GetThreatModel().GetThreatMeter(), 0.0f, 0.001f);
		TestEqual(TEXT("Recovered Hero Threat tier is Safe"), PC->GetThreatModel().GetTier(), EFieldThreatTier::Safe);
		TestTrue(TEXT("Recovered Hero has post-recovery grace period"), PC->GetThreatModel().IsInGracePeriod());
		TestNearlyEqual(TEXT("Recovered Hero grace is 1 second"), PC->GetThreatModel().GetGraceRemainingSeconds(), 1.0f, 0.05f);
	});
}

BEGIN_DEFINE_SPEC(FFieldBattleReturnSpec, "Ascendant.Game.Field.BattleReturn", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FFieldBattleReturnSpec)

void FFieldBattleReturnSpec::Define()
{
	auto WidgetTreeHasExactText = [](const UUserWidget* Widget, const FString& Expected) -> bool
	{
		if (!Widget || !Widget->WidgetTree)
		{
			return false;
		}
		bool bFound = false;
		Widget->WidgetTree->ForEachWidget([&bFound, &Expected](UWidget* Child)
		{
			if (const UTextBlock* Text = Cast<UTextBlock>(Child))
			{
				if (Text->GetText().ToString() == Expected)
				{
					bFound = true;
				}
			}
		});
		return bFound;
	};

	It(TEXT("routes field-originated Victory Defeat Retreat and Camp Load to Sanctum without affecting direct battle launches"), [this, WidgetTreeHasExactText]()
	{
		FScopedFieldLoopWorld TestWorld;
		if (!TestTrue(TEXT("Created battle entry world"), TestWorld.Create(TEXT("?NoField"))))
		{
			return;
		}
		UWorld* World = TestWorld.World;
		UGameInstance* GI = TestWorld.GameInstance;

		UAscendantCampaignSubsystem* Sub = GI->GetSubsystem<UAscendantCampaignSubsystem>();
		if (!TestNotNull(TEXT("CampaignSubsystem valid"), Sub))
		{
			return;
		}
		FScopedFieldSaveGuard SaveGuard(Sub, TEXT("AscendantTest_BattleReturn_"));
		FScopedFieldUserSettingsRestore UserSettingsGuard;

		UCampaignDefinition* Campaign = MakeFieldLoopCampaign();
		Campaign->Encounters[0].Encounter->Enemies[0]->MaxHP = 40;
		Campaign->Encounters[0].Encounter->Enemies[0]->XPReward = 200;
		Sub->InitializeWithDefinition(Campaign);

		const FVector SavedFieldSpot(3600.0, 40.0, 240.0);
		Sub->UpdateFieldTransformAndThreat(SavedFieldSpot, 90.0f, 0.45f);
		TestTrue(TEXT("Saved Slot 0 before battle"), Sub->SaveToSlot(0));
		Sub->UpdateFieldTransformAndThreat(FVector(5050.0, 40.0, 240.0), 30.0f, 0.25f);

		const FVector PreBattleLoc(5050.0, 40.0, 240.0);
		TestTrue(TEXT("BeginFieldEncounter set active"), Sub->BeginFieldEncounter(0, TEXT("Guardian_OuterSteps"), true, PreBattleLoc, 30.0f));

		ABattleDirector* Director = World->SpawnActor<ABattleDirector>();
		double FakeNow = 10.0;
		Director->Encounter = Campaign->Encounters[0].Encounter;
		Director->bUseCampaignState = true;
		Director->Pacing = FBattleEventPacing::Instant();
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });
		TestTrue(TEXT("Battle started"), Director->StartBattle());
		Director->ApplyAccessibility(0.0f, false, true);

		ABattlePlayerController* BattlePC = World->SpawnActor<ABattlePlayerController>();
		if (!TestNotNull(TEXT("BattlePC spawned"), BattlePC) || !TestNotNull(TEXT("BattleHUD created"), BattlePC->GetHUDWidget()))
		{
			return;
		}
		bool bReturnedToField = false;
		BattlePC->SetTravelToFieldOverride([&bReturnedToField]() { bReturnedToField = true; });

		UBattleHUDWidget* Hud = BattlePC->GetHUDWidget();
		TestTrue(TEXT("Arrival fade overlay initialized on field battle entry"), Hud->GetTransitionOverlayAlpha() > 0.5f);

		for (int32 S = 0; S < 20 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++S)
		{
			FakeNow += 0.033;
			TestWorld.Tick(0.033f);
		}
		for (int32 S = 0; S < 12; ++S)
		{
			FakeNow += 0.033;
			TestWorld.Tick(0.033f);
		}
		TestNearlyEqual(TEXT("Arrival fade clears after 350ms"), Hud->GetTransitionOverlayAlpha(), 0.0f, 0.01f);

		// 1. Options -> Retreat to Sanctum (keyboard Confirm) leaves pre-battle state intact and returns to Shrine
		BattlePC->OnOptions();
		TestTrue(
			TEXT("Field battle Options shows Retreat to Sanctum label"),
			WidgetTreeHasExactText(Hud->GetOptionsWidget(), BattleText::Get(TEXT("Options_RetreatField")).ToString()));
		for (int32 Step = 0; Step < 8; ++Step)
		{
			BattlePC->OnNavigate(0, 1);
		}
		TestEqual(TEXT("Selected RetreatToCamp/Sanctum row"), BattlePC->GetOptionsModel().GetSelectedRow(), EBattleOptionRow::RetreatToCamp);
		BattlePC->HandleConfirm();
		TestTrue(TEXT("Retreat to Sanctum triggered field travel"), bReturnedToField);
		TestFalse(TEXT("Retreat did not mark Guardian_OuterSteps defeated"), Sub->IsGuardianDefeated(TEXT("Guardian_OuterSteps")));
		TestEqual(TEXT("Retreat kept pre-battle pouch count"), FBattleProgression::TotalPouchCount(Sub->GetState().Inventory), 2);

		FVector SpawnLoc = FVector::ZeroVector;
		float SpawnYaw = 0.0f;
		float GraceSec = 0.0f;
		TestTrue(TEXT("Retreat queued field return"), Sub->ConsumePendingFieldReturn(SpawnLoc, SpawnYaw, GraceSec));
		TestNearlyEqual(TEXT("Retreat returns to Shrine X"), SpawnLoc.X, FFieldSanctumLayout::GetShrineSpawnLocation().X, 0.1);

		// 1b. Mouse click on Options row 8 follows the same Retreat to Sanctum path
		bReturnedToField = false;
		TestTrue(TEXT("BeginFieldEncounter mouse retreat"), Sub->BeginFieldEncounter(0, TEXT("Guardian_OuterSteps"), true, PreBattleLoc, 30.0f));
		Director->RestartBattle();
		Director->ApplyAccessibility(0.0f, false, true);
		for (int32 S = 0; S < 20 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++S)
		{
			FakeNow += 0.033;
			TestWorld.Tick(0.033f);
		}
		BattlePC->OnOptions();
		TestTrue(TEXT("Options widget valid"), Hud->GetOptionsWidget() != nullptr);
		if (Hud->GetOptionsWidget())
		{
			Hud->GetOptionsWidget()->OnIndexClicked.Broadcast(8);
		}
		TestTrue(TEXT("Mouse click Retreat to Sanctum triggered field travel"), bReturnedToField);
		TestTrue(TEXT("Mouse Retreat queued field return"), Sub->ConsumePendingFieldReturn(SpawnLoc, SpawnYaw, GraceSec));
		TestNearlyEqual(TEXT("Mouse Retreat returns to Shrine X"), SpawnLoc.X, FFieldSanctumLayout::GetShrineSpawnLocation().X, 0.1);

		// 2. Win a field-originated encounter and test Camp Rest (returns to Results) + Confirm button 0 ("Return to Sanctum")
		bReturnedToField = false;
		TestTrue(TEXT("BeginFieldEncounter 2"), Sub->BeginFieldEncounter(0, TEXT("Guardian_OuterSteps"), true, PreBattleLoc, 30.0f));
		Director->RestartBattle();
		Director->ApplyAccessibility(0.0f, false, true);
		for (int32 S = 0; S < 20 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++S)
		{
			FakeNow += 0.033;
			TestWorld.Tick(0.033f);
		}
		TestEqual(TEXT("Attack submitted"), Director->SubmitCommand(EBattleCommand::Attack, 2), ECommandResult::Ok);
		for (int32 S = 0; S < 40 && Director->GetFlowState() != EBattleFlowState::Finished; ++S)
		{
			FakeNow += 0.10;
			TestWorld.Tick(0.033f);
		}
		TestEqual(TEXT("Reached Victory"), Director->GetSimulation().GetPhase(), EBattlePhase::Victory);
		TestTrue(TEXT("Victory marked Guardian_OuterSteps defeated"), Sub->IsGuardianDefeated(TEXT("Guardian_OuterSteps")));
		TestTrue(
			TEXT("Victory Results shows Return to Sanctum"),
			WidgetTreeHasExactText(Hud->GetResultsWidget(), BattleText::Get(TEXT("Victory_ReturnField")).ToString()));
		TestEqual(TEXT("Victory Results focuses button 0"), BattlePC->GetSelectedResultsButton(), 0);

		// Open Camp from Victory Results, rest without loading, close -> returns to Victory Results without firing field travel
		BattlePC->OnNavigate(1, 0);
		BattlePC->HandleConfirm();
		TestEqual(TEXT("Camp opened from field Victory Results"), Hud->GetCampWidget()->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
		Hud->GetCampWidget()->OnTabClicked.Broadcast(2); // PouchRest
		Hud->GetCampWidget()->OnRowClicked.Broadcast(0); // Rest
		Hud->GetCampWidget()->OnCloseClicked.Broadcast();
		TestFalse(TEXT("Closing Camp without loading does not travel yet"), bReturnedToField);
		TestEqual(TEXT("Returned to Victory Results modal"), Hud->GetResultsWidget()->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
		TestEqual(TEXT("Victory Results refocuses Return to Sanctum button 0"), Hud->GetResultsWidget()->GetSelectedActionIndex(), 0);

		// Confirm Return to Sanctum (button 0)
		BattlePC->HandleConfirm();
		TestTrue(TEXT("Victory Return to Sanctum fired travel callback"), bReturnedToField);
		TestTrue(TEXT("Victory queued field return"), Sub->ConsumePendingFieldReturn(SpawnLoc, SpawnYaw, GraceSec));
		TestNearlyEqual(TEXT("Victory returns to exact PreBattleLoc X"), SpawnLoc.X, PreBattleLoc.X, 0.1);
		TestNearlyEqual(TEXT("Victory returns to exact PreBattleYaw"), SpawnYaw, 30.0f, 0.1f);

		// 3. Open Camp from Victory Results, Load Slot 0 (pre-victory save at SavedFieldSpot), close -> returns to field at SavedFieldSpot
		bReturnedToField = false;
		TestTrue(TEXT("BeginFieldEncounter 3"), Sub->BeginFieldEncounter(0, TEXT("Guardian_OuterSteps"), true, PreBattleLoc, 30.0f));
		Director->RestartBattle();
		Director->ApplyAccessibility(0.0f, false, true);
		for (int32 S = 0; S < 20 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++S)
		{
			FakeNow += 0.033;
			TestWorld.Tick(0.033f);
		}
		TestEqual(TEXT("Attack 3 submitted"), Director->SubmitCommand(EBattleCommand::Attack, 2), ECommandResult::Ok);
		for (int32 S = 0; S < 40 && Director->GetFlowState() != EBattleFlowState::Finished; ++S)
		{
			FakeNow += 0.10;
			TestWorld.Tick(0.033f);
		}
		TestEqual(TEXT("Reached Victory 3"), Director->GetSimulation().GetPhase(), EBattlePhase::Victory);
		Hud->GetResultsWidget()->OnIndexClicked.Broadcast(1); // Camp & Party
		TestEqual(TEXT("Camp opened for LoadSlot"), Hud->GetCampWidget()->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
		Hud->GetCampWidget()->OnTabClicked.Broadcast(4); // SaveLoad
		Hud->GetCampWidget()->OnSubActionClicked.Broadcast(1); // Load Slot 0 (Row 0 already selected)
		Hud->GetCampWidget()->OnCloseClicked.Broadcast();
		TestTrue(TEXT("Closing Camp after LoadSlot triggered field travel"), bReturnedToField);
		TestEqual(TEXT("Director did not relaunch battle in arena after LoadSlot"), Director->GetFlowState(), EBattleFlowState::Finished);
		TestFalse(TEXT("Loaded Slot 0 reverted Guardian_OuterSteps defeated state"), Sub->IsGuardianDefeated(TEXT("Guardian_OuterSteps")));
		TestTrue(TEXT("LoadSlot queued field return"), Sub->ConsumePendingFieldReturn(SpawnLoc, SpawnYaw, GraceSec));
		TestNearlyEqual(TEXT("LoadSlot returns to SavedFieldSpot X"), SpawnLoc.X, SavedFieldSpot.X, 0.5);
		TestNearlyEqual(TEXT("LoadSlot returns to SavedFieldSpot Yaw"), SpawnYaw, 90.0f, 0.5f);

		// 4. Field Defeat -> Results shows "Return to Shrine", clamps party HP >= 1, mouse click button 0 returns to Shrine
		bReturnedToField = false;
		Campaign->Encounters[0].Encounter->Party[0]->MaxHP = 25;
		Campaign->Encounters[0].Encounter->Party[1]->MaxHP = 25;
		Campaign->Encounters[0].Encounter->Enemies[0]->MaxHP = 900;
		Campaign->Encounters[0].Encounter->Enemies[0]->Attack = 300;
		Campaign->Encounters[0].Encounter->Enemies[0]->Speed = 50;
		Sub->GetMutableStateForTesting().Party[0].CurrentHP = 25;
		Sub->GetMutableStateForTesting().Party[1].CurrentHP = 25;
		TestTrue(TEXT("BeginFieldEncounter Defeat"), Sub->BeginFieldEncounter(0, TEXT("Guardian_OuterSteps"), true, PreBattleLoc, 30.0f));
		Director->RestartBattle();
		for (int32 Guard = 0; Guard < 15 && Director->GetFlowState() != EBattleFlowState::Finished; ++Guard)
		{
			if (Director->GetFlowState() == EBattleFlowState::AwaitingCommand)
			{
				BattlePC->HandleMenuIndexClicked(1); // Defend
			}
			for (int32 S = 0; S < 20 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand && Director->GetFlowState() != EBattleFlowState::Finished; ++S)
			{
				FakeNow += 0.05;
				TestWorld.Tick(0.033f);
			}
		}
		TestEqual(TEXT("Reached Defeat"), Director->GetSimulation().GetPhase(), EBattlePhase::Defeat);
		TestFalse(TEXT("Defeat did not mark Guardian defeated"), Sub->IsGuardianDefeated(TEXT("Guardian_OuterSteps")));
		TestTrue(TEXT("Defeat clamped Hero 0 HP to at least 1"), Sub->GetState().Party[0].CurrentHP >= 1);
		TestTrue(TEXT("Defeat clamped Hero 1 HP to at least 1"), Sub->GetState().Party[1].CurrentHP >= 1);
		TestTrue(
			TEXT("Defeat Results shows Return to Shrine"),
			WidgetTreeHasExactText(Hud->GetResultsWidget(), BattleText::Get(TEXT("Defeat_ReturnShrine")).ToString()));
		Hud->GetResultsWidget()->OnIndexClicked.Broadcast(0);
		TestTrue(TEXT("Mouse click Return to Shrine fired travel callback"), bReturnedToField);
		TestTrue(TEXT("Defeat queued field return"), Sub->ConsumePendingFieldReturn(SpawnLoc, SpawnYaw, GraceSec));
		TestNearlyEqual(TEXT("Defeat returns to Shrine X"), SpawnLoc.X, FFieldSanctumLayout::GetShrineSpawnLocation().X, 0.1);
	});

	It(TEXT("isolates direct non-field battle launches from field return travel and labels"), [this, WidgetTreeHasExactText]()
	{
		FScopedFieldLoopWorld TestWorld;
		if (!TestTrue(TEXT("Created direct battle isolation world"), TestWorld.Create(TEXT("?NoField"))))
		{
			return;
		}
		UWorld* World = TestWorld.World;
		UGameInstance* GI = TestWorld.GameInstance;

		UAscendantCampaignSubsystem* Sub = GI->GetSubsystem<UAscendantCampaignSubsystem>();
		if (!TestNotNull(TEXT("CampaignSubsystem valid"), Sub))
		{
			return;
		}
		FScopedFieldSaveGuard SaveGuard(Sub, TEXT("AscendantTest_DirectIsolation_"));
		FScopedFieldUserSettingsRestore UserSettingsGuard;

		UCampaignDefinition* Campaign = MakeFieldLoopCampaign();
		Campaign->Encounters[0].Encounter->Enemies[0]->MaxHP = 40;
		Campaign->Encounters[0].Encounter->Enemies[0]->XPReward = 200;
		Sub->InitializeWithDefinition(Campaign);
		TestFalse(TEXT("Direct battle has no active field encounter"), Sub->HasActiveFieldEncounter());

		ABattleDirector* Director = World->SpawnActor<ABattleDirector>();
		double FakeNow = 20.0;
		Director->Encounter = Campaign->Encounters[0].Encounter;
		Director->bUseCampaignState = true;
		Director->Pacing = FBattleEventPacing::Instant();
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });
		TestTrue(TEXT("Direct battle started"), Director->StartBattle());
		Director->ApplyAccessibility(0.0f, false, true);

		ABattlePlayerController* BattlePC = World->SpawnActor<ABattlePlayerController>();
		if (!TestNotNull(TEXT("BattlePC spawned"), BattlePC) || !TestNotNull(TEXT("BattleHUD created"), BattlePC->GetHUDWidget()))
		{
			return;
		}
		bool bDirectTriggeredFieldTravel = false;
		BattlePC->SetTravelToFieldOverride([&bDirectTriggeredFieldTravel]() { bDirectTriggeredFieldTravel = true; });

		UBattleHUDWidget* Hud = BattlePC->GetHUDWidget();
		TestNearlyEqual(TEXT("Direct battle has no arrival fade overlay"), Hud->GetTransitionOverlayAlpha(), 0.0f, 0.001f);

		for (int32 S = 0; S < 20 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++S)
		{
			FakeNow += 0.033;
			TestWorld.Tick(0.033f);
		}

		// Options Retreat goes to Camp, not field
		BattlePC->OnOptions();
		TestTrue(
			TEXT("Direct battle Options shows Retreat to Camp"),
			WidgetTreeHasExactText(Hud->GetOptionsWidget(), BattleText::Get(TEXT("Options_RetreatToCamp")).ToString()));
		BattlePC->OnNavigate(0, 8);
		BattlePC->HandleConfirm();
		TestFalse(TEXT("Direct battle Retreat never triggers field travel"), bDirectTriggeredFieldTravel);
		TestEqual(TEXT("Direct battle Retreat opens Camp modal"), Hud->GetCampWidget()->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
		BattlePC->HandleBack();

		// Victory shows Next Encounter and Confirm launches Encounter 1 inside arena
		Director->ApplyAccessibility(0.0f, false, true);
		TestEqual(TEXT("Attack submitted"), Director->SubmitCommand(EBattleCommand::Attack, 2), ECommandResult::Ok);
		for (int32 S = 0; S < 40 && Director->GetFlowState() != EBattleFlowState::Finished; ++S)
		{
			FakeNow += 0.10;
			TestWorld.Tick(0.033f);
		}
		TestEqual(TEXT("Direct battle reached Victory"), Director->GetSimulation().GetPhase(), EBattlePhase::Victory);
		TestTrue(
			TEXT("Direct battle Victory shows Next Encounter"),
			WidgetTreeHasExactText(Hud->GetResultsWidget(), BattleText::Get(TEXT("Victory_NextEncounter")).ToString()));
		BattlePC->HandleConfirm();
		TestFalse(TEXT("Direct battle Victory Next Encounter never triggers field travel"), bDirectTriggeredFieldTravel);
		TestTrue(TEXT("Direct battle launched Encounter 1"), Director->Encounter == Campaign->Encounters[1].Encounter);
	});

	It(TEXT("clears stale milestone guardian context when launching an encounter from field Camp after Defeat"), [this, WidgetTreeHasExactText]()
	{
		FScopedFieldLoopWorld TestWorld;
		if (!TestTrue(TEXT("Created regression test world"), TestWorld.Create(TEXT("?NoField"))))
		{
			return;
		}
		UWorld* World = TestWorld.World;
		UGameInstance* GI = TestWorld.GameInstance;

		UAscendantCampaignSubsystem* Sub = GI->GetSubsystem<UAscendantCampaignSubsystem>();
		if (!TestNotNull(TEXT("CampaignSubsystem valid"), Sub))
		{
			return;
		}
		FScopedFieldSaveGuard SaveGuard(Sub, TEXT("AscendantTest_CampLaunchGuard_"));

		UCampaignDefinition* Campaign = MakeFieldLoopCampaign();
		Campaign->Encounters[0].Encounter->Enemies[0]->MaxHP = 40;
		Campaign->Encounters[0].Encounter->Enemies[0]->XPReward = 200;
		Campaign->Encounters[1].Encounter->Enemies[0]->MaxHP = 900;
		Campaign->Encounters[1].Encounter->Enemies[0]->Attack = 6000;
		Campaign->Encounters[1].Encounter->Enemies[0]->Speed = 50;
		Sub->InitializeWithDefinition(Campaign);
		Sub->GetMutableStateForTesting().ClearedEncounters.Add(TEXT("OuterSteps"));
		TestTrue(TEXT("Encounter 1 ColonnadeWardens unlocked"), Sub->IsEncounterIndexUnlocked(1));

		const FVector ColonnadeLoc(7500.0, 40.0, 240.0);
		TestTrue(
			TEXT("Engaged Guardian_ColonnadeWardens"),
			Sub->BeginFieldEncounter(1, TEXT("Guardian_ColonnadeWardens"), true, ColonnadeLoc, 45.0f));

		ABattleDirector* Director = World->SpawnActor<ABattleDirector>();
		double FakeNow = 30.0;
		Director->Encounter = Campaign->Encounters[1].Encounter;
		Director->bUseCampaignState = true;
		Director->Pacing = FBattleEventPacing::Instant();
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });
		TestTrue(TEXT("ColonnadeWardens battle started"), Director->StartBattle());

		ABattlePlayerController* BattlePC = World->SpawnActor<ABattlePlayerController>();
		if (!TestNotNull(TEXT("BattlePC spawned"), BattlePC) || !TestNotNull(TEXT("BattleHUD created"), BattlePC->GetHUDWidget()))
		{
			return;
		}
		bool bReturnedToField = false;
		BattlePC->SetTravelToFieldOverride([&bReturnedToField]() { bReturnedToField = true; });
		UBattleHUDWidget* Hud = BattlePC->GetHUDWidget();

		// Defend until Defeat against Guardian_ColonnadeWardens
		for (int32 Guard = 0; Guard < 15 && Director->GetFlowState() != EBattleFlowState::Finished; ++Guard)
		{
			if (Director->GetFlowState() == EBattleFlowState::AwaitingCommand)
			{
				BattlePC->HandleMenuIndexClicked(1); // Defend
			}
			for (int32 S = 0; S < 20 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand && Director->GetFlowState() != EBattleFlowState::Finished; ++S)
			{
				FakeNow += 0.05;
				TestWorld.Tick(0.033f);
			}
		}
		TestEqual(TEXT("Reached Defeat vs Guardian_ColonnadeWardens"), Director->GetSimulation().GetPhase(), EBattlePhase::Defeat);
		TestFalse(TEXT("Defeat left Guardian_ColonnadeWardens alive"), Sub->IsGuardianDefeated(TEXT("Guardian_ColonnadeWardens")));
		TestEqual(TEXT("Prior context still named Guardian_ColonnadeWardens"), Sub->GetFieldReturnContext().EngagedGuardianId, FName(TEXT("Guardian_ColonnadeWardens")));

		// Open Camp from Defeat Results -> Encounters tab -> launch Encounter 0
		Hud->GetResultsWidget()->OnIndexClicked.Broadcast(1);
		TestEqual(TEXT("Camp opened from Defeat Results"), Hud->GetCampWidget()->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
		Hud->GetCampWidget()->OnTabClicked.Broadcast(3); // Encounters
		Hud->GetCampWidget()->OnRowClicked.Broadcast(0); // Launch Encounter 0

		TestEqual(TEXT("Camp closed on encounter launch"), Hud->GetCampWidget()->GetVisibility(), ESlateVisibility::Collapsed);
		TestTrue(TEXT("Director switched to Encounter 0"), Director->Encounter == Campaign->Encounters[0].Encounter);
		TestTrue(TEXT("Remains active field encounter"), Sub->HasActiveFieldEncounter());
		TestFalse(TEXT("Re-seeded non-milestone context"), Sub->GetFieldReturnContext().bWasMilestoneGuardian);
		TestTrue(TEXT("Cleared stale EngagedGuardianId"), Sub->GetFieldReturnContext().EngagedGuardianId.IsNone());

		// Win Encounter 0 -> must NOT mark Guardian_ColonnadeWardens defeated and must return to Sanctum (Shrine)
		Director->ApplyAccessibility(0.0f, false, true);
		for (int32 S = 0; S < 20 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++S)
		{
			FakeNow += 0.033;
			TestWorld.Tick(0.033f);
		}
		TestEqual(TEXT("Attack submitted in Encounter 0"), Director->SubmitCommand(EBattleCommand::Attack, 2), ECommandResult::Ok);
		for (int32 S = 0; S < 40 && Director->GetFlowState() != EBattleFlowState::Finished; ++S)
		{
			FakeNow += 0.10;
			TestWorld.Tick(0.033f);
		}
		TestEqual(TEXT("Encounter 0 reached Victory"), Director->GetSimulation().GetPhase(), EBattlePhase::Victory);
		TestFalse(
			TEXT("Winning Camp-launched Encounter 0 did not mark Guardian_ColonnadeWardens defeated"),
			Sub->IsGuardianDefeated(TEXT("Guardian_ColonnadeWardens")));
		TestTrue(
			TEXT("Victory Results still offers Return to Sanctum"),
			WidgetTreeHasExactText(Hud->GetResultsWidget(), BattleText::Get(TEXT("Victory_ReturnField")).ToString()));

		BattlePC->HandleConfirm();
		TestTrue(TEXT("Return to Sanctum fired travel callback"), bReturnedToField);
		FVector SpawnLoc = FVector::ZeroVector;
		float SpawnYaw = 0.0f;
		float GraceSec = 0.0f;
		TestTrue(TEXT("Return queued field return"), Sub->ConsumePendingFieldReturn(SpawnLoc, SpawnYaw, GraceSec));
		TestNearlyEqual(TEXT("Defeat-then-Camp battle returns to Shrine X"), SpawnLoc.X, FFieldSanctumLayout::GetShrineSpawnLocation().X, 0.1);
	});
}

#endif
