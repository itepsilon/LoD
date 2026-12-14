# Production-Ready Dart Feld — Design Specification

- **Date:** 2026-12-13
- **Branch:** `feat/dart-production-ready` (branched from `main` @ `f5bef44`)
- **Scope:** Full Production Dart (Approach A — Hybrid Rodin Warrior Mocap + 91-Bone Addition Choreography + All 7 Canonical *Legend of Dragoon* Additions + Neck/Lip Seam Fixes + 6 Custom UE5 Character Shaders + Closed-Loop Real UE5 Metal RHI Verification)
- **Non-Goals / Guardrails:**
  - Do **not** regenerate Dart's core sculpt from scratch (preserve the approved proportions, broadblade silhouette, and 91-bone UE5 Manny rig with `weapon_r` + `weapon_back`).
  - Do **not** modify `/Game/Maps/L_SelesVillage`, `/Game/Maps/L_SanctumApproach`, `/Game/Maps/L_BattleArena`, `Config/DefaultEngine.ini`, or Seles Village environment assets.
  - Keep `BattleCore` strictly UObject-free (pure C++ structs/logic only) and preserve 100% backward compatibility for Iselle, Brannoc, Brute, Wisp, and all existing 1-arg `FBattleAnimPlanner::BeginChainStrike(Targets)` callers.
  - **Hyper3D Rodin URL Security:** Never record, commit, or expose signed `files[].url` download links — ONLY record `display_url` (`https://hyper3d.ai/workspace/rodin/<generation_id>`).

---

## 1. Problem Diagnosis & Canonical Reference (*The Legend of Dragoon*)

Auditing Dart's current assets ([Dart_UE5_showcase.png](file:///Users/ganbold/projects/LoD/Content/SourceArt/Dart/Previews/Dart_UE5_showcase.png), [Dart_UE5_face.png](file:///Users/ganbold/projects/LoD/Content/SourceArt/Dart/Previews/Dart_UE5_face.png), [prepare_dart_ue5_from_rodin.py](file:///Users/ganbold/projects/LoD/Content/SourceArt/Dart/prepare_dart_ue5_from_rodin.py), [seed_battle_content.py](file:///Users/ganbold/projects/LoD/Content/Python/seed_battle_content.py), [FieldHeroCharacter.cpp](file:///Users/ganbold/projects/LoD/Source/AscendantGame/Private/Field/FieldHeroCharacter.cpp)) identified four root gaps preventing Dart from reading as a production-ready JRPG hero:

1. **Lifeless Standings:** Both `Anim_FieldIdle` and `Anim_Idle` reuse Rodin's calm standing mocap (`human_000093`) — straight locked knees, narrow feet, drooping limp arms, zero athletic fighting bounce, and zero young-warrior personality or waiting fidgets.
2. **Generic Placeholder Combos & Stiff Combat Swings:** `DA_Hero_Dart` currently holds 3 placeholder Chain Strikes (`Ember Rush`, `Twin Fang`, `Skyfall Edge`) cycling only 3 procedural poses (`SlashA`, `SlashB`, `StrikeFinisher`) that lack grounded lunge footwork, torso coil, acrobatic kicks/spins/leaps, and *Legend of Dragoon*'s 7 iconic Additions.
3. **Close-Up Seam & Uniform Shader Gaps:** Coarse polygon-centroid Z-splitting (`z < 158.0`) leaves jagged black `DarkCloth` collar triangles encroaching onto Dart's `Skin` neck; the face-tile projection shows a faint lower-lip/chin seam; AO floor (`0.38`) darkens crevices; and all 6 UE5 `M_Dart_*` materials share an identical generic `MSM_DEFAULT_LIT` shader without skin subsurface scattering, crimson clear-coat armor sparkle, or blonde hair sheen.
4. **No Real UE5 Metal RHI Character Verification:** Dart was previously checked only in Blender EEVEE renders rather than live Unreal Engine 5.8 Lumen renders inside Seles Village and Battle Arena.

