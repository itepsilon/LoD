# Production-Ready Dart Feld Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Upgrade Dart Feld to production quality with energetic young-warrior Field & Battle standings, a classic *Legend of Dragoon* impatient waiting fidget, all 7 canonical Additions driven by 5 new signature combat animation cues, seamless neck/face textures, 6 custom UE5 character shaders, and real UE5 Metal RHI Lumen render verification.

**Architecture:** Five cohesive tasks build from the C++ animation/Addition engine upward: (1) extend `BattleCore` + `AscendantGame` with 5 new `EBattleAnimCue` values, optional per-beat cue routing in `FBattleAnimPlanner`, and `FieldIdleFidgetClip` playback in `AFieldHeroCharacter`; (2) acquire 10 real Hyper3D Rodin UE5 warrior mocap clips on Dart's confirmed model (`5fd07f41-dfd6-45da-9ae8-83a90e71b55e`) and fix the neck/collar slot seam, face-tile feathering, and `0.48` AO floor; (3) author all 28 clips (`24` battle + `4` field) on Dart's 91-bone UE5 Manny rig with energetic bouncing standings, boot-tap fidget, and athletic Addition swordplay; (4) upgrade `seed_battle_content.py` with 6 specialized `M_Dart_*` shaders (`MSM_SUBSURFACE`, `MSM_CLEAR_COAT`, cloth/leather), 28-clip import, and all 7 canonical *Legend of Dragoon* Additions in `DA_Hero_Dart` & `DA_Campaign_Sanctum`; (5) build a repeatable real UE5 Metal RHI 8-shot character capture harness in Seles Village & Battle Arena and perform closed-loop visual look-dev verification.

**Tech Stack:** Unreal Engine 5.8.4 (C++20, Metal RHI, Lumen GI, `BattleCore`, `AscendantGame`, Python Editor Scripting), Blender 4.5.4 LTS headless Python (`bpy`, `bmesh`, `numpy`), Hyper3D Rodin `rodin_generate_rigging` (`bone_template="human_UE"`, `export_skeleton_type="ue5"`), Python `unittest`, UE Automation Tests.

## Global Constraints

- **Protected Assets / Regressions:** Never modify `/Game/Maps/L_SelesVillage`, `/Game/Maps/L_SanctumApproach`, `/Game/Maps/L_BattleArena`, `Config/DefaultEngine.ini`, or Seles Village environment assets. Always back up/restore `Config/DefaultEngine.ini` inside any shell script that launches `UnrealEditor` or `UnrealEditor-Cmd`.
- **Module Boundaries:** `Source/BattleCore` MUST remain pure C++ (zero UObject/UE enum dependencies). `FBeatDefinition::AnimCueTag` uses plain `FName` (`NAME_None` = default alternation).
- **Backward Compatibility:** Keep 1-arg `FBattleAnimPlanner::BeginChainStrike(Targets)` working identically for Iselle, Brannoc, and all existing tests. Keep `HumanoidSet` at 19 battle clips (fallback handles the 5 new `EBattleAnimCue` values automatically). Keep `M_Dart_*` exposing `BaseColorTex`, `NormalTex`, `ORMTex`, `BaseColorTint`, `EmissiveColor`, and `EmissiveStrength`.
- **Coordinate Contract:** UE mesh space (cm): `+X = character left`, `-X = character right`, `+Y = character forward`, `+Z = up`; Blender meters: `(+X = left, -Y = forward, +Z = up)`; glTF export uses `export_yup=True`.
- **Hyper3D Rodin URL Security:** NEVER record, print, commit, or expose signed `files[].url` download links anywhere — ONLY record `display_url` (`https://hyper3d.ai/workspace/rodin/<generation_id>`).
- **Git Hygiene:** Store raw Rodin FBX downloads strictly in `<ArtifactDir>/scratch/rodin_ue5_warrior/`, never in the git repository. Keep `.sha256` stamps in `Intermediate/`. Never commit stray Unreal Editor auto-reimport `.uasset` noise.

---

### Task 1: C++ Animation & Per-Beat Addition Cue Plumbing (`BattleCore` + `AscendantGame`)

**Files:**
- Modify: `Source/BattleCore/Public/BattleTypes.h:107-115`
- Modify: `Source/AscendantGame/Public/Data/CombatantAnimSet.h:11-94`
- Modify: `Source/AscendantGame/Private/Data/CombatantAnimSet.cpp:32-182`
- Modify: `Source/AscendantGame/Public/Data/BattleDefinitions.h:62-84`
- Modify: `Source/AscendantGame/Private/Data/BattleDefinitions.cpp:63-74`
- Modify: `Source/AscendantGame/Public/Animation/BattleAnimPlanner.h:31-117`
- Modify: `Source/AscendantGame/Private/Animation/BattleAnimPlanner.cpp:80-175`
- Modify: `Source/AscendantGame/Private/Arena/BattleCombatantActor.cpp:623-638`
- Modify: `Source/AscendantGame/Public/Field/FieldHeroCharacter.h:45-156`
- Modify: `Source/AscendantGame/Private/Field/FieldHeroCharacter.cpp:437-498`
- Test: `Source/AscendantGame/Private/Tests/CombatantAnimSetTests.cpp`, `Source/AscendantGame/Private/Tests/BattleAnimPlannerTests.cpp`, `Source/AscendantGame/Private/Tests/FieldActorsTests.cpp`

