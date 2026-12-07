# Equipment, Relics & Armory (Slice 5A) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add 3-slot hero equipment (`Weapon`, `Armor`, `Relic`), a dedicated party `Armory` (`Owned - Equipped` stock accounting), flat stat bonuses + 4 composable `BattleCore` combat passives (`Elemental Ward`, `Status Immunity`, `Spirit Surge`, `Spell Focus`), 13 original seeded `DA_Gear_*` assets, live 3D `weapon_r` tinting in battle and 3D field exploration, a 5-tab Camp `Armory` UI with live stat/passive delta preview, `StatusResisted` `"IMMUNE!"` combat feedback, and `UAscendantSaveGame` v4 (+ seamless v1/v2/v3 → v4 migration).

**Architecture:** Pure-C++ `BattleCore` (`BattleGear.h/.cpp`, `FCombatantPassives`, `EBattleEventType::StatusResisted`, 4 deterministic `FBattleSimulation` hooks, and backward-compatible `FBattleProgression` Armory/loadout/effective-stat APIs) backed by thin `AscendantGame` `UBattleGearDefinition` DataAssets, `FBattleSetupBuilder`, 5-tab `FBattleCampModel`/`UBattleCampWidget`, live 3D weapon tinting on `ABattleCombatantActor` & `AFieldHeroCharacter`, and SaveGame v4.

**Tech Stack:** Unreal Engine 5.8.4, C++20 (`bWarningsAsErrors = true`, `bUseUnity = false` in `BattleCore`), UMG/Slate programmatic widgets (zero Blueprint graphs, zero new plugins), Python EditorScripting headless asset seeding, UE Automation Spec (`bElevateLogWarningsToErrors = true`).

## Global Constraints

- **100% Original IP:** Zero names, weapons, armor, relics, passives, or copy from *The Legend of Dragoon* or any existing game. Approved gear names: `Iron Broadblade`, `Sunforged Broadblade`, `Zephyr Foil`, `Aethergrace Lance`, `Quarry Maul`, `Monolith Warhammer`, `Wayfarer Brigandine`, `Stoneward Hauberk`, `Astral Aegis Plate`, `Vanguard Crest`, `Cinderward Talisman`, `Ironwill Anklet`, `Starweaver Charm`.
- **`BattleCore` Purity:** `Source/BattleCore/BattleCore.Build.cs` remains strictly `"Core"`-only (`bUseUnity = false`, `bWarningsAsErrors = true`) with zero `Engine` or `UObject` dependencies. All new fields on `FCombatantSetup` (`Passives`) and `FBattleProgression` (`InGearCatalog = {}`) default cleanly so all `129` existing `BattleCore` tests compile and pass unchanged.
- **Zero Blueprint Graphs & Zero New Plugins:** No `ABP_*` or `WBP_*` Blueprint assets; `Ascendant.uproject` unchanged.
- **Compiler, GC & Coding Standard:** `bWarningsAsErrors = true` in all modules; Epic C++ Coding Standard (`F`/`U`/`A`/`E`/`b`/`In`/`Out` prefixes, `TObjectPtr` on all `UPROPERTY` pointers, `UPROPERTY(Transient)` GC roots, zero `-Wshadow`, zero `UE_DEPRECATED`).
- **Headless Test Discipline:** `scripts/test.sh` runs `-nosound -nullrhi` with `bElevateLogWarningsToErrors = true` — zero log warnings, zero crashes, NEVER place dots (`.`) inside `Describe(...)` or `It(...)` leaf strings, bound all simulation loops, delete test `.sav` files via RAII teardown, and isolate `UAscendantUserSettings` in-memory without calling `SaveSettings()` or touching `Saved/`.
- **Localization Parity:** 100% bidirectional 1:1 parity between `BattleText::AllKeys()` (`BattleText.cpp`) and `Content/Localization/StringTables/BattleUI.csv` (`Ascendant.Game.Text`).
- **Repository & LFS Hygiene:** Keep `Intermediate/`, `Saved/`, and `__pycache__/` untracked; all `.uasset`/`.umap` files tracked under Git LFS; preserve all Slice 3B `CTF_UseComplexAsSimple` collision flags on all 5 meshes and per-map `WorldSettings->DefaultGameMode` overrides during seeding, reverting timestamp-only churn on untouched binary assets.

## File Structure

| File | Action | Responsibility |
|---|---|---|
| `Source/BattleCore/Public/BattleTypes.h` | Modify | `BattleRules::ElementWardDamageMultiplier`, `FCombatantPassives`, `FCombatantSetup::Passives` |
| `Source/BattleCore/Public/BattleGear.h` | Create | `EBattleGearSlot`, `FGearStatBonus`, `FBattleGearSpec`, `FHeroGearLoadout`, `FBattleArmorySlot` |
| `Source/BattleCore/Private/BattleGear.cpp` | Create | `FCombatantPassives` bitmask helpers and `FHeroGearLoadout::GetSlot`/`SetSlot` |
| `Source/BattleCore/Public/BattleEvents.h` | Modify | `EBattleEventType::StatusResisted` |
| `Source/BattleCore/Private/BattleSetupValidator.cpp` | Modify | Validate finite `>= 1.0f` `SpiritGainMultiplier` and `SpellPowerMultiplier` |
| `Source/BattleCore/Private/BattleSimulation.cpp` | Modify | 4 passive hooks: Elemental Ward, Status Immunity, Spirit Surge, Spell Focus |
| `Source/BattleCore/Private/Tests/BattleGearAndPassivesTests.cpp` | Create | `Ascendant.BattleCore.GearAndPassives` spec |
| `Source/BattleCore/Public/BattleProgression.h` | Modify | Loadout/Armory/first-clear gear fields and Armory + effective stat/passive APIs |
| `Source/BattleCore/Private/BattleProgression.cpp` | Modify | Armory stock accounting, `EquipGear`, `ComputeEffectiveStats`/`Passives`, backward-compatible overloads |
| `Source/BattleCore/Private/Tests/BattleProgressionTests.cpp` | Modify | Armory, loadout restrictions, effective stats, first-clear gear drops, and sanitization tests |
| `Source/AscendantGame/Public/Data/BattleCampaignDefinitions.h` | Modify | `EBattleGearSlotType`, `UBattleGearDefinition`, `FCampaignGearStackDef`, campaign gear catalog/starters/drops |
| `Source/AscendantGame/Private/Data/BattleCampaignDefinitions.cpp` | Modify | `UBattleGearDefinition::ToCore`/`IsDataValid` and `UCampaignDefinition` gear builders |
| `Source/AscendantGame/Private/Data/BattleSetupBuilder.cpp` | Modify | Populate effective gear stats & `FCombatantPassives` in `BuildForCampaign` |
| `Source/AscendantGame/Public/Field/FieldSanctumLayout.h` | Modify | `FFieldReliquarySpec::GearItems` |
| `Source/AscendantGame/Private/Field/FieldSanctumLayout.cpp` | Modify | `StonewardHauberk` in `Reliquary_Colonnade`, `StarweaverCharm` in `Reliquary_Overlook` |
| `Source/AscendantGame/Public/Field/FieldReliquaryActor.h` | Modify | Cache and expose `GetGearItems()` |
| `Source/AscendantGame/Private/Field/FieldReliquaryActor.cpp` | Modify | Copy `InSpec.GearItems` in `InitializeReliquary` |
| `Source/AscendantGame/Public/Campaign/AscendantSaveGame.h` | Modify | `CurrentSaveVersion = 4`, `FAscendantSavedGearSlot`, saved loadouts & `Armory` |
| `Source/AscendantGame/Public/Campaign/AscendantCampaignSubsystem.h` | Modify | `EquipHeroGear`, `GrantFieldReliquaryLoot` gear overload, cached `GearCatalog`/`StartingArmory` |
| `Source/AscendantGame/Private/Campaign/AscendantCampaignSubsystem.cpp` | Modify | Gear wiring, SaveGame v4 serialization, and v1/v2/v3 → v4 retroactive gear migration |
| `Source/AscendantGame/Private/Tests/AscendantSaveV3AndSpellsTests.cpp` | Modify | Update future-version rejection from hardcoded `4` to `CurrentSaveVersion + 1` |
| `Source/AscendantGame/Private/Tests/AscendantSaveV4AndGearTests.cpp` | Create | `Ascendant.Game.Campaign.SaveV4` spec |
| `Source/AscendantGame/Public/UI/BattleHudViewModel.h` | Modify | `StatusPlainName` and `ElementDisplayName` helpers |
| `Source/AscendantGame/Private/UI/BattleHudViewModel.cpp` | Modify | Implement `StatusPlainName` and `ElementDisplayName` |
| `Source/AscendantGame/Private/UI/BattleHUDWidget.cpp` | Modify | `StatusResisted` → `Popup_StatusImmune` (`"{0} IMMUNE!"`) in `EBattlePopupStyle::Resist` |
| `Source/AscendantGame/Private/Audio/BattleAudioCuePlanner.cpp` | Modify | `StatusResisted` → `Defend` (`0.85f`, `1.18f`) |
| `Source/AscendantGame/Private/VFX/BattleVfxCuePlanner.cpp` | Modify | `StatusResisted` → `GoodHit` tinted `ShieldAuraTint` (`0.90f`) |
| `Source/AscendantGame/Public/Arena/BattleCombatantActor.h` | Modify | `GetWeaponTint()` accessor |
| `Source/AscendantGame/Private/Battle/BattleDirector.cpp` | Modify | Campaign equipped weapon `WeaponTint` override in `SpawnCombatantActors` |
| `Source/AscendantGame/Public/Field/FieldHeroCharacter.h` | Modify | `SetWeaponTint` and `GetCurrentWeaponTint` |
| `Source/AscendantGame/Private/Field/FieldHeroCharacter.cpp` | Modify | Update `WeaponMaterials` dynamic `BaseColor` in `SetWeaponTint` |
| `Source/AscendantGame/Private/UI/BattleText.cpp` | Modify | Register 17 new Slice 5A localization keys |
| `Content/Localization/StringTables/BattleUI.csv` | Modify | Add 17 matching Slice 5A English entries |
| `Source/AscendantGame/Private/Tests/BattleAudioCuePlannerTests.cpp` | Modify | Assert `StatusResisted` audio cue |
| `Source/AscendantGame/Private/Tests/BattleVfxCuePlannerTests.cpp` | Modify | Assert `StatusResisted` VFX cue |
| `Source/AscendantGame/Private/Tests/BattleHudViewModelTests.cpp` | Modify | Assert `StatusPlainName` and `ElementDisplayName` |
| `Source/AscendantGame/Public/UI/BattleCampModel.h` | Modify | 5-tab `EBattleCampTab::Armory`, `EquipGear`, `BuildArmorySubOptions`, optional `InGearCatalog` |
| `Source/AscendantGame/Private/UI/BattleCampModel.cpp` | Modify | Implement 5-tab `Armory` rows, sub-options, and `EquipGear` confirm |
| `Source/AscendantGame/Private/UI/BattleCampWidget.cpp` | Modify | `840 px` 5-tab Camp card, `Armory` UI + live stat/passive delta preview, effective stats |
| `Source/AscendantGame/Private/UI/FieldHUDWidget.cpp` | Modify | Effective gear stats in `RefreshPartyStrip` |
| `Source/AscendantGame/Private/UI/BattleResultsWidget.cpp` | Modify | `Victory_GearDrop` lines for `GrantedGearIds` |
| `Source/AscendantGame/Private/Game/BattlePlayerController.cpp` | Modify | Pass `GearCatalog` to CampModel and execute `EquipGear` |
| `Source/AscendantGame/Private/Game/FieldPlayerController.cpp` | Modify | Pass `GearCatalog`, execute `EquipGear`, sync Rhen's 3D weapon tint & reliquary gear toast |
| `Source/AscendantGame/Private/Tests/BattleCampAndCampaignLoopTests.cpp` | Modify | Update forward tab-index steps for 5-tab Camp layout |
| `Source/AscendantGame/Private/Tests/FieldWorldAndTransitionTests.cpp` | Modify | Update forward tab-index steps for 5-tab Camp layout |
| `Source/AscendantGame/Private/Tests/BattleGearAndArmoryWorldTests.cpp` | Create | `Ascendant.Game.Battle.GearAndArmory` end-to-end world/UI spec |
| `Content/Python/seed_battle_content.py` | Modify | Seed 13 `DA_Gear_*` assets and wire `DA_Campaign_Sanctum` starters/armory/drops |
| `Source/AscendantGame/Private/Tests/BattleContentTests.cpp` | Modify | Validate all 13 `DA_Gear_*` assets and Lv 1..10 geared setups |
| `README.md` | Modify | Document Slice 5A Equipment, Relics & Armory |
| `docs/playtest/battle-prototype-checklist.md` | Modify | Add Section 17 Equipment, Relics & Armory playtest checklist |

---

### Task 1: Pure-C++ `BattleCore` Gear Types, `FCombatantPassives`, `StatusResisted` & 4 Simulation Hooks

**Files:**
- Create: `Source/BattleCore/Public/BattleGear.h`
- Create: `Source/BattleCore/Private/BattleGear.cpp`
- Modify: `Source/BattleCore/Public/BattleTypes.h`
- Modify: `Source/BattleCore/Public/BattleEvents.h`
- Modify: `Source/BattleCore/Private/BattleSetupValidator.cpp`
- Modify: `Source/BattleCore/Private/BattleSimulation.cpp`
- Test: `Source/BattleCore/Private/Tests/BattleGearAndPassivesTests.cpp`

**Interfaces:**
- Consumes: `EBattleElement`, `EBattleStatus`, `FBattleSimulation`, `FBattleSetupValidator` (`BattleCore`).
- Produces:
  - `BattleRules::ElementWardDamageMultiplier = 0.65f`
  - `struct BATTLECORE_API FCombatantPassives` (`WardElementMask`, `ImmuneStatusMask`, `SpiritGainMultiplier`, `SpellPowerMultiplier`, `HasElementWard`, `AddElementWard`, `IsImmuneToStatus`, `AddStatusImmunity`) in `BattleTypes.h` (re-exported via `BattleGear.h`)
  - `FCombatantSetup::Passives`
  - `enum class EBattleGearSlot : uint8 { Weapon, Armor, Relic };`
  - `struct FGearStatBonus`, `struct FBattleGearSpec`, `struct BATTLECORE_API FHeroGearLoadout`, `struct FBattleArmorySlot` in `BattleGear.h`
  - `EBattleEventType::StatusResisted`

- [ ] **Step 1: Write the failing `Ascendant.BattleCore.GearAndPassives` spec**

Create `Source/BattleCore/Private/Tests/BattleGearAndPassivesTests.cpp`:

```cpp
#include "Misc/AutomationTest.h"
#include "BattleGear.h"
#include "BattleSetupValidator.h"
#include "BattleSimulation.h"
#include "BattleTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(
	FBattleGearAndPassivesSpec,
	"Ascendant.BattleCore.GearAndPassives",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FBattleGearAndPassivesSpec)

void FBattleGearAndPassivesSpec::Define()
{
	using namespace BattleTestFixtures;

	Describe(TEXT("FCombatantPassives and FHeroGearLoadout"), [this]()
	{
		It(TEXT("composes elemental wards and status immunities via bitmasks and ignores None"), [this]()
		{
			FCombatantPassives Passives;
			TestFalse(TEXT("Default has no Ember ward"), Passives.HasElementWard(EBattleElement::Ember));
			TestFalse(TEXT("Default has no Burn immunity"), Passives.IsImmuneToStatus(EBattleStatus::Burn));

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
			auto RunEnemyStrongHit = [](bool bWardStone, bool bApplyBarrier, EBattleElement EnemyElement) -> int32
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
					Setup.Combatants[0].Stats.Speed = 30;
				}

				Setup.Combatants[1].Stats.Attack = 120;
				Setup.Combatants[1].Stats.Speed = 20;
				Setup.Combatants[1].Element = EnemyElement;
				Setup.Combatants[1].Behavior.BasicWeight = 0.0f;
				Setup.Combatants[1].Behavior.StrongWeight = 1.0f;
				Setup.Combatants[1].Behavior.BuffWeight = 0.0f;

				FBattleSimulation Sim;
				Sim.Start(Setup);
				TArray<FBattleEvent> Events = Sim.ConsumeEvents();
				if (bApplyBarrier)
				{
					Sim.Ascend();
					Events.Append(Sim.ConsumeEvents());
					Sim.CastSpell(0, 0);
					Events.Append(Sim.ConsumeEvents());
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

			const int32 UnwardedStone = RunEnemyStrongHit(false, false, EBattleElement::Stone);
			const int32 WardedStone = RunEnemyStrongHit(true, false, EBattleElement::Stone);
			const int32 UnwardedEmber = RunEnemyStrongHit(false, false, EBattleElement::Ember);
			const int32 WrongWardEmber = RunEnemyStrongHit(true, false, EBattleElement::Ember);
			const int32 BarrierOnly = RunEnemyStrongHit(false, true, EBattleElement::Stone);
			const int32 BarrierAndWard = RunEnemyStrongHit(true, true, EBattleElement::Stone);

			TestTrue(TEXT("Baseline Stone damage positive"), UnwardedStone > 50);
			TestEqual(
				TEXT("Stone Ward applies 0x65 multiplier"),
				WardedStone,
				FMath::Max(1, FMath::RoundToInt(static_cast<float>(UnwardedStone) * BattleRules::ElementWardDamageMultiplier)));
			TestEqual(TEXT("Stone Ward does not reduce Ember attack"), WrongWardEmber, UnwardedEmber);
			TestTrue(TEXT("Barrier and Stone Ward stack below Barrier alone"), BarrierAndWard < BarrierOnly);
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
		});

		It(TEXT("scales Chain Strike Spirit gain with Spirit Surge"), [this]()
		{
			auto MeasureChainSpirit = [](float SpiritMultiplier) -> int32
			{
				FBattleSetup Setup = MakeDuelSetup(1, 900);
				Setup.Settings.Seed = 11;
				Setup.Settings.bAutoStrike = true;
				Setup.Combatants[0].Stats.Speed = 30;
				Setup.Combatants[0].ChainStrike.Beats[0].SpiritGain = 20;
				Setup.Combatants[0].Passives.SpiritGainMultiplier = SpiritMultiplier;
				Setup.Combatants[1].Stats.Speed = 5;

				FBattleSimulation Sim;
				Sim.Start(Setup);
				Sim.ConsumeEvents();
				Sim.Attack(1);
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
			auto RunSpellDamage = [](float SpellMultiplier) -> int32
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
				Sim.Start(Setup);
				Sim.ConsumeEvents();
				Sim.Ascend();
				Sim.ConsumeEvents();
				Sim.CastSpell(0, 1);
				for (const FBattleEvent& Ev : Sim.ConsumeEvents())
				{
					if (Ev.Type == EBattleEventType::DamageDealt && Ev.Source == 0 && Ev.Target == 1)
					{
						return Ev.Amount;
					}
				}
				return 0;
			};

			auto RunSpellHeal = [](float SpellMultiplier) -> int32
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
				Sim.Start(Setup);
				Sim.ConsumeEvents();
				Sim.Ascend();
				Sim.ConsumeEvents();
				Sim.CastSpell(0, 0);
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
```

