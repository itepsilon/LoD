# Seles Village AAA Visual Overhaul Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Elevate `/Game/Maps/L_SelesVillage` to AAA *Legend of Dragoon* visual quality via a 5-layer vertex-blended & slope-masked terrain master shader, real animated volumetric smoke plumes / roof flames / drifting embers, 6 new/upgraded Hyper3D Rodin 2K PBR hero & foliage assets, dense wind-swaying grass/fern/boulder/rubble dressing, volumetric dusk clouds & sunset godrays, shoreline-foam creek water, and iconic *Legend of Dragoon* landmarks (glowing Save Point, white `Burn Out` chest, graveyard Stardust glint).

**Architecture:** Blender scripts (`build_seles_world.py`, `build_seles_dressing.py`, `prepare_seles_hero_asset.py`) export unit-scale `.glb` meshes (including linear `FLOAT_COLOR` `COLOR_0` RGBA splat weights on `SM_Seles_Terrain`) and 2K PBR PNGs under `Content/SourceArt/Seles/`. `FSelesVillageLayout` drives `ASelesVillageStage` (adding Volumetric Clouds, Volumetric Fog, Sun Light Shafts, shadow-casting fire lights, animated 3D smoke/flame/ember meshes, LoD landmarks, ground dressing HISMs, and inner-tree trunk colliders), while `seed_seles_village.py` compiles all custom UE5 shaders (`M_Seles_TerrainMaster`, `M_Seles_Water`, `M_Seles_SmokePlume`, `M_Seles_FireFlame`, `M_Seles_Embers`, `M_Seles_SavePoint`, `M_Seles_Stardust`, wind-sway foliage) and saves `/Game/Maps/L_SelesVillage.umap`.

**Tech Stack:** Unreal Engine 5.8.4 (C++20, Lumen, Nanite, Volumetric Clouds, Volumetric Fog, MaterialEditingLibrary Python API), Blender 4.5.4 LTS (`/Applications/Blender.app`), Hyper3D Rodin MCP (`Gen-2.5-High`), `image-generator` subagent, Python 3 `unittest`, Git LFS.

## Global Constraints

- Coordinate contract: UE cm `(x, y, z)` (`+X = North`, `+Y = East`, `+Z = Up`, well at `(0,0,0)`) ↔ Blender meters `(x/100, -y/100, z/100)`; glTF export uses `export_yup=True`, `export_image_format="NONE"`.
- `SM_Seles_Terrain` uses 1 unified material slot (`M_Seles_TerrainMaster`) with linear `FLOAT_COLOR` RGBA `COLOR_0` splat weights (`R=DirtRoad, G=Cobble, B=ScorchedAsh, A=CliffRock`, residual=Grass) while keeping `sample_terrain_height_m` 100% identical to `FSelesVillageLayout::SampleTerrainHeightCm`.
- All 15 texture sample nodes inside `M_Seles_TerrainMaster` MUST set `sampler_source = unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS` (shared wrap sampler) to avoid Metal/SM5 per-material sampler limits.
- All translucent, additive, or WPO-animated meshes (`SM_Seles_CreekWater`, `SM_Seles_SmokePlume`, `SM_Seles_FireFlames`, `SM_Seles_EmberCloud`, `SM_Seles_StardustGlint`, `SM_Seles_GrassTuft`, `SM_Seles_FernBush`) MUST import with `build_nanite=False`; opaque architecture/terrain/boulders/trees/props use `build_nanite=True`.
- `bWarningsAsErrors = true` in `AscendantGame.Build.cs`; zero compiler or test warnings.
- Never expose signed Hyper3D Rodin download URLs anywhere — record only `display_url` (`https://hyper3d.ai/workspace/rodin/...`).
- Existing `/Game/Maps/L_SanctumApproach`, `/Game/Maps/L_BattleArena`, `Config/DefaultEngine.ini`, and all existing Sanctum/Battle tests remain 100% untouched and green.

---

## File Structure

- **Blender Source Art & Scripts (`Content/SourceArt/Seles/`)**
  - Modify `build_seles_world.py` — `200×200` unified 1-slot `SM_Seles_Terrain.glb` with linear `COLOR_0` RGBA splat weights, 2K `T_Seles_CliffRock_{BC,N,ORM}.png`, true OpenGL `+Y` normal maps (`ny = -dy`), and Milestone 1 dead-code cleanup.
  - Create `build_seles_dressing.py` — Generates 11 sculpted dressing & animated 3D VFX `.glb` meshes (`SM_Seles_{SmokePlume,FireFlames,EmberCloud,StardustGlint,GrassTuft,FernBush,CharredDebris,ArcheryTarget,WeaponRack,LogPile,PorchLantern}.glb`) + `T_Seles_VfxNoise.png` + dressing 2K PBR PNGs.
  - Modify `prepare_seles_hero_asset.py` — Add multi-user datablock copy guard before `transform_apply`, generate/normalize 6 Rodin 2K PBR assets (`SM_Seles_CottageShingled`, upgraded `SM_Seles_PineTree` & `SM_Seles_AutumnTree`, `SM_Seles_CliffBoulder`, `SM_Seles_SavePoint`, `SM_Seles_TreasureChest`).
  - Modify `render_seles_overview.py` — Factor `place_segment_chain`, render upgraded 4-panel `Previews/Seles_3D_Overview.png` matching all AAA polish assets.
- **Python Seeding & Tests (`Content/Python/`)**
  - Modify `test_seles_assets.py` — Validate unified 1-slot `COLOR_0` terrain, `Z >= 0.05 m` TimberGate clearance, all 6 new/upgraded Rodin assets, and all 11 dressing/VFX meshes & textures.
  - Modify `seed_seles_village.py` — Build `M_Seles_TerrainMaster`, upgraded `M_Seles_Water` (`DepthFade` foam + dual ripples), animated `M_Seles_{SmokePlume,FireFlame,Embers,Stardust}`, wind-sway `M_Seles_Foliage{Grass,Fern}`, glowing `M_Seles_{SavePoint,Lantern,CharredWood}`, import all 32 Seles meshes, and re-save `/Game/Maps/L_SelesVillage.umap`.
