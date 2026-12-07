# Party Progression, Consumable Pouch, Camp Menu & Save/Load (Slice 3A) — Design Spec

- **Date:** 2026-12-06
- **Project (working title):** Ascendant
- **Sub-project:** 3A of N — Campaign Backbone: Party Progression, In-Battle Consumables, Camp Loadout & Multi-Slot Save/Load
- **Depends on:** Sub-project 1 (`BattleCore` + `AscendantGame`) and Slices 2A–2C (`01c57e8` on `main`)
- **Status:** Drafted from approved brainstorming decisions, pending written-spec review

## 1. Goal & Scope

Transform `Ascendant` from a standalone single-encounter battle room into a persistent multi-encounter JRPG campaign loop featuring **deterministic in-battle and camp Consumable Items (`Item` command + 32-item Pouch)**, **Hero XP & Level-Ups (`Lv 1..10`)**, **per-hero Level-Gated Chain Strike unlocks (`Lv 1 / Lv 2 / Lv 4`) + persistent Mastery Ranks (`Rank 1..4`)**, **3 escalating Sanctum encounters with item drop tables**, a **4-tab Camp & Party modal**, and **3-slot `USaveGame` Save/Load**—built on a pure-C++ `BattleCore` progression/consumables engine and a `UAscendantCampaignSubsystem` (`UGameInstanceSubsystem`) state store ready for 3D Field Exploration (`Slice 3B`).

### In Scope (Slice 3A)
- **Pure-C++ `BattleCore` Consumables & Carry-Over (`Core`-only):**
  - `FCombatantSetup::InitialHP` (`INDEX_NONE` defaults to `Stats.MaxHP`) and `InitialSpirit` (`0..100`) so carried-over party HP and Spirit enter battles cleanly.
  - 4 consumable item effect types (`EBattleItemEffect`: `HealHP`, `RestoreSpirit`, `ReviveAlly`, `PartyHealHP`), `FBattleItemSpec`, `FBattleInventorySlot`, `BattleRules::MaxPouchItems = 32`, and `FBattleSimulation::UseItem(int32 SlotIndex, int32 TargetIndex)` emitting `EBattleEventType::ItemUsed` and `EBattleEventType::Revived` (plus `Healed` / `SpiritChanged`).
  - `FBattleTurnTimeline::SetAlive(Index, false)` zeroes `Initiative` so revived allies re-enter the turn timeline cleanly from `0` initiative.
- **Pure-C++ `BattleCore` Campaign & Progression Engine (`FBattleProgression`):**
  - `FCampaignState`, `FHeroProgressState`, `FHeroCampaignSpec`, `FEncounterCampaignSpec`, and `FVictorySummary` driving `Lv 1..10` XP thresholds, deterministic stat growth (`+8%` base `MaxHP/Attack/Defense` per level above 1 + `+1 Speed` on even levels), `Lv 1 / Lv 2 / Lv 4` Chain Strike unlock checks, persistent per-strike completion counts (`10 / 25 / 50` Mastery ranks), post-Victory `1 HP` KO revival + HP/SP carry-over + item drops capped at `32` pouch items, Camp item usage, and **Camp Rest** (`100% MaxHP` recovery).
- **Seeded Content Roster (`scripts/seed-content.sh`):**
  - **5 Consumable Item DataAssets (`/Game/Battle/Items/DA_Item_*`):** `Sunleaf Tonic` (`+180 HP`), `Starwell Elixir` (`+420 HP`), `Cinder Draught` (`+50 SP`), `Dawnspark Balm` (revives `0 HP` ally at `50% MaxHP`), and `Sanctum Mist` (`+160 HP` party-wide).
  - **2 Capstone Lv 4 Chain Strikes:** `DA_Chain_AetherSpiral` (Iselle, 6 quick beats) and `DA_Chain_TitanSunder` (Brannoc, 4 heavy beats), giving all 3 heroes a complete `[Lv 1, Lv 2, Lv 4]` 3-strike progression.
  - **2 Additional Escalating Encounters:** `DA_Encounter_SanctumWardens` (Lv 2, `320 XP`) and `DA_Encounter_AstralVanguard` (Lv 4, `520 XP`), wired alongside `DA_Encounter_Prologue` (`200 XP`) into `/Game/Battle/Campaign/DA_Campaign_Sanctum` (`UCampaignDefinition`).
