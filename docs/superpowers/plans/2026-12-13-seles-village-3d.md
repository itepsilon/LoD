# 3D Seles Village (`L_SelesVillage`, Raid Aftermath) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build a playable, atmospheric 3D realization of Seles (Raid Aftermath) from *The Legend of Dragoon* as a new Unreal Engine 5.8 level `/Game/Maps/L_SelesVillage` using a hybrid Blender sculpted terrain/foliage kit + Hyper3D Rodin 2K PBR hero landmarks, walkable by Dart (`AFieldHeroCharacter` with his back-sheathed broadsword).

**Architecture:** A deterministic C++ layout (`FSelesVillageLayout`) drives a viewport-ready stage actor (`ASelesVillageStage`) placing the continuous sculpted mountain-valley terrain, creek water, 7 Hyper3D Rodin hero landmark meshes, instanced trees/fences/props, golden-orange dusk Lumen lighting, flickering fire point lights, and Niagara smoke/ember VFX. `ASelesFieldGameMode` spawns Dart at the SE splintered entrance gate and pairs with a minimal Seles-aware exploration branch in `AFieldPlayerController`, leaving `/Game/Maps/L_SanctumApproach` and all existing Sanctum tests untouched.

**Tech Stack:** Unreal Engine 5.8.4 (C++20, Lumen, Nanite, Niagara, Python Editor Scripting), Blender 4.5.4 LTS (`/Applications/Blender.app`), Hyper3D Rodin MCP (`Gen-2.5-High`), `image-generator` subagent, Python 3 `unittest`, Git LFS.

## Global Constraints

- Coordinate contract: UE cm `(x, y, z)` (`+X = North`, `+Y = East`, `+Z = Up`, well at `(0,0,0)`) ↔ Blender meters `(x/100, -y/100, z/100)`; glTF export uses `export_yup=True`.
- `bWarningsAsErrors = true` in `AscendantGame.Build.cs`; all C++ changes must compile cleanly with zero warnings via `scripts/build.sh`.
- Blender is NOT required during `scripts/seed-content.sh` or automated tests; all `.glb` and `.png` source art is committed under `Content/SourceArt/Seles/` (Git LFS).
- Existing `/Game/Maps/L_SanctumApproach`, `/Game/Maps/L_BattleArena`, `Config/DefaultEngine.ini`, and all existing `Ascendant.Game.Content`, `Anim`, `Field`, and `Battle.*` tests must remain 100% green and untouched.
- Never expose signed Hyper3D Rodin download URLs in docs/commits/replies — record only `display_url` (`https://hyper3d.ai/workspace/rodin/...`).
- Keep `SM_Seles_TimberGate` archways walkable (`>= 320 cm` clear horizontal passage, `>= 300 cm` headroom) via side-post collision boxes rather than blocking the archway mesh.

---

## File Structure

- **Source Art & Generators (`Content/SourceArt/Seles/`)**
  - `Concept/Seles_Overview_Concept.jpg` — Approved bird's-eye master blueprint.
  - `build_seles_world.py` — Deterministic headless Blender generator for continuous valley terrain (`SM_Seles_Terrain.glb`), creek water (`SM_Seles_CreekWater.glb`), trees, fences, stone wall, gravestones, training yard props, clutter, and 2K PBR terrain/prop textures.
  - `prepare_seles_hero_asset.py` — Reusable headless Blender normalizer/decimator/2K-PBR packer/previewer for Hyper3D Rodin `.glb` hero buildings & landmarks.
  - `render_seles_overview.py` — Assembles terrain + all 7 hero meshes + foliage/props in Blender at exact `FSelesVillageLayout` transforms to render bird's-eye & street-level verification sheets (`Previews/Seles_3D_Overview.png`).
  - `Meshes/*.glb` — 17 clean glTF 2.0 static meshes (10 Blender world/modular meshes + 7 Hyper3D Rodin hero meshes).
  - `Textures/*.png` — 2K PBR `BC`, `N`, `ORM` maps.
- **Python Seeding & Tests (`Content/Python/`)**
  - `seed_seles_village.py` — Imports all Seles textures, PBR/water/ember materials, Nanite static meshes, Niagara smoke/ember systems, and saves `/Game/Maps/L_SelesVillage.umap` with pre-placed `ASelesVillageStage`.
  - `seed_battle_content.py` — Invokes `seed_seles_village.seed_all()` at the end of `main()`.
  - `test_seles_assets.py` — Unit tests verifying every Seles `.glb` (normals, UVs, polycount budget, grounded Z bounds, terrain landmark heights, gate opening clearance) and required 2K texture sets.
- **Unreal C++ (`Source/AscendantGame/`)**
  - `Public/Field/SelesVillageLayout.h`, `Private/Field/SelesVillageLayout.cpp` — Pure deterministic placement data, shared analytical height sampler `SampleTerrainHeightCm(X, Y)`, spawn location/yaw, playable bounds.
  - `Public/Field/SelesVillageStage.h`, `Private/Field/SelesVillageStage.cpp` — Viewport & runtime 3D stage builder, HISM/StaticMesh placement, dusk lighting, flickering fire point lights, Niagara smoke & ember emitters, side-post gate collision boxes.
  - `Public/Game/SelesFieldGameMode.h`, `Private/Game/SelesFieldGameMode.cpp` — Spawns/finds `ASelesVillageStage` and places `AFieldHeroCharacter` Dart at the SE arrival trail via `RestartPlayer`.
  - `Private/Game/FieldPlayerController.cpp` — Minimal `ASelesFieldGameMode` branch in `StepFieldWorld()` for Seles bounds recovery, `"Seles Village"` HUD label, and `Safe` threat suppression.
  - `Private/Tests/SelesVillageTests.cpp` — Automated `Ascendant.Game.Seles.*` layout, stage/asset, and hero exploration tests.

---

### Task 1: Stage Concept Blueprint, Sculpt Seles World/Modular Kit in Blender & Verify with Python Tests

**Files:**
- Create: `Content/SourceArt/Seles/Concept/Seles_Overview_Concept.jpg`
- Create: `Content/SourceArt/Seles/build_seles_world.py`
- Create: `Content/Python/test_seles_assets.py`
- Generated outputs: `Content/SourceArt/Seles/Meshes/SM_Seles_{Terrain,CreekWater,PineTree,AutumnTree,FenceSplitRail,FencePalisade,StoneWall,Gravestone,TrainingDummy,VillageClutter}.glb`, `Content/SourceArt/Seles/Textures/T_Seles_*_{BC,N,ORM}.png`, `Content/SourceArt/Seles/Seles_World.blend`

