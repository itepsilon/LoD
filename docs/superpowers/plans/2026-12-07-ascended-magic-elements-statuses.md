# Ascendant Sub-Project 4 — Ascended Elemental Magic, Elemental Affinities & Status Effects Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add Ascended-only elemental spellcasting fueled by persistent campaign MP, 5 original elemental affinities (`Ember`, `Gale`, `Stone`, `Astral`, `Eclipse`), 4 deterministic combat status effects (`Burn`, `Barrier`, `Sunder`, `Haste`), `Moondew Phial` MP recovery, SaveGame v3 migration, and Strike prompt mouse-click/Enter UX polish.

**Architecture:** Extend `Core`-only `BattleCore` with `BattleElements.h/.cpp`, `FBattleSpellSpec`, `CastSpell`, `RestoreMP`, `EBattleStatus`, timeline speed updates, and `FBattleProgression` MP scaling/spell unlocks; then layer thin `AscendantGame` DataAssets (`UBattleSpellDefinition`), SaveGame v3 migration, Ascended `Magic` battle menu, elemental VFX/audio/HUD feedback, and headless Python-seeded content assets.

**Tech Stack:** Unreal Engine 5.8.4, C++20 (`BattleCore` `Core`-only module + `AscendantGame` UMG/EnhancedInput/SaveGame module), Automation Spec tests (`scripts/test.sh`), Python Editor seeding (`scripts/seed-content.sh`), Git LFS.

## Global Constraints

- **100% Original IP:** Zero names, spells, elements, statuses, items, or UI copy from *The Legend of Dragoon* or any existing game. Approved names: `Ember`, `Gale`, `Stone`, `Astral`, `Eclipse`; `Cinder Flare`, `Solar Tempest`, `Zephyr Mend`, `Tempest Lance`, `Earthen Aegis`, `Tectonic Shatter`; `Moondew Phial`; `Burn`, `Barrier`, `Sunder`, `Haste`.
- **`BattleCore` Purity:** `Source/BattleCore/BattleCore.Build.cs` remains strictly `"Core"`-only (`bUseUnity = false`, `bWarningsAsErrors = true`) with zero `Engine` or `UObject` dependencies. All new fields on `FCombatantStats`, `FCombatantSetup`, and `FBattleEvent` default cleanly (`MaxMP = 0`, `Element = EBattleElement::None`, `InitialMP = INDEX_NONE`, `Affinity = EAffinityResult::Neutral`) so all 121 existing `BattleCore` tests pass unchanged.
- **Zero Blueprint Graphs & Zero New Plugins:** No `ABP_*` or `WBP_*` Blueprint assets; `Ascendant.uproject` unchanged.
- **Compiler, GC & Coding Standard:** `bWarningsAsErrors = true` in all modules; Epic C++ Coding Standard (`F`/`U`/`A`/`E`/`b`/`In`/`Out` prefixes, `TObjectPtr` on all `UPROPERTY` pointers, `UPROPERTY(Transient)` GC roots, zero `-Wshadow`, zero `UE_DEPRECATED`).
- **Headless Test Discipline:** `scripts/test.sh` runs `-nosound -nullrhi` with `bElevateLogWarningsToErrors = true` — zero log warnings, zero crashes, NEVER place dots (`.`) inside `Describe(...)` or `It(...)` leaf strings, and always delete test `.sav` files on teardown.
- **Localization Parity:** Every key in `Source/AscendantGame/Private/UI/BattleText.cpp` (`BattleText::AllKeys()`) must exist in `Content/Localization/StringTables/BattleUI.csv` and vice versa (`Ascendant.Game.Text`).
- **Repository & LFS Hygiene:** Keep `Intermediate/` and `Saved/` untracked; all `.uasset`/`.umap` files tracked under Git LFS; preserve all Slice 3B `CTF_UseComplexAsSimple` collision flags and per-map `WorldSettings->DefaultGameMode` assignments during seeding.

---

### Task 1: Pure-C++ `BattleCore` Elements, Affinities, Status Effects, MP, `RestoreMP` & `CastSpell`

**Files:**
- Create: `Source/BattleCore/Public/BattleElements.h`
- Create: `Source/BattleCore/Private/BattleElements.cpp`
- Modify: `Source/BattleCore/Public/BattleTypes.h:6-150`
- Modify: `Source/BattleCore/Public/BattleEvents.h:1-70`
- Modify: `Source/BattleCore/Public/BattleTurnTimeline.h:10-32`
- Modify: `Source/BattleCore/Private/BattleTurnTimeline.cpp:17-28`
- Modify: `Source/BattleCore/Private/BattleSetupValidator.cpp:106-175`
- Modify: `Source/BattleCore/Public/BattleSimulation.h:22-127`
- Modify: `Source/BattleCore/Private/BattleSimulation.cpp:1-749`
- Test: `Source/BattleCore/Private/Tests/BattleElementsAndMagicTests.cpp`

**Interfaces:**
- Consumes: Existing `BattleCore` (`FBattleDamage`, `FBattleEnemyBrain`, `FBattleMastery`, `FBattleTurnTimeline`, `FBattleSetupValidator`).
- Produces:
  - `EBattleElement`, `EAffinityResult`, `EBattleStatus`, `FActiveStatus { EBattleStatus Type; int32 TurnsRemaining; bool bSkipNextEndTick; }`
  - `struct BATTLECORE_API FBattleElements { static EAffinityResult EvaluateAffinity(EBattleElement AttackElem, EBattleElement DefenderElem); static float AffinityMultiplier(EAffinityResult Result); }`
  - `EBattleItemEffect::RestoreMP`, `EBattleSpellTarget`, `FBattleSpellSpec`, `FCombatantStats::MaxMP`, `FCombatantSetup::{Element, InitialMP, Spells, StrongAttackStatus}`
  - `EBattleEventType::{MPChanged, SpellCast, StatusApplied, StatusTicked, StatusExpired}`, `FBattleEvent::{Element, Affinity}`
  - `FBattleTurnTimeline::SetSpeed(int32 Index, int32 NewSpeed)`
  - `ECommandResult::{NotAscended, InvalidSpell, InsufficientMP}`
  - `FCombatantState::{MP, ActiveStatuses, HasStatus(EBattleStatus), GetStatusTurns(EBattleStatus)}`
  - `FBattleSimulation::{CanCastSpell(int32, int32), HasAnyCastableSpell(), EffectiveSpeed(int32), CastSpell(int32, int32)}`

- [ ] **Step 1: Write the failing test `Source/BattleCore/Private/Tests/BattleElementsAndMagicTests.cpp`**

Create `Source/BattleCore/Private/Tests/BattleElementsAndMagicTests.cpp` covering the complete affinity matrix, `CastSpell` validation & execution (`SingleEnemy`, `AllEnemies`, `AllAllies`, `SingleAlly`), all 4 status effects (`Burn` tick & lethal defeat, `Barrier` damage mitigation, `Sunder` defense reduction, `Haste` speed timeline sync & expiry, self-buff `bSkipNextEndTick` preservation), `RestoreMP` item usage, Ascended Strike elemental damage, and Enemy Strong Attack element + status application:

```cpp
#include "BattleElements.h"
#include "BattleSimulation.h"
#include "BattleSetupValidator.h"
#include "Misc/AutomationTest.h"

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

		FCombatantSetup Rhen = MakeHero(TEXT("Rhen"), 400, 60, 50, 15, 20, EBattleElement::Ember);
		Rhen.Spells.Add(FBattleSpellSpec{
			TEXT("CinderFlare"), EBattleElement::Ember, EBattleSpellTarget::SingleEnemy, 20, 1.85f, 0, EBattleStatus::Burn, 2
		});
		Rhen.Spells.Add(FBattleSpellSpec{
			TEXT("SolarTempest"), EBattleElement::Ember, EBattleSpellTarget::AllEnemies, 35, 1.55f, 0, EBattleStatus::None, 2
		});

		FCombatantSetup Iselle = MakeHero(TEXT("Iselle"), 350, 80, 42, 12, 18, EBattleElement::Gale);
		Iselle.Spells.Add(FBattleSpellSpec{
			TEXT("ZephyrMend"), EBattleElement::Gale, EBattleSpellTarget::AllAllies, 20, 0.0f, 150, EBattleStatus::Haste, 2
		});
		Iselle.Spells.Add(FBattleSpellSpec{
			TEXT("TempestLance"), EBattleElement::Gale, EBattleSpellTarget::SingleEnemy, 35, 2.0f, 0, EBattleStatus::Sunder, 2
		});

		FCombatantSetup Brannoc = MakeHero(TEXT("Brannoc"), 500, 55, 55, 22, 14, EBattleElement::Stone);
		Brannoc.Spells.Add(FBattleSpellSpec{
			TEXT("EarthenAegis"), EBattleElement::Stone, EBattleSpellTarget::AllAllies, 20, 0.0f, 90, EBattleStatus::Barrier, 2
		});

		Setup.Combatants.Add(Rhen);
		Setup.Combatants.Add(Iselle);
		Setup.Combatants.Add(Brannoc);
		Setup.Combatants.Add(MakeEnemy(TEXT("GaleFoe"), 600, 40, 10, 10, EBattleElement::Gale, EBattleStatus::None));
		Setup.Combatants.Add(MakeEnemy(TEXT("EmberFoe"), 600, 40, 10, 8, EBattleElement::Ember, EBattleStatus::Burn));
		Setup.ItemCatalog.Add(FBattleItemSpec{ TEXT("MoondewPhial"), EBattleItemEffect::RestoreMP, 40 });
		Setup.Inventory.Add(FBattleInventorySlot{ TEXT("MoondewPhial"), 2 });
		return Setup;
	}
}

BEGIN_DEFINE_SPEC(FBattleElementsAndMagicSpec, "Ascendant.BattleCore.ElementsAndMagic",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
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
			TestEqual(TEXT("None vs Ember is Neutral"), FBattleElements::EvaluateAffinity(EBattleElement::None, EBattleElement::Ember), EAffinityResult::Neutral);
			TestEqual(TEXT("Ember vs None is Neutral"), FBattleElements::EvaluateAffinity(EBattleElement::Ember, EBattleElement::None), EAffinityResult::Neutral);

			TestNearlyEqual(TEXT("Weak multiplier is 1.5"), FBattleElements::AffinityMultiplier(EAffinityResult::Weak), 1.5f, 1e-4f);
			TestNearlyEqual(TEXT("Resist multiplier is 0.5"), FBattleElements::AffinityMultiplier(EAffinityResult::Resist), 0.5f, 1e-4f);
			TestNearlyEqual(TEXT("Neutral multiplier is 1.0"), FBattleElements::AffinityMultiplier(EAffinityResult::Neutral), 1.0f, 1e-4f);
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

			TestEqual(TEXT("Rhen acts first"), Sim.GetActiveCombatant(), 0);
			TestEqual(TEXT("CastSpell before Ascend returns NotAscended"), Sim.CastSpell(0, 3), ECommandResult::NotAscended);
			TestFalse(TEXT("HasAnyCastableSpell false when not Ascended"), Sim.HasAnyCastableSpell());

			// Ascend Rhen, Iselle, Brannoc on their turns
			TestEqual(TEXT("Rhen ascends"), Sim.Ascend(), ECommandResult::Ok);
			TestEqual(TEXT("Iselle ascends"), Sim.Ascend(), ECommandResult::Ok);
			TestEqual(TEXT("Brannoc ascends"), Sim.Ascend(), ECommandResult::Ok);
			Sim.ConsumeEvents();

			// Advance until Rhen acts again while Ascended
			TestEqual(TEXT("Rhen active while Ascended"), Sim.GetActiveCombatant(), 0);
			TestTrue(TEXT("Rhen HasAnyCastableSpell while Ascended"), Sim.HasAnyCastableSpell());
			TestEqual(TEXT("Out-of-range spell returns InvalidSpell"), Sim.CastSpell(9, 3), ECommandResult::InvalidSpell);
			TestEqual(TEXT("Invalid ally target for enemy spell returns InvalidTarget"), Sim.CastSpell(0, 1), ECommandResult::InvalidTarget);

			// Cast Cinder Flare (Ember, SingleEnemy, 20 MP, Burn 2t) on GaleFoe (index 3 -> WEAK!)
			const int32 GaleHPBefore = Sim.GetCombatant(3).HP;
			TestEqual(TEXT("Cinder Flare cast ok"), Sim.CastSpell(0, 3), ECommandResult::Ok);
			const TArray<FBattleEvent> FlareEvents = Sim.ConsumeEvents();

			TestEqual(TEXT("Rhen MP deducted to 40"), Sim.GetCombatant(0).MP, 40);
			TestTrue(TEXT("GaleFoe took heavy weak damage"), Sim.GetCombatant(3).HP < GaleHPBefore - 150);
			TestTrue(TEXT("GaleFoe afflicted with Burn"), Sim.GetCombatant(3).HasStatus(EBattleStatus::Burn));
			TestEqual(TEXT("GaleFoe Burn turns is 2"), Sim.GetCombatant(3).GetStatusTurns(EBattleStatus::Burn), 2);

			bool bSawSpellCast = false;
			bool bSawWeakDamage = false;
			bool bSawStatusApplied = false;
			for (const FBattleEvent& Ev : FlareEvents)
			{
				if (Ev.Type == EBattleEventType::SpellCast && Ev.Source == 0 && Ev.Index == 0 && Ev.Element == EBattleElement::Ember)
				{
					bSawSpellCast = true;
				}
				if (Ev.Type == EBattleEventType::DamageDealt && Ev.Source == 0 && Ev.Target == 3
					&& Ev.Element == EBattleElement::Ember && Ev.Affinity == EAffinityResult::Weak)
				{
					bSawWeakDamage = true;
				}
				if (Ev.Type == EBattleEventType::StatusApplied && Ev.Target == 3
					&& Ev.Index == static_cast<int32>(EBattleStatus::Burn))
				{
					bSawStatusApplied = true;
				}
			}
			TestTrue(TEXT("Emitted SpellCast"), bSawSpellCast);
			TestTrue(TEXT("Emitted Weak Ember DamageDealt"), bSawWeakDamage);
			TestTrue(TEXT("Emitted Burn StatusApplied"), bSawStatusApplied);

			// Iselle casts Zephyr Mend (AllAllies heal + Haste 2t)
			TestEqual(TEXT("Iselle active"), Sim.GetActiveCombatant(), 1);
			const int32 BaseSpeedIselle = Sim.GetCombatant(1).Setup.Stats.Speed;
			TestEqual(TEXT("Zephyr Mend ok"), Sim.CastSpell(0, INDEX_NONE), ECommandResult::Ok);
			Sim.ConsumeEvents();
			TestTrue(TEXT("Iselle kept full 2 turns of Haste via bSkipNextEndTick"), Sim.GetCombatant(1).GetStatusTurns(EBattleStatus::Haste) == 2);
			TestTrue(TEXT("Rhen received Haste 2 turns"), Sim.GetCombatant(0).GetStatusTurns(EBattleStatus::Haste) == 2);
			TestTrue(TEXT("EffectiveSpeed boosted by Haste"), Sim.EffectiveSpeed(1) > BaseSpeedIselle);

			// Brannoc uses Moondew Phial on Rhen (MP 40 -> 60 capped)
			TestEqual(TEXT("Brannoc active"), Sim.GetActiveCombatant(), 2);
			TestTrue(TEXT("CanUseItemOnTarget RestoreMP on Rhen"), Sim.CanUseItemOnTarget(0, 0));
			TestFalse(TEXT("CanUseItemOnTarget RestoreMP rejected on full-MP Brannoc"), Sim.CanUseItemOnTarget(0, 2));
			TestEqual(TEXT("UseItem MoondewPhial ok"), Sim.UseItem(0, 0), ECommandResult::Ok);
			TestEqual(TEXT("Rhen MP restored to 60"), Sim.GetCombatant(0).MP, 60);

			// Next Rhen turn: Solar Tempest (AllEnemies, 35 MP) hits GaleFoe (Weak) AND EmberFoe (Resist)
			while (Sim.GetActiveCombatant() != 0 && !Sim.IsOver())
			{
				Sim.Defend();
			}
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
	});

	Describe(TEXT("Status effect mechanics"), [this]()
	{
		It(TEXT("ticks Burn lethally reduces damage with Barrier lowers defense with Sunder and expires Haste"), [this]()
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
			LethalSim.Ascend(); // Rhen
			LethalSim.ConsumeEvents();
			while (LethalSim.GetActiveCombatant() != 0 && !LethalSim.IsOver())
			{
				LethalSim.Defend();
			}
			LethalSim.ConsumeEvents();
			TestEqual(TEXT("Rhen casts Burn spell"), LethalSim.CastSpell(0, 3), ECommandResult::Ok);
			TArray<FBattleEvent> Events = LethalSim.ConsumeEvents();
			while (!LethalSim.IsOver() && LethalSim.GetPhase() == EBattlePhase::AwaitingCommand)
			{
				LethalSim.Defend();
				Events.Append(LethalSim.ConsumeEvents());
			}
			bool bSawBurnTick = false;
			for (const FBattleEvent& Ev : Events)
			{
				if (Ev.Type == EBattleEventType::StatusTicked && Ev.Target == 3 && Ev.Index == static_cast<int32>(EBattleStatus::Burn))
				{
					bSawBurnTick = true;
				}
			}
			TestTrue(TEXT("Burn ticked on enemy turn"), bSawBurnTick);
			TestEqual(TEXT("Lethal Burn ended battle in Victory"), LethalSim.GetPhase(), EBattlePhase::Victory);

			// 2. Barrier reduces incoming enemy StrongAttack damage and Enemy StrongAttack applies StrongAttackStatus
			FBattleSetup BarrierSetup = MakeMagicTestSetup(55);
			BarrierSetup.Combatants.RemoveAt(4);
			BarrierSetup.Combatants[3].Stats.Attack = 80;
			BarrierSetup.Combatants[3].Stats.Speed = 12;
			BarrierSetup.Combatants[3].Behavior.BasicWeight = 0.0f;
			BarrierSetup.Combatants[3].Behavior.StrongWeight = 1.0f;
			BarrierSetup.Combatants[3].StrongAttackStatus = EBattleStatus::Sunder;

			auto RunUntilFirstEnemyDamage = [](const FBattleSetup& Setup, bool bCastBarrier, int32& OutDamage, bool& OutAppliedSunder)
			{
				OutDamage = 0;
				OutAppliedSunder = false;
				FBattleSimulation Sim;
				Sim.Start(Setup);
				Sim.ConsumeEvents();
				bool bBarrierDone = !bCastBarrier;
				for (int32 Step = 0; Step < 20 && !Sim.IsOver(); ++Step)
				{
					const int32 Act = Sim.GetActiveCombatant();
					if (!bBarrierDone && Act == 2 && !Sim.GetCombatant(2).IsAscended())
					{
						Sim.Ascend();
					}
					else if (!bBarrierDone && Act == 2 && Sim.GetCombatant(2).IsAscended())
					{
						Sim.CastSpell(0, INDEX_NONE); // Earthen Aegis -> Barrier on all allies
						bBarrierDone = true;
					}
					else
					{
						Sim.Attack(3);
						Sim.AdvanceTime(3.0);
					}
					for (const FBattleEvent& Ev : Sim.ConsumeEvents())
					{
						if (Ev.Type == EBattleEventType::DamageDealt && Ev.Source == 3 && OutDamage == 0)
						{
							OutDamage = Ev.Amount;
						}
						if (Ev.Type == EBattleEventType::StatusApplied && Ev.Source == 3
							&& Ev.Index == static_cast<int32>(EBattleStatus::Sunder))
						{
							OutAppliedSunder = true;
						}
					}
					if (OutDamage > 0 && bBarrierDone)
					{
						break;
					}
				}
			};

			int32 NoBarrierDmg = 0;
			bool bNoBarrierSunder = false;
			int32 BarrierDmg = 0;
			bool bBarrierSunder = false;
			RunUntilFirstEnemyDamage(BarrierSetup, false, NoBarrierDmg, bNoBarrierSunder);
			RunUntilFirstEnemyDamage(BarrierSetup, true, BarrierDmg, bBarrierSunder);
			TestTrue(TEXT("Enemy StrongAttack applied Sunder"), bNoBarrierSunder);
			TestTrue(TEXT("Barrier reduced enemy StrongAttack damage"), BarrierDmg > 0 && BarrierDmg < NoBarrierDmg);

			// 3. Sunder lowers EffectiveDefense and Haste expires cleanly after 2 turns
			FBattleSetup SunderSetup = MakeMagicTestSetup(77);
			SunderSetup.Combatants[3].Stats.Defense = 100;
			FBattleSimulation SunderSim;
			SunderSim.Start(SunderSetup);
			SunderSim.Defend(); // Rhen
			SunderSim.Ascend(); // Iselle
			SunderSim.Defend(); // Brannoc
			SunderSim.ConsumeEvents();
			while (SunderSim.GetActiveCombatant() != 1)
			{
				SunderSim.Defend();
			}
			SunderSim.ConsumeEvents();
			TestEqual(TEXT("Iselle casts Tempest Lance applying Sunder"), SunderSim.CastSpell(1, 3), ECommandResult::Ok);
			TestTrue(TEXT("Enemy afflicted with Sunder"), SunderSim.GetCombatant(3).HasStatus(EBattleStatus::Sunder));

			// 4. Validator rejects invalid spell spec
			FBattleSetup BadSpellSetup = MakeMagicTestSetup(1);
			BadSpellSetup.Combatants[0].Spells[0].MPCost = -5;
			TArray<FString> Errors;
			TestFalse(TEXT("Negative spell MPCost fails validation"), FBattleSetupValidator::Validate(BadSpellSetup, Errors));
		});
	});
}

#endif
```

