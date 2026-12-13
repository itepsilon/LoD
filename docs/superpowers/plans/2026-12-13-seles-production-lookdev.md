# Seles Village Production Look-Dev & Environment Overhaul Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Elevate `/Game/Maps/L_SelesVillage` to a bright, luminous, production-ready *The Legend of Dragoon* Warm Golden Late-Afternoon 3D environment verified directly via real Unreal Engine 5.8 Metal RHI Lumen renders.

**Architecture:** Six cleanly decoupled tasks build upward from deterministic Blender source art (brighter world PBR albedos, 720 m alpine vista ring, smooth spline creek, waterfall/reed/stepping-stone/fallen-leaf dressing meshes) → 4 Hyper3D Rodin 2K PBR asset upgrades (`SpruceTree`, `VillageClutter`, `StoneWall`, `WildflowerBush`) → expanded deterministic C++ placement (~215 valley trees, dense meadow/creek/architectural grounding) → bright Golden Late-Afternoon lighting, calibrated EV100 auto-exposure, warm sky bounce & new stage HISMs (`ASelesVillageStage`) → upgraded UE5 master shaders (dual-axis vertical triplanar cliffs, height-modulated vertex blends, anti-tiling, subsurface foliage, refractive sparkling creek water, animated waterfall, daylight fire/smoke) across all 39 seeded StaticMeshes → closed-loop real UE5 Metal RHI 8-camera screenshot capture & look-dev verification.

**Tech Stack:** Unreal Engine 5.8.4 (C++20, Metal RHI, Lumen GI, Virtual Shadow Maps, SkyAtmosphere, Volumetric Clouds/Fog, Nanite, Python Editor Scripting), Blender 4.5.4 LTS headless Python (`bpy`, `bmesh`, `numpy`), Hyper3D Rodin `Gen-2.5-High` MCP + `image-generator` subagent, Python `unittest`, UE Automation Tests.

## Global Constraints

- **Protected Assets / Regressions:** Never modify `/Game/Maps/L_SanctumApproach`, `/Game/Maps/L_BattleArena`, `Config/DefaultEngine.ini`, or Sanctum/Battle C++ gameplay logic. Always back up/restore `Config/DefaultEngine.ini` inside any script that launches `UnrealEditor` or `UnrealEditor-Cmd`.
- **Coordinate Contract:** UE cm `(x, y, z)` with `+X = North`, `+Y = East`, `+Z = Up`, central stone well at `(0, 0, 0)` maps to Blender meters `(x/100, -y/100, z/100)`. glTF 2.0 export uses `export_yup=True`.
- **Analytical Terrain Parity:** `Content/SourceArt/Seles/build_seles_world.py::sample_terrain_height_m` and `FSelesVillageLayout::SampleTerrainHeightCm` MUST remain byte-for-byte identical (`<= 0.5 cm` error across all landmark checkpoints; walkable slopes `<= 25°`). Do NOT alter terrain height equations.
- **Sampler & Nanite Boundaries:** All `TextureSampleParameter2D` / `TextureSample` nodes in `M_Seles_TerrainMaster` MUST use `unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS` (Metal/SM5 16-sampler-state safe). Translucent, additive, and WPO foliage meshes MUST use `build_nanite=False`; solid opaque static meshes use `build_nanite=True`.
- **Hyper3D Rodin URL Security:** NEVER expose signed `files[].url` download URLs in reports, code, commits, or chat — ONLY record `display_url` (`https://hyper3d.ai/workspace/rodin/<generation_id>`).
- **Git Hygiene:** Keep all `.sha256` seed stamps in `Intermediate/SelesSeedStamps/`; never commit Unreal Editor auto-reimport dirty `.uasset` files or temporary per-asset preview PNGs.

---

### Task 1: Brightened World PBR Albedos, Alpine Vista Ring, Smoother Creek & New Dressing Meshes

**Files:**
- Modify: `Content/SourceArt/Seles/build_seles_world.py` (lines 1-35, 360-665, 920-990, 1390-1480)
- Modify: `Content/SourceArt/Seles/build_seles_dressing.py`
- Test: `Content/Python/test_seles_assets.py`

**Interfaces:**
- Consumes: Existing `CREEK_POINTS_UE_M`, `sample_terrain_height_m(x_ue, y_ue)`, `ue_to_bl(x, y, z)`, `export_static_glb`, `_save_pbr_set` in `build_seles_world.py` and `build_seles_dressing.py`.
- Produces:
  - Updated brighter procedural PBR PNGs (`T_Seles_{Grass,DirtRoad,Cobble,CliffRock,Wood,Stone}_{BC,N,ORM}.png`).
  - `Content/SourceArt/Seles/Meshes/SM_Seles_VistaRing.glb` (1 slot `M_Seles_VistaMountains`, `COLOR_0` linear RGBA `VistaWeights`: `R=AlpineForest, G=GraniteCliff, B=SnowCap, A=1.0`, inner radius ~62 m matching terrain outer edge, outer radius ~360 m, peaks up to +125 m).
  - Updated denser Catmull-Rom spline `Content/SourceArt/Seles/Meshes/SM_Seles_CreekWater.glb` (`M_Seles_Water`).
  - New dressing GLBs in `Content/SourceArt/Seles/Meshes/`: `SM_Seles_CreekReeds.glb` (`M_Seles_CreekReeds`, vertical UV `V ∈ [0,1]`), `SM_Seles_SteppingStone.glb` (`M_Seles_Stone`), `SM_Seles_FallenLeaves.glb` (`M_Seles_FallenLeaves`), `SM_Seles_Waterfall.glb` (`M_Seles_Waterfall`, vertical UV `V ∈ [0,1]`).
  - New 1024×1024 PBR sets in `Content/SourceArt/Seles/Textures/`: `T_Seles_CreekReeds_{BC,N,ORM}.png`, `T_Seles_FallenLeaves_{BC,N,ORM}.png`.
  - CLI flags `--legacy-trees` and `--legacy-props` (both default `False`) in `build_seles_world.py` so default runs never overwrite Rodin GLBs (`SM_Seles_PineTree`, `SM_Seles_AutumnTree`, `SM_Seles_StoneWall`, `SM_Seles_VillageClutter`).

- [ ] **Step 1: Write failing tests in `Content/Python/test_seles_assets.py`**

Add `SM_Seles_VistaRing` to `WORLD_MESH_SPECS`, add `SM_Seles_CreekReeds`, `SM_Seles_SteppingStone`, `SM_Seles_FallenLeaves`, and `SM_Seles_Waterfall` to `DRESSING_VFX_MESH_SPECS`, add `T_Seles_CreekReeds` and `T_Seles_FallenLeaves` to `DRESSING_TEX_PREFIXES`, add `SM_Seles_CreekReeds` and `SM_Seles_Waterfall` to `VERTICAL_V_GRADIENT_MESHES`, and add a new test verifying `SM_Seles_VistaRing` outer span (`>= 600 m` diameter) and linear `COLOR_0` RGBA weights:

```python
# In WORLD_MESH_SPECS:
"SM_Seles_VistaRing": (4000, 32000, 1, ("M_Seles_VistaMountains",)),

# In DRESSING_VFX_MESH_SPECS:
"SM_Seles_CreekReeds": (40, 2200, "M_Seles_CreekReeds"),
"SM_Seles_SteppingStone": (24, 900, "M_Seles_Stone"),
"SM_Seles_FallenLeaves": (24, 1400, "M_Seles_FallenLeaves"),
"SM_Seles_Waterfall": (80, 3000, "M_Seles_Waterfall"),

# In DRESSING_TEX_PREFIXES:
"T_Seles_CreekReeds",
"T_Seles_FallenLeaves",

# In VERTICAL_V_GRADIENT_MESHES:
"SM_Seles_CreekReeds",
"SM_Seles_Waterfall",

def test_vista_ring_has_alpine_horizon_and_vertex_colors(self):
    path = os.path.join(MESH_DIR, "SM_Seles_VistaRing.glb")
    self.assertTrue(os.path.isfile(path), f"Missing {path}")
    gltf, blob = parse_glb(path)
    prim = gltf["meshes"][0]["primitives"][0]
    self.assertIn("COLOR_0", prim["attributes"], "SM_Seles_VistaRing missing COLOR_0 VistaWeights")
    positions = read_accessor(gltf, blob, prim["attributes"]["POSITION"])
    colors = read_color_accessor(gltf, blob, prim["attributes"]["COLOR_0"])
    xs = [p[0] for p in positions]
    zs = [p[2] for p in positions]
    ys = [p[1] for p in positions]
    self.assertGreaterEqual(max(xs) - min(xs), 620.0, "VistaRing X span < 620 m")
    self.assertGreaterEqual(max(zs) - min(zs), 620.0, "VistaRing Z(UE Y) span < 620 m")
    self.assertGreaterEqual(max(ys), 55.0, "VistaRing peaks too low (< 55 m)")
    self.assertGreater(max(c[0] for c in colors), 0.7, "VistaRing forest channel R missing")
    self.assertGreater(max(c[1] for c in colors), 0.7, "VistaRing granite channel G missing")
    self.assertGreater(max(c[2] for c in colors), 0.5, "VistaRing snowcap channel B missing")
```

- [ ] **Step 2: Run unit test to verify RED**

Run: `python3 -m unittest Content/Python/test_seles_assets.py`
Expected: FAIL (`Missing .../SM_Seles_VistaRing.glb` and new dressing GLBs).

- [ ] **Step 3: Upgrade `Content/SourceArt/Seles/build_seles_world.py`**

1. In `_synthesize_pbr_maps(kind, size)`, lift overly dark ground/world base colors into sunlit highland reflectance:
   - `Grass`: brighten `c_deep = [0.16, 0.28, 0.11]`, `c_mid = [0.28, 0.44, 0.18]`, `c_tip = [0.46, 0.56, 0.24]` (warm sunlit emerald-olive, ~`+35%` brighter than dark forest floor).
   - `DirtRoad`: brighten `c_base = [0.44, 0.34, 0.22]`, `c_dry = [0.60, 0.49, 0.34]`, `c_peb = [0.56, 0.52, 0.44]`.
   - `Cobble`: brighten `c_mortar = [0.28, 0.26, 0.23]`, `c_stone_a = [0.52, 0.50, 0.47]`, `c_stone_b = [0.66, 0.62, 0.55]` (sun-warmed highland flagstones).
   - `CliffRock`: brighten `c_dark = [0.30, 0.29, 0.27]`, `c_warm = [0.54, 0.49, 0.42]`, `c_fissure = [0.17, 0.16, 0.15]`, `c_moss = [0.24, 0.38, 0.16]`.
   - `Wood` & `Stone`: lift base color multiplier by `1.15` (clamped `[0, 1]`).
2. Add `build_vista_ring(materials, col)`:
   - Build a polar annular grid (`n_ang = 128`, `n_rad = 32`) from inner radius `r_in = 60.0 m` (matching `sample_terrain_height_m` smoothly at the inner rim with `-1.2 m` overlap tuck so zero gap ever opens) out to `r_out = 360.0 m`.
   - Sculpt 3 layered alpine ridge rings (`r ~ 115 m`, `210 m`, `315 m`) with multi-harmonic deterministic trig peaks rising `28 m` to `118 m` (slightly higher on N/NW/W alpine ranges, opening gently toward SE so sunlight floods the village cleanly!).
   - Assign linear `FLOAT_COLOR` (`VistaWeights`) per vertex:
     - `R` = Alpine pine forest belt (strong below `Z = 48 m` and gentler slopes),
     - `G` = Stratified granite cliffs (`Z ∈ [35, 95]` or steeper ridge faces),
     - `B` = Sunlit snow-dusted high peaks (`SmoothStep(68 m, 98 m, Z)` modulated by ridge azimuth),
     - `A = 1.0`.
   - Set `active_color_index = 0` and `render_color_index = 0` so `export_static_glb` writes `COLOR_0`.
3. Upgrade `build_creek_water(materials, col)`:
   - Subdivide `CREEK_POINTS_UE_M` via closed-form centripetal Catmull-Rom interpolation (`4` subdivisions per span, preserving exact endpoint tangents and `-0.42 m` water surface elevation, widening gently to `half_width = 2.85 m` around the northern waterfall plunge pool `(34.0, 42.0) -> (26.0, 38.5)`).
   - Leave `sample_terrain_height_m` completely unchanged!
4. Add `--legacy-props` flag in `parse_args()` (default `False`) gating `build_stone_wall` and `build_village_clutter` exports so re-running `build_seles_world.py` never clobbers Task 2's Rodin `SM_Seles_StoneWall.glb` and `SM_Seles_VillageClutter.glb`. Keep `SM_Seles_StoneWall.glb` and `SM_Seles_VillageClutter.glb` untouched if already present when `--legacy-props` is not passed, and always export `SM_Seles_VistaRing.glb` and updated `SM_Seles_CreekWater.glb` / `SM_Seles_Terrain.glb`.

- [ ] **Step 4: Add 4 new meshes + 2 PBR texture sets to `Content/SourceArt/Seles/build_seles_dressing.py`**