- [ ] **Step 2: Run build to confirm RED failure (missing `BattleGear.h` / `Passives` / `StatusResisted`)**

Run: `scripts/build.sh`
Expected: FAIL to compile (`BattleGear.h` file not found / `Passives` / `StatusResisted` undefined).

- [ ] **Step 3: Implement `BattleTypes.h`, `BattleGear.h/.cpp`, `BattleEvents.h`, `BattleSetupValidator.cpp`, and `BattleSimulation.cpp`**

1. In `Source/BattleCore/Public/BattleTypes.h`:
   - Add inside `namespace BattleRules`:
```cpp
	inline constexpr float ElementWardDamageMultiplier = 0.65f;
```
   - Add before `struct FCombatantSetup`:
```cpp
struct BATTLECORE_API FCombatantPassives
{
	uint8 WardElementMask = 0;
	uint8 ImmuneStatusMask = 0;
	float SpiritGainMultiplier = 1.0f;
	float SpellPowerMultiplier = 1.0f;

	bool HasElementWard(EBattleElement InElement) const;
	void AddElementWard(EBattleElement InElement);
	bool IsImmuneToStatus(EBattleStatus InStatus) const;
	void AddStatusImmunity(EBattleStatus InStatus);
};
```
   - Add inside `struct FCombatantSetup` (under `// Party only` or after `Element`):
```cpp
	FCombatantPassives Passives;
```

2. Create `Source/BattleCore/Public/BattleGear.h`:
```cpp
#pragma once

#include "CoreMinimal.h"
#include "BattleTypes.h"

enum class EBattleGearSlot : uint8
{
	Weapon,
	Armor,
	Relic
};

struct FGearStatBonus
{
	int32 MaxHP = 0;
	int32 Attack = 0;
	int32 Defense = 0;
	int32 Speed = 0;
	int32 MaxMP = 0;
};

struct FBattleGearSpec
{
	FName Id;
	EBattleGearSlot Slot = EBattleGearSlot::Weapon;
	FName RestrictedHeroId = NAME_None;
	FGearStatBonus StatBonus;
	EBattleElement WardElement = EBattleElement::None;
	EBattleStatus ImmuneStatus = EBattleStatus::None;
	float SpiritGainBonus = 0.0f;
	float SpellPowerBonus = 0.0f;
};

struct BATTLECORE_API FHeroGearLoadout
{
	FName WeaponId;
	FName ArmorId;
	FName RelicId;

	FName GetSlot(EBattleGearSlot InSlot) const;
	void SetSlot(EBattleGearSlot InSlot, FName InGearId);
};

struct FBattleArmorySlot
{
	FName GearId;
	int32 Quantity = 0;
};
```

3. Create `Source/BattleCore/Private/BattleGear.cpp`:
```cpp
#include "BattleGear.h"

FName FHeroGearLoadout::GetSlot(EBattleGearSlot InSlot) const
{
	switch (InSlot)
	{
	case EBattleGearSlot::Weapon:
		return WeaponId;
	case EBattleGearSlot::Armor:
		return ArmorId;
	case EBattleGearSlot::Relic:
		return RelicId;
	}
	return NAME_None;
}

void FHeroGearLoadout::SetSlot(EBattleGearSlot InSlot, FName InGearId)
{
	switch (InSlot)
	{
	case EBattleGearSlot::Weapon:
		WeaponId = InGearId;
		break;
	case EBattleGearSlot::Armor:
		ArmorId = InGearId;
		break;
	case EBattleGearSlot::Relic:
		RelicId = InGearId;
		break;
	}
}

bool FCombatantPassives::HasElementWard(EBattleElement InElement) const
{
	const uint8 BitIndex = static_cast<uint8>(InElement);
	if (InElement == EBattleElement::None || BitIndex >= 8)
	{
		return false;
	}
	return (WardElementMask & static_cast<uint8>(1u << BitIndex)) != 0;
}

void FCombatantPassives::AddElementWard(EBattleElement InElement)
{
	const uint8 BitIndex = static_cast<uint8>(InElement);
	if (InElement == EBattleElement::None || BitIndex >= 8)
	{
		return;
	}
	WardElementMask |= static_cast<uint8>(1u << BitIndex);
}

bool FCombatantPassives::IsImmuneToStatus(EBattleStatus InStatus) const
{
	const uint8 BitIndex = static_cast<uint8>(InStatus);
	if (InStatus == EBattleStatus::None || BitIndex >= 8)
	{
		return false;
	}
	return (ImmuneStatusMask & static_cast<uint8>(1u << BitIndex)) != 0;
}

void FCombatantPassives::AddStatusImmunity(EBattleStatus InStatus)
{
	const uint8 BitIndex = static_cast<uint8>(InStatus);
	if (InStatus == EBattleStatus::None || BitIndex >= 8)
	{
		return;
	}
	ImmuneStatusMask |= static_cast<uint8>(1u << BitIndex);
}
```

4. In `Source/BattleCore/Public/BattleEvents.h`:
   - Document `StatusResisted` in the doc comment (`StatusResisted       Source = applier, Target = immune target, Amount = 0, Index = (int32)EBattleStatus`) and add `StatusResisted,` right after `StatusExpired,` in `enum class EBattleEventType : uint8`.

5. In `Source/BattleCore/Private/BattleSetupValidator.cpp`:
   - Inside the per-combatant loop in `FBattleSetupValidator::Validate`, add:
```cpp
		if (!FMath::IsFinite(Combatant.Passives.SpiritGainMultiplier) || Combatant.Passives.SpiritGainMultiplier < 1.0f)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Passives.SpiritGainMultiplier must be finite and >= 1.0"), *Tag));
		}
		if (!FMath::IsFinite(Combatant.Passives.SpellPowerMultiplier) || Combatant.Passives.SpellPowerMultiplier < 1.0f)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Passives.SpellPowerMultiplier must be finite and >= 1.0"), *Tag));
		}
```

6. In `Source/BattleCore/Private/BattleSimulation.cpp`:
   - In `CastSpell`:
```cpp
		if (Spell.DamageMultiplier > 0.0f)
		{
			EAffinityResult Affinity = EAffinityResult::Neutral;
			const int32 Damage = ComputeDamage(
				Active,
				TargetIdx,
				Spell.DamageMultiplier * Hero.Setup.Passives.SpellPowerMultiplier,
				BattleRules::GoodQualityMultiplier,
				Spell.Element,
				&Affinity);
			ApplyDamage(Active, TargetIdx, Damage, Spell.Element, Affinity);
		}
		if (Spell.HealAmount > 0 && Combatants[TargetIdx].IsAlive())
		{
			FCombatantState& Recipient = Combatants[TargetIdx];
			const int32 ScaledHeal = FMath::Max(
				1,
				FMath::RoundToInt(static_cast<float>(Spell.HealAmount) * Hero.Setup.Passives.SpellPowerMultiplier));
			const int32 Restored = FMath::Min(ScaledHeal, Recipient.Setup.Stats.MaxHP - Recipient.HP);
			Recipient.HP += Restored;
			if (Restored > 0)
			{
				Emit(EBattleEventType::Healed, Active, TargetIdx, Restored);
			}
		}
```
   - In `ApplyDamage` (right after the `Barrier` check):
```cpp
	if (Element != EBattleElement::None && Victim.Setup.Passives.HasElementWard(Element))
	{
		FinalAmount = FMath::Max(1, FMath::RoundToInt(static_cast<float>(FinalAmount) * BattleRules::ElementWardDamageMultiplier));
	}
```
   - In `ApplyStatus` (right after `if (!Target.IsAlive()) { return; }`):
```cpp
	if (Target.Setup.Passives.IsImmuneToStatus(InStatus))
	{
		FBattleEvent& Resisted = Emit(EBattleEventType::StatusResisted, SourceIndex, TargetIndex, 0);
		Resisted.Index = static_cast<int32>(InStatus);
		return;
	}
```
   - In `ProcessChainJudgements`:
```cpp
		const int32 BaseSpirit = FBattleMastery::SpiritForBeat(Beat.SpiritGain, Judgement.Result, Level);
		const int32 FinalSpirit = (BaseSpirit > 0)
			? FMath::Max(1, FMath::RoundToInt(static_cast<float>(BaseSpirit) * Attacker.Setup.Passives.SpiritGainMultiplier))
			: 0;
		AddSpirit(Active, FinalSpirit);
```

- [ ] **Step 4: Build and run `Ascendant.BattleCore` tests**

Run: `scripts/build.sh && scripts/test.sh Ascendant.BattleCore`
Expected: Build exits `0` (`0` warnings); all `129` existing `BattleCore` specs + all new `Ascendant.BattleCore.GearAndPassives` specs PASS.

- [ ] **Step 5: Commit Task 1**

```bash
git add Source/BattleCore/Public/BattleTypes.h \
        Source/BattleCore/Public/BattleGear.h \
        Source/BattleCore/Private/BattleGear.cpp \
        Source/BattleCore/Public/BattleEvents.h \
        Source/BattleCore/Private/BattleSetupValidator.cpp \
        Source/BattleCore/Private/BattleSimulation.cpp \
        Source/BattleCore/Private/Tests/BattleGearAndPassivesTests.cpp
git commit -m "feat(core): add BattleGear, FCombatantPassives, StatusResisted, and 4 passive hooks"
```

---

### Task 2: Pure-C++ `FBattleProgression` Armory, Loadouts, Effective Stats/Passives & First-Clear Gear Drops

**Files:**
- Modify: `Source/BattleCore/Public/BattleProgression.h`
- Modify: `Source/BattleCore/Private/BattleProgression.cpp`
- Test: `Source/BattleCore/Private/Tests/BattleProgressionTests.cpp`

**Interfaces:**
- Consumes: `EBattleGearSlot`, `FGearStatBonus`, `FBattleGearSpec`, `FHeroGearLoadout`, `FBattleArmorySlot`, `FCombatantPassives` from Task 1 (`BattleGear.h`).
- Produces:
  - `FHeroCampaignSpec::StarterGear`, `FHeroProgressState::EquippedGear`, `FCampaignState::Armory`, `FEncounterCampaignSpec::FirstClearGearDrops`, `FVictorySummary::GrantedGearIds`
  - `FBattleProgression::ComputeEffectiveStats(const FCombatantStats& InBaseStats, int32 InLevel, const FHeroGearLoadout& InLoadout, const TArray<FBattleGearSpec>& InGearCatalog)`
  - `FBattleProgression::ComputeEffectivePassives(const FHeroGearLoadout& InLoadout, const TArray<FBattleGearSpec>& InGearCatalog)`
  - `FBattleProgression::AddGearToArmory`, `GetOwnedGearCount`, `GetEquippedGearCount`, `GetAvailableGearCount`, `CanEquipGear`, `EquipGear`
  - Backward-compatible optional trailing `const TArray<FBattleGearSpec>& InGearCatalog = {}` (plus `InStartingArmory = {}` on `MakeInitialState` and `InFirstClearGearDrops = {}` on `ApplyBattleVictory`).

- [ ] **Step 1: Write failing Armory, Loadout, Effective Stats, First-Clear Gear & Sanitization tests**

Append a `Describe(TEXT("Armory equipment loadouts and effective stats"), ...)` block to `Source/BattleCore/Private/Tests/BattleProgressionTests.cpp`:

```cpp
	Describe(TEXT("Armory equipment loadouts and effective stats"), [this]()
	{
		auto MakeGearCatalog = []() -> TArray<FBattleGearSpec>
		{
			TArray<FBattleGearSpec> Gear;

			FBattleGearSpec IronBlade;
			IronBlade.Id = TEXT("IronBroadblade");
			IronBlade.Slot = EBattleGearSlot::Weapon;
			IronBlade.RestrictedHeroId = TEXT("Rhen");
			Gear.Add(IronBlade);

			FBattleGearSpec SunBlade;
			SunBlade.Id = TEXT("SunforgedBroadblade");
			SunBlade.Slot = EBattleGearSlot::Weapon;
			SunBlade.RestrictedHeroId = TEXT("Rhen");
			SunBlade.StatBonus = { 40, 14, 0, 0, 0 };
			SunBlade.SpiritGainBonus = 0.10f;
			Gear.Add(SunBlade);

			FBattleGearSpec ZephyrFoil;
			ZephyrFoil.Id = TEXT("ZephyrFoil");
			ZephyrFoil.Slot = EBattleGearSlot::Weapon;
			ZephyrFoil.RestrictedHeroId = TEXT("Iselle");
			Gear.Add(ZephyrFoil);

			FBattleGearSpec Wayfarer;
			Wayfarer.Id = TEXT("WayfarerBrigandine");
			Wayfarer.Slot = EBattleGearSlot::Armor;
			Gear.Add(Wayfarer);

			FBattleGearSpec Stoneward;
			Stoneward.Id = TEXT("StonewardHauberk");
			Stoneward.Slot = EBattleGearSlot::Armor;
			Stoneward.StatBonus = { 50, 0, 8, 0, 0 };
			Stoneward.WardElement = EBattleElement::Stone;
			Gear.Add(Stoneward);

			FBattleGearSpec Vanguard;
			Vanguard.Id = TEXT("VanguardCrest");
			Vanguard.Slot = EBattleGearSlot::Relic;
			Vanguard.StatBonus = { 0, 0, 0, 2, 0 };
			Vanguard.SpiritGainBonus = 0.25f;
			Gear.Add(Vanguard);

			FBattleGearSpec Cinderward;
			Cinderward.Id = TEXT("CinderwardTalisman");
			Cinderward.Slot = EBattleGearSlot::Relic;
			Cinderward.StatBonus = { 0, 0, 4, 0, 25 };
			Cinderward.WardElement = EBattleElement::Ember;
			Cinderward.ImmuneStatus = EBattleStatus::Burn;
			Cinderward.SpellPowerBonus = 0.25f;
			Gear.Add(Cinderward);

			return Gear;
		};

		auto MakeTwoHeroes = []() -> TArray<FHeroCampaignSpec>
		{
			FHeroCampaignSpec Rhen;
			Rhen.HeroId = TEXT("Rhen");
			Rhen.BaseStats = { 420, 46, 18, 11, 60 };
			Rhen.Chains = { { TEXT("EmberRush"), 1 } };
			Rhen.StarterGear.WeaponId = TEXT("IronBroadblade");
			Rhen.StarterGear.ArmorId = TEXT("WayfarerBrigandine");

			FHeroCampaignSpec Iselle;
			Iselle.HeroId = TEXT("Iselle");
			Iselle.BaseStats = { 330, 38, 13, 15, 80 };
			Iselle.Chains = { { TEXT("NeedleDance"), 1 } };
			Iselle.StarterGear.WeaponId = TEXT("ZephyrFoil");
			Iselle.StarterGear.ArmorId = TEXT("WayfarerBrigandine");

			return { Rhen, Iselle };
		};

		It(TEXT("tracks Owned minus Equipped stock enforces hero weapon restrictions and supports Relic unequip"), [this, MakeGearCatalog, MakeTwoHeroes]()
		{
			const TArray<FBattleGearSpec> Gear = MakeGearCatalog();
			const TArray<FHeroCampaignSpec> Heroes = MakeTwoHeroes();

			FCampaignState State = FBattleProgression::MakeInitialState(
				Heroes,
				{},
				Gear,
				{ { TEXT("VanguardCrest"), 1 } });

			TestEqual(TEXT("Rhen starts with IronBroadblade"), State.Party[0].EquippedGear.WeaponId, FName(TEXT("IronBroadblade")));
			TestEqual(TEXT("Iselle starts with ZephyrFoil"), State.Party[1].EquippedGear.WeaponId, FName(TEXT("ZephyrFoil")));
			TestEqual(TEXT("Starter armor stock covers both heroes"), FBattleProgression::GetOwnedGearCount(State.Armory, TEXT("WayfarerBrigandine")), 2);
			TestEqual(TEXT("Starter armor available is 0 while both wear it"), FBattleProgression::GetAvailableGearCount(State, TEXT("WayfarerBrigandine")), 0);
			TestEqual(TEXT("VanguardCrest owned 1"), FBattleProgression::GetOwnedGearCount(State.Armory, TEXT("VanguardCrest")), 1);
			TestEqual(TEXT("VanguardCrest available 1"), FBattleProgression::GetAvailableGearCount(State, TEXT("VanguardCrest")), 1);

			// Hero restriction check
			FBattleProgression::AddGearToArmory(State.Armory, TEXT("SunforgedBroadblade"), 1);
			TestFalse(
				TEXT("Iselle cannot equip Rhen broadblade"),
				FBattleProgression::CanEquipGear(State, Heroes, Gear, 1, EBattleGearSlot::Weapon, TEXT("SunforgedBroadblade")));
			TestTrue(
				TEXT("Rhen equips SunforgedBroadblade"),
				FBattleProgression::EquipGear(State, Heroes, Gear, 0, EBattleGearSlot::Weapon, TEXT("SunforgedBroadblade")));
			TestEqual(TEXT("Rhen full HP grows from 420 to 460"), State.Party[0].CurrentHP, 460);

			// Shared single-copy Relic lock across party
			TestTrue(TEXT("Rhen equips VanguardCrest"), FBattleProgression::EquipGear(State, Heroes, Gear, 0, EBattleGearSlot::Relic, TEXT("VanguardCrest")));
			TestEqual(TEXT("VanguardCrest available for Iselle is 0"), FBattleProgression::GetAvailableGearCount(State, TEXT("VanguardCrest"), 1), 0);
			TestFalse(
				TEXT("Iselle blocked from equipping VanguardCrest in use"),
				FBattleProgression::CanEquipGear(State, Heroes, Gear, 1, EBattleGearSlot::Relic, TEXT("VanguardCrest")));

			// Cannot unequip Weapon or Armor; can unequip Relic
			TestFalse(TEXT("Cannot unequip Weapon"), FBattleProgression::CanEquipGear(State, Heroes, Gear, 0, EBattleGearSlot::Weapon, NAME_None));
			TestFalse(TEXT("Cannot unequip Armor"), FBattleProgression::CanEquipGear(State, Heroes, Gear, 0, EBattleGearSlot::Armor, NAME_None));
			TestTrue(TEXT("Rhen unequips Relic"), FBattleProgression::EquipGear(State, Heroes, Gear, 0, EBattleGearSlot::Relic, NAME_None));
			TestTrue(TEXT("Iselle now equips VanguardCrest"), FBattleProgression::EquipGear(State, Heroes, Gear, 1, EBattleGearSlot::Relic, TEXT("VanguardCrest")));

			// Composable passives & HP/MP clamping when removing bonus HP/MP gear
			FBattleProgression::AddGearToArmory(State.Armory, TEXT("StonewardHauberk"), 1);
			FBattleProgression::AddGearToArmory(State.Armory, TEXT("CinderwardTalisman"), 1);
			TestTrue(TEXT("Rhen equips StonewardHauberk"), FBattleProgression::EquipGear(State, Heroes, Gear, 0, EBattleGearSlot::Armor, TEXT("StonewardHauberk")));
			TestTrue(TEXT("Rhen equips CinderwardTalisman"), FBattleProgression::EquipGear(State, Heroes, Gear, 0, EBattleGearSlot::Relic, TEXT("CinderwardTalisman")));

			const FCombatantStats EffStats = FBattleProgression::ComputeEffectiveStats(Heroes[0].BaseStats, 1, State.Party[0].EquippedGear, Gear);
			TestEqual(TEXT("Effective MaxHP 420+40+50 = 510"), EffStats.MaxHP, 510);
			TestEqual(TEXT("Effective MaxMP 60+25 = 85"), EffStats.MaxMP, 85);
			TestEqual(TEXT("Effective ATK 46+14 = 60"), EffStats.Attack, 60);
			TestEqual(TEXT("Effective DEF 18+8+4 = 30"), EffStats.Defense, 30);

			const FCombatantPassives EffPassives = FBattleProgression::ComputeEffectivePassives(State.Party[0].EquippedGear, Gear);
			TestTrue(TEXT("Composed Stone ward"), EffPassives.HasElementWard(EBattleElement::Stone));
			TestTrue(TEXT("Composed Ember ward"), EffPassives.HasElementWard(EBattleElement::Ember));
			TestTrue(TEXT("Composed Burn immunity"), EffPassives.IsImmuneToStatus(EBattleStatus::Burn));
			TestNearlyEqual(TEXT("SpiritGainMultiplier 1x10"), EffPassives.SpiritGainMultiplier, 1.10f, 1e-4f);
			TestNearlyEqual(TEXT("SpellPowerMultiplier 1x25"), EffPassives.SpellPowerMultiplier, 1.25f, 1e-4f);

			TestEqual(TEXT("Rhen full MP scaled to 85"), State.Party[0].CurrentMP, 85);
			TestTrue(TEXT("Rhen unequips CinderwardTalisman"), FBattleProgression::EquipGear(State, Heroes, Gear, 0, EBattleGearSlot::Relic, NAME_None));
			TestEqual(TEXT("Rhen MP clamped down to 60"), State.Party[0].CurrentMP, 60);
		});

		It(TEXT("grants FirstClearGearDrops once on first victory and sanitizes corrupt loadouts"), [this, MakeGearCatalog, MakeTwoHeroes]()
		{
			const TArray<FBattleGearSpec> Gear = MakeGearCatalog();
			const TArray<FHeroCampaignSpec> Heroes = MakeTwoHeroes();
			const TArray<FEncounterCampaignSpec> Encounters = { { TEXT("OuterSteps"), 1, {}, { TEXT("CinderwardTalisman") } } };

			FCampaignState State = FBattleProgression::MakeInitialState(Heroes, {}, Gear, {});
			FBattleSimulation DummySim;
			FVictorySummary FirstSummary;
			FBattleProgression::ApplyBattleVictory(
				State, Heroes, DummySim, 100, {}, TEXT("OuterSteps"), FirstSummary, Gear, { TEXT("CinderwardTalisman") });
			TestTrue(TEXT("First clear flag set"), FirstSummary.bFirstClearOfEncounter);
			TestEqual(TEXT("Granted 1 gear on first clear"), FirstSummary.GrantedGearIds.Num(), 1);
			TestEqual(TEXT("Armory owns 1 CinderwardTalisman"), FBattleProgression::GetOwnedGearCount(State.Armory, TEXT("CinderwardTalisman")), 1);

			FVictorySummary ReplaySummary;
			FBattleProgression::ApplyBattleVictory(
				State, Heroes, DummySim, 100, {}, TEXT("OuterSteps"), ReplaySummary, Gear, { TEXT("CinderwardTalisman") });
			TestFalse(TEXT("Replay is not first clear"), ReplaySummary.bFirstClearOfEncounter);
			TestEqual(TEXT("Replay grants 0 gear"), ReplaySummary.GrantedGearIds.Num(), 0);
			TestEqual(TEXT("Armory still owns 1 CinderwardTalisman"), FBattleProgression::GetOwnedGearCount(State.Armory, TEXT("CinderwardTalisman")), 1);

			// Corrupt loadouts & over-allocated shared Relic recovered by SanitizeLoadedState
			State.Armory.Add({ TEXT("BogusGear"), 5 });
			State.Party[0].EquippedGear.WeaponId = TEXT("ZephyrFoil"); // wrong hero restriction
			State.Party[0].EquippedGear.RelicId = TEXT("CinderwardTalisman");
			State.Party[1].EquippedGear.RelicId = TEXT("CinderwardTalisman"); // over-allocated (only 1 owned)
			FBattleProgression::SanitizeLoadedState(State, Heroes, {}, Encounters, Gear);

			TestEqual(TEXT("Unknown gear removed"), FBattleProgression::GetOwnedGearCount(State.Armory, TEXT("BogusGear")), 0);
			TestEqual(TEXT("Invalid weapon fell back to starter"), State.Party[0].EquippedGear.WeaponId, FName(TEXT("IronBroadblade")));
			TestEqual(TEXT("First hero kept CinderwardTalisman"), State.Party[0].EquippedGear.RelicId, FName(TEXT("CinderwardTalisman")));
			TestTrue(TEXT("Over-allocated second hero Relic cleared"), State.Party[1].EquippedGear.RelicId.IsNone());
		});
	});
```