---

## 2. Pillar 1 — Energetic Young-Warrior Standings, Waiting Fidget & Hybrid Rodin Mocap

### 2.1 Hyper3D Rodin UE5 Warrior Mocap Expansion
Call `rodin_generate_rigging` on Dart's confirmed Rodin model (`asset_id="5fd07f41-dfd6-45da-9ae8-83a90e71b55e"`, `bone_template="human_UE"`, `export_skeleton_type="ue5"`, `skinning_method="shell"`, `in_place=true`, `geometry_file_format="fbx"`) requesting **10 warrior & athletic clips**:
- `human_000040` (offensive warm-up fighting stance — athletic rhythmic knee bounce)
- `human_000025` (upbeat energetic standing idle)
- `human_000091` (bladed side-angled standing posture)
- `human_000165` (counterstrike lunge)
- `human_000166` (counterkick)
- `human_000168` (uppercut + flying kick finisher)
- `human_000035` (rotational spin sweep)
- `human_000059` (melee front kick)
- `human_000015` (heroic cheering victory)
- `human_000031` (athletic leaping vault)

Extend `prepare_dart_ue5_from_rodin.py` with `--extra-rodin-fbx <path>` (repeatable) so Actions from both the new warrior FBX and the cached local `dart_ue5.fbx` (`human_000089` walk, `human_000200` run, `human_000044` return run, `human_000026` hit recoil, `human_000068` death, `human_000167` counter-attack fighting stance) merge cleanly onto Dart's single 91-bone UE5 Manny skeleton (`weapon_r` + `weapon_back`) with identical `0.01 -> 1.0` meter scale normalization and unit-scale rest pose.

### 2.2 Energetic Field Stand, Waiting Fidget & Field Locomotion
- **`Anim_FieldIdle` (Unarmed, Broadblade on `weapon_back`, ~3.0 s seamless loop):**
  - Built on an athletic young-warrior stance (`human_000025` / `human_000091` lower-body organic sway + layered athletic calibration): wide planted boots (~42–46 cm stance width, left foot ~12 cm forward, feet squared forward with zero duck-foot turnout), soft bent knees with lively buoyant breathing bounce (~1.8–2.2 cm vertical pelvic rhythm + subtle chest expansion), proud squared shoulders (`shL.z ≈ shR.z`), elbows bowed naturally off hips with relaxed semi-curled active fingers, and alert youthful head micro-glances.
- **`Anim_FieldIdleFidget` (New Field Clip, ~3.2 s one-shot):**
  - Classic *Legend of Dragoon* impatient young-warrior waiting animation: Dart shifts weight confidently onto his left hip, rests his left armored hand on his hip (or folds/braces forearms briskly), taps his right boot impatiently twice on the ground, glances side-to-side eagerly, then settles seamlessly back into `Anim_FieldIdle`'s exact frame-0 pose for invisible crossfades.
- **`UCombatantAnimSet` & `AFieldHeroCharacter` Runtime Wiring:**
  - Add `TSoftObjectPtr<UAnimSequence> FieldIdleFidgetClip` and `ResolveFieldIdleFidgetClip()` + optional 4th parameter `InIdleFidget = nullptr` on `SetFieldClips(...)` in `Source/AscendantGame/Public/Data/CombatantAnimSet.h` (included in `CollectPreloadedClips`).
  - In `AFieldHeroCharacter::UpdateSkeletalLocomotion`: track `FieldIdleWaitSeconds` while stationary & unfrozen; after `FieldIdleFidgetDelaySeconds = 5.5f` (when `ResolveFieldIdleFidgetClip()` is non-null), crossfade (`0.15 s`) into `FieldIdleFidgetClip` for one clip duration, then smoothly return to `FieldIdleClip` and reset the wait timer. Any movement input, sprint, or freeze immediately interrupts the fidget and resets the timer.
