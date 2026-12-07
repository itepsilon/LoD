# Sequencer Ascension Cinematics & Lumen/Nanite Arena Art (Slice 2C) — Design Spec

- **Date:** 2026-12-06
- **Project (working title):** Ascendant
- **Sub-project:** 2C of N — Vertical Slice Feel: Sequencer Ascension Cinematics & Lumen/Nanite Arena Art
- **Depends on:** Sub-project 1 (`BattleCore` + `AscendantGame`), Slice 2A (`feat/combat-audio-vfx` merged on `main`), and Slice 2B (`feat/skeletal-combat-animations` merged on `main`)
- **Status:** Drafted from approved brainstorming decisions, pending written-spec review

## 1. Goal & Scope

Elevate `L_BattleArena` from a flat grey-box cylinder stage with a static Ascension camera hold into a vertical-slice showcase featuring **per-hero 3-shot Unreal Sequencer (`ULevelSequence`) Ascension transformation cinematics** (with instant skip and an accessibility pacing toggle) set inside a **7-piece Nanite architectural battle stage ("Shattered Astral Sanctum")** illuminated by **Lumen GI, Lumen Reflections, Virtual Shadow Maps**, and reactive Ascension mood lighting—while keeping every `ULevelSequence` and architectural mesh 1-click data-swappable via DataAssets.

### In Scope (Slice 2C)
- **Sequencer Ascension Cinematics:**
  - `EAscendCinematicMode` (`Full`, `Short`, `Off`) persisted in `UAscendantUserSettings` and exposed as a 9th row (**Ascension Cinematics**) in `FBattleOptionsModel` / `UBattleOptionsWidget`.
  - Pure-C++ `UObject`-free `FBattleCinematicPlanner` + runtime `UBattleCinematicPlayer` driving real `ALevelSequenceActor` / `ULevelSequencePlayer` playback anchored dynamically to the ascending hero's slot transform via `UDefaultLevelSequenceInstanceData::TransformOrigin`.
  - 4 seeded, Sequencer-editable `ULevelSequence` assets (`/Game/Cinematics/LS_Ascend_{Default,Rhen,Iselle,Brannoc}`) built deterministically via a `#if WITH_EDITOR` C++ helper (`UBattleSequenceSeedLibrary`) called from `scripts/seed-content.sh`, with per-hero override slots on `UCombatantDefinition` and encounter fallback on `UBattleJuiceTheme`.
  - Instant skip (`Confirm` / `Back` routed in `ABattlePlayerController`) and `2.35:1` letterbox bars + clean tactical HUD tuck in `UBattleHUDWidget` during active cinematics.
- **Lumen / Nanite Architectural Battle Stage ("Shattered Astral Sanctum"):**
  - `UBattleArenaTheme` DataAsset (`/Game/Battle/Environment/DA_Arena_AstralSanctum`, linked on `UBattleEncounterDefinition`) holding 7 Nanite static meshes, 3 PBR/emissive Lumen materials, and base + Ascended lighting parameters.
  - Pure-C++ `UObject`-free `FBattleArenaLayout` generating deterministic transforms for the stepped sanctum dais (`Z = 0` fighting surface preserved), inlaid emissive astrolabe rune ring, fluted columns, broken arches, perimeter balustrades, 6 warm point-lit braziers, and 8 levitating outer monolith shards—with camera sightline corridors kept clear of tall geometry.
  - Reactive lighting in `ABattleArena`: warm twilight sun + cool skylight + flickering braziers that smoothly deepen the sky and surge the floor astrolabe runes with the Ascended hero's signature color during Ascension cinematics and active Ascended turns, while preserving automatic grey-box primitive fallback whenever `ArenaTheme` is unset.
  - Pure-Python procedural `.glb` architecture synthesizer (`Content/Python/synth_battle_arena.py`) imported via UE 5.8 Interchange with `bBuildNanite = True` (full fallback mesh preserved for Apple Silicon `METAL_SM5` alongside native Nanite on `METAL_SM6`).

### Out of Scope (Deferred to Sub-Project 3+)
- Overworld exploration, town/dungeon traversal, inventory/equipment menus, save-slot management, and multi-encounter campaign progression.
- Full volumetric cloud/weather systems, destructible arena physics, and voiced dialogue/lip-sync during Ascension sequences.

## 2. Constraints

