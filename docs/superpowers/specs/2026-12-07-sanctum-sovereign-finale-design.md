# Ascendant — Sub-Project 5 (Slice 5B) Design Spec: Multi-Phase Sanctum Sovereign Boss Finale & Campaign Clear

**Date:** 2026-12-07  
**Milestone:** Sub-Project 5 — Slice 5B (Finale of the Astral Sanctum Campaign, following Slice 5A Equipment, Relics & Armory)  
**Branch:** `feat/sanctum-sovereign-finale` (branched from `main` at `b015be3`)  
**Target Engine:** Unreal Engine 5.8.4 (C++20, Zero Blueprint Graphs, Zero New Plugins)

---

## 1. Purpose & Goals

Deliver **Ascendant**'s climatic Sanctum boss finale and complete Campaign Clear arc by bringing together every combat and progression pillar built across Sub-Projects 1–5A — Chain Strikes & Counter Beats, Ascended Elemental Magic, Status Effects, Equipment & Relics, and 3D Field Exploration:

1. **Pure-C++ `BattleCore` 3-Phase Boss & Telegraphed AoE Judgment:** Author deterministic HP-threshold boss phases (`100% → 65% → 30%`) directly inside `BattleCore` with live elemental attunement shifts (`Astral → Ember → Eclipse`), debuff purge on phase transition, escalating Attack/Speed/Counter-Beat pressure, and a **1-turn Telegraphed Windup → Party-Wide Elemental AoE Judgment** that directly rewards `Defend`, `Earthen Aegis` (`Barrier`), and Slice 5A's Elemental Ward & Status Immunity gear.
2. **Original Sanctum Sovereign Finale & 14th Gear Piece (`Astral Crown`):** Seed `DA_Enemy_SanctumSovereign`, Encounter 3 `DA_Encounter_SanctumSovereign` (`Rec Lv 5`, `900 XP`), and the endgame trophy Relic `DA_Gear_AstralCrown` (`+50 MaxHP, +20 MaxMP, +6 ATK, +6 DEF, +2 SPD, +25% Spirit Surge, +25% Spell Focus`).
3. **Inner Sanctum Dais Apex Staging (`L_SanctumApproach`):** Station `Guardian_SanctumSovereign` at the far apex of the Inner Sanctum Dais (`X = 13150, Y = 0, Z = 480`, facing `-X`) as a **deliberate interact-to-challenge** boss presence (unlocked after clearing `ShatteredDaisVanguard`, never proximity-aggroing, while Dais roaming Threat stays capped at Encounter 2).
4. **Event-Driven Top-Center Boss HUD Banner & Live Arena Feedback:** Add `UBattleBossBannerWidget` anchored below `TurnOrderWidget` showing Boss Name, `PHASE I / II / III • ELEMENT`, wide element-tinted HP bar, and pulsing **Judgment Windup Warning**, paired with live 3D body/weapon tint shifts on `ABattleCombatantActor`, floating popups, audio stingers, and Niagara VFX cues driven strictly from paced `FBattleEvent`s.
5. **Campaign Clear Triumph & Pacified Free-Roam (`UAscendantSaveGame` v4 Compatible):** Derive `FBattleProgression::IsCampaignCleared` cleanly from `ClearedEncounters`, display a dedicated **SANCTUM RECLAIMED** Campaign Clear Triumph Results screen, stamp persistent **`★ SANCTUM CLEAR`** badges across Camp, Field HUD, and Save Slot summaries, pacify roaming field Threat post-clear for free exploration, and keep all 4 encounters (including Sovereign Rematch) replayable anytime from Camp `Encounters`.

---

## 2. Hard Constraints & IP Discipline