- **`Anim_FieldWalk` & `Anim_FieldRun`:** Preserve symmetric leveled shoulders, forward-tracking feet, and unarmed arm swing, adding a slightly crisper `+5°` forward athletic sprint lean on `Anim_FieldRun`.

### 2.3 Energetic Battle Stances (`Idle`, `AscendedIdle`, `DefendLoop`, `VictoryLoop`)
- **`Anim_Idle` (Battle Ready Stance, ~2.2 s seamless loop):**
  - Built on Rodin's real athletic fighting stance (`human_000040` / `human_000167` lower-body rhythm) layered with Dart's signature *Legend of Dragoon* young-warrior guard: wide bladed boots (~50 cm apart, front-left leg forward), softly bent knees with **perpetual rhythmic energetic bounce** (`~3.0–3.8 cm` buoyant spring), torso bladed ~22° toward opponent, right hand gripping the broadblade securely (curled fist, blade angled dynamically forward-low/diagonal clearing legs & floor by `>= 28 cm`), left armored gauntlet raised forward-poised in fighter balance, and focused head tracking straight forward.
- **`Anim_AscendedIdle` (Dragoon Ready, ~2.0 s seamless loop):** Higher-energy fiery power stance with braced athletic knees, pulsing chest expansion, left crimson gauntlet raised channeling Dragoon aura, and broadblade held high diagonally across the right shoulder.
- **`Anim_DefendLoop` (~1.5 s seamless loop):** Deep braced low stance holding the broadblade horizontally/diagonally across the chest (`weapon_r` aligned cleanly across the torso guard line) with left forearm reinforcing the guard.
- **`Anim_VictoryLoop` (~2.6 s seamless loop):** Built from `human_000015` heroic triumph energy + broadblade flourish held high & settled proudly over shoulder/side.

---

## 3. Pillar 2 — All 7 Canonical *Legend of Dragoon* Additions & 5 New Combat Cues

### 3.1 Five New Signature Combat Cues on `EBattleAnimCue`
Extend `EBattleAnimCue` (`Source/AscendantGame/Public/Data/CombatantAnimSet.h`) from 19 to **24** battle cues (all 5 new cues are non-looping one-shots; `UCombatantAnimSet::ResolveClip` falls back cleanly to `SlashA` for `SlashSpin`/`SlashThrust`/`SlashUppercut`/`SlashKick` and to `StrikeFinisher` -> `SlashA` for `SlashLeapSlam`, so non-Dart combatants need zero changes):

| Cue | Impact Norm | Duration | Signature Young-Warrior Choreography (91-bone UE5 Rig) |
|---|---:|---:|---|
| `SlashSpin` | `0.48` | `0.70 s` | Full 360° rotational hip-and-torso spin-slash (seeded from `human_000035` rotational drive) whipping the broadblade in a wide blazing horizontal arc |
| `SlashThrust` | `0.42` | `0.54 s` | Explosive forward-lunge straight sword thrust with coiled right shoulder extension, front knee drive, and snappy recoil recovery |
| `SlashUppercut` | `0.46` | `0.62 s` | Low-crouched windup exploding upward into a diagonal low-to-high rising slash lifting Dart onto the balls of his feet |
| `SlashLeapSlam` | `0.52` | `0.82 s` | High-flying athletic vertical jump (`human_000031`/`human_000168` airborne arc, pelvis lift `+52 cm`) driving the broadblade overhead into a heavy ground-shaking downward plunge smash |
| `SlashKick` | `0.44` | `0.64 s` | Dynamic martial-arts combat kick (`human_000059`/`human_000166` mocap foundation) with broadblade swept back cleanly for athletic counterbalance |

Upgrade existing `SlashA` (wide stepped horizontal right-to-left cut), `SlashB` (whipping reverse backhand cross-cut), `StrikeFinisher` (planted heavy two-stage vertical cleave with follow-through), and `DialSlash` (blazing Dragoon arc cut) with genuine warrior footwork, hip rotation, knee drive, and clavicle follow-through.