- [ ] **Step 2: Run build to confirm RED failure**

Run: `scripts/build.sh`
Expected: FAIL (`StarterGear`, `EquippedGear`, `Armory`, `ComputeEffectiveStats`, `EquipGear` not defined).

- [ ] **Step 3: Implement `BattleProgression.h` and `BattleProgression.cpp`**

1. In `Source/BattleCore/Public/BattleProgression.h`:
   - Add `#include "BattleGear.h"` at top.
   - Add `FHeroGearLoadout StarterGear;` to `FHeroCampaignSpec`.
   - Add `TArray<FName> FirstClearGearDrops;` to `FEncounterCampaignSpec`.
   - Add `FHeroGearLoadout EquippedGear;` to `FHeroProgressState`.
   - Add `TArray<FBattleArmorySlot> Armory;` to `FCampaignState`.
   - Add `TArray<FName> GrantedGearIds;` to `FVictorySummary`.
   - Declare new stat/passive/Armory methods and optional trailing `InGearCatalog = {}` parameters:
```cpp
	static FCombatantStats ComputeEffectiveStats(
		const FCombatantStats& InBaseStats,
		int32 InLevel,
		const FHeroGearLoadout& InLoadout,
		const TArray<FBattleGearSpec>& InGearCatalog);
	static FCombatantPassives ComputeEffectivePassives(
		const FHeroGearLoadout& InLoadout,
		const TArray<FBattleGearSpec>& InGearCatalog);

	static void AddGearToArmory(
		TArray<FBattleArmorySlot>& InOutArmory,
		FName InGearId,
		int32 InQuantity = 1);
	static int32 GetOwnedGearCount(
		const TArray<FBattleArmorySlot>& InArmory,
		FName InGearId);
	static int32 GetEquippedGearCount(
		const FCampaignState& InState,
		FName InGearId,
		int32 ExcludeHeroIndex = INDEX_NONE);
	static int32 GetAvailableGearCount(
		const FCampaignState& InState,
		FName InGearId,
		int32 ForHeroIndex = INDEX_NONE);
	static bool CanEquipGear(
		const FCampaignState& InState,
		const TArray<FHeroCampaignSpec>& InSpecs,
		const TArray<FBattleGearSpec>& InGearCatalog,
		int32 InHeroIndex,
		EBattleGearSlot InSlot,
		FName InGearId);
	static bool EquipGear(
		FCampaignState& InOutState,
		const TArray<FHeroCampaignSpec>& InSpecs,
		const TArray<FBattleGearSpec>& InGearCatalog,
		int32 InHeroIndex,
		EBattleGearSlot InSlot,
		FName InGearId);

	static FCampaignState MakeInitialState(
		const TArray<FHeroCampaignSpec>& InHeroes,
		const TArray<FBattleInventorySlot>& InStartingInventory,
		const TArray<FBattleGearSpec>& InGearCatalog = {},
		const TArray<FBattleArmorySlot>& InStartingArmory = {});
```
   - Add trailing `const TArray<FBattleGearSpec>& InGearCatalog = {}` (and `const TArray<FName>& InFirstClearGearDrops = {}` on `ApplyBattleVictory`) to `ApplyBattleVictory`, `CanUseCampItem`, `UseCampItem`, `RestAtCamp`, and `SanitizeLoadedState`.

2. In `Source/BattleCore/Private/BattleProgression.cpp`:
   - Add file-local helpers:
```cpp
	const FBattleGearSpec* FindGearSpec(const TArray<FBattleGearSpec>& InGearCatalog, FName InGearId)
	{
		if (InGearId.IsNone())
		{
			return nullptr;
		}
		return InGearCatalog.FindByPredicate([InGearId](const FBattleGearSpec& Spec) { return Spec.Id == InGearId; });
	}

	bool IsGearValidForHeroSlot(
		const FBattleGearSpec* InGearSpec,
		FName InHeroId,
		EBattleGearSlot InSlot)
	{
		if (!InGearSpec || InGearSpec->Slot != InSlot)
		{
			return false;
		}
		return InGearSpec->RestrictedHeroId.IsNone() || InGearSpec->RestrictedHeroId == InHeroId;
	}

	void EnsureStarterGearStock(
		TArray<FBattleArmorySlot>& InOutArmory,
		const TArray<FHeroCampaignSpec>& InSpecs,
		const TArray<FBattleGearSpec>& InGearCatalog)
	{
		if (InGearCatalog.IsEmpty())
		{
			return;
		}
		TMap<FName, int32> RequiredCounts;
		for (const FHeroCampaignSpec& Spec : InSpecs)
		{
			const EBattleGearSlot Slots[3] = { EBattleGearSlot::Weapon, EBattleGearSlot::Armor, EBattleGearSlot::Relic };
			for (EBattleGearSlot Slot : Slots)
			{
				const FName GearId = Spec.StarterGear.GetSlot(Slot);
				if (IsGearValidForHeroSlot(FindGearSpec(InGearCatalog, GearId), Spec.HeroId, Slot))
				{
					RequiredCounts.FindOrAdd(GearId) += 1;
				}
			}
		}
		for (const TPair<FName, int32>& Pair : RequiredCounts)
		{
			const int32 Owned = FBattleProgression::GetOwnedGearCount(InOutArmory, Pair.Key);
			if (Owned < Pair.Value)
			{
				FBattleProgression::AddGearToArmory(InOutArmory, Pair.Key, Pair.Value - Owned);
			}
		}
	}
```
   - Implement `ComputeEffectiveStats`, `ComputeEffectivePassives`, `AddGearToArmory`, `GetOwnedGearCount`, `GetEquippedGearCount`, `GetAvailableGearCount`, `CanEquipGear`, `EquipGear`:
```cpp
FCombatantStats FBattleProgression::ComputeEffectiveStats(
	const FCombatantStats& InBaseStats,
	int32 InLevel,
	const FHeroGearLoadout& InLoadout,
	const TArray<FBattleGearSpec>& InGearCatalog)
{
	FCombatantStats Out = ComputeScaledStats(InBaseStats, InLevel);
	if (InGearCatalog.IsEmpty())
	{
		return Out;
	}

	const FName EquippedIds[3] = { InLoadout.WeaponId, InLoadout.ArmorId, InLoadout.RelicId };
	for (const FName GearId : EquippedIds)
	{
		if (const FBattleGearSpec* Spec = FindGearSpec(InGearCatalog, GearId))
		{
			Out.MaxHP += Spec->StatBonus.MaxHP;
			Out.Attack += Spec->StatBonus.Attack;
			Out.Defense += Spec->StatBonus.Defense;
			Out.Speed += Spec->StatBonus.Speed;
			Out.MaxMP += Spec->StatBonus.MaxMP;
		}
	}

	Out.MaxHP = FMath::Max(1, Out.MaxHP);
	Out.Attack = FMath::Max(0, Out.Attack);
	Out.Defense = FMath::Max(0, Out.Defense);
	Out.Speed = FMath::Max(1, Out.Speed);
	Out.MaxMP = FMath::Max(0, Out.MaxMP);
	return Out;
}

FCombatantPassives FBattleProgression::ComputeEffectivePassives(
	const FHeroGearLoadout& InLoadout,
	const TArray<FBattleGearSpec>& InGearCatalog)
{
	FCombatantPassives Out;
	if (InGearCatalog.IsEmpty())
	{
		return Out;
	}

	const FName EquippedIds[3] = { InLoadout.WeaponId, InLoadout.ArmorId, InLoadout.RelicId };
	for (const FName GearId : EquippedIds)
	{
		if (const FBattleGearSpec* Spec = FindGearSpec(InGearCatalog, GearId))
		{
			Out.AddElementWard(Spec->WardElement);
			Out.AddStatusImmunity(Spec->ImmuneStatus);
			if (FMath::IsFinite(Spec->SpiritGainBonus) && Spec->SpiritGainBonus > 0.0f)
			{
				Out.SpiritGainMultiplier += Spec->SpiritGainBonus;
			}
			if (FMath::IsFinite(Spec->SpellPowerBonus) && Spec->SpellPowerBonus > 0.0f)
			{
				Out.SpellPowerMultiplier += Spec->SpellPowerBonus;
			}
		}
	}

	Out.SpiritGainMultiplier = FMath::Max(1.0f, Out.SpiritGainMultiplier);
	Out.SpellPowerMultiplier = FMath::Max(1.0f, Out.SpellPowerMultiplier);
	return Out;
}

void FBattleProgression::AddGearToArmory(
	TArray<FBattleArmorySlot>& InOutArmory,
	FName InGearId,
	int32 InQuantity)
{
	if (InGearId.IsNone() || InQuantity <= 0)
	{
		return;
	}
	for (FBattleArmorySlot& Slot : InOutArmory)
	{
		if (Slot.GearId == InGearId)
		{
			Slot.Quantity += InQuantity;
			return;
		}
	}
	InOutArmory.Add(FBattleArmorySlot{ InGearId, InQuantity });
}

int32 FBattleProgression::GetOwnedGearCount(
	const TArray<FBattleArmorySlot>& InArmory,
	FName InGearId)
{
	if (InGearId.IsNone())
	{
		return 0;
	}
	int32 Total = 0;
	for (const FBattleArmorySlot& Slot : InArmory)
	{
		if (Slot.GearId == InGearId && Slot.Quantity > 0)
		{
			Total += Slot.Quantity;
		}
	}
	return Total;
}

int32 FBattleProgression::GetEquippedGearCount(
	const FCampaignState& InState,
	FName InGearId,
	int32 ExcludeHeroIndex)
{
	if (InGearId.IsNone())
	{
		return 0;
	}
	int32 Count = 0;
	for (int32 HeroIdx = 0; HeroIdx < InState.Party.Num(); ++HeroIdx)
	{
		if (HeroIdx == ExcludeHeroIndex)
		{
			continue;
		}
		const FHeroGearLoadout& Loadout = InState.Party[HeroIdx].EquippedGear;
		if (Loadout.WeaponId == InGearId)
		{
			++Count;
		}
		if (Loadout.ArmorId == InGearId)
		{
			++Count;
		}
		if (Loadout.RelicId == InGearId)
		{
			++Count;
		}
	}
	return Count;
}

int32 FBattleProgression::GetAvailableGearCount(
	const FCampaignState& InState,
	FName InGearId,
	int32 ForHeroIndex)
{
	const int32 Owned = GetOwnedGearCount(InState.Armory, InGearId);
	const int32 EquippedByOthers = GetEquippedGearCount(InState, InGearId, ForHeroIndex);
	return FMath::Max(0, Owned - EquippedByOthers);
}

bool FBattleProgression::CanEquipGear(
	const FCampaignState& InState,
	const TArray<FHeroCampaignSpec>& InSpecs,
	const TArray<FBattleGearSpec>& InGearCatalog,
	int32 InHeroIndex,
	EBattleGearSlot InSlot,
	FName InGearId)
{
	if (!InState.Party.IsValidIndex(InHeroIndex) || !InSpecs.IsValidIndex(InHeroIndex))
	{
		return false;
	}
	if (InGearId.IsNone())
	{
		return InSlot == EBattleGearSlot::Relic;
	}
	const FBattleGearSpec* Spec = FindGearSpec(InGearCatalog, InGearId);
	if (!IsGearValidForHeroSlot(Spec, InSpecs[InHeroIndex].HeroId, InSlot))
	{
		return false;
	}
	return GetAvailableGearCount(InState, InGearId, InHeroIndex) > 0;
}

bool FBattleProgression::EquipGear(
	FCampaignState& InOutState,
	const TArray<FHeroCampaignSpec>& InSpecs,
	const TArray<FBattleGearSpec>& InGearCatalog,
	int32 InHeroIndex,
	EBattleGearSlot InSlot,
	FName InGearId)
{
	if (!CanEquipGear(InOutState, InSpecs, InGearCatalog, InHeroIndex, InSlot, InGearId))
	{
		return false;
	}
	FHeroProgressState& HeroState = InOutState.Party[InHeroIndex];
	const FHeroCampaignSpec& HeroSpec = InSpecs[InHeroIndex];
	if (HeroState.EquippedGear.GetSlot(InSlot) == InGearId)
	{
		return true;
	}

	const FCombatantStats OldStats = ComputeEffectiveStats(HeroSpec.BaseStats, HeroState.Level, HeroState.EquippedGear, InGearCatalog);
	const bool bWasFullHP = (HeroState.CurrentHP >= OldStats.MaxHP);
	const bool bWasFullMP = (HeroState.CurrentMP >= OldStats.MaxMP);

	HeroState.EquippedGear.SetSlot(InSlot, InGearId);

	const FCombatantStats NewStats = ComputeEffectiveStats(HeroSpec.BaseStats, HeroState.Level, HeroState.EquippedGear, InGearCatalog);
	HeroState.CurrentHP = bWasFullHP ? NewStats.MaxHP : FMath::Clamp(HeroState.CurrentHP, 1, NewStats.MaxHP);
	HeroState.CurrentMP = bWasFullMP ? NewStats.MaxMP : FMath::Clamp(HeroState.CurrentMP, 0, NewStats.MaxMP);
	return true;
}
```
   - Update `MakeInitialState`, `ApplyBattleVictory`, `CanUseCampItem`, `UseCampItem`, `RestAtCamp`, and `SanitizeLoadedState` to use `ComputeEffectiveStats(..., InGearCatalog)`:
     - In `MakeInitialState`: add valid `InStartingArmory` entries to `State.Armory`, call `EnsureStarterGearStock(State.Armory, InHeroes, InGearCatalog)`, assign each hero's valid `StarterGear` slots into `Hero.EquippedGear`, and initialize `CurrentHP`/`CurrentMP` from `ComputeEffectiveStats(HeroSpec.BaseStats, 1, Hero.EquippedGear, InGearCatalog)`.
     - In `ApplyBattleVictory`: replace `ComputeScaledStats` calls with `ComputeEffectiveStats(..., HeroState.EquippedGear, InGearCatalog)`. When `OutSummary.bFirstClearOfEncounter`, for each `FName GearId : InFirstClearGearDrops`, if `!GearId.IsNone() && (InGearCatalog.IsEmpty() || FindGearSpec(InGearCatalog, GearId) != nullptr)`, call `AddGearToArmory(InOutState.Armory, GearId, 1)` and `OutSummary.GrantedGearIds.Add(GearId)`.
     - In `SanitizeLoadedState`:
       1. Sanitize `InOutState.Armory` first (keep entries with `Quantity > 0` and `(InGearCatalog.IsEmpty() || FindGearSpec(InGearCatalog, Slot.GearId) != nullptr)`), then call `EnsureStarterGearStock(SanitizedArmory, InSpecs, InGearCatalog)`.
       2. Track `TMap<FName, int32> EquippedUsage;` while sanitizing each hero's `Weapon`, `Armor`, and `Relic` slots: accept `Existing->EquippedGear.GetSlot(Slot)` only if valid for `(HeroSpec.HeroId, Slot)` and `EquippedUsage.FindRef(GearId) < GetOwnedGearCount(SanitizedArmory, GearId)`; otherwise fall back to `HeroSpec.StarterGear.GetSlot(Slot)` (if valid and available) for `Weapon`/`Armor`, and `NAME_None` for `Relic`. Increment `EquippedUsage` for every assigned non-`None` piece.
       3. Compute `Effective = ComputeEffectiveStats(Spec.BaseStats, Hero.Level, Hero.EquippedGear, InGearCatalog)` and clamp `CurrentHP` to `[1, Effective.MaxHP]` and `CurrentMP` (`< 0 ? Effective.MaxMP : Clamp(..., 0, Effective.MaxMP)`).

