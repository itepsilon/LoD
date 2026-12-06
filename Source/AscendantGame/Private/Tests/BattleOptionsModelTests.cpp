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
#include "Battle/BattleDirector.h"
#include "Game/BattlePlayerController.h"
#include "UI/BattleCalibrationWidget.h"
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
			TestFalse(TEXT("Freshly opened model is not dirty"), Model.IsDirty());
		});

		It(TEXT("wraps selection forward and backward across all five rows"), [this]()
		{
			FBattleOptionsModel Model;
			Model.Open(0.0f, false, false);

			Model.MoveSelection(-1);
			TestEqual(TEXT("Backward from 0 wraps to Close"), Model.GetSelectedRow(), EBattleOptionRow::Close);
			TestEqual(TEXT("Selected index is 4"), Model.GetSelectedIndex(), 4);

			Model.MoveSelection(1);
			TestEqual(TEXT("Forward from 4 wraps to TimingAssist"), Model.GetSelectedRow(), EBattleOptionRow::TimingAssist);

			Model.MoveSelection(3);
			TestEqual(TEXT("Index 3 is Calibrate"), Model.GetSelectedRow(), EBattleOptionRow::Calibrate);
		});

		It(TEXT("adjusts booleans and steps latency clamped within plus or minus 100 ms"), [this]()
		{
			FBattleOptionsModel Model;
			Model.Open(95.0f, false, false);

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

			// Row 2: LatencyOffset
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
			Model.Open(0.0f, false, false);

			// TimingAssist
			TestEqual(TEXT("Confirm TimingAssist returns None"), Model.Confirm(), EBattleOptionsAction::None);
			TestTrue(TEXT("Confirm TimingAssist toggled bool"), Model.IsTimingAssistEnabled());

			// AutoStrike
			Model.MoveSelection(1);
			TestEqual(TEXT("Confirm AutoStrike returns None"), Model.Confirm(), EBattleOptionsAction::None);
			TestTrue(TEXT("Confirm AutoStrike toggled bool"), Model.IsAutoStrikeEnabled());

			// LatencyOffset
			Model.MoveSelection(1);
			TestEqual(TEXT("Confirm LatencyOffset returns None"), Model.Confirm(), EBattleOptionsAction::None);

			// Calibrate
			Model.MoveSelection(1);
			TestEqual(TEXT("Confirm Calibrate returns OpenCalibration"), Model.Confirm(), EBattleOptionsAction::OpenCalibration);

			// Close
			Model.MoveSelection(1);
			TestEqual(TEXT("Confirm Close returns Close"), Model.Confirm(), EBattleOptionsAction::Close);
		});

		It(TEXT("clamps and rounds SetLatencyOffsetMs and tracks dirty state"), [this]()
		{
			FBattleOptionsModel Model;
			Model.Open(10.0f, false, false);
			TestFalse(TEXT("Starts clean"), Model.IsDirty());

			Model.SetLatencyOffsetMs(37.6f);
			TestNearlyEqual(TEXT("Rounds 37x6 to 38"), Model.GetLatencyOffsetMs(), 38.0f, 1e-4f);
			TestTrue(TEXT("Dirty when latency differs from initial"), Model.IsDirty());

			Model.SetLatencyOffsetMs(250.0f);
			TestNearlyEqual(TEXT("Clamps above +100"), Model.GetLatencyOffsetMs(), 100.0f, 1e-4f);

			Model.SetLatencyOffsetMs(-250.0f);
			TestNearlyEqual(TEXT("Clamps below -100"), Model.GetLatencyOffsetMs(), -100.0f, 1e-4f);

			Model.SetLatencyOffsetMs(10.0f);
			TestFalse(TEXT("Clean again when set back to initial value"), Model.IsDirty());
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

			Model.MoveSelection(3);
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
			if (!Hud->GetOptionsWidget() || !Hud->GetCalibrationWidget() || !Hud->GetResultsWidget())
			{
				return;
			}

			TestEqual(TEXT("ModalLayer has four children"), Hud->GetModalLayer()->GetChildrenCount(), 4);
			TestEqual(TEXT("OptionsWidget starts Collapsed"), Hud->GetOptionsWidget()->GetVisibility(), ESlateVisibility::Collapsed);
			TestEqual(TEXT("CalibrationWidget starts Collapsed"), Hud->GetCalibrationWidget()->GetVisibility(), ESlateVisibility::Collapsed);
			TestEqual(TEXT("ResultsWidget starts Collapsed"), Hud->GetResultsWidget()->GetVisibility(), ESlateVisibility::Collapsed);

			FBattleOptionsModel OptModel;
			OptModel.Open(20.0f, false, true);
			Hud->ShowOptions(OptModel);
			TestEqual(TEXT("OptionsWidget visible after ShowOptions"), Hud->GetOptionsWidget()->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
			TestEqual(TEXT("CalibrationWidget collapsed during Options"), Hud->GetCalibrationWidget()->GetVisibility(), ESlateVisibility::Collapsed);
			TestEqual(TEXT("ResultsWidget collapsed during Options"), Hud->GetResultsWidget()->GetVisibility(), ESlateVisibility::Collapsed);

			Hud->ShowCalibration(50.0);
			TestEqual(TEXT("OptionsWidget collapsed during Calibration"), Hud->GetOptionsWidget()->GetVisibility(), ESlateVisibility::Collapsed);
			TestEqual(TEXT("CalibrationWidget visible after ShowCalibration"), Hud->GetCalibrationWidget()->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
			TestTrue(TEXT("CalibrationWidget running after ShowCalibration"), Hud->GetCalibrationWidget()->IsRunning());
			TestEqual(TEXT("ResultsWidget collapsed during Calibration"), Hud->GetResultsWidget()->GetVisibility(), ESlateVisibility::Collapsed);

			Hud->ShowResults(true, 180);
			TestEqual(TEXT("OptionsWidget collapsed during Results"), Hud->GetOptionsWidget()->GetVisibility(), ESlateVisibility::Collapsed);
			TestEqual(TEXT("CalibrationWidget collapsed during Results"), Hud->GetCalibrationWidget()->GetVisibility(), ESlateVisibility::Collapsed);
			TestEqual(TEXT("ResultsWidget visible after ShowResults"), Hud->GetResultsWidget()->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);

			Hud->CloseModal();
			TestEqual(TEXT("OptionsWidget collapsed after CloseModal"), Hud->GetOptionsWidget()->GetVisibility(), ESlateVisibility::Collapsed);
			TestEqual(TEXT("CalibrationWidget collapsed after CloseModal"), Hud->GetCalibrationWidget()->GetVisibility(), ESlateVisibility::Collapsed);
			TestEqual(TEXT("ResultsWidget collapsed after CloseModal"), Hud->GetResultsWidget()->GetVisibility(), ESlateVisibility::Collapsed);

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

			PC->HandleMenuIndexClicked(0);
			TestEqual(TEXT("HandleMenuIndexClicked ignored while modal active"), Director->GetFlowState(), EBattleFlowState::Finished);

			PC->HandleConfirm();
			TestNotEqual(TEXT("HandleConfirm on Results restarts battle"), Director->GetFlowState(), EBattleFlowState::Finished);
		});
	});
}

#endif
