# Battle System Prototype — Design Spec

- **Date:** 2026-12-05
- **Project (working title):** Ascendant — an original spiritual successor to classic timing-based JRPGs
- **Sub-project:** 1 of N — Battle system (grey-box prototype)
- **Status:** Implemented (Plan 1 `BattleCore` + Plan 2 `AscendantGame` grey-box presentation)

## 1. Goal & Constraints

Build a playable, grey-box, turn-based battle prototype in Unreal Engine 5 whose core feel is:
timed button-press attack chains that build a meter which unlocks a temporary transformation.

**Constraints**
- **100% original IP.** No characters, names, story, art, audio, UI, or data from any existing game. Only general genre mechanics (turn-based combat, timed input, transformation) are shared. Working names below are placeholders and may be renamed.
- **C++-first.** All game rules in C++; Blueprints only for visuals/tuning.
- **Grey-box visuals.** UE5 mannequins and primitives; no art pipeline yet.
- **Platform:** macOS (Apple Silicon, M1 Max) dev machine; Xcode 27.2; Unreal Engine 5.8.4 at `/Users/Shared/Epic Games/UE_5.8`.

**Glossary (working names)**
| Term | Meaning |
|---|---|
| Chain Strike | A timed multi-beat attack; each beat is a button press judged against a timing window |
| Beat | One timed press within a Chain Strike |
| Spirit (SP) | Meter filled by Chain Strike hits |
| Ascension | Temporary transformation unlocked by a full Spirit meter |
| Ascended Strike | The Ascension-only attack: a sweeping needle on a dial with highlighted zones |
| Counter Beat | Enemy-triggered surprise beat inside a player's Chain Strike |

## 2. Out of Scope (this sub-project)

Magic, items, status effects, leveling/equipment, field exploration, field→battle transitions,
save/load, audio, final art, mid-battle Chain Strike switching, multiple Spirit levels.

## 3. Architecture

Approach: **pure-C++ rules core + Unreal presentation layer** (chosen over GAS and actor-embedded logic for testability and fit with turn-based play).

```mermaid
flowchart LR
  subgraph Core["BattleCore module (pure C++)"]
    State["BattleState"]
    Rules["Rules: damage, timeline, Ascension"]
    Chain["ChainStrike resolver"]
    Events["Event stream"]
  end
  subgraph Game["AscendantGame module (Unreal)"]
    BM["ABattleDirector"]
    Input["Enhanced Input (timestamped presses)"]
    View["Combatant actors + UMG UI"]
    Data["DataAssets"]
  end
  Data --> BM --> Rules
  Input --> Chain
  Events --> View
```

### 3.1 Project layout
```
LoD/
  Ascendant.uproject
  Source/
    BattleCore/          # Runtime module, no rendering/actor dependencies (Core only)
      Public/  Private/  Private/Tests/
    AscendantGame/       # Primary game module (actors, UI, input, DataAssets)
  Content/               # Grey-box maps, materials, UMG widgets
  docs/superpowers/      # Specs and plans
```

### 3.2 BattleCore (pure C++)
- Depends only on UE `Core` (containers, math, `FRandomStream`). No `UObject` actors, no rendering.
- **Input:** commands (`Attack(Target)`, `Defend`, `Ascend`, `StrikePress(TimeSeconds)`, `AdvanceTime(TimeSeconds)`). Enemy turns resolve instantly inside the core; the core never waits for presentation.
- **Output:** an ordered queue of events (`BattleStarted`, `TurnStarted`, `EnemyActionChosen`, `EnemyBuffed`, `EnemyBuffEnded`, `ChainStrikeBegan`, `CounterBeatScheduled`, `BeatJudged`, `ChainStrikeEnded`, `MasteryLevelUp`, `AscendedStrikeBegan`, `DialJudged`, `AscendedStrikeEnded`, `DamageDealt`, `Healed`, `SpiritChanged`, `Defended`, `Ascended`, `AscensionEnded`, `CombatantDefeated`, `Victory`, `Defeat`).
- Commands return a result (`Ok` / error code). Invalid commands never crash or mutate state.
- Deterministic given a seed.

