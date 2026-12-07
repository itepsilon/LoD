#include "VFX/BattleVfxCuePlanner.h"
#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleVfxCuePlannerSpec, "Ascendant.Game.VFX.Planner", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleVfxCuePlannerSpec)

void FBattleVfxCuePlannerSpec::Define()
{
	using namespace AscendantTestFixtures;

	It(TEXT("plans Perfect and Good bursts with attacker-to-target orientation and 1x35 vs 1x0 scale"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(MakeOneVsOne(42));
		(void)Sim.ConsumeEvents();

		TArray<FBattleVfxCombatantAnchor> Anchors;
		Anchors.Add(FBattleVfxCombatantAnchor{ FVector(-300.0, 0.0, 0.0), FVector(-300.0, 0.0, 135.0), FLinearColor(0.8f, 0.2f, 0.2f) });
		Anchors.Add(FBattleVfxCombatantAnchor{ FVector(300.0, 0.0, 0.0), FVector(300.0, 0.0, 135.0), FLinearColor(0.3f, 0.5f, 0.3f) });

		FBattleVfxCuePlanner Planner;
		Planner.Reset(2);

		TArray<FBattleVfxSpawnRequest> Bursts;
		TArray<FBattleAuraChange> AuraChanges;

		FBattleEvent PerfectBeat;
		PerfectBeat.Type = EBattleEventType::BeatJudged;
		PerfectBeat.Source = 0;
		PerfectBeat.Target = 1;
		PerfectBeat.BeatResult = EBeatResult::Perfect;
		Planner.PlanForEvent(PerfectBeat, Sim, Anchors, Bursts, AuraChanges);

		if (TestEqual(TEXT("Perfect beat spawns one burst"), Bursts.Num(), 1))
		{
			TestEqual(TEXT("Cue is PerfectHit"), Bursts[0].Cue, EBattleVfxCue::PerfectHit);
			TestTrue(TEXT("Spawned at target focus"), Bursts[0].Location.Equals(Anchors[1].FocusLocation, 1e-3));
			TestNearlyEqual(TEXT("Oriented +X from hero to enemy"), static_cast<float>(Bursts[0].Rotation.Yaw), 0.0f, 1e-2f);
			TestNearlyEqual(TEXT("Perfect scale is 1x35"), Bursts[0].Scale, 1.35f, 1e-4f);
			TestEqual(TEXT("TargetCombatant is enemy 1"), Bursts[0].TargetCombatant, 1);
			TestTrue(TEXT("Allows HitVfxOverride"), Bursts[0].bAllowHitVfxOverride);
		}

		Bursts.Reset();
		FBattleEvent GoodBeat = PerfectBeat;
		GoodBeat.BeatResult = EBeatResult::Good;
		Planner.PlanForEvent(GoodBeat, Sim, Anchors, Bursts, AuraChanges);
		if (TestEqual(TEXT("Good beat spawns one burst"), Bursts.Num(), 1))
		{
			TestEqual(TEXT("Cue is GoodHit"), Bursts[0].Cue, EBattleVfxCue::GoodHit);
			TestNearlyEqual(TEXT("Good scale is 1x0"), Bursts[0].Scale, 1.0f, 1e-4f);
		}

		// DialJudged hit spawns GoodHit (scale 1.0, override allowed); miss spawns nothing
		Bursts.Reset();
		FBattleEvent DialHitEvt;
		DialHitEvt.Type = EBattleEventType::DialJudged;
		DialHitEvt.Source = 0;
		DialHitEvt.Target = 1;
		DialHitEvt.bFlag = true;
		Planner.PlanForEvent(DialHitEvt, Sim, Anchors, Bursts, AuraChanges);
		if (TestEqual(TEXT("DialJudged hit spawns one burst"), Bursts.Num(), 1))
		{
			TestEqual(TEXT("DialJudged cue is GoodHit"), Bursts[0].Cue, EBattleVfxCue::GoodHit);
			TestNearlyEqual(TEXT("DialJudged scale is 1x0"), Bursts[0].Scale, 1.0f, 1e-4f);
			TestTrue(TEXT("DialJudged allows HitVfxOverride"), Bursts[0].bAllowHitVfxOverride);
		}

		Bursts.Reset();
		FBattleEvent DialMissEvt = DialHitEvt;
		DialMissEvt.bFlag = false;
		Planner.PlanForEvent(DialMissEvt, Sim, Anchors, Bursts, AuraChanges);
		TestEqual(TEXT("DialJudged miss spawns nothing"), Bursts.Num(), 0);

		// Healed spawns HealShimmer at target focus
		Bursts.Reset();
		FBattleEvent HealEvt;
		HealEvt.Type = EBattleEventType::Healed;
		HealEvt.Source = 0;
		HealEvt.Target = 0;
		HealEvt.Amount = 30;
		Planner.PlanForEvent(HealEvt, Sim, Anchors, Bursts, AuraChanges);
		if (TestEqual(TEXT("Healed spawns one burst"), Bursts.Num(), 1))
		{
			TestEqual(TEXT("Healed cue is HealShimmer"), Bursts[0].Cue, EBattleVfxCue::HealShimmer);
			TestTrue(TEXT("HealShimmer at target focus"), Bursts[0].Location.Equals(Anchors[0].FocusLocation, 1e-3));
		}
	});

	It(TEXT("plans CounterFlash and selects HeavyHit at 20 percent MaxHP threshold on enemy damage"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(MakeOneVsOne(42)); // Hero 0 MaxHP = 300, Enemy 1 MaxHP = 120
		(void)Sim.ConsumeEvents();

		TArray<FBattleVfxCombatantAnchor> Anchors;
		Anchors.Add(FBattleVfxCombatantAnchor{ FVector(-300.0, 0.0, 0.0), FVector(-300.0, 0.0, 135.0), FLinearColor::Red });
		Anchors.Add(FBattleVfxCombatantAnchor{ FVector(300.0, 0.0, 0.0), FVector(300.0, 0.0, 135.0), FLinearColor::Blue });

		FBattleVfxCuePlanner Planner;
		Planner.Reset(2);

		TArray<FBattleVfxSpawnRequest> Bursts;
		TArray<FBattleAuraChange> AuraChanges;

		// Scheduled counter flashes at enemy focus
		FBattleEvent Scheduled;
		Scheduled.Type = EBattleEventType::CounterBeatScheduled;
		Scheduled.Source = 1;
		Scheduled.Target = 0;
		Scheduled.Index = 2;
		Planner.PlanForEvent(Scheduled, Sim, Anchors, Bursts, AuraChanges);
		if (TestEqual(TEXT("CounterBeatScheduled spawns CounterFlash"), Bursts.Num(), 1))
		{
			TestEqual(TEXT("Cue CounterFlash"), Bursts[0].Cue, EBattleVfxCue::CounterFlash);
			TestNearlyEqual(TEXT("CounterFlash scale 1x2"), Bursts[0].Scale, 1.2f, 1e-4f);
			TestTrue(TEXT("At enemy focus"), Bursts[0].Location.Equals(Anchors[1].FocusLocation, 1e-3));
		}

		// Missed counter beat primes retaliation CounterFlash + EnemyHit/HeavyHit
		Bursts.Reset();
		FBattleEvent MissedCounter;
		MissedCounter.Type = EBattleEventType::BeatJudged;
		MissedCounter.Source = 0;
		MissedCounter.Target = 1;
		MissedCounter.BeatResult = EBeatResult::Miss;
		MissedCounter.bFlag = true;
		Planner.PlanForEvent(MissedCounter, Sim, Anchors, Bursts, AuraChanges);
		TestEqual(TEXT("Miss alone spawns no burst"), Bursts.Num(), 0);

		FBattleEvent LightCounterHit;
		LightCounterHit.Type = EBattleEventType::DamageDealt;
		LightCounterHit.Source = 1;
		LightCounterHit.Target = 0;
		LightCounterHit.Amount = 59; // < 20% of 300 -> EnemyHit
		Planner.PlanForEvent(LightCounterHit, Sim, Anchors, Bursts, AuraChanges);
		if (TestEqual(TEXT("Missed counter retaliation spawns CounterFlash and EnemyHit"), Bursts.Num(), 2))
		{
			TestEqual(TEXT("First burst CounterFlash"), Bursts[0].Cue, EBattleVfxCue::CounterFlash);
			TestEqual(TEXT("Second burst EnemyHit"), Bursts[1].Cue, EBattleVfxCue::EnemyHit);
			TestNearlyEqual(TEXT("EnemyHit scale 0x95"), Bursts[1].Scale, 0.95f, 1e-4f);
		}

		// 60 damage == 20% of 300 MaxHP -> HeavyHit (1.3x)
		Bursts.Reset();
		FBattleEvent HeavyEnemyHit = LightCounterHit;
		HeavyEnemyHit.Amount = 60;
		Planner.PlanForEvent(HeavyEnemyHit, Sim, Anchors, Bursts, AuraChanges);
		if (TestEqual(TEXT("Normal heavy enemy hit spawns one burst"), Bursts.Num(), 1))
		{
			TestEqual(TEXT("HeavyHit at >= 20 percent MaxHP"), Bursts[0].Cue, EBattleVfxCue::HeavyHit);
			TestNearlyEqual(TEXT("HeavyHit scale 1x3"), Bursts[0].Scale, 1.3f, 1e-4f);
		}
	});

	It(TEXT("tracks persistent aura transitions across Ascended EnemyBuffed Defended TurnStarted and CombatantDefeated"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(MakeOneVsOne(42));
		(void)Sim.ConsumeEvents();

		TArray<FBattleVfxCombatantAnchor> Anchors;
		Anchors.Add(FBattleVfxCombatantAnchor{ FVector(-300.0, 0.0, 0.0), FVector(-300.0, 0.0, 135.0), FLinearColor::Red });
		Anchors.Add(FBattleVfxCombatantAnchor{ FVector(300.0, 0.0, 0.0), FVector(300.0, 0.0, 135.0), FLinearColor::Blue });

		FBattleVfxCuePlanner Planner;
		Planner.Reset(2);

		TArray<FBattleVfxSpawnRequest> Bursts;
		TArray<FBattleAuraChange> AuraChanges;

		// Defend activates DefendAura; hero's next TurnStarted clears it
		FBattleEvent DefendEvt;
		DefendEvt.Type = EBattleEventType::Defended;
		DefendEvt.Source = 0;
		Planner.PlanForEvent(DefendEvt, Sim, Anchors, Bursts, AuraChanges);
		TestTrue(TEXT("DefendAura active on hero"), Planner.IsAuraActive(0, EBattleVfxCue::DefendAura));
		TestEqual(TEXT("One aura activation emitted"), AuraChanges.Num(), 1);

		AuraChanges.Reset();
		FBattleEvent HeroTurnEvt;
		HeroTurnEvt.Type = EBattleEventType::TurnStarted;
		HeroTurnEvt.Source = 0;
		Planner.PlanForEvent(HeroTurnEvt, Sim, Anchors, Bursts, AuraChanges);
		TestFalse(TEXT("DefendAura cleared on hero next TurnStarted"), Planner.IsAuraActive(0, EBattleVfxCue::DefendAura));
		TestEqual(TEXT("One aura deactivation emitted"), AuraChanges.Num(), 1);

		// Ascend spawns AscendExplosion (1.5x) + activates AscensionAura; AscensionEnded clears it
		Bursts.Reset();
		AuraChanges.Reset();
		FBattleEvent AscendEvt;
		AscendEvt.Type = EBattleEventType::Ascended;
		AscendEvt.Source = 0;
		Planner.PlanForEvent(AscendEvt, Sim, Anchors, Bursts, AuraChanges);
		if (TestEqual(TEXT("Ascend spawns AscendExplosion"), Bursts.Num(), 1))
		{
			TestEqual(TEXT("AscendExplosion cue"), Bursts[0].Cue, EBattleVfxCue::AscendExplosion);
			TestNearlyEqual(TEXT("AscendExplosion scale 1x5"), Bursts[0].Scale, 1.5f, 1e-4f);
		}
		TestTrue(TEXT("AscensionAura active"), Planner.IsAuraActive(0, EBattleVfxCue::AscensionAura));

		AuraChanges.Reset();
		FBattleEvent AscendEndEvt;
		AscendEndEvt.Type = EBattleEventType::AscensionEnded;
		AscendEndEvt.Source = 0;
		Planner.PlanForEvent(AscendEndEvt, Sim, Anchors, Bursts, AuraChanges);
		TestFalse(TEXT("AscensionAura cleared on AscensionEnded"), Planner.IsAuraActive(0, EBattleVfxCue::AscensionAura));
		if (TestEqual(TEXT("AscensionEnded emits 1 deactivation change"), AuraChanges.Num(), 1))
		{
			TestEqual(TEXT("Deactivated aura is AscensionAura"), AuraChanges[0].AuraCue, EBattleVfxCue::AscensionAura);
			TestFalse(TEXT("AscensionEnded aura change is inactive"), AuraChanges[0].bActive);
		}

		// EnemyBuffed activates EnemyBuffAura once, EnemyBuffEnded clears it, and CombatantDefeated clears all auras + spawns DefeatBurst
		Bursts.Reset();
		AuraChanges.Reset();
		FBattleEvent BuffEvt;
		BuffEvt.Type = EBattleEventType::EnemyBuffed;
		BuffEvt.Source = 1;
		Planner.PlanForEvent(BuffEvt, Sim, Anchors, Bursts, AuraChanges);
		TestTrue(TEXT("EnemyBuffAura active on enemy"), Planner.IsAuraActive(1, EBattleVfxCue::EnemyBuffAura));
		TestEqual(TEXT("First buff emits 1 aura change"), AuraChanges.Num(), 1);

		AuraChanges.Reset();
		Planner.PlanForEvent(BuffEvt, Sim, Anchors, Bursts, AuraChanges);
		TestEqual(TEXT("Re-buff while active emits 0 duplicate changes"), AuraChanges.Num(), 0);

		AuraChanges.Reset();
		FBattleEvent BuffEndEvt;
		BuffEndEvt.Type = EBattleEventType::EnemyBuffEnded;
		BuffEndEvt.Source = 1;
		Planner.PlanForEvent(BuffEndEvt, Sim, Anchors, Bursts, AuraChanges);
		TestFalse(TEXT("EnemyBuffAura cleared on EnemyBuffEnded"), Planner.IsAuraActive(1, EBattleVfxCue::EnemyBuffAura));
		if (TestEqual(TEXT("EnemyBuffEnded emits 1 deactivation change"), AuraChanges.Num(), 1))
		{
			TestEqual(TEXT("Deactivated aura is EnemyBuffAura"), AuraChanges[0].AuraCue, EBattleVfxCue::EnemyBuffAura);
			TestFalse(TEXT("EnemyBuffEnded aura change is inactive"), AuraChanges[0].bActive);
		}

		// Re-apply EnemyBuffAura before defeat to verify CombatantDefeated clears active auras
		AuraChanges.Reset();
		Planner.PlanForEvent(BuffEvt, Sim, Anchors, Bursts, AuraChanges);
		TestTrue(TEXT("EnemyBuffAura re-activated before defeat"), Planner.IsAuraActive(1, EBattleVfxCue::EnemyBuffAura));

		Bursts.Reset();
		AuraChanges.Reset();
		FBattleEvent DefeatEvt;
		DefeatEvt.Type = EBattleEventType::CombatantDefeated;
		DefeatEvt.Source = 0;
		DefeatEvt.Target = 1;
		Planner.PlanForEvent(DefeatEvt, Sim, Anchors, Bursts, AuraChanges);
		if (TestEqual(TEXT("CombatantDefeated spawns DefeatBurst"), Bursts.Num(), 1))
		{
			TestEqual(TEXT("DefeatBurst cue"), Bursts[0].Cue, EBattleVfxCue::DefeatBurst);
		}
		TestFalse(TEXT("EnemyBuffAura cleared on defeat"), Planner.IsAuraActive(1, EBattleVfxCue::EnemyBuffAura));
		TestEqual(TEXT("Defeat emitted deactivation for active EnemyBuffAura"), AuraChanges.Num(), 1);
	});
}

#endif