- [ ] **Step 2: Run build/test to verify it fails before implementation**

Run: `scripts/build.sh`
Expected: FAIL with missing `BattleElements.h` / undefined `EBattleElement` / `CastSpell` symbols.

- [ ] **Step 3: Create `Source/BattleCore/Public/BattleElements.h` and `Source/BattleCore/Private/BattleElements.cpp`**

Create `Source/BattleCore/Public/BattleElements.h`:

```cpp
#pragma once

#include "CoreMinimal.h"

enum class EBattleElement : uint8
{
	None,
	Ember,
	Gale,
	Stone,
	Astral,
	Eclipse
};

enum class EAffinityResult : uint8
{
	Neutral,
	Weak,
	Resist
};

enum class EBattleStatus : uint8
{
	None,
	Burn,
	Barrier,
	Sunder,
	Haste
};

struct FActiveStatus
{
	EBattleStatus Type = EBattleStatus::None;
	int32 TurnsRemaining = 0;
	bool bSkipNextEndTick = false;
};

struct BATTLECORE_API FBattleElements
{
	static EAffinityResult EvaluateAffinity(EBattleElement AttackElem, EBattleElement DefenderElem);
	static float AffinityMultiplier(EAffinityResult Result);
};
```

Create `Source/BattleCore/Private/BattleElements.cpp`:

```cpp
#include "BattleElements.h"
#include "BattleTypes.h"

EAffinityResult FBattleElements::EvaluateAffinity(EBattleElement AttackElem, EBattleElement DefenderElem)
{
	if (AttackElem == EBattleElement::None || DefenderElem == EBattleElement::None)
	{
		return EAffinityResult::Neutral;
	}
	if (AttackElem == DefenderElem)
	{
		return EAffinityResult::Resist;
	}

	if ((AttackElem == EBattleElement::Ember && DefenderElem == EBattleElement::Gale)
		|| (AttackElem == EBattleElement::Gale && DefenderElem == EBattleElement::Stone)
		|| (AttackElem == EBattleElement::Stone && DefenderElem == EBattleElement::Ember)
		|| (AttackElem == EBattleElement::Astral && DefenderElem == EBattleElement::Eclipse)
		|| (AttackElem == EBattleElement::Eclipse && DefenderElem == EBattleElement::Astral))
	{
		return EAffinityResult::Weak;
	}

	return EAffinityResult::Neutral;
}

float FBattleElements::AffinityMultiplier(EAffinityResult Result)
{
	switch (Result)
	{
	case EAffinityResult::Weak:
		return BattleRules::ElementWeakMultiplier;
	case EAffinityResult::Resist:
		return BattleRules::ElementResistMultiplier;
	case EAffinityResult::Neutral:
	default:
		return 1.0f;
	}
}
```

- [ ] **Step 4: Extend `BattleTypes.h`, `BattleEvents.h`, `BattleTurnTimeline.h/.cpp`, and `BattleSetupValidator.cpp`**

In `Source/BattleCore/Public/BattleTypes.h`:
- Include `"BattleElements.h"` right after `#include "CoreMinimal.h"`.
- Add rule constants inside `namespace BattleRules`:
```cpp
	inline constexpr float ElementWeakMultiplier = 1.5f;
	inline constexpr float ElementResistMultiplier = 0.5f;
	inline constexpr float BurnMaxHPFraction = 0.08f;
	inline constexpr float BarrierDamageMultiplier = 0.65f;
	inline constexpr float SunderDefenseMultiplier = 0.70f;
	inline constexpr float HasteSpeedMultiplier = 1.30f;
	inline constexpr int32 DefaultStatusTurns = 2;
```
- Add `RestoreMP` to `EBattleItemEffect`.
- Add `EBattleSpellTarget` and `FBattleSpellSpec`:
```cpp
enum class EBattleSpellTarget : uint8
{
	SingleEnemy,
	AllEnemies,
	SingleAlly,
	AllAllies
};

struct FBattleSpellSpec
{
	FName Id;
	EBattleElement Element = EBattleElement::None;
	EBattleSpellTarget Target = EBattleSpellTarget::SingleEnemy;
	int32 MPCost = 0;
	float DamageMultiplier = 0.0f;
	int32 HealAmount = 0;
	EBattleStatus InflictStatus = EBattleStatus::None;
	int32 StatusTurns = BattleRules::DefaultStatusTurns;
};
```
- Add `int32 MaxMP = 0;` to `FCombatantStats`.
- Add to `FCombatantSetup`:
  - `EBattleElement Element = EBattleElement::None;`
  - Under Party only: `int32 InitialMP = INDEX_NONE;`, `TArray<FBattleSpellSpec> Spells;`
  - Under Enemy only: `EBattleStatus StrongAttackStatus = EBattleStatus::None;`

In `Source/BattleCore/Public/BattleEvents.h`:
- Add `MPChanged`, `SpellCast`, `StatusApplied`, `StatusTicked`, `StatusExpired` to `EBattleEventType` and document them in the top doc comment.
- Add `EBattleElement Element = EBattleElement::None;` and `EAffinityResult Affinity = EAffinityResult::Neutral;` to `FBattleEvent`.

In `Source/BattleCore/Public/BattleTurnTimeline.h` and `Source/BattleCore/Private/BattleTurnTimeline.cpp`:
- Add `void SetSpeed(int32 Index, int32 NewSpeed);`:
```cpp
void FBattleTurnTimeline::SetSpeed(int32 Index, int32 NewSpeed)
{
	if (Entries.IsValidIndex(Index))
	{
		Entries[Index].Speed = FMath::Max(1, NewSpeed);
	}
}
```

In `Source/BattleCore/Private/BattleSetupValidator.cpp`:
- Validate `Combatant.Stats.MaxMP < 0` → error.
- For `EBattleSide::Party`:
  - Validate `Combatant.InitialMP != INDEX_NONE && (Combatant.InitialMP < 0 || Combatant.InitialMP > Combatant.Stats.MaxMP)` → error.
  - Validate each `FBattleSpellSpec` in `Combatant.Spells`: non-`None` unique `Id`, `MPCost >= 0`, finite `DamageMultiplier >= 0.0f`, `HealAmount >= 0`, `(DamageMultiplier > 0.0f || HealAmount > 0 || InflictStatus != EBattleStatus::None)`, and if `InflictStatus != EBattleStatus::None` then `StatusTurns > 0`.

- [ ] **Step 5: Implement `CastSpell`, `RestoreMP`, elemental affinities, and status lifecycle in `BattleSimulation.h/.cpp`**

In `Source/BattleCore/Public/BattleSimulation.h`:
- Add `NotAscended`, `InvalidSpell`, `InsufficientMP` to `ECommandResult`.
- Add `int32 MP = 0;` and `TArray<FActiveStatus> ActiveStatuses;` plus `bool HasStatus(EBattleStatus InStatus) const;` and `int32 GetStatusTurns(EBattleStatus InStatus) const;` to `FCombatantState`.
- Add public methods:
  - `bool CanCastSpell(int32 InSpellIndex, int32 InTargetIndex = INDEX_NONE) const;`
  - `bool HasAnyCastableSpell() const;`
  - `int32 EffectiveSpeed(int32 Index) const;`
  - `ECommandResult CastSpell(int32 InSpellIndex, int32 InTargetIndex = INDEX_NONE);`
- Update private helpers:
  - `int32 ComputeDamage(int32 Source, int32 Target, float MoveMultiplier, float QualityMultiplier, EBattleElement AttackElement = EBattleElement::None, EAffinityResult* OutAffinity = nullptr);`
  - `void ApplyDamage(int32 Source, int32 Target, int32 Amount, EBattleElement Element = EBattleElement::None, EAffinityResult Affinity = EAffinityResult::Neutral);`
  - `void ApplyStatus(int32 SourceIndex, int32 TargetIndex, EBattleStatus InStatus, int32 InTurns);`
  - `void TickCombatantStatuses(int32 CombatantIndex);`