- **`AscendantGame` Campaign Subsystem, Save/Load, Battle `Item` Command & Camp UI:**
  - `UAscendantCampaignSubsystem` (`UGameInstanceSubsystem`) + `UAscendantSaveGame` (`USaveGame`, `SaveVersion = 1`, 3 slots `0..2` with injectable test slot prefix).
  - Opt-in `ABattleDirector::bUseCampaignState` (enabled by `AAscendantBattleGameMode` when not in `bAutoPlay`, keeping standalone test directors and `ArenaE2E` 100% isolated).
  - 4-command battle menu (`Attack / Defend / Item / Ascend`) with `ChooseItem` -> `ChooseAllyTarget` sub-menus, plus `ItemUsed` / `Revived` presentation (`ABattleCombatantActor` stands back up from `DefeatCollapse` into `Idle`, plays `Heal` audio + `HealShimmer` Niagara burst, and spawns `REVIVED +HP` popup).
  - Upgraded `UBattleResultsWidget` (showing XP, Level-Ups, Chain Strike unlocks, Mastery rank-ups, and Item drops + **Next Encounter** / **Camp & Party** / **Replay or Retry**) + 4-tab C++ UMG `UBattleCampWidget` (`Party & Chains`, `Pouch & Rest`, `Encounters`, `Save / Load`), plus a **Retreat to Camp** row in Options when `bUseCampaignState` is active.

### Out of Scope (Deferred to Slice 3B+)
- 3D third-person field exploration (`L_SanctumApproach`), world chests/beacons, and field-to-battle screen-shatter transitions (`Slice 3B`).
- Weapon/armor stat equipment slots, elemental affinities, status ailments, and shopkeepers/currency.

## 2. Constraints

- **100% original IP:** All item names (`Sunleaf Tonic`, `Starwell Elixir`, `Cinder Draught`, `Dawnspark Balm`, `Sanctum Mist`), Chain Strikes (`Aether Spiral`, `Titan Sunder`), encounters, UI copy, and identifiers are 100% original.
- **`BattleCore` purity:** `Source/BattleCore/` remains strictly `Core`-only (`PublicDependencyModuleNames = { "Core" }`, `bUseUnity = false`, `bWarningsAsErrors = true`) with zero `Engine` or `UObject` includes.
- **Zero Blueprint graphs & zero extra `.uproject` plugins:** All UI (`UBattleCampWidget`, `UBattleResultsWidget`, `UBattleCommandMenuWidget`) and subsystems are pure C++ UMG/Slate and Engine classes.
- **Compiler, GC & Test Discipline:** `bWarningsAsErrors = true` across all modules; Epic C++ Coding Standard (`F`/`U`/`A`/`E`/`b`/`In` prefixes, `TObjectPtr` on `UPROPERTY` pointers, `UPROPERTY(Transient)` GC roots, zero `-Wshadow`, zero `UE_DEPRECATED` calls); `-nosound -nullrhi` automation tests emit zero warnings (`bElevateLogWarningsToErrors = true`); zero dots (`.`) inside `Describe(...)` or `It(...)` leaf strings.
- **Backward Test Isolation:** Existing standalone `ABattleDirector` unit tests and `ArenaE2E.AutoPlay.FullBattle` run without cross-test campaign mutation (`bUseCampaignState = false` unless enabled), and automated `USaveGame` tests use a dedicated test slot prefix and clean up their `.sav` files on teardown.

## 3. Architecture