**Interfaces:**
- Consumes: Approved overview image `/Users/ganbold/.gemini/antigravity/brain/65d3e8e7-0593-4b92-b863-5534462b8059/seles_village_aftermath_overview_1797185542482.jpg`; `parse_glb` / `read_accessor` utilities pattern from `Content/Python/test_synth_battle_skeletal.py`.
- Produces: Deterministic analytical terrain elevation function `sample_terrain_height_m(x_ue_m, y_ue_m)` mirrored identically in Task 3 (`FSelesVillageLayout::SampleTerrainHeightCm`); 10 modular `.glb` meshes + 2K PBR PNGs; `Content/Python/test_seles_assets.py` test harness.

- [ ] **Step 1: Stage concept image and write failing Python asset integrity test**

Copy the approved bird's-eye overview image into `Content/SourceArt/Seles/Concept/Seles_Overview_Concept.jpg`:
```bash
mkdir -p Content/SourceArt/Seles/Concept Content/SourceArt/Seles/Meshes Content/SourceArt/Seles/Textures Content/SourceArt/Seles/Previews
cp /Users/ganbold/.gemini/antigravity/brain/65d3e8e7-0593-4b92-b863-5534462b8059/seles_village_aftermath_overview_1797185542482.jpg Content/SourceArt/Seles/Concept/Seles_Overview_Concept.jpg
```

Create `Content/Python/test_seles_assets.py`:
```python
"""Integrity tests for Seles 3D environment GLBs and 2K PBR textures."""
from __future__ import annotations

import os
import sys
import unittest

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, SCRIPT_DIR)

from test_synth_battle_skeletal import parse_glb, read_accessor  # noqa: E402

SELES_DIR = os.path.normpath(os.path.join(SCRIPT_DIR, "..", "SourceArt", "Seles"))
MESH_DIR = os.path.join(SELES_DIR, "Meshes")
TEX_DIR = os.path.join(SELES_DIR, "Textures")

WORLD_MESH_SPECS: dict[str, tuple[int, int, int]] = {
    # name -> (min_tris, max_tris, expected_slots)
    "SM_Seles_Terrain": (12000, 90000, 4),
    "SM_Seles_CreekWater": (80, 6000, 1),
    "SM_Seles_PineTree": (200, 6000, 2),
    "SM_Seles_AutumnTree": (200, 8000, 2),
    "SM_Seles_FenceSplitRail": (40, 2000, 1),
    "SM_Seles_FencePalisade": (60, 2500, 1),
    "SM_Seles_StoneWall": (40, 2500, 1),
    "SM_Seles_Gravestone": (40, 2500, 1),
    "SM_Seles_TrainingDummy": (80, 3500, 1),
    "SM_Seles_VillageClutter": (80, 4500, 1),
}

WORLD_TEX_PREFIXES = (
    "T_Seles_Grass",
    "T_Seles_DirtRoad",
    "T_Seles_Cobble",
    "T_Seles_ScorchedAsh",
    "T_Seles_Wood",
    "T_Seles_Stone",
    "T_Seles_FoliagePine",
    "T_Seles_FoliageAutumn",
)


def inspect_static_glb(path: str) -> dict:
    gltf, blob = parse_glb(path)
    assert "skins" not in gltf, f"{path} should be a StaticMesh without skins"
    prims = gltf["meshes"][0]["primitives"]
    total_tris = 0
    min_pt = [1e9, 1e9, 1e9]
    max_pt = [-1e9, -1e9, -1e9]
    inverted = 0
    for prim in prims:
        positions = read_accessor(gltf, blob, prim["attributes"]["POSITION"])
        normals = read_accessor(gltf, blob, prim["attributes"]["NORMAL"])
        uvs = read_accessor(gltf, blob, prim["attributes"]["TEXCOORD_0"])
        indices = read_accessor(gltf, blob, prim["indices"])
        assert len(uvs) == len(positions), f"{path} UV count mismatch"
        total_tris += len(indices) // 3
        for p in positions:
            for k in range(3):
                min_pt[k] = min(min_pt[k], p[k])
                max_pt[k] = max(max_pt[k], p[k])
        step = max(1, (len(indices) // 3) // 250) * 3
        for t in range(0, len(indices), step):
            p0, p1, p2 = positions[indices[t]], positions[indices[t + 1]], positions[indices[t + 2]]
            e1 = (p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2])
            e2 = (p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2])
            cx = e1[1] * e2[2] - e1[2] * e2[1]
            cy = e1[2] * e2[0] - e1[0] * e2[2]
            cz = e1[0] * e2[1] - e1[1] * e2[0]
            n = normals[indices[t]]
            if cx * n[0] + cy * n[1] + cz * n[2] < -1e-6:
                inverted += 1
    return {
        "slots": len(prims),
        "tris": total_tris,
        "min_gltf": tuple(min_pt),
        "max_gltf": tuple(max_pt),
        "inverted_samples": inverted,
    }


class TestSelesAssets(unittest.TestCase):
    def test_concept_blueprint_staged(self) -> None:
        self.assertTrue(os.path.isfile(os.path.join(SELES_DIR, "Concept", "Seles_Overview_Concept.jpg")))

    def test_world_and_modular_meshes(self) -> None:
        for name, (min_t, max_t, slots) in WORLD_MESH_SPECS.items():
            path = os.path.join(MESH_DIR, f"{name}.glb")
            self.assertTrue(os.path.isfile(path), f"Missing {path}")
            info = inspect_static_glb(path)
            self.assertEqual(info["slots"], slots, f"{name} slot count mismatch")
            self.assertGreaterEqual(info["tris"], min_t, f"{name} too few tris: {info['tris']}")
            self.assertLessEqual(info["tris"], max_t, f"{name} too many tris: {info['tris']}")
            self.assertLessEqual(info["inverted_samples"], 2, f"{name} has inverted normals")
            if name not in ("SM_Seles_Terrain", "SM_Seles_CreekWater"):
                self.assertGreaterEqual(info["min_gltf"][1], -0.15, f"{name} sunk below Z=0: {info['min_gltf']}")
                self.assertLessEqual(info["min_gltf"][1], 0.08, f"{name} floating above Z=0: {info['min_gltf']}")

    def test_world_pbr_textures_present(self) -> None:
        for prefix in WORLD_TEX_PREFIXES:
            for suffix in ("BC", "N", "ORM"):
                p = os.path.join(TEX_DIR, f"{prefix}_{suffix}.png")
                self.assertTrue(os.path.isfile(p), f"Missing texture {p}")
                self.assertGreater(os.path.getsize(p), 4096, f"Suspiciously small texture {p}")


if __name__ == "__main__":
    unittest.main()
```