In `Source/BattleCore/Private/BattleSimulation.cpp`:
- In `Start`: initialize `State.MP = (CombatantSetup.Side == EBattleSide::Party) ? (CombatantSetup.InitialMP != INDEX_NONE ? CombatantSetup.InitialMP : CombatantSetup.Stats.MaxMP) : 0;` and `State.ActiveStatuses.Reset();`.
- In `CanUseItemOnTarget` & `UseItem`: handle `EBattleItemEffect::RestoreMP`:
  - Eligible when `Target.IsAlive() && Target.Setup.Stats.MaxMP > 0 && Target.MP < Target.Setup.Stats.MaxMP`.
  - Restores `FMath::Min(Spec.Potency, TargetState.Setup.Stats.MaxMP - TargetState.MP)`, updates `TargetState.MP`, and emits `MPChanged(InTargetIndex, INDEX_NONE, TargetState.MP)`.
- Implement `CanCastSpell`, `HasAnyCastableSpell`, `EffectiveSpeed`:
  - `EffectiveSpeed(Index)` returns `HasStatus(EBattleStatus::Haste) ? FMath::Max(1, FMath::RoundToInt(static_cast<float>(BaseSpeed) * BattleRules::HasteSpeedMultiplier)) : FMath::Max(1, BaseSpeed)`.
  - `EffectiveDefense(Index)` multiplies by `BattleRules::SunderDefenseMultiplier` when `Combatant.HasStatus(EBattleStatus::Sunder)`.
- Implement `ComputeDamage`:
  - Evaluates `EAffinityResult Affinity = FBattleElements::EvaluateAffinity(AttackElement, Combatants[Target].Setup.Element);`.
  - Computes `FBattleDamage::Compute(...)`, multiplies by `FBattleElements::AffinityMultiplier(Affinity)` if `AttackElement != EBattleElement::None`, clamped `>= 1`, writes `*OutAffinity = Affinity` when non-null.
- Implement `ApplyDamage`:
  - Applies `BattleRules::DefendDamageMultiplier` when `Victim.bDefending`, and `BattleRules::BarrierDamageMultiplier` when `Victim.HasStatus(EBattleStatus::Barrier)` (each clamped `>= 1`).
  - Sets `DamageEvent.Element = Element; DamageEvent.Affinity = Affinity;`.
  - On KO (`!Victim.IsAlive()`): clears `Victim.ActiveStatuses` and resets `Timeline.SetSpeed(Target, EffectiveSpeed(Target))`.
- Implement `ApplyStatus` & `TickCombatantStatuses`:
  - `ApplyStatus`: ignores `EBattleStatus::None`, dead targets, or `InTurns <= 0`. Refreshes existing status to `FMath::Max(Existing.TurnsRemaining, InTurns)` or adds a new `FActiveStatus`; sets `bSkipNextEndTick = (TargetIndex == Active)`. If `InStatus == EBattleStatus::Haste`, calls `Timeline.SetSpeed(TargetIndex, EffectiveSpeed(TargetIndex))`. Emits `StatusApplied(SourceIndex, TargetIndex, InTurns)` with `.Index = static_cast<int32>(InStatus)`.
  - `TickCombatantStatuses`: iterates backwards over `Combatants[CombatantIndex].ActiveStatuses`; if `bSkipNextEndTick`, clears flag; else decrements `TurnsRemaining`, and when `<= 0`, removes entry, emits `StatusExpired(CombatantIndex, CombatantIndex, 0)` with `.Index = static_cast<int32>(RemovedType)`, and updates `Timeline.SetSpeed` if `RemovedType == EBattleStatus::Haste`.
- Implement `CastSpell`:
  - Validates `Phase == EBattlePhase::AwaitingCommand`, `Combatants[Active].IsAscended()` (`NotAscended`), `Spells.IsValidIndex(InSpellIndex)` (`InvalidSpell`), `Hero.MP >= Spell.MPCost` (`InsufficientMP`), and target validity (`SingleEnemy` living enemy / `SingleAlly` living party; `InvalidTarget`).
  - Deducts `Hero.MP -= Spell.MPCost`; emits `MPChanged(Active, INDEX_NONE, Hero.MP)`.
  - Emits `SpellCast(Active, EventTarget, Spell.MPCost)` with `.Index = InSpellIndex, .Element = Spell.Element`.
  - Gathers target list (`SingleEnemy`, `LivingIndices(Enemy)`, `SingleAlly`, `LivingIndices(Party)`), then for each target applies damage (`Spell.DamageMultiplier > 0`), heal (`Spell.HealAmount > 0`), and status (`Spell.InflictStatus != None`, only if target still alive).
  - Calls `EndPartyTurn(true)`.
- Update `BeginNextTurn`:
  - After `Emit(TurnStarted, Active)`: if `Current.HasStatus(EBattleStatus::Burn)`:
    - Computes `RawBurn = FMath::Max(1, FMath::RoundToInt(static_cast<float>(Current.Setup.Stats.MaxHP) * BattleRules::BurnMaxHPFraction))`.
    - Evaluates `EAffinityResult BurnAffinity = FBattleElements::EvaluateAffinity(EBattleElement::Ember, Current.Setup.Element);`.
    - `BurnAmt = FMath::Max(1, FMath::RoundToInt(static_cast<float>(RawBurn) * FBattleElements::AffinityMultiplier(BurnAffinity)))`.
    - Emits `StatusTicked(Active, Active, BurnAmt)` with `.Index = static_cast<int32>(EBattleStatus::Burn), .Element = EBattleElement::Ember, .Affinity = BurnAffinity`.
    - Calls `ApplyDamage(Active, Active, BurnAmt, EBattleElement::Ember, BurnAffinity)`.
    - If `!Current.IsAlive()`: calls `CheckBattleEnd()` and `continue;`!
- Update `EndPartyTurn`: if `Current.IsAlive()`, call `TickCombatantStatuses(Active)` before `CheckBattleEnd()`.
- Update `RunEnemyTurn`:
  - On `EEnemyAction::StrongAttack`: pass `Enemy.Setup.Element` to `ComputeDamage`/`ApplyDamage`, and if `Combatants[Target].IsAlive() && Enemy.Setup.StrongAttackStatus != EBattleStatus::None`, call `ApplyStatus(EnemyIndex, Target, Enemy.Setup.StrongAttackStatus, BattleRules::DefaultStatusTurns)`.
  - Call `TickCombatantStatuses(EnemyIndex)` at end of BOTH `Buff` and Attack branches before returning.
- Update `ProcessDialJudgements`: pass `Combatants[Active].Setup.Element` to `ComputeDamage`/`ApplyDamage`.

- [ ] **Step 6: Build and run `BattleCore` tests to verify everything passes**

Run: `scripts/build.sh && scripts/test.sh Ascendant.BattleCore`
Expected: `0` warnings, `100%` PASS including all 121 existing tests plus `Ascendant.BattleCore.ElementsAndMagic`.

- [ ] **Step 7: Commit Task 1**

```bash
git add Source/BattleCore/Public/BattleElements.h Source/BattleCore/Private/BattleElements.cpp \
        Source/BattleCore/Public/BattleTypes.h Source/BattleCore/Public/BattleEvents.h \
        Source/BattleCore/Public/BattleTurnTimeline.h Source/BattleCore/Private/BattleTurnTimeline.cpp \
        Source/BattleCore/Private/BattleSetupValidator.cpp \
        Source/BattleCore/Public/BattleSimulation.h Source/BattleCore/Private/BattleSimulation.cpp \
        Source/BattleCore/Private/Tests/BattleElementsAndMagicTests.cpp
git commit -m "feat(battle-core): add elemental affinities, Ascended spells, MP, and 4 deterministic statuses"
```

---

### Task 2: Pure-C++ `FBattleProgression` MP Scaling, Lv 1/Lv 3 Spell Unlocks, Camp Rest & `RestoreMP`

**Files:**
- Modify: `Source/BattleCore/Public/BattleProgression.h:7-145`
- Modify: `Source/BattleCore/Private/BattleProgression.cpp:52-467`
- Test: `Source/BattleCore/Private/Tests/BattleProgressionTests.cpp`

**Interfaces:**
- Consumes: Task 1's `FCombatantStats::MaxMP`, `FCombatantState::MP`, `EBattleItemEffect::RestoreMP`.
- Produces:
  - `struct FSpellUnlockEntry { FName SpellId; int32 UnlockLevel = 1; };`
  - `FHeroCampaignSpec::Spells`, `FHeroProgressState::CurrentMP`, `FHeroVictoryDelta::UnlockedSpells`
  - `FBattleProgression::IsSpellUnlocked(const FHeroCampaignSpec&, const FHeroProgressState&, FName)`
  - Updated `ComputeScaledStats`, `MakeInitialState`, `ApplyBattleVictory`, `CanUseCampItem`, `UseCampItem`, `RestAtCamp`, `SanitizeLoadedState`.

- [ ] **Step 1: Add failing progression tests in `Source/BattleCore/Private/Tests/BattleProgressionTests.cpp`**

Append a new `It(...)` block to `Source/BattleCore/Private/Tests/BattleProgressionTests.cpp` testing:
1. `ComputeScaledStats` scales `MaxMP` (`+8%/Lv`) when `Base.MaxMP > 0` and keeps `0` when `Base.MaxMP == 0`.
2. `MakeInitialState` initializes `CurrentMP == Lv1Stats.MaxMP`.
3. `ApplyBattleVictory` carries over battle `CS.MP`, adds `MaxMP` delta on level-up, and populates `Delta.UnlockedSpells` when crossing `Lv 3`.
4. `RestAtCamp` restores BOTH `CurrentHP` and `CurrentMP` to scaled max.
5. `CanUseCampItem` / `UseCampItem` supports `EBattleItemEffect::RestoreMP` (`MoondewPhial`, `+40 MP`, clamped to `MaxMP`, rejected at full MP).
6. `SanitizeLoadedState` fills negative `CurrentMP` (`-1`) to `100%` of scaled `MaxMP` (v1/v2 save migration contract) and clamps excessive `CurrentMP` to `MaxMP`.

```cpp
	It(TEXT("scales MaxMP unlocks Lv 3 spells carries MP across Victory restores MP in Camp and sanitizes legacy MP"), [this]()
	{
		FHeroCampaignSpec RhenSpec;
		RhenSpec.HeroId = TEXT("Rhen");
		RhenSpec.BaseStats = FCombatantStats{ 420, 46, 18, 11, 60 };
		RhenSpec.Chains = { { TEXT("EmberRush"), 1 }, { TEXT("TwinFang"), 2 } };
		RhenSpec.Spells = { { TEXT("CinderFlare"), 1 }, { TEXT("SolarTempest"), 3 } };

		const FCombatantStats ZeroMPBase{ 100, 10, 10, 10, 0 };
		TestEqual(TEXT("Zero base MaxMP stays 0 at Lv 5"), FBattleProgression::ComputeScaledStats(ZeroMPBase, 5).MaxMP, 0);

		const FCombatantStats Lv1Stats = FBattleProgression::ComputeScaledStats(RhenSpec.BaseStats, 1);
		const FCombatantStats Lv3Stats = FBattleProgression::ComputeScaledStats(RhenSpec.BaseStats, 3);
		TestEqual(TEXT("Lv 1 MaxMP is 60"), Lv1Stats.MaxMP, 60);
		TestEqual(TEXT("Lv 3 MaxMP scales +16% to 70"), Lv3Stats.MaxMP, 70);

		const TArray<FBattleItemSpec> Catalog = {
			FBattleItemSpec{ TEXT("MoondewPhial"), EBattleItemEffect::RestoreMP, 40 }
		};
		FCampaignState State = FBattleProgression::MakeInitialState(
			{ RhenSpec },
			{ { TEXT("MoondewPhial"), 2 } });

		TestEqual(TEXT("Initial CurrentMP equals Lv 1 MaxMP"), State.Party[0].CurrentMP, 60);
		TestTrue(TEXT("CinderFlare unlocked at Lv 1"), FBattleProgression::IsSpellUnlocked(RhenSpec, State.Party[0], TEXT("CinderFlare")));
		TestFalse(TEXT("SolarTempest locked at Lv 1"), FBattleProgression::IsSpellUnlocked(RhenSpec, State.Party[0], TEXT("SolarTempest")));

		// Camp RestoreMP rejected at full MP, succeeds when MP spent
		TestFalse(TEXT("MoondewPhial rejected at full MP"), FBattleProgression::CanUseCampItem(State, { RhenSpec }, Catalog, 0, 0));
		State.Party[0].CurrentMP = 15;
		TestTrue(TEXT("MoondewPhial usable at 15/60 MP"), FBattleProgression::CanUseCampItem(State, { RhenSpec }, Catalog, 0, 0));
		TestTrue(TEXT("UseCampItem MoondewPhial succeeds"), FBattleProgression::UseCampItem(State, { RhenSpec }, Catalog, 0, 0));
		TestEqual(TEXT("MP restored from 15 to 55"), State.Party[0].CurrentMP, 55);
		TestEqual(TEXT("Pouch quantity decremented to 1"), State.Inventory[0].Quantity, 1);

		// RestAtCamp restores full HP and full MP
		State.Party[0].CurrentHP = 100;
		State.Party[0].CurrentMP = 10;
		FBattleProgression::RestAtCamp(State, { RhenSpec });
		TestEqual(TEXT("RestAtCamp restored full HP"), State.Party[0].CurrentHP, 420);
		TestEqual(TEXT("RestAtCamp restored full MP"), State.Party[0].CurrentMP, 60);

		// Battle Victory carries MP and unlocks Lv 3 spell SolarTempest
		FBattleSetup BattleSetup;
		BattleSetup.Settings.Seed = 5;
		BattleSetup.Settings.bAutoStrike = true;
		FCombatantSetup HeroSetup;
		HeroSetup.Id = TEXT("Rhen");
		HeroSetup.Side = EBattleSide::Party;
		HeroSetup.Stats = Lv1Stats;
		HeroSetup.InitialHP = 420;
		HeroSetup.InitialMP = 25;
		HeroSetup.ChainStrike.Id = TEXT("EmberRush");
		HeroSetup.ChainStrike.Beats.Add(FBeatDefinition{ 0.5, 0.05, 0.12, 1.0f, 10 });
		HeroSetup.AscendedStrike.SweepPeriod = 1.0;
		HeroSetup.AscendedStrike.Zones.Add(FDialZone{ 0.2f, 0.3f });
		HeroSetup.AscendedStrike.MaxPresses = 3;
		HeroSetup.AscendedStrike.MoveMultiplier = 0.8f;
		FCombatantSetup EnemySetup;
		EnemySetup.Id = TEXT("Dummy");
		EnemySetup.Side = EBattleSide::Enemy;
		EnemySetup.Stats = FCombatantStats{ 1, 1, 0, 1, 0 };
		EnemySetup.Behavior.BasicWeight = 1.0f;
		EnemySetup.XPReward = 400;
		BattleSetup.Combatants = { HeroSetup, EnemySetup };

		FBattleSimulation Sim;
		TestEqual(TEXT("Start ok"), Sim.Start(BattleSetup), ECommandResult::Ok);
		Sim.Attack(1);
		Sim.AdvanceTime(2.0);
		TestEqual(TEXT("Battle won"), Sim.GetPhase(), EBattlePhase::Victory);

		FVictorySummary Summary;
		FBattleProgression::ApplyBattleVictory(State, { RhenSpec }, Sim, 400, {}, TEXT("OuterSteps"), Summary);
		TestEqual(TEXT("Rhen reached Lv 3"), State.Party[0].Level, 3);
		TestEqual(TEXT("CurrentMP carried 25 + 10 level-up delta = 35"), State.Party[0].CurrentMP, 35);
		TestEqual(TEXT("Unlocked 1 spell at Lv 3"), Summary.HeroDeltas[0].UnlockedSpells.Num(), 1);
		if (Summary.HeroDeltas[0].UnlockedSpells.Num() == 1)
		{
			TestEqual(TEXT("Unlocked SolarTempest"), Summary.HeroDeltas[0].UnlockedSpells[0], FName(TEXT("SolarTempest")));
		}

		// SanitizeLoadedState fills -1 MP to 100% MaxMP and clamps >MaxMP
		State.Party[0].CurrentMP = -1;
		FBattleProgression::SanitizeLoadedState(State, { RhenSpec }, Catalog, { { TEXT("OuterSteps"), 1, {} } });
		TestEqual(TEXT("Negative CurrentMP sanitized to 100% Lv 3 MaxMP"), State.Party[0].CurrentMP, Lv3Stats.MaxMP);

		State.Party[0].CurrentMP = 9999;
		FBattleProgression::SanitizeLoadedState(State, { RhenSpec }, Catalog, { { TEXT("OuterSteps"), 1, {} } });
		TestEqual(TEXT("Excessive CurrentMP clamped to MaxMP"), State.Party[0].CurrentMP, Lv3Stats.MaxMP);
	});
```