```mermaid
flowchart LR
  subgraph Core["BattleCore (Core-only C++)"]
    Sim["FBattleSimulation (UseItem + CarryOver)"]
    Prog["FBattleProgression (XP, Unlocks, Pouch, Rest)"]
  end
  subgraph Data["AscendantGame Data & Persistence"]
    CD["UCampaignDefinition + UBattleItemDefinition"]
    Sub["UAscendantCampaignSubsystem (FCampaignState)"]
    Save["UAscendantSaveGame (Slots 0..2)"]
  end
  subgraph Runtime["AscendantGame Runtime & UI"]
    Dir["ABattleDirector + FBattleFlow"]
    Cmd["FBattleCommandMenuModel (Attack/Defend/Item/Ascend)"]
    Res["UBattleResultsWidget (Victory Rewards & Drops)"]
    Camp["FBattleCampModel + UBattleCampWidget (4 Tabs)"]
  end
  CD --> Sub
  Sub <--> Save
  Sub <--> Prog
  Sub --> Dir
  Dir --> Sim
  Cmd --> Dir
  Dir --> Res
  Res & Sub <--> Camp
```

### 3.1 `BattleCore` Consumables & Simulation Extensions
- **`BattleTypes.h`:**
  - `BattleRules::MaxPouchItems = 32` and `BattleRules::MaxHeroLevel = 10`.
  - `enum class EBattleItemEffect : uint8 { HealHP, RestoreSpirit, ReviveAlly, PartyHealHP };`
  - `struct FBattleItemSpec { FName Id; EBattleItemEffect Effect = EBattleItemEffect::HealHP; int32 Potency = 0; };`
    - `HealHP` / `PartyHealHP`: `Potency` = flat HP restored (`1..MaxHP - HP`).
    - `RestoreSpirit`: `Potency` = flat SP restored (`1..MaxSpirit - Spirit`).
    - `ReviveAlly`: `Potency` = percentage of `MaxHP` restored (`1..100`, e.g., `50` -> `FMath::Max(1, FMath::RoundToInt(Stats.MaxHP * 0.50f))`).
  - `struct FBattleInventorySlot { FName ItemId; int32 Quantity = 0; };`
  - `FCombatantSetup` adds `int32 InitialHP = INDEX_NONE;` (`INDEX_NONE` -> `Stats.MaxHP`; otherwise validated `1..Stats.MaxHP`) and `int32 InitialSpirit = 0;` (`0..MaxSpirit`).
  - `FBattleSetup` adds `TArray<FBattleItemSpec> ItemCatalog;` and `TArray<FBattleInventorySlot> Inventory;`.
- **`BattleEvents.h`:**
  - `EBattleEventType::ItemUsed` (`Source = acting hero`, `Target = target hero or INDEX_NONE for PartyHealHP`, `Index = ItemCatalog index`)
  - `EBattleEventType::Revived` (`Source = acting hero`, `Target = revived hero`, `Amount = HP restored`)
- **`BattleSimulation.h/.cpp` & `BattleSetupValidator.cpp`:**
  - `ECommandResult` adds `InvalidItem`.
  - `FBattleSetupValidator` validates `ItemCatalog` (unique non-`None` `Id`s, `Potency > 0`, `ReviveAlly` `Potency <= 100`), `Inventory` (`Quantity > 0`, valid `ItemId` in `ItemCatalog`, total `Quantity <= BattleRules::MaxPouchItems`), and `InitialHP` / `InitialSpirit` bounds.
  - `FBattleSimulation::GetInventory() const` and `const FBattleItemSpec* FindItemSpec(FName InItemId) const` expose live battle stock to UI models.
  - `FBattleSimulation::CanUseItemOnTarget(int32 InSlotIndex, int32 InTargetIndex) const` and `ECommandResult UseItem(int32 InSlotIndex, int32 InTargetIndex)`:
    - Requires `Phase == EBattlePhase::AwaitingCommand` (`WrongPhase` otherwise) and valid `InSlotIndex` (`InvalidItem`).
    - Target rules (`InvalidTarget` on mismatch, consuming nothing):
      - `HealHP`: `InTargetIndex` is a living party combatant with `HP < Stats.MaxHP`.
      - `RestoreSpirit`: `InTargetIndex` is a living, non-Ascended party combatant with `Spirit < MaxSpirit`.
      - `ReviveAlly`: `InTargetIndex` is a defeated (`HP == 0`) party combatant (`Timeline.SetAlive(InTargetIndex, true)` restores turn eligibility at `Initiative = 0`).
      - `PartyHealHP`: `InTargetIndex == INDEX_NONE` (or any party index) and at least one living party combatant has `HP < Stats.MaxHP`.
    - Decrements `Inventory[InSlotIndex].Quantity` (removing the slot when `Quantity == 0`), emits `ItemUsed`, applies & emits `Revived` / `Healed` / `SpiritChanged`, and calls `EndPartyTurn(/*bCountAscensionTurn=*/true)`.