- **100% Original IP:** Zero names, attacks, phases, relics, or copy from *The Legend of Dragoon* or any existing game. Approved Slice 5B terms: `Sanctum Sovereign`, `Astral Ward`, `Solar Crucible`, `Eclipse Overdrive`, `Sovereign Judgment`, `Astral Crown`, `Sanctum Reclaimed`.
- **`BattleCore` Purity:** `Source/BattleCore/BattleCore.Build.cs` remains strictly `"Core"`-only (`bUseUnity = false`, `bWarningsAsErrors = true`) with zero `Engine` or `UObject` dependencies. All new fields on `FCombatantSetup` (`BossPhases`, `BossJudgment`) default cleanly so all `138` existing `BattleCore` specs compile and pass unchanged.
- **Zero Blueprint Graphs & Zero New Plugins:** No `ABP_*` or `WBP_*` Blueprint assets; `Ascendant.uproject` unchanged.
- **Compiler, GC & Coding Standard:** `bWarningsAsErrors = true` in all modules; Epic C++ Coding Standard (`F`/`U`/`A`/`E`/`b`/`In`/`Out` prefixes, `TObjectPtr` on all `UPROPERTY` pointers, `UPROPERTY(Transient)` GC roots, zero `-Wshadow`, zero `UE_DEPRECATED`).
- **Event-Driven Presentation Rule:** Because `FBattleFlow` resolves simulation turns synchronously before `FBattlePlayback` drips events, `UBattleHUDWidget`/`UBattleBossBannerWidget`, `ABattleDirector`, `FBattleAudioCuePlanner`, and `FBattleVfxCuePlanner` MUST track presented boss phase, element, HP, and windup state from paced `FBattleEvent`s rather than reading post-turn `InSim` state prematurely.
- **Headless Test Discipline:** `scripts/test.sh` runs `-nosound -nullrhi` with `bElevateLogWarningsToErrors = true` — zero log warnings, zero crashes, NEVER place dots (`.`) inside `Describe(...)` or `It(...)` leaf strings, bound all simulation loops, delete test `.sav` files via RAII teardown, and isolate `UAscendantUserSettings` in-memory without calling `SaveSettings()` or touching `Saved/`.
- **Localization Parity:** 100% bidirectional 1:1 parity between `BattleText::AllKeys()` (`BattleText.cpp`) and `Content/Localization/StringTables/BattleUI.csv` (`Ascendant.Game.Text`).
- **Repository & LFS Hygiene:** Keep `Intermediate/`, `Saved/`, and `__pycache__/` untracked; all `.uasset`/`.umap` files tracked under Git LFS; preserve all Slice 3B `CTF_UseComplexAsSimple` collision flags on all 5 meshes and per-map `WorldSettings->DefaultGameMode` overrides during seeding, reverting timestamp-only churn on untouched binary assets.

---

## 3. Section 1 — Pure-C++ `BattleCore` Multi-Phase Boss & Telegraphed AoE Judgment

### 3.1 Boss Phase & Judgment Types (`Source/BattleCore/Public/BattleTypes.h`)

```cpp
struct FBossPhaseSpec
{
	float MaxHPPercentThreshold = 1.0f; // Descending in (0, 1]; Phase 0 == 1.0f
	EBattleElement Element = EBattleElement::None;
	FEnemyBehavior Behavior;
	float JudgmentWeight = 0.0f; // >= 0.0f; rolled alongside Basic/Strong/Buff when off cooldown
	EBattleStatus StrongAttackStatus = EBattleStatus::None;
	int32 BonusAttack = 0; // >= 0 flat Attack added while in this phase
	int32 BonusSpeed = 0;  // >= 0 flat Speed added while in this phase
};

struct FBossJudgmentSpec
{
	float DamageMultiplier = 1.45f; // > 0.0f when any phase has JudgmentWeight > 0
	int32 CooldownTurns = 2;        // >= 0 boss turns after unleashing before windup can roll again
};
```

- `FCombatantSetup` (under `// Enemy only`) adds:
  - `TArray<FBossPhaseSpec> BossPhases;`
  - `FBossJudgmentSpec BossJudgment;`
  - `bool IsBoss() const { return Side == EBattleSide::Enemy && !BossPhases.IsEmpty(); }`

### 3.2 Setup Validation (`Source/BattleCore/Private/BattleSetupValidator.cpp`)

When `!Combatant.BossPhases.IsEmpty()`:
1. Reject if `Combatant.Side != EBattleSide::Enemy`.
2. Require `FMath::IsFinite(BossPhases[0].MaxHPPercentThreshold)` and `FMath::IsNearlyEqual(BossPhases[0].MaxHPPercentThreshold, 1.0f, 1e-4f)`.
3. For each `PhaseIdx >= 1`, require finite `MaxHPPercentThreshold` strictly descending in `(0.0f, PrevThreshold)`.
4. For each phase, require finite non-negative `Behavior.BasicWeight`, `StrongWeight`, `BuffWeight`, and `JudgmentWeight` with positive total (`Basic + Strong + Buff + Judgment > 0.0f`), finite `CounterChance` in `[0.0f, 1.0f]`, `BonusAttack >= 0`, and `BonusSpeed >= 0`.
5. If any phase has `JudgmentWeight > 0.0f`, require `FMath::IsFinite(BossJudgment.DamageMultiplier) && BossJudgment.DamageMultiplier > 0.0f` and `BossJudgment.CooldownTurns >= 0`.

### 3.3 Boss Combat Events (`Source/BattleCore/Public/BattleEvents.h`)