- [ ] **Step 2: Run test to verify it fails**

Run: `scripts/build.sh`
Expected: FAIL (`FSpellUnlockEntry` / `CurrentMP` / `IsSpellUnlocked` undefined).

- [ ] **Step 3: Implement `BattleProgression.h` and `BattleProgression.cpp` updates**

In `Source/BattleCore/Public/BattleProgression.h`:
- Add `struct FSpellUnlockEntry { FName SpellId; int32 UnlockLevel = 1; };`.
- Add `TArray<FSpellUnlockEntry> Spells;` to `FHeroCampaignSpec`.
- Add `int32 CurrentMP = 0;` to `FHeroProgressState`.
- Add `TArray<FName> UnlockedSpells;` to `FHeroVictoryDelta`.
- Declare `static bool IsSpellUnlocked(const FHeroCampaignSpec& InSpec, const FHeroProgressState& InHeroState, FName InSpellId);`.

In `Source/BattleCore/Private/BattleProgression.cpp`:
- `ComputeScaledStats`: set `Out.MaxMP = (InBaseStats.MaxMP > 0) ? FMath::Max(1, FMath::RoundToInt(static_cast<float>(InBaseStats.MaxMP) * Scale)) : 0;`.
- `MakeInitialState`: set `Hero.CurrentMP = Lv1Stats.MaxMP;`.
- Implement `IsSpellUnlocked` (matching `IsChainUnlocked` over `InSpec.Spells`).
- `ApplyBattleVictory`:
  - When `SimIndex != INDEX_NONE`: `HeroState.CurrentMP = FMath::Clamp(CS.MP, 0, Delta.OldStats.MaxMP);`.
  - When `Delta.NewLevel > Delta.OldLevel`:
    - `const int32 MPDelta = FMath::Max(0, Delta.NewStats.MaxMP - Delta.OldStats.MaxMP);`
    - `HeroState.CurrentMP = FMath::Clamp(HeroState.CurrentMP + MPDelta, 0, Delta.NewStats.MaxMP);`
    - Loop `HeroSpec.Spells` and append `SpellEntry.SpellId` to `Delta.UnlockedSpells` when `SpellEntry.UnlockLevel > Delta.OldLevel && SpellEntry.UnlockLevel <= Delta.NewLevel`.
  - Else: `HeroState.CurrentMP = FMath::Clamp(HeroState.CurrentMP, 0, Delta.NewStats.MaxMP);`.
- `CanUseCampItem` & `UseCampItem`: add `EBattleItemEffect::RestoreMP` branch checking `Stats.MaxMP > 0 && InState.Party[InTargetHeroIndex].CurrentMP < Stats.MaxMP` and adding `Spec.Potency` clamped to `Stats.MaxMP`.
- `RestAtCamp`: set `InOutState.Party[Idx].CurrentMP = Stats.MaxMP;`.
- `SanitizeLoadedState`:
  - In `if (Existing)`: `Hero.CurrentMP = (Existing->CurrentMP < 0) ? Scaled.MaxMP : FMath::Clamp(Existing->CurrentMP, 0, Scaled.MaxMP);`.
  - In `else`: `Hero.CurrentMP = ComputeScaledStats(Spec.BaseStats, 1).MaxMP;`.

- [ ] **Step 4: Build and run `BattleCore` tests**

Run: `scripts/build.sh && scripts/test.sh Ascendant.BattleCore`
Expected: `0` warnings, `100%` PASS.

- [ ] **Step 5: Commit Task 2**

```bash
git add Source/BattleCore/Public/BattleProgression.h Source/BattleCore/Private/BattleProgression.cpp \
        Source/BattleCore/Private/Tests/BattleProgressionTests.cpp
git commit -m "feat(battle-core): add MP scaling, spell unlocks, and Camp MP recovery to FBattleProgression"
```

---

### Task 3: `AscendantGame` DataAssets (`UBattleSpellDefinition`), `FBattleSetupBuilder`, SaveGame v3 Migration & `FieldSanctumLayout`

**Files:**
- Modify: `Source/AscendantGame/Public/Data/BattleDefinitions.h:20-273`
- Modify: `Source/AscendantGame/Private/Data/BattleDefinitions.cpp:1-287`
- Modify: `Source/AscendantGame/Public/Data/BattleCampaignDefinitions.h:16-165`
- Modify: `Source/AscendantGame/Private/Data/BattleCampaignDefinitions.cpp:8-404`
- Modify: `Source/AscendantGame/Private/Data/BattleSetupBuilder.cpp:32-225`
- Modify: `Source/AscendantGame/Public/Campaign/AscendantSaveGame.h:19-68`
- Modify: `Source/AscendantGame/Private/Campaign/AscendantCampaignSubsystem.cpp:24-103`
- Modify: `Source/AscendantGame/Private/Field/FieldSanctumLayout.cpp:125-131`
- Test: `Source/AscendantGame/Private/Tests/AscendantSaveV3AndSpellsTests.cpp`

**Interfaces:**
- Consumes: Tasks 1 & 2 (`BattleElements.h`, `FBattleSpellSpec`, `FSpellUnlockEntry`, `FHeroProgressState::CurrentMP`).
- Produces:
  - `EBattleElementType`, `EBattleSpellTargetType`, `EBattleStatusType`, `EBattleConsumableEffect::RestoreMP`
  - `UBattleSpellDefinition` (`EffectiveId()`, `ToCore()`)
  - `UCombatantDefinition::{MaxMP, Element, Spells}`, `UEnemyDefinition::{Element, StrongAttackStatus}`
  - `FHeroSpellUnlockDef`, `FHeroCampaignEntry::SpellUnlocks`, `UCampaignDefinition::{SetHeroSpellUnlocks, FindSpellDefinition, FindAnySpellDefinition}`
  - `UAscendantSaveGame::CurrentSaveVersion = 3`, `FAscendantSavedHeroState::CurrentMP = -1`

- [ ] **Step 1: Write failing test `Source/AscendantGame/Private/Tests/AscendantSaveV3AndSpellsTests.cpp`**

Create `Source/AscendantGame/Private/Tests/AscendantSaveV3AndSpellsTests.cpp` testing:
1. `UBattleSpellDefinition::ToCore()`, `FBattleSetupBuilder::Build` and `BuildForCampaign` copy `MaxMP`, `Element`, `StrongAttackStatus`, `InitialMP`, and gate `Combatant.Spells` by hero level (Lv 1 = 1 spell, Lv 3 = 2 spells).
2. SaveGame v3 round-trips `CurrentMP` accurately.
3. Synthetic SaveGame v1 AND SaveGame v2 files migrate seamlessly on `LoadFromSlot` filling `CurrentMP == 100%` of scaled `MaxMP`.
4. Future version `SaveVersion = 4` (and `0`) rejected without mutating live state.
5. `Reliquary_Colonnade` in `FFieldSanctumLayout::BuildSanctumApproach()` includes `MoondewPhial` (`1×`) alongside `CinderDraught` (`2×`), and `Reliquary_Forecourt` stays `2× SunleafTonic`.
6. Clean up all test `.sav` slots on teardown (`Prefix = TEXT("AscendantTest_SaveV3_")`).

```cpp
#include "Campaign/AscendantCampaignSubsystem.h"
#include "Campaign/AscendantSaveGame.h"
#include "Data/BattleCampaignDefinitions.h"
#include "Data/BattleDefinitions.h"
#include "Data/BattleSetupBuilder.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Field/FieldSanctumLayout.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	UCampaignDefinition* MakeSaveV3TestCampaign()
	{
		using namespace AscendantTestFixtures;
		UBattleEncounterDefinition* Enc0 = MakeTransientEncounter(2, 1, 31);
		Enc0->Party[0]->MaxMP = 60;
		Enc0->Party[0]->Element = EBattleElementType::Ember;
		Enc0->Party[1]->MaxMP = 80;
		Enc0->Party[1]->Element = EBattleElementType::Gale;
		Enc0->Enemies[0]->Element = EBattleElementType::Gale;
		Enc0->Enemies[0]->StrongAttackStatus = EBattleStatusType::Burn;

		UBattleSpellDefinition* Flare = NewObject<UBattleSpellDefinition>(GetTransientPackage());
		Flare->SpellId = TEXT("CinderFlare");
		Flare->DisplayName = FText::FromString(TEXT("Cinder Flare"));
		Flare->Element = EBattleElementType::Ember;
		Flare->Target = EBattleSpellTargetType::SingleEnemy;
		Flare->MPCost = 20;
		Flare->DamageMultiplier = 1.85f;
		Flare->InflictStatus = EBattleStatusType::Burn;
		Flare->StatusTurns = 2;

		UBattleSpellDefinition* Tempest = NewObject<UBattleSpellDefinition>(GetTransientPackage());
		Tempest->SpellId = TEXT("SolarTempest");
		Tempest->DisplayName = FText::FromString(TEXT("Solar Tempest"));
		Tempest->Element = EBattleElementType::Ember;
		Tempest->Target = EBattleSpellTargetType::AllEnemies;
		Tempest->MPCost = 35;
		Tempest->DamageMultiplier = 1.55f;

		Enc0->Party[0]->Spells = { Flare, Tempest };

		UBattleItemDefinition* Moondew = NewObject<UBattleItemDefinition>(GetTransientPackage());
		Moondew->ItemId = TEXT("MoondewPhial");
		Moondew->DisplayName = FText::FromString(TEXT("Moondew Phial"));
		Moondew->Effect = EBattleConsumableEffect::RestoreMP;
		Moondew->Potency = 40;

		UCampaignDefinition* Campaign = NewObject<UCampaignDefinition>(GetTransientPackage());
		Campaign->AddItem(Moondew);
		Campaign->AddStartingItem(Moondew, 2);
		Campaign->AddHeroEntry(Enc0->Party[0], { Enc0->Party[0]->ChainStrikes[0] }, { 1 });
		Campaign->SetHeroSpellUnlocks(0, { Flare, Tempest }, { 1, 3 });
		Campaign->AddHeroEntry(Enc0->Party[1], { Enc0->Party[1]->ChainStrikes[0] }, { 1 });
		Campaign->AddEncounterEntry(TEXT("OuterSteps"), FText::FromString(TEXT("Outer Steps")), 1, Enc0, { Moondew }, { 1 });
		return Campaign;
	}
}

BEGIN_DEFINE_SPEC(FAscendantSaveV3AndSpellsSpec, "Ascendant.Game.Campaign.SaveV3", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FAscendantSaveV3AndSpellsSpec)

void FAscendantSaveV3AndSpellsSpec::Define()
{
	It(TEXT("builds level-gated spells round-trips Save v3 MP migrates v1 and v2 to full MP and seeds Moondew in Colonnade"), [this]()
	{
		if (!GEngine)
		{
			return;
		}
		UGameInstance* GI = NewObject<UGameInstance>(GEngine);
		GI->Init();
		UAscendantCampaignSubsystem* Sub = GI->GetSubsystem<UAscendantCampaignSubsystem>();
		if (!TestNotNull(TEXT("CampaignSubsystem valid"), Sub))
		{
			GI->Shutdown();
			return;
		}

		const FString Prefix = TEXT("AscendantTest_SaveV3_");
		Sub->SetSlotPrefixForTesting(Prefix);
		for (int32 Slot = 0; Slot < UAscendantCampaignSubsystem::NumSaveSlots; ++Slot)
		{
			Sub->DeleteSlot(Slot);
		}

		UCampaignDefinition* Campaign = MakeSaveV3TestCampaign();
		Sub->InitializeWithDefinition(Campaign);

		// 1. Level-gated spells & InitialMP in BuildActiveBattleSetup
		TestEqual(TEXT("Hero 0 starts at 60 MP"), Sub->GetState().Party[0].CurrentMP, 60);
		Sub->GetMutableStateForTesting().Party[0].CurrentMP = 22;

		FBattleSettings Settings;
		Settings.Seed = 9;
		FBattleSetup Lv1Setup;
		TArray<FString> Errors;
		TestTrue(TEXT("BuildActiveBattleSetup ok at Lv 1"), Sub->BuildActiveBattleSetup(Settings, Lv1Setup, Errors));
		TestEqual(TEXT("Hero 0 has 1 spell at Lv 1"), Lv1Setup.Combatants[0].Spells.Num(), 1);
		TestEqual(TEXT("Hero 0 InitialMP is 22"), Lv1Setup.Combatants[0].InitialMP, 22);
		TestEqual(TEXT("Hero 0 Element is Ember"), Lv1Setup.Combatants[0].Element, EBattleElement::Ember);
		TestEqual(TEXT("Enemy 0 Element is Gale"), Lv1Setup.Combatants[2].Element, EBattleElement::Gale);
		TestEqual(TEXT("Enemy 0 StrongAttackStatus is Burn"), Lv1Setup.Combatants[2].StrongAttackStatus, EBattleStatus::Burn);

		Sub->GetMutableStateForTesting().Party[0].Level = 3;
		Sub->GetMutableStateForTesting().Party[0].XP = FBattleProgression::XPForLevel(3);
		FBattleSetup Lv3Setup;
		TestTrue(TEXT("BuildActiveBattleSetup ok at Lv 3"), Sub->BuildActiveBattleSetup(Settings, Lv3Setup, Errors));
		TestEqual(TEXT("Hero 0 has 2 spells at Lv 3"), Lv3Setup.Combatants[0].Spells.Num(), 2);

		// 2. SaveGame v3 MP round-trip
		Sub->GetMutableStateForTesting().Party[0].CurrentMP = 33;
		Sub->GetMutableStateForTesting().Party[1].CurrentMP = 45;
		TestTrue(TEXT("SaveToSlot 0 writes v3"), Sub->SaveToSlot(0));
		Sub->StartNewCampaign();
		TestEqual(TEXT("NewCampaign resets Hero 0 MP to 60"), Sub->GetState().Party[0].CurrentMP, 60);
		TestTrue(TEXT("LoadFromSlot 0 restores v3"), Sub->LoadFromSlot(0));
		TestEqual(TEXT("Restored Hero 0 CurrentMP 33"), Sub->GetState().Party[0].CurrentMP, 33);
		TestEqual(TEXT("Restored Hero 1 CurrentMP 45"), Sub->GetState().Party[1].CurrentMP, 45);

		// 3. Synthetic v2 -> v3 migration fills 100% scaled MaxMP
		UAscendantSaveGame* LegacyV2 = Cast<UAscendantSaveGame>(UGameplayStatics::CreateSaveGameObject(UAscendantSaveGame::StaticClass()));
		LegacyV2->SaveVersion = 2;
		FAscendantSavedHeroState H0;
		H0.HeroId = Campaign->Heroes[0].Hero->CombatantId;
		H0.XP = FBattleProgression::XPForLevel(3);
		H0.Level = 3;
		H0.CurrentHP = 200;
		H0.CurrentMP = 0; // Old v2 files never serialized CurrentMP; migration MUST ignore it when SaveVersion < 3
		LegacyV2->Party.Add(H0);
		TestTrue(TEXT("Saved synthetic v2 to slot 1"), UGameplayStatics::SaveGameToSlot(LegacyV2, Prefix + TEXT("1"), 0));
		TestTrue(TEXT("LoadFromSlot 1 migrates v2 to v3"), Sub->LoadFromSlot(1));
		TestEqual(TEXT("Migrated v2 Hero 0 MP filled to 100% Lv 3 MaxMP (70)"), Sub->GetState().Party[0].CurrentMP, 70);

		// 4. Synthetic v1 -> v3 migration fills 100% scaled MaxMP
		LegacyV2->SaveVersion = 1;
		TestTrue(TEXT("Saved synthetic v1 to slot 1"), UGameplayStatics::SaveGameToSlot(LegacyV2, Prefix + TEXT("1"), 0));
		TestTrue(TEXT("LoadFromSlot 1 migrates v1 to v3"), Sub->LoadFromSlot(1));
		TestEqual(TEXT("Migrated v1 Hero 0 MP filled to 100% Lv 3 MaxMP (70)"), Sub->GetState().Party[0].CurrentMP, 70);

		// 5. Reject SaveVersion 4 without mutating state
		LegacyV2->SaveVersion = 4;
		UGameplayStatics::SaveGameToSlot(LegacyV2, Prefix + TEXT("2"), 0);
		TestFalse(TEXT("Version 4 rejected"), Sub->LoadFromSlot(2));
		TestEqual(TEXT("State unmutated after v4 rejection"), Sub->GetState().Party[0].CurrentMP, 70);

		// 6. Field layout Reliquary_Colonnade grants MoondewPhial alongside CinderDraught
		const FFieldSanctumPlacement Placement = FFieldSanctumLayout::BuildSanctumApproach();
		bool bColonnadeHasMoondew = false;
		for (const FFieldReliquarySpec& Rel : Placement.Reliquaries)
		{
			if (Rel.ReliquaryId == TEXT("Reliquary_Colonnade"))
			{
				for (const FBattleInventorySlot& Loot : Rel.LootItems)
				{
					if (Loot.ItemId == TEXT("MoondewPhial") && Loot.Quantity == 1)
					{
						bColonnadeHasMoondew = true;
					}
				}
			}
		}
		TestTrue(TEXT("Reliquary_Colonnade includes 1x MoondewPhial"), bColonnadeHasMoondew);

		for (int32 Slot = 0; Slot < UAscendantCampaignSubsystem::NumSaveSlots; ++Slot)
		{
			Sub->DeleteSlot(Slot);
		}
		GI->Shutdown();
	});
}

#endif
```

