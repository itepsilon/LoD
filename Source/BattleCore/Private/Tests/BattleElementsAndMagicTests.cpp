#include "BattleElements.h"
#include "BattleSimulation.h"
#include "BattleSetupValidator.h"
#include "BattleTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	FBattleSetup MakeMagicTestSetup(int32 InSeed = 17)
	{
		FBattleSetup Setup;
		Setup.Settings.Seed = InSeed;
		Setup.Settings.bAutoStrike = true;

		auto MakeHero = [](FName Id, int32 MaxHP, int32 MaxMP, int32 Atk, int32 Def, int32 Spd, EBattleElement Elem)
		{
			FCombatantSetup Hero;
			Hero.Id = Id;
			Hero.Side = EBattleSide::Party;
			Hero.Stats.MaxHP = MaxHP;
			Hero.Stats.MaxMP = MaxMP;
			Hero.Stats.Attack = Atk;
			Hero.Stats.Defense = Def;
			Hero.Stats.Speed = Spd;
			Hero.Element = Elem;
			Hero.InitialSpirit = BattleRules::MaxSpirit;
			Hero.ChainStrike.Id = TEXT("TestChain");
			Hero.ChainStrike.Beats.Add(FBeatDefinition{ 0.5, 0.05, 0.12, 1.0f, 10 });
			Hero.AscendedStrike.SweepPeriod = 1.0;
			Hero.AscendedStrike.Zones.Add(FDialZone{ 0.2f, 0.35f });
			Hero.AscendedStrike.MaxPresses = 3;
			Hero.AscendedStrike.MoveMultiplier = 0.8f;
			return Hero;
		};

		auto MakeEnemy = [](FName Id, int32 MaxHP, int32 Atk, int32 Def, int32 Spd, EBattleElement Elem, EBattleStatus StrongStatus)
		{
			FCombatantSetup Enemy;
			Enemy.Id = Id;
			Enemy.Side = EBattleSide::Enemy;
			Enemy.Stats.MaxHP = MaxHP;
			Enemy.Stats.Attack = Atk;
			Enemy.Stats.Defense = Def;
			Enemy.Stats.Speed = Spd;
			Enemy.Element = Elem;
			Enemy.StrongAttackStatus = StrongStatus;
			Enemy.Behavior.BasicWeight = 1.0f;
			Enemy.XPReward = 50;
			return Enemy;
		};

		FCombatantSetup Dart = MakeHero(TEXT("Dart"), 400, 60, 50, 15, 20, EBattleElement::Ember);
		Dart.Spells.Add(FBattleSpellSpec{
			TEXT("CinderFlare"), EBattleElement::Ember, EBattleSpellTarget::SingleEnemy, 20, 1.85f, 0, EBattleStatus::Burn, 2
		});
		Dart.Spells.Add(FBattleSpellSpec{
			TEXT("SolarTempest"), EBattleElement::Ember, EBattleSpellTarget::AllEnemies, 35, 1.55f, 0, EBattleStatus::None, 2
		});

		FCombatantSetup Iselle = MakeHero(TEXT("Iselle"), 350, 80, 42, 12, 18, EBattleElement::Gale);
		Iselle.Spells.Add(FBattleSpellSpec{
			TEXT("ZephyrMend"), EBattleElement::Gale, EBattleSpellTarget::AllAllies, 20, 0.0f, 150, EBattleStatus::Haste, 2
		});
		Iselle.Spells.Add(FBattleSpellSpec{
			TEXT("TempestLance"), EBattleElement::Gale, EBattleSpellTarget::SingleEnemy, 35, 2.0f, 0, EBattleStatus::Sunder, 2
		});
		Iselle.Spells.Add(FBattleSpellSpec{
			TEXT("SoothingBreeze"), EBattleElement::Gale, EBattleSpellTarget::SingleAlly, 15, 0.0f, 120, EBattleStatus::Barrier, 2
		});

		FCombatantSetup Brannoc = MakeHero(TEXT("Brannoc"), 500, 55, 55, 22, 14, EBattleElement::Stone);
		Brannoc.Spells.Add(FBattleSpellSpec{
			TEXT("EarthenAegis"), EBattleElement::Stone, EBattleSpellTarget::AllAllies, 20, 0.0f, 90, EBattleStatus::Barrier, 2
		});

		Setup.Combatants.Add(Dart);
		Setup.Combatants.Add(Iselle);
		Setup.Combatants.Add(Brannoc);
		// Speed 9 ensures Iselle (18) acts before GaleFoe so Burn turns remain 2 immediately after Dart casts.
		Setup.Combatants.Add(MakeEnemy(TEXT("GaleFoe"), 600, 40, 10, 9, EBattleElement::Gale, EBattleStatus::None));
		Setup.Combatants.Add(MakeEnemy(TEXT("EmberFoe"), 600, 40, 10, 8, EBattleElement::Ember, EBattleStatus::Burn));
		Setup.ItemCatalog.Add(FBattleItemSpec{ TEXT("MoondewPhial"), EBattleItemEffect::RestoreMP, 40 });
		Setup.Inventory.Add(FBattleInventorySlot{ TEXT("MoondewPhial"), 2 });
		return Setup;
	}
}

BEGIN_DEFINE_SPEC(FBattleElementsAndMagicSpec, "Ascendant.BattleCore.ElementsAndMagic", BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleElementsAndMagicSpec)

