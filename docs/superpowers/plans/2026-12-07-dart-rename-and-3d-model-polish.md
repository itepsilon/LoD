# `Rhen → Dart` Rename & 6-Slot Lumen PBR `SKM_Dart` 3D Model Polish Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Fully rename Ascendant's lead Ember hero from `Rhen` to `Dart` (assets, hero IDs, Ascension cinematic, broadblade restrictions, tests, docs, plus seamless legacy `"Rhen" → "Dart"` SaveGame migration) and replace Dart's monochrome boxy humanoid mesh with a turnaround-accurate, 21-bone, 6-slot Lumen PBR skeletal rig (`SKM_Dart`, `DA_AnimSet_Dart`) shared identically across Battle Arena and 3D Field Exploration.

**Architecture:** Extend `Content/Python/synth_battle_skeletal.py` with `MultiSlotMeshBuilder` and smooth-normal lofted anatomy + crisp hard-edge armor/hair builders to export a deterministic 6-material `Dart.glb` (`SKM_Dart` + 19 `HUMANOID_CUES` animations). Add `FCombatantVisualSpec::bUseAuthoredMeshMaterials` so `ABattleCombatantActor` and `AFieldHeroCharacter` preserve all 6 authored `M_Dart_*` PBR slots while still driving `HitFlashAlpha`, Ascended `EmissiveColor * EmissiveStrength`, and live `weapon_r` broadblade tinting; pair with `UAscendantCampaignSubsystem::MigrateLegacyHeroIdsIfNeeded` for lossless `"Rhen" → "Dart"` save loading and headless UE Python seeding in `seed_battle_content.py`.

**Tech Stack:** Unreal Engine 5.8.4, C++20 (`bWarningsAsErrors = true`, `bUseUnity = false` in `BattleCore`), Python 3 glTF 2.0 binary synthesis & UE EditorScripting (`InterchangeManager`, `MaterialEditingLibrary`), UE Automation Spec (`bElevateLogWarningsToErrors = true`), Git LFS.

## Global Constraints

- **`BattleCore` Purity:** `Source/BattleCore/BattleCore.Build.cs` remains strictly `"Core"`-only (`bUseUnity = false`, `bWarningsAsErrors = true`) with zero `Engine` or `UObject` dependencies.
- **Zero Blueprint Graphs & Zero New Plugins:** No `ABP_*` or `WBP_*` Blueprint assets; `Ascendant.uproject` remains unchanged.
- **Compiler, GC & Coding Standard:** `bWarningsAsErrors = true` in all modules; Epic C++ Coding Standard (`F`/`U`/`A`/`E`/`b`/`In`/`Out` prefixes, `TObjectPtr` on all `UPROPERTY` pointers, `UPROPERTY(Transient)` GC roots, zero `-Wshadow`, zero `UE_DEPRECATED`).
- **Headless Test Discipline:** `scripts/test.sh` runs `-nosound -nullrhi` with `bElevateLogWarningsToErrors = true` — zero log warnings, zero crashes, NEVER place dots (`.`) inside `Describe(...)` or `It(...)` leaf strings, bound all loops, delete test `.sav` files via RAII teardown, and isolate `UAscendantUserSettings` in-memory without calling `SaveSettings()`.
- **Deterministic Seeding & Git LFS Hygiene:** `synth_battle_skeletal.py` is byte-for-byte deterministic; `scripts/seed-content.sh` succeeds twice consecutively (`SEED OK`); all `.uasset`/`.umap` files are tracked in Git LFS; all Slice 3B `CTF_UseComplexAsSimple` collision flags and per-map `WorldSettings->DefaultGameMode` overrides remain intact; retired `DA_Hero_Rhen.uasset` and `LS_Ascend_Rhen.uasset` are deleted cleanly; revert timestamp-only churn on untouched binary assets; keep `Intermediate/`, `Saved/`, and `__pycache__/` untracked.

## File Structure

| File | Action | Responsibility |
|---|---|---|
| `Content/Python/synth_battle_skeletal.py` | Modify | `DART_MATERIAL_SLOTS`, `MultiSlotMeshBuilder`, `add_lofted_tube_ue`, `add_oriented_box_ue`, `add_spike_ue`, `build_dart_mesh`, multi-primitive `export_character_glb` |
| `Content/Python/test_synth_battle_skeletal.py` | Modify | Verify `Dart.glb` 6 material slots, triangle density, outward-CCW normals, skin weights, left/right arm asymmetry, hair/headband silhouette, floor clearance, and determinism |
| `Source/AscendantGame/Public/Data/BattleDefinitions.h` | Modify | `FCombatantVisualSpec::bUseAuthoredMeshMaterials`, `UCombatantDefinition::SetVisualUseAuthoredMeshMaterials` |
| `Source/AscendantGame/Private/Data/BattleDefinitions.cpp` | Modify | Implement `UCombatantDefinition::SetVisualUseAuthoredMeshMaterials` |
| `Source/AscendantGame/Public/Arena/BattleCombatantActor.h` | Modify | `bUseAuthoredMeshMaterials`, `IsUsingAuthoredMeshMaterials()`, `GetBodyMaterialSlotCount()` |
| `Source/AscendantGame/Private/Arena/BattleCombatantActor.cpp` | Modify | Preserve per-slot authored PBR materials when `bUseAuthoredMeshMaterials` is true; drive `HitFlashAlpha` & emissive without clobbering `BaseColor` |
| `Source/AscendantGame/Private/Field/FieldVisualHelpers.h` | Modify | `PopulateAuthoredMeshMaterialSlots(...)` preserving per-slot authored materials |
| `Source/AscendantGame/Public/Field/FieldHeroCharacter.h` | Modify | `bUseAuthoredMeshMaterials`, `IsUsingAuthoredMeshMaterials()`, `GetCharacterMaterialCount()` |
| `Source/AscendantGame/Private/Field/FieldHeroCharacter.cpp` | Modify | Use `PopulateAuthoredMeshMaterialSlots` when `bUseAuthoredMeshMaterials` is true (Task 2) and point default hero asset to `DA_Hero_Dart` (Task 4) |
| `Source/AscendantGame/Public/Cinematics/BattleSequenceSeedLibrary.h` | Modify | Rename `EBattleAscendCameraProfile::Rhen` → `Dart` |
| `Source/AscendantGame/Private/Cinematics/BattleSequenceSeedLibrary.cpp` | Modify | Update camera profile switch case to `EBattleAscendCameraProfile::Dart` |
| `Source/AscendantGame/Public/Campaign/AscendantCampaignSubsystem.h` | Modify | Declare `MigrateLegacyHeroIdsIfNeeded(FCampaignState& InOutState) const` |
| `Source/AscendantGame/Private/Campaign/AscendantCampaignSubsystem.cpp` | Modify | Remap legacy `"Rhen"` → `"Dart"` in `LoadFromSlot` and `GetSlotSummary` when active campaign uses `"Dart"` |
| `Source/BattleCore/Private/Tests/*.cpp` (`4` files) | Modify | Update synthetic test hero IDs/names `Rhen` → `Dart` |
| `Source/AscendantGame/Private/Tests/*.cpp` (`8` files) | Modify | Update `Rhen` → `Dart`, test authored multi-slot PBR materials, legacy `"Rhen" → "Dart"` save migration, `DA_Hero_Dart` / `SKM_Dart` 6 slots, `LS_Ascend_Dart`, and retirement of `*Rhen.uasset` |
| `Source/AscendantGame/Private/Game/FieldPlayerController.cpp` | Modify | Update comment referencing `Rhen` → `Dart` |
| `Content/Python/seed_battle_content.py` | Modify | Seed 6 `M_Dart_*` Lumen PBR materials, `SKM_Dart`, `DA_AnimSet_Dart`, `DA_Hero_Dart`, `LS_Ascend_Dart`, update broadblades/encounters/campaign, delete retired `DA_Hero_Rhen` & `LS_Ascend_Rhen` |
| `README.md`, `docs/playtest/battle-prototype-checklist.md` | Modify | Rename `Rhen` → `Dart` and document `SKM_Dart` 6-slot Lumen PBR rig & legacy save migration |
| Seeded Git LFS Assets (`+30` added, `-2` deleted, `197` total) | Create/Modify/Delete | `/Game/Characters/Dart/*` (`21`), `/Game/Characters/Dart/Materials/M_Dart_*` (`6`), `DA_AnimSet_Dart`, `DA_Hero_Dart`, `LS_Ascend_Dart`; update broadblades/encounters/campaign; delete `DA_Hero_Rhen`, `LS_Ascend_Rhen` |