- [ ] **Step 4: Build and run `Ascendant.BattleCore` tests**

Run: `scripts/build.sh && scripts/test.sh Ascendant.BattleCore`
Expected: Build exits `0` (`0` warnings); all `BattleCore` specs PASS.

- [ ] **Step 5: Commit Task 2**

```bash
git add Source/BattleCore/Public/BattleProgression.h \
        Source/BattleCore/Private/BattleProgression.cpp \
        Source/BattleCore/Private/Tests/BattleProgressionTests.cpp
git commit -m "feat(core): add FBattleProgression Armory, loadouts, effective stats, and first-clear gear drops"
```

---

### Task 3: `AscendantGame` `UBattleGearDefinition`, `FBattleSetupBuilder`, Field Reliquary Gear & `UAscendantSaveGame` v4 (+ v1/v2/v3 → v4 Migration)

**Files:**
- Modify: `Source/AscendantGame/Public/Data/BattleCampaignDefinitions.h`
- Modify: `Source/AscendantGame/Private/Data/BattleCampaignDefinitions.cpp`
- Modify: `Source/AscendantGame/Private/Data/BattleSetupBuilder.cpp`
- Modify: `Source/AscendantGame/Public/Field/FieldSanctumLayout.h`
- Modify: `Source/AscendantGame/Private/Field/FieldSanctumLayout.cpp`
- Modify: `Source/AscendantGame/Public/Field/FieldReliquaryActor.h`
- Modify: `Source/AscendantGame/Private/Field/FieldReliquaryActor.cpp`
- Modify: `Source/AscendantGame/Public/Campaign/AscendantSaveGame.h`
- Modify: `Source/AscendantGame/Public/Campaign/AscendantCampaignSubsystem.h`
- Modify: `Source/AscendantGame/Private/Campaign/AscendantCampaignSubsystem.cpp`
- Modify: `Source/AscendantGame/Private/Tests/AscendantSaveV3AndSpellsTests.cpp`
- Test: `Source/AscendantGame/Private/Tests/AscendantSaveV4AndGearTests.cpp`

**Interfaces:**
- Consumes: `BattleGear.h`, `FBattleProgression` Armory/effective stats/passives from Tasks 1–2.
- Produces:
  - `EBattleGearSlotType`, `BattleGearSlotToCore`, `UBattleGearDefinition`, `FCampaignGearStackDef`
  - `UCampaignDefinition::AddGear`, `AddStartingGear`, `SetHeroStarterGear`, `SetEncounterFirstClearGear`, `FindGearDefinition`, 6-arg `BuildCoreSpecs(..., OutGearCatalog, OutStartingArmory)`
  - `FFieldReliquarySpec::GearItems`, `AFieldReliquaryActor::GetGearItems()`
  - `UAscendantSaveGame::CurrentSaveVersion = 4`, `FAscendantSavedGearSlot`, `Armory`, `EquippedWeaponId`/`ArmorId`/`RelicId`
  - `UAscendantCampaignSubsystem::EquipHeroGear`, `GrantFieldReliquaryLoot(..., const TArray<FName>& InGearIds = {})`

- [ ] **Step 1: Write the failing `Ascendant.Game.Campaign.SaveV4` spec**

Create `Source/AscendantGame/Private/Tests/AscendantSaveV4AndGearTests.cpp`:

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
	struct FScopedSaveV4SlotCleanup
	{
		UAscendantCampaignSubsystem* Subsystem = nullptr;

		explicit FScopedSaveV4SlotCleanup(UAscendantCampaignSubsystem* InSubsystem, const FString& InPrefix)
			: Subsystem(InSubsystem)
		{
			if (Subsystem)
			{
				Subsystem->SetSlotPrefixForTesting(InPrefix);
				Clean();
			}
		}

		~FScopedSaveV4SlotCleanup()
		{
			Clean();
		}

		void Clean() const
		{
			if (!Subsystem)
			{
				return;
			}
			for (int32 Slot = 0; Slot < UAscendantCampaignSubsystem::NumSaveSlots; ++Slot)
			{
				Subsystem->DeleteSlot(Slot);
			}
		}
	};

	UBattleGearDefinition* MakeTransientGear(
		FName InId,
		const TCHAR* InName,
		EBattleGearSlotType InSlot,
		FName InRestrictedHero = NAME_None,
		int32 InHP = 0,
		int32 InAtk = 0,
		int32 InDef = 0,
		int32 InSpd = 0,
		int32 InMP = 0,
		EBattleElementType InWard = EBattleElementType::None,
		EBattleStatusType InImmune = EBattleStatusType::None,
		float InSpiritBonus = 0.0f,
		float InSpellBonus = 0.0f)
	{
		UBattleGearDefinition* Gear = NewObject<UBattleGearDefinition>(GetTransientPackage());
		Gear->GearId = InId;
		Gear->DisplayName = FText::FromString(InName);
		Gear->Description = FText::FromString(InName);
		Gear->Slot = InSlot;
		Gear->RestrictedHeroId = InRestrictedHero;
		Gear->BonusMaxHP = InHP;
		Gear->BonusAttack = InAtk;
		Gear->BonusDefense = InDef;
		Gear->BonusSpeed = InSpd;
		Gear->BonusMaxMP = InMP;
		Gear->WardElement = InWard;
		Gear->ImmuneStatus = InImmune;
		Gear->SpiritGainBonus = InSpiritBonus;
		Gear->SpellPowerBonus = InSpellBonus;
		return Gear;
	}

	UCampaignDefinition* MakeSaveV4TestCampaign()
	{
		using namespace AscendantTestFixtures;
		UBattleEncounterDefinition* Enc0 = MakeTransientEncounter(2, 1, 53);
		Enc0->Party[0]->CombatantId = TEXT("Rhen");
		Enc0->Party[0]->MaxHP = 420;
		Enc0->Party[0]->MaxMP = 60;
		Enc0->Party[1]->CombatantId = TEXT("Iselle");
		Enc0->Party[1]->MaxHP = 330;
		Enc0->Party[1]->MaxMP = 80;

		UBattleItemDefinition* Tonic = NewObject<UBattleItemDefinition>(GetTransientPackage());
		Tonic->ItemId = TEXT("SunleafTonic");
		Tonic->DisplayName = FText::FromString(TEXT("Sunleaf Tonic"));
		Tonic->Effect = EBattleConsumableEffect::HealHP;
		Tonic->Potency = 180;

		UBattleGearDefinition* IronBlade = MakeTransientGear(TEXT("IronBroadblade"), TEXT("Iron Broadblade"), EBattleGearSlotType::Weapon, TEXT("Rhen"));
		UBattleGearDefinition* SunBlade = MakeTransientGear(TEXT("SunforgedBroadblade"), TEXT("Sunforged Broadblade"), EBattleGearSlotType::Weapon, TEXT("Rhen"), 40, 14, 0, 0, 0, EBattleElementType::None, EBattleStatusType::None, 0.10f, 0.0f);
		SunBlade->bOverrideWeaponTint = true;
		SunBlade->WeaponTint = FLinearColor(1.0f, 0.72f, 0.22f, 1.0f);
		UBattleGearDefinition* ZephyrFoil = MakeTransientGear(TEXT("ZephyrFoil"), TEXT("Zephyr Foil"), EBattleGearSlotType::Weapon, TEXT("Iselle"));
		UBattleGearDefinition* Wayfarer = MakeTransientGear(TEXT("WayfarerBrigandine"), TEXT("Wayfarer Brigandine"), EBattleGearSlotType::Armor);
		UBattleGearDefinition* Stoneward = MakeTransientGear(TEXT("StonewardHauberk"), TEXT("Stoneward Hauberk"), EBattleGearSlotType::Armor, NAME_None, 50, 0, 8, 0, 0, EBattleElementType::Stone);
		UBattleGearDefinition* Vanguard = MakeTransientGear(TEXT("VanguardCrest"), TEXT("Vanguard Crest"), EBattleGearSlotType::Relic, NAME_None, 0, 0, 0, 2, 0, EBattleElementType::None, EBattleStatusType::None, 0.25f, 0.0f);
		UBattleGearDefinition* Cinderward = MakeTransientGear(TEXT("CinderwardTalisman"), TEXT("Cinderward Talisman"), EBattleGearSlotType::Relic, NAME_None, 0, 0, 4, 0, 0, EBattleElementType::Ember, EBattleStatusType::Burn);
		UBattleGearDefinition* Starweaver = MakeTransientGear(TEXT("StarweaverCharm"), TEXT("Starweaver Charm"), EBattleGearSlotType::Relic, NAME_None, 0, 0, 0, 0, 25, EBattleElementType::None, EBattleStatusType::None, 0.0f, 0.25f);

		UCampaignDefinition* Campaign = NewObject<UCampaignDefinition>(GetTransientPackage());
		Campaign->AddItem(Tonic);
		Campaign->AddStartingItem(Tonic, 2);
		for (UBattleGearDefinition* G : { IronBlade, SunBlade, ZephyrFoil, Wayfarer, Stoneward, Vanguard, Cinderward, Starweaver })
		{
			Campaign->AddGear(G);
		}
		Campaign->AddStartingGear(Vanguard, 1);
		Campaign->AddHeroEntry(Enc0->Party[0], { Enc0->Party[0]->ChainStrikes[0] }, { 1 });
		Campaign->AddHeroEntry(Enc0->Party[1], { Enc0->Party[1]->ChainStrikes[0] }, { 1 });
		Campaign->SetHeroStarterGear(0, IronBlade, Wayfarer, nullptr);
		Campaign->SetHeroStarterGear(1, ZephyrFoil, Wayfarer, nullptr);
		Campaign->AddEncounterEntry(TEXT("OuterSteps"), FText::FromString(TEXT("Outer Steps")), 1, Enc0, { Tonic }, { 1 });
		Campaign->SetEncounterFirstClearGear(0, { Cinderward });
		return Campaign;
	}
}

BEGIN_DEFINE_SPEC(FAscendantSaveV4AndGearSpec, "Ascendant.Game.Campaign.SaveV4", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FAscendantSaveV4AndGearSpec)

void FAscendantSaveV4AndGearSpec::Define()
{
	It(TEXT("builds geared combat setups round-trips Save v4 migrates v1 v2 v3 retroactively and grants reliquary gear"), [this]()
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

		const FString Prefix = TEXT("AscendantTest_SaveV4_");
		{
			FScopedSaveV4SlotCleanup SlotCleanup(Sub, Prefix);
			UCampaignDefinition* Campaign = MakeSaveV4TestCampaign();
			Sub->InitializeWithDefinition(Campaign);

			TestEqual(TEXT("Rhen starts with IronBroadblade"), Sub->GetState().Party[0].EquippedGear.WeaponId, FName(TEXT("IronBroadblade")));
			TestEqual(TEXT("Starting Armory has 1 VanguardCrest"), FBattleProgression::GetOwnedGearCount(Sub->GetState().Armory, TEXT("VanguardCrest")), 1);
			TestTrue(TEXT("Rhen equips VanguardCrest"), Sub->EquipHeroGear(0, EBattleGearSlot::Relic, TEXT("VanguardCrest")));

			// Reliquary_Colonnade grants StonewardHauberk and Reliquary_Overlook grants StarweaverCharm
			int32 NeededSlots = 0;
			TestTrue(
				TEXT("Reliquary_Colonnade grants StonewardHauberk"),
				Sub->GrantFieldReliquaryLoot(TEXT("Reliquary_Colonnade"), {}, NeededSlots, { TEXT("StonewardHauberk") }));
			TestEqual(TEXT("Armory owns StonewardHauberk"), FBattleProgression::GetOwnedGearCount(Sub->GetState().Armory, TEXT("StonewardHauberk")), 1);
			TestTrue(TEXT("Rhen equips StonewardHauberk"), Sub->EquipHeroGear(0, EBattleGearSlot::Armor, TEXT("StonewardHauberk")));

			// FBattleSetupBuilder populates effective stats & passives
			FBattleSetup Setup;
			TArray<FString> Errors;
			TestTrue(TEXT("BuildActiveBattleSetup succeeds"), Sub->BuildActiveBattleSetup(FBattleSettings(), Setup, Errors));
			TestEqual(TEXT("Rhen battle MaxHP includes +50 Stoneward"), Setup.Combatants[0].Stats.MaxHP, 470);
			TestTrue(TEXT("Rhen battle has Stone ward"), Setup.Combatants[0].Passives.HasElementWard(EBattleElement::Stone));
			TestNearlyEqual(TEXT("Rhen battle has 1x25 Spirit Surge"), Setup.Combatants[0].Passives.SpiritGainMultiplier, 1.25f, 1e-4f);

			// SaveGame v4 round-trip
			TestTrue(TEXT("SaveToSlot 0 writes v4"), Sub->SaveToSlot(0));
			Sub->StartNewCampaign();
			TestEqual(TEXT("NewCampaign resets Rhen Armor to WayfarerBrigandine"), Sub->GetState().Party[0].EquippedGear.ArmorId, FName(TEXT("WayfarerBrigandine")));
			TestTrue(TEXT("LoadFromSlot 0 restores v4"), Sub->LoadFromSlot(0));
			TestEqual(TEXT("Restored Rhen Armor StonewardHauberk"), Sub->GetState().Party[0].EquippedGear.ArmorId, FName(TEXT("StonewardHauberk")));
			TestEqual(TEXT("Restored Rhen Relic VanguardCrest"), Sub->GetState().Party[0].EquippedGear.RelicId, FName(TEXT("VanguardCrest")));

			// Synthetic v3 -> v4 migration retroactively grants cleared encounter + opened reliquary gear
			UAscendantSaveGame* LegacyV3 = Cast<UAscendantSaveGame>(UGameplayStatics::CreateSaveGameObject(UAscendantSaveGame::StaticClass()));
			LegacyV3->SaveVersion = 3;
			LegacyV3->ClearedEncounters = { TEXT("OuterSteps") };
			LegacyV3->OpenedReliquaries = { TEXT("Reliquary_Colonnade"), TEXT("Reliquary_Overlook") };
			FAscendantSavedHeroState H0;
			H0.HeroId = TEXT("Rhen");
			H0.Level = 1;
			H0.CurrentHP = 400;
			H0.CurrentMP = 45;
			LegacyV3->Party.Add(H0);
			TestTrue(TEXT("Saved synthetic v3"), UGameplayStatics::SaveGameToSlot(LegacyV3, Prefix + TEXT("1"), 0));
			TestTrue(TEXT("Loaded and migrated v3 to v4"), Sub->LoadFromSlot(1));
			TestEqual(TEXT("Migrated v3 preserves 45 MP"), Sub->GetState().Party[0].CurrentMP, 45);
			TestEqual(TEXT("Migrated v3 owns VanguardCrest"), FBattleProgression::GetOwnedGearCount(Sub->GetState().Armory, TEXT("VanguardCrest")), 1);
			TestEqual(TEXT("Migrated v3 retroactively granted OuterSteps CinderwardTalisman"), FBattleProgression::GetOwnedGearCount(Sub->GetState().Armory, TEXT("CinderwardTalisman")), 1);
			TestEqual(TEXT("Migrated v3 retroactively granted Colonnade StonewardHauberk"), FBattleProgression::GetOwnedGearCount(Sub->GetState().Armory, TEXT("StonewardHauberk")), 1);
			TestEqual(TEXT("Migrated v3 retroactively granted Overlook StarweaverCharm"), FBattleProgression::GetOwnedGearCount(Sub->GetState().Armory, TEXT("StarweaverCharm")), 1);

			// Synthetic v1 -> v4 migration fills MP and grants cleared encounter gear
			LegacyV3->SaveVersion = 1;
			TestTrue(TEXT("Saved synthetic v1"), UGameplayStatics::SaveGameToSlot(LegacyV3, Prefix + TEXT("1"), 0));
			TestTrue(TEXT("Loaded and migrated v1 to v4"), Sub->LoadFromSlot(1));
			TestEqual(TEXT("Migrated v1 fills MaxMP 60"), Sub->GetState().Party[0].CurrentMP, 60);
			TestEqual(TEXT("Migrated v1 granted CinderwardTalisman"), FBattleProgression::GetOwnedGearCount(Sub->GetState().Armory, TEXT("CinderwardTalisman")), 1);

			// Reject v0 and v5 without mutating live state
			LegacyV3->SaveVersion = 5;
			TestTrue(TEXT("Saved synthetic v5"), UGameplayStatics::SaveGameToSlot(LegacyV3, Prefix + TEXT("2"), 0));
			TestFalse(TEXT("Version 5 rejected by GetSlotSummary"), Sub->GetSlotSummary(2).bOccupied);
			TestFalse(TEXT("Version 5 rejected by LoadFromSlot"), Sub->LoadFromSlot(2));
			TestEqual(TEXT("State unmutated after v5 rejection"), Sub->GetState().Party[0].CurrentMP, 60);

			LegacyV3->SaveVersion = 0;
			TestTrue(TEXT("Saved synthetic v0"), UGameplayStatics::SaveGameToSlot(LegacyV3, Prefix + TEXT("2"), 0));
			TestFalse(TEXT("Version 0 rejected by GetSlotSummary"), Sub->GetSlotSummary(2).bOccupied);
			TestFalse(TEXT("Version 0 rejected by LoadFromSlot"), Sub->LoadFromSlot(2));

			// Layout reliquary specs check
			const FFieldSanctumPlacement Placement = FFieldSanctumLayout::BuildSanctumApproach();
			bool bForecourtNoGear = false;
			bool bColonnadeHasStoneward = false;
			bool bOverlookHasStarweaver = false;
			for (const FFieldReliquarySpec& Rel : Placement.Reliquaries)
			{
				if (Rel.ReliquaryId == TEXT("Reliquary_Forecourt"))
				{
					bForecourtNoGear = Rel.GearItems.IsEmpty();
				}
				else if (Rel.ReliquaryId == TEXT("Reliquary_Colonnade"))
				{
					bColonnadeHasStoneward = Rel.GearItems.Contains(FName(TEXT("StonewardHauberk")));
				}
				else if (Rel.ReliquaryId == TEXT("Reliquary_Overlook"))
				{
					bOverlookHasStarweaver = Rel.GearItems.Contains(FName(TEXT("StarweaverCharm")));
				}
			}
			TestTrue(TEXT("Reliquary_Forecourt has no gear items"), bForecourtNoGear);
			TestTrue(TEXT("Reliquary_Colonnade contains StonewardHauberk"), bColonnadeHasStoneward);
			TestTrue(TEXT("Reliquary_Overlook contains StarweaverCharm"), bOverlookHasStarweaver);
		}

		GI->Shutdown();
	});
}

