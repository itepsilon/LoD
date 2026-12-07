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

	It(TEXT("plans element-tinted SpellCast bursts for single and AoE spells and Ember GoodHit on StatusTicked"), [this]()
	{
		FBattleSetup Setup = MakeThreeVsThree(7);
		Setup.Combatants[0].Stats.MaxMP = 100;
		Setup.Combatants[0].Spells = {
			FBattleSpellSpec{ TEXT("CinderFlare"), EBattleElement::Ember, EBattleSpellTarget::SingleEnemy, 20, 1.6f, 0, EBattleStatus::Burn, 2 },
			FBattleSpellSpec{ TEXT("GaleTempest"), EBattleElement::Gale, EBattleSpellTarget::AllEnemies, 35, 1.2f, 0, EBattleStatus::None, 2 },
			FBattleSpellSpec{ TEXT("AstralMending"), EBattleElement::Astral, EBattleSpellTarget::SingleAlly, 15, 0.0f, 80, EBattleStatus::None, 2 },
			FBattleSpellSpec{ TEXT("StoneBulwark"), EBattleElement::Stone, EBattleSpellTarget::AllAllies, 30, 0.0f, 0, EBattleStatus::Barrier, 2 }
		};

		FBattleSimulation Sim;
		TestEqual(TEXT("Start ok"), Sim.Start(Setup), ECommandResult::Ok);
		(void)Sim.ConsumeEvents();

		TArray<FBattleVfxCombatantAnchor> Anchors;
		for (int32 Idx = 0; Idx < 6; ++Idx)
		{
			const double X = (Idx < 3) ? -300.0 : 300.0;
			const double Y = static_cast<double>((Idx % 3) - 1) * 180.0;
			Anchors.Add(FBattleVfxCombatantAnchor{ FVector(X, Y, 0.0), FVector(X, Y, 135.0), FLinearColor::White });
		}

		// Verify ColorForElement returns expected element colors
		const FLinearColor EmberColor = FBattleVfxCuePlanner::ColorForElement(EBattleElement::Ember);
		const FLinearColor GaleColor = FBattleVfxCuePlanner::ColorForElement(EBattleElement::Gale);
		const FLinearColor StoneColor = FBattleVfxCuePlanner::ColorForElement(EBattleElement::Stone);
		const FLinearColor AstralColor = FBattleVfxCuePlanner::ColorForElement(EBattleElement::Astral);
		const FLinearColor EclipseColor = FBattleVfxCuePlanner::ColorForElement(EBattleElement::Eclipse);
		TestTrue(TEXT("Ember tint matches spec"), EmberColor.Equals(FLinearColor(1.0f, 0.36f, 0.12f), 1e-3f));
		TestTrue(TEXT("Gale tint matches spec"), GaleColor.Equals(FLinearColor(0.26f, 0.92f, 0.76f), 1e-3f));
		TestTrue(TEXT("Stone tint matches spec"), StoneColor.Equals(FLinearColor(0.92f, 0.68f, 0.24f), 1e-3f));
		TestTrue(TEXT("Astral tint matches spec"), AstralColor.Equals(FLinearColor(1.0f, 0.90f, 0.42f), 1e-3f));
		TestTrue(TEXT("Eclipse tint matches spec"), EclipseColor.Equals(FLinearColor(0.62f, 0.28f, 0.98f), 1e-3f));

		FBattleVfxCuePlanner Planner;
		Planner.Reset(6);
		TArray<FBattleVfxSpawnRequest> Bursts;
		TArray<FBattleAuraChange> AuraChanges;

		// SingleEnemy SpellCast -> 1 Ember-tinted HeavyHit (scale 1.25) at enemy 4
		FBattleEvent SingleOffense;
		SingleOffense.Type = EBattleEventType::SpellCast;
		SingleOffense.Source = 0;
		SingleOffense.Target = 4;
		SingleOffense.Index = 0;
		SingleOffense.Element = EBattleElement::Ember;
		Planner.PlanForEvent(SingleOffense, Sim, Anchors, Bursts, AuraChanges);
		if (TestEqual(TEXT("SingleEnemy SpellCast spawns 1 burst"), Bursts.Num(), 1))
		{
			TestEqual(TEXT("Cue is HeavyHit"), Bursts[0].Cue, EBattleVfxCue::HeavyHit);
			TestNearlyEqual(TEXT("Scale is 1x25"), Bursts[0].Scale, 1.25f, 1e-4f);
			TestTrue(TEXT("Location at enemy 4 focus"), Bursts[0].Location.Equals(Anchors[4].FocusLocation, 1e-3));
			TestTrue(TEXT("Tint is Ember"), Bursts[0].Tint.Equals(EmberColor, 1e-3f));
			TestEqual(TEXT("TargetCombatant is 4"), Bursts[0].TargetCombatant, 4);
		}

		// AllEnemies SpellCast -> 3 Gale-tinted HeavyHit bursts (one per living enemy 3,4,5)
		Bursts.Reset();
		FBattleEvent AoEOffense;
		AoEOffense.Type = EBattleEventType::SpellCast;
		AoEOffense.Source = 0;
		AoEOffense.Target = INDEX_NONE;
		AoEOffense.Index = 1;
		AoEOffense.Element = EBattleElement::Gale;
		Planner.PlanForEvent(AoEOffense, Sim, Anchors, Bursts, AuraChanges);
		if (TestEqual(TEXT("AllEnemies SpellCast spawns 3 bursts"), Bursts.Num(), 3))
		{
			for (int32 Idx = 0; Idx < 3; ++Idx)
			{
				TestEqual(TEXT("AoE cue is HeavyHit"), Bursts[Idx].Cue, EBattleVfxCue::HeavyHit);
				TestNearlyEqual(TEXT("AoE scale is 1x25"), Bursts[Idx].Scale, 1.25f, 1e-4f);
				TestTrue(TEXT("AoE tint is Gale"), Bursts[Idx].Tint.Equals(GaleColor, 1e-3f));
				TestEqual(TEXT("AoE target matches enemy"), Bursts[Idx].TargetCombatant, 3 + Idx);
				TestTrue(TEXT("AoE location matches enemy focus"), Bursts[Idx].Location.Equals(Anchors[3 + Idx].FocusLocation, 1e-3));
			}
		}

		// SingleAlly SpellCast -> 1 Astral-tinted HealShimmer at ally 1
		Bursts.Reset();
		FBattleEvent SingleAlly;
		SingleAlly.Type = EBattleEventType::SpellCast;
		SingleAlly.Source = 0;
		SingleAlly.Target = 1;
		SingleAlly.Index = 2;
		SingleAlly.Element = EBattleElement::Astral;
		Planner.PlanForEvent(SingleAlly, Sim, Anchors, Bursts, AuraChanges);
		if (TestEqual(TEXT("SingleAlly SpellCast spawns 1 burst"), Bursts.Num(), 1))
		{
			TestEqual(TEXT("Ally cue is HealShimmer"), Bursts[0].Cue, EBattleVfxCue::HealShimmer);
			TestTrue(TEXT("Ally tint is Astral"), Bursts[0].Tint.Equals(AstralColor, 1e-3f));
			TestTrue(TEXT("Ally location at ally 1 focus"), Bursts[0].Location.Equals(Anchors[1].FocusLocation, 1e-3));
			TestEqual(TEXT("Ally TargetCombatant is 1"), Bursts[0].TargetCombatant, 1);
		}

		// AllAllies SpellCast -> 3 Stone-tinted HealShimmer bursts (one per living ally 0,1,2)
		Bursts.Reset();
		FBattleEvent AoEAlly;
		AoEAlly.Type = EBattleEventType::SpellCast;
		AoEAlly.Source = 0;
		AoEAlly.Target = INDEX_NONE;
		AoEAlly.Index = 3;
		AoEAlly.Element = EBattleElement::Stone;
		Planner.PlanForEvent(AoEAlly, Sim, Anchors, Bursts, AuraChanges);
		if (TestEqual(TEXT("AllAllies SpellCast spawns 3 bursts"), Bursts.Num(), 3))
		{
			for (int32 Idx = 0; Idx < 3; ++Idx)
			{
				TestEqual(TEXT("AoE ally cue is HealShimmer"), Bursts[Idx].Cue, EBattleVfxCue::HealShimmer);
				TestTrue(TEXT("AoE ally tint is Stone"), Bursts[Idx].Tint.Equals(StoneColor, 1e-3f));
				TestEqual(TEXT("AoE ally target matches hero"), Bursts[Idx].TargetCombatant, Idx);
			}
		}

		// StatusTicked -> Ember-tinted GoodHit (scale 0.85) at target focus
		Bursts.Reset();
		FBattleEvent TickEvt;
		TickEvt.Type = EBattleEventType::StatusTicked;
		TickEvt.Source = 3;
		TickEvt.Target = 3;
		TickEvt.Index = static_cast<int32>(EBattleStatus::Burn);
		TickEvt.Amount = 15;
		TickEvt.Element = EBattleElement::Ember;
		Planner.PlanForEvent(TickEvt, Sim, Anchors, Bursts, AuraChanges);
		if (TestEqual(TEXT("StatusTicked spawns 1 burst"), Bursts.Num(), 1))
		{
			TestEqual(TEXT("StatusTicked cue is GoodHit"), Bursts[0].Cue, EBattleVfxCue::GoodHit);
			TestNearlyEqual(TEXT("StatusTicked scale is 0x85"), Bursts[0].Scale, 0.85f, 1e-4f);
			TestTrue(TEXT("StatusTicked tint is Ember"), Bursts[0].Tint.Equals(EmberColor, 1e-3f));
			TestTrue(TEXT("StatusTicked location at target focus"), Bursts[0].Location.Equals(Anchors[3].FocusLocation, 1e-3));
		}

		// Self-inflicted Burn DamageDealt on an enemy emits 0 VFX bursts (StatusTicked already spawned Ember GoodHit)
		Bursts.Reset();
		FBattleEvent SelfBurnDamage;
		SelfBurnDamage.Type = EBattleEventType::DamageDealt;
		SelfBurnDamage.Source = 3;
		SelfBurnDamage.Target = 3;
		SelfBurnDamage.Amount = 15;
		SelfBurnDamage.Element = EBattleElement::Ember;
		Planner.PlanForEvent(SelfBurnDamage, Sim, Anchors, Bursts, AuraChanges);
		TestEqual(TEXT("Self-inflicted enemy DamageDealt spawns no VFX burst"), Bursts.Num(), 0);
	});

	It(TEXT("emits AoE SpellCast bursts for targets killed by the cast and skips them on subsequent casts after defeat"), [this]()
	{
		FBattleSetup Setup = MakeThreeVsThree(7);
		Setup.Combatants[0].Stats.MaxHP = 500;
		Setup.Combatants[0].Stats.Speed = 60;
		Setup.Combatants[0].Stats.Attack = 200;
		Setup.Combatants[0].Stats.MaxMP = 100;
		Setup.Combatants[0].InitialMP = 100;
		Setup.Combatants[0].InitialSpirit = BattleRules::MaxSpirit;
		Setup.Combatants[0].Spells = {
			FBattleSpellSpec{ TEXT("GaleTempest"), EBattleElement::Gale, EBattleSpellTarget::AllEnemies, 30, 1.5f, 0, EBattleStatus::None, 2 }
		};
		Setup.Combatants[1].Stats.MaxHP = 500;
		Setup.Combatants[1].Stats.Speed = 10;
		Setup.Combatants[2].Stats.MaxHP = 500;
		Setup.Combatants[2].Stats.Speed = 10;

		// Enemies 3 and 4 die on first AoE cast; enemy 5 survives first cast and dies on second (battle-winning) AoE cast.
		Setup.Combatants[3].Stats.MaxHP = 50;
		Setup.Combatants[3].Stats.Speed = 1;
		Setup.Combatants[4].Stats.MaxHP = 50;
		Setup.Combatants[4].Stats.Speed = 1;
		Setup.Combatants[5].Stats.MaxHP = 600;
		Setup.Combatants[5].Stats.Speed = 1;

		FBattleSimulation Sim;
		TestEqual(TEXT("Start ok"), Sim.Start(Setup), ECommandResult::Ok);

		TArray<FBattleVfxCombatantAnchor> Anchors;
		for (int32 Idx = 0; Idx < 6; ++Idx)
		{
			const double X = (Idx < 3) ? -300.0 : 300.0;
			const double Y = static_cast<double>((Idx % 3) - 1) * 180.0;
			Anchors.Add(FBattleVfxCombatantAnchor{ FVector(X, Y, 0.0), FVector(X, Y, 135.0), FLinearColor::White });
		}

		FBattleVfxCuePlanner Planner;
		TArray<FBattleVfxSpawnRequest> Bursts;
		TArray<FBattleAuraChange> AuraChanges;

		auto ReplayEvents = [&](const TArray<FBattleEvent>& Events)
		{
			for (const FBattleEvent& Evt : Events)
			{
				Planner.PlanForEvent(Evt, Sim, Anchors, Bursts, AuraChanges);
			}
		};

		// Process BattleStarted and initial TurnStarted.
		ReplayEvents(Sim.ConsumeEvents());

		// Hero 0 ascends, then advance turns until Hero 0 is active again.
		TestEqual(TEXT("Hero 0 ascends"), Sim.Ascend(), ECommandResult::Ok);
		ReplayEvents(Sim.ConsumeEvents());
		while (Sim.GetActiveCombatant() != 0 && !Sim.IsOver())
		{
			TestEqual(TEXT("Ally defends"), Sim.Defend(), ECommandResult::Ok);
			ReplayEvents(Sim.ConsumeEvents());
		}
		TestEqual(TEXT("Hero 0 active"), Sim.GetActiveCombatant(), 0);
		TestTrue(TEXT("Hero 0 Ascended"), Sim.GetCombatant(0).IsAscended());

		// First lethal AoE cast kills enemies 3 and 4 immediately in Sim, leaving enemy 5 alive.
		TestEqual(TEXT("First AoE CastSpell ok"), Sim.CastSpell(0), ECommandResult::Ok);
		const TArray<FBattleEvent> FirstCastEvents = Sim.ConsumeEvents();
		TestFalse(TEXT("Enemy 3 dead post-resolution in Sim"), Sim.GetCombatant(3).IsAlive());
		TestFalse(TEXT("Enemy 4 dead post-resolution in Sim"), Sim.GetCombatant(4).IsAlive());
		TestTrue(TEXT("Enemy 5 alive post-resolution in Sim"), Sim.GetCombatant(5).IsAlive());

		const FLinearColor GaleColor = FBattleVfxCuePlanner::ColorForElement(EBattleElement::Gale);
		bool bSawFirstSpellCast = false;
		for (const FBattleEvent& Evt : FirstCastEvents)
		{
			Bursts.Reset();
			Planner.PlanForEvent(Evt, Sim, Anchors, Bursts, AuraChanges);
			if (Evt.Type == EBattleEventType::SpellCast)
			{
				bSawFirstSpellCast = true;
				if (TestEqual(TEXT("First lethal AoE SpellCast spawns bursts on all 3 enemies"), Bursts.Num(), 3))
				{
					for (int32 Idx = 0; Idx < 3; ++Idx)
					{
						TestEqual(TEXT("First AoE cue is HeavyHit"), Bursts[Idx].Cue, EBattleVfxCue::HeavyHit);
						TestTrue(TEXT("First AoE tint is Gale"), Bursts[Idx].Tint.Equals(GaleColor, 1e-3f));
						TestEqual(TEXT("First AoE hits enemy 3..5"), Bursts[Idx].TargetCombatant, 3 + Idx);
					}
				}
			}
		}
		TestTrue(TEXT("Processed first SpellCast event"), bSawFirstSpellCast);

		// Advance until Hero 0 acts again; enemies 3 and 4 have now been marked defeated in presentation.
		while (Sim.GetActiveCombatant() != 0 && !Sim.IsOver())
		{
			TestEqual(TEXT("Ally defends before second AoE"), Sim.Defend(), ECommandResult::Ok);
			ReplayEvents(Sim.ConsumeEvents());
		}
		TestEqual(TEXT("Hero 0 active for second cast"), Sim.GetActiveCombatant(), 0);
		TestTrue(TEXT("Hero 0 still Ascended"), Sim.GetCombatant(0).IsAscended());

		// Second AoE cast kills the remaining enemy 5 (battle-winning Victory).
		TestEqual(TEXT("Second AoE CastSpell ok"), Sim.CastSpell(0), ECommandResult::Ok);
		const TArray<FBattleEvent> SecondCastEvents = Sim.ConsumeEvents();
		TestFalse(TEXT("Enemy 5 now dead post-resolution in Sim"), Sim.GetCombatant(5).IsAlive());
		TestTrue(TEXT("Battle won on second AoE"), Sim.IsOver());

		bool bSawSecondSpellCast = false;
		for (const FBattleEvent& Evt : SecondCastEvents)
		{
			Bursts.Reset();
			Planner.PlanForEvent(Evt, Sim, Anchors, Bursts, AuraChanges);
			if (Evt.Type == EBattleEventType::SpellCast)
			{
				bSawSecondSpellCast = true;
				if (TestEqual(TEXT("Second AoE SpellCast skips defeated enemies 3 and 4 and hits only enemy 5"), Bursts.Num(), 1))
				{
					TestEqual(TEXT("Second AoE cue is HeavyHit"), Bursts[0].Cue, EBattleVfxCue::HeavyHit);
					TestTrue(TEXT("Second AoE tint is Gale"), Bursts[0].Tint.Equals(GaleColor, 1e-3f));
					TestEqual(TEXT("Second AoE targets only enemy 5"), Bursts[0].TargetCombatant, 5);
				}
			}
		}
		TestTrue(TEXT("Processed second SpellCast event"), bSawSecondSpellCast);
	});

	It(TEXT("plans ShieldAuraTint GoodHit burst for StatusResisted"), [this]()
	{
		FBattleSimulation Sim;
		Sim.Start(MakeOneVsOne(42));
		(void)Sim.ConsumeEvents();

		TArray<FBattleVfxCombatantAnchor> Anchors;
		Anchors.Add(FBattleVfxCombatantAnchor{ FVector(-300.0, 0.0, 0.0), FVector(-300.0, 0.0, 135.0), FLinearColor::Red });
		Anchors.Add(FBattleVfxCombatantAnchor{ FVector(300.0, 0.0, 0.0), FVector(300.0, 0.0, 135.0), FLinearColor::Blue });

		FBattleVfxCuePlanner Planner;
		Planner.Reset(2);

		FBattleEvent Evt;
		Evt.Type = EBattleEventType::StatusResisted;
		Evt.Source = 1;
		Evt.Target = 0;
		Evt.Index = static_cast<int32>(EBattleStatus::Burn);

		TArray<FBattleVfxSpawnRequest> Bursts;
		TArray<FBattleAuraChange> AuraChanges;
		Planner.PlanForEvent(Evt, Sim, Anchors, Bursts, AuraChanges);
		if (TestEqual(TEXT("StatusResisted emits one VFX burst"), Bursts.Num(), 1))
		{
			TestEqual(TEXT("StatusResisted uses GoodHit cue"), Bursts[0].Cue, EBattleVfxCue::GoodHit);
			TestTrue(TEXT("StatusResisted uses ShieldAuraTint"), Bursts[0].Tint.Equals(FLinearColor(0.35f, 0.68f, 0.98f), 1e-3f));
			TestNearlyEqual(TEXT("StatusResisted scale 0x90"), Bursts[0].Scale, 0.90f, 1e-4f);
			TestTrue(TEXT("StatusResisted spawns at target focus"), Bursts[0].Location.Equals(Anchors[0].FocusLocation, 1e-3));
			TestEqual(TEXT("StatusResisted target is 0"), Bursts[0].TargetCombatant, 0);
		}
	});

	It(TEXT("plans phase burst windup aura and party-wide judgment hits using PresentedAlive"), [this]()
	{
		// Build a 3-hero vs 1-boss encounter where Sovereign Judgment kills Hero 0 synchronously while Heroes 1 and 2 survive.
		FBattleSetup Setup = MakeThreeVsThree(7);
		Setup.Combatants.SetNum(4); // 3 party heroes (0, 1, 2) + 1 boss (3)
		Setup.Combatants[0].Stats.MaxHP = 15;
		Setup.Combatants[0].Stats.Defense = 0;
		Setup.Combatants[0].Stats.Speed = 20;
		Setup.Combatants[1].Stats.MaxHP = 900;
		Setup.Combatants[1].Stats.Defense = 10;
		Setup.Combatants[1].Stats.Speed = 19;
		Setup.Combatants[2].Stats.MaxHP = 900;
		Setup.Combatants[2].Stats.Defense = 10;
		Setup.Combatants[2].Stats.Speed = 18;

		FCombatantSetup& Boss = Setup.Combatants[3];
		Boss.Stats.MaxHP = 1000;
		Boss.Stats.Attack = 120;
		Boss.Stats.Defense = 10;
		Boss.Stats.Speed = 25;
		Boss.Element = EBattleElement::Astral;
		Boss.Behavior = { 0.0f, 0.0f, 0.0f, 0.0f };
		Boss.BossJudgment.DamageMultiplier = 1.5f;
		Boss.BossJudgment.CooldownTurns = 2;

		FBossPhaseSpec Phase1;
		Phase1.MaxHPPercentThreshold = 1.0f;
		Phase1.Element = EBattleElement::Ember;
		Phase1.Behavior = { 0.0f, 0.0f, 0.0f, 0.0f };
		Phase1.JudgmentWeight = 1.0f;

		FBossPhaseSpec Phase2;
		Phase2.MaxHPPercentThreshold = 0.5f;
		Phase2.Element = EBattleElement::Eclipse;
		Phase2.Behavior = { 0.0f, 0.0f, 0.0f, 0.0f };
		Phase2.JudgmentWeight = 1.0f;

		Boss.BossPhases = { Phase1, Phase2 };

		FBattleSimulation Sim;
		TestEqual(TEXT("Boss battle starts cleanly"), Sim.Start(Setup), ECommandResult::Ok);
		const TArray<FBattleEvent> StartEvents = Sim.ConsumeEvents();

		TArray<FBattleVfxCombatantAnchor> Anchors;
		Anchors.Add(FBattleVfxCombatantAnchor{ FVector(-300.0, -180.0, 0.0), FVector(-300.0, -180.0, 135.0), FLinearColor::White });
		Anchors.Add(FBattleVfxCombatantAnchor{ FVector(-300.0, 0.0, 0.0), FVector(-300.0, 0.0, 135.0), FLinearColor::White });
		Anchors.Add(FBattleVfxCombatantAnchor{ FVector(-300.0, 180.0, 0.0), FVector(-300.0, 180.0, 135.0), FLinearColor::White });
		Anchors.Add(FBattleVfxCombatantAnchor{ FVector(300.0, 0.0, 0.0), FVector(300.0, 0.0, 160.0), FLinearColor::White });

		FBattleVfxCuePlanner Planner;
		TArray<FBattleVfxSpawnRequest> Bursts;
		TArray<FBattleAuraChange> AuraChanges;

		// Replay BattleStarted + initial boss turn (windup).
		bool bSawInitialWindup = false;
		for (const FBattleEvent& Evt : StartEvents)
		{
			Bursts.Reset();
			AuraChanges.Reset();
			Planner.PlanForEvent(Evt, Sim, Anchors, Bursts, AuraChanges);
			if (Evt.Type == EBattleEventType::BossJudgmentWindup)
			{
				bSawInitialWindup = true;
				TestTrue(TEXT("Windup activates EnemyBuffAura on boss"), Planner.IsAuraActive(3, EBattleVfxCue::EnemyBuffAura));
				if (TestEqual(TEXT("Windup emits 1 aura change"), AuraChanges.Num(), 1))
				{
					TestEqual(TEXT("Windup aura is EnemyBuffAura"), AuraChanges[0].AuraCue, EBattleVfxCue::EnemyBuffAura);
					TestTrue(TEXT("Windup aura is active"), AuraChanges[0].bActive);
					TestTrue(TEXT("Windup aura tinted to Ember"), AuraChanges[0].Tint.Equals(FBattleVfxCuePlanner::ColorForElement(EBattleElement::Ember), 1e-3f));
				}
			}
		}
		TestTrue(TEXT("Observed BossJudgmentWindup during start events"), bSawInitialWindup);

		// Verify EnemyBuffEnded during an active windup does NOT prematurely clear the windup aura.
		AuraChanges.Reset();
		FBattleEvent BuffEvt;
		BuffEvt.Type = EBattleEventType::EnemyBuffed;
		BuffEvt.Source = 3;
		Planner.PlanForEvent(BuffEvt, Sim, Anchors, Bursts, AuraChanges);

		AuraChanges.Reset();
		FBattleEvent ReWindupEvt;
		ReWindupEvt.Type = EBattleEventType::BossJudgmentWindup;
		ReWindupEvt.Source = 3;
		ReWindupEvt.Element = EBattleElement::Ember;
		Planner.PlanForEvent(ReWindupEvt, Sim, Anchors, Bursts, AuraChanges);
		if (TestEqual(TEXT("Windup while EnemyBuffed still emits tint update"), AuraChanges.Num(), 1))
		{
			TestTrue(TEXT("Tint update keeps aura active"), AuraChanges[0].bActive);
			TestTrue(TEXT("Tint update uses Ember"), AuraChanges[0].Tint.Equals(FBattleVfxCuePlanner::ColorForElement(EBattleElement::Ember), 1e-3f));
		}

		AuraChanges.Reset();
		FBattleEvent BuffEndEvt;
		BuffEndEvt.Type = EBattleEventType::EnemyBuffEnded;
		BuffEndEvt.Source = 3;
		Planner.PlanForEvent(BuffEndEvt, Sim, Anchors, Bursts, AuraChanges);
		TestEqual(TEXT("EnemyBuffEnded during windup emits no aura detachment"), AuraChanges.Num(), 0);
		TestTrue(TEXT("Windup aura remains active after EnemyBuffEnded"), Planner.IsAuraActive(3, EBattleVfxCue::EnemyBuffAura));

		// BossPhaseShifted detaches windup aura and spawns AscendExplosion (1.25f) at boss focus tinted to Eclipse.
		Bursts.Reset();
		AuraChanges.Reset();
		FBattleEvent PhaseEvt;
		PhaseEvt.Type = EBattleEventType::BossPhaseShifted;
		PhaseEvt.Source = 3;
		PhaseEvt.Target = 3;
		PhaseEvt.Amount = 2;
		PhaseEvt.Index = 1;
		PhaseEvt.Element = EBattleElement::Eclipse;
		Planner.PlanForEvent(PhaseEvt, Sim, Anchors, Bursts, AuraChanges);
		TestFalse(TEXT("BossPhaseShifted clears EnemyBuffAura"), Planner.IsAuraActive(3, EBattleVfxCue::EnemyBuffAura));
		if (TestEqual(TEXT("BossPhaseShifted emits 1 aura deactivation"), AuraChanges.Num(), 1))
		{
			TestEqual(TEXT("Deactivated aura is EnemyBuffAura"), AuraChanges[0].AuraCue, EBattleVfxCue::EnemyBuffAura);
			TestFalse(TEXT("BossPhaseShifted aura change is inactive"), AuraChanges[0].bActive);
		}
		if (TestEqual(TEXT("BossPhaseShifted spawns AscendExplosion"), Bursts.Num(), 1))
		{
			TestEqual(TEXT("Phase burst cue is AscendExplosion"), Bursts[0].Cue, EBattleVfxCue::AscendExplosion);
			TestNearlyEqual(TEXT("Phase burst scale 1x25"), Bursts[0].Scale, 1.25f, 1e-4f);
			TestTrue(TEXT("Phase burst at boss focus"), Bursts[0].Location.Equals(Anchors[3].FocusLocation, 1e-3));
			TestTrue(TEXT("Phase burst tinted Eclipse"), Bursts[0].Tint.Equals(FBattleVfxCuePlanner::ColorForElement(EBattleElement::Eclipse), 1e-3f));
		}

		// Re-arm windup on planner to match Sim's live bJudgmentCharged state before heroes defend and trigger BossJudgmentUnleashed.
		AuraChanges.Reset();
		Planner.PlanForEvent(ReWindupEvt, Sim, Anchors, Bursts, AuraChanges);
		TestTrue(TEXT("Windup re-armed before unleash"), Planner.IsAuraActive(3, EBattleVfxCue::EnemyBuffAura));

		// Defend until boss unleashes Judgment, killing Hero 0 synchronously in Sim.
		TArray<FBattleEvent> UnleashEvents;
		int32 Guard = 0;
		bool bSawUnleash = false;
		while (!bSawUnleash && !Sim.IsOver() && Guard < 10)
		{
			TestEqual(TEXT("Hero defends"), Sim.Defend(), ECommandResult::Ok);
			const TArray<FBattleEvent> TurnEvents = Sim.ConsumeEvents();
			for (const FBattleEvent& Evt : TurnEvents)
			{
				if (Evt.Type == EBattleEventType::BossJudgmentUnleashed)
				{
					bSawUnleash = true;
					UnleashEvents = TurnEvents;
					break;
				}
			}
			if (!bSawUnleash)
			{
				for (const FBattleEvent& Evt : TurnEvents)
				{
					Planner.PlanForEvent(Evt, Sim, Anchors, Bursts, AuraChanges);
				}
			}
			++Guard;
		}
		TestTrue(TEXT("Boss unleashed Sovereign Judgment"), bSawUnleash);
		TestFalse(TEXT("Hero 0 is already dead in post-resolution Sim"), Sim.GetCombatant(0).IsAlive());

		// Replaying UnleashEvents must spawn HeavyHit (1.10f) on ALL 3 heroes (including Hero 0!) because PresentedAlive[0] is still true prior to CombatantDefeated.
		bool bVerifiedUnleash = false;
		for (const FBattleEvent& Evt : UnleashEvents)
		{
			Bursts.Reset();
			AuraChanges.Reset();
			Planner.PlanForEvent(Evt, Sim, Anchors, Bursts, AuraChanges);
			if (Evt.Type == EBattleEventType::BossJudgmentUnleashed)
			{
				bVerifiedUnleash = true;
				TestFalse(TEXT("BossJudgmentUnleashed clears EnemyBuffAura"), Planner.IsAuraActive(3, EBattleVfxCue::EnemyBuffAura));
				if (TestEqual(TEXT("BossJudgmentUnleashed hits all 3 presented-alive heroes"), Bursts.Num(), 3))
				{
					for (int32 HeroIdx = 0; HeroIdx < 3; ++HeroIdx)
					{
						TestEqual(TEXT("Judgment cue is HeavyHit"), Bursts[HeroIdx].Cue, EBattleVfxCue::HeavyHit);
						TestNearlyEqual(TEXT("Judgment scale 1x10"), Bursts[HeroIdx].Scale, 1.10f, 1e-4f);
						TestEqual(TEXT("Judgment targets living hero"), Bursts[HeroIdx].TargetCombatant, HeroIdx);
						TestTrue(TEXT("Judgment tint matches Ember"), Bursts[HeroIdx].Tint.Equals(FBattleVfxCuePlanner::ColorForElement(EBattleElement::Ember), 1e-3f));
					}
				}
			}
		}
		TestTrue(TEXT("Verified BossJudgmentUnleashed event"), bVerifiedUnleash);

		// Now that CombatantDefeated for Hero 0 has been replayed, a subsequent unleash skips Hero 0 (2 bursts only).
		Bursts.Reset();
		AuraChanges.Reset();
		FBattleEvent FollowupUnleash;
		FollowupUnleash.Type = EBattleEventType::BossJudgmentUnleashed;
		FollowupUnleash.Source = 3;
		FollowupUnleash.Target = INDEX_NONE;
		FollowupUnleash.Element = EBattleElement::Eclipse;
		Planner.PlanForEvent(FollowupUnleash, Sim, Anchors, Bursts, AuraChanges);
		TestEqual(TEXT("Subsequent Judgment skips presented-dead Hero 0"), Bursts.Num(), 2);

		// When EnemyBuffed is still active as windup ends, BossJudgmentUnleashed restores EnemyBuffTint rather than detaching.
		AuraChanges.Reset();
		Planner.PlanForEvent(BuffEvt, Sim, Anchors, Bursts, AuraChanges);
		AuraChanges.Reset();
		Planner.PlanForEvent(ReWindupEvt, Sim, Anchors, Bursts, AuraChanges);
		AuraChanges.Reset();
		Bursts.Reset();
		Planner.PlanForEvent(FollowupUnleash, Sim, Anchors, Bursts, AuraChanges);
		TestTrue(TEXT("EnemyBuffAura stays active when EnemyBuffed outlives windup"), Planner.IsAuraActive(3, EBattleVfxCue::EnemyBuffAura));
		if (TestEqual(TEXT("Windup end with active EnemyBuff emits tint restoration"), AuraChanges.Num(), 1))
		{
			TestTrue(TEXT("Restored aura remains active"), AuraChanges[0].bActive);
			TestTrue(TEXT("Restored aura tint returns to EnemyBuffTint"), AuraChanges[0].Tint.Equals(FLinearColor(0.95f, 0.42f, 0.20f), 1e-3f));
		}
	});
}

#endif
