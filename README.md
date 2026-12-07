# Ascendant — Battle System Prototype

An original turn-based JRPG battle prototype built in C++20 on Unreal Engine 5.8.4. Combat centers on **Chain Strikes** (multi-beat timed button-press attack chains with enemy **Counter Beats**) that build **Spirit (SP)** to unlock **Ascension** (a 3-turn transformation featuring a sweeping-needle **Ascended Strike** dial).

All game rules and presentation logic live in C++ with zero Blueprint graphs or Widget Blueprints:
- **`BattleCore`** (`Source/BattleCore/`): Pure-C++ deterministic combat simulation depending only on UE `Core`.
- **`AscendantGame`** (`Source/AscendantGame/`): DataAssets, event-paced battle flow and director, code-built grey-box arena and procedural combatants, event-driven camera rig, rhythmic audio + 3-stem music (`UBattleAudioPlayer` / `FBattleAudioCuePlanner`), Niagara VFX (`UBattleVfxPlayer` / `FBattleVfxCuePlanner`), Enhanced Input with latency calibration, and C++-constructed UMG/Slate UI.
- **Reproducible Content** (`Content/Python/seed_battle_content.py` + `Content/Python/synth_battle_audio.py`): Synthesizes 29 48 kHz mono SFX and 3 looping 16 s (`120 BPM`) stereo music stems into `Intermediate/AudioSeed/`, imports `/Game/Audio/SW_*`, duplicates UE 5.8 Niagara templates into `/Game/VFX/NS_*`, builds `/Game/Battle/Juice/DA_Juice_Default`, and generates all DataAssets (3 heroes, 7 Chain Strikes, 3 enemies, prologue encounter), `M_Greybox`, and `L_BattleArena` headlessly.

---

## Prerequisites

- **OS:** macOS (Apple Silicon)
- **Compiler:** Xcode 27.2+ command-line / app toolchain
- **Engine:** Unreal Engine **5.8.4** installed at `/Users/Shared/Epic Games/UE_5.8` (override with `export UE_ROOT="/path/to/UE_5.8"` if installed elsewhere)
- **VCS:** Git + Git LFS (`git lfs install`)

---

## Command-Line Workflow

Run all commands from the repository root:

```bash
# 1. Compile AscendantEditor (bWarningsAsErrors = true in all modules)
scripts/build.sh

# 2. Generate or refresh DataAssets, synthesized 48 kHz audio, Niagara VFX, DA_Juice_Default, M_Greybox, and L_BattleArena.umap
scripts/seed-content.sh

# 3. Run the fast headless automation test suite (BattleCore + AscendantGame)
scripts/test.sh

# 4. Run a targeted test subset by prefix
scripts/test.sh Ascendant.BattleCore
scripts/test.sh Ascendant.Game.Battle

# 5. Run the full-length map-level auto-play E2E test on L_BattleArena
scripts/test.sh ArenaE2E
```

---

## Opening in the Editor & Playing

1. Ensure the project is built and content is seeded (`scripts/build.sh && scripts/seed-content.sh`).
2. Launch the editor:
   ```bash
   open -a "/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor.app" --args "$PWD/Ascendant.uproject"
   ```
   Or directly via the binary:
   ```bash
   "/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/Ascendant.uproject"
   ```
3. The startup map `/Game/Maps/L_BattleArena` opens automatically. Press **Play (PIE)** in the toolbar to play the 3v3 prologue encounter (**Rhen**, **Iselle**, and **Brannoc** vs. **Husk Sentry**, **Ironhide Brute**, and **Mirror Wisp**).

### Standalone & URL Options

`AAscendantBattleGameMode` supports URL query options when launching standalone or opening maps:

- **Auto-play a battle with a fixed seed:**
  ```bash
  "/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor-Cmd" "$PWD/Ascendant.uproject" \
    "/Game/Maps/L_BattleArena?AutoPlay=1&Seed=7" -game -ResX=2560 -ResY=1440 -windowed
  ```
- **Skip battle startup (`?NoBattle`):** Used by `scripts/test.sh` (`/Engine/Maps/Entry?NoBattle`) so unit tests run in an idle world.

---

## Controls

Every action supports keyboard and gamepad simultaneously without requiring widget focus, plus mouse clicks on menu/modal buttons. Default bindings live in `Config/DefaultInput.ini` under `[/Script/AscendantGame.AscendantInputSettings]` (and in **Project Settings → Game → Ascendant Battle Input**).

| Action | Keyboard | Gamepad | Mouse |
|---|---|---|---|
| **Strike** (Chain Strike / Dial / Calibration) | `SpaceBar` | Face Button Bottom (`Cross` / `A`) | — |
| **Confirm** | `Enter`, `SpaceBar` | Face Button Bottom (`Cross` / `A`) | Left-click row / button |
| **Back / Cancel** | `Escape`, `BackSpace` | Face Button Right (`Circle` / `B`) | — |
| **Navigate Up / Down** | `W` / `S`, `Up` / `Down` | D-Pad Up/Down, Left Stick Up/Down | Hover / click row |
| **Navigate Left / Right** (Target & Sliders) | `A` / `D`, `Left` / `Right` | D-Pad Left/Right, Left Stick Left/Right | Click target / adjust |
| **Options Menu** (between turns or on results) | `Tab`, `O` | Special Right (`Options` / `Menu`) | — |

---

## Accessibility & Timing Calibration

Press **Tab** / **O** / **Gamepad Options** during any `AwaitingCommand` turn or on the Victory/Defeat screen to open **Options**. Settings persist in `GameUserSettings.ini` via `UAscendantUserSettings` and apply immediately between turns:

- **Timing Assist:** Widens all Chain Strike Perfect/Good windows and Ascended Strike dial zones by **×1.5**. Every encounter is validated at load time so widened windows never overlap.
- **Auto-Strike:** Automatically lands every Chain Strike beat as *Good* and hits every Ascended Strike dial zone without timed button presses.
- **Input Latency Offset (−100 ms … +100 ms):** Subtracted from Strike input timestamps to compensate for display and controller latency.
- **Latency Calibration:** Interactive 8-pulse audiovisual calibration tool that measures your press timing against converging rings paired with zero-latency `SW_CalibrationPulse` ticks, discards the single worst outlier (when ≥ 5 samples are recorded), and suggests a rounded millisecond offset.
- **Audio Beat Guide (On / Off):** Enables pre-beat anticipation whooshes, distinct Counter Beat warnings, and Ascended Strike dial zone ticks timed off the undilated strike clock (`FBattleFlow::GetStrikeElapsed`).
- **Music Volume (0% … 100%, step 5%, default 70%):** Live volume slider for the 3-stem adaptive battle soundtrack; takes effect immediately.
- **SFX Volume (0% … 100%, step 5%, default 85%):** Live volume slider for combat, UI, and calibration sound effects; takes effect immediately.
- **Shape + Color Redundancy:** Normal beats use circular rings, Counter Beats use rotated diamond markers with `!`, party/enemy turn chips use distinct shapes, and result popups pair distinct icons (star, circle, X, diamond, plus) with color.

---

## Rhythmic Audio, 3-Stem Music & Niagara VFX

Battle presentation juice is driven by pure-C++ cue planners paired with thin UE runtime players (keeping `BattleCore` 100% audio/VFX-free and headless test runs warning-free under `-nosound -nullrhi`):

- **Rhythmic Audio (`FBattleAudioCuePlanner` + `UBattleAudioPlayer`):**
  - Maps all combat, UI, and calibration events to 29 `EBattleSoundCue` slots.
  - Emits pre-beat anticipation cues (`BeatAnticipation`, `CounterWarning`) and Ascended Strike dial zone-entry ticks (`DialZoneEnter`) from the undilated real-time strike clock (`FBattleFlow::GetStrikeElapsed`) so hit-stop dilation never drifts rhythm cues.
  - Escalates Chain Strike hit pitch by **+2 semitones** per consecutive beat for unmistakable musical combo feedback.
- **3-Stem Adaptive Music (`SW_Music_Base`, `SW_Music_Strike`, `SW_Music_Ascended`):**
  - Three phase-locked `16.0 s` (`768,000`-frame, `120 BPM`) stereo loops imported with `bLooping = true` and `EVirtualizationMode::PlayWhenSilent` so silent stems stay sample-accurate across bar boundaries.
  - Smoothly swells the **Strike** stem during active Chain/Ascended Strikes and layers the **Ascended** stem whenever any party hero is Ascended, ducking cleanly on Victory/Defeat stingers.
- **Niagara VFX (`FBattleVfxCuePlanner` + `UBattleVfxPlayer`):**
  - Spawns 8 one-shot world-space burst cues (`PerfectHit`, `GoodHit`, `CounterFlash`, `EnemyHit`, `HeavyHit`, `HealShimmer`, `AscendExplosion`, `DefeatBurst`) with `ENCPoolMethod::AutoRelease` so combatant `CustomTimeDilation` hit-stop never freezes impact particles.
  - Manages 3 persistent combatant aura loops (`AscensionAura`, `EnemyBuffAura`, `DefendAura`) attached to `ABattleCombatantActor` and torn down automatically when states expire or combatants fall.

### Drop-In Asset Swapping (`DA_Juice_Default` & `FCombatantJuiceOverrides`)

All audio and VFX references are data-driven soft references (`TSoftObjectPtr`) preloaded at encounter startup:

1. **Encounter-wide swap:** Open `/Game/Battle/Juice/DA_Juice_Default` (`UBattleJuiceTheme`) — or duplicate it and assign your custom theme to an encounter's **Presentation → Juice Theme** (`UBattleEncounterDefinition::JuiceTheme`) — to replace any of the 29 SFX slots, 3 music stems, or 11 Niagara systems with authored `USoundWave`/`USoundCue`/`MetaSoundSource` or `UNiagaraSystem` assets.
2. **Per-combatant overrides:** Open any hero (`DA_Hero_*`) or enemy (`DA_Enemy_*`) DataAsset and set **Juice → Juice Overrides** (`FCombatantJuiceOverrides::AttackImpactSoundOverride` and `HitVfxOverride`) to override that combatant's attack impact sound or hit burst without modifying `DA_Juice_Default`. Unset slots automatically fall back to the encounter theme.

---

## Optional UE5 Mannequin Hookup

By default, combatants render C++-built grey-box primitive silhouettes (`Humanoid`, `Brute`, `Wisp`) so the repository stays lightweight and self-contained. To swap any hero or enemy onto the UE5 Mannequin:

1. In the Unreal Editor Content Browser, click **Add → Add Feature or Content Pack…** and add the **Third Person** template (C++ or Blueprint) to import `/Game/Characters/Mannequins/`.
2. Open any hero (`Content/Battle/Heroes/DA_Hero_*`) or enemy (`Content/Battle/Enemies/DA_Enemy_*`) DataAsset.
3. Under **Visual**:
   - Set **Skeletal Mesh** to `SKM_Manny` or `SKM_Quinn`.
   - Set **Idle Animation** to `MM_Idle` (or `MF_Idle`).
4. Save the DataAsset and press **Play** — `ABattleCombatantActor` automatically hides its primitive meshes and loops the skeletal idle animation while preserving all procedural lunges, jabs, hit-stop, and camera framing.
