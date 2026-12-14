# Ascendant — Design Spec: Seles Village AAA Visual Overhaul (*Legend of Dragoon* Polish)

**Date:** 2026-12-13
**Branch:** `feat/seles-aaa-polish`
**Target:** Unreal Engine 5.8.4 (Lumen, Nanite, Volumetric Fog & Clouds), Blender 4.5.4 LTS (`/Applications/Blender.app`), Hyper3D Rodin MCP (`Gen-2.5-High`)
**Visual Reference:** [Seles_Overview_Concept.jpg](../../../Content/SourceArt/Seles/Concept/Seles_Overview_Concept.jpg)

---

## 1. Goal

Elevate `/Game/Maps/L_SelesVillage` from its clean Milestone 1 blockout-plus-hero state to **AAA *Legend of Dragoon* Remake visual quality** — eliminating hard polygon terrain seams, replacing placeholder `FountainLightweight` smoke/ember droplets with genuine animated curling smoke plumes and flickering roof flames, upgrading procedural foliage/cliffs to sculpted Hyper3D Rodin 2K PBR assets, adding dense wind-swaying grass/fern/boulder/rubble dressing, layering volumetric dusk clouds + godrays + shoreline-foam creek water, and adding iconic Seles *Legend of Dragoon* landmarks (glowing crystalline Save Point, white `Burn Out` treasure chest, twinkling graveyard Stardust glint, and shingled cottage architectural variety).

Existing `/Game/Maps/L_SanctumApproach`, `/Game/Maps/L_BattleArena`, `Config/DefaultEngine.ini`, and all existing Sanctum/Battle tests remain **100% untouched**.

---

## 2. The Five AAA Polish Pillars

### Pillar 1 — Seamless Vertex-Blended & Slope-Masked Terrain + Stratified Cliff Outcrops
- **Problem in Milestone 1**: `SM_Seles_Terrain` uses 4 discrete per-triangle material slots (`Grass`, `DirtRoad`, `Cobble`, `ScorchedAsh`), creating sawtooth polygon edges around the cobblestone square and dirt roads, while steep cliff faces stretch green grass vertically.
- **Solution**:
  1. **Unified Vertex-Color Terrain (`SM_Seles_Terrain`, 1 slot `M_Seles_TerrainMaster`)**:
     - Increase valley grid resolution to `200 × 200` (`~0.66 m` vertex spacing, ~`80k` tris) so road curves, creek banks, graveyard steps, and cobble edges are silky smooth while keeping exact analytical height parity with `FSelesVillageLayout::SampleTerrainHeightCm`.
     - Bake linear `FLOAT_COLOR` (`POINT` domain) RGBA vertex color attribute `SplatWeights` exported to glTF `COLOR_0` (`export_vertex_color='ACTIVE'`):
       - `R`: Dirt road & training yard weight (`smoothstep` feather `1.2 m`)
       - `G`: Central cobblestone square, manor porch apron, and graveyard steps (`smoothstep` feather `0.9 m`)
       - `B`: Scorched ash/soot rings around the 3 burned cottages (`smoothstep` feather `2.2 m`)
       - `A`: Cliff & rocky creek-bank weight (combines steep terrain slope + rim distance + creek bank corridor)
       - Residual `1 - clamp(R+G+B+A)` = lush mountain meadow grass.
     - Add 2K procedural mossy stratified granite texture set `T_Seles_CliffRock_{BC,N,ORM}.png` and fix `_height_to_normal` (`ny = -dy`) so all procedural Seles normal maps follow consistent OpenGL `+Y` matching `flip_green_channel = True` in `seed_battle_content.py`.
  2. **UE5 Master Terrain Shader (`M_Seles_TerrainMaster`)**:
     - Samples `T_Seles_Grass`, `T_Seles_DirtRoad`, `T_Seles_Cobble`, `T_Seles_ScorchedAsh`, and `T_Seles_CliffRock` using world-aligned XY UVs (`WorldPosition.XY * Scale`, `0.0022`–`0.0035` tiling — crisp close-up texel density everywhere with zero UV stretching!). All 15 texture sample nodes MUST set `sampler_source = SSM_WRAP_WORLD_GROUP_SETTINGS` (shared wrap sampler) to avoid hitting Metal/SM5 per-material sampler limits.
     - Adds a **macro organic variation tint** (`WorldPosition.XY * 0.00028` low-frequency color modulation) on grass & dirt so meadow fields break up naturally into warm dusk greens, dry olive patches, and shadowed moss.
     - Blends all 5 layers smoothly via `VertexColor` (`R/G/B/A`) **plus automatic `VertexNormalWS.Z` steep-slope granite cliff override** (`1 - smoothstep(0.62, 0.86, NormalWS.Z)`) so every steep hill face and creek cut exposes fractured mossy rock!
     - Modulates layer transitions with cobblestone/rock AO height contrast so cobble edges organically peek out of packed earth instead of linear airbrush gradients.
  3. **Stratified Granite Cliff Outcrops & Creek Boulders (`SM_Seles_CliffBoulder`, Hyper3D Rodin)**:
     - Placed across ~`45` instanced transforms (`CliffBouldersHISM`) framing the NW cliff behind the graveyard oak, flanking the graveyard stone steps, jutting out of the East canyon wall, and lining the rocky mountain creek bed & banks!

