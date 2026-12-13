# Ascendant — Design Spec: 3D Seles Village (`L_SelesVillage`, Raid Aftermath)

**Date:** 2026-12-13
**Branch:** `feat/seles-village-3d`
**Target:** Unreal Engine 5.8.4, Blender 4.5.4 LTS (`/Applications/Blender.app`), Hyper3D Rodin MCP
**Approved Bird's-Eye Concept:** `Content/SourceArt/Seles/Concept/Seles_Overview_Concept.jpg` (staged from session concept render)

---

## 1. Goal

Build a playable, atmospheric 3D realization of **Seles** (Dart's hometown from Chapter 1 of *The Legend of Dragoon*, during the **Raid Aftermath** at golden-orange dusk) as a new Unreal Engine 5 level `/Game/Maps/L_SelesVillage` that Dart (`AFieldHeroCharacter`, with his 91-bone UE5 Manny rig and diagonal back-sheathed broadsword) can explore freely.

Existing Astral Sanctum field exploration (`/Game/Maps/L_SanctumApproach`), battle arena (`/Game/Maps/L_BattleArena`), and all existing C++ automation tests remain **100% untouched**.

---

## 2. Scope & Non-Goals

### In Scope (Milestone 1 — Environment, Lighting, VFX & Walkable Exploration)
- Approved bird's-eye concept layout translated into a continuous `132 m × 132 m` sculpted mountain-valley terrain (`~100 m × 100 m` playable village footprint) with natural rocky cliff and forest perimeter containment.
- **Modular Hybrid 3D Asset Kit** matching Dart's stylized-realistic PBR fidelity:
  - **Hyper3D Rodin 2K PBR Hero Meshes** for focal architecture & landmarks (Mayor Plos/Shana's 2-story manor house, intact & burned half-timbered cottages, central stone well, ancient gnarled graveyard oak, timber gates & plank footbridge, village props).
  - **Blender Sculpted World & Foliage** for continuous valley terrain with multi-material ground regions (dirt roads, cobblestone square, muted meadow grass, scorched ash rings), rocky mountain cliffs, shallow creek bed + stylized reflective water surface + stream boulders, stone graveyard steps, split-rail & palisade fences, and instanced mountain pines & golden-autumn broadleaf trees.
- **UE5 Stage, Map & Atmosphere**:
  - `FSelesVillageLayout` (pure deterministic C++ placement data), `ASelesVillageStage` (actor placing HISM/StaticMesh instances, dusk lighting, flickering fire point lights, and Niagara smoke/ember VFX — visible directly in Editor viewport via `OnConstruction` AND runtime), and `ASelesFieldGameMode` (spawns `AFieldHeroCharacter` Dart at the SE entrance gate with free third-person exploration controls).
  - Seeded headlessly via `scripts/seed-content.sh` (`seed_battle_content.py` calling `seed_seles_village.py`) so all `.uasset`/`.umap` files are reproducible without requiring Blender at seed time.
- **Automated Verification**: Python mesh/collision/UV unit tests (`Content/Python/test_seles_assets.py`) + Unreal C++ automation suite (`Ascendant.Game.Seles.*` in `Source/AscendantGame/Private/Tests/SelesVillageTests.cpp`).

### Out of Scope (Follow-up Milestones)
- Interactive NPCs (Mayor Plos, Master Tasman duel, Lowe & Isha), story cutscenes, Sandoran soldier patrols/encounters, Save Point interaction, `Burn Out` chest pickup, and Stardust collectible logic. (All landmark spots are physically built with clear walkable pads so those hooks drop in cleanly in Milestone 2.)
- Enterable building interiors (cottages are exterior shells with dark scorched/shadowed recessed doorways and glowing ember interiors on burned ruins).
- Replacing `EditorStartupMap` or `GameDefaultMap` in `Config/DefaultEngine.ini` (existing `L_SanctumApproach` remains default unless explicitly switched later).

---

## 3. World Coordinate System & Bird's-Eye Spatial Map

All coordinates follow Unreal Engine centimeters with **North = `+X`**, **East = `+Y`**, **Up = `+Z`**, centered on the village square stone well at `(0, 0, 0)`.

Blender authoring coordinates map via `(x_bl, y_bl, z_bl) = (x_ue / 100, -y_ue / 100, z_ue / 100)` with glTF export (`+Y` up) matching UE Interchange import identically to existing `synth_battle_arena.py` / `Broadblade_Authored.glb`.

### 3.1 Zone & Landmark Coordinate Table

| Zone / Landmark | Center (UE cm `X, Y, Z`) | Footprint / Size | Notes |
|---|---|---|---|
| **SE Arrival Trail & Hero Spawn** | `(-2950, +3300, +70)` | `Yaw = -140°` | Dart spawns facing NW toward the splintered SE gate and footbridge. |
| **SE Splintered Palisade Gate** | `(-2350, +2700, +15)` | `4.6 m` wide, `Yaw = -135°` | Entry threshold flanked by split-rail & pointed palisade fencing. |
| **Creek Plank Footbridge** | `(-1750, +2100, +5)` | `5.2 m × 2.8 m`, `Yaw = -135°` | Walkable complex collision crossing shallow mountain stream (`Z = -85`). |
| **Mountain Creek Channel** | `(+3400,+4200)` → `(-4200,+400)` | `4–6 m` wide, bed `Z = -90` | Rocky stream bed with translucent water strip at `Z = -42` and mossy boulders. |
| **Central Square & Stone Well** | `(0, 0, 0)` | Square radius `14 m`; Well `2.6 m × 3.4 m` | Cobblestone plaza ringed by dirt lanes; `SM_Seles_Well` at center. |
| **Mayor Plos & Shana's House** | `(-550, -2350, 0)` | `12 m × 8 m × 9.5 m`, `Yaw = +15°` | 2-story half-timbered & river-stone manor house framing west side of square. |
| **Intact Cottage 1 (NW-Center)** | `(+1150, -650, +15)` | `8.5 m × 6.5 m × 6.2 m`, `Yaw = -155°` | Steep thatched roof overlooking central well. |
| **Intact Cottage 2 (NE Creek)** | `(+2300, +2050, +10)` | `8.5 m × 6.5 m × 6.2 m`, `Yaw = -125°` | Wood-shingle variation near north creek bend. |
| **Intact Cottage 3 (East Creek)** | `(+1150, +2750, +5)` | `8.5 m × 6.5 m × 6.2 m`, `Yaw = -160°` | Nestled beside eastern rocky canyon wall. |
| **Burned Cottage 1 (SW Square)** | `(-1550, -450, 0)` | `8.5 m × 6.5 m × 5.8 m`, `Yaw = +25°` | Collapsed charred rafters + fire light + Niagara smoke & embers. |
| **Burned Cottage 2 (NE Square)** | `(+1250, +950, +5)` | `8.5 m × 6.5 m × 5.8 m`, `Yaw = -145°` | Collapsed charred rafters + fire light + Niagara smoke & embers. |
| **Burned Cottage 3 (East Creek)** | `(-350, +1750, 0)` | `8.5 m × 6.5 m × 5.8 m`, `Yaw = -120°` | Immediately north of footbridge; establishes raid shock on arrival. |
| **Graveyard Stone Steps** | `(+700, -1850, 0)` → `(+1350, -2100, +220)` | `3.2 m` wide, `~18°` rise | Smooth ramped collision matching `AFieldHeroCharacter` `45°` walkable slope. |
| **NW Elevated Graveyard** | `(+2250, -2500, +220)` | `22 m × 18 m` plateau | Low stone masonry wall + wood fence, 12 headstones (`Stardust` landmark). |
| **Ancient Gnarled Oak Tree** | `(+2850, -2950, +220)` | `~12 m` tall, `13 m` crown | Anchors upper-left graveyard skyline in front of NW cliff face. |
| **North Training Clearing** | `(+3000, -150, +55)` | `18 m × 14 m` dirt ring | Master Tasman's yard: palisade border, 3 dummies, targets, stacked logs. |
| **North Forest Exit Gate** | `(+3850, +450, +60)` | `4.6 m` wide, `Yaw = +15°` | Rustic timber arch opening onto pine-lined forest road north (Hellena path). |
| **Playable Containment Rim** | `X ∈ [-4600, +4800]`, `Y ∈ [-4400, +4600]` | Continuous cliff/fence ring | Physical cliff walls + palisade fences + invisible safety bounds catch OOB. |

---

## 4. Asset Pipeline & Kit Breakdown

All authored source files live under `Content/SourceArt/Seles/` (tracked in Git LFS for `.glb`, `.blend`, `.png`) and import into `/Game/Environment/Seles/` via `seed_seles_village.py`.

### 4.1 Hyper3D Rodin Hero Assets (7 PBR Meshes)

Each hero asset follows the proven **concept image → Hyper3D Rodin (`Gen-2.5-High`, `texture_delight=true`) → Blender clean decimation/UV/2K PBR pack (`prepare_seles_hero_asset.py`)** workflow:

| Asset Name | Target Tris | Collision | Textures (`2048²`) | Instances |
|---|---|---|---|---|
| `SM_Seles_ManorHouse` | `18k–24k` | Complex-as-simple (exterior walls/porch) | `T_Seles_Manor_{BC,N,ORM}` | 1 |
| `SM_Seles_CottageIntact` | `12k–16k` | Complex-as-simple | `T_Seles_CottageIntact_{BC,N,ORM}` | 3 |
| `SM_Seles_CottageBurned` | `12k–18k` | Complex-as-simple | `T_Seles_CottageBurned_{BC,N,ORM}` (+ emissive ember mask) | 3 |
| `SM_Seles_Well` | `6k–9k` | Complex-as-simple | `T_Seles_Well_{BC,N,ORM}` | 1 |
| `SM_Seles_AncientTree` | `14k–20k` | Trunk cylinder blocking | `T_Seles_AncientTree_{BC,N,ORM}` | 1 |
| `SM_Seles_Footbridge` | `4k–7k` | Complex-as-simple (smooth deck) | `T_Seles_Footbridge_{BC,N,ORM}` | 1 |
| `SM_Seles_TimberGate` | `4k–7k` | Side posts only (walkable opening!) | `T_Seles_TimberGate_{BC,N,ORM}` | 2 |

> **Important Collision Rule for `SM_Seles_TimberGate`:** The gate archway MUST remain open and walkable (`>= 320 cm` clear horizontal passage and `>= 300 cm` headroom). In `ASelesVillageStage`, gate arches either disable collision on the arch mesh while placing blocking collision boxes on the two side posts, or author clean convex side-post collision in Blender so Dart never gets blocked walking through either village gate.

### 4.2 Blender Sculpted World & Modular Kit (`Content/SourceArt/Seles/build_seles_world.py`)

A deterministic headless Blender script generates the terrain, water, cliffs, fences, foliage, and small village props (all unit-scale meters, clean UVs, baked/procedural 2K PBR textures):

| Asset Name | Role | Collision |
|---|---|---|
| `SM_Seles_Terrain` | Continuous `132 m × 132 m` sculpted valley mesh with 4 material slots (`M_Seles_Grass`, `M_Seles_DirtRoad`, `M_Seles_Cobble`, `M_Seles_ScorchedAsh`) + sculpted rocky canyon cliff perimeter & stone graveyard steps | `CTF_USE_COMPLEX_AS_SIMPLE` (walkable ground + blocking cliff perimeter) |
| `SM_Seles_CreekWater` | Flowing creek surface ribbon (`Z = -42 cm`) with subtle translucent tinted water material (`M_Seles_Water`) | `NoCollision` (shallow bed below is walkable or blocked by bank rocks) |
| `SM_Seles_PineTree` | Layered stylized-realistic mountain spruce/pine (`8–14 m` tall, 2 slots: bark + foliage cards/clusters) | Trunk blocking / `NoCollision` canopy |
| `SM_Seles_AutumnTree` | Golden-amber deciduous broadleaf tree (`7–10 m` tall) for dusk color contrast | Trunk blocking |
| `SM_Seles_FenceSplitRail` | `3.2 m` modular rustic split-rail wood fence segment (intact + broken variant) | Blocking (`ECC_WorldStatic`) |
| `SM_Seles_FencePalisade` | `3.2 m` pointed timber palisade segment for SE entry and North training yard | Blocking (`ECC_WorldStatic`) |
| `SM_Seles_StoneWall` | `3.0 m` mossy low cemetery stone wall segment | Blocking (`ECC_WorldStatic`) |
| `SM_Seles_Gravestone` | Weathered mossy headstone (`A/B` silhouette variations, 12 placed in NW graveyard) | Blocking |
| `SM_Seles_TrainingDummy` | Straw-and-timber sparring post + archery target + stacked log pile for Master Tasman's yard | Blocking |
| `SM_Seles_VillageClutter` | Wooden two-wheel farm cart, barrel/crate cluster, stream boulders, charred debris piles | Blocking (cart/boulders) / `NoCollision` (small ash debris) |

### 4.3 PBR Materials (`/Game/Environment/Seles/Materials/`)
- Shared helper `seed_seles_pbr_material(name, bc_tex, n_tex, orm_tex, emissive_strength=0.0)` using the exact `BaseColorTex`, `ORM` (`R=AO`, `G=Roughness`, `B=Metallic`), and tangent-space `Normal` graph proven on `M_Dart_*` and `M_Weapon_Broadblade`.
- `M_Seles_CottageBurned` adds a warm orange emissive glow driven by low-roughness/bright-orange ember texels in the interior hearth/roof rubble so the smoldering roofs visibly glow against dusk shadows.
- `M_Seles_Water` uses translucent tinted deep blue-green river water with low roughness (`0.08`) and subtle animated world-position ripple normal panner.

---

## 5. Unreal Engine Architecture

### 5.1 New C++ Types (`Source/AscendantGame/`)

1. **`FSelesVillageLayout`** (`Public/Field/SelesVillageLayout.h`, `Private/Field/SelesVillageLayout.cpp`)
   - Pure deterministic data builder `FSelesVillageLayout::BuildSelesAftermath()` returning `FSelesVillagePlacement` (terrain transform, building transforms, 3 burn-site fire/smoke anchor positions, fence/wall/tree/prop HISM instance arrays, spawn transform, and playable bounds).
   - `GetVillageSpawnLocation()` → `FVector(-2950.0, 3300.0, 160.0)` (capsule half-height `90 cm` above `Z = +70 cm` trail surface), `GetVillageSpawnYaw()` → `-140.0f`.
   - `IsLocationWithinPlayableBounds(const FVector&)` → checks `X ∈ [-4900, +5200]`, `Y ∈ [-4700, +4900]`, `Z > -250.0`.

2. **`ASelesVillageStage`** (`Public/Field/SelesVillageStage.h`, `Private/Field/SelesVillageStage.cpp`)
   - Mirrors `AFieldSanctumStage`'s clean component design:
     - `TerrainComp`, `WaterComp`, `ManorComp`, `WellComp`, `AncientTreeComp`, `FootbridgeComp` (`UStaticMeshComponent`s with `QueryAndPhysics` + `ECC_WorldStatic` blocking collision where walkable/solid).
     - `IntactCottagesHISM`, `BurnedCottagesHISM`, `TimberGatesHISM`, `PineTreesHISM`, `AutumnTreesHISM`, `SplitRailFencesHISM`, `PalisadeFencesHISM`, `StoneWallsHISM`, `GravestonesHISM`, `TrainingPropsHISM`, `ClutterHISM` (`UInstancedStaticMeshComponent`s).
     - **Dusk Lighting Rig**:
       - `SunLight` (`UDirectionalLightComponent`, warm amber sunset `RGB(1.0, 0.58, 0.30)`, low raking pitch `-18°`, yaw `-55°`, intensity `6.5`, atmospheric sun enabled, shadows enabled).
       - `SkyAtmosphere` + `SkyLight` (warm twilight sky fill, real-time capture enabled).
       - `HeightFog` (`UExponentialHeightFogComponent`, warm smoky amber-taupe haze, `FogDensity = 0.012`, `StartDistance = 900 cm`).
       - `PostProcess` (unbound, subtle warm dusk color grading & bloom for glowing embers).
       - **3 Flickering Fire `PointLight`s** positioned inside the 3 burned cottages (`AttenuationRadius = 1100 cm`, warm orange `RGB(1.0, 0.38, 0.08)`, gently flickering in `Tick()` via multi-frequency sine wave).
       - **3 Rising Smoke Plume + Ember `UNiagaraComponent`s** (one per burned cottage) using seeded Niagara systems `/Game/Environment/Seles/VFX/NS_Seles_SmokePlume` and `/Game/Environment/Seles/VFX/NS_Seles_Embers`.
   - `OnConstruction(const FTransform&)` calls `BuildFromLayout(FSelesVillageLayout::BuildSelesAftermath())` idempotently so opening `/Game/Maps/L_SelesVillage` in Unreal Editor immediately renders the full 3D village in the viewport!

3. **`ASelesFieldGameMode`** (`Public/Game/SelesFieldGameMode.h`, `Private/Game/SelesFieldGameMode.cpp`)
   - Sets `DefaultPawnClass = AFieldHeroCharacter::StaticClass()` and `PlayerControllerClass = AFieldPlayerController::StaticClass()`.
   - In `StartPlay()`: finds or spawns `ASelesVillageStage`, ensures `BuildFromLayout()` ran, and spawns/positions Dart (`AFieldHeroCharacter`) at `FSelesVillageLayout::GetVillageSpawnLocation()` facing `GetVillageSpawnYaw()`.
   - **Targeted `AFieldPlayerController` integration**: `AFieldPlayerController::StepFieldWorld()` checks `World->GetAuthGameMode<ASelesFieldGameMode>()`. When running inside Seles, it retains full Enhanced Input movement, Shift sprint, orbit camera, and Camp/Options modals while replacing Sanctum-specific bounds/threat logic with `FSelesVillageLayout::IsLocationWithinPlayableBounds()` / `GetVillageSpawnLocation()` OOB recovery, `"Seles Village"` zone label, and `EFieldThreatTier::Safe` (no Sanctum roaming encounters or Sanctum shrine teleports). Sanctum behavior when `AAscendantFieldGameMode` is active remains 100% unchanged.

### 5.2 Content Seeding (`Content/Python/seed_seles_village.py`)
- Called from `seed_battle_content.py` (so `scripts/seed-content.sh` builds everything cleanly in one command).
- Imports all `Content/SourceArt/Seles/Textures/*.png` → `/Game/Environment/Seles/Textures/` (`sha256` stamp caching so incremental re-seeds stay fast).
- Creates PBR materials under `/Game/Environment/Seles/Materials/`.
- Imports all `.glb` meshes under `Content/SourceArt/Seles/Meshes/` → `/Game/Environment/Seles/Meshes/` with appropriate collision (`CTF_USE_COMPLEX_AS_SIMPLE` on terrain/bridge/buildings) and Nanite enabled on static geometry.
- Seeds continuous looping Niagara systems `/Game/Environment/Seles/VFX/NS_Seles_SmokePlume` (slow drifting warm-gray smoke puffs rising `8–12 m`) and `/Game/Environment/Seles/VFX/NS_Seles_Embers` (tiny bright-orange floating sparks).
- Creates `/Game/Maps/L_SelesVillage.umap` with `default_game_mode = ASelesFieldGameMode` AND places one `ASelesVillageStage` actor at `(0, 0, 0)` directly inside the saved map so the Editor viewport shows Seles immediately on open.

---

## 6. Verification Plan

1. **Python Asset Integrity Tests (`Content/Python/test_seles_assets.py`)**:
   - Every exported Seles `.glb` exists, has valid non-inverted normals, non-degenerate UVs, within triangle budgets (`Terrain <= 80k`, hero buildings `<= 30k`), grounded bottom bounds (`Z ≈ 0` within tolerance for buildings/well/props), and clear doorway/arch opening width (`>= 3.2 m`) on `SM_Seles_TimberGate`.
   - Blender render sheet (`Content/SourceArt/Seles/Previews/Seles_3D_Overview.png`) visually compared side-by-side against `Seles_Overview_Concept.jpg` from matching bird's-eye angle PLUS street-level views (SE bridge arrival, central well square, NW graveyard tree, north training yard).
2. **Unreal Build & Headless Seeding**:
   - `scripts/build.sh` compiles with zero warnings (`bWarningsAsErrors`).
   - `scripts/seed-content.sh` succeeds twice (`SEED OK`, verifying idempotent caching).
3. **Unreal C++ Automation Tests (`Source/AscendantGame/Private/Tests/SelesVillageTests.cpp`)**:
   - `Ascendant.Game.Seles.Layout`: validates all 7 landmarks, 3 intact + 3 burned cottages, 12 gravestones, spawn within playable bounds, and non-overlapping major building footprints.
   - `Ascendant.Game.Seles.StageAndAssets`: loads all seeded `/Game/Environment/Seles/` meshes, materials, Niagara VFX, and `/Game/Maps/L_SelesVillage`; spawns `ASelesVillageStage`, verifies idempotent `BuildFromLayout`, blocking collision on terrain/bridge/buildings/fences, 3 active fire lights, and smoke/ember VFX components.
   - `Ascendant.Game.Seles.HeroExploration`: spawns `ASelesVillageStage` + `AFieldHeroCharacter` (Dart with `SKM_Dart` and `weapon_back` sheathed sword) at SE spawn, ticks movement across the bridge toward the central square, and confirms Dart stays grounded (does not fall through terrain/bridge) and triggers zero warnings/errors.
4. **Regression Check**:
   - Existing `Ascendant.Game.Content+Ascendant.Game.Field+Ascendant.Game.Anim+Ascendant.Game.Battle.CinematicsAndArena` suites remain 100% green.
5. **User Visual Verification**:
   - Open `/Game/Maps/L_SelesVillage` in Unreal Editor, inspect viewport & PIE walkthrough as Dart.
