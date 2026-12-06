#include "BattleSimulation.h"
#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"
#include "Tests/BattleTestFixtures.h"
#include "Tests/BattleSimTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleSimulationAscensionSpec, "Ascendant.BattleCore.Simulation.Ascension", BATTLECORE_TEST_FLAGS)
	FBattleSimulation Sim;
END_DEFINE_SPEC(FBattleSimulationAscensionSpec)

void FBattleSimulationAscensionSpec::Define()
{
	using namespace BattleTestFixtures;
	using namespace BattleSimTestHelpers;

	BeforeEach([this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[1].Stats.MaxHP = 5000;
		Sim = FBattleSimulation();
		Sim.Start(BattleSetup);
	});

	It(TEXT("refuses to Ascend without full Spirit"), [this]()
	{
		TestTrue(TEXT("not full"), Sim.Ascend() == ECommandResult::SpiritNotFull);
		TestTrue(TEXT("still awaiting"), Sim.GetPhase() == EBattlePhase::AwaitingCommand);
	});

	It(TEXT("Ascends with full Spirit and spends the turn"), [this]()
	{
		ChargeSpirit(Sim, 1);
		Sim.ConsumeEvents();
		TestTrue(TEXT("ascend ok"), Sim.Ascend() == ECommandResult::Ok);
		const TArray<FBattleEvent> Events = Sim.ConsumeEvents();
		const int32 AscendedIndex = FindFirst(Events, EBattleEventType::Ascended);
		TestTrue(TEXT("ascended for 3 turns"), AscendedIndex != INDEX_NONE && Events[AscendedIndex].Amount == 3);
		TestTrue(TEXT("spirit spent"), CountEvents(Events, EBattleEventType::SpiritChanged) == 1 && Sim.GetCombatant(0).Spirit == 0);
		TestTrue(TEXT("turn passed"), FindFirst(Events, EBattleEventType::TurnStarted, AscendedIndex) != INDEX_NONE);
		TestEqual(TEXT("turns remaining"), Sim.GetCombatant(0).AscendedTurnsRemaining, 3);
	});

	It(TEXT("rejects a second Ascension while Ascended"), [this]()
	{
		ChargeSpirit(Sim, 1);
		Sim.Ascend();
		TestTrue(TEXT("already"), Sim.Ascend() == ECommandResult::AlreadyAscended);
	});

	It(TEXT("replaces Attack with the Ascended Strike"), [this]()
	{
		ChargeSpirit(Sim, 1);
		Sim.Ascend();
		Sim.ConsumeEvents();
		TestTrue(TEXT("attack ok"), Sim.Attack(1) == ECommandResult::Ok);
		TestTrue(TEXT("dial phase"), Sim.GetPhase() == EBattlePhase::AscendedStrike);
		PressPerfectDial(Sim);
		const TArray<FBattleEvent> Events = Sim.ConsumeEvents();

		const int32 BeganIndex = FindFirst(Events, EBattleEventType::AscendedStrikeBegan);
		TestTrue(TEXT("began with 5 presses"), BeganIndex != INDEX_NONE && Events[BeganIndex].Amount == 5);
		const TArray<FBattleEvent> Dials = FilterEvents(Events, EBattleEventType::DialJudged);
		TestEqual(TEXT("five dial judgements"), Dials.Num(), 5);
		for (const FBattleEvent& Dial : Dials)
		{
			TestTrue(TEXT("hit"), Dial.bFlag);
		}
		const TArray<FBattleEvent> Hits = Events.FilterByPredicate([](const FBattleEvent& Event)
		{
			return Event.Type == EBattleEventType::DamageDealt && Event.Source == 0;
		});
		TestEqual(TEXT("five hits"), Hits.Num(), 5);
		for (const FBattleEvent& Hit : Hits)
		{
			TestTrue(TEXT("ascended damage 28..34"), Hit.Amount >= 28 && Hit.Amount <= 34);
		}
		const int32 EndedIndex = FindFirst(Events, EBattleEventType::AscendedStrikeEnded);
		TestTrue(TEXT("ended with 5 hits"), EndedIndex != INDEX_NONE && Events[EndedIndex].Amount == 5);
		TestEqual(TEXT("no Spirit while Ascended"), Sim.GetCombatant(0).Spirit, 0);
	});

	It(TEXT("ends the Ascended Strike on a miss"), [this]()
	{
		ChargeSpirit(Sim, 1);
		Sim.Ascend();
		Sim.ConsumeEvents();
		Sim.Attack(1);
		Sim.StrikePress(0.5);
		const TArray<FBattleEvent> Events = Sim.ConsumeEvents();
		const TArray<FBattleEvent> Dials = FilterEvents(Events, EBattleEventType::DialJudged);
		TestTrue(TEXT("one miss"), Dials.Num() == 1 && !Dials[0].bFlag);
		const int32 EndedIndex = FindFirst(Events, EBattleEventType::AscendedStrikeEnded);
		TestTrue(TEXT("zero hits"), EndedIndex != INDEX_NONE && Events[EndedIndex].Amount == 0);
	});

	It(TEXT("lasts three hero turns"), [this]()
	{
		ChargeSpirit(Sim, 1);
		Sim.Ascend();
		Sim.Defend();
		Sim.Defend();
		TestEqual(TEXT("one turn left"), Sim.GetCombatant(0).AscendedTurnsRemaining, 1);
		Sim.ConsumeEvents();
		Sim.Defend();
		const TArray<FBattleEvent> Events = Sim.ConsumeEvents();
		const int32 EndedIndex = FindFirst(Events, EBattleEventType::AscensionEnded);
		TestTrue(TEXT("ascension ended"), EndedIndex != INDEX_NONE && Events[EndedIndex].Source == 0);
		TestFalse(TEXT("back to normal"), Sim.GetCombatant(0).IsAscended());
	});

	It(TEXT("boosts Defense while Ascended"), [this]()
	{
		ChargeSpirit(Sim, 1);
		Sim.ConsumeEvents();
		Sim.Ascend();
		TArray<FBattleEvent> Log = Sim.ConsumeEvents();
		for (int32 Guard = 0; Guard < 6 && Sim.GetCombatant(0).IsAscended(); ++Guard)
		{
			Sim.Attack(1);
			Sim.StrikePress(0.5);
			Log.Append(Sim.ConsumeEvents());
		}
		const int32 EndedIndex = FindFirst(Log, EBattleEventType::AscensionEnded);
		const int32 Limit = (EndedIndex == INDEX_NONE) ? Log.Num() : EndedIndex;
		int32 EnemyHits = 0;
		for (int32 Index = 0; Index < Limit; ++Index)
		{
			const FBattleEvent& Event = Log[Index];
			if (Event.Type == EBattleEventType::DamageDealt && Event.Source == 1 && Event.Target == 0)
			{
				++EnemyHits;
				TestTrue(TEXT("defense 15 -> 5..6 damage"), Event.Amount >= 5 && Event.Amount <= 6);
			}
		}
		TestTrue(TEXT("enemy attacked while Ascended"), EnemyHits >= 1);
	});

	It(TEXT("ends Ascension and emits AscensionEnded when an Ascended hero is defeated"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		for (FBeatDefinition& Beat : BattleSetup.Combatants[0].ChainStrike.Beats)
		{
			Beat.SpiritGain = 30;
		}
		BattleSetup.Combatants[1].Stats.MaxHP = 5000;
		BattleSetup.Combatants[1].Stats.Attack = 150;

		FBattleSimulation LocalSim;
		LocalSim.Start(BattleSetup);
		LocalSim.Attack(1);
		PressPerfectChain(LocalSim);
		LocalSim.ConsumeEvents();

		TestTrue(TEXT("ascend ok"), LocalSim.Ascend() == ECommandResult::Ok);
		const TArray<FBattleEvent> Events = LocalSim.ConsumeEvents();
		TestTrue(TEXT("defeat phase"), LocalSim.GetPhase() == EBattlePhase::Defeat);
		TestFalse(TEXT("not ascended"), LocalSim.GetCombatant(0).IsAscended());
		TestEqual(TEXT("zero ascended turns"), LocalSim.GetCombatant(0).AscendedTurnsRemaining, 0);
		const int32 DefeatedIndex = FindFirst(Events, EBattleEventType::CombatantDefeated);
		TestTrue(TEXT("hero defeated"), DefeatedIndex != INDEX_NONE && Events[DefeatedIndex].Target == 0);
		const int32 EndedIndex = FindFirst(Events, EBattleEventType::AscensionEnded, DefeatedIndex);
		TestTrue(TEXT("ascension ended after defeat"), EndedIndex != INDEX_NONE && Events[EndedIndex].Source == 0);
	});

	It(TEXT("ends Ascended Strike immediately when target dies mid-dial"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		for (FBeatDefinition& Beat : BattleSetup.Combatants[0].ChainStrike.Beats)
		{
			Beat.DamageMultiplier = 0.01f;
			Beat.SpiritGain = 30;
		}
		BattleSetup.Combatants[1].Stats.MaxHP = 40;

		FBattleSimulation LocalSim;
		LocalSim.Start(BattleSetup);
		LocalSim.Attack(1);
		PressPerfectChain(LocalSim);
		LocalSim.Ascend();
		LocalSim.ConsumeEvents();

		TestTrue(TEXT("attack ok"), LocalSim.Attack(1) == ECommandResult::Ok);
		LocalSim.StrikePress(0.25);
		TestTrue(TEXT("still in AscendedStrike after hit 1"), LocalSim.GetPhase() == EBattlePhase::AscendedStrike);
		LocalSim.StrikePress(0.75);
		TestTrue(TEXT("victory reached immediately after hit 2"), LocalSim.GetPhase() == EBattlePhase::Victory);

		const TArray<FBattleEvent> Events = LocalSim.ConsumeEvents();
		TestEqual(TEXT("two dial judgements"), CountEvents(Events, EBattleEventType::DialJudged), 2);
		const int32 EndedIndex = FindFirst(Events, EBattleEventType::AscendedStrikeEnded);
		TestTrue(TEXT("ended with 2 hits"), EndedIndex != INDEX_NONE && Events[EndedIndex].Amount == 2);
		TestEqual(TEXT("victory emitted"), CountEvents(Events, EBattleEventType::Victory), 1);
	});

	It(TEXT("counts only applied hits on AscendedStrikeEnded under auto-strike when target dies mid-AdvanceTime"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Settings.bAutoStrike = true;
		BattleSetup.Combatants[1].Stats.MaxHP = 5000;
		BattleSetup.Combatants.Add(MakeEnemy(FName(TEXT("FragileEnemy"))));
		BattleSetup.Combatants[2].Stats.MaxHP = 40;

		FBattleSimulation LocalSim;
		LocalSim.Start(BattleSetup);
		for (int32 Guard = 0; Guard < 10
			&& LocalSim.GetPhase() == EBattlePhase::AwaitingCommand
			&& LocalSim.GetCombatant(0).Spirit < BattleRules::MaxSpirit; ++Guard)
		{
			LocalSim.Attack(1);
			LocalSim.AdvanceTime(5.0);
		}
		TestEqual(TEXT("spirit full"), LocalSim.GetCombatant(0).Spirit, BattleRules::MaxSpirit);

		TestTrue(TEXT("ascend ok"), LocalSim.Ascend() == ECommandResult::Ok);
		LocalSim.ConsumeEvents();

		TestTrue(TEXT("attack fragile enemy ok"), LocalSim.Attack(2) == ECommandResult::Ok);
		TestTrue(TEXT("advance time ok"), LocalSim.AdvanceTime(5.0) == ECommandResult::Ok);

		const TArray<FBattleEvent> Events = LocalSim.ConsumeEvents();
		TestFalse(TEXT("fragile enemy defeated"), LocalSim.GetCombatant(2).IsAlive());
		TestEqual(TEXT("two dial judgements"), CountEvents(Events, EBattleEventType::DialJudged), 2);
		const int32 EndedIndex = FindFirst(Events, EBattleEventType::AscendedStrikeEnded);
		TestTrue(TEXT("ended with 2 hits"), EndedIndex != INDEX_NONE && Events[EndedIndex].Amount == 2);
	});
}

#endif