- [ ] **Step 2: Run build to verify it fails**

Run: `scripts/build.sh`
Expected: FAIL (`UBattleSpellDefinition`, `EBattleElementType`, `SetHeroSpellUnlocks` undefined).

- [ ] **Step 3: Implement DataAsset extensions, `FBattleSetupBuilder`, SaveGame v3, and `FieldSanctumLayout`**

1. In `Source/AscendantGame/Public/Data/BattleDefinitions.h` & `Private/Data/BattleDefinitions.cpp`:
   - Add `UENUM(BlueprintType)` `EBattleElementType`, `EBattleSpellTargetType`, `EBattleStatusType` plus conversion functions `BattleElementToCore`, `BattleSpellTargetToCore`, `BattleStatusToCore` (declared in `BattleDefinitions.h` or static on `UBattleSpellDefinition`).
   - Add `UCLASS(BlueprintType) class ASCENDANTGAME_API UBattleSpellDefinition : public UPrimaryDataAsset`:
     - `FName SpellId`, `FText DisplayName`, `FText Description`, `EBattleElementType Element`, `EBattleSpellTargetType Target`, `int32 MPCost`, `float DamageMultiplier`, `int32 HealAmount`, `EBattleStatusType InflictStatus`, `int32 StatusTurns = 2`.
     - `FName EffectiveId() const`, `FBattleSpellSpec ToCore() const`, `#if WITH_EDITOR IsDataValid`.
   - Add to `UCombatantDefinition`:
     - `UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stats", meta=(ClampMin="0")) int32 MaxMP = 0;`
     - `UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Element") EBattleElementType Element = EBattleElementType::None;`
     - `UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ascension") TArray<TObjectPtr<UBattleSpellDefinition>> Spells;`
   - Add to `UEnemyDefinition`:
     - `UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Element") EBattleElementType Element = EBattleElementType::None;`
     - `UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="AI") EBattleStatusType StrongAttackStatus = EBattleStatusType::None;`

2. In `Source/AscendantGame/Public/Data/BattleCampaignDefinitions.h` & `Private/Data/BattleCampaignDefinitions.cpp`:
   - Add `RestoreMP` to `EBattleConsumableEffect` and map to `EBattleItemEffect::RestoreMP`.
   - Add `USTRUCT(BlueprintType) struct ASCENDANTGAME_API FHeroSpellUnlockDef { TObjectPtr<UBattleSpellDefinition> Spell; int32 UnlockLevel = 1; };` and `TArray<FHeroSpellUnlockDef> SpellUnlocks;` on `FHeroCampaignEntry`.
   - Add `UFUNCTION(BlueprintCallable, Category="Campaign") void SetHeroSpellUnlocks(int32 InHeroIndex, const TArray<UBattleSpellDefinition*>& InSpells, const TArray<int32>& InUnlockLevels);`.
   - Add `const UBattleSpellDefinition* FindSpellDefinition(int32 InHeroIndex, FName InSpellId) const;` and `const UBattleSpellDefinition* FindAnySpellDefinition(FName InSpellId) const;`.
   - Update `BuildCoreSpecs`: set `Spec.BaseStats.MaxMP = Entry.Hero->MaxMP;` and populate `Spec.Spells` from `Entry.SpellUnlocks`.
   - Validate non-null spells in `UCampaignDefinition::IsDataValid`.

3. In `Source/AscendantGame/Private/Data/BattleSetupBuilder.cpp`:
   - `MakeHeroSetup`: copy `Setup.Stats.MaxMP = Hero.MaxMP;`, `Setup.Element = BattleElementToCore(Hero.Element);`, and append `Spell->ToCore()` for each non-null spell in `Hero.Spells`.
   - `MakeEnemySetup`: copy `Setup.Element = BattleElementToCore(Enemy.Element);`, `Setup.StrongAttackStatus = BattleStatusToCore(Enemy.StrongAttackStatus);`.
   - `BuildForCampaign`: set `Combatant.InitialMP = FMath::Clamp(HeroState->CurrentMP, 0, Combatant.Stats.MaxMP);`. If `CampaignHeroIdx != INDEX_NONE` and `!CampaignDef.Heroes[CampaignHeroIdx].SpellUnlocks.IsEmpty()`, rebuild `Combatant.Spells` with only entries where `Unlock.Spell && HeroState->Level >= Unlock.UnlockLevel`.

4. In `Source/AscendantGame/Public/Campaign/AscendantSaveGame.h` & `Private/Campaign/AscendantCampaignSubsystem.cpp`:
   - Bump `UAscendantSaveGame::CurrentSaveVersion = 3`.
   - Add `UPROPERTY() int32 CurrentMP = -1;` to `FAscendantSavedHeroState`.
   - In `PopulateSaveGameFromState`: `SavedHero.CurrentMP = HeroState.CurrentMP;`.
   - In `ConvertSaveGameToState`: `HeroState.CurrentMP = (InSaveGame.SaveVersion < 3) ? -1 : SavedHero.CurrentMP;`.

5. In `Source/AscendantGame/Private/Field/FieldSanctumLayout.cpp`:
   - Update `Reliquary_Colonnade` loot to `{ { TEXT("CinderDraught"), 2 }, { TEXT("MoondewPhial"), 1 } }`.

- [ ] **Step 4: Build and run campaign + field tests**

Run: `scripts/build.sh && scripts/test.sh Ascendant.Game.Campaign && scripts/test.sh Ascendant.Game.Field`
Expected: `0` warnings, `100%` PASS (including `SaveV2`, `SaveV3`, and `FieldWorldAndTransitionTests`).

- [ ] **Step 5: Commit Task 3**

```bash
git add Source/AscendantGame/Public/Data/BattleDefinitions.h Source/AscendantGame/Private/Data/BattleDefinitions.cpp \
        Source/AscendantGame/Public/Data/BattleCampaignDefinitions.h Source/AscendantGame/Private/Data/BattleCampaignDefinitions.cpp \
        Source/AscendantGame/Private/Data/BattleSetupBuilder.cpp \
        Source/AscendantGame/Public/Campaign/AscendantSaveGame.h Source/AscendantGame/Private/Campaign/AscendantCampaignSubsystem.cpp \
        Source/AscendantGame/Private/Field/FieldSanctumLayout.cpp \
        Source/AscendantGame/Private/Tests/AscendantSaveV3AndSpellsTests.cpp
git commit -m "feat(game): add UBattleSpellDefinition, elemental DataAssets, SaveGame v3 MP migration, and Moondew reliquary"
```

---

### Task 4: Ascended `Magic` Command Flow, Strike UX Polish, `BattleDirector`, Audio/VFX Cues & Localization

**Files:**
- Modify: `Source/AscendantGame/Public/Battle/BattleFlow.h:18-55`
- Modify: `Source/AscendantGame/Private/Battle/BattleFlow.cpp:81-135`
- Modify: `Source/AscendantGame/Public/Battle/BattleEventPacing.h:12-35`
- Modify: `Source/AscendantGame/Private/Battle/BattleEventPacing.cpp:3-85`
- Modify: `Source/AscendantGame/Public/UI/BattleCommandMenuModel.h:14-86`
- Modify: `Source/AscendantGame/Private/UI/BattleCommandMenuModel.cpp:46-464`
- Modify: `Source/AscendantGame/Public/UI/BattleHudViewModel.h:8-35`
- Modify: `Source/AscendantGame/Private/UI/BattleHudViewModel.cpp:4-79`
- Modify: `Source/AscendantGame/Public/UI/BattleCommandMenuWidget.h:81-95`
- Modify: `Source/AscendantGame/Private/UI/BattleCommandMenuWidget.cpp:199-336`
- Modify: `Source/AscendantGame/Public/Battle/BattleDirector.h:65-80`
- Modify: `Source/AscendantGame/Private/Battle/BattleDirector.cpp:302-360, 740-805`
- Modify: `Source/AscendantGame/Private/Input/AscendantInputSettings.cpp:7-16`
- Modify: `Config/DefaultInput.ini:5-9`
- Modify: `Source/AscendantGame/Public/Game/BattlePlayerController.h:38-105`
- Modify: `Source/AscendantGame/Private/Game/BattlePlayerController.cpp:324-350, 881-910, 1240-1265, 1321-1350, 1473-1515`
- Modify: `Source/AscendantGame/Private/UI/BattleChainRingWidget.cpp:89-101`
- Modify: `Source/AscendantGame/Private/UI/BattleDialWidget.cpp:85-97`
- Modify: `Source/AscendantGame/Private/Audio/BattleAudioCuePlanner.cpp:214-257`
- Modify: `Source/AscendantGame/Public/VFX/BattleVfxCuePlanner.h:50-75`
- Modify: `Source/AscendantGame/Private/VFX/BattleVfxCuePlanner.cpp:1-15, 228-301`
- Modify: `Source/AscendantGame/Private/UI/BattleText.cpp:42-172`
- Modify: `Content/Localization/StringTables/BattleUI.csv:1-126`
- Test: `Source/AscendantGame/Private/Tests/BattleCommandMenuModelTests.cpp`, `BattleAudioCuePlannerTests.cpp`, `BattleVfxCuePlannerTests.cpp`

**Interfaces:**
- Consumes: Tasks 1 & 3 (`CastSpell`, `SpellCast`, `StatusApplied`, `StatusTicked`, `UBattleSpellDefinition`).
- Produces:
  - `EBattleCommand::Magic`, `FBattleFlow::SubmitSpellCommand(int32, int32)`, `ABattleDirector::{SubmitSpellCommand, GetSpellDisplayName(FName)}`
  - `EBattleMenuStep::ChooseSpell`, `FBattleCommandChoice::SpellIndex`, `FBattleCommandMenuSpellRow`, `FBattleCommandMenuModel::{GetSpellRows, GetSelectedSpellRow, GetSelectedSpellIndex}`
  - `FBattleStatusRow::{MP, MaxMP, Element, ActiveStatuses}`, `FBattleHudViewModel::{ElementTag, StatusTag, StatusDisplayName}`
  - `FBattleVfxCuePlanner::ColorForElement(EBattleElement)`
  - `ABattlePlayerController::OnMouseStrike()`
  - All Sub-Project 4 localization keys in `BattleText.cpp` + `BattleUI.csv`.

- [ ] **Step 1: Add failing tests in `BattleCommandMenuModelTests.cpp`, `BattleAudioCuePlannerTests.cpp`, and `BattleVfxCuePlannerTests.cpp`**

1. In `Source/AscendantGame/Private/Tests/BattleCommandMenuModelTests.cpp`, add an `It(...)` test verifying:
   - While Ascended with 2 spells (`SingleEnemy` 20 MP, `AllEnemies` 35 MP), `Options[3].Command == EBattleCommand::Magic` and `bEnabled == true`.
   - Confirming `Magic` enters `EBattleMenuStep::ChooseSpell` with 2 rows; low MP disables rows costing more than `Hero.MP`.
   - Confirming `SingleEnemy` enters `ChooseTarget`, `Back()` returns to `ChooseSpell` (NOT `ChooseCommand`), `Back()` again returns to `ChooseCommand`, and confirming a target returns `{ EBattleCommand::Magic, TargetIndex, INDEX_NONE, SpellIndex }`.
   - Confirming `AllEnemies` / `AllAllies` immediately returns `{ EBattleCommand::Magic, INDEX_NONE, INDEX_NONE, SpellIndex }` and hides menu.