---

### Task 1: Turnaround-Accurate 6-Slot `SKM_Dart` Procedural Sculpt & Python Geometry Tests

**Files:**
- Modify: `Content/Python/synth_battle_skeletal.py`
- Test: `Content/Python/test_synth_battle_skeletal.py`

**Interfaces:**
- Consumes: `BONE_HIERARCHY`, `BONE_INDEX`, `HUMANOID_CUES`, `build_humanoid_skeleton_ue`, `build_clip_tracks`, `MeshBuilder`, `GlbWriter` (`Content/Python/synth_battle_skeletal.py`).
- Produces:
  - `DART_MATERIAL_SLOTS: tuple[str, ...]` = `("Slot_0_CrimsonArmor", "Slot_1_HairBlonde", "Slot_2_HeadbandRed", "Slot_3_Skin", "Slot_4_DarkCloth", "Slot_5_BrownLeather")`
  - `MultiSlotMeshBuilder` (mapping slot names to `MeshBuilder` instances)
  - `MeshBuilder.add_lofted_tube_ue`, `MeshBuilder.add_oriented_box_ue`, `MeshBuilder.add_spike_ue`
  - `build_dart_mesh(bones: dict[str, tuple[float, float, float]]) -> MultiSlotMeshBuilder`
  - `generate_all(output_dir)` emitting `"Dart"` (`Dart.glb` with `SKM_Dart`, 6 materials, 6 primitives, 21 bones, 19 `HUMANOID_CUES`) alongside existing rigs & weapons.

- [ ] **Step 1: Write failing Python tests for `Dart.glb` in `Content/Python/test_synth_battle_skeletal.py`**

