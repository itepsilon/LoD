# Ascendant — Design Spec: Blender-Authored High-Quality `SKM_Dart`

**Date:** 2026-12-10
**Branch:** `feat/dart-3d-model-polish`
**Target:** Unreal Engine 5.8.4, Blender 4.5.4 LTS (`/Applications/Blender.app`)

---

## 1. Problem

`SKM_Dart` is sculpted in pure Python from boxes, 6-sided limbs, octahedrons and 12-sided lofts
(`build_dart_mesh`, ~3.8k triangles, zero textures, flat per-slot colors, near-rigid skinning).
It still reads as "blocks" in battle and field views.

## 2. Goal

Replace the procedural mesh with a Blender-authored character that matches the approved turnaround
(`~/Desktop/Archive/01_references/01_image_dart_charsheet_nosword.png`): smooth subdivided anatomy,
conforming armor/cloth, anime spike hair, ribbon headband tails, real UVs and baked 2K PBR textures —
while keeping the existing 21-bone skeleton, all 19 `HUMANOID_CUES` clips, 6 material slots, and all
runtime C++ behavior (hit flash, Ascension emissive, weapon tint) unchanged.

## 3. Hard Constraints

- Keep `BONE_HIERARCHY` (21 bones, exact names) and `build_humanoid_skeleton_ue()` rest positions with identity rest rotations.
- Keep `DART_MATERIAL_SLOTS` (6 slots, same names/order) and `M_Dart_*` material asset names.
- Material parameters `BaseColor` (vector), `HitFlashAlpha`, `EmissiveColor`, `EmissiveStrength` stay. `BaseColor` becomes a tint multiplier (default white) on the albedo texture.
- `synth_battle_skeletal.generate_all()` stays byte-for-byte deterministic (it reads a committed, fixed input file).
- Blender is NOT required for `scripts/seed-content.sh` or tests; it is only needed to rebuild the authored art.
- Zero C++ changes; zero new UE plugins; `bWarningsAsErrors`, headless test discipline unchanged.
- Binary art (`.blend`, `.glb`, `.png`) tracked in Git LFS.

## 4. Architecture

```
scripts/build-dart-blender.sh
  └─ Blender -b --python Content/SourceArt/Dart/build_dart.py
       ├─ Content/SourceArt/Dart/Dart.blend               (editable source)
       ├─ Content/SourceArt/Dart/Dart_Authored.glb        (skinned mesh, 6 materials, no anims)
       ├─ Content/SourceArt/Dart/Textures/T_Dart_<Slot>_{BC,N,ORM}.png   (18 x 2048²)
       └─ Content/SourceArt/Dart/Previews/Dart_{front,side,back,face}.png

synth_battle_skeletal.generate_all()
  └─ load_authored_multislot_mesh(Dart_Authored.glb) -> MultiSlotMeshBuilder -> Dart.glb (+19 clips)

seed_battle_content.py
  ├─ import Textures/*.png -> /Game/Characters/Dart/Textures/
  └─ M_Dart_* = Texture BC * BaseColor tint, ORM -> AO/Rough/Metal, N -> Normal, + flash/emissive
```

### 4.1 Coordinate contract

UE cm `(x, y, z)` (+X = character left, +Y = forward, +Z = up) ↔ Blender m `(x/100, -y/100, z/100)`
(character faces Blender −Y, i.e. toward the Front-view camera). Blender's glTF exporter (+Y up)
yields glTF `(x, z, -y_blender)` = `ue_cm_to_gltf_m`. Ground contact at Z = 0.

### 4.2 Blender build (`build_dart.py`)

Pure `bpy`, deterministic seeds, organized in small functions per part:

| Part | Technique | Slot |
|---|---|---|
| Body (torso, bare right arm, legs base, neck) | Skin modifier on vertex skeleton + Subdivision → applied; muscle shaping via proportional offsets | Skin / hidden under clothes |
| Head | Shaped UV sphere: jaw, chin, cheek, brow ridge, nose, ears, eye sockets; eyes/brows/lips painted in bake | Skin |
| Chestplate, backplate, left 3-tier pauldron, left vambrace, knee guards | Body-surface region shells (offset + Solidify + Bevel), rivet geometry | CrimsonArmor |
| Turtleneck collar, sleeveless inner top, left sleeve, cargo trousers | Offset body shells with fold displacement | DarkCloth |
| Belt + buckle, pouches, straps, wrist wraps, gloves, folded-cuff boots | Lofted/beveled shapes | BrownLeather |
| Spiky hair | Tapered bevel curves in clumps (front bangs, crown, sides, back) → mesh | HairBlonde |
| Headband + knot + 2 ribbon tails | Band shell + flat bevel curves | HeadbandRed |

- UVs: Smart UV Project per slot object, packed to 0..1.
- Textures: procedural Cycles shaders (scale pattern + edge wear on armor, leather grain + stitching,
  cloth weave, hair strands, skin with painted face) baked to BaseColor, Normal (tangent space,
  from procedural bump), and ORM (R = AO, G = roughness, B = metallic).
- Skinning: armature built from `build_humanoid_skeleton_ue()` (tails = child heads), automatic
  weights on body, Data Transfer weights to clothes, single-bone weights on rigid plates,
  max 4 influences, normalized.
- Budget: 25k–50k triangles total.
- Previews: Eevee/Workbench renders front/side/back/face for visual comparison with the turnaround.

### 4.3 Pipeline (`synth_battle_skeletal.py`)

- `DART_AUTHORED_GLB = <repo>/Content/SourceArt/Dart/Dart_Authored.glb`.
- `load_authored_multislot_mesh(path, slot_names, materials) -> MultiSlotMeshBuilder`: parses the
  glb, maps primitives to slots by material name, remaps `JOINTS_0` via the file's skin joint names to
  `BONE_INDEX`, copies POSITION/NORMAL/TEXCOORD_0/WEIGHTS_0 (renormalized) in glTF space.
- `build_dart_mesh(bones)` returns the loaded mesh (procedural sculpt removed).
- `_pack_mesh_primitive` emits `UNSIGNED_INT` (5125) indices when a primitive has > 65535 vertices.
- Exported `Dart.glb` materials keep `DART_GLTF_MATERIALS` (no embedded images).

### 4.4 UE seeding (`seed_battle_content.py`)

- `import_dart_textures()` imports the 18 PNGs to `/Game/Characters/Dart/Textures/` (sha256 stamp
  skip like other imports); `_N` → `TC_NORMALMAP`, sRGB off; `_ORM` → `TC_MASKS`, sRGB off.
- `seed_character_pbr_material(...)` gains optional textures: `TextureSampleParameter2D`
  `BaseColorTex` × `BaseColor` → flash `Lerp.A`; ORM `.R` → AO, `.G` → Roughness, `.B` → Metallic;
  Normal → `MP_NORMAL`. `BaseColor` default = white.

## 5. Verification

1. `python3 -m unittest discover -s Content/Python -p "test_*.py"`: Dart.glb has 6 slots, ≥ 20,000
   triangles, non-degenerate UVs, normalized weights over exactly the 21 bone names, floor at Z∈[-0.05, 1.0] cm,
   hair > 184 cm, headband tails Y < −14 cm, left arm armor / right arm skin asymmetry, determinism,
   and existing FK animation checks.
2. `scripts/build.sh`, `scripts/seed-content.sh` twice (SEED OK), `scripts/test.sh` and
   `scripts/test.sh ArenaE2E`: 0 warnings, 0 failures.
3. Visual: Blender preview renders compared with the turnaround sheet; in-engine screenshot of Dart.

## 6. Out of Scope

Sword/scabbard remodel, extra bones (fingers/hair/ribbons physics), facial animation, LODs.