### 3.3 AscendantGame (Unreal)
- `ABattleDirector` wraps `FBattleFlow` (which owns `FBattleSimulation`, `FBattleEventPlayback`, and `FBattleStrikeClock`), feeds it commands, and maps presented events onto stage actors and UMG widgets.
- `FBattleEventPlayback` plays queued events one at a time using `FBattleEventPacing` minimum durations (`BattleStarted` 1.2 s, `TurnStarted` 0.45 s, `EnemyActionChosen` 0.55 s, `EnemyBuffed` 0.8 s, `EnemyBuffEnded` 0.3 s, `DamageDealt` 0.45 s, `Healed` 0.5 s, `Defended` 0.6 s, `Ascended` 1.6 s with a 1.2 s director hold, `AscensionEnded` 0.8 s, `CombatantDefeated` 0.9 s, `StrikeEnded` 0.7 s, `MasteryLevelUp` 1.0 s, `BattleEnded` 0.5 s) plus explicit presentation holds, capped by a 4.0 s `SafetyTimeout`.
- Strike time starts when `ChainStrikeBegan`/`AscendedStrikeBegan` is presented; events emitted during an active strike before `ChainStrikeEnded`/`AscendedStrikeEnded` are broadcast live (`bLive = true`).
- Accessibility settings (`InputLatencyOffset`, `bTimingAssist`, `bAutoStrike`) can be updated between turns (`AwaitingCommand`) via `FBattleSimulation::UpdateAccessibility` and persisted in `UAscendantUserSettings`.
- Content is defined as DataAssets (`UChainStrikeDefinition`, `UCombatantDefinition`, `UEnemyDefinition`, `UBattleEncounterDefinition`) generated reproducibly from `Content/Python/seed_battle_content.py`.

### 3.4 Timing
- Presses are timestamped in the Enhanced Input `Started` callback using `FPlatformTime::Seconds()` (frame-granular real time unaffected by per-actor `CustomTimeDilation` hit-stop) relative to the moment strike presentation began, minus the player's calibrated input latency offset (−100…+100 ms).

## 4. Mechanics

### 4.1 Turn order — speed timeline
- Each combatant accumulates initiative by `Speed` per tick; acts upon reaching a threshold of 100 (then reduced by 100). Faster units may act twice before slower ones. When several are ready: highest initiative first, then higher Speed, then party before enemies, then lower slot index.
- Turn-order preview (next 8 turns) is exposed for UI.

### 4.2 Party commands
Attack (Chain Strike) · Defend · Ascend (only when Spirit is full).

### 4.3 Chain Strikes
- Each hero has 2–3 Chain Strikes; one is equipped pre-battle.
- Definition: ordered list of beats; each beat has `TargetTime`, `PerfectWindow`, `GoodWindow`, `DamageMultiplier`, `SpiritGain`.
- Judgment: `|press − target| ≤ PerfectWindow` → Perfect; `≤ GoodWindow` → Good; else / no press by window end → Miss.
- Miss ends the chain; previously landed beats still count.
- Perfect grants bonus Spirit (×1.5 of beat SpiritGain); Good grants base; Miss grants none.
- Hit quality multiplier: Perfect 1.25, Good 1.0.
- **Mastery:** a per-Chain-Strike completion counter (full chain, no Miss). Mastery level 1 at start; levels 2/3/4 at 10/25/50 completions; each level above 1 adds +10% damage and +10% Spirit gain (additive).
- UI: shrinking ring converging on a marker per beat.

### 4.4 Spirit & Ascension
- Spirit 0–100 (single level in prototype).
- Ascend consumes 100 Spirit and the hero's current turn; the hero is then transformed for their next 3 turns: +stat boost (ATK/DEF ×1.5), Attack becomes **Ascended Strike**.
- **Ascended Strike:** a needle sweeps a dial; up to 5 presses, each landing in a highlighted zone adds a hit (MoveMultiplier 0.8 per hit; no Spirit is gained while Ascended); a press outside a zone, a repeat press in the same zone pass, or no press within one full sweep, ends the sequence, and the sequence ends immediately if the target is defeated.
- Reverts automatically after the 3rd transformed turn resolves.

### 4.5 Defend
Until the hero's next turn: incoming damage ×0.5. On use: heal 10% max HP.

### 4.6 Enemies
- 3 grey-box enemy types, each with weighted-random actions (weights per enemy in DataAsset): basic attack (MoveMultiplier 1.0, random living hero), strong attack (1.6), self-buff (ATK ×1.25 for its next 2 turns).
- One enemy type has a 25% **Counter Beat** chance per Chain Strike targeting it: the counter replaces one randomly chosen beat (never the first) with a distinct prompt; missing it ends the chain and the enemy immediately deals a basic attack to the striker. Hitting it continues the chain normally.

### 4.7 Damage
`max(1, round((ATK × MoveMultiplier × QualityMultiplier − DEF) × Variance))`, Variance ∈ [0.9, 1.1] from seeded `FRandomStream`.

### 4.8 End of battle
Victory screen (XP shown, not applied) or Defeat screen with Retry.