Implement:
- `generate_creek_reeds_textures()` -> `T_Seles_CreekReeds_{BC,N,ORM}.png` (1024×1024 bright sunlit emerald-gold sedge blades + dark velvety brown cattail heads in upper UV band).
- `generate_fallen_leaves_textures()` -> `T_Seles_FallenLeaves_{BC,N,ORM}.png` (1024×1024 sunlit golden-amber, russet-orange, and ochre autumn oak leaf veins).
- `build_creek_reeds(materials, col)` -> `SM_Seles_CreekReeds.glb` (`M_Seles_CreekReeds`, cluster of 14 gently arcing tall reed blades + 3 cattail stalks `1.1–1.65 m` tall, grounded `Z=0`, vertical UV `V=0` at base to `V=1` at tips for WPO wind sway).
- `build_stepping_stone(materials, col)` -> `SM_Seles_SteppingStone.glb` (`M_Seles_Stone`, cluster of 2–3 weathered flat beveled highland flagstones `~1.05 m × 0.85 m`, top surface `Z = +0.045 m`, beveled skirt down to `Z = -0.05 m` so it embeds cleanly on slight slopes).
- `build_fallen_leaves(materials, col)` -> `SM_Seles_FallenLeaves.glb` (`M_Seles_FallenLeaves`, 22 scattered 3D curved pointed diamond/oval autumn leaf cards spanning `~1.4 m` radius at `Z = +0.015..+0.05 m` with subtle curl so they catch golden sunlight cleanly with zero alpha-mask artifacting).
- `build_waterfall(materials, col)` -> `SM_Seles_Waterfall.glb` (`M_Seles_Waterfall`, curved 2-layer cascading sheet dropping `7.5 m` vertically over `4.2 m` horizontal projection with `5.0 m` width + flared whitewater plunge-pool foam apron at base `Z = 0`, UV `V=0` at top crest to `V=1` at plunge apron for continuous downward scrolling cascade shader).

- [ ] **Step 5: Run Blender generators and verify Python tests GREEN**

Run:
```bash
/Applications/Blender.app/Contents/MacOS/Blender --background --python Content/SourceArt/Seles/build_seles_world.py
/Applications/Blender.app/Contents/MacOS/Blender --background --python Content/SourceArt/Seles/build_seles_dressing.py
python3 -m unittest -v Content/Python/test_seles_assets.py Content/Python/test_synth_battle_skeletal.py
```
Expected: All unit tests PASS (including `test_vista_ring_has_alpine_horizon_and_vertex_colors`, `0` inverted normals, `<= 25°` walkable slopes).

- [ ] **Step 6: Commit Task 1**

```bash
git add Content/SourceArt/Seles/build_seles_world.py Content/SourceArt/Seles/build_seles_dressing.py Content/SourceArt/Seles/Seles_World.blend Content/SourceArt/Seles/Meshes/SM_Seles_{Terrain,CreekWater,VistaRing,FenceSplitRail,FencePalisade,Gravestone,TrainingDummy,CreekReeds,SteppingStone,FallenLeaves,Waterfall}.glb Content/SourceArt/Seles/Textures/T_Seles_{Grass,DirtRoad,Cobble,CliffRock,Wood,Stone,CreekReeds,FallenLeaves}_{BC,N,ORM}.png Content/Python/test_seles_assets.py
git commit -m "feat(seles): brighten world albedos, add 720m alpine vista ring, smooth creek, and new dressing meshes"
```

---

### Task 2: 4 Hyper3D Rodin 2K PBR Hero Assets (Spruce Tree, Supply Cart, Mossy Stone Wall, Wildflower Bush)

**Files:**
- Modify: `Content/SourceArt/Seles/prepare_seles_hero_asset.py` (add `--ao-floor` CLI option default `0.48`)
- Modify: `Content/Python/test_seles_assets.py` (move `SM_Seles_VillageClutter` & `SM_Seles_StoneWall` into `HERO_MESH_SPECS`, add `SM_Seles_SpruceTree` & `SM_Seles_WildflowerBush` + 4 new 2K texture prefixes)
- Create/Update:
  - `Content/SourceArt/Seles/Meshes/SM_Seles_{SpruceTree,VillageClutter,StoneWall,WildflowerBush}.glb`
  - `Content/SourceArt/Seles/Textures/T_Seles_{SpruceTree,VillageClutter,StoneWall,WildflowerBush}_{BC,N,ORM}.png`
- Modify: `Content/SourceArt/Seles/render_seles_overview.py` + `Content/SourceArt/Seles/Previews/Seles_3D_Overview.png`

**Interfaces:**
- Consumes: `prepare_seles_hero_asset.py`, Hyper3D Rodin MCP tools (`rodin_create_uploads`, `rodin_generate`, `rodin_wait`, `rodin_get_result`), `image-generator` subagent, `Seles_Overview_Concept.jpg` art direction.
- Produces:
  - 4 normalized single-slot 2K PBR GLBs:
    - `SM_Seles_SpruceTree` (`M_Seles_SpruceTree`, ~9,000 tris, height ~11.2 m, `--sink-m 0.12`)
    - `SM_Seles_VillageClutter` (`M_Seles_VillageClutter`, ~8,000 tris, height ~1.85 m, grounded `Z=0`, weathered wooden supply wagon with grain sacks/barrels/crates)
    - `SM_Seles_StoneWall` (`M_Seles_StoneWall`, ~5,500 tris, width ~3.6 m along X / height ~1.25 m, grounded `Z=0`, mossy highland fieldstone wall aligned along X for `AppendChainSegments` at `300 cm` spacing)
    - `SM_Seles_WildflowerBush` (`M_Seles_WildflowerBush`, ~4,500 tris, height ~1.05 m, `--sink-m 0.05`, lush leafy shrub dotted with white/gold/lavender wildflowers)
  - Documented exact bounds & front-facing orientation in `.git/sdd/lookdev-task-2-report.md` (with `display_url` ONLY — NEVER signed URLs).

- [ ] **Step 1: Update `Content/Python/test_seles_assets.py` (TDD RED)**

Remove `SM_Seles_StoneWall` and `SM_Seles_VillageClutter` from `WORLD_MESH_SPECS`, and add all 4 assets to `HERO_MESH_SPECS` and `HERO_TEX_PREFIXES`:

```python
# In HERO_MESH_SPECS:
"SM_Seles_SpruceTree": (4000, 16000, 9.5, 13.0, "M_Seles_SpruceTree"),
"SM_Seles_VillageClutter": (3000, 14000, 1.3, 2.5, "M_Seles_VillageClutter"),
"SM_Seles_StoneWall": (2000, 10000, 0.95, 1.75, "M_Seles_StoneWall"),
"SM_Seles_WildflowerBush": (1500, 9000, 0.70, 1.55, "M_Seles_WildflowerBush"),

# In HERO_TEX_PREFIXES:
"T_Seles_SpruceTree",
"T_Seles_VillageClutter",
"T_Seles_StoneWall",
"T_Seles_WildflowerBush",
```

Run: `python3 -m unittest Content/Python/test_seles_assets.py`
Expected: FAIL (`Missing SM_Seles_SpruceTree.glb`).

