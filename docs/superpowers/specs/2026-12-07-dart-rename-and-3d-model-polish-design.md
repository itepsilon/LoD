# Ascendant — Design Spec: `Rhen → Dart` Rename & 6-Slot Lumen PBR 3D Model Polish (`SKM_Dart`)

**Date:** 2026-12-07  
**Branch:** `feat/dart-3d-model-polish` (branched from `main` at `084cd3a`)  
**Target Engine:** Unreal Engine 5.8.4 (C++20, Zero Blueprint Graphs, Zero New Plugins)

---

## 1. Purpose & Scope

Deliver two tightly coordinated upgrades for Ascendant's lead Ember hero:

1. **Full Clean `Rhen → Dart` Rename + Legacy SaveGame Compatibility:** Rename the lead Ember hero from `Rhen` to `Dart` across DataAssets (`DA_Hero_Dart`), hero IDs (`"Dart"`), Ascension cinematics (`LS_Ascend_Dart`, `EBattleAscendCameraProfile::Dart`), restricted broadblades (`Iron Broadblade`, `Sunforged Broadblade`), field hero defaults, automated tests, and documentation — while automatically migrating any existing v1–v4 SaveGame files carrying `HeroId == "Rhen"` to `"Dart"` with zero data loss.
2. **Turnaround-Accurate 6-Slot Lumen PBR `SKM_Dart` 3D Rig:** Replace Dart's flat single-color boxy humanoid mannequin with a dedicated, turnaround-accurate 21-bone skeletal mesh (`SKM_Dart`, `DA_AnimSet_Dart`) sculpted from the approved 4-view character sheet and rendered through 6 distinct Lumen PBR material slots (`CrimsonArmor`, `HairBlonde`, `HeadbandRed`, `Skin`, `DarkCloth`, `BrownLeather`) identically across both **Battle Arena** (`ABattleCombatantActor`) and **3D Field Exploration** (`AFieldHeroCharacter`), while preserving hit-flash highlights, Ascended golden emissive glow, live `weapon_r` broadblade gear tinting, and zero regressions for all other combatants (`Iselle`, `Brannoc`, and all Sanctum enemies/bosses).

---

## 2. Hard Constraints & Engineering Standards

- **`BattleCore` Purity:** `Source/BattleCore/BattleCore.Build.cs` remains strictly `"Core"`-only (`bUseUnity = false`, `bWarningsAsErrors = true`) with zero `Engine` or `UObject` dependencies.
- **Zero Blueprint Graphs & Zero New Plugins:** No `ABP_*` or `WBP_*` Blueprint assets; `Ascendant.uproject` remains unchanged.
- **Compiler, GC & Coding Standard:** `bWarningsAsErrors = true` in all modules; Epic C++ Coding Standard (`F`/`U`/`A`/`E`/`b`/`In`/`Out` prefixes, `TObjectPtr` on all `UPROPERTY` pointers, `UPROPERTY(Transient)` GC roots, zero `-Wshadow`, zero `UE_DEPRECATED`).
- **Headless Test Discipline:** `scripts/test.sh` runs `-nosound -nullrhi` with `bElevateLogWarningsToErrors = true` — zero log warnings, zero crashes, NEVER place dots (`.`) inside `Describe(...)` or `It(...)` leaf strings, bound all loops, delete test `.sav` files via RAII teardown, and isolate `UAscendantUserSettings` in-memory without calling `SaveSettings()`.
- **Deterministic Asset Seeding & Git LFS Hygiene:** `synth_battle_skeletal.py` output is byte-for-byte deterministic; `scripts/seed-content.sh` is idempotent across repeated runs; all `.uasset`/`.umap` files are tracked under Git LFS; all Slice 3B `CTF_UseComplexAsSimple` collision flags and per-map `WorldSettings->DefaultGameMode` overrides are preserved; retired `DA_Hero_Rhen.uasset` and `LS_Ascend_Rhen.uasset` are removed cleanly from Git/LFS; `Intermediate/`, `Saved/`, and `__pycache__/` stay untracked.

