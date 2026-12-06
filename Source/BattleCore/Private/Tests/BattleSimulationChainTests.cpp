#include "BattleSimulation.h"
#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"
#include "Tests/BattleTestFixtures.h"
#include "Tests/BattleSimTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleSimulationChainSpec, "Ascendant.BattleCore.Simulation.Chain", BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleSimulationChainSpec)

void FBattleSimulationChainSpec::Define()
{
	using namespace BattleTestFixtures;
	using namespace BattleSimTestHelpers;

	It(TEXT("rejects timed input outside a strike"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(MakeOneVsOne());
		TestTrue(TEXT("press"), Sim.StrikePress(0.5) == ECommandResult::WrongPhase);
		TestTrue(TEXT("advance"), Sim.AdvanceTime(0.5) == ECommandResult::WrongPhase);
	});

	It(TEXT("rejects invalid attack targets without changing state"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(MakeOneVsOne());
		Sim.ConsumeEvents();
		TestTrue(TEXT("ally"), Sim.Attack(0) == ECommandResult::InvalidTarget);
		TestTrue(TEXT("out of range"), Sim.Attack(99) == ECommandResult::InvalidTarget);
		TestTrue(TEXT("negative"), Sim.Attack(-1) == ECommandResult::InvalidTarget);
		TestTrue(TEXT("still awaiting"), Sim.GetPhase() == EBattlePhase::AwaitingCommand);
		TestEqual(TEXT("no events"), Sim.ConsumeEvents().Num(), 0);
	});

	It(TEXT("deals damage and builds Spirit on a perfect chain"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(MakeOneVsOne());
		Sim.ConsumeEvents();
		TestTrue(TEXT("attack ok"), Sim.Attack(1) == ECommandResult::Ok);
		TestTrue(TEXT("chain phase"), Sim.GetPhase() == EBattlePhase::ChainStrike);
		PressPerfectChain(Sim);
		const TArray<FBattleEvent> Events = Sim.ConsumeEvents();

		const TArray<FBattleEvent> Beats = FilterEvents(Events, EBattleEventType::BeatJudged);
		TestEqual(TEXT("three beats"), Beats.Num(), 3);
		for (const FBattleEvent& Beat : Beats)
		{
			TestTrue(TEXT("perfect"), Beat.BeatResult == EBeatResult::Perfect);
		}

		const TArray<FBattleEvent> Hits = Events.FilterByPredicate([](const FBattleEvent& Event)
		{
			return Event.Type == EBattleEventType::DamageDealt && Event.Source == 0 && Event.Target == 1;
		});
		TestEqual(TEXT("three hits"), Hits.Num(), 3);
		for (const FBattleEvent& Hit : Hits)
		{
			TestTrue(TEXT("perfect damage 29..36"), Hit.Amount >= 29 && Hit.Amount <= 36);
		}

		TestEqual(TEXT("spirit"), Sim.GetCombatant(0).Spirit, 45);
		const int32 EndedIndex = FindFirst(Events, EBattleEventType::ChainStrikeEnded);
		TestTrue(TEXT("ended complete"), EndedIndex != INDEX_NONE && Events[EndedIndex].bFlag && Events[EndedIndex].Amount == 3);
		TestEqual(TEXT("completion counted"), Sim.GetCombatant(0).ChainStrikeCompletions, 1);
		TestTrue(TEXT("next command"), Sim.GetPhase() == EBattlePhase::AwaitingCommand);
	});

	It(TEXT("ends the chain on a missed beat"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(MakeOneVsOne());
		Sim.ConsumeEvents();
		Sim.Attack(1);
		Sim.StrikePress(0.5);
		Sim.StrikePress(1.3);
		const TArray<FBattleEvent> Events = Sim.ConsumeEvents();
		const TArray<FBattleEvent> Beats = FilterEvents(Events, EBattleEventType::BeatJudged);
		TestTrue(TEXT("miss on beat 1"), Beats.Num() == 2 && Beats[1].BeatResult == EBeatResult::Miss && Beats[1].Index == 1);
		const int32 EndedIndex = FindFirst(Events, EBattleEventType::ChainStrikeEnded);
		TestTrue(TEXT("incomplete, one landed"), EndedIndex != INDEX_NONE && !Events[EndedIndex].bFlag && Events[EndedIndex].Amount == 1);
		TestEqual(TEXT("spirit from one perfect"), Sim.GetCombatant(0).Spirit, 15);
		TestEqual(TEXT("no completion"), Sim.GetCombatant(0).ChainStrikeCompletions, 0);
	});

	It(TEXT("misses beats when time runs out"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(MakeOneVsOne());
		Sim.ConsumeEvents();
		Sim.Attack(1);
		Sim.StrikePress(0.5);
		TestTrue(TEXT("advance ok"), Sim.AdvanceTime(1.2) == ECommandResult::Ok);
		const TArray<FBattleEvent> Beats = FilterEvents(Sim.ConsumeEvents(), EBattleEventType::BeatJudged);
		TestTrue(TEXT("expired beat 1"), Beats.Num() == 2 && Beats[1].BeatResult == EBeatResult::Miss && Beats[1].Index == 1);
		TestTrue(TEXT("back to commands"), Sim.GetPhase() == EBattlePhase::AwaitingCommand);
	});

	It(TEXT("auto-strikes with the accessibility setting"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Settings.bAutoStrike = true;
		FBattleSimulation Sim;
		Sim.Start(BattleSetup);
		Sim.ConsumeEvents();
		Sim.Attack(1);
		Sim.AdvanceTime(5.0);
		const TArray<FBattleEvent> Beats = FilterEvents(Sim.ConsumeEvents(), EBattleEventType::BeatJudged);
		TestEqual(TEXT("three beats"), Beats.Num(), 3);
		for (const FBattleEvent& Beat : Beats)
		{
			TestTrue(TEXT("good"), Beat.BeatResult == EBeatResult::Good);
		}
		TestEqual(TEXT("spirit"), Sim.GetCombatant(0).Spirit, 30);
	});

	It(TEXT("levels up mastery on the tenth completion"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[0].ChainStrikeCompletions = 9;
		FBattleSimulation Sim;
		Sim.Start(BattleSetup);
		Sim.ConsumeEvents();
		Sim.Attack(1);
		PressPerfectChain(Sim);
		const TArray<FBattleEvent> LevelUps = FilterEvents(Sim.ConsumeEvents(), EBattleEventType::MasteryLevelUp);
		TestTrue(TEXT("level 2"), LevelUps.Num() == 1 && LevelUps[0].Amount == 2 && LevelUps[0].Source == 0);
		TestEqual(TEXT("completions"), Sim.GetCombatant(0).ChainStrikeCompletions, 10);
	});

	It(TEXT("applies the mastery bonus to Spirit"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[0].ChainStrikeCompletions = 25;
		BattleSetup.Settings.bAutoStrike = true;
		FBattleSimulation Sim;
		Sim.Start(BattleSetup);
		Sim.Attack(1);
		Sim.AdvanceTime(5.0);
		TestEqual(TEXT("3 x 12"), Sim.GetCombatant(0).Spirit, 36);
	});

	It(TEXT("caps Spirit at 100"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[1].Stats.MaxHP = 5000;
		FBattleSimulation Sim;
		Sim.Start(BattleSetup);
		ChargeSpirit(Sim, 1);
		TestEqual(TEXT("capped"), Sim.GetCombatant(0).Spirit, 100);
		const TArray<FBattleEvent> Changes = FilterEvents(Sim.ConsumeEvents(), EBattleEventType::SpiritChanged);
		TestTrue(TEXT("last change is 100"), Changes.Num() > 0 && Changes.Last().Amount == 100);
	});

	It(TEXT("punishes a missed counter beat"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[1].Behavior.CounterChance = 1.0f;
		FBattleSimulation Sim;
		Sim.Start(BattleSetup);
		Sim.ConsumeEvents();
		Sim.Attack(1);
		const TArray<FBattleEvent> Opening = Sim.ConsumeEvents();
		const int32 ScheduledIndex = FindFirst(Opening, EBattleEventType::CounterBeatScheduled);
		if (!TestTrue(TEXT("counter scheduled"), ScheduledIndex != INDEX_NONE))
		{
			return;
		}
		const int32 CounterBeat = Opening[ScheduledIndex].Index;
		TestTrue(TEXT("never first beat"), CounterBeat >= 1 && CounterBeat <= 2);

		for (int32 Beat = 0; Beat < CounterBeat; ++Beat)
		{
			Sim.StrikePress(0.5 + 0.5 * static_cast<double>(Beat));
		}
		Sim.AdvanceTime(0.5 + 0.5 * static_cast<double>(CounterBeat) + 0.2);
		const TArray<FBattleEvent> Events = Sim.ConsumeEvents();

		const int32 MissIndex = Events.IndexOfByPredicate([](const FBattleEvent& Event)
		{
			return Event.Type == EBattleEventType::BeatJudged && Event.bFlag && Event.BeatResult == EBeatResult::Miss;
		});
		if (!TestTrue(TEXT("counter missed"), MissIndex != INDEX_NONE && MissIndex + 1 < Events.Num()))
		{
			return;
		}
		const FBattleEvent& Counter = Events[MissIndex + 1];
		TestTrue(TEXT("enemy counter-attacks the striker"),
			Counter.Type == EBattleEventType::DamageDealt && Counter.Source == 1 && Counter.Target == 0);
		const int32 EndedIndex = FindFirst(Events, EBattleEventType::ChainStrikeEnded);
		TestTrue(TEXT("incomplete"), EndedIndex != INDEX_NONE && !Events[EndedIndex].bFlag);
	});

	It(TEXT("continues normally after a hit counter beat"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[1].Behavior.CounterChance = 1.0f;
		FBattleSimulation Sim;
		Sim.Start(BattleSetup);
		Sim.ConsumeEvents();
		Sim.Attack(1);
		PressPerfectChain(Sim);
		const TArray<FBattleEvent> Events = Sim.ConsumeEvents();
		const int32 EndedIndex = FindFirst(Events, EBattleEventType::ChainStrikeEnded);
		TestTrue(TEXT("complete"), EndedIndex != INDEX_NONE && Events[EndedIndex].bFlag);
		for (int32 Index = 0; Index < EndedIndex; ++Index)
		{
			TestFalse(TEXT("no counter damage"), Events[Index].Type == EBattleEventType::DamageDealt && Events[Index].Target == 0);
		}
	});

	It(TEXT("wins when the last enemy falls"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[1].Stats.MaxHP = 1;
		FBattleSimulation Sim;
		Sim.Start(BattleSetup);
		Sim.ConsumeEvents();
		Sim.Attack(1);
		PressPerfectChain(Sim);
		const TArray<FBattleEvent> Events = Sim.ConsumeEvents();
		TestTrue(TEXT("victory"), Sim.GetPhase() == EBattlePhase::Victory);
		const TArray<FBattleEvent> Wins = FilterEvents(Events, EBattleEventType::Victory);
		TestTrue(TEXT("xp"), Wins.Num() == 1 && Wins[0].Amount == 10);
		TestEqual(TEXT("enemy defeated once"), CountEvents(Events, EBattleEventType::CombatantDefeated), 1);
		TestTrue(TEXT("defend rejected"), Sim.Defend() == ECommandResult::WrongPhase);
		TestTrue(TEXT("attack rejected"), Sim.Attack(1) == ECommandResult::WrongPhase);
	});

	It(TEXT("scales Chain Strike damage with mastery level"), [this]()
	{
		auto RunAutoChain = [this](int32 Completions, int32 MinHit, int32 MaxHit) -> int32
		{
			FBattleSetup BattleSetup = MakeOneVsOne(42);
			BattleSetup.Settings.bAutoStrike = true;
			BattleSetup.Combatants[0].ChainStrikeCompletions = Completions;
			FBattleSimulation Sim;
			Sim.Start(BattleSetup);
			Sim.ConsumeEvents();
			Sim.Attack(1);
			Sim.AdvanceTime(5.0);
			const TArray<FBattleEvent> Hits = Sim.ConsumeEvents().FilterByPredicate([](const FBattleEvent& Event)
			{
				return Event.Type == EBattleEventType::DamageDealt && Event.Source == 0 && Event.Target == 1;
			});
			TestEqual(TEXT("three hits"), Hits.Num(), 3);
			int32 Total = 0;
			for (const FBattleEvent& Hit : Hits)
			{
				TestTrue(TEXT("hit in mastery range"), Hit.Amount >= MinHit && Hit.Amount <= MaxHit);
				Total += Hit.Amount;
			}
			return Total;
		};

		const int32 Level1Damage = RunAutoChain(0, 22, 28);
		const int32 Level4Damage = RunAutoChain(50, 31, 37);
		TestTrue(TEXT("L4 strictly higher total damage than L1"), Level4Damage > Level1Damage);
	});

	It(TEXT("triggers Defeat when a counter beat kills the striker"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[0].Stats.MaxHP = 10;
		BattleSetup.Combatants[1].Stats.Attack = 30;
		BattleSetup.Combatants[1].Behavior.CounterChance = 1.0f;
		FBattleSimulation Sim;
		Sim.Start(BattleSetup);
		Sim.ConsumeEvents();
		Sim.Attack(1);
		const TArray<FBattleEvent> Opening = Sim.ConsumeEvents();
		const int32 ScheduledIndex = FindFirst(Opening, EBattleEventType::CounterBeatScheduled);
		if (!TestTrue(TEXT("counter scheduled"), ScheduledIndex != INDEX_NONE))
		{
			return;
		}
		const int32 CounterBeat = Opening[ScheduledIndex].Index;
		for (int32 Beat = 0; Beat < CounterBeat; ++Beat)
		{
			Sim.StrikePress(0.5 + 0.5 * static_cast<double>(Beat));
		}
		Sim.AdvanceTime(0.5 + 0.5 * static_cast<double>(CounterBeat) + 0.2);
		const TArray<FBattleEvent> Events = Sim.ConsumeEvents();
		TestTrue(TEXT("defeat phase"), Sim.GetPhase() == EBattlePhase::Defeat);
		TestEqual(TEXT("defeat event"), CountEvents(Events, EBattleEventType::Defeat), 1);
		const int32 DefeatedIndex = FindFirst(Events, EBattleEventType::CombatantDefeated);
		TestTrue(TEXT("hero defeated"), DefeatedIndex != INDEX_NONE && Events[DefeatedIndex].Target == 0);
	});

	It(TEXT("rejects attacking a defeated enemy while another enemy lives"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[1].Stats.MaxHP = 1;
		FCombatantSetup SecondEnemy = MakeEnemy(FName(TEXT("Enemy2")));
		SecondEnemy.Stats.MaxHP = 500;
		BattleSetup.Combatants.Add(SecondEnemy);

		FBattleSimulation Sim;
		Sim.Start(BattleSetup);
		Sim.ConsumeEvents();
		Sim.Attack(1);
		PressPerfectChain(Sim);
		Sim.ConsumeEvents();

		TestFalse(TEXT("enemy 1 dead"), Sim.GetCombatant(1).IsAlive());
		TestTrue(TEXT("hero turn again"), Sim.GetPhase() == EBattlePhase::AwaitingCommand && Sim.GetActiveCombatant() == 0);
		TestTrue(TEXT("rejects defeated enemy"), Sim.Attack(1) == ECommandResult::InvalidTarget);
		TestTrue(TEXT("accepts living enemy"), Sim.Attack(2) == ECommandResult::Ok);
	});
}

#endif