**Interfaces:**
- Consumes: Existing `EBattleAnimCue`, `UCombatantAnimSet`, `FBeatDefinition`, `FBeatSpec`, `FBattleAnimPlanner`, `ABattleCombatantActor`, `AFieldHeroCharacter`.
- Produces:
  - 5 new `EBattleAnimCue` values: `SlashSpin`, `SlashThrust`, `SlashUppercut`, `SlashLeapSlam`, `SlashKick` (total 24 cues; all 5 non-looping; `SlashLeapSlam` falls back `StrikeFinisher -> SlashA -> Idle`, the other 4 fall back `SlashA -> Idle`).
  - `ASCENDANTGAME_API FName BattleAnimCueToTag(EBattleAnimCue InCue);` and `ASCENDANTGAME_API EBattleAnimCue BattleAnimCueFromTag(FName InTag);` in `CombatantAnimSet.h/.cpp`.
  - `UCombatantAnimSet::FieldIdleFidgetClip`, `SetFieldClips(InIdle, InWalk, InRun, InIdleFidget = nullptr)`, `ResolveFieldIdleFidgetClip() const` (returns `nullptr` if unset; included in `CollectPreloadedClips`).
  - `FBeatDefinition::AnimCueTag` (`FName`, default `NAME_None`) and `FBeatSpec::AnimCue` (`EBattleAnimCue`, default `EBattleAnimCue::Idle`).
  - `FBattleAnimPlanner::BeginChainStrike(const TArray<double>& InBeatTargetTimes, const TArray<EBattleAnimCue>& InBeatAnimCues = {})`.
  - `AFieldHeroCharacter`: `FieldIdleFidgetDelaySeconds = 5.5f`, getter `bool IsPlayingFieldIdleFidget() const`, automatic transition `FieldIdle -> FieldIdleFidget -> FieldIdle` and instant interruption on movement/sprint/freeze.

- [ ] **Step 1: Write failing unit tests (TDD RED)**

1. In `Source/AscendantGame/Private/Tests/CombatantAnimSetTests.cpp`:
   - Assert `IsLoopingBattleAnimCue` is `false` for `SlashSpin`, `SlashThrust`, `SlashUppercut`, `SlashLeapSlam`, `SlashKick`.
   - Assert `BattleAnimCueToTag` / `BattleAnimCueFromTag` round-trip all 5 new cues plus `SlashA`/`SlashB`/`StrikeFinisher`/`DialSlash`, and map `Idle` <-> `NAME_None`.
   - Assert fallback resolution: when only `SlashA` and `StrikeFinisher` are set, `SlashLeapSlam` resolves to `StrikeFinisher` and `SlashSpin`/`SlashThrust`/`SlashUppercut`/`SlashKick` resolve to `SlashA`; when `StrikeFinisher` is removed, `SlashLeapSlam` falls through to `SlashA`.
   - Assert `SetFieldClips(Idle, Walk, Run, Fidget)` resolves `ResolveFieldIdleFidgetClip() == Fidget` and appends `Fidget` to `CollectPreloadedClips`.
2. In `Source/AscendantGame/Private/Tests/BattleAnimPlannerTests.cpp`:
   - Add test `"routes explicit per-beat Addition cues while preserving legacy alternation fallback"`: pass `{ 0.80, 1.30, 1.80, 2.35 }` with `{ SlashA, SlashUppercut, SlashSpin, SlashLeapSlam }` to `BeginChainStrike`, advance through all 4 beats, and verify `ActiveCue` matches `SlashA -> SlashUppercut -> SlashSpin -> SlashLeapSlam` (and verify a 2nd call with `{ Idle, SlashKick, Idle }` uses `SlashA -> SlashKick -> StrikeFinisher`).
3. In `Source/AscendantGame/Private/Tests/FieldActorsTests.cpp`:
   - Add test `"transitions Dart into FieldIdleFidget after 5.5s idle, returns to FieldIdle after clip ends, and interrupts immediately on movement"` using a transient `UCombatantAnimSet` with distinct `FieldIdle` and `FieldIdleFidget` clips.

Run: `/Users/ganbold/projects/LoD/scripts/build.sh`
Expected: FAIL (compile error on missing `SlashSpin`, `FieldIdleFidgetClip`, `BeginChainStrike` 2nd arg).

- [ ] **Step 2: Implement C++ plumbing across `BattleCore` and `AscendantGame`**

1. `Source/BattleCore/Public/BattleTypes.h`: add `FName AnimCueTag = NAME_None;` to `FBeatDefinition`.
2. `Source/AscendantGame/Public/Data/CombatantAnimSet.h` & `.cpp`:
   - Append `SlashSpin`, `SlashThrust`, `SlashUppercut`, `SlashLeapSlam`, `SlashKick` to `EBattleAnimCue`.
   - Implement `BattleAnimCueToTag` / `BattleAnimCueFromTag`.
   - Update `UCombatantAnimSet::ResolveClip` fallback switch (`SlashLeapSlam` -> `StrikeFinisher` -> `SlashA` -> `Idle`; `SlashSpin`/`SlashThrust`/`SlashUppercut`/`SlashKick` -> `SlashA` -> `Idle`).
   - Add `FieldIdleFidgetClip`, optional 4th parameter `UAnimSequence* InIdleFidget = nullptr` on `SetFieldClips`, `ResolveFieldIdleFidgetClip()`, and include `FieldIdleFidgetClip` in `CollectPreloadedClips`.
3. `Source/AscendantGame/Public/Data/BattleDefinitions.h` & `.cpp`:
   - Add `UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beat") EBattleAnimCue AnimCue = EBattleAnimCue::Idle;` to `FBeatSpec`.
   - Populate `Core.AnimCueTag = BattleAnimCueToTag(AnimCue);` in `FBeatSpec::ToCore()`.
4. `Source/AscendantGame/Public/Animation/BattleAnimPlanner.h` & `.cpp`:
   - Extend `BeginChainStrike(const TArray<double>& InBeatTargetTimes, const TArray<EBattleAnimCue>& InBeatAnimCues = {})`, storing `ChainBeatCues = InBeatAnimCues` (cleared in `Reset()`).
   - In `SelectChainBeatCue(int32 InBeatIndex)`: if `ChainBeatCues.IsValidIndex(InBeatIndex) && ChainBeatCues[InBeatIndex] != EBattleAnimCue::Idle`, return `ChainBeatCues[InBeatIndex]`; otherwise run existing logic.
5. `Source/AscendantGame/Private/Arena/BattleCombatantActor.cpp`:
   - In `NotifyChainStrikeBegan(const FChainStrikeDefinition& InChainDef)`: build `TArray<EBattleAnimCue> BeatCues` via `BattleAnimCueFromTag(Beat.AnimCueTag)` and call `AnimPlanner.BeginChainStrike(BeatTargets, BeatCues)`.
