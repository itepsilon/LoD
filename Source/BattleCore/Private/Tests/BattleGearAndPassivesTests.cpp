#include "BattleGear.h"
#include "BattleSetupValidator.h"
#include "BattleSimulation.h"
#include "BattleTestFixtures.h"
#include "BattleTestFlags.h"
#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	FBattleSetup MakeDuelSetup(int32 NumBeats, int32 EnemyMaxHP)
	{
		FBattleSetup Setup = BattleTestFixtures::MakeOneVsOne();
		Setup.Combatants[0].ChainStrike.Beats.Reset();
		for (int32 BeatIndex = 0; BeatIndex < FMath::Max(1, NumBeats); ++BeatIndex)
		{
			FBeatDefinition& Beat = Setup.Combatants[0].ChainStrike.Beats.AddDefaulted_GetRef();
			Beat.TargetTime = 0.5 + 0.5 * static_cast<double>(BeatIndex);
			Beat.PerfectWindow = 0.05;
			Beat.GoodWindow = 0.12;
			Beat.DamageMultiplier = 1.0f;
			Beat.SpiritGain = 10;
		}
		Setup.Combatants[1].Stats.MaxHP = EnemyMaxHP;
		return Setup;
	}
}

BEGIN_DEFINE_SPEC(
	FBattleGearAndPassivesSpec,
	"Ascendant.BattleCore.GearAndPassives",
	BATTLECORE_TEST_FLAGS)
END_DEFINE_SPEC(FBattleGearAndPassivesSpec)