Add three `EBattleEventType` enumerators:
- `BossPhaseShifted`: `Source = boss, Target = boss, Amount = 1-based phase number (2..N), Index = 0-based phase index, Element = new active element`.
- `BossJudgmentWindup`: `Source = boss, Target = INDEX_NONE, Element = active element`.
- `BossJudgmentUnleashed`: `Source = boss, Target = INDEX_NONE, Element = active element`.

### 3.4 AI & Simulation State Machine (`BattleEnemyBrain.h/.cpp`, `BattleSimulation.h/.cpp`)

- **`EEnemyAction` & `FBattleEnemyBrain`:**
  - Add `JudgmentWindup` to `EEnemyAction`.
  - Extend `FBattleEnemyBrain::ChooseAction(const FEnemyBehavior& Behavior, FRandomStream& Stream, float JudgmentWeight = 0.0f)` to roll across `BasicWeight + StrongWeight + BuffWeight + FMath::Max(0.0f, JudgmentWeight)` (default `0.0f` preserves exact existing RNG behavior for all non-boss enemies).
- **`FCombatantState` (`BattleSimulation.h`):**
  - Add `int32 BossPhaseIndex = 0;`, `bool bJudgmentCharged = false;`, `int32 JudgmentCooldownTurns = 0;`.
  - Add helper getters:
    - `EBattleElement GetActiveElement() const`: returns `Setup.BossPhases[BossPhaseIndex].Element` when `Setup.IsBoss() && Setup.BossPhases.IsValidIndex(BossPhaseIndex)`, else `Setup.Element`.
    - `const FEnemyBehavior& GetActiveBehavior() const`: returns active phase `Behavior` for bosses, else `Setup.Behavior`.
    - `EBattleStatus GetActiveStrongAttackStatus() const`: returns active phase `StrongAttackStatus` for bosses, else `Setup.StrongAttackStatus`.
- **Stat, Affinity & Counter Hooks (`BattleSimulation.cpp`):**
  - `EffectiveAttack(Index)` adds `BossPhases[BossPhaseIndex].BonusAttack` before `BuffTurnsRemaining` (`1.25f`) scaling.
  - `EffectiveSpeed(Index)` adds `BossPhases[BossPhaseIndex].BonusSpeed` before `Haste` (`1.30f`) scaling.
  - `ComputeDamage`, `BeginNextTurn` Burn tick affinity, and `RunEnemyTurn` StrongAttack element read `GetActiveElement()`.
  - `Attack(TargetIndex)` counter-beat roll uses `Defender.GetActiveBehavior()`.
- **HP-Threshold Phase Shift (`EvaluateBossPhaseShift(int32 TargetIndex)` inside `ApplyDamage`):**
  - Runs immediately after `Victim.HP` updates and `DamageDealt` emits, whenever `Victim.IsAlive() && Victim.Setup.IsBoss()`.
  - Computes `HPRatio = static_cast<float>(Victim.HP) / static_cast<float>(FMath::Max(1, Victim.Setup.Stats.MaxHP))` and advances `Victim.BossPhaseIndex` directly to the deepest phase with `HPRatio <= MaxHPPercentThreshold + 1e-6f` (supporting multi-threshold skips on massive Ascended bursts).
  - On phase shift:
    1. Purges negative statuses (`Burn`, `Sunder`) from `Victim.ActiveStatuses`, emitting `StatusExpired` for each removed status.
    2. Clears `Victim.bJudgmentCharged = false` so a phase push never immediately bursts without a fresh telegraph.
    3. Updates ATB speed via `Timeline.SetSpeed(TargetIndex, EffectiveSpeed(TargetIndex))`.
    4. Emits `BossPhaseShifted` (`Source = TargetIndex, Target = TargetIndex, Amount = Victim.BossPhaseIndex + 1, Index = Victim.BossPhaseIndex, Element = Victim.GetActiveElement()`).
  - On `CombatantDefeated`: resets `Victim.bJudgmentCharged = false` and `Victim.JudgmentCooldownTurns = 0`.