- [ ] **Step 2: Add `--ao-floor` parameter to `Content/SourceArt/Seles/prepare_seles_hero_asset.py`**

In `extract_and_bake_pbr(..., ao_floor: float = 0.48)`:
```python
orm_arr[..., 0] = np.clip(ao_floor + (1.0 - ao_floor) * ao_arr, 0.0, 1.0)
```
Wire `--ao-floor` (`type=float, default=0.48`) in `main()` so freshly baked Rodin assets retain airy sunlit crevice brightness under UE5 afternoon lighting.

- [ ] **Step 3: Generate 4 concept renders, run Hyper3D Rodin `Gen-2.5-High`, and normalize with `prepare_seles_hero_asset.py`**

1. Generate 4 clean studio-white isolated concept images matching *The Legend of Dragoon* vibrant sunlit pastoral fantasy style (`image-generator`, saved under `<ArtifactDir>/scratch/` — never committed to repo):
   - Full-canopy lush alpine spruce tree with dense sunlit emerald boughs and sturdy bark trunk.
   - Weathered medieval wooden farm supply cart filled with burlap grain sacks, oak barrels, and crates.
   - Horizontal 3.6 m rustic mossy highland stacked-fieldstone low wall segment (flat level ends for seamless tiling).
   - Lush sunlit blooming meadow wildflower shrub with crisp white, golden buttercup, and lavender blossoms.
2. Upload & generate all 4 in parallel via Hyper3D Rodin (`rodin_create_uploads`, `rodin_generate` with `tier="Gen-2.5-High"`, `texture_delight=true`, `mesh_mode="Raw"`, `geometry_file_format="glb"`), wait via `rodin_wait`, fetch via `rodin_get_result`, download to `<ArtifactDir>/scratch/`, and record ONLY `display_url` (`https://hyper3d.ai/workspace/rodin/<id>`).
3. Run `prepare_seles_hero_asset.py` on each raw GLB with `--ao-floor 0.48 --skip-preview`:
   - `SM_Seles_SpruceTree`: `--target-tris 9000 --target-height-m 11.2 --sink-m 0.12`
   - `SM_Seles_VillageClutter`: `--target-tris 8000 --target-height-m 1.85 --sink-m 0.0`
   - `SM_Seles_StoneWall`: `--target-tris 5500 --target-width-m 3.6 --sink-m 0.0` (verify primary length lies along X axis; adjust `--yaw-deg 90` if generated along Y!)
   - `SM_Seles_WildflowerBush`: `--target-tris 4500 --target-height-m 1.05 --sink-m 0.05`
4. Verify zero stray preview PNGs in `Content/SourceArt/Seles/Previews/`.

- [ ] **Step 4: Update `render_seles_overview.py` (bright afternoon preview + vista ring + new assets) and verify tests GREEN**

Update `render_seles_overview.py` to include `SM_Seles_VistaRing`, `SM_Seles_SpruceTree`, `SM_Seles_WildflowerBush`, `SM_Seles_CreekReeds`, `SM_Seles_SteppingStone`, `SM_Seles_FallenLeaves`, `SM_Seles_Waterfall`, and brighter afternoon preview lighting; re-render `Seles_3D_Overview.png` and inspect via `read_file`.

Run: `python3 -m unittest -v Content/Python/test_seles_assets.py Content/Python/test_synth_battle_skeletal.py`
Expected: 100% PASS (0 failures, 0 inverted normals).

- [ ] **Step 5: Commit Task 2**

```bash
git add Content/SourceArt/Seles/prepare_seles_hero_asset.py Content/SourceArt/Seles/render_seles_overview.py Content/SourceArt/Seles/Previews/Seles_3D_Overview.png Content/SourceArt/Seles/Meshes/SM_Seles_{SpruceTree,VillageClutter,StoneWall,WildflowerBush}.glb Content/SourceArt/Seles/Textures/T_Seles_{SpruceTree,VillageClutter,StoneWall,WildflowerBush}_{BC,N,ORM}.png Content/Python/test_seles_assets.py
git commit -m "feat(seles): generate 4 Rodin 2K PBR assets (spruce tree, supply cart, mossy stone wall, wildflower bush)"
```

---

### Task 3: Expanded C++ Layout — Dense Valley Forest (~215 Trees) & Storytelling Grounding (`FSelesVillageLayout`)

**Files:**
- Modify: `Source/AscendantGame/Public/Field/SelesVillageLayout.h`
- Modify: `Source/AscendantGame/Private/Field/SelesVillageLayout.cpp`
- Test: `Source/AscendantGame/Private/Tests/SelesVillageTests.cpp` (`Ascendant.Game.Seles.Layout`)

**Interfaces:**
- Consumes: Exact normalized asset bounds from Task 1 & Task 2 (`SM_Seles_VistaRing`, `SM_Seles_Waterfall`, `SM_Seles_SpruceTree`, `SM_Seles_WildflowerBush`, `SM_Seles_CreekReeds`, `SM_Seles_SteppingStone`, `SM_Seles_FallenLeaves`).
- Produces:
  - Extended `FSelesVillagePlacement` fields:
    - `FTransform VistaRingTransform = FTransform::Identity;`
    - `FTransform WaterfallTransform = FTransform::Identity;`
    - `TArray<FTransform> SpruceTrees;` (~95 instances)
    - `TArray<FTransform> WildflowerBushes;` (~65 instances)
    - `TArray<FTransform> CreekReeds;` (~85 instances)
    - `TArray<FTransform> SteppingStones;` (~48 instances)
    - `TArray<FTransform> FallenLeaves;` (~55 instances)
  - Expanded existing arrays: `PineTrees` (~75), `AutumnTrees` (~45), `CliffBoulders` (~72), `GrassTufts` (420), `FernBushes` (135), `TreeTrunkBlockers` (includes inner walkable `SpruceTrees` too).

- [ ] **Step 1: Add layout unit test assertions in `SelesVillageTests.cpp` (TDD RED)**

