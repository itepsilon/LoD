"""Deterministic headless Blender 4.5.4 generator for Seles Village terrain, creek water,
alpine vista ring, modular kit meshes (7 default GLBs; up to 11 with --legacy-trees/--legacy-props),
and 2K/1K procedural PBR textures (27 PNGs).

Run:
    /Applications/Blender.app/Contents/MacOS/Blender --background --python Content/SourceArt/Seles/build_seles_world.py

Pass ``-- --legacy-trees`` to regenerate legacy procedural ``SM_Seles_PineTree.glb`` /
``SM_Seles_AutumnTree.glb``, and ``-- --legacy-props`` to regenerate legacy procedural
``SM_Seles_StoneWall.glb`` / ``SM_Seles_VillageClutter.glb`` (all four stay untouched by
default so Hyper3D Rodin 2K PBR GLBs are never overwritten).

Coordinate Contract:
    Unreal Engine centimeters (x_ue_cm, y_ue_cm, z_ue_cm) with:
        +X = North, +Y = East, +Z = Up, central stone well at (0, 0, 0)
    maps to Blender meters via:
        (x_bl, y_bl, z_bl) = (x_ue_m, -y_ue_m, z_ue_m)
    where x_ue_m = x_ue_cm / 100.0, etc.
    glTF 2.0 export uses export_yup=True, producing (x_ue_m, z_ue_m, y_ue_m).

Analytical Terrain Height Formula (mirrored identically in C++ FSelesVillageLayout::SampleTerrainHeightCm):
    sample_terrain_height_m(x_ue_m, y_ue_m) is pure closed-form math (smoothstep, box SDF, segment
    distances, and trig rock strata only on cliffs). Task 3 mirrors this formula in cm (* 100.0).
"""
from __future__ import annotations

import argparse
import math
import os
import sys

import bmesh
import bpy
import mathutils
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
MESH_DIR = os.path.join(HERE, "Meshes")
TEX_DIR = os.path.join(HERE, "Textures")

# Creek polyline in UE meters (+X North, +Y East)
CREEK_POINTS_UE_M: tuple[tuple[float, float], ...] = (
    (34.0, 42.0),
    (22.0, 36.0),
    (12.0, 36.2),
    (0.0, 25.0),
    (-17.5, 21.0),
    (-30.0, 12.0),
    (-42.0, 4.0),
    (-56.0, -4.0),
)

# Building / landmark pads: (x_ue_m, y_ue_m, z_ue_m, r_flat_m, r_blend_m)
BUILDING_PADS_UE_M: tuple[tuple[float, float, float, float, float], ...] = (
    (0.0, 0.0, 0.00, 2.8, 5.2),        # Central Stone Well
    (-5.5, -23.5, 0.00, 7.2, 10.2),    # Mayor Plos & Shana's Manor House
    (11.5, -6.5, 0.15, 5.0, 7.6),      # Intact Cottage 1 (NW-Center)
    (23.0, 20.5, 0.10, 5.0, 7.6),      # Intact Cottage 2 (NE Creek)
    (11.5, 27.5, 0.05, 5.0, 6.5),      # Intact Cottage 3 (East Creek)
    (-15.5, -4.5, 0.00, 5.0, 7.6),     # Burned Cottage 1 (SW Square)
    (12.5, 9.5, 0.05, 5.0, 7.6),       # Burned Cottage 2 (NE Square)
    (-3.5, 17.5, 0.00, 5.0, 7.6),      # Burned Cottage 3 (East Creek)
    (28.5, -29.5, 2.20, 3.6, 5.8),     # Ancient Gnarled Oak Tree
    (-23.5, 27.0, 0.15, 3.2, 5.5),     # SE Splintered Palisade Gate
    (38.5, 4.5, 0.60, 3.4, 5.8),       # North Forest Exit Gate
)

BURNED_COTTAGES_UE_M: tuple[tuple[float, float], ...] = (
    (-15.5, -4.5),
    (12.5, 9.5),
    (-3.5, 17.5),
)

LANDMARK_CHECKPOINTS_UE_M: tuple[tuple[str, float, float], ...] = (
    ("Central Well", 0.0, 0.0),
    ("Manor House", -5.5, -23.5),
    ("Intact Cottage 1", 11.5, -6.5),
    ("Intact Cottage 2", 23.0, 20.5),
    ("Intact Cottage 3", 11.5, 27.5),
    ("Burned Cottage 1", -15.5, -4.5),
    ("Burned Cottage 2", 12.5, 9.5),
    ("Burned Cottage 3", -3.5, 17.5),
    ("Graveyard Step Base", 7.0, -18.5),
    ("Graveyard Step Top", 13.5, -21.0),
    ("NW Graveyard Center", 22.5, -25.0),
    ("Ancient Oak", 28.5, -29.5),
    ("North Training Clearing", 30.0, -1.5),
    ("North Forest Gate", 38.5, 4.5),
    ("Creek Footbridge Center (Bed)", -17.5, 21.0),
    ("SE Palisade Gate", -23.5, 27.0),
    ("SE Hero Spawn", -29.5, 33.0),
    ("SE Trail Behind", -36.0, 42.0),
)


def log(msg: str) -> None:
    print(f"[build_seles_world] {msg}", flush=True)


def _clamp(v: float, lo: float, hi: float) -> float:
    return lo if v < lo else (hi if v > hi else v)