- **Telegraphed AoE State Machine (`RunEnemyTurn(int32 EnemyIndex)`):**
  1. **If `Enemy.bJudgmentCharged` is true (Unleash Turn):**
     - Clears `Enemy.bJudgmentCharged = false` and sets `Enemy.JudgmentCooldownTurns = FMath::Max(0, Enemy.Setup.BossJudgment.CooldownTurns)`.
     - Resolves `JudgmentElement = Enemy.GetActiveElement()` and `JudgmentStatus = Enemy.GetActiveStrongAttackStatus()`.
     - Emits `BossJudgmentUnleashed(EnemyIndex, INDEX_NONE, 0)` with `.Element = JudgmentElement`.
     - For each living party combatant `AllyIdx`: computes `ComputeDamage(EnemyIndex, AllyIdx, Enemy.Setup.BossJudgment.DamageMultiplier, 1.0f, JudgmentElement, &Affinity)`, calls `ApplyDamage(EnemyIndex, AllyIdx, Damage, JudgmentElement, Affinity)`, and if `Combatants[AllyIdx].IsAlive() && JudgmentStatus != EBattleStatus::None`, calls `ApplyStatus(EnemyIndex, AllyIdx, JudgmentStatus, BattleRules::DefaultStatusTurns)`.
     - Decrements `Enemy.BuffTurnsRemaining` (emitting `EnemyBuffEnded` on zero), calls `TickCombatantStatuses(EnemyIndex)`, calls `CheckBattleEnd()`, and returns.
  2. **Otherwise (Standard / Windup Turn):**
     - Captures `const bool bOnJudgmentCooldown = (Enemy.JudgmentCooldownTurns > 0);` and if `bOnJudgmentCooldown`, decrements `--Enemy.JudgmentCooldownTurns`.
     - Computes `EffectiveJudgmentWeight = (!bOnJudgmentCooldown && Enemy.Setup.IsBoss() && Enemy.Setup.BossPhases.IsValidIndex(Enemy.BossPhaseIndex)) ? Enemy.Setup.BossPhases[Enemy.BossPhaseIndex].JudgmentWeight : 0.0f` (enforcing `CooldownTurns` full non-Judgment boss turns after unleashing).
     - Calls `FBattleEnemyBrain::ChooseAction(Enemy.GetActiveBehavior(), Stream, EffectiveJudgmentWeight)`.
     - When `Action == EEnemyAction::JudgmentWindup`: sets `Enemy.bJudgmentCharged = true`, emits `BossJudgmentWindup(EnemyIndex, INDEX_NONE, 0)` with `.Element = Enemy.GetActiveElement()`, ticks `BuffTurnsRemaining` / `TickCombatantStatuses(EnemyIndex)`, and returns.
     - Otherwise executes `Buff`, `BasicAttack`, or `StrongAttack` using `GetActiveElement()` and `GetActiveStrongAttackStatus()`.

### 3.5 Campaign Clear Predicate (`BattleProgression.h/.cpp`)

- Add `bool bCampaignCleared = false;` to `FVictorySummary`.
- Add `static bool IsCampaignCleared(const FCampaignState& InState, const TArray<FEncounterCampaignSpec>& InEncounters);`: returns `false` if `InEncounters.IsEmpty()`, otherwise `true` if every encounter in `InEncounters` with a non-`None` `EncounterId` is present in `InState.ClearedEncounters`.

---

## 4. Section 2 — `AscendantGame` Sovereign Assets, `Astral Crown`, Field Apex & SaveGame Persistence

### 4.1 `UEnemyDefinition` Boss Authoring (`BattleDefinitions.h/.cpp`, `BattleSetupBuilder.cpp`)

- Add `USTRUCT(BlueprintType) struct ASCENDANTGAME_API FBossPhaseSpecDef`:
  - `MaxHPPercentThreshold`, `Element` (`EBattleElementType`), `BasicWeight`, `StrongWeight`, `BuffWeight`, `JudgmentWeight`, `CounterChance`, `StrongAttackStatus` (`EBattleStatusType`), `BonusAttack`, `BonusSpeed`, plus `FBossPhaseSpec ToCore() const`.
- `UEnemyDefinition` adds:
  - `TArray<FBossPhaseSpecDef> BossPhases;`
  - `float JudgmentDamageMultiplier = 1.45f;`
  - `int32 JudgmentCooldownTurns = 2;`
  - `UFUNCTION(BlueprintCallable)` seeding helpers: `ClearBossPhases()`, `AddBossPhase(...)`, `SetBossJudgment(float InDamageMultiplier, int32 InCooldownTurns)`.
  - `#if WITH_EDITOR IsDataValid` checks matching `FBattleSetupValidator`'s boss phase constraints.
- `FBattleSetupBuilder::MakeEnemySetup` copies `BossPhases` (`ToCore()`) and `BossJudgment` (`JudgmentDamageMultiplier`, `JudgmentCooldownTurns`).

### 4.2 Seeded Sanctum Sovereign, Encounter 3 & 14th Gear Asset (`Content/Python/seed_battle_content.py`)

