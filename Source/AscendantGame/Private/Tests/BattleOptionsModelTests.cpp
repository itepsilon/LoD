#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Overlay.h"
#include "Engine/Engine.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Audio/BattleAudioPlayer.h"
#include "Battle/BattleDirector.h"
#include "Data/BattleJuiceTheme.h"
#include "Game/BattlePlayerController.h"
#include "Settings/AscendantUserSettings.h"
#include "UI/BattleCalibrationWidget.h"
#include "UI/BattleCampWidget.h"
#include "UI/BattleCommandMenuWidget.h"
#include "UI/BattleHUDWidget.h"
#include "UI/BattleOptionsModel.h"
#include "UI/BattleOptionsWidget.h"
#include "UI/BattleResultsWidget.h"
#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FScopedModalTestWorld
	{
		UGameInstance* GameInstance = nullptr;
		UWorld* World = nullptr;
		uint64 SavedFrameCounter = 0;

		bool Create()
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
			FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
			WorldContext.OwningGameInstance = GameInstance;
			World->SetGameInstance(GameInstance);
			WorldContext.SetCurrentWorld(World);
			GameInstance->Init();

			SavedFrameCounter = GFrameCounter;
			FURL TravelURL(nullptr, TEXT("/Engine/Maps/Entry?NoBattle"), TRAVEL_Absolute);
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

		~FScopedModalTestWorld()
		{
			if (World)
			{
				if (World->HasBegunPlay())
				{
					World->BeginTearingDown();
					World->EndPlay(EEndPlayReason::Quit);
				}
				GFrameCounter = SavedFrameCounter;
				World->RemoveFromRoot();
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

	struct FScopedUserSettingsRestore
	{
		UAscendantUserSettings* Settings = nullptr;
		float SavedLatencyMs = 0.0f;
		bool bSavedTimingAssist = false;
		bool bSavedAutoStrike = false;
		int32 SavedMusicVolumePercent = UAscendantUserSettings::DefaultMusicVolumePercent;
		int32 SavedSfxVolumePercent = UAscendantUserSettings::DefaultSfxVolumePercent;
		bool bSavedAudioBeatGuide = true;
		EAscendCinematicMode SavedAscendCinematicMode = EAscendCinematicMode::Full;

		FScopedUserSettingsRestore()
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
				Settings->SetInputLatencyOffsetMs(0.0f);
				Settings->SetTimingAssistEnabled(false);
				Settings->SetAutoStrikeEnabled(false);
				Settings->SetMusicVolumePercent(UAscendantUserSettings::DefaultMusicVolumePercent);
				Settings->SetSfxVolumePercent(UAscendantUserSettings::DefaultSfxVolumePercent);
				Settings->SetAudioBeatGuideEnabled(true);
				Settings->SetAscendCinematicMode(EAscendCinematicMode::Full);
			}
		}

		~FScopedUserSettingsRestore()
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
}

BEGIN_DEFINE_SPEC(FBattleOptionsModelSpec, "Ascendant.Game.UI.OptionsModel", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleOptionsModelSpec)

void FBattleOptionsModelSpec::Define()
{
	Describe(TEXT("FBattleOptionsModel"), [this]()
	{
		It(TEXT("initializes values cleanly on Open and starts non-dirty at row zero"), [this]()
		{
			FBattleOptionsModel Model;
			Model.Open(25.4f, true, false);

			TestEqual(TEXT("Selected index starts at 0"), Model.GetSelectedIndex(), 0);
			TestEqual(TEXT("Selected row starts at TimingAssist"), Model.GetSelectedRow(), EBattleOptionRow::TimingAssist);
			TestNearlyEqual(TEXT("Latency rounded to whole ms"), Model.GetLatencyOffsetMs(), 25.0f, 1e-4f);
			TestTrue(TEXT("TimingAssist stored"), Model.IsTimingAssistEnabled());
			TestFalse(TEXT("AutoStrike stored"), Model.IsAutoStrikeEnabled());
			TestTrue(TEXT("AudioBeatGuide defaults true"), Model.IsAudioBeatGuideEnabled());
			TestEqual(TEXT("AscendCinematicMode defaults Full"), Model.GetAscendCinematicMode(), EAscendCinematicMode::Full);
			TestEqual(TEXT("MusicVolumePercent defaults 70"), Model.GetMusicVolumePercent(), 70);
			TestEqual(TEXT("SfxVolumePercent defaults 85"), Model.GetSfxVolumePercent(), 85);
			TestFalse(TEXT("Freshly opened model is not dirty"), Model.IsDirty());

			Model.Open(0.0f, false, false, false, 140, -15, EAscendCinematicMode::Short);
			TestFalse(TEXT("Explicit AudioBeatGuide stored"), Model.IsAudioBeatGuideEnabled());
			TestEqual(TEXT("Explicit AscendCinematicMode stored"), Model.GetAscendCinematicMode(), EAscendCinematicMode::Short);
			TestEqual(TEXT("MusicVolume clamped to 100 on Open"), Model.GetMusicVolumePercent(), 100);
			TestEqual(TEXT("SfxVolume clamped to 0 on Open"), Model.GetSfxVolumePercent(), 0);
			TestFalse(TEXT("Clamped values start non-dirty"), Model.IsDirty());
		});

		It(TEXT("wraps selection across ten rows skipping RetreatToCamp unless enabled"), [this]()
		{
			FBattleOptionsModel Model;
			Model.Open(0.0f, false, false);
			TestFalse(TEXT("CanRetreatToCamp defaults false"), Model.CanRetreatToCamp());

			Model.MoveSelection(-1);
			TestEqual(TEXT("Backward from 0 skips RetreatToCamp and wraps to Close"), Model.GetSelectedRow(), EBattleOptionRow::Close);
			TestEqual(TEXT("Selected index is 9"), Model.GetSelectedIndex(), 9);

			Model.MoveSelection(1);
			TestEqual(TEXT("Forward from 9 wraps to TimingAssist"), Model.GetSelectedRow(), EBattleOptionRow::TimingAssist);

			Model.MoveSelection(2);
			TestEqual(TEXT("Index 2 is AudioBeatGuide"), Model.GetSelectedRow(), EBattleOptionRow::AudioBeatGuide);

			Model.MoveSelection(1);
			TestEqual(TEXT("Index 3 is AscendCinematics"), Model.GetSelectedRow(), EBattleOptionRow::AscendCinematics);

			Model.MoveSelection(1);
			TestEqual(TEXT("Index 4 is MusicVolume"), Model.GetSelectedRow(), EBattleOptionRow::MusicVolume);

			Model.MoveSelection(1);
			TestEqual(TEXT("Index 5 is SfxVolume"), Model.GetSelectedRow(), EBattleOptionRow::SfxVolume);

			Model.MoveSelection(1);
			TestEqual(TEXT("Index 6 is LatencyOffset"), Model.GetSelectedRow(), EBattleOptionRow::LatencyOffset);

			Model.MoveSelection(1);
			TestEqual(TEXT("Index 7 is Calibrate"), Model.GetSelectedRow(), EBattleOptionRow::Calibrate);

			Model.MoveSelection(1);
			TestEqual(TEXT("Forward from Calibrate skips disabled RetreatToCamp to Close"), Model.GetSelectedRow(), EBattleOptionRow::Close);
			TestEqual(TEXT("Selected index is 9"), Model.GetSelectedIndex(), 9);

			// Now open with RetreatToCamp enabled
			Model.Open(0.0f, false, false, true, 70, 85, EAscendCinematicMode::Full, true);
			TestTrue(TEXT("CanRetreatToCamp enabled when passed true"), Model.CanRetreatToCamp());
			Model.MoveSelection(8);
			TestEqual(TEXT("Index 8 is RetreatToCamp"), Model.GetSelectedRow(), EBattleOptionRow::RetreatToCamp);
			TestEqual(TEXT("Selected index is 8"), Model.GetSelectedIndex(), 8);
			Model.Adjust(1);
			TestFalse(TEXT("Adjust on RetreatToCamp is a no-op"), Model.IsDirty());
			TestEqual(TEXT("Confirm RetreatToCamp returns RetreatToCamp"), Model.Confirm(), EBattleOptionsAction::RetreatToCamp);
			Model.MoveSelection(1);
			TestEqual(TEXT("Index 9 after RetreatToCamp is Close"), Model.GetSelectedRow(), EBattleOptionRow::Close);
		});

		It(TEXT("adjusts booleans mode cycle volumes and steps latency clamped within bounds"), [this]()
		{
			FBattleOptionsModel Model;
			Model.Open(95.0f, false, false, true, 95, 5);

			// Row 0: TimingAssist
			Model.Adjust(1);
			TestTrue(TEXT("Adjust toggles TimingAssist on"), Model.IsTimingAssistEnabled());
			TestTrue(TEXT("Model marked dirty after toggle"), Model.IsDirty());
			Model.Adjust(-1);
			TestFalse(TEXT("Adjust toggles TimingAssist back off"), Model.IsTimingAssistEnabled());
			TestFalse(TEXT("Model returns to non-dirty when restored"), Model.IsDirty());

			// Row 1: AutoStrike
			Model.MoveSelection(1);
			TestEqual(TEXT("On AutoStrike row"), Model.GetSelectedRow(), EBattleOptionRow::AutoStrike);
			Model.Adjust(1);
			TestTrue(TEXT("Adjust toggles AutoStrike on"), Model.IsAutoStrikeEnabled());

			// Row 2: AudioBeatGuide
			Model.MoveSelection(1);
			TestEqual(TEXT("On AudioBeatGuide row"), Model.GetSelectedRow(), EBattleOptionRow::AudioBeatGuide);
			Model.Adjust(-1);
			TestFalse(TEXT("Adjust toggles AudioBeatGuide off"), Model.IsAudioBeatGuideEnabled());
			Model.Adjust(1);
			TestTrue(TEXT("Adjust toggles AudioBeatGuide back on"), Model.IsAudioBeatGuideEnabled());

			// Row 3: AscendCinematics
			Model.MoveSelection(1);
			TestEqual(TEXT("On AscendCinematics row"), Model.GetSelectedRow(), EBattleOptionRow::AscendCinematics);
			Model.Adjust(1);
			TestEqual(TEXT("Adjust +1 cycles Full to Short"), Model.GetAscendCinematicMode(), EAscendCinematicMode::Short);
			TestTrue(TEXT("Model marked dirty after AscendCinematics adjust"), Model.IsDirty());
			Model.Adjust(1);
			TestEqual(TEXT("Adjust +1 cycles Short to Off"), Model.GetAscendCinematicMode(), EAscendCinematicMode::Off);
			Model.Adjust(1);
			TestEqual(TEXT("Adjust +1 wraps Off to Full"), Model.GetAscendCinematicMode(), EAscendCinematicMode::Full);
			Model.Adjust(-1);
			TestEqual(TEXT("Adjust -1 wraps Full to Off"), Model.GetAscendCinematicMode(), EAscendCinematicMode::Off);
			Model.Adjust(1);
			TestEqual(TEXT("Adjust +1 restores Full"), Model.GetAscendCinematicMode(), EAscendCinematicMode::Full);

			// Row 4: MusicVolume
			Model.MoveSelection(1);
			TestEqual(TEXT("On MusicVolume row"), Model.GetSelectedRow(), EBattleOptionRow::MusicVolume);
			Model.Adjust(1);
			TestEqual(TEXT("MusicVolume steps from 95 to 100"), Model.GetMusicVolumePercent(), 100);
			Model.Adjust(1);
			TestEqual(TEXT("MusicVolume clamps upper bound at 100"), Model.GetMusicVolumePercent(), 100);
			Model.SetMusicVolumePercent(3);
			Model.Adjust(-1);
			TestEqual(TEXT("MusicVolume clamps lower bound at 0"), Model.GetMusicVolumePercent(), 0);

			// Row 5: SfxVolume
			Model.MoveSelection(1);
			TestEqual(TEXT("On SfxVolume row"), Model.GetSelectedRow(), EBattleOptionRow::SfxVolume);
			Model.Adjust(-1);
			TestEqual(TEXT("SfxVolume steps from 5 to 0"), Model.GetSfxVolumePercent(), 0);
			Model.Adjust(-1);
			TestEqual(TEXT("SfxVolume clamps lower bound at 0"), Model.GetSfxVolumePercent(), 0);
			Model.SetSfxVolumePercent(97);
			Model.Adjust(1);
			TestEqual(TEXT("SfxVolume clamps upper bound at 100"), Model.GetSfxVolumePercent(), 100);

			// Row 6: LatencyOffset
			Model.MoveSelection(1);
			TestEqual(TEXT("On LatencyOffset row"), Model.GetSelectedRow(), EBattleOptionRow::LatencyOffset);
			Model.Adjust(1);
			TestNearlyEqual(TEXT("Steps from 95 to 100 ms"), Model.GetLatencyOffsetMs(), 100.0f, 1e-4f);
			Model.Adjust(1);
			TestNearlyEqual(TEXT("Clamps upper bound at 100 ms"), Model.GetLatencyOffsetMs(), 100.0f, 1e-4f);

			Model.SetLatencyOffsetMs(-98.0f);
			Model.Adjust(-1);
			TestNearlyEqual(TEXT("Clamps lower bound at -100 ms"), Model.GetLatencyOffsetMs(), -100.0f, 1e-4f);
		});

		It(TEXT("returns expected Confirm action for every option row"), [this]()
		{
			FBattleOptionsModel Model;
			Model.Open(0.0f, false, false, true, 70, 85);

			// Row 0: TimingAssist
			TestEqual(TEXT("Confirm TimingAssist returns None"), Model.Confirm(), EBattleOptionsAction::None);
			TestTrue(TEXT("Confirm TimingAssist toggled bool"), Model.IsTimingAssistEnabled());

			// Row 1: AutoStrike
			Model.MoveSelection(1);
			TestEqual(TEXT("Confirm AutoStrike returns None"), Model.Confirm(), EBattleOptionsAction::None);
			TestTrue(TEXT("Confirm AutoStrike toggled bool"), Model.IsAutoStrikeEnabled());

			// Row 2: AudioBeatGuide
			Model.MoveSelection(1);
			TestEqual(TEXT("Confirm AudioBeatGuide returns None"), Model.Confirm(), EBattleOptionsAction::None);
			TestFalse(TEXT("Confirm AudioBeatGuide toggled bool"), Model.IsAudioBeatGuideEnabled());

			// Row 3: AscendCinematics
			Model.MoveSelection(1);
			TestEqual(TEXT("Confirm AscendCinematics returns None"), Model.Confirm(), EBattleOptionsAction::None);
			TestEqual(TEXT("Confirm AscendCinematics cycles Full to Short"), Model.GetAscendCinematicMode(), EAscendCinematicMode::Short);
			TestEqual(TEXT("Confirm AscendCinematics returns None again"), Model.Confirm(), EBattleOptionsAction::None);
			TestEqual(TEXT("Confirm AscendCinematics cycles Short to Off"), Model.GetAscendCinematicMode(), EAscendCinematicMode::Off);
			TestEqual(TEXT("Confirm AscendCinematics returns None third time"), Model.Confirm(), EBattleOptionsAction::None);
			TestEqual(TEXT("Confirm AscendCinematics wraps Off to Full"), Model.GetAscendCinematicMode(), EAscendCinematicMode::Full);

			// Row 4: MusicVolume
			Model.MoveSelection(1);
			TestEqual(TEXT("Confirm MusicVolume returns None"), Model.Confirm(), EBattleOptionsAction::None);

			// Row 5: SfxVolume
			Model.MoveSelection(1);
			TestEqual(TEXT("Confirm SfxVolume returns None"), Model.Confirm(), EBattleOptionsAction::None);

			// Row 6: LatencyOffset
			Model.MoveSelection(1);
			TestEqual(TEXT("Confirm LatencyOffset returns None"), Model.Confirm(), EBattleOptionsAction::None);

			// Row 7: Calibrate
			Model.MoveSelection(1);
			TestEqual(TEXT("Confirm Calibrate returns OpenCalibration"), Model.Confirm(), EBattleOptionsAction::OpenCalibration);

			// Row 9: Close (Row 8 RetreatToCamp skipped when disabled)
			Model.MoveSelection(1);
			TestEqual(TEXT("Confirm Close returns Close"), Model.Confirm(), EBattleOptionsAction::Close);
		});

		It(TEXT("clamps latency and volume setters and tracks dirty state across all seven settings"), [this]()
		{
			FBattleOptionsModel Model;
			Model.Open(10.0f, false, false, true, 70, 85);
			TestFalse(TEXT("Starts clean"), Model.IsDirty());

			Model.SetLatencyOffsetMs(37.6f);
			TestNearlyEqual(TEXT("Rounds 37x6 to 38"), Model.GetLatencyOffsetMs(), 38.0f, 1e-4f);
			TestTrue(TEXT("Dirty when latency differs from initial"), Model.IsDirty());

			Model.SetLatencyOffsetMs(250.0f);
			TestNearlyEqual(TEXT("Clamps above +100"), Model.GetLatencyOffsetMs(), 100.0f, 1e-4f);

			Model.SetLatencyOffsetMs(-250.0f);
			TestNearlyEqual(TEXT("Clamps below -100"), Model.GetLatencyOffsetMs(), -100.0f, 1e-4f);

			Model.SetLatencyOffsetMs(10.0f);
			TestFalse(TEXT("Clean again when latency set back to initial value"), Model.IsDirty());

			Model.SetMusicVolumePercent(150);
			TestEqual(TEXT("MusicVolume clamps to 100"), Model.GetMusicVolumePercent(), 100);
			TestTrue(TEXT("Dirty when music volume differs from initial"), Model.IsDirty());
			Model.SetMusicVolumePercent(-10);
			TestEqual(TEXT("MusicVolume clamps to 0"), Model.GetMusicVolumePercent(), 0);
			Model.SetMusicVolumePercent(70);
			TestFalse(TEXT("Clean again when music volume restored"), Model.IsDirty());

			Model.SetSfxVolumePercent(150);
			TestEqual(TEXT("SfxVolume clamps to 100"), Model.GetSfxVolumePercent(), 100);
			TestTrue(TEXT("Dirty when SFX volume differs from initial"), Model.IsDirty());
			Model.SetSfxVolumePercent(-10);
			TestEqual(TEXT("SfxVolume clamps to 0"), Model.GetSfxVolumePercent(), 0);
			Model.SetSfxVolumePercent(85);
			TestFalse(TEXT("Clean again when SFX volume restored"), Model.IsDirty());

			Model.MoveSelection(2); // AudioBeatGuide
			Model.Confirm();
			TestTrue(TEXT("Dirty when AudioBeatGuide differs from initial"), Model.IsDirty());
			Model.Confirm();
			TestFalse(TEXT("Clean again when AudioBeatGuide restored"), Model.IsDirty());

			Model.MoveSelection(1); // AscendCinematics
			Model.Confirm();
			TestTrue(TEXT("Dirty when AscendCinematics differs from initial"), Model.IsDirty());
			Model.SetAscendCinematicMode(EAscendCinematicMode::Full);
			TestFalse(TEXT("Clean again when AscendCinematics restored"), Model.IsDirty());
		});

		It(TEXT("sanitizes non-finite latency inputs and ignores zero deltas"), [this]()
		{
			FBattleOptionsModel Model;
			Model.Open(std::numeric_limits<float>::quiet_NaN(), false, true);
			TestNearlyEqual(TEXT("NaN on Open sanitized to zero"), Model.GetLatencyOffsetMs(), 0.0f, 1e-4f);
			TestFalse(TEXT("Starts clean after NaN sanitization"), Model.IsDirty());

			Model.MoveSelection(0);
			TestEqual(TEXT("MoveSelection zero keeps row 0"), Model.GetSelectedIndex(), 0);
			Model.Adjust(0);
			TestFalse(TEXT("Adjust zero does not toggle TimingAssist"), Model.IsTimingAssistEnabled());

			Model.MoveSelection(7);
			TestEqual(TEXT("Selected Calibrate"), Model.GetSelectedRow(), EBattleOptionRow::Calibrate);
			Model.Adjust(1);
			TestFalse(TEXT("Adjust on Calibrate is a no-op"), Model.IsDirty());

			Model.MoveSelection(1);
			TestEqual(TEXT("Selected Close"), Model.GetSelectedRow(), EBattleOptionRow::Close);
			Model.Adjust(-1);
			TestFalse(TEXT("Adjust on Close is a no-op"), Model.IsDirty());

			Model.SetLatencyOffsetMs(std::numeric_limits<float>::infinity());
			TestNearlyEqual(TEXT("Infinity sanitized to zero"), Model.GetLatencyOffsetMs(), 0.0f, 1e-4f);
		});
	});

	Describe(TEXT("Modal widgets HUD hosting and controller routing"), [this]()
	{
		It(TEXT("constructs options calibration and results widgets headlessly and tracks calibration timing"), [this]()
		{
			FScopedModalTestWorld TestWorld;
			if (!TestTrue(TEXT("Created game world"), TestWorld.Create()))
			{
				return;
			}

			UBattleOptionsWidget* Options = CreateWidget<UBattleOptionsWidget>(TestWorld.World, UBattleOptionsWidget::StaticClass());
			UBattleCalibrationWidget* Calib = CreateWidget<UBattleCalibrationWidget>(TestWorld.World, UBattleCalibrationWidget::StaticClass());
			UBattleResultsWidget* Results = CreateWidget<UBattleResultsWidget>(TestWorld.World, UBattleResultsWidget::StaticClass());
			if (!TestNotNull(TEXT("Options widget created"), Options)
				|| !TestNotNull(TEXT("Calibration widget created"), Calib)
				|| !TestNotNull(TEXT("Results widget created"), Results))
			{
				return;
			}

			TestFalse(TEXT("Options is non-focusable"), Options->IsFocusable());
			TestFalse(TEXT("Calibration is non-focusable"), Calib->IsFocusable());
			TestFalse(TEXT("Results is non-focusable"), Results->IsFocusable());
			TestTrue(TEXT("Options has root widget"), Options->WidgetTree && Options->WidgetTree->RootWidget);
			TestTrue(TEXT("Calibration has root widget"), Calib->WidgetTree && Calib->WidgetTree->RootWidget);
			TestTrue(TEXT("Results has root widget"), Results->WidgetTree && Results->WidgetTree->RootWidget);

			FBattleOptionsModel Model;
			Model.Open(15.0f, true, false);
			Options->ShowModel(Model);

			int32 ClickedOptionRow = INDEX_NONE;
			Options->OnIndexClicked.AddLambda([&ClickedOptionRow](int32 Index) { ClickedOptionRow = Index; });
			Options->WidgetTree->ForEachWidget([](UWidget* Widget)
			{
				if (UBattleClickButton* Btn = Cast<UBattleClickButton>(Widget))
				{
					if (Btn->GetClickIndex() == 3)
					{
						Btn->OnClicked.Broadcast();
					}
				}
			});
			TestEqual(TEXT("Clicking option row 3 broadcasts index 3"), ClickedOptionRow, 3);

			// Calibration lifecycle: enough samples -> suggested offset
			TestFalse(TEXT("Calibration initially not running"), Calib->IsRunning());
			TestFalse(TEXT("Calibration initially not complete"), Calib->IsComplete());

			Calib->StartCalibration(100.0);
			TestTrue(TEXT("Calibration running after StartCalibration"), Calib->IsRunning());
			TestFalse(TEXT("Calibration not complete at start"), Calib->IsComplete());

			for (int32 PulseIdx = 0; PulseIdx < 5; ++PulseIdx)
			{
				const double PressTime = 100.0 + Calib->GetCalibration().PulseTime(PulseIdx) + 0.035;
				Calib->SetClock(PressTime);
				Calib->RecordPress(PressTime);
			}
			TestEqual(TEXT("Five calibration samples recorded"), Calib->GetCalibration().NumSamples(), 5);

			Calib->SetClock(100.0 + Calib->GetCalibration().TotalDuration());
			TestFalse(TEXT("Calibration no longer running after TotalDuration"), Calib->IsRunning());
			TestTrue(TEXT("Calibration complete after TotalDuration"), Calib->IsComplete());
			TestTrue(TEXT("Calibration produced result"), Calib->GetCalibration().HasResult());
			TestNearlyEqual(TEXT("Suggested offset is 35 ms"), Calib->GetCalibration().SuggestedOffsetSeconds(), 0.035, 1e-6);

			// Press after completion is ignored
			Calib->RecordPress(100.0 + Calib->GetCalibration().PulseTime(5));
			TestEqual(TEXT("Press after completion ignored"), Calib->GetCalibration().NumSamples(), 5);

			// Insufficient samples path
			Calib->StartCalibration(200.0);
			TestTrue(TEXT("Calibration restarted cleanly"), Calib->IsRunning());
			Calib->SetClock(200.0 + Calib->GetCalibration().TotalDuration());
			TestTrue(TEXT("Second run complete"), Calib->IsComplete());
			TestFalse(TEXT("Second run has insufficient samples"), Calib->GetCalibration().HasResult());

			// Results widget victory/defeat and click forwarding
			Results->ShowVictory(240);
			Results->ShowDefeat();
			int32 ClickedResultsIndex = INDEX_NONE;
			Results->OnIndexClicked.AddLambda([&ClickedResultsIndex](int32 Index) { ClickedResultsIndex = Index; });
			Results->WidgetTree->ForEachWidget([](UWidget* Widget)
			{
				if (UBattleClickButton* Btn = Cast<UBattleClickButton>(Widget))
				{
					Btn->OnClicked.Broadcast();
				}
			});
			TestEqual(TEXT("Clicking restart button broadcasts index 0"), ClickedResultsIndex, 0);
		});

		It(TEXT("hosts exclusive modals in UBattleHUDWidget and routes results restart in ABattlePlayerController"), [this]()
		{
			FScopedUserSettingsRestore GuardedUserSettings;
			FScopedModalTestWorld TestWorld;
			if (!TestTrue(TEXT("Created game world"), TestWorld.Create()))
			{
				return;
			}

			UBattleHUDWidget* Hud = CreateWidget<UBattleHUDWidget>(TestWorld.World, UBattleHUDWidget::StaticClass());
			if (!TestNotNull(TEXT("HUD created"), Hud))
			{
				return;
			}

			TestNotNull(TEXT("OptionsWidget hosted"), Hud->GetOptionsWidget());
			TestNotNull(TEXT("CalibrationWidget hosted"), Hud->GetCalibrationWidget());
			TestNotNull(TEXT("ResultsWidget hosted"), Hud->GetResultsWidget());
			TestNotNull(TEXT("CampWidget hosted"), Hud->GetCampWidget());
			if (!Hud->GetOptionsWidget() || !Hud->GetCalibrationWidget() || !Hud->GetResultsWidget() || !Hud->GetCampWidget())
			{
				return;
			}

			TestEqual(TEXT("ModalLayer has five children"), Hud->GetModalLayer()->GetChildrenCount(), 5);
			TestEqual(TEXT("OptionsWidget starts Collapsed"), Hud->GetOptionsWidget()->GetVisibility(), ESlateVisibility::Collapsed);
			TestEqual(TEXT("CalibrationWidget starts Collapsed"), Hud->GetCalibrationWidget()->GetVisibility(), ESlateVisibility::Collapsed);
			TestEqual(TEXT("ResultsWidget starts Collapsed"), Hud->GetResultsWidget()->GetVisibility(), ESlateVisibility::Collapsed);
			TestEqual(TEXT("CampWidget starts Collapsed"), Hud->GetCampWidget()->GetVisibility(), ESlateVisibility::Collapsed);

			FBattleOptionsModel OptModel;
			OptModel.Open(20.0f, false, true);
			Hud->ShowOptions(OptModel);
			TestEqual(TEXT("OptionsWidget visible after ShowOptions"), Hud->GetOptionsWidget()->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
			TestEqual(TEXT("CalibrationWidget collapsed during Options"), Hud->GetCalibrationWidget()->GetVisibility(), ESlateVisibility::Collapsed);
			TestEqual(TEXT("ResultsWidget collapsed during Options"), Hud->GetResultsWidget()->GetVisibility(), ESlateVisibility::Collapsed);
			TestEqual(TEXT("CampWidget collapsed during Options"), Hud->GetCampWidget()->GetVisibility(), ESlateVisibility::Collapsed);

			Hud->ShowCalibration(50.0);
			TestEqual(TEXT("OptionsWidget collapsed during Calibration"), Hud->GetOptionsWidget()->GetVisibility(), ESlateVisibility::Collapsed);
			TestEqual(TEXT("CalibrationWidget visible after ShowCalibration"), Hud->GetCalibrationWidget()->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
			TestTrue(TEXT("CalibrationWidget running after ShowCalibration"), Hud->GetCalibrationWidget()->IsRunning());
			TestEqual(TEXT("ResultsWidget collapsed during Calibration"), Hud->GetResultsWidget()->GetVisibility(), ESlateVisibility::Collapsed);
			TestEqual(TEXT("CampWidget collapsed during Calibration"), Hud->GetCampWidget()->GetVisibility(), ESlateVisibility::Collapsed);

			Hud->ShowResults(true, 180);
			TestEqual(TEXT("OptionsWidget collapsed during Results"), Hud->GetOptionsWidget()->GetVisibility(), ESlateVisibility::Collapsed);
			TestEqual(TEXT("CalibrationWidget collapsed during Results"), Hud->GetCalibrationWidget()->GetVisibility(), ESlateVisibility::Collapsed);
			TestEqual(TEXT("ResultsWidget visible after ShowResults"), Hud->GetResultsWidget()->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
			TestEqual(TEXT("CampWidget collapsed during Results"), Hud->GetCampWidget()->GetVisibility(), ESlateVisibility::Collapsed);

			Hud->CloseModal();
			TestEqual(TEXT("OptionsWidget collapsed after CloseModal"), Hud->GetOptionsWidget()->GetVisibility(), ESlateVisibility::Collapsed);
			TestEqual(TEXT("CalibrationWidget collapsed after CloseModal"), Hud->GetCalibrationWidget()->GetVisibility(), ESlateVisibility::Collapsed);
			TestEqual(TEXT("ResultsWidget collapsed after CloseModal"), Hud->GetResultsWidget()->GetVisibility(), ESlateVisibility::Collapsed);
			TestEqual(TEXT("CampWidget collapsed after CloseModal"), Hud->GetCampWidget()->GetVisibility(), ESlateVisibility::Collapsed);

			// Spawn Director first so PC BeginPlay immediately binds OnFlowStateChanged and OnPresentEvent.
			ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
			if (!TestNotNull(TEXT("Director spawned"), Director))
			{
				return;
			}

			double FakeNow = 10.0;
			Director->Encounter = AscendantTestFixtures::MakeTransientEncounter(1, 1, 13);
			Director->Pacing = FBattleEventPacing::Instant();
			Director->bAutoPlay = true;
			Director->SetTimeSource([&FakeNow]() { return FakeNow; });

			TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());

			ABattlePlayerController* PC = TestWorld.World->SpawnActor<ABattlePlayerController>();
			if (!TestNotNull(TEXT("Controller spawned"), PC))
			{
				return;
			}
			TestEqual(TEXT("PC bound to Director"), PC->GetDirector(), Director);

			constexpr float Dt = 1.0f / 30.0f;
			for (int32 Step = 0; Step < 240 && Director->GetFlowState() != EBattleFlowState::Finished; ++Step)
			{
				FakeNow += Dt;
				TestWorld.Tick(Dt);
			}

			TestEqual(TEXT("Battle reached Finished"), Director->GetFlowState(), EBattleFlowState::Finished);
			TestEqual(TEXT("Menu hidden in Results modal"), PC->GetMenuModel().GetStep(), EBattleMenuStep::Hidden);

			PC->HandleBack();
			TestEqual(TEXT("HandleBack ignored in Results modal"), Director->GetFlowState(), EBattleFlowState::Finished);

			// Opening and closing Options during Results returns cleanly to Results without WrongPhase simulation mutation
			PC->OnOptions();
			if (PC->GetHUDWidget() && PC->GetHUDWidget()->GetOptionsWidget())
			{
				TestEqual(
					TEXT("OptionsWidget visible when opened from Results"),
					PC->GetHUDWidget()->GetOptionsWidget()->GetVisibility(),
					ESlateVisibility::SelfHitTestInvisible);
			}
			PC->OnNavigate(1, 0);
			TestTrue(TEXT("Toggled TimingAssist in OptionsModel during Results"), PC->GetOptionsModel().IsTimingAssistEnabled());
			PC->OnOptions();
			TestEqual(TEXT("Battle remains Finished after closing Options from Results"), Director->GetFlowState(), EBattleFlowState::Finished);
			TestFalse(
				TEXT("Finished simulation settings untouched by WrongPhase ApplyAccessibility"),
				Director->GetSimulation().GetSettings().bTimingAssist);
			if (PC->GetHUDWidget() && PC->GetHUDWidget()->GetResultsWidget())
			{
				TestEqual(
					TEXT("ResultsWidget restored after closing Options from Results"),
					PC->GetHUDWidget()->GetResultsWidget()->GetVisibility(),
					ESlateVisibility::SelfHitTestInvisible);
			}

			PC->HandleMenuIndexClicked(0);
			TestEqual(TEXT("HandleMenuIndexClicked ignored while modal active"), Director->GetFlowState(), EBattleFlowState::Finished);

			PC->HandleConfirm();
			TestNotEqual(TEXT("HandleConfirm on Results restarts battle"), Director->GetFlowState(), EBattleFlowState::Finished);
		});

		It(TEXT("toggles post-run selection and cursor markers on UBattleCalibrationWidget"), [this]()
		{
			FScopedModalTestWorld TestWorld;
			if (!TestTrue(TEXT("Created game world"), TestWorld.Create()))
			{
				return;
			}

			UBattleCalibrationWidget* Calib = CreateWidget<UBattleCalibrationWidget>(TestWorld.World, UBattleCalibrationWidget::StaticClass());
			if (!TestNotNull(TEXT("Calibration widget created"), Calib) || !TestNotNull(TEXT("WidgetTree exists"), Calib->WidgetTree.Get()))
			{
				return;
			}

			UBattleClickButton* ApplyButton = Calib->WidgetTree->FindWidget<UBattleClickButton>(TEXT("ApplyButton"));
			UBattleClickButton* RetryButton = Calib->WidgetTree->FindWidget<UBattleClickButton>(TEXT("RetryButton"));
			UBattleShapeMarkerWidget* ApplyCursor = Calib->WidgetTree->FindWidget<UBattleShapeMarkerWidget>(TEXT("ApplyCursor"));
			UBattleShapeMarkerWidget* RetryCursor = Calib->WidgetTree->FindWidget<UBattleShapeMarkerWidget>(TEXT("RetryCursor"));
			if (!TestNotNull(TEXT("ApplyButton exists"), ApplyButton)
				|| !TestNotNull(TEXT("RetryButton exists"), RetryButton)
				|| !TestNotNull(TEXT("ApplyCursor exists"), ApplyCursor)
				|| !TestNotNull(TEXT("RetryCursor exists"), RetryCursor))
			{
				return;
			}

			Calib->StartCalibration(100.0);
			TestEqual(TEXT("Selected button starts at 0"), Calib->GetSelectedPostRunButton(), 0);
			Calib->MovePostRunSelection(1);
			TestEqual(TEXT("MovePostRunSelection ignored while running"), Calib->GetSelectedPostRunButton(), 0);

			for (int32 PulseIdx = 0; PulseIdx < 5; ++PulseIdx)
			{
				const double PressTime = 100.0 + Calib->GetCalibration().PulseTime(PulseIdx) + 0.035;
				Calib->SetClock(PressTime);
				Calib->RecordPress(PressTime);
			}
			Calib->SetClock(100.0 + Calib->GetCalibration().TotalDuration());

			TestTrue(TEXT("Calibration complete with valid result"), Calib->IsComplete() && Calib->GetCalibration().HasResult());
			TestEqual(TEXT("Defaults to Apply on valid completion"), Calib->GetSelectedPostRunButton(), 0);
			TestTrue(TEXT("ApplyButton enabled with valid result"), ApplyButton->GetIsEnabled());
			TestTrue(TEXT("RetryButton enabled"), RetryButton->GetIsEnabled());
			TestEqual(TEXT("ApplyCursor visible when Apply selected"), ApplyCursor->GetVisibility(), ESlateVisibility::HitTestInvisible);
			TestEqual(TEXT("RetryCursor hidden when Apply selected"), RetryCursor->GetVisibility(), ESlateVisibility::Hidden);

			Calib->MovePostRunSelection(1);
			TestEqual(TEXT("MovePostRunSelection forward selects Retry"), Calib->GetSelectedPostRunButton(), 1);
			TestEqual(TEXT("ApplyCursor hidden when Retry selected"), ApplyCursor->GetVisibility(), ESlateVisibility::Hidden);
			TestEqual(TEXT("RetryCursor visible when Retry selected"), RetryCursor->GetVisibility(), ESlateVisibility::HitTestInvisible);

			Calib->MovePostRunSelection(1);
			TestEqual(TEXT("MovePostRunSelection forward wraps back to Apply"), Calib->GetSelectedPostRunButton(), 0);
			TestEqual(TEXT("ApplyCursor visible after wrap"), ApplyCursor->GetVisibility(), ESlateVisibility::HitTestInvisible);
			TestEqual(TEXT("RetryCursor hidden after wrap"), RetryCursor->GetVisibility(), ESlateVisibility::Hidden);

			Calib->MovePostRunSelection(-1);
			TestEqual(TEXT("MovePostRunSelection backward wraps to Retry"), Calib->GetSelectedPostRunButton(), 1);
			Calib->MovePostRunSelection(0);
			TestEqual(TEXT("MovePostRunSelection zero delta is no-op"), Calib->GetSelectedPostRunButton(), 1);

			// Insufficient samples locks selection to Retry (1)
			Calib->StartCalibration(200.0);
			TestEqual(TEXT("StartCalibration resets selection to 0"), Calib->GetSelectedPostRunButton(), 0);
			Calib->SetClock(200.0 + Calib->GetCalibration().TotalDuration());

			TestTrue(TEXT("Second run complete without result"), Calib->IsComplete() && !Calib->GetCalibration().HasResult());
			TestEqual(TEXT("Insufficient samples locks selection to Retry"), Calib->GetSelectedPostRunButton(), 1);
			TestFalse(TEXT("ApplyButton disabled without result"), ApplyButton->GetIsEnabled());
			TestEqual(TEXT("ApplyCursor hidden when Apply disabled"), ApplyCursor->GetVisibility(), ESlateVisibility::Hidden);
			TestEqual(TEXT("RetryCursor visible when locked to Retry"), RetryCursor->GetVisibility(), ESlateVisibility::HitTestInvisible);

			Calib->MovePostRunSelection(1);
			TestEqual(TEXT("MovePostRunSelection forward stays on Retry without result"), Calib->GetSelectedPostRunButton(), 1);
			Calib->MovePostRunSelection(-1);
			TestEqual(TEXT("MovePostRunSelection backward stays on Retry without result"), Calib->GetSelectedPostRunButton(), 1);
		});

		It(TEXT("routes calibration retry apply and options close end-to-end in ABattlePlayerController"), [this]()
		{
			FScopedUserSettingsRestore GuardedUserSettings;
			FScopedModalTestWorld TestWorld;
			if (!TestTrue(TEXT("Created game world"), TestWorld.Create()))
			{
				return;
			}

			ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
			if (!TestNotNull(TEXT("Director spawned"), Director))
			{
				return;
			}

			double FakeNow = 50.0;
			Director->Encounter = AscendantTestFixtures::MakeTransientEncounter(1, 1, 17);
			Director->Pacing = FBattleEventPacing::Instant();
			Director->bAutoPlay = false;
			Director->SetTimeSource([&FakeNow]() { return FakeNow; });

			TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());

			constexpr float Dt = 1.0f / 30.0f;
			for (int32 Step = 0; Step < 30 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++Step)
			{
				FakeNow += Dt;
				TestWorld.Tick(Dt);
			}
			TestEqual(TEXT("Director reached AwaitingCommand"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);

			ABattlePlayerController* PC = TestWorld.World->SpawnActor<ABattlePlayerController>();
			if (!TestNotNull(TEXT("Controller spawned"), PC))
			{
				return;
			}
			TestEqual(TEXT("PC bound to Director"), PC->GetDirector(), Director);

			UBattleHUDWidget* Hud = PC->GetHUDWidget();
			if (!TestNotNull(TEXT("PC created HUDWidget"), Hud))
			{
				return;
			}
			UBattleOptionsWidget* OptsWidget = Hud->GetOptionsWidget();
			UBattleCalibrationWidget* CalibWidget = Hud->GetCalibrationWidget();
			if (!TestNotNull(TEXT("OptionsWidget hosted"), OptsWidget)
				|| !TestNotNull(TEXT("CalibrationWidget hosted"), CalibWidget))
			{
				return;
			}

			// 1) Open Options -> navigate to Calibrate -> Confirm
			PC->OnOptions();
			TestEqual(TEXT("OptionsWidget visible"), OptsWidget->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
			TestNearlyEqual(TEXT("Initial latency offset is 0 ms"), PC->GetOptionsModel().GetLatencyOffsetMs(), 0.0f, 1e-4f);
			TestFalse(TEXT("OptionsModel starts non-dirty"), PC->GetOptionsModel().IsDirty());

			PC->OnNavigate(0, 7);
			TestEqual(TEXT("Selected row is Calibrate"), PC->GetOptionsModel().GetSelectedRow(), EBattleOptionRow::Calibrate);

			const double FirstRunStart = FakeNow;
			PC->HandleConfirm();
			TestEqual(TEXT("CalibrationWidget visible"), CalibWidget->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
			TestTrue(TEXT("CalibrationWidget running"), CalibWidget->IsRunning());

			// 2) Record 5 pulses (+35 ms late), complete run, navigate to Retry, Confirm -> restarts calibration
			for (int32 PulseIdx = 0; PulseIdx < 5; ++PulseIdx)
			{
				FakeNow = FirstRunStart + CalibWidget->GetCalibration().PulseTime(PulseIdx) + 0.035;
				PC->OnStrike();
			}
			FakeNow = FirstRunStart + CalibWidget->GetCalibration().TotalDuration();
			TestWorld.Tick(Dt);

			TestTrue(TEXT("First calibration run complete"), CalibWidget->IsComplete());
			TestTrue(TEXT("First calibration run has result"), CalibWidget->GetCalibration().HasResult());
			TestEqual(TEXT("Post-run selection defaults to Apply"), CalibWidget->GetSelectedPostRunButton(), 0);

			PC->OnNavigate(1, 0);
			TestEqual(TEXT("OnNavigate right selects Retry"), CalibWidget->GetSelectedPostRunButton(), 1);

			const double SecondRunStart = FakeNow;
			PC->HandleConfirm();
			TestTrue(TEXT("Confirming Retry restarts calibration"), CalibWidget->IsRunning());
			TestFalse(TEXT("Restarted calibration is not complete"), CalibWidget->IsComplete());
			TestEqual(TEXT("Restarted calibration cleared samples"), CalibWidget->GetCalibration().NumSamples(), 0);
			TestNearlyEqual(TEXT("OptionsModel latency unchanged after Retry"), PC->GetOptionsModel().GetLatencyOffsetMs(), 0.0f, 1e-4f);

			// 3) Complete second run with +35 ms late presses -> toggle post-run selection -> Confirm Apply -> Close Options
			for (int32 PulseIdx = 0; PulseIdx < 6; ++PulseIdx)
			{
				FakeNow = SecondRunStart + CalibWidget->GetCalibration().PulseTime(PulseIdx) + 0.035;
				PC->OnStrike();
			}
			FakeNow = SecondRunStart + CalibWidget->GetCalibration().TotalDuration();
			TestWorld.Tick(Dt);

			TestTrue(TEXT("Second calibration run complete"), CalibWidget->IsComplete());
			TestTrue(TEXT("Second calibration run has result"), CalibWidget->GetCalibration().HasResult());
			TestEqual(TEXT("Second run defaults to Apply"), CalibWidget->GetSelectedPostRunButton(), 0);

			PC->OnNavigate(0, 1);
			TestEqual(TEXT("OnNavigate down also toggles to Retry"), CalibWidget->GetSelectedPostRunButton(), 1);
			PC->OnNavigate(-1, 0);
			TestEqual(TEXT("OnNavigate left wraps back to Apply"), CalibWidget->GetSelectedPostRunButton(), 0);

			PC->HandleConfirm();
			TestEqual(TEXT("Returned to OptionsWidget after Apply"), OptsWidget->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
			TestEqual(TEXT("CalibrationWidget collapsed after Apply"), CalibWidget->GetVisibility(), ESlateVisibility::Collapsed);
			TestNearlyEqual(TEXT("OptionsModel latency set to 35 ms"), PC->GetOptionsModel().GetLatencyOffsetMs(), 35.0f, 1e-4f);
			TestTrue(TEXT("OptionsModel dirty after applying 35 ms"), PC->GetOptionsModel().IsDirty());

			PC->OnNavigate(0, 1);
			TestEqual(TEXT("Selected row moved to Close"), PC->GetOptionsModel().GetSelectedRow(), EBattleOptionRow::Close);
			PC->HandleConfirm();

			TestEqual(TEXT("OptionsWidget collapsed after Close"), OptsWidget->GetVisibility(), ESlateVisibility::Collapsed);
			TestNearlyEqual(
				TEXT("Simulation InputLatencyOffset updated to 0x035 seconds"),
				Director->GetSimulation().GetSettings().InputLatencyOffset,
				0.035,
				1e-6);

			// 4) Mouse click on ApplyButton when post-run cursor was moved to Retry still selects and applies Apply
			PC->OnOptions();
			PC->OnNavigate(0, 7);
			const double ThirdRunStart = FakeNow;
			PC->HandleConfirm();
			for (int32 PulseIdx = 0; PulseIdx < 5; ++PulseIdx)
			{
				FakeNow = ThirdRunStart + CalibWidget->GetCalibration().PulseTime(PulseIdx) + 0.020;
				PC->OnStrike();
			}
			FakeNow = ThirdRunStart + CalibWidget->GetCalibration().TotalDuration();
			TestWorld.Tick(Dt);
			PC->OnNavigate(1, 0);
			TestEqual(TEXT("Cursor moved to Retry before mouse click"), CalibWidget->GetSelectedPostRunButton(), 1);

			if (UBattleClickButton* ApplyBtn = CalibWidget->WidgetTree->FindWidget<UBattleClickButton>(TEXT("ApplyButton")))
			{
				ApplyBtn->OnClicked.Broadcast();
			}
			TestEqual(TEXT("Clicking ApplyButton selects index 0"), CalibWidget->GetSelectedPostRunButton(), 0);
			TestNearlyEqual(TEXT("Clicking ApplyButton applied 20 ms to OptionsModel"), PC->GetOptionsModel().GetLatencyOffsetMs(), 20.0f, 1e-4f);
			PC->OnOptions();
			TestNearlyEqual(
				TEXT("Simulation InputLatencyOffset updated to 0x020 seconds"),
				Director->GetSimulation().GetSettings().InputLatencyOffset,
				0.020,
				1e-6);
		});

		It(TEXT("emits OnPulseCrossed once per calibration pulse and previews audio settings live in controller"), [this]()
		{
			FScopedUserSettingsRestore GuardedUserSettings;
			FScopedModalTestWorld TestWorld;
			if (!TestTrue(TEXT("Created game world"), TestWorld.Create()))
			{
				return;
			}

			UBattleCalibrationWidget* StandaloneCalib = CreateWidget<UBattleCalibrationWidget>(TestWorld.World, UBattleCalibrationWidget::StaticClass());
			if (!TestNotNull(TEXT("Standalone calibration widget created"), StandaloneCalib))
			{
				return;
			}

			TArray<int32> EmittedPulses;
			StandaloneCalib->OnPulseCrossed.AddLambda([&EmittedPulses](int32 PulseIdx) { EmittedPulses.Add(PulseIdx); });
			StandaloneCalib->StartCalibration(10.0);
			StandaloneCalib->SetClock(11.4); // < 10.0 + 1.5
			TestEqual(TEXT("No pulse before FirstPulseTime"), EmittedPulses.Num(), 0);

			for (int32 StepIdx = 0; StepIdx < 40; ++StepIdx)
			{
				StandaloneCalib->SetClock(10.0 + 0.25 * static_cast<double>(StepIdx + 1));
			}
			TestEqual(TEXT("All 8 pulses emitted exactly once"), EmittedPulses.Num(), 8);
			for (int32 PulseIdx = 0; PulseIdx < 8; ++PulseIdx)
			{
				TestEqual(TEXT("Pulse index in order"), EmittedPulses[PulseIdx], PulseIdx);
			}

			EmittedPulses.Reset();
			StandaloneCalib->StartCalibration(50.0);
			StandaloneCalib->SetClock(51.6);
			TestEqual(TEXT("Restarting calibration resets pulse watermark"), EmittedPulses.Num(), 1);

			// Live volume preview & UI cues through ABattlePlayerController -> UBattleAudioPlayer
			ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
			if (!TestNotNull(TEXT("Director spawned"), Director))
			{
				return;
			}

			double FakeNow = 100.0;
			Director->Encounter = AscendantTestFixtures::MakeTransientEncounter(1, 1, 23);
			Director->Pacing = FBattleEventPacing::Instant();
			Director->bAutoPlay = false;
			Director->SetTimeSource([&FakeNow]() { return FakeNow; });
			TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());

			constexpr float Dt = 1.0f / 30.0f;
			for (int32 Step = 0; Step < 20 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++Step)
			{
				FakeNow += Dt;
				TestWorld.Tick(Dt);
			}

			ABattlePlayerController* PC = TestWorld.World->SpawnActor<ABattlePlayerController>();
			UBattleAudioPlayer* Audio = Director->GetAudioPlayer();
			if (!TestNotNull(TEXT("PC spawned"), PC) || !TestNotNull(TEXT("AudioPlayer valid"), Audio))
			{
				return;
			}

			PC->OnOptions();
			TestTrue(TEXT("MenuConfirm cue fired on opening Options"), Audio->GetTriggeredCueCount(EBattleSoundCue::MenuConfirm) >= 1);

			// Navigate down 3 rows -> AscendCinematics (index 3) and cycle Full -> Short
			PC->OnNavigate(0, 3);
			TestEqual(TEXT("Selected row is AscendCinematics"), PC->GetOptionsModel().GetSelectedRow(), EBattleOptionRow::AscendCinematics);
			PC->OnNavigate(1, 0);
			TestEqual(TEXT("Cycled AscendCinematics to Short"), PC->GetOptionsModel().GetAscendCinematicMode(), EAscendCinematicMode::Short);

			// Navigate down 1 row -> MusicVolume (index 4)
			PC->OnNavigate(0, 1);
			TestEqual(TEXT("Selected row is MusicVolume"), PC->GetOptionsModel().GetSelectedRow(), EBattleOptionRow::MusicVolume);
			PC->OnNavigate(-1, 0); // 70 -> 65 live
			TestEqual(TEXT("Live MusicVolume updated on AudioPlayer before close"), Audio->GetMusicVolumePercent(), 65);
			TestTrue(TEXT("MenuNavigate cue fired"), Audio->GetTriggeredCueCount(EBattleSoundCue::MenuNavigate) >= 3);

			// Navigate down 1 row -> SfxVolume (index 5)
			PC->OnNavigate(0, 1);
			TestEqual(TEXT("Selected row is SfxVolume"), PC->GetOptionsModel().GetSelectedRow(), EBattleOptionRow::SfxVolume);
			PC->OnNavigate(1, 0); // 85 -> 90 live
			TestEqual(TEXT("Live SfxVolume updated on AudioPlayer before close"), Audio->GetSfxVolumePercent(), 90);

			// Navigate to Calibrate (index 7) -> Confirm -> advance past pulse 0 -> verify CalibrationPulse cue
			PC->OnNavigate(0, 2);
			TestEqual(TEXT("Selected row is Calibrate"), PC->GetOptionsModel().GetSelectedRow(), EBattleOptionRow::Calibrate);
			const double CalibStart = FakeNow;
			PC->HandleConfirm();
			TestTrue(TEXT("MenuConfirm cue fired on confirming Calibrate"), Audio->GetTriggeredCueCount(EBattleSoundCue::MenuConfirm) >= 2);
			FakeNow = CalibStart + 1.6;
			TestWorld.Tick(Dt);
			TestEqual(TEXT("CalibrationPulse cue routed to AudioPlayer"), Audio->GetTriggeredCueCount(EBattleSoundCue::CalibrationPulse), 1);

			// Back out to Options, then Back out to close and persist
			PC->HandleBack();
			TestTrue(TEXT("MenuBack cue fired"), Audio->GetTriggeredCueCount(EBattleSoundCue::MenuBack) >= 1);
			PC->HandleBack();
			if (const UAscendantUserSettings* Saved = UAscendantUserSettings::Get())
			{
				TestEqual(TEXT("Saved AscendCinematicMode Short"), Saved->GetAscendCinematicMode(), EAscendCinematicMode::Short);
				TestEqual(TEXT("Saved MusicVolumePercent 65"), Saved->GetMusicVolumePercent(), 65);
				TestEqual(TEXT("Saved SfxVolumePercent 90"), Saved->GetSfxVolumePercent(), 90);
			}
		});
	});
}

#endif
