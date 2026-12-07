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

		// Victory & Defeat stingers + remaining combat events
		Requests.Reset();
		FBattleEvent BasicChosen;
		BasicChosen.Type = EBattleEventType::EnemyActionChosen;
		BasicChosen.Source = 1;
		BasicChosen.Target = 0;
		BasicChosen.Index = static_cast<int32>(EEnemyAction::BasicAttack);
		Planner.PlanForEvent(BasicChosen, Sim, Requests);
		if (TestEqual(TEXT("BasicAttack emits EnemyAttack"), Requests.Num(), 1))
		{
			TestEqual(TEXT("EnemyAttack cue"), Requests[0].Cue, EBattleSoundCue::EnemyAttack);
		}

		auto CheckSingleEventCue = [&](EBattleEventType InType, EBattleSoundCue InExpectedCue, const TCHAR* InLabel)
		{
			Requests.Reset();
			FBattleEvent Evt;
			Evt.Type = InType;
			Evt.Source = 0;
			Evt.Target = 1;
			Planner.PlanForEvent(Evt, Sim, Requests);
			if (TestEqual(InLabel, Requests.Num(), 1))
			{
				TestEqual(InLabel, Requests[0].Cue, InExpectedCue);
			}
		};

		CheckSingleEventCue(EBattleEventType::EnemyBuffed, EBattleSoundCue::EnemyBuff, TEXT("EnemyBuffed emits EnemyBuff"));
		CheckSingleEventCue(EBattleEventType::Defended, EBattleSoundCue::Defend, TEXT("Defended emits Defend"));
		CheckSingleEventCue(EBattleEventType::Healed, EBattleSoundCue::Heal, TEXT("Healed emits Heal"));
		CheckSingleEventCue(EBattleEventType::Ascended, EBattleSoundCue::AscendTransform, TEXT("Ascended emits AscendTransform"));
		CheckSingleEventCue(EBattleEventType::AscensionEnded, EBattleSoundCue::AscensionEnd, TEXT("AscensionEnded emits AscensionEnd"));
		CheckSingleEventCue(EBattleEventType::MasteryLevelUp, EBattleSoundCue::MasteryUp, TEXT("MasteryLevelUp emits MasteryUp"));
		CheckSingleEventCue(EBattleEventType::CombatantDefeated, EBattleSoundCue::CombatantDefeated, TEXT("CombatantDefeated emits CombatantDefeated"));
		CheckSingleEventCue(EBattleEventType::Victory, EBattleSoundCue::VictoryStinger, TEXT("Victory emits VictoryStinger"));
		CheckSingleEventCue(EBattleEventType::Defeat, EBattleSoundCue::DefeatStinger, TEXT("Defeat emits DefeatStinger"));
	});

	It(TEXT("plans DialJudged hits with rising combo pitch misses and resets on AscendedStrike boundaries"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(MakeOneVsOne(42));
		(void)Sim.ConsumeEvents();

		FBattleAudioCuePlanner Planner;
		TArray<FBattleSoundRequest> Requests;

		FBattleEvent DialBegin;
		DialBegin.Type = EBattleEventType::AscendedStrikeBegan;
		DialBegin.Source = 0;
		DialBegin.Target = 1;
		Planner.PlanForEvent(DialBegin, Sim, Requests);
		TestEqual(TEXT("AscendedStrikeBegan emits no sound"), Requests.Num(), 0);

		for (int32 HitIdx = 0; HitIdx < 3; ++HitIdx)
		{
			Requests.Reset();
			FBattleEvent DialHitEvt;
			DialHitEvt.Type = EBattleEventType::DialJudged;
			DialHitEvt.Source = 0;
			DialHitEvt.Target = 1;
			DialHitEvt.bFlag = true;
			Planner.PlanForEvent(DialHitEvt, Sim, Requests);
			if (TestEqual(TEXT("Dial hit emits one cue"), Requests.Num(), 1))
			{
				TestEqual(TEXT("Dial hit uses DialHit"), Requests[0].Cue, EBattleSoundCue::DialHit);
				TestNearlyEqual(
					TEXT("Dial hit combo pitch rises by 2 semitones"),
					Requests[0].PitchMultiplier,
					FBattleAudioCuePlanner::ComboPitchForLandedIndex(HitIdx),
					1e-4f);
				TestTrue(TEXT("Dial hit allows AttackImpactSoundOverride"), Requests[0].bAllowAttackOverride);
			}
		}

		Requests.Reset();
		FBattleEvent DialMissEvt;
		DialMissEvt.Type = EBattleEventType::DialJudged;
		DialMissEvt.Source = 0;
		DialMissEvt.Target = 1;
		DialMissEvt.bFlag = false;
		Planner.PlanForEvent(DialMissEvt, Sim, Requests);
		if (TestEqual(TEXT("Dial miss emits one cue"), Requests.Num(), 1))
		{
			TestEqual(TEXT("Dial miss uses DialMiss"), Requests[0].Cue, EBattleSoundCue::DialMiss);
		}

		// AscendedStrikeEnded resets combo pitch back to 1.0
		Requests.Reset();
		FBattleEvent DialEnd;
		DialEnd.Type = EBattleEventType::AscendedStrikeEnded;
		DialEnd.Source = 0;
		DialEnd.Target = 1;
		Planner.PlanForEvent(DialEnd, Sim, Requests);
		TestEqual(TEXT("AscendedStrikeEnded emits no sound"), Requests.Num(), 0);

		Requests.Reset();
		FBattleEvent NextDialHit;
		NextDialHit.Type = EBattleEventType::DialJudged;
		NextDialHit.Source = 0;
		NextDialHit.Target = 1;
		NextDialHit.bFlag = true;
		Planner.PlanForEvent(NextDialHit, Sim, Requests);
		if (TestEqual(TEXT("Post-end dial hit emits one cue"), Requests.Num(), 1))
		{
			TestNearlyEqual(TEXT("Pitch reset after AscendedStrikeEnded"), Requests[0].PitchMultiplier, 1.0f, 1e-4f);
		}

		// AscendedStrikeBegan also resets combo pitch back to 1.0
		Requests.Reset();
		Planner.PlanForEvent(DialBegin, Sim, Requests);
		Requests.Reset();
		Planner.PlanForEvent(NextDialHit, Sim, Requests);
		if (TestEqual(TEXT("Post-begin dial hit emits one cue"), Requests.Num(), 1))
		{
			TestNearlyEqual(TEXT("Pitch reset after AscendedStrikeBegan"), Requests[0].PitchMultiplier, 1.0f, 1e-4f);
		}
	});

	It(TEXT("computes 3-stem dynamic music targets and asymmetric attack and release smoothing"), [this]()
	{
		FBattleSetup Setup = MakeOneVsOne(42);
		Setup.Combatants[0].Stats.MaxHP = 2000;
		Setup.Combatants[1].Stats.MaxHP = 2000;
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
		TestNearlyEqual(TEXT("Striking Ascended 0 before Ascend"), StrikeMix.Ascended, 0.0f, 1e-4f);

		const FBattleMusicMix FinishedMix = FBattleAudioCuePlanner::ComputeTargetMusicMix(EBattleFlowState::Finished, Sim);
		TestNearlyEqual(TEXT("Finished fades Base to 0"), FinishedMix.Base, 0.0f, 1e-4f);
		TestNearlyEqual(TEXT("Finished fades Strike to 0"), FinishedMix.Strike, 0.0f, 1e-4f);
		TestNearlyEqual(TEXT("Finished fades Ascended to 0"), FinishedMix.Ascended, 0.0f, 1e-4f);

		// One attack half-life (0.20s) moves 0 -> 0.5; one release half-life (0.45s) moves 1 -> 0.5
		const FBattleMusicMix Swelled = FBattleAudioCuePlanner::StepMusicMix(IdleMix, StrikeMix, 0.20f);
		TestNearlyEqual(TEXT("Attack half-life reaches 0x5 at 0x20s"), Swelled.Strike, 0.5f, 1e-3f);

		const FBattleMusicMix Released = FBattleAudioCuePlanner::StepMusicMix(StrikeMix, CmdMix, 0.45f);
		TestNearlyEqual(TEXT("Release half-life reaches 0x5 at 0x45s"), Released.Strike, 0.5f, 1e-3f);

		// Drive hero to 100 SP via real chain strikes and Ascend, then verify Ascended stem targets 1.0
		int32 GuardTurns = 0;
		while (Sim.GetCombatant(0).Spirit < BattleRules::MaxSpirit && GuardTurns < 10)
		{
			TestEqual(TEXT("Attack starts chain"), Sim.Attack(1), ECommandResult::Ok);
			Sim.StrikePress(0.8);
			Sim.StrikePress(1.4);
			Sim.StrikePress(2.0);
			(void)Sim.ConsumeEvents();
			++GuardTurns;
		}
		TestTrue(TEXT("Hero reached MaxSpirit"), Sim.GetCombatant(0).Spirit >= BattleRules::MaxSpirit);
		TestEqual(TEXT("Hero ascends cleanly"), Sim.Ascend(), ECommandResult::Ok);
		(void)Sim.ConsumeEvents();
		TestTrue(TEXT("Hero is alive and Ascended"), Sim.GetCombatant(0).IsAlive() && Sim.GetCombatant(0).IsAscended());

		const FBattleMusicMix AscendedCmdMix = FBattleAudioCuePlanner::ComputeTargetMusicMix(EBattleFlowState::AwaitingCommand, Sim);
		TestNearlyEqual(TEXT("Ascended Command Base 1"), AscendedCmdMix.Base, 1.0f, 1e-4f);
		TestNearlyEqual(TEXT("Ascended Command Strike 0"), AscendedCmdMix.Strike, 0.0f, 1e-4f);
		TestNearlyEqual(TEXT("Ascended Command Ascended 1"), AscendedCmdMix.Ascended, 1.0f, 1e-4f);

		const FBattleMusicMix AscendedStrikeMix = FBattleAudioCuePlanner::ComputeTargetMusicMix(EBattleFlowState::Striking, Sim);
		TestNearlyEqual(TEXT("Ascended Striking Base 1"), AscendedStrikeMix.Base, 1.0f, 1e-4f);
		TestNearlyEqual(TEXT("Ascended Striking Strike 1"), AscendedStrikeMix.Strike, 1.0f, 1e-4f);
		TestNearlyEqual(TEXT("Ascended Striking Ascended 1"), AscendedStrikeMix.Ascended, 1.0f, 1e-4f);
	});

	It(TEXT("plans cues for SpellCast StatusApplied and StatusTicked events"), [this]()
	{
		FBattleSetup Setup = MakeOneVsOne(42);
		Setup.Combatants[0].Stats.MaxMP = 60;
		Setup.Combatants[0].Spells = {
			FBattleSpellSpec{ TEXT("CinderFlare"), EBattleElement::Ember, EBattleSpellTarget::SingleEnemy, 20, 1.6f, 0, EBattleStatus::Burn, 2 },
			FBattleSpellSpec{ TEXT("RadiantChorus"), EBattleElement::Astral, EBattleSpellTarget::AllAllies, 25, 0.0f, 80, EBattleStatus::Barrier, 2 }
		};

		FBattleSimulation Sim;
		TestEqual(TEXT("Start ok"), Sim.Start(Setup), ECommandResult::Ok);
		(void)Sim.ConsumeEvents();

		FBattleAudioCuePlanner Planner;
		TArray<FBattleSoundRequest> Requests;

		// Offensive spell -> AscendTransform (0.85 volume, element pitch in 0.95..1.15)
		FBattleEvent OffensiveSpell;
		OffensiveSpell.Type = EBattleEventType::SpellCast;
		OffensiveSpell.Source = 0;
		OffensiveSpell.Target = 1;
		OffensiveSpell.Index = 0;
		OffensiveSpell.Element = EBattleElement::Ember;
		Planner.PlanForEvent(OffensiveSpell, Sim, Requests);
		if (TestEqual(TEXT("Offensive SpellCast emits one cue"), Requests.Num(), 1))
		{
			TestEqual(TEXT("Offensive SpellCast uses AscendTransform"), Requests[0].Cue, EBattleSoundCue::AscendTransform);
			TestNearlyEqual(TEXT("Offensive SpellCast volume 0x85"), Requests[0].VolumeMultiplier, 0.85f, 1e-4f);
			TestTrue(TEXT("Offensive SpellCast pitch within 0x95 to 1x15"),
				Requests[0].PitchMultiplier >= 0.95f && Requests[0].PitchMultiplier <= 1.15f);
		}

		// Ally spell -> Heal (0.95 volume, 1.08 pitch)
		Requests.Reset();
		FBattleEvent AllySpell;
		AllySpell.Type = EBattleEventType::SpellCast;
		AllySpell.Source = 0;
		AllySpell.Target = INDEX_NONE;
		AllySpell.Index = 1;
		AllySpell.Element = EBattleElement::Astral;
		Planner.PlanForEvent(AllySpell, Sim, Requests);
		if (TestEqual(TEXT("Ally SpellCast emits one cue"), Requests.Num(), 1))
		{
			TestEqual(TEXT("Ally SpellCast uses Heal"), Requests[0].Cue, EBattleSoundCue::Heal);
			TestNearlyEqual(TEXT("Ally SpellCast volume 0x95"), Requests[0].VolumeMultiplier, 0.95f, 1e-4f);
			TestNearlyEqual(TEXT("Ally SpellCast pitch 1x08"), Requests[0].PitchMultiplier, 1.08f, 1e-4f);
		}

		// StatusApplied buff (Barrier, Haste) -> Heal (0.80, 1.12)
		for (const EBattleStatus BuffStatus : { EBattleStatus::Barrier, EBattleStatus::Haste })
		{
			Requests.Reset();
			FBattleEvent BuffEvt;
			BuffEvt.Type = EBattleEventType::StatusApplied;
			BuffEvt.Source = 0;
			BuffEvt.Target = 0;
			BuffEvt.Index = static_cast<int32>(BuffStatus);
			BuffEvt.Amount = 2;
			Planner.PlanForEvent(BuffEvt, Sim, Requests);
			if (TestEqual(TEXT("Buff StatusApplied emits one cue"), Requests.Num(), 1))
			{
				TestEqual(TEXT("Buff StatusApplied uses Heal"), Requests[0].Cue, EBattleSoundCue::Heal);
				TestNearlyEqual(TEXT("Buff StatusApplied volume 0x80"), Requests[0].VolumeMultiplier, 0.80f, 1e-4f);
				TestNearlyEqual(TEXT("Buff StatusApplied pitch 1x12"), Requests[0].PitchMultiplier, 1.12f, 1e-4f);
			}
		}

		// StatusApplied debuff (Burn, Sunder) -> EnemyBuff (0.85, 0.92)
		for (const EBattleStatus DebuffStatus : { EBattleStatus::Burn, EBattleStatus::Sunder })
		{
			Requests.Reset();
			FBattleEvent DebuffEvt;
			DebuffEvt.Type = EBattleEventType::StatusApplied;
			DebuffEvt.Source = 0;
			DebuffEvt.Target = 1;
			DebuffEvt.Index = static_cast<int32>(DebuffStatus);
			DebuffEvt.Amount = 2;
			Planner.PlanForEvent(DebuffEvt, Sim, Requests);
			if (TestEqual(TEXT("Debuff StatusApplied emits one cue"), Requests.Num(), 1))
			{
				TestEqual(TEXT("Debuff StatusApplied uses EnemyBuff"), Requests[0].Cue, EBattleSoundCue::EnemyBuff);
				TestNearlyEqual(TEXT("Debuff StatusApplied volume 0x85"), Requests[0].VolumeMultiplier, 0.85f, 1e-4f);
				TestNearlyEqual(TEXT("Debuff StatusApplied pitch 0x92"), Requests[0].PitchMultiplier, 0.92f, 1e-4f);
			}
		}

		// StatusTicked -> DamageLight (0.75, 1.05)
		Requests.Reset();
		FBattleEvent TickEvt;
		TickEvt.Type = EBattleEventType::StatusTicked;
		TickEvt.Source = 1;
		TickEvt.Target = 1;
		TickEvt.Index = static_cast<int32>(EBattleStatus::Burn);
		TickEvt.Amount = 12;
		TickEvt.Element = EBattleElement::Ember;
		Planner.PlanForEvent(TickEvt, Sim, Requests);
		if (TestEqual(TEXT("StatusTicked emits one cue"), Requests.Num(), 1))
		{
			TestEqual(TEXT("StatusTicked uses DamageLight"), Requests[0].Cue, EBattleSoundCue::DamageLight);
			TestNearlyEqual(TEXT("StatusTicked volume 0x75"), Requests[0].VolumeMultiplier, 0.75f, 1e-4f);
			TestNearlyEqual(TEXT("StatusTicked pitch 1x05"), Requests[0].PitchMultiplier, 1.05f, 1e-4f);
		}

		// Self-inflicted Burn DamageDealt on an enemy emits 0 audio cues (StatusTicked already played DamageLight)
		Requests.Reset();
		FBattleEvent SelfBurnDamage;
		SelfBurnDamage.Type = EBattleEventType::DamageDealt;
		SelfBurnDamage.Source = 1;
		SelfBurnDamage.Target = 1;
		SelfBurnDamage.Amount = 12;
		SelfBurnDamage.Element = EBattleElement::Ember;
		Planner.PlanForEvent(SelfBurnDamage, Sim, Requests);
		TestEqual(TEXT("Self-inflicted enemy DamageDealt emits no sound"), Requests.Num(), 0);
	});

	It(TEXT("plans Defend chime at 1x18 pitch for StatusResisted"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(MakeOneVsOne(42));
		(void)Sim.ConsumeEvents();

		FBattleAudioCuePlanner Planner;
		FBattleEvent Evt;
		Evt.Type = EBattleEventType::StatusResisted;
		Evt.Source = 1;
		Evt.Target = 0;
		Evt.Index = static_cast<int32>(EBattleStatus::Burn);
		TArray<FBattleSoundRequest> Requests;
		Planner.PlanForEvent(Evt, Sim, Requests);
		if (TestEqual(TEXT("StatusResisted emits one cue"), Requests.Num(), 1))
		{
			TestEqual(TEXT("StatusResisted uses Defend cue"), Requests[0].Cue, EBattleSoundCue::Defend);
			TestNearlyEqual(TEXT("StatusResisted volume 0x85"), Requests[0].VolumeMultiplier, 0.85f, 1e-4f);
			TestNearlyEqual(TEXT("StatusResisted pitch 1x18"), Requests[0].PitchMultiplier, 1.18f, 1e-4f);
		}
	});

	It(TEXT("plans stingers for BossPhaseShifted BossJudgmentWindup and BossJudgmentUnleashed"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(MakeOneVsOne(42));
		(void)Sim.ConsumeEvents();

		FBattleAudioCuePlanner Planner;
		TArray<FBattleSoundRequest> Requests;

		FBattleEvent PhaseEvt;
		PhaseEvt.Type = EBattleEventType::BossPhaseShifted;
		PhaseEvt.Source = 1;
		PhaseEvt.Target = 1;
		PhaseEvt.Amount = 2;
		PhaseEvt.Index = 1;
		PhaseEvt.Element = EBattleElement::Ember;
		Planner.PlanForEvent(PhaseEvt, Sim, Requests);
		if (TestEqual(TEXT("BossPhaseShifted emits one cue"), Requests.Num(), 1))
		{
			TestEqual(TEXT("BossPhaseShifted uses AscendTransform"), Requests[0].Cue, EBattleSoundCue::AscendTransform);
			TestNearlyEqual(TEXT("BossPhaseShifted volume 1x0"), Requests[0].VolumeMultiplier, 1.0f, 1e-4f);
			TestNearlyEqual(TEXT("BossPhaseShifted pitch 0x92"), Requests[0].PitchMultiplier, 0.92f, 1e-4f);
		}

		Requests.Reset();
		FBattleEvent WindupEvt;
		WindupEvt.Type = EBattleEventType::BossJudgmentWindup;
		WindupEvt.Source = 1;
		WindupEvt.Target = INDEX_NONE;
		WindupEvt.Element = EBattleElement::Ember;
		Planner.PlanForEvent(WindupEvt, Sim, Requests);
		if (TestEqual(TEXT("BossJudgmentWindup emits one cue"), Requests.Num(), 1))
		{
			TestEqual(TEXT("BossJudgmentWindup uses CounterWarning"), Requests[0].Cue, EBattleSoundCue::CounterWarning);
			TestNearlyEqual(TEXT("BossJudgmentWindup volume 0x95"), Requests[0].VolumeMultiplier, 0.95f, 1e-4f);
			TestNearlyEqual(TEXT("BossJudgmentWindup pitch 0x85"), Requests[0].PitchMultiplier, 0.85f, 1e-4f);
		}

		Requests.Reset();
		FBattleEvent UnleashEvt;
		UnleashEvt.Type = EBattleEventType::BossJudgmentUnleashed;
		UnleashEvt.Source = 1;
		UnleashEvt.Target = INDEX_NONE;
		UnleashEvt.Element = EBattleElement::Ember;
		Planner.PlanForEvent(UnleashEvt, Sim, Requests);
		if (TestEqual(TEXT("BossJudgmentUnleashed emits one cue"), Requests.Num(), 1))
		{
			TestEqual(TEXT("BossJudgmentUnleashed uses EnemyHeavyAttack"), Requests[0].Cue, EBattleSoundCue::EnemyHeavyAttack);
			TestNearlyEqual(TEXT("BossJudgmentUnleashed volume 1x0"), Requests[0].VolumeMultiplier, 1.0f, 1e-4f);
			TestNearlyEqual(TEXT("BossJudgmentUnleashed pitch 0x88"), Requests[0].PitchMultiplier, 0.88f, 1e-4f);
		}
	});
}

#endif
