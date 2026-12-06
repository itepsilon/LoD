#include <limits>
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
#include "BattleAscendedStrike.h"
#include "BattleChainStrike.h"
#include "Battle/BattleDirector.h"
#include "UI/BattleChainRingWidget.h"
#include "UI/BattleDialWidget.h"
#include "UI/BattleHUDWidget.h"
#include "UI/BattlePromptMath.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FScopedPromptTestWorld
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

		~FScopedPromptTestWorld()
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

BEGIN_DEFINE_SPEC(FBattlePromptMathSpec, "Ascendant.Game.UI.PromptMath", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattlePromptMathSpec)

void FBattlePromptMathSpec::Define()
{
	Describe(TEXT("FBattlePromptMath"), [this]()
	{
		It(TEXT("interpolates and clamps RingRadius between MaxRadius and TargetRadius"), [this]()
		{
			const float TargetR = 40.0f;
			const float MaxR = 120.0f;

			TestNearlyEqual(TEXT("At lead time equals MaxRadius"),
				FBattlePromptMath::RingRadius(FBattlePromptMath::RingLeadTime, TargetR, MaxR), MaxR, 1e-3f);
			TestNearlyEqual(TEXT("Beyond lead time clamps to MaxRadius"),
				FBattlePromptMath::RingRadius(FBattlePromptMath::RingLeadTime + 0.5, TargetR, MaxR), MaxR, 1e-3f);
			TestNearlyEqual(TEXT("At half lead time equals midpoint"),
				FBattlePromptMath::RingRadius(FBattlePromptMath::RingLeadTime * 0.5, TargetR, MaxR), 80.0f, 1e-3f);
			TestNearlyEqual(TEXT("At target time equals TargetRadius"),
				FBattlePromptMath::RingRadius(0.0, TargetR, MaxR), TargetR, 1e-3f);
			TestNearlyEqual(TEXT("Past target time clamps to TargetRadius"),
				FBattlePromptMath::RingRadius(-0.15, TargetR, MaxR), TargetR, 1e-3f);
		});

		It(TEXT("determines IsRingVisible across lead time and scaled Good window"), [this]()
		{
			const double GoodScaled = 0.18;
			TestFalse(TEXT("Hidden before RingLeadTime"), FBattlePromptMath::IsRingVisible(0.71, GoodScaled));
			TestTrue(TEXT("Visible at RingLeadTime"), FBattlePromptMath::IsRingVisible(FBattlePromptMath::RingLeadTime, GoodScaled));
			TestTrue(TEXT("Visible at TargetTime"), FBattlePromptMath::IsRingVisible(0.0, GoodScaled));
			TestTrue(TEXT("Visible at closing boundary"), FBattlePromptMath::IsRingVisible(-GoodScaled, GoodScaled));
			TestFalse(TEXT("Hidden after Good window closes"), FBattlePromptMath::IsRingVisible(-GoodScaled - 0.01, GoodScaled));
		});

		It(TEXT("computes clockwise NeedleAngleDegrees and wraps full revolutions"), [this]()
		{
			TestNearlyEqual(TEXT("Zero is 0 degrees"), FBattlePromptMath::NeedleAngleDegrees(0.0), 0.0f, 1e-3f);
			TestNearlyEqual(TEXT("Quarter turn is 90 degrees"), FBattlePromptMath::NeedleAngleDegrees(0.25), 90.0f, 1e-3f);
			TestNearlyEqual(TEXT("Half turn is 180 degrees"), FBattlePromptMath::NeedleAngleDegrees(0.5), 180.0f, 1e-3f);
			TestNearlyEqual(TEXT("Full revolution wraps to 0 degrees"), FBattlePromptMath::NeedleAngleDegrees(1.0), 0.0f, 1e-3f);
			TestNearlyEqual(TEXT("One and a quarter wraps to 90 degrees"), FBattlePromptMath::NeedleAngleDegrees(1.25), 90.0f, 1e-3f);
			TestNearlyEqual(TEXT("Negative quarter wraps to 270 degrees"), FBattlePromptMath::NeedleAngleDegrees(-0.25), 270.0f, 1e-3f);
			TestNearlyEqual(TEXT("Non-finite returns 0 degrees"),
				FBattlePromptMath::NeedleAngleDegrees(std::numeric_limits<double>::quiet_NaN()), 0.0f, 1e-3f);
		});

		It(TEXT("computes ZoneArc at scale 1 and 1x5 including wrap across zero and one"), [this]()
		{
			double Start = 0.0;
			double End = 0.0;

			FBattlePromptMath::ZoneArc(0.2f, 0.3f, 1.0, Start, End);
			TestNearlyEqual(TEXT("Scale 1 start"), Start, 0.2, 1e-5);
			TestNearlyEqual(TEXT("Scale 1 end"), End, 0.3, 1e-5);

			FBattlePromptMath::ZoneArc(0.2f, 0.3f, 1.5, Start, End);
			TestNearlyEqual(TEXT("Scale 1x5 start"), Start, 0.175, 1e-5);
			TestNearlyEqual(TEXT("Scale 1x5 end"), End, 0.325, 1e-5);

			// Near 0: center 0.06, half-width 0.05 * 1.5 = 0.075 -> [-0.015, 0.135] shifted +1 -> [0.985, 1.135]
			FBattlePromptMath::ZoneArc(0.01f, 0.11f, 1.5, Start, End);
			TestTrue(TEXT("Wrap near 0 keeps OutStart in unit interval"), Start >= 0.0 && Start < 1.0);
			TestTrue(TEXT("Wrap near 0 produces OutEnd above 1"), End > 1.0);
			TestNearlyEqual(TEXT("Wrap near 0 preserves scaled width"), End - Start, 0.15, 1e-5);

			// Near 1: center 0.95, half-width 0.05 * 1.5 = 0.075 -> [0.875, 1.025]
			FBattlePromptMath::ZoneArc(0.90f, 1.00f, 1.5, Start, End);
			TestNearlyEqual(TEXT("Wrap near 1 start"), Start, 0.875, 1e-5);
			TestNearlyEqual(TEXT("Wrap near 1 end exceeds 1"), End, 1.025, 1e-5);
		});
	});

	Describe(TEXT("Strike prompt widgets and HUD wiring"), [this]()
	{
		It(TEXT("constructs ring and dial widgets and toggles them on HUD during strikes"), [this]()
		{
			FScopedPromptTestWorld TestWorld;
			if (!TestTrue(TEXT("Created game world"), TestWorld.Create()))
			{
				return;
			}

			UBattleChainRingWidget* StandaloneRing = CreateWidget<UBattleChainRingWidget>(TestWorld.World, UBattleChainRingWidget::StaticClass());
			UBattleDialWidget* StandaloneDial = CreateWidget<UBattleDialWidget>(TestWorld.World, UBattleDialWidget::StaticClass());
			if (!TestNotNull(TEXT("Ring widget created"), StandaloneRing) || !TestNotNull(TEXT("Dial widget created"), StandaloneDial))
			{
				return;
			}

			TestFalse(TEXT("Ring widget non-focusable"), StandaloneRing->IsFocusable());
			TestFalse(TEXT("Dial widget non-focusable"), StandaloneDial->IsFocusable());
			TestTrue(TEXT("Ring widget has root"), StandaloneRing->WidgetTree != nullptr && StandaloneRing->WidgetTree->RootWidget != nullptr);
			TestTrue(TEXT("Dial widget has root"), StandaloneDial->WidgetTree != nullptr && StandaloneDial->WidgetTree->RootWidget != nullptr);

			FChainStrikeRun ChainRun(AscendantTestFixtures::MakeThreeBeatChain(), FTimingSettings{}, false, 1);
			StandaloneRing->SetState(&ChainRun, 0.5);
			StandaloneRing->SetState(nullptr, 0.0);

			FAscendedStrikeRun DialRun(AscendantTestFixtures::MakeDial(), FTimingSettings{}, false);
			StandaloneDial->SetState(&DialRun, 0.25);
			StandaloneDial->SetState(nullptr, 0.0);

			UBattleHUDWidget* Hud = CreateWidget<UBattleHUDWidget>(TestWorld.World, UBattleHUDWidget::StaticClass());
			if (!TestNotNull(TEXT("HUD created"), Hud) || !TestNotNull(TEXT("PromptLayer exists"), Hud->GetPromptLayer()))
			{
				return;
			}

			TestEqual(TEXT("PromptLayer has two children"), Hud->GetPromptLayer()->GetChildrenCount(), 2);
			UBattleChainRingWidget* HudRing = Cast<UBattleChainRingWidget>(Hud->GetPromptLayer()->GetChildAt(0));
			UBattleDialWidget* HudDial = Cast<UBattleDialWidget>(Hud->GetPromptLayer()->GetChildAt(1));
			if (!TestNotNull(TEXT("HudRing present"), HudRing) || !TestNotNull(TEXT("HudDial present"), HudDial))
			{
				return;
			}

			TestEqual(TEXT("HudRing starts Collapsed"), HudRing->GetVisibility(), ESlateVisibility::Collapsed);
			TestEqual(TEXT("HudDial starts Collapsed"), HudDial->GetVisibility(), ESlateVisibility::Collapsed);

			ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
			if (!TestNotNull(TEXT("Director spawned"), Director))
			{
				return;
			}

			UBattleEncounterDefinition* Encounter = AscendantTestFixtures::MakeTransientEncounter(1, 1, 7);
			Encounter->Enemies[0]->MaxHP = 1000;
			for (FBeatSpec& Beat : Encounter->Party[0]->ChainStrikes[0]->Beats)
			{
				Beat.SpiritGain = 50;
			}

			double FakeNow = 10.0;
			Director->Encounter = Encounter;
			Director->Pacing = FBattleEventPacing::Instant();
			Director->bAutoPlay = false;
			Director->SetTimeSource([&FakeNow]() { return FakeNow; });

			Hud->BindDirector(Director);
			TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());

			auto StepUntilState = [&](EBattleFlowState TargetState, int32 MaxSteps = 120)
			{
				constexpr float Dt = 1.0f / 60.0f;
				for (int32 Step = 0; Step < MaxSteps && Director->GetFlowState() != TargetState; ++Step)
				{
					FakeNow += Dt;
					TestWorld.Tick(Dt);
				}
			};

			StepUntilState(EBattleFlowState::AwaitingCommand);
			TestEqual(TEXT("Reached AwaitingCommand"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);
			Director->ApplyAccessibility(0.0f, false, false);

			// Trigger Chain Strike and step until approach hold releases into Striking.
			TestEqual(TEXT("Submit Attack starts Chain Strike"), Director->SubmitCommand(EBattleCommand::Attack, 1), ECommandResult::Ok);
			StepUntilState(EBattleFlowState::Striking);
			TestEqual(TEXT("Entered Striking for ChainStrike"), Director->GetFlowState(), EBattleFlowState::Striking);
			TestEqual(TEXT("HudRing visible during ChainStrike"), HudRing->GetVisibility(), ESlateVisibility::HitTestInvisible);
			TestEqual(TEXT("HudDial collapsed during ChainStrike"), HudDial->GetVisibility(), ESlateVisibility::Collapsed);

			// Land all 3 beats (0.8, 1.4, 2.0) to gain full Spirit.
			const double ChainStartNow = FakeNow - Director->GetFlow().GetStrikeElapsed(FakeNow);
			for (const double BeatTarget : { 0.8, 1.4, 2.0 })
			{
				FakeNow = ChainStartNow + BeatTarget;
				Director->StrikePressedAt(FakeNow);
				TestWorld.Tick(0.016f);
			}

			StepUntilState(EBattleFlowState::AwaitingCommand);
			TestEqual(TEXT("Returned to AwaitingCommand after ChainStrike"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);
			TestEqual(TEXT("HudRing collapsed outside Striking"), HudRing->GetVisibility(), ESlateVisibility::Collapsed);
			TestEqual(TEXT("HudDial collapsed outside Striking"), HudDial->GetVisibility(), ESlateVisibility::Collapsed);

			// Ascend, step through enemy turn back to hero's AwaitingCommand, then Attack for AscendedStrike.
			TestEqual(TEXT("Submit Ascend succeeds"), Director->SubmitCommand(EBattleCommand::Ascend), ECommandResult::Ok);
			StepUntilState(EBattleFlowState::AwaitingCommand);
			TestEqual(TEXT("Submit Ascended Attack succeeds"), Director->SubmitCommand(EBattleCommand::Attack, 1), ECommandResult::Ok);
			StepUntilState(EBattleFlowState::Striking);
			TestEqual(TEXT("Entered Striking for AscendedStrike"), Director->GetFlowState(), EBattleFlowState::Striking);
			TestEqual(TEXT("HudDial visible during AscendedStrike"), HudDial->GetVisibility(), ESlateVisibility::HitTestInvisible);
			TestEqual(TEXT("HudRing collapsed during AscendedStrike"), HudRing->GetVisibility(), ESlateVisibility::Collapsed);

			// Press outside dial zones (position 0.05) to end AscendedStrike cleanly.
			const double DialStartNow = FakeNow - Director->GetFlow().GetStrikeElapsed(FakeNow);
			FakeNow = DialStartNow + 0.05;
			Director->StrikePressedAt(FakeNow);
			TestWorld.Tick(0.016f);
			StepUntilState(EBattleFlowState::AwaitingCommand);
			TestEqual(TEXT("HudDial collapsed after AscendedStrike"), HudDial->GetVisibility(), ESlateVisibility::Collapsed);

			Hud->BindDirector(nullptr);
		});
	});
}

#endif
