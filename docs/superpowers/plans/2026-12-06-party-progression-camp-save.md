# Party Progression, Consumable Pouch, Camp Menu & Save/Load (Slice 3A) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Transform `Ascendant` into a persistent multi-encounter JRPG campaign loop with in-battle and camp Consumable Items (`Item` command + 32-item Pouch), Hero XP & Level-Ups (`Lv 1..10`), level-gated Chain Strike unlocks (`Lv 1 / Lv 2 / Lv 4`) + persistent Mastery Ranks (`Rank 1..4`), 3 escalating Sanctum encounters with item drops, a 4-tab Camp & Party modal, and 3-slot `USaveGame` Save/Load.

**Architecture:** All deterministic combat item rules (`UseItem`, `InitialHP`/`InitialSpirit`, `ReviveAlly` initiative reset) and campaign progression math (`FBattleProgression`: XP curve, stat scaling, Chain Strike unlocks, Mastery tracking, `1 HP` KO post-Victory revival, `32`-item pouch cap, Camp item use & Rest, save sanitization) live in `Core`-only `BattleCore` (`bUseUnity = false`). `AscendantGame` wraps those pure-C++ models in `UBattleItemDefinition` / `UCampaignDefinition` DataAssets, `UAscendantCampaignSubsystem` (`UGameInstanceSubsystem`) + 3-slot `UAscendantSaveGame`, a 4-command battle menu (`Attack / Defend / Item / Ascend`), `Revived` / `ItemUsed` audio/VFX/skeletal presentation, an upgraded `UBattleResultsWidget`, and a pure-C++ `FBattleCampModel` + 4-tab UMG `UBattleCampWidget`.

**Tech Stack:** Unreal Engine 5.8.4, C++20 (`BattleCore` strictly `Core`-only + `AscendantGame` UMG/Slate/`UGameInstanceSubsystem`/`USaveGame`), UE 5.8 Python headless asset seeder (`Content/Python/seed_battle_content.py`).

## Global Constraints

- **100% original IP:** Zero names, items, Chain Strikes, encounters, UI copy, or identifiers from *The Legend of Dragoon* or any existing game.
- **`BattleCore` purity:** `Source/BattleCore/` remains strictly `Core`-only (`PublicDependencyModuleNames = { "Core" }`, `bUseUnity = false`, `bWarningsAsErrors = true`) with zero `Engine` or `UObject` dependencies.
- **Zero Blueprint graphs & zero extra `.uproject` plugins:** No `ABP_*` or `WBP_*` Blueprint assets; no new plugins in `Ascendant.uproject`.
- **Compiler, GC & Coding Standard:** `bWarningsAsErrors = true` in all modules; Epic C++ Coding Standard (`F`/`U`/`A`/`E`/`b`/`In` prefixes, `TObjectPtr` on `UPROPERTY` object pointers, `UPROPERTY(Transient)` GC roots on dynamically loaded assets, zero `-Wshadow`, zero `UE_DEPRECATED` calls).
- **Headless Test Discipline:** `scripts/test.sh` runs `-nosound -nullrhi` with `bElevateLogWarningsToErrors = true` — zero log warnings, zero crashes, and NEVER place dots (`.`) inside `Describe(...)` or `It(...)` leaf strings.
- **Test & Save Isolation:** `ABattleDirector::bUseCampaignState` defaults to `false` on raw spawned directors (enabled by `AAscendantBattleGameMode` when `!bAutoPlay` and `!NoCampaign`) so standalone tests and `ArenaE2E.AutoPlay.FullBattle` stay isolated; automated `USaveGame` tests use an isolated test slot prefix and delete `.sav` files on teardown.
- **Repository Hygiene:** Keep `Intermediate/` and `Saved/` untracked; all `.uasset`/`.umap` files under `Content/` are tracked by Git LFS.

## File Structure

| Action | File | Responsibility |
|---|---|---|
| Modify | `Source/BattleCore/Public/BattleTypes.h` | Add `MaxPouchItems = 32`, `MaxHeroLevel = 10`, `EBattleItemEffect`, `FBattleItemSpec`, `FBattleInventorySlot`, `InitialHP`/`InitialSpirit`, `FBattleSetup::ItemCatalog`/`Inventory` |
| Modify | `Source/BattleCore/Public/BattleEvents.h` | Add `EBattleEventType::ItemUsed` and `EBattleEventType::Revived` |
| Modify | `Source/BattleCore/Private/BattleTurnTimeline.cpp` | Zero `Initiative` when `SetAlive(Index, false)` marks a combatant defeated so revived allies re-enter at `0` initiative |
| Modify | `Source/BattleCore/Private/BattleSetupValidator.cpp` | Validate `InitialHP`, `InitialSpirit`, `ItemCatalog`, and `Inventory` (`<= 32` total items) |
| Modify | `Source/BattleCore/Public/BattleSimulation.h` | Add `ECommandResult::InvalidItem`, `GetInventory()`, `GetItemCatalog()`, `FindItemSpec()`, `CanUseItemOnTarget()`, `HasAnyUsableItem()`, `UseItem()` |
| Modify | `Source/BattleCore/Private/BattleSimulation.cpp` | Apply `InitialHP`/`InitialSpirit` on `Start`, preserve `ItemCatalog`/`Inventory` across `UpdateAccessibility`, and implement `UseItem` + `ReviveAlly` |
| Create | `Source/BattleCore/Private/Tests/BattleConsumablesTests.cpp` | Unit spec `Ascendant.BattleCore.Consumables` |
| Create | `Source/BattleCore/Public/BattleProgression.h` | Pure-C++ `FBattleProgression`, `FCampaignState`, `FHeroProgressState`, `FHeroCampaignSpec`, `FEncounterCampaignSpec`, `FVictorySummary` |
| Create | `Source/BattleCore/Private/BattleProgression.cpp` | XP/Level curve `Lv 1..10`, stat scaling, `Lv 1/2/4` Chain Strike unlocks, Mastery rank math, post-Victory sync/drops, Camp items/Rest, save sanitization |
| Create | `Source/BattleCore/Private/Tests/BattleProgressionTests.cpp` | Unit spec `Ascendant.BattleCore.Progression` |
| Create | `Source/AscendantGame/Public/Data/BattleCampaignDefinitions.h` | `UBattleItemDefinition`, `FHeroChainUnlockDef`, `FHeroCampaignEntry`, `FCampaignItemStackDef`, `FCampaignEncounterEntry`, `UCampaignDefinition` |
| Create | `Source/AscendantGame/Private/Data/BattleCampaignDefinitions.cpp` | Core spec conversions, Python-callable setters, and `#if WITH_EDITOR` validation |
| Modify | `Source/AscendantGame/Public/Data/BattleSetupBuilder.h` | Add campaign-aware `BuildForCampaign` helper |
| Modify | `Source/AscendantGame/Private/Data/BattleSetupBuilder.cpp` | Build `FBattleSetup` overlaid with scaled stats, `InitialHP`/`InitialSpirit`, equipped chain, completions, `ItemCatalog`, and `Inventory` |
| Create | `Source/AscendantGame/Public/Campaign/AscendantSaveGame.h` | `UAscendantSaveGame` (`SaveVersion = 1`, serialized hero progress, inventory, cleared encounters, timestamp) |
| Create | `Source/AscendantGame/Public/Campaign/AscendantCampaignSubsystem.h` | `UAscendantCampaignSubsystem` (`UGameInstanceSubsystem`) + `FAscendantSaveSlotSummary` |
| Create | `Source/AscendantGame/Private/Campaign/AscendantCampaignSubsystem.cpp` | Live `FCampaignState` management, Victory recording, Camp actions, and 3-slot `SaveToSlot`/`LoadFromSlot`/`DeleteSlot` |
| Create | `Source/AscendantGame/Private/Tests/AscendantCampaignSubsystemTests.cpp` | Unit spec `Ascendant.Game.Campaign.Subsystem` |
| Modify | `Source/AscendantGame/Public/Battle/BattleEventPacing.h` | Add `ItemUsed = 0.55f` and `Revived = 0.70f` pacing durations |
| Modify | `Source/AscendantGame/Private/Battle/BattleEventPacing.cpp` | Return `ItemUsed` and `Revived` in `MinDuration` and zero them in `Instant()` |
| Modify | `Source/AscendantGame/Public/Battle/BattleFlow.h` | Add `EBattleCommand::Item` and `SubmitItemCommand(int32 InSlotIndex, int32 InTargetIndex)` |
| Modify | `Source/AscendantGame/Private/Battle/BattleFlow.cpp` | Route `SubmitItemCommand` into `Simulation.UseItem` and pace resulting events |
| Modify | `Source/AscendantGame/Public/Animation/BattleAnimPlanner.h` | Add `NotifyRevive()` |
| Modify | `Source/AscendantGame/Private/Animation/BattleAnimPlanner.cpp` | Transition `bDefeated` combatant out of `DefeatedClamp` back into `BaseLoop` (`Idle`) |
| Modify | `Source/AscendantGame/Public/Arena/BattleCombatantActor.h` | Add `PlayRevive()` and `IsDefeatedVisual() const` |
| Modify | `Source/AscendantGame/Private/Arena/BattleCombatantActor.cpp` | Restore upright scale/rotation and skeletal `Idle` pose on `PlayRevive()` |
| Modify | `Source/AscendantGame/Private/Audio/BattleAudioCuePlanner.cpp` | Emit `EBattleSoundCue::Heal` on `ItemUsed` / `Revived` |
| Modify | `Source/AscendantGame/Private/VFX/BattleVfxCuePlanner.cpp` | Emit `EBattleVfxCue::HealShimmer` on `ItemUsed` / `Revived` |
| Modify | `Source/AscendantGame/Public/Battle/BattleDirector.h` | Add `bUseCampaignState`, `SubmitItemCommand`, `GetLastVictorySummary()`, `HasCampaignVictorySummary()`, `LaunchCampaignEncounter(int32)`, `GetItemDisplayName(FName)` |
| Modify | `Source/AscendantGame/Private/Battle/BattleDirector.cpp` | Build from `UAscendantCampaignSubsystem` when `bUseCampaignState`, handle `ItemUsed`/`Revived`, record `FVictorySummary` on `Victory` |
| Modify | `Source/AscendantGame/Private/Game/AscendantBattleGameMode.cpp` | Enable `Director->bUseCampaignState = !Director->bAutoPlay && !NoCampaign` and select active campaign encounter |
| Modify | `Source/AscendantGame/Public/UI/BattleCommandMenuModel.h` | Add `ChooseItem` & `ChooseAllyTarget` steps, `FBattleCommandChoice::ItemSlotIndex`, item/ally row queries |
| Modify | `Source/AscendantGame/Private/UI/BattleCommandMenuModel.cpp` | Implement 4-command root (`Attack / Defend / Item / Ascend`), pouch item picker, ally eligibility filter, and `Back` navigation |
| Modify | `Source/AscendantGame/Public/UI/BattleCommandMenuWidget.h` | Accept optional item display-name resolver in `ShowModel` |
| Modify | `Source/AscendantGame/Private/UI/BattleCommandMenuWidget.cpp` | Render `ChooseItem` (`Name xQty`) and `ChooseAllyTarget` rows |
| Modify | `Source/AscendantGame/Private/UI/BattleHudViewModel.cpp` | Map `EBattleCommand::Item` -> `Cmd_Item` |
| Modify | `Source/AscendantGame/Private/UI/BattleText.cpp` | Add UI keys for `Item` menu, `REVIVED`, rich Victory summary, `Retreat to Camp`, and 4-tab Camp menu |
| Modify | `Content/Localization/StringTables/BattleUI.csv` | Add English copy matching every key in `BattleText.cpp` |
| Modify | `Source/AscendantGame/Private/Tests/BattleCommandMenuModelTests.cpp` | Update to 4-command layout and test `ChooseItem` -> `ChooseAllyTarget` & `PartyHealHP` |
| Create | `Source/AscendantGame/Private/Tests/BattleItemCommandAndPresentationTests.cpp` | World spec `Ascendant.Game.Battle.ItemsAndRevive` |
| Create | `Source/AscendantGame/Public/UI/BattleCampModel.h` | Pure-C++ `UObject`-free 4-tab `FBattleCampModel` (`PartyChains`, `PouchRest`, `Encounters`, `SaveLoad`) |
| Create | `Source/AscendantGame/Private/UI/BattleCampModel.cpp` | Tab switching, hero/chain selection & equip, camp item/rest dispatch, encounter launch, 3-slot save/load/new-campaign actions |
| Create | `Source/AscendantGame/Public/UI/BattleCampWidget.h` | C++-constructed 4-tab `UBattleCampWidget` |
| Create | `Source/AscendantGame/Private/UI/BattleCampWidget.cpp` | Render tab bar, detail panes, action rows, status banner, and mouse click bindings |
| Modify | `Source/AscendantGame/Public/UI/BattleResultsWidget.h` | Support multi-action buttons (`NextEncounter`, `OpenCamp`, `ReplayOrRetry`) and `FVictorySummary` lines |
| Modify | `Source/AscendantGame/Private/UI/BattleResultsWidget.cpp` | Render level-ups, unlocked chains, mastery rank-ups, item drops, and navigation cursor across result actions |
| Modify | `Source/AscendantGame/Public/UI/BattleOptionsModel.h` | Add `EBattleOptionRow::RetreatToCamp` (`NumRows = 10`) and `EBattleOptionsAction::RetreatToCamp` |
| Modify | `Source/AscendantGame/Private/UI/BattleOptionsModel.cpp` | Skip `RetreatToCamp` when `!bCanRetreatToCamp`; return `RetreatToCamp` on `Confirm()` |
| Modify | `Source/AscendantGame/Public/UI/BattleOptionsWidget.h` | Expand `NumOptionRows` to `10` |
| Modify | `Source/AscendantGame/Private/UI/BattleOptionsWidget.cpp` | Render `Options_RetreatToCamp` row |
| Modify | `Source/AscendantGame/Public/UI/BattleHUDWidget.h` | Host `UBattleCampWidget`, `ShowCamp`, `ShowCampaignResults`, and `Revived` popup |
| Modify | `Source/AscendantGame/Private/UI/BattleHUDWidget.cpp` | Construct `CampWidget`, spawn `REVIVED +HP` popup, and toggle modals cleanly |
| Modify | `Source/AscendantGame/Public/Game/BattlePlayerController.h` | Add `EActiveModal::Camp`, `CampModel`, and camp/results navigation handlers |
| Modify | `Source/AscendantGame/Private/Game/BattlePlayerController.cpp` | Route `SubmitItemCommand`, multi-button Results, `RetreatToCamp`, and 4-tab `Camp` input (`Navigate`, `Confirm`, `Back`, clicks) |
| Modify | `Source/AscendantGame/Private/Tests/BattleOptionsModelTests.cpp` | Update to 10-row layout and test `RetreatToCamp` enable/disable |
| Create | `Source/AscendantGame/Private/Tests/BattleCampAndCampaignLoopTests.cpp` | Specs `Ascendant.Game.UI.CampModel` and `Ascendant.Game.Battle.CampaignLoop` |
| Modify | `Content/Python/seed_battle_content.py` | Seed 5 `DA_Item_*`, 2 Lv 4 `DA_Chain_*`, 4 enemy variants, 2 new `DA_Encounter_*`, and `DA_Campaign_Sanctum` |
| Modify | `Source/AscendantGame/Private/Tests/BattleContentTests.cpp` | Validate all 5 items, 9 chains, 3 encounters, and `DA_Campaign_Sanctum` across `Lv 1..10` |
| Modify | `README.md` | Document Slice 3A campaign progression, consumables, Camp menu, and 3-slot Save/Load |
| Modify | `docs/playtest/battle-prototype-checklist.md` | Append §14 Party Progression, Consumable Pouch, Camp Menu & Save/Load |

---

### Task 1: `BattleCore` Consumable Items, `InitialHP`/`InitialSpirit` Carry-Over & `UseItem` Simulation

**Files:**
- Modify: `Source/BattleCore/Public/BattleTypes.h:5-123`
- Modify: `Source/BattleCore/Public/BattleEvents.h:6-66`
- Modify: `Source/BattleCore/Private/BattleTurnTimeline.cpp:17-24`
- Modify: `Source/BattleCore/Private/BattleSetupValidator.cpp:108-175`
- Modify: `Source/BattleCore/Public/BattleSimulation.h:22-117`
- Modify: `Source/BattleCore/Private/BattleSimulation.cpp:35-100, 223-246`
- Test: `Source/BattleCore/Private/Tests/BattleConsumablesTests.cpp`

**Interfaces:**
- Consumes: `BattleCore` `CoreMinimal.h` only (`Core`-only module, `bUseUnity = false`).
- Produces:
  - `BattleRules::MaxPouchItems = 32`, `BattleRules::MaxHeroLevel = 10`
  - `enum class EBattleItemEffect : uint8 { HealHP, RestoreSpirit, ReviveAlly, PartyHealHP }`
  - `struct FBattleItemSpec { FName Id; EBattleItemEffect Effect = EBattleItemEffect::HealHP; int32 Potency = 0; }`
  - `struct FBattleInventorySlot { FName ItemId; int32 Quantity = 0; }`
  - `FCombatantSetup::InitialHP = INDEX_NONE`, `FCombatantSetup::InitialSpirit = 0`
  - `FBattleSetup::ItemCatalog`, `FBattleSetup::Inventory`
  - `EBattleEventType::ItemUsed`, `EBattleEventType::Revived`
  - `ECommandResult::InvalidItem`
  - `FBattleSimulation::GetInventory() const`, `GetItemCatalog() const`, `FindItemSpec(FName InItemId) const`, `FindItemCatalogIndex(FName InItemId) const`, `CanUseItemOnTarget(int32 InSlotIndex, int32 InTargetIndex) const`, `HasAnyUsableItem() const`, `UseItem(int32 InSlotIndex, int32 InTargetIndex = INDEX_NONE)`

- [ ] **Step 1: Write the failing test `Source/BattleCore/Private/Tests/BattleConsumablesTests.cpp`**

Create `Source/BattleCore/Private/Tests/BattleConsumablesTests.cpp`:

```cpp
#include "BattleSimulation.h"
#include "BattleSetupValidator.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags BattleConsumableTestFlags =
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter;

	FCombatantSetup MakeTestHero(FName InId, int32 InMaxHP = 300, int32 InSpeed = 20)
	{
		FCombatantSetup Hero;
		Hero.Id = InId;
		Hero.Side = EBattleSide::Party;
		Hero.Stats = { InMaxHP, 40, 12, InSpeed };
		Hero.ChainStrike.Id = TEXT("BasicChain");
		Hero.ChainStrike.Beats = { { 0.60, 0.05, 0.12, 1.0f, 20 } };
		Hero.AscendedStrike.SweepPeriod = 1.2;
		Hero.AscendedStrike.Zones = { { 0.2f, 0.35f } };
		Hero.AscendedStrike.MaxPresses = 3;
		Hero.AscendedStrike.MoveMultiplier = 0.85f;
		return Hero;
	}

	FCombatantSetup MakeTestEnemy(FName InId, int32 InMaxHP = 500, int32 InSpeed = 5)
	{
		FCombatantSetup Enemy;
		Enemy.Id = InId;
		Enemy.Side = EBattleSide::Enemy;
		Enemy.Stats = { InMaxHP, 35, 10, InSpeed };
		Enemy.Behavior = { 1.0f, 0.0f, 0.0f, 0.0f };
		Enemy.XPReward = 50;
		return Enemy;
	}

	FBattleSetup MakePartyConsumableSetup()
	{
		FBattleSetup Setup;
		Setup.Settings.Seed = 11;
		Setup.Combatants.Add(MakeTestHero(TEXT("Rhen"), 300, 30));
		Setup.Combatants.Add(MakeTestHero(TEXT("Iselle"), 240, 25));
		Setup.Combatants.Add(MakeTestEnemy(TEXT("Sentinel"), 600, 4));
		Setup.ItemCatalog = {
			{ TEXT("SunleafTonic"), EBattleItemEffect::HealHP, 180 },
			{ TEXT("CinderDraught"), EBattleItemEffect::RestoreSpirit, 50 },
			{ TEXT("DawnsparkBalm"), EBattleItemEffect::ReviveAlly, 50 },
			{ TEXT("SanctumMist"), EBattleItemEffect::PartyHealHP, 160 }
		};
		Setup.Inventory = {
			{ TEXT("SunleafTonic"), 2 },
			{ TEXT("CinderDraught"), 1 },
			{ TEXT("DawnsparkBalm"), 1 },
			{ TEXT("SanctumMist"), 1 }
		};
		return Setup;
	}
}

BEGIN_DEFINE_SPEC(FBattleConsumablesSpec, "Ascendant.BattleCore.Consumables", BattleConsumableTestFlags)
END_DEFINE_SPEC(FBattleConsumablesSpec)

void FBattleConsumablesSpec::Define()
{
	It(TEXT("applies InitialHP and InitialSpirit carry-over and validates 32-item pouch limits"), [this]()
	{
		FBattleSetup Setup = MakePartyConsumableSetup();
		Setup.Combatants[0].InitialHP = 145;
		Setup.Combatants[0].InitialSpirit = 65;
		Setup.Combatants[1].InitialHP = INDEX_NONE;
		Setup.Combatants[1].InitialSpirit = 20;

		FBattleSimulation Sim;
		TestEqual(TEXT("Start succeeded"), Sim.Start(Setup), ECommandResult::Ok);
		TestEqual(TEXT("Hero 0 starts at carried-over 145 HP"), Sim.GetCombatant(0).HP, 145);
		TestEqual(TEXT("Hero 0 starts at carried-over 65 SP"), Sim.GetCombatant(0).Spirit, 65);
		TestEqual(TEXT("Hero 1 defaults to full 240 MaxHP"), Sim.GetCombatant(1).HP, 240);
		TestEqual(TEXT("Hero 1 starts at carried-over 20 SP"), Sim.GetCombatant(1).Spirit, 20);

		FBattleSetup OverflowSetup = Setup;
		OverflowSetup.Inventory[0].Quantity = 30;
		TArray<FString> Errors;
		TestFalse(TEXT("33 pouch items rejected"), FBattleSetupValidator::Validate(OverflowSetup, Errors));

		FBattleSetup BadHPSetup = Setup;
		BadHPSetup.Combatants[0].InitialHP = 0;
		TestFalse(TEXT("zero InitialHP rejected on battle start"), FBattleSetupValidator::Validate(BadHPSetup, Errors));
	});

	It(TEXT("executes HealHP RestoreSpirit and PartyHealHP while rejecting wasted or invalid targets without consuming stock"), [this]()
	{
		FBattleSetup Setup = MakePartyConsumableSetup();
		Setup.Combatants[0].InitialHP = 100;
		Setup.Combatants[0].InitialSpirit = 60;
		Setup.Combatants[1].InitialHP = 240;

		FBattleSimulation Sim;
		TestEqual(TEXT("Start succeeded"), Sim.Start(Setup), ECommandResult::Ok);
		Sim.ConsumeEvents();

		TestEqual(TEXT("HealHP rejects full-HP ally"), Sim.UseItem(0, 1), ECommandResult::InvalidTarget);
		TestEqual(TEXT("HealHP rejects enemy target"), Sim.UseItem(0, 2), ECommandResult::InvalidTarget);
		TestEqual(TEXT("Out-of-range slot returns InvalidItem"), Sim.UseItem(9, 0), ECommandResult::InvalidItem);
		TestEqual(TEXT("SunleafTonic stock unchanged at 2"), Sim.GetInventory()[0].Quantity, 2);

		TestEqual(TEXT("HealHP succeeds on injured Rhen"), Sim.UseItem(0, 0), ECommandResult::Ok);
		TestEqual(TEXT("Rhen healed to 280 HP"), Sim.GetCombatant(0).HP, 280);
		TestEqual(TEXT("SunleafTonic stock decremented to 1"), Sim.GetInventory()[0].Quantity, 1);
		const TArray<FBattleEvent> HealEvents = Sim.ConsumeEvents();
		TestTrue(TEXT("emitted ItemUsed"), HealEvents.ContainsByPredicate([](const FBattleEvent& E) { return E.Type == EBattleEventType::ItemUsed && E.Index == 0; }));
		TestTrue(TEXT("emitted Healed 180"), HealEvents.ContainsByPredicate([](const FBattleEvent& E) { return E.Type == EBattleEventType::Healed && E.Target == 0 && E.Amount == 180; }));
		TestEqual(TEXT("Turn advanced to Iselle"), Sim.GetActiveCombatant(), 1);

		TestEqual(TEXT("RestoreSpirit succeeds on Rhen"), Sim.UseItem(1, 0), ECommandResult::Ok);
		TestEqual(TEXT("Rhen Spirit clamped to 100"), Sim.GetCombatant(0).Spirit, 100);
		TestEqual(TEXT("Depleted CinderDraught slot pruned from inventory"), Sim.GetInventory().Num(), 3);
		Sim.ConsumeEvents();

		TestEqual(TEXT("PartyHealHP heals injured Rhen to full 300"), Sim.UseItem(2, INDEX_NONE), ECommandResult::Ok);
		TestEqual(TEXT("Rhen reached 300 MaxHP"), Sim.GetCombatant(0).HP, 300);
	});

	It(TEXT("revives a fallen ally with DawnsparkBalm at 50 percent MaxHP and restores turn timeline eligibility at zero initiative"), [this]()
	{
		FBattleSetup KoSetup = MakePartyConsumableSetup();
		KoSetup.Settings.Seed = 3;
		KoSetup.Combatants[0] = MakeTestHero(TEXT("Rhen"), 400, 12);
		KoSetup.Combatants[1] = MakeTestHero(TEXT("Iselle"), 20, 40);
		KoSetup.Combatants[2] = MakeTestEnemy(TEXT("Executioner"), 600, 35);
		KoSetup.Combatants[2].Stats.Attack = 200;

		FBattleSimulation KoSim;
		TestEqual(TEXT("KoSim started"), KoSim.Start(KoSetup), ECommandResult::Ok);
		KoSim.ConsumeEvents();

		TestEqual(TEXT("ReviveAlly rejects living ally"), KoSim.UseItem(2, 1), ECommandResult::InvalidTarget);

		for (int32 Guard = 0; Guard < 8 && KoSim.GetCombatant(0).IsAlive() && KoSim.GetCombatant(1).IsAlive(); ++Guard)
		{
			KoSim.Defend();
			KoSim.ConsumeEvents();
		}
		const int32 FallenIdx = !KoSim.GetCombatant(0).IsAlive() ? 0 : (!KoSim.GetCombatant(1).IsAlive() ? 1 : INDEX_NONE);
		if (!TestTrue(TEXT("One hero was KO'd"), FallenIdx != INDEX_NONE))
		{
			return;
		}
		TestFalse(TEXT("Fallen hero excluded from turn preview while KO'd"), KoSim.PreviewTurnOrder(8).Contains(FallenIdx));

		TestEqual(TEXT("DawnsparkBalm revives fallen ally"), KoSim.UseItem(2, FallenIdx), ECommandResult::Ok);
		const int32 ExpectedReviveHP = FMath::Max(1, FMath::RoundToInt(static_cast<float>(KoSim.GetCombatant(FallenIdx).Setup.Stats.MaxHP) * 0.50f));
		const TArray<FBattleEvent> ReviveEvents = KoSim.ConsumeEvents();
		TestTrue(
			TEXT("Emitted Revived event with 50 percent MaxHP"),
			ReviveEvents.ContainsByPredicate([FallenIdx, ExpectedReviveHP](const FBattleEvent& E)
			{
				return E.Type == EBattleEventType::Revived && E.Target == FallenIdx && E.Amount == ExpectedReviveHP;
			}));
		if (KoSim.GetCombatant(FallenIdx).IsAlive())
		{
			TestTrue(TEXT("Revived hero rejoins turn order preview"), KoSim.PreviewTurnOrder(8).Contains(FallenIdx));
		}
	});
}

#endif
```

- [ ] **Step 2: Run build to verify RED**

Run: `scripts/build.sh`
Expected: FAIL because `EBattleItemEffect`, `ItemCatalog`, `Inventory`, `InitialHP`, `InitialSpirit`, `UseItem`, `ItemUsed`, and `Revived` do not exist yet.

- [ ] **Step 3: Implement `BattleTypes.h`, `BattleEvents.h`, `BattleTurnTimeline.cpp`, `BattleSetupValidator.cpp`, and `BattleSimulation.h/.cpp`**

1. In `Source/BattleCore/Public/BattleTypes.h`:
   - Add `inline constexpr int32 MaxPouchItems = 32;` and `inline constexpr int32 MaxHeroLevel = 10;` to `namespace BattleRules`.
   - Define `EBattleItemEffect`, `FBattleItemSpec`, and `FBattleInventorySlot`:
     ```cpp
     enum class EBattleItemEffect : uint8
     {
     	HealHP,
     	RestoreSpirit,
     	ReviveAlly,
     	PartyHealHP
     };

     struct FBattleItemSpec
     {
     	FName Id;
     	EBattleItemEffect Effect = EBattleItemEffect::HealHP;
     	int32 Potency = 0;
     };

     struct FBattleInventorySlot
     {
     	FName ItemId;
     	int32 Quantity = 0;
     };
     ```
   - Add `int32 InitialHP = INDEX_NONE;` and `int32 InitialSpirit = 0;` to `FCombatantSetup`.
   - Add `TArray<FBattleItemSpec> ItemCatalog;` and `TArray<FBattleInventorySlot> Inventory;` to `FBattleSetup`.

2. In `Source/BattleCore/Public/BattleEvents.h`:
   - Add `ItemUsed` and `Revived` to `enum class EBattleEventType : uint8` and document their field usage in the header comment.

3. In `Source/BattleCore/Private/BattleTurnTimeline.cpp`:
   - Reset `Entries[Index].Initiative = 0;` whenever `!bAlive` inside `SetAlive(int32 Index, bool bAlive)`.

4. In `Source/BattleCore/Private/BattleSetupValidator.cpp`:
   - Validate party `InitialHP` (`INDEX_NONE` or `1..Stats.MaxHP`) and `InitialSpirit` (`0..BattleRules::MaxSpirit`).
   - Validate `Setup.ItemCatalog` (non-`None` unique `Id`, `Potency > 0`, `ReviveAlly` `Potency <= 100`) and `Setup.Inventory` (each `ItemId` exists in `ItemCatalog`, `Quantity > 0`, and total quantity across all slots `<= BattleRules::MaxPouchItems`).

5. In `Source/BattleCore/Public/BattleSimulation.h` and `Source/BattleCore/Private/BattleSimulation.cpp`:
   - Add `InvalidItem` to `ECommandResult`.
   - Add `ItemCatalog` and `Inventory` members on `FBattleSimulation`; apply `InitialHP`/`InitialSpirit` in `Start(...)`; preserve `ItemCatalog`/`Inventory` in `UpdateAccessibility(...)`.
   - Implement `GetInventory()`, `GetItemCatalog()`, `FindItemSpec(FName)`, `FindItemCatalogIndex(FName)`, `CanUseItemOnTarget(int32, int32)`, `HasAnyUsableItem()`, and `UseItem(int32, int32)`:
     ```cpp
     ECommandResult FBattleSimulation::UseItem(int32 InSlotIndex, int32 InTargetIndex)
     {
     	if (Phase != EBattlePhase::AwaitingCommand)
     	{
     		return ECommandResult::WrongPhase;
     	}
     	if (!Inventory.IsValidIndex(InSlotIndex) || Inventory[InSlotIndex].Quantity <= 0)
     	{
     		return ECommandResult::InvalidItem;
     	}
     	const int32 CatalogIdx = FindItemCatalogIndex(Inventory[InSlotIndex].ItemId);
     	if (CatalogIdx == INDEX_NONE)
     	{
     		return ECommandResult::InvalidItem;
     	}
     	if (!CanUseItemOnTarget(InSlotIndex, InTargetIndex))
     	{
     		return ECommandResult::InvalidTarget;
     	}

     	const FBattleItemSpec Spec = ItemCatalog[CatalogIdx];
     	--Inventory[InSlotIndex].Quantity;
     	if (Inventory[InSlotIndex].Quantity <= 0)
     	{
     		Inventory.RemoveAt(InSlotIndex);
     	}

     	const int32 EventTarget = (Spec.Effect == EBattleItemEffect::PartyHealHP) ? INDEX_NONE : InTargetIndex;
     	FBattleEvent& UsedEvent = Emit(EBattleEventType::ItemUsed, Active, EventTarget);
     	UsedEvent.Index = CatalogIdx;

     	switch (Spec.Effect)
     	{
     	case EBattleItemEffect::HealHP:
     	{
     		FCombatantState& TargetState = Combatants[InTargetIndex];
     		const int32 Restored = FMath::Min(Spec.Potency, TargetState.Setup.Stats.MaxHP - TargetState.HP);
     		TargetState.HP += Restored;
     		if (Restored > 0)
     		{
     			Emit(EBattleEventType::Healed, Active, InTargetIndex, Restored);
     		}
     		break;
     	}
     	case EBattleItemEffect::RestoreSpirit:
     		AddSpirit(InTargetIndex, Spec.Potency);
     		break;
     	case EBattleItemEffect::ReviveAlly:
     	{
     		FCombatantState& TargetState = Combatants[InTargetIndex];
     		const int32 Restored = FMath::Clamp(
     			FMath::RoundToInt(static_cast<float>(TargetState.Setup.Stats.MaxHP) * (static_cast<float>(Spec.Potency) / 100.0f)),
     			1,
     			TargetState.Setup.Stats.MaxHP);
     		TargetState.HP = Restored;
     		TargetState.bDefending = false;
     		Timeline.SetAlive(InTargetIndex, true);
     		Emit(EBattleEventType::Revived, Active, InTargetIndex, Restored);
     		break;
     	}
     	case EBattleItemEffect::PartyHealHP:
     		for (int32 Idx = 0; Idx < Combatants.Num(); ++Idx)
     		{
     			FCombatantState& Ally = Combatants[Idx];
     			if (Ally.Setup.Side == EBattleSide::Party && Ally.IsAlive() && Ally.HP < Ally.Setup.Stats.MaxHP)
     			{
     				const int32 Restored = FMath::Min(Spec.Potency, Ally.Setup.Stats.MaxHP - Ally.HP);
     				Ally.HP += Restored;
     				if (Restored > 0)
     				{
     					Emit(EBattleEventType::Healed, Active, Idx, Restored);
     				}
     			}
     		}
     		break;
     	}

     	EndPartyTurn(true);
     	return ECommandResult::Ok;
     }
     ```

- [ ] **Step 4: Build and run tests to verify GREEN**

Run:
```bash
scripts/build.sh
scripts/test.sh Ascendant.BattleCore
```
Expected: Build succeeds with 0 warnings; all `Ascendant.BattleCore.*` specs (including `Consumables`) PASS with 0 warnings.

- [ ] **Step 5: Commit**

```bash
git add Source/BattleCore/Public/BattleTypes.h \
        Source/BattleCore/Public/BattleEvents.h \
        Source/BattleCore/Private/BattleTurnTimeline.cpp \
        Source/BattleCore/Private/BattleSetupValidator.cpp \
        Source/BattleCore/Public/BattleSimulation.h \
        Source/BattleCore/Private/BattleSimulation.cpp \
        Source/BattleCore/Private/Tests/BattleConsumablesTests.cpp
git commit -m "feat(battle-core): add consumable pouch UseItem revive and InitialHP/Spirit carry-over"
```

---

### Task 2: Pure-C++ `FBattleProgression` Campaign Engine (`BattleCore`)

**Files:**
- Create: `Source/BattleCore/Public/BattleProgression.h`
- Create: `Source/BattleCore/Private/BattleProgression.cpp`
- Test: `Source/BattleCore/Private/Tests/BattleProgressionTests.cpp`

**Interfaces:**
- Consumes: `BattleTypes.h`, `BattleSimulation.h`, `BattleMastery.h` (`Core`-only).
- Produces:
  - `struct FChainUnlockEntry`, `struct FHeroCampaignSpec`, `struct FEncounterDropSpec`, `struct FEncounterCampaignSpec`
  - `struct FHeroProgressState`, `struct FCampaignState`
  - `struct FHeroVictoryDelta`, `struct FGrantedItemDrop`, `struct FVictorySummary`
  - `class BATTLECORE_API FBattleProgression` (`XPForLevel`, `LevelForXP`, `ComputeScaledStats`, `GetMasteryRank`, `NextMasteryThreshold`, `MakeInitialState`, `TotalPouchCount`, `AddItemsToPouch`, `IsChainUnlocked`, `EquipChainStrike`, `IsEncounterUnlocked`, `ApplyBattleVictory`, `CanUseCampItem`, `UseCampItem`, `RestAtCamp`, `SanitizeLoadedState`)

- [ ] **Step 1: Write the failing test `Source/BattleCore/Private/Tests/BattleProgressionTests.cpp`**

Create `Source/BattleCore/Private/Tests/BattleProgressionTests.cpp`:

```cpp
#include "BattleProgression.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags BattleProgressionTestFlags =
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter;

	TArray<FHeroCampaignSpec> MakeTestHeroSpecs()
	{
		FHeroCampaignSpec Rhen;
		Rhen.HeroId = TEXT("Rhen");
		Rhen.BaseStats = { 420, 46, 18, 11 };
		Rhen.Chains = {
			{ TEXT("EmberRush"), 1 },
			{ TEXT("TwinFang"), 2 },
			{ TEXT("SkyfallEdge"), 4 }
		};

		FHeroCampaignSpec Iselle;
		Iselle.HeroId = TEXT("Iselle");
		Iselle.BaseStats = { 330, 38, 12, 15 };
		Iselle.Chains = {
			{ TEXT("NeedleDance"), 1 },
			{ TEXT("GaleThread"), 2 },
			{ TEXT("AetherSpiral"), 4 }
		};
		return { Rhen, Iselle };
	}

	TArray<FBattleItemSpec> MakeTestCatalog()
	{
		return {
			{ TEXT("SunleafTonic"), EBattleItemEffect::HealHP, 180 },
			{ TEXT("CinderDraught"), EBattleItemEffect::RestoreSpirit, 50 },
			{ TEXT("DawnsparkBalm"), EBattleItemEffect::ReviveAlly, 50 },
			{ TEXT("SanctumMist"), EBattleItemEffect::PartyHealHP, 160 }
		};
	}
}

BEGIN_DEFINE_SPEC(FBattleProgressionSpec, "Ascendant.BattleCore.Progression", BattleProgressionTestFlags)
END_DEFINE_SPEC(FBattleProgressionSpec)

void FBattleProgressionSpec::Define()
{
	It(TEXT("computes XP levels scaled stats chain unlocks and equips unlocked Chain Strikes"), [this]()
	{
		TestEqual(TEXT("0 XP is Lv 1"), FBattleProgression::LevelForXP(0), 1);
		TestEqual(TEXT("149 XP is Lv 1"), FBattleProgression::LevelForXP(149), 1);
		TestEqual(TEXT("150 XP is Lv 2"), FBattleProgression::LevelForXP(150), 2);
		TestEqual(TEXT("650 XP is Lv 4"), FBattleProgression::LevelForXP(650), 4);
		TestEqual(TEXT("99999 XP caps at Lv 10"), FBattleProgression::LevelForXP(99999), BattleRules::MaxHeroLevel);

		const FCombatantStats Base = { 420, 46, 18, 11 };
		const FCombatantStats Lv1 = FBattleProgression::ComputeScaledStats(Base, 1);
		const FCombatantStats Lv2 = FBattleProgression::ComputeScaledStats(Base, 2);
		const FCombatantStats Lv3 = FBattleProgression::ComputeScaledStats(Base, 3);
		TestEqual(TEXT("Lv 1 preserves base MaxHP"), Lv1.MaxHP, 420);
		TestEqual(TEXT("Lv 2 scales MaxHP by +8 percent"), Lv2.MaxHP, FMath::RoundToInt(420.0f * 1.08f));
		TestEqual(TEXT("Lv 2 keeps odd-delta Speed"), Lv2.Speed, 11);
		TestEqual(TEXT("Lv 3 adds +1 Speed"), Lv3.Speed, 12);

		const TArray<FHeroCampaignSpec> Specs = MakeTestHeroSpecs();
		FCampaignState State = FBattleProgression::MakeInitialState(Specs, { { TEXT("SunleafTonic"), 4 } });

		TestEqual(TEXT("Party has 2 heroes"), State.Party.Num(), 2);
		TestEqual(TEXT("Rhen starts equipped with EmberRush"), State.Party[0].EquippedChainId, FName(TEXT("EmberRush")));
		TestFalse(TEXT("Cannot equip Lv 2 TwinFang at Lv 1"), FBattleProgression::EquipChainStrike(State, Specs, 0, TEXT("TwinFang")));

		State.Party[0].Level = 2;
		TestTrue(TEXT("Can equip TwinFang at Lv 2"), FBattleProgression::EquipChainStrike(State, Specs, 0, TEXT("TwinFang")));
		TestEqual(TEXT("EquippedChainId updated to TwinFang"), State.Party[0].EquippedChainId, FName(TEXT("TwinFang")));
	});

	It(TEXT("applies Victory XP level-ups 1-HP KO revival Mastery rank-ups and 32-item pouch cap"), [this]()
	{
		const TArray<FHeroCampaignSpec> Specs = MakeTestHeroSpecs();
		FCampaignState State = FBattleProgression::MakeInitialState(Specs, { { TEXT("SunleafTonic"), 30 } });
		State.Party[0].ChainCompletions.Add(TEXT("EmberRush"), 9);

		FBattleSetup Setup;
		Setup.Settings.Seed = 5;
		Setup.Settings.bAutoStrike = true;
		Setup.ItemCatalog = MakeTestCatalog();
		Setup.Inventory = State.Inventory;

		FCombatantSetup RhenSetup;
		RhenSetup.Id = TEXT("Rhen");
		RhenSetup.Side = EBattleSide::Party;
		RhenSetup.Stats = Specs[0].BaseStats;
		RhenSetup.ChainStrike.Id = TEXT("EmberRush");
		RhenSetup.ChainStrike.Beats = { { 0.50, 0.05, 0.12, 5.0f, 35 } };
		RhenSetup.ChainStrikeCompletions = 9;
		RhenSetup.AscendedStrike.Zones = { { 0.2f, 0.4f } };

		FCombatantSetup IselleSetup = RhenSetup;
		IselleSetup.Id = TEXT("Iselle");
		IselleSetup.Stats = Specs[1].BaseStats;
		IselleSetup.InitialHP = 1;
		IselleSetup.ChainStrike.Id = TEXT("NeedleDance");
		IselleSetup.ChainStrikeCompletions = 0;

		FCombatantSetup EnemySetup;
		EnemySetup.Id = TEXT("Warden");
		EnemySetup.Side = EBattleSide::Enemy;
		EnemySetup.Stats = { 120, 60, 5, 50 };
		EnemySetup.Behavior = { 1.0f, 0.0f, 0.0f, 0.0f };
		EnemySetup.XPReward = 200;

		Setup.Combatants = { RhenSetup, IselleSetup, EnemySetup };

		FBattleSimulation Sim;
		TestEqual(TEXT("Sim started"), Sim.Start(Setup), ECommandResult::Ok);
		Sim.ConsumeEvents();

		TestEqual(TEXT("Rhen attacks Warden"), Sim.Attack(2), ECommandResult::Ok);
		Sim.AdvanceTime(2.0);
		Sim.ConsumeEvents();
		TestEqual(TEXT("Battle reached Victory"), Sim.GetPhase(), EBattlePhase::Victory);

		const TArray<FEncounterDropSpec> Drops = {
			{ TEXT("SunleafTonic"), 2 },
			{ TEXT("CinderDraught"), 3 }
		};
		FVictorySummary Summary;
		FBattleProgression::ApplyBattleVictory(State, Specs, Sim, 200, Drops, TEXT("OuterSteps"), Summary);

		TestEqual(TEXT("Summary records 200 XP"), Summary.EarnedXP, 200);
		TestTrue(TEXT("OuterSteps marked cleared"), State.ClearedEncounters.Contains(TEXT("OuterSteps")));
		TestEqual(TEXT("Rhen leveled to Lv 2"), State.Party[0].Level, 2);
		TestEqual(TEXT("Iselle leveled to Lv 2"), State.Party[1].Level, 2);
		TestEqual(TEXT("Rhen EmberRush completions persisted at 10"), State.Party[0].ChainCompletions[TEXT("EmberRush")], 10);
		TestEqual(TEXT("Mastery rank for 10 completions is 2"), FBattleProgression::GetMasteryRank(10), 2);
		TestTrue(TEXT("Summary captured TwinFang unlock"), Summary.HeroDeltas[0].UnlockedChains.Contains(TEXT("TwinFang")));
		TestTrue(TEXT("Iselle has positive post-Victory HP"), State.Party[1].CurrentHP >= 1);
		TestEqual(TEXT("Total pouch clamped at 32 items"), FBattleProgression::TotalPouchCount(State.Inventory), 32);
		TestEqual(TEXT("3 items reported as overflow"), Summary.OverflowItemCount, 3);
	});

	It(TEXT("handles Camp healing Rest encounter unlock gating and corrupted save sanitization"), [this]()
	{
		const TArray<FHeroCampaignSpec> Specs = MakeTestHeroSpecs();
		const TArray<FBattleItemSpec> Catalog = MakeTestCatalog();
		FCampaignState State = FBattleProgression::MakeInitialState(
			Specs,
			{ { TEXT("SunleafTonic"), 1 }, { TEXT("CinderDraught"), 1 }, { TEXT("SanctumMist"), 1 } });

		State.Party[0].CurrentHP = 100;
		State.Party[1].CurrentHP = 330;

		TestFalse(TEXT("RestoreSpirit disallowed in Camp"), FBattleProgression::UseCampItem(State, Specs, Catalog, 1, 0));
		TestFalse(TEXT("HealHP disallowed on full-HP Iselle"), FBattleProgression::UseCampItem(State, Specs, Catalog, 0, 1));
		TestTrue(TEXT("HealHP succeeds on injured Rhen"), FBattleProgression::UseCampItem(State, Specs, Catalog, 0, 0));
		TestEqual(TEXT("Rhen healed from 100 to 280 in Camp"), State.Party[0].CurrentHP, 280);

		FBattleProgression::RestAtCamp(State, Specs);
		TestEqual(TEXT("Camp Rest restores Rhen to 420"), State.Party[0].CurrentHP, 420);

		TArray<FEncounterCampaignSpec> Encounters = {
			{ TEXT("OuterSteps"), 1, {} },
			{ TEXT("ColonnadeWardens"), 2, {} }
		};
		TestTrue(TEXT("Encounter 0 unlocked initially"), FBattleProgression::IsEncounterUnlocked(State, Encounters, 0));
		TestFalse(TEXT("Encounter 1 locked before OuterSteps clear"), FBattleProgression::IsEncounterUnlocked(State, Encounters, 1));
		State.ClearedEncounters.Add(TEXT("OuterSteps"));
		TestTrue(TEXT("Encounter 1 unlocked after OuterSteps clear"), FBattleProgression::IsEncounterUnlocked(State, Encounters, 1));

		State.Party[0].Level = 99;
		State.Party[0].XP = -50;
		State.Party[0].CurrentHP = 99999;
		State.Party[0].EquippedChainId = TEXT("BogusChain");
		State.Inventory = { { TEXT("SunleafTonic"), 50 }, { TEXT("UnknownItem"), 5 } };
		FBattleProgression::SanitizeLoadedState(State, Specs, Catalog, Encounters);

		TestEqual(TEXT("Sanitized XP non-negative"), State.Party[0].XP, 0);
		TestEqual(TEXT("Sanitized Level matches XP (Lv 1)"), State.Party[0].Level, 1);
		TestEqual(TEXT("Sanitized CurrentHP clamped to Lv 1 MaxHP"), State.Party[0].CurrentHP, 420);
		TestEqual(TEXT("Sanitized EquippedChainId falls back to EmberRush"), State.Party[0].EquippedChainId, FName(TEXT("EmberRush")));
		TestEqual(TEXT("Sanitized pouch pruned unknown item and clamped to 32"), FBattleProgression::TotalPouchCount(State.Inventory), 32);
	});
}

#endif
```

- [ ] **Step 2: Run build to verify RED**

Run: `scripts/build.sh`
Expected: FAIL with `'BattleProgression.h' file not found`.

- [ ] **Step 3: Implement `Source/BattleCore/Public/BattleProgression.h` and `Source/BattleCore/Private/BattleProgression.cpp`**

Create `Source/BattleCore/Public/BattleProgression.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "BattleTypes.h"
#include "BattleSimulation.h"

struct FChainUnlockEntry
{
	FName ChainId;
	int32 UnlockLevel = 1;
};

struct FHeroCampaignSpec
{
	FName HeroId;
	FCombatantStats BaseStats;
	TArray<FChainUnlockEntry> Chains;
};

struct FEncounterDropSpec
{
	FName ItemId;
	int32 Quantity = 1;
};

struct FEncounterCampaignSpec
{
	FName EncounterId;
	int32 RecommendedLevel = 1;
	TArray<FEncounterDropSpec> GuaranteedDrops;
};

struct FHeroProgressState
{
	FName HeroId;
	int32 Level = 1;
	int32 XP = 0;
	int32 CurrentHP = 1;
	int32 CurrentSpirit = 0;
	FName EquippedChainId;
	TMap<FName, int32> ChainCompletions;
};

struct FCampaignState
{
	TArray<FHeroProgressState> Party;
	TArray<FBattleInventorySlot> Inventory;
	TSet<FName> ClearedEncounters;
	int32 ActiveEncounterIndex = 0;
};

struct FHeroVictoryDelta
{
	FName HeroId;
	int32 OldLevel = 1;
	int32 NewLevel = 1;
	FCombatantStats OldStats;
	FCombatantStats NewStats;
	FName UsedChainId;
	int32 OldMasteryRank = 1;
	int32 NewMasteryRank = 1;
	TArray<FName> UnlockedChains;
	bool bRevivedFromKO = false;
};

struct FGrantedItemDrop
{
	FName ItemId;
	int32 GrantedQuantity = 0;
};

struct FVictorySummary
{
	int32 EarnedXP = 0;
	TArray<FHeroVictoryDelta> HeroDeltas;
	TArray<FGrantedItemDrop> GrantedDrops;
	int32 OverflowItemCount = 0;
	bool bFirstClearOfEncounter = false;
};

class BATTLECORE_API FBattleProgression
{
public:
	static int32 XPForLevel(int32 InLevel);
	static int32 LevelForXP(int32 InXP);
	static FCombatantStats ComputeScaledStats(const FCombatantStats& InBaseStats, int32 InLevel);
	static int32 GetMasteryRank(int32 InCompletions);
	static int32 NextMasteryThreshold(int32 InCompletions);

	static FCampaignState MakeInitialState(
		const TArray<FHeroCampaignSpec>& InHeroes,
		const TArray<FBattleInventorySlot>& InStartingInventory);

	static int32 TotalPouchCount(const TArray<FBattleInventorySlot>& InInventory);
	static int32 AddItemsToPouch(
		TArray<FBattleInventorySlot>& InOutInventory,
		FName InItemId,
		int32 InQuantity);

	static bool IsChainUnlocked(
		const FHeroCampaignSpec& InSpec,
		const FHeroProgressState& InHeroState,
		FName InChainId);
	static bool EquipChainStrike(
		FCampaignState& InOutState,
		const TArray<FHeroCampaignSpec>& InSpecs,
		int32 InHeroIndex,
		FName InChainId);

	static bool IsEncounterUnlocked(
		const FCampaignState& InState,
		const TArray<FEncounterCampaignSpec>& InEncounters,
		int32 InEncounterIndex);

	static void ApplyBattleVictory(
		FCampaignState& InOutState,
		const TArray<FHeroCampaignSpec>& InSpecs,
		const FBattleSimulation& InFinishedSim,
		int32 InEarnedXP,
		const TArray<FEncounterDropSpec>& InDrops,
		FName InClearedEncounterId,
		FVictorySummary& OutSummary);

	static bool CanUseCampItem(
		const FCampaignState& InState,
		const TArray<FHeroCampaignSpec>& InSpecs,
		const TArray<FBattleItemSpec>& InCatalog,
		int32 InSlotIndex,
		int32 InTargetHeroIndex);
	static bool UseCampItem(
		FCampaignState& InOutState,
		const TArray<FHeroCampaignSpec>& InSpecs,
		const TArray<FBattleItemSpec>& InCatalog,
		int32 InSlotIndex,
		int32 InTargetHeroIndex);
	static void RestAtCamp(
		FCampaignState& InOutState,
		const TArray<FHeroCampaignSpec>& InSpecs);

	static void SanitizeLoadedState(
		FCampaignState& InOutState,
		const TArray<FHeroCampaignSpec>& InSpecs,
		const TArray<FBattleItemSpec>& InCatalog,
		const TArray<FEncounterCampaignSpec>& InEncounters);
};
```

Create `Source/BattleCore/Private/BattleProgression.cpp`:

```cpp
#include "BattleProgression.h"
#include "BattleMastery.h"

namespace
{
	constexpr int32 LevelXPThresholds[BattleRules::MaxHeroLevel] = {
		0, 150, 360, 650, 1020, 1480, 2040, 2700, 3480, 4380
	};

	const FBattleItemSpec* FindCatalogItem(const TArray<FBattleItemSpec>& InCatalog, FName InId)
	{
		return InCatalog.FindByPredicate([InId](const FBattleItemSpec& Spec) { return Spec.Id == InId; });
	}

	FName FirstUnlockedChainId(const FHeroCampaignSpec& InSpec, int32 InLevel)
	{
		for (const FChainUnlockEntry& Entry : InSpec.Chains)
		{
			if (!Entry.ChainId.IsNone() && InLevel >= Entry.UnlockLevel)
			{
				return Entry.ChainId;
			}
		}
		return InSpec.Chains.IsEmpty() ? NAME_None : InSpec.Chains[0].ChainId;
	}
}

int32 FBattleProgression::XPForLevel(int32 InLevel)
{
	const int32 Clamped = FMath::Clamp(InLevel, 1, BattleRules::MaxHeroLevel);
	return LevelXPThresholds[Clamped - 1];
}

int32 FBattleProgression::LevelForXP(int32 InXP)
{
	const int32 SafeXP = FMath::Max(0, InXP);
	int32 Level = 1;
	for (int32 Candidate = 2; Candidate <= BattleRules::MaxHeroLevel; ++Candidate)
	{
		if (SafeXP >= LevelXPThresholds[Candidate - 1])
		{
			Level = Candidate;
		}
		else
		{
			break;
		}
	}
	return Level;
}

FCombatantStats FBattleProgression::ComputeScaledStats(const FCombatantStats& InBaseStats, int32 InLevel)
{
	const int32 ClampedLevel = FMath::Clamp(InLevel, 1, BattleRules::MaxHeroLevel);
	const int32 LevelDelta = ClampedLevel - 1;
	const float Scale = 1.0f + 0.08f * static_cast<float>(LevelDelta);

	FCombatantStats Out;
	Out.MaxHP = FMath::Max(1, FMath::RoundToInt(static_cast<float>(InBaseStats.MaxHP) * Scale));
	Out.Attack = FMath::Max(0, FMath::RoundToInt(static_cast<float>(InBaseStats.Attack) * Scale));
	Out.Defense = FMath::Max(0, FMath::RoundToInt(static_cast<float>(InBaseStats.Defense) * Scale));
	Out.Speed = FMath::Max(1, InBaseStats.Speed + (LevelDelta / 2));
	return Out;
}

int32 FBattleProgression::GetMasteryRank(int32 InCompletions)
{
	return FBattleMastery::LevelForCompletions(FMath::Max(0, InCompletions)) + 1;
}

int32 FBattleProgression::NextMasteryThreshold(int32 InCompletions)
{
	const int32 Safe = FMath::Max(0, InCompletions);
	for (int32 Threshold : BattleRules::MasteryThresholds)
	{
		if (Safe < Threshold)
		{
			return Threshold;
		}
	}
	return 0;
}

FCampaignState FBattleProgression::MakeInitialState(
	const TArray<FHeroCampaignSpec>& InHeroes,
	const TArray<FBattleInventorySlot>& InStartingInventory)
{
	FCampaignState State;
	State.Party.Reserve(InHeroes.Num());
	for (const FHeroCampaignSpec& HeroSpec : InHeroes)
	{
		FHeroProgressState& Hero = State.Party.AddDefaulted_GetRef();
		Hero.HeroId = HeroSpec.HeroId;
		Hero.Level = 1;
		Hero.XP = 0;
		const FCombatantStats Lv1Stats = ComputeScaledStats(HeroSpec.BaseStats, 1);
		Hero.CurrentHP = Lv1Stats.MaxHP;
		Hero.CurrentSpirit = 0;
		Hero.EquippedChainId = FirstUnlockedChainId(HeroSpec, 1);
	}

	for (const FBattleInventorySlot& Slot : InStartingInventory)
	{
		AddItemsToPouch(State.Inventory, Slot.ItemId, Slot.Quantity);
	}
	State.ActiveEncounterIndex = 0;
	return State;
}

int32 FBattleProgression::TotalPouchCount(const TArray<FBattleInventorySlot>& InInventory)
{
	int32 Total = 0;
	for (const FBattleInventorySlot& Slot : InInventory)
	{
		Total += FMath::Max(0, Slot.Quantity);
	}
	return Total;
}

int32 FBattleProgression::AddItemsToPouch(
	TArray<FBattleInventorySlot>& InOutInventory,
	FName InItemId,
	int32 InQuantity)
{
	if (InItemId.IsNone() || InQuantity <= 0)
	{
		return 0;
	}
	const int32 RemainingCapacity = FMath::Max(0, BattleRules::MaxPouchItems - TotalPouchCount(InOutInventory));
	const int32 Granted = FMath::Min(InQuantity, RemainingCapacity);
	if (Granted <= 0)
	{
		return 0;
	}

	for (FBattleInventorySlot& Slot : InOutInventory)
	{
		if (Slot.ItemId == InItemId)
		{
			Slot.Quantity += Granted;
			return Granted;
		}
	}
	InOutInventory.Add(FBattleInventorySlot{ InItemId, Granted });
	return Granted;
}

bool FBattleProgression::IsChainUnlocked(
	const FHeroCampaignSpec& InSpec,
	const FHeroProgressState& InHeroState,
	FName InChainId)
{
	for (const FChainUnlockEntry& Entry : InSpec.Chains)
	{
		if (Entry.ChainId == InChainId)
		{
			return InHeroState.Level >= Entry.UnlockLevel;
		}
	}
	return false;
}

bool FBattleProgression::EquipChainStrike(
	FCampaignState& InOutState,
	const TArray<FHeroCampaignSpec>& InSpecs,
	int32 InHeroIndex,
	FName InChainId)
{
	if (!InOutState.Party.IsValidIndex(InHeroIndex) || !InSpecs.IsValidIndex(InHeroIndex))
	{
		return false;
	}
	if (!IsChainUnlocked(InSpecs[InHeroIndex], InOutState.Party[InHeroIndex], InChainId))
	{
		return false;
	}
	InOutState.Party[InHeroIndex].EquippedChainId = InChainId;
	return true;
}

bool FBattleProgression::IsEncounterUnlocked(
	const FCampaignState& InState,
	const TArray<FEncounterCampaignSpec>& InEncounters,
	int32 InEncounterIndex)
{
	if (!InEncounters.IsValidIndex(InEncounterIndex))
	{
		return false;
	}
	if (InEncounterIndex == 0)
	{
		return true;
	}
	return InState.ClearedEncounters.Contains(InEncounters[InEncounterIndex - 1].EncounterId);
}

void FBattleProgression::ApplyBattleVictory(
	FCampaignState& InOutState,
	const TArray<FHeroCampaignSpec>& InSpecs,
	const FBattleSimulation& InFinishedSim,
	int32 InEarnedXP,
	const TArray<FEncounterDropSpec>& InDrops,
	FName InClearedEncounterId,
	FVictorySummary& OutSummary)
{
	OutSummary = FVictorySummary();
	const int32 SafeXP = FMath::Max(0, InEarnedXP);
	OutSummary.EarnedXP = SafeXP;

	if (!InClearedEncounterId.IsNone())
	{
		OutSummary.bFirstClearOfEncounter = !InOutState.ClearedEncounters.Contains(InClearedEncounterId);
		InOutState.ClearedEncounters.Add(InClearedEncounterId);
	}

	// Sync remaining battle pouch before applying Victory drops
	InOutState.Inventory = InFinishedSim.GetInventory();

	for (int32 HeroIdx = 0; HeroIdx < InOutState.Party.Num() && HeroIdx < InSpecs.Num(); ++HeroIdx)
	{
		FHeroProgressState& HeroState = InOutState.Party[HeroIdx];
		const FHeroCampaignSpec& HeroSpec = InSpecs[HeroIdx];
		FHeroVictoryDelta& Delta = OutSummary.HeroDeltas.AddDefaulted_GetRef();
		Delta.HeroId = HeroState.HeroId;
		Delta.OldLevel = HeroState.Level;
		Delta.OldStats = ComputeScaledStats(HeroSpec.BaseStats, HeroState.Level);
		Delta.UsedChainId = HeroState.EquippedChainId;

		// Match combatant in finished simulation by HeroId (or index fallback)
		int32 SimIndex = INDEX_NONE;
		for (int32 Idx = 0; Idx < InFinishedSim.NumCombatants(); ++Idx)
		{
			const FCombatantState& CS = InFinishedSim.GetCombatant(Idx);
			if (CS.Setup.Side == EBattleSide::Party && CS.Setup.Id == HeroState.HeroId)
			{
				SimIndex = Idx;
				break;
			}
		}

		if (SimIndex != INDEX_NONE)
		{
			const FCombatantState& CS = InFinishedSim.GetCombatant(SimIndex);
			const FName UsedChain = CS.Setup.ChainStrike.Id.IsNone() ? HeroState.EquippedChainId : CS.Setup.ChainStrike.Id;
			Delta.UsedChainId = UsedChain;
			const int32 OldCompletions = HeroState.ChainCompletions.FindRef(UsedChain);
			const int32 NewCompletions = FMath::Max(OldCompletions, CS.ChainStrikeCompletions);
			HeroState.ChainCompletions.Add(UsedChain, NewCompletions);
			Delta.OldMasteryRank = GetMasteryRank(OldCompletions);
			Delta.NewMasteryRank = GetMasteryRank(NewCompletions);

			if (CS.HP <= 0)
			{
				HeroState.CurrentHP = 1;
				Delta.bRevivedFromKO = true;
			}
			else
			{
				HeroState.CurrentHP = FMath::Clamp(CS.HP, 1, Delta.OldStats.MaxHP);
			}
			HeroState.CurrentSpirit = FMath::Clamp(CS.Spirit, 0, BattleRules::MaxSpirit);
		}
		else
		{
			const int32 OldCompletions = HeroState.ChainCompletions.FindRef(HeroState.EquippedChainId);
			Delta.OldMasteryRank = GetMasteryRank(OldCompletions);
			Delta.NewMasteryRank = Delta.OldMasteryRank;
		}

		HeroState.XP += SafeXP;
		HeroState.Level = LevelForXP(HeroState.XP);
		Delta.NewLevel = HeroState.Level;
		Delta.NewStats = ComputeScaledStats(HeroSpec.BaseStats, HeroState.Level);

		if (Delta.NewLevel > Delta.OldLevel)
		{
			const int32 HPDelta = FMath::Max(0, Delta.NewStats.MaxHP - Delta.OldStats.MaxHP);
			HeroState.CurrentHP = FMath::Clamp(HeroState.CurrentHP + HPDelta, 1, Delta.NewStats.MaxHP);

			for (const FChainUnlockEntry& ChainEntry : HeroSpec.Chains)
			{
				if (ChainEntry.UnlockLevel > Delta.OldLevel && ChainEntry.UnlockLevel <= Delta.NewLevel)
				{
					Delta.UnlockedChains.Add(ChainEntry.ChainId);
				}
			}
		}
		else
		{
			HeroState.CurrentHP = FMath::Clamp(HeroState.CurrentHP, 1, Delta.NewStats.MaxHP);
		}
	}

	for (const FEncounterDropSpec& Drop : InDrops)
	{
		if (Drop.ItemId.IsNone() || Drop.Quantity <= 0)
		{
			continue;
		}
		const int32 Granted = AddItemsToPouch(InOutState.Inventory, Drop.ItemId, Drop.Quantity);
		if (Granted > 0)
		{
			OutSummary.GrantedDrops.Add(FGrantedItemDrop{ Drop.ItemId, Granted });
		}
		OutSummary.OverflowItemCount += (Drop.Quantity - Granted);
	}
}

bool FBattleProgression::CanUseCampItem(
	const FCampaignState& InState,
	const TArray<FHeroCampaignSpec>& InSpecs,
	const TArray<FBattleItemSpec>& InCatalog,
	int32 InSlotIndex,
	int32 InTargetHeroIndex)
{
	if (!InState.Inventory.IsValidIndex(InSlotIndex) || InState.Inventory[InSlotIndex].Quantity <= 0)
	{
		return false;
	}
	const FBattleItemSpec* Spec = FindCatalogItem(InCatalog, InState.Inventory[InSlotIndex].ItemId);
	if (!Spec)
	{
		return false;
	}
	if (Spec->Effect == EBattleItemEffect::HealHP)
	{
		if (!InState.Party.IsValidIndex(InTargetHeroIndex) || !InSpecs.IsValidIndex(InTargetHeroIndex))
		{
			return false;
		}
		const FCombatantStats Stats = ComputeScaledStats(InSpecs[InTargetHeroIndex].BaseStats, InState.Party[InTargetHeroIndex].Level);
		return InState.Party[InTargetHeroIndex].CurrentHP < Stats.MaxHP;
	}
	if (Spec->Effect == EBattleItemEffect::PartyHealHP)
	{
		for (int32 Idx = 0; Idx < InState.Party.Num() && Idx < InSpecs.Num(); ++Idx)
		{
			const FCombatantStats Stats = ComputeScaledStats(InSpecs[Idx].BaseStats, InState.Party[Idx].Level);
			if (InState.Party[Idx].CurrentHP < Stats.MaxHP)
			{
				return true;
			}
		}
	}
	return false;
}

bool FBattleProgression::UseCampItem(
	FCampaignState& InOutState,
	const TArray<FHeroCampaignSpec>& InSpecs,
	const TArray<FBattleItemSpec>& InCatalog,
	int32 InSlotIndex,
	int32 InTargetHeroIndex)
{
	if (!CanUseCampItem(InOutState, InSpecs, InCatalog, InSlotIndex, InTargetHeroIndex))
	{
		return false;
	}
	const FBattleItemSpec Spec = *FindCatalogItem(InCatalog, InOutState.Inventory[InSlotIndex].ItemId);
	--InOutState.Inventory[InSlotIndex].Quantity;
	if (InOutState.Inventory[InSlotIndex].Quantity <= 0)
	{
		InOutState.Inventory.RemoveAt(InSlotIndex);
	}

	if (Spec.Effect == EBattleItemEffect::HealHP)
	{
		const FCombatantStats Stats = ComputeScaledStats(InSpecs[InTargetHeroIndex].BaseStats, InOutState.Party[InTargetHeroIndex].Level);
		InOutState.Party[InTargetHeroIndex].CurrentHP = FMath::Min(Stats.MaxHP, InOutState.Party[InTargetHeroIndex].CurrentHP + Spec.Potency);
	}
	else if (Spec.Effect == EBattleItemEffect::PartyHealHP)
	{
		for (int32 Idx = 0; Idx < InOutState.Party.Num() && Idx < InSpecs.Num(); ++Idx)
		{
			const FCombatantStats Stats = ComputeScaledStats(InSpecs[Idx].BaseStats, InOutState.Party[Idx].Level);
			InOutState.Party[Idx].CurrentHP = FMath::Min(Stats.MaxHP, InOutState.Party[Idx].CurrentHP + Spec.Potency);
		}
	}
	return true;
}

void FBattleProgression::RestAtCamp(
	FCampaignState& InOutState,
	const TArray<FHeroCampaignSpec>& InSpecs)
{
	for (int32 Idx = 0; Idx < InOutState.Party.Num() && Idx < InSpecs.Num(); ++Idx)
	{
		const FCombatantStats Stats = ComputeScaledStats(InSpecs[Idx].BaseStats, InOutState.Party[Idx].Level);
		InOutState.Party[Idx].CurrentHP = Stats.MaxHP;
	}
}

void FBattleProgression::SanitizeLoadedState(
	FCampaignState& InOutState,
	const TArray<FHeroCampaignSpec>& InSpecs,
	const TArray<FBattleItemSpec>& InCatalog,
	const TArray<FEncounterCampaignSpec>& InEncounters)
{
	TArray<FHeroProgressState> SanitizedParty;
	SanitizedParty.Reserve(InSpecs.Num());
	for (const FHeroCampaignSpec& Spec : InSpecs)
	{
		const FHeroProgressState* Existing = InOutState.Party.FindByPredicate(
			[&Spec](const FHeroProgressState& H) { return H.HeroId == Spec.HeroId; });
		FHeroProgressState Hero;
		Hero.HeroId = Spec.HeroId;
		if (Existing)
		{
			Hero.XP = FMath::Max(0, Existing->XP);
			Hero.Level = LevelForXP(Hero.XP);
			const FCombatantStats Scaled = ComputeScaledStats(Spec.BaseStats, Hero.Level);
			Hero.CurrentHP = FMath::Clamp(Existing->CurrentHP, 1, Scaled.MaxHP);
			Hero.CurrentSpirit = FMath::Clamp(Existing->CurrentSpirit, 0, BattleRules::MaxSpirit);
			Hero.EquippedChainId = IsChainUnlocked(Spec, Hero, Existing->EquippedChainId)
				? Existing->EquippedChainId
				: FirstUnlockedChainId(Spec, Hero.Level);
			for (const TPair<FName, int32>& Pair : Existing->ChainCompletions)
			{
				if (!Pair.Key.IsNone() && Pair.Value > 0)
				{
					Hero.ChainCompletions.Add(Pair.Key, Pair.Value);
				}
			}
		}
		else
		{
			Hero.Level = 1;
			Hero.XP = 0;
			Hero.CurrentHP = ComputeScaledStats(Spec.BaseStats, 1).MaxHP;
			Hero.CurrentSpirit = 0;
			Hero.EquippedChainId = FirstUnlockedChainId(Spec, 1);
		}
		SanitizedParty.Add(MoveTemp(Hero));
	}
	InOutState.Party = MoveTemp(SanitizedParty);

	TArray<FBattleInventorySlot> SanitizedInv;
	for (const FBattleInventorySlot& Slot : InOutState.Inventory)
	{
		if (FindCatalogItem(InCatalog, Slot.ItemId) != nullptr && Slot.Quantity > 0)
		{
			AddItemsToPouch(SanitizedInv, Slot.ItemId, Slot.Quantity);
		}
	}
	InOutState.Inventory = MoveTemp(SanitizedInv);

	TSet<FName> ValidEncounterIds;
	for (const FEncounterCampaignSpec& Enc : InEncounters)
	{
		ValidEncounterIds.Add(Enc.EncounterId);
	}
	for (auto It = InOutState.ClearedEncounters.CreateIterator(); It; ++It)
	{
		if (!ValidEncounterIds.Contains(*It))
		{
			It.RemoveCurrent();
		}
	}

	if (!IsEncounterUnlocked(InOutState, InEncounters, InOutState.ActiveEncounterIndex))
	{
		InOutState.ActiveEncounterIndex = 0;
	}
}
```

- [ ] **Step 4: Build and run tests to verify GREEN**

Run:
```bash
scripts/build.sh
scripts/test.sh Ascendant.BattleCore
```
Expected: Build succeeds with 0 warnings; all `Ascendant.BattleCore.*` specs (including `Consumables` and `Progression`) PASS with 0 warnings.

- [ ] **Step 5: Commit**

```bash
git add Source/BattleCore/Public/BattleProgression.h \
        Source/BattleCore/Private/BattleProgression.cpp \
        Source/BattleCore/Private/Tests/BattleProgressionTests.cpp
git commit -m "feat(battle-core): add pure-C++ FBattleProgression campaign engine"
```

---

### Task 3: Item & Campaign DataAssets, `UAscendantCampaignSubsystem` & 3-Slot `UAscendantSaveGame` (`AscendantGame`)

**Files:**
- Create: `Source/AscendantGame/Public/Data/BattleCampaignDefinitions.h`
- Create: `Source/AscendantGame/Private/Data/BattleCampaignDefinitions.cpp`
- Modify: `Source/AscendantGame/Public/Data/BattleSetupBuilder.h:1-20`
- Modify: `Source/AscendantGame/Private/Data/BattleSetupBuilder.cpp:16-154`
- Create: `Source/AscendantGame/Public/Campaign/AscendantSaveGame.h`
- Create: `Source/AscendantGame/Public/Campaign/AscendantCampaignSubsystem.h`
- Create: `Source/AscendantGame/Private/Campaign/AscendantCampaignSubsystem.cpp`
- Test: `Source/AscendantGame/Private/Tests/AscendantCampaignSubsystemTests.cpp`

**Interfaces:**
- Consumes: `FBattleProgression`, `FCampaignState`, `FBattleItemSpec`, `FBattleInventorySlot` (Tasks 1–2), `UCombatantDefinition`, `UChainStrikeDefinition`, `UBattleEncounterDefinition`.
- Produces:
  - `UENUM(BlueprintType) enum class EBattleConsumableEffect : uint8` + `UBattleItemDefinition` (`ItemId`, `DisplayName`, `Description`, `Effect`, `Potency`, `EffectiveId()`, `ToCore()`)
  - `FHeroChainUnlockDef`, `FHeroCampaignEntry`, `FCampaignItemStackDef`, `FCampaignEncounterEntry`, `UCampaignDefinition` (`ClearAll`, `AddItem`, `AddStartingItem`, `AddHeroEntry`, `AddEncounterEntry`, `BuildCoreSpecs`, `FindItemDefinition`, `FindChainDefinition`)
  - `FBattleSetupBuilder::BuildForCampaign(...)`
  - `UAscendantSaveGame` (`CurrentSaveVersion = 1`)
  - `FAscendantSaveSlotSummary`, `UAscendantCampaignSubsystem` (`NumSaveSlots = 3`, `InitializeWithDefinition`, `StartNewCampaign`, `GetCampaignDefinition`, `GetState`, `GetActiveEncounterDefinition`, `SetActiveEncounterIndex`, `EquipHeroChainStrike`, `UseCampItem`, `RestAtCamp`, `BuildActiveBattleSetup`, `RecordBattleVictory`, `SaveToSlot`, `LoadFromSlot`, `DeleteSlot`, `GetSlotSummary`, `SetSlotPrefixForTesting`)

- [ ] **Step 1: Write the failing test `Source/AscendantGame/Private/Tests/AscendantCampaignSubsystemTests.cpp`**

Create `Source/AscendantGame/Private/Tests/AscendantCampaignSubsystemTests.cpp`:

```cpp
#include "Campaign/AscendantCampaignSubsystem.h"
#include "Data/BattleCampaignDefinitions.h"
#include "Data/BattleDefinitions.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	UBattleItemDefinition* MakeTransientItem(FName InId, const TCHAR* InName, EBattleConsumableEffect InEffect, int32 InPotency)
	{
		UBattleItemDefinition* Item = NewObject<UBattleItemDefinition>(GetTransientPackage());
		Item->ItemId = InId;
		Item->DisplayName = FText::FromString(InName);
		Item->Description = FText::FromString(InName);
		Item->Effect = InEffect;
		Item->Potency = InPotency;
		return Item;
	}

	UCampaignDefinition* MakeTransientCampaignDef(UBattleEncounterDefinition*& OutEncA, UBattleEncounterDefinition*& OutEncB)
	{
		using namespace AscendantTestFixtures;
		OutEncA = MakeTransientEncounter(2, 1, 11);
		OutEncA->Enemies[0]->XPReward = 200;

		UChainStrikeDefinition* ChainLv2 = NewObject<UChainStrikeDefinition>(GetTransientPackage());
		ChainLv2->ChainId = TEXT("TwinFang_Test");
		ChainLv2->DisplayName = FText::FromString(TEXT("Twin Fang"));
		FBeatSpec B1; B1.TargetTime = 0.70; B1.PerfectWindow = 0.05; B1.GoodWindow = 0.11; B1.DamageMultiplier = 0.9f; B1.SpiritGain = 15;
		FBeatSpec B2; B2.TargetTime = 1.25; B2.PerfectWindow = 0.05; B2.GoodWindow = 0.11; B2.DamageMultiplier = 1.1f; B2.SpiritGain = 15;
		ChainLv2->Beats = { B1, B2 };
		OutEncA->Party[0]->ChainStrikes.Add(ChainLv2);

		OutEncB = MakeTransientEncounter(2, 1, 22);
		OutEncB->Party = OutEncA->Party;
		OutEncB->Enemies[0]->XPReward = 320;

		UBattleItemDefinition* Tonic = MakeTransientItem(TEXT("SunleafTonic"), TEXT("Sunleaf Tonic"), EBattleConsumableEffect::HealHP, 180);
		UBattleItemDefinition* Balm = MakeTransientItem(TEXT("DawnsparkBalm"), TEXT("Dawnspark Balm"), EBattleConsumableEffect::ReviveAlly, 50);

		UCampaignDefinition* Campaign = NewObject<UCampaignDefinition>(GetTransientPackage());
		Campaign->Items = { Tonic, Balm };
		Campaign->StartingInventory = { { Tonic, 3 }, { Balm, 1 } };

		for (int32 Idx = 0; Idx < OutEncA->Party.Num(); ++Idx)
		{
			FHeroCampaignEntry HeroEntry;
			HeroEntry.Hero = OutEncA->Party[Idx];
			for (int32 CIdx = 0; CIdx < OutEncA->Party[Idx]->ChainStrikes.Num(); ++CIdx)
			{
				FHeroChainUnlockDef Unlock;
				Unlock.ChainStrike = OutEncA->Party[Idx]->ChainStrikes[CIdx];
				Unlock.UnlockLevel = (CIdx == 0) ? 1 : 2;
				HeroEntry.ChainUnlocks.Add(Unlock);
			}
			Campaign->Heroes.Add(HeroEntry);
		}

		FCampaignEncounterEntry EntryA;
		EntryA.EncounterId = TEXT("OuterSteps");
		EntryA.DisplayName = FText::FromString(TEXT("Outer Steps"));
		EntryA.RecommendedLevel = 1;
		EntryA.Encounter = OutEncA;
		EntryA.GuaranteedDrops = { { Tonic, 2 } };

		FCampaignEncounterEntry EntryB;
		EntryB.EncounterId = TEXT("ColonnadeWardens");
		EntryB.DisplayName = FText::FromString(TEXT("Colonnade Wardens"));
		EntryB.RecommendedLevel = 2;
		EntryB.Encounter = OutEncB;

		Campaign->Encounters = { EntryA, EntryB };
		return Campaign;
	}
}

BEGIN_DEFINE_SPEC(FAscendantCampaignSubsystemSpec, "Ascendant.Game.Campaign.Subsystem", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FAscendantCampaignSubsystemSpec)

void FAscendantCampaignSubsystemSpec::Define()
{
	It(TEXT("builds campaign battle setups records Victory progression and round-trips 3-slot SaveGame persistence"), [this]()
	{
		if (!GEngine)
		{
			return;
		}
		UGameInstance* GI = NewObject<UGameInstance>(GEngine);
		GI->Init();

		UAscendantCampaignSubsystem* Sub = GI->GetSubsystem<UAscendantCampaignSubsystem>();
		if (!TestNotNull(TEXT("CampaignSubsystem initialized"), Sub))
		{
			GI->Shutdown();
			return;
		}

		Sub->SetSlotPrefixForTesting(TEXT("AscendantTest_Spec3A_"));
		for (int32 Slot = 0; Slot < UAscendantCampaignSubsystem::NumSaveSlots; ++Slot)
		{
			Sub->DeleteSlot(Slot);
		}

		UBattleEncounterDefinition* EncA = nullptr;
		UBattleEncounterDefinition* EncB = nullptr;
		UCampaignDefinition* CampaignDef = MakeTransientCampaignDef(EncA, EncB);
		Sub->InitializeWithDefinition(CampaignDef);

		TestEqual(TEXT("Starts on encounter 0"), Sub->GetState().ActiveEncounterIndex, 0);
		TestEqual(TEXT("Starts with 4 total pouch items"), FBattleProgression::TotalPouchCount(Sub->GetState().Inventory), 4);
		TestFalse(TEXT("Slot 0 initially empty"), Sub->GetSlotSummary(0).bOccupied);

		FBattleSettings Settings;
		Settings.Seed = 9;
		Settings.bAutoStrike = true;
		FBattleSetup Setup;
		TArray<FString> Errors;
		TestTrue(TEXT("BuildActiveBattleSetup ok"), Sub->BuildActiveBattleSetup(Settings, Setup, Errors));
		TestEqual(TEXT("Zero setup errors"), Errors.Num(), 0);
		TestEqual(TEXT("Setup carries 2 pouch stacks"), Setup.Inventory.Num(), 2);

		FBattleSimulation Sim;
		TestEqual(TEXT("Sim Start ok"), Sim.Start(Setup), ECommandResult::Ok);
		while (!Sim.IsOver())
		{
			if (Sim.GetPhase() == EBattlePhase::AwaitingCommand)
			{
				Sim.Attack(2);
				Sim.AdvanceTime(5.0);
			}
			Sim.ConsumeEvents();
		}
		TestEqual(TEXT("Sim reached Victory"), Sim.GetPhase(), EBattlePhase::Victory);

		FVictorySummary Summary;
		Sub->RecordBattleVictory(Sim, 200, Summary);
		TestEqual(TEXT("Hero 0 reached Lv 2"), Sub->GetState().Party[0].Level, 2);
		TestTrue(TEXT("Equip Lv 2 TwinFang_Test succeeds"), Sub->EquipHeroChainStrike(0, TEXT("TwinFang_Test")));
		TestTrue(TEXT("Encounter 1 now selectable"), Sub->SetActiveEncounterIndex(1));

		TestTrue(TEXT("SaveToSlot 0 succeeded"), Sub->SaveToSlot(0));
		const FAscendantSaveSlotSummary Slot0 = Sub->GetSlotSummary(0);
		TestTrue(TEXT("Slot 0 occupied after save"), Slot0.bOccupied);
		TestEqual(TEXT("Slot 0 summary reports Lv 2"), Slot0.LeadHeroLevel, 2);
		TestEqual(TEXT("Slot 0 summary reports 1 cleared encounter"), Slot0.ClearedEncounterCount, 1);

		Sub->StartNewCampaign();
		TestEqual(TEXT("NewCampaign resets Hero 0 to Lv 1"), Sub->GetState().Party[0].Level, 1);
		TestEqual(TEXT("NewCampaign resets active encounter to 0"), Sub->GetState().ActiveEncounterIndex, 0);

		TestTrue(TEXT("LoadFromSlot 0 succeeded"), Sub->LoadFromSlot(0));
		TestEqual(TEXT("Loaded Hero 0 restored to Lv 2"), Sub->GetState().Party[0].Level, 2);
		TestEqual(TEXT("Loaded Hero 0 equipped TwinFang_Test"), Sub->GetState().Party[0].EquippedChainId, FName(TEXT("TwinFang_Test")));
		TestEqual(TEXT("Loaded active encounter restored to 1"), Sub->GetState().ActiveEncounterIndex, 1);

		TestFalse(TEXT("LoadFromSlot 2 (empty) returns false"), Sub->LoadFromSlot(2));
		TestFalse(TEXT("SaveToSlot -1 returns false"), Sub->SaveToSlot(-1));
		TestEqual(TEXT("Failed load leaves Hero 0 at Lv 2"), Sub->GetState().Party[0].Level, 2);

		for (int32 Slot = 0; Slot < UAscendantCampaignSubsystem::NumSaveSlots; ++Slot)
		{
			Sub->DeleteSlot(Slot);
		}
		TestFalse(TEXT("Slot 0 deleted cleanly"), Sub->GetSlotSummary(0).bOccupied);
		GI->Shutdown();
	});
}

#endif
```

- [ ] **Step 2: Run build to verify RED**

Run: `scripts/build.sh`
Expected: FAIL with `'Campaign/AscendantCampaignSubsystem.h' file not found`.

- [ ] **Step 3: Implement `BattleCampaignDefinitions.h/.cpp`, `BattleSetupBuilder` campaign builder, `AscendantSaveGame.h`, and `AscendantCampaignSubsystem.h/.cpp`**

1. Create `Source/AscendantGame/Public/Data/BattleCampaignDefinitions.h` & `Private/Data/BattleCampaignDefinitions.cpp`:
   ```cpp
   #pragma once

   #include "CoreMinimal.h"
   #include "Engine/DataAsset.h"
   #include "BattleProgression.h"
   #include "BattleCampaignDefinitions.generated.h"

   class UChainStrikeDefinition;
   class UCombatantDefinition;
   class UBattleEncounterDefinition;

   UENUM(BlueprintType)
   enum class EBattleConsumableEffect : uint8
   {
   	HealHP,
   	RestoreSpirit,
   	ReviveAlly,
   	PartyHealHP
   };

   UCLASS(BlueprintType)
   class ASCENDANTGAME_API UBattleItemDefinition : public UPrimaryDataAsset
   {
   	GENERATED_BODY()

   public:
   	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
   	FName ItemId;

   	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
   	FText DisplayName;

   	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
   	FText Description;

   	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
   	EBattleConsumableEffect Effect = EBattleConsumableEffect::HealHP;

   	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item", meta=(ClampMin="1"))
   	int32 Potency = 100;

   	FName EffectiveId() const { return ItemId.IsNone() ? GetFName() : ItemId; }
   	FBattleItemSpec ToCore() const;
   };

   USTRUCT(BlueprintType)
   struct ASCENDANTGAME_API FHeroChainUnlockDef
   {
   	GENERATED_BODY()

   	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Chain")
   	TObjectPtr<UChainStrikeDefinition> ChainStrike;

   	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Chain", meta=(ClampMin="1", ClampMax="10"))
   	int32 UnlockLevel = 1;
   };

   USTRUCT(BlueprintType)
   struct ASCENDANTGAME_API FHeroCampaignEntry
   {
   	GENERATED_BODY()

   	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hero")
   	TObjectPtr<UCombatantDefinition> Hero;

   	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hero")
   	TArray<FHeroChainUnlockDef> ChainUnlocks;
   };

   USTRUCT(BlueprintType)
   struct ASCENDANTGAME_API FCampaignItemStackDef
   {
   	GENERATED_BODY()

   	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inventory")
   	TObjectPtr<UBattleItemDefinition> Item;

   	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inventory", meta=(ClampMin="1"))
   	int32 Quantity = 1;
   };

   USTRUCT(BlueprintType)
   struct ASCENDANTGAME_API FCampaignEncounterEntry
   {
   	GENERATED_BODY()

   	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter")
   	FName EncounterId;

   	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter")
   	FText DisplayName;

   	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter", meta=(ClampMin="1"))
   	int32 RecommendedLevel = 1;

   	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter")
   	TObjectPtr<UBattleEncounterDefinition> Encounter;

   	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounter")
   	TArray<FCampaignItemStackDef> GuaranteedDrops;
   };

   UCLASS(BlueprintType)
   class ASCENDANTGAME_API UCampaignDefinition : public UPrimaryDataAsset
   {
   	GENERATED_BODY()

   public:
   	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Campaign")
   	TArray<FHeroCampaignEntry> Heroes;

   	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Campaign")
   	TArray<TObjectPtr<UBattleItemDefinition>> Items;

   	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Campaign")
   	TArray<FCampaignItemStackDef> StartingInventory;

   	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Campaign")
   	TArray<FCampaignEncounterEntry> Encounters;

   	UFUNCTION(BlueprintCallable, Category="Campaign")
   	void ClearAll();

   	UFUNCTION(BlueprintCallable, Category="Campaign")
   	void AddItem(UBattleItemDefinition* InItem);

   	UFUNCTION(BlueprintCallable, Category="Campaign")
   	void AddStartingItem(UBattleItemDefinition* InItem, int32 InQuantity);

   	UFUNCTION(BlueprintCallable, Category="Campaign")
   	void AddHeroEntry(
   		UCombatantDefinition* InHero,
   		const TArray<UChainStrikeDefinition*>& InChains,
   		const TArray<int32>& InUnlockLevels);

   	UFUNCTION(BlueprintCallable, Category="Campaign")
   	void AddEncounterEntry(
   		FName InEncounterId,
   		const FText& InDisplayName,
   		int32 InRecommendedLevel,
   		UBattleEncounterDefinition* InEncounter,
   		const TArray<UBattleItemDefinition*>& InDropItems,
   		const TArray<int32>& InDropQuantities);

   	void BuildCoreSpecs(
   		TArray<FHeroCampaignSpec>& OutHeroSpecs,
   		TArray<FBattleItemSpec>& OutCatalog,
   		TArray<FBattleInventorySlot>& OutStartingInventory,
   		TArray<FEncounterCampaignSpec>& OutEncounters) const;

   	const UBattleItemDefinition* FindItemDefinition(FName InItemId) const;
   	const UChainStrikeDefinition* FindChainDefinition(int32 InHeroIndex, FName InChainId) const;
   };
   ```

2. Extend `Source/AscendantGame/Public/Data/BattleSetupBuilder.h` and `Private/Data/BattleSetupBuilder.cpp` with `BuildForCampaign(const UBattleEncounterDefinition& Encounter, const UCampaignDefinition& CampaignDef, const FCampaignState& CampaignState, const FBattleSettings& Settings, FBattleSetup& OutSetup, TArray<FString>& OutErrors)`:
   - Calls `Build(Encounter, Settings, OutSetup, OutErrors)` first so base encounter validity is enforced, then overlays `OutSetup.ItemCatalog`, `OutSetup.Inventory = CampaignState.Inventory`, and for each party combatant matching `HeroState.HeroId`: scaled `Stats = FBattleProgression::ComputeScaledStats(...)`, `InitialHP = FMath::Clamp(HeroState.CurrentHP, 1, Stats.MaxHP)`, `InitialSpirit = FMath::Clamp(HeroState.CurrentSpirit, 0, BattleRules::MaxSpirit)`, equipped `UChainStrikeDefinition::ToCore()`, and `ChainStrikeCompletions = HeroState.ChainCompletions.FindRef(ChainStrike.Id)`. Re-validates under both `Settings` and `bTimingAssist = true`.

3. Create `Source/AscendantGame/Public/Campaign/AscendantSaveGame.h`:
   ```cpp
   #pragma once

   #include "CoreMinimal.h"
   #include "GameFramework/SaveGame.h"
   #include "AscendantSaveGame.generated.h"

   USTRUCT()
   struct FAscendantSavedChainMastery
   {
   	GENERATED_BODY()

   	UPROPERTY()
   	FName ChainId;

   	UPROPERTY()
   	int32 Completions = 0;
   };

   USTRUCT()
   struct FAscendantSavedHeroState
   {
   	GENERATED_BODY()

   	UPROPERTY()
   	FName HeroId;

   	UPROPERTY()
   	int32 Level = 1;

   	UPROPERTY()
   	int32 XP = 0;

   	UPROPERTY()
   	int32 CurrentHP = 1;

   	UPROPERTY()
   	int32 CurrentSpirit = 0;

   	UPROPERTY()
   	FName EquippedChainId;

   	UPROPERTY()
   	TArray<FAscendantSavedChainMastery> ChainMastery;
   };

   USTRUCT()
   struct FAscendantSavedItemSlot
   {
   	GENERATED_BODY()

   	UPROPERTY()
   	FName ItemId;

   	UPROPERTY()
   	int32 Quantity = 0;
   };

   UCLASS()
   class ASCENDANTGAME_API UAscendantSaveGame : public USaveGame
   {
   	GENERATED_BODY()

   public:
   	static constexpr int32 CurrentSaveVersion = 1;

   	UPROPERTY()
   	int32 SaveVersion = CurrentSaveVersion;

   	UPROPERTY()
   	FString SavedTimestampUtc;

   	UPROPERTY()
   	int32 ActiveEncounterIndex = 0;

   	UPROPERTY()
   	TArray<FName> ClearedEncounters;

   	UPROPERTY()
   	TArray<FAscendantSavedHeroState> Party;

   	UPROPERTY()
   	TArray<FAscendantSavedItemSlot> Inventory;
   };
   ```

4. Create `Source/AscendantGame/Public/Campaign/AscendantCampaignSubsystem.h` & `Private/Campaign/AscendantCampaignSubsystem.cpp`:
   - `struct FAscendantSaveSlotSummary { bool bOccupied = false; FString SavedTimestampUtc; int32 LeadHeroLevel = 1; int32 ClearedEncounterCount = 0; int32 PouchItemCount = 0; FText ActiveEncounterName; };`
   - `class ASCENDANTGAME_API UAscendantCampaignSubsystem : public UGameInstanceSubsystem` with `static constexpr int32 NumSaveSlots = 3;`, `UPROPERTY(Transient) TObjectPtr<UCampaignDefinition> ActiveCampaignDef;`, `FCampaignState State;`, `FString SlotPrefix = TEXT("AscendantSaveSlot_");`.
   - In `Initialize`: if `FPackageName::DoesPackageExist(TEXT("/Game/Battle/Campaign/DA_Campaign_Sanctum"))`, load and call `InitializeWithDefinition(...)`.
   - Implement `InitializeWithDefinition`, `StartNewCampaign`, `GetCampaignDefinition`, `GetState`, `GetActiveEncounterDefinition`, `SetActiveEncounterIndex`, `EquipHeroChainStrike`, `UseCampItem`, `RestAtCamp`, `BuildActiveBattleSetup`, `RecordBattleVictory`, `SaveToSlot`, `LoadFromSlot`, `DeleteSlot`, `GetSlotSummary`, and `SetSlotPrefixForTesting`.

- [ ] **Step 4: Build and run tests to verify GREEN**

Run:
```bash
scripts/build.sh
scripts/test.sh Ascendant.Game.Campaign
```
Expected: Build succeeds with 0 warnings; `Ascendant.Game.Campaign.Subsystem` PASSES with 0 warnings.

- [ ] **Step 5: Commit**

