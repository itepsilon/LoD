# Blender-Authored `SKM_Dart` Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Replace Dart's procedural block mesh with a Blender-authored, textured, smoothly skinned character on the existing 21-bone rig.

**Architecture:** A headless `bpy` script builds/textures/rigs Dart and exports a skinned mesh-only `Dart_Authored.glb` + 18 PNG textures (committed via LFS). `synth_battle_skeletal.generate_all()` loads that glb in place of `build_dart_mesh` and writes `Dart.glb` with the existing 19 clips; the UE seed imports textures and wires them into `M_Dart_*`.

**Tech Stack:** Blender 4.5.4 `bpy` (Cycles bake, Eevee previews), Python 3 stdlib glTF parsing, UE 5.8 Python (`unreal`), Interchange.

Spec: `docs/superpowers/specs/2026-12-10-dart-blender-authored-model-design.md`

## Global Constraints

- 21 bones, exact `BONE_HIERARCHY` names, rest positions from `build_humanoid_skeleton_ue()`, identity rest rotations.
- 6 slots in `DART_MATERIAL_SLOTS` order; `M_Dart_*` names and params `BaseColor`, `HitFlashAlpha`, `EmissiveColor`, `EmissiveStrength`.
- `generate_all()` deterministic byte-for-byte; no Blender needed for seed/tests.
- Zero C++ changes; zero warnings in headless tests.
- UE cm `(x,y,z)` ↔ Blender m `(x/100, -y/100, z/100)`; character faces Blender −Y; floor Z = 0.
- Binary art under Git LFS (`*.glb`, `*.blend`, `*.png`).

---

### Task 1: Authored-mesh loader + 32-bit indices + tests (TDD)

**Files:**
- Modify: `Content/Python/synth_battle_skeletal.py` (`_pack_mesh_primitive`, `build_dart_mesh`, new `load_authored_multislot_mesh`, `DART_AUTHORED_GLB`)
- Modify: `Content/Python/test_synth_battle_skeletal.py`

**Interfaces:**
- Produces: `DART_AUTHORED_GLB: str`; `load_authored_multislot_mesh(path: str, slot_names: tuple[str, ...], materials: list[dict]) -> MultiSlotMeshBuilder`; `MeshBuilder.positions/normals/uvs/joints/weights/indices` filled in glTF space.

- [ ] Step 1: Add test `test_authored_loader_roundtrip` — write a tiny 2-primitive skinned glb (via `GlbWriter`) whose skin joints are listed in a shuffled order with names, load it, assert slot mapping by material name, joint remap to `BONE_INDEX`, weights sum to 1, indices preserved.
- [ ] Step 2: Add test `test_pack_primitive_uses_uint32_above_65535_vertices`.
- [ ] Step 3: Raise Dart quality thresholds in `test_dart_turnaround_six_slots_and_asymmetry`: `total_tris >= 20000`; every slot has `TEXCOORD_0` with UV extent > 0.5 in both axes; all `WEIGHTS_0` rows sum to 1 ± 1e-3.
- [ ] Step 4: Run `PYTHONDONTWRITEBYTECODE=1 python3 -m unittest discover -s Content/Python -p "test_*.py"` → new tests FAIL.
- [ ] Step 5: Implement loader + uint32 path; `build_dart_mesh` returns `load_authored_multislot_mesh(DART_AUTHORED_GLB, DART_MATERIAL_SLOTS, DART_GLTF_MATERIALS)`; delete procedural Dart sculpt helpers only used by Dart.
- [ ] Step 6: Loader tests PASS (Dart thresholds pass after Task 2 produces the asset).

### Task 2: Blender build script, art iteration, previews

**Files:**
- Create: `Content/SourceArt/Dart/build_dart.py`, `scripts/build-dart-blender.sh`
- Create (generated): `Content/SourceArt/Dart/{Dart.blend, Dart_Authored.glb, Textures/*.png, Previews/*.png}`
- Modify: `.gitattributes` (`*.glb`, `*.blend` → LFS)

**Interfaces:**
- Consumes: `synth_battle_skeletal.build_humanoid_skeleton_ue`, `BONE_HIERARCHY`, `DART_MATERIAL_SLOTS`.
- Produces: `Dart_Authored.glb` (one skinned mesh, 6 primitives with material names = `DART_MATERIAL_SLOTS`, skin joints named per `BONE_HIERARCHY`), textures `T_Dart_<Short>_{BC,N,ORM}.png` where `<Short>` ∈ `CrimsonArmor, HairBlonde, HeadbandRed, Skin, DarkCloth, BrownLeather`.

- [ ] Step 1: Script skeleton: reset scene, armature from bone table, coordinate helper `ue(x,y,z)`.
- [ ] Step 2: Body + head (skin modifier, subdivision, facial shaping) → render previews, compare with turnaround, iterate.
- [ ] Step 3: Clothing/armor/leather shells, hair curves, headband + tails → previews, iterate until silhouette and asymmetry match.
- [ ] Step 4: UVs, procedural materials, Cycles bake (BC/N/ORM 2048²), preview with baked textures.
- [ ] Step 5: Skinning (auto weights body, data transfer clothes, rigid plates), pose test renders (arms raised / knee bent) to check deformation.
- [ ] Step 6: Join per slot into one mesh object with 6 materials, export glb (`export_animations=False`, `export_skins=True`, `export_yup=True`, no images), save `.blend`.
- [ ] Step 7: Run Python tests → all PASS. Commit.

### Task 3: UE texture import + textured `M_Dart_*`

**Files:**
- Modify: `Content/Python/seed_battle_content.py` (`import_dart_textures`, `seed_character_pbr_material`, `seed_dart_materials`)

- [ ] Step 1: `import_dart_textures()` via `AssetImportTask` to `/Game/Characters/Dart/Textures`, set `compression_settings` (`TC_NORMALMAP` / `TC_MASKS`) and `srgb=False` for N/ORM, save; sha256 stamp skip.
- [ ] Step 2: Material graph: `TextureSampleParameter2D BaseColorTex` × `VectorParameter BaseColor(1,1,1)` → Lerp(A) with white(B) by `HitFlashAlpha` → BaseColor; ORM R→AO, G→Roughness, B→Metallic; N (sampler type Normal) → Normal; emissive unchanged.
- [ ] Step 3: `scripts/build.sh && scripts/seed-content.sh && scripts/seed-content.sh` → SEED OK twice.
- [ ] Step 4: `scripts/test.sh` and `scripts/test.sh ArenaE2E` → 0 failures, 0 warnings. Commit.

### Task 4: Docs + final visual check

- [ ] Step 1: README: describe Blender-authored Dart and `scripts/build-dart-blender.sh`.
- [ ] Step 2: In-engine screenshot (or Blender preview set) reviewed against turnaround.
- [ ] Step 3: Commit.
