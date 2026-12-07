#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"
#include "Blueprint/UserWidget.h"
#include "Engine/Engine.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "BattleSimulation.h"
#include "Battle/BattleDirector.h"
#include "Battle/BattleFlow.h"
#include "UI/BattleBossBannerWidget.h"
#include "UI/BattleCommandMenuModel.h"
#include "UI/BattleCommandMenuWidget.h"
#include "UI/BattleHUDWidget.h"
#include "UI/BattleHudViewModel.h"
#include "UI/BattleText.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FScopedHudTestWorld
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

		~FScopedHudTestWorld()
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

BEGIN_DEFINE_SPEC(FBattleHudViewModelSpec, "Ascendant.Game.UI.HudViewModel", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleHudViewModelSpec)

void FBattleHudViewModelSpec::Define()
{
	Describe(TEXT("FBattleHudViewModel"), [this]()
	{
		It(TEXT("builds party and enemy status rows with HP Spirit active and defending flags"), [this]()
		{
			FBattleSetup Setup = AscendantTestFixtures::MakeThreeVsThree(7);
			Setup.Combatants[0].Stats.Speed = 30;
			Setup.Combatants[1].Stats.Speed = 20;
			Setup.Combatants[2].Stats.Speed = 15;

			FBattleSimulation Sim;
			TestEqual(TEXT("Start succeeds"), Sim.Start(Setup), ECommandResult::Ok);
			TestEqual(TEXT("Hero 0 is active"), Sim.GetActiveCombatant(), 0);

			auto NameOf = [](int32 Index) -> FText
			{
				return FText::AsNumber(Index);
			};

			const TArray<FBattleStatusRow> PartyRows = FBattleHudViewModel::BuildStatusRows(Sim, EBattleSide::Party, NameOf);
			const TArray<FBattleStatusRow> EnemyRows = FBattleHudViewModel::BuildStatusRows(Sim, EBattleSide::Enemy, NameOf);

			TestEqual(TEXT("Three party rows"), PartyRows.Num(), 3);
			TestEqual(TEXT("Three enemy rows"), EnemyRows.Num(), 3);

			if (PartyRows.Num() == 3)
			{
				TestEqual(TEXT("Party row 0 index"), PartyRows[0].CombatantIndex, 0);
				TestTrue(TEXT("Party row 0 active"), PartyRows[0].bActive);
				TestFalse(TEXT("Party row 1 not active"), PartyRows[1].bActive);
				TestTrue(TEXT("Party row 0 alive"), PartyRows[0].bAlive);
				TestEqual(TEXT("Party row 0 HP equals MaxHP"), PartyRows[0].HP, PartyRows[0].MaxHP);
				TestEqual(TEXT("Party row 0 Spirit starts at 0"), PartyRows[0].Spirit, 0);
			}

			TestEqual(TEXT("Defend succeeds on hero 0"), Sim.Defend(), ECommandResult::Ok);
			const TArray<FBattleStatusRow> AfterDefend = FBattleHudViewModel::BuildStatusRows(Sim, EBattleSide::Party, NameOf);
			if (AfterDefend.Num() == 3)
			{
				TestTrue(TEXT("Hero 0 flagged defending"), AfterDefend[0].bDefending);
				TestTrue(TEXT("Hero 1 now active"), AfterDefend[1].bActive);
			}
		});

		It(TEXT("flags defeated combatants in status rows"), [this]()
		{
			FBattleSetup Setup = AscendantTestFixtures::MakeThreeVsThree(11);
			Setup.Settings.bAutoStrike = true;
			Setup.Combatants[0].Stats.Speed = 40;
			Setup.Combatants[0].Stats.Attack = 500;
			Setup.Combatants[3].Stats.MaxHP = 10;

			FBattleSimulation Sim;
			TestEqual(TEXT("Start succeeds"), Sim.Start(Setup), ECommandResult::Ok);
			TestEqual(TEXT("Attack enemy 3"), Sim.Attack(3), ECommandResult::Ok);
			TestEqual(TEXT("Advance auto-strike to completion"), Sim.AdvanceTime(5.0), ECommandResult::Ok);

			const TArray<FBattleStatusRow> EnemyRows = FBattleHudViewModel::BuildStatusRows(
				Sim, EBattleSide::Enemy, [](int32 Index) { return FText::AsNumber(Index); });

			TestEqual(TEXT("Still three enemy rows"), EnemyRows.Num(), 3);
			if (EnemyRows.Num() == 3)
			{
				TestEqual(TEXT("Enemy 3 HP is 0"), EnemyRows[0].HP, 0);
				TestFalse(TEXT("Enemy 3 flagged dead"), EnemyRows[0].bAlive);
				TestTrue(TEXT("Enemy 4 still alive"), EnemyRows[1].bAlive);
			}
		});

		It(TEXT("builds an eight-entry turn order matching simulation preview"), [this]()
		{
			const FBattleSetup Setup = AscendantTestFixtures::MakeThreeVsThree(7);
			FBattleSimulation Sim;
			TestEqual(TEXT("Start succeeds"), Sim.Start(Setup), ECommandResult::Ok);

			const TArray<int32> ExpectedOrder = Sim.PreviewTurnOrder(BattleRules::TurnPreviewLength);
			const TArray<FBattleTurnEntry> Entries = FBattleHudViewModel::BuildTurnOrder(
				Sim, [](int32 Index) { return FText::AsNumber(Index); });

			TestEqual(TEXT("Turn order has 8 entries"), Entries.Num(), 8);
			TestEqual(TEXT("Turn order length matches preview"), Entries.Num(), ExpectedOrder.Num());
			for (int32 Idx = 0; Idx < FMath::Min(Entries.Num(), ExpectedOrder.Num()); ++Idx)
			{
				TestEqual(*FString::Printf(TEXT("Entry %d combatant matches"), Idx), Entries[Idx].CombatantIndex, ExpectedOrder[Idx]);
				const EBattleSide ExpectedSide = Sim.GetCombatant(ExpectedOrder[Idx]).Setup.Side;
				TestEqual(*FString::Printf(TEXT("Entry %d side matches"), Idx), Entries[Idx].Side, ExpectedSide);
			}
		});

		It(TEXT("clamps Fraction safely for zero negative and overflow inputs"), [this]()
		{
			TestNearlyEqual(TEXT("Zero max returns zero"), FBattleHudViewModel::Fraction(50, 0), 0.0f);
			TestNearlyEqual(TEXT("Negative max returns zero"), FBattleHudViewModel::Fraction(50, -10), 0.0f);
			TestNearlyEqual(TEXT("Negative value clamps to zero"), FBattleHudViewModel::Fraction(-5, 100), 0.0f);
			TestNearlyEqual(TEXT("Half value returns half"), FBattleHudViewModel::Fraction(50, 100), 0.5f);
			TestNearlyEqual(TEXT("Overflow clamps to one"), FBattleHudViewModel::Fraction(150, 100), 1.0f);
		});

		It(TEXT("switches Attack label to Ascended Strike when hero is Ascended"), [this]()
		{
			BattleText::RegisterStringTable();

			const FText NormalAttack = FBattleHudViewModel::CommandLabel(EBattleCommand::Attack, false);
			const FText AscendedAttack = FBattleHudViewModel::CommandLabel(EBattleCommand::Attack, true);
			const FText DefendLabel = FBattleHudViewModel::CommandLabel(EBattleCommand::Defend, false);
			const FText AscendLabel = FBattleHudViewModel::CommandLabel(EBattleCommand::Ascend, false);

			TestEqual(TEXT("Normal Attack uses Cmd_Attack"), NormalAttack.ToString(), BattleText::Get(TEXT("Cmd_Attack")).ToString());
			TestEqual(TEXT("Ascended Attack uses Cmd_AscendedStrike"), AscendedAttack.ToString(), BattleText::Get(TEXT("Cmd_AscendedStrike")).ToString());
			TestNotEqual(TEXT("Ascended Attack differs from Normal Attack"), AscendedAttack.ToString(), NormalAttack.ToString());
			TestEqual(TEXT("Defend uses Cmd_Defend"), DefendLabel.ToString(), BattleText::Get(TEXT("Cmd_Defend")).ToString());
			TestEqual(TEXT("Ascend uses Cmd_Ascend"), AscendLabel.ToString(), BattleText::Get(TEXT("Cmd_Ascend")).ToString());
		});

		It(TEXT("flags Ascended state and clears active flag once battle is over"), [this]()
		{
			FBattleSetup Setup = AscendantTestFixtures::MakeOneVsOne(17);
			Setup.Settings.bAutoStrike = true;
			Setup.Combatants[0].Stats.Speed = 50;
			Setup.Combatants[0].Stats.Attack = 40;
			Setup.Combatants[1].Stats.MaxHP = 500;
			for (FBeatDefinition& Beat : Setup.Combatants[0].ChainStrike.Beats)
			{
				Beat.SpiritGain = 50;
			}

			FBattleSimulation Sim;
			TestEqual(TEXT("Start succeeds"), Sim.Start(Setup), ECommandResult::Ok);
			TestEqual(TEXT("Attack builds full Spirit"), Sim.Attack(1), ECommandResult::Ok);
			TestEqual(TEXT("Advance chain strike"), Sim.AdvanceTime(5.0), ECommandResult::Ok);
			TestEqual(TEXT("Ascend succeeds"), Sim.Ascend(), ECommandResult::Ok);

			auto NameOf = [](int32 Index) -> FText { return FText::AsNumber(Index); };
			const TArray<FBattleStatusRow> AscendedParty = FBattleHudViewModel::BuildStatusRows(Sim, EBattleSide::Party, NameOf);
			TestEqual(TEXT("One party row"), AscendedParty.Num(), 1);
			if (AscendedParty.Num() == 1)
			{
				TestTrue(TEXT("Hero flagged Ascended"), AscendedParty[0].bAscended);
			}

			// Finish the battle and verify no combatant remains marked active.
			FBattleSetup VictorySetup = AscendantTestFixtures::MakeOneVsOne(23);
			VictorySetup.Settings.bAutoStrike = true;
			VictorySetup.Combatants[0].Stats.Speed = 50;
			VictorySetup.Combatants[0].Stats.Attack = 500;
			VictorySetup.Combatants[1].Stats.MaxHP = 10;

			FBattleSimulation FinishedSim;
			TestEqual(TEXT("Start victory sim"), FinishedSim.Start(VictorySetup), ECommandResult::Ok);
			TestEqual(TEXT("Attack enemy"), FinishedSim.Attack(1), ECommandResult::Ok);
			TestEqual(TEXT("Finish strike"), FinishedSim.AdvanceTime(5.0), ECommandResult::Ok);
			TestTrue(TEXT("Battle is over"), FinishedSim.IsOver());

			const TArray<FBattleStatusRow> PostParty = FBattleHudViewModel::BuildStatusRows(FinishedSim, EBattleSide::Party, NameOf);
			const TArray<FBattleStatusRow> PostEnemy = FBattleHudViewModel::BuildStatusRows(FinishedSim, EBattleSide::Enemy, NameOf);
			if (PostParty.Num() == 1 && PostEnemy.Num() == 1)
			{
				TestFalse(TEXT("Party not active after battle ends"), PostParty[0].bActive);
				TestFalse(TEXT("Enemy not active after battle ends"), PostEnemy[0].bActive);
			}
		});

		It(TEXT("formats StatusPlainName without trailing bang and ElementDisplayName cleanly"), [this]()
		{
			BattleText::RegisterStringTable();
			TestEqual(TEXT("Burn plain name strips bang"), FBattleHudViewModel::StatusPlainName(EBattleStatus::Burn).ToString(), FString(TEXT("BURN")));
			TestEqual(TEXT("Sunder plain name"), FBattleHudViewModel::StatusPlainName(EBattleStatus::Sunder).ToString(), FString(TEXT("SUNDER")));
			TestEqual(TEXT("Barrier plain name"), FBattleHudViewModel::StatusPlainName(EBattleStatus::Barrier).ToString(), FString(TEXT("BARRIER")));
			TestEqual(TEXT("Haste plain name"), FBattleHudViewModel::StatusPlainName(EBattleStatus::Haste).ToString(), FString(TEXT("HASTE")));
			TestEqual(TEXT("None status plain name is empty"), FBattleHudViewModel::StatusPlainName(EBattleStatus::None).ToString(), FString());
			TestEqual(TEXT("Stone element name"), FBattleHudViewModel::ElementDisplayName(EBattleElement::Stone).ToString(), FString(TEXT("Stone")));
			TestEqual(TEXT("Ember element name"), FBattleHudViewModel::ElementDisplayName(EBattleElement::Ember).ToString(), FString(TEXT("Ember")));
			TestEqual(TEXT("Gale element name"), FBattleHudViewModel::ElementDisplayName(EBattleElement::Gale).ToString(), FString(TEXT("Gale")));
			TestEqual(TEXT("Astral element name"), FBattleHudViewModel::ElementDisplayName(EBattleElement::Astral).ToString(), FString(TEXT("Astral")));
			TestEqual(TEXT("Eclipse element name"), FBattleHudViewModel::ElementDisplayName(EBattleElement::Eclipse).ToString(), FString(TEXT("Eclipse")));
			TestEqual(TEXT("None element name is empty"), FBattleHudViewModel::ElementDisplayName(EBattleElement::None).ToString(), FString());
		});

		It(TEXT("formats RomanNumeral and exposes active boss phase and element on status rows"), [this]()
		{
			TestEqual(TEXT("Roman 1 is I"), FBattleHudViewModel::RomanNumeral(1).ToString(), FString(TEXT("I")));
			TestEqual(TEXT("Roman 2 is II"), FBattleHudViewModel::RomanNumeral(2).ToString(), FString(TEXT("II")));
			TestEqual(TEXT("Roman 3 is III"), FBattleHudViewModel::RomanNumeral(3).ToString(), FString(TEXT("III")));
			TestEqual(TEXT("Roman 4 falls back to 4"), FBattleHudViewModel::RomanNumeral(4).ToString(), FString(TEXT("4")));

			FBattleSetup Setup = AscendantTestFixtures::MakeOneVsOne(19);
			Setup.Settings.bAutoStrike = true;
			Setup.Combatants[0].Stats.Speed = 50;
			Setup.Combatants[0].Stats.Attack = 250;

			FCombatantSetup& Boss = Setup.Combatants[1];
			Boss.Stats.MaxHP = 1000;
			Boss.Stats.Defense = 10;
			Boss.Stats.Speed = 10;
			Boss.Element = EBattleElement::Astral;
			Boss.Behavior = { 0.0f, 0.0f, 0.0f, 0.0f };
			Boss.BossJudgment.DamageMultiplier = 1.45f;
			Boss.BossJudgment.CooldownTurns = 2;

			FBossPhaseSpec Phase1;
			Phase1.MaxHPPercentThreshold = 1.0f;
			Phase1.Element = EBattleElement::Astral;
			Phase1.Behavior = { 1.0f, 0.0f, 0.0f, 0.0f };

			FBossPhaseSpec Phase2;
			Phase2.MaxHPPercentThreshold = 0.65f;
			Phase2.Element = EBattleElement::Ember;
			Phase2.Behavior = { 1.0f, 0.0f, 0.0f, 0.0f };

			FBossPhaseSpec Phase3;
			Phase3.MaxHPPercentThreshold = 0.30f;
			Phase3.Element = EBattleElement::Eclipse;
			Phase3.Behavior = { 1.0f, 0.0f, 0.0f, 0.0f };

			Boss.BossPhases = { Phase1, Phase2, Phase3 };

			FBattleSimulation Sim;
			TestEqual(TEXT("Boss sim starts ok"), Sim.Start(Setup), ECommandResult::Ok);
			(void)Sim.ConsumeEvents();

			auto NameOf = [](int32 Index) -> FText { return FText::AsNumber(Index); };
			const TArray<FBattleStatusRow> PartyRows = FBattleHudViewModel::BuildStatusRows(Sim, EBattleSide::Party, NameOf);
			const TArray<FBattleStatusRow> InitialEnemyRows = FBattleHudViewModel::BuildStatusRows(Sim, EBattleSide::Enemy, NameOf);
			if (TestEqual(TEXT("One party row"), PartyRows.Num(), 1))
			{
				TestFalse(TEXT("Hero is not a boss"), PartyRows[0].bIsBoss);
			}
			if (TestEqual(TEXT("One boss row"), InitialEnemyRows.Num(), 1))
			{
				TestTrue(TEXT("Boss row flagged bIsBoss"), InitialEnemyRows[0].bIsBoss);
				TestEqual(TEXT("Initial phase number is 1"), InitialEnemyRows[0].BossPhaseNumber, 1);
				TestEqual(TEXT("Initial element is Astral"), InitialEnemyRows[0].Element, EBattleElement::Astral);
				TestFalse(TEXT("Initial judgment not charged"), InitialEnemyRows[0].bJudgmentCharged);
			}

			// Attack boss below 65% HP to trigger Phase 2 (Ember) and verify status row reflects active phase & element.
			TestEqual(TEXT("Attack boss"), Sim.Attack(1), ECommandResult::Ok);
			TestEqual(TEXT("Resolve auto strike"), Sim.AdvanceTime(5.0), ECommandResult::Ok);
			(void)Sim.ConsumeEvents();

			const TArray<FBattleStatusRow> Phase2EnemyRows = FBattleHudViewModel::BuildStatusRows(Sim, EBattleSide::Enemy, NameOf);
			if (TestEqual(TEXT("Boss row still present"), Phase2EnemyRows.Num(), 1))
			{
				TestTrue(TEXT("Boss remains flagged bIsBoss"), Phase2EnemyRows[0].bIsBoss);
				TestEqual(TEXT("Boss shifted to phase 2"), Phase2EnemyRows[0].BossPhaseNumber, 2);
				TestEqual(TEXT("Boss active element is Ember"), Phase2EnemyRows[0].Element, EBattleElement::Ember);
			}
		});
	});

	Describe(TEXT("UBattleHUDWidget"), [this]()
	{
		It(TEXT("constructs widget tree named layers and updates command menu and director state"), [this]()
		{
			FScopedHudTestWorld TestWorld;
			if (!TestTrue(TEXT("Created game world"), TestWorld.Create()))
			{
				return;
			}

			UBattleHUDWidget* Hud = CreateWidget<UBattleHUDWidget>(TestWorld.World, UBattleHUDWidget::StaticClass());
			if (!TestNotNull(TEXT("HUD widget created"), Hud))
			{
				return;
			}

			TestFalse(TEXT("HUD is non-focusable"), Hud->IsFocusable());
			TestNotNull(TEXT("CommandMenu exists"), Hud->GetCommandMenu());
			TestNotNull(TEXT("PromptLayer exists"), Hud->GetPromptLayer());
			TestNotNull(TEXT("PopupLayer exists"), Hud->GetPopupLayer());
			TestNotNull(TEXT("ModalLayer exists"), Hud->GetModalLayer());
			if (!Hud->GetCommandMenu())
			{
				return;
			}

			TestFalse(TEXT("CommandMenu is non-focusable"), Hud->GetCommandMenu()->IsFocusable());
			TestEqual(TEXT("CommandMenu starts Collapsed"), Hud->GetCommandMenu()->GetVisibility(), ESlateVisibility::Collapsed);

			ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
			if (!TestNotNull(TEXT("Spawned director"), Director))
			{
				return;
			}

			double FakeNow = 10.0;
			Director->Encounter = AscendantTestFixtures::MakeTransientEncounter(2, 2, 7);
			Director->Pacing = FBattleEventPacing::Instant();
			Director->bAutoPlay = false;
			Director->SetTimeSource([&FakeNow]() { return FakeNow; });

			Hud->BindDirector(Director);
			TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());

			FakeNow += 0.016;
			TestWorld.Tick(0.016f);
			TestEqual(TEXT("Director in AwaitingCommand"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);

			FBattleCommandMenuModel Menu;
			Menu.Open(Director->GetSimulation());
			Hud->ShowCommandMenu(Menu);
			TestEqual(TEXT("CommandMenu visible in ChooseCommand"), Hud->GetCommandMenu()->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);

			Menu.Confirm(Director->GetSimulation());
			TestEqual(TEXT("Menu entered ChooseTarget"), Menu.GetStep(), EBattleMenuStep::ChooseTarget);
			Hud->ShowCommandMenu(Menu);
			TestEqual(TEXT("CommandMenu visible in ChooseTarget"), Hud->GetCommandMenu()->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);

			// Submitting a command transitions out of AwaitingCommand and hides the command menu via HandleFlowStateChanged.
			TestEqual(TEXT("Submit Defend succeeds"), Director->SubmitCommand(EBattleCommand::Defend), ECommandResult::Ok);
			TestEqual(TEXT("CommandMenu collapses on leaving AwaitingCommand"), Hud->GetCommandMenu()->GetVisibility(), ESlateVisibility::Collapsed);

			if (TestNotNull(TEXT("BossBannerWidget exists on HUD"), Hud->GetBossBannerWidget()))
			{
				TestEqual(TEXT("BossBannerWidget stays Collapsed in non-boss battle"), Hud->GetBossBannerWidget()->GetVisibility(), ESlateVisibility::Collapsed);
			}

			Hud->BindDirector(nullptr);
		});

		It(TEXT("updates UBattleBossBannerWidget text phase badge HP and warning visibility"), [this]()
		{
			BattleText::RegisterStringTable();
			FScopedHudTestWorld TestWorld;
			if (!TestTrue(TEXT("Created game world"), TestWorld.Create()))
			{
				return;
			}

			UBattleBossBannerWidget* Banner = CreateWidget<UBattleBossBannerWidget>(TestWorld.World, UBattleBossBannerWidget::StaticClass());
			if (!TestNotNull(TEXT("BossBannerWidget created"), Banner))
			{
				return;
			}

			TestFalse(TEXT("BossBannerWidget is non-focusable"), Banner->IsFocusable());
			TestFalse(TEXT("Warning starts hidden"), Banner->IsWarningVisible());

			Banner->RefreshBossBanner(FText::FromString(TEXT("Sanctum Sovereign")), 1, EBattleElement::Astral, 2400, 2400, false);
			TestEqual(TEXT("Boss name set"), Banner->GetBossNameText().ToString(), FString(TEXT("Sanctum Sovereign")));
			TestEqual(TEXT("Phase I badge formatted"), Banner->GetPhaseBadgeText().ToString(), FString(TEXT("PHASE I • ASTRAL")));
			TestEqual(TEXT("HP text formatted without grouping"), Banner->GetHPText().ToString(), FString(TEXT("2400 / 2400 HP")));
			TestFalse(TEXT("Warning hidden when windup inactive"), Banner->IsWarningVisible());

			Banner->RefreshBossBanner(FText::FromString(TEXT("Sanctum Sovereign")), 2, EBattleElement::Ember, 1500, 2400, true);
			TestEqual(TEXT("Phase II badge formatted"), Banner->GetPhaseBadgeText().ToString(), FString(TEXT("PHASE II • EMBER")));
			TestEqual(TEXT("HP text updated"), Banner->GetHPText().ToString(), FString(TEXT("1500 / 2400 HP")));
			TestTrue(TEXT("Warning visible when windup active"), Banner->IsWarningVisible());
			TestEqual(TEXT("Warning text matches localization"), Banner->GetWarningText().ToString(), BattleText::Get(TEXT("Boss_JudgmentWarning")).ToString());

			Banner->RefreshBossBanner(FText::FromString(TEXT("Sanctum Sovereign")), 3, EBattleElement::Eclipse, 600, 2400, false);
			TestEqual(TEXT("Phase III badge formatted"), Banner->GetPhaseBadgeText().ToString(), FString(TEXT("PHASE III • ECLIPSE")));
			TestFalse(TEXT("Warning hidden after windup clears"), Banner->IsWarningVisible());
		});
	});
}

#endif
