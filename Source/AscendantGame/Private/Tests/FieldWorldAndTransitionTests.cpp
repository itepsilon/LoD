#include "Blueprint/WidgetTree.h"
#include "Campaign/AscendantCampaignSubsystem.h"
#include "Components/ProgressBar.h"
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
#include "Game/AscendantFieldGameMode.h"
#include "Game/FieldPlayerController.h"
#include "Input/AscendantInputSettings.h"
#include "Input/FieldInputConfig.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Misc/AutomationTest.h"
#include "Settings/AscendantUserSettings.h"
#include "UI/BattleCalibrationWidget.h"
#include "UI/BattleCampModel.h"
#include "UI/BattleCommandMenuWidget.h"
#include "UI/BattleOptionsModel.h"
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
		// Switch to SaveLoad tab (PartyChains -> PouchRest -> Encounters -> SaveLoad)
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
}

#endif