```bash
git add Source/AscendantGame/Public/Data/BattleCampaignDefinitions.h \
        Source/AscendantGame/Private/Data/BattleCampaignDefinitions.cpp \
        Source/AscendantGame/Public/Data/BattleSetupBuilder.h \
        Source/AscendantGame/Private/Data/BattleSetupBuilder.cpp \
        Source/AscendantGame/Public/Campaign/AscendantSaveGame.h \
        Source/AscendantGame/Public/Campaign/AscendantCampaignSubsystem.h \
        Source/AscendantGame/Private/Campaign/AscendantCampaignSubsystem.cpp \
        Source/AscendantGame/Private/Tests/AscendantCampaignSubsystemTests.cpp
git commit -m "feat(campaign): add UBattleItemDefinition UCampaignDefinition and 3-slot UAscendantCampaignSubsystem"
```


---

### Task 4: In-Battle `Item` Command Menu, `Revived`/`ItemUsed` Presentation & Campaign Director Flow

**Files:**
- Modify: `Source/AscendantGame/Public/Battle/BattleEventPacing.h:12-33`
- Modify: `Source/AscendantGame/Private/Battle/BattleEventPacing.cpp:1-45`
- Modify: `Source/AscendantGame/Public/Battle/BattleFlow.h:18-68`
- Modify: `Source/AscendantGame/Private/Battle/BattleFlow.cpp:81-115`
- Modify: `Source/AscendantGame/Public/Animation/BattleAnimPlanner.h:50-58`
- Modify: `Source/AscendantGame/Private/Animation/BattleAnimPlanner.cpp:250-290`
- Modify: `Source/AscendantGame/Public/Arena/BattleCombatantActor.h:55-76`
- Modify: `Source/AscendantGame/Private/Arena/BattleCombatantActor.cpp:534-560`
- Modify: `Source/AscendantGame/Private/Audio/BattleAudioCuePlanner.cpp:175-245`
- Modify: `Source/AscendantGame/Private/VFX/BattleVfxCuePlanner.cpp:195-265`
- Modify: `Source/AscendantGame/Public/Battle/BattleDirector.h:30-145`
- Modify: `Source/AscendantGame/Private/Battle/BattleDirector.cpp:80-240, 560-785`
- Modify: `Source/AscendantGame/Private/Game/AscendantBattleGameMode.cpp:19-84`
- Modify: `Source/AscendantGame/Public/UI/BattleCommandMenuModel.h:1-64`
- Modify: `Source/AscendantGame/Private/UI/BattleCommandMenuModel.cpp:1-247`
- Modify: `Source/AscendantGame/Public/UI/BattleCommandMenuWidget.h:75-115`
- Modify: `Source/AscendantGame/Private/UI/BattleCommandMenuWidget.cpp:199-278`
- Modify: `Source/AscendantGame/Private/UI/BattleHudViewModel.cpp:1-35`
- Modify: `Source/AscendantGame/Private/UI/BattleText.cpp:40-105`
- Modify: `Content/Localization/StringTables/BattleUI.csv:1-55`
- Modify: `Source/AscendantGame/Private/Tests/BattleCommandMenuModelTests.cpp:13-160`
- Test: `Source/AscendantGame/Private/Tests/BattleItemCommandAndPresentationTests.cpp`

**Interfaces:**
- Consumes: `FBattleSimulation::UseItem`, `EBattleEventType::ItemUsed`, `EBattleEventType::Revived`, `FVictorySummary` (Tasks 1–2), `UAscendantCampaignSubsystem`, `UCampaignDefinition`, `UBattleItemDefinition` (Task 3).
- Produces:
  - `EBattleCommand::Item`, `FBattleFlow::SubmitItemCommand(int32 InSlotIndex, int32 InTargetIndex)`
  - `ABattleDirector::bUseCampaignState`, `SubmitItemCommand(int32, int32)`, `GetLastVictorySummary()`, `HasCampaignVictorySummary()`, `LaunchCampaignEncounter(int32)`, `GetItemDisplayName(FName)`
  - `FBattleAnimPlanner::NotifyRevive()`, `ABattleCombatantActor::PlayRevive()`, `ABattleCombatantActor::IsDefeatedVisual() const`
  - `EBattleMenuStep::ChooseItem`, `EBattleMenuStep::ChooseAllyTarget`, `FBattleCommandChoice::ItemSlotIndex`, `FBattleCommandMenuItemRow`, `FBattleCommandMenuModel::GetItemRows()`, `GetSelectedItemRow()`, `GetSelectedItemSlotIndex()`

- [ ] **Step 1: Write failing tests in `BattleItemCommandAndPresentationTests.cpp` and update `BattleCommandMenuModelTests.cpp`**

Create `Source/AscendantGame/Private/Tests/BattleItemCommandAndPresentationTests.cpp`:

```cpp
#include "Arena/BattleCombatantActor.h"
#include "Battle/BattleDirector.h"
#include "Campaign/AscendantCampaignSubsystem.h"
#include "Data/BattleCampaignDefinitions.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FScopedItemBattleWorld
	{
		UGameInstance* GameInstance = nullptr;
		UWorld* World = nullptr;
		uint64 SavedFrameCounter = 0;

		bool Create()
		{
			if (!GEngine)
			{
				return false;
			}
			GameInstance = NewObject<UGameInstance>(GEngine);
			World = UWorld::CreateWorld(EWorldType::Game, false);
			if (!GameInstance || !World)
			{
				return false;
			}
			World->bShouldSimulatePhysics = false;
			FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
			WorldContext.OwningGameInstance = GameInstance;
			World->SetGameInstance(GameInstance);
			WorldContext.SetCurrentWorld(World);
			GameInstance->Init();

			SavedFrameCounter = GFrameCounter;
			FURL TravelURL(nullptr, TEXT("/Engine/Maps/Entry?NoBattle"), TRAVEL_Absolute);
			World->SetGameMode(TravelURL);
			World->InitializeActorsForPlay(TravelURL);
			World->BeginPlay();
			return World->HasBegunPlay();
		}

		void Tick(float DeltaSeconds)
		{
			if (World)
			{
				World->Tick(LEVELTICK_All, DeltaSeconds);
				++GFrameCounter;
			}
		}

		~FScopedItemBattleWorld()
		{
			if (World)
			{
				if (World->HasBegunPlay())
				{
					World->BeginTearingDown();
					World->EndPlay(EEndPlayReason::Quit);
				}
				GFrameCounter = SavedFrameCounter;
				if (GameInstance)
				{
					GameInstance->Shutdown();
				}
				if (GEngine)
				{
					GEngine->DestroyWorldContext(World);
				}
				World->DestroyWorld(false);
				World = nullptr;
			}
		}
	};
}

BEGIN_DEFINE_SPEC(FBattleItemCommandAndPresentationSpec, "Ascendant.Game.Battle.ItemsAndRevive", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleItemCommandAndPresentationSpec)

void FBattleItemCommandAndPresentationSpec::Define()
{
	It(TEXT("uses SunleafTonic and DawnsparkBalm in battle standing a defeated hero back up and recording Victory progression"), [this]()
	{
		FScopedItemBattleWorld TestWorld;
		if (!TestTrue(TEXT("Created world"), TestWorld.Create()))
		{
			return;
		}

		UBattleEncounterDefinition* Enc = AscendantTestFixtures::MakeTransientEncounter(2, 1, 7);
		Enc->Party[0]->MaxHP = 420;
		Enc->Party[0]->Speed = 12;
		Enc->Party[1]->MaxHP = 240;
		Enc->Party[1]->Speed = 40;
		Enc->Enemies[0]->MaxHP = 900;
		Enc->Enemies[0]->Attack = 240;
		Enc->Enemies[0]->Speed = 35;
		Enc->Enemies[0]->XPReward = 200;

		UBattleItemDefinition* Tonic = NewObject<UBattleItemDefinition>(GetTransientPackage());
		Tonic->ItemId = TEXT("SunleafTonic");
		Tonic->DisplayName = FText::FromString(TEXT("Sunleaf Tonic"));
		Tonic->Effect = EBattleConsumableEffect::HealHP;
		Tonic->Potency = 180;

		UBattleItemDefinition* Balm = NewObject<UBattleItemDefinition>(GetTransientPackage());
		Balm->ItemId = TEXT("DawnsparkBalm");
		Balm->DisplayName = FText::FromString(TEXT("Dawnspark Balm"));
		Balm->Effect = EBattleConsumableEffect::ReviveAlly;
		Balm->Potency = 50;

		UCampaignDefinition* Campaign = NewObject<UCampaignDefinition>(GetTransientPackage());
		Campaign->AddItem(Tonic);
		Campaign->AddItem(Balm);
		Campaign->AddStartingItem(Tonic, 2);
		Campaign->AddStartingItem(Balm, 2);
		Campaign->AddHeroEntry(Enc->Party[0], { Enc->Party[0]->ChainStrikes[0] }, { 1 });
		Campaign->AddHeroEntry(Enc->Party[1], { Enc->Party[1]->ChainStrikes[0] }, { 1 });
		Campaign->AddEncounterEntry(TEXT("OuterSteps"), FText::FromString(TEXT("Outer Steps")), 1, Enc, { Tonic }, { 1 });

		UAscendantCampaignSubsystem* Sub = TestWorld.GameInstance->GetSubsystem<UAscendantCampaignSubsystem>();
		Sub->InitializeWithDefinition(Campaign);
		// Start Hero 1 low so the fast enemy knocks them out
		Sub->GetMutableStateForTesting().Party[1].CurrentHP = 10;

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		double FakeNow = 10.0;
		Director->Encounter = Enc;
		Director->bUseCampaignState = true;
		Director->Pacing = FBattleEventPacing::Instant();
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });
		TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());

		auto AdvanceToAwaiting = [&]()
		{
			for (int32 S = 0; S < 20 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand && Director->GetFlowState() != EBattleFlowState::Finished; ++S)
			{
				FakeNow += 0.033;
				TestWorld.Tick(0.033f);
			}
		};

		AdvanceToAwaiting();
		for (int32 Guard = 0; Guard < 6 && Director->GetSimulation().GetCombatant(0).IsAlive() && Director->GetSimulation().GetCombatant(1).IsAlive(); ++Guard)
		{
			Director->SubmitCommand(EBattleCommand::Defend);
			AdvanceToAwaiting();
		}

		const int32 FallenIdx = !Director->GetSimulation().GetCombatant(1).IsAlive() ? 1 : (!Director->GetSimulation().GetCombatant(0).IsAlive() ? 0 : INDEX_NONE);
		if (!TestTrue(TEXT("A party hero fell in battle"), FallenIdx != INDEX_NONE))
		{
			return;
		}
		ABattleCombatantActor* FallenActor = Director->GetCombatantActor(FallenIdx);
		TestTrue(TEXT("Fallen actor entered defeated visual state"), FallenActor && FallenActor->IsDefeatedVisual());

		// Find DawnsparkBalm slot index and revive fallen hero
		const TArray<FBattleInventorySlot>& Inv = Director->GetSimulation().GetInventory();
		const int32 BalmSlot = Inv.IndexOfByPredicate([](const FBattleInventorySlot& Slot) { return Slot.ItemId == TEXT("DawnsparkBalm"); });
		TestTrue(TEXT("DawnsparkBalm slot found"), BalmSlot != INDEX_NONE);
		TestEqual(TEXT("SubmitItemCommand revived fallen ally"), Director->SubmitItemCommand(BalmSlot, FallenIdx), ECommandResult::Ok);
		AdvanceToAwaiting();

		TestFalse(TEXT("Revived actor exited defeated visual state"), FallenActor && FallenActor->IsDefeatedVisual());
	});
}

#endif
```

In `Source/AscendantGame/Private/Tests/BattleCommandMenuModelTests.cpp`:
- Update existing `Options.Num()` check from `3` to `4` (`[0]=Attack`, `[1]=Defend`, `[2]=Item`, `[3]=Ascend`) and add a new `It(TEXT("navigates ChooseItem and ChooseAllyTarget for single-target and party consumables with Back support"), ...)` testing `SunleafTonic`, `DawnsparkBalm`, `SanctumMist`, and `Back()`.

- [ ] **Step 2: Run build to verify RED**

Run: `scripts/build.sh`
Expected: FAIL because `bUseCampaignState`, `SubmitItemCommand`, `IsDefeatedVisual`, `PlayRevive`, `EBattleCommand::Item`, and `ChooseItem` are not yet declared.

- [ ] **Step 3: Implement pacing, flow, animation/audio/VFX revive cues, director campaign integration, command menu, and localization keys**

1. `BattleEventPacing.h/.cpp`: add `float ItemUsed = 0.55f;` and `float Revived = 0.70f;`, return them in `MinDuration`, and zero them in `Instant()`.
2. `BattleFlow.h/.cpp`: add `Item` to `EBattleCommand`, and add `ECommandResult SubmitItemCommand(int32 InSlotIndex, int32 InTargetIndex = INDEX_NONE);` calling `Simulation.UseItem(InSlotIndex, InTargetIndex)`, enqueuing consumed events, and entering `EBattleFlowState::Presenting`.
3. `BattleAnimPlanner.h/.cpp` & `BattleCombatantActor.h/.cpp`:
   - Add `void FBattleAnimPlanner::NotifyRevive();`:
     ```cpp
     void FBattleAnimPlanner::NotifyRevive()
     {
     	if (!bDefeated)
     	{
     		return;
     	}
     	bDefeated = false;
     	EnterBaseLoop(0.20f);
     }
     ```
   - Add `void ABattleCombatantActor::PlayRevive();` and `bool IsDefeatedVisual() const { return bDefeated; }`:
     ```cpp
     void ABattleCombatantActor::PlayRevive()
     {
     	bDefeated = false;
     	DefeatElapsed = 0.0f;
     	VisualRoot->SetRelativeRotation(FRotator::ZeroRotator);
     	VisualRoot->SetRelativeScale3D(FVector(BaseScale));
     	RefreshMaterialParameters();
     	if (bUsingAnimSet)
     	{
     		AnimPlanner.NotifyRevive();
     		PushCurrentAnimPose();
     	}
     }
     ```
4. `BattleAudioCuePlanner.cpp` & `BattleVfxCuePlanner.cpp`:
   - On `EBattleEventType::ItemUsed`: emit `EBattleSoundCue::Heal` (volume `0.85f`).
   - On `EBattleEventType::Revived`: emit `EBattleSoundCue::Heal` (volume `1.0f`, pitch `1.15f`) and `EBattleVfxCue::HealShimmer` (`GoldTint`, scale `1.25f`) on `InEvent.Target`.
5. `BattleDirector.h/.cpp` & `AscendantBattleGameMode.cpp`:
   - Add `UPROPERTY(EditAnywhere, Category="Campaign") bool bUseCampaignState = false;` on `ABattleDirector`, `FVictorySummary LastVictorySummary;`, `bool bHasCampaignVictorySummary = false;`, `SubmitItemCommand(int32, int32)`, `LaunchCampaignEncounter(int32)`, `GetLastVictorySummary()`, `HasCampaignVictorySummary()`, and `GetItemDisplayName(FName)`.
   - In `StartBattleInternal`: when `bUseCampaignState` is true and `UAscendantCampaignSubsystem* Sub` has `Sub->GetCampaignDefinition()`, sync `Encounter = Sub->GetActiveEncounterDefinition()` (if non-null) and build `Setup` via `Sub->BuildActiveBattleSetup(Settings, Setup, BuildErrors)` instead of `FBattleSetupBuilder::Build`. Reset `bHasCampaignVictorySummary = false;` at start.
   - In `HandleFlowEvent`:
     - `EBattleEventType::Revived`: if `TargetActor`, call `TargetActor->PlayRevive();`, and `RefreshArenaAscensionMood()`.
     - `EBattleEventType::Victory`: if `bUseCampaignState` and `!bHasCampaignVictorySummary`, call `Sub->RecordBattleVictory(GetSimulation(), Event.Amount, LastVictorySummary); bHasCampaignVictorySummary = true;`.
   - In `AAscendantBattleGameMode::StartPlay`: set `Director->bUseCampaignState = !Director->bAutoPlay && !UGameplayStatics::HasOption(NormalizedOptions, TEXT("NoCampaign"));` and when true, if `UAscendantCampaignSubsystem* Sub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UAscendantCampaignSubsystem>() : nullptr` has an active encounter, set `Director->Encounter = Sub->GetActiveEncounterDefinition();`.
6. `BattleCommandMenuModel.h/.cpp`, `BattleCommandMenuWidget.h/.cpp`, `BattleHudViewModel.cpp`, `BattleText.cpp`, `BattleUI.csv`:
   - Expand `EBattleMenuStep` to `{ Hidden, ChooseCommand, ChooseTarget, ChooseItem, ChooseAllyTarget }`.
   - Add `int32 ItemSlotIndex = INDEX_NONE;` on `FBattleCommandChoice` and `struct FBattleCommandMenuItemRow { int32 InventorySlotIndex = INDEX_NONE; FName ItemId; int32 Quantity = 0; EBattleItemEffect Effect = EBattleItemEffect::HealHP; bool bEnabled = false; };`.
   - In `Open(Sim)`: add 4 options `[Attack, Defend, Item (bEnabled = Sim.HasAnyUsableItem()), Ascend]`.
   - Confirming `Item` populates `ItemRows` (each row `bEnabled` iff at least one ally passes `Sim.CanUseItemOnTarget(SlotIdx, AllyIdx)` or `INDEX_NONE` for `PartyHealHP`) and enters `ChooseItem`.
   - Confirming a `PartyHealHP` row returns `FBattleCommandChoice{ EBattleCommand::Item, INDEX_NONE, Row.InventorySlotIndex }` immediately; confirming a single-ally item populates `Targets` with eligible party combatant indices and enters `ChooseAllyTarget`; confirming in `ChooseAllyTarget` returns `FBattleCommandChoice{ EBattleCommand::Item, TargetCombatant, SelectedItemSlotIndex }`.
   - `Back()` steps `ChooseAllyTarget -> ChooseItem`, `ChooseItem -> ChooseCommand`, `ChooseTarget -> ChooseCommand`.
   - Add all Slice 3A UI keys to BOTH `BattleText.cpp` AND `Content/Localization/StringTables/BattleUI.csv` (`Cmd_Item`, `Prompt_ChooseItem`, `Prompt_ChooseAlly`, `Popup_Revived`, `Victory_NextEncounter`, `Victory_CampParty`, `Victory_Replay`, `Defeat_CampParty`, `Victory_LevelUp`, `Victory_ChainUnlock`, `Victory_MasteryUp`, `Victory_DropItem`, `Victory_PouchFull`, `Options_RetreatToCamp`, `Camp_Title`, `Camp_Tab_Party`, `Camp_Tab_Pouch`, `Camp_Tab_Encounters`, `Camp_Tab_SaveLoad`, `Camp_RestButton`, `Camp_RestDone`, `Camp_SavedSlot`, `Camp_LoadedSlot`, `Camp_NewCampaign`, `Camp_SlotEmpty`, `Camp_Cleared`, `Camp_Locked`, `Camp_Equipped`, `Camp_UnlocksAtLv`).

- [ ] **Step 4: Build and run tests to verify GREEN**