#endif
```

- [ ] **Step 2: Run build to confirm RED failure**

Run: `scripts/build.sh`
Expected: FAIL (`UBattleGearDefinition`, `EBattleGearSlotType`, `EquipHeroGear`, `GearItems` undefined).

- [ ] **Step 3: Implement `BattleCampaignDefinitions`, `BattleSetupBuilder`, `FieldSanctumLayout`, `FieldReliquaryActor`, `AscendantSaveGame` v4, and `AscendantCampaignSubsystem`**

1. In `Source/AscendantGame/Public/Data/BattleCampaignDefinitions.h`:
   - Include `"Data/BattleDefinitions.h"` (for `EBattleElementType` & `EBattleStatusType`).
   - Add `EBattleGearSlotType`, `BattleGearSlotToCore`, `UBattleGearDefinition`, `FCampaignGearStackDef`:
```cpp
UENUM(BlueprintType)
enum class EBattleGearSlotType : uint8
{
	Weapon,
	Armor,
	Relic
};

inline EBattleGearSlot BattleGearSlotToCore(EBattleGearSlotType InSlot)
{
	switch (InSlot)
	{
	case EBattleGearSlotType::Weapon:
		return EBattleGearSlot::Weapon;
	case EBattleGearSlotType::Armor:
		return EBattleGearSlot::Armor;
	case EBattleGearSlotType::Relic:
		return EBattleGearSlot::Relic;
	}
	return EBattleGearSlot::Weapon;
}

UCLASS(BlueprintType)
class ASCENDANTGAME_API UBattleGearDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear")
	FName GearId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear")
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear")
	EBattleGearSlotType Slot = EBattleGearSlotType::Weapon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear")
	FName RestrictedHeroId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear|Stats", meta=(ClampMin="0"))
	int32 BonusMaxHP = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear|Stats")
	int32 BonusAttack = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear|Stats")
	int32 BonusDefense = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear|Stats")
	int32 BonusSpeed = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear|Stats", meta=(ClampMin="0"))
	int32 BonusMaxMP = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear|Passives")
	EBattleElementType WardElement = EBattleElementType::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear|Passives")
	EBattleStatusType ImmuneStatus = EBattleStatusType::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear|Passives", meta=(ClampMin="0.0"))
	float SpiritGainBonus = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear|Passives", meta=(ClampMin="0.0"))
	float SpellPowerBonus = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear|Visual")
	bool bOverrideWeaponTint = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gear|Visual")
	FLinearColor WeaponTint = FLinearColor(0.95f, 0.78f, 0.28f, 1.0f);

	FName EffectiveId() const { return GearId.IsNone() ? GetFName() : GearId; }
	FBattleGearSpec ToCore() const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};

USTRUCT(BlueprintType)
struct ASCENDANTGAME_API FCampaignGearStackDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Armory")
	TObjectPtr<UBattleGearDefinition> Gear;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Armory", meta=(ClampMin="1"))
	int32 Quantity = 1;
};
```
   - Add `StarterWeapon`, `StarterArmor`, `StarterRelic` (`TObjectPtr<UBattleGearDefinition>`) to `FHeroCampaignEntry`.
   - Add `TArray<TObjectPtr<UBattleGearDefinition>> FirstClearGearDrops;` to `FCampaignEncounterEntry`.
   - On `UCampaignDefinition`, add `GearCatalog` (`TArray<TObjectPtr<UBattleGearDefinition>>`), `StartingArmory` (`TArray<FCampaignGearStackDef>`), `UFUNCTION(BlueprintCallable)` methods `AddGear(UBattleGearDefinition* InGear)`, `AddStartingGear(UBattleGearDefinition* InGear, int32 InQuantity)`, `SetHeroStarterGear(int32 InHeroIndex, UBattleGearDefinition* InWeapon, UBattleGearDefinition* InArmor, UBattleGearDefinition* InRelic)`, `SetEncounterFirstClearGear(int32 InEncounterIndex, const TArray<UBattleGearDefinition*>& InGearDrops)`, `const UBattleGearDefinition* FindGearDefinition(FName InGearId) const;`, and the 6-argument `BuildCoreSpecs(OutHeroSpecs, OutCatalog, OutStartingInventory, OutEncounters, OutGearCatalog, OutStartingArmory) const` (keeping the 4-arg overload forwarding into the 6-arg version).

2. In `Source/AscendantGame/Private/Data/BattleCampaignDefinitions.cpp`:
   - Implement `UBattleGearDefinition::ToCore()`, `IsDataValid`, `UCampaignDefinition::ClearAll` (clearing `GearCatalog` and `StartingArmory` too), `AddGear`, `AddStartingGear`, `SetHeroStarterGear`, `SetEncounterFirstClearGear`, `FindGearDefinition`, and 6-arg `BuildCoreSpecs` (populating `HeroSpec.StarterGear`, `EncSpec.FirstClearGearDrops`, `OutGearCatalog`, and `OutStartingArmory`).

3. In `Source/AscendantGame/Private/Data/BattleSetupBuilder.cpp`:
   - In `BuildForCampaign`: call 6-arg `CampaignDef.BuildCoreSpecs(HeroSpecs, Catalog, UnusedStarting, UnusedEncounters, GearCatalog, UnusedStartingArmory);` and set:
```cpp
		Combatant.Stats = FBattleProgression::ComputeEffectiveStats(BaseStats, HeroState->Level, HeroState->EquippedGear, GearCatalog);
		Combatant.Passives = FBattleProgression::ComputeEffectivePassives(HeroState->EquippedGear, GearCatalog);
		Combatant.InitialHP = FMath::Clamp(HeroState->CurrentHP, 1, Combatant.Stats.MaxHP);
		Combatant.InitialMP = FMath::Clamp(HeroState->CurrentMP, 0, Combatant.Stats.MaxMP);
```

4. In `Source/AscendantGame/Public/Field/FieldSanctumLayout.h` & `Private/Field/FieldSanctumLayout.cpp` & `FieldReliquaryActor.h/.cpp`:
   - Add `TArray<FName> GearItems;` to `FFieldReliquarySpec`.
   - In `FFieldSanctumLayout::BuildSanctumApproach()`: keep `Reliquary_Forecourt` `GearItems = {}`; set `Reliquary_Colonnade` `GearItems = { TEXT("StonewardHauberk") }`; set `Reliquary_Overlook` `GearItems = { TEXT("StarweaverCharm") }`.
   - In `AFieldReliquaryActor`: add `TArray<FName> GearItems;`, assign `GearItems = InSpec.GearItems;` in `InitializeReliquary`, and add `const TArray<FName>& GetGearItems() const { return GearItems; }`.

5. In `Source/AscendantGame/Public/Campaign/AscendantSaveGame.h`:
   - Bump `static constexpr int32 CurrentSaveVersion = 4;`.
   - Add `USTRUCT() struct FAscendantSavedGearSlot { GENERATED_BODY() UPROPERTY() FName GearId; UPROPERTY() int32 Quantity = 0; };`.
   - Add `UPROPERTY() FName EquippedWeaponId;`, `UPROPERTY() FName EquippedArmorId;`, `UPROPERTY() FName EquippedRelicId;` to `FAscendantSavedHeroState`.
   - Add `UPROPERTY() TArray<FAscendantSavedGearSlot> Armory;` to `UAscendantSaveGame`.

6. In `Source/AscendantGame/Public/Campaign/AscendantCampaignSubsystem.h` & `Private/Campaign/AscendantCampaignSubsystem.cpp`:
   - Add `TArray<FBattleGearSpec> GearCatalog;` and `TArray<FBattleArmorySlot> StartingArmory;` members populated in `RebuildCoreSpecs()`.
   - Add `bool EquipHeroGear(int32 InHeroIndex, EBattleGearSlot InSlot, FName InGearId);` delegating to `FBattleProgression::EquipGear(State, HeroSpecs, GearCatalog, InHeroIndex, InSlot, InGearId)`.
   - Pass `GearCatalog` (and `StartingArmory` / `FirstClearGearDrops`) in `StartNewCampaign`, `UseCampItem`, `RestAtCamp`, `RecordBattleVictory`, `LoadFromSlot`, and `GetSlotSummary`.
   - Extend `GrantFieldReliquaryLoot` with optional `const TArray<FName>& InGearIds = {}`: validate `ValidGearIds` against `GearCatalog`, reject if `TotalIncoming <= 0 && ValidGearIds.IsEmpty()`, enforce `CurrentCount + TotalIncoming <= BattleRules::MaxPouchItems` before mutating state, then add `ValidItems` to `State.Inventory`, add `ValidGearIds` via `FBattleProgression::AddGearToArmory(State.Armory, GearId, 1)`, and mark `FieldState.OpenedReliquaries.Add(InReliquaryId)`.
   - In `PopulateSaveGameFromState`: serialize `EquippedWeaponId`/`EquippedArmorId`/`EquippedRelicId` and `Armory`.
   - In `ConvertSaveGameToState`: deserialize `EquippedWeaponId`/`EquippedArmorId`/`EquippedRelicId` and `Armory` when `InSaveGame.SaveVersion >= 4`.
   - Add helper `MigrateLegacyGearIfNeeded(const UAscendantSaveGame& InSaveGame, FCampaignState& InOutState) const` called in `LoadFromSlot` and `GetSlotSummary` before `SanitizeLoadedState`:
```cpp
void UAscendantCampaignSubsystem::MigrateLegacyGearIfNeeded(
	const UAscendantSaveGame& InSaveGame,
	FCampaignState& InOutState) const
{
	if (InSaveGame.SaveVersion >= 4 || !ActiveCampaignDef)
	{
		return;
	}

	for (const FBattleArmorySlot& Slot : StartingArmory)
	{
		FBattleProgression::AddGearToArmory(InOutState.Armory, Slot.GearId, Slot.Quantity);
	}
	for (FHeroProgressState& HeroState : InOutState.Party)
	{
		if (const FHeroCampaignSpec* Spec = HeroSpecs.FindByPredicate(
			[&HeroState](const FHeroCampaignSpec& S) { return S.HeroId == HeroState.HeroId; }))
		{
			HeroState.EquippedGear = Spec->StarterGear;
		}
	}
	for (const FEncounterCampaignSpec& Enc : EncounterSpecs)
	{
		if (InOutState.ClearedEncounters.Contains(Enc.EncounterId))
		{
			for (const FName GearId : Enc.FirstClearGearDrops)
			{
				FBattleProgression::AddGearToArmory(InOutState.Armory, GearId, 1);
			}
		}
	}
	if (InSaveGame.SaveVersion >= 2 && !InSaveGame.OpenedReliquaries.IsEmpty())
	{
		const FFieldSanctumPlacement Placement = FFieldSanctumLayout::BuildSanctumApproach();
		for (const FFieldReliquarySpec& Rel : Placement.Reliquaries)
		{
			if (InSaveGame.OpenedReliquaries.Contains(Rel.ReliquaryId))
			{
				for (const FName GearId : Rel.GearItems)
				{
					FBattleProgression::AddGearToArmory(InOutState.Armory, GearId, 1);
				}
			}
		}
	}
}
```
   - In `Source/AscendantGame/Private/Tests/AscendantSaveV3AndSpellsTests.cpp` (line 262): change `LegacyV2->SaveVersion = 4;` to `LegacyV2->SaveVersion = UAscendantSaveGame::CurrentSaveVersion + 1;` and update its test labels accordingly so the future-version guard stays version-agnostic.

- [ ] **Step 4: Build and run `Ascendant.Game.Campaign` tests**

Run: `scripts/build.sh && scripts/test.sh Ascendant.Game.Campaign`
Expected: Build exits `0` (`0` warnings); `SaveV2`, `SaveV3`, and `SaveV4` specs all PASS.

- [ ] **Step 5: Commit Task 3**

```bash
git add Source/AscendantGame/Public/Data/BattleCampaignDefinitions.h \
        Source/AscendantGame/Private/Data/BattleCampaignDefinitions.cpp \
        Source/AscendantGame/Private/Data/BattleSetupBuilder.cpp \
        Source/AscendantGame/Public/Field/FieldSanctumLayout.h \
        Source/AscendantGame/Private/Field/FieldSanctumLayout.cpp \
        Source/AscendantGame/Public/Field/FieldReliquaryActor.h \
        Source/AscendantGame/Private/Field/FieldReliquaryActor.cpp \
        Source/AscendantGame/Public/Campaign/AscendantSaveGame.h \
        Source/AscendantGame/Public/Campaign/AscendantCampaignSubsystem.h \
        Source/AscendantGame/Private/Campaign/AscendantCampaignSubsystem.cpp \
        Source/AscendantGame/Private/Tests/AscendantSaveV3AndSpellsTests.cpp \
        Source/AscendantGame/Private/Tests/AscendantSaveV4AndGearTests.cpp
git commit -m "feat(campaign): add UBattleGearDefinition, geared battle setup, reliquary gear, and SaveGame v4 migration"
```

---

### Task 4: Combat `StatusResisted` Feedback, Live 3D Weapon Tinting (Battle & Field) & 17 Localization Keys

**Files:**
- Modify: `Source/AscendantGame/Public/UI/BattleHudViewModel.h`
- Modify: `Source/AscendantGame/Private/UI/BattleHudViewModel.cpp`
- Modify: `Source/AscendantGame/Private/UI/BattleHUDWidget.cpp`
- Modify: `Source/AscendantGame/Private/Audio/BattleAudioCuePlanner.cpp`
- Modify: `Source/AscendantGame/Private/VFX/BattleVfxCuePlanner.cpp`
- Modify: `Source/AscendantGame/Public/Arena/BattleCombatantActor.h`
- Modify: `Source/AscendantGame/Private/Battle/BattleDirector.cpp`
- Modify: `Source/AscendantGame/Public/Field/FieldHeroCharacter.h`
- Modify: `Source/AscendantGame/Private/Field/FieldHeroCharacter.cpp`
- Modify: `Source/AscendantGame/Private/Game/FieldPlayerController.cpp`
- Modify: `Source/AscendantGame/Private/UI/BattleText.cpp`
- Modify: `Content/Localization/StringTables/BattleUI.csv`
- Test: `Source/AscendantGame/Private/Tests/BattleAudioCuePlannerTests.cpp`
- Test: `Source/AscendantGame/Private/Tests/BattleVfxCuePlannerTests.cpp`
- Test: `Source/AscendantGame/Private/Tests/BattleHudViewModelTests.cpp`

**Interfaces:**
- Consumes: `EBattleEventType::StatusResisted` (Task 1), `UBattleGearDefinition::bOverrideWeaponTint`/`WeaponTint` and `AFieldReliquaryActor::GetGearItems()` (Task 3).
- Produces:
  - `FBattleHudViewModel::StatusPlainName(EBattleStatus)` and `FBattleHudViewModel::ElementDisplayName(EBattleElement)`
  - `ABattleCombatantActor::GetWeaponTint() const`
  - `AFieldHeroCharacter::SetWeaponTint(const FLinearColor& InTint)` and `GetCurrentWeaponTint() const`
  - All 17 Slice 5A localization keys in `BattleText.cpp` and `BattleUI.csv`

- [ ] **Step 1: Add failing tests for `StatusResisted` audio/VFX cues and `StatusPlainName`/`ElementDisplayName`**

1. In `Source/AscendantGame/Private/Tests/BattleAudioCuePlannerTests.cpp`, add an `It` test:
```cpp
	It(TEXT("plans Defend chime at 1x18 pitch for StatusResisted"), [this]()
	{
		FBattleAudioCuePlanner Planner;
		FBattleEvent Evt;
		Evt.Type = EBattleEventType::StatusResisted;
		Evt.Source = 1;
		Evt.Target = 0;
		Evt.Index = static_cast<int32>(EBattleStatus::Burn);
		TArray<FBattleAudioCueRequest> Requests;
		Planner.PlanForEvent(Evt, Sim, Requests);
		if (TestEqual(TEXT("StatusResisted emits one cue"), Requests.Num(), 1))
		{
			TestEqual(TEXT("StatusResisted uses Defend cue"), Requests[0].Cue, EBattleSoundCue::Defend);
			TestNearlyEqual(TEXT("StatusResisted volume 0x85"), Requests[0].VolumeMultiplier, 0.85f, 1e-4f);
			TestNearlyEqual(TEXT("StatusResisted pitch 1x18"), Requests[0].PitchMultiplier, 1.18f, 1e-4f);
		}
	});