- **Unreal C++ (`Source/AscendantGame/`)**
  - Modify `Public/Field/SelesVillageLayout.h`, `Private/Field/SelesVillageLayout.cpp` — Add shingled cottages, cliff/creek boulders, grass/fern/debris scatter, training yard kit, porch lanterns, Save Point, Treasure Chest, Stardust glint, and inner-tree trunk colliders.
  - Modify `Public/Field/SelesVillageStage.h`, `Private/Field/SelesVillageStage.cpp` — Add `UVolumetricCloudComponent`, Volumetric Fog + Sun Light Shafts, filmic dusk PostProcess, animated 3D fire/smoke/ember meshes, Save Point & Stardust animations, porch lantern lights, dressing HISMs, and inner-tree `UCapsuleComponent` trunk blockers.
  - Modify `Private/Game/FieldPlayerController.cpp` — Reuse `IsSelesFieldWorld(GetWorld())` and clear `NearestInteractable = nullptr` on Seles OOB recovery.
  - Modify `Private/Tests/SelesVillageTests.cpp` — Verify all Milestone 2 polish layout, lighting/VFX, landmark, dressing, collision, and asset assertions.

---

### Task 1: Upgrade Terrain to Unified Vertex-Blended `200×200` Mesh + Build Dressing & Animated 3D VFX Meshes

**Files:**
- Modify: `Content/SourceArt/Seles/build_seles_world.py`
- Create: `Content/SourceArt/Seles/build_seles_dressing.py`
- Modify: `Content/Python/test_seles_assets.py`
- Generated outputs: updated `SM_Seles_Terrain.glb`, `T_Seles_CliffRock_{BC,N,ORM}.png`, refreshed OpenGL `_N.png` world textures, 11 dressing/VFX `.glb` meshes, `T_Seles_VfxNoise.png`, and dressing PBR PNGs under `Content/SourceArt/Seles/{Meshes,Textures}/`.

**Interfaces:**
- Consumes: `build_seles_world.py::sample_terrain_height_m`, `CREEK_POINTS_UE_M`, `BUILDING_PADS_UE_M`, road/square/graveyard geometry helpers.
- Produces:
  - `SM_Seles_Terrain.glb` (1 material slot `M_Seles_TerrainMaster`, `COLOR_0` RGBA vertex weights `R=DirtRoad, G=Cobble, B=ScorchedAsh, A=CliffRock`, `<= 95k` tris, exact same `sample_terrain_height_m` elevation!)
  - 11 dressing/VFX meshes (`SM_Seles_{SmokePlume,FireFlames,EmberCloud,StardustGlint,GrassTuft,FernBush,CharredDebris,ArcheryTarget,WeaponRack,LogPile,PorchLantern}.glb`) with matching 1-slot material names (`M_Seles_SmokePlume`, `M_Seles_FireFlame`, `M_Seles_Embers`, `M_Seles_Stardust`, `M_Seles_FoliageGrass`, `M_Seles_FoliageFern`, `M_Seles_CharredWood`, `M_Seles_ArcheryTarget`, `M_Seles_Wood`, `M_Seles_Wood`, `M_Seles_Lantern`).
  - `T_Seles_CliffRock_{BC,N,ORM}.png`, `T_Seles_VfxNoise.png` (tileable dual-channel FBM cloud/fire + soft radial spark mask), and `T_Seles_{FoliageGrass,FoliageFern,CharredWood,ArcheryTarget,Lantern}_{BC,N,ORM}.png`.

- [ ] **Step 1: Update `Content/Python/test_seles_assets.py` with failing tests for unified `COLOR_0` terrain, `Z >= 0.05` gate clearance, and all 11 dressing/VFX assets**

Update `WORLD_MESH_SPECS["SM_Seles_Terrain"]` to `(40000, 95000, 1, ("M_Seles_TerrainMaster",))`, add `T_Seles_CliffRock` to `WORLD_TEX_PREFIXES`, lower `SM_Seles_TimberGate` clearance check at line 195 from `0.30` to `0.05`, and add:
```python
DRESSING_VFX_MESH_SPECS: dict[str, tuple[int, int, str]] = {
    "SM_Seles_SmokePlume": (120, 4000, "M_Seles_SmokePlume"),
    "SM_Seles_FireFlames": (60, 2500, "M_Seles_FireFlame"),
    "SM_Seles_EmberCloud": (80, 2500, "M_Seles_Embers"),
    "SM_Seles_StardustGlint": (8, 500, "M_Seles_Stardust"),
    "SM_Seles_GrassTuft": (24, 900, "M_Seles_FoliageGrass"),
    "SM_Seles_FernBush": (60, 1800, "M_Seles_FoliageFern"),
    "SM_Seles_CharredDebris": (60, 2500, "M_Seles_CharredWood"),
    "SM_Seles_ArcheryTarget": (80, 2500, "M_Seles_ArcheryTarget"),
    "SM_Seles_WeaponRack": (80, 3000, "M_Seles_Wood"),
    "SM_Seles_LogPile": (100, 3500, "M_Seles_Wood"),
    "SM_Seles_PorchLantern": (60, 2500, "M_Seles_Lantern"),
}

DRESSING_TEX_PREFIXES = (
    "T_Seles_FoliageGrass",
    "T_Seles_FoliageFern",
    "T_Seles_CharredWood",
    "T_Seles_ArcheryTarget",
    "T_Seles_Lantern",
)
```
Add `test_terrain_has_rgba_vertex_splat_weights` reading `prim["attributes"]["COLOR_0"]` from `SM_Seles_Terrain.glb` and asserting `max(R) > 0.85`, `max(G) > 0.85`, `max(B) > 0.85`, `max(A) > 0.85`, and `mean(1 - clamp(R+G+B+A)) > 0.15`, plus `test_dressing_and_vfx_meshes_and_textures` asserting all 11 dressing/VFX GLBs, `T_Seles_VfxNoise.png`, and 15 dressing PBR PNGs!