### 3.2 Pure-C++ `FBattleProgression` (`Source/BattleCore/Public/BattleProgression.h`)
- **Level Curve & Stat Scaling:**
  - Cumulative XP table for `Lv 1..10`: `{ 0, 150, 360, 650, 1020, 1480, 2040, 2700, 3480, 4380 }`.
  - `ComputeScaledStats(BaseStats, Level)`: for `L = Clamp(Level, 1, 10)` and `LvlDelta = L - 1`:
    - `Scale = 1.0 + 0.08 * LvlDelta`
    - `MaxHP = RoundToInt(BaseStats.MaxHP * Scale)`
    - `Attack = RoundToInt(BaseStats.Attack * Scale)`
    - `Defense = RoundToInt(BaseStats.Defense * Scale)`
    - `Speed = BaseStats.Speed + (LvlDelta / 2)`
- **Campaign State & Operations:**
  - `FChainUnlockEntry { FName ChainId; int32 UnlockLevel = 1; }`
  - `FHeroCampaignSpec { FName HeroId; FCombatantStats BaseStats; TArray<FChainUnlockEntry> Chains; }`
  - `FEncounterDropSpec { FName ItemId; int32 Quantity = 1; }`
  - `FEncounterCampaignSpec { FName EncounterId; int32 RecommendedLevel = 1; TArray<FEncounterDropSpec> GuaranteedDrops; }`
  - `FHeroProgressState { FName HeroId; int32 Level = 1; int32 XP = 0; int32 CurrentHP = 1; int32 CurrentSpirit = 0; FName EquippedChainId; TMap<FName, int32> ChainCompletions; }`
  - `FCampaignState { TArray<FHeroProgressState> Party; TArray<FBattleInventorySlot> Inventory; TSet<FName> ClearedEncounters; int32 ActiveEncounterIndex = 0; }`
  - Pure-C++ methods on `FBattleProgression`:
    - `MakeInitialState(...)`: initializes Lv 1 heroes at full `MaxHP`, `0 SP`, starter `Lv 1` Chain Strike equipped, and starting pouch (`4× SunleafTonic`, `2× CinderDraught`, `2× DawnsparkBalm`, `1× SanctumMist` = `9/32`).
    - `GetMasteryRank(int32 InCompletions)`: returns `1..4` (`0..9 -> 1`, `10..24 -> 2`, `25..49 -> 3`, `50+ -> 4`).
    - `IsChainUnlocked(const FHeroCampaignSpec&, const FHeroProgressState&, FName InChainId)` and `EquipChainStrike(...)`.
    - `ApplyBattleVictory(FCampaignState&, const TArray<FHeroCampaignSpec>&, const FBattleSimulation&, int32 EarnedXP, const TArray<FEncounterDropSpec>& Drops, FName ClearedEncounterId, FVictorySummary& OutSummary)`:
      - Syncs each party combatant's post-battle `ChainStrikeCompletions` (recording Mastery rank-ups in `OutSummary`).
      - Revives any `0 HP` party member to `1 HP`; preserves living `HP` and `Spirit`.
      - Adds `EarnedXP`, computes multi-level-ups (`OldLevel -> NewLevel`), adds `MaxHP` growth delta to `CurrentHP`, and records newly unlocked Chain Strikes (`Lv 2`, `Lv 4`) in `OutSummary`.
      - Adds `Drops` up to `BattleRules::MaxPouchItems = 32` total pouch units, recording granted vs. overflow counts in `OutSummary`.
      - Marks `ClearedEncounterId` in `ClearedEncounters` (unlocking the next encounter tier).
    - `UseCampItem(FCampaignState&, ...)` (supports `HealHP` and `PartyHealHP` out of battle without wasting items at full HP) and `RestAtCamp(FCampaignState&, ...)` (restores all heroes to `100% MaxHP`).
    - `SanitizeLoadedState(...)`: clamps corrupted/out-of-range save values safely against current specs.