- [ ] **Step 2: Run test to verify it fails before building world meshes**

Run: `python3 -m unittest Content/Python/test_seles_assets.py`
Expected: FAIL (`AssertionError: False is not true : Missing .../SM_Seles_Terrain.glb`)

- [ ] **Step 3: Implement `Content/SourceArt/Seles/build_seles_world.py`**

Implement deterministic headless Blender script `Content/SourceArt/Seles/build_seles_world.py` defining:
1. `sample_terrain_height_m(x_ue_m: float, y_ue_m: float) -> float`:
   - Smooth analytical terrain height field in meters (matching `FSelesVillageLayout::SampleTerrainHeightCm` formula verbatim!):
     - Base square plateau around `(0, 0)` (`Z = 0.0 m`)
     - Smooth elevated NW graveyard plateau around `(+22.5, -25.0)` (`Z = +2.20 m`) with ramped stone stair approach along `(+7.0, -18.5) → (+13.5, -21.0)`
     - Gentle North training yard terrace around `(+30.0, -1.5)` (`Z = +0.55 m`)
     - SE arrival trail slope rising cleanly from gate `(-23.5, +27.0, Z = +0.15 m)` up to spawn `(-29.5, +33.0, Z = +0.70 m)` and trail behind `(-36.0, +42.0, Z = +1.80 m)`
     - Mountain creek depression along polyline `(+34,+42) → (+15,+31) → (0,+25) → (-17.5,+21) → (-30,+12) → (-42,+4)` carving bed to `Z = -0.90 m` with smooth banks
     - Dramatic mountain cliff perimeter rising sharply outside playable ellipse (`Z = +4.0 .. +14.0 m`) on NW, West, and East canyon edges so the valley feels naturally enclosed from every street-level camera angle
     - Building pad flatteners ensuring every cottage/manor/well footprint sits level without floating corners!
2. Ground material region classifier assigning every terrain polygon cleanly to one of 4 slots (`M_Seles_Grass`, `M_Seles_DirtRoad`, `M_Seles_Cobble`, `M_Seles_ScorchedAsh`):
   - `M_Seles_Cobble`: central square (`r < 11.5 m`), manor front courtyard, graveyard stair steps
   - `M_Seles_DirtRoad`: SE arrival trail → bridge → square ring → north training yard → north forest exit road
   - `M_Seles_ScorchedAsh`: charred radii (`r < 6.5 m`) around the 3 burned cottage footprints
   - `M_Seles_Grass`: meadow slopes, graveyard plateau, mossy cliff walls
3. Procedural tiled 1024²/2048² PBR texture synthesizer (using pure `numpy` + Blender PNG writer — crisp, fast, deterministic, zero external dependencies): generates `T_Seles_{Grass,DirtRoad,Cobble,ScorchedAsh,Wood,Stone,FoliagePine,FoliageAutumn}_{BC,N,ORM}.png`.
4. Sculpted modular mesh builders exported cleanly to `Content/SourceArt/Seles/Meshes/SM_Seles_*.glb` (with `export_yup=True`, unit meters, grounded `Z = 0`, outward normals verified via `recalculate_outside`, Smart/box UVs):
   - `SM_Seles_Terrain` (160×160 sculpted valley grid + stone graveyard stair treads + cliff rock strata detail)
   - `SM_Seles_CreekWater` (ribbon mesh following creek centerline at `Z = -0.42 m`)
   - `SM_Seles_PineTree` (tiered tapered spruce boughs + gnarled trunk, 2 slots: bark + needles)
   - `SM_Seles_AutumnTree` (forking trunk + layered warm golden-amber foliage canopy clusters, 2 slots)
   - `SM_Seles_FenceSplitRail` (`3.2 m` rustic 2-rail post fence)
   - `SM_Seles_FencePalisade` (`3.2 m` pointed dark-timber palisade wall with horizontal cross-beam)
   - `SM_Seles_StoneWall` (`3.0 m` low mossy stacked river-stone graveyard wall)
   - `SM_Seles_Gravestone` (beveled weathered stone headstone + stepped base slab)
   - `SM_Seles_TrainingDummy` (cross-timber post, wrapped straw torso, wooden training shield arm + base)
   - `SM_Seles_VillageClutter` (rustic timber hand-cart + strapped oak barrel + wooden supply crate)

- [ ] **Step 4: Run `build_seles_world.py` in Blender and verify Python tests pass**

Run:
```bash
/Applications/Blender.app/Contents/MacOS/Blender --background --python Content/SourceArt/Seles/build_seles_world.py
python3 -m unittest Content/Python/test_seles_assets.py
```
Expected: `Ran 3 tests ... OK`, all 10 world/modular `.glb` meshes and 24 PBR texture PNGs generated.

- [ ] **Step 5: Commit Task 1**

```bash
git add Content/SourceArt/Seles/Concept/Seles_Overview_Concept.jpg Content/SourceArt/Seles/build_seles_world.py Content/SourceArt/Seles/Meshes/ Content/SourceArt/Seles/Textures/ Content/SourceArt/Seles/Seles_World.blend Content/Python/test_seles_assets.py
git commit -m "feat(seles): add sculpted valley terrain, modular village kit, and asset integrity tests"
```

---

### Task 2: Generate & Normalize 7 Hyper3D Rodin Hero Landmarks + Render 3D Overview Sheet

**Files:**
- Create: `Content/SourceArt/Seles/prepare_seles_hero_asset.py`
- Create: `Content/SourceArt/Seles/render_seles_overview.py`
- Modify: `Content/Python/test_seles_assets.py` (add `HERO_MESH_SPECS`, hero texture checks, and `SM_Seles_TimberGate` clear archway opening assertion)
- Generated outputs: `Content/SourceArt/Seles/Meshes/SM_Seles_{ManorHouse,CottageIntact,CottageBurned,Well,AncientTree,Footbridge,TimberGate}.glb`, `Content/SourceArt/Seles/Textures/T_Seles_{Manor,CottageIntact,CottageBurned,Well,AncientTree,Footbridge,TimberGate}_{BC,N,ORM}.png`, `Content/SourceArt/Seles/Previews/Seles_3D_Overview.png`