Run:
```bash
scripts/build.sh
scripts/test.sh Ascendant.Game.UI.CommandMenu
scripts/test.sh Ascendant.Game.UI.Text
scripts/test.sh Ascendant.Game.Battle.ItemsAndRevive
scripts/test.sh
```
Expected: Build succeeds with 0 warnings; all `Ascendant.*` specs PASS with 0 warnings.

- [ ] **Step 5: Commit**

```bash
git add Source/AscendantGame/Public/Battle/BattleEventPacing.h \
        Source/AscendantGame/Private/Battle/BattleEventPacing.cpp \
        Source/AscendantGame/Public/Battle/BattleFlow.h \
        Source/AscendantGame/Private/Battle/BattleFlow.cpp \
        Source/AscendantGame/Public/Animation/BattleAnimPlanner.h \
        Source/AscendantGame/Private/Animation/BattleAnimPlanner.cpp \
        Source/AscendantGame/Public/Arena/BattleCombatantActor.h \
        Source/AscendantGame/Private/Arena/BattleCombatantActor.cpp \
        Source/AscendantGame/Private/Audio/BattleAudioCuePlanner.cpp \
        Source/AscendantGame/Private/VFX/BattleVfxCuePlanner.cpp \
        Source/AscendantGame/Public/Battle/BattleDirector.h \
        Source/AscendantGame/Private/Battle/BattleDirector.cpp \
        Source/AscendantGame/Private/Game/AscendantBattleGameMode.cpp \
        Source/AscendantGame/Public/UI/BattleCommandMenuModel.h \
        Source/AscendantGame/Private/UI/BattleCommandMenuModel.cpp \
        Source/AscendantGame/Public/UI/BattleCommandMenuWidget.h \
        Source/AscendantGame/Private/UI/BattleCommandMenuWidget.cpp \
        Source/AscendantGame/Private/UI/BattleHudViewModel.cpp \
        Source/AscendantGame/Private/UI/BattleText.cpp \
        Content/Localization/StringTables/BattleUI.csv \
        Source/AscendantGame/Private/Tests/BattleCommandMenuModelTests.cpp \
        Source/AscendantGame/Private/Tests/BattleItemCommandAndPresentationTests.cpp
git commit -m "feat(battle): add in-battle Item command menu Revived presentation and campaign director hook"
```

---

### Task 5: Rich Victory Card, `RetreatToCamp` Option & 4-Tab `FBattleCampModel` / `UBattleCampWidget` + Controller Routing

**Files:**
- Create: `Source/AscendantGame/Public/UI/BattleCampModel.h`
- Create: `Source/AscendantGame/Private/UI/BattleCampModel.cpp`
- Create: `Source/AscendantGame/Public/UI/BattleCampWidget.h`
- Create: `Source/AscendantGame/Private/UI/BattleCampWidget.cpp`
- Modify: `Source/AscendantGame/Public/UI/BattleResultsWidget.h:1-42`
- Modify: `Source/AscendantGame/Private/UI/BattleResultsWidget.cpp:1-135`
- Modify: `Source/AscendantGame/Public/UI/BattleOptionsModel.h:1-81`
- Modify: `Source/AscendantGame/Private/UI/BattleOptionsModel.cpp:1-165`
- Modify: `Source/AscendantGame/Public/UI/BattleOptionsWidget.h:25-42`
- Modify: `Source/AscendantGame/Private/UI/BattleOptionsWidget.cpp:120-185`
- Modify: `Source/AscendantGame/Public/UI/BattleHUDWidget.h:35-145`
- Modify: `Source/AscendantGame/Private/UI/BattleHUDWidget.cpp:170-260, 520-665`
- Modify: `Source/AscendantGame/Public/Game/BattlePlayerController.h:25-95`
- Modify: `Source/AscendantGame/Private/Game/BattlePlayerController.cpp:360-850`
- Modify: `Source/AscendantGame/Private/Tests/BattleOptionsModelTests.cpp:95-400, 710-955`
- Test: `Source/AscendantGame/Private/Tests/BattleCampAndCampaignLoopTests.cpp`

**Interfaces:**
- Consumes: `UAscendantCampaignSubsystem`, `UCampaignDefinition`, `FAscendantSaveSlotSummary` (Task 3), `ABattleDirector::SubmitItemCommand`, `GetLastVictorySummary()`, `LaunchCampaignEncounter(int32)`, `FBattleCommandMenuModel` `ChooseItem`/`ChooseAllyTarget` (Task 4).
- Produces:
  - `enum class EBattleCampTab : uint8 { PartyChains, PouchRest, Encounters, SaveLoad }`
  - `enum class EBattleCampActionType : uint8 { None, EquipChain, UseCampItem, RestAtCamp, LaunchEncounter, SaveSlot, LoadSlot, StartNewCampaign, CloseCamp }`
  - `struct FBattleCampAction { EBattleCampActionType Type; int32 PrimaryIndex; int32 SecondaryIndex; FName TargetId; }`
  - `class FBattleCampModel` (`Open`, `SwitchTab`, `MoveRow`, `MoveSubOption`, `Confirm`, `Back`, `GetActiveTab`, `GetSelectedRow`, `GetSelectedSubIndex`, `SetStatusMessage`, `GetStatusMessage`)
  - `class UBattleCampWidget : public UUserWidget` (`ShowCamp(const FBattleCampModel&, const UAscendantCampaignSubsystem&)`, `OnTabClicked`, `OnRowClicked`, `OnSubActionClicked`)
  - `EBattleOptionRow::RetreatToCamp` (index `8` of `10` rows) & `EBattleOptionsAction::RetreatToCamp`
  - `UBattleResultsWidget::ShowCampaignVictory(...)`, `ShowCampaignDefeat(...)`, `MoveSelection(int32)`, `GetSelectedActionIndex()`

- [ ] **Step 1: Write failing tests `BattleCampAndCampaignLoopTests.cpp` and update `BattleOptionsModelTests.cpp`**

Create `Source/AscendantGame/Private/Tests/BattleCampAndCampaignLoopTests.cpp`:

```cpp
#include "Battle/BattleDirector.h"
#include "Campaign/AscendantCampaignSubsystem.h"
#include "Data/BattleCampaignDefinitions.h"
#include "Game/BattlePlayerController.h"
#include "UI/BattleCampModel.h"
#include "UI/BattleHUDWidget.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"
#include "AscendantGameTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FScopedCampWorld
	{
		UGameInstance* GameInstance = nullptr;
		UWorld* World = nullptr;
		uint64 SavedFrameCounter = 0;

		bool Create()
		{
			if (!GEngine)
			{
				return false;
			}
			GameInstance = NewObject<UGameInstance>(GEngine);
			World = UWorld::CreateWorld(EWorldType::Game, false);
			if (!GameInstance || !World)
			{
				return false;
			}
			World->bShouldSimulatePhysics = false;
			FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
			Ctx.OwningGameInstance = GameInstance;
			World->SetGameInstance(GameInstance);
			Ctx.SetCurrentWorld(World);
			GameInstance->Init();

			SavedFrameCounter = GFrameCounter;
			FURL TravelURL(nullptr, TEXT("/Engine/Maps/Entry?NoBattle"), TRAVEL_Absolute);
			World->SetGameMode(TravelURL);
			World->InitializeActorsForPlay(TravelURL);
			World->BeginPlay();
			return World->HasBegunPlay();
		}

		void Tick(float DeltaSeconds)
		{
			if (World)
			{
				World->Tick(LEVELTICK_All, DeltaSeconds);
				++GFrameCounter;
			}
		}

		~FScopedCampWorld()
		{
			if (World)
			{
				if (World->HasBegunPlay())
				{
					World->BeginTearingDown();
					World->EndPlay(EEndPlayReason::Quit);
				}
				GFrameCounter = SavedFrameCounter;
				if (GameInstance)
				{
					GameInstance->Shutdown();
				}
				if (GEngine)
				{
					GEngine->DestroyWorldContext(World);
				}
				World->DestroyWorld(false);
				World = nullptr;
			}
		}
	};
}

BEGIN_DEFINE_SPEC(FBattleCampModelSpec, "Ascendant.Game.UI.CampModel", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleCampModelSpec)

void FBattleCampModelSpec::Define()
{
	It(TEXT("navigates all four Camp tabs equips chains triggers Rest launches encounters and dispatches Save Load"), [this]()
	{
		FHeroCampaignSpec Rhen;
		Rhen.HeroId = TEXT("Rhen");
		Rhen.BaseStats = { 420, 46, 18, 11 };
		Rhen.Chains = { { TEXT("EmberRush"), 1 }, { TEXT("TwinFang"), 2 } };
		const TArray<FHeroCampaignSpec> Heroes = { Rhen };
		const TArray<FBattleItemSpec> Catalog = { { TEXT("SunleafTonic"), EBattleItemEffect::HealHP, 180 } };
		const TArray<FEncounterCampaignSpec> Encounters = {
			{ TEXT("OuterSteps"), 1, {} },
			{ TEXT("ColonnadeWardens"), 2, {} }
		};

		FCampaignState State = FBattleProgression::MakeInitialState(Heroes, { { TEXT("SunleafTonic"), 2 } });
		State.Party[0].Level = 2;
		State.Party[0].CurrentHP = 200;
		State.ClearedEncounters.Add(TEXT("OuterSteps"));

		FBattleCampModel Camp;
		Camp.Open();
		TestEqual(TEXT("Opens on PartyChains tab"), Camp.GetActiveTab(), EBattleCampTab::PartyChains);

		// Sub-index 1 on Hero 0 -> TwinFang
		Camp.MoveSubOption(1, State, Heroes, Catalog, Encounters);
		const FBattleCampAction EquipAct = Camp.Confirm(State, Heroes, Catalog, Encounters);
		TestEqual(TEXT("Confirm equips TwinFang"), EquipAct.Type, EBattleCampActionType::EquipChain);
		TestEqual(TEXT("EquipChain targets TwinFang"), EquipAct.TargetId, FName(TEXT("TwinFang")));

		// Switch to PouchRest -> Row 0 = Rest at Camp
		Camp.SwitchTab(1);
		TestEqual(TEXT("Switched to PouchRest"), Camp.GetActiveTab(), EBattleCampTab::PouchRest);
		const FBattleCampAction RestAct = Camp.Confirm(State, Heroes, Catalog, Encounters);
		TestEqual(TEXT("Row 0 triggers RestAtCamp"), RestAct.Type, EBattleCampActionType::RestAtCamp);

		// Switch to Encounters -> Row 1 = unlocked ColonnadeWardens
		Camp.SwitchTab(1);
		TestEqual(TEXT("Switched to Encounters"), Camp.GetActiveTab(), EBattleCampTab::Encounters);
		Camp.MoveRow(1, State, Heroes, Catalog, Encounters);
		const FBattleCampAction LaunchAct = Camp.Confirm(State, Heroes, Catalog, Encounters);
		TestEqual(TEXT("Confirm launches encounter 1"), LaunchAct.Type, EBattleCampActionType::LaunchEncounter);
		TestEqual(TEXT("Launch index is 1"), LaunchAct.PrimaryIndex, 1);

		// Switch to SaveLoad -> Row 0 Slot 0 Sub 0 = SaveSlot, Sub 1 = LoadSlot
		Camp.SwitchTab(1);
		TestEqual(TEXT("Switched to SaveLoad"), Camp.GetActiveTab(), EBattleCampTab::SaveLoad);
		TestEqual(TEXT("Sub 0 triggers SaveSlot"), Camp.Confirm(State, Heroes, Catalog, Encounters).Type, EBattleCampActionType::SaveSlot);
		Camp.MoveSubOption(1, State, Heroes, Catalog, Encounters);
		TestEqual(TEXT("Sub 1 triggers LoadSlot"), Camp.Confirm(State, Heroes, Catalog, Encounters).Type, EBattleCampActionType::LoadSlot);
	});
}

BEGIN_DEFINE_SPEC(FBattleCampaignLoopSpec, "Ascendant.Game.Battle.CampaignLoop", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleCampaignLoopSpec)

void FBattleCampaignLoopSpec::Define()
{
	It(TEXT("completes Prologue levels to Lv 2 equips Lv 2 Chain Strike saves loads and launches Encounter 2"), [this]()
	{
		FScopedCampWorld TestWorld;
		if (!TestTrue(TEXT("Created camp world"), TestWorld.Create()))
		{
			return;
		}

		UBattleEncounterDefinition* Enc1 = AscendantTestFixtures::MakeTransientEncounter(1, 1, 17);
		Enc1->Enemies[0]->MaxHP = 40;
		Enc1->Enemies[0]->XPReward = 200;

		UChainStrikeDefinition* Chain2 = NewObject<UChainStrikeDefinition>(GetTransientPackage());
		Chain2->ChainId = TEXT("TwinFang_Loop");
		Chain2->DisplayName = FText::FromString(TEXT("Twin Fang"));
		FBeatSpec B1; B1.TargetTime = 0.70; B1.PerfectWindow = 0.05; B1.GoodWindow = 0.11; B1.DamageMultiplier = 1.2f; B1.SpiritGain = 20;
		Chain2->Beats = { B1 };
		Enc1->Party[0]->ChainStrikes.Add(Chain2);

		UBattleEncounterDefinition* Enc2 = AscendantTestFixtures::MakeTransientEncounter(1, 1, 29);
		Enc2->Party = Enc1->Party;
		Enc2->Enemies[0]->MaxHP = 500;
		Enc2->Enemies[0]->XPReward = 320;

		UBattleItemDefinition* Tonic = NewObject<UBattleItemDefinition>(GetTransientPackage());
		Tonic->ItemId = TEXT("SunleafTonic");
		Tonic->DisplayName = FText::FromString(TEXT("Sunleaf Tonic"));
		Tonic->Effect = EBattleConsumableEffect::HealHP;
		Tonic->Potency = 180;

		UCampaignDefinition* Campaign = NewObject<UCampaignDefinition>(GetTransientPackage());
		Campaign->AddItem(Tonic);
		Campaign->AddStartingItem(Tonic, 2);
		Campaign->AddHeroEntry(Enc1->Party[0], { Enc1->Party[0]->ChainStrikes[0], Chain2 }, { 1, 2 });
		Campaign->AddEncounterEntry(TEXT("OuterSteps"), FText::FromString(TEXT("Outer Steps")), 1, Enc1, { Tonic }, { 2 });
		Campaign->AddEncounterEntry(TEXT("ColonnadeWardens"), FText::FromString(TEXT("Colonnade Wardens")), 2, Enc2, {}, {});

		UAscendantCampaignSubsystem* Sub = TestWorld.GameInstance->GetSubsystem<UAscendantCampaignSubsystem>();
		Sub->SetSlotPrefixForTesting(TEXT("AscendantTest_Loop3A_"));
		Sub->DeleteSlot(0);
		Sub->InitializeWithDefinition(Campaign);

		ABattleDirector* Director = TestWorld.World->SpawnActor<ABattleDirector>();
		double FakeNow = 20.0;
		Director->Encounter = Enc1;
		Director->bUseCampaignState = true;
		Director->Pacing = FBattleEventPacing::Instant();
		Director->SetTimeSource([&FakeNow]() { return FakeNow; });
		TestTrue(TEXT("StartBattle succeeded"), Director->StartBattle());
		Director->ApplyAccessibility(0.0f, false, true);

		for (int32 Step = 0; Step < 20 && Director->GetFlowState() != EBattleFlowState::AwaitingCommand; ++Step)
		{
			FakeNow += 0.033;
			TestWorld.Tick(0.033f);
		}
		TestEqual(TEXT("Attack submitted"), Director->SubmitCommand(EBattleCommand::Attack, 1), ECommandResult::Ok);
		for (int32 Step = 0; Step < 40 && Director->GetFlowState() != EBattleFlowState::Finished; ++Step)
		{
			FakeNow += 0.10;
			TestWorld.Tick(0.033f);
		}

		TestEqual(TEXT("Battle finished in Victory"), Director->GetSimulation().GetPhase(), EBattlePhase::Victory);
		TestTrue(TEXT("Director recorded campaign Victory summary"), Director->HasCampaignVictorySummary());
		TestEqual(TEXT("Hero reached Lv 2"), Sub->GetState().Party[0].Level, 2);
		TestTrue(TEXT("Pouch gained dropped Tonics to 4"), FBattleProgression::TotalPouchCount(Sub->GetState().Inventory) == 4);

		TestTrue(TEXT("Equip Lv 2 TwinFang_Loop"), Sub->EquipHeroChainStrike(0, TEXT("TwinFang_Loop")));
		TestTrue(TEXT("Save to slot 0"), Sub->SaveToSlot(0));
		Sub->StartNewCampaign();
		TestEqual(TEXT("Reset to Lv 1"), Sub->GetState().Party[0].Level, 1);
		TestTrue(TEXT("Reload slot 0"), Sub->LoadFromSlot(0));
		TestEqual(TEXT("Restored Lv 2"), Sub->GetState().Party[0].Level, 2);

		TestTrue(TEXT("Launch Encounter 2 (ColonnadeWardens)"), Director->LaunchCampaignEncounter(1));
		TestEqual(TEXT("Active combatant uses TwinFang_Loop"), Director->GetSimulation().GetCombatant(0).Setup.ChainStrike.Id, FName(TEXT("TwinFang_Loop")));

		Sub->DeleteSlot(0);
	});
}

#endif
```

In `Source/AscendantGame/Private/Tests/BattleOptionsModelTests.cpp`:
- Update existing row counts (`NumRows = 10`: `RetreatToCamp = 8`, `Close = 9`) and verify that `RetreatToCamp` is skipped by `MoveSelection` when `bInCanRetreatToCamp == false` (default) and returns `EBattleOptionsAction::RetreatToCamp` when `bInCanRetreatToCamp == true`.

- [ ] **Step 2: Run build to verify RED**

Run: `scripts/build.sh`
Expected: FAIL because `BattleCampModel.h` and `EBattleOptionRow::RetreatToCamp` do not exist yet.

- [ ] **Step 3: Implement `BattleCampModel`, `BattleCampWidget`, upgraded `BattleResultsWidget`, 10-row `BattleOptionsModel`/`Widget`, `BattleHUDWidget`, and `BattlePlayerController` routing**

1. Create `Source/AscendantGame/Public/UI/BattleCampModel.h` & `Private/UI/BattleCampModel.cpp`:
   - 4 tabs (`PartyChains`, `PouchRest`, `Encounters`, `SaveLoad`).
   - `SwitchTab(int32 Delta)` wraps across `0..3` and resets `SelectedRow = 0`, `SelectedSubIndex = 0`.
   - `MoveRow(int32 Delta, ...)` navigates heroes (`PartyChains`), `[Rest at Camp, Pouch Slot 0..N-1]` (`PouchRest`), encounters (`Encounters`), or `[Slot 0, Slot 1, Slot 2, New Campaign]` (`SaveLoad`).
   - `MoveSubOption(int32 Delta, ...)` cycles Chain Strikes on selected hero (`PartyChains`), target hero on selected heal item (`PouchRest`), or `[Save, Load]` on selected slot (`SaveLoad`).
   - `Confirm(...)` returns the exact `FBattleCampAction` (`EquipChain`, `RestAtCamp`, `UseCampItem`, `LaunchEncounter`, `SaveSlot`, `LoadSlot`, `StartNewCampaign`, or `None` if locked/invalid).