### 3.3 Seeded Assets & Encounter Progression (`scripts/seed-content.sh`)
- **5 Consumable Items (`/Game/Battle/Items/`):**
  - `DA_Item_SunleafTonic` (`SunleafTonic`, `HealHP`, `180`, `"Restores 180 HP to one ally"`)
  - `DA_Item_StarwellElixir` (`StarwellElixir`, `HealHP`, `420`, `"Restores 420 HP to one ally"`)
  - `DA_Item_CinderDraught` (`CinderDraught`, `RestoreSpirit`, `50`, `"Restores 50 Spirit to one ally"`)
  - `DA_Item_DawnsparkBalm` (`DawnsparkBalm`, `ReviveAlly`, `50`, `"Revives a fallen ally with 50% HP"`)
  - `DA_Item_SanctumMist` (`SanctumMist`, `PartyHealHP`, `160`, `"Restores 160 HP to all living allies"`)
- **2 New Lv 4 Capstone Chain Strikes (`/Game/Battle/ChainStrikes/`):**
  - `DA_Chain_AetherSpiral` (Iselle, 6 beats, validated with `×1.5` Timing Assist)
  - `DA_Chain_TitanSunder` (Brannoc, 4 heavy beats, validated with `×1.5` Timing Assist)
- **3 Sanctum Encounters & Additional Enemy Variants:**
  1. `DA_Encounter_Prologue` (**Outer Steps**, Lv 1, `200 XP` total: `Husk Sentry` `40 XP` + `Ironhide Brute` `90 XP` + `Mirror Wisp` `70 XP`; drops `2× SunleafTonic`, `1× CinderDraught`)
  2. `DA_Encounter_SanctumWardens` (**Colonnade Wardens**, Lv 2, `320 XP` total: `2× Ashen Halberdier` + `1× Obsidian Juggernaut`; drops `1× StarwellElixir`, `1× DawnsparkBalm`)
  3. `DA_Encounter_AstralVanguard` (**Shattered Dais Vanguard**, Lv 4, `520 XP` total: `Obsidian Juggernaut` + `Astral Archon` + `Eclipse Wisp`; drops `1× SanctumMist`, `1× StarwellElixir`)
- **`/Game/Battle/Campaign/DA_Campaign_Sanctum` (`UCampaignDefinition`):** Links the 3 hero specs + `[Lv 1, Lv 2, Lv 4]` Chain Strike unlock lists, the 5 `UBattleItemDefinition`s, starting pouch, and the 3 ordered encounters.

### 3.4 `AscendantGame` Subsystem, Save/Load, Battle `Item` Flow & Camp UI
- **`UAscendantCampaignSubsystem` & `UAscendantSaveGame` (`Public/Campaign/`):**
  - Automatically loads `DA_Campaign_Sanctum` (if packaged) on `Initialize` and creates a fresh Lv 1 `FCampaignState` (or accepts an explicit `InitializeWithDefinition(UCampaignDefinition*)` in unit tests).
  - `BuildEncounterSetup(const UBattleEncounterDefinition&, const FBattleSettings&, FBattleSetup&, TArray<FString>&)`: builds `FBattleSetup` overlaid with each hero's scaled stats, `InitialHP`, `InitialSpirit`, equipped `UChainStrikeDefinition`, `ChainStrikeCompletions`, `ItemCatalog`, and live `Inventory` (validating all unlocked chains under `Timing Assist`).
  - `RecordBattleVictory(const FBattleSimulation&, int32 EarnedXP, FName EncounterId, FVictorySummary& OutSummary)` updates `FCampaignState` via `FBattleProgression::ApplyBattleVictory`.
  - **3-Slot Save/Load (`Slots 0..2`):** `SaveToSlot(int32 SlotIndex)`, `LoadFromSlot(int32 SlotIndex)`, `DeleteSlot(int32 SlotIndex)`, `GetSlotSummary(int32 SlotIndex)` (`bOccupied`, `SavedTimestampUtc`, `LeadHeroLevel`, `ClearedEncounterCount`, `PouchItemCount`, `ActiveEncounterName`), plus `SetSlotPrefixForTesting(const FString&)`.