Total authored Dart clips in `Dart_UE5.glb` & `/Game/Characters/Dart/Anim_*.uasset`: **28 clips** (24 battle cues + 4 field clips).

### 3.2 Pure-C++ Per-Beat Cue Plumbing
- **`Source/BattleCore/Public/BattleTypes.h`:** Add `FName AnimCueTag;` (default `NAME_None`) to `FBeatDefinition` (pure C++, zero UObject coupling).
- **`Source/AscendantGame/Public/Data/BattleDefinitions.h` & `.cpp`:** Add `UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beat") EBattleAnimCue AnimCue = EBattleAnimCue::Idle;` to `FBeatSpec`. In `FBeatSpec::ToCore()`, write `AnimCueTag` using helper `BattleAnimCueToTag(AnimCue)` (returns `NAME_None` for `EBattleAnimCue::Idle` so default alternation applies). Provide inverse helper `BattleAnimCueFromTag(FName)`.
- **`Source/AscendantGame/Public/Animation/BattleAnimPlanner.h` & `.cpp`:**
  - Overload/extend `void BeginChainStrike(const TArray<double>& InBeatTargetTimes, const TArray<EBattleAnimCue>& InBeatAnimCues = {});`.
  - Store `TArray<EBattleAnimCue> ChainBeatCues;`. In `SelectChainBeatCue(int32 InBeatIndex)`, if `ChainBeatCues.IsValidIndex(InBeatIndex) && ChainBeatCues[InBeatIndex] != EBattleAnimCue::Idle`, return `ChainBeatCues[InBeatIndex]`; otherwise execute the exact existing `StrikeFinisher`/`SlashA`/`SlashB` alternation.
- **`Source/AscendantGame/Private/Arena/BattleCombatantActor.cpp`:** In `NotifyChainStrikeBegan(const FChainStrikeDefinition& InChainDef)`, extract both `BeatTargets` and `BeatAnimCues` (via `BattleAnimCueFromTag(Beat.AnimCueTag)`) and pass both to `AnimPlanner.BeginChainStrike(BeatTargets, BeatAnimCues)`.

### 3.3 Dart's 7 Canonical *Legend of Dragoon* Additions (`seed_battle_content.py`)
Replace Dart's 3 placeholder chains (`DA_Chain_EmberRush`, `DA_Chain_TwinFang`, `DA_Chain_SkyfallEdge` — cleanly retired from `DA_Hero_Dart` & `DA_Campaign_Sanctum`) with all **7 canonical Additions** (preserving Lv 1–10 campaign pacing while faithfully capturing each Addition's hit count, SP vs damage role, and signature choreography):

| # | Asset / `ChainId` | Display Name | Unlock Lv | Hits | Total SP | Sum Mult | Per-Beat `AnimCue` Choreography |
|---|---|---|---:|---:|---:|---:|---|
| 1 | `DA_Chain_DoubleSlash` | Double Slash | 1 | 2 | 35 | 2.02 | `SlashA`, `StrikeFinisher` |
| 2 | `DA_Chain_Volcano` | Volcano | 2 | 4 | 36 | 2.50 | `SlashA`, `SlashUppercut`, `SlashSpin`, `SlashLeapSlam` |
| 3 | `DA_Chain_BurningRush` | Burning Rush | 4 | 3 | 48 | 2.40 | `SlashThrust`, `SlashB`, `SlashThrust` |
| 4 | `DA_Chain_CrushDance` | Crush Dance | 6 | 5 | 85 | 2.65 | `SlashA`, `SlashKick`, `SlashSpin`, `SlashB`, `SlashLeapSlam` |
| 5 | `DA_Chain_MadnessHero` | Madness Hero | 8 | 6 | 140 | 1.90 | `SlashThrust`, `SlashA`, `SlashB`, `SlashThrust`, `SlashUppercut`, `StrikeFinisher` |
| 6 | `DA_Chain_MoonStrike` | Moon Strike | 9 | 7 | 35 | 3.50 | `SlashA`, `SlashB`, `SlashUppercut`, `SlashSpin`, `SlashLeapSlam`, `SlashKick`, `StrikeFinisher` |
| 7 | `DA_Chain_BlazingDynamo` | Blazing Dynamo | 10 | 8 | 120 | 4.50 | `SlashA`, `SlashThrust`, `SlashB`, `SlashUppercut`, `SlashSpin`, `SlashKick`, `SlashSpin`, `SlashLeapSlam` |