6. `Source/AscendantGame/Public/Field/FieldHeroCharacter.h` & `.cpp`:
   - Add `static constexpr float FieldIdleFidgetDelaySeconds = 5.5f;`, `float FieldIdleWaitSeconds = 0.0f;`, `bool bPlayingFieldIdleFidget = false;`, `bool IsPlayingFieldIdleFidget() const { return bPlayingFieldIdleFidget; }`.
   - In `UpdateSkeletalLocomotion(float DeltaSeconds)`:
     - When `bIsMoving || bMovementFrozen`, set `bPlayingFieldIdleFidget = false; FieldIdleWaitSeconds = 0.0f;`.
     - When stationary and unfrozen: if `bPlayingFieldIdleFidget`, keep `DesiredSeq = FidgetClip` until `ActiveAnimTimeSeconds >= FidgetDuration - 0.05f` (with safe `FidgetDuration > 0.1f` check), then reset `bPlayingFieldIdleFidget = false; FieldIdleWaitSeconds = 0.0f;` and return to `FieldIdleClip`. Otherwise increment `FieldIdleWaitSeconds += SafeDt` and when `FieldIdleWaitSeconds >= FieldIdleFidgetDelaySeconds` and `FidgetClip != nullptr`, enter `bPlayingFieldIdleFidget = true; DesiredSeq = FidgetClip;`.

- [ ] **Step 3: Build & run unit tests to verify GREEN**

Run:
```bash
/Users/ganbold/projects/LoD/scripts/build.sh
/Users/ganbold/projects/LoD/scripts/test.sh BattleCore+Ascendant.Game.Anim+Ascendant.Game.Data.AnimSet+Ascendant.Game.Field+Ascendant.Game.Battle
```
Expected: `0` errors, `0` warnings, all tests PASS.

- [ ] **Step 4: Commit Task 1**

```bash
git add Source/BattleCore/Public/BattleTypes.h Source/AscendantGame/Public/Data/CombatantAnimSet.h Source/AscendantGame/Private/Data/CombatantAnimSet.cpp Source/AscendantGame/Public/Data/BattleDefinitions.h Source/AscendantGame/Private/Data/BattleDefinitions.cpp Source/AscendantGame/Public/Animation/BattleAnimPlanner.h Source/AscendantGame/Private/Animation/BattleAnimPlanner.cpp Source/AscendantGame/Private/Arena/BattleCombatantActor.cpp Source/AscendantGame/Public/Field/FieldHeroCharacter.h Source/AscendantGame/Private/Field/FieldHeroCharacter.cpp Source/AscendantGame/Private/Tests/CombatantAnimSetTests.cpp Source/AscendantGame/Private/Tests/BattleAnimPlannerTests.cpp Source/AscendantGame/Private/Tests/FieldActorsTests.cpp
git commit -m "feat(dart): add 5 Addition anim cues, per-beat cue routing, and FieldIdleFidget support"
```

---

### Task 2: Hyper3D Rodin UE5 Warrior Mocap Pack + Neck/Collar Seam, Face Feather & 4K AO Polish

**Files:**
- Modify: `Content/SourceArt/Dart/prepare_dart_ue5_from_rodin.py`
- Update: `Content/SourceArt/Dart/Textures/T_Dart_Atlas_{BC,N,ORM}.png`, `Content/SourceArt/Dart/Previews/Dart_UE5_face.png`
- Test: `Content/Python/test_synth_battle_skeletal.py`

**Interfaces:**
- Consumes: Confirmed Rodin Dart model (`asset_id="5fd07f41-dfd6-45da-9ae8-83a90e71b55e"`), cached local `/Users/ganbold/.gemini/antigravity/brain/65d3e8e7-0593-4b92-b863-5534462b8059/scratch/rodin_ue5/dart_ue5.fbx`, original Rodin 2K textures in `<ArtifactDir>/scratch/rodin_dart/`, and `Content/SourceArt/Dart/Textures/T_Dart_FaceOrtho_Src.jpg`.
- Produces:
  - Downloaded 10-clip warrior mocap FBX saved strictly outside the repo at `/Users/ganbold/.gemini/antigravity/brain/65d3e8e7-0593-4b92-b863-5534462b8059/scratch/rodin_ue5_warrior/dart_ue5_warrior.fbx` (with `display_url` ONLY recorded in `.git/sdd/dart-task-2-report.md`).
  - `--extra-rodin-fbx` (repeatable CLI flag) in `prepare_dart_ue5_from_rodin.py` merging scale-normalized Actions from multiple UE5 Rodin FBXs cleanly onto Dart's armature.
  - Seam-free neck/collar material slot boundary + feathered face/chin atlas blending + `0.48` AO floor in `T_Dart_Atlas_{BC,N,ORM}.png` and verified `Content/SourceArt/Dart/Previews/Dart_UE5_face.png`.

- [ ] **Step 1: Generate 10-clip Hyper3D Rodin UE5 Warrior Mocap FBX**

Call `rodin_generate_rigging` via MCP:
- `asset_id`: `"5fd07f41-dfd6-45da-9ae8-83a90e71b55e"`
- `bone_template`: `"human_UE"`
- `export_skeleton_type`: `"ue5"`
- `skinning_method`: `"shell"`
- `geometry_file_format`: `"fbx"`
- `in_place`: `true`
- `animation_preset`: `["human_000040", "human_000025", "human_000091", "human_000165", "human_000166", "human_000168", "human_000035", "human_000059", "human_000015", "human_000031"]`

Wait via `rodin_wait`, inspect result via `rodin_get_result`, download FBX to `/Users/ganbold/.gemini/antigravity/brain/65d3e8e7-0593-4b92-b863-5534462b8059/scratch/rodin_ue5_warrior/dart_ue5_warrior.fbx` (keeping signed download URL out of all logs/files/reports — record ONLY `display_url`!). Verify all 10 Actions load cleanly in Blender and render a scratch contact sheet (`<ArtifactDir>/scratch/rodin_ue5_warrior/warrior_clips_sheet.png`) to visually inspect each clip's facing direction and posture via `read_file`!

- [ ] **Step 2: Add `--extra-rodin-fbx`, smooth neck/collar slot boundary, feathered face-tile blend, and `0.48` AO floor in `prepare_dart_ue5_from_rodin.py`**