- [ ] **Step 2: Run `python3 -m unittest Content/Python/test_seles_assets.py` to confirm RED failure**

Run: `python3 -m unittest Content/Python/test_seles_assets.py`
Expected: FAIL (`SM_Seles_Terrain` has 4 slots / missing `COLOR_0`, missing dressing/VFX meshes & `T_Seles_CliffRock`).

- [ ] **Step 3: Update `Content/SourceArt/Seles/build_seles_world.py`**

1. Remove unused `import sys` and unused `yy, xx, patch_sz` allocation in `FoliageAutumn` texture synthesis.
2. Fix `_height_to_normal`: change `ny = dy` to `ny = -dy` so all procedural normal maps follow true OpenGL `+Y` matching `flip_green_channel = True` in UE import.
3. Add 2K procedural `T_Seles_CliffRock_{BC,N,ORM}.png` (stratified mossy gray-brown mountain granite with horizontal strata fissures & moss pockets).
4. Upgrade `build_terrain` to `200 × 200` (`~80k` tris) with 1 material slot (`M_Seles_TerrainMaster`) and compute smooth linear `FLOAT_COLOR` (`POINT` domain) `SplatWeights` per vertex:
   - `R` (`DirtRoad`): smoothstep blend (`1.2 m` feather) around SE trail, village lanes, training yard, and North forest road
   - `G` (`Cobble`): smoothstep blend (`0.9 m` feather) around central square plaza, Manor porch apron, and stone graveyard stair treads
   - `B` (`ScorchedAsh`): smoothstep blend (`2.2 m` feather) around the 3 burned cottage pads (`(-15.5, -4.5)`, `(+12.5, +9.5)`, `(-3.5, +17.5)`)
   - `A` (`CliffRock`): smoothstep blend combining steep terrain gradient (`slope > 0.35`), outer rim cliff zone, and rocky creek banks (`d_creek < 3.6 m`)
   - Normalize sum when `R+G+B+A > 1.0` so residual Grass weight `= max(0, 1 - sum)` is well-behaved everywhere.
   - Keep `sample_terrain_height_m` formula **100% unchanged** so `FSelesVillageLayout::SampleTerrainHeightCm` maintains exact `0.01 cm` parity!
5. Update `export_static_glb` to pass `export_vertex_color="ACTIVE"` when the mesh has `color_attributes` (and `"NONE"` otherwise).

- [ ] **Step 4: Write `Content/SourceArt/Seles/build_seles_dressing.py`**

Generate all 11 dressing & animated 3D VFX `.glb` meshes + `T_Seles_VfxNoise.png` (1024² tileable RGB noise: `R` = large billowing FBM cloud noise, `G` = medium turbulent fire/ember streaks, `B` = sharp multi-cell spark dots) + 5 dressing PBR texture sets (`1024²` `BC/N/ORM`):
- `SM_Seles_SmokePlume`: 3 concentric/crossed tapered, gently twisting 12 m-tall curved smoke ribbons (`V = 0` at base → `V = 1` at top crown, `U` wrapping cleanly around each ribbon) so upward UV scrolling creates a lush volumetric curling smoke column.
- `SM_Seles_FireFlames`: 8 crossed/curved tapered flame-tongue cards nestled in a `2.6 m × 2.2 m × 2.4 m` hearth cluster (`V = 0` at hot ember base → `V = 1` at licking flame tips).
- `SM_Seles_EmberCloud`: 72 tiny varied diamond/quad ember billboards scattered in a `3.4 m` diameter × `9.5 m` tall rising cylinder with randomized `U` offsets and `V` height phase so scrolling creates organic rising sparks.
- `SM_Seles_StardustGlint`: 3 crossed diamond starlight cards (`0.55 m` diameter, centered at `Z = 0.28 m`) for the twinkling graveyard Stardust glint.
- `SM_Seles_GrassTuft`: 18 curved tapered grass blades in a natural `1.1 m` meadow clump (`Z = 0..0.52 m`, grounded at `Z = 0`, clean V gradient `0` root → `1` tip for wind-sway WPO!).
- `SM_Seles_FernBush`: Layered radial woodland fern fronds + small dark-leaf woody shrub twigs (`1.5 m` spread, `Z = 0..0.75 m`, grounded at `Z = 0`).
- `SM_Seles_CharredDebris`: Cluster of jagged splintered charred roof beams, tumbled burnt shingles, and charcoal rubble mound (`2.6 m × 2.0 m`, grounded at `Z = 0`).
- `SM_Seles_ArcheryTarget`: Tripod timber easel holding a braided straw circular bullseye target (`1.75 m` tall, grounded at `Z = 0`, painted red/cream concentric rings in `T_Seles_ArcheryTarget_BC.png`).
- `SM_Seles_WeaponRack`: Rustic timber sparring rack holding 3 wooden practice swords & spear shafts (`1.9 m` wide × `1.45 m` tall).
- `SM_Seles_LogPile`: Stacked split timber firewood logs braced between 4 wooden stakes (`2.6 m × 1.3 m × 1.1 m`).
- `SM_Seles_PorchLantern`: Wrought-iron wall/post hook bracket with caged hexagonal glass lantern (`0.75 m` tall, grounded base or centered cleanly, bright warm amber glass regions in `T_Seles_Lantern_BC.png` for emissive mask!).