- **`DA_Enemy_SanctumSovereign`** (`/Game/Battle/Enemies/DA_Enemy_SanctumSovereign`):
  - `EnemyId = "SanctumSovereign"`, `DisplayName = "Sanctum Sovereign"`
  - Base Stats: `2400 MaxHP`, `74 ATK`, `26 DEF`, `13 SPD`, `XPReward = 900`, `Element = Astral`
  - Visuals: `Humanoid` AnimSet (`DA_AnimSet_Humanoid`), `Scale = 1.28f`, Body Tint `(0.92, 0.78, 0.34)`, Weapon `SM_Weapon_Broadblade` on `weapon_r` tinted `(0.98, 0.82, 0.34)`
  - `BossJudgment`: `DamageMultiplier = 1.45f`, `CooldownTurns = 2`
  - **3 Phases (`BossPhases`):**

| Phase | Threshold | Element | Bonus ATK / SPD | Basic / Strong / Buff / Judgment | Strong & Judgment Status | Counter |
|---|---|---|---|---|---|---|
| **I — Astral Ward** | `1.00` | `Astral` | `+0 / +0` | `0.45 / 0.35 / 0.20 / 0.00` | `Sunder` | `0.25` |
| **II — Solar Crucible** | `0.65` | `Ember` | `+6 / +2` | `0.25 / 0.35 / 0.10 / 0.30` | `Burn` | `0.35` |
| **III — Eclipse Overdrive** | `0.30` | `Eclipse` | `+12 / +4` | `0.15 / 0.35 / 0.10 / 0.40` | `Sunder` | `0.45` |

- **`DA_Gear_AstralCrown`** (`/Game/Battle/Gear/DA_Gear_AstralCrown`):
  - `GearId = "AstralCrown"`, `DisplayName = "Astral Crown"`, `Description = "Sovereign diadem woven from astral light, elevating every strike and spell."`, `Slot = Relic`, `RestrictedHeroId = None`, `+50 MaxHP, +20 MaxMP, +6 ATK, +6 DEF, +2 SPD`, `SpiritGainBonus = 0.25f`, `SpellPowerBonus = 0.25f`.
  - Registered as the 14th entry in `DA_Campaign_Sanctum->GearCatalog`.
- **`DA_Encounter_SanctumSovereign`** (`/Game/Battle/Encounters/DA_Encounter_SanctumSovereign`):
  - Party `[Rhen, Iselle, Brannoc]` vs `[SanctumSovereign]`, `DA_Juice_Default`, `DA_Arena_AstralSanctum`.
  - Registered on `DA_Campaign_Sanctum` as **Encounter 3** (`EncounterId = "SanctumSovereign"`, `DisplayName = "Sanctum Sovereign"`, `RecommendedLevel = 5`, Guaranteed Drops: `2× StarwellElixir, 1× DawnsparkBalm, 1× MoondewPhial`, First-Clear Gear Drop: `[DA_Gear_AstralCrown]`).

### 4.3 Inner Sanctum Dais Apex Staging (`FieldSanctumLayout`, `FieldGuardianActor`, `FieldPlayerController`)

- `FFieldGuardianSpec` adds `float IdleYawDegrees = 90.0f;`.
- `FFieldSanctumLayout::BuildSanctumApproach()` adds 4th milestone guardian **`Guardian_SanctumSovereign`**:
  - `MatchingEncounterId = TEXT("SanctumSovereign")`, `EncounterIndex = 3`
  - `EnemyAssetPath = TEXT("/Game/Battle/Enemies/DA_Enemy_SanctumSovereign.DA_Enemy_SanctumSovereign")`
  - `PatrolStart = PatrolEnd = FVector(13150.0, 0.0, 480.0)` (on the solid `1425 cm` top deck of `SM_Arena_Dais`), `PatrolSpeed = 0.0f`, `SightRadius = 0.0f`, `EngageRadius = 0.0f`, `IdleYawDegrees = 180.0f` (facing `-X` down the promenade).
- `AFieldGuardianActor::InitializeGuardian` & `UpdateAlertAndPatrol`:
  - When `Spec.PatrolSpeed <= 0.0f || Spec.PatrolStart.Equals(Spec.PatrolEnd, 1.0)`, holds `FRotator(0.0, Spec.IdleYawDegrees, 0.0)` in `Idle`.
  - When `Spec.SightRadius <= 0.0f || Spec.EngageRadius <= 0.0f`, never enters chase or triggers proximity aggro (`OutTriggeredEngage = false`) — engaging ONLY on explicit Interact (`HandleGuardianInteract`).
- `InnerSanctumDais` zone retains `EncounterIndex = 2` so random roaming Threat on the Dais stays capped at `ShatteredDaisVanguard` and never surprises the player with the Sovereign.
- `FFieldSanctumLayout::FindGuardianIdForEncounterId(TEXT("SanctumSovereign"))` returns `TEXT("Guardian_SanctumSovereign")`.

