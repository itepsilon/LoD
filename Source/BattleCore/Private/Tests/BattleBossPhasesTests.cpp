#include "Misc/AutomationTest.h"
#include "Tests/BattleTestFlags.h"
#include "Tests/BattleTestFixtures.h"
#include "BattleDamage.h"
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

		FCombatantSetup HeroA = BattleTestFixtures::MakeHero(TEXT("Dart"), 16);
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

			FBattleSetup ThresholdEdge = MakeThreePhaseBossSetup();
			ThresholdEdge.Combatants[2].BossPhases[0].MaxHPPercentThreshold = 1.00005f;
			ThresholdEdge.Combatants[2].BossPhases[1].MaxHPPercentThreshold = 1.0f;
			Errors.Reset();
			TestFalse(TEXT("Phase 1 threshold == 1 rejected even when Phase 0 is slightly above 1 within tolerance"), FBattleSetupValidator::Validate(ThresholdEdge, Errors));
		});
	});

	Describe(TEXT("HP-threshold phase shifts debuff purge and live element shift"), [this]()
	{
		It(TEXT("shifts Phase I to II to III purges Burn and Sunder cancels windup and updates speed and weakness"), [this]()
		{
			FBattleSetup Setup = MakeThreePhaseBossSetup(42);
			Setup.Combatants[0].Stats.Speed = 25;
			Setup.Combatants[0].Stats.Attack = 140;
			Setup.Combatants[0].AscendedStrike.MaxPresses = 2;
			Setup.Combatants[0].AscendedStrike.MoveMultiplier = 0.55f;
			for (FBeatDefinition& Beat : Setup.Combatants[0].ChainStrike.Beats)
			{
				Beat.DamageMultiplier = 0.6f;
			}
			// Keep HeroB's Stone spell moderate so Phase II weakness check stays cleanly above 30% HP
			Setup.Combatants[1].Spells[0].DamageMultiplier = 0.6f;

			// Allow Phase 0 boss to telegraph windup so we also prove phase shift cancels windup
			Setup.Combatants[2].BossPhases[0].Behavior = { 0.0f, 0.0f, 0.0f, 0.0f };
			Setup.Combatants[2].BossPhases[0].JudgmentWeight = 1.0f;
			Setup.Combatants[2].Stats.Speed = 12;
			// Phase 2 uses BasicAttack (no immediate re-windup) so cancellation of Phase 1 windup is unambiguously observable
			Setup.Combatants[2].BossPhases[1].Behavior = { 1.0f, 0.0f, 0.0f, 0.35f };
			Setup.Combatants[2].BossPhases[1].JudgmentWeight = 0.0f;
			// Phase 3 uses deterministic BasicAttack so we can verify BonusAttack (+16) escalation
			Setup.Combatants[2].BossPhases[2].Behavior = { 1.0f, 0.0f, 0.0f, 0.0f };
			Setup.Combatants[2].BossPhases[2].JudgmentWeight = 0.0f;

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

			// Timeline: HeroA (Speed 25) acts at ticks 4, 8, 12, 16; Boss (Speed 12) acts at ticks 9, 17
			// Tick 4: HeroA ascends; Tick 7: HeroB defends; Tick 8: HeroA casts Burn;
			// Tick 9: Boss takes Burn tick & winds up; Tick 12: HeroA casts Sunder -> Burn + Sunder + bJudgmentCharged all active!
			TestEqual(TEXT("Ascend ok"), Sim.Ascend(), ECommandResult::Ok);
			Sim.ConsumeEvents();

			for (int32 Guard = 0; Guard < 8 && (!Sim.GetCombatant(2).HasStatus(EBattleStatus::Burn)
				|| !Sim.GetCombatant(2).HasStatus(EBattleStatus::Sunder)
				|| !Sim.GetCombatant(2).bJudgmentCharged) && !Sim.IsOver(); ++Guard)
			{
				if (Sim.GetActiveCombatant() == 0 && !Sim.GetCombatant(2).HasStatus(EBattleStatus::Burn))
				{
					TestEqual(TEXT("Cast TestBurn ok"), Sim.CastSpell(2, 2), ECommandResult::Ok);
				}
				else if (Sim.GetActiveCombatant() == 0 && !Sim.GetCombatant(2).HasStatus(EBattleStatus::Sunder))
				{
					TestEqual(TEXT("Cast TestSunder ok"), Sim.CastSpell(3, 2), ECommandResult::Ok);
				}
				else
				{
					TestEqual(TEXT("Defend ok"), Sim.Defend(), ECommandResult::Ok);
				}
				Sim.ConsumeEvents();
			}

			TestTrue(TEXT("Boss carries Burn before phase shift"), Sim.GetCombatant(2).HasStatus(EBattleStatus::Burn));
			TestTrue(TEXT("Boss carries Sunder before phase shift"), Sim.GetCombatant(2).HasStatus(EBattleStatus::Sunder));
			TestTrue(TEXT("Boss has bJudgmentCharged before phase shift"), Sim.GetCombatant(2).bJudgmentCharged);

			// Push boss below 65% HP into Phase II (Ember) without overshooting below 30%
			bool bSawPhase2 = false;
			bool bSawBurnExpired = false;
			bool bSawSunderExpired = false;
			bool bSawUnleashDuringShift = false;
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
					if (Ev.Type == EBattleEventType::BossJudgmentUnleashed && Ev.Source == 2)
					{
						bSawUnleashDuringShift = true;
					}
				}
			}

			TestTrue(TEXT("Emitted BossPhaseShifted to Phase 2"), bSawPhase2);
			TestTrue(TEXT("Purged Burn with StatusExpired on phase shift"), bSawBurnExpired);
			TestTrue(TEXT("Purged Sunder with StatusExpired on phase shift"), bSawSunderExpired);
			TestFalse(TEXT("Boss no longer has Burn after phase shift"), Sim.GetCombatant(2).HasStatus(EBattleStatus::Burn));
			TestFalse(TEXT("Boss no longer has Sunder after phase shift"), Sim.GetCombatant(2).HasStatus(EBattleStatus::Sunder));
			TestFalse(TEXT("Cancelled windup did not unleash Judgment on phase shift"), bSawUnleashDuringShift);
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

			// Push boss from Phase II (Ember) down below 30% HP into Phase III (Eclipse)
			bool bSawPhase3 = false;
			for (int32 Turn = 0; Turn < 20 && Sim.GetCombatant(2).BossPhaseIndex < 2 && !Sim.IsOver(); ++Turn)
			{
				if (Sim.GetActiveCombatant() == 0)
				{
					TestEqual(TEXT("HeroA attacks to push Phase 3"), Sim.Attack(2), ECommandResult::Ok);
					TestEqual(TEXT("HeroA advances strike"), Sim.AdvanceTime(10.0), ECommandResult::Ok);
				}
				else
				{
					TestEqual(TEXT("HeroB defends"), Sim.Defend(), ECommandResult::Ok);
				}
				for (const FBattleEvent& Ev : Sim.ConsumeEvents())
				{
					if (Ev.Type == EBattleEventType::BossPhaseShifted && Ev.Source == 2 && Ev.Target == 2 && Ev.Amount == 3 && Ev.Index == 2)
					{
						bSawPhase3 = true;
						TestEqual(TEXT("Phase 3 element is Eclipse"), Ev.Element, EBattleElement::Eclipse);
					}
				}
			}

			TestTrue(TEXT("Emitted BossPhaseShifted to Phase 3"), bSawPhase3);
			TestEqual(TEXT("BossPhaseIndex is 2"), Sim.GetCombatant(2).BossPhaseIndex, 2);
			TestEqual(TEXT("Active element shifted to Eclipse"), Sim.GetCombatant(2).GetActiveElement(), EBattleElement::Eclipse);
			TestEqual(TEXT("Phase 3 speed increased to 20"), Sim.EffectiveSpeed(2), 20);

			// Verify Phase III attack escalation (+16 BonusAttack) on boss BasicAttack
			int32 Phase3BasicDmg = 0;
			int32 Phase3Target = INDEX_NONE;
			bool bTargetWasDefending = false;
			bool bTargetWasAscended = false;
			for (int32 Guard = 0; Guard < 10 && Phase3Target == INDEX_NONE && !Sim.IsOver(); ++Guard)
			{
				const bool bHero0Def = Sim.GetCombatant(0).bDefending;
				const bool bHero1Def = Sim.GetCombatant(1).bDefending;
				const bool bHero0Asc = Sim.GetCombatant(0).IsAscended();
				const bool bHero1Asc = Sim.GetCombatant(1).IsAscended();
				const int32 ActingHero = Sim.GetActiveCombatant();
				TestEqual(TEXT("Hero defends waiting for Phase 3 attack"), Sim.Defend(), ECommandResult::Ok);
				const bool bAfterDef[2] = {
					(ActingHero == 0) ? true : bHero0Def,
					(ActingHero == 1) ? true : bHero1Def
				};
				const bool bAfterAsc[2] = {
					(ActingHero == 0) ? Sim.GetCombatant(0).IsAscended() : bHero0Asc,
					(ActingHero == 1) ? Sim.GetCombatant(1).IsAscended() : bHero1Asc
				};
				for (const FBattleEvent& Ev : Sim.ConsumeEvents())
				{
					if (Ev.Type == EBattleEventType::DamageDealt && Ev.Source == 2 && (Ev.Target == 0 || Ev.Target == 1))
					{
						Phase3Target = Ev.Target;
						Phase3BasicDmg = Ev.Amount;
						bTargetWasDefending = bAfterDef[Ev.Target];
						bTargetWasAscended = bAfterAsc[Ev.Target];
						break;
					}
				}
			}
			TestTrue(TEXT("Boss landed a Phase 3 BasicAttack"), Phase3Target != INDEX_NONE && Phase3BasicDmg > 0);
			if (Phase3Target != INDEX_NONE)
			{
				int32 VictimDefense = Sim.GetCombatant(Phase3Target).Setup.Stats.Defense;
				if (bTargetWasAscended)
				{
					VictimDefense = FMath::RoundToInt(static_cast<float>(VictimDefense) * BattleRules::AscensionStatMultiplier);
				}
				int32 MaxPhase1BasicDmg = FBattleDamage::Compute(
					Setup.Combatants[2].Stats.Attack,
					VictimDefense,
					BattleRules::EnemyBasicMultiplier,
					1.0f,
					BattleRules::MaxDamageVariance);
				if (bTargetWasDefending)
				{
					MaxPhase1BasicDmg = FMath::Max(1, FMath::RoundToInt(static_cast<float>(MaxPhase1BasicDmg) * BattleRules::DefendDamageMultiplier));
				}
				TestTrue(TEXT("Phase 3 BasicAttack exceeded Phase 1 max damage due to +16 BonusAttack"), Phase3BasicDmg > MaxPhase1BasicDmg);
			}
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
			bool bSawActionChosenOnWindup = false;
			for (const FBattleEvent& Ev : OpeningEvents)
			{
				if (Ev.Type == EBattleEventType::BossJudgmentWindup && Ev.Source == 2 && Ev.Element == EBattleElement::Ember)
				{
					bSawWindup = true;
				}
				if (Ev.Type == EBattleEventType::EnemyActionChosen && Ev.Source == 2)
				{
					bSawActionChosenOnWindup = true;
				}
			}
			TestTrue(TEXT("Boss telegraphed BossJudgmentWindup on opening turn"), bSawWindup);
			TestFalse(TEXT("Windup turn emits only BossJudgmentWindup without EnemyActionChosen"), bSawActionChosenOnWindup);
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

			// Verify CooldownTurns = 2 blocks 2 full boss turns and allows windup again on boss turn 3
			auto AdvanceToNextBossTurn = [this, &Sim](bool& OutSawWindup, bool& OutSawActionChosen) -> bool
			{
				OutSawWindup = false;
				OutSawActionChosen = false;
				bool bSawBossTurn = false;
				for (int32 Step = 0; Step < 8 && !bSawBossTurn && !Sim.IsOver(); ++Step)
				{
					TestEqual(TEXT("Hero defends during cooldown verification"), Sim.Defend(), ECommandResult::Ok);
					for (const FBattleEvent& Ev : Sim.ConsumeEvents())
					{
						if (Ev.Type == EBattleEventType::TurnStarted && Ev.Source == 2)
						{
							bSawBossTurn = true;
						}
						if (bSawBossTurn && Ev.Type == EBattleEventType::BossJudgmentWindup && Ev.Source == 2)
						{
							OutSawWindup = true;
						}
						if (bSawBossTurn && Ev.Type == EBattleEventType::EnemyActionChosen && Ev.Source == 2)
						{
							OutSawActionChosen = true;
						}
					}
				}
				return bSawBossTurn;
			};

			bool bTurn1Windup = false;
			bool bTurn1ActionChosen = false;
			TestTrue(TEXT("Boss took follow-up turn 1 after unleash"), AdvanceToNextBossTurn(bTurn1Windup, bTurn1ActionChosen));
			TestFalse(TEXT("Cooldown blocked Judgment windup on boss turn 1"), bTurn1Windup);
			TestFalse(TEXT("bJudgmentCharged remains false on boss turn 1"), Sim.GetCombatant(2).bJudgmentCharged);
			TestEqual(TEXT("Cooldown decremented from 2 to 1 on boss turn 1"), Sim.GetCombatant(2).JudgmentCooldownTurns, 1);

			bool bTurn2Windup = false;
			bool bTurn2ActionChosen = false;
			TestTrue(TEXT("Boss took follow-up turn 2 after unleash"), AdvanceToNextBossTurn(bTurn2Windup, bTurn2ActionChosen));
			TestFalse(TEXT("Cooldown blocked Judgment windup on boss turn 2"), bTurn2Windup);
			TestFalse(TEXT("bJudgmentCharged remains false on boss turn 2"), Sim.GetCombatant(2).bJudgmentCharged);
			TestEqual(TEXT("Cooldown decremented from 1 to 0 on boss turn 2"), Sim.GetCombatant(2).JudgmentCooldownTurns, 0);

			bool bTurn3Windup = false;
			bool bTurn3ActionChosen = false;
			TestTrue(TEXT("Boss took follow-up turn 3 after unleash"), AdvanceToNextBossTurn(bTurn3Windup, bTurn3ActionChosen));
			TestTrue(TEXT("Boss emitted BossJudgmentWindup on boss turn 3 after cooldown expired"), bTurn3Windup);
			TestFalse(TEXT("Re-windup emits only BossJudgmentWindup without EnemyActionChosen"), bTurn3ActionChosen);
			TestTrue(TEXT("bJudgmentCharged set again on boss turn 3"), Sim.GetCombatant(2).bJudgmentCharged);

			// Compare Judgment AoE damage with vs without Defend + Barrier mitigation on HeroB (identical seed)
			auto RunJudgmentDamageProbe = [this, &Setup](bool bUseDefend, bool bUseBarrier) -> int32
			{
				FBattleSetup ProbeSetup = Setup;
				ProbeSetup.Combatants[0].Stats.Speed = 40;
				ProbeSetup.Combatants[1].Stats.Speed = 18;
				ProbeSetup.Combatants[2].Stats.Speed = 25;
				ProbeSetup.Combatants[2].Behavior.CounterChance = 0.0f;
				ProbeSetup.Combatants[2].BossPhases[0].Behavior.CounterChance = 0.0f;
				ProbeSetup.Combatants[2].BossPhases[0].StrongAttackStatus = EBattleStatus::None;

				FBattleSimulation ProbeSim;
				TestEqual(TEXT("Probe Start ok"), ProbeSim.Start(ProbeSetup), ECommandResult::Ok);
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
							TestEqual(TEXT("Probe HeroA Ascend ok"), ProbeSim.Ascend(), ECommandResult::Ok);
						}
						else if (bUseBarrier && !ProbeSim.GetCombatant(1).HasStatus(EBattleStatus::Barrier))
						{
							TestEqual(TEXT("Probe HeroA CastSpell Barrier ok"), ProbeSim.CastSpell(2, INDEX_NONE), ECommandResult::Ok);
							bBarrierApplied = ProbeSim.GetCombatant(1).HasStatus(EBattleStatus::Barrier);
						}
						else
						{
							TestEqual(TEXT("Probe HeroA Defend ok"), ProbeSim.Defend(), ECommandResult::Ok);
						}
					}
					else
					{
						if (bUseDefend)
						{
							TestEqual(TEXT("Probe HeroB Defend ok"), ProbeSim.Defend(), ECommandResult::Ok);
						}
						else
						{
							TestEqual(TEXT("Probe HeroB Attack ok"), ProbeSim.Attack(2), ECommandResult::Ok);
							TestEqual(TEXT("Probe HeroB AdvanceTime ok"), ProbeSim.AdvanceTime(10.0), ECommandResult::Ok);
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
