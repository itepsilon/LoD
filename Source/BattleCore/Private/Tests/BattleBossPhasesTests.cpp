#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"
#include "Tests/BattleTestFixtures.h"
#include "BattleEnemyBrain.h"
#include "BattleSetupValidator.h"
#include "BattleSimulation.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	FBattleSetup MakeThreePhaseBossSetup(int32 Seed = 101)
	{
		FBattleSetup Setup;
		Setup.Settings.Seed = Seed;
		Setup.Settings.bAutoStrike = true;

		FCombatantSetup HeroA = BattleTestFixtures::MakeHero(TEXT("Rhen"), 16);
		HeroA.Stats.MaxHP = 800;
		HeroA.Stats.Attack = 120;
		HeroA.Stats.Defense = 22;
		HeroA.Stats.MaxMP = 100;
		HeroA.Element = EBattleElement::Ember;
		HeroA.InitialSpirit = BattleRules::MaxSpirit;

		FBattleSpellSpec StoneBlast;
		StoneBlast.Id = TEXT("TestStone");
		StoneBlast.Element = EBattleElement::Stone;
		StoneBlast.Target = EBattleSpellTarget::SingleEnemy;
		StoneBlast.MPCost = 10;
		StoneBlast.DamageMultiplier = 1.6f;
		HeroA.Spells.Add(StoneBlast);

		FBattleSpellSpec AstralRay;
		AstralRay.Id = TEXT("TestAstral");
		AstralRay.Element = EBattleElement::Astral;
		AstralRay.Target = EBattleSpellTarget::SingleEnemy;
		AstralRay.MPCost = 10;
		AstralRay.DamageMultiplier = 1.6f;
		HeroA.Spells.Add(AstralRay);

		FCombatantSetup HeroB = BattleTestFixtures::MakeHero(TEXT("Iselle"), 15);
		HeroB.Stats.MaxHP = 700;
		HeroB.Stats.Attack = 80;
		HeroB.Stats.Defense = 18;
		HeroB.Stats.MaxMP = 100;
		HeroB.Element = EBattleElement::Gale;
		HeroB.InitialSpirit = BattleRules::MaxSpirit;
		HeroB.Spells.Add(StoneBlast);

		FCombatantSetup Boss = BattleTestFixtures::MakeEnemy(TEXT("SanctumSovereign"), 12);
		Boss.Stats.MaxHP = 1000;
		Boss.Stats.Attack = 70;
		Boss.Stats.Defense = 20;
		Boss.Element = EBattleElement::Astral;
		Boss.Behavior = { 0.0f, 0.0f, 0.0f, 0.0f };
		Boss.BossJudgment.DamageMultiplier = 1.45f;
		Boss.BossJudgment.CooldownTurns = 2;

		FBossPhaseSpec Phase1;
		Phase1.MaxHPPercentThreshold = 1.0f;
		Phase1.Element = EBattleElement::Astral;
		Phase1.Behavior = { 0.5f, 0.5f, 0.0f, 0.25f };
		Phase1.JudgmentWeight = 0.0f;
		Phase1.StrongAttackStatus = EBattleStatus::Sunder;
		Phase1.BonusAttack = 0;
		Phase1.BonusSpeed = 0;

		FBossPhaseSpec Phase2;
		Phase2.MaxHPPercentThreshold = 0.65f;
		Phase2.Element = EBattleElement::Ember;
		Phase2.Behavior = { 0.0f, 0.0f, 0.0f, 0.35f };
		Phase2.JudgmentWeight = 1.0f;
		Phase2.StrongAttackStatus = EBattleStatus::Burn;
		Phase2.BonusAttack = 8;
		Phase2.BonusSpeed = 4;

		FBossPhaseSpec Phase3;
		Phase3.MaxHPPercentThreshold = 0.30f;
		Phase3.Element = EBattleElement::Eclipse;
		Phase3.Behavior = { 0.0f, 0.0f, 0.0f, 0.45f };
		Phase3.JudgmentWeight = 1.0f;
		Phase3.StrongAttackStatus = EBattleStatus::Sunder;
		Phase3.BonusAttack = 16;
		Phase3.BonusSpeed = 8;

		Boss.BossPhases = { Phase1, Phase2, Phase3 };
		Setup.Combatants = { HeroA, HeroB, Boss };
		return Setup;
	}
}