In `Ascendant.Game.Seles.Layout`, assert:
```cpp
TestTrue(TEXT("VistaRingTransform finite"), !Layout.VistaRingTransform.ContainsNaN());
TestTrue(TEXT("WaterfallTransform finite and north of creek"), !Layout.WaterfallTransform.ContainsNaN() && Layout.WaterfallTransform.GetLocation().X > 2500.0);
TestTrue(TEXT("Dense valley forest >= 190 total trees"), (Layout.PineTrees.Num() + Layout.SpruceTrees.Num() + Layout.AutumnTrees.Num()) >= 190);
TestTrue(TEXT("SpruceTrees >= 80"), Layout.SpruceTrees.Num() >= 80);
TestTrue(TEXT("WildflowerBushes >= 55"), Layout.WildflowerBushes.Num() >= 55);
TestTrue(TEXT("CreekReeds >= 70"), Layout.CreekReeds.Num() >= 70);
TestTrue(TEXT("SteppingStones >= 40"), Layout.SteppingStones.Num() >= 40);
TestTrue(TEXT("FallenLeaves >= 45"), Layout.FallenLeaves.Num() >= 45);
TestTrue(TEXT("CliffBoulders >= 65"), Layout.CliffBoulders.Num() >= 65);
TestTrue(TEXT("GrassTufts >= 400"), Layout.GrassTufts.Num() >= 400);
TestTrue(TEXT("FernBushes >= 120"), Layout.FernBushes.Num() >= 120);
```
Verify every placed transform is finite, within `[-6500, 6500]` (for outer hillside trees) and never blocks SE Gate, North Gate, Footbridge deck, or Graveyard Stair ramp.

- [ ] **Step 2: Expand `FSelesVillagePlacement` in `SelesVillageLayout.h` and implement deterministic generation in `SelesVillageLayout.cpp`**

1. **Preserve `SampleTerrainHeightCm` verbatim** (zero math changes!).
2. **VistaRing & Waterfall:**
   - `Out.VistaRingTransform = FTransform::Identity;`
   - `Out.WaterfallTransform = MakeGroundedTransform(3350.0, 4150.0, -148.0, 1.0, -35.0);` (cascading smoothly down the north cliff face into the creek headwaters `(34 m, 42 m)`).
3. **Dense Perimeter Forest (~215 trees total):**
   - Keep curated inner-village accent pines & autumns, and add a deterministic LCG hillside forest ring generator scanning `X ∈ [-6200, 6200], Y ∈ [-6200, 6200]` on perimeter slopes (`DRim >= 2.0 m` or outer valley rim beyond buildings) with minimum tree-to-tree spacing `>= 420 cm`, excluding the SE arrival road corridor (`PerpSe < 7.5 m`), North forest exit pass (`|Y - 450| < 650 cm && X > 3000 cm`), and creek water channel (`DCreek < 3.4 m`), distributing into `SpruceTrees` (~95), `PineTrees` (~75), and `AutumnTrees` (~45).
   - Call `AppendTrunkBlockersForTrees(Out.TreeTrunkBlockers, Out.SpruceTrees)` alongside `PineTrees` and `AutumnTrees`.
4. **Expanded Cliff & Creek Boulders (~72):**
   - Add ~27 mossy riverbank rocks and waterfall frame boulders flanking `(3350, 4150)` and along the creek bends, plus cottage foundation accent rocks.
5. **Storytelling Dressing:**
   - `WildflowerBushes` (~65): curated sunny cottage flowerbeds flanking Manor House porch, intact cottages, central well outer apron, plus sunny meadow clusters (`IsFoliageCandidateClear` passing, `CliffWeight < 0.25`).
   - `CreekReeds` (~85): deterministic scatter along both creek banks (`DCreek ∈ [1.55 m, 3.15 m]`, clear of footbridge `dist > 430 cm`, clear of boulders).
   - `SteppingStones` (~48): deterministic stone walkway chains connecting the cobble square to the Manor House porch, Intact Cottage 1, Shingled Cottages, Save Point, and both ends of the footbridge (`ZOffset = 0.0`).
   - `FallenLeaves` (~55): deterministic golden-amber leaf clusters beneath the Ancient Oak `(2850, -2950)`, across the graveyard meadow, and under inner `AutumnTrees`.
   - Expand `TargetGrassCount = 420`, `TargetFernCount = 135`, `MaxFoliageAttempts = 22000`.

- [ ] **Step 3: Build & run layout test to verify GREEN**

Run:
```bash
/Users/ganbold/projects/LoD/scripts/build.sh
/Users/ganbold/projects/LoD/scripts/test.sh Ascendant.Game.Seles.Layout
```
Expected: `0` compile errors/warnings, `PASS: all 'Ascendant.Game.Seles.Layout' tests passed`.

- [ ] **Step 4: Commit Task 3**

```bash
git add Source/AscendantGame/Public/Field/SelesVillageLayout.h Source/AscendantGame/Private/Field/SelesVillageLayout.cpp Source/AscendantGame/Private/Tests/SelesVillageTests.cpp
git commit -m "feat(seles): expand layout with dense valley forest, waterfall, wildflowers, reeds, stepping stones, and fallen leaves"
```

---

### Task 4: Bright Golden Late-Afternoon Lighting, Sky Bounce, Exposure & New Stage Components (`ASelesVillageStage`)

**Files:**
- Modify: `Source/AscendantGame/Public/Field/SelesVillageStage.h`
- Modify: `Source/AscendantGame/Private/Field/SelesVillageStage.cpp`
- Test: `Source/AscendantGame/Private/Tests/SelesVillageTests.cpp` (`Ascendant.Game.Seles.Stage`)

**Interfaces:**
- Consumes: Expanded `FSelesVillagePlacement` fields from Task 3; UE asset paths `/Game/Environment/Seles/Meshes/SM_Seles_{VistaRing,Waterfall,SpruceTree,WildflowerBush,CreekReeds,SteppingStone,FallenLeaves}`.
- Produces:
  - Public getters on `ASelesVillageStage`: `GetVistaRingComp()`, `GetWaterfallComp()`, `GetSpruceTreesHISM()`, `GetWildflowerBushesHISM()`, `GetCreekReedsHISM()`, `GetSteppingStonesHISM()`, `GetFallenLeavesHISM()`.
  - Bright Golden Late-Afternoon lighting, sky bounce, airy fog, and fixed EV100 post-process exposure configured in `ASelesVillageStage::ASelesVillageStage()`.

- [ ] **Step 1: Update `Ascendant.Game.Seles.Stage` test assertions in `SelesVillageTests.cpp` (TDD RED)**

