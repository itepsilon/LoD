#include "BattleSimulation.h"
#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"
#include "Tests/BattleTestFixtures.h"
#include "Tests/BattleSimTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleSimulationFlowSpec, "Ascendant.BattleCore.Simulation.Flow", BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleSimulationFlowSpec)

void FBattleSimulationFlowSpec::Define()
{
	using namespace BattleTestFixtures;
	using namespace BattleSimTestHelpers;

	It(TEXT("rejects an invalid setup without changing state"), [this]()
	{
		FBattleSimulation Sim;
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[0].Stats.Speed = 0;
		TArray<FString> ValidationErrors;
		TestTrue(TEXT("invalid"), Sim.Start(BattleSetup, &ValidationErrors) == ECommandResult::InvalidSetup);
		TestTrue(TEXT("errors reported"), ValidationErrors.Num() > 0);
		TestTrue(TEXT("not started"), Sim.GetPhase() == EBattlePhase::NotStarted);
		TestEqual(TEXT("no combatants"), Sim.NumCombatants(), 0);
	});

	It(TEXT("rejects commands before the battle starts"), [this]()
	{
		FBattleSimulation Sim;
		TestTrue(TEXT("defend"), Sim.Defend() == ECommandResult::WrongPhase);
	});

	It(TEXT("starts on the fastest combatant's turn"), [this]()
	{
		FBattleSimulation Sim;
		TestTrue(TEXT("ok"), Sim.Start(MakeOneVsOne()) == ECommandResult::Ok);
		TestTrue(TEXT("awaiting command"), Sim.GetPhase() == EBattlePhase::AwaitingCommand);
		TestEqual(TEXT("hero acts"), Sim.GetActiveCombatant(), 0);
		TestEqual(TEXT("hero HP"), Sim.GetCombatant(0).HP, 100);
		TestEqual(TEXT("enemy HP"), Sim.GetCombatant(1).HP, 500);
		const TArray<FBattleEvent> Events = Sim.ConsumeEvents();
		TestEqual(TEXT("two events"), Events.Num(), 2);
		TestTrue(TEXT("battle started"), Events.Num() == 2 && Events[0].Type == EBattleEventType::BattleStarted);
		TestTrue(TEXT("hero turn"), Events.Num() == 2 && Events[1].Type == EBattleEventType::TurnStarted && Events[1].Source == 0);
		TestEqual(TEXT("drained"), Sim.ConsumeEvents().Num(), 0);
	});

	It(TEXT("previews the upcoming turn order"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(MakeOneVsOne());
		TestTrue(TEXT("order"), Sim.PreviewTurnOrder() == TArray<int32>{ 0, 1, 0, 0, 1, 0, 0, 1 });
	});

	It(TEXT("resolves enemy turns automatically and halves damage while defending"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[0].Stats.Speed = 5;
		BattleSetup.Combatants[1].Stats.Speed = 10;
		FBattleSimulation Sim;
		Sim.Start(BattleSetup);

		const TArray<FBattleEvent> OpeningHits = FilterEvents(Sim.ConsumeEvents(), EBattleEventType::DamageDealt);
		TestEqual(TEXT("two enemy hits before the hero acts"), OpeningHits.Num(), 2);
		for (const FBattleEvent& Hit : OpeningHits)
		{
			TestTrue(TEXT("undefended 9..11"), Hit.Amount >= 9 && Hit.Amount <= 11);
		}

		const int32 HPBeforeDefend = Sim.GetCombatant(0).HP;
		TestTrue(TEXT("defend ok"), Sim.Defend() == ECommandResult::Ok);
		const TArray<FBattleEvent> AfterDefend = Sim.ConsumeEvents();

		const TArray<FBattleEvent> Heals = FilterEvents(AfterDefend, EBattleEventType::Healed);
		TestTrue(TEXT("healed 10"), Heals.Num() == 1 && Heals[0].Amount == 10);
		TestEqual(TEXT("defended event"), CountEvents(AfterDefend, EBattleEventType::Defended), 1);

		const TArray<FBattleEvent> DefendedHits = FilterEvents(AfterDefend, EBattleEventType::DamageDealt);
		TestEqual(TEXT("two defended hits"), DefendedHits.Num(), 2);
		int32 DefendedDamage = 0;
		for (const FBattleEvent& Hit : DefendedHits)
		{
			TestTrue(TEXT("halved 5..6"), Hit.Amount >= 5 && Hit.Amount <= 6);
			DefendedDamage += Hit.Amount;
		}

		TestEqual(TEXT("HP bookkeeping"), Sim.GetCombatant(0).HP, HPBeforeDefend + 10 - DefendedDamage);
		TestEqual(TEXT("hero acts again"), Sim.GetActiveCombatant(), 0);
		TestFalse(TEXT("defend cleared at turn start"), Sim.GetCombatant(0).bDefending);
	});

	It(TEXT("ends in defeat when the party falls"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[0].Stats.MaxHP = 1;
		BattleSetup.Combatants[0].Stats.Speed = 1;
		BattleSetup.Combatants[1].Stats.Speed = 10;
		FBattleSimulation Sim;
		Sim.Start(BattleSetup);
		const TArray<FBattleEvent> Events = Sim.ConsumeEvents();
		TestTrue(TEXT("defeat phase"), Sim.GetPhase() == EBattlePhase::Defeat);
		TestTrue(TEXT("is over"), Sim.IsOver());
		TestEqual(TEXT("hero defeated"), CountEvents(Events, EBattleEventType::CombatantDefeated), 1);
		TestEqual(TEXT("defeat event"), CountEvents(Events, EBattleEventType::Defeat), 1);
		TestTrue(TEXT("commands rejected"), Sim.Defend() == ECommandResult::WrongPhase);
	});

	It(TEXT("lets enemies buff themselves"), [this]()
	{
		FBattleSetup BattleSetup = MakeOneVsOne();
		BattleSetup.Combatants[0].Stats.Speed = 5;
		BattleSetup.Combatants[1].Stats.Speed = 10;
		BattleSetup.Combatants[1].Behavior.BasicWeight = 0.0f;
		BattleSetup.Combatants[1].Behavior.BuffWeight = 1.0f;
		FBattleSimulation Sim;
		Sim.Start(BattleSetup);
		const TArray<FBattleEvent> Events = Sim.ConsumeEvents();
		const TArray<FBattleEvent> Buffs = FilterEvents(Events, EBattleEventType::EnemyBuffed);
		TestEqual(TEXT("two buffs"), Buffs.Num(), 2);
		TestTrue(TEXT("two turns each"), Buffs.Num() == 2 && Buffs[0].Amount == 2 && Buffs[1].Amount == 2);
		TestEqual(TEXT("buff active"), Sim.GetCombatant(1).BuffTurnsRemaining, 2);
		TestEqual(TEXT("no damage"), CountEvents(Events, EBattleEventType::DamageDealt), 0);
	});
}

#endif
