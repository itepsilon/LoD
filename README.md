# Ascendant — Battle System Prototype

An original turn-based JRPG battle prototype built in C++20 on Unreal Engine 5.8.4. Combat centers on **Chain Strikes** (multi-beat timed button-press attack chains with enemy **Counter Beats**) that build **Spirit (SP)** to unlock **Ascension** (a 3-turn transformation featuring a sweeping-needle **Ascended Strike** dial).

All game rules and presentation logic live in C++ with zero Blueprint graphs or Widget Blueprints:
- **`BattleCore`** (`Source/BattleCore/`): Pure-C++ deterministic combat simulation depending only on UE `Core`.
- **`AscendantGame`** (`Source/AscendantGame/`): DataAssets, event-paced battle flow and director, code-built grey-box arena and procedural combatants, event-driven camera rig, Enhanced Input with latency calibration, and C++-constructed UMG/Slate UI.
- **Reproducible Content** (`Content/Python/seed_battle_content.py`): Generates all DataAssets (3 heroes, 7 Chain Strikes, 3 enemies, prologue encounter), the grey-box material (`M_Greybox`), and the arena map (`L_BattleArena`) headlessly.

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

# 2. Generate or refresh DataAssets, M_Greybox, and L_BattleArena.umap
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
   open Ascendant.uproject
   ```
   Or from the terminal:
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
- **Latency Calibration:** Interactive 8-pulse visual calibration tool that measures your press timing against converging rings, discards the single worst outlier (when ≥ 5 samples are recorded), and suggests a rounded millisecond offset.
- **Shape + Color Redundancy:** Normal beats use circular rings, Counter Beats use rotated diamond markers with `!`, party/enemy turn chips use distinct shapes, and result popups pair distinct icons (star, circle, X, diamond, plus) with color.

---

## Optional UE5 Mannequin Hookup

By default, combatants render C++-built grey-box primitive silhouettes (`Humanoid`, `Brute`, `Wisp`) so the repository stays lightweight and self-contained. To swap any hero or enemy onto the UE5 Mannequin:

1. In the Unreal Editor Content Browser, click **Add → Add Feature or Content Pack…** and add the **Third Person** template (C++ or Blueprint) to import `/Game/Characters/Mannequins/`.
2. Open any hero (`Content/Battle/Heroes/DA_Hero_*`) or enemy (`Content/Battle/Enemies/DA_Enemy_*`) DataAsset.
3. Under **Visual**:
   - Set **Skeletal Mesh** to `SKM_Manny` or `SKM_Quinn`.
   - Set **Idle Animation** to `MM_Idle` (or `MF_Idle`).
4. Save the DataAsset and press **Play** — `ABattleCombatantActor` automatically hides its primitive meshes and loops the skeletal idle animation while preserving all procedural lunges, jabs, hit-stop, and camera framing.