---

## 3. Section 1 — Full `Rhen → Dart` Rename & Seamless Legacy Save Migration

### 3.1 Assets, Identifiers & Cinematics

| Retired (`Rhen`) | New (`Dart`) | Location / Notes |
|---|---|---|
| `DA_Hero_Rhen.uasset` | `DA_Hero_Dart.uasset` | `/Game/Battle/Heroes/DA_Hero_Dart`; `CombatantId = "Dart"`, `DisplayName = "Dart"`, links `DA_AnimSet_Dart`, `bUseAuthoredMeshMaterials = true` |
| `LS_Ascend_Rhen.uasset` | `LS_Ascend_Dart.uasset` | `/Game/Cinematics/LS_Ascend_Dart` |
| `EBattleAscendCameraProfile::Rhen` | `EBattleAscendCameraProfile::Dart` | `Source/AscendantGame/Public/Cinematics/BattleSequenceSeedLibrary.h` & `.cpp` (same low-heroic close-up camera profile) |
| `DA_Gear_IronBroadblade` / `SunforgedBroadblade` | `RestrictedHeroId = "Dart"` | Descriptions updated to `"Dart's Chain Strikes."` |
| `DA_Encounter_*` & `DA_Campaign_Sanctum` | Reference `DA_Hero_Dart` | All 4 encounters (`OuterSteps`, `Colonnade`, `ShatteredDais`, `SanctumSovereign`) & campaign hero roster updated |
| `AFieldHeroCharacter` default hero path | `/Game/Battle/Heroes/DA_Hero_Dart.DA_Hero_Dart` | `Source/AscendantGame/Private/Field/FieldHeroCharacter.cpp` |

- `seed_battle_content.py` explicitly deletes `/Game/Battle/Heroes/DA_Hero_Rhen` and `/Game/Cinematics/LS_Ascend_Rhen` if present on disk so no stale asset lingers in `Content/`.

### 3.2 Automatic Legacy SaveGame Migration (`UAscendantCampaignSubsystem`)

- No `UAscendantSaveGame::CurrentSaveVersion` bump is required (SaveGame v4 remains backwards- and forwards-compatible).
- Inside the shared SaveGame-to-`FCampaignState` deserialization helper in `Source/AscendantGame/Private/Campaign/AscendantCampaignSubsystem.cpp` (used by **both** `LoadFromSlot` and `GetSlotSummary`):
  - Before `MigrateLegacyGearIfNeeded` and `FBattleProgression::SanitizeLoadedState`, inspect `HeroSpecs` of the active campaign.
  - If `HeroSpecs` contains `HeroId == TEXT("Dart")` and does **not** contain `HeroId == TEXT("Rhen")`:
    - Remap any `FAscendantSaveHeroProgress` / `FHeroProgressState` entry with `HeroId == TEXT("Rhen")` to `HeroId = TEXT("Dart")` (unless a `"Dart"` entry is already present).
- Result:
  - `GetSlotSummary` on legacy v1–v4 saves reports Dart's true saved `LeadHeroLevel` instead of falling back to Lv 1.
  - `LoadFromSlot` preserves Dart's exact level, XP, CurrentHP, CurrentMP, Chain Strike completions, equipped Chain Strike, and equipped gear (`IronBroadblade` / `SunforgedBroadblade`, Armor, Relic).
  - Synthetic unit tests with custom campaigns defining a hero literally named `"Rhen"` remain unaffected.

### 3.3 Tests & Documentation

- Update `BattleCore` tests (`BattleProgressionTests.cpp`, `BattleBossPhasesTests.cpp`, `BattleConsumablesTests.cpp`), `AscendantGame` tests (`BattleContentTests.cpp`, `BattleSequenceSeedTests.cpp`, `BattleCinematicAndArenaWorldTests.cpp`, `BattleGearAndArmoryWorldTests.cpp`, `BattleSovereignFinaleWorldTests.cpp`, `FieldWorldAndTransitionTests.cpp`, `FieldActorsTests.cpp`, `AscendantSaveV4AndGearTests.cpp`), `README.md`, and `docs/playtest/battle-prototype-checklist.md`.
- Add a dedicated legacy-save migration test in `AscendantSaveV4AndGearTests.cpp` proving that a SaveGame v4 slot saved with `HeroId = "Rhen"` (Lv 4, `SunforgedBroadblade` equipped, `TwinFang` completions persisted) reports `LeadHeroLevel == 4` via `GetSlotSummary` and loads cleanly into Dart via `LoadFromSlot`.