```

2. In `Source/AscendantGame/Private/Tests/BattleVfxCuePlannerTests.cpp`, add an `It` test:
```cpp
	It(TEXT("plans ShieldAuraTint GoodHit burst for StatusResisted"), [this]()
	{
		FBattleVfxCuePlanner Planner;
		FBattleVfxThemeData Theme;
		FBattleEvent Evt;
		Evt.Type = EBattleEventType::StatusResisted;
		Evt.Source = 1;
		Evt.Target = 0;
		Evt.Index = static_cast<int32>(EBattleStatus::Burn);
		TArray<FBattleVfxCueRequest> Requests;
		Planner.PlanForEvent(Evt, Sim, Anchors, Theme, Requests);
		if (TestEqual(TEXT("StatusResisted emits one VFX burst"), Requests.Num(), 1))
		{
			TestEqual(TEXT("StatusResisted uses GoodHit cue"), Requests[0].Cue, EBattleVfxCue::GoodHit);
			TestTrue(TEXT("StatusResisted uses ShieldAuraTint"), Requests[0].Tint.Equals(Theme.ShieldAuraTint, 1e-3f));
			TestNearlyEqual(TEXT("StatusResisted scale 0x90"), Requests[0].Scale, 0.90f, 1e-4f);
		}
	});
```

3. In `Source/AscendantGame/Private/Tests/BattleHudViewModelTests.cpp`, add assertions for `StatusPlainName` and `ElementDisplayName`:
```cpp
	It(TEXT("formats StatusPlainName without trailing bang and ElementDisplayName cleanly"), [this]()
	{
		TestEqual(TEXT("Burn plain name strips bang"), FBattleHudViewModel::StatusPlainName(EBattleStatus::Burn).ToString(), FString(TEXT("BURN")));
		TestEqual(TEXT("Sunder plain name"), FBattleHudViewModel::StatusPlainName(EBattleStatus::Sunder).ToString(), FString(TEXT("SUNDER")));
		TestEqual(TEXT("Stone element name"), FBattleHudViewModel::ElementDisplayName(EBattleElement::Stone).ToString(), FString(TEXT("Stone")));
		TestEqual(TEXT("Ember element name"), FBattleHudViewModel::ElementDisplayName(EBattleElement::Ember).ToString(), FString(TEXT("Ember")));
	});
```

- [ ] **Step 2: Run build to confirm RED failure**

Run: `scripts/build.sh`
Expected: FAIL (`StatusPlainName` and `ElementDisplayName` undefined).

- [ ] **Step 3: Implement 17 localization keys, `StatusResisted` UI/Audio/VFX handlers, and live 3D weapon tinting**

1. Append the 17 new keys to `BattleText::AllKeys()` in `Source/AscendantGame/Private/UI/BattleText.cpp` AND exact matching rows to `Content/Localization/StringTables/BattleUI.csv`:
```csv
Camp_Tab_Armory,"Armory"
Gear_Slot_Weapon,"Weapon"
Gear_Slot_Armor,"Armor"
Gear_Slot_Relic,"Relic"
Camp_ArmoryRow,"{0} — {1}"
Camp_GearEmpty,"(Empty)"
Camp_GearUnequip,"Unequip"
Camp_GearInUse,"In Use"
Camp_EquippedGear,"Equipped {0}"
Camp_UnequippedGear,"Unequipped Relic"
Camp_ArmoryPreview,"HP {0}  |  MP {1}  |  ATK {2}  DEF {3}  SPD {4}"
Passive_ElemWard,"{0} Ward (-35%)"
Passive_StatusImmune,"{0} Immune"
Passive_SpiritSurge,"+{0}% Spirit Gain"
Passive_SpellFocus,"+{0}% Spell Power"
Popup_StatusImmune,"{0} IMMUNE!"
Victory_GearDrop,"Acquired {0}!"
```

2. In `Source/AscendantGame/Public/UI/BattleHudViewModel.h` & `Private/UI/BattleHudViewModel.cpp`:
```cpp
FText FBattleHudViewModel::ElementDisplayName(EBattleElement Element)
{
	switch (Element)
	{
	case EBattleElement::Ember:   return BattleText::Get(TEXT("Elem_Ember"));
	case EBattleElement::Gale:    return BattleText::Get(TEXT("Elem_Gale"));
	case EBattleElement::Stone:   return BattleText::Get(TEXT("Elem_Stone"));
	case EBattleElement::Astral:  return BattleText::Get(TEXT("Elem_Astral"));
	case EBattleElement::Eclipse: return BattleText::Get(TEXT("Elem_Eclipse"));
	case EBattleElement::None:
	default:                      return FText::GetEmpty();
	}
}

FText FBattleHudViewModel::StatusPlainName(EBattleStatus Status)
{
	FString Raw = StatusDisplayName(Status).ToString();
	while (Raw.EndsWith(TEXT("!")))
	{
		Raw.LeftChopInline(1);
	}
	return FText::FromString(MoveTemp(Raw));
}
```

3. In `Source/AscendantGame/Private/UI/BattleHUDWidget.cpp` (`SpawnPopupForEvent`):
```cpp
	case EBattleEventType::StatusResisted:
	{
		const EBattleStatus ResistedStatus = static_cast<EBattleStatus>(Event.Index);
		const FText PlainName = FBattleHudViewModel::StatusPlainName(ResistedStatus);
		if (!PlainName.IsEmpty())
		{
			SpawnPopup(
				Event.Target,
				BattleText::Format(TEXT("Popup_StatusImmune"), { PlainName }),
				EBattlePopupStyle::Resist);
		}
		break;
	}
```

4. In `Source/AscendantGame/Private/Audio/BattleAudioCuePlanner.cpp` (`PlanForEvent`):
```cpp
	case EBattleEventType::StatusResisted:
		AddCue(OutRequests, EBattleSoundCue::Defend, 0.85f, 1.18f);
		break;
```

5. In `Source/AscendantGame/Private/VFX/BattleVfxCuePlanner.cpp` (`PlanForEvent`):
```cpp
	case EBattleEventType::StatusResisted:
		if (InAnchors.IsValidIndex(InEvent.Target))
		{
			AddOneShot(
				OutRequests,
				EBattleVfxCue::GoodHit,
				InAnchors[InEvent.Target].FocusLocation,
				InTheme.ShieldAuraTint,
				0.90f,
				InEvent.Target);
		}
		break;
```

6. In `Source/AscendantGame/Public/Arena/BattleCombatantActor.h`:
   - Add `FLinearColor GetWeaponTint() const { return WeaponTint; }` next to `GetBaseTint()`.

7. In `Source/AscendantGame/Private/Battle/BattleDirector.cpp` (`SpawnCombatantActors`):
```cpp
	const UAscendantCampaignSubsystem* CampaignSub = bUseCampaignState ? GetCampaignSubsystem() : nullptr;
	const UCampaignDefinition* CampaignDef = CampaignSub ? CampaignSub->GetCampaignDefinition() : nullptr;
```
   - Inside the `PartyIdx` loop:
```cpp
		FCombatantVisualSpec EffectiveVisual = HeroDef->Visual;
		if (CampaignSub && CampaignDef)
		{
			const FName HeroId = HeroDef->CombatantId.IsNone() ? HeroDef->GetFName() : HeroDef->CombatantId;
			if (const FHeroProgressState* HeroState = CampaignSub->GetState().Party.FindByPredicate(
				[HeroId](const FHeroProgressState& Entry) { return Entry.HeroId == HeroId; }))
			{
				if (const UBattleGearDefinition* WeaponDef = CampaignDef->FindGearDefinition(HeroState->EquippedGear.WeaponId))
				{
					if (WeaponDef->bOverrideWeaponTint)
					{
						EffectiveVisual.WeaponTint = WeaponDef->WeaponTint;
					}
				}
			}
		}
		if (Actor)
		{
			Actor->InitializeCombatant(CombatantIdx, EBattleSide::Party, EffectiveVisual, SlotHome);
		}
```

8. In `Source/AscendantGame/Public/Field/FieldHeroCharacter.h` & `Private/Field/FieldHeroCharacter.cpp`:
   - Add `FLinearColor CurrentWeaponTint = FLinearColor(0.86f, 0.88f, 0.94f, 1.0f);`, `void SetWeaponTint(const FLinearColor& InTint);`, and `FLinearColor GetCurrentWeaponTint() const { return CurrentWeaponTint; }`.
   - In `InitializeHeroVisuals()`: set `CurrentWeaponTint = WeaponTint;` before `AttachWeaponMesh(...)`.
   - Implement `SetWeaponTint`:
```cpp
void AFieldHeroCharacter::SetWeaponTint(const FLinearColor& InTint)
{
	InitializeHeroVisuals();
	CurrentWeaponTint = InTint;
	for (UMaterialInstanceDynamic* Mid : WeaponMaterials)
	{
		if (Mid)
		{
			FieldActorHelpers::SetDynamicMaterialParams(Mid, CurrentWeaponTint, FLinearColor::Black, 0.0f);
		}
	}
}
```

9. In `Source/AscendantGame/Private/Game/FieldPlayerController.cpp`:
   - Update `FormatLootSummaryText` to take `const TArray<FName>& InGearIds = {}` and append each catalog gear's `DisplayName` (when found in `InCampaignDef->FindGearDefinition(GearId)`).
   - Update `HandleReliquaryInteract` to pass `InReliquary->GetGearItems()` to both `Sub->GrantFieldReliquaryLoot(...)` and `FormatLootSummaryText(...)`.
   - In `SyncFieldHudAndHeroState()`: refresh Rhen's 3D weapon tint from `Sub`:
```cpp
	if (AFieldHeroCharacter* Hero = GetFieldHero())
	{
		Hero->SetThreatVisual(ThreatModel.GetTier(), ThreatModel.GetThreatMeter());
		if (const UAscendantCampaignSubsystem* Sub = GetCampaignSubsystem())
		{
			if (const UCampaignDefinition* CampaignDef = Sub->GetCampaignDefinition())
			{
				FLinearColor DesiredTint(0.86f, 0.88f, 0.94f, 1.0f);
				if (!CampaignDef->Heroes.IsEmpty() && CampaignDef->Heroes[0].Hero)
				{
					DesiredTint = CampaignDef->Heroes[0].Hero->Visual.WeaponTint;
				}
				if (!Sub->GetState().Party.IsEmpty())
				{
					if (const UBattleGearDefinition* WeaponDef = CampaignDef->FindGearDefinition(Sub->GetState().Party[0].EquippedGear.WeaponId))
					{
						if (WeaponDef->bOverrideWeaponTint)
						{
							DesiredTint = WeaponDef->WeaponTint;
						}
					}
				}
				Hero->SetWeaponTint(DesiredTint);
			}
		}
	}
```

- [ ] **Step 4: Build and run Text, Audio, VFX, and HudViewModel tests**

Run:
```bash
scripts/build.sh && \
scripts/test.sh Ascendant.Game.Text && \
scripts/test.sh Ascendant.Game.Battle.Audio && \
scripts/test.sh Ascendant.Game.Battle.VFX && \
scripts/test.sh Ascendant.Game.Battle.HudViewModel
```
Expected: All 4 suites PASS with `0` warnings.

- [ ] **Step 5: Commit Task 4**

```bash
git add Source/AscendantGame/Public/UI/BattleHudViewModel.h \
        Source/AscendantGame/Private/UI/BattleHudViewModel.cpp \
        Source/AscendantGame/Private/UI/BattleHUDWidget.cpp \
        Source/AscendantGame/Private/Audio/BattleAudioCuePlanner.cpp \
        Source/AscendantGame/Private/VFX/BattleVfxCuePlanner.cpp \
        Source/AscendantGame/Public/Arena/BattleCombatantActor.h \
        Source/AscendantGame/Private/Battle/BattleDirector.cpp \
        Source/AscendantGame/Public/Field/FieldHeroCharacter.h \
        Source/AscendantGame/Private/Field/FieldHeroCharacter.cpp \
        Source/AscendantGame/Private/Game/FieldPlayerController.cpp \
        Source/AscendantGame/Private/UI/BattleText.cpp \
        Content/Localization/StringTables/BattleUI.csv \
        Source/AscendantGame/Private/Tests/BattleAudioCuePlannerTests.cpp \
        Source/AscendantGame/Private/Tests/BattleVfxCuePlannerTests.cpp \
        Source/AscendantGame/Private/Tests/BattleHudViewModelTests.cpp