**Interfaces:**
- Consumes: `Content/SourceArt/Seles/Concept/Seles_Overview_Concept.jpg`, `build_seles_world.py`'s `sample_terrain_height_m`.
- Produces: 7 clean 2K-PBR `.glb` hero landmark meshes + textures matching exact footprint dimensions in Spec Section 3.1 & 4.1; side-by-side 3D verification render `Seles_3D_Overview.png`.

- [ ] **Step 1: Extend `Content/Python/test_seles_assets.py` with failing hero mesh & gate-clearance tests**

Add to `Content/Python/test_seles_assets.py`:
```python
HERO_MESH_SPECS: dict[str, tuple[int, int, float, float]] = {
    # name -> (min_tris, max_tris, min_height_m, max_height_m)
    "SM_Seles_ManorHouse": (8000, 30000, 7.5, 11.5),
    "SM_Seles_CottageIntact": (6000, 22000, 4.8, 7.8),
    "SM_Seles_CottageBurned": (6000, 24000, 4.2, 7.5),
    "SM_Seles_Well": (2500, 14000, 2.6, 4.2),
    "SM_Seles_AncientTree": (6000, 26000, 9.5, 14.5),
    "SM_Seles_Footbridge": (1500, 12000, 0.4, 2.2),
    "SM_Seles_TimberGate": (1500, 12000, 3.4, 5.6),
}

HERO_TEX_PREFIXES = (
    "T_Seles_Manor",
    "T_Seles_CottageIntact",
    "T_Seles_CottageBurned",
    "T_Seles_Well",
    "T_Seles_AncientTree",
    "T_Seles_Footbridge",
    "T_Seles_TimberGate",
)
```
Plus `test_hero_landmark_meshes_and_textures` verifying triangle budgets, grounded `Z = 0`, expected real-world height, non-inverted normals, and 2K `BC/N/ORM` PNGs, plus `test_timber_gate_has_walkable_opening` checking that `SM_Seles_TimberGate` spans `>= 3.8 m` width and has clear center passage at `Z ∈ [0.3, 2.6] m`.

- [ ] **Step 2: Run test to verify new hero tests fail**

Run: `python3 -m unittest Content/Python/test_seles_assets.py`
Expected: FAIL (`Missing .../SM_Seles_ManorHouse.glb`)

- [ ] **Step 3: Write `Content/SourceArt/Seles/prepare_seles_hero_asset.py`**

Reusable headless Blender script accepting `--input-glb`, `--out-name`, `--tex-prefix`, `--target-tris`, `--target-height-m` (or `--target-width-m`), `--yaw-deg`, `--sink-m`, `--bake-ember-mask` that:
1. Imports the Rodin `.glb`, joins meshes cleanly, clears corrupted custom split normals, rotates `--yaw-deg`, scales uniformly to the exact real-world metric target, centers XY and grounds bottom at `Z = -sink_m` (default `0.0 m`).
2. Decimates cleanly to `--target-tris`, extracts Rodin's clean PBR albedo/normal/roughness/metallic images, bakes subtle Cycles AO (`high.hide_render = True`) into 2K `T_Seles_<Prefix>_{BC,N,ORM}.png`.
3. Exports unit-scale `Content/SourceArt/Seles/Meshes/<out-name>.glb` (`export_image_format="NONE"`, `export_yup=True`) and renders a 2-panel turnaround preview into `Content/SourceArt/Seles/Previews/<out-name>_preview.png`.

- [ ] **Step 4: Generate 7 concept images (`image-generator`) → 3D PBR assets (Hyper3D Rodin) → process via `prepare_seles_hero_asset.py`**

For each of the 7 hero landmarks (parallel concept generation & batched Rodin generation into `<ArtifactDir>/scratch/seles_rodin/`):
1. `SM_Seles_ManorHouse` (`--target-height-m 9.5 --target-tris 20000`)
2. `SM_Seles_CottageIntact` (`--target-height-m 6.2 --target-tris 14000`)
3. `SM_Seles_CottageBurned` (`--target-height-m 5.8 --target-tris 15000`)
4. `SM_Seles_Well` (`--target-height-m 3.4 --target-tris 7500`)
5. `SM_Seles_AncientTree` (`--target-height-m 12.0 --target-tris 16000`)
6. `SM_Seles_Footbridge` (`--target-width-m 5.2 --target-tris 5500`)
7. `SM_Seles_TimberGate` (`--target-height-m 4.5 --target-tris 5500`) — verify clear center arch opening (`>= 3.2 m` wide, `>= 3.0 m` tall).

- [ ] **Step 5: Write and run `Content/SourceArt/Seles/render_seles_overview.py` + verify Python tests pass**