1. Add `--extra-rodin-fbx` (`action="append", default=[]`) in `main()`: after importing & scale-normalizing the primary `--rodin-fbx`, import each extra FBX temporarily, collect its new `bpy.data.actions`, strip non-`pose.bones` fcurves, scale every `pose.bones[...].location` fcurve by `0.01`, delete the temporary imported armature/mesh objects cleanly, and include all imported Actions in `src_actions`.
2. In `assign_six_slots_and_remap_face_uvs`:
   - Refine the neck/collar split (`150.0 <= z <= 162.0`): require genuinely dark low-saturation charcoal fabric (`(r + g + b) < 0.42` and `(r - b) < 0.08`) for `Slot_4_DarkCloth` so warm neck skin (`r > b * 1.15`) never flips to dark cloth.
   - Run 2 passes of majority-neighbor topological smoothing restricted specifically to the `Slot_3_Skin <-> Slot_4_DarkCloth` neck/collar boundary (`150.0 <= z <= 164.0`) so stray single-triangle spikes disappear completely.
3. In `build_4k_split_atlas`:
   - Smoothly feather the outer `18 px` oval margin of the face tile (`face_resized`) into Rodin's color-matched base skin tone (using a smooth elliptical cosine mask around the chin/jawline and cheek edges, preserving 100% sharpness across eyes, nose, brows, and upper/lower lips!) so zero hard seam line appears on the chin or jaw.
   - Lift AO floor from `0.38` to `0.48`: `orm_atlas[..., 0] = np.clip(0.48 + 0.52 * ao_4k, 0.0, 1.0)`.
   - Also keep `flat_ref_path` fallback gracefully optional if not present.

- [ ] **Step 3: Run `prepare_dart_ue5_from_rodin.py` (with `--extra-rodin-fbx`), inspect `Dart_UE5_face.png`, and verify tests GREEN**

Run:
```bash
/Applications/Blender.app/Contents/MacOS/Blender --background --python Content/SourceArt/Dart/prepare_dart_ue5_from_rodin.py -- \
  --rodin-fbx /Users/ganbold/.gemini/antigravity/brain/65d3e8e7-0593-4b92-b863-5534462b8059/scratch/rodin_ue5/dart_ue5.fbx \
  --extra-rodin-fbx /Users/ganbold/.gemini/antigravity/brain/65d3e8e7-0593-4b92-b863-5534462b8059/scratch/rodin_ue5_warrior/dart_ue5_warrior.fbx \
  --rodin-tex-dir /Users/ganbold/.gemini/antigravity/brain/65d3e8e7-0593-4b92-b863-5534462b8059/scratch/rodin_dart
python3 -m unittest -v Content/Python/test_synth_battle_skeletal.py
```
Inspect `Content/SourceArt/Dart/Previews/Dart_UE5_face.png` via `read_file` to verify: zero jagged black neck triangles, smooth chin/lip transition, luminous AO, and crisp emerald eyes!

- [ ] **Step 4: Commit Task 2**

```bash
git add Content/SourceArt/Dart/prepare_dart_ue5_from_rodin.py Content/SourceArt/Dart/Textures/T_Dart_Atlas_{BC,N,ORM}.png Content/SourceArt/Dart/Dart_UE5.glb Content/SourceArt/Dart/Dart_UE5.blend Content/SourceArt/Dart/Previews/Dart_UE5_face.png Content/SourceArt/Dart/Previews/Dart_UE5_showcase.png
git commit -m "feat(dart): add Rodin warrior mocap loader and fix neck/collar seam, face feathering, and 0.48 AO floor"
```

---

### Task 3: Energetic Young-Warrior Standings, Waiting Fidget & Full 28-Clip Addition Swordplay Authoring

**Files:**
- Modify: `Content/Python/synth_battle_skeletal.py` (add `DART_ADDITION_CUES`, `IMPACT_NORMALIZED_TIMES` entries, energetic combat tracks for all 5 new Addition cues + overhauled `SlashA`, `SlashB`, `StrikeFinisher`, `DialSlash`, `DefendLoop`, `AscendedIdle`)
- Modify: `Content/SourceArt/Dart/prepare_dart_ue5_from_rodin.py` (author energetic `FieldIdle`, `FieldIdleFidget`, `Idle`, `AscendedIdle`, `DefendLoop`, `VictoryLoop`, `SlashSpin`, `SlashThrust`, `SlashUppercut`, `SlashLeapSlam`, `SlashKick` + crisp `FieldRun`, export all 28 clips, update 12-panel showcase preview)
- Test: `Content/Python/test_synth_battle_skeletal.py`

**Interfaces:**
- Consumes: Merged 16+ Rodin UE5 mocap Actions from Task 2 (`dart_ue5.fbx` + `dart_ue5_warrior.fbx`); exact 28 clip names matching `CombatantAnimSet.h` from Task 1.
- Produces:
  - `synth_battle_skeletal.DART_ADDITION_CUES = ["SlashSpin", "SlashThrust", "SlashUppercut", "SlashLeapSlam", "SlashKick"]` and `DART_BATTLE_CUES = HUMANOID_CUES + DART_ADDITION_CUES` (24 cues) + `DART_FIELD_CUES = ["FieldIdle", "FieldIdleFidget", "FieldWalk", "FieldRun"]` (4 cues).
  - Updated `Content/SourceArt/Dart/Dart_UE5.glb` containing all **28** authored `Anim_*` clips on Dart's 91-bone UE5 Manny skeleton (`weapon_r` + `weapon_back`), visually verified in `Content/SourceArt/Dart/Previews/Dart_UE5_showcase.png` and verified kinematically by `test_synth_battle_skeletal.py`.

- [ ] **Step 1: Write failing kinematic & 28-clip tests in `Content/Python/test_synth_battle_skeletal.py` (TDD RED)**