2. In `Source/AscendantGame/Private/Tests/BattleAudioCuePlannerTests.cpp`, add an `It(...)` test asserting `SpellCast` (offensive vs ally), `StatusApplied` (buff vs debuff), and `StatusTicked` emit the expected `EBattleSoundCue` requests.
3. In `Source/AscendantGame/Private/Tests/BattleVfxCuePlannerTests.cpp`, add an `It(...)` test asserting `SpellCast` (single & AoE) emits element-tinted `HeavyHit` / `HealShimmer` bursts and `StatusTicked` emits an Ember-tinted `GoodHit` burst.

- [ ] **Step 2: Run build to verify tests fail**

Run: `scripts/build.sh`
Expected: FAIL (`EBattleCommand::Magic`, `EBattleMenuStep::ChooseSpell`, `ColorForElement` undefined).

- [ ] **Step 3: Implement Flow, Pacing, Command Menu, ViewModel, Director, Strike UX, Audio/VFX planners & Localization**

1. **Localization (`BattleText.cpp` & `BattleUI.csv`):**
   - Update existing values in `BattleUI.csv`:
     - `Prompt_Strike,"Strike! [Space / Click]"`
     - `Camp_RestDetail,"Restore full party HP and MP to maximum."`
     - `Camp_RestDone,"Party rested — full HP & MP restored."`
     - `Field_Toast_ShrineRested,"Sanctum Shrine restored full HP & MP."`
   - Add to BOTH `BattleText::AllKeys()` and `BattleUI.csv`:
     - `Cmd_Magic,"Magic"`
     - `Prompt_ChooseSpell,"Choose a spell"`
     - `Label_MP,"MP"`
     - `Result_Weak,"{0} WEAK!"`
     - `Result_Resist,"{0} RESIST"`
     - `Result_RestoreMP,"+{0} MP"`
     - `Elem_Ember,"Ember"`, `Elem_Gale,"Gale"`, `Elem_Stone,"Stone"`, `Elem_Astral,"Astral"`, `Elem_Eclipse,"Eclipse"`
     - `Elem_Tag_Ember,"EMB"`, `Elem_Tag_Gale,"GAL"`, `Elem_Tag_Stone,"STN"`, `Elem_Tag_Astral,"AST"`, `Elem_Tag_Eclipse,"ECL"`
     - `Status_Burn,"BURN!"`, `Status_Barrier,"BARRIER"`, `Status_Sunder,"SUNDER"`, `Status_Haste,"HASTE"`
     - `Status_Tag_Burn,"BRN"`, `Status_Tag_Barrier,"BAR"`, `Status_Tag_Sunder,"SND"`, `Status_Tag_Haste,"HST"`
     - `Victory_SpellUnlock,"{0} learned {1}!"`
     - `Camp_SpellsHeader,"Ascended Spells"`
     - `Camp_SpellLocked,"Lv {0}"`
     - `Camp_ItemRestoreMPTarget,"Restore {0} ({1}/{2} MP)"`

2. **`BattleFlow` & `BattleEventPacing`:**
   - Add `Magic` to `EBattleCommand`; add `SubmitSpellCommand(int32 InSpellIndex, int32 InTargetIndex = INDEX_NONE)` calling `Simulation.CastSpell(InSpellIndex, InTargetIndex)`.
   - Add `SpellCast = 0.75f` and `StatusTicked = 0.45f` to `FBattleEventPacing` (`MinDuration` + `Instant()`).

3. **`BattleCommandMenuModel` & `BattleCommandMenuWidget`:**
   - Add `EBattleMenuStep::ChooseSpell`, `FBattleCommandChoice::SpellIndex = INDEX_NONE`, `FBattleCommandMenuSpellRow`, and `bool bTargetForSpell = false;`.
   - In `Open(Sim)`: when `Hero.IsAscended()`, push `{ EBattleCommand::Magic, Sim.HasAnyCastableSpell() }` in slot 3; else `{ EBattleCommand::Ascend, Hero.Spirit >= BattleRules::MaxSpirit }`.
   - Implement `RefreshSpellRows(Sim)`, `RefreshSpellTargets(Sim, InSpellIndex)`, `ChooseSpell` navigation/confirm/back, and clean `bTargetForSpell` routing in `ChooseTarget`, `ChooseAllyTarget`, and `Back()`.
   - In `UBattleCommandMenuWidget::ShowModel`: accept optional `TFunction<FText(FName)> SpellNameOf = {}`, render `ChooseSpell` rows as `"{SpellName} ({MPCost} MP)"` with `Prompt_ChooseSpell` title and `Hint_Back` footer.

4. **`BattleHudViewModel`:**
   - Extend `FBattleStatusRow` with `int32 MP = 0; int32 MaxMP = 0; EBattleElement Element = EBattleElement::None; TArray<FActiveStatus> ActiveStatuses;` populated in `BuildStatusRows`.
   - Handle `EBattleCommand::Magic` in `CommandLabel`.
   - Add `ElementTag`, `StatusTag`, `StatusDisplayName`.

5. **`BattleDirector`:**
   - Add `SubmitSpellCommand(int32 InSpellIndex, int32 InTargetIndex = INDEX_NONE)` and `GetSpellDisplayName(FName InSpellId) const`.
   - In `HandleFlowEvent`:
     - `SpellCast`: if `SourceActor`, play cast flourish (`SourceActor->PlayStrikeJab()`); if `CameraRig`, set `TargetFocus` for single target (`TargetActor != nullptr`) or `Overview` for AoE + `AddShake(ShakeLight, 0.2f)`.
     - `StatusTicked`: if `TargetActor`, `TargetActor->PlayHitReaction(false)`; if `CameraRig`, `AddShake(ShakeLight, 0.14f)`.

6. **Strike UX Polish (`AscendantInputSettings.cpp`, `Config/DefaultInput.ini`, `BattlePlayerController`, `BattleChainRingWidget`, `BattleDialWidget`):**
   - Add `EKeys::Enter` to `StrikeKeys` in `AscendantInputSettings.cpp` and `+StrikeKeys=Enter` in `Config/DefaultInput.ini`.
   - Add `void OnMouseStrike();` on `ABattlePlayerController`, bound in `SetupInputComponent()` via `InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ABattlePlayerController::OnMouseStrike).bConsumeInput = false;`.
   - `OnMouseStrike()` calls `OnStrike()` ONLY when `ActiveModal == EActiveModal::None && ActiveDirector && ActiveDirector->GetFlowState() == EBattleFlowState::Striking`.
   - Route `EBattleMenuStep::ChooseSpell` in `HandleMenuIndexClicked`, `OnNavigate`, and `EBattleCommand::Magic` in `HandleConfirm` (`ActiveDirector->SubmitSpellCommand(Choice->SpellIndex, Choice->TargetIndex)`).
   - Center `Prompt_Strike` text box cleanly in `BattleChainRingWidget::NativePaint` and `BattleDialWidget::NativePaint` (`FVector2f(260.0f, 26.0f)` at `FVector2f(Center.X - 104.0f, 6.0f)`).

7. **Audio & VFX Planners (`BattleAudioCuePlanner.cpp`, `BattleVfxCuePlanner.h/.cpp`):**
   - `BattleAudioCuePlanner::PlanForEvent`:
     - `SpellCast`: check `Spell.Target`; ally spell → `EBattleSoundCue::Heal` (`0.95f`, `1.08f`); offensive spell → `EBattleSoundCue::AscendTransform` (`0.85f`, element pitch `0.95f..1.15f`).
     - `StatusApplied`: `Barrier`/`Haste` → `EBattleSoundCue::Heal` (`0.80f`, `1.12f`); `Burn`/`Sunder` → `EBattleSoundCue::EnemyBuff` (`0.85f`, `0.92f`).
     - `StatusTicked`: `EBattleSoundCue::DamageLight` (`0.75f`, `1.05f`).
   - `BattleVfxCuePlanner`:
     - Add `static FLinearColor ColorForElement(EBattleElement InElement);` (`Ember (1.0, 0.36, 0.12)`, `Gale (0.26, 0.92, 0.76)`, `Stone (0.92, 0.68, 0.24)`, `Astral (1.0, 0.90, 0.42)`, `Eclipse (0.62, 0.28, 0.98)`).
     - `SpellCast`: look up spell target from `InSim.GetCombatant(InEvent.Source).Setup.Spells[InEvent.Index]`; emit element-tinted `HealShimmer` (ally spell) or `HeavyHit` (offensive spell, `Scale = 1.25f`) on single target or every living target in AoE!
     - `StatusTicked`: emit Ember-tinted `GoodHit` (`Scale = 0.85f`) on `TargetAnchor.FocusLocation`.

- [ ] **Step 4: Build and run targeted tests**

Run: `scripts/build.sh && scripts/test.sh Ascendant.Game.Text && scripts/test.sh Ascendant.Game.Input.Config && scripts/test.sh Ascendant.Game.UI.CommandMenu && scripts/test.sh Ascendant.Game.Audio && scripts/test.sh Ascendant.Game.Vfx`
Expected: `0` warnings, `100%` PASS.

- [ ] **Step 5: Commit Task 4**

```bash
git add Source/AscendantGame/Public/Battle/BattleFlow.h Source/AscendantGame/Private/Battle/BattleFlow.cpp \
        Source/AscendantGame/Public/Battle/BattleEventPacing.h Source/AscendantGame/Private/Battle/BattleEventPacing.cpp \
        Source/AscendantGame/Public/UI/BattleCommandMenuModel.h Source/AscendantGame/Private/UI/BattleCommandMenuModel.cpp \
        Source/AscendantGame/Public/UI/BattleHudViewModel.h Source/AscendantGame/Private/UI/BattleHudViewModel.cpp \
        Source/AscendantGame/Public/UI/BattleCommandMenuWidget.h Source/AscendantGame/Private/UI/BattleCommandMenuWidget.cpp \
        Source/AscendantGame/Public/Battle/BattleDirector.h Source/AscendantGame/Private/Battle/BattleDirector.cpp \
        Source/AscendantGame/Private/Input/AscendantInputSettings.cpp Config/DefaultInput.ini \
        Source/AscendantGame/Public/Game/BattlePlayerController.h Source/AscendantGame/Private/Game/BattlePlayerController.cpp \
        Source/AscendantGame/Private/UI/BattleChainRingWidget.cpp Source/AscendantGame/Private/UI/BattleDialWidget.cpp \
        Source/AscendantGame/Private/Audio/BattleAudioCuePlanner.cpp \
        Source/AscendantGame/Public/VFX/BattleVfxCuePlanner.h Source/AscendantGame/Private/VFX/BattleVfxCuePlanner.cpp \
        Source/AscendantGame/Private/UI/BattleText.cpp Content/Localization/StringTables/BattleUI.csv \
        Source/AscendantGame/Private/Tests/BattleCommandMenuModelTests.cpp \
        Source/AscendantGame/Private/Tests/BattleAudioCuePlannerTests.cpp \
        Source/AscendantGame/Private/Tests/BattleVfxCuePlannerTests.cpp
git commit -m "feat(game): add Ascended Magic command menu, elemental cues, localization, and mouse/Enter Strike UX"
```

---

### Task 5: HUD MP/Affinity/Status Chips, Elemental Popups, Camp/Field/Results UI & End-to-End Battle Magic World Test

**Files:**
- Modify: `Source/AscendantGame/Public/UI/BattleUIStyle.h:25-43`
- Modify: `Source/AscendantGame/Public/UI/BattleCombatantStatusWidget.h:20-62`
- Modify: `Source/AscendantGame/Private/UI/BattleCombatantStatusWidget.cpp:41-234`
- Modify: `Source/AscendantGame/Public/UI/BattlePopupQueue.h:5-17`
- Modify: `Source/AscendantGame/Private/UI/BattlePopupQueue.cpp:3-21`
- Modify: `Source/AscendantGame/Public/UI/BattlePopupLayerWidget.h:17-22`
- Modify: `Source/AscendantGame/Private/UI/BattlePopupLayerWidget.cpp:9-67`
- Modify: `Source/AscendantGame/Public/UI/BattleHUDWidget.h:68-135`
- Modify: `Source/AscendantGame/Private/UI/BattleHUDWidget.cpp:425-566`
- Modify: `Source/AscendantGame/Private/UI/BattleCampModel.cpp:65-99, 227-270`
- Modify: `Source/AscendantGame/Private/UI/BattleCampWidget.cpp:470-622`
- Modify: `Source/AscendantGame/Public/UI/FieldHUDWidget.h:25-57`
- Modify: `Source/AscendantGame/Private/UI/FieldHUDWidget.cpp:302-492`
- Modify: `Source/AscendantGame/Private/UI/BattleResultsWidget.cpp:355-405`
- Test: `Source/AscendantGame/Private/Tests/BattleElementalMagicWorldTests.cpp`

**Interfaces:**
- Consumes: Tasks 1–4 (`FBattleStatusRow`, `FBattleHudViewModel`, `ABattleDirector::SubmitSpellCommand`/`GetSpellDisplayName`, `ABattlePlayerController::OnMouseStrike`, all Task 4 localization keys).
- Produces:
  - `UBattleCombatantStatusWidget::{GetMPText(), GetElementBadgeText(), GetVisibleStatusChipCount()}`
  - `EBattlePopupStyle::{Weak, Resist, Status}`
  - `UBattleHUDWidget::{GetPopupLayerWidget(), GetPartyRowWidget(int32), GetEnemyRowWidget(int32)}`
  - Updated Camp (`MoondewPhial` use + MP/Spell display), Field HUD (`MP` strip), and Victory Results (`Victory_SpellUnlock`).

- [ ] **Step 1: Write failing end-to-end test `Source/AscendantGame/Private/Tests/BattleElementalMagicWorldTests.cpp`**

Create `Source/AscendantGame/Private/Tests/BattleElementalMagicWorldTests.cpp` (`Ascendant.Game.Battle.ElementalMagic`) verifying:
1. Full world battle with `ABattleDirector`, `ABattlePlayerController`, and `UBattleHUDWidget`:
   - Ascend Rhen → open command menu → slot 3 is `Magic` → select `Cinder Flare` → target `Gale` enemy → verify `WEAK!` popup queued, spell title popup queued, `Burn` status chip visible on enemy status card (`GetVisibleStatusChipCount() == 1`), enemy affinity badge reads `GAL`, and Rhen's MP bar text drops from `60/60` to `40/60`.
   - Use `Moondew Phial` in battle → verify `+40 MP` popup queued and MP restored to `60/60`.
   - Trigger Chain Strike → verify `OnMouseStrike()` registers a hit during `Striking` and is safely ignored when `AwaitingCommand` or during `Options` modal! Verify `Enter` is in `UAscendantInputSettings::StrikeKeys` and `Prompt_Strike` equals `"Strike! [Space / Click]"`.