### 4.4 SaveGame v4 Compatibility & Campaign Clear Persistence (`AscendantCampaignSubsystem`)

- `UAscendantCampaignSubsystem::IsCampaignCleared() const` returns `FBattleProgression::IsCampaignCleared(State, EncounterSpecs)`.
- `UAscendantCampaignSubsystem::RecordBattleVictory` sets `OutSummary.bCampaignCleared = IsCampaignCleared()` right after `FBattleProgression::ApplyBattleVictory(...)`.
- `FAscendantSaveSlotSummary` adds `bool bCampaignCleared = false;`, populated in `GetSlotSummary` via `FBattleProgression::IsCampaignCleared(CandidateState, EncounterSpecs)`.
- No `UAscendantSaveGame::CurrentSaveVersion` bump needed: `ClearedEncounters`, `DefeatedGuardians`, and `Armory` already round-trip seamlessly in SaveGame v4 (and v1–v3 legacy saves remain 100% loadable).

---

## 5. Section 3 — Top-Center Boss Banner, Live Phase Presentation, Campaign Clear UI & Localization

### 5.1 Top-Center Boss HUD Banner (`UBattleBossBannerWidget`, `UBattleHUDWidget`, `FBattleHudViewModel`)

- **`FBattleHudViewModel`:**
  - `FBattleStatusRow` adds `bool bIsBoss = false;`, `int32 BossPhaseNumber = 1;`, `bool bJudgmentCharged = false;`, and populates `Row.Element = State.GetActiveElement();`.
  - Add `static FText RomanNumeral(int32 InNumber)` (`1 -> "I"`, `2 -> "II"`, `3 -> "III"`, fallback `FText::AsNumber(InNumber)`).
- **`UBattleBossBannerWidget`** (`Source/AscendantGame/Public/UI/BattleBossBannerWidget.h`, `Private/UI/BattleBossBannerWidget.cpp`):
  - Pure C++ UMG widget (`Width = 560.0f`) anchored top-center on `UBattleHUDWidget`'s `RootCanvas` at `(0.0f, 76.0f)` (`ZOrder = 22`), right below `TurnOrderWidget`.
  - Displays:
    - Top row: Boss Name (`FontSizeHeading`, gold) + Phase & Element badge (`Boss_PhaseLabel`: `"PHASE {0} • {1}"`, e.g., `"PHASE II • EMBER"`).
    - Middle row: Wide Boss HP `UProgressBar` tinted to the current Element color + numeric `"HP / MaxHP"` readout.
    - Bottom row (collapsed unless windup is active): Pulsing amber/crimson warning bar with `Boss_JudgmentWarning` (`"SOVEREIGN JUDGMENT IMMINENT — DEFEND OR WARD!"`).
  - Accessors for tests: `GetBossNameText()`, `GetPhaseBadgeText()`, `GetHPText()`, `IsWarningVisible()`, `GetWarningText()`.
- **Event-Driven Presentation Tracking (`UBattleHUDWidget`):**
  - Stores `int32 PresentedBossIndex = INDEX_NONE;`, `int32 PresentedBossPhase = 1;`, `EBattleElement PresentedBossElement = EBattleElement::None;`, `int32 PresentedBossHP = 0;`, `int32 PresentedBossMaxHP = 1;`, `bool bPresentedBossWindup = false;`.
  - On `BattleStarted`: scans `Sim` for the first enemy with `Setup.IsBoss()`, initializes presented boss fields from `Setup` (`Phase = 1`, `Element = BossPhases[0].Element`, `HP = MaxHP = Stats.MaxHP`, `bWindup = false`), and shows `BossBannerWidget` (or collapses it if no boss is present).
  - On `DamageDealt` targeting `PresentedBossIndex`: subtracts `Event.Amount` (clamped `>= 0`).
  - On `Healed` targeting `PresentedBossIndex`: adds `Event.Amount` (clamped `<= PresentedBossMaxHP`).
  - On `BossPhaseShifted` from `PresentedBossIndex`: updates `PresentedBossPhase = Event.Amount`, `PresentedBossElement = Event.Element`, clears `bPresentedBossWindup = false`.
  - On `BossJudgmentWindup` from `PresentedBossIndex`: sets `bPresentedBossWindup = true`.
  - On `BossJudgmentUnleashed` or `CombatantDefeated` (`Target == PresentedBossIndex`): clears `bPresentedBossWindup = false` (and sets `PresentedBossHP = 0` on defeat).

### 5.2 Live 3D Boss Tint, Popups, Audio & VFX Feedback