Extend `test_dart_ue5_rig_slots_and_animations` (or add a dedicated test method) asserting:
1. `Dart_UE5.glb` contains all **28** `Anim_*` clips (`24` battle cues including `SlashSpin`, `SlashThrust`, `SlashUppercut`, `SlashLeapSlam`, `SlashKick`, plus `4` field clips including `FieldIdleFidget`).
2. **Energetic `Anim_FieldIdle` kinematics:** mean horizontal foot separation `>= 30 cm` (athletic stance, not narrow mannequin!), pelvis vertical breathing/bounce range `>= 1.0 cm`, both shoulders level (`|shL.z - shR.z| <= 4.0 cm`), feet clearing floor (`>= -3 cm`).
3. **Energetic `Anim_Idle` (Battle Ready) kinematics:** mean horizontal foot separation `>= 36 cm`, continuous rhythmic vertical pelvis bounce range `>= 1.8 cm`, `weapon_r` blade tip clearing floor by `>= 18 cm` throughout the entire loop.
4. **`Anim_FieldIdleFidget` kinematics:** duration `>= 2.2 s`, distinct arm/boot-tap motion differing cleanly from `Anim_FieldIdle` mid-clip while closing smoothly near frame 0 at start/end.
5. **Addition choreography invariants:**
   - `Anim_SlashLeapSlam`: peak pelvis vertical lift `>= 28 cm` above rest/start height.
   - `Anim_SlashSpin`: pelvis yaw traverses wide rotational sweep (`>= 180°` total cumulative yaw turn).
   - `Anim_SlashKick`: kicking foot (`foot_r` or `foot_l`) lifts `>= 45 cm` above ground at impact.
   - `Anim_SlashThrust` & `Anim_SlashUppercut`: crisp distinct right-hand & `weapon_r` excursions at impact (`0.42` / `0.46`) with positive floor clearance.

Run: `python3 -m unittest Content/Python/test_synth_battle_skeletal.py`
Expected: FAIL (missing the 6 new clips & narrow/low-bounce idle metrics).

- [ ] **Step 2: Author energetic standings, waiting fidget & all 28 clips in `synth_battle_skeletal.py` and `prepare_dart_ue5_from_rodin.py`**

1. In `Content/Python/synth_battle_skeletal.py`:
   - Add `DART_ADDITION_CUES = ["SlashSpin", "SlashThrust", "SlashUppercut", "SlashLeapSlam", "SlashKick"]`, `DART_BATTLE_CUES = HUMANOID_CUES + DART_ADDITION_CUES`, `DART_FIELD_CUES = ["FieldIdle", "FieldIdleFidget", "FieldWalk", "FieldRun"]`.
   - Add `IMPACT_NORMALIZED_TIMES` entries: `"SlashSpin": 0.48`, `"SlashThrust": 0.42`, `"SlashUppercut": 0.46`, `"SlashLeapSlam": 0.52`, `"SlashKick": 0.44`.
   - Upgrade `build_clip_tracks` for Dart with energetic, weight-transferred warrior keyframe arcs for `SlashA`, `SlashB`, `StrikeFinisher`, `DialSlash`, `DefendLoop`, `AscendedIdle`, and all 5 new `DART_ADDITION_CUES` (`SlashSpin` full 360° hip+chest spin, `SlashThrust` deep front-lunge forward stab, `SlashUppercut` crouch-to-tiptoe rising diagonal cleave, `SlashLeapSlam` `+50 cm` airborne vault + heavy overhead plunge slam, `SlashKick` athletic spinning/front combat kick with swept-back sword balance).