- [ ] **Step 5: Run Blender generators and verify Python tests pass (GREEN)**

Run:
```bash
/Applications/Blender.app/Contents/MacOS/Blender --background --python Content/SourceArt/Seles/build_seles_world.py
/Applications/Blender.app/Contents/MacOS/Blender --background --python Content/SourceArt/Seles/build_seles_dressing.py
python3 -m unittest -v Content/Python/test_seles_assets.py Content/Python/test_synth_battle_skeletal.py
```
Expected: ALL tests PASS (0 inverted normals, `COLOR_0` RGBA weights verified on `SM_Seles_Terrain`, all 11 dressing/VFX meshes & textures verified).

- [ ] **Step 6: Commit Task 1**

```bash
git add Content/SourceArt/Seles/build_seles_world.py Content/SourceArt/Seles/build_seles_dressing.py Content/SourceArt/Seles/Meshes/ Content/SourceArt/Seles/Textures/ Content/SourceArt/Seles/Seles_World.blend Content/Python/test_seles_assets.py
git commit -m "feat(seles): upgrade terrain to 200x200 vertex-blended mesh and add dressing & 3D VFX meshes"
```

---

### Task 2: Generate 6 Hyper3D Rodin 2K PBR Hero & Foliage Assets + Render Upgraded 3D Overview

**Files:**
- Modify: `Content/SourceArt/Seles/prepare_seles_hero_asset.py` (add multi-user datablock copy guard before `transform_apply`)
- Modify: `Content/SourceArt/Seles/render_seles_overview.py` (factor `place_segment_chain`, add vertex-color terrain preview blend + all 6 new Rodin assets + dressing kit)
- Modify: `Content/Python/test_seles_assets.py` (update `SM_Seles_PineTree` & `SM_Seles_AutumnTree` to 1-slot Rodin specs + add `SM_Seles_CottageShingled`, `SM_Seles_CliffBoulder`, `SM_Seles_SavePoint`, `SM_Seles_TreasureChest` + their 2K textures!)
- Generated outputs: 6 `.glb` meshes + 18 2K PBR PNGs under `Content/SourceArt/Seles/{Meshes,Textures}/` + refreshed `Content/SourceArt/Seles/Previews/Seles_3D_Overview.png`.

**Interfaces:**
- Consumes: `Content/SourceArt/Seles/Concept/Seles_Overview_Concept.jpg`, `prepare_seles_hero_asset.py`, `build_seles_world.py`.
- Produces:
  - `SM_Seles_CottageShingled` (`M_Seles_CottageShingled`, `6.4 m` tall, front facing Blender `-Y`)
  - Upgraded `SM_Seles_PineTree` (`M_Seles_PineTree`, `10.5 m` tall, organic sculpted spruce/pine)
  - Upgraded `SM_Seles_AutumnTree` (`M_Seles_AutumnTree`, `8.5 m` tall, organic golden-amber broadleaf)
  - `SM_Seles_CliffBoulder` (`M_Seles_CliffBoulder`, `2.8 m` tall, mossy stratified granite rock)
  - `SM_Seles_SavePoint` (`M_Seles_SavePoint`, `2.6 m` tall, iconic LoD crystalline blue beacon on stone pedestal)
  - `SM_Seles_TreasureChest` (`M_Seles_TreasureChest`, `1.1 m` tall, iconic LoD white-ivory & silver arched chest)

- [ ] **Step 1: Update `Content/Python/test_seles_assets.py` with failing tests for the 6 new/upgraded Rodin assets**

Move `SM_Seles_PineTree` and `SM_Seles_AutumnTree` from procedural `WORLD_MESH_SPECS` into `HERO_MESH_SPECS` (1 slot each: `M_Seles_PineTree`, `M_Seles_AutumnTree`, `4000–16000` tris), and add `SM_Seles_CottageShingled`, `SM_Seles_CliffBoulder`, `SM_Seles_SavePoint`, `SM_Seles_TreasureChest` + their 6 texture prefixes (`T_Seles_CottageShingled`, `T_Seles_PineTree`, `T_Seles_AutumnTree`, `T_Seles_CliffBoulder`, `T_Seles_SavePoint`, `T_Seles_TreasureChest`).

- [ ] **Step 2: Run `python3 -m unittest Content/Python/test_seles_assets.py` to confirm RED failure**

Run: `python3 -m unittest Content/Python/test_seles_assets.py`
Expected: FAIL (missing `SM_Seles_CottageShingled.glb`, `SM_Seles_CliffBoulder.glb`, `SM_Seles_SavePoint.glb`, `SM_Seles_TreasureChest.glb`, and 2K `T_Seles_PineTree`/`AutumnTree`).

- [ ] **Step 3: Guard multi-user datablocks in `prepare_seles_hero_asset.py` and generate all 6 assets via `image-generator` → Hyper3D Rodin (`Gen-2.5-High`) → Blender normalization**

1. Add `if m.data.users > 1: m.data = m.data.copy()` before `transform_apply` in `prepare_seles_hero_asset.py`.
2. Generate 6 clean isolated studio-white concept renders via parallel `image-generator` subagents matching `Seles_Overview_Concept.jpg` and *Legend of Dragoon* art direction.
3. Upload all 6 concepts to Hyper3D Rodin and run `rodin_generate` (`Gen-2.5-High`, `texture_delight=true`, `material="PBR"`, `geometry_file_format="glb"`) in parallel into `/Users/ganbold/.gemini/antigravity/brain/65d3e8e7-0593-4b92-b863-5534462b8059/scratch/seles_rodin_v2/`. NEVER expose signed download URLs anywhere — record only `display_url`.
4. Run `prepare_seles_hero_asset.py` on all 6 meshes (`CottageShingled` `6.4 m` / `14k` tris, `PineTree` `10.5 m` / `9k` tris, `AutumnTree` `8.5 m` / `9k` tris, `CliffBoulder` `2.8 m` / `4.5k` tris, `SavePoint` `2.6 m` / `6k` tris, `TreasureChest` `1.1 m` / `4.5k` tris).

