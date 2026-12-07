# Ascendant — Sub-Project 4 Design Spec: Ascended Elemental Magic, Elemental Affinities & Status Effects

**Date:** 2026-12-07  
**Milestone:** Sub-Project 4  
**Branch:** `feat/ascended-magic-elements-statuses` (branched from `main` at `fd33e09`)  
**Target Engine:** Unreal Engine 5.8.4 (C++20, Zero Blueprint Graphs, Zero New Plugins)

---

## 1. Purpose & Goals

Complete **Ascendant**'s signature *Legend of Dragoon*-inspired combat loop by giving **Ascension** its elemental spellcasting half alongside tactical elemental weaknesses, deterministic status effects, persistent MP management, and playtest-driven Strike UX polish:

1. **Ascended-Only Elemental Magic & Persistent MP Pool:** Heroes gain a persistent **MP** stat (`MaxMP`, scaling `Lv 1..10`) carried across encounters, restored 100% at the Sanctum Rest Shrine / Camp Rest, and topped up via a new **Moondew Phial** consumable (`RestoreMP`, `+40 MP`). While **Ascended**, slot 3 of the battle command menu transforms from `Ascend` into **`Magic`**, unlocking each hero's 2 signature elemental spells (`Lv 1` & `Lv 3`).
2. **5 Original Elemental Affinities (`Ember`, `Gale`, `Stone`, `Astral`, `Eclipse`):**
   - `Ember → Gale → Stone → Ember` cycle (`1.5× WEAK`, `0.5× RESIST` against matching element) plus `Astral ↔ Eclipse` polar mutual weakness (`1.5× WEAK` to opposite, `0.5× RESIST` to self).
   - Base-form physical Chain Strikes remain `None` (neutral) so **Ascended Strikes**, **Ascended Spells**, and **Enemy Elemental Specials** form the core elemental tactical layer, surfaced clearly via enemy/hero HUD affinity badges and `WEAK!` / `RESIST` combat popups.
3. **4 Deterministic Status Effects (`BattleCore`):** `Burn`, `Barrier`, `Sunder`, and `Haste` tracked purely in `Core`-only `BattleCore` with accurate turn-timeline speed integration (`Haste`), HUD status chips, and elemental VFX/audio feedback.
4. **SaveGame v3 (+ Seamless v1 & v2 → v3 Migration):** Persists per-hero `CurrentMP` while auto-migrating existing v1 and v2 save files cleanly to `100% MaxMP`.
5. **Strike Prompt UX Polish:** Displays **`Strike! [Space / Click]`** on both the Chain Strike ring and Ascended Dial and accepts **`Left Click`** (gated cleanly to `ActiveModal == None && FlowState == Striking`) and **`Enter`** alongside `SpaceBar` & Gamepad `A`.

---

## 2. Hard Constraints & IP Discipline

- **100% Original IP:** Zero names, spells, elements, statuses, items, or UI copy from *The Legend of Dragoon* or any existing game. Original names: `Ember`, `Gale`, `Stone`, `Astral`, `Eclipse`; `Cinder Flare`, `Solar Tempest`, `Zephyr Mend`, `Tempest Lance`, `Earthen Aegis`, `Tectonic Shatter`; `Moondew Phial`; `Burn`, `Barrier`, `Sunder`, `Haste`.
- **`BattleCore` Purity:** `Source/BattleCore/` remains strictly `Core`-only (`PublicDependencyModuleNames = { "Core" }`, `bUseUnity = false`, `bWarningsAsErrors = true`) with zero `Engine` or `UObject` dependencies. All new fields on `FCombatantStats` / `FCombatantSetup` / `FBattleEvent` have backward-compatible defaults (`MaxMP = 0`, `Element = None`, `InitialMP = INDEX_NONE`, `Affinity = Neutral`) so all `121` existing `BattleCore` tests pass without breaking.
- **Zero Blueprint Graphs & Zero New Plugins:** No `ABP_*` or `WBP_*` Blueprint assets; `Ascendant.uproject` unchanged.
- **Compiler, GC & Coding Standard:** `bWarningsAsErrors = true` in all modules; Epic C++ Coding Standard (`F`/`U`/`A`/`E`/`b`/`In`/`Out` prefixes, `TObjectPtr` on all `UPROPERTY` pointers, `UPROPERTY(Transient)` GC roots on dynamically loaded assets/widgets, zero `-Wshadow`, zero `UE_DEPRECATED`).
- **Headless Test Discipline:** `scripts/test.sh` runs `-nosound -nullrhi` with `bElevateLogWarningsToErrors = true` — zero log warnings, zero crashes, NEVER place dots (`.`) inside `Describe(...)` or `It(...)` leaf strings, and always delete test `.sav` files on teardown.
- **Repository & LFS Hygiene:** Keep `Intermediate/` and `Saved/` untracked; all `.uasset`/`.umap` files tracked under Git LFS; idempotent `scripts/seed-content.sh` with zero untouched-asset churn.