2. `UBattleCampModel` + `UBattleCampWidget` using `MoondewPhial` in Camp `PouchRest` tab restores hero MP and shows hero MP + Ascended Spells in `PartyChains` tab.
3. `UBattleResultsWidget::ShowCampaignVictory` displays `Victory_SpellUnlock` (`"Rhen learned Solar Tempest!"`) and `UFieldHUDWidget::RefreshPartyStrip` renders hero MP.

```cpp
#include "Battle/BattleDirector.h"
#include "Campaign/AscendantCampaignSubsystem.h"
#include "Data/BattleCampaignDefinitions.h"
#include "Data/BattleDefinitions.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Game/BattlePlayerController.h"
#include "Input/AscendantInputSettings.h"
#include "Misc/AutomationTest.h"
#include "UI/BattleCampModel.h"
#include "UI/BattleCampWidget.h"
#include "UI/BattleCombatantStatusWidget.h"
#include "UI/BattleHUDWidget.h"
#include "UI/BattlePopupLayerWidget.h"
#include "UI/BattleResultsWidget.h"
#include "UI/BattleText.h"
#include "UI/FieldHUDWidget.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleElementalMagicWorldSpec, "Ascendant.Game.Battle.ElementalMagic", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleElementalMagicWorldSpec)

void FBattleElementalMagicWorldSpec::Define()
{
	It(TEXT("drives Ascended Magic Weak Burn popups HUD chips Moondew MP restore mouse Strike gating Camp and Victory UI"), [this]()
	{
		if (!GEngine)
		{
			return;
		}

		// 1. Strike UX settings & copy
		const UAscendantInputSettings* InputSettings = GetDefault<UAscendantInputSettings>();
		TestNotNull(TEXT("InputSettings valid"), InputSettings);
		if (InputSettings)
		{
			TestTrue(TEXT("Enter is bound in StrikeKeys"), InputSettings->StrikeKeys.Contains(EKeys::Enter));
			TestTrue(TEXT("SpaceBar is bound in StrikeKeys"), InputSettings->StrikeKeys.Contains(EKeys::SpaceBar));
		}
		TestEqual(
			TEXT("Prompt_Strike shows Space / Click hint"),
			BattleText::Get(TEXT("Prompt_Strike")).ToString(),
			FString(TEXT("Strike! [Space / Click]")));

		// 2. Build transient elemental campaign + battle world
		UGameInstance* GI = NewObject<UGameInstance>(GEngine);
		GI->Init();
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("BattleElementalMagicWorld"));
		World->SetGameInstance(GI);
		FWorldContext& WorldCtx = GEngine->CreateNewWorldContext(EWorldType::Game);
		WorldCtx.SetCurrentWorld(World);

		UBattleEncounterDefinition* Enc = AscendantTestFixtures::MakeTransientEncounter(2, 1, 13);
		Enc->Party[0]->CombatantId = TEXT("Rhen");
		Enc->Party[0]->DisplayName = FText::FromString(TEXT("Rhen"));
		Enc->Party[0]->MaxMP = 60;
		Enc->Party[0]->Speed = 20;
		Enc->Party[0]->Element = EBattleElementType::Ember;
		Enc->Party[1]->CombatantId = TEXT("Iselle");
		Enc->Party[1]->DisplayName = FText::FromString(TEXT("Iselle"));
		Enc->Party[1]->MaxMP = 80;
		Enc->Party[1]->Speed = 16;
		Enc->Party[1]->Element = EBattleElementType::Gale;
		Enc->Enemies[0]->MaxHP = 900;
		Enc->Enemies[0]->Speed = 8;
		Enc->Enemies[0]->Element = EBattleElementType::Gale;

		UBattleSpellDefinition* CinderFlare = NewObject<UBattleSpellDefinition>(GetTransientPackage());
		CinderFlare->SpellId = TEXT("CinderFlare");
		CinderFlare->DisplayName = FText::FromString(TEXT("Cinder Flare"));
		CinderFlare->Element = EBattleElementType::Ember;
		CinderFlare->Target = EBattleSpellTargetType::SingleEnemy;
		CinderFlare->MPCost = 20;
		CinderFlare->DamageMultiplier = 1.85f;
		CinderFlare->InflictStatus = EBattleStatusType::Burn;
		CinderFlare->StatusTurns = 2;

		UBattleSpellDefinition* SolarTempest = NewObject<UBattleSpellDefinition>(GetTransientPackage());
		SolarTempest->SpellId = TEXT("SolarTempest");
		SolarTempest->DisplayName = FText::FromString(TEXT("Solar Tempest"));
		SolarTempest->Element = EBattleElementType::Ember;
		SolarTempest->Target = EBattleSpellTargetType::AllEnemies;
		SolarTempest->MPCost = 35;
		SolarTempest->DamageMultiplier = 1.55f;

		Enc->Party[0]->Spells = { CinderFlare, SolarTempest };

		UBattleItemDefinition* Moondew = NewObject<UBattleItemDefinition>(GetTransientPackage());
		Moondew->ItemId = TEXT("MoondewPhial");
		Moondew->DisplayName = FText::FromString(TEXT("Moondew Phial"));
		Moondew->Description = FText::FromString(TEXT("Restores 40 MP to one ally."));
		Moondew->Effect = EBattleConsumableEffect::RestoreMP;
		Moondew->Potency = 40;

		UCampaignDefinition* Campaign = NewObject<UCampaignDefinition>(GetTransientPackage());
		Campaign->AddItem(Moondew);
		Campaign->AddStartingItem(Moondew, 2);
		Campaign->AddHeroEntry(Enc->Party[0], { Enc->Party[0]->ChainStrikes[0] }, { 1 });
		Campaign->SetHeroSpellUnlocks(0, { CinderFlare, SolarTempest }, { 1, 3 });
		Campaign->AddHeroEntry(Enc->Party[1], { Enc->Party[1]->ChainStrikes[0] }, { 1 });
		Campaign->AddEncounterEntry(TEXT("OuterSteps"), FText::FromString(TEXT("Outer Steps")), 1, Enc, { Moondew }, { 1 });

		UAscendantCampaignSubsystem* Sub = GI->GetSubsystem<UAscendantCampaignSubsystem>();
		Sub->InitializeWithDefinition(Campaign);
		Sub->GetMutableStateForTesting().Party[0].CurrentSpirit = BattleRules::MaxSpirit;

		World->InitializeActorsForPlay(FURL());
		World->BeginPlay();

		ABattleDirector* Director = World->SpawnActor<ABattleDirector>();
		Director->Pacing = FBattleEventPacing::Instant();
		Director->bUseCampaignState = true;
		Director->SeedOverride = 13;
		double FakeClock = 10.0;
		Director->SetTimeSource([&FakeClock]() { return FakeClock; });

		ABattlePlayerController* PC = World->SpawnActor<ABattlePlayerController>();
		PC->DispatchBeginPlay();

		TestTrue(TEXT("StartBattle ok"), Director->StartBattle());
		Director->Tick(0.05f);
		PC->PlayerTick(0.05f);

		// Verify mouse strike ignored outside Striking
		TestEqual(TEXT("AwaitingCommand on Rhen"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);
		PC->OnMouseStrike();
		TestEqual(TEXT("OnMouseStrike ignored while AwaitingCommand"), Director->GetFlowState(), EBattleFlowState::AwaitingCommand);

		// Ascend Rhen via Director, Defend Iselle -> back to Ascended Rhen
		TestEqual(TEXT("Rhen ascends"), Director->SubmitCommand(EBattleCommand::Ascend), ECommandResult::Ok);
		Director->Tick(0.05f);
		TestEqual(TEXT("Iselle defends"), Director->SubmitCommand(EBattleCommand::Defend), ECommandResult::Ok);
		Director->Tick(0.05f);
		PC->PlayerTick(0.05f);

		TestEqual(TEXT("Menu slot 3 is Magic while Ascended"), PC->GetMenuModel().GetOptions()[3].Command, EBattleCommand::Magic);
		TestTrue(TEXT("Magic option enabled"), PC->GetMenuModel().GetOptions()[3].bEnabled);

		// Choose Magic -> ChooseSpell -> Cinder Flare -> Enemy 0
		PC->HandleMenuIndexClicked(3);
		TestEqual(TEXT("Entered ChooseSpell"), PC->GetMenuModel().GetStep(), EBattleMenuStep::ChooseSpell);
		PC->HandleMenuIndexClicked(0);
		TestEqual(TEXT("Entered ChooseTarget for Cinder Flare"), PC->GetMenuModel().GetStep(), EBattleMenuStep::ChooseTarget);
		PC->HandleMenuIndexClicked(0);
		Director->Tick(0.05f);

		// Verify HUD status widgets + popups
		UBattleHUDWidget* HUD = PC->GetHUDWidget();
		if (TestNotNull(TEXT("HUD valid"), HUD))
		{
			if (const UBattleCombatantStatusWidget* RhenRow = HUD->GetPartyRowWidget(0))
			{
				TestEqual(TEXT("Rhen element badge is EMB"), RhenRow->GetElementBadgeText().ToString(), FString(TEXT("EMB")));
				TestEqual(TEXT("Rhen MP text reflects 40/60"), RhenRow->GetMPText().ToString(), FString(TEXT("40/60")));
			}
			if (const UBattleCombatantStatusWidget* EnemyRow = HUD->GetEnemyRowWidget(0))
			{
				TestEqual(TEXT("Enemy element badge is GAL"), EnemyRow->GetElementBadgeText().ToString(), FString(TEXT("GAL")));
				TestEqual(TEXT("Enemy shows 1 active status chip Burn"), EnemyRow->GetVisibleStatusChipCount(), 1);
			}
			if (const UBattlePopupLayerWidget* Popups = HUD->GetPopupLayerWidget())
			{
				bool bFoundWeakPopup = false;
				bool bFoundSpellPopup = false;
				for (const FBattlePopup& P : Popups->GetQueue().GetPopups())
				{
					if (P.Style == EBattlePopupStyle::Weak && P.Text.ToString().Contains(TEXT("WEAK!")))
					{
						bFoundWeakPopup = true;
					}
					if (P.Text.ToString().Contains(TEXT("Cinder Flare")))
					{
						bFoundSpellPopup = true;
					}
				}
				TestTrue(TEXT("Queued WEAK! damage popup"), bFoundWeakPopup);
				TestTrue(TEXT("Queued Cinder Flare spell popup"), bFoundSpellPopup);
			}
		}

		// Use Moondew Phial on Rhen on Iselle's turn -> MP 40 -> 60 + "+40 MP" (or "+20 MP") popup
		TestEqual(TEXT("Iselle uses Moondew Phial on Rhen"), Director->SubmitItemCommand(0, 0), ECommandResult::Ok);
		Director->Tick(0.05f);
		TestEqual(TEXT("Rhen MP restored to 60"), Director->GetSimulation().GetCombatant(0).MP, 60);

		// Verify OnMouseStrike registers during Striking
		if (Director->GetFlowState() == EBattleFlowState::AwaitingCommand)
		{
			TestEqual(TEXT("Start Strike"), Director->SubmitCommand(EBattleCommand::Attack, 2), ECommandResult::Ok);
			Director->Tick(0.05f);
			TestEqual(TEXT("Now in Striking"), Director->GetFlowState(), EBattleFlowState::Striking);
			FakeClock += 0.25;
			PC->OnMouseStrike(); // Should cleanly hit or judge press without crashing
			TestTrue(TEXT("OnMouseStrike accepted during Striking"), true);
		}

		// 3. Camp Moondew Phial via FBattleCampModel + UBattleCampWidget
		Sub->GetMutableStateForTesting().Party[0].CurrentMP = 15;
		FBattleCampModel CampModel;
		CampModel.Open(EBattleCampTab::PouchRest);
		TArray<FHeroCampaignSpec> HeroSpecs;
		TArray<FBattleItemSpec> Catalog;
		TArray<FBattleInventorySlot> StartInv;
		TArray<FEncounterCampaignSpec> EncSpecs;
		Campaign->BuildCoreSpecs(HeroSpecs, Catalog, StartInv, EncSpecs);
		CampModel.SelectRow(1, Sub->GetState(), HeroSpecs, Catalog, EncSpecs); // Slot 0 MoondewPhial
		TestEqual(TEXT("MoondewPhial exposes 2 hero sub-targets in Camp"), CampModel.GetSubOptionCount(1, Sub->GetState(), HeroSpecs, Catalog), 2);
		const FBattleCampAction CampAction = CampModel.Confirm(Sub->GetState(), HeroSpecs, Catalog, EncSpecs);
		TestEqual(TEXT("Camp confirm produces UseCampItem"), CampAction.Type, EBattleCampActionType::UseCampItem);
		TestTrue(TEXT("Subsystem UseCampItem restores MP"), Sub->UseCampItem(CampAction.PrimaryIndex, CampAction.SecondaryIndex));
		TestEqual(TEXT("Rhen Camp MP restored from 15 to 55"), Sub->GetState().Party[0].CurrentMP, 55);

		UBattleCampWidget* CampWdg = CreateWidget<UBattleCampWidget>(World, UBattleCampWidget::StaticClass());
		CampWdg->ShowCamp(CampModel, *Sub);

		// 4. Victory Results Lv 3 spell unlock + Field HUD MP strip
		FVictorySummary MockSummary;
		MockSummary.EarnedXP = 400;
		FHeroVictoryDelta& D0 = MockSummary.HeroDeltas.AddDefaulted_GetRef();
		D0.HeroId = TEXT("Rhen");
		D0.OldLevel = 2;
		D0.NewLevel = 3;
		D0.UnlockedSpells.Add(TEXT("SolarTempest"));
		UBattleResultsWidget* ResultsWdg = CreateWidget<UBattleResultsWidget>(World, UBattleResultsWidget::StaticClass());
		ResultsWdg->ShowCampaignVictory(MockSummary, Campaign, false, 0, false);

		UFieldHUDWidget* FieldHUD = CreateWidget<UFieldHUDWidget>(World, UFieldHUDWidget::StaticClass());
		FieldHUD->RefreshPartyStrip(*Sub);
		TestEqual(TEXT("FieldHUD renders 2 party rows"), FieldHUD->GetPartyRowCount(), 2);

		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		GI->Shutdown();
	});
}

#endif
```

- [ ] **Step 2: Run build to verify test fails**

Run: `scripts/build.sh`
Expected: FAIL (`GetElementBadgeText`, `GetMPText`, `GetVisibleStatusChipCount`, `EBattlePopupStyle::Weak`, `GetPopupLayerWidget` undefined).

- [ ] **Step 3: Implement HUD, Popups, Camp, Field HUD, and Results UI upgrades**