- [ ] **Step 4: Update `render_seles_overview.py` (with `place_segment_chain`), render & visually inspect `Seles_3D_Overview.png`, and verify Python tests pass (GREEN)**

Run:
```bash
/Applications/Blender.app/Contents/MacOS/Blender --background --python Content/SourceArt/Seles/render_seles_overview.py
python3 -m unittest -v Content/Python/test_seles_assets.py Content/Python/test_synth_battle_skeletal.py
```
Inspect `Content/SourceArt/Seles/Previews/Seles_3D_Overview.png` via `read_file` to confirm every new Rodin building, tree, boulder, Save Point, chest, and ground dressing piece sits grounded with zero floating or awkward rotation.

- [ ] **Step 5: Commit Task 2**

```bash
git add Content/SourceArt/Seles/prepare_seles_hero_asset.py Content/SourceArt/Seles/render_seles_overview.py Content/SourceArt/Seles/Meshes/ Content/SourceArt/Seles/Textures/ Content/SourceArt/Seles/Previews/Seles_3D_Overview.png Content/Python/test_seles_assets.py
git commit -m "feat(seles): generate 6 Rodin 2K PBR polish assets (shingled cottage, trees, boulders, Save Point, chest)"
```

---

### Task 3: Expand `FSelesVillageLayout` with Polish Placements & Clean Up `FieldPlayerController`

**Files:**
- Modify: `Source/AscendantGame/Public/Field/SelesVillageLayout.h`
- Modify: `Source/AscendantGame/Private/Field/SelesVillageLayout.cpp`
- Modify: `Source/AscendantGame/Private/Game/FieldPlayerController.cpp`
- Modify: `Source/AscendantGame/Private/Tests/SelesVillageTests.cpp`

**Interfaces:**
- Consumes: Exact landmark bounds & placements verified in Task 2 (`render_seles_overview.py` / `task-2-report.md`).
- Produces:
  - `struct FSelesTrunkColliderSpec { FVector Location; float Radius; float HalfHeight; };`
  - Extended `FSelesVillagePlacement` with `ShingledCottages`, `CliffBoulders`, `GrassTufts`, `FernBushes`, `CharredDebris`, `ArcheryTargets`, `PorchLanterns`, `TreeTrunkBlockers`, `WeaponRackTransform`, `LogPileTransform`, `SavePointTransform`, `TreasureChestTransform`, `StardustTransform`, `LanternLightLocations`.

- [ ] **Step 1: Extend `SelesVillageLayout.h` & `SelesVillageLayout.cpp`**

1. Split the 3 intact cottages cleanly: keep 1 thatched cottage (`IntactCottages`: NW-Center `(+1150, -650)`) and place 2 shingled cottages (`ShingledCottages`: NE Creek `(+2300, +2050)` & East Creek `(+1150, +2750)`), keeping total intact cottages = `3` (`IntactCottages.Num() + ShingledCottages.Num() == 3`)!
2. Guard `BurnPhaseOffsets[BurnIdx % UE_ARRAY_COUNT(BurnPhaseOffsets)]`.
3. Add deterministic grounded transforms for:
   - `SavePointTransform` at `(-1050, +1350, Z)`, `Yaw = -135°`
   - `TreasureChestTransform` at `(-1080, -780, Z)`, `Yaw = +30°`
   - `StardustTransform` at `(+2410, -2420, Z + 42)` (in front of 3rd graveyard headstone)
   - `WeaponRackTransform` at `(+3350, -520, Z)` & `LogPileTransform` at `(+3420, +180, Z)` & 2 `ArcheryTargets` along Master Tasman's north palisade
   - 3 `PorchLanterns` + `LanternLightLocations` (Mayor Plos porch, central well canopy, SE gate post)
   - ~45 `CliffBoulders` framing the NW cliff behind the graveyard oak, flanking graveyard steps, lining the East canyon rim, and dotting the creek banks/bed (keeping footbridge deck & walking paths 100% clear!)
   - ~260 `GrassTufts` & ~95 `FernBushes` deterministically scattered (fixed LCG seed!) hugging road borders, cottage foundation perimeters, fence lines, graveyard grass, and creek banks (explicitly excluding center cobble square, footbridge deck, and burned ash interiors!)
   - ~36 `CharredDebris` clusters around the 3 burned cottage perimeters
   - `TreeTrunkBlockers` (`Radius = 42 cm, HalfHeight = 220 cm`) for every inner walkable-zone pine and autumn tree (`X ∈ [-4200, 4400]`, `Y ∈ [-4000, 4200]`)!

- [ ] **Step 2: Apply Milestone 1 minor cleanups in `Source/AscendantGame/Private/Game/FieldPlayerController.cpp`**

In `StepFieldWorld()`: replace inline `GetAuthGameMode<ASelesFieldGameMode>()` check with `IsSelesFieldWorld(GetWorld())`, clear `NearestInteractable = nullptr` on Seles OOB recovery, and ensure OOB teleport pitch matches `-12.0` cleanly.

- [ ] **Step 3: Update `Ascendant.Game.Seles.Layout` in `SelesVillageTests.cpp`**

Assert `IntactCottages.Num() == 1`, `ShingledCottages.Num() == 2`, `CliffBoulders.Num() >= 35`, `GrassTufts.Num() >= 200`, `FernBushes.Num() >= 70`, `CharredDebris.Num() >= 25`, `ArcheryTargets.Num() == 2`, `PorchLanterns.Num() == 3`, `TreeTrunkBlockers.Num() >= 6`, Save Point / Chest / Stardust inside playable bounds, and right gate-post bottom Z + local Y symmetry!