---

## 4. Section 2 — Turnaround-Accurate 21-Bone `SKM_Dart` Sculpt (`synth_battle_skeletal.py`)

### 4.1 Multi-Slot Skeletal Mesh Architecture

- Add `MultiSlotMeshBuilder` to `Content/Python/synth_battle_skeletal.py`, owning an ordered list of named material slots (`slot_name -> MeshBuilder`) and exporting one glTF primitive per slot (`"primitives": [{"material": slot_idx, ...}, ...]`) bound to the single 21-bone `BONE_HIERARCHY` skin.
- Coordinate convention (verified against UE 5.8 Interchange `ConversionUtilities.h`):
  - UE mesh space (cm): `+X` = character **left**, `-X` = character **right**, `+Y` = character **forward**, `+Z` = **up**.
  - Ground contact at `Z = 0.0 cm`; total crown height `~184 cm` (with top hair spikes reaching `~190 cm`).
- Add two upgraded geometry builders on `MeshBuilder` to achieve crisp silhouette fidelity (~2,000–3,000 triangles total, all outward-CCW):
  1. **`add_lofted_tube_ue(rings, sides=12, ...)` — Smooth-Normal Organic & Cloth Lofts:** Connects elliptical/contoured cross-section rings (`(center_ue, rx, ry, bone_a, bone_b, weight_b)`) with **averaged smooth vertex normals** across radial segments and rings, supporting smooth 2-bone skin blending across organic joints (`pelvis ↔ spine_01 ↔ spine_02`, bare muscular right arm `upperarm_r ↔ lowerarm_r`, trousers `thigh ↔ calf`, boot shafts `calf ↔ foot`, tapered head/neck).
  2. **`add_oriented_box_ue` & `add_spike_ue` — Crisp Hard-Edge Armor & Anime Hair:** Oriented beveled plates, shoulder lames, diamond knee facets, leather hip pouches, belt buckles, folded boot cuffs, flowing headband tails, and tapered 4-sided hair spikes with sharp flat-faceted normals so specular highlights catch cleanly under Lumen.

### 4.2 Turnaround Anatomy & Costume Specification by Bone

Every visual feature from the approved 4-view Dart character turnaround is modeled in exact UE left (`+X`) / right (`-X`) asymmetry:

| Slot # | Material Slot | Bones | Sculpted Turnaround Features |
|---|---|---|---|
| **0** | `CrimsonArmor` | `spine_01`, `spine_02`, `clavicle_l`, `upperarm_l`, `lowerarm_l`, `thigh_l/r`, `calf_l/r` | Segmented layered crimson chestplate (upper pectoral bevel + lower abdominal plate + side ribs) and angled crimson backplate; **3-tiered overlapping laminated crimson shoulder pauldron on LEFT shoulder (`+X`) ONLY**; angular **crimson forearm vambrace/gauntlet on LEFT forearm (`+X`) ONLY**; **crimson diamond-faceted knee guards** centered on both knees (`+Y` front). |
| **1** | `HairBlonde` | `head` | Multi-tiered spiky golden-blonde anime hair: crown cap, **twin sweeping front bangs** framing the forehead above/beside the brow, flaring upward & outward crown spikes, swept side-temple spikes, and layered rear spikes clearing the headband tie. |
| **2** | `HeadbandRed` | `head`, `neck_01`, `spine_02` | Crimson headband wrapped around the forehead (`Z ≈ 170–174 cm`), sculpted rear knot at the back of the head (`-Y`), and **two long tapering red cloth tails** streaming asymmetrically downward & backward behind the upper back (skinned with `head`/`spine_02` weights so they trail naturally). |
| **3** | `Skin` | `head`, `neck_01`, `upperarm_r`, `lowerarm_r`, `hand_l/r` | Smooth tapered head & jawline (`Z = 158–178 cm`), sculpted nose bridge, brow ridge, ears, and neck; **bare muscular RIGHT arm (`-X`)** featuring rounded deltoid cap (`upperarm_r`), sculpted bicep/tricep contour, elbow, and upper bare forearm (`lowerarm_r`) stopping at the leather wrist wrap; exposed fingertips on both fingerless combat gloves. |
| **4** | `DarkCloth` | `neck_01`, `spine_01`, `spine_02`, `pelvis`, `upperarm_l`, `thigh_l/r`, `calf_l/r` | High dark charcoal stand-up collar around the neck (`neck_01`), sleeveless inner charcoal tunic beneath the crimson cuirass (open armhole on bare right shoulder `-X`), **fitted dark charcoal left upper sleeve** under the left pauldron (`upperarm_l`), and pleated dark navy-charcoal tactical trousers (`pelvis`, `thigh_l/r`, `calf_l/r`) tucked cleanly into the boot cuffs. |
| **5** | `BrownLeather` | `spine_02`, `pelvis`, `lowerarm_r`, `hand_l/r`, `calf_l/r`, `foot_l/r` | Cuirass brown leather shoulder & side straps; **wrapped brown leather right forearm wrist bracer** (`lowerarm_r`); dark brown/black fingerless combat gloves (`hand_l`, `hand_r`); waist utility belt with front buckle, angled cross-strap, and **3D hip & rear leather utility pouches** (`pelvis`); leather knee-guard straps; and mid-calf **folded-cuff brown leather boots** with ankle/instep buckle straps and thick dark soles touching `Z = 0.0 cm`. |

### 4.3 Export & Animation Set (`DA_AnimSet_Dart`)