def _smoothstep(edge0: float, edge1: float, x: float) -> float:
    t = _clamp((x - edge0) / (edge1 - edge0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def _lerp(a: float, b: float, t: float) -> float:
    return a + (b - a) * t


def _dist_point_segment_2d(
    px: float, py: float, ax: float, ay: float, bx: float, by: float
) -> tuple[float, float]:
    abx = bx - ax
    aby = by - ay
    ab_len2 = abx * abx + aby * aby
    if ab_len2 < 1e-12:
        dx, dy = px - ax, py - ay
        return math.sqrt(dx * dx + dy * dy), 0.0
    t = _clamp(((px - ax) * abx + (py - ay) * aby) / ab_len2, 0.0, 1.0)
    dx = px - (ax + t * abx)
    dy = py - (ay + t * aby)
    return math.sqrt(dx * dx + dy * dy), t


def _dist_polyline_2d(px: float, py: float, pts: tuple[tuple[float, float], ...]) -> float:
    best = 1e9
    for i in range(len(pts) - 1):
        d, _ = _dist_point_segment_2d(px, py, pts[i][0], pts[i][1], pts[i + 1][0], pts[i + 1][1])
        if d < best:
            best = d
    return best


def _box_sdf_2d(px: float, py: float, cx: float, cy: float, hx: float, hy: float) -> float:
    dx = abs(px - cx) - hx
    dy = abs(py - cy) - hy
    ox = max(dx, 0.0)
    oy = max(dy, 0.0)
    return math.sqrt(ox * ox + oy * oy) + min(max(dx, dy), 0.0)


def sample_terrain_height_m(x_ue_m: float, y_ue_m: float) -> float:
    """Pure closed-form analytical terrain height (meters) in UE coordinates (+X North, +Y East)."""
    x = float(x_ue_m)
    y = float(y_ue_m)

    # 1. Base meadow floor with gentle organic micro-roll away from central cobble square
    r_sq = math.hypot(x, y)
    w_roll = _smoothstep(10.0, 22.0, r_sq)
    z = w_roll * 0.04 * (math.sin(0.11 * x + 0.07 * y) + math.cos(0.09 * x - 0.13 * y))

    # 2. Elevated NW Graveyard plateau (+2.20 m) and smooth stone stair ramp (+7,-18.5)->(+13.5,-21)
    d_grav = _box_sdf_2d(x, y, 22.8, -25.5, 9.8, 9.5)
    w_grav = 1.0 - _smoothstep(0.0, 4.5, d_grav)
    d_stair, t_stair = _dist_point_segment_2d(x, y, 7.0, -18.5, 13.5, -21.0)
    w_stair = 1.0 - _smoothstep(1.6, 3.2, d_stair)
    z_grav = _lerp(2.20 * w_grav, 2.20 * t_stair, w_stair)
    z = max(z, z_grav)

    # 3. Gentle North Training Yard terrace (+0.55 m) + North forest exit road (+0.60 .. +0.95 m)
    d_nyard = _box_sdf_2d(x, y, 31.5, 0.0, 9.0, 8.0)
    w_nyard = 1.0 - _smoothstep(0.0, 6.0, d_nyard)
    w_nroad_pass = 1.0 - _smoothstep(3.5, 9.0, abs(y - 4.5))
    z_nroad = 0.14 * _smoothstep(32.0, 48.0, x) * w_nroad_pass + 0.70 * _smoothstep(44.0, 64.0, x) * w_nroad_pass
    z = max(z, 0.55 * w_nyard + z_nroad)

    # 4. SE Arrival trail slope: Gate (-23.5, +27, +0.15) -> Spawn (-29.5, +33, +0.70) -> Behind (-36, +42, +1.80)
    ux = -0.7071067811865475
    uy = 0.7071067811865475
    dx_se = x - (-21.0)
    dy_se = y - 24.5
    s_se = dx_se * ux + dy_se * uy
    perp_se = abs(dx_se * uy - dy_se * ux)
    w_se_corridor = 1.0 - _smoothstep(11.0, 24.0, perp_se)
    r_se = (
        0.15 * _smoothstep(0.0, 3.5355339, s_se)
        + 0.55 * _smoothstep(3.5355339, 12.020815, s_se)
        + 1.10 * _smoothstep(12.020815, 22.98097, s_se)
        + 1.40 * _smoothstep(22.98097, 38.0, s_se)
    )
    z = max(z, r_se * w_se_corridor)

    # 5. Dramatic mountain cliff perimeter outside playable bowl (leaving North road, SE trail, and creek canyon passes)
    d_rim = max(0.0, _box_sdf_2d(x, y, 0.0, 1.0, 38.0, 35.0))
    d_creek = _dist_polyline_2d(x, y, CREEK_POINTS_UE_M)
    w_north_pass = (1.0 - _smoothstep(3.5, 8.5, abs(y - 4.5))) * _smoothstep(26.0, 34.0, x)
    w_se_pass = (1.0 - _smoothstep(5.5, 13.5, perp_se)) * _smoothstep(2.0, 8.0, s_se)
    w_creek_canyon = 1.0 - _smoothstep(2.8, 6.0, d_creek)
    pass_open = (1.0 - w_north_pass) * (1.0 - w_se_pass) * (1.0 - w_creek_canyon)

    cliff_raw = 13.5 * _smoothstep(0.0, 20.0, d_rim) * pass_open
    if cliff_raw > 0.05:
        strata = 1.0 + 0.14 * math.sin(0.28 * x + 0.19 * y) + 0.11 * math.cos(0.45 * x - 0.34 * y)
        terrace = 0.32 * math.sin(cliff_raw * 1.35)
        z += cliff_raw * strata + terrace * _smoothstep(0.5, 3.0, cliff_raw)

    # 6. Mountain creek channel carved to Z = -0.90 m with smooth banks
    w_creek = 1.0 - _smoothstep(1.1, 2.75, d_creek)
    z = _lerp(z, -0.90, w_creek)

    # 7. Building & landmark pad flatteners so every structure grounds cleanly with zero floating corners
    for px, py, pz, r_flat, r_blend in BUILDING_PADS_UE_M:
        d_pad = math.hypot(x - px, y - py)
        if d_pad < r_blend:
            w_pad = 1.0 - _smoothstep(r_flat, r_blend, d_pad)
            z = _lerp(z, pz, w_pad)

    return z


ROAD_SEGMENTS_UE_M: tuple[tuple[tuple[float, float], tuple[float, float], float], ...] = (
    ((-46.0, 53.0), (-36.0, 42.0), 2.5),
    ((-36.0, 42.0), (-29.5, 33.0), 2.4),
    ((-29.5, 33.0), (-23.5, 27.0), 2.3),
    ((-23.5, 27.0), (-17.5, 21.0), 2.2),
    ((-17.5, 21.0), (-9.0, 11.0), 2.3),
    ((-9.0, 11.0), (-4.0, 6.0), 2.6),
    ((-10.5, -4.0), (-5.0, -14.0), 2.2),
    ((-5.0, -14.0), (7.0, -18.5), 2.1),
    ((0.0, 10.0), (18.0, 3.0), 2.3),
    ((18.0, 3.0), (30.0, -1.5), 2.5),
    ((30.0, -1.5), (38.5, 4.5), 2.4),
    ((38.5, 4.5), (60.0, 6.5), 2.6),
    ((11.5, 10.0), (20.0, 17.5), 2.0),
    ((10.0, 19.0), (11.5, 24.5), 1.9),
)


def compute_terrain_splat_weights(x_ue_m: float, y_ue_m: float) -> tuple[float, float, float, float]:
    """Computes linear RGBA splat weights (R=DirtRoad, G=Cobble, B=ScorchedAsh, A=CliffRock; residual=Grass)."""
    x, y = float(x_ue_m), float(y_ue_m)
    wobble = 0.45 * math.sin(0.75 * x - 0.6 * y) + 0.25 * math.cos(1.3 * x + 0.9 * y)
    fine_wob = 0.22 * math.sin(2.1 * x + 1.7 * y) + 0.16 * math.cos(2.9 * x - 2.3 * y)

    # B: Scorched ash rings around the 3 burned cottage pads (2.2 m smoothstep feather)
    b_raw = 0.0
    for bx, by in BURNED_COTTAGES_UE_M:
        ang = math.atan2(y - by, x - bx)
        rad = 5.2 + 0.60 * math.sin(4.0 * ang + bx) + 0.40 * wobble + 0.22 * fine_wob
        d_burn = math.hypot(x - bx, y - by)
        b_raw = max(b_raw, 1.0 - _smoothstep(rad - 0.4, rad + 1.8, d_burn))

    # G: Cobblestone central square, Manor porch apron, graveyard stone stairs & aisle (0.9 m feather)
    r_sq = math.hypot(x, y)
    theta = math.atan2(y, x)
    rad_sq = 11.2 + 0.50 * math.sin(5.0 * theta) + 0.28 * math.cos(7.0 * theta) + 0.18 * fine_wob
    g_raw = 1.0 - _smoothstep(rad_sq - 0.15, rad_sq + 0.75, r_sq)

    d_manor = math.hypot(x + 2.0, y + 17.5)
    rad_manor = 4.3 + 0.30 * wobble
    g_raw = max(g_raw, 1.0 - _smoothstep(rad_manor - 0.15, rad_manor + 0.75, d_manor))

    d_stair, _ = _dist_point_segment_2d(x, y, 7.0, -18.5, 13.5, -21.0)
    g_raw = max(g_raw, 1.0 - _smoothstep(1.60, 2.50, d_stair))

    d_grave_path, _ = _dist_point_segment_2d(x, y, 13.5, -21.0, 25.0, -25.5)
    rad_grave = 1.10 + 0.10 * fine_wob
    g_raw = max(g_raw, 1.0 - _smoothstep(rad_grave, rad_grave + 0.90, d_grave_path))

    # R: Dirt roads, village lanes, training yard clearing & exit trails (1.2 m smoothstep feather)
    r_raw = 0.0
    for p0, p1, half_w in ROAD_SEGMENTS_UE_M:
        d_seg, _ = _dist_point_segment_2d(x, y, p0[0], p0[1], p1[0], p1[1])
        w_eff = half_w + 0.22 * wobble + 0.10 * fine_wob
        r_raw = max(r_raw, 1.0 - _smoothstep(w_eff - 0.15, w_eff + 1.05, d_seg))

    r_ell = math.hypot((x - 30.0) / 8.2, (y + 1.5) / 7.2)
    r_raw = max(r_raw, 1.0 - _smoothstep(-0.2 + 0.35 * wobble, 1.0 + 0.35 * wobble, (r_ell - 1.0) * 7.7))

    # A: Cliff rock combining steep slope (>0.35), outer cliff rim zone, and rocky creek banks (d_creek < 3.6 m)
    eps = 0.25
    gx = (sample_terrain_height_m(x + eps, y) - sample_terrain_height_m(x - eps, y)) / (2.0 * eps)
    gy = (sample_terrain_height_m(x, y + eps) - sample_terrain_height_m(x, y - eps)) / (2.0 * eps)
    slope = math.hypot(gx, gy)
    w_slope = _smoothstep(0.35, 0.72, slope)

    d_creek = _dist_polyline_2d(x, y, CREEK_POINTS_UE_M)
    w_creek_rock = 1.0 - _smoothstep(2.0, 3.6, d_creek)

    d_rim = max(0.0, _box_sdf_2d(x, y, 0.0, 1.0, 38.0, 35.0))
    ux, uy = -0.7071067811865475, 0.7071067811865475
    dx_se, dy_se = x - (-21.0), y - 24.5
    s_se = dx_se * ux + dy_se * uy
    perp_se = abs(dx_se * uy - dy_se * ux)
    w_north_pass = (1.0 - _smoothstep(3.5, 8.5, abs(y - 4.5))) * _smoothstep(26.0, 34.0, x)
    w_se_pass = (1.0 - _smoothstep(5.5, 13.5, perp_se)) * _smoothstep(2.0, 8.0, s_se)
    w_creek_canyon = 1.0 - _smoothstep(2.8, 6.0, d_creek)
    pass_open = (1.0 - w_north_pass) * (1.0 - w_se_pass) * (1.0 - w_creek_canyon)
    w_rim = _smoothstep(2.0, 8.0, d_rim) * pass_open * (1.0 - 0.50 * _smoothstep(18.0, 26.0, d_rim))

    a_raw = max(w_slope, w_creek_rock, w_rim)

    # Priority cascade keeps focal zones un-diluted and guarantees R + G + B + A <= 1.0
    a = _clamp(a_raw, 0.0, 1.0)
    b = _clamp(b_raw, 0.0, 1.0) * (1.0 - a)
    g = _clamp(g_raw, 0.0, 1.0) * (1.0 - (a + b))
    r = _clamp(r_raw, 0.0, 1.0) * (1.0 - (a + b + g))
    total = r + g + b + a
    if total > 1.0:
        inv = 1.0 / total
        r, g, b, a = r * inv, g * inv, b * inv, a * inv
    return (r, g, b, a)


def ue_to_bl(x_ue_m: float, y_ue_m: float, z_ue_m: float) -> tuple[float, float, float]:
    return (x_ue_m, -y_ue_m, z_ue_m)


# ---------------------------------------------------------------------------
# Procedural Tileable PBR Texture Synthesizer (pure numpy + Blender PNG save)
# ---------------------------------------------------------------------------

def _save_png(arr: np.ndarray, path: str, non_color: bool = False) -> None:
    os.makedirs(os.path.dirname(path), exist_ok=True)
    h, w = arr.shape[:2]
    img = bpy.data.images.new(os.path.basename(path), w, h, alpha=False, float_buffer=False)
    if non_color:
        img.colorspace_settings.name = "Non-Color"
    rgba = np.ones((h, w, 4), dtype=np.float32)
    if arr.ndim == 2:
        rgba[..., 0] = rgba[..., 1] = rgba[..., 2] = arr
    else:
        rgba[..., :3] = arr[..., :3]
    img.pixels.foreach_set(np.clip(rgba, 0.0, 1.0).ravel())
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()
    bpy.data.images.remove(img)


def _periodic_value_noise_xy(size: int, gx: int, gy: int, seed: int) -> np.ndarray:
    """Fast tileable periodic value noise supporting anisotropic grids (gx, gy)."""
    rng = np.random.default_rng(seed)
    coarse = rng.random((gy, gx), dtype=np.float32)
    cy = np.linspace(0.0, gy, size, endpoint=False, dtype=np.float32)
    cx = np.linspace(0.0, gx, size, endpoint=False, dtype=np.float32)
    iy0 = np.floor(cy).astype(np.int32) % gy
    iy1 = (iy0 + 1) % gy
    fy = cy - np.floor(cy)
    fy = fy * fy * (3.0 - 2.0 * fy)
    ix0 = np.floor(cx).astype(np.int32) % gx
    ix1 = (ix0 + 1) % gx
    fx = cx - np.floor(cx)
    fx = fx * fx * (3.0 - 2.0 * fx)
    c00 = coarse[iy0[:, None], ix0[None, :]]
    c10 = coarse[iy0[:, None], ix1[None, :]]
    c01 = coarse[iy1[:, None], ix0[None, :]]
    c11 = coarse[iy1[:, None], ix1[None, :]]
    top = c00 + (c10 - c00) * fx[None, :]
    bot = c01 + (c11 - c01) * fx[None, :]
    return top + (bot - top) * fy[:, None]


def _periodic_value_noise(size: int, grid: int, seed: int) -> np.ndarray:
    return _periodic_value_noise_xy(size, grid, grid, seed)


def _periodic_fbm(size: int, base_grid: int, octaves: int, seed: int) -> np.ndarray:
    acc = np.zeros((size, size), dtype=np.float32)
    amp = 1.0
    norm = 0.0
    for o in range(octaves):
        acc += amp * _periodic_value_noise(size, base_grid * (1 << o), seed + o * 97)
        norm += amp
        amp *= 0.5
    return acc / norm


def _periodic_fbm_xy(size: int, gx: int, gy: int, octaves: int, seed: int) -> np.ndarray:
    acc = np.zeros((size, size), dtype=np.float32)
    amp = 1.0
    norm = 0.0
    for o in range(octaves):
        acc += amp * _periodic_value_noise_xy(size, gx * (1 << o), gy * (1 << o), seed + o * 97)
        norm += amp
        amp *= 0.5
    return acc / norm


def _periodic_voronoi(
    size: int, cells: int, jitter: float, seed: int
) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    """Tileable 2D Worley Voronoi returning (edge_dist, cell_dist, cell_id_01)."""
    rng = np.random.default_rng(seed)
    pts_x = (np.arange(cells)[:, None] + 0.5 + (rng.random((cells, cells)) - 0.5) * jitter) / cells
    pts_y = (np.arange(cells)[None, :] + 0.5 + (rng.random((cells, cells)) - 0.5) * jitter) / cells
    cell_val = rng.random((cells, cells), dtype=np.float32)

    u = (np.arange(size, dtype=np.float32) + 0.5) / size
    gx, gy = np.meshgrid(u, u, indexing="ij")
    ci = np.floor(gx * cells).astype(np.int32)
    cj = np.floor(gy * cells).astype(np.int32)

    d1 = np.full((size, size), 1e9, dtype=np.float32)
    d2 = np.full((size, size), 1e9, dtype=np.float32)
    cid = np.zeros((size, size), dtype=np.float32)

    for di in (-1, 0, 1):
        for dj in (-1, 0, 1):
            ni = (ci + di) % cells
            nj = (cj + dj) % cells
            px = pts_x[ni, nj] + (ci + di - ni) / cells
            py = pts_y[ni, nj] + (cj + dj - nj) / cells
            dist = np.hypot(gx - px, gy - py).astype(np.float32)
            mask1 = dist < d1
            d2 = np.where(mask1, d1, np.minimum(d2, dist))
            d1 = np.where(mask1, dist, d1)
            cid = np.where(mask1, cell_val[ni, nj], cid)

    edge = np.clip((d2 - d1) * cells, 0.0, 1.0)
    return edge, np.clip(d1 * cells, 0.0, 1.0), cid


def _height_to_normal(height: np.ndarray, strength: float = 3.0) -> np.ndarray:
    """Computes OpenGL tangent-space normal map centered at (0.5, 0.5, 1.0)."""
    dx = (np.roll(height, -1, axis=1) - np.roll(height, 1, axis=1)) * 0.5 * strength
    dy = (np.roll(height, -1, axis=0) - np.roll(height, 1, axis=0)) * 0.5 * strength
    nx = -dx
    ny = -dy
    nz = np.ones_like(height)
    inv_len = 1.0 / np.sqrt(nx * nx + ny * ny + nz * nz + 1e-8)
    out = np.empty((*height.shape, 3), dtype=np.float32)
    out[..., 0] = 0.5 + 0.5 * nx * inv_len
    out[..., 1] = 0.5 + 0.5 * ny * inv_len
    out[..., 2] = 0.5 + 0.5 * nz * inv_len
    return out


def _save_pbr_set(
    prefix: str, bc: np.ndarray, height: np.ndarray, rough: np.ndarray, ao: np.ndarray,
    normal_strength: float = 3.5, metallic: float | np.ndarray = 0.0
) -> None:
    nrm = _height_to_normal(height, strength=normal_strength)
    orm = np.empty((*height.shape, 3), dtype=np.float32)
    orm[..., 0] = np.clip(ao, 0.0, 1.0)
    orm[..., 1] = np.clip(rough, 0.12, 0.98)
    orm[..., 2] = metallic
    # Pass non_color=True for BC too so perceptual sRGB hues write verbatim without double-gamma washout
    _save_png(bc, os.path.join(TEX_DIR, f"{prefix}_BC.png"), non_color=True)
    _save_png(nrm, os.path.join(TEX_DIR, f"{prefix}_N.png"), non_color=True)
    _save_png(orm, os.path.join(TEX_DIR, f"{prefix}_ORM.png"), non_color=True)
    log(f"saved PBR set {prefix} ({height.shape[0]}x{height.shape[1]})")


def _synthesize_pbr_maps(kind: str, size: int) -> tuple[np.ndarray, np.ndarray, np.ndarray, np.ndarray, float]:
    if kind == "Grass":
        macro = _periodic_fbm(size, 6, 4, 101)
        blades = _periodic_fbm_xy(size, 96, 32, 3, 102)
        clumps = _periodic_fbm(size, 24, 3, 103)
        fine = _periodic_value_noise(size, 256, 104)
        height = 0.35 * macro + 0.30 * blades + 0.20 * clumps + 0.15 * fine
        dry = np.clip((macro - 0.52) * 2.4, 0.0, 1.0)
        c_deep = np.array([0.16, 0.28, 0.11], dtype=np.float32)
        c_mid = np.array([0.28, 0.44, 0.18], dtype=np.float32)
        c_tip = np.array([0.46, 0.56, 0.24], dtype=np.float32)
        bc = c_mid * (1.0 - dry[..., None]) + c_tip * dry[..., None]
        bc *= 0.78 + 0.44 * (0.6 * blades + 0.4 * fine)[..., None]
        moss_m = np.clip((clumps - 0.60) * 2.8, 0.0, 0.55)
        bc = np.clip(bc * (1.0 - moss_m[..., None]) + c_deep * moss_m[..., None], 0.0, 1.0)
        rough = 0.80 + 0.15 * (1.0 - blades)
        ao = 0.58 + 0.42 * height
        return bc, height, rough, ao, 3.6

    if kind == "DirtRoad":
        patch = _periodic_fbm(size, 6, 4, 201)
        soil = _periodic_fbm(size, 24, 4, 202)
        grit = _periodic_value_noise(size, 256, 203)
        pebble_edge, _, pid = _periodic_voronoi(size, 36, 0.92, 204)
        pebble_mask = np.clip((pebble_edge - 0.35) * 4.0, 0.0, 1.0) * (pid > 0.78)
        height = 0.35 * patch + 0.35 * soil + 0.18 * grit + 0.22 * pebble_mask
        c_base = np.array([0.44, 0.34, 0.22], dtype=np.float32)
        c_dry = np.array([0.60, 0.49, 0.34], dtype=np.float32)
        c_peb = np.array([0.56, 0.52, 0.44], dtype=np.float32)
        bc = c_base * (1.0 - patch[..., None]) + c_dry * patch[..., None]
        bc *= 0.78 + 0.42 * (0.65 * soil + 0.35 * grit)[..., None]
        bc = np.clip(bc * (1.0 - 0.60 * pebble_mask[..., None]) + c_peb * (0.60 * pebble_mask[..., None]), 0.0, 1.0)
        rough = 0.80 + 0.14 * grit - 0.12 * pebble_mask
        ao = 0.58 + 0.42 * height
        return bc, height, rough, ao, 3.8

    if kind == "Cobble":
        edge, cdist, cid = _periodic_voronoi(size, 14, 0.82, 301)
        grain = _periodic_fbm(size, 48, 3, 302)
        micro = _periodic_value_noise(size, 224, 303)
        stone = np.clip(edge * 2.8, 0.0, 1.0)
        bevel = np.power(stone, 0.55) * (1.0 - 0.18 * cdist)
        height = bevel * (0.78 + 0.14 * grain + 0.08 * micro)
        mortar = 1.0 - stone
        c_stone_a = np.array([0.52, 0.50, 0.47], dtype=np.float32)
        c_stone_b = np.array([0.66, 0.62, 0.55], dtype=np.float32)
        c_mortar = np.array([0.28, 0.26, 0.23], dtype=np.float32)
        stone_col = c_stone_a * (1.0 - cid[..., None]) + c_stone_b * cid[..., None]
        stone_col *= 0.78 + 0.40 * (0.7 * grain + 0.3 * micro)[..., None]
        bc = np.clip(stone_col * (1.0 - mortar[..., None]) + c_mortar * mortar[..., None], 0.0, 1.0)
        rough = 0.62 + 0.22 * (1.0 - grain) + 0.16 * mortar
        ao = 0.42 + 0.58 * np.clip(stone + 0.15 * grain, 0.0, 1.0)
        return bc, height, rough, ao, 5.4

    if kind == "ScorchedAsh":
        ash = _periodic_fbm(size, 10, 4, 401)
        soot = _periodic_fbm(size, 40, 3, 402)
        grit = _periodic_value_noise(size, 256, 403)
        char_edge, _, cid = _periodic_voronoi(size, 24, 0.90, 404)
        char_mask = np.clip((char_edge - 0.24) * 3.0, 0.0, 1.0) * (cid > 0.62)
        height = 0.40 * ash + 0.30 * soot + 0.15 * grit + 0.25 * char_mask
        c_soot = np.array([0.09, 0.085, 0.08], dtype=np.float32)
        c_ash = np.array([0.26, 0.24, 0.22], dtype=np.float32)
        c_char = np.array([0.05, 0.045, 0.04], dtype=np.float32)
        bc = c_soot * (1.0 - ash[..., None]) + c_ash * ash[..., None]
        bc *= 0.80 + 0.38 * (0.6 * soot + 0.4 * grit)[..., None]
        bc = bc * (1.0 - 0.55 * char_mask[..., None]) + c_char * (0.55 * char_mask[..., None])
        rough = 0.85 + 0.12 * grit
        ao = 0.48 + 0.52 * height
        return bc, height, rough, ao, 4.0

    if kind == "Wood":
        coords = np.linspace(0.0, 2.0 * np.pi, size, endpoint=False, dtype=np.float32)
        warp = _periodic_fbm_xy(size, 8, 4, 3, 501)
        rings = 0.5 + 0.5 * np.sin(14.0 * coords[None, :] + 5.0 * warp)
        streaks = _periodic_fbm_xy(size, 96, 8, 3, 502)
        fine = _periodic_value_noise_xy(size, 256, 32, 503)
        plank = np.abs(np.sin(2.0 * coords[None, :]))
        plank_seam = np.clip((plank - 0.03) * 24.0, 0.0, 1.0)
        height = (0.30 * rings + 0.45 * streaks + 0.25 * fine) * plank_seam
        c_dark = np.array([0.20, 0.125, 0.07], dtype=np.float32)
        c_light = np.array([0.39, 0.25, 0.14], dtype=np.float32)
        bc = (c_dark * (1.0 - rings[..., None]) + c_light * rings[..., None])
        bc *= 0.68 + 0.56 * (0.65 * streaks + 0.35 * fine)[..., None]
        bc *= (0.35 + 0.65 * plank_seam[..., None])
        bc = np.clip(bc * 1.15, 0.0, 1.0)
        rough = 0.72 + 0.20 * (1.0 - streaks)
        ao = 0.45 + 0.55 * height
        return bc, height, rough, ao, 4.2

    if kind == "Stone":
        edge, cdist, cid = _periodic_voronoi(size, 8, 0.85, 601)
        cracks = _periodic_fbm(size, 24, 4, 602)
        micro = _periodic_value_noise(size, 192, 604)
        moss = _periodic_fbm(size, 8, 3, 603)
        stone = np.clip(edge * 3.0, 0.0, 1.0)
        height = stone * (0.65 + 0.25 * cracks + 0.10 * micro) * (1.0 - 0.15 * cdist)
        moss_m = np.clip((moss - 0.55) * 2.5, 0.0, 0.65) * (0.35 + 0.65 * (1.0 - stone))
        c_s0 = np.array([0.33, 0.32, 0.30], dtype=np.float32)
        c_s1 = np.array([0.47, 0.44, 0.39], dtype=np.float32)
        c_moss = np.array([0.19, 0.26, 0.13], dtype=np.float32)
        bc = (c_s0 * (1.0 - cid[..., None]) + c_s1 * cid[..., None]) * (0.78 + 0.40 * (0.7 * cracks + 0.3 * micro)[..., None])
        bc = np.clip((bc * (1.0 - moss_m[..., None]) + c_moss * moss_m[..., None]) * 1.15, 0.0, 1.0)
        rough = 0.68 + 0.22 * (1.0 - cracks)
        ao = 0.45 + 0.55 * np.clip(stone + 0.2 * cracks, 0.0, 1.0)
        return bc, height, rough, ao, 5.0

    if kind == "CliffRock":
        # Stratified mossy gray-brown mountain granite with organic warped strata fissures & moss pockets
        coords = np.linspace(0.0, 2.0 * np.pi, size, endpoint=False, dtype=np.float32)
        warp = _periodic_fbm_xy(size, 6, 6, 4, 901)
        strata_wave = np.sin(8.0 * coords[:, None] + 5.5 * warp)
        strata_ledge = 0.5 + 0.5 * strata_wave
        fissure = np.clip(1.0 - np.abs(strata_wave) * 4.5, 0.0, 1.0)
        macro_rock = _periodic_fbm(size, 8, 5, 906)
        strata_rock = _periodic_fbm_xy(size, 18, 6, 4, 907)
        edge, cdist, cid = _periodic_voronoi(size, 12, 0.90, 902)
        cracks = np.clip(1.0 - edge * 4.2, 0.0, 1.0) * (0.35 + 0.65 * macro_rock)
        grain = _periodic_fbm(size, 32, 4, 903)
        fine = _periodic_value_noise(size, 256, 904)
        moss = _periodic_fbm(size, 8, 3, 905)
        height = (
            0.34 * macro_rock
            + 0.28 * strata_rock
            + 0.18 * strata_ledge
            + 0.12 * grain
            + 0.08 * fine
        ) * (1.0 - 0.10 * cdist)
        height = np.clip(height * (1.0 - 0.48 * fissure) * (1.0 - 0.38 * cracks), 0.0, 1.0)
        moss_m = np.clip((moss - 0.52) * 2.6, 0.0, 0.68) * np.clip(
            0.30 + 0.70 * (1.0 - strata_ledge) + 0.40 * fissure, 0.0, 1.0
        )
        c_dark = np.array([0.30, 0.29, 0.27], dtype=np.float32)
        c_warm = np.array([0.54, 0.49, 0.42], dtype=np.float32)
        c_fissure = np.array([0.17, 0.16, 0.15], dtype=np.float32)
        c_moss = np.array([0.24, 0.38, 0.16], dtype=np.float32)
        tone = np.clip(0.65 * macro_rock + 0.20 * strata_rock + 0.15 * cid, 0.0, 1.0)
        rock_col = c_dark * (1.0 - tone[..., None]) + c_warm * tone[..., None]
        rock_col *= 0.72 + 0.48 * (0.55 * grain + 0.45 * fine)[..., None]
        crevice = np.clip(np.maximum(fissure, cracks * 0.85), 0.0, 1.0)
        rock_col = rock_col * (1.0 - 0.68 * crevice[..., None]) + c_fissure * (0.68 * crevice[..., None])
        bc = np.clip(rock_col * (1.0 - moss_m[..., None]) + c_moss * moss_m[..., None], 0.0, 1.0)
        rough = 0.66 + 0.20 * (1.0 - grain) + 0.12 * moss_m + 0.10 * crevice
        ao = 0.36 + 0.64 * np.clip(height + 0.12 * strata_ledge, 0.0, 1.0)
        return bc, height, rough, ao, 5.6

    if kind == "FoliagePine":
        n1 = _periodic_fbm_xy(size, 48, 12, 3, 701)
        n2 = _periodic_fbm_xy(size, 12, 48, 3, 702)
        tufts = _periodic_fbm(size, 16, 3, 703)
        fine = _periodic_value_noise(size, 192, 704)
        needles = np.maximum(n1, n2)
        height = 0.50 * needles + 0.30 * tufts + 0.20 * fine
        c_deep = np.array([0.055, 0.125, 0.065], dtype=np.float32)
        c_tip = np.array([0.17, 0.29, 0.14], dtype=np.float32)
        bc = c_deep * (1.0 - height[..., None]) + c_tip * height[..., None]
        rough = 0.66 + 0.18 * (1.0 - needles)
        ao = 0.40 + 0.60 * height
        return bc, height, rough, ao, 4.0

    # FoliageAutumn: dense overlapping wrapped leaf stamps in gold, amber, russet & olive
    rng = np.random.default_rng(801)
    palette = (
        np.array([0.78, 0.52, 0.12], dtype=np.float32),
        np.array([0.66, 0.36, 0.10], dtype=np.float32),
        np.array([0.52, 0.22, 0.08], dtype=np.float32),
        np.array([0.46, 0.41, 0.13], dtype=np.float32),
    )
    bc = np.tile(np.array([0.24, 0.15, 0.06], dtype=np.float32), (size, size, 1))
    height = np.full((size, size), 0.18, dtype=np.float32)
    ao = np.full((size, size), 0.38, dtype=np.float32)
    rx_max = int(size * 0.055)
    ly, lx = np.mgrid[-rx_max:rx_max + 1, -rx_max:rx_max + 1]
    for k in range(680):
        cx = int(rng.integers(0, size))
        cy = int(rng.integers(0, size))
        ang = float(rng.uniform(0.0, 2.0 * np.pi))
        ca, sa = math.cos(ang), math.sin(ang)
        rx = float(rng.uniform(size * 0.025, size * 0.048))
        ry = rx * float(rng.uniform(0.45, 0.65))
        u = (lx * ca + ly * sa) / rx
        v = (-lx * sa + ly * ca) / ry
        # Pointed oval leaf silhouette with central rib shade
        dist2 = u * u + v * v * (1.0 + 0.35 * u * u)
        mask = dist2 <= 1.0
        if not mask.any():
            continue
        col = palette[k % len(palette)] * float(rng.uniform(0.84, 1.16))
        shade = 0.85 + 0.25 * (1.0 - dist2[mask]) - 0.10 * np.exp(-12.0 * v[mask] * v[mask])
        hval = 0.45 + 0.55 * (1.0 - dist2[mask])
        iy = (cy + ly[mask]) % size
        ix = (cx + lx[mask]) % size
        bc[iy, ix] = np.clip(col * shade[:, None], 0.0, 1.0)
        height[iy, ix] = np.maximum(height[iy, ix], hval)
        ao[iy, ix] = 0.55 + 0.45 * (1.0 - dist2[mask])
    fine_leaf = _periodic_value_noise(size, 192, 802)
    height = 0.85 * height + 0.15 * fine_leaf
    rough = 0.56 + 0.22 * (1.0 - height)
    return bc, height, rough, ao, 3.8


def generate_all_textures() -> dict[str, dict[str, str]]:
    specs = (
        ("Grass", 2048),
        ("DirtRoad", 2048),
        ("Cobble", 2048),
        ("ScorchedAsh", 2048),
        ("CliffRock", 2048),
        ("Wood", 1024),
        ("Stone", 1024),
        ("FoliagePine", 1024),
        ("FoliageAutumn", 1024),
    )
    tex_paths: dict[str, dict[str, str]] = {}
    for kind, size in specs:
        prefix = f"T_Seles_{kind}"
        bc, height, rough, ao, strength = _synthesize_pbr_maps(kind, size)
        _save_pbr_set(prefix, bc, height, rough, ao, normal_strength=strength)
        tex_paths[kind] = {
            "BC": os.path.join(TEX_DIR, f"{prefix}_BC.png"),
            "N": os.path.join(TEX_DIR, f"{prefix}_N.png"),
            "ORM": os.path.join(TEX_DIR, f"{prefix}_ORM.png"),
        }
    return tex_paths


# ---------------------------------------------------------------------------
# Blender Material & Mesh Helpers
# ---------------------------------------------------------------------------

def make_pbr_material(name: str, paths: dict[str, str] | None = None) -> bpy.types.Material:
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    if paths is None:
        # Water material (translucent deep blue-green)
        bsdf.inputs["Base Color"].default_value = (0.06, 0.22, 0.25, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.08
        bsdf.inputs["Alpha"].default_value = 0.78
        return mat

    def tex_node(path: str, non_color: bool) -> bpy.types.ShaderNodeTexImage:
        n = nt.nodes.new("ShaderNodeTexImage")
        n.image = bpy.data.images.load(path, check_existing=True)
        if non_color:
            n.image.colorspace_settings.name = "Non-Color"
        return n

    bc = tex_node(paths["BC"], False)
    orm = tex_node(paths["ORM"], True)
    nrm = tex_node(paths["N"], True)
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    nmap = nt.nodes.new("ShaderNodeNormalMap")
    nt.links.new(bc.outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(orm.outputs["Color"], sep.inputs["Color"])
    nt.links.new(sep.outputs["Green"], bsdf.inputs["Roughness"])
    nt.links.new(sep.outputs["Blue"], bsdf.inputs["Metallic"])
    nt.links.new(nrm.outputs["Color"], nmap.inputs["Color"])
    nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def activate(obj: bpy.types.Object) -> None:
    if bpy.context.object is not None and bpy.context.object.mode != "OBJECT":
        bpy.ops.object.mode_set(mode="OBJECT")
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj


def apply_box_uv(bm: bmesh.types.BMesh, uv_scale: float = 0.5) -> None:
    uv_layer = bm.loops.layers.uv.verify()
    bm.normal_update()
    for f in bm.faces:
        n = f.normal
        ax, ay, az = abs(n.x), abs(n.y), abs(n.z)
        for loop in f.loops:
            co = loop.vert.co
            if az >= ax and az >= ay:
                loop[uv_layer].uv = (co.x * uv_scale, co.y * uv_scale)
            elif ax >= ay:
                loop[uv_layer].uv = (co.y * uv_scale, co.z * uv_scale)
            else:
                loop[uv_layer].uv = (co.x * uv_scale, co.z * uv_scale)


def add_box(
    bm: bmesh.types.BMesh,
    center: tuple[float, float, float],
    size: tuple[float, float, float],
    rot_euler: tuple[float, float, float] = (0.0, 0.0, 0.0),
    mat_idx: int = 0,
    bevel: float = 0.0,
    smooth: bool = False,
) -> list[bmesh.types.BMFace]:
    mat_scale = mathutils.Matrix.Diagonal((size[0], size[1], size[2], 1.0))
    mat_rot = mathutils.Euler(rot_euler, "XYZ").to_matrix().to_4x4()
    mat_loc = mathutils.Matrix.Translation(center)
    xform = mat_loc @ mat_rot @ mat_scale
    res = bmesh.ops.create_cube(bm, size=1.0, matrix=xform)
    verts = res["verts"]
    faces = list({f for v in verts for f in v.link_faces})
    if bevel > 1e-4:
        edges = list({e for f in faces for e in f.edges})
        bev = bmesh.ops.bevel(bm, geom=edges, offset=bevel, segments=1, affect="EDGES")
        faces = list({f for f in faces if f.is_valid} | {f for f in bev["faces"] if f.is_valid})
    for f in faces:
        f.material_index = mat_idx
        f.smooth = smooth
    return faces


def add_tapered_limb(
    bm: bmesh.types.BMesh,
    p0: tuple[float, float, float],
    p1: tuple[float, float, float],
    r0: float,
    r1: float,
    segments: int = 8,
    mat_idx: int = 0,
    smooth: bool = True,
) -> None:
    v0 = mathutils.Vector(p0)
    v1 = mathutils.Vector(p1)
    axis = v1 - v0
    length = axis.length
    if length < 1e-5:
        return
    quat = axis.normalized().to_track_quat("Z", "Y")
    xform = mathutils.Matrix.Translation((v0 + v1) * 0.5) @ quat.to_matrix().to_4x4()
    res = bmesh.ops.create_cone(
        bm,
        cap_ends=True,
        cap_tris=False,
        segments=segments,
        radius1=r0,
        radius2=r1,
        depth=length,
        matrix=xform,
    )
    verts = res["verts"]
    for f in {f for v in verts for f in v.link_faces}:
        f.material_index = mat_idx
        f.smooth = smooth


def add_spoked_wheel(
    bm: bmesh.types.BMesh,
    center: tuple[float, float, float],
    radius: float,
    width: float,
    spokes: int = 8,
    mat_idx: int = 0,
) -> None:
    # Rim built as segmented closed ring along X=center[0], wheel in YZ plane
    cx, cy, cz = center
    segs = 16
    inner_r = radius * 0.78
    half_w = width * 0.5
    ring_verts: list[tuple] = []
    for i in range(segs):
        ang = 2.0 * math.pi * i / segs
        ca, sa = math.cos(ang), math.sin(ang)
        vo_l = bm.verts.new((cx - half_w, cy + radius * ca, cz + radius * sa))
        vo_r = bm.verts.new((cx + half_w, cy + radius * ca, cz + radius * sa))
        vi_l = bm.verts.new((cx - half_w, cy + inner_r * ca, cz + inner_r * sa))
        vi_r = bm.verts.new((cx + half_w, cy + inner_r * ca, cz + inner_r * sa))
        ring_verts.append((vo_l, vo_r, vi_l, vi_r))
    for i in range(segs):
        j = (i + 1) % segs
        a = ring_verts[i]
        b = ring_verts[j]
        for quad in (
            (a[0], a[1], b[1], b[0]),
            (a[1], a[3], b[3], b[1]),
            (a[3], a[2], b[2], b[3]),
            (a[2], a[0], b[0], b[2]),
        ):
            f = bm.faces.new(quad)
            f.material_index = mat_idx
            f.smooth = False
    # Hub + spokes
    add_tapered_limb(bm, (cx - half_w * 1.4, cy, cz), (cx + half_w * 1.4, cy, cz), radius * 0.18, radius * 0.18, 10, mat_idx, False)
    for k in range(spokes):
        ang = 2.0 * math.pi * k / spokes
        py = cy + inner_r * 1.02 * math.cos(ang)
        pz = cz + inner_r * 1.02 * math.sin(ang)
        add_tapered_limb(bm, (cx, cy, cz), (cx, py, pz), radius * 0.055, radius * 0.045, 6, mat_idx, False)


def create_mesh_object(name: str, bm: bmesh.types.BMesh, materials: list[bpy.types.Material], collection: bpy.types.Collection) -> bpy.types.Object:
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    collection.objects.link(obj)
    for mat in materials:
        mesh.materials.append(mat)
    mesh.update()
    return obj


def export_static_glb(obj: bpy.types.Object, filepath: str) -> None:
    os.makedirs(os.path.dirname(filepath), exist_ok=True)
    activate(obj)
    has_vcol = bool(
        obj.data and getattr(obj.data, "color_attributes", None) and len(obj.data.color_attributes) > 0
    )
    if has_vcol and obj.data.color_attributes.render_color_index < 0:
        obj.data.color_attributes.render_color_index = max(0, obj.data.color_attributes.active_color_index)
    bpy.ops.export_scene.gltf(
        filepath=filepath,
        export_format="GLB",
        use_selection=True,
        export_animations=False,
        export_skins=False,
        export_materials="EXPORT",
        export_image_format="NONE",
        export_yup=True,
        export_apply=False,
        export_texcoords=True,
        export_normals=True,
        export_tangents=False,
        export_morph=False,
        export_vertex_color="ACTIVE" if has_vcol else "NONE",
    )
    log(
        f"exported {os.path.basename(filepath)} ({len(obj.data.polygons)} polys, "
        f"{len(obj.data.materials)} slots, vcol={has_vcol})"
    )


# ---------------------------------------------------------------------------
# 10 Mesh Builders
# ---------------------------------------------------------------------------

def build_terrain(materials: list[bpy.types.Material], col: bpy.types.Collection) -> bpy.types.Object:
    bm = bmesh.new()
    splat_layer = bm.verts.layers.float_color.new("SplatWeights")
    grid_n = 200
    span_m = 132.0
    half_m = span_m * 0.5
    stair_ax, stair_ay = 7.0, -18.5
    stair_bx, stair_by = 13.5, -21.0

    verts = []
    max_w = [0.0, 0.0, 0.0, 0.0]
    sum_w = [0.0, 0.0, 0.0, 0.0]
    grass_sum = 0.0
    v_count = 0
    for i in range(grid_n + 1):
        row = []
        x_ue = -half_m + span_m * (i / grid_n)
        for j in range(grid_n + 1):
            y_ue = -half_m + span_m * (j / grid_n)
            z_ue = sample_terrain_height_m(x_ue, y_ue)
            # Depress terrain grid strictly inside graveyard stair bed so solid steps/curbs never Z-fight
            d_stair, t_stair = _dist_point_segment_2d(x_ue, y_ue, stair_ax, stair_ay, stair_bx, stair_by)
            if d_stair <= 1.65 and 0.02 <= t_stair <= 0.98:
                w_across = 1.0 - _smoothstep(1.38, 1.65, d_stair)
                w_along = _smoothstep(0.02, 0.06, t_stair) * (1.0 - _smoothstep(0.94, 0.98, t_stair))
                z_ue -= 0.45 * w_across * w_along
            v = bm.verts.new(ue_to_bl(x_ue, y_ue, z_ue))
            weights = compute_terrain_splat_weights(x_ue, y_ue)
            v[splat_layer] = weights
            for k in range(4):
                max_w[k] = max(max_w[k], weights[k])
                sum_w[k] += weights[k]
            grass_sum += max(0.0, 1.0 - min(1.0, sum(weights)))
            v_count += 1
            row.append(v)
        verts.append(row)

    for i in range(grid_n):
        for j in range(grid_n):
            v00 = verts[i][j]
            v01 = verts[i][j + 1]
            v11 = verts[i + 1][j + 1]
            v10 = verts[i + 1][j]
            # Alternating isotropic diagonal split; CCW looking from +Z_bl
            if (i + j) % 2 == 0:
                tris = ((v00, v01, v11), (v00, v11, v10))
            else:
                tris = ((v00, v01, v10), (v01, v11, v10))
            for tri in tris:
                f = bm.faces.new(tri)
                f.material_index = 0
                f.smooth = True

    bm.normal_update()
    for f in bm.faces:
        if f.normal.z < 0.0:
            f.normal_flip()

    # Add 11 sculpted stone stair treads along (+7.0, -18.5) -> (+13.5, -21.0) painted 100% Cobble (G=1.0)
    ax, ay = stair_ax, stair_ay
    bx, by = stair_bx, stair_by
    dx, dy = bx - ax, by - ay
    yaw_ue = math.atan2(dy, dx)
    yaw_bl = -yaw_ue
    num_steps = 11
    step_len = math.hypot(dx, dy) / num_steps
    stair_faces = []
    for s in range(num_steps):
        t = (s + 0.5) / num_steps
        sx = _lerp(ax, bx, t)
        sy = _lerp(ay, by, t)
        sz = sample_terrain_height_m(sx, sy)
        # Keep z_top at sz + 0.12 (identical footstep height) while extending 0.72 m down into the -0.45 m depressed bed
        faces = add_box(
            bm,
            ue_to_bl(sx, sy, sz - 0.24),
            (step_len * 1.14, 3.25, 0.72),
            rot_euler=(0.0, 0.0, yaw_bl),
            mat_idx=0,
            bevel=0.02,
            smooth=False,
        )
        stair_faces.extend(faces)
    # Flanking low stone stair cheek curbs extending cleanly into depressed bed (z_top = 1.50, height = 0.92 m)
    nx_u, ny_u = -dy / math.hypot(dx, dy), dx / math.hypot(dx, dy)
    for side in (-1.0, 1.0):
        cx_ue = 0.5 * (ax + bx) + side * 1.74 * nx_u
        cy_ue = 0.5 * (ay + by) + side * 1.74 * ny_u
        cz_ue = 1.04
        pitch_bl = math.atan2(2.20, math.hypot(dx, dy))
        faces = add_box(
            bm,
            ue_to_bl(cx_ue, cy_ue, cz_ue),
            (math.hypot(dx, dy) + 0.5, 0.30, 0.92),
            rot_euler=(0.0, -pitch_bl, yaw_bl),
            mat_idx=0,
            bevel=0.02,
            smooth=False,
        )
        stair_faces.extend(faces)

    bmesh.ops.triangulate(bm, faces=stair_faces)
    bmesh.ops.recalc_face_normals(bm, faces=stair_faces)
    stair_verts = {v for f in stair_faces if f.is_valid for v in f.verts}
    for f in stair_faces:
        if f.is_valid:
            f.material_index = 0
    for v in stair_verts:
        v[splat_layer] = (0.0, 1.0, 0.0, 0.0)

    # World-space box-projected UV mapping (6 m per tile) so stairs/curbs never collapse to zero UV area
    uv_layer = bm.loops.layers.uv.verify()
    for f in bm.faces:
        n = f.normal
        use_yz = abs(n.x) >= 0.55 and abs(n.z) < 0.55
        use_xz = abs(n.y) >= 0.55 and abs(n.z) < 0.55
        for loop in f.loops:
            co = loop.vert.co
            if use_yz:
                loop[uv_layer].uv = (co.y / 6.0, co.z / 6.0)
            elif use_xz:
                loop[uv_layer].uv = (co.x / 6.0, co.z / 6.0)
            else:
                loop[uv_layer].uv = (co.x / 6.0, -co.y / 6.0)

    mean_grass = grass_sum / max(1, v_count)
    log(
        f"terrain SplatWeights max(R/G/B/A)={[round(x, 3) for x in max_w]}, "
        f"mean(R/G/B/A)={[round(s / v_count, 4) for s in sum_w]}, mean(Grass)={mean_grass:.4f}"
    )
    assert all(m > 0.85 for m in max_w), f"Terrain splat channel missing coverage: {max_w}"
    assert mean_grass > 0.15, f"Residual Grass coverage too low: {mean_grass:.4f}"

    obj = create_mesh_object("SM_Seles_Terrain", bm, materials, col)
    obj.data.color_attributes.active_color_index = 0
    obj.data.color_attributes.render_color_index = 0
    return obj


def _sample_vista_ring_height_m(x_ue: float, y_ue: float) -> float:
    """Closed-form alpine vista elevation (meters) seamlessly tucked under SM_Seles_Terrain inside +-62 m and sealed at +-66 m."""
    r = math.hypot(x_ue, y_ue)
    ang = math.atan2(y_ue, x_ue)
    seam_drop = _lerp(1.2, -0.08, _smoothstep(61.5, 66.0, max(abs(x_ue), abs(y_ue))))
    z_rim = sample_terrain_height_m(x_ue, y_ue) - seam_drop

    # Keep inner overlap tucked cleanly beneath SM_Seles_Terrain before rising outside +-64 m
    d_box = max(0.0, _box_sdf_2d(x_ue, y_ue, 0.0, 0.0, 64.0, 64.0))
    w_outer = _smoothstep(0.0, 26.0, d_box) * _smoothstep(64.0, 100.0, r)
    if w_outer <= 1e-5:
        return z_rim

    # Gently open toward SE sun direction (+135 deg in UE +X North / +Y East) so golden light floods village
    se_align = 0.5 + 0.5 * math.cos(ang - math.radians(135.0))
    dir_amp = 1.0 - 0.42 * se_align

    ridge1 = math.exp(-((r - 122.0) / 34.0) ** 2)
    ridge2 = math.exp(-((r - 215.0) / 48.0) ** 2)
    ridge3 = math.exp(-((r - 315.0) / 54.0) ** 2)

    harm1 = 0.55 + 0.25 * math.sin(5.0 * ang + 0.4) + 0.14 * math.cos(11.0 * ang - 1.1) + 0.08 * math.sin(19.0 * ang + 0.7)
    harm2 = 0.58 + 0.24 * math.cos(7.0 * ang - 0.8) + 0.13 * math.sin(13.0 * ang + 1.5) + 0.08 * math.cos(23.0 * ang - 0.3)
    harm3 = 0.60 + 0.22 * math.sin(6.0 * ang + 1.9) + 0.14 * math.cos(15.0 * ang - 0.5) + 0.08 * math.sin(27.0 * ang + 1.2)

    base_elev = 14.0 + 22.0 * _smoothstep(82.0, 340.0, r)
    detail = 3.5 * math.sin(0.045 * x_ue + 0.032 * y_ue) * math.cos(0.038 * x_ue - 0.051 * y_ue)
    z_alpine = (base_elev + 32.0 * ridge1 * harm1 + 60.0 * ridge2 * harm2 + 84.0 * ridge3 * harm3 + detail) * dir_amp
    z_alpine = _clamp(z_alpine, 10.0, 118.0)

    # Keep North Forest Exit valley open past North Gate (+X, Y ~ +4.5 m) into distant alpine peaks
    north_valley_w = (1.0 - _smoothstep(6.0, 26.0, abs(y_ue - 4.5))) * _smoothstep(58.0, 76.0, x_ue) * (1.0 - _smoothstep(140.0, 235.0, r))
    if north_valley_w > 1e-4:
        valley_floor = max(z_rim, 1.8 + 20.0 * _smoothstep(66.0, 210.0, r))
        z_alpine = _lerp(z_alpine, valley_floor, north_valley_w)

    return _lerp(z_rim, z_alpine, w_outer)


def build_vista_ring(materials: list[bpy.types.Material], col: bpy.types.Collection) -> bpy.types.Object:
    """720 m outer alpine horizon ring (r=60..360 m) with COLOR_0 VistaWeights (R=Forest, G=Granite, B=Snow)."""
    bm = bmesh.new()
    vista_layer = bm.verts.layers.float_color.new("VistaWeights")
    n_ang = 160
    n_rad = 44
    r_in = 60.0
    r_out = 360.0

    rings: list[list[bmesh.types.BMVert]] = []
    max_w = [0.0, 0.0, 0.0]
    min_z, max_z = 1e9, -1e9
    eps = 1.5

    for j in range(n_rad + 1):
        t_r = j / n_rad
        rad = _lerp(r_in, r_out, t_r ** 1.7)
        ring: list[bmesh.types.BMVert] = []
        for i in range(n_ang):
            ang = 2.0 * math.pi * i / n_ang
            x_ue = rad * math.cos(ang)
            y_ue = rad * math.sin(ang)
            z_ue = _sample_vista_ring_height_m(x_ue, y_ue)
            min_z = min(min_z, z_ue)
            max_z = max(max_z, z_ue)

            gx = (_sample_vista_ring_height_m(x_ue + eps, y_ue) - _sample_vista_ring_height_m(x_ue - eps, y_ue)) / (2.0 * eps)
            gy = (_sample_vista_ring_height_m(x_ue, y_ue + eps) - _sample_vista_ring_height_m(x_ue, y_ue - eps)) / (2.0 * eps)
            slope = math.hypot(gx, gy)

            snow_mod = 0.78 + 0.22 * math.cos(5.0 * ang + 0.8)
            b_raw = _clamp(_smoothstep(74.0, 102.0, z_ue) * snow_mod * (1.0 - 0.48 * _smoothstep(0.62, 1.12, slope)), 0.0, 1.0)
            g_raw = _clamp(
                max(
                    _smoothstep(35.0, 58.0, z_ue) * (1.0 - _smoothstep(88.0, 106.0, z_ue)),
                    _smoothstep(0.35, 0.72, slope),
                ) * (1.0 - 0.70 * b_raw),
                0.0,
                1.0,
            )
            r_raw = _clamp(
                (1.0 - _smoothstep(34.0, 56.0, z_ue)) * (1.0 - 0.65 * _smoothstep(0.42, 0.80, slope)) * (1.0 - 0.80 * b_raw),
                0.0,
                1.0,
            )
            w_sum = r_raw + g_raw + b_raw
            if w_sum < 1e-4:
                r_w, g_w, b_w = 1.0, 0.0, 0.0
            else:
                inv = 1.0 / w_sum
                r_w, g_w, b_w = r_raw * inv, g_raw * inv, b_raw * inv

            v = bm.verts.new(ue_to_bl(x_ue, y_ue, z_ue))
            v[vista_layer] = (r_w, g_w, b_w, 1.0)
            max_w[0] = max(max_w[0], r_w)
            max_w[1] = max(max_w[1], g_w)
            max_w[2] = max(max_w[2], b_w)
            ring.append(v)
        rings.append(ring)

    for j in range(n_rad):
        for i in range(n_ang):
            inext = (i + 1) % n_ang
            v00 = rings[j][i]
            v01 = rings[j][inext]
            v11 = rings[j + 1][inext]
            v10 = rings[j + 1][i]
            if (i + j) % 2 == 0:
                tris = ((v00, v10, v11), (v00, v11, v01))
            else:
                tris = ((v00, v10, v01), (v01, v10, v11))
            for tri in tris:
                f = bm.faces.new(tri)
                f.material_index = 0
                f.smooth = True

    bm.normal_update()
    for f in bm.faces:
        if f.normal.z < 0.0:
            f.normal_flip()

    uv_layer = bm.loops.layers.uv.verify()
    for f in bm.faces:
        for loop in f.loops:
            co = loop.vert.co
            loop[uv_layer].uv = (co.x / 32.0, -co.y / 32.0)

    log(
        f"vista ring Z=[{min_z:.2f}, {max_z:.2f}] m, VistaWeights max(R/G/B)={[round(x, 3) for x in max_w]}"
    )
    obj = create_mesh_object("SM_Seles_VistaRing", bm, materials, col)
    obj.data.color_attributes.active_color_index = 0
    obj.data.color_attributes.render_color_index = 0
    return obj


def _centripetal_catmull_rom_2d(
    p0: tuple[float, float],
    p1: tuple[float, float],
    p2: tuple[float, float],
    p3: tuple[float, float],
    u_frac: float,
) -> tuple[float, float]:
    """Closed-form centripetal Catmull-Rom evaluation (alpha=0.5) for u_frac in [0, 1]."""
    dt0 = max(math.hypot(p1[0] - p0[0], p1[1] - p0[1]) ** 0.5, 1e-4)
    dt1 = max(math.hypot(p2[0] - p1[0], p2[1] - p1[1]) ** 0.5, 1e-4)
    dt2 = max(math.hypot(p3[0] - p2[0], p3[1] - p2[1]) ** 0.5, 1e-4)
    t0 = 0.0
    t1 = dt0
    t2 = t1 + dt1
    t3 = t2 + dt2
    t = _lerp(t1, t2, u_frac)

    def _blend(a: tuple[float, float], b: tuple[float, float], ta: float, tb: float) -> tuple[float, float]:
        denom = max(tb - ta, 1e-6)
        wa = (tb - t) / denom
        wb = (t - ta) / denom
        return (wa * a[0] + wb * b[0], wa * a[1] + wb * b[1])

    a1 = _blend(p0, p1, t0, t1)
    a2 = _blend(p1, p2, t1, t2)
    a3 = _blend(p2, p3, t2, t3)
    b1 = _blend(a1, a2, t0, t2)
    b2 = _blend(a2, a3, t1, t3)
    return _blend(b1, b2, t1, t2)


def build_creek_water(materials: list[bpy.types.Material], col: bpy.types.Collection) -> bpy.types.Object:
    bm = bmesh.new()
    # 4x denser closed-form centripetal Catmull-Rom spline along CREEK_POINTS_UE_M at Z = -0.42 m
    pts = list(CREEK_POINTS_UE_M)
    p_start = (2.0 * pts[0][0] - pts[1][0], 2.0 * pts[0][1] - pts[1][1])
    p_end = (2.0 * pts[-1][0] - pts[-2][0], 2.0 * pts[-1][1] - pts[-2][1])
    ext = [p_start] + pts + [p_end]
    samples: list[tuple[float, float]] = []
    sub_per_seg = 28
    for i in range(1, len(ext) - 2):
        p0, p1, p2, p3 = ext[i - 1], ext[i], ext[i + 1], ext[i + 2]
        for k in range(sub_per_seg):
            samples.append(_centripetal_catmull_rom_2d(p0, p1, p2, p3, k / sub_per_seg))
    samples.append(pts[-1])

    cross_n = 6
    water_z = -0.42
    rings = []
    uv_layer = bm.loops.layers.uv.verify()
    s_dist = 0.0
    for idx, (x_ue, y_ue) in enumerate(samples):
        if idx > 0:
            s_dist += math.hypot(x_ue - samples[idx - 1][0], y_ue - samples[idx - 1][1])
        p_prev = samples[max(0, idx - 1)]
        p_next = samples[min(len(samples) - 1, idx + 1)]
        tx, ty = p_next[0] - p_prev[0], p_next[1] - p_prev[1]
        tlen = max(math.hypot(tx, ty), 1e-6)
        # Right-hand perpendicular in UE (tx, ty) -> (ty, -tx)
        nx_ue, ny_ue = ty / tlen, -tx / tlen
        # Widen gently around northern waterfall plunge pool (34.0, 42.0) -> (26.0, 38.5)
        pool_w = 1.0 - _smoothstep(6.0, 14.5, s_dist)
        half_width = _lerp(2.15, 2.85, pool_w)
        row = []
        for c in range(cross_n + 1):
            frac = (c / cross_n) * 2.0 - 1.0
            px = x_ue + nx_ue * half_width * frac
            py = y_ue + ny_ue * half_width * frac
            row.append((bm.verts.new(ue_to_bl(px, py, water_z)), s_dist / 4.0, c / cross_n))
        rings.append(row)

    for idx in range(len(rings) - 1):
        for c in range(cross_n):
            v00, u00, v_00 = rings[idx][c]
            v01, u01, v_01 = rings[idx][c + 1]
            v11, u11, v_11 = rings[idx + 1][c + 1]
            v10, u10, v_10 = rings[idx + 1][c]
            f = bm.faces.new((v00, v10, v11, v01))
            f.material_index = 0
            f.smooth = True
            uvs = ((u00, v_00), (u10, v_10), (u11, v_11), (u01, v_01))
            for loop, uv in zip(f.loops, uvs):
                loop[uv_layer].uv = uv

    bmesh.ops.triangulate(bm, faces=bm.faces)
    bm.normal_update()
    for f in bm.faces:
        if f.normal.z < 0.0:
            f.normal_flip()
    return create_mesh_object("SM_Seles_CreekWater", bm, materials, col)


def build_pine_tree(materials: list[bpy.types.Material], col: bpy.types.Collection) -> bpy.types.Object:
    bm = bmesh.new()
    # Trunk (slot 0) with 5 flared root buttresses grounded at Z=0
    add_tapered_limb(bm, (0.0, 0.0, 0.0), (0.05, 0.03, 3.2), 0.36, 0.24, 12, 0, True)
    add_tapered_limb(bm, (0.05, 0.03, 3.15), (-0.04, 0.05, 6.8), 0.24, 0.13, 10, 0, True)
    add_tapered_limb(bm, (-0.04, 0.05, 6.75), (0.0, 0.0, 10.2), 0.13, 0.03, 8, 0, True)
    for k in range(5):
        ang = 2.0 * math.pi * k / 5.0 + 0.3
        add_tapered_limb(
            bm,
            (0.48 * math.cos(ang), 0.48 * math.sin(ang), 0.0),
            (0.10 * math.cos(ang), 0.10 * math.sin(ang), 0.95),
            0.14,
            0.08,
            6,
            0,
            True,
        )
    # Lower weathered dead branch stubs
    for bz, bang in ((1.6, 0.4), (2.05, 2.7), (2.3, 4.9)):
        add_tapered_limb(
            bm,
            (0.05, 0.0, bz),
            (0.75 * math.cos(bang), 0.75 * math.sin(bang), bz - 0.12),
            0.055,
            0.015,
            5,
            0,
            False,
        )

    # 9 lush tiered closed 3D spruce bough skirts with dual ring subdivisions (slot 1)
    tiers = (
        (2.3, 2.45, 1.55, 14, 0.00),
        (3.2, 2.25, 1.48, 13, 0.25),
        (4.1, 2.02, 1.40, 13, 0.52),
        (5.0, 1.80, 1.32, 12, 0.16),
        (5.9, 1.56, 1.24, 11, 0.44),
        (6.8, 1.32, 1.16, 11, 0.20),
        (7.7, 1.06, 1.08, 10, 0.50),
        (8.6, 0.80, 1.02, 9, 0.14),
        (9.4, 0.54, 1.28, 8, 0.42),
    )
    for z_base, rad, height, lobes, phase in tiers:
        n_ring = lobes * 3
        bot_outer = []
        mid_ring = []
        top_pt = bm.verts.new((0.0, 0.0, z_base + height))
        bot_ctr = bm.verts.new((0.0, 0.0, z_base + 0.26))
        for i in range(n_ring):
            ang = 2.0 * math.pi * i / n_ring + phase
            mod = i % 3
            r_scale = 1.04 if mod == 0 else (0.78 if mod == 1 else 0.54)
            z_drop = z_base + (-0.24 if mod == 0 else (-0.06 if mod == 1 else 0.14))
            r_out = rad * r_scale
            bot_outer.append(bm.verts.new((r_out * math.cos(ang), r_out * math.sin(ang), z_drop)))
            r_mid = r_out * 0.56
            z_mid = z_drop + height * 0.48
            mid_ring.append(bm.verts.new((r_mid * math.cos(ang), r_mid * math.sin(ang), z_mid)))
        for i in range(n_ring):
            j = (i + 1) % n_ring
            for poly in (
                (bot_outer[i], bot_outer[j], mid_ring[j], mid_ring[i]),
                (mid_ring[i], mid_ring[j], top_pt),
                (bot_outer[j], bot_outer[i], bot_ctr),
            ):
                f = bm.faces.new(poly)
                f.material_index = 1
                f.smooth = False

    bmesh.ops.triangulate(bm, faces=bm.faces)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    apply_box_uv(bm, uv_scale=0.55)
    return create_mesh_object("SM_Seles_PineTree", bm, materials, col)


def build_autumn_tree(materials: list[bpy.types.Material], col: bpy.types.Collection) -> bpy.types.Object:
    bm = bmesh.new()
    # Flared trunk + forking oak/maple limbs (slot 0)
    add_tapered_limb(bm, (0.0, 0.0, 0.0), (0.08, -0.05, 2.2), 0.44, 0.29, 12, 0, True)
    add_tapered_limb(bm, (0.08, -0.05, 2.15), (-0.05, 0.06, 4.1), 0.29, 0.20, 10, 0, True)
    for k in range(6):
        ang = 2.0 * math.pi * k / 6.0 + 0.2
        add_tapered_limb(
            bm,
            (0.58 * math.cos(ang), 0.58 * math.sin(ang), 0.0),
            (0.14 * math.cos(ang), 0.14 * math.sin(ang), 0.85),
            0.16,
            0.09,
            6,
            0,
            True,
        )

    branches = (
        ((0.0, 0.0, 3.6), (1.85, 0.95, 5.8), 0.16, 0.07),
        ((0.0, 0.0, 3.7), (-1.70, 1.15, 5.6), 0.16, 0.07),
        ((0.0, 0.0, 3.5), (0.85, -1.95, 5.5), 0.16, 0.07),
        ((0.0, 0.0, 3.8), (-1.45, -1.45, 6.0), 0.15, 0.06),
        ((-0.05, 0.06, 4.05), (0.15, 0.25, 6.9), 0.15, 0.06),
        ((1.2, 0.6, 5.0), (2.4, -0.3, 6.4), 0.08, 0.03),
        ((-1.1, 0.8, 4.9), (-2.3, 0.2, 6.3), 0.08, 0.03),
    )
    for p0, p1, r0, r1 in branches:
        add_tapered_limb(bm, p0, p1, r0, r1, 7, 0, True)

    # 12 layered golden-amber foliage canopy clusters (slot 1)
    canopy_clusters = (
        (0.0, 0.0, 7.2, 2.15, 1.35, 101),
        (1.85, 0.95, 5.9, 1.85, 1.15, 102),
        (-1.75, 1.15, 5.7, 1.80, 1.15, 103),
        (0.90, -1.90, 5.6, 1.85, 1.10, 104),
        (-1.50, -1.45, 6.0, 1.70, 1.15, 105),
        (1.10, 1.65, 6.6, 1.50, 1.05, 106),
        (-1.05, -0.25, 6.9, 1.55, 1.05, 107),
        (0.25, -0.85, 7.6, 1.45, 1.00, 108),
        (2.35, -0.35, 6.3, 1.35, 0.95, 109),
        (-2.25, 0.15, 6.2, 1.35, 0.95, 110),
        (0.05, 1.95, 6.2, 1.40, 0.95, 111),
        (-0.35, -2.10, 6.3, 1.30, 0.90, 112),
    )
    for cx, cy, cz, rx, rz, seed in canopy_clusters:
        res = bmesh.ops.create_icosphere(bm, subdivisions=2, radius=1.0)
        cverts = res["verts"]
        for v in cverts:
            p = v.co
            wob = 1.0 + 0.18 * math.sin(3.1 * p.x + seed) * math.cos(2.7 * p.y - seed) + 0.12 * math.sin(4.3 * p.z + seed)
            v.co = mathutils.Vector((cx + p.x * rx * wob, cy + p.y * rx * wob, cz + p.z * rz * wob))
        for f in {f for v in cverts for f in v.link_faces}:
            f.material_index = 1
            f.smooth = True

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    apply_box_uv(bm, uv_scale=0.5)
    return create_mesh_object("SM_Seles_AutumnTree", bm, materials, col)


def build_fence_split_rail(materials: list[bpy.types.Material], col: bpy.types.Collection) -> bpy.types.Object:
    """3.2 m rustic split-rail fence along X in [-1.6, +1.6], Z >= 0."""
    bm = bmesh.new()
    for px, tilt in ((-1.48, 0.03), (0.0, -0.02), (1.48, 0.02)):
        add_box(bm, (px, 0.0, 0.56), (0.14, 0.14, 1.12), rot_euler=(tilt, tilt * 0.5, 0.0), mat_idx=0, bevel=0.015, smooth=False)
    for rz, ry in ((0.44, 0.02), (0.86, -0.02)):
        add_box(bm, (-0.74, ry, rz), (1.56, 0.09, 0.10), rot_euler=(0.0, 0.02, 0.01), mat_idx=0, bevel=0.01, smooth=False)
        add_box(bm, (0.74, -ry, rz + 0.02), (1.56, 0.09, 0.10), rot_euler=(0.0, -0.02, -0.01), mat_idx=0, bevel=0.01, smooth=False)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    apply_box_uv(bm, uv_scale=0.8)
    return create_mesh_object("SM_Seles_FenceSplitRail", bm, materials, col)


def build_fence_palisade(materials: list[bpy.types.Material], col: bpy.types.Collection) -> bpy.types.Object:
    """3.2 m pointed timber palisade wall along X in [-1.6, +1.6], Z = 0..2.20 m."""
    bm = bmesh.new()
    num_logs = 13
    for i in range(num_logs):
        x = -1.48 + (2.96 * i / (num_logs - 1))
        h = 1.82 + 0.14 * math.sin(i * 1.9)
        r = 0.105 + 0.01 * math.cos(i * 2.3)
        tilt = 0.025 * math.sin(i * 1.7)
        add_tapered_limb(bm, (x, 0.0, 0.0), (x + tilt, 0.0, h), r, r * 0.94, 7, 0, False)
        add_tapered_limb(bm, (x + tilt, 0.0, h), (x + tilt * 1.1, 0.0, h + 0.34), r * 0.94, 0.012, 7, 0, False)

    # Heavy horizontal cross-beams on interior side
    add_box(bm, (0.0, 0.13, 0.58), (3.16, 0.11, 0.14), mat_idx=0, bevel=0.012, smooth=False)
    add_box(bm, (0.0, 0.13, 1.44), (3.16, 0.11, 0.14), mat_idx=0, bevel=0.012, smooth=False)
    # Rear diagonal brace
    add_tapered_limb(bm, (0.0, 0.65, 0.0), (0.0, 0.14, 1.38), 0.09, 0.08, 6, 0, False)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    apply_box_uv(bm, uv_scale=0.6)
    return create_mesh_object("SM_Seles_FencePalisade", bm, materials, col)


def build_stone_wall(materials: list[bpy.types.Material], col: bpy.types.Collection) -> bpy.types.Object:
    """3.0 m low mossy stacked river-stone graveyard wall along X in [-1.5, +1.5], Z = 0..1.05 m."""
    bm = bmesh.new()
    # Low mortar core footing grounded at Z=0
    add_box(bm, (0.0, 0.0, 0.44), (2.94, 0.42, 0.88), mat_idx=0, bevel=0.03, smooth=False)
    # Staggered protruding river-stone courses
    courses = (
        (0.14, 6, 0.24, 0.0),
        (0.38, 7, 0.22, 0.22),
        (0.62, 6, 0.22, 0.08),
        (0.82, 7, 0.18, 0.18),
    )
    for row_idx, (cz, count, h, phase) in enumerate(courses):
        for k in range(count):
            sx = -1.32 + (2.64 * k / max(1, count - 1)) + 0.04 * math.sin(k * 2.1 + row_idx)
            w = (2.75 / count) * (0.94 + 0.12 * math.cos(k * 1.7 + row_idx))
            d = 0.50 + 0.07 * math.sin(k * 3.1 + phase)
            add_box(
                bm,
                (sx, 0.02 * math.sin(k + row_idx), cz),
                (w, d, h),
                rot_euler=(0.02 * math.sin(k), 0.02 * math.cos(row_idx + k), 0.04 * math.sin(k * 2)),
                mat_idx=0,
                bevel=0.035,
                smooth=False,
            )
    # Heavy flat weathered capstone slabs
    for k in range(4):
        sx = -1.12 + k * 0.745
        add_box(bm, (sx, 0.0, 0.99), (0.72, 0.56, 0.13), mat_idx=0, bevel=0.025, smooth=False)

    bmesh.ops.triangulate(bm, faces=bm.faces)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    apply_box_uv(bm, uv_scale=0.65)
    return create_mesh_object("SM_Seles_StoneWall", bm, materials, col)


def build_gravestone(materials: list[bpy.types.Material], col: bpy.types.Collection) -> bpy.types.Object:
    """Beveled weathered stone headstone + stepped base slab, Z = 0..1.42 m."""
    bm = bmesh.new()
    # Stepped plinth grounded at Z=0
    add_box(bm, (0.0, 0.0, 0.09), (0.84, 0.48, 0.18), mat_idx=0, bevel=0.025, smooth=False)
    add_box(bm, (0.0, 0.0, 0.22), (0.68, 0.34, 0.10), mat_idx=0, bevel=0.02, smooth=False)
    # Main tapered headstone stele with slight weathered lean
    lean = (0.035, -0.02, 0.015)
    add_box(bm, (0.0, 0.0, 0.76), (0.56, 0.22, 1.02), rot_euler=lean, mat_idx=0, bevel=0.03, smooth=False)
    # Gabled/arched top crest
    add_box(bm, (0.0, -0.01, 1.28), (0.44, 0.20, 0.22), rot_euler=lean, mat_idx=0, bevel=0.04, smooth=False)
    add_box(bm, (0.0, -0.015, 1.38), (0.28, 0.18, 0.12), rot_euler=lean, mat_idx=0, bevel=0.03, smooth=False)
    # Subtle relief cross carved on front face (+X in UE / -Y or +X depending on yaw)
    add_box(bm, (0.0, -0.115, 0.92), (0.07, 0.04, 0.34), rot_euler=lean, mat_idx=0, bevel=0.008, smooth=False)
    add_box(bm, (0.0, -0.115, 1.00), (0.24, 0.04, 0.07), rot_euler=lean, mat_idx=0, bevel=0.008, smooth=False)

    bmesh.ops.triangulate(bm, faces=bm.faces)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    apply_box_uv(bm, uv_scale=0.8)
    return create_mesh_object("SM_Seles_Gravestone", bm, materials, col)


def build_training_dummy(materials: list[bpy.types.Material], col: bpy.types.Collection) -> bpy.types.Object:
    """Cross-timber sparring post, padded torso drum, shield arm & ground base, Z = 0..1.92 m."""
    bm = bmesh.new()
    # Flat cross ground base at Z=0
    add_box(bm, (0.0, 0.0, 0.05), (0.95, 0.16, 0.10), mat_idx=0, bevel=0.012, smooth=False)
    add_box(bm, (0.0, 0.0, 0.05), (0.16, 0.95, 0.10), mat_idx=0, bevel=0.012, smooth=False)
    # 4 diagonal base braces
    for sx, sy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        add_tapered_limb(bm, (sx * 0.36, sy * 0.36, 0.08), (sx * 0.05, sy * 0.05, 0.48), 0.045, 0.045, 6, 0, False)
    # Vertical post + cross arm
    add_tapered_limb(bm, (0.0, 0.0, 0.06), (0.0, 0.0, 1.90), 0.075, 0.06, 8, 0, False)
    add_tapered_limb(bm, (-0.56, 0.0, 1.38), (0.56, 0.0, 1.38), 0.05, 0.045, 8, 0, False)
    # Wrapped padded straw torso drum + neck + head block
    add_tapered_limb(bm, (0.0, 0.0, 0.94), (0.0, 0.0, 1.54), 0.20, 0.24, 12, 0, True)
    add_tapered_limb(bm, (0.0, 0.0, 1.60), (0.0, 0.0, 1.88), 0.13, 0.11, 10, 0, True)
    # Wooden sparring shield mounted on right arm
    add_tapered_limb(bm, (0.50, -0.05, 1.24), (0.50, -0.14, 1.24), 0.26, 0.24, 12, 0, False)

    bmesh.ops.triangulate(bm, faces=bm.faces)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    apply_box_uv(bm, uv_scale=0.8)
    return create_mesh_object("SM_Seles_TrainingDummy", bm, materials, col)


def build_village_clutter(materials: list[bpy.types.Material], col: bpy.types.Collection) -> bpy.types.Object:
    """Two-wheel rustic hand-cart + strapped oak barrel + wooden supply crate, Z = 0..1.10 m."""
    bm = bmesh.new()
    # Two-wheel hand-cart (wheels radius 0.36 at Z=0.36 so rims touch Z=0!)
    wheel_r = 0.36
    add_spoked_wheel(bm, (-0.58, 0.0, wheel_r), wheel_r, 0.07, spokes=8, mat_idx=0)
    add_spoked_wheel(bm, (0.58, 0.0, wheel_r), wheel_r, 0.07, spokes=8, mat_idx=0)
    # Axle
    add_tapered_limb(bm, (-0.64, 0.0, wheel_r), (0.64, 0.0, wheel_r), 0.04, 0.04, 8, 0, False)
    # Tilted cart bed & side slat rails resting front shafts on ground
    tilt_x = 0.22
    add_box(bm, (0.0, 0.05, 0.44), (1.02, 1.48, 0.07), rot_euler=(tilt_x, 0.0, 0.0), mat_idx=0, bevel=0.01, smooth=False)
    for sx in (-0.48, 0.48):
        add_box(bm, (sx, 0.02, 0.64), (0.06, 1.44, 0.36), rot_euler=(tilt_x, 0.0, 0.0), mat_idx=0, bevel=0.008, smooth=False)
    add_box(bm, (0.0, 0.72, 0.78), (1.02, 0.06, 0.36), rot_euler=(tilt_x, 0.0, 0.0), mat_idx=0, bevel=0.008, smooth=False)
    # Dual front handle shafts sloping down to Z=0.05
    for sx in (-0.36, 0.36):
        add_tapered_limb(bm, (sx, -0.68, 0.32), (sx, -1.26, 0.05), 0.035, 0.028, 6, 0, False)

    # Oak barrel standing beside cart at (0.98, 0.32, 0..0.82)
    bx, by = 0.98, 0.32
    add_tapered_limb(bm, (bx, by, 0.0), (bx, by, 0.26), 0.24, 0.29, 12, 0, True)
    add_tapered_limb(bm, (bx, by, 0.25), (bx, by, 0.57), 0.29, 0.29, 12, 0, True)
    add_tapered_limb(bm, (bx, by, 0.56), (bx, by, 0.82), 0.29, 0.24, 12, 0, True)
    # Raised barrel hoops
    for hz in (0.14, 0.68):
        add_tapered_limb(bm, (bx, by, hz - 0.025), (bx, by, hz + 0.025), 0.28, 0.28, 12, 0, False)

    # Wooden supply crate on opposite side at (-0.96, 0.42, 0..0.48)
    cx, cy = -0.96, 0.42
    add_box(bm, (cx, cy, 0.24), (0.58, 0.52, 0.48), rot_euler=(0.0, 0.0, 0.28), mat_idx=0, bevel=0.015, smooth=False)

    bmesh.ops.triangulate(bm, faces=bm.faces)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    apply_box_uv(bm, uv_scale=0.8)
    return create_mesh_object("SM_Seles_VillageClutter", bm, materials, col)


# ---------------------------------------------------------------------------
# Verification & Main Pipeline
# ---------------------------------------------------------------------------

def verify_terrain_walkable_slopes() -> None:
    """Samples finite-difference slopes along key village routes and asserts <= 25 degrees."""
    routes = (
        ("SE Arrival Trail", (-36.0, 42.0), (-23.5, 27.0)),
        ("SE Gate -> Bridge", (-23.5, 27.0), (-19.6, 23.1)),
        ("Bridge NW -> Square", (-15.4, 18.9), (-4.0, 6.0)),
        ("Central Square", (-8.0, 0.0), (8.0, 0.0)),
        ("Graveyard Stone Steps", (7.0, -18.5), (13.5, -21.0)),
        ("North Training Road", (0.0, 10.0), (30.0, -1.5)),
        ("Training -> North Gate", (30.0, -1.5), (38.5, 4.5)),
    )
    eps = 0.25
    for name, (x0, y0), (x1, y1) in routes:
        max_deg = 0.0
        steps = 25
        for k in range(steps + 1):
            t = k / steps
            x = _lerp(x0, x1, t)
            y = _lerp(y0, y1, t)
            gx = (sample_terrain_height_m(x + eps, y) - sample_terrain_height_m(x - eps, y)) / (2.0 * eps)
            gy = (sample_terrain_height_m(x, y + eps) - sample_terrain_height_m(x, y - eps)) / (2.0 * eps)
            deg = math.degrees(math.atan(math.hypot(gx, gy)))
            max_deg = max(max_deg, deg)
        log(f"walkable slope [{name}]: max = {max_deg:.2f} deg")
        assert max_deg <= 25.0, f"Slope too steep on {name}: {max_deg:.2f} deg"


def print_landmark_heights() -> None:
    log("=== Sampled Landmark Terrain Heights (UE m / cm) ===")
    for label, x_m, y_m in LANDMARK_CHECKPOINTS_UE_M:
        z_m = sample_terrain_height_m(x_m, y_m)
        log(f"  {label:32s} ({x_m:+6.2f} m, {y_m:+6.2f} m) -> Z = {z_m:+6.3f} m ({z_m * 100.0:+7.1f} cm)")


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    if argv is None:
        argv = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
    parser = argparse.ArgumentParser(
        description="Build Seles Village terrain, creek water, modular kit GLBs, and procedural PBR textures."
    )
    parser.add_argument(
        "--legacy-trees",
        action="store_true",
        default=False,
        help="Also export legacy procedural SM_Seles_PineTree.glb and SM_Seles_AutumnTree.glb "
        "(overwrites the 1-slot Hyper3D Rodin tree GLBs).",
    )
    parser.add_argument(
        "--legacy-props",
        action="store_true",
        default=False,
        help="Also export legacy procedural SM_Seles_StoneWall.glb and SM_Seles_VillageClutter.glb "
        "(overwrites the 1-slot Hyper3D Rodin prop GLBs).",
    )
    return parser.parse_args(argv)


def main() -> None:
    args = parse_args()
    bpy.ops.wm.read_factory_settings(use_empty=True)
    os.makedirs(MESH_DIR, exist_ok=True)
    os.makedirs(TEX_DIR, exist_ok=True)

    print_landmark_heights()
    verify_terrain_walkable_slopes()

    tex_paths = generate_all_textures()

    # Materials with exact slot names expected by UE seed_seles_village.py
    m_terrain = make_pbr_material("M_Seles_TerrainMaster", tex_paths["Grass"])
    m_vista = make_pbr_material("M_Seles_VistaMountains", tex_paths["CliffRock"])
    m_wood = make_pbr_material("M_Seles_Wood", tex_paths["Wood"])
    m_stone = make_pbr_material("M_Seles_Stone", tex_paths["Stone"])
    m_water = make_pbr_material("M_Seles_Water", None)

    scene = bpy.context.scene
    col_world = bpy.data.collections.new("SelesWorld")
    col_kit = bpy.data.collections.new("SelesModularKit")
    scene.collection.children.link(col_world)
    scene.collection.children.link(col_kit)

    terrain_obj = build_terrain([m_terrain], col_world)
    water_obj = build_creek_water([m_water], col_world)
    vista_obj = build_vista_ring([m_vista], col_world)

    kit_objs: list[bpy.types.Object] = []
    if args.legacy_trees:
        m_pine = make_pbr_material("M_Seles_FoliagePine", tex_paths["FoliagePine"])
        m_autumn = make_pbr_material("M_Seles_FoliageAutumn", tex_paths["FoliageAutumn"])
        kit_objs.extend(
            [
                build_pine_tree([m_wood, m_pine], col_kit),
                build_autumn_tree([m_wood, m_autumn], col_kit),
            ]
        )
    else:
        log(
            "skipping legacy procedural SM_Seles_PineTree.glb / SM_Seles_AutumnTree.glb "
            "(preserving Hyper3D Rodin tree GLBs; pass --legacy-trees to overwrite)"
        )

    kit_objs.extend(
        [
            build_fence_split_rail([m_wood], col_kit),
            build_fence_palisade([m_wood], col_kit),
            build_gravestone([m_stone], col_kit),
            build_training_dummy([m_wood], col_kit),
        ]
    )

    if args.legacy_props:
        kit_objs.extend(
            [
                build_stone_wall([m_stone], col_kit),
                build_village_clutter([m_wood], col_kit),
            ]
        )
    else:
        log(
            "skipping legacy procedural SM_Seles_StoneWall.glb / SM_Seles_VillageClutter.glb "
            "(preserving Rodin prop GLBs; pass --legacy-props to overwrite)"
        )

    all_objs = [terrain_obj, water_obj, vista_obj, *kit_objs]
    for obj in all_objs:
        export_static_glb(obj, os.path.join(MESH_DIR, f"{obj.name}.glb"))

    # Arrange modular kit cleanly outside [-66, +66] terrain bounds for inspection inside Seles_World.blend
    for idx, obj in enumerate(kit_objs):
        obj.location = (-28.0 + idx * 8.0, -76.0, 0.0)

    for im in bpy.data.images:
        if im.filepath:
            im.filepath = bpy.path.relpath(im.filepath, start=HERE)

    blend_path = os.path.join(HERE, "Seles_World.blend")
    bpy.ops.wm.save_as_mainfile(filepath=blend_path, compress=True, relative_remap=True)
    log(f"saved {blend_path}")


if __name__ == "__main__":
    main()