- **100% original IP:** All architectural forms, astrolabe runes, camera choreographies, lighting themes, and asset identifiers are original.
- **`BattleCore` untouched:** `Source/BattleCore/` remains strictly `Core`-only (`bUseUnity = false`, `bWarningsAsErrors = true`) with zero diffs against `main`.
- **Zero Blueprint graphs & zero extra `.uproject` plugins:** No `ABP_*` or `WBP_*` Blueprint graphs; no Editor scripting plugins added to `Ascendant.uproject`. `AscendantGame.Build.cs` adds only built-in Engine runtime modules (`LevelSequence`, `MovieScene`, `MovieSceneTracks`, `CinematicCamera`).
- **Compiler & Coding Standard:** `bWarningsAsErrors = true` across all modules; Epic C++ Coding Standard (`F`/`U`/`A`/`E`/`b`/`In` prefixes, `TObjectPtr` on `UPROPERTY` pointers, `UPROPERTY(Transient)` GC roots for all preloaded `ULevelSequence`/mesh/material assets, zero `-Wshadow`, non-deprecated `ALevelSequenceActor::GetSequencePlayer()`).
- **Headless `-nullrhi` resilience:** `scripts/test.sh` (`-nosound -nullrhi`, `bElevateLogWarningsToErrors = true`) runs with zero warnings, zero crashes, and zero dots (`.`) inside `Describe(...)` / `It(...)` leaf strings.
- **Performance budget:** `L_BattleArena` holds **60 fps** (`Frame` ≤ **16.6 ms**) at `2560×1440` on Apple Silicon M1 Max (`METAL_SM5` using Nanite's 100% fallback geometry + Lumen GI/Reflections + Mesh Distance Fields; native Nanite on `METAL_SM6`).

## 3. Architecture

```mermaid
flowchart LR
  subgraph Pure["Pure C++ Planners (UObject-free)"]
    CP["FBattleCinematicPlanner"]
    AL["FBattleArenaLayout"]
  end
  subgraph Data["DataAssets & Settings"]
    US["UAscendantUserSettings (EAscendCinematicMode)"]
    AT["UBattleArenaTheme (DA_Arena_AstralSanctum)"]
    LS["ULevelSequence (LS_Ascend_*)"]
  end
  subgraph Runtime["AscendantGame Runtime"]
    Dir["ABattleDirector"]
    Player["UBattleCinematicPlayer + ALevelSequenceActor"]
    Arena["ABattleArena (Nanite Kit + Reactive Lumen)"]
    HUD["UBattleHUDWidget (Letterbox + Skip Hint)"]
    PC["ABattlePlayerController (Confirm/Back Skip)"]
  end
  US & LS & CP --> Player
  Dir --> Player
  Player --> HUD
  PC --> Dir
  AT & AL --> Arena
  Dir --> Arena
```

### 3.1 Data & User Settings Layer
- **`EAscendCinematicMode` (`UENUM(BlueprintType)` : `uint8`, `Public/Settings/AscendantUserSettings.h`):**
  - `Full` (default — full `2.60 s` 3-shot sequence at `1.0×` play rate)
  - `Short` (`1.18 s` accelerated sequence at `2.2×` play rate)
  - `Off` (skips Sequencer playback, keeping the brief `0.55 s` tactical burst hold)
  - Persisted on `UAscendantUserSettings` (`GetAscendCinematicMode` / `SetAscendCinematicMode`, reset to `Full` in `SetToDefaults()`).
- **Options Menu (`Public/UI/BattleOptionsModel.h` & `BattleOptionsWidget`):**
  - Adds `EBattleOptionRow::AscendCinematics` (`NumRows = 9`), cycling `Full <-> Short <-> Off` via Left/Right or Confirm, persisted via `UAscendantUserSettings::SaveSettings()` on Options close.
- **Sequence & Arena DataAsset Hooks:**
  - `UCombatantDefinition` (`BattleDefinitions.h`): adds `TSoftObjectPtr<ULevelSequence> AscendSequenceOverride` + `SetAscendSequenceOverride(ULevelSequence*)` + `ResolveAscendSequence() const`.
  - `UBattleJuiceTheme` (`BattleJuiceTheme.h`): adds `TSoftObjectPtr<ULevelSequence> DefaultAscendSequence` + `SetDefaultAscendSequence(ULevelSequence*)` + `ResolveDefaultAscendSequence() const`.
  - `UBattleArenaTheme` (`UPrimaryDataAsset`, `Public/Data/BattleArenaTheme.h`):
    - 7 `TSoftObjectPtr<UStaticMesh>` slots: `DaisMesh`, `RuneRingMesh`, `ColumnMesh`, `BrokenArchMesh`, `BalustradeMesh`, `BrazierMesh`, `MonolithMesh`.
    - 3 `TSoftObjectPtr<UMaterialInterface>` slots: `StoneMaterial`, `TrimMaterial`, `RuneEmissiveMaterial`.
    - Lighting & mood parameters: `SunIntensity = 5.2f`, `SunColor = (1.0, 0.84, 0.66)`, `SunRotation = (-28, -40, 0)`, `SkyIntensity = 1.15f`, `BrazierLightIntensity = 4200.0f`, `BrazierColor = (1.0, 0.62, 0.28)`, `BaseRuneColor = (0.28, 0.56, 0.95)`, `BaseRuneEmissiveStrength = 1.4f`, `AscendedSkyDimMultiplier = 0.38f`, `AscendedRuneEmissiveBoost = 4.2f`.
    - Python-friendly `UFUNCTION(BlueprintCallable)` setters (`SetMeshes`, `SetMaterials`) + quiet resolvers + `CollectPreloadedAssets`.
  - `UBattleEncounterDefinition` (`BattleDefinitions.h`): adds `TSoftObjectPtr<UBattleArenaTheme> ArenaTheme` + `SetArenaTheme(UBattleArenaTheme*)` + `ResolveArenaTheme() const`.

### 3.2 Sequencer Ascension Cinematics (`FBattleCinematicPlanner` + `UBattleCinematicPlayer`)
- **`FBattleCinematicPlanner` (`Public/Cinematics/BattleCinematicPlanner.h`, `UObject`-free):**
  - Input `FBattleCinematicContext`: `EAscendCinematicMode Mode`, `bool bAutoPlay`, `bool bAllowCinematicsInAutoPlay`, `float SequenceDurationSeconds`, `FTransform HeroSlotTransform`, `FLinearColor HeroTint`, `bool bHasSequenceAsset`.
  - Output `FBattleCinematicPlan`:
    - `bool bShouldPlaySequence`: `true` iff `bHasSequenceAsset && Mode != Off && (!bAutoPlay || bAllowCinematicsInAutoPlay)`.
    - `float PlayRate`: `1.0f` for `Full`, `2.2f` for `Short`.
    - `float EffectiveDurationSeconds`: `SequenceDurationSeconds / PlayRate` when `bShouldPlaySequence`, else `0.55f` fallback hold (or `0.0f` when `Pacing.Ascended <= 0.0f`).
    - `FTransform TransformOrigin`: hero slot world location at `Z = HeroSlotTransform.GetLocation().Z` with yaw facing `+X` (toward enemies) and uniform scale `1.0`.
    - `FLinearColor KeyLightColor`: `FLinearColor::LerpUsingHSV(HeroTint, FLinearColor(1.0f, 0.88f, 0.45f), 0.40f)`.
    - `bool bShowLetterbox`: equals `bShouldPlaySequence`.
- **`UBattleCinematicPlayer` (`Public/Cinematics/BattleCinematicPlayer.h`):**
  - Owned (`UPROPERTY(Transient)`) by `ABattleDirector`; preloads `DefaultAscendSequence` and every hero's `AscendSequenceOverride` into `UPROPERTY(Transient) TArray<TObjectPtr<ULevelSequence>> PreloadedSequences` during `InitializeForEncounter`.
  - On `EBattleEventType::Ascended`:
    - Computes `FBattleCinematicPlan` and acquires a single `PresentationHold` on `ABattleDirector`.
    - When `bShouldPlaySequence`: creates/reuses a transient `ALevelSequenceActor` with `bOverrideInstanceData = true`, configures `UDefaultLevelSequenceInstanceData::TransformOrigin = Plan.TransformOrigin`, spawns a transient hero-tinted `UPointLightComponent` key light (`+140 cm` forward, `+150 cm` up from the hero) so Lumen GI illuminates the ascending hero dramatically, sets `PlayRate`, binds completion callback (`OnFinished`), starts playback via `GetSequencePlayer()->Play()`, and broadcasts `OnCinematicStateChanged(true)`.
    - Also maintains a deterministic safety/elapsed timer (`ElapsedSeconds >= EffectiveDurationSeconds + 0.25f`) so headless `-nullrhi` runs without a rendering viewport can never deadlock a `PresentationHold`.
  - `SkipActiveCinematic()` & `Shutdown()`: stop `GetSequencePlayer()`, destroy/hide transient sequence actor & key light, restore `ABattleCameraRig` via `APlayerController::SetViewTarget(CameraRig)`, release the `PresentationHold` exactly once (`ActiveHoldId = INDEX_NONE`), and broadcast `OnCinematicStateChanged(false)`.
- **HUD & Controller Integration:**
  - `ABattleDirector` exposes `IsCinematicActive() const`, `SkipActiveCinematic()`, `bAllowCinematicsInAutoPlay = false` (test toggle), and `FOnBattleCinematicStateChanged OnCinematicStateChanged`.
  - `ABattlePlayerController::HandleConfirm()` and `HandleBack()` check `Director->IsCinematicActive()` first and immediately call `Director->SkipActiveCinematic()` (consuming input cleanly without triggering menu actions).
  - `UBattleHUDWidget` binds `OnCinematicStateChanged`: when active, reveals top/bottom `2.35:1` black letterbox `UBorder` bars + subtle `"Confirm / Back: Skip"` footer caption and collapses tactical panels (`TurnOrderWidget`, `PartyStatusBox`, `EnemyStatusBox`, `CommandMenu`); when inactive, hides the letterbox overlay and restores tactical panels immediately.

### 3.3 C++ Editor Sequence Builder (`UBattleSequenceSeedLibrary`, `#if WITH_EDITOR`)
- `UBattleSequenceSeedLibrary::PopulateAscendLevelSequence(ULevelSequence* InSequence, EBattleAscendCameraProfile InProfile)` (`Public/Cinematics/BattleSequenceSeedLibrary.h`):
  - `EBattleAscendCameraProfile` (`UENUM(BlueprintType)`): `Default`, `Rhen`, `Iselle`, `Brannoc`.
  - Clears and rebuilds `InSequence->GetMovieScene()` at `60 fps` display rate (`24000 Hz` tick resolution), playback range `[0.00 s, 2.60 s]`, adding:
    - 3 spawnable `ACineCameraActor` bindings (`Cam_CloseUp`, `Cam_OrbitReveal`, `Cam_HeroLock`) with `UMovieScene3DTransformTrack` keyframes authored in hero-local `TransformOrigin` space (`+X` forward toward enemies, `+Z` up) and `CurrentFocalLength` (`35 mm` -> `28 mm` -> `40 mm`):
      - **Shot 1 (`0.00–0.85 s`):** Low close-up push-in toward the hero's weapon & chest as Spirit gathers.
      - **Shot 2 (`0.85–1.85 s`):** Per-hero signature cut—`Rhen`: blazing low-to-high rising arc; `Iselle`: swift 150° spiral crane orbit; `Brannoc`: heavy low-angle ground push + wide tilt-up; `Default`: balanced 110° rising reveal.
      - **Shot 3 (`1.85–2.60 s`):** Dramatic over-the-shoulder heroic lock framing the transformed hero against the enemy formation and sanctum colonnade.
    - `UMovieSceneCameraCutTrack` spanning `[0.00–0.85 s] -> Cam_CloseUp`, `[0.85–1.85 s] -> Cam_OrbitReveal`, and `[1.85–2.60 s] -> Cam_HeroLock`.

### 3.4 Lumen / Nanite "Shattered Astral Sanctum" Arena (`FBattleArenaLayout` + `ABattleArena`)
- **`FBattleArenaLayout` (`Public/Arena/BattleArenaLayout.h`, `UObject`-free):**
  - Computes deterministic world-relative placement arrays around `ArenaCenter`:
    - `DaisTransform` (`Z = 0` top fighting surface preserved identically for all `FBattleFormation` slots).
    - `RuneRingTransform` (`Z = +0.5 cm`, inlaid astrolabe rune ring encircling the combat zone).
    - `ColumnTransforms` (up to 10 fluted sanctum columns at radius `1320 cm`, explicitly **omitting angles inside the primary camera viewing corridor** `55°..125°` around `+Y` where `Overview`, `ActorFocus`, `StrikeCloseUp`, and `Victory` cameras sit so zero shots are ever occluded!).
    - `BrokenArchTransforms` (4 fractured arch lintels spanning rear bays along `-Y` and far flanks).
    - `BalustradeTransforms` (10 low carved perimeter curb segments at radius `1280 cm`, height `<= 85 cm` so they stay well below `Z = 160 cm` camera floor clamp).
    - `BrazierTransforms` (6 carved fire-bowl pedestals at radius `1120 cm`, paired with `BrazierLightLocations` at `Z = +165 cm`, kept outside the `+Y` camera cone).
    - `MonolithTransforms` (8 levitating outer crystal-stone shards at radius `1680..1920 cm`, `Z = 180..420 cm`, with per-instance bob phase).
- **`ABattleArena` (`Public/Arena/BattleArena.h/.cpp`):**
  - Exposes `SetArenaTheme(UBattleArenaTheme* InTheme)` (called by `ABattleDirector` from `Encounter->ResolveArenaTheme()`), `SetAscensionMood(bool bInAscendedMood, const FLinearColor& InAccentColor)`, `IsUsingArenaTheme() const`, and `GetCurrentAscensionMoodAlpha() const`.
  - When `InTheme` is valid: hides legacy grey-box `FloorMesh`/`PillarRing`, populates `DaisComp`, `RuneRingComp`, `ColumnsHISM`, `BrokenArchesHISM`, `BalustradesHISM`, `BraziersHISM`, `MonolithsHISM`, and 6 movable `UPointLightComponent`s (subtle warm flicker, shadows disabled on minor fill lights where needed to protect 60 fps VSM budget while `SunLight` casts crisp VSM shadows), roots `LoadedArenaTheme` + dynamic materials in `UPROPERTY(Transient)`, and smoothly ticks (`PrimaryActorTick.bCanEverTick = true`) monolith bobbing + brazier flicker + reactive Ascension mood interpolation (`SunLight` & `SkyLight` dim smoothly toward `AscendedSkyDimMultiplier`, while `M_Arena_RuneEmissive`'s `EmissiveColor` & `EmissiveStrength` surge with the Ascended hero's tint to bounce colored light via Lumen GI!).
  - When `InTheme` is null: keeps 100% of existing grey-box `FloorMesh` + `PillarRing` fallback intact.

## 4. Reproducible Architectural `.glb`, Material & Sequence Seed (`scripts/seed-content.sh`)

- **`Content/Python/synth_battle_arena.py`** (Python 3 stdlib only, reusing verified UE 5.8 Interchange glTF coordinate/outward-CCW winding rules):
  - Generates 7 deterministic `.glb` meshes into `Intermediate/ArenaSeed/` (untracked):
    - `SM_Arena_Dais.glb`: beveled octagonal stepped stone platform (`2800 cm` span, top surface exact `Z = 0 cm`, chamfered stone steps descending to `-80 cm`).
    - `SM_Arena_RuneRing.glb`: thin inlaid concentric astrolabe ring + 8 cardinal rune wedges (`radius 620..880 cm`, `Z = 0..1.5 cm`) carrying dedicated `M_Arena_RuneEmissive`.
    - `SM_Arena_Column.glb`: 12-flute architectural column (`height 480 cm`) with stepped plinth base, capital abacus, and weathered upper fracture.
    - `SM_Arena_BrokenArch.glb`: carved stone entablature/arch lintel (`span 680 cm`) with jagged broken center profile.
    - `SM_Arena_Balustrade.glb`: low chamfered sanctum parapet curb (`length 340 cm`, `height 78 cm`).
    - `SM_Arena_Brazier.glb`: carved tripod pedestal (`height 135 cm`) + recessed ember bowl (`2` material slots: stone pedestal + glowing ember core).
    - `SM_Arena_Monolith.glb`: faceted floating obelisk shard (`height 360 cm`) with inlaid rune strip.
- **`Content/Python/seed_battle_content.py`:**
  - Synthesizes & imports the 7 `.glb` meshes into `/Game/Environment/AstralSanctum/` via UE 5.8 Interchange with `bBuildNanite = True` (`create_physics_asset = False`, `collision = False`, `import_materials = False`) and SHA-256 stamp caching.
  - Builds 3 Lumen-ready UE materials via `MaterialEditingLibrary` (with `MATUSAGE_INSTANCED_STATIC_MESHES` enabled):
    - `/Game/Environment/AstralSanctum/M_Arena_Stone`: layered cool-slate base color + world-position micro-variation into `BaseColor` & `Roughness` (`0.52..0.78`) for rich Lumen reflections and stone relief.
    - `/Game/Environment/AstralSanctum/M_Arena_TrimGold`: aged weathered bronze-gold metallic (`Metallic = 0.78`, `Roughness = 0.34`).
    - `/Game/Environment/AstralSanctum/M_Arena_RuneEmissive`: parameterized `EmissiveColor` + `EmissiveStrength` driving real-time Lumen GI bounce across the dais.
  - Assigns those materials to the 7 imported meshes, creates `/Game/Battle/Environment/DA_Arena_AstralSanctum`, wires it onto `DA_Encounter_Prologue`, creates `/Game/Cinematics/LS_Ascend_{Default,Rhen,Iselle,Brannoc}` via `UBattleSequenceSeedLibrary.populate_ascend_level_sequence(...)`, and links them onto `DA_Juice_Default` and `DA_Hero_{Rhen,Iselle,Brannoc}` (`SEED OK`).

## 5. Error Handling & Edge Cases

- **Null `ArenaTheme` / missing `ULevelSequence`:** `ABattleArena` falls back to grey-box primitives; `UBattleCinematicPlayer` falls back to a clean `0.55 s` non-sequence hold without warnings or crashes.
- **Double-skip / restart / `EndPlay` mid-cinematic:** `ActiveHoldId` is released at most once and cleared to `INDEX_NONE`; `RestartBattle()` and `EndPlay()` call `CinematicPlayer->Shutdown()` so no orphaned `ALevelSequenceActor`, stuck letterbox bars, or leaked `PresentationHold` ever remain.
- **Camera sightlines:** `FBattleArenaLayout` enforces an explicit angular exclusion zone (`55°..125°` around `+Y`) on all tall columns, arches, and braziers so `Overview`, `ActorFocus`, `StrikeCloseUp`, `TargetFocus`, and `Victory` cameras never clip through or sit behind stonework.
- **`AutoPlay` / `ArenaE2E` speed:** `FBattleCinematicPlanner` skips Sequencer waits during `bAutoPlay` unless `bAllowCinematicsInAutoPlay` is explicitly enabled, keeping `ArenaE2E.AutoPlay.FullBattle` fast and deterministic.

## 6. Testing & Verification

- **`BattleCinematicPlannerTests.cpp` (`Ascendant.Game.Cinematics.Planner`):** Verifies `Full` (`1.0×`, `2.6 s`), `Short` (`2.2×`, `1.18 s`), `Off`, `AutoPlay` skip vs `bAllowCinematicsInAutoPlay`, missing-sequence fallback, `TransformOrigin` hero-slot yaw alignment, and hero-tinted `KeyLightColor`.
- **`BattleArenaLayoutTests.cpp` (`Ascendant.Game.Arena.Layout`):** Verifies `Z = 0` dais top alignment, deterministic counts (`10` columns, `4` broken arches, `10` balustrades, `6` braziers, `8` monoliths), zero tall geometry inside the `55°..125°` camera corridor, and radial clearance outside the combatant formation slots.
- **`BattleOptionsModelTests.cpp` & `AscendantUserSettingsTests.cpp`:** Verifies `EAscendCinematicMode` defaults (`Full`), clamping/persistence, and 9-row `FBattleOptionsModel` navigation & cycling.
- **`BattleCinematicAndArenaWorldTests.cpp` (`Ascendant.Game.Battle.CinematicsAndArena`):** Verifies `UBattleCinematicPlayer` hold acquisition/release on natural completion and `Confirm`/`Back` skip, HUD letterbox visibility toggling, mid-cinematic `RestartBattle()` cleanup, `ABattleArena` themed Nanite assembly vs grey-box fallback, and reactive Ascension mood lighting transitions—all in `-nullrhi -nosound` with zero warnings.
- **`Content/Python/test_synth_battle_arena.py`:** Verifies all 7 `.glb` files' binary framing, byte-for-byte determinism, outward CCW triangle winding, and `Z = 0` dais top surface.
- **`BattleContentTests.cpp` (`Ascendant.Game.Content`):** Verifies `DA_Arena_AstralSanctum`, all 7 `SM_Arena_*` meshes (`IsNaniteEnabled()` true), all 3 `M_Arena_*` materials, all 4 `LS_Ascend_*` `ULevelSequence` assets (valid `UMovieScene`, 3 camera spawnables, 3 camera cuts), and wiring on `DA_Encounter_Prologue`, `DA_Juice_Default`, and `DA_Hero_{Rhen,Iselle,Brannoc}`.
- **Manual Editor Playtest Checklist (`docs/playtest/battle-prototype-checklist.md` §13):** Visual verification in `L_BattleArena` at `2560×1440` of all 3 per-hero 3-shot Ascension cinematics, instant `Confirm`/`Back` skip, `Short`/`Off` Options modes, Lumen GI rune/brazier light bounce, VSM/Distance Field shadows, camera sightline clarity, and 60 fps (`<= 16.6 ms`) performance.