- `synth_battle_skeletal.generate_all(output_dir)` adds `"Dart"` (`SKM_Dart`, `Dart.glb`, all 19 `HUMANOID_CUES`) alongside `"Humanoid"`, `"Brute"`, `"Wisp"`, and the 3 weapon `.glb`s.
- `seed_battle_content.py` imports `Dart.glb` into `/Game/Characters/Dart/` (`SKM_Dart` + 19 `Anim_*` sequences bound directly to `SKM_Dart`'s skeleton), assigns the 6 `M_Dart_*` materials by slot index, and saves `/Game/Battle/AnimSets/DA_AnimSet_Dart`.
- `DA_Hero_Dart` links `DA_AnimSet_Dart`, `SM_Weapon_Broadblade` on `weapon_r`, `LS_Ascend_Dart`, and `bUseAuthoredMeshMaterials = true`.
- `DA_AnimSet_Humanoid` and `SKM_Humanoid` remain intact for `Iselle`, `Brannoc`, and humanoid enemies/bosses.

---

## 5. Section 3 — 6-Slot Lumen PBR Character Materials & Runtime Battle/Field Integration

### 5.1 Seeded Character PBR Materials (`/Game/Characters/Dart/Materials/`)

`seed_battle_content.py` seeds 6 reusable Lumen PBR `UMaterial` assets (`MATUSAGE_SKELETAL_MESH = True`) using a shared `seed_character_pbr_material(package_path, asset_name, base_color, metallic, roughness)` graph builder:

| Slot | Asset Name | `SurfaceBaseColor` (Linear RGB) | `Metallic` | `Roughness` |
|---|---|---|---|---|
| 0 | `M_Dart_CrimsonArmor` | `(0.62, 0.11, 0.10)` | `0.72` | `0.30` |
| 1 | `M_Dart_HairBlonde` | `(0.82, 0.63, 0.38)` | `0.05` | `0.44` |
| 2 | `M_Dart_HeadbandRed` | `(0.58, 0.10, 0.11)` | `0.00` | `0.74` |
| 3 | `M_Dart_Skin` | `(0.84, 0.62, 0.50)` | `0.00` | `0.54` |
| 4 | `M_Dart_DarkCloth` | `(0.11, 0.12, 0.16)` | `0.02` | `0.84` |
| 5 | `M_Dart_BrownLeather` | `(0.26, 0.15, 0.09)` | `0.08` | `0.56` |

- **Material Expression Graph (per `M_Dart_*` asset):**
  - `VectorParameter("BaseColor", default = SurfaceBaseColor)` → `Lerp.A`
  - `Constant3Vector(1.0, 1.0, 1.0)` → `Lerp.B`
  - `ScalarParameter("HitFlashAlpha", default = 0.0)` → `Lerp.Alpha` → `MP_BASE_COLOR`
  - `Constant(Metallic)` → `MP_METALLIC`
  - `Constant(Roughness)` → `MP_ROUGHNESS`
  - `VectorParameter("EmissiveColor", default = (0, 0, 0))` × `ScalarParameter("EmissiveStrength", default = 0.0)` → `MP_EMISSIVE_COLOR`
- Every material compiles with `0` errors (`mel.recompile_material(mat)` checked) and supports skeletal skinning cleanly (`MATUSAGE_SKELETAL_MESH`).

### 5.2 Runtime C++ Material Preservation (`BattleDefinitions`, `BattleCombatantActor`, `FieldHeroCharacter`, `FieldVisualHelpers`)

- **`FCombatantVisualSpec` (`Source/AscendantGame/Public/Data/BattleDefinitions.h`):**
  - Add `UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Visual") bool bUseAuthoredMeshMaterials = false;`.
  - Add `UFUNCTION(BlueprintCallable, Category="Visual") void SetVisualUseAuthoredMeshMaterials(bool bInUseAuthored);` on `UCombatantDefinition`.
- **`ABattleCombatantActor` (`Source/AscendantGame/Public/Arena/BattleCombatantActor.h` & `.cpp`):**
  - Store `bool bUseAuthoredMeshMaterials = false;` set from `Visual.bUseAuthoredMeshMaterials` inside `BuildVisualGeometry`.
  - When `bUseAuthoredMeshMaterials` is `true` and `ResolvedSkel != nullptr`:
    - For each `SlotIdx` in `0..NumSkelSlots-1`, create `UMaterialInstanceDynamic` from `SkeletalComp->GetMaterial(SlotIdx)` (falling back to `BaseMaterial` only if a slot is null), assign to `SkeletalComp->SetMaterial(SlotIdx, SkelMid)`, and add to `DynamicMaterials`.
  - In `RefreshMaterialParameters()`:
    - When `bUseAuthoredMeshMaterials` is `true`: do **not** overwrite `BaseColor` or `Color` on body `DynamicMaterials`; instead set `HitFlashAlpha` (`bFlashing ? 1.0f : 0.0f`), `EmissiveColor`, and `EmissiveStrength` (preserving all 6 PBR colors during idle/combat while still flashing white/crimson on hit and glowing golden while Ascended!).
    - `WeaponMaterials` on `weapon_r` ALWAYS continue applying `WeaponTint` so Slice 5A's live weapon tint swap (`Iron Broadblade` steel ↔ `Sunforged Broadblade` gold) works seamlessly on Dart's sword.
    - When `bUseAuthoredMeshMaterials` is `false`: exact existing `M_Greybox` + `BaseTint` / `SetPhaseTintOverride` behavior is unchanged.
  - Expose `bool IsUsingAuthoredMeshMaterials() const { return bUseAuthoredMeshMaterials; }` and `int32 GetBodyMaterialSlotCount() const { return DynamicMaterials.Num(); }` for headless tests.
- **`AFieldHeroCharacter` & `FieldVisualHelpers.h` (`Source/AscendantGame/Private/Field/`):**
  - Add `FieldActorHelpers::PopulateAuthoredMeshMaterialSlots(UObject* InOuter, UMeshComponent* InMeshComp, UMaterialInterface* InFallbackMaterial, TArray<TObjectPtr<UMaterialInstanceDynamic>>& OutMids)` which creates per-slot MIDs from each slot's authored `InMeshComp->GetMaterial(SlotIdx)` (falling back to `InFallbackMaterial` only if null) without overwriting `BaseColor`.
  - In `AFieldHeroCharacter::InitializeHeroVisuals()`: when `LoadedHeroDef && LoadedHeroDef->Visual.bUseAuthoredMeshMaterials`, call `PopulateAuthoredMeshMaterialSlots(...)`; otherwise preserve existing `PopulateMeshMaterialSlots(..., BodyTint, ...)`.
  - Expose `bool IsUsingAuthoredMeshMaterials() const` and `int32 GetCharacterMaterialCount() const` on `AFieldHeroCharacter` for field visual tests.

---

## 6. Verification & Acceptance Criteria

Before the feature branch is complete, fresh execution must pass ALL of the following with **0 failures** and **0 warnings**:

1. **Build & Purity:** `scripts/build.sh` exits `0` (`bWarningsAsErrors = true`); `Source/BattleCore/BattleCore.Build.cs` remains strictly `"Core"`-only (`bUseUnity = false`).
2. **Python Skeletal Tests (`PYTHONDONTWRITEBYTECODE=1 python3 -m unittest discover -s Content/Python -p "test_*.py" -v`):**
   - Verifies `Dart.glb` byte-for-byte determinism, exact 21-bone hierarchy, 19 `HUMANOID_CUES` animations, **6 non-empty material primitives** (`CrimsonArmor`, `HairBlonde`, `HeadbandRed`, `Skin`, `DarkCloth`, `BrownLeather`), outward-CCW normals, normalized skin weights, **left-vs-right asymmetry** (left `+X` arm carries `CrimsonArmor` pauldron/vambrace while right `-X` arm carries exposed `Skin` bicep/deltoid), and `Z >= 0` floor clearance.
3. **Double Headless Seeding (`scripts/seed-content.sh && scripts/seed-content.sh`):**
   - Both runs exit `0` with `SEED OK`; retired `DA_Hero_Rhen.uasset` and `LS_Ascend_Rhen.uasset` are removed; untouched unrelated `.uasset`/`.umap` files have zero timestamp churn; all new Dart `.uasset` files are tracked in Git LFS.
4. **Full UE Automation Spec Suite + `ArenaE2E` (`0` warnings, `0` failures):**
   - `Ascendant.BattleCore` (including updated Dart progression/boss/consumable tests).
   - `Ascendant.Game.Content`: verifies `DA_Hero_Dart` (`CombatantId == "Dart"`, `DisplayName == "Dart"`, `bUseAuthoredMeshMaterials == true`), `DA_AnimSet_Dart` (19 clips), `SKM_Dart` (`6` distinct `M_Dart_*` material slots), `LS_Ascend_Dart`, broadblades restricted to `"Dart"`, and `DA_Hero_Rhen` / `LS_Ascend_Rhen` no longer exist.
   - `Ascendant.Game.Campaign`: verifies legacy `"Rhen" → "Dart"` SaveGame migration on both `GetSlotSummary` and `LoadFromSlot`.
   - `Ascendant.Game.Battle.*` (`Camp`, `GearAndArmory`, `SovereignFinale`, `CinematicAndArena`): verifies Dart renders in battle with `IsUsingAuthoredMeshMaterials() == true`, `GetBodyMaterialSlotCount() == 6`, hit flash & Ascended emissive parameters updating without clobbering `BaseColor`, and `weapon_r` broadblade tint swapping cleanly.
   - `Ascendant.Game.Field`: verifies `AFieldHeroCharacter` loads `DA_Hero_Dart` / `SKM_Dart` with `6` authored PBR material slots and live broadblade weapon tinting.
   - `Ascendant.Game.Text` (`180/180`), `Audio.Planner`, `VFX.Planner`, `UI.HudViewModel`, `UI.CampModel`, `Data.SetupBuilder`, `ArenaE2E`: all PASS.