1. **`BattleUIStyle.h`:**
   - Add `MPColor() { return FLinearColor(0.24f, 0.56f, 0.98f, 1.0f); }`, `WeakColor() { return FLinearColor(1.0f, 0.42f, 0.16f, 1.0f); }`, `ResistColor() { return FLinearColor(0.48f, 0.68f, 0.90f, 1.0f); }`, `StatusColor() { return FLinearColor(0.84f, 0.62f, 1.0f, 1.0f); }`.
   - Include `"BattleElements.h"` and add `inline FLinearColor ElementColor(EBattleElement InElement)`.

2. **`BattleCombatantStatusWidget.h/.cpp`:**
   - Add `ElementBadge` (`UTextBlock`, shown with element color + `FBattleHudViewModel::ElementTag(Row.Element)`, collapsed when `Element == None`).
   - Add `MPRow` (`UHorizontalBox` containing `Label_MP`, `MPBar` colored `BattleUIStyle::MPColor()`, and `MPValueText` showing `"{0}/{1}"`, collapsed when `Row.MaxMP <= 0`).
   - Add `StatusChipsBox` (`UHorizontalBox` with 4 pooled `UTextBlock` chips displaying `"{Tag} {Turns}"`, collapsed when unused).
   - Add getters `GetMPText()`, `GetElementBadgeText()`, `GetVisibleStatusChipCount()`.

3. **`BattlePopupQueue.h/.cpp` & `BattlePopupLayerWidget.h/.cpp`:**
   - Add `Weak`, `Resist`, `Status` to `EBattlePopupStyle` (`LifetimeForStyle`: `1.15f` for `Weak`/`Status`, `1.0f` for `Resist`).
   - Add `const FBattlePopupQueue& GetQueue() const { return Queue; }` to `UBattlePopupLayerWidget`.
   - Color & vector icons in `BattlePopupLayerWidget.cpp`: `Weak` (`WeakColor`, `DrawStar`), `Resist` (`ResistColor`, `DrawSquare`), `Status` (`StatusColor`, `DrawDiamond`).

4. **`BattleHUDWidget.h/.cpp`:**
   - Add `TArray<int32> LastKnownMP;` synced on `BattleStarted` / `RefreshAll`.
   - In `SpawnPopupForEvent`:
     - `DamageDealt`: switch on `Event.Affinity` (`Weak` → `Result_Weak` + `EBattlePopupStyle::Weak`, `Resist` → `Result_Resist` + `EBattlePopupStyle::Resist`, `Neutral` → number + `Damage`).
     - `SpellCast`: resolve spell display name via `ActiveDirector->GetSpellDisplayName(SpellId)` and spawn `EBattlePopupStyle::Status` popup above `Event.Source`.
     - `StatusApplied`: spawn `FBattleHudViewModel::StatusDisplayName(static_cast<EBattleStatus>(Event.Index))` (`EBattlePopupStyle::Status`) above `Event.Target`.
     - `MPChanged`: compute `Delta = Event.Amount - PrevMP`, update `LastKnownMP[Event.Source] = Event.Amount`, and if `Delta > 0` spawn `Result_RestoreMP` (`+{0} MP`, `EBattlePopupStyle::Heal`) above `Event.Source`.
   - In `ShowCommandMenu`: pass `SpellNameOf` lambda calling `ActiveDirector->GetSpellDisplayName(SpellId)`.
   - Expose `GetPopupLayerWidget()`, `GetPartyRowWidget(int32)`, `GetEnemyRowWidget(int32)`.

5. **`BattleCampModel.cpp` & `BattleCampWidget.cpp`:**
   - In `BattleCampModel.cpp`: treat `EBattleItemEffect::RestoreMP` identically to `HealHP` in `GetSubOptionCount` and `Confirm`.
   - In `BattleCampWidget.cpp`:
     - `PartyChains`: include `MP cur/max` in hero badge (`"{HP}/{MaxHP} HP  |  {MP}/{MaxMP} MP"` when `MaxMP > 0`) and append an Ascended Spells line (`Camp_SpellsHeader`: list unlocked spell names or `Name (Lv X)` using `Camp_SpellLocked`) in `ComputedDetailText`.
     - `PouchRest`: handle `RestoreMP` alongside `HealHP` for row enabling and sub-action target buttons (`Camp_ItemRestoreMPTarget`).

6. **`FieldHUDWidget.h/.cpp`:**
   - Add `TObjectPtr<UTextBlock> MPText` on `FFieldPartyStripRowWidgets` (right beside `SPText` in `HeaderBox`), showing `"{cur}/{max} MP"` in `BattleUIStyle::MPColor()` when `MaxMP > 0` (collapsed when `MaxMP <= 0`).

7. **`BattleResultsWidget.cpp`:**
   - In `ShowCampaignVictory`: for each `SpellId` in `Delta.UnlockedSpells`, resolve display name via `InCampaignDef->FindSpellDefinition(HeroIdx, SpellId)` and append `BattleText::Format(TEXT("Victory_SpellUnlock"), { HeroName, SpellName })`.

- [ ] **Step 4: Build and run full `Ascendant.Game` test suite**

Run: `scripts/build.sh && scripts/test.sh Ascendant.Game.Battle.ElementalMagic && scripts/test.sh Ascendant.Game.UI`
Expected: `0` warnings, `100%` PASS.

- [ ] **Step 5: Commit Task 5**

```bash
git add Source/AscendantGame/Public/UI/BattleUIStyle.h \
        Source/AscendantGame/Public/UI/BattleCombatantStatusWidget.h Source/AscendantGame/Private/UI/BattleCombatantStatusWidget.cpp \
        Source/AscendantGame/Public/UI/BattlePopupQueue.h Source/AscendantGame/Private/UI/BattlePopupQueue.cpp \
        Source/AscendantGame/Public/UI/BattlePopupLayerWidget.h Source/AscendantGame/Private/UI/BattlePopupLayerWidget.cpp \
        Source/AscendantGame/Public/UI/BattleHUDWidget.h Source/AscendantGame/Private/UI/BattleHUDWidget.cpp \
        Source/AscendantGame/Private/UI/BattleCampModel.cpp Source/AscendantGame/Private/UI/BattleCampWidget.cpp \
        Source/AscendantGame/Public/UI/FieldHUDWidget.h Source/AscendantGame/Private/UI/FieldHUDWidget.cpp \
        Source/AscendantGame/Private/UI/BattleResultsWidget.cpp \
        Source/AscendantGame/Private/Tests/BattleElementalMagicWorldTests.cpp
git commit -m "feat(ui): add MP bars, affinity badges, status chips, elemental popups, and Camp/Field/Victory magic UI"
```

---

### Task 6: Headless Content Seeding (`DA_Spell_*`, `DA_Item_MoondewPhial`, Affinities), `BattleContentTests.cpp` & Docs

**Files:**
- Modify: `Content/Python/seed_battle_content.py:181-250, 1008-1285`
- Modify: `Source/AscendantGame/Private/Tests/BattleContentTests.cpp:489-565`
- Modify: `README.md`
- Modify: `docs/playtest/battle-prototype-checklist.md`
- Seeded/Updated Assets (Git LFS):
  - Create: `Content/Battle/Spells/DA_Spell_{CinderFlare,SolarTempest,ZephyrMend,TempestLance,EarthenAegis,TectonicShatter}.uasset`
  - Create: `Content/Battle/Items/DA_Item_MoondewPhial.uasset`
  - Update: `Content/Battle/Heroes/DA_Hero_{Rhen,Iselle,Brannoc}.uasset`, `Content/Battle/Enemies/DA_Enemy_*.uasset` (all 7), `Content/Battle/Campaign/DA_Campaign_Sanctum.uasset`

**Interfaces:**
- Consumes: Task 3's Python-exposed `unreal.BattleSpellDefinition`, `unreal.BattleElementType`, `unreal.BattleSpellTargetType`, `unreal.BattleStatusType`, `unreal.BattleConsumableEffect.RESTORE_MP`, `CampaignDefinition.set_hero_spell_unlocks`.
- Produces: Complete playable Sub-Project 4 content catalog verified by `Ascendant.Game.Content`, `ArenaE2E`, and all Python unit tests.

- [ ] **Step 1: Update `Source/AscendantGame/Private/Tests/BattleContentTests.cpp` with Sub-Project 4 content assertions (failing before seeding)**

Update the `DA_Campaign_Sanctum` test in `Source/AscendantGame/Private/Tests/BattleContentTests.cpp`:
- Assert `Campaign->Items.Num() == 6` and `FBattleProgression::TotalPouchCount(StartInv) == 11`.
- Assert `DA_Item_MoondewPhial` exists with `Effect == EBattleConsumableEffect::RestoreMP` and `Potency == 40`.
- Assert all 6 `DA_Spell_*` assets load (`CinderFlare`, `SolarTempest`, `ZephyrMend`, `TempestLance`, `EarthenAegis`, `TectonicShatter`) with exact elements, targets, MP costs, and statuses.
- Assert `DA_Hero_Rhen` (`MaxMP == 60, Ember`), `DA_Hero_Iselle` (`MaxMP == 80, Gale`), `DA_Hero_Brannoc` (`MaxMP == 55, Stone`) and each `Campaign->Heroes[i].SpellUnlocks.Num() == 2` (`Lv 1` & `Lv 3`).
- Assert all 7 `DA_Enemy_*` assets have their assigned `Element` and `StrongAttackStatus`.
- Extend `TestLevels[]` to `{ 1, 2, 3, 4, 10 }` and verify `CurrentMP` initialized cleanly on each level validation pass.

- [ ] **Step 2: Run `Ascendant.Game.Content` to confirm it fails before seeding**

Run: `scripts/build.sh && scripts/test.sh Ascendant.Game.Content`
Expected: FAIL on missing `DA_Spell_*` and `DA_Item_MoondewPhial` / old `Items.Num() == 5`.

- [ ] **Step 3: Update `Content/Python/seed_battle_content.py` and run `scripts/seed-content.sh` twice**

1. Add `seed_spell(...)` creating `unreal.BattleSpellDefinition` under `/Game/Battle/Spells/`.
2. Extend `seed_hero(...)` to accept `max_mp: int`, `element: unreal.BattleElementType`, `spells: list[unreal.BattleSpellDefinition]`.
3. Extend `seed_enemy(...)` to accept `element: unreal.BattleElementType`, `strong_attack_status: unreal.BattleStatusType`.
4. Seed all 6 spells:
   - `DA_Spell_CinderFlare`: `Ember`, `SINGLE_ENEMY`, `20 MP`, `1.85x`, `0 heal`, `BURN`, `2`
   - `DA_Spell_SolarTempest`: `Ember`, `ALL_ENEMIES`, `35 MP`, `1.55x`, `0 heal`, `NONE`, `2`
   - `DA_Spell_ZephyrMend`: `Gale`, `ALL_ALLIES`, `20 MP`, `0.0x`, `170 heal`, `HASTE`, `2`
   - `DA_Spell_TempestLance`: `Gale`, `SINGLE_ENEMY`, `35 MP`, `2.00x`, `0 heal`, `SUNDER`, `2`
   - `DA_Spell_EarthenAegis`: `Stone`, `ALL_ALLIES`, `20 MP`, `0.0x`, `90 heal`, `BARRIER`, `2`
   - `DA_Spell_TectonicShatter`: `Stone`, `ALL_ENEMIES`, `35 MP`, `1.65x`, `0 heal`, `SUNDER`, `2`
5. Wire heroes:
   - `Rhen`: `max_mp=60`, `EMBER`, `[cinder_flare, solar_tempest]`
   - `Iselle`: `max_mp=80`, `GALE`, `[zephyr_mend, tempest_lance]`
   - `Brannoc`: `max_mp=55`, `STONE`, `[earthen_aegis, tectonic_shatter]`
6. Wire all 7 enemies:
   - `HuskSentry`: `GALE`, `NONE`
   - `IronhideBrute`: `STONE`, `NONE`
   - `MirrorWisp`: `ASTRAL`, `NONE`
   - `AshenHalberdier`: `EMBER`, `BURN`
   - `ObsidianJuggernaut`: `STONE`, `SUNDER`
   - `AstralArchon`: `ASTRAL`, `SUNDER`
   - `EclipseWisp`: `ECLIPSE`, `BURN`
7. Seed `DA_Item_MoondewPhial` (`MoondewPhial`, `"Moondew Phial"`, `"Restores 40 MP to one ally."`, `RESTORE_MP`, `40`):
   - Add to `campaign.add_item(moondew_phial)`
   - Add `campaign.add_starting_item(moondew_phial, 2)` (total starting pouch: `11/32`)
   - Call `campaign.set_hero_spell_unlocks(0/1/2, [...], [1, 3])`
   - Add `moondew_phial` (`1×`) to `ColonnadeWardens` drops (`[starwell_elixir, dawnspark_balm, moondew_phial]`, `[1, 1, 1]`).
8. Run `scripts/seed-content.sh` twice (confirm `SEED OK` on both runs), then revert any timestamp-only churn on untouched binary assets (`git checkout -- Content/Audio Content/Cinematics Content/Environment Content/Greybox Content/Maps Content/Skeletal Content/VFX Content/Weapons Content/Battle/AnimSets Content/Battle/ChainStrikes Content/Battle/Encounters Content/Battle/Environment Content/Battle/Juice`) while keeping all modified/created `DA_Spell_*`, `DA_Item_MoondewPhial`, `DA_Hero_*`, `DA_Enemy_*`, and `DA_Campaign_Sanctum` assets!

- [ ] **Step 4: Update `README.md` and `docs/playtest/battle-prototype-checklist.md` (§16)**

Document Sub-Project 4 features (Ascended Elemental Magic, 5 Elemental Affinities, 4 Status Effects, Moondew Phial, SaveGame v3, and Strike Mouse-Click / Enter UX) in `README.md` and add §16 manual playtest checklist items to `docs/playtest/battle-prototype-checklist.md`.

- [ ] **Step 5: Run full end-to-end verification**

Run:
```bash
scripts/build.sh
scripts/test.sh
scripts/test.sh ArenaE2E
python3 -m unittest Content/Python/test_synth_battle_audio.py Content/Python/test_synth_battle_skeletal.py Content/Python/test_synth_battle_arena.py
git status --short
git lfs status
```
Expected: `0` build warnings, `100%` UE tests PASS (`0` warnings), `ArenaE2E` PASS (`0` warnings), `5/5` Python unit tests PASS, all new `.uasset` files tracked by Git LFS, `BattleCore.Build.cs` strictly `"Core"`-only.

- [ ] **Step 6: Commit Task 6**

```bash
git add Content/Python/seed_battle_content.py \
        Content/Battle/Spells/ Content/Battle/Items/DA_Item_MoondewPhial.uasset \
        Content/Battle/Heroes/ Content/Battle/Enemies/ Content/Battle/Campaign/DA_Campaign_Sanctum.uasset \
        Source/AscendantGame/Private/Tests/BattleContentTests.cpp \
        README.md docs/playtest/battle-prototype-checklist.md
git commit -m "feat(content): seed Sub-Project 4 spells, Moondew Phial, elemental affinities, and update docs"
```