void FBattleElementsAndMagicSpec::Define()
{
	Describe(TEXT("FBattleElements affinity matrix"), [this]()
	{
		It(TEXT("evaluates Ember Gale Stone cycle Astral Eclipse polarity self resist and None neutral"), [this]()
		{
			TestEqual(TEXT("Ember vs Gale is Weak"), FBattleElements::EvaluateAffinity(EBattleElement::Ember, EBattleElement::Gale), EAffinityResult::Weak);
			TestEqual(TEXT("Gale vs Stone is Weak"), FBattleElements::EvaluateAffinity(EBattleElement::Gale, EBattleElement::Stone), EAffinityResult::Weak);
			TestEqual(TEXT("Stone vs Ember is Weak"), FBattleElements::EvaluateAffinity(EBattleElement::Stone, EBattleElement::Ember), EAffinityResult::Weak);
			TestEqual(TEXT("Astral vs Eclipse is Weak"), FBattleElements::EvaluateAffinity(EBattleElement::Astral, EBattleElement::Eclipse), EAffinityResult::Weak);
			TestEqual(TEXT("Eclipse vs Astral is Weak"), FBattleElements::EvaluateAffinity(EBattleElement::Eclipse, EBattleElement::Astral), EAffinityResult::Weak);

			TestEqual(TEXT("Ember vs Ember is Resist"), FBattleElements::EvaluateAffinity(EBattleElement::Ember, EBattleElement::Ember), EAffinityResult::Resist);
			TestEqual(TEXT("Gale vs Gale is Resist"), FBattleElements::EvaluateAffinity(EBattleElement::Gale, EBattleElement::Gale), EAffinityResult::Resist);
			TestEqual(TEXT("Stone vs Stone is Resist"), FBattleElements::EvaluateAffinity(EBattleElement::Stone, EBattleElement::Stone), EAffinityResult::Resist);
			TestEqual(TEXT("Astral vs Astral is Resist"), FBattleElements::EvaluateAffinity(EBattleElement::Astral, EBattleElement::Astral), EAffinityResult::Resist);
			TestEqual(TEXT("Eclipse vs Eclipse is Resist"), FBattleElements::EvaluateAffinity(EBattleElement::Eclipse, EBattleElement::Eclipse), EAffinityResult::Resist);

			TestEqual(TEXT("Ember vs Stone is Neutral"), FBattleElements::EvaluateAffinity(EBattleElement::Ember, EBattleElement::Stone), EAffinityResult::Neutral);
			TestEqual(TEXT("Gale vs Ember is Neutral"), FBattleElements::EvaluateAffinity(EBattleElement::Gale, EBattleElement::Ember), EAffinityResult::Neutral);
			TestEqual(TEXT("Stone vs Gale is Neutral"), FBattleElements::EvaluateAffinity(EBattleElement::Stone, EBattleElement::Gale), EAffinityResult::Neutral);
			TestEqual(TEXT("Ember vs Astral is Neutral"), FBattleElements::EvaluateAffinity(EBattleElement::Ember, EBattleElement::Astral), EAffinityResult::Neutral);
			TestEqual(TEXT("None vs Ember is Neutral"), FBattleElements::EvaluateAffinity(EBattleElement::None, EBattleElement::Ember), EAffinityResult::Neutral);
			TestEqual(TEXT("Ember vs None is Neutral"), FBattleElements::EvaluateAffinity(EBattleElement::Ember, EBattleElement::None), EAffinityResult::Neutral);
			TestEqual(TEXT("None vs None is Neutral"), FBattleElements::EvaluateAffinity(EBattleElement::None, EBattleElement::None), EAffinityResult::Neutral);

			TestNearlyEqual(TEXT("Weak multiplier is 1_5"), FBattleElements::AffinityMultiplier(EAffinityResult::Weak), 1.5f, 1e-4f);
			TestNearlyEqual(TEXT("Resist multiplier is 0_5"), FBattleElements::AffinityMultiplier(EAffinityResult::Resist), 0.5f, 1e-4f);
			TestNearlyEqual(TEXT("Neutral multiplier is 1_0"), FBattleElements::AffinityMultiplier(EAffinityResult::Neutral), 1.0f, 1e-4f);
		});
	});

	Describe(TEXT("Ascended CastSpell MP and RestoreMP"), [this]()
	{
		It(TEXT("rejects CastSpell while not Ascended and resolves Weak Resist AoE and MoondewPhial"), [this]()
		{
			FBattleSetup Setup = MakeMagicTestSetup(17);
			FBattleSimulation Sim;
			TestEqual(TEXT("Start ok"), Sim.Start(Setup), ECommandResult::Ok);
			Sim.ConsumeEvents();

			TestEqual(TEXT("Dart acts first"), Sim.GetActiveCombatant(), 0);
			TestEqual(TEXT("CastSpell before Ascend returns NotAscended"), Sim.CastSpell(0, 3), ECommandResult::NotAscended);
			TestFalse(TEXT("HasAnyCastableSpell false when not Ascended"), Sim.HasAnyCastableSpell());

			// Ascend Dart, Iselle, Brannoc on their turns
			TestEqual(TEXT("Dart ascends"), Sim.Ascend(), ECommandResult::Ok);
			TestEqual(TEXT("Iselle ascends"), Sim.Ascend(), ECommandResult::Ok);
			TestEqual(TEXT("Brannoc ascends"), Sim.Ascend(), ECommandResult::Ok);
			Sim.ConsumeEvents();

			// Advance until Dart acts again while Ascended
			TestEqual(TEXT("Dart active while Ascended"), Sim.GetActiveCombatant(), 0);
			TestTrue(TEXT("Dart HasAnyCastableSpell while Ascended"), Sim.HasAnyCastableSpell());
			TestTrue(TEXT("CanCastSpell returns true for valid single-enemy spell"), Sim.CanCastSpell(0, 3));
			TestTrue(TEXT("CanCastSpell default target returns true when enemies alive"), Sim.CanCastSpell(0));
			TestFalse(TEXT("CanCastSpell rejects ally target for enemy spell"), Sim.CanCastSpell(0, 1));
			TestEqual(TEXT("Out-of-range spell returns InvalidSpell"), Sim.CastSpell(9, 3), ECommandResult::InvalidSpell);
			TestEqual(TEXT("Invalid ally target for enemy spell returns InvalidTarget"), Sim.CastSpell(0, 1), ECommandResult::InvalidTarget);
			TestEqual(TEXT("INDEX_NONE target for SingleEnemy spell returns InvalidTarget"), Sim.CastSpell(0, INDEX_NONE), ECommandResult::InvalidTarget);

			// Cast Cinder Flare (Ember, SingleEnemy, 20 MP, Burn 2t) on GaleFoe (index 3 -> WEAK!)
			const int32 GaleHPBefore = Sim.GetCombatant(3).HP;
			TestEqual(TEXT("Cinder Flare cast ok"), Sim.CastSpell(0, 3), ECommandResult::Ok);
			const TArray<FBattleEvent> FlareEvents = Sim.ConsumeEvents();

			TestEqual(TEXT("Dart MP deducted to 40"), Sim.GetCombatant(0).MP, 40);
			TestTrue(TEXT("GaleFoe took heavy weak damage"), Sim.GetCombatant(3).HP < GaleHPBefore - 150);
			TestTrue(TEXT("GaleFoe afflicted with Burn"), Sim.GetCombatant(3).HasStatus(EBattleStatus::Burn));
			TestEqual(TEXT("GaleFoe Burn turns is 2"), Sim.GetCombatant(3).GetStatusTurns(EBattleStatus::Burn), 2);

			bool bSawMPChanged = false;
			bool bSawSpellCast = false;
			bool bSawWeakDamage = false;
			bool bSawStatusApplied = false;
			for (const FBattleEvent& Ev : FlareEvents)
			{
				if (Ev.Type == EBattleEventType::MPChanged && Ev.Source == 0 && Ev.Amount == 40)
				{
					bSawMPChanged = true;
				}
				if (Ev.Type == EBattleEventType::SpellCast && Ev.Source == 0 && Ev.Target == 3 && Ev.Index == 0 && Ev.Element == EBattleElement::Ember)
				{
					bSawSpellCast = true;
				}
				if (Ev.Type == EBattleEventType::DamageDealt && Ev.Source == 0 && Ev.Target == 3
					&& Ev.Element == EBattleElement::Ember && Ev.Affinity == EAffinityResult::Weak)
				{
					bSawWeakDamage = true;
				}
				if (Ev.Type == EBattleEventType::StatusApplied && Ev.Target == 3
					&& Ev.Index == static_cast<int32>(EBattleStatus::Burn) && Ev.Amount == 2)
				{
					bSawStatusApplied = true;
				}
			}
			TestTrue(TEXT("Emitted MPChanged"), bSawMPChanged);
			TestTrue(TEXT("Emitted SpellCast"), bSawSpellCast);
			TestTrue(TEXT("Emitted Weak Ember DamageDealt"), bSawWeakDamage);
			TestTrue(TEXT("Emitted Burn StatusApplied"), bSawStatusApplied);

			// Iselle casts Zephyr Mend (AllAllies heal + Haste 2t)
			TestEqual(TEXT("Iselle active"), Sim.GetActiveCombatant(), 1);
			const int32 BaseSpeedIselle = Sim.GetCombatant(1).Setup.Stats.Speed;
			TestEqual(TEXT("Zephyr Mend ok"), Sim.CastSpell(0, INDEX_NONE), ECommandResult::Ok);
			Sim.ConsumeEvents();
			TestEqual(TEXT("Iselle kept full 2 turns of Haste via bSkipNextEndTick"), Sim.GetCombatant(1).GetStatusTurns(EBattleStatus::Haste), 2);
			TestEqual(TEXT("Dart received Haste 2 turns"), Sim.GetCombatant(0).GetStatusTurns(EBattleStatus::Haste), 2);
			TestTrue(TEXT("EffectiveSpeed boosted by Haste"), Sim.EffectiveSpeed(1) > BaseSpeedIselle);

			// Brannoc uses Moondew Phial on Dart (MP 40 -> 60 capped)
			TestEqual(TEXT("Brannoc active"), Sim.GetActiveCombatant(), 2);
			TestTrue(TEXT("CanUseItemOnTarget RestoreMP on Dart"), Sim.CanUseItemOnTarget(0, 0));
			TestFalse(TEXT("CanUseItemOnTarget RestoreMP rejected on full-MP Brannoc"), Sim.CanUseItemOnTarget(0, 2));
			TestEqual(TEXT("UseItem MoondewPhial ok"), Sim.UseItem(0, 0), ECommandResult::Ok);
			TestEqual(TEXT("Dart MP restored to 60"), Sim.GetCombatant(0).MP, 60);

			// Next Dart turn: Solar Tempest (AllEnemies, 35 MP) hits GaleFoe (Weak) AND EmberFoe (Resist)
			for (int32 Guard = 0; Guard < 32 && Sim.GetActiveCombatant() != 0 && !Sim.IsOver(); ++Guard)
			{
				Sim.Defend();
			}
			TestEqual(TEXT("Dart active for Solar Tempest"), Sim.GetActiveCombatant(), 0);
			Sim.ConsumeEvents();
			TestEqual(TEXT("Solar Tempest AoE ok"), Sim.CastSpell(1, INDEX_NONE), ECommandResult::Ok);
			const TArray<FBattleEvent> AoEEvents = Sim.ConsumeEvents();
			int32 WeakAmt = 0;
			int32 ResistAmt = 0;
			for (const FBattleEvent& Ev : AoEEvents)
			{
				if (Ev.Type == EBattleEventType::DamageDealt && Ev.Source == 0 && Ev.Target == 3 && Ev.Affinity == EAffinityResult::Weak)
				{
					WeakAmt = Ev.Amount;
				}
				if (Ev.Type == EBattleEventType::DamageDealt && Ev.Source == 0 && Ev.Target == 4 && Ev.Affinity == EAffinityResult::Resist)
				{
					ResistAmt = Ev.Amount;
				}
			}
			TestTrue(TEXT("Solar Tempest hit GaleFoe for Weak damage"), WeakAmt > 0);
			TestTrue(TEXT("Solar Tempest hit EmberFoe for Resist damage"), ResistAmt > 0);
			TestTrue(TEXT("Weak damage substantially exceeds Resist damage"), WeakAmt > ResistAmt * 2);
		});

		It(TEXT("enforces InsufficientMP handles SingleAlly spells and applies Ascended Strike elemental affinity"), [this]()
		{
			FBattleSetup Setup = MakeMagicTestSetup(23);
			Setup.Combatants[0].InitialMP = 10; // Less than CinderFlare (20) and SolarTempest (35)
			Setup.Combatants[0].InitialHP = 200; // Injured so SingleAlly heal has observable effect

			FBattleSimulation Sim;
			TestEqual(TEXT("Start ok"), Sim.Start(Setup), ECommandResult::Ok);
			TestEqual(TEXT("Dart started with InitialMP 10"), Sim.GetCombatant(0).MP, 10);

			// Ascend Dart and Iselle
			TestEqual(TEXT("Dart ascends"), Sim.Ascend(), ECommandResult::Ok);
			TestEqual(TEXT("Iselle ascends"), Sim.Ascend(), ECommandResult::Ok);
			TestEqual(TEXT("Brannoc defends"), Sim.Defend(), ECommandResult::Ok);
			Sim.ConsumeEvents();

			// Dart is Ascended but has only 10 MP -> InsufficientMP
			TestEqual(TEXT("Dart active"), Sim.GetActiveCombatant(), 0);
			TestFalse(TEXT("Dart HasAnyCastableSpell false with 10 MP"), Sim.HasAnyCastableSpell());
			TestEqual(TEXT("CastSpell with 10 MP returns InsufficientMP"), Sim.CastSpell(0, 3), ECommandResult::InsufficientMP);

			// Dart uses Ascended Strike against GaleFoe (Ember vs Gale -> Weak)
			TestEqual(TEXT("Dart Ascended Strike ok"), Sim.Attack(3), ECommandResult::Ok);
			Sim.AdvanceTime(5.0);
			const TArray<FBattleEvent> AscendedEvents = Sim.ConsumeEvents();
			bool bSawElementalDialHit = false;
			for (const FBattleEvent& Ev : AscendedEvents)
			{
				if (Ev.Type == EBattleEventType::DamageDealt && Ev.Source == 0 && Ev.Target == 3
					&& Ev.Element == EBattleElement::Ember && Ev.Affinity == EAffinityResult::Weak)
				{
					bSawElementalDialHit = true;
				}
			}
			TestTrue(TEXT("Ascended Strike dealt Weak Ember damage"), bSawElementalDialHit);

			// Iselle casts SingleAlly SoothingBreeze (index 2) on injured Dart (0)
			TestEqual(TEXT("Iselle active"), Sim.GetActiveCombatant(), 1);
			TestEqual(TEXT("SingleAlly rejects enemy target"), Sim.CastSpell(2, 3), ECommandResult::InvalidTarget);
			TestEqual(TEXT("SingleAlly rejects INDEX_NONE"), Sim.CastSpell(2, INDEX_NONE), ECommandResult::InvalidTarget);
			const int32 DartHPBefore = Sim.GetCombatant(0).HP;
			TestEqual(TEXT("Iselle casts SoothingBreeze on Dart"), Sim.CastSpell(2, 0), ECommandResult::Ok);
			TestTrue(TEXT("Dart healed by SingleAlly spell"), Sim.GetCombatant(0).HP > DartHPBefore);
			TestTrue(TEXT("Dart received Barrier from SingleAlly spell"), Sim.GetCombatant(0).HasStatus(EBattleStatus::Barrier));
		});
	});

	Describe(TEXT("Status effect mechanics"), [this]()
	{
		It(TEXT("ticks Burn lethally reduces damage with Barrier lowers defense with Sunder expires Haste and clears statuses on KO"), [this]()
		{
			// 1. Lethal Burn ends battle cleanly with Victory
			FBattleSetup ExactLethalSetup = MakeMagicTestSetup(31);
			ExactLethalSetup.Combatants.RemoveAt(4); // single Gale enemy (index 3)
			ExactLethalSetup.Combatants[3].Stats.MaxHP = 100;
			ExactLethalSetup.Combatants[3].Stats.Speed = 19;
			ExactLethalSetup.Combatants[0].Stats.Attack = 38;
			ExactLethalSetup.Combatants[0].Spells[0].DamageMultiplier = 1.22f; // leaves ~11 HP -> 12 Ember Burn dmg kills!

			FBattleSimulation LethalSim;
			TestEqual(TEXT("LethalSim start ok"), LethalSim.Start(ExactLethalSetup), ECommandResult::Ok);
			LethalSim.Ascend(); // Dart
			LethalSim.ConsumeEvents();
			for (int32 Guard = 0; Guard < 32 && LethalSim.GetActiveCombatant() != 0 && !LethalSim.IsOver(); ++Guard)
			{
				LethalSim.Defend();
			}
			TestEqual(TEXT("Dart active to cast Burn spell"), LethalSim.GetActiveCombatant(), 0);
			LethalSim.ConsumeEvents();
			TestEqual(TEXT("Dart casts Burn spell"), LethalSim.CastSpell(0, 3), ECommandResult::Ok);
			TArray<FBattleEvent> Events = LethalSim.ConsumeEvents();
			for (int32 Guard = 0; Guard < 32 && !LethalSim.IsOver() && LethalSim.GetPhase() == EBattlePhase::AwaitingCommand; ++Guard)
			{
				LethalSim.Defend();
				Events.Append(LethalSim.ConsumeEvents());
			}
			TestTrue(TEXT("LethalSim finished within guard limit"), LethalSim.IsOver());
			bool bSawBurnTick = false;
			for (const FBattleEvent& Ev : Events)
			{
				if (Ev.Type == EBattleEventType::StatusTicked && Ev.Target == 3
					&& Ev.Index == static_cast<int32>(EBattleStatus::Burn)
					&& Ev.Element == EBattleElement::Ember
					&& Ev.Affinity == EAffinityResult::Weak)
				{
					bSawBurnTick = true;
				}
			}
			TestTrue(TEXT("Burn ticked on enemy turn"), bSawBurnTick);
			TestEqual(TEXT("Lethal Burn ended battle in Victory"), LethalSim.GetPhase(), EBattlePhase::Victory);

			// 2. Barrier reduces incoming enemy StrongAttack damage and Enemy StrongAttack applies StrongAttackStatus
			FBattleSetup BarrierSetup = MakeMagicTestSetup(55);
			BarrierSetup.Combatants.RemoveAt(4); // remove EmberFoe
			BarrierSetup.Combatants.RemoveAt(1); // remove Iselle
			BarrierSetup.Combatants.RemoveAt(0); // keep Brannoc (0, Stone, Spd 14) vs GaleFoe (1, Gale, Spd 6)
			BarrierSetup.Combatants[1].Stats.Attack = 80;
			BarrierSetup.Combatants[1].Stats.Speed = 6;
			BarrierSetup.Combatants[1].Behavior.BasicWeight = 0.0f;
			BarrierSetup.Combatants[1].Behavior.StrongWeight = 1.0f;
			BarrierSetup.Combatants[1].StrongAttackStatus = EBattleStatus::Sunder;

			auto RunEnemyStrongAttack = [](const FBattleSetup& Setup, int32& OutDamage, bool& OutAppliedSunder, EAffinityResult& OutAffinity)
			{
				OutDamage = 0;
				OutAppliedSunder = false;
				OutAffinity = EAffinityResult::Neutral;
				FBattleSimulation Sim;
				Sim.Start(Setup);
				Sim.ConsumeEvents();
				// Tick 8: Brannoc Ascends; Tick 15: Brannoc casts EarthenAegis (with or without Barrier); Tick 17: GaleFoe StrongAttacks
				Sim.Ascend();
				Sim.ConsumeEvents();
				Sim.CastSpell(0, INDEX_NONE);
				for (const FBattleEvent& Ev : Sim.ConsumeEvents())
				{
					if (Ev.Type == EBattleEventType::DamageDealt && Ev.Source == 1 && Ev.Target == 0 && OutDamage == 0)
					{
						OutDamage = Ev.Amount;
						OutAffinity = Ev.Affinity;
					}
					if (Ev.Type == EBattleEventType::StatusApplied && Ev.Source == 1 && Ev.Target == 0
						&& Ev.Index == static_cast<int32>(EBattleStatus::Sunder))
					{
						OutAppliedSunder = true;
					}
				}
			};

			FBattleSetup NoBarrierSetup = BarrierSetup;
			NoBarrierSetup.Combatants[0].Spells[0].InflictStatus = EBattleStatus::None;

			int32 NoBarrierDmg = 0;
			bool bNoBarrierSunder = false;
			EAffinityResult NoBarrierAffinity = EAffinityResult::Neutral;
			int32 BarrierDmg = 0;
			bool bBarrierSunder = false;
			EAffinityResult BarrierAffinity = EAffinityResult::Neutral;
			RunEnemyStrongAttack(NoBarrierSetup, NoBarrierDmg, bNoBarrierSunder, NoBarrierAffinity);
			RunEnemyStrongAttack(BarrierSetup, BarrierDmg, bBarrierSunder, BarrierAffinity);
			TestTrue(TEXT("Enemy StrongAttack applied Sunder"), bNoBarrierSunder && bBarrierSunder);
			TestEqual(TEXT("Enemy Gale StrongAttack hit Stone hero for Weak affinity"), BarrierAffinity, EAffinityResult::Weak);
			const int32 ExpectedBarrierDmg = FMath::Max(1, FMath::RoundToInt(static_cast<float>(NoBarrierDmg) * BattleRules::BarrierDamageMultiplier));
			TestTrue(TEXT("Barrier reduced enemy StrongAttack damage"), BarrierDmg > 0 && BarrierDmg < NoBarrierDmg);
			TestEqual(TEXT("Barrier applied exact 0_65x mitigation"), BarrierDmg, ExpectedBarrierDmg);

			// 3. Sunder lowers EffectiveDefense (increasing subsequent damage) and Haste expires cleanly after 2 turns
			FBattleSetup SunderSetup = MakeMagicTestSetup(77);
			SunderSetup.Combatants.RemoveAt(4);
			SunderSetup.Combatants[3].Stats.Defense = 100;
			SunderSetup.Combatants[3].Stats.MaxHP = 2000;
			SunderSetup.Combatants[0].Stats.Attack = 150;

			auto MeasureDartAttackAfterIselleAction = [this](const FBattleSetup& BaseSetup, bool bApplySunder, bool& OutTargetHadSunder) -> int32
			{
				FBattleSetup RunSetup = BaseSetup;
				if (!bApplySunder)
				{
					RunSetup.Combatants[1].Spells[1].InflictStatus = EBattleStatus::None;
				}

				FBattleSimulation SunderSim;
				TestEqual(TEXT("SunderSim start ok"), SunderSim.Start(RunSetup), ECommandResult::Ok);
				TestEqual(TEXT("Dart defends"), SunderSim.Defend(), ECommandResult::Ok);
				TestEqual(TEXT("Iselle ascends"), SunderSim.Ascend(), ECommandResult::Ok);
				TestEqual(TEXT("Brannoc defends"), SunderSim.Defend(), ECommandResult::Ok);
				TestEqual(TEXT("Dart defends before Iselle spell"), SunderSim.Defend(), ECommandResult::Ok);
				SunderSim.ConsumeEvents();
				TestEqual(TEXT("Iselle active to cast TempestLance"), SunderSim.GetActiveCombatant(), 1);
				// Both control and Sunder runs cast TempestLance (1, 3) so RNG variance rolls stay identical
				TestEqual(TEXT("Iselle casts TempestLance"), SunderSim.CastSpell(1, 3), ECommandResult::Ok);
				for (int32 SunderGuard = 0; SunderGuard < 32 && SunderSim.GetActiveCombatant() != 0 && !SunderSim.IsOver(); ++SunderGuard)
				{
					SunderSim.Defend();
				}
				TestEqual(TEXT("Dart active for follow-up attack"), SunderSim.GetActiveCombatant(), 0);
				OutTargetHadSunder = SunderSim.GetCombatant(3).HasStatus(EBattleStatus::Sunder);
				SunderSim.ConsumeEvents();
				TestEqual(TEXT("Dart attacks target"), SunderSim.Attack(3), ECommandResult::Ok);
				SunderSim.AdvanceTime(3.0);
				for (const FBattleEvent& SunderEv : SunderSim.ConsumeEvents())
				{
					if (SunderEv.Type == EBattleEventType::DamageDealt && SunderEv.Source == 0 && SunderEv.Target == 3)
					{
						return SunderEv.Amount;
					}
				}
				return 0;
			};

			bool bControlHadSunder = true;
			bool bSunderedHadSunder = false;
			const int32 UnSunderedDmg = MeasureDartAttackAfterIselleAction(SunderSetup, false, bControlHadSunder);
			const int32 SunderedDmg = MeasureDartAttackAfterIselleAction(SunderSetup, true, bSunderedHadSunder);
			TestFalse(TEXT("Control target does not have Sunder"), bControlHadSunder);
			TestTrue(TEXT("Sundered target has Sunder before Dart attacks"), bSunderedHadSunder);
			TestTrue(TEXT("Un-sundered control attack dealt positive damage"), UnSunderedDmg > 0);
			TestTrue(TEXT("Sunder increased physical damage against high-defense target"), SunderedDmg > UnSunderedDmg);

			// Verify Haste expires cleanly after 2 turns and restores base EffectiveSpeed
			FBattleSetup HasteSetup = MakeMagicTestSetup(88);
			FBattleSimulation HasteSim;
			HasteSim.Start(HasteSetup);
			const int32 BaseSpeedIselle = HasteSim.GetCombatant(1).Setup.Stats.Speed;
			HasteSim.Defend(); // Dart
			HasteSim.Ascend(); // Iselle
			HasteSim.Defend(); // Brannoc
			for (int32 Guard = 0; Guard < 32 && HasteSim.GetActiveCombatant() != 1 && !HasteSim.IsOver(); ++Guard)
			{
				HasteSim.Defend();
			}
			TestEqual(TEXT("Iselle active to cast ZephyrMend"), HasteSim.GetActiveCombatant(), 1);
			HasteSim.ConsumeEvents();
			TestEqual(TEXT("Iselle casts ZephyrMend"), HasteSim.CastSpell(0, INDEX_NONE), ECommandResult::Ok);
			TestEqual(TEXT("Iselle Haste turns is 2 after casting turn"), HasteSim.GetCombatant(1).GetStatusTurns(EBattleStatus::Haste), 2);
			TestTrue(TEXT("Iselle speed boosted while Hasted"), HasteSim.EffectiveSpeed(1) > BaseSpeedIselle);

			bool bSawIselleHasteExpired = false;
			int32 IselleTurnsAfterCast = 0;
			for (int32 Step = 0; Step < 25 && !bSawIselleHasteExpired && !HasteSim.IsOver(); ++Step)
			{
				const bool bIselleTurn = (HasteSim.GetActiveCombatant() == 1);
				HasteSim.Defend();
				if (bIselleTurn)
				{
					++IselleTurnsAfterCast;
				}
				for (const FBattleEvent& Ev : HasteSim.ConsumeEvents())
				{
					if (Ev.Type == EBattleEventType::StatusExpired && Ev.Target == 1
						&& Ev.Index == static_cast<int32>(EBattleStatus::Haste))
					{
						bSawIselleHasteExpired = true;
					}
				}
			}
			TestTrue(TEXT("Iselle Haste expired"), bSawIselleHasteExpired);
			TestEqual(TEXT("Iselle Haste lasted exactly 2 full turns"), IselleTurnsAfterCast, 2);
			TestFalse(TEXT("Iselle no longer has Haste"), HasteSim.GetCombatant(1).HasStatus(EBattleStatus::Haste));
			TestEqual(TEXT("Iselle EffectiveSpeed restored to base"), HasteSim.EffectiveSpeed(1), BaseSpeedIselle);

			// 4. KO clears ActiveStatuses and resets speed
			FBattleSetup KoSetup = MakeMagicTestSetup(99);
			KoSetup.Combatants.RemoveAt(4); // remove EmberFoe
			KoSetup.Combatants.RemoveAt(2); // remove Brannoc
			KoSetup.Combatants.RemoveAt(0); // keep only Iselle (0) and GaleFoe (1)
			KoSetup.Combatants[0].Stats.MaxHP = 50;
			KoSetup.Combatants[1].Stats.Attack = 600;
			KoSetup.Combatants[1].Stats.Speed = 6;
			FBattleSimulation KoSim;
			TestEqual(TEXT("KoSim start ok"), KoSim.Start(KoSetup), ECommandResult::Ok);
			KoSim.Ascend(); // Iselle
			TestEqual(TEXT("Iselle casts ZephyrMend before KO"), KoSim.CastSpell(0, INDEX_NONE), ECommandResult::Ok);
			TestTrue(TEXT("Iselle has Haste after cast"), KoSim.GetCombatant(0).HasStatus(EBattleStatus::Haste));
			// Next Iselle turn defends (Haste 2 -> 1), then GaleFoe (600 Atk) KOs Iselle while Hasted
			for (int32 Guard = 0; Guard < 6 && KoSim.GetCombatant(0).IsAlive() && !KoSim.IsOver(); ++Guard)
			{
				KoSim.Defend();
			}
			TestFalse(TEXT("Iselle was KO'd"), KoSim.GetCombatant(0).IsAlive());
			TestTrue(TEXT("Iselle ActiveStatuses cleared on KO"), KoSim.GetCombatant(0).ActiveStatuses.IsEmpty());
			TestEqual(TEXT("Iselle EffectiveSpeed reset on KO"), KoSim.EffectiveSpeed(0), KoSim.GetCombatant(0).Setup.Stats.Speed);
		});

		It(TEXT("updates PreviewTurnOrder when Haste overtakes a faster combatant and restores order on expiry"), [this]()
		{
			// Iselle (0, Speed 18 -> Hasted 23) vs GaleFoe (1, Speed 20): GaleFoe is slightly faster un-hasted, slower while Hasted.
			FBattleSetup Setup = MakeMagicTestSetup(101);
			Setup.Combatants.RemoveAt(4); // remove EmberFoe
			Setup.Combatants.RemoveAt(2); // remove Brannoc
			Setup.Combatants.RemoveAt(0); // keep Iselle (0) and GaleFoe (1)
			Setup.Combatants[0].Stats.MaxHP = 2000;
			Setup.Combatants[0].Stats.Speed = 18;
			Setup.Combatants[1].Stats.MaxHP = 2000;
			Setup.Combatants[1].Stats.Attack = 10;
			Setup.Combatants[1].Stats.Speed = 20;

			auto CountTurns = [](const TArray<int32>& Order, int32 CombatantIndex) -> int32
			{
				int32 Count = 0;
				for (int32 Slot : Order)
				{
					if (Slot == CombatantIndex)
					{
						++Count;
					}
				}
				return Count;
			};

			FBattleSimulation Sim;
			TestEqual(TEXT("Haste overtaking sim start ok"), Sim.Start(Setup), ECommandResult::Ok);
			TestEqual(TEXT("Iselle active after faster enemy opening turn"), Sim.GetActiveCombatant(), 0);
			Sim.ConsumeEvents();

			const TArray<int32> PreviewBefore = Sim.PreviewTurnOrder(20);
			TestEqual(TEXT("PreviewBefore has 20 entries"), PreviewBefore.Num(), 20);
			TestEqual(TEXT("Faster enemy acts ahead of Iselle before Haste"), PreviewBefore[0], 1);
			TestTrue(
				TEXT("Faster enemy has more previewed turns than Iselle before Haste"),
				CountTurns(PreviewBefore, 1) > CountTurns(PreviewBefore, 0));

			// Ascend Iselle and cast ZephyrMend (Haste 2 turns -> Speed 18 -> 23)
			TestEqual(TEXT("Iselle ascends"), Sim.Ascend(), ECommandResult::Ok);
			TestEqual(TEXT("Iselle active to cast ZephyrMend"), Sim.GetActiveCombatant(), 0);
			TestEqual(TEXT("Iselle casts ZephyrMend"), Sim.CastSpell(0, INDEX_NONE), ECommandResult::Ok);
			Sim.ConsumeEvents();

			TestTrue(TEXT("Iselle has Haste"), Sim.GetCombatant(0).HasStatus(EBattleStatus::Haste));
			TestEqual(TEXT("Iselle EffectiveSpeed boosted to 23"), Sim.EffectiveSpeed(0), 23);
			TestEqual(TEXT("Iselle active on Hasted turn 1"), Sim.GetActiveCombatant(), 0);

			const TArray<int32> PreviewWhileHasted = Sim.PreviewTurnOrder(20);
			TestEqual(TEXT("PreviewWhileHasted has 20 entries"), PreviewWhileHasted.Num(), 20);
			TestEqual(TEXT("Hasted Iselle overtakes faster enemy in PreviewTurnOrder"), PreviewWhileHasted[0], 0);
			TestTrue(
				TEXT("Hasted Iselle has more previewed turns than enemy"),
				CountTurns(PreviewWhileHasted, 0) > CountTurns(PreviewWhileHasted, 1));

			// Defend twice so 2-turn Haste expires and reverts timeline speed back to 18
			bool bSawHasteExpired = false;
			for (int32 Guard = 0; Guard < 8 && !bSawHasteExpired && !Sim.IsOver(); ++Guard)
			{
				TestEqual(TEXT("Iselle defends during Haste"), Sim.Defend(), ECommandResult::Ok);
				for (const FBattleEvent& Ev : Sim.ConsumeEvents())
				{
					if (Ev.Type == EBattleEventType::StatusExpired
						&& Ev.Target == 0
						&& Ev.Index == static_cast<int32>(EBattleStatus::Haste))
					{
						bSawHasteExpired = true;
					}
				}
			}
			TestTrue(TEXT("Haste expired cleanly"), bSawHasteExpired);
			TestFalse(TEXT("Iselle no longer Hasted"), Sim.GetCombatant(0).HasStatus(EBattleStatus::Haste));
			TestEqual(TEXT("Iselle EffectiveSpeed restored to 18"), Sim.EffectiveSpeed(0), 18);

			const TArray<int32> PreviewAfterExpiry = Sim.PreviewTurnOrder(20);
			TestEqual(TEXT("PreviewAfterExpiry has 20 entries"), PreviewAfterExpiry.Num(), 20);
			TestEqual(TEXT("Faster enemy acts ahead of Iselle again after Haste expires"), PreviewAfterExpiry[0], 1);
			TestTrue(
				TEXT("Faster enemy regains turn-order share after Haste expires"),
				CountTurns(PreviewAfterExpiry, 1) > CountTurns(PreviewAfterExpiry, 0));
			TestTrue(TEXT("PreviewTurnOrder matches original pre-Haste order"), PreviewAfterExpiry == PreviewBefore);
		});
	});

	Describe(TEXT("Setup validation for MP and spells"), [this]()
	{
		It(TEXT("rejects invalid MaxMP InitialMP and spell specifications"), [this]()
		{
			TArray<FString> Errors;

			FBattleSetup BadMaxMP = MakeMagicTestSetup(1);
			BadMaxMP.Combatants[0].Stats.MaxMP = -1;
			TestFalse(TEXT("Negative MaxMP fails validation"), FBattleSetupValidator::Validate(BadMaxMP, Errors));

			FBattleSetup BadInitMP = MakeMagicTestSetup(1);
			BadInitMP.Combatants[0].InitialMP = 999;
			TestFalse(TEXT("InitialMP exceeding MaxMP fails validation"), FBattleSetupValidator::Validate(BadInitMP, Errors));

			FBattleSetup BadSpellCost = MakeMagicTestSetup(1);
			BadSpellCost.Combatants[0].Spells[0].MPCost = -5;
			TestFalse(TEXT("Negative spell MPCost fails validation"), FBattleSetupValidator::Validate(BadSpellCost, Errors));

			FBattleSetup BadSpellId = MakeMagicTestSetup(1);
			BadSpellId.Combatants[0].Spells[0].Id = NAME_None;
			TestFalse(TEXT("None spell Id fails validation"), FBattleSetupValidator::Validate(BadSpellId, Errors));

			FBattleSetup DupSpellId = MakeMagicTestSetup(1);
			DupSpellId.Combatants[0].Spells[1].Id = DupSpellId.Combatants[0].Spells[0].Id;
			TestFalse(TEXT("Duplicate spell Id fails validation"), FBattleSetupValidator::Validate(DupSpellId, Errors));

			FBattleSetup NoEffectSpell = MakeMagicTestSetup(1);
			NoEffectSpell.Combatants[0].Spells[0].DamageMultiplier = 0.0f;
			NoEffectSpell.Combatants[0].Spells[0].HealAmount = 0;
			NoEffectSpell.Combatants[0].Spells[0].InflictStatus = EBattleStatus::None;
			TestFalse(TEXT("No-effect spell fails validation"), FBattleSetupValidator::Validate(NoEffectSpell, Errors));

			FBattleSetup BadStatusTurns = MakeMagicTestSetup(1);
			BadStatusTurns.Combatants[0].Spells[0].StatusTurns = 0;
			TestFalse(TEXT("Non-positive StatusTurns with InflictStatus fails validation"), FBattleSetupValidator::Validate(BadStatusTurns, Errors));
		});
	});
}

#endif