Update lighting/exposure expectations to match Section 2 of the spec verbatim:
- `SunLight`: `Pitch = -35.0`, `Yaw = -44.0`, `Intensity = 13.5`, `LightColor = (1.0, 0.90, 0.76)`, `IndirectLightingIntensity = 1.6`, `BloomScale = 0.14`, `BloomThreshold = 1.25`.
- `SkyLight`: `Intensity = 2.0`, `bRealTimeCapture = true`, `bLowerHemisphereIsSolidColor = true`, `LowerHemisphereColor = (0.28, 0.27, 0.22)`.
- `VolumetricCloud`: `LayerBottomAltitude = 7.0`, `LayerHeight = 4.0`.
- `HeightFog`: `FogDensity = 0.0028`, `FogHeightFalloff = 0.16`, `StartDistance = 2400.0`, `FogInscatteringLuminance = (0.58, 0.72, 0.90)`, `bEnableVolumetricFog = true`, `ScatteringDistribution = 0.55`, `ExtinctionScale = 0.22`.
- `PostProcess`: `AutoExposureMinBrightness = -1.5`, `AutoExposureMaxBrightness = 2.5`, `AutoExposureBias = 0.90`, `FilmSlope = 0.84`, `FilmToe = 0.34`, `ColorGain = (1.04, 1.02, 0.98, 1.0)`, `ColorGamma = (1.06, 1.06, 1.05, 1.0)`, `VignetteIntensity = 0.08`, `BloomIntensity = 0.45`, `BloomThreshold = 1.4`.
- `LanternLights`: `Intensity = 1800.0`, `AttenuationRadius = 560.0`.
- New stage components: `VistaRingComp` (`NoCollision`, `CastShadow == false`), `WaterfallComp` (`NoCollision`, `CastShadow == false`), `SpruceTreesHISM`, `WildflowerBushesHISM`, `CreekReedsHISM`, `SteppingStonesHISM`, `FallenLeavesHISM` (all `NoCollision` with instance counts matching `Layout`).

- [ ] **Step 2: Update `SelesVillageStage.h` and `SelesVillageStage.cpp`**

1. Declare and create `VistaRingComp`, `WaterfallComp`, `SpruceTreesHISM`, `WildflowerBushesHISM`, `CreekReedsHISM`, `SteppingStonesHISM`, `FallenLeavesHISM`:
   - `VistaRingComp->SetCastShadow(false);`
   - `WaterfallComp->SetCastShadow(false);`
   - `WildflowerBushesHISM->SetCullDistances(5500, 7500); WildflowerBushesHISM->bAffectDistanceFieldLighting = false;`
   - `CreekReedsHISM->SetCullDistances(5500, 7500); CreekReedsHISM->bAffectDistanceFieldLighting = false;`
   - `FallenLeavesHISM->SetCullDistances(4500, 6200); FallenLeavesHISM->bAffectDistanceFieldLighting = false;`
2. Recalibrate `SunLight`, `SkyLight`, `VolumetricCloud`, `HeightFog`, `PostProcess`, `FireLights` (`6800.0f + 1400.0f * sin(...) + 700.0f * sin(...)`, `AttenuationRadius = 1400.0f`), `LanternLights` (`1800.0f`, `560.0f`), and `SavePointLight` (`2600.0f + 700.0f * sin(...)`, `680.0f`).
3. Wire all 7 new components into `ClearStage()` and `BuildFromLayout()` (loading authored meshes cleanly without clobbering authored PBR material slots, and preserving idempotency).

- [ ] **Step 3: Build & run UE automation tests to verify GREEN**

Run:
```bash
/Users/ganbold/projects/LoD/scripts/build.sh
/Users/ganbold/projects/LoD/scripts/test.sh Ascendant.Game.Seles.Layout+Ascendant.Game.Seles.Stage+Ascendant.Game.Seles.HeroExploration
```
Expected: `0` warnings/errors, all tests PASS.

- [ ] **Step 4: Commit Task 4**

```bash
git add Source/AscendantGame/Public/Field/SelesVillageStage.h Source/AscendantGame/Private/Field/SelesVillageStage.cpp Source/AscendantGame/Private/Tests/SelesVillageTests.cpp
git commit -m "feat(seles): recalibrate stage to bright golden late-afternoon lighting and wire vista, waterfall, and dressing HISMs"
```

---

### Task 5: Master UE5 Shaders (Triplanar Cliffs, Height-Blended Terrain, Subsurface Foliage, Refractive Water, Vista, Waterfall & Daylight VFX) + Re-Seed `L_SelesVillage`

**Files:**
- Modify: `Content/Python/seed_seles_village.py`
- Modify: `Source/AscendantGame/Private/Tests/SelesVillageTests.cpp` (`Ascendant.Game.Seles.ContentAssets`)
- Regenerate: `Content/Environment/Seles/{Textures,Materials,Meshes}/*`, `Content/Maps/L_SelesVillage.umap`

**Interfaces:**
- Consumes: All 39 GLBs and 33 PBR texture trios (`ALL_TEXTURE_PREFIXES`) + `T_Seles_VfxNoise.png` from Tasks 1–2; `ASelesVillageStage` from Task 4.
- Produces:
  - `MAT_RECIPE_VERSION = "seles_mat_v3"`, `MESH_RECIPE_VERSION = "seles_mesh_v3"`
  - Upgraded materials: `M_Seles_TerrainMaster`, `M_Seles_Water`, `M_Seles_SmokePlume`, `M_Seles_FireFlame`, `M_Seles_Embers`, `M_Seles_FoliageGrass`, `M_Seles_FoliageFern`, `M_Seles_PineTree`, `M_Seles_AutumnTree`, `M_Seles_AncientTree`
  - New materials: `M_Seles_VistaMountains`, `M_Seles_Waterfall`, `M_Seles_SpruceTree`, `M_Seles_VillageClutter`, `M_Seles_StoneWall`, `M_Seles_WildflowerBush`, `M_Seles_CreekReeds`, `M_Seles_FallenLeaves`
  - All 39 imported StaticMeshes in `/Game/Environment/Seles/Meshes/` and updated `/Game/Maps/L_SelesVillage.umap`.

- [ ] **Step 1: Update `Ascendant.Game.Seles.ContentAssets` test in `SelesVillageTests.cpp` (TDD RED)**

Add all 7 new StaticMeshes (`SM_Seles_VistaRing`, `SM_Seles_SpruceTree`, `SM_Seles_WildflowerBush`, `SM_Seles_CreekReeds`, `SM_Seles_SteppingStone`, `SM_Seles_FallenLeaves`, `SM_Seles_Waterfall`) and new materials (`M_Seles_VistaMountains`, `M_Seles_Waterfall`, `M_Seles_SpruceTree`, `M_Seles_VillageClutter`, `M_Seles_StoneWall`, `M_Seles_WildflowerBush`, `M_Seles_CreekReeds`, `M_Seles_FallenLeaves`) to the expected asset verification arrays and verify `VistaRingComp`, `WaterfallComp`, and all 5 new HISMs load authored assets cleanly on the pre-placed stage in `/Game/Maps/L_SelesVillage`.

- [ ] **Step 2: Upgrade `Content/Python/seed_seles_village.py`**