git commit -m "feat(presentation): add StatusResisted feedback, live 3D weapon tinting, and 17 gear localization keys"
```

---

### Task 5: 5-Tab Camp `Armory` UI, Victory Gear Lines, Effective Stats Across UI & End-to-End World Tests

**Files:**
- Modify: `Source/AscendantGame/Public/UI/BattleCampModel.h`
- Modify: `Source/AscendantGame/Private/UI/BattleCampModel.cpp`
- Modify: `Source/AscendantGame/Private/UI/BattleCampWidget.cpp`
- Modify: `Source/AscendantGame/Private/UI/FieldHUDWidget.cpp`
- Modify: `Source/AscendantGame/Private/UI/BattleResultsWidget.cpp`
- Modify: `Source/AscendantGame/Private/Game/BattlePlayerController.cpp`
- Modify: `Source/AscendantGame/Private/Game/FieldPlayerController.cpp`
- Modify: `Source/AscendantGame/Private/Tests/BattleCampAndCampaignLoopTests.cpp`
- Modify: `Source/AscendantGame/Private/Tests/FieldWorldAndTransitionTests.cpp`
- Test: `Source/AscendantGame/Private/Tests/BattleGearAndArmoryWorldTests.cpp`

**Interfaces:**
- Consumes: `UBattleGearDefinition`, `UAscendantCampaignSubsystem::EquipHeroGear` (Task 3), `FBattleHudViewModel::StatusPlainName`/`ElementDisplayName`, `ABattleCombatantActor::GetWeaponTint`, `AFieldHeroCharacter::GetCurrentWeaponTint`, and 17 localization keys (Task 4).
- Produces:
  - 5-tab `EBattleCampTab { PartyChains, Armory, PouchRest, Encounters, SaveLoad }` (`NumTabs = 5`), `EBattleCampActionType::EquipGear`, `FBattleCampModel::BuildArmorySubOptions`
  - Live Armory stat & passive delta preview in `UBattleCampWidget`, effective stats in `PartyChains`/`PouchRest`/`UFieldHUDWidget`, and `Victory_GearDrop` lines in `UBattleResultsWidget`

- [ ] **Step 1: Write the failing `Ascendant.Game.Battle.GearAndArmory` end-to-end world/UI spec**

Create `Source/AscendantGame/Private/Tests/BattleGearAndArmoryWorldTests.cpp`:

```cpp
#include "Arena/BattleCombatantActor.h"
#include "Battle/BattleDirector.h"
#include "Campaign/AscendantCampaignSubsystem.h"
#include "Data/BattleCampaignDefinitions.h"
#include "Data/BattleDefinitions.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Field/FieldHeroCharacter.h"
#include "Field/FieldSanctumLayout.h"
#include "Game/AscendantFieldGameMode.h"
#include "Game/BattlePlayerController.h"
#include "Game/FieldPlayerController.h"
#include "Misc/AutomationTest.h"
#include "Settings/AscendantUserSettings.h"
#include "UI/BattleCampModel.h"
#include "UI/BattleCampWidget.h"
#include "UI/BattleHUDWidget.h"
#include "UI/BattleResultsWidget.h"
#include "UI/FieldHUDWidget.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FScopedGearUserSettingsIsolation
	{
		float SavedLatency = 0.0f;
		bool bSavedAssist = false;
		bool bSavedAuto = false;
		EAscendCinematicMode SavedCinematic = EAscendCinematicMode::Full;
		bool bCaptured = false;

		FScopedGearUserSettingsIsolation()
		{
			if (UAscendantUserSettings* Settings = UAscendantUserSettings::Get())
			{
				SavedLatency = Settings->GetInputLatencyOffsetMs();
				bSavedAssist = Settings->IsTimingAssistEnabled();
				bSavedAuto = Settings->IsAutoStrikeEnabled();
				SavedCinematic = Settings->GetAscendCinematicMode();
				bCaptured = true;
				Settings->SetInputLatencyOffsetMs(0.0f);
				Settings->SetTimingAssistEnabled(false);
				Settings->SetAutoStrikeEnabled(false);
				Settings->SetAscendCinematicMode(EAscendCinematicMode::Off);
			}
		}

		~FScopedGearUserSettingsIsolation()
		{
			if (bCaptured)
			{
				if (UAscendantUserSettings* Settings = UAscendantUserSettings::Get())
				{
					Settings->SetInputLatencyOffsetMs(SavedLatency);
					Settings->SetTimingAssistEnabled(bSavedAssist);
					Settings->SetAutoStrikeEnabled(bSavedAuto);
					Settings->SetAscendCinematicMode(SavedCinematic);
				}
			}
		}
	};

	struct FScopedGearWorld
	{
		UGameInstance* GameInstance = nullptr;
		UWorld* World = nullptr;
		FWorldContext* WorldContext = nullptr;

		bool Create()
		{
			if (!GEngine)
			{
				return false;
			}
			GameInstance = NewObject<UGameInstance>(GEngine);
			GameInstance->Init();
			World = UWorld::CreateWorld(EWorldType::Game, false, FName(TEXT("GearAndArmoryTestWorld")), GetTransientPackage());
			if (!World)
			{
				return false;
			}
			World->SetGameInstance(GameInstance);
			WorldContext = &GEngine->CreateNewWorldContext(EWorldType::Game);
			WorldContext->SetCurrentWorld(World);
			WorldContext->OwningGameInstance = GameInstance;
			World->InitializeActorsForPlay(FURL(TEXT("?NoField")));
			World->BeginPlay();
			return true;
		}

		void Tick(float Dt) const
		{
			if (World)
			{
				World->Tick(LEVELTICK_All, Dt);
			}
		}

		~FScopedGearWorld()
		{
			if (World && GEngine)
			{
				World->EndPlay(EEndPlayReason::Destroyed);
				GEngine->DestroyWorldContext(World);
				World->DestroyWorld(false);
			}
			if (GameInstance)
			{
				GameInstance->Shutdown();
			}
		}
	};

	UCampaignDefinition* MakeArmoryWorldCampaign(
		UBattleGearDefinition*& OutSunBlade,
		UBattleGearDefinition*& OutCinderward)
	{
		using namespace AscendantTestFixtures;
		UBattleEncounterDefinition* Enc0 = MakeTransientEncounter(2, 1, 71);
		Enc0->Party[0]->CombatantId = TEXT("Rhen");
		Enc0->Party[0]->DisplayName = FText::FromString(TEXT("Rhen"));
		Enc0->Party[0]->MaxHP = 420;
		Enc0->Party[0]->MaxMP = 60;
		Enc0->Party[0]->Attack = 46;
		Enc0->Party[0]->Defense = 18;
		Enc0->Party[0]->Speed = 11;

		Enc0->Party[1]->CombatantId = TEXT("Iselle");
		Enc0->Party[1]->DisplayName = FText::FromString(TEXT("Iselle"));
		Enc0->Party[1]->MaxHP = 330;
		Enc0->Party[1]->MaxMP = 80;

		Enc0->Enemies[0]->MaxHP = 40;
		Enc0->Enemies[0]->Attack = 35;
		Enc0->Enemies[0]->Speed = 40;
		Enc0->Enemies[0]->Element = EBattleElementType::Ember;
		Enc0->Enemies[0]->BasicWeight = 0.0f;
		Enc0->Enemies[0]->StrongWeight = 1.0f;
		Enc0->Enemies[0]->BuffWeight = 0.0f;
		Enc0->Enemies[0]->StrongAttackStatus = EBattleStatusType::Burn;
		Enc0->Enemies[0]->XPReward = 200;

		auto MakeGear = [](FName Id, const TCHAR* Name, EBattleGearSlotType Slot, FName HeroId) -> UBattleGearDefinition*
		{
			UBattleGearDefinition* G = NewObject<UBattleGearDefinition>(GetTransientPackage());
			G->GearId = Id;
			G->DisplayName = FText::FromString(Name);
			G->Description = FText::FromString(Name);
			G->Slot = Slot;
			G->RestrictedHeroId = HeroId;
			return G;
		};

		UBattleGearDefinition* IronBlade = MakeGear(TEXT("IronBroadblade"), TEXT("Iron Broadblade"), EBattleGearSlotType::Weapon, TEXT("Rhen"));
		OutSunBlade = MakeGear(TEXT("SunforgedBroadblade"), TEXT("Sunforged Broadblade"), EBattleGearSlotType::Weapon, TEXT("Rhen"));
		OutSunBlade->BonusMaxHP = 40;
		OutSunBlade->BonusAttack = 14;
		OutSunBlade->SpiritGainBonus = 0.10f;
		OutSunBlade->bOverrideWeaponTint = true;
		OutSunBlade->WeaponTint = FLinearColor(1.00f, 0.72f, 0.22f, 1.0f);

		UBattleGearDefinition* ZephyrFoil = MakeGear(TEXT("ZephyrFoil"), TEXT("Zephyr Foil"), EBattleGearSlotType::Weapon, TEXT("Iselle"));
		UBattleGearDefinition* Wayfarer = MakeGear(TEXT("WayfarerBrigandine"), TEXT("Wayfarer Brigandine"), EBattleGearSlotType::Armor, NAME_None);
		OutCinderward = MakeGear(TEXT("CinderwardTalisman"), TEXT("Cinderward Talisman"), EBattleGearSlotType::Relic, NAME_None);
		OutCinderward->BonusDefense = 4;
		OutCinderward->WardElement = EBattleElementType::Ember;
		OutCinderward->ImmuneStatus = EBattleStatusType::Burn;

		UBattleGearDefinition* Starweaver = MakeGear(TEXT("StarweaverCharm"), TEXT("Starweaver Charm"), EBattleGearSlotType::Relic, NAME_None);
		Starweaver->BonusMaxMP = 25;
		Starweaver->SpellPowerBonus = 0.25f;

		UCampaignDefinition* Campaign = NewObject<UCampaignDefinition>(GetTransientPackage());
		for (UBattleGearDefinition* G : { IronBlade, OutSunBlade, ZephyrFoil, Wayfarer, OutCinderward, Starweaver })
		{
			Campaign->AddGear(G);
		}
		Campaign->AddStartingGear(OutSunBlade, 1);
		Campaign->AddStartingGear(OutCinderward, 1);
		Campaign->AddHeroEntry(Enc0->Party[0], { Enc0->Party[0]->ChainStrikes[0] }, { 1 });
		Campaign->AddHeroEntry(Enc0->Party[1], { Enc0->Party[1]->ChainStrikes[0] }, { 1 });
		Campaign->SetHeroStarterGear(0, IronBlade, Wayfarer, nullptr);
		Campaign->SetHeroStarterGear(1, ZephyrFoil, Wayfarer, nullptr);
		Campaign->AddEncounterEntry(TEXT("OuterSteps"), FText::FromString(TEXT("Outer Steps")), 1, Enc0, {}, {});
		Campaign->SetEncounterFirstClearGear(0, { Starweaver });
		return Campaign;
	}
}

BEGIN_DEFINE_SPEC(FBattleGearAndArmoryWorldSpec, "Ascendant.Game.Battle.GearAndArmory", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleGearAndArmoryWorldSpec)

void FBattleGearAndArmoryWorldSpec::Define()
{
	It(TEXT("equips gear via 5-tab Camp Armory updates 3D weapon tint renders Burn Immune popup and shows Victory gear drop"), [this]()
	{
		FScopedGearUserSettingsIsolation SettingsGuard;
		FScopedGearWorld TestWorld;
		if (!TestTrue(TEXT("Created gear test world"), TestWorld.Create()))
		{
			return;
		}

		UBattleGearDefinition* SunBlade = nullptr;
		UBattleGearDefinition* Cinderward = nullptr;
		UCampaignDefinition* Campaign = MakeArmoryWorldCampaign(SunBlade, Cinderward);

		UAscendantCampaignSubsystem* Sub = TestWorld.GameInstance->GetSubsystem<UAscendantCampaignSubsystem>();
		Sub->InitializeWithDefinition(Campaign);

		// 1. Field Camp Armory live stat delta preview + EquipGear updates Rhen 3D weapon tint
		AFieldPlayerController* FieldPC = TestWorld.World->SpawnActor<AFieldPlayerController>();
		AFieldHeroCharacter* FieldHero = TestWorld.World->SpawnActor<AFieldHeroCharacter>(
			FFieldSanctumLayout::GetShrineSpawnLocation(),
			FRotator::ZeroRotator);
		FieldPC->Possess(FieldHero);
		FieldPC->OpenCampModal();
		FieldPC->SwitchCampTab(1); // Armory
		TestEqual(TEXT("Switched to Armory tab"), FieldPC->GetCampModel().GetActiveTab(), EBattleCampTab::Armory);

		// Row 0 = Rhen Weapon; Sub 1 = SunforgedBroadblade
		FieldPC->OnNavigate(1, 0);
		const FString PreviewText = FieldPC->GetHUDWidget()->GetCampWidget()->GetDetailText().ToString();
		TestTrue(TEXT("Armory preview shows stat delta arrow"), PreviewText.Contains(TEXT("->")));
		TestTrue(TEXT("Armory preview shows +10 percent Spirit Gain"), PreviewText.Contains(TEXT("+10% Spirit Gain")));

		FieldPC->HandleConfirm();
		TestEqual(TEXT("Rhen equipped SunforgedBroadblade"), Sub->GetState().Party[0].EquippedGear.WeaponId, FName(TEXT("SunforgedBroadblade")));
		TestTrue(
			TEXT("FieldHero weapon tint updated to Sunforged gold"),
			FieldHero->GetCurrentWeaponTint().Equals(SunBlade->WeaponTint, 0.02f));

		// Row 2 = Rhen Relic; Sub 1 = CinderwardTalisman
		FieldPC->OnNavigate(0, 2);
		FieldPC->OnNavigate(1, 0);
		const FString RelicPreview = FieldPC->GetHUDWidget()->GetCampWidget()->GetDetailText().ToString();
		TestTrue(TEXT("Relic preview lists Ember Ward"), RelicPreview.Contains(TEXT("Ember Ward (-35%)")));
		TestTrue(TEXT("Relic preview lists Burn Immune"), RelicPreview.Contains(TEXT("Burn Immune")));
		FieldPC->HandleConfirm();
		TestEqual(TEXT("Rhen equipped CinderwardTalisman"), Sub->GetState().Party[0].EquippedGear.RelicId, FName(TEXT("CinderwardTalisman")));
		FieldPC->CloseCampModal();

		// 2. Battle starts with gold weapon tint on Rhen actor, Burn Immune popup on enemy StrongAttack, and Victory gear drop line
		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		double FakeNow = 10.0;
		Director->Encounter = Campaign->Encounters[0].Encounter;
		Director->bUseCampaignState = true;
		Director->Pacing = FBattleEventPacing::Instant();
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });

		bool bSawStatusResisted = false;
		Director->OnPresentEvent.AddLambda([&bSawStatusResisted](const FBattleEvent& Ev, bool)
		{
			if (Ev.Type == EBattleEventType::StatusResisted && static_cast<EBattleStatus>(Ev.Index) == EBattleStatus::Burn)
			{
				bSawStatusResisted = true;
			}
		});

		TestTrue(TEXT("Battle started"), Director->StartBattle());
		ABattlePlayerController* BattlePC = TestWorld.World->SpawnActor<ABattlePlayerController>();
		if (!TestNotNull(TEXT("BattlePC valid"), BattlePC) || !TestNotNull(TEXT("BattleHUD valid"), BattlePC->GetHUDWidget()))
		{
			return;
		}

		if (ABattleCombatantActor* RhenActor = Director->GetCombatantActor(0))
		{
			TestTrue(TEXT("Battle Rhen weapon tint is Sunforged gold"), RhenActor->GetWeaponTint().Equals(SunBlade->WeaponTint, 0.02f));
		}

		// Tick until party command turn (enemy acts first at Speed 40 with Burn StrongAttack)
		for (int32 Step = 0; Step < 25 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++Step)
		{
			FakeNow += 0.05;
			TestWorld.Tick(0.033f);
		}
		TestTrue(TEXT("Observed StatusResisted for Burn"), bSawStatusResisted);
		TestFalse(TEXT("Rhen did not receive Burn"), Director->GetSimulation().GetCombatant(0).HasStatus(EBattleStatus::Burn));

		// Defeat enemy and verify Victory_GearDrop line for Starweaver Charm
		Director->ApplyAccessibility(0.0f, false, true);
		TestEqual(TEXT("Attack submitted"), Director->SubmitCommand(EBattleCommand::Attack, 2), ECommandResult::Ok);
		for (int32 Step = 0; Step < 40 && Director->GetFlowState() != EBattleFlowState::Finished; ++Step)
		{
			FakeNow += 0.10;
			TestWorld.Tick(0.033f);
		}
		TestEqual(TEXT("Battle won"), Director->GetSimulation().GetPhase(), EBattlePhase::Victory);
		const FString VictoryDetails = BattlePC->GetHUDWidget()->GetResultsWidget()->GetDetailsText().ToString();
		TestTrue(TEXT("Victory details show Acquired Starweaver Charm"), VictoryDetails.Contains(TEXT("Acquired Starweaver Charm!")));
	});
}

#endif
```

- [ ] **Step 2: Run build to confirm RED failure**

Run: `scripts/build.sh`
Expected: FAIL (`EBattleCampTab::Armory` undefined).

- [ ] **Step 3: Implement 5-tab `BattleCampModel`, `BattleCampWidget`, `FieldHUDWidget`, `BattleResultsWidget`, Controllers & 5-tab test index updates**

1. In `Source/AscendantGame/Public/UI/BattleCampModel.h` & `Private/UI/BattleCampModel.cpp`:
   - Set `enum class EBattleCampTab : uint8 { PartyChains, Armory, PouchRest, Encounters, SaveLoad };` and `static constexpr int32 NumTabs = 5;`.
   - Add `EquipGear` to `EBattleCampActionType`.
   - Add `static TArray<FName> BuildArmorySubOptions(int32 InRowIndex, const FCampaignState& InState, const TArray<FHeroCampaignSpec>& InHeroes, const TArray<FBattleGearSpec>& InGearCatalog);`.
   - Add trailing `const TArray<FBattleGearSpec>& InGearCatalog = {}` to `MoveRow`, `SelectRow`, `MoveSubOption`, `SelectSubOption`, `ClampSelection`, `Confirm`, and `GetSubOptionCount`.
   - In `GetRowCount`: `case EBattleCampTab::Armory: return FMath::Min(InState.Party.Num(), InHeroes.Num()) * 3;`.
   - In `GetSubOptionCount`: `case EBattleCampTab::Armory: return BuildArmorySubOptions(RowIndex, InState, InHeroes, InGearCatalog).Num();`.
   - In `Confirm`:
     - `case EBattleCampTab::Armory:`: decode `HeroIdx = SelectedRow / 3`, `Slot = static_cast<EBattleGearSlot>(SelectedRow % 3)`, look up `Options = BuildArmorySubOptions(...)`, validate `Options.IsValidIndex(SelectedSubIndex)`, `CandidateId = Options[SelectedSubIndex]`. If `CandidateId.IsNone()`, require `!InState.Party[HeroIdx].EquippedGear.RelicId.IsNone()`; validate `FBattleProgression::CanEquipGear(InState, InHeroes, InGearCatalog, HeroIdx, Slot, CandidateId)`. Return `EquipGear { HeroIdx, static_cast<int32>(Slot), CandidateId }`.
     - `case EBattleCampTab::PouchRest:`: pass `InGearCatalog` to `FBattleProgression::CanUseCampItem(...)`.

2. In `Source/AscendantGame/Private/UI/BattleCampWidget.cpp`:
   - Set `CardSize->SetWidthOverride(840.0f);` and update `TabKeys` to `{ TEXT("Camp_Tab_Party"), TEXT("Camp_Tab_Armory"), TEXT("Camp_Tab_Pouch"), TEXT("Camp_Tab_Encounters"), TEXT("Camp_Tab_SaveLoad") }`.
   - Call 6-arg `CampaignDef->BuildCoreSpecs(Heroes, Catalog, UnusedStartingInv, Encounters, GearCatalog, UnusedStartingArmory);`.
   - Replace `ComputeScaledStats` in `PartyChains` and `PouchRest` with `FBattleProgression::ComputeEffectiveStats(HeroSpec.BaseStats, HeroState.Level, HeroState.EquippedGear, GearCatalog)` and pass `GearCatalog` to `CanUseCampItem`.
   - Add `case EBattleCampTab::Armory:`:
     - Populate `Party.Num() * 3` rows using `Camp_ArmoryRow` (`"{0} — {1}"` with hero name + `Gear_Slot_Weapon`/`Gear_Slot_Armor`/`Gear_Slot_Relic`) and right badge = equipped gear's `DisplayName` or `Camp_GearEmpty`.
     - Populate `DisplaySubs` from `FBattleCampModel::BuildArmorySubOptions(SelectedRow, State, Heroes, GearCatalog)`:
       - `NAME_None` → label `Camp_GearUnequip`, enabled when `!HeroState.EquippedGear.RelicId.IsNone()`.
       - Owned gear → label `GearName`; if currently worn in this slot, badge `Camp_Equipped`, `bEnabled = true`; else if `GetAvailableGearCount(State, GearId, HeroIdx) <= 0`, badge `Camp_GearInUse`, `bEnabled = false`; else `bEnabled = true`.
     - Format `ComputedDetailText` for the focused candidate (`CandidateId`):
       - Line 1: candidate `Description` (or `Camp_GearUnequip`) joined with passive tags (`Passive_ElemWard` using `FBattleHudViewModel::ElementDisplayName`, `Passive_StatusImmune` using title-cased `StatusPlainName`, `Passive_SpiritSurge`, `Passive_SpellFocus`).
       - Line 2: live stat comparison via `Camp_ArmoryPreview` (`HP`, `MP`, `ATK`, `DEF`, `SPD` comparing current `CurStats` vs preview `CandStats` formatted `"Cur -> Cand (+Delta)"` / `"Cur -> Cand (-Delta)"` when changed, or `"Cur"` when unchanged).
   - In `case EBattleCampTab::Encounters:`: when `!State.ClearedEncounters.Contains(SelEnc.EncounterId)`, append each `GearId` in `SelEnc.FirstClearGearDrops` (resolved via `CampaignDef->FindGearDefinition`) to `DropParts`.

3. In `Source/AscendantGame/Private/UI/FieldHUDWidget.cpp` (`RefreshPartyStrip`):
   - Call 6-arg `BuildCoreSpecs` to obtain `GearCatalog` and compute `MaxHP`/`MaxMP` via `FBattleProgression::ComputeEffectiveStats(HeroSpecs[Idx].BaseStats, HeroState.Level, HeroState.EquippedGear, GearCatalog)`.

4. In `Source/AscendantGame/Private/UI/BattleResultsWidget.cpp` (`ShowCampaignVictory`):
   - Right after the `GrantedDrops` loop, append `Victory_GearDrop`:
```cpp
	for (const FName GearId : InSummary.GrantedGearIds)
	{
		if (!GearId.IsNone())
		{
			FText GearName = FText::FromName(GearId);
			if (InCampaignDef)
			{
				if (const UBattleGearDefinition* GearDef = InCampaignDef->FindGearDefinition(GearId))
				{
					if (!GearDef->DisplayName.IsEmpty())
					{
						GearName = GearDef->DisplayName;
					}
				}
			}
			Lines.Add(BattleText::Format(TEXT("Victory_GearDrop"), { GearName }).ToString());
		}
	}