Update `BattleContentTests.cpp` to allow `Hero->ChainStrikes.Num() >= 2 && Hero->ChainStrikes.Num() <= 7`, verify Dart's 7 canonical Additions and beat cues load cleanly (13 total campaign Chain Strikes across Dart/Iselle/Brannoc in `DA_Campaign_Sanctum`), and assert `DA_AnimSet_Dart` holds all 24 battle cues + 4 field clips while `HumanoidSet` retains 19 clips and all `BattleCore` unit tests remain 100% green.

---

## 4. Pillar 3 — Mesh Seam Cleanup, 6 Custom UE5 Character Shaders & Real UE5 Verification

### 4.1 Neck/Collar Seam, Face-Tile Feathering & 4K ORM Calibration (`prepare_dart_ue5_from_rodin.py`)
- **Smooth Collar/Neck Slot Boundary:** In `assign_six_slots_and_remap_face_uvs`, refine the neck/collar split (`150.0 <= z <= 162.0`) using a strict luminance/saturation classifier plus 2 passes of majority-neighbor topological smoothing specifically across `Slot_3_Skin` vs `Slot_4_DarkCloth` boundary triangles so zero jagged dark spikes project onto Dart's neck skin.
- **Seamless Face-Tile Blending:** Feather the orthographic face-tile projection boundary (`16 px` Gaussian/cosine alpha feather along chin/jawline & side-cheeks against Rodin's base skin tone) and smooth lower-lip/chin transition pixels in `build_4k_split_atlas` so close-up portraits read crisp and porcelain-clean with zero hard projection edge.
- **AO Floor Lift:** Lift Dart's Cycles AO floor from `0.38` to `0.48` (`0.48 + 0.52 * ao_4k`) so armor crevices, under-brow shadows, and hair spikes stay luminous and readable under Seles Village afternoon sunlight and Battle Arena lighting.

### 4.2 Six Specialized UE5 Character Shaders (`seed_battle_content.py`)
Upgrade `seed_dart_materials()` (`DART_MAT_RECIPE_VERSION = "dart_mat_v2"`) so each of the 6 `M_Dart_*` slots compiles a bespoke UE5 material graph while preserving the exact texture parameters (`BaseColorTex`, `NormalTex`, `ORMTex` bound to `T_Dart_Atlas_{BC,N,ORM}`) and dynamic parameters (`BaseColorTint`, `EmissiveColor`, `EmissiveStrength`) expected by `BattleCombatantActor`, `FieldHeroCharacter`, and `BattleContentTests.cpp`:

| Material | Shading Model | Key Shader Tuning |
|---|---|---|
| `M_Dart_Skin` | `MSM_SUBSURFACE` | Warm living skin scatter `MP_SUBSURFACE_COLOR = BaseColor * (0.85, 0.34, 0.24)`, `MP_OPACITY = 0.72`, `Specular = 0.48`, preserving eye glossiness from `ORM.G` |
| `M_Dart_CrimsonArmor` | `MSM_CLEAR_COAT` | Lacquered forged crimson plate: `ClearCoat = 0.58`, `ClearCoatRoughness = 0.16`, `Metallic = Max(ORM.B, 0.52)`, `Roughness = Clamp(ORM.G * 0.82, 0.18, 0.44)`, `Specular = 0.72` |
| `M_Dart_HairBlonde` | `MSM_SUBSURFACE` | Sunlit golden-blonde spiky hair: `MP_SUBSURFACE_COLOR = BaseColor * (0.78, 0.62, 0.26)`, `MP_OPACITY = 0.65`, `Specular = 0.62`, `Roughness = Clamp(ORM.G, 0.32, 0.58)` |
| `M_Dart_HeadbandRed` | `MSM_DEFAULT_LIT` | Woven crimson cloth: `Roughness = Clamp(ORM.G, 0.68, 0.88)`, `Specular = 0.35`, `Metallic = 0.0` |
| `M_Dart_DarkCloth` | `MSM_DEFAULT_LIT` | Matte charcoal-navy tunic/trousers: `Roughness = Clamp(ORM.G, 0.76, 0.94)`, `Specular = 0.30`, `Metallic = 0.0` |
| `M_Dart_BrownLeather` | `MSM_DEFAULT_LIT` | Satin-rubbed leather belt/pouches/boots: `Roughness = Clamp(ORM.G, 0.42, 0.68)`, `Specular = 0.50` |

### 4.3 Closed-Loop Real UE5 Metal RHI Character Showcase (`scripts/capture-dart-shots.sh` + `Content/Python/capture_dart_shots.py`)
Mirrors `scripts/capture-seles-shots.sh` (preserving `Config/DefaultEngine.ini` with the exact temp-file `EXIT` restore `trap`, running real Metal RHI `UnrealEditor -RenderOffScreen` without `-nullrhi`, reusing pure-Python PNG CRC/luma validation from `capture_seles_shots.py`):
- Spawns a transient showcase Dart actor (`ASkeletalMeshActor` with `SKM_Dart`, `SM_Weapon_Broadblade` attached to `weapon_back` for Field shots and `weapon_r` for Battle shots, evaluating exact authored animation frames) inside `/Game/Maps/L_SelesVillage` (shots 01–04) and `/Game/Maps/L_BattleArena` (shots 05–08), exporting **8 `1600×900` Metal RHI Lumen PNGs** into `Content/SourceArt/Dart/Previews/UE5_Shots/`:
  1. `01_Seles_FieldStand_Front.png` — `Anim_FieldIdle` energetic young-warrior stand (front 3/4 in sunlit Seles square)
  2. `02_Seles_FieldStand_Back.png` — `Anim_FieldIdle` back 3/4 showing back-sheathed Broadblade (`weapon_back`) & headband tails
  3. `03_Seles_FieldFidget.png` — `Anim_FieldIdleFidget` mid-fidget hand-on-hip / boot-tap pose
  4. `04_Seles_Face_CloseUp.png` — Portrait close-up in Seles sunlight verifying clean neck/collar seam, skin SSS, eyes, crimson clear-coat armor, and sunlit blonde hair
  5. `05_Battle_ReadyStance.png` — `Anim_Idle` energetic bouncing warrior battle stance in `L_BattleArena`
  6. `06_Battle_Addition_Spin.png` — `Anim_SlashSpin` mid-impact 360° rotational broadblade sweep
  7. `07_Battle_Addition_LeapSlam.png` — `Anim_SlashLeapSlam` airborne/impact overhead volcanic/moon smash
  8. `08_Battle_DefendGuard.png` — `Anim_DefendLoop` braced horizontal broadblade guard
- Visually inspect ALL 8 real UE5 Metal RHI renders via `read_file` and perform a closed-loop look-dev & pose tuning pass until every shot meets production quality.

---

## 5. Architecture & Verification Criteria

| Layer | Files Modified / Added | Key Responsibilities |
|---|---|---|
| Rodin Mocap + Blender Pipeline | `Content/SourceArt/Dart/prepare_dart_ue5_from_rodin.py`, `Content/Python/synth_battle_skeletal.py`, `Content/SourceArt/Dart/{Dart_UE5.glb,Dart_UE5.blend,Textures/T_Dart_Atlas_*.png,Previews/Dart_UE5_*.png}` | 10 new Rodin UE5 warrior mocap clips merged via `--extra-rodin-fbx`, energetic `FieldIdle` / `FieldIdleFidget` / `Idle` / `AscendedIdle` / `DefendLoop` / `VictoryLoop`, 5 new Addition cues (`SlashSpin`, `SlashThrust`, `SlashUppercut`, `SlashLeapSlam`, `SlashKick`) + overhauled core slashes (28 total clips), clean neck/collar & lip seam, `0.48` AO floor |
| BattleCore & AscendantGame C++ | `Source/BattleCore/Public/BattleTypes.h`, `Source/AscendantGame/Public/Data/{CombatantAnimSet.h,BattleDefinitions.h}`, `Source/AscendantGame/Private/Data/{CombatantAnimSet.cpp,BattleDefinitions.cpp}`, `Source/AscendantGame/Public/Animation/BattleAnimPlanner.h`, `Source/AscendantGame/Private/Animation/BattleAnimPlanner.cpp`, `Source/AscendantGame/Private/Arena/BattleCombatantActor.cpp`, `Source/AscendantGame/Public/Field/FieldHeroCharacter.h`, `Source/AscendantGame/Private/Field/FieldHeroCharacter.cpp` | 24-cue `EBattleAnimCue`, `FieldIdleFidgetClip` + 5.5 s interruptible fidget controller, `FBeatDefinition::AnimCueTag` -> `FBeatSpec::AnimCue` -> `FBattleAnimPlanner` per-beat cue selection |
| UE5 Seeder & Character Shaders | `Content/Python/seed_battle_content.py`, `Content/Characters/Dart/*`, `Content/Battle/ChainStrikes/*`, `Content/Battle/Heroes/DA_Hero_Dart.uasset`, `Content/Battle/AnimSets/DA_AnimSet_Dart.uasset`, `Content/Battle/Campaign/DA_Campaign_Sanctum.uasset` | 6 specialized `M_Dart_*` shaders (`MSM_SUBSURFACE`, `MSM_CLEAR_COAT`, matte/satin cloth & leather), import all 28 Dart animations, seed all 7 canonical *Legend of Dragoon* Additions into `DA_Hero_Dart` & `DA_Campaign_Sanctum` |
| Verification & Look-Dev Capture | `Content/Python/capture_dart_shots.py`, `scripts/capture-dart-shots.sh`, `Content/Python/test_dart_capture.py`, `Content/Python/test_synth_battle_skeletal.py`, `Source/AscendantGame/Private/Tests/{CombatantAnimSetTests.cpp,BattleAnimPlannerTests.cpp,BattleContentTests.cpp,FieldActorsTests.cpp}` | Real UE5 Metal RHI 8-shot verification in Seles & Battle Arena, unit/automation tests covering all 28 clips, 7 Additions, per-beat cue routing, fidget timing/interruption, and 6 shader models |

### Acceptance Criteria
1. **Python Integrity:** `python3 -m unittest Content/Python/test_synth_battle_skeletal.py Content/Python/test_dart_capture.py Content/Python/test_seles_assets.py Content/Python/test_seles_capture.py` — 100% pass (verifying 28 Dart clips, bone/pose kinematics, floor clearance, non-inverted normals, and PNG validator).
2. **Build & Idempotent Seed:** `scripts/build.sh` (0 errors, 0 warnings) + `scripts/seed-content.sh` × 2 (`SEED OK`, 0 shader errors, `Config/DefaultEngine.ini` untouched).
3. **Full UE5 Automation Suite:** `scripts/test.sh BattleCore+Ascendant.Game.Anim+Ascendant.Game.Content+Ascendant.Game.Battle+Ascendant.Game.Field+Ascendant.Game.Seles` — 100% pass with zero regressions.
4. **Real UE5 Visual Acceptance:** All 8 `1600×900` Metal RHI Lumen renders in `Content/SourceArt/Dart/Previews/UE5_Shots/` visually inspected via `read_file` — confirming an unmistakable energetic young-warrior Field & Battle stance, clean back-sheath, natural fidget pose, crisp seamless face/neck/armor/hair shaders, and dynamic Addition poses.