- **`ABattleCombatantActor::SetPhaseTintOverride(const FLinearColor& InBodyTint, const FLinearColor& InWeaponTint)`:**
  - Updates `BaseTint = InBodyTint`, `WeaponTint = InWeaponTint`, refreshes body `DynamicMaterials` and `WeaponMaterials` immediately, and exposes `GetBaseTint()` / `GetWeaponTint()`.
- **`ABattleDirector::HandleFlowEvent`:**
  - `BossPhaseShifted`: resolves phase tint (`Astral` `(0.92, 0.78, 0.34)` / `(0.98, 0.82, 0.34)`, `Ember` `(0.96, 0.36, 0.14)` / `(1.00, 0.68, 0.18)`, `Eclipse` `(0.48, 0.20, 0.78)` / `(0.76, 0.42, 0.98)`), calls `SourceActor->SetPhaseTintOverride(...)`, `SourceActor->NotifyEnemyBuff()`, and `CameraRig->AddShake(ShakeHeavy, 0.32f)`.
  - `BossJudgmentWindup`: calls `SourceActor->NotifyEnemyBuff()` and focuses `CameraRig` on `SourceActor`.
  - `BossJudgmentUnleashed`: calls `CameraRig->AddShake(ShakeHeavy, 0.35f)`.
- **`UBattleHUDWidget::SpawnPopupForEvent`:**
  - `BossPhaseShifted` → `Popup_BossPhaseShift` (`"PHASE {0} — {1}!"`) in `EBattlePopupStyle::Weak` above `Event.Source`.
  - `BossJudgmentWindup` → `Popup_BossWindup` (`"GATHERING RADIANCE!"`) in `EBattlePopupStyle::Weak` above `Event.Source`.
  - `BossJudgmentUnleashed` → `Popup_BossJudgment` (`"SOVEREIGN JUDGMENT!"`) in `EBattlePopupStyle::Weak` above `Event.Source`.
- **`FBattleAudioCuePlanner::PlanForEvent`:**
  - `BossPhaseShifted` → `EBattleSoundCue::AscendTransform` (`Volume = 1.0f`, `Pitch = 0.92f`).
  - `BossJudgmentWindup` → `EBattleSoundCue::CounterWarning` (`Volume = 0.95f`, `Pitch = 0.85f`).
  - `BossJudgmentUnleashed` → `EBattleSoundCue::EnemyHeavyAttack` (`Volume = 1.0f`, `Pitch = 0.88f`).
- **`FBattleVfxCuePlanner::PlanForEvent`:**
  - `BossPhaseShifted` → detaches `EnemyBuffAura` on `Event.Source` (if winding up) and spawns `AscendExplosion` tinted to `Event.Element` (`Scale = 1.25f`) on `SourceAnchor.FocusLocation`.
  - `BossJudgmentWindup` → attaches persistent `EnemyBuffAura` tinted to `Event.Element` (`Scale = 1.20f`) on `Event.Source`.
  - `BossJudgmentUnleashed` → detaches `EnemyBuffAura` on `Event.Source` and spawns `HeavyHit` tinted to `Event.Element` (`Scale = 1.10f`) on every `PresentedAlive` party combatant.

### 5.3 Campaign Clear UI & Pacified Field Free-Roam

- **`UBattleResultsWidget::ShowCampaignVictory`:**
  - When `InSummary.bCampaignCleared` is true: sets `TitleLabel` to `Victory_CampaignClearTitle` (`"SANCTUM RECLAIMED"`), prepends `Victory_CampaignClearSubtitle` (`"Campaign Clear — The Astral Sanctum stands restored!"`) to `Lines`, renders `Victory_GearDrop` (`"Acquired Astral Crown!"`) on first clear, and keeps the standard `Return to Sanctum` / `Camp & Party` / `Replay` actions.
- **`UBattleCampWidget`:**
  - When `Subsystem.IsCampaignCleared()`: appends `Camp_CampaignClearBadge` (`"★ SANCTUM CLEAR"`) to `TitleLabel` (e.g., `"Camp & Party  —  ★ SANCTUM CLEAR"`).
  - On the `Save & Load` tab, whenever `Summary.bOccupied && Summary.bCampaignCleared`, appends `Camp_SlotClearedTag` (`"★ CLEAR"`) to the slot badge.
- **`UFieldHUDWidget` & `AFieldPlayerController`:**
  - When `Sub && Sub->IsCampaignCleared()`:
    - `AFieldPlayerController` passes `bHostile = false` to `ThreatModel.SetZone(ZoneIdx, false, 0.0f)` and keeps `ThreatModel` at `0.0f` (`Safe`) across all 4 zones so random roaming Threat encounters never trigger post-clear.
    - `UFieldHUDWidget::RefreshThreat` (accepting optional `bool bInCampaignCleared = false`) renders `Field_Threat_Pacified` (`"Sanctum Reclaimed ★"`) in gold (`PerfectColor()`) with `0.0f` bar fill.
    - All 4 encounters (including `Sanctum Sovereign`) remain selectable and replayable anytime via Camp `Encounters`.