---

## 3. Section 1 — Pure-C++ `BattleCore` Rules

### 3.1 Elemental Affinities (`Source/BattleCore/Public/BattleElements.h`, `Private/BattleElements.cpp`)

```cpp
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
```

- **`FBattleElements::EvaluateAffinity(EBattleElement AttackElem, EBattleElement DefenderElem)`:**
  - If either is `None` → `Neutral` (`1.0f`).
  - If `AttackElem == DefenderElem` → `Resist` (`BattleRules::ElementResistMultiplier = 0.5f`).
  - Weakness table (`BattleRules::ElementWeakMultiplier = 1.5f`):
    - `Ember` vs `Gale` → `Weak`
    - `Gale` vs `Stone` → `Weak`
    - `Stone` vs `Ember` → `Weak`
    - `Astral` vs `Eclipse` → `Weak`
    - `Eclipse` vs `Astral` → `Weak`
  - All other pairs → `Neutral` (`1.0f`).
- **`FBattleElements::AffinityMultiplier(EAffinityResult Result)`:** `Weak -> 1.5f`, `Resist -> 0.5f`, `Neutral -> 1.0f`.
- **Elemental damage sources:**
  - Base Chain Strikes: `EBattleElement::None` (always `Neutral`).
  - Ascended Strikes (Dial): active hero's `Setup.Element`.
  - Ascended Spells (`CastSpell`): `Spell.Element`.
  - `Burn` DoT ticks: `EBattleElement::Ember`.
  - Enemy Strong Attacks (`EEnemyAction::StrongAttack`): enemy's `Setup.Element` (basic enemy attacks remain `None`).

### 3.2 MP, `RestoreMP`, `FBattleSpellSpec` & `CastSpell`

- **Rule constants added to `BattleRules` (`BattleTypes.h`):**
  - `ElementWeakMultiplier = 1.5f`, `ElementResistMultiplier = 0.5f`
  - `BurnMaxHPFraction = 0.08f`, `BarrierDamageMultiplier = 0.65f`, `SunderDefenseMultiplier = 0.70f`, `HasteSpeedMultiplier = 1.30f`
  - `DefaultStatusTurns = 2`
- **Type extensions (`BattleTypes.h`):**
  - `EBattleItemEffect` adds `RestoreMP`.
  - `enum class EBattleSpellTarget : uint8 { SingleEnemy, AllEnemies, SingleAlly, AllAllies };`
  - `struct FBattleSpellSpec`:
    - `FName Id;`
    - `EBattleElement Element = EBattleElement::None;`
    - `EBattleSpellTarget Target = EBattleSpellTarget::SingleEnemy;`
    - `int32 MPCost = 0;`
    - `float DamageMultiplier = 0.0f;`
    - `int32 HealAmount = 0;`
    - `EBattleStatus InflictStatus = EBattleStatus::None;`
    - `int32 StatusTurns = BattleRules::DefaultStatusTurns;`
  - `FCombatantStats` adds `int32 MaxMP = 0;`.
  - `FCombatantSetup` adds `EBattleElement Element = EBattleElement::None;`, `int32 InitialMP = INDEX_NONE;`, `TArray<FBattleSpellSpec> Spells;`, `EBattleStatus StrongAttackStatus = EBattleStatus::None;`.