- [ ] **Step 4: Build and run `Ascendant.Game.Seles.Layout` + `Ascendant.Game.Field`**

Run:
```bash
/Users/ganbold/projects/LoD/scripts/build.sh
/Users/ganbold/projects/LoD/scripts/test.sh Ascendant.Game.Seles.Layout+Ascendant.Game.Field
```
Expected: `Result: Succeeded` (0 warnings) and `PASS: all 'Ascendant.Game.Seles.Layout+Ascendant.Game.Field' tests passed`.

- [ ] **Step 5: Commit Task 3**

```bash
git add Source/AscendantGame/Public/Field/SelesVillageLayout.h Source/AscendantGame/Private/Field/SelesVillageLayout.cpp Source/AscendantGame/Private/Game/FieldPlayerController.cpp Source/AscendantGame/Private/Tests/SelesVillageTests.cpp
git commit -m "feat(seles): expand FSelesVillageLayout with polish dressing, landmarks, boulders, and tree trunk colliders"
```

---

### Task 4: Overhaul `ASelesVillageStage` — Volumetric Clouds/Fog/Godrays, Animated Fire/Smoke/Embers, Landmarks & Dressing HISMs

**Files:**
- Modify: `Source/AscendantGame/Public/Field/SelesVillageStage.h`
- Modify: `Source/AscendantGame/Private/Field/SelesVillageStage.cpp`
- Modify: `Source/AscendantGame/Private/Tests/SelesVillageTests.cpp`

**Interfaces:**
- Consumes: Extended `FSelesVillagePlacement` from Task 3; UE built-in `/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst`; authored meshes `/Game/Environment/Seles/Meshes/SM_Seles_*`.
- Produces: Upgraded `ASelesVillageStage` with `VolumetricCloud`, `VolumetricFog`, Sun Light Shafts, shadow-casting fire lights, 3 animated `SmokePlumeMeshes`/`FireFlameMeshes`/`EmberCloudMeshes`, bobbing `SavePointComp` + `SavePointLight`, `TreasureChestComp`, twinkling `StardustGlintComp`, 3 `LanternLights`, 7 new dressing/landmark HISMs, and `TreeTrunkColliders` (`UCapsuleComponent` pool).

- [ ] **Step 1: Upgrade `SelesVillageStage.h` & `SelesVillageStage.cpp`**

1. Add `UVolumetricCloudComponent* VolumetricCloud` initialized with `/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst` (`LayerBottomAltitude = 4.5f`, `LayerHeight = 5.5f`).
2. Upgrade dusk lighting & atmosphere:
   - `SunLight`: `FRotator(-14.5, -52.0, 0.0)`, `Intensity = 8.2f`, `FLinearColor(1.0f, 0.56f, 0.24f)`, `bEnableLightShaftOcclusion = true`, `bEnableLightShaftBloom = true`, `BloomScale = 0.35f`, `BloomThreshold = 0.8f`.
   - `HeightFog`: `SetFogDensity(0.015f)`, `SetFogHeightFalloff(0.18f)`, `SetFogInscatteringColor(FLinearColor(0.58f, 0.34f, 0.18f))`, `SetStartDistance(650.0f)`, `SetVolumetricFog(true)`, `SetVolumetricFogScatteringDistribution(0.65f)`, `SetVolumetricFogExtinctionScale(0.95f)`.
   - `SkyLight`: `Intensity = 1.15f`, real-time capture enabled.
   - `PostProcess`: Filmic dusk tone curve (`FilmSlope = 0.90f`, `FilmToe = 0.58f`), subtle warm highlight / cool twilight shadow contrast (`ColorGain = FVector4(1.04, 0.98, 0.93, 1.0)`, `ColorGamma = FVector4(0.98, 0.97, 1.02, 1.0)`), `VignetteIntensity = 0.28f`, `BloomIntensity = 0.85f`, `BloomThreshold = 1.2f`.
3. Add animated 3D fire/smoke/ember mesh pools (`SmokePlumeMeshComps`, `FireFlameMeshComps`, `EmberCloudMeshComps` — 3 each, `NoCollision`, `SetCastShadow(false)`), resolving `SM_Seles_SmokePlume`, `SM_Seles_FireFlames`, `SM_Seles_EmberCloud` at each burn site! Keep `FireLights` casting dynamic shadows (`SetCastShadows(true)`, shared `SelesFireLightColor` constant!) and keep `SmokePlumeComps`/`EmberComps` Niagara pointers intact (inactive when our superior animated 3D smoke/ember meshes are loaded so zero generic `FountainLightweight` droplets appear!).
4. Add iconic LoD landmark & storytelling components:
   - `SavePointComp` (`SM_Seles_SavePoint`, blocking) + `SavePointLight` (cyan `RGB(0.22, 0.72, 1.0)`, pulsing smoothly in `Tick()` while `SavePointComp` gently rotates/bobs `±6 cm`!)
   - `TreasureChestComp` (`SM_Seles_TreasureChest`, blocking)
   - `StardustGlintComp` (`SM_Seles_StardustGlint`, `NoCollision`, softly pulsing scale & yaw in `Tick()`)
   - `WeaponRackComp` (`SM_Seles_WeaponRack`, blocking), `LogPileComp` (`SM_Seles_LogPile`, blocking)
   - 3 `LanternLights` (warm `RGB(1.0, 0.68, 0.32)`, `Intensity = 1200`, `AttenuationRadius = 520`, no shadow)
5. Add new HISMs:
   - Blocking: `ShingledCottagesHISM`, `CliffBouldersHISM`, `CharredDebrisHISM`, `ArcheryTargetsHISM`
   - `NoCollision`: `GrassTuftsHISM`, `FernBushesHISM`, `PorchLanternsHISM` (`GrassTuftsHISM` and `FernBushesHISM` disable cast shadows at distance or keep crisp close shadows)
   - Dynamic `TreeTrunkColliders` (`UCapsuleComponent` pool, `QueryAndPhysics`, `ECC_WorldStatic`, `ECR_Block`) populated from `InPlacement.TreeTrunkBlockers`!