### 5.4 Localization Keys (`BattleText.cpp` ↔ `Content/Localization/StringTables/BattleUI.csv`)

10 new keys added in strict 1:1 parity (bringing total keys from `170` to `180`):
- `Boss_PhaseLabel` (`"PHASE {0} • {1}"`)
- `Boss_JudgmentWarning` (`"SOVEREIGN JUDGMENT IMMINENT — DEFEND OR WARD!"`)
- `Popup_BossPhaseShift` (`"PHASE {0} — {1}!"`)
- `Popup_BossWindup` (`"GATHERING RADIANCE!"`)
- `Popup_BossJudgment` (`"SOVEREIGN JUDGMENT!"`)
- `Victory_CampaignClearTitle` (`"SANCTUM RECLAIMED"`)
- `Victory_CampaignClearSubtitle` (`"Campaign Clear — The Astral Sanctum stands restored!"`)
- `Camp_CampaignClearBadge` (`"★ SANCTUM CLEAR"`)
- `Camp_SlotClearedTag` (`"★ CLEAR"`)
- `Field_Threat_Pacified` (`"Sanctum Reclaimed ★"`)

---

## 6. Verification & Acceptance Criteria

Before Slice 5B is complete, fresh execution must pass ALL of the following with **0 failures** and **0 warnings**:

1. **Build & Purity:** `scripts/build.sh` exits `0` (`bWarningsAsErrors = true`); `Source/BattleCore/BattleCore.Build.cs` remains strictly `"Core"`-only (`bUseUnity = false`).
2. **`BattleCore` Specs (`scripts/test.sh Ascendant.BattleCore`):**
   - New `Ascendant.BattleCore.BossPhases` verifies `FBossPhaseSpec` / `FBossJudgmentSpec` validation, HP-threshold Phase I → II → III transitions (including multi-phase skip on burst), debuff purge (`Burn`/`Sunder`), live elemental affinity shift, ATB speed/attack/counter escalation, 1-turn `BossJudgmentWindup` → party-wide `BossJudgmentUnleashed` with cooldown and `Defend`/`Barrier`/Elemental Ward/Status Immunity mitigation, and windup cancellation on phase shift.
   - Updated `BattleProgressionTests` verifies `FBattleProgression::IsCampaignCleared`.
   - All `138` existing `BattleCore` specs pass unchanged.
3. **`AscendantGame` Specs & `ArenaE2E`:**
   - New `Ascendant.Game.Battle.SovereignFinale` verifies `UBattleBossBannerWidget` visibility/hidden-on-non-boss/event-driven phase & windup warning updates, `ABattleCombatantActor::SetPhaseTintOverride`, `BossPhaseShifted`/`BossJudgmentWindup`/`BossJudgmentUnleashed` popups/audio/VFX, `Victory_CampaignClearTitle` & `Astral Crown` drop, Camp `★ SANCTUM CLEAR` & Save Slot `★ CLEAR` round-trip, pacified post-clear field Threat (`Field_Threat_Pacified`), stationary `Guardian_SanctumSovereign` interact-only behavior, and Camp Sovereign Rematch.
   - Updated `Ascendant.Game.Content` verifies `DA_Enemy_SanctumSovereign`, `DA_Encounter_SanctumSovereign`, `DA_Gear_AstralCrown` (`14` total gear assets, `4` total encounters), and geared Lv 5..10 Sovereign setups.
   - Updated `Ascendant.Game.Field` verifies 4 milestone guardians including stationary `Guardian_SanctumSovereign` at `(13150, 0, 480)`.
   - `Ascendant.Game.Text` verifies `180/180` 1:1 key parity; `Audio.Planner`, `VFX.Planner`, `UI.HudViewModel`, `UI.CampModel`, `Battle.Camp`, `Battle.GearAndArmory`, `Campaign`, and `ArenaE2E` all PASS (`0` warnings).
4. **Seeding, Python & Git LFS:** 2× `scripts/seed-content.sh` (`SEED OK` both runs), 5/5 Python unit tests, clean `git status --short`, empty `Saved/SaveGames/`, and all 3 new `.uasset` files (`DA_Enemy_SanctumSovereign`, `DA_Encounter_SanctumSovereign`, `DA_Gear_AstralCrown`) + `DA_Campaign_Sanctum` tracked in Git LFS (`169` total LFS files).