- **Setup Validation (`BattleSetupValidator.cpp`):**
  - `Stats.MaxMP >= 0`; `InitialMP` is `INDEX_NONE` or in `[0, Stats.MaxMP]` (party only).
  - Each `FBattleSpellSpec` has non-`None` `Id`, unique `Id` per combatant, `MPCost >= 0`, `DamageMultiplier >= 0.0f`, `HealAmount >= 0`, at least one effect (`DamageMultiplier > 0 || HealAmount > 0 || InflictStatus != None`), and `StatusTurns > 0` whenever `InflictStatus != None`.
- **Simulation API (`BattleSimulation.h/.cpp`):**
  - `ECommandResult` adds `NotAscended`, `InvalidSpell`, `InsufficientMP`.
  - `FCombatantState` adds `int32 MP = 0;` and `TArray<FActiveStatus> ActiveStatuses;` plus helpers `HasStatus(EBattleStatus) const`, `GetStatusTurns(EBattleStatus) const`.
  - Query helpers: `CanCastSpell(int32 InSpellIndex, int32 InTargetIndex = INDEX_NONE) const`, `HasAnyCastableSpell() const`, `EffectiveSpeed(int32 Index) const`.
  - **`UseItem` (`RestoreMP`):** Eligible on any living party combatant with `MaxMP > 0 && MP < MaxMP`; restores `Min(MaxMP - MP, Potency)` and emits `ItemUsed` + `MPChanged`.
  - **`CastSpell(int32 InSpellIndex, int32 InTargetIndex = INDEX_NONE)`:**
    - Validates `Phase == AwaitingCommand`, `Hero.IsAscended()` (`NotAscended`), valid `InSpellIndex` (`InvalidSpell`), `Hero.MP >= Spell.MPCost` (`InsufficientMP`), and valid living target for `SingleEnemy` / `SingleAlly` (`InvalidTarget`).
    - Deducts `Hero.MP -= Spell.MPCost` and emits `MPChanged(Active, INDEX_NONE, Hero.MP)`.
    - Emits `SpellCast(Active, TargetOrNone, Amount = Spell.MPCost, Index = InSpellIndex, Element = Spell.Element)`.
    - Resolves targets (`SingleEnemy`, all living enemies for `AllEnemies`, `SingleAlly`, or all living party allies for `AllAllies`):
      - If `Spell.DamageMultiplier > 0.0f`: computes elemental damage (`EffectiveAttack`, `EffectiveDefense`, `Spell.DamageMultiplier`, `AffinityMultiplier`, `Barrier`, `Defend`, variance) and emits `DamageDealt` with `Element = Spell.Element` and `Affinity = Result`.
      - If `Spell.HealAmount > 0`: heals each living target (clamped to `MaxHP`) and emits `Healed`.
      - If `Spell.InflictStatus != EBattleStatus::None`: applies/refreshes status on each living target and emits `StatusApplied`.
    - Checks `CheckBattleEnd()` and advances turn via `EndPartyTurn(true)` (spending 1 Ascension turn).