1. Bump `MAT_RECIPE_VERSION = "seles_mat_v3"`, `MESH_RECIPE_VERSION = "seles_mesh_v3"`.
2. Add `"T_Seles_SpruceTree"`, `"T_Seles_VillageClutter"`, `"T_Seles_StoneWall"`, `"T_Seles_WildflowerBush"` to `HERO_TEXTURE_PREFIXES`, and `"T_Seles_CreekReeds"`, `"T_Seles_FallenLeaves"` to `DRESSING_TEXTURE_PREFIXES`.
3. Update `SELES_MESH_SPECS` to all **39** meshes (with `SM_Seles_VillageClutter -> M_Seles_VillageClutter`, `SM_Seles_StoneWall -> M_Seles_StoneWall`, `SM_Seles_VistaRing -> (M_Seles_VistaMountains, Nanite=True, Complex=False)`, `SM_Seles_SpruceTree -> (M_Seles_SpruceTree, Nanite=True, Complex=False)`, `SM_Seles_WildflowerBush -> (M_Seles_WildflowerBush, Nanite=False, Complex=False)`, `SM_Seles_CreekReeds -> (M_Seles_CreekReeds, Nanite=False, Complex=False)`, `SM_Seles_SteppingStone -> (M_Seles_Stone, Nanite=True, Complex=False)`, `SM_Seles_FallenLeaves -> (M_Seles_FallenLeaves, Nanite=False, Complex=False)`, `SM_Seles_Waterfall -> (M_Seles_Waterfall, Nanite=False, Complex=False)`).
4. **Upgrade `_seed_seles_terrain_master_material`:**
   - Dual-axis vertical cliff projection (`XZ` + `YZ` at world scale `0.0024`, blended by `Clamp((abs(VertexNormalWS.X) - 0.35) / 0.30, 0, 1)`) for `CliffRock` (all `TextureSampleParameter2D` sharing `SSM_WRAP_WORLD_GROUP_SETTINGS`).
   - Height-modulated vertex blending helper `_height_blend_mask(vcol_expr, vcol_pin, height_expr, height_pin)` using `ORM.R` (`Clamp(((vcol * 2 - 1) + (height - 0.48) * 0.85) / 0.32 + 0.5, 0, 1)`) for `DirtRoad`, `Cobble`, `ScorchedAsh`, and `CliffRock`.
   - Dual-octave `NOISEFUNCTION_VALUE_ALU` anti-tiling breakup (`scale 0.00024` + `0.0014`) modulating `Grass`, `DirtRoad`, and `Cobble` albedo (`0.86..1.14`) and roughness (`±0.08`).
5. **Add `_seed_seles_vista_mountains_material(textures)`:**
   - Builds `M_Seles_VistaMountains` (`BLEND_OPAQUE`, `MSM_DEFAULT_LIT`) driven by `VertexColor` (`R=AlpineForest`, `G=GraniteCliff`, `B=SnowCap`), world-projected `CliffRock` normal/detail (`SSM_WRAP_WORLD_GROUP_SETTINGS`), sunlit evergreen alpine tint `(0.14, 0.24, 0.13)`, sunlit granite `(0.42, 0.40, 0.36)`, and crisp warm alpine snow `(0.84, 0.87, 0.90)` with roughness `0.85`.
6. **Add `_seed_seles_waterfall_material(vfx_noise)`:**
   - Builds `M_Seles_Waterfall` (`BLEND_TRANSLUCENT`, `two_sided=True`, `TLM_SURFACE`) with two fast downward-panning streak layers (`speed_y = 0.65` and `1.05` on `vfx_noise`), frothy sunlit whitewater crests `(0.92, 0.96, 0.98)` over turquoise stream core `(0.32, 0.68, 0.72)`, `DepthFade(60.0)` soft plunge edges, subtle specular glints, and slight UV-V bottom splash flare.
7. **Upgrade `_seed_seles_water_material`:**
   - Sunlit `ShallowTint = (0.24, 0.56, 0.52)`, `DeepTint = (0.06, 0.26, 0.34)`, `Specular = 0.82`, `Roughness = Lerp(0.05, 0.42, foam_mask)`, `DepthFade(36.0)` shoreline foam, `MP_REFRACTION = Lerp(1.04, 1.0, foam_mask)`.
8. **Upgrade `_seed_seles_pbr_material`:**
   - Ground foliage (`M_Seles_FoliageGrass`, `M_Seles_FoliageFern`, `M_Seles_WildflowerBush`, `M_Seles_CreekReeds`, `M_Seles_FallenLeaves`): `MSM_TwoSidedFoliage`, `two_sided=True`, `MP_SUBSURFACE_COLOR = BC * (0.68, 0.76, 0.42)`, WPO wind sway for all except `M_Seles_FallenLeaves` (static grounded leaves).
   - Canopy trees (`M_Seles_PineTree`, `M_Seles_SpruceTree`, `M_Seles_AutumnTree`, `M_Seles_AncientTree`): `MSM_Subsurface`, leaf-gated `MP_SUBSURFACE_COLOR = Clamp((BC.G + BC.R*0.5 - BC.B*1.2) * 1.4, 0, 1) * BC * (0.45, 0.50, 0.28)`.
9. **Retune daylight VFX materials (`M_Seles_SmokePlume`, `M_Seles_FireFlame`, `M_Seles_Embers`):**
   - `M_Seles_SmokePlume`: sunlit billowing silver-ash `(0.52, 0.50, 0.48)` → warm cream-ochre `(0.76, 0.68, 0.58)`, opacity multiplier `0.78`.
   - `M_Seles_FireFlame`: hot incandescent yellow-white core `(1.0, 0.94, 0.52)` → vermilion `(1.0, 0.24, 0.02)` at emissive multiplier `16.0`.
   - `M_Seles_Embers`: glowing sparks at emissive multiplier `20.0`.

- [ ] **Step 3: Build, double-seed idempotency check & full UE automation test suite**

Run:
```bash
/Users/ganbold/projects/LoD/scripts/build.sh
/Users/ganbold/projects/LoD/scripts/seed-content.sh
/Users/ganbold/projects/LoD/scripts/seed-content.sh
/Users/ganbold/projects/LoD/scripts/test.sh Ascendant.Game.Seles+Ascendant.Game.Content+Ascendant.Game.Data.AnimSet+Ascendant.Game.Anim+Ascendant.Game.Field+Ascendant.Game.Battle.CinematicsAndArena
```
Expected: Both `seed-content.sh` runs print `SEED OK` (second run fast cache hit, 0 shader compile errors), and all automation tests PASS.

- [ ] **Step 4: Commit Task 5**

Ensure no stray Unreal Editor auto-reimport textures or `DefaultEngine.ini` changes are staged, then commit:
```bash
git add Content/Python/seed_seles_village.py Source/AscendantGame/Private/Tests/SelesVillageTests.cpp Content/Environment/Seles/ Content/Maps/L_SelesVillage.umap
git commit -m "feat(seles): upgrade UE5 terrain, foliage, water, vista, waterfall, and daylight VFX shaders and re-seed L_SelesVillage"
```

---

### Task 6: Closed-Loop Real UE5 Metal RHI 8-Camera Screenshot Capture & Visual Look-Dev Verification