- **Battle `Item` Menu & Presentation:**
  - `EBattleCommand` adds `Item`; `FBattleFlow::SubmitItemCommand(int32 InSlotIndex, int32 InTargetIndex)` & `ABattleDirector::SubmitItemCommand(int32 InSlotIndex, int32 InTargetIndex)` forward to `Simulation.UseItem(...)` (and if `bUseCampaignState` is active, live pouch consumption is captured on Victory; on Defeat/Retry, campaign state stays unmutated at pre-battle snapshot!).
  - `FBattleCommandMenuModel` adds `EBattleMenuStep::ChooseItem` and `EBattleMenuStep::ChooseAllyTarget`:
    - Root options: `Attack`, `Defend`, `Item` (enabled iff `Sim.GetInventory().Num() > 0`), `Ascend`.
    - Confirming `Item` opens `ChooseItem` listing pouch stacks (`Name ×Qty`).
    - Confirming a single-ally item opens `ChooseAllyTarget` listing eligible party slots (or returns `Invalid` feedback if no ally is eligible); confirming `PartyHealHP` executes immediately when at least one living ally is below `MaxHP`; `Back` steps `ChooseAllyTarget -> ChooseItem -> ChooseCommand`.
  - `ABattleDirector` / `FBattleAudioCuePlanner` / `FBattleVfxCuePlanner` / `FBattleAnimPlanner`:
    - `ItemUsed`: plays `EBattleSoundCue::Heal` (or `TurnReady` on `RestoreSpirit`), spawns `HealShimmer` on targets.
    - `Revived`: calls `TargetActor->SetDefeated(false)` (returning skeletal pose to `Idle`), spawns `HealShimmer` + `REVIVED +HP` popup.
- **Victory Card, Options Hook & 4-Tab `UBattleCampWidget`:**
  - `UBattleResultsWidget`: displays `FVictorySummary` lines (XP, Level-Ups, Chain Strike unlocks, Mastery rank-ups, Item drops) and exposes contextual buttons:
    - Campaign Victory: `Next Encounter` (if next tier available) / `Camp & Party` / `Replay Encounter`
    - Campaign Defeat: `Retry Encounter` / `Camp & Party`
    - Standalone non-campaign mode: preserves single `Play Again` / `Retry` button so existing unit tests stay unchanged.
  - `EBattleOptionRow`: adds `RetreatToCamp` (enabled when `Director && Director->bUseCampaignState`) above `Close` so PIE players can open **Camp & Party** at any time (canceling the in-progress battle cleanly without mutating pre-battle HP/pouch).
  - `FBattleCampModel` (`UObject`-free UI state machine) + `UBattleCampWidget` (4 tabs switched via `Left/Right` on tab header or `Q`/`E` / `Gamepad LB`/`RB` / mouse clicks):
    1. **Party & Chains:** Select Hero -> view Level, XP (`cur / next`), `HP`, `SP`, `ATK/DEF/SPD`, and select/equip any unlocked Chain Strike (displaying Beat count, Mastery Rank `1..4`, Completions, or `Unlocks at Lv N`).
    2. **Pouch & Rest:** View `Total / 32` pouch items, use `HealHP` / `PartyHealHP` items on injured party members, or select **Rest at Camp (Restore 100% HP)**.
    3. **Encounters:** Browse the 3 Sanctum encounters (Recommended Level, Clear badge, Reward preview) and launch any unlocked encounter immediately.
    4. **Save / Load:** Browse Slots `1..3`, **Save**, **Load**, or start **New Campaign**, with instant status banner confirmation (`"Saved to Slot 1"` / `"Loaded Slot 1"`).