### Pillar 2 — Real Animated Billowing Smoke Plumes, Flickering Roof Flames & Drifting Embers
- **Problem in Milestone 1**: `NS_Seles_SmokePlume` and `NS_Seles_Embers` are uncustomized copies of `/Niagara/DefaultAssets/Templates/Systems/FountainLightweight`, rendering generic bright fountain droplets rather than curling village fire smoke.
- **Solution**:
  - Replace the visual fire/smoke emitters on the 3 burned cottages with **purpose-built volumetric animated 3D VFX meshes + UE5 animated shaders** (visible immediately in both Unreal Editor Viewport AND PIE with zero blue fountain dots!), while keeping the 3 `UNiagaraComponent` hooks cleanly suppressed/optional so no generic fountain dots leak:
    1. **`SM_Seles_SmokePlume` + `M_Seles_SmokePlume`** (`BLEND_TRANSLUCENT`, `TwoSided = True`, `TLM_VolumetricNonDirectional` / `TLM_Surface`):
       - Sculpted tapered, organically twisted 12 m-tall layered smoke-column ribbons with smooth `0..1` vertical V gradient (transparent at base & top crown, dense mid-plume) and dual-octave upward-scrolling soft FBM cloud noise texture (`T_Seles_VfxNoise.png`) + `WorldPositionOffset` gentle dusk-wind drift + `DepthFade` (`FadeDistance = 120 cm`) so smoke curls seamlessly out of the collapsed rafters into the amber sky!
       - Tinted warm smoky charcoal-taupe catching golden sunset rim light.
    2. **`SM_Seles_FireFlames` + `M_Seles_FireFlame`** (`BLEND_ADDITIVE`, `EM_Unlit`, `TwoSided = True`):
       - Crossed & curved layered flame-tongue mesh cluster nestled inside each burned cottage's roof cavity (`Z + 120..260 cm`), driven by fast upward-scrolling dual-octave noise UV distortion + warm white-gold core to deep crimson-orange tip color ramp (`Emissive = 8–14`) + `WorldPositionOffset` rapid flicker flutter + `DepthFade` (`35 cm`).
    3. **`SM_Seles_EmberCloud` + `M_Seles_Embers`** (`BLEND_ADDITIVE`, `EM_Unlit`, `TwoSided = True`):
       - Rising cylindrical cloud of 60+ tiny varied spark quads ascending `6–10 m` above each burned cottage with upward-scrolling radial spark mask + turbulent sine sway in `WorldPositionOffset`, creating warm glowing orange fire-embers drifting continuously into the twilight sky!
  - Upgrade the 3 burn-site `FireLights` to cast warm dynamic shadows (`SetCastShadows(true)` on fire lights or primary hearth lights + soft secondary bounce light) so charred rafters cast flickering firelight silhouettes onto surrounding dirt and cobbles!