1. In `test_generates_valid_rigs_animations_and_weapons`, add `"Dart"` to `expected_keys` and `"Dart": len(synth_battle_skeletal.HUMANOID_CUES)` to `expected_anim_counts`, and loop over ALL primitives in `gltf["meshes"][0]["primitives"]` (so multi-primitive `Dart.glb` has every primitive's positions, outward-CCW normals, and normalized skin weights validated).
2. Add a dedicated `test_dart_turnaround_six_slots_and_asymmetry(self)` test in `TestSynthBattleSkeletal`:

```python
    def test_dart_turnaround_six_slots_and_asymmetry(self) -> None:
        with tempfile.TemporaryDirectory() as tmpdir:
            paths = synth_battle_skeletal.generate_all(tmpdir)
            gltf, blob = parse_glb(paths["Dart"])

            expected_slots = list(synth_battle_skeletal.DART_MATERIAL_SLOTS)
            self.assertEqual(len(expected_slots), 6)
            mat_names = [m["name"] for m in gltf["materials"]]
            self.assertEqual(mat_names, expected_slots)

            primitives = gltf["meshes"][0]["primitives"]
            self.assertEqual(len(primitives), 6)
            self.assertEqual([p["material"] for p in primitives], list(range(6)))

            total_tris = 0
            slot_positions_ue: dict[str, list[tuple[float, float, float]]] = {}
            for slot_idx, prim in enumerate(primitives):
                positions_gltf = read_accessor(gltf, blob, prim["attributes"]["POSITION"])
                indices = read_accessor(gltf, blob, prim["indices"])
                self.assertGreater(len(positions_gltf), 12, f"Slot {expected_slots[slot_idx]} too sparse")
                self.assertGreater(len(indices), 12, f"Slot {expected_slots[slot_idx]} missing triangles")
                total_tris += len(indices) // 3
                slot_positions_ue[expected_slots[slot_idx]] = [ue_convert_vec3(p) for p in positions_gltf]

            self.assertGreaterEqual(total_tris, 1800, f"Expected polished Dart mesh >= 1800 tris, got {total_tris}")

            # Ground contact floor clearance across all slots
            min_z = min(v[2] for verts in slot_positions_ue.values() for v in verts)
            self.assertGreaterEqual(min_z, -0.05)
            self.assertLessEqual(min_z, 1.0)

            # Spiky blonde hair extends above head crown; red headband tails trail behind (-Y)
            max_hair_z = max(v[2] for v in slot_positions_ue["Slot_1_HairBlonde"])
            self.assertGreater(max_hair_z, 184.0, f"Expected tall spiky hair > 184 cm, got {max_hair_z}")
            min_headband_y = min(v[1] for v in slot_positions_ue["Slot_2_HeadbandRed"])
            self.assertLess(min_headband_y, -14.0, f"Expected trailing headband tails Y < -14 cm, got {min_headband_y}")

            # Signature turnaround asymmetry:
            # Left shoulder/arm (+X > 20 cm, Z 100..160 cm) has CrimsonArmor (3-tier pauldron + vambrace)
            # Right shoulder/arm (-X < -20 cm, Z 100..155 cm) has bare muscular Skin and ZERO CrimsonArmor
            left_arm_armor = [v for v in slot_positions_ue["Slot_0_CrimsonArmor"] if v[0] > 20.0 and 95.0 <= v[2] <= 162.0]
            right_arm_armor = [v for v in slot_positions_ue["Slot_0_CrimsonArmor"] if v[0] < -20.0 and 95.0 <= v[2] <= 162.0]
            right_arm_skin = [v for v in slot_positions_ue["Slot_3_Skin"] if v[0] < -20.0 and 100.0 <= v[2] <= 155.0]
            self.assertGreater(len(left_arm_armor), 40, "Expected left arm 3-tier pauldron and vambrace in CrimsonArmor")
            self.assertEqual(len(right_arm_armor), 0, "Right arm must stay unarmored (no right pauldron/vambrace)")
            self.assertGreater(len(right_arm_skin), 40, "Expected bare muscular right arm in Skin slot")
```

- [ ] **Step 2: Run Python tests to confirm RED failure**

Run: `PYTHONDONTWRITEBYTECODE=1 python3 -m unittest discover -s Content/Python -p "test_*.py" -v`
Expected: FAIL (`DART_MATERIAL_SLOTS` / `"Dart"` key missing).

- [ ] **Step 3: Implement `MultiSlotMeshBuilder`, smooth loft / oriented armor / spike builders, and `build_dart_mesh` in `Content/Python/synth_battle_skeletal.py`**

1. Add `DART_MATERIAL_SLOTS` and glTF preview PBR defaults right after `IMPACT_NORMALIZED_TIMES`:
```python
DART_MATERIAL_SLOTS: tuple[str, ...] = (
    "Slot_0_CrimsonArmor",
    "Slot_1_HairBlonde",
    "Slot_2_HeadbandRed",
    "Slot_3_Skin",
    "Slot_4_DarkCloth",
    "Slot_5_BrownLeather",
)

DART_GLTF_MATERIALS: list[dict] = [
    {"name": "Slot_0_CrimsonArmor", "pbrMetallicRoughness": {"baseColorFactor": [0.62, 0.11, 0.10, 1.0], "metallicFactor": 0.72, "roughnessFactor": 0.30}},
    {"name": "Slot_1_HairBlonde",   "pbrMetallicRoughness": {"baseColorFactor": [0.82, 0.63, 0.38, 1.0], "metallicFactor": 0.05, "roughnessFactor": 0.44}},
    {"name": "Slot_2_HeadbandRed",  "pbrMetallicRoughness": {"baseColorFactor": [0.58, 0.10, 0.11, 1.0], "metallicFactor": 0.00, "roughnessFactor": 0.74}},
    {"name": "Slot_3_Skin",         "pbrMetallicRoughness": {"baseColorFactor": [0.84, 0.62, 0.50, 1.0], "metallicFactor": 0.00, "roughnessFactor": 0.54}},
    {"name": "Slot_4_DarkCloth",    "pbrMetallicRoughness": {"baseColorFactor": [0.11, 0.12, 0.16, 1.0], "metallicFactor": 0.02, "roughnessFactor": 0.84}},
    {"name": "Slot_5_BrownLeather", "pbrMetallicRoughness": {"baseColorFactor": [0.26, 0.15, 0.09, 1.0], "metallicFactor": 0.08, "roughnessFactor": 0.56}},
]
```

2. Add 3 precision geometry methods on `MeshBuilder`:
   - `add_lofted_tube_ue(self, rings: list[tuple[tuple[float, float, float], float, float, int, int, float]], sides: int = 12, cap_bottom: bool = False, cap_top: bool = False) -> None`:
     - Builds elliptical rings around each ring's tangent frame (aligned along ring-to-ring axis, falling back to `+Z` for vertical rings, with `+X`/`+Y` local axes so elliptical `rx`/`ry` widths stay aligned to character left/right and front/back!).
     - Computes smooth outward per-vertex normals by averaging adjacent face normals (ensuring every triangle's geometric cross-product dot-product with `normals[v0]` is strictly `> 0.0` so outward-CCW tests pass 100%).
     - Assigns `(bone_a, bone_b, 0, 0)` and `(1 - w_b, w_b, 0, 0)` skin weights per ring for smooth joint bending across spine, shoulder, elbow, thigh/calf, and ankle.
   - `add_oriented_box_ue(self, center_ue, axis_x_ue, axis_y_ue, axis_z_ue, hx, hy, hz, bone_idx, secondary_bone=0, secondary_weight=0.0) -> None`:
     - Orthonormalizes `(axis_x_ue, axis_y_ue, axis_z_ue)` and emits a 6-face outward-CCW oriented box for beveled cuirass plates, 3-tier angled pauldron lames, left vambrace shields, diamond knee guards, belt buckle, angled cross-strap, 3D hip/rear utility pouches, boot straps, and ribbon headband segments.
   - `add_spike_ue(self, base_center_ue, tip_ue, base_rx, base_ry, up_hint_ue, bone_idx, secondary_bone=0, secondary_weight=0.0) -> None`:
     - Builds a 4-sided diamond pyramid from `base_center_ue` to `tip_ue` with a closed base and crisp outward-CCW triangular faces for Dart's layered spiky golden-blonde anime hair tufts, twin bangs, and tapered headband tail tips.

3. Add `MultiSlotMeshBuilder`:
```python
class MultiSlotMeshBuilder:
    """Manages ordered material slots, each backed by a skinned MeshBuilder."""

    def __init__(self, slot_names: tuple[str, ...], materials: list[dict], skinned: bool = True) -> None:
        self.slot_names = slot_names
        self.materials = materials
        self.builders: dict[str, MeshBuilder] = {name: MeshBuilder(skinned=skinned) for name in slot_names}

    def slot(self, name: str) -> MeshBuilder:
        return self.builders[name]
```

4. Implement `build_dart_mesh(bones: dict[str, tuple[float, float, float]]) -> MultiSlotMeshBuilder`:
   - Uses `build_humanoid_skeleton_ue()` bone coordinates (`root` Z=0, `pelvis` Z=96, `spine_01` Z=112, `spine_02` Z=134, `neck_01` Z=152, `head` Z=162, `clavicle_l/r` `(±12,0,146)`, `upperarm_l/r` `(±24,0,144)`, `lowerarm_l/r` `(±28,4,114)`, `hand_l/r` `(±28,10,88)`, `thigh_l/r` `(±11,0,92)`, `calf_l/r` `(±12,2,48)`, `foot_l/r` `(±12,4,8)`).
   - Sculpts every turnaround element cleanly across the 6 slots:
     - **Head, Face, Collar, Headband & Spiky Blonde Hair:**
       - `Skin`: 12-sided sculpted neck (`Z = 148..160`), smooth contoured cranium/jaw/chin loft (`Z = 157..179`, narrow chin tapering into cheekbones and brow), sculpted nose bridge (`+Y`), subtle brow ridge, and left/right ears (`±9.0`).
       - `DarkCloth`: high stand-up charcoal turtleneck collar (`Z = 147..158`, `rx=7.4, ry=7.2`).
       - `HeadbandRed`: snug crimson forehead band loft (`Z = 170..174.5`, `rx=9.4, ry=10.5`, `head`), rear tie knot (`(0, -10.5, 171.5)`), and **two asymmetric flowing red cloth tails** built from chained oriented ribbon segments + tapered spike tips sweeping backward and downward to `Y ≈ -22..-26 cm, Z ≈ 134..148 cm` (blending `head` → `spine_02` weights).
       - `HairBlonde`: fitted crown cap loft (`Z = 173..181`) plus ~22 layered anime spikes (`add_spike_ue`): twin front sweeping bangs framing left/right forehead, tall upward-flaring crown spikes reaching `Z = 189..192 cm`, swept side-temple spikes flaring `±16 cm`, and layered rear spikes fanning above the headband knot.
     - **Torso — Sleeveless Charcoal Tunic & Segmented Crimson Plate Cuirass:**
       - `DarkCloth`: 12-sided athletic torso loft (`Z = 94..150`, tapering waist `rx=13.5` to broad chest `rx=19.0`) with sleeveless right armhole (`-X`) and fitted dark charcoal **left upper sleeve** (`+X`, `upperarm_l` to elbow `lowerarm_l`).
       - `CrimsonArmor`: layered front chestplate (upper pectoral plate with angled central ridge + lower abdominal plate + side rib plates) and sculpted crimson backplate (`spine_01`/`spine_02`, sitting proud of the charcoal tunic by `~1.8–2.5 cm`).
       - `BrownLeather`: dual shoulder-harness leather straps over the clavicles (`±11 cm`) and side cuirass buckle straps connecting front & back plates.
     - **Asymmetric Left Arm (`+X`, Armored) vs Bare Muscular Right Arm (`-X`, Unarmored):**
       - **Left Arm (`+X`):**
         - `CrimsonArmor`: **3-tiered overlapping laminated shoulder pauldron** (upper dome plate on `clavicle_l`, mid flared plate & lower overlapping lame on `upperarm_l`, all strictly at `X > 20 cm`), plus an angular **sculpted crimson forearm vambrace** wrapping `lowerarm_l` with raised elbow cop and wrist flange.
         - `BrownLeather` & `Skin`: dark fingerless combat glove (`hand_l`) + exposed thumb/fingers (`Skin`).
       - **Right Arm (`-X`):**
         - `Skin`: **smooth 12-sided anatomical muscular arm loft** (`upperarm_r` → `lowerarm_r`) with rounded deltoid cap (`r=7.6`), bicep/tricep swell (`r=6.8`), tapered elbow (`r=5.4`), and upper bare forearm (`r=5.6` down to `Z = 104 cm`). ZERO `CrimsonArmor` on `X < -20 cm`!
         - `BrownLeather`: **wrapped brown leather forearm wrist bracer** (`Z = 90..105 cm`, overlapping leather bands on `lowerarm_r`) + fingerless combat glove (`hand_r`) + exposed fingers (`Skin`) gripping `weapon_r`.
     - **Belt, Hip Pouches, Navy-Charcoal Trousers, Diamond Knee Guards & Strapped Leather Boots:**
       - `BrownLeather` (`pelvis`): thick waist utility belt (`Z = 94..100 cm`), front rectangular buckle, angled diagonal hip belt strap, **2 large rectangular hip utility pouches** (`±16 cm`, `+Y` front-side) + **2 rear waist pouches** (`-Y` back).
       - `DarkCloth`: 12-sided pleated trouser legs (`pelvis` → `thigh_l/r` → `calf_l/r`, stopping cleanly inside the folded boot cuffs at `Z = 34 cm`), with subtle upper-thigh cargo pockets.
       - `CrimsonArmor` + `BrownLeather` (knees): **diamond-faceted crimson knee guards** (`add_oriented_box_ue` rotated 45° + protruding center diamond ridge at `Y = +8.5 cm, Z = 48 cm`) held by horizontal brown leather knee straps around `calf_l/r`.
       - `BrownLeather` (boots): 12-sided **folded-cuff mid-calf leather boot shafts** (`Z = 10..36 cm` with flared folded leather top collar at `Z = 32..37 cm`), ankle and instep leather buckle straps, sculpted toe vamp (`foot_l/r`), and thick flat boot soles touching **`Z = 0.0 cm`**!

5. Update `export_character_glb` to handle `MeshBuilder | MultiSlotMeshBuilder`:
   - When given `MultiSlotMeshBuilder`: pack one primitive per slot (`material: idx`) via `_pack_mesh_primitive(writer, builder, material_index=idx)` and write `gltf_doc["materials"] = mesh_builder.materials`.
   - When given `MeshBuilder`: preserve existing single-primitive behavior for `Humanoid`, `Brute`, `Wisp`.
6. Register `("Dart", "SKM_Dart", build_humanoid_skeleton_ue, build_dart_mesh, HUMANOID_CUES)` in `generate_all(output_dir)`.

- [ ] **Step 4: Run Python unit tests to confirm GREEN**

Run: `PYTHONDONTWRITEBYTECODE=1 python3 -m unittest discover -s Content/Python -p "test_*.py" -v`
Expected: ALL tests PASS (6/6 OK), including `test_dart_turnaround_six_slots_and_asymmetry` and `test_generate_all_is_deterministic_byte_for_byte`.

- [ ] **Step 5: Commit Task 1**

```bash
git add Content/Python/synth_battle_skeletal.py Content/Python/test_synth_battle_skeletal.py
git commit -m "feat(rig): sculpt turnaround-accurate 6-slot SKM_Dart glTF mesh and geometry tests"
```

---

### Task 2: Runtime Multi-Slot Authored PBR Material Preservation (`BattleDefinitions`, `BattleCombatantActor`, `FieldVisualHelpers`, `FieldHeroCharacter`)

**Files:**
- Modify: `Source/AscendantGame/Public/Data/BattleDefinitions.h`
- Modify: `Source/AscendantGame/Private/Data/BattleDefinitions.cpp`
- Modify: `Source/AscendantGame/Public/Arena/BattleCombatantActor.h`
- Modify: `Source/AscendantGame/Private/Arena/BattleCombatantActor.cpp`
- Modify: `Source/AscendantGame/Private/Field/FieldVisualHelpers.h`
- Modify: `Source/AscendantGame/Public/Field/FieldHeroCharacter.h`
- Modify: `Source/AscendantGame/Private/Field/FieldHeroCharacter.cpp`
- Test: `Source/AscendantGame/Private/Tests/BattleCinematicAndArenaWorldTests.cpp`

**Interfaces:**
- Consumes: Existing `FCombatantVisualSpec`, `ABattleCombatantActor`, `AFieldHeroCharacter`, `FieldActorHelpers`.
- Produces:
  - `FCombatantVisualSpec::bUseAuthoredMeshMaterials` (`bool = false`)
  - `UCombatantDefinition::SetVisualUseAuthoredMeshMaterials(bool bInUseAuthored)` (`UFUNCTION(BlueprintCallable)`)
  - `ABattleCombatantActor::IsUsingAuthoredMeshMaterials() const`, `GetBodyMaterialSlotCount() const`
  - `FieldActorHelpers::PopulateAuthoredMeshMaterialSlots(...)`
  - `AFieldHeroCharacter::IsUsingAuthoredMeshMaterials() const`, `GetCharacterMaterialCount() const`

- [ ] **Step 1: Write failing test for authored multi-slot PBR material preservation in `BattleCinematicAndArenaWorldTests.cpp`**

Append a new `It(TEXT("preserves authored mesh material slots during hit flash and ascension when bUseAuthoredMeshMaterials is true"), ...)` test in `Source/AscendantGame/Private/Tests/BattleCinematicAndArenaWorldTests.cpp`:
- Creates a transient `UCombatantDefinition`, calls `SetVisualUseAuthoredMeshMaterials(true)`, and asserts `Visual.bUseAuthoredMeshMaterials == true`.
- Spawns a transient `ABattleCombatantActor` with `Visual.bUseAuthoredMeshMaterials = true` and `SKM_Humanoid` (plus a second non-authored actor with `bUseAuthoredMeshMaterials = false`), verifying:
  - Authored actor reports `IsUsingAuthoredMeshMaterials() == true` and `GetBodyMaterialSlotCount() >= 1`, and preserves the slot's authored `BaseColor` without overwriting it to `Visual.Tint`, while `PlayHitReaction(false)` sets `HitFlashAlpha` (if parameter exists) and `SetAscended(true)` sets `EmissiveStrength > 0.0f`.
  - Non-authored actor reports `IsUsingAuthoredMeshMaterials() == false` and sets `BaseColor` to `Visual.Tint` as before.

- [ ] **Step 2: Run build to confirm RED failure**

Run: `scripts/build.sh`
Expected: FAIL (`bUseAuthoredMeshMaterials`, `SetVisualUseAuthoredMeshMaterials`, `IsUsingAuthoredMeshMaterials`, `GetBodyMaterialSlotCount` undefined).

- [ ] **Step 3: Implement authored multi-slot PBR preservation across Battle and Field**

1. In `Source/AscendantGame/Public/Data/BattleDefinitions.h` & `Private/Data/BattleDefinitions.cpp`:
   - In `FCombatantVisualSpec`:
```cpp
	/** When true, runtime actors create per-slot MIDs from each skeletal mesh slot's authored material instead of tinting with M_Greybox. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Visual")
	bool bUseAuthoredMeshMaterials = false;
```
   - On `UCombatantDefinition`:
```cpp
	UFUNCTION(BlueprintCallable, Category="Visual")
	void SetVisualUseAuthoredMeshMaterials(bool bInUseAuthored);
```
     Implemented as `Visual.bUseAuthoredMeshMaterials = bInUseAuthored;`.

2. In `Source/AscendantGame/Public/Arena/BattleCombatantActor.h` & `Private/Arena/BattleCombatantActor.cpp`:
   - Add `bool IsUsingAuthoredMeshMaterials() const { return bUseAuthoredMeshMaterials; }`, `int32 GetBodyMaterialSlotCount() const { return DynamicMaterials.Num(); }`, and private `bool bUseAuthoredMeshMaterials = false;`.
   - In `BuildVisualGeometry`:
     - Set `bUseAuthoredMeshMaterials = Visual.bUseAuthoredMeshMaterials;`.
     - Inside `if (ResolvedSkel != nullptr)`:
```cpp
		const int32 NumSkelSlots = FMath::Max(1, SkeletalComp->GetNumMaterials());
		for (int32 SlotIdx = 0; SlotIdx < NumSkelSlots; ++SlotIdx)
		{
			UMaterialInterface* SourceMat = bUseAuthoredMeshMaterials
				? SkeletalComp->GetMaterial(SlotIdx)
				: BaseMaterial;
			if (!SourceMat)
			{
				SourceMat = BaseMaterial;
			}
			if (SourceMat)
			{
				if (UMaterialInstanceDynamic* SkelMid = UMaterialInstanceDynamic::Create(SourceMat, this))
				{
					SkeletalComp->SetMaterial(SlotIdx, SkelMid);
					DynamicMaterials.Add(SkelMid);
				}
			}
		}
```
   - In `RefreshMaterialParameters()`:
```cpp
	for (UMaterialInstanceDynamic* Mid : DynamicMaterials)
	{
		if (Mid)
		{
			if (bUseAuthoredMeshMaterials)
			{
				Mid->SetScalarParameterValue(TEXT("HitFlashAlpha"), bFlashing ? 1.0f : 0.0f);
			}
			else
			{
				Mid->SetVectorParameterValue(TEXT("BaseColor"), DisplayColor);
				Mid->SetVectorParameterValue(TEXT("Color"), DisplayColor);
			}
			Mid->SetVectorParameterValue(TEXT("EmissiveColor"), EmissiveColor);
			Mid->SetScalarParameterValue(TEXT("EmissiveStrength"), EmissiveStrength);
		}
	}
```
   - In `SetPhaseTintOverride`: set `bUseAuthoredMeshMaterials = false;` before calling `RefreshMaterialParameters()` so boss phase tint overrides always take effect cleanly.

3. In `Source/AscendantGame/Private/Field/FieldVisualHelpers.h`:
   - Add:
```cpp
	inline void PopulateAuthoredMeshMaterialSlots(
		UObject* InOuter,
		UMeshComponent* InMeshComp,
		UMaterialInterface* InFallbackMaterial,
		TArray<TObjectPtr<UMaterialInstanceDynamic>>& OutMids)
	{
		if (!InMeshComp)
		{
			return;
		}
		const int32 NumSlots = FMath::Max(1, InMeshComp->GetNumMaterials());
		for (int32 SlotIdx = 0; SlotIdx < NumSlots; ++SlotIdx)
		{
			UMaterialInterface* SourceMat = InMeshComp->GetMaterial(SlotIdx);
			if (!SourceMat)
			{
				SourceMat = InFallbackMaterial;
			}
			if (UMaterialInstanceDynamic* Mid = CreateAndAssignMid(InOuter, InMeshComp, SlotIdx, SourceMat))
			{
				Mid->SetScalarParameterValue(TEXT("HitFlashAlpha"), 0.0f);
				Mid->SetVectorParameterValue(TEXT("EmissiveColor"), FLinearColor::Black);
				Mid->SetScalarParameterValue(TEXT("EmissiveStrength"), 0.0f);
				OutMids.Add(Mid);
			}
		}
	}
```

4. In `Source/AscendantGame/Public/Field/FieldHeroCharacter.h` & `Private/Field/FieldHeroCharacter.cpp`:
   - Add `bool IsUsingAuthoredMeshMaterials() const { return bUseAuthoredMeshMaterials; }`, `int32 GetCharacterMaterialCount() const { return CharacterMaterials.Num(); }`, and private `bool bUseAuthoredMeshMaterials = false;`.
   - In `InitializeHeroVisuals()`:
```cpp
		bUseAuthoredMeshMaterials = (LoadedHeroDef != nullptr && LoadedHeroDef->Visual.bUseAuthoredMeshMaterials);
		if (bUseAuthoredMeshMaterials)
		{
			FieldActorHelpers::PopulateAuthoredMeshMaterialSlots(this, MeshComp, BaseMat, CharacterMaterials);
		}
		else
		{
			FieldActorHelpers::PopulateMeshMaterialSlots(this, MeshComp, BaseMat, BodyTint, CharacterMaterials);
		}
```

- [ ] **Step 4: Build and run Battle & Field tests**

Run:
```bash
scripts/build.sh && \
scripts/test.sh Ascendant.Game.Battle.CinematicAndArena && \
scripts/test.sh Ascendant.Game.Battle.SovereignFinale && \
scripts/test.sh Ascendant.Game.Field
```
Expected: `0` warnings; all 3 suites PASS.

- [ ] **Step 5: Commit Task 2**

```bash
git add Source/AscendantGame/Public/Data/BattleDefinitions.h \
        Source/AscendantGame/Private/Data/BattleDefinitions.cpp \
        Source/AscendantGame/Public/Arena/BattleCombatantActor.h \
        Source/AscendantGame/Private/Arena/BattleCombatantActor.cpp \
        Source/AscendantGame/Private/Field/FieldVisualHelpers.h \
        Source/AscendantGame/Public/Field/FieldHeroCharacter.h \
        Source/AscendantGame/Private/Field/FieldHeroCharacter.cpp \
        Source/AscendantGame/Private/Tests/BattleCinematicAndArenaWorldTests.cpp
git commit -m "feat(rendering): preserve multi-slot authored PBR materials on battle and field characters"
```

---

### Task 3: `EBattleAscendCameraProfile::Dart`, Legacy `"Rhen" → "Dart"` SaveGame Migration & Non-Asset Test Renames

**Files:**
- Modify: `Source/AscendantGame/Public/Cinematics/BattleSequenceSeedLibrary.h`
- Modify: `Source/AscendantGame/Private/Cinematics/BattleSequenceSeedLibrary.cpp`
- Modify: `Source/AscendantGame/Public/Campaign/AscendantCampaignSubsystem.h`
- Modify: `Source/AscendantGame/Private/Campaign/AscendantCampaignSubsystem.cpp`
- Modify: `Source/AscendantGame/Private/Game/FieldPlayerController.cpp`
- Modify: `Source/BattleCore/Private/Tests/BattleProgressionTests.cpp`
- Modify: `Source/BattleCore/Private/Tests/BattleBossPhasesTests.cpp`
- Modify: `Source/BattleCore/Private/Tests/BattleConsumablesTests.cpp`
- Modify: `Source/BattleCore/Private/Tests/BattleElementsAndMagicTests.cpp`
- Modify: `Source/AscendantGame/Private/Tests/BattleSequenceSeedTests.cpp`
- Modify: `Source/AscendantGame/Private/Tests/BattleCinematicAndArenaWorldTests.cpp`
- Modify: `Source/AscendantGame/Private/Tests/BattleCampAndCampaignLoopTests.cpp`
- Modify: `Source/AscendantGame/Private/Tests/BattleElementalMagicWorldTests.cpp`
- Modify: `Source/AscendantGame/Private/Tests/BattleGearAndArmoryWorldTests.cpp`
- Modify: `Source/AscendantGame/Private/Tests/BattleSovereignFinaleWorldTests.cpp`
- Modify: `Source/AscendantGame/Private/Tests/AscendantSaveV4AndGearTests.cpp`

**Interfaces:**
- Consumes: `UAscendantCampaignSubsystem`, `UAscendantSaveGame`, `FBattleProgression::SanitizeLoadedState`.
- Produces:
  - `EBattleAscendCameraProfile::Dart` (replaces `Rhen`)
  - `UAscendantCampaignSubsystem::MigrateLegacyHeroIdsIfNeeded(FCampaignState& InOutState) const`

- [ ] **Step 1: Add failing legacy `"Rhen" → "Dart"` SaveGame migration test in `AscendantSaveV4AndGearTests.cpp`**

Add an `It(TEXT("migrates legacy Rhen hero save entries to Dart in GetSlotSummary and LoadFromSlot"), ...)` test in `Source/AscendantGame/Private/Tests/AscendantSaveV4AndGearTests.cpp`:
- Builds a Dart campaign (`HeroId = "Dart"`, with `SunforgedBroadblade` restricted to `"Dart"`).
- Writes a `UAscendantSaveGame` (v4) directly to slot 0 via `UGameplayStatics::SaveGameToSlot` containing a party entry with `HeroId = TEXT("Rhen")`, `Level = 4`, `XP = 150`, `CurrentHP = 390`, `CurrentMP = 55`, `EquippedChainId = TEXT("TwinFang")`, `ChainCompletions["TwinFang"] = 12`, and `EquippedGear.WeaponId = TEXT("SunforgedBroadblade")` (plus `"SunforgedBroadblade"` in `Armory`).
- Asserts `Sub->GetSlotSummary(0).bOccupied == true` and `Sub->GetSlotSummary(0).LeadHeroLevel == 4`.
- Calls `Sub->LoadFromSlot(0)` and asserts `Party[0].HeroId == TEXT("Dart")`, `Level == 4`, `XP == 150`, `EquippedChainId == TEXT("TwinFang")`, `ChainCompletions[TEXT("TwinFang")] == 12`, and `EquippedGear.WeaponId == TEXT("SunforgedBroadblade")`.
- Cleans up the test slot via `FScopedSaveV4SlotCleanup`.

- [ ] **Step 2: Run build & `Ascendant.Game.Campaign` to confirm RED failure**

Run: `scripts/build.sh && scripts/test.sh Ascendant.Game.Campaign`
Expected: FAIL (`LeadHeroLevel` drops to `1` and Dart resets to starter state before legacy migration exists).

- [ ] **Step 3: Implement `EBattleAscendCameraProfile::Dart`, `MigrateLegacyHeroIdsIfNeeded`, and rename non-asset tests**

1. In `Source/AscendantGame/Public/Cinematics/BattleSequenceSeedLibrary.h` & `Private/Cinematics/BattleSequenceSeedLibrary.cpp`:
   - Rename `EBattleAscendCameraProfile::Rhen` → `EBattleAscendCameraProfile::Dart` (preserving the exact camera profile coordinates and shot timing).
2. In `Source/AscendantGame/Public/Campaign/AscendantCampaignSubsystem.h` & `Private/Campaign/AscendantCampaignSubsystem.cpp`:
   - Declare private `void MigrateLegacyHeroIdsIfNeeded(FCampaignState& InOutState) const;`.
   - Implement:
```cpp
void UAscendantCampaignSubsystem::MigrateLegacyHeroIdsIfNeeded(FCampaignState& InOutState) const
{
	const bool bCampaignHasDart = HeroSpecs.ContainsByPredicate(
		[](const FHeroCampaignSpec& Spec) { return Spec.HeroId == TEXT("Dart"); });
	const bool bCampaignHasRhen = HeroSpecs.ContainsByPredicate(
		[](const FHeroCampaignSpec& Spec) { return Spec.HeroId == TEXT("Rhen"); });
	if (!bCampaignHasDart || bCampaignHasRhen)
	{
		return;
	}

	const bool bAlreadyHasDartEntry = InOutState.Party.ContainsByPredicate(
		[](const FHeroProgressState& Entry) { return Entry.HeroId == TEXT("Dart"); });
	if (bAlreadyHasDartEntry)
	{
		return;
	}

	for (FHeroProgressState& Entry : InOutState.Party)
	{
		if (Entry.HeroId == TEXT("Rhen"))
		{
			Entry.HeroId = TEXT("Dart");
			break;
		}
	}
}
```
   - Call `MigrateLegacyHeroIdsIfNeeded(CandidateState);` in **both** `LoadFromSlot` (right after `ConvertSaveGameToState(*Loaded)` and before `MigrateLegacyGearIfNeeded`) and `GetSlotSummary` (inside `if (ActiveCampaignDef)`, right before `MigrateLegacyGearIfNeeded`).
3. Rename all synthetic `Rhen` hero IDs, display names, variable names, and camera profile enums to `Dart` across the 11 non-asset test files and the comment in `FieldPlayerController.cpp` (keeping the intentional legacy `"Rhen"` fixture inside the new migration test in `AscendantSaveV4AndGearTests.cpp`, and leaving `BattleContentTests.cpp` & `FieldHeroCharacter.cpp`'s `DA_Hero_Rhen` disk-asset path for Task 4!).

- [ ] **Step 4: Build and run `BattleCore`, `Campaign`, `SequenceSeed`, and Battle world tests**

Run:
```bash
scripts/build.sh && \
scripts/test.sh Ascendant.BattleCore && \
scripts/test.sh Ascendant.Game.Campaign && \
scripts/test.sh Ascendant.Game.Cinematics && \
scripts/test.sh Ascendant.Game.Battle.CinematicAndArena && \
scripts/test.sh Ascendant.Game.Battle.Camp && \
scripts/test.sh Ascendant.Game.Battle.GearAndArmory && \
scripts/test.sh Ascendant.Game.Battle.SovereignFinale
```
Expected: `0` warnings; all suites PASS.

- [ ] **Step 5: Commit Task 3**

```bash
git add Source/AscendantGame/Public/Cinematics/BattleSequenceSeedLibrary.h \
        Source/AscendantGame/Private/Cinematics/BattleSequenceSeedLibrary.cpp \
        Source/AscendantGame/Public/Campaign/AscendantCampaignSubsystem.h \
        Source/AscendantGame/Private/Campaign/AscendantCampaignSubsystem.cpp \
        Source/AscendantGame/Private/Game/FieldPlayerController.cpp \
        Source/BattleCore/Private/Tests/BattleProgressionTests.cpp \
        Source/BattleCore/Private/Tests/BattleBossPhasesTests.cpp \
        Source/BattleCore/Private/Tests/BattleConsumablesTests.cpp \
        Source/BattleCore/Private/Tests/BattleElementsAndMagicTests.cpp \
        Source/AscendantGame/Private/Tests/BattleSequenceSeedTests.cpp \
        Source/AscendantGame/Private/Tests/BattleCinematicAndArenaWorldTests.cpp \
        Source/AscendantGame/Private/Tests/BattleCampAndCampaignLoopTests.cpp \
        Source/AscendantGame/Private/Tests/BattleElementalMagicWorldTests.cpp \
        Source/AscendantGame/Private/Tests/BattleGearAndArmoryWorldTests.cpp \
        Source/AscendantGame/Private/Tests/BattleSovereignFinaleWorldTests.cpp \
        Source/AscendantGame/Private/Tests/AscendantSaveV4AndGearTests.cpp
git commit -m "feat(campaign): rename Rhen to Dart in C++ and add legacy Rhen-to-Dart SaveGame migration"
```

---

### Task 4: Seed 6 `M_Dart_*` Lumen PBR Materials, `SKM_Dart`, `DA_AnimSet_Dart`, `DA_Hero_Dart` & `LS_Ascend_Dart`, Retire `*Rhen.uasset`, Update Field/Content Tests & Docs

**Files:**
- Modify: `Content/Python/seed_battle_content.py`
- Modify: `Source/AscendantGame/Public/Field/FieldHeroCharacter.h`
- Modify: `Source/AscendantGame/Private/Field/FieldHeroCharacter.cpp`
- Modify: `Source/AscendantGame/Private/Tests/BattleContentTests.cpp`
- Modify: `Source/AscendantGame/Private/Tests/FieldActorsTests.cpp`
- Modify: `README.md`
- Modify: `docs/playtest/battle-prototype-checklist.md`
- Create/Modify/Delete (Seeded Git LFS Assets):
  - Create: `Content/Characters/Dart/Materials/M_Dart_{CrimsonArmor,HairBlonde,HeadbandRed,Skin,DarkCloth,BrownLeather}.uasset` (`6`)
  - Create: `Content/Characters/Dart/{SKM_Dart,SKM_Dart_Skeleton,Anim_*}.uasset` (`21`)
  - Create: `Content/Battle/AnimSets/DA_AnimSet_Dart.uasset` (`1`)
  - Create: `Content/Battle/Heroes/DA_Hero_Dart.uasset` (`1`)
  - Create: `Content/Cinematics/LS_Ascend_Dart.uasset` (`1`)
  - Modify: `Content/Battle/Gear/DA_Gear_IronBroadblade.uasset`, `Content/Battle/Gear/DA_Gear_SunforgedBroadblade.uasset`, `Content/Battle/Encounters/DA_Encounter_*.uasset` (`4`), `Content/Battle/Campaign/DA_Campaign_Sanctum.uasset`
  - Delete: `Content/Battle/Heroes/DA_Hero_Rhen.uasset`, `Content/Cinematics/LS_Ascend_Rhen.uasset`

**Interfaces:**
- Consumes: `synth_battle_skeletal.DART_MATERIAL_SLOTS` & `"Dart"` `.glb` (Task 1), `UCombatantDefinition::SetVisualUseAuthoredMeshMaterials` & `AFieldHeroCharacter::IsUsingAuthoredMeshMaterials`/`GetCharacterMaterialCount` (Task 2), `EBattleAscendCameraProfile::Dart` & `MigrateLegacyHeroIdsIfNeeded` (Task 3).
- Produces: Complete persisted Dart LFS assets (`197` total Git LFS files), updated Field & Content tests, and updated `README.md` & `battle-prototype-checklist.md`.

- [ ] **Step 1: Update `BattleContentTests.cpp` and `FieldActorsTests.cpp` for `DA_Hero_Dart`, `SKM_Dart` 6-slot PBR materials, `LS_Ascend_Dart`, and retirement of `*Rhen.uasset` (RED)**

1. In `Source/AscendantGame/Private/Tests/BattleContentTests.cpp`:
   - Replace `/Game/Cinematics/LS_Ascend_Rhen.LS_Ascend_Rhen` with `/Game/Cinematics/LS_Ascend_Dart.LS_Ascend_Dart`, and all `"Rhen"` hero ID / display-name / gear-restriction assertions with `"Dart"`.
   - Assert `DA_Hero_Dart` exists with `CombatantId == "Dart"`, `DisplayName == "Dart"`, `Visual.bUseAuthoredMeshMaterials == true`, links `DA_AnimSet_Dart` (resolving `SKM_Dart` with `19` clips and `6` distinct `M_Dart_*` materials: `M_Dart_CrimsonArmor`, `M_Dart_HairBlonde`, `M_Dart_HeadbandRed`, `M_Dart_Skin`, `M_Dart_DarkCloth`, `M_Dart_BrownLeather`), and links `LS_Ascend_Dart`.
   - Assert retired assets `/Game/Battle/Heroes/DA_Hero_Rhen.DA_Hero_Rhen` and `/Game/Cinematics/LS_Ascend_Rhen.LS_Ascend_Rhen` return `nullptr` (confirming clean retirement).
2. In `Source/AscendantGame/Private/Tests/FieldActorsTests.cpp`:
   - Assert `AFieldHeroCharacter` resolves `SKM_Dart` (`GetResolvedSkeletalMesh()->GetName() == TEXT("SKM_Dart")`), `IsUsingAuthoredMeshMaterials() == true`, and `GetCharacterMaterialCount() == 6`.

- [ ] **Step 2: Run build & `Ascendant.Game.Content` to confirm RED failure (Dart assets not seeded yet)**

Run: `scripts/build.sh && scripts/test.sh Ascendant.Game.Content`
Expected: FAIL because `DA_Hero_Dart`, `SKM_Dart`, `DA_AnimSet_Dart`, and `LS_Ascend_Dart` have not yet been seeded.

- [ ] **Step 3: Implement `seed_dart_materials`, multi-slot `import_character_pack`, Dart asset seeding & `*Rhen` deletion in `seed_battle_content.py`, and update `FieldHeroCharacter.h/.cpp`**

1. In `Content/Python/seed_battle_content.py`:
   - Add `seed_character_pbr_material(package_path, asset_name, base_rgb, metallic, roughness)` and `seed_dart_materials()`:
```python
def seed_character_pbr_material(
    package_path: str,
    asset_name: str,
    base_rgb: tuple[float, float, float],
    metallic_val: float,
    roughness_val: float,
) -> unreal.Material:
    mat = load_or_create_material(package_path, asset_name)
    mel = unreal.MaterialEditingLibrary
    mel.delete_all_material_expressions(mat)
    mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, True)
    mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)

    base_col = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter.static_class(), -620, -200)
    base_col.set_editor_property("parameter_name", unreal.Name("BaseColor"))
    base_col.set_editor_property("default_value", unreal.LinearColor(r=base_rgb[0], g=base_rgb[1], b=base_rgb[2], a=1.0))

    white_col = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector.static_class(), -620, -40)
    white_col.set_editor_property("constant", unreal.LinearColor(r=1.0, g=1.0, b=1.0, a=1.0))

    flash_alpha = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter.static_class(), -620, 100)
    flash_alpha.set_editor_property("parameter_name", unreal.Name("HitFlashAlpha"))
    flash_alpha.set_editor_property("default_value", 0.0)

    base_lerp = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate.static_class(), -280, -120)
    mel.connect_material_expressions(base_col, "RGB", base_lerp, "A")
    mel.connect_material_expressions(white_col, "", base_lerp, "B")
    mel.connect_material_expressions(flash_alpha, "", base_lerp, "Alpha")
    mel.connect_material_property(base_lerp, "", unreal.MaterialProperty.MP_BASE_COLOR)

    metal = mel.create_material_expression(mat, unreal.MaterialExpressionConstant.static_class(), -360, 120)
    metal.set_editor_property("r", metallic_val)
    mel.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)

    rough = mel.create_material_expression(mat, unreal.MaterialExpressionConstant.static_class(), -360, 220)
    rough.set_editor_property("r", roughness_val)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    em_col = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter.static_class(), -620, 320)
    em_col.set_editor_property("parameter_name", unreal.Name("EmissiveColor"))
    em_col.set_editor_property("default_value", unreal.LinearColor(r=0.0, g=0.0, b=0.0, a=1.0))

    em_str = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter.static_class(), -620, 480)
    em_str.set_editor_property("parameter_name", unreal.Name("EmissiveStrength"))
    em_str.set_editor_property("default_value", 0.0)

    em_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply.static_class(), -280, 380)
    mel.connect_material_expressions(em_col, "RGB", em_mul, "A")
    mel.connect_material_expressions(em_str, "", em_mul, "B")
    mel.connect_material_property(em_mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    errs = list(mel.recompile_material(mat))
    if errs:
        raise RuntimeError(f"{asset_name} compile errors: {errs}")
    save_asset_checked(mat, f"{package_path}/{asset_name}")
    return mat


def seed_dart_materials() -> list[unreal.Material]:
    pkg = "/Game/Characters/Dart/Materials"
    recipes = [
        ("M_Dart_CrimsonArmor", (0.62, 0.11, 0.10), 0.72, 0.30),
        ("M_Dart_HairBlonde",   (0.82, 0.63, 0.38), 0.05, 0.44),
        ("M_Dart_HeadbandRed",  (0.58, 0.10, 0.11), 0.00, 0.74),
        ("M_Dart_Skin",         (0.84, 0.62, 0.50), 0.00, 0.54),
        ("M_Dart_DarkCloth",    (0.11, 0.12, 0.16), 0.02, 0.84),
        ("M_Dart_BrownLeather", (0.26, 0.15, 0.09), 0.08, 0.56),
    ]
    return [seed_character_pbr_material(pkg, name, rgb, metal, rough) for name, rgb, metal, rough in recipes]
```
   - Update `assign_materials_to_skeletal_mesh(skel_mesh, slot_materials)` and `import_character_pack`:
     - In `import_character_pack`: replace `ASSET_SUBSYSTEM.delete_directory(dest_dir)` with non-recursive top-level deletion (`for asset_path in ASSET_SUBSYSTEM.list_assets(dest_dir, recursive=False, include_folder=False): ASSET_SUBSYSTEM.delete_asset(asset_path)`) so `/Game/Characters/Dart/Materials/` is never deleted on re-import!
     - Include slot material names in the `.sha256` stamp (`f"{digest}:{slot_names}"`) and verify `len(mats) == len(slot_materials)` when `len(slot_materials) > 1`, matching each `SkeletalMaterial` slot by `Slot_0_..Slot_5_` name (falling back to index) so UE Interchange slot order is 100% deterministic.
   - In `seed_anim_sets_and_weapons(greybox_mat, dart_materials)`: import `"Dart"` (`SKM_Dart`, `HUMANOID_CUES`, `dart_materials`) and save `DA_AnimSet_Dart`.
   - In `seed_ascend_sequences()`: replace `("LS_Ascend_Rhen", unreal.BattleAscendCameraProfile.RHEN)` with `("LS_Ascend_Dart", unreal.BattleAscendCameraProfile.DART)`, and delete `/Game/Cinematics/LS_Ascend_Rhen` if it exists.
   - In `run_seed()`:
     - Seed `dart = seed_hero("DA_Hero_Dart", "Dart", "Dart", ...)`, call `dart.set_visual_anim_set(anim_sets["Dart"])`, `dart.set_visual_use_authored_mesh_materials(True)`, `dart.set_visual_weapon(...)`, `dart.set_ascend_sequence_override(ascend_seqs["LS_Ascend_Dart"])`, save `/Game/Battle/Heroes/DA_Hero_Dart`, and delete `/Game/Battle/Heroes/DA_Hero_Rhen` if it exists.
     - Update `iron_broadblade` & `sunforged_broadblade` (`"Dart"`, `"Dart's Chain Strikes."`), all 4 encounters (`[dart, iselle, brannoc]`), and `campaign.add_hero_entry(dart, ...)`.

2. In `Source/AscendantGame/Public/Field/FieldHeroCharacter.h` & `Private/Field/FieldHeroCharacter.cpp`:
   - Update the comment and default hero asset path from `/Game/Battle/Heroes/DA_Hero_Rhen.DA_Hero_Rhen` to `/Game/Battle/Heroes/DA_Hero_Dart.DA_Hero_Dart`.

- [ ] **Step 4: Build, run double headless seeding, revert untouched binary churn, and update docs**

1. Run `scripts/build.sh`.
2. Run `scripts/seed-content.sh && scripts/seed-content.sh` (`SEED OK` on both runs).
3. Inspect `git status --short` and revert timestamp-only churn on untouched `.uasset`/`.umap` files while keeping:
   - New: `Content/Characters/Dart/**` (`27` files), `Content/Battle/AnimSets/DA_AnimSet_Dart.uasset`, `Content/Battle/Heroes/DA_Hero_Dart.uasset`, `Content/Cinematics/LS_Ascend_Dart.uasset`
   - Modified: `DA_Gear_IronBroadblade.uasset`, `DA_Gear_SunforgedBroadblade.uasset`, `DA_Encounter_*.uasset` (`4`), `DA_Campaign_Sanctum.uasset`
   - Deleted: `Content/Battle/Heroes/DA_Hero_Rhen.uasset`, `Content/Cinematics/LS_Ascend_Rhen.uasset`
4. Update `README.md` and `docs/playtest/battle-prototype-checklist.md` (`Rhen` → `Dart`, documenting `SKM_Dart`'s 6-slot Lumen PBR rig & legacy `"Rhen" → "Dart"` save migration).

- [ ] **Step 5: Run full verification suite**

Run:
```bash
scripts/build.sh && \
PYTHONDONTWRITEBYTECODE=1 python3 -m unittest discover -s Content/Python -p "test_*.py" -v && \
scripts/test.sh Ascendant.BattleCore && \
scripts/test.sh Ascendant.Game.Content && \
scripts/test.sh Ascendant.Game.Text && \
scripts/test.sh Ascendant.Game.Campaign && \
scripts/test.sh Ascendant.Game.Cinematics && \
scripts/test.sh Ascendant.Game.Audio.Planner && \
scripts/test.sh Ascendant.Game.VFX.Planner && \
scripts/test.sh Ascendant.Game.UI.HudViewModel && \
scripts/test.sh Ascendant.Game.UI.CampModel && \
scripts/test.sh Ascendant.Game.Battle.CinematicAndArena && \
scripts/test.sh Ascendant.Game.Battle.Camp && \
scripts/test.sh Ascendant.Game.Battle.GearAndArmory && \
scripts/test.sh Ascendant.Game.Battle.SovereignFinale && \
scripts/test.sh Ascendant.Game.Field && \
scripts/test.sh ArenaE2E && \
git lfs ls-files | wc -l
```
Expected: `0` warnings; `6/6` Python tests PASS; ALL UE Automation Spec suites + `ArenaE2E` PASS; `197` Git LFS files tracked (after staging/committing); empty `Saved/SaveGames/`.

- [ ] **Step 6: Commit Task 4**

```bash
git add -A Content/Characters/Dart \
           Content/Battle/AnimSets/DA_AnimSet_Dart.uasset \
           Content/Battle/Heroes/DA_Hero_Dart.uasset \
           Content/Battle/Heroes/DA_Hero_Rhen.uasset \
           Content/Cinematics/LS_Ascend_Dart.uasset \
           Content/Cinematics/LS_Ascend_Rhen.uasset \
           Content/Battle/Gear/DA_Gear_IronBroadblade.uasset \
           Content/Battle/Gear/DA_Gear_SunforgedBroadblade.uasset \
           Content/Battle/Encounters/DA_Encounter_OuterSteps.uasset \
           Content/Battle/Encounters/DA_Encounter_Colonnade.uasset \
           Content/Battle/Encounters/DA_Encounter_ShatteredDais.uasset \
           Content/Battle/Encounters/DA_Encounter_SanctumSovereign.uasset \
           Content/Battle/Campaign/DA_Campaign_Sanctum.uasset \
           Content/Python/seed_battle_content.py \
           Source/AscendantGame/Public/Field/FieldHeroCharacter.h \
           Source/AscendantGame/Private/Field/FieldHeroCharacter.cpp \
           Source/AscendantGame/Private/Tests/BattleContentTests.cpp \
           Source/AscendantGame/Private/Tests/FieldActorsTests.cpp \
           README.md \
           docs/playtest/battle-prototype-checklist.md
git commit -m "feat(content): seed 6-slot PBR SKM_Dart, DA_Hero_Dart, LS_Ascend_Dart, retire Rhen assets, and update docs"
```