## 4. Error Handling & Edge Cases

- **Battle Defeat / Retry / Retreat:** Pre-battle `FCampaignState` is snapshotted before battle start and only committed on `Victory` (or explicit Camp actions), so losing or retreating never permanently drains consumables used in a failed attempt.
- **Full Pouch (`32/32`):** In-battle/camp item drops clamp cleanly at `32` total items without failing Victory; `FVictorySummary::OverflowItemCount` surfaces `"Pouch Full (32/32)"` on the Victory card.
- **KO Revival & Level-Up Interaction:** On Victory, a `0 HP` hero is first revived to `1 HP`, then if XP triggers a Level-Up, they also gain the `NewMaxHP - OldMaxHP` stat delta so leveling up never leaves a hero below their gained health.
- **Corrupted / Version-Mismatched Save Slot:** `LoadFromSlot` checks `SaveVersion == 1`, clamps levels/XP/HP/SP/pouch counts via `FBattleProgression::SanitizeLoadedState`, falls back to the hero's Lv 1 starter Chain Strike if a saved `EquippedChainId` does not exist, and returns `false` cleanly (without crashing or mutating active state) if the `.sav` file is missing or unreadable.

## 5. Testing & Verification

- **`BattleCore` Specs (`Ascendant.BattleCore.Consumables` & `Ascendant.BattleCore.Progression`):**
  - Verify `InitialHP` / `InitialSpirit`, `UseItem` across all 4 `EBattleItemEffect` types (`HealHP`, `RestoreSpirit`, `ReviveAlly` + `Timeline` turn restoration at `0` initiative, `PartyHealHP`), `InvalidItem` / `InvalidTarget` non-consumption, stack pruning, `Lv 1..10` XP curve & multi-level-up stat scaling, `Lv 1 / Lv 2 / Lv 4` Chain Strike unlock gates, Mastery rank calculation, `1 HP` KO post-Victory revival, `32`-item pouch cap overflow, Camp item use, Camp Rest, and save-state sanitization.
- **UI & Subsystem Specs (`Ascendant.Game.Campaign.*` & `Ascendant.Game.UI.*`):**
  - Verify `FBattleCommandMenuModel` 4-command root + `ChooseItem` -> `ChooseAllyTarget` filtering & `Back` navigation.
  - Verify `FBattleCampModel` 4-tab navigation, Chain Strike equipping, Camp healing/Rest, Encounter unlock gating, and Save/Load actions.
  - Verify `UAscendantCampaignSubsystem` + `UAscendantSaveGame` 3-slot Save/Load/Delete round-trips (using isolated test slot prefix + cleanup).
- **Content & World Integration Specs (`Ascendant.Game.Content` & `Ascendant.Game.Battle.CampaignLoop`):**
  - Verify `DA_Campaign_Sanctum`, all 5 `DA_Item_*` assets, all 9 `DA_Chain_*` assets (validated with `×1.5` Timing Assist), and all 3 `DA_Encounter_*` assets load and build valid setups across `Lv 1..10`.
  - Verify full headless world loop: start Lv 1 campaign -> use `Sunleaf Tonic` & `Dawnspark Balm` (confirming `ABattleCombatantActor` stands back up from `DefeatCollapse`) -> win Prologue (`200 XP`) -> reach **Lv 2** & unlock `Twin Fang` -> open Camp, equip `Twin Fang`, Save to test slot, reset state, Load from test slot, and launch **Colonnade Wardens** with `Twin Fang` equipped and carried-over stats intact—all under `-nosound -nullrhi` with 0 warnings, while `ArenaE2E.AutoPlay.FullBattle` continues to pass.
