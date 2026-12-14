# Seles Village Production Look-Dev & Environment Overhaul — Design Specification

- **Date:** 2026-12-13
- **Branch:** `feat/seles-aaa-polish` (extending `c165359` before merging into `main`)
- **Scope:** Visual Look-Dev & World Polish for `/Game/Maps/L_SelesVillage` (Approach A — Full Production Environment Overhaul + Closed-Loop UE5 Look-Dev)
- **Non-Goals / Guardrails:**
  - Do **not** modify `/Game/Maps/L_SanctumApproach`, `/Game/Maps/L_BattleArena`, `Config/DefaultEngine.ini`, or Battle/Sanctum C++ gameplay logic.
  - Do **not** add NPCs, interactive Save/Chest/Stardust gameplay loops, or audio systems in this milestone (kept cleanly decoupled for a future gameplay milestone).
  - Preserve analytical terrain height parity between `Content/SourceArt/Seles/build_seles_world.py::sample_terrain_height_m` and `FSelesVillageLayout::SampleTerrainHeightCm` (`<= 0.5 cm` error across all landmark checkpoints and walkable slopes `<= 25°`).

---

## 1. Problem Diagnosis & Visual Benchmark

Inspecting the live Unreal Engine 5.8 viewport configuration ([SelesVillageStage.cpp](file:///Users/ganbold/projects/LoD/Source/AscendantGame/Private/Field/SelesVillageStage.cpp), [DefaultEngine.ini](file:///Users/ganbold/projects/LoD/Config/DefaultEngine.ini)), shader graphs ([seed_seles_village.py](file:///Users/ganbold/projects/LoD/Content/Python/seed_seles_village.py)), and preview render ([Seles_3D_Overview.png](file:///Users/ganbold/projects/LoD/Content/SourceArt/Seles/Previews/Seles_3D_Overview.png)) identified five root causes preventing Seles Village from reading as a production-ready *The Legend of Dragoon* environment:

1. **Dark Exposure & Crushed Shadows:** `DefaultEngine.ini` sets `r.DefaultFeature.AutoExposure.ExtendDefaultLuminanceRange=True`, which turns `AutoExposureMinBrightness = 0.5` into an EV100 floor that blocks the camera from lifting shaded areas. Combined with `-14.5°` low sun pitch, deep orange sun color `(1.0, 0.56, 0.24)`, black `SkyLight` lower hemisphere, `FilmToe = 0.58`, dark `HeightFog` (`0.015` density / brown inscattering / `0.95` volumetric extinction), and low-albedo procedural grass/dirt textures, shaded building walls and terrain read overly dark.
2. **Bare Horizon & Stretched Cliff Hills:** The `132 m × 132 m` terrain ends abruptly with no outer mountain vista, steep perimeter slopes use XY-only planar UVs in `M_Seles_TerrainMaster` (causing vertical texture stretching), and hillsides are sparsely treed.
3. **Uniform Terrain Tiling & Flat Creek:** `M_Seles_TerrainMaster` blends layers linearly without height modulation or multi-scale tiling breakup, making the cobblestone plaza circular and repetitive; the creek uses coarse polyline segments without riverbed rock/reed framing or a northern cascade.
4. **Remaining Boxy Procedural Props & Sparse Grounding:** `SM_Seles_VillageClutter` (supply cart) and `SM_Seles_StoneWall` look visibly boxy alongside the Hyper3D Rodin cottages, and intact buildings need denser meadow wildflowers, stepping stones, foundation rock skirts, and fallen autumn leaf scatter.
5. **No Real UE5 Render Verification:** Prior verification relied on offline Blender Cycles renders rather than actual UE5.8 Metal RHI Lumen + SkyAtmosphere + PostProcess frames, allowing engine-specific lighting/exposure darkness to go undetected.

**Target Art Direction:** **Bright, Luminous Warm Golden Late-Afternoon** (classic *The Legend of Dragoon* Seles right after the Sandora raid): crisp sunlit emerald-olive highland meadows, bright sky-blue-to-warm-gold atmosphere with airy clouds, glowing subsurface-lit foliage, vibrant sunlit timber/plaster cottages, sparkling translucent turquoise creek with a northern cliff waterfall, and high-contrast glowing flames and sunlit silver-ochre smoke plumes rising cleanly against the bright afternoon sky.

---

## 2. Pillar 1 — Bright Golden Late-Afternoon Lighting, Sky & Exposure (`ASelesVillageStage`)

All atmosphere, lighting, and grading parameters in `Source/AscendantGame/Private/Field/SelesVillageStage.cpp` are recalibrated as follows:

| Component | Property | Previous (Dark Dusk) | New (Bright Golden Afternoon) |
|---|---|---|---|
| `SunLight` | `RelativeRotation` | `(-14.5, -52.0, 0.0)` | **`(-35.0, -44.0, 0.0)`** |
| `SunLight` | `Intensity` | `8.2f` | **`12.8f`** |
| `SunLight` | `LightColor` | `(1.0, 0.56, 0.24)` | **`(1.0, 0.89, 0.73)`** |
| `SunLight` | `IndirectLightingIntensity` | `1.0f` (default) | **`1.6f`** |
| `SunLight` | `LightShaftOcclusion` / `Bloom` | `true` / `true`, `Scale=0.35`, `Thresh=0.8` | **`true` / `true`, `Scale=0.14`, `Thresh=1.25`** |
| `SkyLight` | `Intensity` | `1.15f` | **`2.0f`** |
| `SkyLight` | `bRealTimeCapture` | `true` | **`true`** |
| `SkyLight` | `bLowerHemisphereIsSolidColor` / `Color` | default `(0, 0, 0)` | **`true` / `(0.28, 0.27, 0.22)`** |
| `VolumetricCloud` | `LayerBottomAltitude` / `LayerHeight` | `4.5 km` / `5.5 km` | **`7.0 km` / `4.0 km`** |
| `HeightFog` | `FogDensity` / `HeightFalloff` | `0.015f` / `0.18f` | **`0.0028f` / `0.16f`** |
| `HeightFog` | `StartDistance` | `650.0f` | **`2400.0f`** |
| `HeightFog` | `FogInscatteringColor` | `(0.58, 0.34, 0.18)` | **`(0.58, 0.72, 0.90)`** |
| `HeightFog` | `VolumetricFog` (`Scattering` / `Extinction`) | `true` (`0.65` / `0.95`) | **`true` (`0.55` / `0.22`)`** |
| `PostProcess` | `AutoExposureMin` / `Max` / `Bias` | `0.5` / `1.5` / `+0.45` | **`-1.5` / `2.5` / `+0.55`** |
| `PostProcess` | `FilmSlope` / `FilmToe` | `0.90` / `0.58` | **`0.84` / `0.34`** |
| `PostProcess` | `ColorGain` | `(1.04, 0.98, 0.93, 1.0)` | **`(1.04, 1.02, 0.98, 1.0)`** |
| `PostProcess` | `ColorGamma` | `(0.98, 0.97, 1.02, 1.0)` | **`(1.03, 1.03, 1.02, 1.0)`** |
| `PostProcess` | `VignetteIntensity` | `0.28f` | **`0.08f`** |
| `PostProcess` | `BloomIntensity` / `Threshold` | `0.85f` / `1.2f` | **`0.45f` / `1.4f`** |
| `FireLights` | Base flicker / `AttenuationRadius` | `4600 ± 1850` / `1250` | **`6800 ± 2100` / `1400`** (still shadow-casting) |
| `LanternLights` | `Intensity` / `AttenuationRadius` | `1200` / `520` | **`1800` / `560`** |
| `SavePointLight` | Pulse intensity / `AttenuationRadius` | `1600 ± 500` / `600` | **`2600 ± 700` / `680`** |

**Base Texture Albedo Lift (`build_seles_world.py`):**
Lift overly dark procedural ground base colors so physical reflectance reads vibrantly under UE5 Lumen without crushing shadows:
- `T_Seles_Grass`: shift from deep shadowed green to sunlit highland emerald-olive (mean sRGB luminance lifted by ~`+35%`, retaining warm sunlit yellow-green tips and subtle mossy clover variation).
- `T_Seles_DirtRoad`: warm sunlit ochre-loam earth (mean sRGB luminance lifted by ~`+30%`).
- `T_Seles_Cobble`: bright sun-warmed pale grey-buff highland flagstone with warmer dusty mortar joints (lifted by ~`+25%`).
- `T_Seles_CliffRock`: sunlit highland granite with warm buff mineral streaks and crisp lichen patches (lifted by ~`+25%`).
- `T_Seles_Wood` & `T_Seles_Stone`: moderate `+15%` sunlit lift so split-rail fences, palisades, gravestones, and training props harmonize with the Rodin cottages.

---

## 3. Pillar 2 — Horizon Vista, Valley Forest, Master Terrain & Living Creek

### 3.1 Distant Mountain Vista Ring (`SM_Seles_VistaRing` + `M_Seles_VistaMountains`)
- Generated deterministically in `Content/SourceArt/Seles/build_seles_world.py` as a continuous outer annular mountain ring spanning inner radius `62 m` (tucked cleanly beneath the outer rim of `SM_Seles_Terrain` at `±66 m` with matching seam elevation) out to outer radius `360 m` (`720 m` diameter) with dramatic layered Endiness alpine ridges rising `28 m` to `125 m` above the village.
- Uses vertex color `COLOR_0` (`R = AlpineForestFactor`, `G = GraniteCliffFactor`, `B = SnowCapFactor`, `A = 1.0`) to drive `M_Seles_VistaMountains` (1-slot opaque Nanite mesh, `NoCollision`, and **`VistaRingComp->SetCastShadow(false)`** so distant 125 m mountain peaks never cast dark shadow bands over the sunlit village floor).
- `M_Seles_VistaMountains` blends sunlit distant forest evergreen, stratified granite rock, and sunlit pale snow ridges with atmospheric elevation blending — ensuring **zero visible terrain edges or horizon void** from any ground or aerial angle.

### 3.2 Master-Quality Terrain Shader (`M_Seles_TerrainMaster`)
Upgrades in `Content/Python/seed_seles_village.py`:
- **Dual-Axis Vertical Cliff Projection (`XZ` + `YZ`) & Cobble Stair Protection:** For the `CliffRock` layer (`BC`, `N`, `ORM`), project world-space `XZ` and `YZ` UVs (`WorldPosition * 0.0024`) and blend by `Clamp((abs(VertexNormalWS.X) - 0.35) / 0.30, 0, 1)`, eliminating vertical UV stretching on steep hillsides while staying inside Metal/SM5 sampler limits via shared `SSM_WRAP_WORLD_GROUP_SETTINGS` (18 texture parameter reads sharing 1 wrap sampler state). Modulate `slope_mask` by `(1.0 - Clamp(vcol.G * 2.0, 0, 1))` before `Max(vcol.A, slope_mask)` so vertical cobble stair risers and side cheek curbs (`vcol.G = 1.0`, `vcol.A = 0.0`) remain crisp stonework instead of `CliffRock` (and depress the terrain grid bed `-0.45 m` strictly beneath the 11 solid bevelled stone steps in `build_terrain()` to eliminate Z-fighting).
- **Height-Modulated Vertex Blending (`HeightLerp`):** Derive per-layer micro-height from each layer's existing `ORM.R` channel (no extra texture fetches) and compute sharp organic masks:
  $$\text{mask}_{\text{height}} = \text{Clamp}\!\left(\frac{(\text{vcol} \cdot 2 - 1) + (\text{layerHeight} - 0.48) \cdot 0.85}{0.32} + 0.5,\; 0,\; 1\right)$$
  Individual cobblestones now poke naturally through grass edges, dirt trails fray organically into turf, and granite rock ledges bite cleanly into hillside grass.
- **Dual-Scale Anti-Tiling Breakup:** Combine two octaves of sampler-free `NOISEFUNCTION_VALUE_ALU` world-space variation (macro `0.00024` + medium `0.0014`) modulating `Grass`, `DirtRoad`, and `Cobble` base color (`0.86..1.14`) and roughness (`±0.08`) so the cobblestone plaza and dirt roads show natural sunlit wear, damp creekside sheen, and zero repetitive grid tiling.

### 3.3 Dense Highland Forest & Subsurface-Lit Foliage
- **New Rodin Hero Tree:** `SM_Seles_SpruceTree` (Hyper3D Rodin `Gen-2.5-High`, 2K PBR, single slot `M_Seles_SpruceTree`, ~9k tris, lush full-bodied alpine spruce with dense layered boughs and flared root collar sunk `-0.12 m`) complementing `SM_Seles_PineTree` and `SM_Seles_AutumnTree`.
- **Dense Perimeter Framing:** Expand `FSelesVillageLayout` forest scatter to **~215 total valley trees** (~95 `SpruceTrees`, ~75 `PineTrees`, ~45 `AutumnTrees`) clothing all four valley slopes (North cliff ridge, West graveyard hills, East creek hills, and South perimeter framing) while preserving all playable village lanes, Manor/Graveyard sightlines, SE arrival trail, and the 54 inner-village `TreeTrunkBlockers` `UCapsuleComponent` colliders.
- **Subsurface-Lit Foliage Shaders (`seed_seles_village.py`):**
  - Ground foliage (`M_Seles_FoliageGrass`, `M_Seles_FoliageFern`, `M_Seles_CreekReeds`, `M_Seles_FallenLeaves`): switch from `MSM_DEFAULT_LIT` to **`MSM_TwoSidedFoliage`** with `MP_SUBSURFACE_COLOR = BaseColor * (0.68, 0.76, 0.42)` and gentle wind sway WPO (`build_nanite=False`); `M_Seles_WildflowerBush` uses a softer `(0.36, 0.44, 0.24)` subsurface tint so white/lavender/gold wildflower heads stay crisp and saturated in bright afternoon sun.
  - Canopy trees (`M_Seles_PineTree`, `M_Seles_SpruceTree`, `M_Seles_AutumnTree`, `M_Seles_AncientTree`): switch to **`MSM_Subsurface`** with leaf-masked `MP_SUBSURFACE_COLOR` (`Clamp((BC.G + BC.R*0.5 - BC.B*1.2) * 1.4, 0, 1) * BC * (0.45, 0.50, 0.28)`) so tree crowns catch warm golden afternoon backlight while trunks stay solid matte bark.

### 3.4 Living Mountain Creek & North Cliff Waterfall
- **Refined Creek Geometry (`build_seles_world.py`):** Smooth `SM_Seles_CreekWater` with 4× denser centripetal Catmull-Rom interpolation along `CREEK_POINTS_UE_M` (leaving `sample_terrain_height_m` **completely unchanged** so C++ height parity stays exact to `0.01 cm`), widening gently at the north plunge pool `(30 m, 38 m)` and curving gracefully beneath the footbridge.
- **Sparkling Mountain Stream Material (`M_Seles_Water`):** Set shallow/deep tints to sunlit highland turquoise-amber (`ShallowTint = (0.16, 0.48, 0.46)`, `DeepTint = (0.04, 0.20, 0.28)`), add subtle `MP_REFRACTION` (`1.04`), crisp `Specular = 0.82`, `Roughness = 0.05` on open water (`0.42` on frothy banks), `DepthFade(36 cm)` frothy whitewater shoreline foam, and dual-octave counter-scrolled FBM ripple normals (`water_v4`).
- **North Cliff Cascade / Waterfall (`SM_Seles_Waterfall` + `M_Seles_Waterfall`):** Generated in `build_seles_dressing.py` as a sculpted curved cascade ribbon + frothy plunge-pool splash collar positioned at the northern creek headwaters (`MakeGroundedTransform(3350.0, 4150.0, -148.0, 1.0, 46.0)` so its plunge foam apron sits at `Z = -44 cm` kissing the `-42 cm` creek surface) pouring down the rocky cliff face (`NoCollision`, `build_nanite=False`, `BLEND_TRANSLUCENT`, dual downward-scrolling foam streaks with `core_op` `0.56..0.94`, bright sunlit whitewater crests, and `DepthFade(60 cm)` soft edges).

---

## 4. Pillar 3 — Hero Prop Upgrades, Storytelling Grounding, Daylight VFX & UE5 Verification

### 4.1 Hyper3D Rodin 2K PBR Asset Upgrades (4 Total)
All 4 generated via `rodin_generate` (`tier="Gen-2.5-High"`, `texture_delight=true`, `mesh_mode="Raw"`, `geometry_file_format="glb"`), normalized through `prepare_seles_hero_asset.py` to single-slot PBR with 2048×2048 `{BC, N, ORM}` and baked Cycles AO (with slightly brighter AO floor `0.48 + 0.52 * AO` so crevices never turn black under afternoon lighting):

| Asset | Role | Target Tris | Material | Notes |
|---|---|---|---|---|
| `SM_Seles_SpruceTree` | New lush highland spruce | ~9,000 | `M_Seles_SpruceTree` | Full dense layered evergreen boughs, root collar `--sink-m 0.12` |
| `SM_Seles_VillageClutter` | Upgraded supply cart & barrels | ~8,000 | `M_Seles_VillageClutter` | Replaces dark boxy cart; weathered wooden wagon with grain sacks, oak barrels, rope crates (gate legacy cart export in `build_seles_world.py` behind `--legacy-props`) |
| `SM_Seles_StoneWall` | Upgraded mossy fieldstone wall | ~5,500 | `M_Seles_StoneWall` | Replaces blocky mortar wall; `3.60 m` rustic highland stacked-stone wall with mossy capstones (gate legacy wall export behind `--legacy-props`) |
| `SM_Seles_WildflowerBush` | New blooming meadow shrub | ~4,500 | `M_Seles_WildflowerBush` | Lush green leafy bush dotted with crisp white, buttercup-gold, and lavender wildflowers (`MSM_TwoSidedFoliage`, wind sway, `build_nanite=False`) |

*(Note: `build_seles_world.py` will unify `--legacy-trees` and `--legacy-props` so default execution never overwrites any Rodin-upgraded GLB: `SM_Seles_PineTree`, `SM_Seles_AutumnTree`, `SM_Seles_VillageClutter`, or `SM_Seles_StoneWall`.)*

### 4.2 New Procedural Dressing Meshes (`build_seles_dressing.py`)
| Asset | Material | Nanite / Collision | Visual Purpose |
|---|---|---|---|
| `SM_Seles_CreekReeds` | `M_Seles_CreekReeds` (`MSM_TwoSidedFoliage` + sway) | `False` / `NoCollision` | Swaying riverside cattails & tall sedge blades lining both creek banks (~85 instances) |
| `SM_Seles_SteppingStone` | `M_Seles_Stone` | `True` / `NoCollision` | Flat worn highland flagstones embedded `2–4 cm` proud along cottage entries, Manor front steps, well apron, and bridge approaches (~48 instances) |
| `SM_Seles_FallenLeaves` | `M_Seles_FallenLeaves` (3D cut-leaf cards, `BLEND_OPAQUE`, `MSM_TwoSidedFoliage`) | `False` / `NoCollision` | Scattered golden-amber autumn leaf drifts beneath the Ancient Oak, graveyard terrace, and autumn trees (~55 instances; uses standard `{BC, N, ORM}` 3-map pipeline) |
| `SM_Seles_Waterfall` | `M_Seles_Waterfall` (translucent scrolling cascade) | `False` / `NoCollision` | Animated northern cliff waterfall pouring into the creek headwaters |

### 4.3 Architectural Grounding & Daylight VFX Tuning
- **Storytelling Grounding (`SelesVillageLayout.cpp` + `SelesVillageStage.cpp`):**
  - Place `WildflowerBushes` (~65 instances: 22 curated flowerbed accents + 43 meadow scatters placed after forest trees with `>= 180 cm` trunk clearance) around Manor House, intact cottages, well border, and sunny meadow edges (keeping paths, stairs, and square clear).
  - Place `CreekReeds` (~85 instances) and expanded `CliffBoulders` (72 instances, adding creek-bank mossy river rocks and north waterfall boulders) seamlessly framing the entire creek.
  - Place `SteppingStones` (~48 instances) leading from the cobble square to the Manor porch, intact cottages, Save Point, and footbridge approaches.
  - Place `FallenLeaves` (~55 instances) drifting around the Ancient Oak roots, graveyard terrace, and autumn tree bases.
  - Boost meadow lushness: `GrassTufts` expanded from `260` to **`420`** instances and `FernBushes` from `95` to **`135`** instances with slightly richer scale variation (`0.85..1.45`) while preserving clear roads, square, and graveyard steps.
- **Daylight-Readable Raid VFX (`seed_seles_village.py`):**
  - `M_Seles_SmokePlume`: brighten smoke gradient to sunlit billowing silver-ash `(0.52, 0.50, 0.48)` → warm sunlit cream-ochre `(0.76, 0.68, 0.58)` with crisp opacity (`0.68`), `|dot(VertexNormalWS, CameraVectorWS)|^1.5` edge-softening (`smoke_v4`), and soft `DepthFade(120)` so all 3 smoke columns read dramatically against the bright blue late-afternoon sky.
  - `M_Seles_FireFlame`: boost core emissive intensity (`16.0`) with hotter incandescent yellow-white core `(1.0, 0.94, 0.52)` → deep vermilion tips `(1.0, 0.24, 0.02)` so flames pop vividly even in bright afternoon sunlight.
  - `M_Seles_Embers`: boost spark emissive (`20.0`) for crisp drifting golden sparks rising into the smoke plumes.

### 4.4 Closed-Loop Real UE5 Viewport Screenshot Verification
- **Capture Script:** Add `Content/Python/capture_seles_shots.py` and `scripts/capture-seles-shots.sh`.
- **Execution Architecture:** `scripts/capture-seles-shots.sh` preserves `Config/DefaultEngine.ini` via the same backup `trap` as [seed-content.sh](file:///Users/ganbold/projects/LoD/scripts/seed-content.sh), then launches `UnrealEditor` with Metal RHI (**without** `-NullRHI`) using `-RenderOffScreen -Unattended -NoSound -NoSplash -ResX=1600 -ResY=900 -ExecutePythonScript="$PROJECT_ROOT/Content/Python/capture_seles_shots.py"`. The script loads `/Game/Maps/L_SelesVillage`, confirms `ASelesVillageStage` is built, lets Lumen/SkyLight real-time capture settle across editor slate ticks, spawns a transient `ASceneCapture2D` (`CaptureSource = SCS_FinalToneCurveHDR`, `bCaptureEveryFrame = false`, `bCaptureOnMovement = false`, `1600×900` render target, `FOVAngle = 72°`), exports **8 deterministic PNGs** into `Content/SourceArt/Seles/Previews/UE5_Shots/`, and exits cleanly via `unreal.SystemLibrary.quit_editor()`:
  1. `01_SE_Gate_Arrival.png` — Hero spawn view approaching SE timber gate & footbridge
  2. `02_Bridge_To_Square.png` — Crossing the wooden footbridge toward Save Point, burning cottage & central square
  3. `03_Central_Square_Well.png` — Central stone well, Manor House, cobble plaza & distant mountains
  4. `04_Manor_And_Chest.png` — Close-medium view of Mayor Plos's Manor House, flowerbeds, stepping stones & `Burn Out` chest
  5. `05_Graveyard_AncientOak.png` — Looking up the stone graveyard steps toward the Ancient Oak, mossy walls, fallen leaves & Stardust
  6. `06_Training_Yard_NorthGate.png` — Master Tasman's training yard, archery targets, weapon rack, north gate & alpine backdrop
  7. `07_Creek_Waterfall_BurnSite.png` — NE creek bank, animated waterfall cascade, reeds, boulders & valley forest
  8. `08_BirdsEye_Overview.png` — Elevated panoramic view of the entire sunlit Seles valley & outer mountain vista ring
- **Error Handling & Resilience:**
  - Script fails loudly (non-zero exit + explicit log error) if `/Game/Maps/L_SelesVillage` fails to load, `ASelesVillageStage` is missing, any PNG is missing/empty, or frame luminance/contrast fails validation (`mean_srgb_luma` outside `[0.14, 0.88]` or `std_srgb_luma < 0.005`, catching blank/unrendered Metal buffers or blown-out exposure).
  - Temporary `ASceneCapture2D` and render target live in `/Engine/Transient` and are destroyed cleanly without dirtying `/Game/Maps/L_SelesVillage`.
- **Closed-Loop Look-Dev Gate:**
  - Every captured UE5 PNG is visually inspected via `read_file`.
  - Any detected visual defects (overly dark shadows, blown-out highlights, stretched cliff UVs, visible tiling, floating props, weak smoke/water readability, or bare horizon gaps) are fixed immediately and re-captured until all 8 frames pass.

---

## 5. Architecture & Component Summary

| Layer | Files Modified / Added | Key Responsibilities |
|---|---|---|
| Blender World & Dressing | `Content/SourceArt/Seles/build_seles_world.py`, `build_seles_dressing.py`, `prepare_seles_hero_asset.py`, `render_seles_overview.py` | Calibrated brighter world PBR albedos, `SM_Seles_VistaRing`, denser spline `SM_Seles_CreekWater`, `--legacy-props` overwrite guard, `CreekReeds`/`SteppingStone`/`FallenLeaves`/`Waterfall` GLBs + textures, AO floor `0.48` option |
| Hyper3D Rodin Assets | `Content/SourceArt/Seles/Meshes/SM_Seles_{SpruceTree,VillageClutter,StoneWall,WildflowerBush}.glb` + 2K `{BC,N,ORM}.png` | 4 new/upgraded 2K PBR hero prop & foliage assets |
| C++ Layout & Stage | `Source/AscendantGame/Public/Field/SelesVillageLayout.h`, `Private/Field/SelesVillageLayout.cpp`, `Public/Field/SelesVillageStage.h`, `Private/Field/SelesVillageStage.cpp` | Bright Golden Late-Afternoon lighting/exposure/sky/fog, `VistaRingComp`, `WaterfallComp`, `SpruceTreesHISM`, `WildflowerBushesHISM`, `CreekReedsHISM`, `SteppingStonesHISM`, `FallenLeavesHISM`, ~215 valley forest trees, richer ground dressing & storytelling vignettes |
| UE5 Seeder & Shaders | `Content/Python/seed_seles_village.py` | `MAT_RECIPE_VERSION="seles_mat_v3"`, `MESH_RECIPE_VERSION="seles_mesh_v3"`, triplanar cliff + height-blended anti-tiling `M_Seles_TerrainMaster`, `M_Seles_VistaMountains`, `M_Seles_Waterfall`, `M_Seles_CreekReeds`, `M_Seles_FallenLeaves`, dedicated 2K PBR `M_Seles_VillageClutter`/`M_Seles_StoneWall`/`M_Seles_SpruceTree`/`M_Seles_WildflowerBush`, `MSM_TwoSidedFoliage` / `MSM_Subsurface` foliage shaders, upgraded `M_Seles_Water` & daylight VFX, 39 total meshes |
| UE5 Look-Dev & Tests | `Content/Python/capture_seles_shots.py`, `scripts/capture-seles-shots.sh`, `Content/Python/test_seles_assets.py`, `Source/AscendantGame/Private/Tests/SelesVillageTests.cpp` | 8-angle real UE5 Lumen screenshot capture + visual look-dev loop, updated asset unit tests & C++ lighting/stage/content automation tests |

---

## 6. Verification & Acceptance Criteria

1. **Python Asset Integrity:** `python3 -m unittest Content/Python/test_seles_assets.py Content/Python/test_synth_battle_skeletal.py` — 100% pass covering all 39 meshes, vertex colors (`Terrain` + `VistaRing`), UV atlases, timber gate clearance, and texture resolutions.
2. **C++ Build & Idempotent Seeding:**
   - `scripts/build.sh` succeeds with 0 errors and 0 new warnings.
   - `scripts/seed-content.sh` succeeds twice consecutively (`SEED OK`, second pass fast cache hit, 0 shader compile errors).
3. **UE5 Automation Tests:** `scripts/test.sh Ascendant.Game.Seles+Ascendant.Game.Content+Ascendant.Game.Data.AnimSet+Ascendant.Game.Anim+Ascendant.Game.Field+Ascendant.Game.Battle.CinematicsAndArena` — 100% pass including updated Golden Late-Afternoon lighting/exposure/component assertions and zero regressions on Sanctum/Battle.
4. **Real UE5 Visual Acceptance:** All 8 `1600×900` Metal RHI Lumen renders in `Content/SourceArt/Seles/Previews/UE5_Shots/` visually inspected and verified bright, sunlit, balanced (no crushed dark shadows or washed-out highlights), horizon-sealed, non-tiling, grounded, and faithful to *The Legend of Dragoon*'s Seles Village.