Write `render_seles_overview.py` to assemble `SM_Seles_Terrain` + all 7 hero meshes + foliage/fences/props at exact layout transforms under warm dusk lighting, render `Content/SourceArt/Seles/Previews/Seles_3D_Overview.png` (bird's-eye view matching `Seles_Overview_Concept.jpg` + 3 street-level views), visually inspect every panel, and run:
```bash
python3 -m unittest Content/Python/test_seles_assets.py
```
Expected: ALL tests in `test_seles_assets.py` PASS.

- [ ] **Step 6: Commit Task 2**

```bash
git add Content/SourceArt/Seles/prepare_seles_hero_asset.py Content/SourceArt/Seles/render_seles_overview.py Content/SourceArt/Seles/Meshes/ Content/SourceArt/Seles/Textures/ Content/SourceArt/Seles/Previews/Seles_3D_Overview.png Content/Python/test_seles_assets.py
git commit -m "feat(seles): generate 7 Hyper3D Rodin hero landmarks and 3D overview verification"
```

---

### Task 3: Pure C++ Village Layout (`FSelesVillageLayout`) & Layout Unit Tests

**Files:**
- Create: `Source/AscendantGame/Public/Field/SelesVillageLayout.h`
- Create: `Source/AscendantGame/Private/Field/SelesVillageLayout.cpp`
- Create: `Source/AscendantGame/Private/Tests/SelesVillageTests.cpp`

**Interfaces:**
- Consumes: Exact coordinates and height function from Spec Section 3.1 and Task 1 (`sample_terrain_height_m`).
- Produces:
  - `struct FSelesBurnSiteSpec { FVector FireLightLocation; FVector SmokeLocation; float FlickerPhaseOffset; };`
  - `struct FSelesVillagePlacement` (all building/landmark/HISM transform arrays + `TArray<FSelesBurnSiteSpec> BurnSites`)
  - `FSelesVillageLayout::BuildSelesAftermath()`, `SampleTerrainHeightCm(double X, double Y)`, `GetVillageSpawnLocation()`, `GetVillageSpawnYaw()`, `IsLocationWithinPlayableBounds(const FVector&)`.

- [ ] **Step 1: Write `Source/AscendantGame/Public/Field/SelesVillageLayout.h`**

```cpp
#pragma once

#include "CoreMinimal.h"

struct FSelesBurnSiteSpec
{
	FVector FireLightLocation = FVector::ZeroVector;
	FVector SmokeLocation = FVector::ZeroVector;
	float FlickerPhaseOffset = 0.0f;
};

struct FSelesGatePostBoxSpec
{
	FTransform BoxTransform = FTransform::Identity;
	FVector BoxExtent = FVector(50.0, 50.0, 220.0);
};

struct FSelesVillagePlacement
{
	FTransform TerrainTransform = FTransform::Identity;
	FTransform CreekWaterTransform = FTransform::Identity;
	FTransform ManorHouseTransform = FTransform::Identity;
	FTransform WellTransform = FTransform::Identity;
	FTransform AncientTreeTransform = FTransform::Identity;
	FTransform FootbridgeTransform = FTransform::Identity;

	TArray<FTransform> IntactCottages;
	TArray<FTransform> BurnedCottages;
	TArray<FTransform> TimberGates;
	TArray<FSelesGatePostBoxSpec> GatePostBlockers;

	TArray<FTransform> PineTrees;
	TArray<FTransform> AutumnTrees;
	TArray<FTransform> SplitRailFences;
	TArray<FTransform> PalisadeFences;
	TArray<FTransform> StoneWalls;
	TArray<FTransform> Gravestones;
	TArray<FTransform> TrainingProps;
	TArray<FTransform> ClutterProps;

	TArray<FSelesBurnSiteSpec> BurnSites;
};

/**
 * Deterministic spatial layout and analytical ground elevation model for L_SelesVillage (Raid Aftermath).
 * Coordinate frame: +X North, +Y East, +Z Up, centered on the central stone well at (0, 0, 0).
 */
class ASCENDANTGAME_API FSelesVillageLayout
{
public:
	static FSelesVillagePlacement BuildSelesAftermath();

	/** Analytical elevation in cm matching SM_Seles_Terrain's sculpted vertex surface. */
	static double SampleTerrainHeightCm(double InX, double InY);

	static FVector GetVillageSpawnLocation();
	static float GetVillageSpawnYaw() { return -140.0f; }

	static bool IsLocationWithinPlayableBounds(const FVector& InLocation);
};
```

- [ ] **Step 2: Write `Source/AscendantGame/Private/Field/SelesVillageLayout.cpp`**

Implement `SampleTerrainHeightCm` (exact mirror of `build_seles_world.py::sample_terrain_height_m * 100.0`), `GetVillageSpawnLocation()` (`FVector(-2950.0, 3300.0, SampleTerrainHeightCm(-2950.0, 3300.0) + 92.0)`), `IsLocationWithinPlayableBounds` (`X ∈ [-4900, 5200]`, `Y ∈ [-4700, 4900]`, `Z > -250.0`), and `BuildSelesAftermath()` populating:
- Manor house at `(-550, -2350, Z)`, well at `(0, 0, Z)`, ancient tree at `(+2850, -2950, Z)`, footbridge at `(-1750, +2100, Z)`
- 3 intact cottages + 3 burned cottages with paired `BurnSites` (fire point light at `Z + 170 cm` inside roof cavity, smoke/ember anchor at `Z + 320 cm`)
- 2 timber gates (`SE` at `(-2350, +2700, Z)` & `North` at `(+3850, +450, Z)`) each paired with 2 side-post `GatePostBlockers` spaced `±210 cm` laterally so the `320+ cm` center arch stays unobstructed
- 12 gravestones in two neat weathered rows in the NW graveyard plateau
- Palisade perimeter around SE entry & North training clearing, split-rail fences along roads & cottage yards, low stone wall around graveyard perimeter
- 3 training dummies + clutter carts/barrels + ~45 perimeter pine & golden-autumn trees framing the valley skyline

- [ ] **Step 3: Write `Ascendant.Game.Seles.Layout` test in `Source/AscendantGame/Private/Tests/SelesVillageTests.cpp`**

```cpp
#include "Field/SelesVillageLayout.h"
#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSelesVillageLayoutSpec, "Ascendant.Game.Seles.Layout", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FSelesVillageLayoutSpec)

void FSelesVillageLayoutSpec::Define()
{
	It(TEXT("builds deterministic Seles Raid Aftermath layout with all landmarks, 3 burned cottages, 12 gravestones, and valid bounds"), [this]()
	{
		const FSelesVillagePlacement Layout = FSelesVillageLayout::BuildSelesAftermath();

		TestEqual(TEXT("3 intact cottages placed"), Layout.IntactCottages.Num(), 3);
		TestEqual(TEXT("3 burned cottages placed"), Layout.BurnedCottages.Num(), 3);
		TestEqual(TEXT("3 burn sites match burned cottages"), Layout.BurnSites.Num(), 3);
		TestEqual(TEXT("2 village timber gates placed"), Layout.TimberGates.Num(), 2);
		TestEqual(TEXT("4 gate side-post blockers placed"), Layout.GatePostBlockers.Num(), 4);
		TestEqual(TEXT("12 graveyard headstones placed"), Layout.Gravestones.Num(), 12);
		TestTrue(TEXT("Pine trees frame valley"), Layout.PineTrees.Num() >= 25);
		TestTrue(TEXT("Autumn trees add dusk contrast"), Layout.AutumnTrees.Num() >= 8);

		const FVector Spawn = FSelesVillageLayout::GetVillageSpawnLocation();
		TestTrue(TEXT("Hero spawn is within playable bounds"), FSelesVillageLayout::IsLocationWithinPlayableBounds(Spawn));
		TestFalse(TEXT("Far out-of-bounds rejected"), FSelesVillageLayout::IsLocationWithinPlayableBounds(FVector(9000.0, 0.0, 0.0)));
		TestFalse(TEXT("Fallen Z rejected"), FSelesVillageLayout::IsLocationWithinPlayableBounds(FVector(0.0, 0.0, -400.0)));

		// Elevation sanity: graveyard plateau rises clearly above central square, creek bed dips below square
		const double SquareZ = FSelesVillageLayout::SampleTerrainHeightCm(0.0, 0.0);
		const double GraveyardZ = FSelesVillageLayout::SampleTerrainHeightCm(2250.0, -2500.0);
		const double CreekZ = FSelesVillageLayout::SampleTerrainHeightCm(-1750.0, 2100.0);
		TestNearlyEqual(TEXT("Central square at Z=0"), SquareZ, 0.0, 15.0);
		TestTrue(TEXT("Graveyard plateau elevated above square"), GraveyardZ > SquareZ + 180.0);
		TestTrue(TEXT("Creek bed carved below square"), CreekZ < SquareZ - 50.0);

		// No two major buildings overlap (< 700 cm center-to-center)
		TArray<FVector> BuildingCenters;
		BuildingCenters.Add(Layout.ManorHouseTransform.GetLocation());
		for (const FTransform& Xf : Layout.IntactCottages) { BuildingCenters.Add(Xf.GetLocation()); }
		for (const FTransform& Xf : Layout.BurnedCottages) { BuildingCenters.Add(Xf.GetLocation()); }
		for (int32 i = 0; i < BuildingCenters.Num(); ++i)
		{
			for (int32 j = i + 1; j < BuildingCenters.Num(); ++j)
			{
				const double Dist = FVector::Dist2D(BuildingCenters[i], BuildingCenters[j]);
				TestTrue(FString::Printf(TEXT("Buildings %d and %d separated (%.0f cm)"), i, j, Dist), Dist >= 700.0);
			}
		}
	});
}

#endif
```

- [ ] **Step 4: Build and run `Ascendant.Game.Seles.Layout` test**

Run:
```bash
/Users/ganbold/projects/LoD/scripts/build.sh
/Users/ganbold/projects/LoD/scripts/test.sh Ascendant.Game.Seles.Layout
```
Expected: `Result: Succeeded` and `PASS: all 'Ascendant.Game.Seles.Layout' tests passed`.

- [ ] **Step 5: Commit Task 3**

```bash
git add Source/AscendantGame/Public/Field/SelesVillageLayout.h Source/AscendantGame/Private/Field/SelesVillageLayout.cpp Source/AscendantGame/Private/Tests/SelesVillageTests.cpp
git commit -m "feat(seles): add deterministic FSelesVillageLayout and unit tests"
```

---

### Task 4: 3D Stage Actor (`ASelesVillageStage`) with Dusk Lighting, Flickering Fires & Niagara Smoke/Embers

**Files:**
- Create: `Source/AscendantGame/Public/Field/SelesVillageStage.h`
- Create: `Source/AscendantGame/Private/Field/SelesVillageStage.cpp`
- Modify: `Source/AscendantGame/Private/Tests/SelesVillageTests.cpp` (add `Ascendant.Game.Seles.Stage`)

**Interfaces:**
- Consumes: `FSelesVillageLayout`, `FieldActorHelpers::ResolveAssetQuietly`, seeded assets under `/Game/Environment/Seles/{Meshes,VFX}/` (with clean fallback shapes if called before seeding).
- Produces: `ASelesVillageStage` (`BuildFromLayout`, `OnConstruction`, getters `GetTerrainComp()`, `GetFootbridgeComp()`, `GetIntactCottageCount()`, `GetBurnedCottageCount()`, `GetFireLightCount()`, `GetSmokeComponentCount()`).

- [ ] **Step 1: Write `Source/AscendantGame/Public/Field/SelesVillageStage.h`**

Define `ASelesVillageStage : public AActor` with:
- Static mesh components: `TerrainComp`, `WaterComp`, `ManorComp`, `WellComp`, `AncientTreeComp`, `FootbridgeComp`
- HISM components: `IntactCottagesHISM`, `BurnedCottagesHISM`, `TimberGatesHISM` (`NoCollision` on arch mesh + `TArray<TObjectPtr<UBoxComponent>> GatePostColliders` for walkable archways!), `PineTreesHISM`, `AutumnTreesHISM`, `SplitRailFencesHISM`, `PalisadeFencesHISM`, `StoneWallsHISM`, `GravestonesHISM`, `TrainingPropsHISM`, `ClutterHISM`
- Dusk lighting & atmosphere: `SunLight`, `SkyLight`, `SkyAtmosphere`, `HeightFog`, `PostProcess`
- Fire & VFX pools: `TArray<TObjectPtr<UPointLightComponent>> FireLights` (size 3), `TArray<TObjectPtr<UNiagaraComponent>> SmokePlumeComps` (size 3), `TArray<TObjectPtr<UNiagaraComponent>> EmberComps` (size 3)
- `virtual void OnConstruction(const FTransform& Transform) override;` and `virtual void Tick(float DeltaSeconds) override;`

- [ ] **Step 2: Write `Source/AscendantGame/Private/Field/SelesVillageStage.cpp`**

Implement:
- Constructor initializing all components, warm golden-orange dusk lighting (`SunLight` pitch `-18°`, yaw `-55°`, intensity `6.5f`, color `FLinearColor(1.0f, 0.58f, 0.30f)`; `HeightFog` density `0.012f`, inscattering color `FLinearColor(0.52f, 0.34f, 0.22f)`, start distance `900.0f`; `PostProcess` warm sunset bloom + unbound).
- `OnConstruction` invoking `BuildFromLayout(FSelesVillageLayout::BuildSelesAftermath())` so opening `L_SelesVillage` in Unreal Editor immediately shows the complete village.
- `BuildFromLayout` (idempotent!): resolves all `/Game/Environment/Seles/Meshes/SM_Seles_*` meshes and `/Game/Environment/Seles/VFX/NS_Seles_{SmokePlume,Embers}` Niagara systems quietly, keeps authored mesh materials intact (`PopulateStageMesh` NEVER overwrites authored PBR materials when the real asset is loaded; only assigns fallback material when falling back to engine cube/cylinder!), populates every HISM and side-post `UBoxComponent`, positions the 3 flickering fire lights and 3 smoke/ember Niagara emitters.
- `Tick(float DeltaSeconds)`: smoothly flickers the 3 fire point lights (`Intensity = 4600.0f + 1200.0f * sin(t * 7.3 + phase) + 650.0f * sin(t * 17.1 + phase * 1.9)`).

- [ ] **Step 3: Add `Ascendant.Game.Seles.Stage` test to `SelesVillageTests.cpp`**

Test spawning `ASelesVillageStage`, verifying idempotent double `BuildFromLayout()`, blocking `QueryAndPhysics` + `ECC_WorldStatic` collision on `TerrainComp`, `FootbridgeComp`, `ManorComp`, `IntactCottagesHISM`, `BurnedCottagesHISM`, `NoCollision` on `TimberGatesHISM` (with 4 blocking gate-post boxes), 3 active fire lights, and ticking fire flicker cleanly with zero warnings.

- [ ] **Step 4: Build and run `Ascendant.Game.Seles` tests**

Run:
```bash
/Users/ganbold/projects/LoD/scripts/build.sh
/Users/ganbold/projects/LoD/scripts/test.sh Ascendant.Game.Seles
```
Expected: `Result: Succeeded` and `PASS: all 'Ascendant.Game.Seles' tests passed`.

- [ ] **Step 5: Commit Task 4**

```bash
git add Source/AscendantGame/Public/Field/SelesVillageStage.h Source/AscendantGame/Private/Field/SelesVillageStage.cpp Source/AscendantGame/Private/Tests/SelesVillageTests.cpp
git commit -m "feat(seles): add ASelesVillageStage with dusk lighting, fire flicker, and smoke VFX"
```

---

### Task 5: `ASelesFieldGameMode` & Seles Exploration Support in `AFieldPlayerController`

**Files:**
- Create: `Source/AscendantGame/Public/Game/SelesFieldGameMode.h`
- Create: `Source/AscendantGame/Private/Game/SelesFieldGameMode.cpp`
- Modify: `Source/AscendantGame/Private/Game/FieldPlayerController.cpp:616-680`
- Modify: `Source/AscendantGame/Private/Tests/SelesVillageTests.cpp` (add `Ascendant.Game.Seles.HeroExploration`)

**Interfaces:**
- Consumes: `ASelesVillageStage`, `FSelesVillageLayout`, `AFieldHeroCharacter`, `AFieldPlayerController`.
- Produces: `ASelesFieldGameMode` (`GetStage()`, `RestartPlayer` spawning Dart at SE trail facing NW), Seles-safe `AFieldPlayerController::StepFieldWorld()` branch.

- [ ] **Step 1: Write `ASelesFieldGameMode` header and implementation**

`Source/AscendantGame/Public/Game/SelesFieldGameMode.h`:
```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Field/SelesVillageLayout.h"
#include "SelesFieldGameMode.generated.h"

class ASelesVillageStage;

UCLASS()
class ASCENDANTGAME_API ASelesFieldGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ASelesFieldGameMode();

	virtual void StartPlay() override;
	virtual void RestartPlayer(AController* NewPlayer) override;

	ASelesVillageStage* GetStage() const { return Stage.Get(); }

private:
	UPROPERTY(Transient)
	TObjectPtr<ASelesVillageStage> Stage;

	FSelesVillagePlacement Layout;
};
```

`Source/AscendantGame/Private/Game/SelesFieldGameMode.cpp`:
- Constructor sets `DefaultPawnClass = AFieldHeroCharacter::StaticClass()` and `PlayerControllerClass = AFieldPlayerController::StaticClass()`.
- `StartPlay()`: builds `Layout = FSelesVillageLayout::BuildSelesAftermath()`, finds existing `ASelesVillageStage` via `TActorIterator<ASelesVillageStage>` (or spawns one at origin), calls `Stage->BuildFromLayout(Layout)`, then calls `Super::StartPlay()`.
- `RestartPlayer(AController* NewPlayer)`: calls `Super::RestartPlayer(NewPlayer)`, teleports `NewPlayer->GetPawn()` to `FSelesVillageLayout::GetVillageSpawnLocation()` facing `FSelesVillageLayout::GetVillageSpawnYaw()`, zeroes movement velocity, and sets `ControlRotation = FRotator(-12.0, SpawnYaw, 0.0)`.

- [ ] **Step 2: Add minimal Seles exploration branch to `AFieldPlayerController::StepFieldWorld()`**

In `Source/AscendantGame/Private/Game/FieldPlayerController.cpp` (right after `AFieldHeroCharacter* Hero = GetFieldHero(); if (!Hero) { return; }` at line 620):
```cpp
	if (const UWorld* World = GetWorld(); World && World->GetAuthGameMode<ASelesFieldGameMode>() != nullptr)
	{
		const FVector HeroLoc = Hero->GetActorLocation();
		if (!FSelesVillageLayout::IsLocationWithinPlayableBounds(HeroLoc))
		{
			TeleportControlledHero(
				FSelesVillageLayout::GetVillageSpawnLocation(),
				FSelesVillageLayout::GetVillageSpawnYaw());
		}
		Hero->SetThreatVisual(EFieldThreatTier::Safe, 0.0f);
		if (HUDWidget)
		{
			HUDWidget->RefreshZone(FText::FromString(TEXT("Seles Village")));
			HUDWidget->SetInteractPrompt(FText::GetEmpty(), false);
		}
		return;
	}
```
Include `"Field/SelesVillageLayout.h"` and `"Game/SelesFieldGameMode.h"` at the top of `FieldPlayerController.cpp`.

- [ ] **Step 3: Add `Ascendant.Game.Seles.HeroExploration` test to `SelesVillageTests.cpp`**

Verify:
- Spawning `ASelesVillageStage` + `AFieldHeroCharacter` at `FSelesVillageLayout::GetVillageSpawnLocation()` equips `SKM_Dart` with `weapon_back` sheathed sword.
- Running `AFieldPlayerController` under `ASelesFieldGameMode` keeps Dart in Seles (never teleports to Sanctum `(300,0,92)`!), keeps `ThreatVisualTier == Safe`, and recovers an out-of-bounds Hero (`Z = -400`) cleanly back to `FSelesVillageLayout::GetVillageSpawnLocation()`.

- [ ] **Step 4: Build and run Seles + Field regression tests**

Run:
```bash
/Users/ganbold/projects/LoD/scripts/build.sh
/Users/ganbold/projects/LoD/scripts/test.sh Ascendant.Game.Seles+Ascendant.Game.Field
```
Expected: `PASS: all 'Ascendant.Game.Seles+Ascendant.Game.Field' tests passed`.

- [ ] **Step 5: Commit Task 5**

```bash
git add Source/AscendantGame/Public/Game/SelesFieldGameMode.h Source/AscendantGame/Private/Game/SelesFieldGameMode.cpp Source/AscendantGame/Private/Game/FieldPlayerController.cpp Source/AscendantGame/Private/Tests/SelesVillageTests.cpp
git commit -m "feat(seles): add ASelesFieldGameMode and Seles exploration support in FieldPlayerController"
```

---

### Task 6: Unreal Content Seeder (`seed_seles_village.py`), `/Game/Maps/L_SelesVillage` & Full Verification

**Files:**
- Create: `Content/Python/seed_seles_village.py`
- Modify: `Content/Python/seed_battle_content.py` (invoke `seed_seles_village.seed_all()` in `main()`)
- Modify: `Source/AscendantGame/Private/Tests/SelesVillageTests.cpp` (add `Ascendant.Game.Seles.ContentAssets` verifying all seeded `/Game/Environment/Seles/` meshes, materials, VFX, and `/Game/Maps/L_SelesVillage` load cleanly)

**Interfaces:**
- Consumes: All 17 `.glb` files in `Content/SourceArt/Seles/Meshes/`, all `2K` `.png` files in `Content/SourceArt/Seles/Textures/`, `ASelesVillageStage`, `ASelesFieldGameMode`, helper functions from `seed_battle_content.py`.
- Produces: Seeded Unreal assets under `/Game/Environment/Seles/{Textures,Materials,Meshes,VFX}/` and playable map `/Game/Maps/L_SelesVillage.umap` (with `ASelesVillageStage` pre-placed at origin!).

- [ ] **Step 1: Write `Content/Python/seed_seles_village.py`**

Implement idempotent (`sha256`-stamped) UE Python seeder:
1. Imports all `Content/SourceArt/Seles/Textures/T_Seles_*_{BC,N,ORM}.png` into `/Game/Environment/Seles/Textures/` (`TC_NORMALMAP` + non-sRGB for `_N`, `TC_MASKS` + non-sRGB for `_ORM`).
2. Builds PBR materials in `/Game/Environment/Seles/Materials/`:
   - Standard ORM+Normal PBR (`MATUSAGE_INSTANCED_STATIC_MESHES = True`) for Grass, DirtRoad, Cobble, ScorchedAsh, Wood, Stone, FoliagePine, FoliageAutumn, and all 7 Hero landmarks.
   - `M_Seles_CottageBurned`: adds warm orange ember emissive (`EmissiveColor` gated on bright-red/orange roof rubble texels so smoldering cottages visibly glow!).
   - `M_Seles_Water`: translucent deep blue-green river water (`BLEND_TRANSLUCENT`, roughness `0.08`, opacity `0.72`, animated world-position ripple panner).
3. Imports all 17 `.glb` meshes into `/Game/Environment/Seles/Meshes/` via `InterchangeManager` (`build_nanite=True` for opaque meshes, `build_nanite=False` for translucent `SM_Seles_CreekWater`), assigns materials to every slot, sets `CTF_USE_COMPLEX_AS_SIMPLE` on `SM_Seles_Terrain`, `SM_Seles_Footbridge`, `SM_Seles_ManorHouse`, `SM_Seles_CottageIntact`, `SM_Seles_CottageBurned`, `SM_Seles_Well`.
4. Duplicates `/Niagara/DefaultAssets/Templates/Systems/FountainLightweight` into `/Game/Environment/Seles/VFX/NS_Seles_SmokePlume` and `NS_Seles_Embers`.
5. Builds `/Game/Maps/L_SelesVillage`: creates blank map, sets `default_game_mode = unreal.SelesFieldGameMode.static_class()`, spawns one `unreal.SelesVillageStage` actor at `(0, 0, 0)` (so the map renders Seles immediately on open in Editor!), and saves `/Game/Maps/L_SelesVillage`.

- [ ] **Step 2: Hook `seed_seles_village.seed_all()` into `Content/Python/seed_battle_content.py`**

Import `seed_seles_village` at the top of `seed_battle_content.py` and call `seed_seles_village.seed_all()` right after `seed_field_map()` inside `main()`.

- [ ] **Step 3: Add `Ascendant.Game.Seles.ContentAssets` test in `SelesVillageTests.cpp`**

Assert all 17 `/Game/Environment/Seles/Meshes/SM_Seles_*` meshes, `/Game/Environment/Seles/VFX/NS_Seles_{SmokePlume,Embers}`, and `/Game/Maps/L_SelesVillage` exist and load cleanly, and that `ASelesVillageStage` resolves real authored meshes (non-fallback) when built in a test world.

- [ ] **Step 4: Build, seed twice, and run full Python + Unreal verification**

Run:
```bash
/Users/ganbold/projects/LoD/scripts/build.sh
/Users/ganbold/projects/LoD/scripts/seed-content.sh
/Users/ganbold/projects/LoD/scripts/seed-content.sh
python3 -m unittest Content/Python/test_seles_assets.py Content/Python/test_synth_battle_skeletal.py
/Users/ganbold/projects/LoD/scripts/test.sh Ascendant.Game.Seles+Ascendant.Game.Content+Ascendant.Game.Data.AnimSet+Ascendant.Game.Anim+Ascendant.Game.Field+Ascendant.Game.Battle.CinematicsAndArena
```
Expected: `SEED OK` on both runs; all Python tests PASS; all Unreal test suites PASS with 0 warnings/failures.

- [ ] **Step 5: Clean up any unrelated seed-noise `.uasset`/`.umap` files & commit Task 6**

Verify `git status --short` contains only Seles files and intentional edits, revert any timestamp-only untouched `.uasset` churn, re-verify tests, and commit:
```bash
git add Content/Python/seed_seles_village.py Content/Python/seed_battle_content.py Content/Environment/Seles/ Content/Maps/L_SelesVillage.umap Source/AscendantGame/Private/Tests/SelesVillageTests.cpp
git commit -m "feat(seles): seed L_SelesVillage assets, materials, VFX, and playable map"
```