void FBattleGearAndPassivesSpec::Define()
{
	Describe(TEXT("FCombatantPassives and FHeroGearLoadout"), [this]()
	{
		It(TEXT("composes elemental wards and status immunities via bitmasks and ignores None"), [this]()
		{
			FCombatantPassives Passives;
			TestFalse(TEXT("Default has no Ember ward"), Passives.HasElementWard(EBattleElement::Ember));
			TestFalse(TEXT("Default has no Burn immunity"), Passives.IsImmuneToStatus(EBattleStatus::Burn));
			TestFalse(TEXT("HasElementWard ignores None"), Passives.HasElementWard(EBattleElement::None));
			TestFalse(TEXT("IsImmuneToStatus ignores None"), Passives.IsImmuneToStatus(EBattleStatus::None));

			Passives.AddElementWard(EBattleElement::None);
			Passives.AddStatusImmunity(EBattleStatus::None);
			TestEqual(TEXT("None ward leaves mask zero"), Passives.WardElementMask, static_cast<uint8>(0));
			TestEqual(TEXT("None immunity leaves mask zero"), Passives.ImmuneStatusMask, static_cast<uint8>(0));

			Passives.AddElementWard(EBattleElement::Stone);
			Passives.AddElementWard(EBattleElement::Ember);
			Passives.AddStatusImmunity(EBattleStatus::Burn);
			Passives.AddStatusImmunity(EBattleStatus::Sunder);

			TestTrue(TEXT("Has Stone ward"), Passives.HasElementWard(EBattleElement::Stone));
			TestTrue(TEXT("Has Ember ward"), Passives.HasElementWard(EBattleElement::Ember));
			TestFalse(TEXT("Does not have Gale ward"), Passives.HasElementWard(EBattleElement::Gale));
			TestTrue(TEXT("Immune to Burn"), Passives.IsImmuneToStatus(EBattleStatus::Burn));
			TestTrue(TEXT("Immune to Sunder"), Passives.IsImmuneToStatus(EBattleStatus::Sunder));
			TestFalse(TEXT("Not immune to Barrier"), Passives.IsImmuneToStatus(EBattleStatus::Barrier));

			FHeroGearLoadout Loadout;
			TestEqual(TEXT("Default Weapon slot is None"), Loadout.GetSlot(EBattleGearSlot::Weapon), FName(NAME_None));
			TestEqual(TEXT("Default Armor slot is None"), Loadout.GetSlot(EBattleGearSlot::Armor), FName(NAME_None));
			TestEqual(TEXT("Default Relic slot is None"), Loadout.GetSlot(EBattleGearSlot::Relic), FName(NAME_None));

			Loadout.SetSlot(EBattleGearSlot::Weapon, TEXT("SunforgedBroadblade"));
			Loadout.SetSlot(EBattleGearSlot::Armor, TEXT("StonewardHauberk"));
			Loadout.SetSlot(EBattleGearSlot::Relic, TEXT("CinderwardTalisman"));
			TestEqual(TEXT("Weapon slot matches"), Loadout.GetSlot(EBattleGearSlot::Weapon), FName(TEXT("SunforgedBroadblade")));
			TestEqual(TEXT("Armor slot matches"), Loadout.GetSlot(EBattleGearSlot::Armor), FName(TEXT("StonewardHauberk")));
			TestEqual(TEXT("Relic slot matches"), Loadout.GetSlot(EBattleGearSlot::Relic), FName(TEXT("CinderwardTalisman")));
		});

		It(TEXT("rejects invalid passive multipliers in BattleSetupValidator"), [this]()
		{
			FBattleSetup Setup = MakeDuelSetup(1, 100);
			Setup.Combatants[0].Passives.SpiritGainMultiplier = 0.5f;
			TArray<FString> Errors;
			TestFalse(TEXT("SpiritGainMultiplier below 1 rejected"), FBattleSetupValidator::Validate(Setup, Errors));

			Setup = MakeDuelSetup(1, 100);
			Setup.Combatants[0].Passives.SpellPowerMultiplier = 0.0f;
			Errors.Reset();
			TestFalse(TEXT("SpellPowerMultiplier below 1 rejected"), FBattleSetupValidator::Validate(Setup, Errors));

			Setup = MakeDuelSetup(1, 100);
			Setup.Combatants[0].Passives.SpiritGainMultiplier = std::numeric_limits<float>::quiet_NaN();
			Errors.Reset();
			TestFalse(TEXT("NaN SpiritGainMultiplier rejected"), FBattleSetupValidator::Validate(Setup, Errors));

			Setup = MakeDuelSetup(1, 100);
			Setup.Combatants[0].Passives.SpiritGainMultiplier = std::numeric_limits<float>::infinity();
			Errors.Reset();
			TestFalse(TEXT("Infinite SpiritGainMultiplier rejected"), FBattleSetupValidator::Validate(Setup, Errors));

			Setup = MakeDuelSetup(1, 100);
			Setup.Combatants[0].Passives.SpellPowerMultiplier = std::numeric_limits<float>::quiet_NaN();
			Errors.Reset();
			TestFalse(TEXT("NaN SpellPowerMultiplier rejected"), FBattleSetupValidator::Validate(Setup, Errors));

			Setup = MakeDuelSetup(1, 100);
			Setup.Combatants[0].Passives.SpellPowerMultiplier = std::numeric_limits<float>::infinity();
			Errors.Reset();
			TestFalse(TEXT("Infinite SpellPowerMultiplier rejected"), FBattleSetupValidator::Validate(Setup, Errors));

			Setup = MakeDuelSetup(1, 100);
			Setup.Combatants[0].Passives.SpiritGainMultiplier = 1.25f;
			Setup.Combatants[0].Passives.SpellPowerMultiplier = 1.25f;
			Errors.Reset();
			TestTrue(TEXT("Valid passive multipliers accepted"), FBattleSetupValidator::Validate(Setup, Errors));
		});
	});

	Describe(TEXT("Four deterministic combat passive hooks"), [this]()
	{
		It(TEXT("reduces incoming warded elemental damage by 35 percent and stacks with Barrier"), [this]()
		{
			auto RunEnemyStrongHit = [this](bool bWardStone, bool bApplyBarrier, EBattleElement EnemyElement, bool* bOutHadBarrier = nullptr) -> int32
			{
				FBattleSetup Setup = MakeDuelSetup(1, 500);
				Setup.Settings.Seed = 77;
				Setup.Combatants[0].Stats.MaxHP = 900;
				Setup.Combatants[0].Stats.Defense = 20;
				Setup.Combatants[0].Stats.Speed = 10;
				Setup.Combatants[0].Element = EBattleElement::Ember;
				if (bWardStone)
				{
					Setup.Combatants[0].Passives.AddElementWard(EBattleElement::Stone);
				}
				if (bApplyBarrier)
				{
					FBattleSpellSpec Aegis;
					Aegis.Id = TEXT("TestAegis");
					Aegis.Element = EBattleElement::Stone;
					Aegis.Target = EBattleSpellTarget::SingleAlly;
					Aegis.MPCost = 10;
					Aegis.InflictStatus = EBattleStatus::Barrier;
					Aegis.StatusTurns = 2;
					Setup.Combatants[0].Stats.MaxMP = 50;
					Setup.Combatants[0].InitialSpirit = BattleRules::MaxSpirit;
					Setup.Combatants[0].Spells.Add(Aegis);
					// Speed 50 vs enemy Speed 20 guarantees Hero acts at tick 2 (Ascend) and tick 4 (CastSpell)
					// before Enemy attacks at tick 5 with Barrier active.
					Setup.Combatants[0].Stats.Speed = 50;
				}

				Setup.Combatants[1].Stats.Attack = 120;
				Setup.Combatants[1].Stats.Speed = 20;
				Setup.Combatants[1].Element = EnemyElement;
				Setup.Combatants[1].Behavior.BasicWeight = 0.0f;
				Setup.Combatants[1].Behavior.StrongWeight = 1.0f;
				Setup.Combatants[1].Behavior.BuffWeight = 0.0f;

				FBattleSimulation Sim;
				TestEqual(TEXT("Ward duel Sim Start Ok"), Sim.Start(Setup), ECommandResult::Ok);
				TArray<FBattleEvent> Events = Sim.ConsumeEvents();
				if (bApplyBarrier)
				{
					TestEqual(TEXT("Ward duel Ascend Ok"), Sim.Ascend(), ECommandResult::Ok);
					Events.Append(Sim.ConsumeEvents());
					TestEqual(TEXT("Ward duel CastSpell Barrier Ok"), Sim.CastSpell(0, 0), ECommandResult::Ok);
					Events.Append(Sim.ConsumeEvents());
					if (bOutHadBarrier)
					{
						*bOutHadBarrier = Sim.GetCombatant(0).HasStatus(EBattleStatus::Barrier);
					}
				}
				for (const FBattleEvent& Ev : Events)
				{
					if (Ev.Type == EBattleEventType::DamageDealt && Ev.Source == 1 && Ev.Target == 0)
					{
						return Ev.Amount;
					}
				}
				return 0;
			};

			bool bHadBarrierOnly = false;
			bool bHadBarrierAndWard = false;
			const int32 UnwardedStone = RunEnemyStrongHit(false, false, EBattleElement::Stone);
			const int32 WardedStone = RunEnemyStrongHit(true, false, EBattleElement::Stone);
			const int32 UnwardedEmber = RunEnemyStrongHit(false, false, EBattleElement::Ember);
			const int32 WrongWardEmber = RunEnemyStrongHit(true, false, EBattleElement::Ember);
			const int32 BarrierOnly = RunEnemyStrongHit(false, true, EBattleElement::Stone, &bHadBarrierOnly);
			const int32 BarrierAndWard = RunEnemyStrongHit(true, true, EBattleElement::Stone, &bHadBarrierAndWard);

			TestTrue(TEXT("Baseline Stone damage positive"), UnwardedStone > 50);
			TestEqual(
				TEXT("Stone Ward applies 0_65 multiplier"),
				WardedStone,
				FMath::Max(1, FMath::RoundToInt(static_cast<float>(UnwardedStone) * BattleRules::ElementWardDamageMultiplier)));
			TestEqual(TEXT("Stone Ward does not reduce Ember attack"), WrongWardEmber, UnwardedEmber);
			TestTrue(TEXT("Barrier active during BarrierOnly hit"), bHadBarrierOnly);
			TestTrue(TEXT("Barrier active during BarrierAndWard hit"), bHadBarrierAndWard);
			TestTrue(TEXT("Barrier and Stone Ward stack below Barrier alone"), BarrierAndWard < BarrierOnly);
			TestEqual(
				TEXT("Barrier and Stone Ward stack multiplicatively"),
				BarrierAndWard,
				FMath::Max(1, FMath::RoundToInt(static_cast<float>(BarrierOnly) * BattleRules::ElementWardDamageMultiplier)));
		});

		It(TEXT("blocks immune status effects and emits StatusResisted while allowing non-immune statuses"), [this]()
		{
			FBattleSetup Setup = MakeDuelSetup(1, 500);
			Setup.Settings.Seed = 19;
			Setup.Combatants[0].Stats.MaxHP = 900;
			Setup.Combatants[0].Stats.Speed = 8;
			Setup.Combatants[0].Passives.AddStatusImmunity(EBattleStatus::Burn);

			Setup.Combatants[1].Stats.Attack = 40;
			Setup.Combatants[1].Stats.Speed = 20;
			Setup.Combatants[1].Element = EBattleElement::Ember;
			Setup.Combatants[1].Behavior.BasicWeight = 0.0f;
			Setup.Combatants[1].Behavior.StrongWeight = 1.0f;
			Setup.Combatants[1].Behavior.BuffWeight = 0.0f;
			Setup.Combatants[1].StrongAttackStatus = EBattleStatus::Burn;

			FBattleSimulation Sim;
			TestEqual(TEXT("Battle started"), Sim.Start(Setup), ECommandResult::Ok);
			const TArray<FBattleEvent> Events = Sim.ConsumeEvents();

			bool bSawBurnResisted = false;
			bool bSawBurnApplied = false;
			for (const FBattleEvent& Ev : Events)
			{
				if (Ev.Type == EBattleEventType::StatusResisted && Ev.Source == 1 && Ev.Target == 0
					&& static_cast<EBattleStatus>(Ev.Index) == EBattleStatus::Burn)
				{
					bSawBurnResisted = true;
				}
				if (Ev.Type == EBattleEventType::StatusApplied && Ev.Target == 0
					&& static_cast<EBattleStatus>(Ev.Index) == EBattleStatus::Burn)
				{
					bSawBurnApplied = true;
				}
			}

			TestTrue(TEXT("Emitted StatusResisted for Burn"), bSawBurnResisted);
			TestFalse(TEXT("Did not emit StatusApplied for Burn"), bSawBurnApplied);
			TestFalse(TEXT("Hero does not carry Burn status"), Sim.GetCombatant(0).HasStatus(EBattleStatus::Burn));

			// Non-immune status (Sunder) still lands normally on a Burn-immune hero.
			FBattleSetup NonImmuneSetup = Setup;
			NonImmuneSetup.Combatants[1].StrongAttackStatus = EBattleStatus::Sunder;
			FBattleSimulation NonImmuneSim;
			TestEqual(TEXT("Non-immune battle started"), NonImmuneSim.Start(NonImmuneSetup), ECommandResult::Ok);
			const TArray<FBattleEvent> NonImmuneEvents = NonImmuneSim.ConsumeEvents();
			bool bSawSunderApplied = false;
			bool bSawSunderResisted = false;
			for (const FBattleEvent& Ev : NonImmuneEvents)
			{
				if (Ev.Type == EBattleEventType::StatusApplied && Ev.Source == 1 && Ev.Target == 0
					&& static_cast<EBattleStatus>(Ev.Index) == EBattleStatus::Sunder)
				{
					bSawSunderApplied = true;
				}
				if (Ev.Type == EBattleEventType::StatusResisted && Ev.Target == 0
					&& static_cast<EBattleStatus>(Ev.Index) == EBattleStatus::Sunder)
				{
					bSawSunderResisted = true;
				}
			}
			TestTrue(TEXT("Emitted StatusApplied for non-immune Sunder"), bSawSunderApplied);
			TestFalse(TEXT("Did not emit StatusResisted for Sunder"), bSawSunderResisted);
			TestTrue(TEXT("Hero carries non-immune Sunder status"), NonImmuneSim.GetCombatant(0).HasStatus(EBattleStatus::Sunder));
		});

		It(TEXT("scales Chain Strike Spirit gain with Spirit Surge"), [this]()
		{
			auto MeasureChainSpirit = [this](float SpiritMultiplier) -> int32
			{
				FBattleSetup Setup = MakeDuelSetup(1, 900);
				Setup.Settings.Seed = 11;
				Setup.Settings.bAutoStrike = true;
				Setup.Combatants[0].Stats.Speed = 30;
				Setup.Combatants[0].ChainStrike.Beats[0].SpiritGain = 20;
				Setup.Combatants[0].Passives.SpiritGainMultiplier = SpiritMultiplier;
				Setup.Combatants[1].Stats.Speed = 5;

				FBattleSimulation Sim;
				TestEqual(TEXT("SpiritSurge Sim Start Ok"), Sim.Start(Setup), ECommandResult::Ok);
				Sim.ConsumeEvents();
				TestEqual(TEXT("SpiritSurge Attack Ok"), Sim.Attack(1), ECommandResult::Ok);
				Sim.AdvanceTime(5.0);
				return Sim.GetCombatant(0).Spirit;
			};

			const int32 BaseSpirit = MeasureChainSpirit(1.0f);
			const int32 SurgedSpirit = MeasureChainSpirit(1.25f);
			TestEqual(TEXT("Base beat grants 20 SP"), BaseSpirit, 20);
			TestEqual(TEXT("25 percent Spirit Surge grants 25 SP"), SurgedSpirit, 25);
		});

		It(TEXT("scales Ascended Spell damage and heal amount with Spell Focus"), [this]()
		{
			auto RunSpellDamage = [this](float SpellMultiplier) -> int32
			{
				FBattleSetup Setup = MakeDuelSetup(1, 900);
				Setup.Settings.Seed = 41;
				Setup.Combatants[0].Stats.Attack = 60;
				Setup.Combatants[0].Stats.MaxMP = 80;
				Setup.Combatants[0].Stats.Speed = 30;
				Setup.Combatants[0].InitialSpirit = BattleRules::MaxSpirit;
				Setup.Combatants[0].Passives.SpellPowerMultiplier = SpellMultiplier;

				FBattleSpellSpec Flare;
				Flare.Id = TEXT("CinderFlare");
				Flare.Element = EBattleElement::Ember;
				Flare.Target = EBattleSpellTarget::SingleEnemy;
				Flare.MPCost = 20;
				Flare.DamageMultiplier = 1.85f;
				Setup.Combatants[0].Spells.Add(Flare);

				Setup.Combatants[1].Stats.Defense = 15;
				Setup.Combatants[1].Stats.Speed = 5;

				FBattleSimulation Sim;
				TestEqual(TEXT("SpellDamage Sim Start Ok"), Sim.Start(Setup), ECommandResult::Ok);
				Sim.ConsumeEvents();
				TestEqual(TEXT("SpellDamage Ascend Ok"), Sim.Ascend(), ECommandResult::Ok);
				Sim.ConsumeEvents();
				TestEqual(TEXT("SpellDamage CastSpell Ok"), Sim.CastSpell(0, 1), ECommandResult::Ok);
				for (const FBattleEvent& Ev : Sim.ConsumeEvents())
				{
					if (Ev.Type == EBattleEventType::DamageDealt && Ev.Source == 0 && Ev.Target == 1)
					{
						return Ev.Amount;
					}
				}
				return 0;
			};

			auto RunSpellHeal = [this](float SpellMultiplier) -> int32
			{
				FBattleSetup Setup = MakeDuelSetup(1, 900);
				Setup.Settings.Seed = 41;
				Setup.Combatants[0].Stats.MaxHP = 500;
				Setup.Combatants[0].InitialHP = 100;
				Setup.Combatants[0].Stats.MaxMP = 80;
				Setup.Combatants[0].Stats.Speed = 30;
				Setup.Combatants[0].InitialSpirit = BattleRules::MaxSpirit;
				Setup.Combatants[0].Passives.SpellPowerMultiplier = SpellMultiplier;

				FBattleSpellSpec Mend;
				Mend.Id = TEXT("ZephyrMend");
				Mend.Element = EBattleElement::Gale;
				Mend.Target = EBattleSpellTarget::SingleAlly;
				Mend.MPCost = 18;
				Mend.HealAmount = 140;
				Setup.Combatants[0].Spells.Add(Mend);

				Setup.Combatants[1].Stats.Speed = 5;

				FBattleSimulation Sim;
				TestEqual(TEXT("SpellHeal Sim Start Ok"), Sim.Start(Setup), ECommandResult::Ok);
				Sim.ConsumeEvents();
				TestEqual(TEXT("SpellHeal Ascend Ok"), Sim.Ascend(), ECommandResult::Ok);
				Sim.ConsumeEvents();
				TestEqual(TEXT("SpellHeal CastSpell Ok"), Sim.CastSpell(0, 0), ECommandResult::Ok);
				for (const FBattleEvent& Ev : Sim.ConsumeEvents())
				{
					if (Ev.Type == EBattleEventType::Healed && Ev.Source == 0 && Ev.Target == 0)
					{
						return Ev.Amount;
					}
				}
				return 0;
			};

			const int32 BaseDmg = RunSpellDamage(1.0f);
			const int32 FocusedDmg = RunSpellDamage(1.25f);
			const int32 BaseHeal = RunSpellHeal(1.0f);
			const int32 FocusedHeal = RunSpellHeal(1.25f);

			TestTrue(TEXT("Spell Focus increases offensive spell damage"), FocusedDmg > BaseDmg);
			TestEqual(TEXT("Base heal restores 140 HP"), BaseHeal, 140);
			TestEqual(TEXT("25 percent Spell Focus restores 175 HP"), FocusedHeal, 175);
		});
	});
}

#endif