2. Create `Source/AscendantGame/Public/UI/BattleCampWidget.h` & `Private/UI/BattleCampWidget.cpp`:
   - C++-constructed UMG panel (`USizeBox` 760px wide, `UBorder`, 4 clickable tab buttons, dynamic row pool, detail text block showing stats/Mastery/pouch count `X / 32`, status banner text block, and footer key hints).
3. Upgrade `UBattleResultsWidget` (`BattleResultsWidget.h/.cpp`):
   - Preserve `ShowVictory(int32 TotalXP)` and `ShowDefeat()` (1 button, 100% backward compatible with non-campaign callers).
   - Add `ShowCampaignVictory(const FVictorySummary& InSummary, const UCampaignDefinition* InCampaignDef, bool bInHasNextEncounter, int32 InSelectedButton)` (renders XP, level-ups, unlocked chains, mastery rank-ups, item drops / `Pouch Full`, and 3 buttons: `Next Encounter` [if available], `Camp & Party`, `Replay`) and `ShowCampaignDefeat(int32 InSelectedButton)` (2 buttons: `Retry`, `Camp & Party`).
4. Update `FBattleOptionsModel` / `UBattleOptionsWidget`:
   - `NumRows = 10`, `EBattleOptionRow::RetreatToCamp` at index `8`, `Close` at index `9`.
   - Add trailing `bool bInCanRetreatToCamp = false` on `Open(...)`; skip `RetreatToCamp` in `MoveSelection` when disabled; return `EBattleOptionsAction::RetreatToCamp` on `Confirm()` when enabled.
5. Update `UBattleHUDWidget` & `ABattlePlayerController`:
   - Add `UBattleCampWidget` inside `ModalLayer` (`ShowCamp`, `ShowCampaignResults`, `HideCamp`), and spawn `Popup_Revived` (`REVIVED +HP`) in `SpawnPopupForEvent` on `EBattleEventType::Revived`.
   - In `ABattlePlayerController`:
     - Add `EActiveModal::Camp`, `FBattleCampModel CampModel`, `int32 SelectedResultsButton = 0`.
     - When `MenuModel.Confirm` returns `Choice->Command == EBattleCommand::Item`, call `ActiveDirector->SubmitItemCommand(Choice->ItemSlotIndex, Choice->TargetIndex)`.
     - When `OptionsModel.Confirm()` returns `EBattleOptionsAction::RetreatToCamp`, close options and open `EActiveModal::Camp` (leaving pre-battle `FCampaignState` unmutated!).
     - Route `OnNavigate`, `HandleConfirm`, `HandleBack`, and mouse click handlers for multi-button Results and 4-tab `Camp` (`EquipHeroChainStrike`, `UseCampItem`, `RestAtCamp`, `LaunchCampaignEncounter`, `SaveToSlot`, `LoadFromSlot`, `StartNewCampaign`).

- [ ] **Step 4: Build and run tests to verify GREEN**

Run:
```bash
scripts/build.sh
scripts/test.sh Ascendant.Game.UI
scripts/test.sh Ascendant.Game.Battle.CampaignLoop
scripts/test.sh
```
Expected: Build succeeds with 0 warnings; all `Ascendant.*` specs PASS with 0 warnings.

- [ ] **Step 5: Commit**

```bash
git add Source/AscendantGame/Public/UI/BattleCampModel.h \
        Source/AscendantGame/Private/UI/BattleCampModel.cpp \
        Source/AscendantGame/Public/UI/BattleCampWidget.h \
        Source/AscendantGame/Private/UI/BattleCampWidget.cpp \
        Source/AscendantGame/Public/UI/BattleResultsWidget.h \
        Source/AscendantGame/Private/UI/BattleResultsWidget.cpp \
        Source/AscendantGame/Public/UI/BattleOptionsModel.h \
        Source/AscendantGame/Private/UI/BattleOptionsModel.cpp \
        Source/AscendantGame/Public/UI/BattleOptionsWidget.h \
        Source/AscendantGame/Private/UI/BattleOptionsWidget.cpp \
        Source/AscendantGame/Public/UI/BattleHUDWidget.h \
        Source/AscendantGame/Private/UI/BattleHUDWidget.cpp \
        Source/AscendantGame/Public/Game/BattlePlayerController.h \
        Source/AscendantGame/Private/Game/BattlePlayerController.cpp \
        Source/AscendantGame/Private/Tests/BattleOptionsModelTests.cpp \
        Source/AscendantGame/Private/Tests/BattleCampAndCampaignLoopTests.cpp
git commit -m "feat(ui): add rich Victory card 4-tab Camp menu RetreatToCamp option and controller routing"
```

---

### Task 6: Headless Content Seeding (`DA_Item_*`, Lv 4 Chains, New Enemies/Encounters, `DA_Campaign_Sanctum`), Content Tests & Docs

**Files:**
- Modify: `Content/Python/seed_battle_content.py:550-1015`
- Modify: `Source/AscendantGame/Private/Tests/BattleContentTests.cpp:1-30, 440-480`
- Modify: `README.md:1-155`
- Modify: `docs/playtest/battle-prototype-checklist.md:65-80`

**Interfaces:**
- Consumes: `UBattleItemDefinition`, `EBattleConsumableEffect`, `UCampaignDefinition` (`ClearAll`, `AddItem`, `AddStartingItem`, `AddHeroEntry`, `AddEncounterEntry`), `FBattleSetupBuilder::BuildForCampaign` (Task 3).
- Produces:
  - `/Game/Battle/Items/DA_Item_{SunleafTonic,StarwellElixir,CinderDraught,DawnsparkBalm,SanctumMist}`
  - `/Game/Battle/ChainStrikes/DA_Chain_{AetherSpiral,TitanSunder}` wired onto `DA_Hero_Iselle` and `DA_Hero_Brannoc`
  - `/Game/Battle/Enemies/DA_Enemy_{AshenHalberdier,ObsidianJuggernaut,AstralArchon,EclipseWisp}`
  - `/Game/Battle/Encounters/DA_Encounter_{SanctumWardens,AstralVanguard}`
  - `/Game/Battle/Campaign/DA_Campaign_Sanctum`
  - Content validation specs + updated `README.md` & `docs/playtest/battle-prototype-checklist.md` §14.

- [ ] **Step 1: Add failing Slice 3A content validation spec to `BattleContentTests.cpp`**

In `Source/AscendantGame/Private/Tests/BattleContentTests.cpp`:
1. Include `"Data/BattleCampaignDefinitions.h"` and `"BattleProgression.h"`.
2. Add a new `It(...)` inside `FBattleContentSpec::Define()` (ZERO dots `.` in the `It` leaf string!):

```cpp
	It(TEXT("loads DA_Campaign_Sanctum five consumables nine Chain Strikes and three escalating encounters valid through Lv 10"), [this]()
	{
		const UCampaignDefinition* Campaign = LoadObject<UCampaignDefinition>(
			nullptr,
			TEXT("/Game/Battle/Campaign/DA_Campaign_Sanctum.DA_Campaign_Sanctum"));
		if (!TestNotNull(TEXT("DA_Campaign_Sanctum loaded"), Campaign))
		{
			return;
		}

		TestEqual(TEXT("Campaign has 3 heroes"), Campaign->Heroes.Num(), 3);
		TestEqual(TEXT("Campaign has 5 consumable items"), Campaign->Items.Num(), 5);
		TestEqual(TEXT("Campaign has 3 escalating encounters"), Campaign->Encounters.Num(), 3);

		for (int32 HeroIdx = 0; HeroIdx < Campaign->Heroes.Num(); ++HeroIdx)
		{
			const FHeroCampaignEntry& Entry = Campaign->Heroes[HeroIdx];
			TestNotNull(FString::Printf(TEXT("Campaign hero %d valid"), HeroIdx), Entry.Hero.Get());
			TestEqual(FString::Printf(TEXT("Campaign hero %d has 3 Chain Strike unlocks"), HeroIdx), Entry.ChainUnlocks.Num(), 3);
			if (Entry.ChainUnlocks.Num() == 3)
			{
				TestEqual(TEXT("Chain 0 unlocks at Lv 1"), Entry.ChainUnlocks[0].UnlockLevel, 1);
				TestEqual(TEXT("Chain 1 unlocks at Lv 2"), Entry.ChainUnlocks[1].UnlockLevel, 2);
				TestEqual(TEXT("Chain 2 unlocks at Lv 4"), Entry.ChainUnlocks[2].UnlockLevel, 4);
			}
		}

		TArray<FHeroCampaignSpec> HeroSpecs;
		TArray<FBattleItemSpec> Catalog;
		TArray<FBattleInventorySlot> StartInv;
		TArray<FEncounterCampaignSpec> EncSpecs;
		Campaign->BuildCoreSpecs(HeroSpecs, Catalog, StartInv, EncSpecs);
		TestEqual(TEXT("Starting pouch has 9 total items"), FBattleProgression::TotalPouchCount(StartInv), 9);

		// Validate all 3 encounters at Lv 1, Lv 2, Lv 4, and Lv 10 with Timing Assist on and off
		const int32 TestLevels[] = { 1, 2, 4, 10 };
		for (int32 EncIdx = 0; EncIdx < Campaign->Encounters.Num(); ++EncIdx)
		{
			const UBattleEncounterDefinition* Enc = Campaign->Encounters[EncIdx].Encounter;
			if (!TestNotNull(FString::Printf(TEXT("Campaign encounter %d valid"), EncIdx), Enc))
			{
				continue;
			}
			for (int32 TestLv : TestLevels)
			{
				FCampaignState State = FBattleProgression::MakeInitialState(HeroSpecs, StartInv);
				for (int32 H = 0; H < State.Party.Num(); ++H)
				{
					State.Party[H].Level = TestLv;
					State.Party[H].XP = FBattleProgression::XPForLevel(TestLv);
					State.Party[H].CurrentHP = FBattleProgression::ComputeScaledStats(HeroSpecs[H].BaseStats, TestLv).MaxHP;
					// Equip highest unlocked chain for this level
					for (const FChainUnlockEntry& CE : HeroSpecs[H].Chains)
					{
						if (TestLv >= CE.UnlockLevel)
						{
							State.Party[H].EquippedChainId = CE.ChainId;
						}
					}
				}

				FBattleSettings Settings;
				Settings.Seed = 11 + EncIdx;
				Settings.bTimingAssist = true;
				FBattleSetup Setup;
				TArray<FString> Errors;
				TestTrue(
					FString::Printf(TEXT("Enc %d valid at Lv %d with Timing Assist"), EncIdx, TestLv),
					FBattleSetupBuilder::BuildForCampaign(*Enc, *Campaign, State, Settings, Setup, Errors));
				TestEqual(FString::Printf(TEXT("Enc %d Lv %d zero errors"), EncIdx, TestLv), Errors.Num(), 0);
			}
		}
	});
```

- [ ] **Step 2: Build and run `Ascendant.Game.Content` before seeding to verify RED**

Run: `scripts/build.sh && scripts/test.sh Ascendant.Game.Content`
Expected: FAIL because `DA_Campaign_Sanctum`, `DA_Item_*`, `DA_Chain_AetherSpiral`, `DA_Chain_TitanSunder`, and the 2 new encounters are not seeded yet.

- [ ] **Step 3: Extend `Content/Python/seed_battle_content.py` to seed items, Lv 4 chains, enemy variants, encounters, and `DA_Campaign_Sanctum`**

In `Content/Python/seed_battle_content.py`:
1. Add `seed_item(asset_name, item_id, display_name, description, effect_enum, potency)` creating `/Game/Battle/Items/<asset_name>` (`unreal.BattleItemDefinition`):
   - `DA_Item_SunleafTonic` (`SunleafTonic`, `"Sunleaf Tonic"`, `"Restores 180 HP to one ally."`, `unreal.BattleConsumableEffect.HEAL_HP`, `180`)
   - `DA_Item_StarwellElixir` (`StarwellElixir`, `"Starwell Elixir"`, `"Restores 420 HP to one ally."`, `unreal.BattleConsumableEffect.HEAL_HP`, `420`)
   - `DA_Item_CinderDraught` (`CinderDraught`, `"Cinder Draught"`, `"Restores 50 Spirit to one ally."`, `unreal.BattleConsumableEffect.RESTORE_SPIRIT`, `50`)
   - `DA_Item_DawnsparkBalm` (`DawnsparkBalm`, `"Dawnspark Balm"`, `"Revives a fallen ally with 50% HP."`, `unreal.BattleConsumableEffect.REVIVE_ALLY`, `50`)
   - `DA_Item_SanctumMist` (`SanctumMist`, `"Sanctum Mist"`, `"Restores 160 HP to all living allies."`, `unreal.BattleConsumableEffect.PARTY_HEAL_HP`, `160`)
2. Seed the 2 new Lv 4 Chain Strikes (mathematically verified zero overlap at `1.5×` Timing Assist):
   - `aether_spiral = seed_chain_strike("DA_Chain_AetherSpiral", "AetherSpiral", "Aether Spiral", [(0.78, 0.045, 0.10, 0.68, 5), (1.16, 0.045, 0.10, 0.72, 5), (1.54, 0.040, 0.10, 0.76, 6), (1.92, 0.040, 0.095, 0.82, 6), (2.30, 0.040, 0.095, 0.90, 7), (2.72, 0.040, 0.095, 1.12, 9)])` -> wire `[needle_dance, gale_thread, aether_spiral]` on `DA_Hero_Iselle`.
   - `titan_sunder = seed_chain_strike("DA_Chain_TitanSunder", "TitanSunder", "Titan Sunder", [(0.92, 0.055, 0.13, 0.90, 9), (1.52, 0.055, 0.13, 1.00, 9), (2.12, 0.050, 0.12, 1.15, 10), (2.76, 0.050, 0.12, 1.45, 12)])` -> wire `[anvil_drop, quarry_breaker, titan_sunder]` on `DA_Hero_Brannoc`.
3. Seed 4 enemy variants for the Lv 2 and Lv 4 encounters:
   - `ashen_halberdier`: `(460, 42, 15, 11)`, weights `(0.70, 0.30, 0.0, 0.15)`, `XP = 95`, `HUMANOID`, `anim_sets["Humanoid"]`, `weapons["SM_Weapon_RapierLance"]`, tint `(0.48, 0.50, 0.58)`, scale `1.04`.
   - `obsidian_juggernaut`: `(960, 62, 28, 6)`, weights `(0.40, 0.45, 0.15, 0.0)`, `XP = 130`, `BRUTE`, `anim_sets["Brute"]`, tint `(0.24, 0.22, 0.30)`, scale `1.24`.
   - `astral_archon`: `(780, 68, 22, 14)`, weights `(0.45, 0.35, 0.20, 0.30)`, `XP = 260`, `WISP`, `anim_sets["Wisp"]`, tint `(0.92, 0.72, 0.28)`, scale `1.18`.
   - `eclipse_wisp`: `(440, 52, 14, 16)`, weights `(0.65, 0.15, 0.20, 0.25)`, `XP = 130`, `WISP`, `anim_sets["Wisp"]`, tint `(0.32, 0.18, 0.56)`, scale `1.06`.
4. Seed `DA_Encounter_SanctumWardens` (`[ashen_halberdier, obsidian_juggernaut, ashen_halberdier]`, `320 XP`, linked to `juice_theme` + `arena_theme`) and `DA_Encounter_AstralVanguard` (`[obsidian_juggernaut, astral_archon, eclipse_wisp]`, `520 XP`, linked to `juice_theme` + `arena_theme`).
5. Seed `/Game/Battle/Campaign/DA_Campaign_Sanctum` (`unreal.CampaignDefinition`) via `clear_all()`, `add_item(...)`, `add_starting_item(...)` (`4× SunleafTonic, 2× CinderDraught, 2× DawnsparkBalm, 1× SanctumMist`), `add_hero_entry(...)` (`[1, 2, 4]` for Rhen, Iselle, Brannoc), and `add_encounter_entry(...)` (`OuterSteps` drops `2× SunleafTonic + 1× CinderDraught`; `ColonnadeWardens` drops `1× StarwellElixir + 1× DawnsparkBalm`; `ShatteredDaisVanguard` drops `1× SanctumMist + 1× StarwellElixir`).

- [ ] **Step 4: Update `README.md` and `docs/playtest/battle-prototype-checklist.md`**

1. In `README.md`: document Slice 3A's campaign progression (`Lv 1..10`, `Lv 1/2/4` Chain Strike unlocks, persistent Mastery ranks, 5 consumables + 32-item Pouch, in-battle `Item` command + `Revive`, 3 escalating Sanctum encounters, 4-tab Camp & Party menu, and 3-slot Save/Load).
2. In `docs/playtest/battle-prototype-checklist.md`: append **§14. Party Progression, Consumable Pouch, Camp Menu & Save/Load** covering:
   - In-battle **Item** sub-menu (`Sunleaf Tonic`, `Cinder Draught`, `Dawnspark Balm` reviving a KO'd hero from `DefeatCollapse` back to `Idle`, `Sanctum Mist`),
   - Victory reward summary (`200 XP -> Lv 2`, stat gains, `Twin Fang` / `Gale Thread` / `Quarry Breaker` unlock lines, item drops & `32/32` cap),
   - 4-tab **Camp & Party** modal (`Party & Chains` loadout equip, `Pouch & Rest` healing & `100% HP` rest, `Encounters` unlock progression across all 3 tiers, `Save / Load` across Slots 1–3 + **Retreat to Camp** in Options).

- [ ] **Step 5: Seed twice, clean untouched binary timestamps, run all verification suites, and commit**

Run:
```bash
scripts/build.sh
scripts/seed-content.sh
scripts/seed-content.sh
git checkout -- Content/Greybox Content/Audio Content/VFX Content/Weapons Content/Characters Content/Battle/AnimSets Content/Environment Content/Cinematics Content/Maps
python3 -B -m unittest Content/Python/test_synth_battle_arena.py -v
python3 -B -m unittest Content/Python/test_synth_battle_skeletal.py -v
scripts/test.sh
scripts/test.sh ArenaE2E
git status --short
git lfs status
```
Expected:
- Both `scripts/seed-content.sh` runs print `SEED OK` with 0 errors.
- Both Python `unittest` suites pass.
- `scripts/test.sh` runs all `Ascendant.BattleCore.*` and `Ascendant.Game.*` specs with **0 failures** and **0 warnings**.
- `scripts/test.sh ArenaE2E` (`ArenaE2E.AutoPlay.FullBattle`) PASSES with **0 warnings**.
- All new/updated `.uasset` files are tracked under Git LFS (`LFS:` in `git lfs status`); `Intermediate/` and `Saved/` remain untracked.

Commit:
```bash
git add Content/Python/seed_battle_content.py \
        Source/AscendantGame/Private/Tests/BattleContentTests.cpp \
        README.md \
        docs/playtest/battle-prototype-checklist.md \
        Content/Battle/
git commit -m "feat(content): seed Slice 3A consumables Lv 4 Chain Strikes encounters and DA_Campaign_Sanctum"
```