## 5. Presentation (grey-box)
- One generated blank map (`/Game/Maps/L_BattleArena`); `ABattleArena` builds the floor disc, instanced pillar ring, sun/sky/atmosphere/fog, and exposure-clamped post-process volume in C++. Party stands on `-X` (screen left), enemies on `+X` (screen right) in centered formation slots.
- `ABattleCombatantActor` builds tinted grey-box primitive silhouettes (`Humanoid`, `Brute`, `Wisp`) using dynamic instances of `M_Greybox`, with optional `SkeletalMesh` + `IdleAnimation` fields on `FCombatantVisualSpec` to swap in UE5 mannequins without code changes. Ascension uses emissive material glow + 1.15× scale-up + a code-driven expanding emissive burst sphere (deferring Niagara VFX to the vertical-slice art sub-project).
- Camera (`ABattleCameraRig` + `FBattleShotMath`): 5 event-driven shots (`Overview`, `ActorFocus`, `StrikeCloseUp`, `TargetFocus`, `Victory`) with frame-rate-independent half-life smoothing and deterministic decaying camera shake.
- UMG (all widget trees built in C++ via `WidgetTree`, custom prompts drawn in `NativePaint`, zero Widget Blueprints): command/target menu, party & enemy status rows, 8-slot turn-order strip, Chain Strike shrinking ring & Counter Beat diamond prompt, Ascended Strike dial, shape+color world-projected popups, Victory/Defeat modal, Options modal, and interactive 8-pulse Latency Calibration modal.
- Enhanced Input: runtime-built actions (`UBattleInputConfig`) driven by `UAscendantInputSettings` (`Config/DefaultInput.ini`) for keyboard + gamepad + mouse without Slate focus traps.

## 6. Error Handling
- Core rejects invalid commands with error results (wrong actor's turn, Ascend without full Spirit, unknown target).
- DataAsset validation on load: non-empty beat lists, `PerfectWindow ≤ GoodWindow`, non-overlapping beat windows, positive stats.
- Presentation safety timeout prevents soft-locks.

## 7. Testing
- **Unit tests** (UE Automation Specs, run headless via `scripts/test.sh`, which launches `UnrealEditor-Cmd -game` because editor-mode headless runs crash in UE 5.8.4) for BattleCore: timeline order, damage formula, beat judgment boundaries, Spirit gain, mastery thresholds, Ascension enter/exit, Defend, Counter Beat, victory/defeat, invalid-command rejection.
- **Scripted battle test:** full battle with fixed seed + scripted inputs → asserted final state.
- **Manual playtest checklist:** timing-window feel, readability of prompts, camera clarity.

## 8. Milestones
| # | Milestone | Verification |
|---|---|---|
| 0 | UE 5.x installed; C++ project, Git + LFS | Builds and opens in editor |
| 1 | BattleCore: state, timeline, damage, commands | Unit tests pass |
| 2 | Chain Strike resolver + Spirit + mastery | Unit tests pass |
| 3 | Ascension + Ascended Strike, Defend, enemy AI, Counter Beat | Unit + scripted battle tests pass |
| 4 | Director, arena, mannequins, camera, event playback | Battle plays on-screen with auto-input |
| 5 | UMG UI + live input | Full battle playable by hand |
| 6 | Tuning pass; DataAssets for 3 heroes, 3 enemies | Playtest checklist |

## 9. Quality Bar (AAA target)

The project targets AAA *standards*. Visual fidelity scales with art content added after the grey-box; engineering and feel standards apply from day one.

**Engineering**
- Epic C++ Coding Standard; warnings treated as errors in project modules.
- Every BattleCore rule covered by automation tests; tests run headless from the command line before every commit.
- No hard-coded player-facing strings: core emits IDs; presentation resolves them via `FText` / String Tables (localization-ready).
- Deterministic core (seeded RNG) → reproducible bug reports and replays.

**Feel & responsiveness**
- Timing judgment uses the input event timestamp, minus a player-configurable **input latency offset** (default 0 ms, range −100…+100 ms) for display/controller lag calibration.
- Hit-stop, camera shake, and audio/visual feedback on every judged beat (presentation layer).

**Accessibility (built into core where rules are affected)**
- **Timing Assist** option: multiplies Perfect/Good windows by 1.5.
- **Auto-Strike** option: every beat judged Good automatically (for players who cannot do timed input).
- Prompts never rely on color alone (shape + color); full input remapping; gamepad-first UI navigation.

**Performance budgets (M1 Max, 1440p)**
- 60 fps target, 16.6 ms frame budget; BattleCore command processing < 0.1 ms.

**Vertical slice visual target (after grey-box, separate sub-project)**
- Lumen GI, Nanite environments, original MetaHuman-based heroes, Sequencer-driven Ascension cinematics, Niagara VFX, MetaSounds audio.

## 10. Future Sub-projects (not designed yet)
Vertical slice art & audio · Field exploration & encounters · Menus, inventory, leveling, equipment · Magic & status effects · Story/dialogue system · Original world & characters.