- **4 Status Effect Rules & Turn-Timeline Sync (`BattleTurnTimeline.h/.cpp`, `BattleSimulation.cpp`):**
  - `FBattleTurnTimeline` adds `void SetSpeed(int32 Index, int32 NewSpeed)` (clamped `>= 1`) so applying or expiring `Haste` immediately updates timeline speed and `PreviewTurnOrder`.
  - **`EffectiveDefense(Index)`:** multiplies base defense (and Ascension `1.5×`) by `0.70f` when `HasStatus(Sunder)`.
  - **`ComputeDamage(...)`:** multiplies incoming damage by `0.65f` when target `HasStatus(Barrier)` and applies `FBattleElements::AffinityMultiplier(Affinity)` when `AttackElement != None`.
  - **`BeginNextTurn()` status handling:**
    - At start of the newly active combatant's turn (after `TurnStarted`), if `HasStatus(Burn)`: deals `Max(1, RoundToInt(MaxHP * 0.08f))` `Ember` damage (with affinity & `Barrier`), emits `StatusTicked(Active, Active, Damage, Index = (int32)Burn, Element = Ember)` followed by `DamageDealt`. If `Burn` defeats the combatant, checks `CheckBattleEnd()` and (if battle continues) advances straight to the next turn cleanly!
  - **Status countdown (`TickCombatantStatuses(Index)` at the end of that combatant's turn):** when a status is applied or refreshed on the currently active combatant (`Target == ActiveIndex`, e.g., a self-included `AllAllies` buff like `Barrier` or `Haste`), `bSkipNextEndTick` is set `true` so the casting turn does not consume a full turn of the freshly applied buff. On `TickCombatantStatuses(Index)`, any status with `bSkipNextEndTick == true` clears the flag without decrementing; all other active statuses decrement `TurnsRemaining`, removing any that reach `0`, emitting `StatusExpired(Index, Index, 0, Index = (int32)Type)`, and calling `Timeline.SetSpeed(Index, EffectiveSpeed(Index))` if `Haste` expired.
  - **KO cleanup:** `ApplyDamage` clears `ActiveStatuses` when `Victim.HP == 0` and restores base speed on timeline (if revived later, revived hero starts with no lingering statuses).
  - **Enemy Strong Attack Status:** When `RunEnemyTurn` executes `EEnemyAction::StrongAttack` and `Enemy.Setup.StrongAttackStatus != EBattleStatus::None`, applies that status (`DefaultStatusTurns = 2`) to the surviving target hero (and uses `Enemy.Setup.Element` on the strong attack damage!).

### 3.3 New `EBattleEventType` & `FBattleEvent` Fields (`BattleEvents.h`)

Add to `EBattleEventType`:
- `MPChanged` (`Source = hero, Amount = new MP`)
- `SpellCast` (`Source = hero, Target = target or INDEX_NONE for AoE, Amount = MPCost, Index = spell index, Element = spell element`)
- `StatusApplied` (`Source = applier, Target = afflicted, Amount = turns, Index = (int32)EBattleStatus`)
- `StatusTicked` (`Source = afflicted, Target = afflicted, Amount = damage, Index = (int32)EBattleStatus, Element = Ember`)
- `StatusExpired` (`Source = combatant, Target = combatant, Index = (int32)EBattleStatus`)

Add to `FBattleEvent`:
- `EBattleElement Element = EBattleElement::None;`
- `EAffinityResult Affinity = EAffinityResult::Neutral;`

### 3.4 `FBattleProgression` Updates (`BattleProgression.h/.cpp`)

- `struct FSpellUnlockEntry { FName SpellId; int32 UnlockLevel = 1; };`
- `FHeroCampaignSpec` adds `TArray<FSpellUnlockEntry> Spells;`.
- `FHeroProgressState` adds `int32 CurrentMP = 0;`.
- `FHeroVictoryDelta` adds `TArray<FName> UnlockedSpells;`.
- `ComputeScaledStats(Base, Level)`: scales `MaxMP` by `1.0f + 0.08f * (Level - 1)` when `Base.MaxMP > 0` (keeps `0` when `Base.MaxMP == 0`).
- `MakeInitialState`: initializes `Hero.CurrentMP = Lv1Stats.MaxMP`.
- `ApplyBattleVictory`: persists `HeroState.CurrentMP = Clamp(CS.MP, 0, OldMaxMP)`, grants `MPDelta = Max(0, NewMaxMP - OldMaxMP)` on level-up, populates `Delta.UnlockedSpells` for any spell with `OldLevel < UnlockLevel <= NewLevel`, and clamps `CurrentMP` to `[0, NewMaxMP]`.
- `RestAtCamp`: restores BOTH `CurrentHP = Stats.MaxHP` AND `CurrentMP = Stats.MaxMP`.
- `CanUseCampItem` / `UseCampItem`: supports `EBattleItemEffect::RestoreMP` (`CurrentMP < Stats.MaxMP` → adds `Potency`, clamped to `Stats.MaxMP`).
- `SanitizeLoadedState`: clamps `CurrentMP` in `[0, Scaled.MaxMP]` (when `Existing->CurrentMP < 0`, fills to `Scaled.MaxMP` to support v1/v2 migration seamlessly!).

---

## 4. Section 2 — `AscendantGame` DataAssets, SaveGame v3 & Content Roster

### 4.1 DataAssets (`BattleCampaignDefinitions.h/.cpp`, `BattleDefinitions.h/.cpp`, `BattleSetupBuilder.cpp`)

- `UENUM(BlueprintType) enum class EBattleElementType : uint8 { None, Ember, Gale, Stone, Astral, Eclipse };`
- `UENUM(BlueprintType) enum class EBattleSpellTargetType : uint8 { SingleEnemy, AllEnemies, SingleAlly, AllAllies };`
- `UENUM(BlueprintType) enum class EBattleStatusType : uint8 { None, Burn, Barrier, Sunder, Haste };`
- `EBattleConsumableEffect` adds `RestoreMP`.
- `UBattleSpellDefinition` (`UPrimaryDataAsset`): `SpellId`, `DisplayName`, `Description`, `Element`, `Target`, `MPCost`, `DamageMultiplier`, `HealAmount`, `InflictStatus`, `StatusTurns`, `EffectiveId()`, `ToCore()`, `#if WITH_EDITOR IsDataValid`.
- `FHeroSpellUnlockDef { TObjectPtr<UBattleSpellDefinition> Spell; int32 UnlockLevel = 1; }`.
- `FHeroCampaignEntry` adds `TArray<FHeroSpellUnlockDef> SpellUnlocks;` and `UCampaignDefinition` adds `AddHeroEntryWithSpells(...)` (or optional spell arrays on `AddHeroSpells(int32 HeroIdx, ...)` keeping `AddHeroEntry` 100% backward compatible!) plus `FindSpellDefinition(int32 HeroIdx, FName SpellId)` / `FindAnySpellDefinition(FName SpellId)`.
- `UCombatantDefinition` adds `MaxMP = 0`, `Element = EBattleElementType::None`, `TArray<TObjectPtr<UBattleSpellDefinition>> Spells`; `UEnemyDefinition` adds `StrongAttackStatus = EBattleStatusType::None`.
- `FBattleSetupBuilder::Build` copies `MaxMP`, `Element`, `Spells`, and `StrongAttackStatus`; `BuildForCampaign` overlays scaled `MaxMP`, `InitialMP = Clamp(HeroState.CurrentMP, 0, ScaledStats.MaxMP)`, and only the hero's unlocked spells (`HeroState.Level >= Unlock.UnlockLevel`).

### 4.2 Seeded Content Roster (`Content/Python/seed_battle_content.py`)

- **New Consumable:** `/Game/Battle/Items/DA_Item_MoondewPhial` (`MoondewPhial`, `"Moondew Phial"`, `"Restores 40 MP to one ally."`, `RestoreMP`, `40`):
  - `2×` added to `DA_Campaign_Sanctum` `StartingInventory` (total starting pouch: `11/32`).
  - `1×` added to `ColonnadeWardens` (`DA_Encounter_SanctumWardens`) `GuaranteedDrops`.
  - `1×` added to `Reliquary_Colonnade` in `FFieldSanctumLayout` (leaving `Reliquary_Forecourt` at `2× SunleafTonic` for existing tests!).
- **6 Seeded Spells (`/Game/Battle/Spells/`):**

| Asset | Hero & Unlock | Element | Target | MP | Effect |
|---|---|---|---|---|---|
| `DA_Spell_CinderFlare` | Rhen (Lv 1) | `Ember` | `SingleEnemy` | `20` | `1.85×` dmg + `Burn` (2t) |
| `DA_Spell_SolarTempest` | Rhen (Lv 3) | `Ember` | `AllEnemies` | `35` | `1.55×` dmg (all enemies) |
| `DA_Spell_ZephyrMend` | Iselle (Lv 1) | `Gale` | `AllAllies` | `20` | `+170 HP` + `Haste` (2t) |
| `DA_Spell_TempestLance` | Iselle (Lv 3) | `Gale` | `SingleEnemy` | `35` | `2.00×` dmg + `Sunder` (2t) |
| `DA_Spell_EarthenAegis` | Brannoc (Lv 1) | `Stone` | `AllAllies` | `20` | `+90 HP` + `Barrier` (2t) |
| `DA_Spell_TectonicShatter` | Brannoc (Lv 3) | `Stone` | `AllEnemies` | `35` | `1.65×` dmg + `Sunder` (2t) |

- **Hero Base MP & Elements:**
  - `DA_Hero_Rhen`: `MaxMP = 60`, `Element = Ember`, Spells `[CinderFlare (Lv 1), SolarTempest (Lv 3)]`
  - `DA_Hero_Iselle`: `MaxMP = 80`, `Element = Gale`, Spells `[ZephyrMend (Lv 1), TempestLance (Lv 3)]`
  - `DA_Hero_Brannoc`: `MaxMP = 55`, `Element = Stone`, Spells `[EarthenAegis (Lv 1), TectonicShatter (Lv 3)]`
- **Enemy Affinities & Strong-Attack Statuses:**
  - `DA_Enemy_HuskSentry`: `Gale`, `StrongAttackStatus = None`
  - `DA_Enemy_IronhideBrute`: `Stone`, `StrongAttackStatus = None`
  - `DA_Enemy_MirrorWisp`: `Astral`, `StrongAttackStatus = None`
  - `DA_Enemy_AshenHalberdier`: `Ember`, `StrongAttackStatus = Burn`
  - `DA_Enemy_ObsidianJuggernaut`: `Stone`, `StrongAttackStatus = Sunder`
  - `DA_Enemy_AstralArchon`: `Astral`, `StrongAttackStatus = Sunder`
  - `DA_Enemy_EclipseWisp`: `Eclipse`, `StrongAttackStatus = Burn`

### 4.3 `UAscendantSaveGame` v3 (+ v1 & v2 → v3 Migration)

- Bump `UAscendantSaveGame::CurrentSaveVersion = 3`.
- Add `UPROPERTY() int32 CurrentMP = -1;` to `FAscendantSavedHeroState`.
- `LoadFromSlot` & `GetSlotSummary` accept `SaveVersion` in `[1, CurrentSaveVersion]` (`1`, `2`, or `3`) and reject `< 1` or `> 3` without mutating live state.
- When `Loaded->SaveVersion < 3` (or `SavedHero.CurrentMP < 0`), `ConvertSaveGameToState` leaves `HeroState.CurrentMP = -1`, and `FBattleProgression::SanitizeLoadedState` fills negative `CurrentMP` to `100%` of the hero's scaled `MaxMP`.

---

## 5. Section 3 — Battle `Magic` Menu, HUD, VFX/Audio, Strike UX Polish & Localization

### 5.1 Ascended `Magic` Command Menu & Flow

- `EBattleCommand` adds `Magic`; `FBattleFlow` adds `SubmitSpellCommand(int32 InSpellIndex, int32 InTargetIndex = INDEX_NONE)`; `ABattleDirector` adds `SubmitSpellCommand(int32, int32)` and `GetSpellDisplayName(int32 CombatantIndex, int32 SpellIndex)`.
- `FBattleCommandMenuModel`:
  - `EBattleMenuStep` adds `ChooseSpell`.
  - `FBattleCommandChoice` adds `int32 SpellIndex = INDEX_NONE;`.
  - `struct FBattleCommandMenuSpellRow { int32 SpellIndex = INDEX_NONE; FName SpellId; EBattleElement Element; EBattleSpellTarget Target; int32 MPCost = 0; bool bEnabled = false; };`
  - In `Open(Sim)`:
    - Non-Ascended: `[Attack, Defend, Item, Ascend]` (unchanged).
    - Ascended: `[Attack (Ascended Strike), Defend, Item, Magic (bEnabled = Sim.HasAnyCastableSpell())]`.
  - Confirming `Magic` enters `ChooseSpell`; confirming an `AllEnemies` or `AllAllies` spell immediately returns `{ EBattleCommand::Magic, INDEX_NONE, INDEX_NONE, SpellIndex }`; confirming `SingleEnemy` enters `ChooseTarget`; confirming `SingleAlly` enters `ChooseAllyTarget`; `Back()` steps `ChooseTarget / ChooseAllyTarget (from spell) -> ChooseSpell -> ChooseCommand`.

### 5.2 HUD, Camp & Field UI Upgrades

- **`UBattleCombatantStatusWidget`:**
  - Adds compact azure **MP bar + `MP cur/max` label** (collapsed automatically when `MaxMP <= 0` so enemy cards and legacy no-MP fixtures stay clean).
  - Adds **Elemental Affinity badge** (`EMB`, `GAL`, `STN`, `AST`, `ECL`, collapsed when `Element == None`) pairing color + short text tag for colorblind accessibility.
  - Adds up to 4 **Status Effect chips** (`BRN 2`, `BAR 2`, `SND 2`, `HST 2`) dynamically shown for active `ActiveStatuses`.
- **`UBattlePopupLayerWidget` & `UBattleHUDWidget`:**
  - Adds `EBattlePopupStyle::Weak` (amber-crimson) and `EBattlePopupStyle::Resist` (cool muted blue) plus `EBattlePopupStyle::Status` (violet-gold).
  - `DamageDealt` formats `"{0} WEAK!"` (`Weak`), `"{0} RESIST"` (`Resist`), or `"{0}"` (`Neutral`).
  - `SpellCast` spawns the spell's localized display name popup above the caster (`"Cinder Flare!"`).
  - `StatusApplied` spawns status popup (`"BURN!"`, `"BARRIER"`, `"SUNDER"`, `"HASTE"`); `ItemUsed` + `MPChanged` spawns `"+40 MP"`.
- **`UBattleCampWidget`, `UFieldHUDWidget` & `UBattleResultsWidget`:**
  - `UFieldHUDWidget::RefreshPartyStrip` displays `HP`, `MP`, and `SP` per hero.
  - `UBattleCampWidget` `Party & Chains` tab shows `MP cur/max` + unlocked Ascended Spells (`Lv 1 / Lv 3`); `Pouch & Rest` tab enables `Moondew Phial` (`RestoreMP`) on heroes with `MP < MaxMP` and updates `Camp_RestDetail`/`Camp_RestDone` to reflect full HP & MP recovery.
  - `UBattleResultsWidget::ShowCampaignVictory` appends `Victory_SpellUnlock` (`"{0} learned {1}!"`) for each spell in `Delta.UnlockedSpells`.

### 5.3 Elemental Spell VFX, Audio, Pacing & Camera Choreography

- **`FBattleEventPacing`:** adds `SpellCast = 0.75f`, `StatusTicked = 0.45f` (zeroed in `Instant()`).
- **`FBattleAudioCuePlanner`:**
  - `SpellCast` → `EBattleSoundCue::Heal` (for ally-targeted spells) or `EBattleSoundCue::Ascend` (volume `0.9f`, element-varied pitch for offensive spells).
  - `StatusApplied` → `EBattleSoundCue::Heal` (buffs `Barrier`/`Haste`) or `EBattleSoundCue::EnemyBuff` (debuffs `Burn`/`Sunder`).
  - `StatusTicked` → `EBattleSoundCue::HitLight` (volume `0.75f`).
- **`FBattleVfxCuePlanner`:**
  - Element accent color helper (`Ember` `(1.0, 0.36, 0.12)`, `Gale` `(0.26, 0.92, 0.76)`, `Stone` `(0.92, 0.68, 0.24)`, `Astral` `(1.0, 0.90, 0.42)`, `Eclipse` `(0.62, 0.28, 0.98)`).
  - `SpellCast`: emits element-tinted `HealShimmer` (ally spells) or `HeavyHit` / `StrikeBurst` (offensive spells) on single target or all living targets in AoE (`scale 1.25f`).
  - `StatusTicked`: emits `Ember`-tinted `StrikeBurst` (`scale 0.85f`) on the burning combatant.
- **`ABattleDirector::HandleFlowEvent`:**
  - `SpellCast`: triggers caster focus/target camera shot (`TargetFocus` for single target, `Overview` for AoE) and `PlayVictory()` / cast accent animation on the hero.

### 5.4 Strike Prompt UX Polish

- Update `Prompt_Strike` in BOTH `BattleText.cpp` and `BattleUI.csv` to **`"Strike! [Space / Click]"`** (adjusting `BattleChainRingWidget` / `BattleDialWidget` header centering so the wider prompt stays cleanly centered).
- Add **`EKeys::Enter`** to `UAscendantInputSettings::StrikeKeys` (and `Config/DefaultInput.ini`).
- In `ABattlePlayerController::SetupInputComponent()`: bind `EKeys::LeftMouseButton` (`IE_Pressed`, `.bConsumeInput = false`) to `OnMouseStrike()`, which ONLY invokes `OnStrike()` when `ActiveModal == EActiveModal::None && ActiveDirector && ActiveDirector->GetFlowState() == EBattleFlowState::Striking` — ensuring clicking menu/modal/calibration buttons is never affected while clicking during any Chain Strike or Ascended Dial immediately registers a crisp strike!

### 5.5 Localization Keys (`BattleText.cpp` ↔ `Content/Localization/StringTables/BattleUI.csv`)

New/updated keys maintained in 100% bidirectional parity (`Ascendant.Game.Text`):
- Updated: `Prompt_Strike` (`"Strike! [Space / Click]"`), `Camp_RestDetail` (`"Restore full party HP and MP to maximum."`), `Camp_RestDone` (`"Party rested — full HP & MP restored."`), `Field_Toast_ShrineRested` (`"Sanctum Shrine restored full HP & MP."`)
- Added: `Cmd_Magic`, `Prompt_ChooseSpell`, `Label_MP`, `Result_Weak`, `Result_Resist`, `Result_RestoreMP`, `Elem_Ember`, `Elem_Gale`, `Elem_Stone`, `Elem_Astral`, `Elem_Eclipse`, `Elem_Tag_Ember`, `Elem_Tag_Gale`, `Elem_Tag_Stone`, `Elem_Tag_Astral`, `Elem_Tag_Eclipse`, `Status_Burn`, `Status_Barrier`, `Status_Sunder`, `Status_Haste`, `Status_Tag_Burn`, `Status_Tag_Barrier`, `Status_Tag_Sunder`, `Status_Tag_Haste`, `Victory_SpellUnlock`, `Camp_SpellsHeader`, `Camp_SpellLocked`.

---

## 6. Verification & Acceptance Criteria

Before Sub-Project 4 is considered complete, fresh execution must pass ALL of the following with **0 failures** and **0 warnings**:

1. **Build:** `scripts/build.sh` exits `0` (`bWarningsAsErrors = true`), `Source/BattleCore/BattleCore.Build.cs` remains strictly `"Core"`-only (`bUseUnity = false`).
2. **`BattleCore` Specs (`scripts/test.sh Ascendant.BattleCore`):**
   - New `Ascendant.BattleCore.ElementsAndMagic` verifies full elemental affinity table, `CastSpell` errors & execution (single/AoE/heal), all 4 status effects (`Burn` tick & lethal defeat, `Barrier`, `Sunder`, `Haste` speed timeline sync & expiry), `RestoreMP`, and `FBattleProgression` MP scaling / Lv 3 spell unlock / full HP+MP Camp Rest.
   - All `121` existing `BattleCore` tests pass unchanged.
3. **`AscendantGame` Specs (`scripts/test.sh` & `scripts/test.sh ArenaE2E`):**
   - `Ascendant.Game.Campaign.SaveV3`: v3 `CurrentMP` round-trip, v1 → v3 & v2 → v3 migration to `100% MaxMP`, invalid version rejection, `MoondewPhial` Camp & battle use.
   - `Ascendant.Game.UI.CommandMenu`: Ascended `Magic` slot swap, `ChooseSpell`, instant AoE, `SingleEnemy` targeting, `MP < Cost` disabling, `Back()`.
   - `Ascendant.Game.Battle.ElementalMagic`: End-to-end battle world test covering `Cinder Flare` (`1.5× Weak` + `Burn`), `Zephyr Mend` (`Haste`), `Earthen Aegis` (`Barrier`), VFX/Audio cue plans, HUD MP/element/status widgets, and `OnMouseStrike` / `Enter` / `SpaceBar` Strike gating.
   - `Ascendant.Game.Text`: 100% `BattleText.cpp` ↔ `BattleUI.csv` parity.
   - `Ascendant.Game.Content`: All 6 `DA_Spell_*`, 6 `DA_Item_*`, 11 starting pouch items, Hero/Enemy affinities, and `DA_Campaign_Sanctum` valid through Lv 10.
   - `scripts/test.sh ArenaE2E` (`ArenaE2E.AutoPlay.FullBattle`) — PASS (`0` warnings).
4. **Python & Seeding:** All 3 Python unit suites (`5/5`), 2× `scripts/seed-content.sh` (`SEED OK`), clean `git status --short`, clean `Saved/SaveGames/`, all `.uasset` files tracked in Git LFS.