6. Update `bUsingAuthoredMeshes` to check primary + new hero landmarks (`Terrain`, `Manor`, `Well`, `AncientTree`, `Footbridge`, `IntactCottage`, `ShingledCottage`, `BurnedCottage`, `TimberGate`, `CliffBoulder`, `SavePoint`, `TreasureChest`).

- [ ] **Step 2: Update `Ascendant.Game.Seles.Stage` in `SelesVillageTests.cpp`**

Verify `VolumetricCloud != nullptr`, `HeightFog->bEnableVolumetricFog == true`, `SunLight->bEnableLightShaftBloom == true`, 3 smoke/flame/ember mesh components visible, `SavePointComp` / `TreasureChestComp` / `StardustGlintComp` visible, `SavePoint` animates across `Tick(0.25f)`, `ShingledCottagesHISM` (`2`), `CliffBouldersHISM` (`>= 35`), `GrassTuftsHISM` (`>= 200`), `FernBushesHISM` (`>= 70`), `TreeTrunkColliders` (`>= 6` blocking capsules), and full idempotency on double `BuildFromLayout()`.

- [ ] **Step 3: Build and run `Ascendant.Game.Seles` tests**

Run:
```bash
/Users/ganbold/projects/LoD/scripts/build.sh
/Users/ganbold/projects/LoD/scripts/test.sh Ascendant.Game.Seles.Layout+Ascendant.Game.Seles.Stage+Ascendant.Game.Seles.HeroExploration
```
Expected: `Result: Succeeded` (0 warnings) and all 3 Seles suites PASS.

- [ ] **Step 4: Commit Task 4**

```bash
git add Source/AscendantGame/Public/Field/SelesVillageStage.h Source/AscendantGame/Private/Field/SelesVillageStage.cpp Source/AscendantGame/Private/Tests/SelesVillageTests.cpp
git commit -m "feat(seles): add volumetric clouds/fog/godrays, animated fire/smoke meshes, LoD landmarks, and dressing HISMs"
```

---

### Task 5: UE5 AAA Shaders & Seeder (`seed_seles_village.py`) + Full Double-Seed & Verification

**Files:**
- Modify: `Content/Python/seed_seles_village.py`
- Modify: `Source/AscendantGame/Private/Tests/SelesVillageTests.cpp` (update `Ascendant.Game.Seles.ContentAssets` for all 32 meshes, `M_Seles_TerrainMaster`, animated VFX materials, and unconditional `TestNotNull` checks)
- Generated outputs: updated `/Game/Environment/Seles/{Textures,Materials,Meshes}/` + `/Game/Maps/L_SelesVillage.umap`.

**Interfaces:**
- Consumes: All 32 `.glb` meshes in `Content/SourceArt/Seles/Meshes/`, all PBR PNGs + `T_Seles_VfxNoise.png` in `Content/SourceArt/Seles/Textures/`, `ASelesVillageStage`, `ASelesFieldGameMode`.
- Produces: Compiled UE5 AAA materials (`M_Seles_TerrainMaster`, `M_Seles_Water` v2, `M_Seles_SmokePlume`, `M_Seles_FireFlame`, `M_Seles_Embers`, `M_Seles_Stardust`, `M_Seles_FoliageGrass`, `M_Seles_FoliageFern`, `M_Seles_SavePoint`, `M_Seles_Lantern`, `M_Seles_CharredWood`, plus all hero PBR materials), all 32 imported StaticMeshes, and updated `/Game/Maps/L_SelesVillage.umap`.

- [ ] **Step 1: Upgrade `Content/Python/seed_seles_village.py` with AAA UE5 shaders & all 32 meshes**

Bump `MAT_RECIPE_VERSION = "seles_mat_v2"` and `MESH_RECIPE_VERSION = "seles_mesh_v2"` and implement:
1. **`_seed_seles_terrain_master_material(textures)` (`M_Seles_TerrainMaster`)**:
   - Uses `WorldPosition.XY * 0.0028` (world-aligned tiling!) for all 5 terrain layers (`Grass`, `DirtRoad`, `Cobble`, `ScorchedAsh`, `CliffRock`) with **`sampler_source = unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS`** on every `TextureSampleParameter2D` node!
   - Adds macro organic variation tint (`WorldPosition.XY * 0.00028` → `Noise` / `Sine` blend tinting Grass/Dirt `0.84..1.14`) so meadows look naturally painterly.
   - Reads `MaterialExpressionVertexColor` (`R=Dirt`, `G=Cobble`, `B=Ash`, `A=Cliff`) and blends `BaseColor`, `Normal`, and `ORM` (`AO/Roughness/Metallic`) across all 5 layers smoothly (`Grass → DirtRoad → Cobble → ScorchedAsh → CliffRock`).
   - Computes steep-slope cliff factor from `MaterialExpressionVertexNormalWS.B` (`1 - Clamp((NormalZ - 0.62) / 0.24, 0, 1)`) and takes `Max(VertexColor.A, SlopeFactor)` so every steep cliff face and creek bank automatically renders crisp mossy granite rock!
   - Recompile-checked (`recompile_material(mat)` returns 0 errors!).
2. **Upgraded `_seed_seles_water_material()` (`M_Seles_Water`)**:
   - Dual-octave counter-scrolling `Panner` normal ripples + **`MaterialExpressionDepthFade` (`FadeDistance = 28.0`)** shoreline foam blended with animated `T_Seles_VfxNoise` (`FoamMask = (1 - DepthFade) * Noise`) adding frothy warm-white creek foam around every rock and bank + depth absorption tint (`ShallowTint` → `DeepTint`).