**Files:**
- Create: `Content/Python/capture_seles_shots.py`
- Create: `scripts/capture-seles-shots.sh`
- Create: `Content/SourceArt/Seles/Previews/UE5_Shots/01_SE_Gate_Arrival.png` .. `08_BirdsEye_Overview.png`
- Potentially Tune (based on real UE5 visual inspection): `Source/AscendantGame/Private/Field/SelesVillageStage.cpp`, `Content/Python/seed_seles_village.py`, `Source/AscendantGame/Private/Tests/SelesVillageTests.cpp`

**Interfaces:**
- Consumes: Seeded `/Game/Maps/L_SelesVillage.umap` and compiled `AscendantEditor` from Tasks 1–5.
- Produces: Repeatable `./scripts/capture-seles-shots.sh` tool and 8 verified `1600×900` UE5 Metal RHI Lumen renders proving production visual quality.

- [ ] **Step 1: Create `Content/Python/capture_seles_shots.py` and `scripts/capture-seles-shots.sh`**

`scripts/capture-seles-shots.sh`:
- Sources `scripts/ue-env.sh`, preserves `Config/DefaultEngine.ini` with the exact `trap` backup from `seed-content.sh`.
- Runs `"$UE_ROOT/Engine/Binaries/Mac/UnrealEditor" "$UPROJECT" /Game/Maps/L_SelesVillage -RenderOffScreen -Unattended -NoSplash -NoSound -ResX=1600 -ResY=900 -ExecutePythonScript="$PROJECT_ROOT/Content/Python/capture_seles_shots.py" -stdout -FullStdOutLogOutput` (NO `-nullrhi`, so real Metal RHI Lumen + SkyAtmosphere + VolumetricCloud + PostProcess render!).
- Checks exit code `0` and `CAPTURE OK` in log, and verifies all 8 PNG files exist and are non-empty.

`Content/Python/capture_seles_shots.py`:
- Uses an `unreal.register_slate_post_tick_callback` state machine so UE5's real-time `SkyLight`, Lumen GI, Volumetric Clouds, and AutoExposure warm up cleanly for ~25 rendered frames before capturing!
- Spawns a transient `unreal.SceneCapture2D` with `capture_source = unreal.SceneCaptureSource.SCS_FINAL_TONE_CURVE_HDR`, `b_capture_every_frame = False`, `b_capture_on_movement = False`, `fov_angle = 72.0`, `texture_target = unreal.RenderingLibrary.create_render_target2d(world, 1600, 900, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)` (falling back to `RTF_RGBA8` if needed so `export_render_target` writes native 8-bit PNGs; and copies the stage's `PostProcess` settings onto `capture_component2d.post_process_settings` with `post_process_blend_weight = 1.0` so tonemapping/exposure/grading match gameplay 1:1).
- Captures all **8 fixed cameras** (stepping 2 ticks between shots so Lumen/exposure settle cleanly), exports PNGs via `unreal.RenderingLibrary.export_render_target` (or writes clean 8-bit sRGB PNG via `PIL`/pure-Python PNG writer from `read_render_target_raw` if `export_render_target` outputs HDR/EXR — explicitly verify PNG magic `\x89PNG` and mean sRGB brightness `>= 0.14` and `<= 0.88` so neither blank/black nor blown-out frames can pass!).
  1. `01_SE_Gate_Arrival`: eye `(-3150, 3500, 290)` -> look `(-1750, 2100, 160)`
  2. `02_Bridge_To_Square`: eye `(-2050, 2400, 230)` -> look `(-500, 700, 180)`
  3. `03_Central_Square_Well`: eye `(-800, 950, 260)` -> look `(-350, -1800, 220)`
  4. `04_Manor_And_Chest`: eye `(-1250, -900, 230)` -> look `(-550, -2300, 280)`
  5. `05_Graveyard_AncientOak`: eye `(450, -1650, 210)` -> look `(2550, -2650, 380)`
  6. `06_Training_Yard_NorthGate`: eye `(2150, 50, 240)` -> look `(3600, 100, 240)`
  7. `07_Creek_Waterfall_BurnSite`: eye `(900, 3250, 320)` -> look `(2850, 3750, 360)`
  8. `08_BirdsEye_Overview`: eye `(-3900, 4100, 3600)` -> look `(200, -150, 120)`
- Cleans up transient capture actor/target, logs `CAPTURE OK`, and calls `unreal.SystemLibrary.quit_editor()`.

- [ ] **Step 2: Run `scripts/capture-seles-shots.sh` and visually inspect all 8 UE5 Lumen PNGs**

Run:
```bash
chmod +x scripts/capture-seles-shots.sh
/Users/ganbold/projects/LoD/scripts/capture-seles-shots.sh
```
Inspect ALL 8 PNGs via `read_file`:
- Check brightness & shadow readability (must be bright, sunlit, inviting late afternoon — NEVER dim or muddy!).
- Check sky, horizon vista mountains, and dense valley treeline (zero bare brown hillsides or void edges!).
- Check terrain triplanar cliffs & height-blended cobble/grass transitions (zero UV stretching or grid tiling!).
- Check creek water, waterfall cascade, wildflowers, reeds, stepping stones, fallen leaves, Rodin supply cart & mossy stone walls, and daylight smoke/fire readability.

- [ ] **Step 3: Perform Closed-Loop Look-Dev Polish Pass (if any shot shows defects)**

If ANY of the 8 UE5 renders reveals darkness, blown highlights, floating props, seam gaps, weak water/smoke visibility, or visual awkwardness:
- Adjust the exact offending lighting/material/placement parameter (and keep `SelesVillageTests.cpp` synced if stage lighting constants change), re-build/re-seed, re-run `scripts/capture-seles-shots.sh`, and re-inspect the updated shots via `read_file` until all 8 frames pass production quality!

- [ ] **Step 4: Run full final verification suite & commit Task 6**

Run:
```bash
python3 -m unittest -v Content/Python/test_seles_assets.py Content/Python/test_synth_battle_skeletal.py
/Users/ganbold/projects/LoD/scripts/build.sh
/Users/ganbold/projects/LoD/scripts/seed-content.sh
/Users/ganbold/projects/LoD/scripts/test.sh Ascendant.Game.Seles+Ascendant.Game.Content+Ascendant.Game.Data.AnimSet+Ascendant.Game.Anim+Ascendant.Game.Field+Ascendant.Game.Battle.CinematicsAndArena
```
Expected: 100% PASS across every Python and UE automation test, `git diff Config/DefaultEngine.ini` empty.

Commit:
```bash
git add Content/Python/capture_seles_shots.py scripts/capture-seles-shots.sh Content/SourceArt/Seles/Previews/UE5_Shots/
# (plus any look-dev tuned files if touched in Step 3)
git commit -m "feat(seles): add real UE5 Metal RHI 8-camera capture tool and verify production look-dev shots"
```