### Pillar 3 — Sculpted Hyper3D Rodin Foliage, Architectural Variety & Dense Ground Dressing
- **6 New Hyper3D Rodin 2K PBR Hero/Foliage Meshes** (concept-matched to `Seles_Overview_Concept.jpg`, normalized via `prepare_seles_hero_asset.py`):
  1. **`SM_Seles_CottageShingled`** (`12k–16k` tris, `6.4 m` tall, `CTF_USE_COMPLEX_AS_SIMPLE`): Darker weathered wood-shingle & stone-foundation intact cottage variant with brick chimney and timber shutters — replaces Intact Cottages 2 & 3 (NE Creek & East Creek) while Intact Cottage 1 keeps `SM_Seles_CottageIntact` (warm thatched roof), eliminating cloned houses!
  2. **`SM_Seles_PineTree`** (`6k–12k` tris, `10.5 m` tall): Replaces the Milestone 1 stacked-cone Blender pine with a lush, organic sculpted alpine spruce/pine tree with gnarled bark and layered needle boughs (`M_Seles_PineTree`, simple trunk cylinder collision so inner pines block Dart cleanly!).
  3. **`SM_Seles_AutumnTree`** (`6k–12k` tris, `8.5 m` tall): Replaces the Milestone 1 sphere-cluster Blender tree with an organic sculpted golden-amber autumn deciduous tree (`M_Seles_AutumnTree`, simple trunk cylinder collision!).
  4. **`SM_Seles_CliffBoulder`** (`3k–6k` tris, `2.8 m` tall, `CTF_USE_COMPLEX_AS_SIMPLE`): Stratified mossy river/mountain granite outcrop rock for cliffs, graveyard knoll, and creek banks (`M_Seles_CliffBoulder`).
  5. **`SM_Seles_SavePoint`** (`4k–8k` tris, `2.6 m` tall): Iconic *Legend of Dragoon* ornate stone pedestal + floating crystalline diamond/cocoon beacon (`M_Seles_SavePoint` with pulsing cyan-azure emissive core!).
  6. **`SM_Seles_TreasureChest`** (`3k–6k` tris, `1.1 m` tall): Iconic *Legend of Dragoon* banded white-ivory & tarnished-silver arched treasure chest (`Burn Out` chest near the burned SW square cottage!).