3. **Animated 3D VFX Shaders** (all using `T_Seles_VfxNoise.png` + `Panner` + `Time` + `DepthFade`, zero shader errors):
   - **`M_Seles_SmokePlume`**: `BLEND_TRANSLUCENT`, `TwoSided = True`, `DepthFade(120 cm)`, dual upward-scrolling `T_Seles_VfxNoise.R` & `.G`, smooth `TexCoord.V` base/top fade envelope (`sin(pi * V)`), smoky warm-gray/dusk-amber tint catching sunset light, plus gentle `WorldPositionOffset` sinusoidal wind billow!
   - **`M_Seles_FireFlame`**: `BLEND_ADDITIVE`, `MSM_UNLIT`, `TwoSided = True`, `DepthFade(35 cm)`, fast upward-scrolling `T_Seles_VfxNoise.G`, vertical V hot-core (`(1.0, 0.88, 0.35)`) → orange-crimson tip (`(1.0, 0.22, 0.02)`) ramp × `Emissive = 10.0`, subtle WPO flicker!
   - **`M_Seles_Embers`**: `BLEND_ADDITIVE`, `MSM_UNLIT`, `TwoSided = True`, upward-scrolling `T_Seles_VfxNoise.B` sharp spark cells × bright orange-gold `(1.0, 0.45, 0.06) * 14.0`, gentle turbulent WPO sway!
   - **`M_Seles_Stardust`**: `BLEND_ADDITIVE`, `MSM_UNLIT`, `TwoSided = True`, radial soft star sparkle modulated by `Sine(Time)` pulsing pale gold-white `(1.0, 0.94, 0.68) * 12.0`!
4. **Wind-Sway Foliage & Emissive Landmark Shaders**:
   - `M_Seles_FoliageGrass`, `M_Seles_FoliageFern`: `TwoSided = True`, PBR `BC/N/ORM` + subtle `WorldPositionOffset` breeze sway scaled by `TexCoord.V` (roots pinned cleanly to ground, tips gently swaying!).
   - `M_Seles_SavePoint`: PBR `BC/N/ORM` + pulsing cyan-azure emissive (`(BC.B - BC.R)` gated × `Sine(Time)` pulse × `(0.15, 0.78, 1.0) * 6.0`) so the crystal beacon glows unmistakably like *The Legend of Dragoon*!
   - `M_Seles_Lantern`: PBR `BC/N/ORM` + warm amber glass emissive gated on bright warm pixels (`(1.0, 0.68, 0.24) * 8.0`).
   - `M_Seles_CharredWood`: PBR `BC/N/ORM` + faint smoldering orange ember glow on bright red/orange crevices.
5. **All 32 Meshes & `L_SelesVillage.umap`**:
   - Import all 32 meshes (`build_nanite=False` on 7 translucent/additive/WPO meshes: `CreekWater`, `SmokePlume`, `FireFlames`, `EmberCloud`, `StardustGlint`, `GrassTuft`, `FernBush`; `build_nanite=True` on all 25 opaque solid meshes; `CTF_USE_COMPLEX_AS_SIMPLE` on terrain, bridge, manor, cottages, well, boulders, fences, stone wall, props).
   - Also apply Milestone 1 minor cleanups in `seed_seles_village.py`: early `break` on exact name match in `_extract_imported_static_mesh`, and delete-before-reduplicate on bumped `VFX_RECIPE_VERSION`.
   - Re-save `/Game/Maps/L_SelesVillage.umap` with `ASelesFieldGameMode` and pre-placed `ASelesVillageStage`.

- [ ] **Step 2: Update `Ascendant.Game.Seles.ContentAssets` in `SelesVillageTests.cpp`**

Verify all 32 `/Game/Environment/Seles/Meshes/SM_Seles_*` meshes, `M_Seles_TerrainMaster`, `M_Seles_Water`, `M_Seles_SmokePlume`, `M_Seles_FireFlame`, `M_Seles_Embers`, `M_Seles_SavePoint`, `M_Seles_Stardust`, unconditional `TestNotNull` on smoke/ember/landmark components, `Stage->IsUsingAuthoredMeshes() == true`, and walkable line-trace collisions at spawn, footbridge, plaza, well, and Save Point.

- [ ] **Step 3: Build, double-seed, clean noise, and run ALL Python + Unreal verification suites**

Run:
```bash
/Users/ganbold/projects/LoD/scripts/build.sh
/Users/ganbold/projects/LoD/scripts/seed-content.sh
/Users/ganbold/projects/LoD/scripts/seed-content.sh
git checkout -- Content/Audio Content/Battle Content/Characters Content/Cinematics Content/Environment/AstralSanctum Content/Greybox Content/Maps/L_BattleArena.umap Content/Maps/L_SanctumApproach.umap Content/VFX Content/Weapons
python3 -m unittest -v Content/Python/test_seles_assets.py Content/Python/test_synth_battle_skeletal.py
/Users/ganbold/projects/LoD/scripts/test.sh Ascendant.Game.Seles+Ascendant.Game.Content+Ascendant.Game.Data.AnimSet+Ascendant.Game.Anim+Ascendant.Game.Field+Ascendant.Game.Battle.CinematicsAndArena
```
Expected: `SEED OK` twice (0 shader compile errors), ALL Python tests PASS, ALL Unreal tests PASS with 0 warnings/failures.

- [ ] **Step 4: Commit Task 5**

```bash
git add Content/Python/seed_seles_village.py Content/Environment/Seles/ Content/Maps/L_SelesVillage.umap Source/AscendantGame/Private/Tests/SelesVillageTests.cpp
git commit -m "feat(seles): add UE5 vertex-blended terrain, foam water, animated fire/smoke/ember shaders, and re-seed L_SelesVillage"
```