2. In `Content/SourceArt/Dart/prepare_dart_ue5_from_rodin.py`:
   - **Energetic `Anim_FieldIdle`** (unarmed, `weapon_back` sheathed): build on Rodin's upbeat/bladed stance (`human_000025` or `human_000091` trimmed to a crisp ~2.8–3.0 s seamless loop) with additive young-warrior posture refinement: widen stance to `~40–46 cm` grounded feet (squared forward), add soft springy knee bend + subtle energetic buoyant breathing bounce (`~1.6 cm` vertical rhythm + proud open chest), poise elbows/forearms naturally off the hips with lively semi-curled fingers (NEVER hanging dead-straight!), and level shoulders cleanly.
   - **`Anim_FieldIdleFidget`** (~3.2 s one-shot, unarmed): start and end smoothly on `Anim_FieldIdle` frame 0 so crossfades are seamless; mid-clip Dart shifts weight onto his left hip, rests his left hand confidently on his hip (right hand loosely relaxed), briskly taps his right boot twice on the ground (`toe/ankle/knee` lift-and-tap), glances eagerly left and right, then snaps back to ready stance!
   - **Energetic `Anim_Idle` (Battle Ready)** (~2.0–2.4 s seamless loop): build directly on Rodin's fighting-stance bounce (`human_000040` / `human_000167` trimmed to an energetic loop with continuous `~2.6–3.8 cm` rhythmic knee bounce!), wide bladed boots (`>= 45 cm`), torso bladed ~20°, curled right fist gripping broadblade angled dynamically forward-ready (blade clearing floor `>= 28 cm`), left armored forearm raised forward-poised in classic *Legend of Dragoon* young-warrior guard!
   - **Hybrid Mocap + Sword Layering for New Addition & Victory Clips:**
     - `Anim_VictoryLoop`: seed from `human_000015` (cheering victory) + broadblade triumph hold/flourish.
     - `Anim_SlashSpin`: hybrid rotational drive (`human_000035` or full 360° smooth hip-to-shoulder follow-through) + wide horizontal sword sweep hitting exact `ImpactNormalizedTime = 0.48`.
     - `Anim_SlashKick`: hybrid martial-arts kick (`human_000059` / `human_000166` mocap legs/torso) + right-arm swept-back broadsword counterbalance hitting `ImpactNormalizedTime = 0.44`.
     - `Anim_SlashLeapSlam`: athletic airborne leap (`+48 cm` peak pelvis lift + tucked jump legs + overhead two-stage broadblade windup -> crushing downward impact at `0.52` + cushioned crouch landing!).
     - `Anim_SlashThrust` & `Anim_SlashUppercut`: crisp beat-synced 91-bone warrior lunge & rising cleave (`0.42` / `0.46`).
     - `Anim_FieldRun`: add subtle `+5°` athletic forward sprint lean while preserving symmetric shoulders and forward-tracking feet.
   - Export all **28** Actions (`24` battle + `4` field) into `Content/SourceArt/Dart/Dart_UE5.glb` (passing `--reuse-textures` so Task 2's 4K atlas stays untouched!) and update `render_previews` to a 12-panel showcase showing Field Stand (front/back), Field Fidget, Field Walk/Run, Battle Ready Stance, SlashSpin, SlashThrust, SlashUppercut, SlashLeapSlam, SlashKick, and DefendGuard!

- [ ] **Step 3: Run Blender builder, inspect `Dart_UE5_showcase.png`, and verify tests GREEN**

Run:
```bash
/Applications/Blender.app/Contents/MacOS/Blender --background --python Content/SourceArt/Dart/prepare_dart_ue5_from_rodin.py -- \
  --rodin-fbx /Users/ganbold/.gemini/antigravity/brain/65d3e8e7-0593-4b92-b863-5534462b8059/scratch/rodin_ue5/dart_ue5.fbx \
  --extra-rodin-fbx /Users/ganbold/.gemini/antigravity/brain/65d3e8e7-0593-4b92-b863-5534462b8059/scratch/rodin_ue5_warrior/dart_ue5_warrior.fbx \
  --rodin-tex-dir /Users/ganbold/.gemini/antigravity/brain/65d3e8e7-0593-4b92-b863-5534462b8059/scratch/rodin_dart \
  --reuse-textures
python3 -m unittest -v Content/Python/test_synth_battle_skeletal.py
```
Inspect `Content/SourceArt/Dart/Previews/Dart_UE5_showcase.png` via `read_file` to verify energetic stances, clean back-sheath, natural fidget, and dynamic swordplay poses!

- [ ] **Step 4: Commit Task 3**

```bash
git add Content/Python/synth_battle_skeletal.py Content/Python/test_synth_battle_skeletal.py Content/SourceArt/Dart/prepare_dart_ue5_from_rodin.py Content/SourceArt/Dart/Dart_UE5.glb Content/SourceArt/Dart/Dart_UE5.blend Content/SourceArt/Dart/Previews/Dart_UE5_showcase.png
git commit -m "feat(dart): author energetic warrior standings, boot-tap fidget, and 5 Addition combat animations (28 clips)"
```

---

### Task 4: 6 Custom UE5 Character Shaders, 28-Clip Import & All 7 Canonical Additions Seeding (`seed_battle_content.py`)

**Files:**
- Modify: `Content/Python/seed_battle_content.py`
- Modify: `Source/AscendantGame/Private/Tests/BattleContentTests.cpp`
- Regenerate: `Content/Characters/Dart/*`, `Content/Battle/ChainStrikes/*`, `Content/Battle/Heroes/DA_Hero_Dart.uasset`, `Content/Battle/AnimSets/DA_AnimSet_Dart.uasset`, `Content/Battle/Campaign/DA_Campaign_Sanctum.uasset`

**Interfaces:**
- Consumes: 28-clip `Dart_UE5.glb` & 4K `T_Dart_Atlas_{BC,N,ORM}.png` from Tasks 2–3; 24-cue `EBattleAnimCue`, 4-arg `SetFieldClips`, `FBeatSpec::AnimCue` from Task 1.
- Produces:
  - 6 bespoke `M_Dart_*` materials (`M_Dart_Skin` `MSM_SUBSURFACE`, `M_Dart_CrimsonArmor` `MSM_CLEAR_COAT`, `M_Dart_HairBlonde` `MSM_SUBSURFACE`, `M_Dart_HeadbandRed`, `M_Dart_DarkCloth`, `M_Dart_BrownLeather`) with preserved `BaseColorTex`/`NormalTex`/`ORMTex`/`BaseColorTint`/`EmissiveColor`/`EmissiveStrength`.
  - All 28 Dart `Anim_*.uasset` sequences imported and wired onto `DA_AnimSet_Dart`.
  - All 7 canonical *Legend of Dragoon* Additions (`DA_Chain_DoubleSlash`, `DA_Chain_Volcano`, `DA_Chain_BurningRush`, `DA_Chain_CrushDance`, `DA_Chain_MadnessHero`, `DA_Chain_MoonStrike`, `DA_Chain_BlazingDynamo`) wired into `DA_Hero_Dart` & `DA_Campaign_Sanctum` (with stale `DA_Chain_EmberRush`/`TwinFang`/`SkyfallEdge` retired).

- [ ] **Step 1: Update `BattleContentTests.cpp` (TDD RED)**

Update `Source/AscendantGame/Private/Tests/BattleContentTests.cpp`:
- Allow `Hero->ChainStrikes.Num() >= 2 && Hero->ChainStrikes.Num() <= 7` in the Prologue encounter check, and verify `DA_Hero_Dart` has all 7 canonical Additions (`DoubleSlash`, `Volcano`, `BurningRush`, `CrushDance`, `MadnessHero`, `MoonStrike`, `BlazingDynamo`) with exact hit counts `(2, 4, 3, 5, 6, 7, 8)` and non-default per-beat `AnimCue` choreography.
- Verify `DA_AnimSet_Dart` holds all **24** battle cues (including `SlashSpin`, `SlashThrust`, `SlashUppercut`, `SlashLeapSlam`, `SlashKick`) plus all **4** field clips (`FieldIdle`, `FieldIdleFidget`, `FieldWalk`, `FieldRun`), while `DA_AnimSet_Humanoid` keeps 19 clips.
- Verify the shading models of the 6 `M_Dart_*` materials (`M_Dart_Skin` & `M_Dart_HairBlonde` use `MSM_Subsurface`, `M_Dart_CrimsonArmor` uses `MSM_ClearCoat`, cloth/leather use `MSM_DefaultLit`, and all 6 preserve `BaseColorTex`/`NormalTex`/`ORMTex`).
- Update `DA_Campaign_Sanctum` test assertion from 9 to **13** Chain Strikes (7 Dart + 3 Iselle + 3 Brannoc) with Dart unlocks at levels `(1, 2, 4, 6, 8, 9, 10)`.

Run: `/Users/ganbold/projects/LoD/scripts/build.sh && /Users/ganbold/projects/LoD/scripts/test.sh Ascendant.Game.Content`
Expected: FAIL (Dart currently has 19 battle clips, 3 old Chain Strikes, and `MSM_DefaultLit` on all 6 slots).

- [ ] **Step 2: Upgrade `Content/Python/seed_battle_content.py`**

1. Add the 5 new cues to `CUE_NAME_TO_ENUM`:
   - `"SlashSpin": unreal.BattleAnimCue.SLASH_SPIN`
   - `"SlashThrust": unreal.BattleAnimCue.SLASH_THRUST`
   - `"SlashUppercut": unreal.BattleAnimCue.SLASH_UPPERCUT`
   - `"SlashLeapSlam": unreal.BattleAnimCue.SLASH_LEAP_SLAM`
   - `"SlashKick": unreal.BattleAnimCue.SLASH_KICK`
2. Update `seed_dart_materials()` (`DART_MAT_RECIPE_VERSION = "dart_mat_v2"`) to build bespoke UE5 material graphs per slot (`Skin`, `CrimsonArmor`, `HairBlonde`, `HeadbandRed`, `DarkCloth`, `BrownLeather`) matching Section 4.2 of the spec while keeping `BaseColorTex`, `NormalTex`, `ORMTex`, `BaseColorTint`, `EmissiveColor`, and `EmissiveStrength` intact (note: on `M_Dart_CrimsonArmor`, set `shading_model = unreal.MaterialShadingModel.MSM_CLEAR_COAT` and connect `0.58` -> `MP_CUSTOM_DATA0` and `0.16` -> `MP_CUSTOM_DATA1`; on `M_Dart_Skin` / `M_Dart_HairBlonde`, set `MSM_SUBSURFACE` and connect `MP_SUBSURFACE_COLOR` + `MP_OPACITY`).
3. Update `seed_anim_sets_and_weapons()`:
   - Pass `synth_battle_skeletal.DART_BATTLE_CUES` (24 cues) and `field_extra_cues = ("FieldIdle", "FieldIdleFidget", "FieldWalk", "FieldRun")` for `"Dart"` (keeping `"Humanoid"` on `HUMANOID_CUES`).
   - Pass `clips.get("FieldIdleFidget")` as 4th argument to `anim_set.set_field_clips(...)`.
   - Include `DART_MAT_RECIPE_VERSION` in the character pack stamp or material stamp so re-seeding updates `SKM_Dart` & `M_Dart_*` deterministically.
4. Update `seed_chain_strike()` to accept optional 6th element (`anim_cue_name: str | None = None`) per beat tuple and assign `beat.set_editor_property("anim_cue", CUE_NAME_TO_ENUM[anim_cue_name])` when specified.
5. Replace Dart's 3 placeholder chains with all **7 canonical Additions** (`DA_Chain_DoubleSlash`, `DA_Chain_Volcano`, `DA_Chain_BurningRush`, `DA_Chain_CrushDance`, `DA_Chain_MadnessHero`, `DA_Chain_MoonStrike`, `DA_Chain_BlazingDynamo`) matching Section 3.3 of the spec verbatim, wire all 7 into `DA_Hero_Dart` and `DA_Campaign_Sanctum` (unlock levels `1, 2, 4, 6, 8, 9, 10`), and delete retired `DA_Chain_EmberRush`, `DA_Chain_TwinFang`, `DA_Chain_SkyfallEdge` assets cleanly.

- [ ] **Step 3: Run double `seed-content.sh` and full UE automation test suite**

Run:
```bash
/Users/ganbold/projects/LoD/scripts/build.sh
/Users/ganbold/projects/LoD/scripts/seed-content.sh
/Users/ganbold/projects/LoD/scripts/seed-content.sh
/Users/ganbold/projects/LoD/scripts/test.sh BattleCore+Ascendant.Game.Anim+Ascendant.Game.Data.AnimSet+Ascendant.Game.Content+Ascendant.Game.Battle+Ascendant.Game.Field+Ascendant.Game.Seles
```
Expected: Both `seed-content.sh` runs print `SEED OK` (0 shader compile errors, fast cache hit on run 2), `git diff Config/DefaultEngine.ini` empty, and ALL tests PASS!

- [ ] **Step 4: Commit Task 4**

```bash
git add Content/Python/seed_battle_content.py Source/AscendantGame/Private/Tests/BattleContentTests.cpp Content/Characters/Dart/ Content/Battle/ChainStrikes/ Content/Battle/Heroes/DA_Hero_Dart.uasset Content/Battle/AnimSets/DA_AnimSet_Dart.uasset Content/Battle/Campaign/DA_Campaign_Sanctum.uasset
git commit -m "feat(dart): seed 6 custom UE5 character shaders, 28 animations, and all 7 canonical Legend of Dragoon Additions"
```

---

### Task 5: Closed-Loop Real UE5 Metal RHI 8-Shot Dart Showcase Capture & Visual Look-Dev Pass

**Files:**
- Create: `Content/Python/capture_dart_shots.py`
- Create: `scripts/capture-dart-shots.sh`
- Create: `Content/Python/test_dart_capture.py`
- Create: `Content/SourceArt/Dart/Previews/UE5_Shots/01_Seles_FieldStand_Front.png` .. `08_Battle_DefendGuard.png`
- Potentially Tune (if real UE5 renders reveal any visual/pose defect): `Content/SourceArt/Dart/prepare_dart_ue5_from_rodin.py`, `Content/Python/seed_battle_content.py`

**Interfaces:**
- Consumes: Seeded `/Game/Characters/Dart/SKM_Dart`, all 28 `Anim_*` clips, `SM_Weapon_Broadblade`, `/Game/Maps/L_SelesVillage`, `/Game/Maps/L_BattleArena`, and PNG validator helpers in `Content/Python/capture_seles_shots.py`.
- Produces: Repeatable `./scripts/capture-dart-shots.sh` harness, `test_dart_capture.py` unit tests, and 8 visually verified `1600×900` UE5 Metal RHI Lumen renders proving production character quality.

- [ ] **Step 1: Create `Content/Python/capture_dart_shots.py`, `scripts/capture-dart-shots.sh`, and `Content/Python/test_dart_capture.py`**

1. `scripts/capture-dart-shots.sh`: mirrors `scripts/capture-seles-shots.sh` — preserves `Config/DefaultEngine.ini` via `mktemp` + `EXIT` restore `trap`, runs real Metal RHI `UnrealEditor` (`-RenderOffScreen -Unattended -NoSplash -NoSound -ResX=1600 -ResY=900 -ExecutePythonScript="$PROJECT_ROOT/Content/Python/capture_dart_shots.py"`), checks `CAPTURE OK`, and runs `--validate-only`.
2. `Content/Python/capture_dart_shots.py`:
   - Reuses PNG encode/decode/validation helpers cleanly from `capture_seles_shots.py` (DRY, zero duplication!).
   - **Phase A (`/Game/Maps/L_SelesVillage`):** Loads Seles Village, spawns a transient `SkeletalMeshActor` with `SKM_Dart` standing in the sunlit central plaza (`(-350, 420, Z_ground)`) + transient `StaticMeshActor` (`SM_Weapon_Broadblade` attached to `weapon_back`), waits for Lumen/SkyLight warmup, and captures shots 01–04 (`1600×900`, `SCS_FINAL_TONE_CURVE_HDR`, `RTF_RGBA8_SRGB`, copying Seles `PostProcessSettings`):
     - `01_Seles_FieldStand_Front.png` (`Anim_FieldIdle` at `t=0.30`, front 3/4 full-body)
     - `02_Seles_FieldStand_Back.png` (`Anim_FieldIdle` at `t=0.30`, back 3/4 showing back-sheathed Broadblade & headband tails)
     - `03_Seles_FieldFidget.png` (`Anim_FieldIdleFidget` at mid-fidget `t=0.45`, hand-on-hip / boot-tap pose)
     - `04_Seles_Face_CloseUp.png` (`Anim_FieldIdle` at `t=0.20`, tight portrait lens `FOV=36°` showing face, eyes, neck/collar seam, crimson clear-coat pauldron, and blonde hair in Seles sunlight)
   - **Phase B (`/Game/Maps/L_BattleArena`):** Loads Battle Arena cleanly (spawning a transient `unreal.BattleArena` at origin if none is pre-placed in the map so exact Battle Arena lighting, sky, and floor are active), spawns transient showcase Dart + `SM_Weapon_Broadblade` attached to `weapon_r`, waits for Lumen warmup, and captures shots 05–08:
     - `05_Battle_ReadyStance.png` (`Anim_Idle` at `t=0.25`, energetic bouncing warrior battle stance)
     - `06_Battle_Addition_Spin.png` (`Anim_SlashSpin` at `t=0.48` impact frame)
     - `07_Battle_Addition_LeapSlam.png` (`Anim_SlashLeapSlam` at `t=0.44` airborne/plunge peak)
     - `08_Battle_DefendGuard.png` (`Anim_DefendLoop` at `t=0.50` braced horizontal broadblade guard)
   - Validates all 8 PNGs (`1600×900`, `\x89PNG`, valid CRC, mean sRGB luma `∈ [0.10, 0.88]`, contrast std `>= 0.005`), destroys transient actors without dirtying either map, logs `CAPTURE OK`, and exits cleanly!
3. `Content/Python/test_dart_capture.py`: unit-tests all 8 camera specs, shot filenames, map phase split (4 Seles + 4 BattleArena), and `--validate-only` pass/fail checks.

- [ ] **Step 2: Run `./scripts/capture-dart-shots.sh` and visually inspect ALL 8 real UE5 Metal RHI renders**

Run:
```bash
chmod +x scripts/capture-dart-shots.sh
/Users/ganbold/projects/LoD/scripts/capture-dart-shots.sh
```
Inspect ALL 8 PNGs in `Content/SourceArt/Dart/Previews/UE5_Shots/` via `read_file`:
- Does `01_Seles_FieldStand_Front.png` clearly read as an **energetic young warrior** (wide athletic footing, soft bent knees, proud chest, active hands — NOT stiff/droopy)?
- Does `02_Seles_FieldStand_Back.png` show clean diagonal back-sheath clearance?
- Does `03_Seles_FieldFidget.png` read clearly as Dart's impatient hand-on-hip / boot-tap waiting pose?
- Does `04_Seles_Face_CloseUp.png` show ZERO black jagged neck collar triangles, seamless skin SSS, glowing crimson clear-coat armor, and crisp blonde hair?
- Does `05_Battle_ReadyStance.png` read as an unmistakably energetic *Legend of Dragoon* warrior fighting stance with clean broadblade grip?
- Do `06_Battle_Addition_Spin.png`, `07_Battle_Addition_LeapSlam.png`, and `08_Battle_DefendGuard.png` show dynamic, athletic, zero-clipping combat silhouettes?

- [ ] **Step 3: Perform Closed-Loop Look-Dev & Pose Polish Pass (if ANY shot reveals a defect)**

If ANY of the 8 UE5 Metal RHI renders shows a stiff pose, awkward sword angle, neck/lip artifact, or over-shiny/dark shader:
- Fix the offending pose/shader parameter, re-export/re-seed, re-run `./scripts/capture-dart-shots.sh`, and re-inspect the updated shots via `read_file` until all 8 frames pass production quality!

- [ ] **Step 4: Run complete final verification suite & commit Task 5**

Run:
```bash
python3 -m unittest -v Content/Python/test_synth_battle_skeletal.py Content/Python/test_dart_capture.py Content/Python/test_seles_assets.py Content/Python/test_seles_capture.py
/Users/ganbold/projects/LoD/scripts/build.sh
/Users/ganbold/projects/LoD/scripts/seed-content.sh
/Users/ganbold/projects/LoD/scripts/test.sh BattleCore+Ascendant.Game.Anim+Ascendant.Game.Data.AnimSet+Ascendant.Game.Content+Ascendant.Game.Battle+Ascendant.Game.Field+Ascendant.Game.Seles
```
Verify `git diff Config/DefaultEngine.ini` is empty and `/Game/Maps/L_SelesVillage`, `/Game/Maps/L_SanctumApproach`, `/Game/Maps/L_BattleArena` are untouched, then commit cleanly!

```bash
git add Content/Python/capture_dart_shots.py scripts/capture-dart-shots.sh Content/Python/test_dart_capture.py Content/SourceArt/Dart/Previews/UE5_Shots/
# (plus any look-dev tuned files if modified in Step 3)
git commit -m "feat(dart): add real UE5 Metal RHI 8-shot character capture harness and verify production Dart renders"
```