BEGIN_DEFINE_SPEC(FBattleBossPhasesSpec, "Ascendant.BattleCore.BossPhases", BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleBossPhasesSpec)

void FBattleBossPhasesSpec::Define()
{
	Describe(TEXT("Boss phase validation"), [this]()
	{
		It(TEXT("rejects invalid boss thresholds party bosses and invalid judgment multipliers"), [this]()
		{
			TArray<FString> Errors;
			FBattleSetup Valid = MakeThreePhaseBossSetup();
			TestTrue(TEXT("Valid 3-phase boss accepted"), FBattleSetupValidator::Validate(Valid, Errors));

			FBattleSetup PartyBoss = MakeThreePhaseBossSetup();
			PartyBoss.Combatants[0].BossPhases = PartyBoss.Combatants[2].BossPhases;
			Errors.Reset();
			TestFalse(TEXT("Party combatant with BossPhases rejected"), FBattleSetupValidator::Validate(PartyBoss, Errors));

			FBattleSetup BadFirst = MakeThreePhaseBossSetup();
			BadFirst.Combatants[2].BossPhases[0].MaxHPPercentThreshold = 0.8f;
			Errors.Reset();
			TestFalse(TEXT("Phase 0 threshold != 1 rejected"), FBattleSetupValidator::Validate(BadFirst, Errors));

			FBattleSetup NonDescending = MakeThreePhaseBossSetup();
			NonDescending.Combatants[2].BossPhases[2].MaxHPPercentThreshold = 0.65f;
			Errors.Reset();
			TestFalse(TEXT("Non-descending phase thresholds rejected"), FBattleSetupValidator::Validate(NonDescending, Errors));

			FBattleSetup BadJudgment = MakeThreePhaseBossSetup();
			BadJudgment.Combatants[2].BossJudgment.DamageMultiplier = 0.0f;
			Errors.Reset();
			TestFalse(TEXT("Non-positive JudgmentDamageMultiplier rejected when JudgmentWeight > 0"), FBattleSetupValidator::Validate(BadJudgment, Errors));

			FBattleSetup BadCooldown = MakeThreePhaseBossSetup();
			BadCooldown.Combatants[2].BossJudgment.CooldownTurns = -1;
			Errors.Reset();
			TestFalse(TEXT("Negative CooldownTurns rejected when JudgmentWeight > 0"), FBattleSetupValidator::Validate(BadCooldown, Errors));
		});
	});

	Describe(TEXT("HP-threshold phase shifts debuff purge and live element shift"), [this]()
	{
		It(TEXT("shifts Phase I to II to III purges Burn and Sunder cancels windup and updates speed and weakness"), [this]()
		{
			FBattleSetup Setup = MakeThreePhaseBossSetup(42);
			Setup.Combatants[0].Stats.Attack = 140;
			Setup.Combatants[0].AscendedStrike.MaxPresses = 2;
			Setup.Combatants[0].AscendedStrike.MoveMultiplier = 0.55f;

			// Allow Phase 0 boss to telegraph windup so we also prove phase shift cancels windup
			Setup.Combatants[2].BossPhases[0].Behavior = { 0.0f, 0.0f, 0.0f, 0.0f };
			Setup.Combatants[2].BossPhases[0].JudgmentWeight = 1.0f;
			Setup.Combatants[2].Stats.Speed = 12;

			// Give HeroA Burn and Sunder spells so we verify both debuffs purge on phase shift
			FBattleSpellSpec BurnSpell;
			BurnSpell.Id = TEXT("TestBurn");
			BurnSpell.Element = EBattleElement::Eclipse;
			BurnSpell.Target = EBattleSpellTarget::SingleEnemy;
			BurnSpell.MPCost = 5;
			BurnSpell.DamageMultiplier = 0.1f;
			BurnSpell.InflictStatus = EBattleStatus::Burn;
			BurnSpell.StatusTurns = 4;
			Setup.Combatants[0].Spells.Add(BurnSpell);

			FBattleSpellSpec SunderSpell;
			SunderSpell.Id = TEXT("TestSunder");
			SunderSpell.Element = EBattleElement::None;
			SunderSpell.Target = EBattleSpellTarget::SingleEnemy;
			SunderSpell.MPCost = 5;
			SunderSpell.DamageMultiplier = 0.1f;
			SunderSpell.InflictStatus = EBattleStatus::Sunder;
			SunderSpell.StatusTurns = 4;
			Setup.Combatants[0].Spells.Add(SunderSpell);

			FBattleSimulation Sim;
			TestEqual(TEXT("Start ok"), Sim.Start(Setup), ECommandResult::Ok);
			Sim.ConsumeEvents();
			TestEqual(TEXT("Starts in Phase 0"), Sim.GetCombatant(2).BossPhaseIndex, 0);
			TestEqual(TEXT("Phase 0 active element is Astral"), Sim.GetCombatant(2).GetActiveElement(), EBattleElement::Astral);
			TestEqual(TEXT("Phase 0 effective speed is 12"), Sim.EffectiveSpeed(2), 12);

			// Ascend HeroA
			TestEqual(TEXT("Ascend ok"), Sim.Ascend(), ECommandResult::Ok);
			Sim.ConsumeEvents();

			// Advance until HeroA acts again (Defend with HeroB); boss takes turn and charges windup
			for (int32 Guard = 0; Guard < 8 && Sim.GetActiveCombatant() != 0 && !Sim.IsOver(); ++Guard)
			{
				TestEqual(TEXT("Defend ok"), Sim.Defend(), ECommandResult::Ok);
				Sim.ConsumeEvents();
			}
			TestEqual(TEXT("Cast TestBurn ok"), Sim.CastSpell(2, 2), ECommandResult::Ok);
			Sim.ConsumeEvents();

			// Wait for HeroA again and apply Sunder while boss is charged for Judgment
			for (int32 Guard = 0; Guard < 8 && (Sim.GetActiveCombatant() != 0 || !Sim.GetCombatant(2).bJudgmentCharged) && !Sim.IsOver(); ++Guard)
			{
				if (Sim.GetActiveCombatant() == 0 && !Sim.GetCombatant(2).HasStatus(EBattleStatus::Sunder))
				{
					TestEqual(TEXT("Cast TestSunder ok"), Sim.CastSpell(3, 2), ECommandResult::Ok);
				}
				else
				{
					TestEqual(TEXT("Defend ok"), Sim.Defend(), ECommandResult::Ok);
				}
				Sim.ConsumeEvents();
			}
			if (!Sim.GetCombatant(2).HasStatus(EBattleStatus::Sunder) && Sim.GetActiveCombatant() == 0)
			{
				TestEqual(TEXT("Cast TestSunder ok"), Sim.CastSpell(3, 2), ECommandResult::Ok);
				Sim.ConsumeEvents();
			}

			TestTrue(TEXT("Boss carries Burn before phase shift"), Sim.GetCombatant(2).HasStatus(EBattleStatus::Burn));
			TestTrue(TEXT("Boss carries Sunder before phase shift"), Sim.GetCombatant(2).HasStatus(EBattleStatus::Sunder));
			TestTrue(TEXT("Boss has bJudgmentCharged before phase shift"), Sim.GetCombatant(2).bJudgmentCharged);

			// Push boss below 65% HP into Phase II (Ember) without overshooting below 30%
			bool bSawPhase2 = false;
			bool bSawBurnExpired = false;
			bool bSawSunderExpired = false;
			for (int32 Turn = 0; Turn < 12 && Sim.GetCombatant(2).BossPhaseIndex == 0 && !Sim.IsOver(); ++Turn)
			{
				if (Sim.GetActiveCombatant() == 0)
				{
					TestEqual(TEXT("Attack boss ok"), Sim.Attack(2), ECommandResult::Ok);
					TestEqual(TEXT("Advance strike ok"), Sim.AdvanceTime(10.0), ECommandResult::Ok);
				}
				else
				{
					TestEqual(TEXT("Defend ok"), Sim.Defend(), ECommandResult::Ok);
				}
				for (const FBattleEvent& Ev : Sim.ConsumeEvents())
				{
					if (Ev.Type == EBattleEventType::BossPhaseShifted && Ev.Source == 2 && Ev.Target == 2 && Ev.Amount == 2 && Ev.Index == 1)
					{
						bSawPhase2 = true;
						TestEqual(TEXT("Phase 2 element is Ember"), Ev.Element, EBattleElement::Ember);
					}
					if (Ev.Type == EBattleEventType::StatusExpired && Ev.Target == 2
						&& static_cast<EBattleStatus>(Ev.Index) == EBattleStatus::Burn)
					{
						bSawBurnExpired = true;
					}
					if (Ev.Type == EBattleEventType::StatusExpired && Ev.Target == 2
						&& static_cast<EBattleStatus>(Ev.Index) == EBattleStatus::Sunder)
					{
						bSawSunderExpired = true;
					}
				}
			}

			TestTrue(TEXT("Emitted BossPhaseShifted to Phase 2"), bSawPhase2);
			TestTrue(TEXT("Purged Burn with StatusExpired on phase shift"), bSawBurnExpired);
			TestTrue(TEXT("Purged Sunder with StatusExpired on phase shift"), bSawSunderExpired);
			TestFalse(TEXT("Boss no longer has Burn after phase shift"), Sim.GetCombatant(2).HasStatus(EBattleStatus::Burn));
			TestFalse(TEXT("Boss no longer has Sunder after phase shift"), Sim.GetCombatant(2).HasStatus(EBattleStatus::Sunder));
			TestFalse(TEXT("Phase shift cancelled charged Judgment windup"), Sim.GetCombatant(2).bJudgmentCharged);
			TestEqual(TEXT("BossPhaseIndex is 1"), Sim.GetCombatant(2).BossPhaseIndex, 1);
			TestEqual(TEXT("Active element shifted to Ember"), Sim.GetCombatant(2).GetActiveElement(), EBattleElement::Ember);
			TestEqual(TEXT("Phase 2 speed increased to 16"), Sim.EffectiveSpeed(2), 16);

			// Verify Stone spell hits Weak against Ember Phase 2 (using HeroB's ready Ascension)
			bool bTestedStoneWeak = false;
			for (int32 Guard = 0; Guard < 10 && !bTestedStoneWeak && !Sim.IsOver(); ++Guard)
			{
				if (Sim.GetActiveCombatant() == 1)
				{
					if (!Sim.GetCombatant(1).IsAscended())
					{
						TestEqual(TEXT("HeroB ascends to test weakness"), Sim.Ascend(), ECommandResult::Ok);
						Sim.ConsumeEvents();
					}
					else
					{
						TestEqual(TEXT("Cast TestStone ok"), Sim.CastSpell(0, 2), ECommandResult::Ok);
						bool bStoneWasWeak = false;
						for (const FBattleEvent& Ev : Sim.ConsumeEvents())
						{
							if (Ev.Type == EBattleEventType::DamageDealt && Ev.Source == 1 && Ev.Target == 2
								&& Ev.Element == EBattleElement::Stone && Ev.Affinity == EAffinityResult::Weak)
							{
								bStoneWasWeak = true;
							}
						}
						TestTrue(TEXT("Stone spell hits Weak after shift to Ember"), bStoneWasWeak);
						bTestedStoneWeak = true;
					}
				}
				else
				{
					TestEqual(TEXT("Defend ok"), Sim.Defend(), ECommandResult::Ok);
					Sim.ConsumeEvents();
				}
			}
			TestTrue(TEXT("Verified Stone weakness in Phase 2"), bTestedStoneWeak);
		});

		It(TEXT("skips straight from Phase I to Phase III on burst damage below 30 percent"), [this]()
		{
			FBattleSetup Setup = MakeThreePhaseBossSetup(55);
			Setup.Combatants[0].Stats.Attack = 900;
			Setup.Combatants[0].ChainStrike.Beats[0].DamageMultiplier = 1.0f;

			FBattleSimulation Sim;
			TestEqual(TEXT("Start ok"), Sim.Start(Setup), ECommandResult::Ok);
			Sim.ConsumeEvents();
			TestEqual(TEXT("Attack ok"), Sim.Attack(2), ECommandResult::Ok);
			TestEqual(TEXT("Advance ok"), Sim.AdvanceTime(10.0), ECommandResult::Ok);

			bool bSawPhase3 = false;
			for (const FBattleEvent& Ev : Sim.ConsumeEvents())
			{
				if (Ev.Type == EBattleEventType::BossPhaseShifted && Ev.Source == 2 && Ev.Amount == 3 && Ev.Index == 2 && Ev.Element == EBattleElement::Eclipse)
				{
					bSawPhase3 = true;
				}
			}
			TestTrue(TEXT("Burst skipped directly to Phase 3 Eclipse"), bSawPhase3);
			TestEqual(TEXT("BossPhaseIndex is 2"), Sim.GetCombatant(2).BossPhaseIndex, 2);
			TestEqual(TEXT("Active element is Eclipse"), Sim.GetCombatant(2).GetActiveElement(), EBattleElement::Eclipse);
			TestEqual(TEXT("Phase 3 speed increased to 20"), Sim.EffectiveSpeed(2), 20);
		});
	});

	Describe(TEXT("Telegraphed Judgment Windup and party-wide AoE Unleash"), [this]()
	{
		It(TEXT("telegraphs for one turn unleashes elemental AoE mitigated by Ward Immunity Defend and Barrier and enforces cooldown"), [this]()
		{
			FBattleSetup Setup = MakeThreePhaseBossSetup(88);
			// Start boss already in Phase II behavior via 100% threshold so Windup rolls deterministically on turn 1
			Setup.Combatants[2].BossPhases[0].Element = EBattleElement::Ember;
			Setup.Combatants[2].BossPhases[0].Behavior = { 0.0f, 0.0f, 0.0f, 0.0f };
			Setup.Combatants[2].BossPhases[0].JudgmentWeight = 1.0f;
			Setup.Combatants[2].BossPhases[0].StrongAttackStatus = EBattleStatus::Burn;
			Setup.Combatants[2].Stats.Speed = 30;
			Setup.Combatants[2].BossJudgment.CooldownTurns = 2;

			// Give HeroA Ember Ward + Burn Immunity; HeroB has neither
			Setup.Combatants[0].Stats.Defense = 20;
			Setup.Combatants[0].Element = EBattleElement::Astral;
			Setup.Combatants[0].Passives.AddElementWard(EBattleElement::Ember);
			Setup.Combatants[0].Passives.AddStatusImmunity(EBattleStatus::Burn);

			// Give HeroA a Barrier spell so we can also test Barrier mitigation
			FBattleSpellSpec BarrierSpell;
			BarrierSpell.Id = TEXT("TestBarrier");
			BarrierSpell.Element = EBattleElement::Astral;
			BarrierSpell.Target = EBattleSpellTarget::AllAllies;
			BarrierSpell.MPCost = 5;
			BarrierSpell.InflictStatus = EBattleStatus::Barrier;
			BarrierSpell.StatusTurns = 3;
			Setup.Combatants[0].Spells.Add(BarrierSpell);

			Setup.Combatants[1].Stats.Defense = 20;
			Setup.Combatants[1].Element = EBattleElement::Astral;

			FBattleSimulation Sim;
			TestEqual(TEXT("Start ok"), Sim.Start(Setup), ECommandResult::Ok);
			const TArray<FBattleEvent> OpeningEvents = Sim.ConsumeEvents();

			bool bSawWindup = false;
			for (const FBattleEvent& Ev : OpeningEvents)
			{
				if (Ev.Type == EBattleEventType::BossJudgmentWindup && Ev.Source == 2 && Ev.Element == EBattleElement::Ember)
				{
					bSawWindup = true;
				}
			}
			TestTrue(TEXT("Boss telegraphed BossJudgmentWindup on opening turn"), bSawWindup);
			TestTrue(TEXT("Boss bJudgmentCharged set during windup"), Sim.GetCombatant(2).bJudgmentCharged);

			// Both heroes Defend until boss unleashes Judgment
			bool bSawUnleash = false;
			bool bHeroAResistedBurn = false;
			int32 HeroADmg = 0;
			int32 HeroBDmg = 0;
			for (int32 Step = 0; Step < 8 && !bSawUnleash && !Sim.IsOver(); ++Step)
			{
				TestEqual(TEXT("Hero defends"), Sim.Defend(), ECommandResult::Ok);
				for (const FBattleEvent& Ev : Sim.ConsumeEvents())
				{
					if (Ev.Type == EBattleEventType::BossJudgmentUnleashed && Ev.Source == 2 && Ev.Element == EBattleElement::Ember)
					{
						bSawUnleash = true;
					}
					if (Ev.Type == EBattleEventType::DamageDealt && Ev.Source == 2 && Ev.Target == 0)
					{
						HeroADmg = Ev.Amount;
					}
					if (Ev.Type == EBattleEventType::DamageDealt && Ev.Source == 2 && Ev.Target == 1)
					{
						HeroBDmg = Ev.Amount;
					}
					if (Ev.Type == EBattleEventType::StatusResisted && Ev.Target == 0
						&& static_cast<EBattleStatus>(Ev.Index) == EBattleStatus::Burn)
					{
						bHeroAResistedBurn = true;
					}
				}
			}

			TestTrue(TEXT("Boss unleashed Sovereign Judgment"), bSawUnleash);
			TestFalse(TEXT("bJudgmentCharged cleared after unleash"), Sim.GetCombatant(2).bJudgmentCharged);
			TestEqual(TEXT("Cooldown set to 2 turns"), Sim.GetCombatant(2).JudgmentCooldownTurns, 2);
			TestTrue(TEXT("Both heroes hit by party-wide AoE"), HeroADmg > 0 && HeroBDmg > 0);
			TestTrue(TEXT("Warded HeroA took less Ember AoE damage than unwarded HeroB"), HeroADmg < HeroBDmg);
			TestTrue(TEXT("Immune HeroA emitted StatusResisted for Burn"), bHeroAResistedBurn);
			TestTrue(TEXT("Unprotected HeroB received Burn from Judgment"), Sim.GetCombatant(1).HasStatus(EBattleStatus::Burn));

			// Verify cooldown prevents back-to-back windup on the immediately following boss turn
			bool bSawBossTurnAfterUnleash = false;
			bool bSawBackToBackWindup = false;
			for (int32 Step = 0; Step < 8 && !bSawBossTurnAfterUnleash && !Sim.IsOver(); ++Step)
			{
				TestEqual(TEXT("Hero defends during cooldown"), Sim.Defend(), ECommandResult::Ok);
				for (const FBattleEvent& Ev : Sim.ConsumeEvents())
				{
					if (Ev.Type == EBattleEventType::TurnStarted && Ev.Source == 2)
					{
						bSawBossTurnAfterUnleash = true;
					}
					if (Ev.Type == EBattleEventType::BossJudgmentWindup && Ev.Source == 2)
					{
						bSawBackToBackWindup = true;
					}
				}
			}
			TestTrue(TEXT("Boss took a follow-up turn after unleash"), bSawBossTurnAfterUnleash);
			TestFalse(TEXT("Cooldown prevented back-to-back Judgment windup"), bSawBackToBackWindup);
			TestEqual(TEXT("Cooldown decremented from 2 to 1"), Sim.GetCombatant(2).JudgmentCooldownTurns, 1);

			// Compare Judgment AoE damage with vs without Defend + Barrier mitigation on HeroB (identical seed)
			auto RunJudgmentDamageProbe = [this, &Setup](bool bUseDefend, bool bUseBarrier) -> int32
			{
				FBattleSetup ProbeSetup = Setup;
				ProbeSetup.Combatants[0].Stats.Speed = 40;
				ProbeSetup.Combatants[1].Stats.Speed = 18;
				ProbeSetup.Combatants[2].Stats.Speed = 25;
				ProbeSetup.Combatants[2].BossPhases[0].StrongAttackStatus = EBattleStatus::None;

				FBattleSimulation ProbeSim;
				if (ProbeSim.Start(ProbeSetup) != ECommandResult::Ok)
				{
					return 0;
				}
				ProbeSim.ConsumeEvents();

				// HeroA acts at ticks 3 and 5 (Ascend + cast Barrier if requested); Boss winds up at tick 4 and unleashes at tick 8
				int32 DamageToHeroB = 0;
				bool bDone = false;
				bool bBarrierApplied = false;
				for (int32 Step = 0; Step < 12 && !bDone && !ProbeSim.IsOver(); ++Step)
				{
					const int32 ActiveIdx = ProbeSim.GetActiveCombatant();
					if (ActiveIdx == 0)
					{
						if (bUseBarrier && !ProbeSim.GetCombatant(0).IsAscended())
						{
							ProbeSim.Ascend();
						}
						else if (bUseBarrier && !ProbeSim.GetCombatant(1).HasStatus(EBattleStatus::Barrier))
						{
							ProbeSim.CastSpell(2, INDEX_NONE);
							bBarrierApplied = ProbeSim.GetCombatant(1).HasStatus(EBattleStatus::Barrier);
						}
						else
						{
							ProbeSim.Defend();
						}
					}
					else
					{
						if (bUseDefend)
						{
							ProbeSim.Defend();
						}
						else
						{
							ProbeSim.Attack(2);
							ProbeSim.AdvanceTime(10.0);
						}
					}
					for (const FBattleEvent& Ev : ProbeSim.ConsumeEvents())
					{
						if (Ev.Type == EBattleEventType::BossJudgmentUnleashed && Ev.Source == 2)
						{
							bDone = true;
						}
						if (bDone && Ev.Type == EBattleEventType::DamageDealt && Ev.Source == 2 && Ev.Target == 1)
						{
							DamageToHeroB = Ev.Amount;
						}
					}
				}
				if (bUseBarrier)
				{
					TestTrue(TEXT("Barrier active on HeroB before Judgment unleash"), bBarrierApplied);
				}
				return DamageToHeroB;
			};

			const int32 RawDmg = RunJudgmentDamageProbe(false, false);
			const int32 DefendDmg = RunJudgmentDamageProbe(true, false);
			const int32 DefendBarrierDmg = RunJudgmentDamageProbe(true, true);
			TestTrue(TEXT("Unmitigated Judgment dealt damage"), RawDmg > 0);
			TestTrue(TEXT("Defend reduced Judgment AoE damage"), DefendDmg > 0 && DefendDmg < RawDmg);
			TestTrue(TEXT("Barrier further reduced defended Judgment AoE damage"), DefendBarrierDmg > 0 && DefendBarrierDmg < DefendDmg);
		});
	});
}

#endif
