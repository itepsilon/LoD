#include "BattleSimulation.h"
#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"
#include "Tests/BattleTestFixtures.h"
#include "Tests/BattleSimTestHelpers.h"
#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleSimulationAccessibilitySpec, "Ascendant.BattleCore.Simulation.Accessibility", BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleSimulationAccessibilitySpec)

void FBattleSimulationAccessibilitySpec::Define()
{
	using namespace BattleTestFixtures;
	using namespace BattleSimTestHelpers;

	It(TEXT("rejects accessibility updates before Start and during an active strike"), [this]()
	{
		FBattleSimulation Sim;
		TestTrue(TEXT("before start"), Sim.UpdateAccessibility(0.02, false, false) == ECommandResult::WrongPhase);

		Sim.Start(MakeOneVsOne(77));
		Sim.ConsumeEvents();
		TestTrue(TEXT("attack ok"), Sim.Attack(1) == ECommandResult::Ok);
		TestTrue(TEXT("during chain strike"), Sim.UpdateAccessibility(0.02, true, true) == ECommandResult::WrongPhase);
		TestEqual(TEXT("offset unchanged"), Sim.GetSettings().InputLatencyOffset, 0.0);
		TestFalse(TEXT("timing assist unchanged"), Sim.GetSettings().bTimingAssist);
		TestFalse(TEXT("auto strike unchanged"), Sim.GetSettings().bAutoStrike);
	});

	It(TEXT("rejects out-of-range or non-finite latency offsets without mutating settings"), [this]()
	{
		FBattleSetup Setup = MakeOneVsOne(91);
		Setup.Settings.InputLatencyOffset = 0.03;
		Setup.Settings.bTimingAssist = false;
		Setup.Settings.bAutoStrike = false;

		FBattleSimulation Sim;
		Sim.Start(Setup);
		Sim.ConsumeEvents();

		TestTrue(TEXT("too high"), Sim.UpdateAccessibility(0.101, true, true) == ECommandResult::InvalidSetup);
		TestTrue(TEXT("too low"), Sim.UpdateAccessibility(-0.15, true, true) == ECommandResult::InvalidSetup);
		TestTrue(TEXT("nan"), Sim.UpdateAccessibility(std::numeric_limits<double>::quiet_NaN(), true, true) == ECommandResult::InvalidSetup);
		TestTrue(TEXT("inf"), Sim.UpdateAccessibility(std::numeric_limits<double>::infinity(), true, true) == ECommandResult::InvalidSetup);

		TestEqual(TEXT("seed intact"), Sim.GetSettings().Seed, 91);
		TestEqual(TEXT("offset intact"), Sim.GetSettings().InputLatencyOffset, 0.03);
		TestFalse(TEXT("assist intact"), Sim.GetSettings().bTimingAssist);
		TestFalse(TEXT("auto intact"), Sim.GetSettings().bAutoStrike);
	});

	It(TEXT("rejects enabling Timing Assist when widened windows would overlap"), [this]()
	{
		FBattleSetup Setup = MakeOneVsOne(12);
		// Gap 0.30 s with GoodWindow 0.12 s: valid at x1 (0.5+0.12=0.62 <= 0.8-0.12=0.68),
		// overlaps under Timing Assist x1.5 (0.5+0.18=0.68 > 0.8-0.18=0.62).
		Setup.Combatants[0].ChainStrike.Beats.SetNum(2);
		Setup.Combatants[0].ChainStrike.Beats[0].TargetTime = 0.5;
		Setup.Combatants[0].ChainStrike.Beats[0].GoodWindow = 0.12;
		Setup.Combatants[0].ChainStrike.Beats[1].TargetTime = 0.8;
		Setup.Combatants[0].ChainStrike.Beats[1].GoodWindow = 0.12;

		FBattleSimulation Sim;
		TestTrue(TEXT("starts without assist"), Sim.Start(Setup) == ECommandResult::Ok);
		TestTrue(TEXT("assist rejected"), Sim.UpdateAccessibility(0.0, true, false) == ECommandResult::InvalidSetup);
		TestFalse(TEXT("assist remains false"), Sim.GetSettings().bTimingAssist);
		TestTrue(TEXT("non-assist update still allowed"), Sim.UpdateAccessibility(0.05, false, true) == ECommandResult::Ok);
	});

	It(TEXT("applies updated latency offset to the next Chain Strike while preserving Seed"), [this]()
	{
		FBattleSetup Setup = MakeOneVsOne(55);
		FBattleSimulation Sim;
		Sim.Start(Setup);
		Sim.ConsumeEvents();

		const double NewOffset = 0.08;
		TestTrue(TEXT("update ok"), Sim.UpdateAccessibility(NewOffset, false, false) == ECommandResult::Ok);
		TestEqual(TEXT("seed unchanged"), Sim.GetSettings().Seed, 55);
		TestEqual(TEXT("offset stored"), Sim.GetSettings().InputLatencyOffset, NewOffset);

		TestTrue(TEXT("attack ok"), Sim.Attack(1) == ECommandResult::Ok);
		const FChainStrikeRun* ActiveChain = Sim.GetActiveChainRun();
		if (!TestNotNull(TEXT("chain run active"), ActiveChain))
		{
			return;
		}
		TestEqual(TEXT("run timing offset"), ActiveChain->GetTiming().InputLatencyOffset, NewOffset);

		// Press at TargetTime + NewOffset should be compensated back to TargetTime -> Perfect.
		for (const FBeatDefinition& Beat : ActiveChain->GetDefinition().Beats)
		{
			Sim.StrikePress(Beat.TargetTime + NewOffset);
		}
		const TArray<FBattleEvent> Beats = FilterEvents(Sim.ConsumeEvents(), EBattleEventType::BeatJudged);
		TestEqual(TEXT("three beats judged"), Beats.Num(), 3);
		for (const FBattleEvent& Beat : Beats)
		{
			TestTrue(TEXT("judged perfect"), Beat.BeatResult == EBeatResult::Perfect);
		}
	});

	It(TEXT("applies Auto-Strike to the next strike when toggled between turns"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(MakeOneVsOne(63));
		Sim.ConsumeEvents();

		TestTrue(TEXT("enable auto strike"), Sim.UpdateAccessibility(0.0, false, true) == ECommandResult::Ok);
		TestTrue(TEXT("auto strike stored"), Sim.GetSettings().bAutoStrike);
		TestEqual(TEXT("seed unchanged"), Sim.GetSettings().Seed, 63);

		Sim.Attack(1);
		Sim.AdvanceTime(5.0);
		const TArray<FBattleEvent> Beats = FilterEvents(Sim.ConsumeEvents(), EBattleEventType::BeatJudged);
		TestEqual(TEXT("three auto beats"), Beats.Num(), 3);
		for (const FBattleEvent& Beat : Beats)
		{
			TestTrue(TEXT("auto beat is good"), Beat.BeatResult == EBeatResult::Good);
		}
	});

	It(TEXT("exposes read-only Chain Strike and Ascended Strike runs only in their phases"), [this]()
	{
		FBattleSetup Setup = MakeOneVsOne(19);
		Setup.Combatants[1].Stats.MaxHP = 5000;
		Setup.Combatants[1].Behavior.CounterChance = 1.0f;

		FBattleSimulation Sim;
		TestNull(TEXT("no chain before start"), Sim.GetActiveChainRun());
		TestNull(TEXT("no dial before start"), Sim.GetActiveDialRun());
		TestEqual(TEXT("no target before start"), Sim.GetStrikeTarget(), INDEX_NONE);

		Sim.Start(Setup);
		Sim.ConsumeEvents();
		TestNull(TEXT("no chain awaiting command"), Sim.GetActiveChainRun());
		TestNull(TEXT("no dial awaiting command"), Sim.GetActiveDialRun());
		TestEqual(TEXT("no target awaiting command"), Sim.GetStrikeTarget(), INDEX_NONE);

		Sim.Attack(1);
		Sim.ConsumeEvents();
		TestEqual(TEXT("strike target during chain"), Sim.GetStrikeTarget(), 1);
		TestNull(TEXT("dial null during chain"), Sim.GetActiveDialRun());
		const FChainStrikeRun* Chain = Sim.GetActiveChainRun();
		if (!TestNotNull(TEXT("chain non-null in ChainStrike phase"), Chain))
		{
			return;
		}
		TestEqual(TEXT("chain definition beats"), Chain->GetDefinition().Beats.Num(), 3);
		TestEqual(TEXT("initial current beat"), Chain->GetCurrentBeat(), 0);
		TestTrue(TEXT("counter beat exposed"), Chain->GetCounterBeatIndex() >= 1 && Chain->GetCounterBeatIndex() <= 2);

		Sim.StrikePress(0.5);
		TestEqual(TEXT("current beat advances"), Chain->GetCurrentBeat(), 1);
		Sim.StrikePress(1.0);
		Sim.StrikePress(1.5);
		Sim.ConsumeEvents();
		TestNull(TEXT("chain cleared after finish"), Sim.GetActiveChainRun());
		TestEqual(TEXT("target cleared after chain"), Sim.GetStrikeTarget(), INDEX_NONE);

		// Charge Spirit, Ascend, and verify FAscendedStrikeRun accessors + ZoneScale with and without Timing Assist.
		ChargeSpirit(Sim, 1);
		Sim.ConsumeEvents();
		TestTrue(TEXT("ascend ok"), Sim.Ascend() == ECommandResult::Ok);
		Sim.ConsumeEvents();

		// Turn 1 of Ascension: Timing Assist off -> ZoneScale == 1.0
		TestTrue(TEXT("dial attack 1"), Sim.Attack(1) == ECommandResult::Ok);
		TestNull(TEXT("chain null during dial"), Sim.GetActiveChainRun());
		TestEqual(TEXT("strike target during dial"), Sim.GetStrikeTarget(), 1);
		const FAscendedStrikeRun* DialNormal = Sim.GetActiveDialRun();
		if (!TestNotNull(TEXT("dial non-null in AscendedStrike phase"), DialNormal))
		{
			return;
		}
		TestEqual(TEXT("dial max presses"), DialNormal->GetDefinition().MaxPresses, 5);
		TestFalse(TEXT("dial timing assist off"), DialNormal->GetTiming().bTimingAssist);
		TestEqual(TEXT("zone scale normal"), DialNormal->ZoneScale(), 1.0);
		TestEqual(TEXT("zero presses initially"), DialNormal->NumPresses(), 0);
		Sim.StrikePress(0.25);
		TestEqual(TEXT("one press recorded"), DialNormal->NumPresses(), 1);
		// Miss to finish the first dial quickly.
		Sim.StrikePress(0.50);
		Sim.ConsumeEvents();
		TestNull(TEXT("dial cleared after finish"), Sim.GetActiveDialRun());

		// Turn 2 of Ascension: enable Timing Assist -> ZoneScale == 1.5
		TestTrue(TEXT("enable timing assist"), Sim.UpdateAccessibility(0.0, true, false) == ECommandResult::Ok);
		TestTrue(TEXT("dial attack 2"), Sim.Attack(1) == ECommandResult::Ok);
		const FAscendedStrikeRun* DialAssist = Sim.GetActiveDialRun();
		if (!TestNotNull(TEXT("dial non-null on second strike"), DialAssist))
		{
			return;
		}
		TestTrue(TEXT("dial timing assist on"), DialAssist->GetTiming().bTimingAssist);
		TestEqual(TEXT("zone scale with timing assist"), DialAssist->ZoneScale(), BattleRules::TimingAssistWindowMultiplier);
	});
}

#endif
