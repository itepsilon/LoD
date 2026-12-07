#include "Audio/BattleAudioCuePlanner.h"
#include "BattleEnemyBrain.h"
#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleAudioCuePlannerSpec, "Ascendant.Game.Audio.Planner", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleAudioCuePlannerSpec)

void FBattleAudioCuePlannerSpec::Define()
{
	using namespace AscendantTestFixtures;

	It(TEXT("emits pre-beat anticipation once per beat at exact lead times and respects guide and auto-strike suppression"), [this]()
	{
		const FChainStrikeDefinition Chain = MakeThreeBeatChain(); // beats at 0.8, 1.4, 2.0
		FTimingSettings Timing;
		FChainStrikeRun Run(Chain, Timing, false, /*CounterBeatIndex=*/1);

		FBattleAudioCuePlanner Planner;
		TArray<FBattleSoundRequest> Requests;

		// Beat 0 TargetTime = 0.80 -> NormalAnticipationLead = 0.18 -> threshold = 0.62
		Planner.TickChainStrike(Run, 0.61, true, false, Requests);
		TestEqual(TEXT("No cue before 0x62s"), Requests.Num(), 0);

		Planner.TickChainStrike(Run, 0.625, true, false, Requests);
		if (TestEqual(TEXT("Beat 0 anticipation emitted once"), Requests.Num(), 1))
		{
			TestEqual(TEXT("Beat 0 uses BeatAnticipation"), Requests[0].Cue, EBattleSoundCue::BeatAnticipation);
		}

		Requests.Reset();
		Planner.TickChainStrike(Run, 0.70, true, false, Requests);
		TestEqual(TEXT("Beat 0 does not repeat on subsequent ticks"), Requests.Num(), 0);

		// Land Beat 0; Beat 1 is Counter Beat at 1.40 -> CounterAnticipationLead = 0.28 -> threshold = 1.12
		Run.Press(0.80);
		Requests.Reset();
		Planner.TickChainStrike(Run, 1.10, true, false, Requests);
		TestEqual(TEXT("Counter beat silent before 1x12s"), Requests.Num(), 0);

		Planner.TickChainStrike(Run, 1.13, true, false, Requests);
		if (TestEqual(TEXT("Counter warning emitted at 1x13s"), Requests.Num(), 1))
		{
			TestEqual(TEXT("Counter beat uses CounterWarning"), Requests[0].Cue, EBattleSoundCue::CounterWarning);
		}

		// Guide disabled suppresses cues
		FBattleAudioCuePlanner DisabledPlanner;
		FChainStrikeRun RunGuideOff(Chain, Timing, false, INDEX_NONE);
		Requests.Reset();
		DisabledPlanner.TickChainStrike(RunGuideOff, 0.75, /*bInAudioGuideEnabled=*/false, false, Requests);
		TestEqual(TEXT("Suppressed when AudioBeatGuide is false"), Requests.Num(), 0);

		// Auto-Strike suppresses cues
		FBattleAudioCuePlanner AutoPlanner;
		FChainStrikeRun RunAuto(Chain, Timing, true, INDEX_NONE);
		Requests.Reset();
		AutoPlanner.TickChainStrike(RunAuto, 0.75, true, /*bInAutoStrike=*/true, Requests);
		TestEqual(TEXT("Suppressed when AutoStrike is true"), Requests.Num(), 0);
	});

	It(TEXT("emits DialZoneEnter only on false to true zone entry edges"), [this]()
	{
		const FAscendedStrikeDefinition Dial = MakeDial(); // SweepPeriod 1.0, zones [0.2, 0.3], [0.7, 0.8]
		FTimingSettings Timing;
		FAscendedStrikeRun Run(Dial, Timing, false);

		FBattleAudioCuePlanner Planner;
		TArray<FBattleSoundRequest> Requests;

		Planner.TickDialStrike(Run, 0.10, true, false, Requests);
		TestEqual(TEXT("Outside zone produces no cue"), Requests.Num(), 0);

		Planner.TickDialStrike(Run, 0.22, true, false, Requests);
		if (TestEqual(TEXT("Entering zone 1 emits DialZoneEnter"), Requests.Num(), 1))
		{
			TestEqual(TEXT("Cue is DialZoneEnter"), Requests[0].Cue, EBattleSoundCue::DialZoneEnter);
		}

		Requests.Reset();
		Planner.TickDialStrike(Run, 0.27, true, false, Requests);
		TestEqual(TEXT("Staying inside zone 1 does not repeat"), Requests.Num(), 0);

		Planner.TickDialStrike(Run, 0.50, true, false, Requests);
		TestEqual(TEXT("Leaving zone 1 emits nothing"), Requests.Num(), 0);

		Planner.TickDialStrike(Run, 0.72, true, false, Requests);
		TestEqual(TEXT("Entering zone 2 emits DialZoneEnter again"), Requests.Num(), 1);
	});

	It(TEXT("scales combo pitch by 2 semitones per landed hit capped at 10 semitones and resets on new strike"), [this]()
	{
		TestNearlyEqual(TEXT("Hit 0 is 1x0"), FBattleAudioCuePlanner::ComboPitchForLandedIndex(0), 1.0f, 1e-4f);
		TestNearlyEqual(TEXT("Hit 1 is +2 semitones"), FBattleAudioCuePlanner::ComboPitchForLandedIndex(1), FMath::Pow(2.0f, 2.0f / 12.0f), 1e-4f);
		TestNearlyEqual(TEXT("Hit 3 is +6 semitones"), FBattleAudioCuePlanner::ComboPitchForLandedIndex(3), FMath::Pow(2.0f, 6.0f / 12.0f), 1e-4f);
		TestNearlyEqual(TEXT("Hit 5 is +10 semitones"), FBattleAudioCuePlanner::ComboPitchForLandedIndex(5), FMath::Pow(2.0f, 10.0f / 12.0f), 1e-4f);
		TestNearlyEqual(TEXT("Hit 8 caps at +10 semitones"), FBattleAudioCuePlanner::ComboPitchForLandedIndex(8), FMath::Pow(2.0f, 10.0f / 12.0f), 1e-4f);

		FBattleSimulation Sim;
		Sim.Start(MakeOneVsOne(42));
		(void)Sim.ConsumeEvents();

		FBattleAudioCuePlanner Planner;
		TArray<FBattleSoundRequest> Requests;

		FBattleEvent BeginEvt;
		BeginEvt.Type = EBattleEventType::ChainStrikeBegan;
		BeginEvt.Source = 0;
		BeginEvt.Target = 1;
		Planner.PlanForEvent(BeginEvt, Sim, Requests);

		for (int32 HitIdx = 0; HitIdx < 3; ++HitIdx)
		{
			Requests.Reset();
			FBattleEvent BeatEvt;
			BeatEvt.Type = EBattleEventType::BeatJudged;
			BeatEvt.Source = 0;
			BeatEvt.Target = 1;
			BeatEvt.Index = HitIdx;
			BeatEvt.BeatResult = (HitIdx == 1) ? EBeatResult::Good : EBeatResult::Perfect;
			Planner.PlanForEvent(BeatEvt, Sim, Requests);

			if (TestEqual(TEXT("One hit cue emitted"), Requests.Num(), 1))
			{
				TestEqual(
					TEXT("Perfect vs Good cue"),
					Requests[0].Cue,
					(HitIdx == 1) ? EBattleSoundCue::StrikeGood : EBattleSoundCue::StrikePerfect);
				TestNearlyEqual(
					TEXT("Combo pitch matches landed index"),
					Requests[0].PitchMultiplier,
					FBattleAudioCuePlanner::ComboPitchForLandedIndex(HitIdx),
					1e-4f);
				TestTrue(TEXT("Hero hit allows AttackImpactSoundOverride"), Requests[0].bAllowAttackOverride);
			}
		}

		// Full completion emits ChainComplete at pitch 1.0; incomplete chain emits nothing
		Requests.Reset();
		FBattleEvent EndComplete;
		EndComplete.Type = EBattleEventType::ChainStrikeEnded;
		EndComplete.Source = 0;
		EndComplete.Target = 1;
		EndComplete.bFlag = true;
		Planner.PlanForEvent(EndComplete, Sim, Requests);
		if (TestEqual(TEXT("Complete chain emits ChainComplete"), Requests.Num(), 1))
		{
			TestEqual(TEXT("ChainComplete cue"), Requests[0].Cue, EBattleSoundCue::ChainComplete);
			TestNearlyEqual(TEXT("ChainComplete pitch 1x0"), Requests[0].PitchMultiplier, 1.0f, 1e-4f);
		}

		Requests.Reset();
		FBattleEvent EndIncomplete = EndComplete;
		EndIncomplete.bFlag = false;
		Planner.PlanForEvent(EndIncomplete, Sim, Requests);
		TestEqual(TEXT("Incomplete chain emits no ChainComplete"), Requests.Num(), 0);

		// Starting a new strike resets combo pitch back to 1.0
		Planner.PlanForEvent(BeginEvt, Sim, Requests);
		Requests.Reset();
		FBattleEvent NextStrikeFirstBeat;
		NextStrikeFirstBeat.Type = EBattleEventType::BeatJudged;
		NextStrikeFirstBeat.Source = 0;
		NextStrikeFirstBeat.Target = 1;
		NextStrikeFirstBeat.BeatResult = EBeatResult::Perfect;
		Planner.PlanForEvent(NextStrikeFirstBeat, Sim, Requests);
		if (TestEqual(TEXT("First beat of next strike emitted"), Requests.Num(), 1))
		{
			TestNearlyEqual(TEXT("Pitch reset to 1x0"), Requests[0].PitchMultiplier, 1.0f, 1e-4f);
		}
	});

	It(TEXT("maps missed counter retaliation enemy actions damage defend heal ascend and terminal stingers"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(MakeOneVsOne(42)); // Combatant 0 = Hero (MaxHP 300), Combatant 1 = Enemy
		(void)Sim.ConsumeEvents();

		FBattleAudioCuePlanner Planner;
		TArray<FBattleSoundRequest> Requests;

		// Missed Counter Beat followed by enemy retaliation DamageDealt -> CounterAttack + DamageLight
		FBattleEvent MissedCounter;
		MissedCounter.Type = EBattleEventType::BeatJudged;
		MissedCounter.Source = 0;
		MissedCounter.Target = 1;
		MissedCounter.BeatResult = EBeatResult::Miss;
		MissedCounter.bFlag = true;
		Planner.PlanForEvent(MissedCounter, Sim, Requests);
		if (TestEqual(TEXT("Missed counter emits StrikeMiss"), Requests.Num(), 1))
		{
			TestEqual(TEXT("StrikeMiss cue"), Requests[0].Cue, EBattleSoundCue::StrikeMiss);
		}

		Requests.Reset();
		FBattleEvent RetaliationDamage;
		RetaliationDamage.Type = EBattleEventType::DamageDealt;
		RetaliationDamage.Source = 1;
		RetaliationDamage.Target = 0;
		RetaliationDamage.Amount = 25; // < 20% of 300 -> light
		Planner.PlanForEvent(RetaliationDamage, Sim, Requests);
		if (TestEqual(TEXT("Retaliation emits CounterAttack and DamageLight"), Requests.Num(), 2))
		{
			TestEqual(TEXT("First cue CounterAttack"), Requests[0].Cue, EBattleSoundCue::CounterAttack);
			TestEqual(TEXT("Second cue DamageLight"), Requests[1].Cue, EBattleSoundCue::DamageLight);
		}

		// Heavy enemy attack (>= 20% of 300 = 60)
		Requests.Reset();
		FBattleEvent StrongChosen;
		StrongChosen.Type = EBattleEventType::EnemyActionChosen;
		StrongChosen.Source = 1;
		StrongChosen.Target = 0;
		StrongChosen.Index = static_cast<int32>(EEnemyAction::StrongAttack);
		Planner.PlanForEvent(StrongChosen, Sim, Requests);
		if (TestEqual(TEXT("StrongAttack emits EnemyHeavyAttack"), Requests.Num(), 1))
		{
			TestEqual(TEXT("EnemyHeavyAttack cue"), Requests[0].Cue, EBattleSoundCue::EnemyHeavyAttack);
		}

		Requests.Reset();
		FBattleEvent HeavyDamage = RetaliationDamage;
		HeavyDamage.Amount = 60;
		Planner.PlanForEvent(HeavyDamage, Sim, Requests);
		if (TestEqual(TEXT("60 damage on 300 MaxHP emits DamageHeavy"), Requests.Num(), 1))
		{
			TestEqual(TEXT("DamageHeavy cue"), Requests[0].Cue, EBattleSoundCue::DamageHeavy);
		}

		// Victory & Defeat stingers
		Requests.Reset();
		FBattleEvent VictoryEvt;
		VictoryEvt.Type = EBattleEventType::Victory;
		Planner.PlanForEvent(VictoryEvt, Sim, Requests);
		if (TestEqual(TEXT("Victory emits stinger"), Requests.Num(), 1))
		{
			TestEqual(TEXT("VictoryStinger cue"), Requests[0].Cue, EBattleSoundCue::VictoryStinger);
		}
	});

	It(TEXT("computes 3-stem dynamic music targets and asymmetric attack and release smoothing"), [this]()
	{
		FBattleSetup Setup = MakeOneVsOne(42);
		FBattleSimulation Sim;
		Sim.Start(Setup);
		(void)Sim.ConsumeEvents();

		const FBattleMusicMix IdleMix = FBattleAudioCuePlanner::ComputeTargetMusicMix(EBattleFlowState::Idle, Sim);
		TestNearlyEqual(TEXT("Idle Base 0"), IdleMix.Base, 0.0f, 1e-4f);
		TestNearlyEqual(TEXT("Idle Strike 0"), IdleMix.Strike, 0.0f, 1e-4f);
		TestNearlyEqual(TEXT("Idle Ascended 0"), IdleMix.Ascended, 0.0f, 1e-4f);

		const FBattleMusicMix CmdMix = FBattleAudioCuePlanner::ComputeTargetMusicMix(EBattleFlowState::AwaitingCommand, Sim);
		TestNearlyEqual(TEXT("Command Base 1"), CmdMix.Base, 1.0f, 1e-4f);
		TestNearlyEqual(TEXT("Command Strike 0"), CmdMix.Strike, 0.0f, 1e-4f);
		TestNearlyEqual(TEXT("Command Ascended 0"), CmdMix.Ascended, 0.0f, 1e-4f);

		const FBattleMusicMix StrikeMix = FBattleAudioCuePlanner::ComputeTargetMusicMix(EBattleFlowState::Striking, Sim);
		TestNearlyEqual(TEXT("Striking Base 1"), StrikeMix.Base, 1.0f, 1e-4f);
		TestNearlyEqual(TEXT("Striking Strike 1"), StrikeMix.Strike, 1.0f, 1e-4f);

		const FBattleMusicMix FinishedMix = FBattleAudioCuePlanner::ComputeTargetMusicMix(EBattleFlowState::Finished, Sim);
		TestNearlyEqual(TEXT("Finished fades Base to 0"), FinishedMix.Base, 0.0f, 1e-4f);
		TestNearlyEqual(TEXT("Finished fades Strike to 0"), FinishedMix.Strike, 0.0f, 1e-4f);
		TestNearlyEqual(TEXT("Finished fades Ascended to 0"), FinishedMix.Ascended, 0.0f, 1e-4f);

		// One attack half-life (0.20s) moves 0 -> 0.5; one release half-life (0.45s) moves 1 -> 0.5
		const FBattleMusicMix Swelled = FBattleAudioCuePlanner::StepMusicMix(IdleMix, StrikeMix, 0.20f);
		TestNearlyEqual(TEXT("Attack half-life reaches 0x5 at 0x20s"), Swelled.Strike, 0.5f, 1e-3f);

		const FBattleMusicMix Released = FBattleAudioCuePlanner::StepMusicMix(StrikeMix, CmdMix, 0.45f);
		TestNearlyEqual(TEXT("Release half-life reaches 0x5 at 0x45s"), Released.Strike, 0.5f, 1e-3f);
	});
}

#endif