- **Blender Sculpted Ground Dressing & Storytelling Props** (`build_seles_dressing.py`, exported cleanly to `Content/SourceArt/Seles/Meshes/`):
  - **`SM_Seles_GrassTuft`** (`120–300` tris, `M_Seles_FoliageGrass` with gentle wind-sway `WorldPositionOffset`): ~`260` instanced wild grass clumps bordering roads, cottage foundations, fence bases, graveyard turf, and creek banks (breaking up every building-to-ground seam!).
  - **`SM_Seles_FernBush`** (`250–600` tris, `M_Seles_FoliageFern` with subtle wind sway): ~`95` instanced woodland ferns, mossy shrubs, and creekside reeds clustered around trees, rocks, and fence corners.
  - **`SM_Seles_CharredDebris`** (`300–900` tris, `M_Seles_CharredWood` with faint ember glow): ~`36` instanced splintered scorched rafters, tumbled roof shingles, and ash piles scattered around the 3 burned cottages!
  - **`SM_Seles_TrainingYardKit`**: Painted bullseye **Archery Targets** (`SM_Seles_ArcheryTarget`, 2 placed along Master Tasman's north palisade), timber **Weapon Rack** (`SM_Seles_WeaponRack`), and **Stacked Firewood Log Pile** (`SM_Seles_LogPile`) matching `Seles_Overview_Concept.jpg`!
  - **`SM_Seles_PorchLantern`** (`M_Seles_Lantern` with warm glowing glass emissive): Mounted at Mayor Plos & Shana's front porch, central square well post, and SE gate post, paired with 3 warm subtle `PointLight`s!
  - **`SM_Seles_StardustGlint`** (`M_Seles_Stardust`, additive twinkling pale-gold starlight billboard/crystal): Nestled softly in front of the 3rd graveyard headstone under the Ancient Oak (the classic hidden *Legend of Dragoon* Stardust spot!).

### Pillar 4 — Cinematic *Legend of Dragoon* Dusk Lighting, Volumetric Clouds, Godrays & Foam Water
- **Volumetric Sunset Sky**:
  - Add `UVolumetricCloudComponent` to `ASelesVillageStage` using UE 5.8's built-in `/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst` so dramatic dusk cloud banks catch burnt-orange & crimson sunset scattering overhead!
- **Volumetric Fog & Golden Sunbeams (Godrays)**:
  - `HeightFog`: Enable `SetVolumetricFog(true)`, `SetVolumetricFogScatteringDistribution(0.65f)`, `SetVolumetricFogExtinctionScale(0.95f)`, warm smoky dusk inscattering `FLinearColor(0.58f, 0.34f, 0.18f)`, `FogDensity = 0.015f`, `StartDistance = 650.0f`.
  - `SunLight`: Low dramatic raking sunset (`Pitch = -14.5°`, `Yaw = -52.0°`, `Intensity = 8.2f`, rich amber `FLinearColor(1.0f, 0.56f, 0.24f)`), `bEnableLightShaftOcclusion = true`, `bEnableLightShaftBloom = true`, `BloomScale = 0.35f`, `LightShaftOverrideDirection` aligned with sun — pouring golden dusk godrays through the mountain pines and rising smoke!
  - `SkyLight`: Real-time capture (`Intensity = 1.15f`) giving cool violet-slate twilight shadow fill against warm fire/sunset highlights (classic painterly *Legend of Dragoon* contrast!).
- **Filmic Dusk PostProcess**:
  - Enable crisp Filmic tone mapping (`FilmSlope = 0.90f`, `FilmToe = 0.58f`), subtle warm highlight gain / cool shadow tint (`ColorGamma`, `ColorGain`), gentle `VignetteIntensity = 0.28f`, and balanced `BloomIntensity = 0.85f` (`BloomThreshold = 1.2f`) so glowing rafters, Save Point crystal, lanterns, and Stardust glint softly without blowing out the sky.
- **Upgraded Creek Water (`M_Seles_Water`)**:
  - Dual-octave counter-scrolling procedural normal ripples (`Panner` 1 downstream + `Panner` 2 cross-eddy) for rich sparkling sunset reflections.
  - **`DepthFade` frothy shoreline foam** (`1 - DepthFade(FadeDistance = 28 cm)`) mixed with animated noise along creek banks and around every mossy creek boulder!
  - Subtle depth-based water absorption (`Lerp` shallow warm amber-teal to deeper slate-blue-green at channel center).

### Pillar 5 — Iconic *Legend of Dragoon* Seles Landmarks & Milestone 1 Review Cleanup
- **Placed Iconic Landmarks (Exact Coordinates)**:
  - **Save Point (`SM_Seles_SavePoint`)**: `(-1050, +1350, SampleTerrainHeightCm)` — glowing cyan-blue floating crystal just inside the SE plank footbridge before entering the central square (matching LoD's opening Save Point location!), gently bobbing + rotating in `ASelesVillageStage::Tick()` with a soft pulsing cyan `PointLight` (`RGB(0.22, 0.72, 1.0)`).
  - **`Burn Out` Treasure Chest (`SM_Seles_TreasureChest`)**: `(-1080, -780, SampleTerrainHeightCm)` — tucked neatly beside the SW burned cottage porch overlooking the square.
  - **Stardust Glint (`SM_Seles_StardustGlint`)**: `(+2410, -2420, SampleTerrainHeightCm + 42)` — subtle pulsing golden starlight sparkle right in front of the 3rd headstone beneath the Ancient Graveyard Oak!
- **Milestone 1 Review Cleanup Included**:
  - Simple cylinder trunk collision added on `SM_Seles_PineTree` & `SM_Seles_AutumnTree` (`PineTreesHISM` and `AutumnTreesHISM` switched to blocking collision so inner trees feel solid!).
  - `SelesVillageLayout.cpp`: Guard `BurnPhaseOffsets[BurnIdx % UE_ARRAY_COUNT(BurnPhaseOffsets)]`; add `CottageShingled`, `CliffBoulders`, `GrassTufts`, `FernBushes`, `CharredDebris`, `ArcheryTargets`, `WeaponRack`, `LogPile`, `PorchLanterns`, `SavePointTransform`, `TreasureChestTransform`, `StardustTransform`.
  - `FieldPlayerController.cpp`: Reuse `IsSelesFieldWorld(GetWorld())` in `StepFieldWorld()`, clear `NearestInteractable = nullptr` on Seles OOB recovery, and align OOB teleport pitch cleanly.
  - `build_seles_world.py`: Remove unused `import sys` and unused `yy, xx, patch_sz` allocation, fix `_height_to_normal` to true OpenGL `+Y` (`ny = -dy`).
  - `test_seles_assets.py`: Lower TimberGate clearance floor check from `0.30 m` to `0.05 m`.
  - `SelesVillageTests.cpp`: Add unconditional `TestNotNull` on smoke/ember components, verify right gate-post symmetry, and verify all new Milestone 2 polish assets (`M_Seles_TerrainMaster`, `SM_Seles_CottageShingled`, `SM_Seles_CliffBoulder`, `SM_Seles_SavePoint`, `SM_Seles_TreasureChest`, `SM_Seles_SmokePlume`, `SM_Seles_FireFlames`, `SM_Seles_EmberCloud`, `VolumetricCloud`, `VolumetricFog`, and ground dressing HISMs).

---

## 3. Asset & Material Inventory Summary

| Category | Assets | Source |
|---|---|---|
| **Upgraded Terrain** | `SM_Seles_Terrain` (`200×200`, `COLOR_0` RGBA splat weights) + `T_Seles_CliffRock_{BC,N,ORM}` + `M_Seles_TerrainMaster` | Blender (`build_seles_world.py`) + UE5 shader |
| **6 New/Upgraded Rodin Heroes** | `SM_Seles_CottageShingled`, `SM_Seles_PineTree`, `SM_Seles_AutumnTree`, `SM_Seles_CliffBoulder`, `SM_Seles_SavePoint`, `SM_Seles_TreasureChest` + 18 2K PBR PNGs | Concept → Hyper3D Rodin (`Gen-2.5-High`) → `prepare_seles_hero_asset.py` |
| **Animated 3D VFX Meshes & Shaders** | `SM_Seles_SmokePlume` (`M_Seles_SmokePlume`), `SM_Seles_FireFlames` (`M_Seles_FireFlame`), `SM_Seles_EmberCloud` (`M_Seles_Embers`), `SM_Seles_StardustGlint` (`M_Seles_Stardust`) + `T_Seles_VfxNoise.png` (`build_nanite=False` for translucent/additive materials) | Blender (`build_seles_dressing.py`) + UE5 animated shaders |
| **Ground Dressing & Storytelling Kit** | `SM_Seles_GrassTuft`, `SM_Seles_FernBush` (`build_nanite=False` for WPO wind sway), `SM_Seles_CharredDebris`, `SM_Seles_ArcheryTarget`, `SM_Seles_WeaponRack`, `SM_Seles_LogPile`, `SM_Seles_PorchLantern` + PBR textures | Blender (`build_seles_dressing.py`) |
| **Upgraded Creek Water** | `M_Seles_Water` (`DepthFade` shoreline foam + dual-octave normal ripples + depth tint) | UE5 material (`seed_seles_village.py`) |

---

## 4. Verification Plan

1. **Python Asset & Vertex-Color Tests (`Content/Python/test_seles_assets.py`)**:
   - Verify `SM_Seles_Terrain.glb` has 1 slot (`M_Seles_TerrainMaster`), valid `COLOR_0` RGBA vertex attributes with non-zero coverage across all 4 splat channels (`R/G/B/A`), `<= 95k` tris, and 0 inverted normals.
   - Verify all 6 new/upgraded Rodin meshes (`CottageShingled`, `PineTree`, `AutumnTree`, `CliffBoulder`, `SavePoint`, `TreasureChest`) + all 11 dressing/VFX meshes pass triangle budgets, UV integrity, grounded bounds, and 2K PBR texture checks.
   - Verify `SM_Seles_TimberGate` clears `|X| < 1.60 m` across `Z ∈ [0.05, 3.00] m`.
   - Render upgraded 4-panel Blender comparison sheet (`Content/SourceArt/Seles/Previews/Seles_3D_Overview.png`) showing vertex-blended terrain, shingled & thatched cottages, Rodin pine/autumn forest, cliff/creek boulders, Save Point, treasure chest, archery yard, grass tufts, and burning roofs.
2. **Unreal Build & Idempotent Double-Seed**:
   - `scripts/build.sh` compiles with zero warnings (`bWarningsAsErrors = true`).
   - `scripts/seed-content.sh` succeeds twice (`SEED OK`, fast cached second run, zero shader compile errors on `M_Seles_TerrainMaster`, `M_Seles_Water`, `M_Seles_SmokePlume`, `M_Seles_FireFlame`, `M_Seles_Embers`, `M_Seles_SavePoint`, `M_Seles_Stardust`).
3. **Unreal Automation Tests (`Ascendant.Game.Seles+Ascendant.Game.Field+Ascendant.Game.Content`)**:
   - All Seles layout, stage, collision, hero exploration, and content-asset checks pass with zero warnings (including `VolumetricCloud` non-null, `HeightFog->bEnableVolumetricFog == true`, `SunLight->bEnableLightShaftBloom == true`, `SavePoint`/`TreasureChest`/`Stardust` visible, animated fire/smoke/ember meshes mounted at all 3 burn sites, `GrassTuftsHISM`/`FernBushesHISM`/`CliffBouldersHISM` populated, and walkable line-trace collision intact at spawn, bridge, and central square).
4. **Live Editor Verification**:
   - Open `/Game/Maps/L_SelesVillage` in Unreal Editor and walk Dart across Seles at dusk to sign off visually.