```

5. In `Source/AscendantGame/Private/Game/BattlePlayerController.cpp` & `Private/Game/FieldPlayerController.cpp`:
   - Extend `ExtractCampaignCoreSpecs` / `ExtractFieldCampaignCoreSpecs` to output `TArray<FBattleGearSpec>& OutGearCatalog` via 6-arg `BuildCoreSpecs`, and pass `GearCatalog` into every `CampModel.MoveRow` / `SelectRow` / `MoveSubOption` / `SelectSubOption` / `ClampSelection` / `Confirm` call.
   - Add `case EBattleCampActionType::EquipGear:` in `ExecuteCampAction` on BOTH controllers:
```cpp
	case EBattleCampActionType::EquipGear:
	{
		const EBattleGearSlot TargetSlot = static_cast<EBattleGearSlot>(Action.SecondaryIndex);
		if (CampaignSub->EquipHeroGear(Action.PrimaryIndex, TargetSlot, Action.TargetId))
		{
			// On ABattlePlayerController: bCampStateMutatedWhileOpen = true;
			// On AFieldPlayerController:  SyncFieldHudAndHeroState();
			if (Action.TargetId.IsNone())
			{
				CampModel.SetStatusMessage(BattleText::Get(TEXT("Camp_UnequippedGear")));
			}
			else
			{
				const UBattleGearDefinition* GearDef = CampaignDef->FindGearDefinition(Action.TargetId);
				const FText GearName = (GearDef && !GearDef->DisplayName.IsEmpty())
					? GearDef->DisplayName
					: FText::FromName(Action.TargetId);
				CampModel.SetStatusMessage(BattleText::Format(TEXT("Camp_EquippedGear"), { GearName }));
			}
			RefreshCampModal();
			PlayUISound(EBattleSoundCue::MenuConfirm);
		}
		break;
	}
```

6. Update 4-tab index steps in existing tests to match the 5-tab layout (`PartyChains = 0`, `Armory = 1`, `PouchRest = 2`, `Encounters = 3`, `SaveLoad = 4`):
   - `Source/AscendantGame/Private/Tests/BattleCampAndCampaignLoopTests.cpp`:
     - Line ~159: assert `Camp.SwitchTab(1)` → `EBattleCampTab::Armory`, then `Camp.SwitchTab(1)` → `EBattleCampTab::PouchRest`.
     - Line ~442: loop `TabIdx < FBattleCampModel::NumTabs` (`5`).
     - Line ~595: `PC->SwitchCampTab(4); // SaveLoad`.
     - Line ~722: `OnTabClicked.Broadcast(2); // PouchRest`.
     - Line ~752: `OnTabClicked.Broadcast(4); // SaveLoad`.
     - Line ~842: `PC->SwitchCampTab(2); // PouchRest`.
     - Line ~860: `PC->SwitchCampTab(4); // SaveLoad`.
     - Line ~895: `OnTabClicked.Broadcast(4); // SaveLoad`.
   - `Source/AscendantGame/Private/Tests/FieldWorldAndTransitionTests.cpp`:
     - Lines ~412–415: call `PC->SwitchCampTab(1)` 4 times to reach `SaveLoad`.
     - Line ~900: `OnTabClicked.Broadcast(2); // PouchRest`.
     - Line ~933: `OnTabClicked.Broadcast(4); // SaveLoad`.
     - Line ~1126: `OnTabClicked.Broadcast(3); // Encounters`.

- [ ] **Step 4: Build and run Camp, Field, and GearAndArmory tests**

Run:
```bash
scripts/build.sh && \
scripts/test.sh Ascendant.Game.Battle.Camp && \
scripts/test.sh Ascendant.Game.Field && \
scripts/test.sh Ascendant.Game.Battle.GearAndArmory
```
Expected: All 3 suites PASS with `0` warnings.

- [ ] **Step 5: Commit Task 5**

```bash
git add Source/AscendantGame/Public/UI/BattleCampModel.h \
        Source/AscendantGame/Private/UI/BattleCampModel.cpp \
        Source/AscendantGame/Private/UI/BattleCampWidget.cpp \
        Source/AscendantGame/Private/UI/FieldHUDWidget.cpp \
        Source/AscendantGame/Private/UI/BattleResultsWidget.cpp \
        Source/AscendantGame/Private/Game/BattlePlayerController.cpp \
        Source/AscendantGame/Private/Game/FieldPlayerController.cpp \
        Source/AscendantGame/Private/Tests/BattleCampAndCampaignLoopTests.cpp \
        Source/AscendantGame/Private/Tests/FieldWorldAndTransitionTests.cpp \
        Source/AscendantGame/Private/Tests/BattleGearAndArmoryWorldTests.cpp
git commit -m "feat(ui): add 5-tab Camp Armory UI, live stat/passive delta preview, Victory gear drops, and world tests"
```

---

### Task 6: Seed 13 `DA_Gear_*` Assets & `DA_Campaign_Sanctum` Wiring, Content Validation & Docs

**Files:**
- Modify: `Content/Python/seed_battle_content.py`
- Modify: `Source/AscendantGame/Private/Tests/BattleContentTests.cpp`
- Modify: `README.md`
- Modify: `docs/playtest/battle-prototype-checklist.md`
- Create/Modify (Seeded LFS Assets):
  - `Content/Battle/Gear/DA_Gear_IronBroadblade.uasset`
  - `Content/Battle/Gear/DA_Gear_ZephyrFoil.uasset`
  - `Content/Battle/Gear/DA_Gear_QuarryMaul.uasset`
  - `Content/Battle/Gear/DA_Gear_WayfarerBrigandine.uasset`
  - `Content/Battle/Gear/DA_Gear_VanguardCrest.uasset`
  - `Content/Battle/Gear/DA_Gear_CinderwardTalisman.uasset`
  - `Content/Battle/Gear/DA_Gear_IronwillAnklet.uasset`
  - `Content/Battle/Gear/DA_Gear_StonewardHauberk.uasset`
  - `Content/Battle/Gear/DA_Gear_SunforgedBroadblade.uasset`
  - `Content/Battle/Gear/DA_Gear_AethergraceLance.uasset`
  - `Content/Battle/Gear/DA_Gear_StarweaverCharm.uasset`
  - `Content/Battle/Gear/DA_Gear_MonolithWarhammer.uasset`
  - `Content/Battle/Gear/DA_Gear_AstralAegisPlate.uasset`
  - `Content/Battle/Campaign/DA_Campaign_Sanctum.uasset`

**Interfaces:**
- Consumes: `UBattleGearDefinition`, `EBattleGearSlotType`, `UCampaignDefinition::AddGear`/`AddStartingGear`/`SetHeroStarterGear`/`SetEncounterFirstClearGear` (Task 3).
- Produces: 13 persisted `DA_Gear_*` assets + updated `DA_Campaign_Sanctum`, verified by `Ascendant.Game.Content` and `ArenaE2E`.

- [ ] **Step 1: Extend `Ascendant.Game.Content` in `Source/AscendantGame/Private/Tests/BattleContentTests.cpp` (RED)**

Add an `It(TEXT("loads all 13 Sanctum gear assets and validates geared Lv 1 to Lv 10 setups"), ...)` test checking:
- All 13 `/Game/Battle/Gear/DA_Gear_*` assets load, pass `IsDataValid`, and match their expected slot, `RestrictedHeroId`, flat bonuses, passives, and `bOverrideWeaponTint`/`WeaponTint`.
- `DA_Campaign_Sanctum->GearCatalog.Num() == 13`, `StartingArmory` contains `1× VanguardCrest`, heroes 0/1/2 start with `IronBroadblade`/`ZephyrFoil`/`QuarryMaul` + `WayfarerBrigandine` (keeping Lv 1 baseline stats `420/60`, `330/80`, `520/55`), and encounters 0/1/2 define their 2 first-clear gear drops each.
- Equipping upgraded endgame gear (`SunforgedBroadblade` + `AstralAegisPlate` + `CinderwardTalisman` on Rhen, `AethergraceLance` + `StonewardHauberk` + `StarweaverCharm` on Iselle, `MonolithWarhammer` + `WayfarerBrigandine` + `IronwillAnklet` on Brannoc) passes `FBattleSetupBuilder::BuildForCampaign` cleanly at Lv 1 and Lv 10.

- [ ] **Step 2: Run `Ascendant.Game.Content` to confirm RED failure (gear assets not seeded yet)**

Run: `scripts/build.sh && scripts/test.sh Ascendant.Game.Content`
Expected: FAIL because `/Game/Battle/Gear/DA_Gear_*` assets do not exist yet.

- [ ] **Step 3: Add `seed_gear` and `DA_Campaign_Sanctum` gear wiring to `Content/Python/seed_battle_content.py`**

Add `seed_gear(...)` helper:

```python
def seed_gear(
    asset_name: str,
    gear_id: str,
    display_name: str,
    description: str,
    slot: unreal.BattleGearSlotType,
    restricted_hero: str = "",
    bonuses: tuple[int, int, int, int, int] = (0, 0, 0, 0, 0),
    ward_element: unreal.BattleElementType = unreal.BattleElementType.NONE,
    immune_status: unreal.BattleStatusType = unreal.BattleStatusType.NONE,
    spirit_gain_bonus: float = 0.0,
    spell_power_bonus: float = 0.0,
    weapon_tint: tuple[float, float, float] | None = None,
) -> unreal.BattleGearDefinition:
    pkg = "/Game/Battle/Gear"
    gear = load_or_create_data_asset(pkg, asset_name, unreal.BattleGearDefinition)
    gear.set_editor_property("gear_id", unreal.Name(gear_id))
    gear.set_editor_property("display_name", unreal.Text(display_name))
    gear.set_editor_property("description", unreal.Text(description))
    gear.set_editor_property("slot", slot)
    gear.set_editor_property("restricted_hero_id", unreal.Name(restricted_hero) if restricted_hero else unreal.Name("None"))
    gear.set_editor_property("bonus_max_hp", bonuses[0])
    gear.set_editor_property("bonus_attack", bonuses[1])
    gear.set_editor_property("bonus_defense", bonuses[2])
    gear.set_editor_property("bonus_speed", bonuses[3])
    gear.set_editor_property("bonus_max_mp", bonuses[4])
    gear.set_editor_property("ward_element", ward_element)
    gear.set_editor_property("immune_status", immune_status)
    gear.set_editor_property("spirit_gain_bonus", spirit_gain_bonus)
    gear.set_editor_property("spell_power_bonus", spell_power_bonus)
    if weapon_tint is not None:
        gear.set_editor_property("b_override_weapon_tint", True)
        gear.set_editor_property("weapon_tint", unreal.LinearColor(r=weapon_tint[0], g=weapon_tint[1], b=weapon_tint[2], a=1.0))
    else:
        gear.set_editor_property("b_override_weapon_tint", False)
    save_asset_checked(gear, f"{pkg}/{asset_name}")
    return gear
```

Inside `main()`, seed all 13 `DA_Gear_*` assets matching spec §4.2 verbatim and wire `DA_Campaign_Sanctum`:

```python
    iron_broadblade = seed_gear(
        "DA_Gear_IronBroadblade", "IronBroadblade", "Iron Broadblade",
        "Balanced Sanctum vanguard steel issued to sworn bladebearers.",
        unreal.BattleGearSlotType.WEAPON, "Rhen",
    )
    zephyr_foil = seed_gear(
        "DA_Gear_ZephyrFoil", "ZephyrFoil", "Zephyr Foil",
        "Featherweight lance-blade tuned for swift gale thrusts.",
        unreal.BattleGearSlotType.WEAPON, "Iselle",
    )
    quarry_maul = seed_gear(
        "DA_Gear_QuarryMaul", "QuarryMaul", "Quarry Maul",
        "Stone-carved warhammer built to shatter wardened armor.",
        unreal.BattleGearSlotType.WEAPON, "Brannoc",
    )
    wayfarer_brigandine = seed_gear(
        "DA_Gear_WayfarerBrigandine", "WayfarerBrigandine", "Wayfarer Brigandine",
        "Riveted travel coat offering dependable protection across the Outer Steps.",
        unreal.BattleGearSlotType.ARMOR,
    )
    vanguard_crest = seed_gear(
        "DA_Gear_VanguardCrest", "VanguardCrest", "Vanguard Crest",
        "Sun-etched clasp that hastens footsteps and kindles Chain Strike Spirit.",
        unreal.BattleGearSlotType.RELIC, "", (0, 0, 0, 2, 0),
        spirit_gain_bonus=0.25,
    )
    cinderward_talisman = seed_gear(
        "DA_Gear_CinderwardTalisman", "CinderwardTalisman", "Cinderward Talisman",
        "Obsidian-rimmed charm that quenches Ember strikes and wards off Burn.",
        unreal.BattleGearSlotType.RELIC, "", (0, 0, 4, 0, 0),
        ward_element=unreal.BattleElementType.EMBER,
        immune_status=unreal.BattleStatusType.BURN,
    )
    ironwill_anklet = seed_gear(
        "DA_Gear_IronwillAnklet", "IronwillAnklet", "Ironwill Anklet",
        "Runed iron band that fortifies stance and prevents Sunder.",
        unreal.BattleGearSlotType.RELIC, "", (40, 0, 6, 0, 0),
        immune_status=unreal.BattleStatusType.SUNDER,
    )
    stoneward_hauberk = seed_gear(
        "DA_Gear_StonewardHauberk", "StonewardHauberk", "Stoneward Hauberk",
        "Layered basalt mail forged to blunt Stone impacts.",
        unreal.BattleGearSlotType.ARMOR, "", (50, 0, 8, 0, 0),
        ward_element=unreal.BattleElementType.STONE,
    )
    sunforged_broadblade = seed_gear(
        "DA_Gear_SunforgedBroadblade", "SunforgedBroadblade", "Sunforged Broadblade",
        "Solar-tempered greatsword that surges with golden heat on every beat.",
        unreal.BattleGearSlotType.WEAPON, "Rhen", (40, 14, 0, 0, 0),
        spirit_gain_bonus=0.10, weapon_tint=(1.00, 0.72, 0.22),
    )
    aethergrace_lance = seed_gear(
        "DA_Gear_AethergraceLance", "AethergraceLance", "Aethergrace Lance",
        "Crystalline wind-lance channeling swift strikes and deeper MP reserves.",
        unreal.BattleGearSlotType.WEAPON, "Iselle", (0, 11, 0, 3, 20),
        weapon_tint=(0.26, 0.96, 0.84),
    )
    starweaver_charm = seed_gear(
        "DA_Gear_StarweaverCharm", "StarweaverCharm", "Starweaver Charm",
        "Astral filament pendant that amplifies Ascended Spells and heals.",
        unreal.BattleGearSlotType.RELIC, "", (0, 0, 0, 0, 25),
        spell_power_bonus=0.25,
    )
    monolith_warhammer = seed_gear(
        "DA_Gear_MonolithWarhammer", "MonolithWarhammer", "Monolith Warhammer",
        "Colossal Sanctum pillar-maul gilded in ancient bronze.",
        unreal.BattleGearSlotType.WEAPON, "Brannoc", (60, 18, 6, 0, 0),
        weapon_tint=(0.96, 0.58, 0.18),
    )
    astral_aegis_plate = seed_gear(
        "DA_Gear_AstralAegisPlate", "AstralAegisPlate", "Astral Aegis Plate",
        "Starlit sanctuary armor tempering incoming Astral assaults.",
        unreal.BattleGearSlotType.ARMOR, "", (80, 0, 12, 0, 15),
        ward_element=unreal.BattleElementType.ASTRAL,
    )

    for gear in (
        iron_broadblade, zephyr_foil, quarry_maul, wayfarer_brigandine,
        vanguard_crest, cinderward_talisman, ironwill_anklet, stoneward_hauberk,
        sunforged_broadblade, aethergrace_lance, starweaver_charm,
        monolith_warhammer, astral_aegis_plate,
    ):
        campaign.add_gear(gear)

    campaign.add_starting_gear(vanguard_crest, 1)
    campaign.set_hero_starter_gear(0, iron_broadblade, wayfarer_brigandine, None)
    campaign.set_hero_starter_gear(1, zephyr_foil, wayfarer_brigandine, None)
    campaign.set_hero_starter_gear(2, quarry_maul, wayfarer_brigandine, None)
    campaign.set_encounter_first_clear_gear(0, [cinderward_talisman, ironwill_anklet])
    campaign.set_encounter_first_clear_gear(1, [sunforged_broadblade, aethergrace_lance])
    campaign.set_encounter_first_clear_gear(2, [monolith_warhammer, astral_aegis_plate])
```

- [ ] **Step 4: Run headless seeding twice, revert untouched binary churn, and update docs**

1. Run: `scripts/seed-content.sh && scripts/seed-content.sh`
   Expected: Both runs exit `0` and print `SEED OK`.
2. Inspect `git status --short` and revert timestamp-only binary churn on untouched assets (keeping ONLY the 13 new `Content/Battle/Gear/DA_Gear_*.uasset` files and `Content/Battle/Campaign/DA_Campaign_Sanctum.uasset`).
3. Update `README.md` with Slice 5A Equipment, Relics & Armory summary and add Section 17 (`17. Equipment, Relics & Armory (Slice 5A)`) to `docs/playtest/battle-prototype-checklist.md`.

- [ ] **Step 5: Run full verification suite**

Run:
```bash
scripts/build.sh && \
PYTHONDONTWRITEBYTECODE=1 python3 -m unittest Content/Python/test_arena_skeletal_builders.py && \
scripts/test.sh Ascendant.BattleCore && \
scripts/test.sh Ascendant.Game.Content && \
scripts/test.sh Ascendant.Game.Text && \
scripts/test.sh Ascendant.Game.Campaign && \
scripts/test.sh Ascendant.Game.Battle.Camp && \
scripts/test.sh Ascendant.Game.Battle.GearAndArmory && \
scripts/test.sh Ascendant.Game.Field && \
scripts/test.sh ArenaE2E && \
git lfs status
```
Expected: Every build, Python test (5/5), Automation Spec suite, and `ArenaE2E` PASSES with `0` warnings; all 13 new `DA_Gear_*.uasset` files and `DA_Campaign_Sanctum.uasset` are tracked in Git LFS.

- [ ] **Step 6: Commit Task 6**

```bash
git add Content/Python/seed_battle_content.py \
        Content/Battle/Gear/ \
        Content/Battle/Campaign/DA_Campaign_Sanctum.uasset \
        Source/AscendantGame/Private/Tests/BattleContentTests.cpp \
        README.md \
        docs/playtest/battle-prototype-checklist.md
git commit -m "feat(content): seed 13 Sanctum gear assets, wire DA_Campaign_Sanctum Armory, and update docs"
```
