"""Deterministic headless Blender 4.5.4 generator for Seles Village dressing & animated 3D VFX assets.

Generates:
  - 1024x1024 tileable VFX noise texture: T_Seles_VfxNoise.png (R=smoke FBM, G=fire wisps, B=spark dots)
  - 7 x 1024x1024 dressing PBR texture sets (BC/N/ORM, OpenGL +Y normals):
      T_Seles_FoliageGrass, T_Seles_FoliageFern, T_Seles_CharredWood,
      T_Seles_ArcheryTarget, T_Seles_Lantern, T_Seles_CreekReeds, T_Seles_FallenLeaves
  - 15 grounded 1-slot StaticMesh GLBs under Content/SourceArt/Seles/Meshes/:
      SM_Seles_SmokePlume, SM_Seles_FireFlames, SM_Seles_EmberCloud, SM_Seles_StardustGlint,
      SM_Seles_GrassTuft, SM_Seles_FernBush, SM_Seles_CharredDebris,
      SM_Seles_ArcheryTarget, SM_Seles_WeaponRack, SM_Seles_LogPile, SM_Seles_PorchLantern,
      SM_Seles_CreekReeds, SM_Seles_SteppingStone, SM_Seles_FallenLeaves, SM_Seles_Waterfall

Run:
    /Applications/Blender.app/Contents/MacOS/Blender --background --python Content/SourceArt/Seles/build_seles_dressing.py
"""
from __future__ import annotations

import math
import os
import random
import sys

import bmesh
import bpy
import mathutils
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

import build_seles_world as bsw  # noqa: E402

MESH_DIR = bsw.MESH_DIR
TEX_DIR = bsw.TEX_DIR


def log(msg: str) -> None:
    print(f"[build_seles_dressing] {msg}", flush=True)


def set_uv_gltf(loop: bmesh.types.BMLoop, uv_layer: bmesh.types.BMLayerItem, u: float, v_gltf: float) -> None:
    """Sets Blender UV so exported glTF TEXCOORD_0 / UE TexCoord has (u, v_gltf) with V=0 base -> V=1 top."""
    loop[uv_layer].uv = (u, 1.0 - v_gltf)


# ---------------------------------------------------------------------------
# Procedural Dressing & VFX Texture Synthesis (1024x1024, OpenGL +Y normals)
# ---------------------------------------------------------------------------

def generate_vfx_noise_texture(size: int = 1024) -> str:
    """Synthesizes tileable RGB noise: R=billowing clouds, G=fire wisps, B=sharp spark dots."""
    # R: large billowing FBM cloud puffs
    fbm_cloud = bsw._periodic_fbm(size, 4, 5, 1101)
    _, cell_d, _ = bsw._periodic_voronoi(size, 6, 0.88, 1102)
    puff = 1.0 - np.clip(cell_d * 1.15, 0.0, 1.0)
    r = np.clip((0.68 * fbm_cloud + 0.32 * puff - 0.16) / 0.72, 0.0, 1.0) ** 1.15

    # G: turbulent vertical fire wisps (domain-warped anisotropic FBM)
    warp_x = bsw._periodic_fbm_xy(size, 8, 8, 3, 1103)
    wisp_a = bsw._periodic_fbm_xy(size, 18, 5, 4, 1104)
    wisp_b = bsw._periodic_fbm_xy(size, 36, 9, 3, 1105)
    shift = (warp_x * 48.0).astype(np.int32)
    ys = np.arange(size)[:, None]
    xs = (np.arange(size)[None, :] + shift) % size
    warped = 0.62 * wisp_a[ys, xs] + 0.38 * wisp_b[ys, xs]
    g = np.clip((warped - 0.24) / 0.56, 0.0, 1.0) ** 1.35

    # B: sharp multi-cell glowing spark dots
    _, d1_a, cid_a = bsw._periodic_voronoi(size, 14, 0.92, 1106)
    _, d1_b, cid_b = bsw._periodic_voronoi(size, 26, 0.92, 1107)
    sparks_a = (np.clip(1.0 - d1_a / 0.22, 0.0, 1.0) ** 3.2) * (cid_a > 0.42)
    sparks_b = (np.clip(1.0 - d1_b / 0.20, 0.0, 1.0) ** 3.6) * (cid_b > 0.52)
    b = np.clip(np.maximum(sparks_a, 0.85 * sparks_b), 0.0, 1.0)

    rgb = np.stack((r, g, b), axis=-1).astype(np.float32)
    out_path = os.path.join(TEX_DIR, "T_Seles_VfxNoise.png")
    bsw._save_png(rgb, out_path, non_color=True)
    log(f"saved {os.path.basename(out_path)} ({size}x{size})")
    return out_path


def _synthesize_dressing_pbr(kind: str, size: int = 1024) -> tuple[np.ndarray, np.ndarray, np.ndarray, np.ndarray, float, float | np.ndarray]:
    # In Blender img.pixels, row 0 maps to V_gltf=1 (top) and row H-1 maps to V_gltf=0 (base).
    v_top_to_bot = np.linspace(1.0, 0.0, size, endpoint=False, dtype=np.float32)[:, None]

    if kind == "FoliageGrass":
        fibers = bsw._periodic_fbm_xy(size, 72, 6, 3, 1201)
        fine = bsw._periodic_value_noise_xy(size, 256, 24, 1202)
        rib = 0.5 + 0.5 * np.sin(np.linspace(0.0, 16.0 * np.pi, size, endpoint=False, dtype=np.float32))[None, :]
        height = 0.45 * fibers + 0.30 * fine + 0.25 * rib
        c_root = np.array([0.09, 0.15, 0.055], dtype=np.float32)
        c_mid = np.array([0.23, 0.32, 0.12], dtype=np.float32)
        c_tip = np.array([0.43, 0.40, 0.16], dtype=np.float32)
        t_mid = np.clip(v_top_to_bot * 1.4, 0.0, 1.0)
        t_tip = np.clip((v_top_to_bot - 0.55) / 0.45, 0.0, 1.0)
        bc = c_root * (1.0 - t_mid[..., None]) + c_mid * t_mid[..., None]
        bc = bc * (1.0 - t_tip[..., None]) + c_tip * t_tip[..., None]
        bc = bc * (0.78 + 0.42 * (0.65 * fibers + 0.35 * fine)[..., None])
        rough = 0.62 + 0.24 * (1.0 - height)
        ao = 0.35 + 0.65 * np.clip(0.45 * v_top_to_bot + 0.55 * height, 0.0, 1.0)
        return bc, height, rough, ao, 3.6, 0.0

    if kind == "FoliageFern":
        u_coords = np.linspace(-1.0, 1.0, size, endpoint=False, dtype=np.float32)[None, :]
        pinnae = 0.5 + 0.5 * np.sin(36.0 * (v_top_to_bot - 0.35 * np.abs(u_coords)))
        veins = bsw._periodic_fbm_xy(size, 48, 24, 3, 1203)
        fine = bsw._periodic_value_noise(size, 192, 1204)
        midrib = np.exp(-80.0 * u_coords * u_coords)
        height = np.clip(0.40 * pinnae + 0.35 * veins + 0.15 * fine + 0.25 * midrib, 0.0, 1.0)
        c_stem = np.array([0.07, 0.16, 0.06], dtype=np.float32)
        c_leaf = np.array([0.18, 0.31, 0.11], dtype=np.float32)
        c_edge = np.array([0.31, 0.37, 0.14], dtype=np.float32)
        bc = c_stem * (1.0 - v_top_to_bot[..., None]) + c_leaf * v_top_to_bot[..., None]
        edge_w = np.clip(np.abs(u_coords) * 0.8 + 0.2 * pinnae, 0.0, 1.0)
        bc = bc * (1.0 - 0.45 * edge_w[..., None]) + c_edge * (0.45 * edge_w[..., None])
        bc = bc * (0.76 + 0.44 * (0.6 * veins + 0.4 * pinnae)[..., None])
        rough = 0.56 + 0.24 * (1.0 - height)
        ao = 0.40 + 0.60 * height
        return bc, height, rough, ao, 4.0, 0.0

    if kind == "CharredWood":
        grain = bsw._periodic_fbm_xy(size, 96, 12, 4, 1206)
        fine = bsw._periodic_value_noise_xy(size, 256, 32, 1213)
        ash = bsw._periodic_fbm(size, 10, 4, 1207)
        # Warped alligatoring charcoal splits along wood grain
        edge, cdist, _ = bsw._periodic_voronoi(size, 22, 0.92, 1205)
        split = np.clip(edge * 3.8, 0.0, 1.0)
        height = np.clip((0.55 * grain + 0.25 * fine + 0.20 * (1.0 - cdist)) * (0.45 + 0.55 * split), 0.0, 1.0)
        # Sparse smoldering orange-red ember crevices strictly in deep crack pockets
        crevice = np.clip((0.14 - edge) * 9.0, 0.0, 1.0)
        ember_pocket = np.clip((ash - 0.58) * 3.8, 0.0, 1.0) * np.clip((grain - 0.46) * 3.0, 0.0, 1.0)
        ember_mask = crevice * ember_pocket
        c_char = np.array([0.055, 0.05, 0.046], dtype=np.float32)
        c_ash = np.array([0.23, 0.22, 0.20], dtype=np.float32)
        c_ember = np.array([0.98, 0.28, 0.03], dtype=np.float32)
        ash_w = np.clip((ash - 0.48) * 2.2, 0.0, 0.68) * split
        bc = c_char * (1.0 - ash_w[..., None]) + c_ash * ash_w[..., None]
        bc *= 0.72 + 0.48 * (0.65 * grain + 0.35 * fine)[..., None]
        bc = bc * (1.0 - ember_mask[..., None]) + c_ember * ember_mask[..., None]
        rough = np.clip(0.88 - 0.12 * grain - 0.38 * ember_mask, 0.28, 0.96)
        ao = 0.28 + 0.72 * np.clip(split * 0.65 + grain * 0.35, 0.0, 1.0)
        return bc, height, rough, ao, 5.2, 0.0

    if kind == "ArcheryTarget":
        # Left atlas region [0..0.72] = woven straw circular bullseye centered at (0.36, 0.50);
        # Right atlas region [0.74..1.0] = weathered timber easel wood grain.
        u = np.linspace(0.0, 1.0, size, endpoint=False, dtype=np.float32)[None, :]
        v = np.linspace(0.0, 1.0, size, endpoint=False, dtype=np.float32)[:, None]
        r_target = np.hypot(u - 0.36, v - 0.50) / 0.31
        braid = 0.5 + 0.5 * np.sin(r_target * 42.0 * np.pi)
        straw_n = bsw._periodic_fbm_xy(size, 64, 16, 3, 1208)
        wood_n = bsw._periodic_fbm_xy(size, 16, 64, 3, 1209)
        fine = bsw._periodic_value_noise(size, 192, 1210)

        c_straw = np.array([0.74, 0.64, 0.41], dtype=np.float32)
        c_cream = np.array([0.84, 0.78, 0.58], dtype=np.float32)
        c_red = np.array([0.68, 0.13, 0.09], dtype=np.float32)
        c_gold = np.array([0.82, 0.58, 0.14], dtype=np.float32)
        c_wood = np.array([0.31, 0.19, 0.10], dtype=np.float32)

        target_col = np.broadcast_to(c_straw, (size, size, 3)).copy()
        target_col = np.where((r_target < 0.88)[..., None], c_cream, target_col)
        target_col = np.where((r_target < 0.68)[..., None], c_red, target_col)
        target_col = np.where((r_target < 0.48)[..., None], c_cream, target_col)
        target_col = np.where((r_target < 0.28)[..., None], c_red, target_col)
        target_col = np.where((r_target < 0.11)[..., None], c_gold, target_col)
        target_col *= 0.80 + 0.36 * (0.55 * braid + 0.45 * straw_n)[..., None]

        is_wood = u >= 0.73
        wood_col = c_wood * (0.68 + 0.56 * (0.7 * wood_n + 0.3 * fine))[..., None]
        bc = np.where(is_wood[..., None], wood_col, target_col)
        height = np.where(is_wood, 0.6 * wood_n + 0.4 * fine, 0.55 * braid + 0.45 * straw_n)
        rough = np.where(is_wood, 0.74 + 0.16 * (1.0 - wood_n), 0.78 + 0.15 * (1.0 - braid))
        ao = 0.48 + 0.52 * height
        return bc, height, rough, ao, 4.2, 0.0

    if kind == "CreekReeds":
        # Left band u in [0..0.74] = bright sunlit emerald-gold sedge blades;
        # Right band u in [0.74..1.0] = olive cattail stems + dark velvety brown cattail heads in upper V band.
        u = np.linspace(0.0, 1.0, size, endpoint=False, dtype=np.float32)[None, :]
        fibers = bsw._periodic_fbm_xy(size, 72, 6, 3, 1301)
        fine = bsw._periodic_value_noise_xy(size, 256, 24, 1302)
        rib = 0.5 + 0.5 * np.sin(u * 20.0 * np.pi)
        reed_h = 0.45 * fibers + 0.30 * fine + 0.25 * rib

        c_root = np.array([0.14, 0.25, 0.08], dtype=np.float32)
        c_mid = np.array([0.28, 0.44, 0.14], dtype=np.float32)
        c_tip = np.array([0.56, 0.52, 0.20], dtype=np.float32)
        t_mid = np.clip(v_top_to_bot * 1.45, 0.0, 1.0)
        t_tip = np.clip((v_top_to_bot - 0.52) / 0.48, 0.0, 1.0)
        reed_bc = c_root * (1.0 - t_mid[..., None]) + c_mid * t_mid[..., None]
        reed_bc = reed_bc * (1.0 - t_tip[..., None]) + c_tip * t_tip[..., None]
        reed_bc = np.clip(reed_bc * (0.80 + 0.38 * (0.65 * fibers + 0.35 * fine)[..., None]), 0.0, 1.0)

        is_cattail = u >= 0.74
        in_head = (v_top_to_bot >= 0.66) & (v_top_to_bot <= 0.92)
        in_spike = v_top_to_bot > 0.92
        fuzz = bsw._periodic_value_noise(size, 192, 1303)
        c_stem = np.array([0.24, 0.37, 0.12], dtype=np.float32) * (0.82 + 0.34 * fibers[..., None])
        c_head = np.array([0.19, 0.10, 0.055], dtype=np.float32) * (0.76 + 0.48 * fuzz[..., None])
        c_spike = np.array([0.45, 0.36, 0.16], dtype=np.float32) * (0.82 + 0.32 * fine[..., None])
        cat_bc = np.where(in_head[..., None], c_head, np.where(in_spike[..., None], c_spike, c_stem))

        bc = np.clip(np.where(is_cattail[..., None], cat_bc, reed_bc), 0.0, 1.0)
        height = np.where(is_cattail & in_head, 0.55 * fuzz + 0.45 * fibers, reed_h)
        rough = np.where(is_cattail & in_head, 0.86 + 0.10 * (1.0 - fuzz), 0.54 + 0.24 * (1.0 - reed_h))
        ao = 0.42 + 0.58 * np.clip(0.35 * v_top_to_bot + 0.65 * height, 0.0, 1.0)
        return bc, height, rough, ao, 4.0, 0.0

    if kind == "FallenLeaves":
        # 2x2 opaque leaf-vein quadrants: golden-amber, russet-orange, warm ochre, copper-gold (no alpha artifacts).
        u = np.linspace(0.0, 1.0, size, endpoint=False, dtype=np.float32)[None, :]
        v = np.linspace(1.0, 0.0, size, endpoint=False, dtype=np.float32)[:, None]
        uq = (u * 2.0) % 1.0 * 2.0 - 1.0
        vq = (v * 2.0) % 1.0
        mottle = bsw._periodic_fbm(size, 16, 4, 1311)
        fine = bsw._periodic_value_noise(size, 192, 1312)
        midrib = np.exp(-90.0 * uq * uq)
        lat_vein = np.exp(-30.0 * (np.sin(24.0 * (vq + 0.55 * np.abs(uq))) ** 2)) * np.clip(1.0 - np.abs(uq) * 0.5, 0.2, 1.0)
        vein = np.clip(np.maximum(midrib, 0.72 * lat_vein), 0.0, 1.0)
        height = np.clip(0.42 * mottle + 0.18 * fine + 0.40 * vein, 0.0, 1.0)

        q_left = u < 0.5
        q_low = v < 0.5
        c_gold = np.array([0.82, 0.58, 0.14], dtype=np.float32)
        c_russet = np.array([0.74, 0.34, 0.09], dtype=np.float32)
        c_ochre = np.array([0.78, 0.62, 0.20], dtype=np.float32)
        c_copper = np.array([0.66, 0.28, 0.10], dtype=np.float32)
        base_q = np.where(
            q_low[..., None],
            np.where(q_left[..., None], c_gold, c_russet),
            np.where(q_left[..., None], c_ochre, c_copper),
        )
        c_vein = np.array([0.92, 0.76, 0.34], dtype=np.float32)
        bc = base_q * (0.78 + 0.42 * (0.7 * mottle + 0.3 * fine)[..., None])
        bc = np.clip(bc * (1.0 - 0.38 * vein[..., None]) + c_vein * (0.38 * vein[..., None]), 0.0, 1.0)
        rough = 0.50 + 0.24 * (1.0 - mottle) - 0.08 * vein
        ao = 0.46 + 0.54 * np.clip(0.65 * mottle + 0.35 * vein, 0.0, 1.0)
        return bc, height, rough, ao, 4.2, 0.0

    # Lantern: left half [0..0.50] = dark forged wrought iron (metallic=0.85);
    # right half [0.50..1.00] = warm glowing amber glass panes (metallic=0.0, bright R >> B for emissive mask).
    u = np.linspace(0.0, 1.0, size, endpoint=False, dtype=np.float32)[None, :]
    v = np.linspace(0.0, 1.0, size, endpoint=False, dtype=np.float32)[:, None]
    hammer = bsw._periodic_fbm(size, 24, 4, 1211)
    fine = bsw._periodic_value_noise(size, 192, 1212)
    is_glass = u >= 0.50

    c_iron = np.array([0.11, 0.11, 0.12], dtype=np.float32) * (0.75 + 0.50 * hammer[..., None])
    glow = np.exp(-9.0 * ((u - 0.75) ** 2 + (v - 0.50) ** 2))
    c_amber = np.array([0.96, 0.54, 0.12], dtype=np.float32)
    c_core = np.array([1.0, 0.88, 0.46], dtype=np.float32)
    glass_col = c_amber * (1.0 - glow[..., None]) + c_core * glow[..., None]
    glass_col = np.clip(glass_col * (0.90 + 0.14 * hammer[..., None]), 0.0, 1.0)

    bc = np.where(is_glass[..., None], glass_col, c_iron)
    height = np.where(is_glass, 0.4 + 0.15 * fine, 0.55 * hammer + 0.45 * fine)
    rough = np.where(is_glass, 0.18 + 0.10 * fine, 0.40 + 0.20 * (1.0 - hammer))
    ao = np.where(is_glass, 0.85 + 0.15 * glow, 0.42 + 0.58 * hammer)
    metallic = np.where(is_glass, 0.0, 0.85).astype(np.float32)
    return bc, height, rough, ao, 3.8, metallic


def _save_dressing_pbr_set(kind: str, size: int = 1024) -> dict[str, str]:
    prefix = f"T_Seles_{kind}"
    bc, height, rough, ao, strength, metallic = _synthesize_dressing_pbr(kind, size)
    bsw._save_pbr_set(prefix, bc, height, rough, ao, normal_strength=strength, metallic=metallic)
    return {
        "BC": os.path.join(TEX_DIR, f"{prefix}_BC.png"),
        "N": os.path.join(TEX_DIR, f"{prefix}_N.png"),
        "ORM": os.path.join(TEX_DIR, f"{prefix}_ORM.png"),
    }


def generate_creek_reeds_textures(size: int = 1024) -> dict[str, str]:
    """Generates 1024x1024 sunlit sedge blade + cattail head PBR set (T_Seles_CreekReeds_{BC,N,ORM})."""
    return _save_dressing_pbr_set("CreekReeds", size)


def generate_fallen_leaves_textures(size: int = 1024) -> dict[str, str]:
    """Generates 1024x1024 autumn oak leaf vein PBR set (T_Seles_FallenLeaves_{BC,N,ORM})."""
    return _save_dressing_pbr_set("FallenLeaves", size)


def generate_dressing_textures() -> dict[str, dict[str, str] | str]:
    paths: dict[str, dict[str, str] | str] = {
        "VfxNoise": generate_vfx_noise_texture(1024),
    }
    for kind in ("FoliageGrass", "FoliageFern", "CharredWood", "ArcheryTarget", "Lantern"):
        paths[kind] = _save_dressing_pbr_set(kind, 1024)
    paths["CreekReeds"] = generate_creek_reeds_textures(1024)
    paths["FallenLeaves"] = generate_fallen_leaves_textures(1024)
    paths["Wood"] = {
        "BC": os.path.join(TEX_DIR, "T_Seles_Wood_BC.png"),
        "N": os.path.join(TEX_DIR, "T_Seles_Wood_N.png"),
        "ORM": os.path.join(TEX_DIR, "T_Seles_Wood_ORM.png"),
    }
    paths["Stone"] = {
        "BC": os.path.join(TEX_DIR, "T_Seles_Stone_BC.png"),
        "N": os.path.join(TEX_DIR, "T_Seles_Stone_N.png"),
        "ORM": os.path.join(TEX_DIR, "T_Seles_Stone_ORM.png"),
    }
    return paths


# ---------------------------------------------------------------------------
# Material & Geometry Validation Helpers
# ---------------------------------------------------------------------------

def make_vfx_material(name: str, vfx_noise_path: str, base_rgb: tuple[float, float, float]) -> bpy.types.Material:
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    bsdf.inputs["Base Color"].default_value = (*base_rgb, 1.0)
    bsdf.inputs["Roughness"].default_value = 0.65
    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = bpy.data.images.load(vfx_noise_path, check_existing=True)
    nt.links.new(tex.outputs["Color"], bsdf.inputs["Emission Color"])
    if "Emission Strength" in bsdf.inputs:
        bsdf.inputs["Emission Strength"].default_value = 1.0
    return mat


def _add_uv_ribbon_grid(
    bm: bmesh.types.BMesh,
    grid_pts: list[list[tuple[float, float, float]]],
    grid_uvs: list[list[tuple[float, float]]],
    smooth: bool = True,
) -> None:
    """Builds manifold quad sheet from rows x cols grid with exact glTF UVs."""
    uv_layer = bm.loops.layers.uv.verify()
    vgrid = [[bm.verts.new(pt) for pt in row] for row in grid_pts]
    n_rows = len(grid_pts) - 1
    n_cols = len(grid_pts[0]) - 1
    for r in range(n_rows):
        for c in range(n_cols):
            quad = (vgrid[r][c], vgrid[r][c + 1], vgrid[r + 1][c + 1], vgrid[r + 1][c])
            uvs = (grid_uvs[r][c], grid_uvs[r][c + 1], grid_uvs[r + 1][c + 1], grid_uvs[r + 1][c])
            f = bm.faces.new(quad)
            f.material_index = 0
            f.smooth = smooth
            for loop, (u, v_gltf) in zip(f.loops, uvs):
                set_uv_gltf(loop, uv_layer, u, v_gltf)


def _finalize_dressing_mesh(
    name: str,
    bm: bmesh.types.BMesh,
    materials: list[bpy.types.Material],
    col: bpy.types.Collection,
    recalc_normals: bool = True,
    verify_vertical_v: bool = False,
) -> bpy.types.Object:
    bmesh.ops.triangulate(bm, faces=bm.faces)
    if recalc_normals:
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.normal_update()

    obj = bsw.create_mesh_object(name, bm, materials, col)
    me = obj.data
    inverted = 0
    for poly in me.polygons:
        v0, v1, v2 = (me.vertices[i] for i in poly.vertices[:3])
        e1 = v1.co - v0.co
        e2 = v2.co - v0.co
        if e1.cross(e2).dot(v0.normal) < -1e-6:
            inverted += 1
    assert inverted == 0, f"{name} has {inverted} inverted triangles!"

    zs = [v.co.z for v in me.vertices]
    min_z, max_z = min(zs), max(zs)
    assert -0.15 <= min_z <= 0.08, f"{name} grounding out of range: min_z={min_z:.3f}"

    if verify_vertical_v:
        uv_data = me.uv_layers[0].data
        span = max(max_z - min_z, 1e-4)
        bot_vs, top_vs = [], []
        for poly in me.polygons:
            for li in poly.loop_indices:
                z = me.vertices[me.loops[li].vertex_index].co.z
                v_gltf = 1.0 - uv_data[li].uv[1]
                if z <= min_z + 0.08 * span:
                    bot_vs.append(v_gltf)
                elif z >= max_z - 0.08 * span:
                    top_vs.append(v_gltf)
        assert bot_vs and top_vs
        assert sum(bot_vs) / len(bot_vs) < 0.25, f"{name} base V not near 0"
        assert sum(top_vs) / len(top_vs) > 0.75, f"{name} top V not near 1"

    log(f"built {name}: {len(me.polygons)} tris, Z=[{min_z:.3f}, {max_z:.3f}] m")
    return obj


# ---------------------------------------------------------------------------
# 11 Dressing & Animated 3D VFX Mesh Builders
# ---------------------------------------------------------------------------

def build_smoke_plume(mat: bpy.types.Material, col: bpy.types.Collection) -> bpy.types.Object:
    """3 concentric/crossed tapered twisting 12 m smoke ribbons (V=0 base -> V=1 crown)."""
    bm = bmesh.new()
    height_m = 12.0
    n_rings = 20

    # Outer billowing concentric sleeve (14 segs + UV seam column)
    n_seg = 14
    outer_pts: list[list[tuple[float, float, float]]] = []
    outer_uvs: list[list[tuple[float, float]]] = []
    for r in range(n_rings + 1):
        t = r / n_rings
        z = t * height_m
        rad = 0.85 + 1.55 * math.sin(min(1.0, t * 1.15) * math.pi * 0.65) + 0.35 * t
        cx = 0.75 * math.sin(t * 2.4) + 0.35 * t
        cy = 0.45 * math.cos(t * 1.9 + 0.6) - 0.45
        twist = t * 2.35
        row_p, row_u = [], []
        for c in range(n_seg + 1):
            u = c / n_seg
            ang = 2.0 * math.pi * u + twist
            lobe = 1.0 + 0.14 * math.sin(3.0 * ang + t * 4.0)
            row_p.append((cx + rad * lobe * math.cos(ang), cy + rad * lobe * math.sin(ang), z))
            row_u.append((u, t))
        outer_pts.append(row_p)
        outer_uvs.append(row_u)
    _add_uv_ribbon_grid(bm, outer_pts, outer_uvs, smooth=True)

    # Two inner crossed curved S-ribbons for lush volumetric density from every angle
    for yaw_deg, phase in ((15.0, 0.0), (105.0, 1.4)):
        yaw = math.radians(yaw_deg)
        ca, sa = math.cos(yaw), math.sin(yaw)
        rib_pts, rib_uvs = [], []
        for r in range(n_rings + 1):
            t = r / n_rings
            z = t * (height_m * 0.96)
            half_w = 0.75 + 1.10 * math.sin(min(1.0, t * 1.1) * math.pi * 0.65)
            cx = 0.70 * math.sin(t * 2.4 + phase * 0.4) + 0.30 * t
            cy = 0.40 * math.cos(t * 1.9 + phase)
            twist_ang = yaw + t * 2.1
            tx, ty = math.cos(twist_ang), math.sin(twist_ang)
            row_p, row_u = [], []
            for c in range(4):
                u = c / 3.0
                s = (u - 0.5) * 2.0
                curl = 0.28 * math.sin(s * math.pi) * math.cos(t * 4.0 + phase)
                px = cx + s * half_w * tx - curl * sa
                py = cy + s * half_w * ty + curl * ca
                row_p.append((px, py, z))
                row_u.append((u, t))
            rib_pts.append(row_p)
            rib_uvs.append(row_u)
        _add_uv_ribbon_grid(bm, rib_pts, rib_uvs, smooth=True)

    return _finalize_dressing_mesh("SM_Seles_SmokePlume", bm, [mat], col, recalc_normals=False, verify_vertical_v=True)


def build_fire_flames(mat: bpy.types.Material, col: bpy.types.Collection) -> bpy.types.Object:
    """8 crossed curved tapered flame-tongue cards in a 2.6 x 2.2 x 2.4 m hearth cluster (V=0 base -> V=1 tip)."""
    bm = bmesh.new()
    tongues = (
        (0.00, 0.00, 0.92, 2.40, 0.20, 0.25, 0.0),
        (0.45, -0.32, 0.78, 2.05, 1.35, -0.22, 0.8),
        (-0.52, 0.28, 0.80, 2.15, 2.55, 0.20, 1.6),
        (0.68, 0.42, 0.70, 1.85, 0.75, 0.24, 2.3),
        (-0.74, -0.45, 0.72, 1.78, 1.95, -0.25, 3.1),
        (0.18, 0.62, 0.65, 1.65, 3.05, 0.18, 4.0),
        (-0.22, -0.64, 0.66, 1.72, 1.05, -0.18, 4.9),
        (0.92, -0.08, 0.56, 1.50, 2.20, 0.22, 5.7),
    )
    n_rings = 9
    for ox, oy, base_w, h, yaw, lean, phase in tongues:
        ca, sa = math.cos(yaw), math.sin(yaw)
        pts, uvs = [], []
        for r in range(n_rings + 1):
            t = r / n_rings
            z = t * h
            w_taper = base_w * (1.0 - t ** 1.35) * (0.85 + 0.15 * math.sin(t * math.pi))
            sway = lean * (t ** 1.6) + 0.14 * math.sin(t * 5.2 + phase)
            row_p, row_u = [], []
            for c in range(3):
                u = c * 0.5
                s = u - 0.5
                ridge = 0.10 * (1.0 - abs(s) * 2.0) * (1.0 - t * 0.7)
                px = ox + s * w_taper * ca + (sway + ridge) * sa
                py = oy + s * w_taper * sa - (sway + ridge) * ca
                row_p.append((px, py, z))
                row_u.append((u, t))
            pts.append(row_p)
            uvs.append(row_u)
        _add_uv_ribbon_grid(bm, pts, uvs, smooth=True)

    return _finalize_dressing_mesh("SM_Seles_FireFlames", bm, [mat], col, recalc_normals=False, verify_vertical_v=True)


def build_ember_cloud(mat: bpy.types.Material, col: bpy.types.Collection) -> bpy.types.Object:
    """72 tiny varied diamond/quad spark billboards in a 3.4 m x 9.5 m rising cylinder."""
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.verify()
    rng = random.Random(2026)
    max_h = 9.5
    n_sparks = 72

    for idx in range(n_sparks):
        # Guarantee sparks span Z=0.0 up to Z=9.5 cleanly
        t_h = 0.0 if idx == 0 else (1.0 if idx == n_sparks - 1 else rng.uniform(0.02, 0.98))
        rad = 0.20 + 1.48 * math.sqrt(rng.uniform(0.04, 1.0)) * (0.65 + 0.35 * t_h)
        ang = rng.uniform(0.0, 2.0 * math.pi)
        cx = rad * math.cos(ang)
        cy = rad * math.sin(ang)
        half_h = rng.uniform(0.07, 0.14)
        half_w = half_h * rng.uniform(0.75, 1.05)
        zc = half_h + t_h * (max_h - 2.0 * half_h)

        u0 = rng.uniform(0.0, 0.72)
        du = rng.uniform(0.22, 0.28)
        v_bot = 0.78 * t_h
        v_top = v_bot + 0.22
        yaw_base = rng.uniform(0.0, math.pi)

        # Two crossed planar diamond cards per ember spark for 360-deg visibility
        for delta_yaw in (0.0, math.pi * 0.5):
            yaw = yaw_base + delta_yaw
            dx = half_w * math.cos(yaw)
            dy = half_w * math.sin(yaw)
            pts = (
                (cx, cy, zc - half_h),
                (cx + dx, cy + dy, zc),
                (cx, cy, zc + half_h),
                (cx - dx, cy - dy, zc),
            )
            uvs = (
                (u0 + 0.5 * du, v_bot),
                (u0 + du, 0.5 * (v_bot + v_top)),
                (u0 + 0.5 * du, v_top),
                (u0, 0.5 * (v_bot + v_top)),
            )
            verts = [bm.verts.new(p) for p in pts]
            f = bm.faces.new(verts)
            f.material_index = 0
            f.smooth = False
            for loop, (u, v_gltf) in zip(f.loops, uvs):
                set_uv_gltf(loop, uv_layer, u, v_gltf)

    return _finalize_dressing_mesh("SM_Seles_EmberCloud", bm, [mat], col, recalc_normals=False, verify_vertical_v=True)


def build_stardust_glint(mat: bpy.types.Material, col: bpy.types.Collection) -> bpy.types.Object:
    """3 crossed diamond starlight cards (0.55 m diameter, centered at Z=0.28 m)."""
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.verify()
    cz = 0.28
    r = 0.275
    cards = (
        (0.0, 0.0),
        (math.pi / 3.0, 0.18),
        (2.0 * math.pi / 3.0, -0.18),
    )
    for yaw, tilt in cards:
        rot = mathutils.Euler((tilt, 0.0, yaw), "XYZ").to_matrix()
        center = mathutils.Vector((0.0, 0.0, cz))
        p_bot = center + rot @ mathutils.Vector((0.0, 0.0, -r))
        p_right = center + rot @ mathutils.Vector((r, 0.0, 0.0))
        p_top = center + rot @ mathutils.Vector((0.0, 0.0, r))
        p_left = center + rot @ mathutils.Vector((-r, 0.0, 0.0))
        vc = bm.verts.new(center)
        v_ring = [bm.verts.new(p) for p in (p_bot, p_right, p_top, p_left)]
        uv_ring = ((0.5, 0.0), (1.0, 0.5), (0.5, 1.0), (0.0, 0.5))
        for k in range(4):
            kn = (k + 1) % 4
            f = bm.faces.new((vc, v_ring[k], v_ring[kn]))
            f.material_index = 0
            f.smooth = False
            set_uv_gltf(f.loops[0], uv_layer, 0.5, 0.5)
            set_uv_gltf(f.loops[1], uv_layer, *uv_ring[k])
            set_uv_gltf(f.loops[2], uv_layer, *uv_ring[kn])

    return _finalize_dressing_mesh("SM_Seles_StardustGlint", bm, [mat], col, recalc_normals=False)


def build_grass_tuft(mat: bpy.types.Material, col: bpy.types.Collection) -> bpy.types.Object:
    """18 curved tapered meadow grass blades in a 1.1 m clump (Z=0..0.52 m, V=0 root -> V=1 tip)."""
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.verify()
    rng = random.Random(301)
    n_blades = 18
    n_segs = 4

    for i in range(n_blades):
        ang = (2.0 * math.pi * i / n_blades) + rng.uniform(-0.18, 0.18)
        dist = 0.04 + 0.34 * math.sqrt((i + 0.5) / n_blades)
        bx = dist * math.cos(ang)
        by = dist * math.sin(ang)
        h = 0.32 + 0.20 * (1.0 - dist / 0.42) + rng.uniform(-0.03, 0.04)
        if i == 0:
            h = 0.52
        lean = 0.16 + 0.22 * (dist / 0.38)
        base_w = rng.uniform(0.055, 0.085)
        yaw = ang + rng.uniform(-0.45, 0.45)
        tx, ty = -math.sin(yaw), math.cos(yaw)
        lx, ly = math.cos(yaw), math.sin(yaw)

        rows = []
        for s in range(n_segs):
            t = s / n_segs
            w = base_w * (1.0 - 0.72 * t)
            reach = lean * (t * t)
            z = h * math.sin(t * math.pi * 0.5)
            cx = bx + reach * lx
            cy = by + reach * ly
            v_l = bm.verts.new((cx - w * 0.5 * tx, cy - w * 0.5 * ty, z))
            v_r = bm.verts.new((cx + w * 0.5 * tx, cy + w * 0.5 * ty, z))
            rows.append((v_l, v_r, t))

        tip_reach = lean
        tip_v = bm.verts.new((bx + tip_reach * lx, by + tip_reach * ly, h))

        for s in range(n_segs - 1):
            vl0, vr0, t0 = rows[s]
            vl1, vr1, t1 = rows[s + 1]
            f = bm.faces.new((vl0, vr0, vr1, vl1))
            f.material_index = 0
            f.smooth = True
            for loop, uv in zip(f.loops, ((0.0, t0), (1.0, t0), (1.0, t1), (0.0, t1))):
                set_uv_gltf(loop, uv_layer, *uv)
        vl_top, vr_top, t_top = rows[-1]
        ft = bm.faces.new((vl_top, vr_top, tip_v))
        ft.material_index = 0
        ft.smooth = True
        for loop, uv in zip(ft.loops, ((0.0, t_top), (1.0, t_top), (0.5, 1.0))):
            set_uv_gltf(loop, uv_layer, *uv)

    return _finalize_dressing_mesh("SM_Seles_GrassTuft", bm, [mat], col, recalc_normals=False, verify_vertical_v=True)


def build_fern_bush(mat: bpy.types.Material, col: bpy.types.Collection) -> bpy.types.Object:
    """Layered radial woodland fern fronds + center crown sprigs (1.5 m spread, Z=0..0.75 m, V=0->1)."""
    bm = bmesh.new()
    fronds = [
        # Lower sweeping outer fronds (10)
        *[
            (2.0 * math.pi * k / 10.0 + 0.12 * math.sin(k), 0.72, 0.44 + 0.08 * (k % 2), 0.24, 0.42)
            for k in range(10)
        ],
        # Upper arching crown fronds (6)
        *[
            (2.0 * math.pi * k / 6.0 + 0.30, 0.48, 0.72 + 0.03 * (k % 2), 0.20, 0.72)
            for k in range(6)
        ],
    ]
    n_segs = 5
    for yaw, reach, height, width, arch_peak in fronds:
        ca, sa = math.cos(yaw), math.sin(yaw)
        tx, ty = -sa, ca
        pts, uvs = [], []
        for s in range(n_segs + 1):
            t = s / n_segs
            r_dist = 0.06 + reach * t
            z = height * (t ** 0.75) * (1.0 - 0.32 * (t ** 2) * (1.0 - arch_peak))
            w = width * math.sin(max(0.08, t) * math.pi * 0.92)
            cx = r_dist * ca
            cy = r_dist * sa
            v_gutter = 0.035 * (1.0 - 0.5 * t)
            pts.append([
                (cx - w * 0.5 * tx, cy - w * 0.5 * ty, max(0.0, z + v_gutter)),
                (cx, cy, max(0.0, z)),
                (cx + w * 0.5 * tx, cy + w * 0.5 * ty, max(0.0, z + v_gutter)),
            ])
            uvs.append([(0.0, t), (0.5, t), (1.0, t)])
        _add_uv_ribbon_grid(bm, pts, uvs, smooth=True)

    return _finalize_dressing_mesh("SM_Seles_FernBush", bm, [mat], col, recalc_normals=False, verify_vertical_v=True)


def build_charred_debris(mat: bpy.types.Material, col: bpy.types.Collection) -> bpy.types.Object:
    """Jagged splintered charred roof beams, burnt shingles & charcoal rubble mound (2.6 x 2.0 m, Z>=0)."""
    bm = bmesh.new()
    # Charcoal rubble mound base (grounded at Z=0)
    rng = random.Random(401)
    for k in range(7):
        ang = 2.0 * math.pi * k / 7.0
        ox = 0.48 * math.cos(ang) * rng.uniform(0.5, 1.1)
        oy = 0.36 * math.sin(ang) * rng.uniform(0.5, 1.1)
        sz_x = rng.uniform(0.55, 0.95)
        sz_y = rng.uniform(0.45, 0.78)
        sz_z = rng.uniform(0.14, 0.24)
        bsw.add_box(bm, (ox, oy, sz_z * 0.5), (sz_x, sz_y, sz_z), rot_euler=(0.0, 0.0, ang), mat_idx=0, bevel=0.04, smooth=False)

    # 4 jagged splintered charred roof beams
    beams = (
        ((-0.95, -0.35, 0.14), (0.85, 0.45, 0.46), 0.10, 0.04),
        ((-0.65, 0.52, 0.12), (0.95, -0.30, 0.28), 0.09, 0.03),
        ((0.20, -0.75, 0.11), (-0.85, 0.15, 0.38), 0.085, 0.03),
        ((-1.15, 0.10, 0.08), (-0.15, -0.62, 0.20), 0.08, 0.025),
    )
    for p0, p1, r0, r1 in beams:
        bsw.add_tapered_limb(bm, p0, p1, r0, r1, segments=6, mat_idx=0, smooth=False)

    # 10 tumbled burnt roof shingles scattered around (keep clearance above Z=0 so no thin plank folds)
    for k in range(10):
        ang = 2.0 * math.pi * k / 10.0 + 0.3
        rad = rng.uniform(0.45, 1.15)
        px = rad * math.cos(ang)
        py = rad * 0.78 * math.sin(ang)
        rx = rng.uniform(-0.28, 0.28)
        ry = rng.uniform(-0.28, 0.28)
        sx = rng.uniform(0.28, 0.44)
        sy = rng.uniform(0.18, 0.28)
        sz = 0.045
        min_half_z = 0.5 * (sx * abs(math.sin(ry)) + sy * abs(math.sin(rx)) + sz * math.cos(rx) * math.cos(ry))
        pz = min_half_z + rng.uniform(0.01, 0.14)
        bsw.add_box(
            bm,
            (px, py, pz),
            (sx, sy, sz),
            rot_euler=(rx, ry, rng.uniform(0.0, math.pi)),
            mat_idx=0,
            bevel=0.008,
            smooth=False,
        )

    bsw.apply_box_uv(bm, uv_scale=0.8)
    return _finalize_dressing_mesh("SM_Seles_CharredDebris", bm, [mat], col)


def build_archery_target(mat: bpy.types.Material, col: bpy.types.Collection) -> bpy.types.Object:
    """Tripod timber easel + braided straw circular bullseye target (1.75 m tall, grounded at Z=0)."""
    bm = bmesh.new()
    # Tripod timber easel legs (front two legs + rear angled support leg grounded at Z=0)
    bsw.add_tapered_limb(bm, (-0.54, -0.28, 0.0), (0.0, 0.04, 1.75), 0.055, 0.045, 6, 0, False)
    bsw.add_tapered_limb(bm, (0.54, -0.28, 0.0), (0.0, 0.04, 1.75), 0.055, 0.045, 6, 0, False)
    bsw.add_tapered_limb(bm, (0.0, 0.72, 0.0), (0.0, 0.04, 1.72), 0.055, 0.045, 6, 0, False)
    # Horizontal target rest shelf + rear cross tie
    bsw.add_box(bm, (0.0, -0.20, 0.56), (1.12, 0.14, 0.08), rot_euler=(-0.16, 0.0, 0.0), mat_idx=0, bevel=0.01, smooth=False)
    bsw.add_tapered_limb(bm, (-0.36, -0.10, 0.42), (0.0, 0.54, 0.42), 0.035, 0.035, 6, 0, False)
    bsw.add_tapered_limb(bm, (0.36, -0.10, 0.42), (0.0, 0.54, 0.42), 0.035, 0.035, 6, 0, False)
    wood_verts = set(bm.verts)

    # Braided straw target drum resting on shelf, tilted slightly back (~10 deg around X)
    tilt_rad = math.radians(10.0)
    target_center = mathutils.Vector((0.0, -0.15, 1.13))
    target_rot = mathutils.Euler((math.pi * 0.5 - tilt_rad, 0.0, 0.0), "XYZ").to_matrix().to_4x4()
    xform = mathutils.Matrix.Translation(target_center) @ target_rot
    target_r = 0.56
    res = bmesh.ops.create_cone(
        bm,
        cap_ends=True,
        cap_tris=True,
        segments=24,
        radius1=target_r,
        radius2=target_r,
        depth=0.22,
        matrix=xform,
    )
    target_verts = set(res["verts"]) - wood_verts

    bmesh.ops.triangulate(bm, faces=bm.faces)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)

    uv_layer = bm.loops.layers.uv.verify()
    bm.normal_update()
    inv_rot = target_rot.inverted().to_3x3()
    for f in bm.faces:
        if all(v in target_verts for v in f.verts):
            for loop in f.loops:
                local = inv_rot @ (loop.vert.co - target_center)
                u_val = 0.36 + 0.30 * (local.x / target_r)
                v_val = 0.50 + 0.30 * (local.y / target_r)
                set_uv_gltf(loop, uv_layer, u_val, v_val)
        else:
            n = f.normal
            ax, ay, az = abs(n.x), abs(n.y), abs(n.z)
            for loop in f.loops:
                co = loop.vert.co
                raw_u = co.x if az >= ax else (co.y if ax >= ay else co.x)
                raw_v = co.y if az >= ax and az >= ay else co.z
                u_wood = 0.76 + 0.20 * ((raw_u * 0.45) % 1.0)
                v_wood = 0.05 + 0.90 * ((raw_v * 0.45) % 1.0)
                set_uv_gltf(loop, uv_layer, u_wood, v_wood)

    return _finalize_dressing_mesh("SM_Seles_ArcheryTarget", bm, [mat], col)


def build_weapon_rack(mat: bpy.types.Material, col: bpy.types.Collection) -> bpy.types.Object:
    """Rustic timber sparring rack holding 3 wooden practice swords & spear shafts (1.9 m x 1.45 m)."""
    bm = bmesh.new()
    # Left & right A-frame end trestles grounded at Z=0
    for sx in (-0.86, 0.86):
        bsw.add_box(bm, (sx, 0.0, 0.04), (0.10, 0.64, 0.08), mat_idx=0, bevel=0.01, smooth=False)
        bsw.add_tapered_limb(bm, (sx, -0.24, 0.06), (sx, -0.02, 1.40), 0.048, 0.042, 6, 0, False)
        bsw.add_tapered_limb(bm, (sx, 0.24, 0.06), (sx, 0.02, 1.40), 0.048, 0.042, 6, 0, False)
    # Horizontal bottom cradle trough, mid notched rack rail, and top ridge beam
    bsw.add_box(bm, (0.0, 0.0, 0.20), (1.88, 0.22, 0.07), mat_idx=0, bevel=0.01, smooth=False)
    bsw.add_box(bm, (0.0, -0.06, 0.86), (1.84, 0.12, 0.09), mat_idx=0, bevel=0.01, smooth=False)
    bsw.add_box(bm, (0.0, 0.0, 1.41), (1.90, 0.10, 0.08), mat_idx=0, bevel=0.01, smooth=False)

    # 3 wooden practice broadswords standing tilted in left/center slots
    for sx in (-0.54, -0.20, 0.14):
        lean = (-0.08, 0.02, 0.0)
        bsw.add_box(bm, (sx, -0.04, 0.64), (0.07, 0.03, 0.82), rot_euler=lean, mat_idx=0, bevel=0.006, smooth=False)
        bsw.add_box(bm, (sx, -0.07, 1.04), (0.24, 0.04, 0.035), rot_euler=lean, mat_idx=0, bevel=0.006, smooth=False)
        bsw.add_tapered_limb(bm, (sx, -0.07, 1.05), (sx, -0.09, 1.27), 0.022, 0.028, 6, 0, False)

    # 2 wooden sparring spear shafts on right side reaching Z=1.45 m
    for sx, dy in ((0.46, -0.02), (0.68, 0.03)):
        bsw.add_tapered_limb(bm, (sx, dy + 0.04, 0.22), (sx, dy - 0.08, 1.32), 0.022, 0.020, 6, 0, False)
        bsw.add_tapered_limb(bm, (sx, dy - 0.08, 1.31), (sx, dy - 0.09, 1.45), 0.032, 0.006, 6, 0, False)

    bmesh.ops.triangulate(bm, faces=bm.faces)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bsw.apply_box_uv(bm, uv_scale=0.8)
    return _finalize_dressing_mesh("SM_Seles_WeaponRack", bm, [mat], col)


def build_log_pile(mat: bpy.types.Material, col: bpy.types.Collection) -> bpy.types.Object:
    """Stacked split timber firewood logs braced between 4 wooden stakes (2.6 x 1.3 x 1.1 m)."""
    bm = bmesh.new()
    # Two longitudinal sleeper rails at Z=0
    for sy in (-0.34, 0.34):
        bsw.add_box(bm, (0.0, sy, 0.045), (2.56, 0.12, 0.09), mat_idx=0, bevel=0.012, smooth=False)

    # 4 vertical bracing stakes at ends (Z=0..1.10 m)
    for sx in (-1.22, 1.22):
        for sy in (-0.42, 0.42):
            tilt_x = 0.04 if sx > 0 else -0.04
            bsw.add_tapered_limb(bm, (sx, sy, 0.0), (sx + tilt_x, sy, 1.10), 0.065, 0.052, 7, 0, False)

    # 4 staggered rows of stacked firewood logs along Y (1.18..1.28 m long)
    rng = random.Random(501)
    rows = (
        (0.20, 8, 1.06, 0.115),
        (0.42, 7, 0.94, 0.115),
        (0.64, 6, 0.80, 0.110),
        (0.84, 4, 0.56, 0.105),
    )
    for cz, count, half_span, rad in rows:
        for k in range(count):
            t = 0.5 if count == 1 else k / (count - 1)
            lx = -half_span + 2.0 * half_span * t + rng.uniform(-0.025, 0.025)
            half_len = rng.uniform(0.58, 0.64)
            r0 = rad * rng.uniform(0.90, 1.12)
            r1 = r0 * rng.uniform(0.92, 1.06)
            dz = rng.uniform(-0.015, 0.015)
            bsw.add_tapered_limb(bm, (lx, -half_len, cz + dz), (lx, half_len, cz - dz), r0, r1, 8, 0, True)

    bmesh.ops.triangulate(bm, faces=bm.faces)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bsw.apply_box_uv(bm, uv_scale=0.8)
    return _finalize_dressing_mesh("SM_Seles_LogPile", bm, [mat], col)


def build_porch_lantern(mat: bpy.types.Material, col: bpy.types.Collection) -> bpy.types.Object:
    """Wrought-iron wall hook bracket + caged hexagonal amber glass lantern (0.75 m tall, grounded at Z=0)."""
    bm = bmesh.new()
    # Wall/post mounting backplate + scroll bracket arm + hanging chain (iron)
    bsw.add_box(bm, (0.0, 0.24, 0.56), (0.09, 0.035, 0.38), mat_idx=0, bevel=0.006, smooth=False)
    bsw.add_tapered_limb(bm, (0.0, 0.22, 0.68), (0.0, -0.02, 0.72), 0.022, 0.018, 6, 0, False)
    bsw.add_tapered_limb(bm, (0.0, 0.22, 0.44), (0.0, 0.05, 0.68), 0.016, 0.016, 6, 0, False)
    bsw.add_tapered_limb(bm, (0.0, 0.0, 0.72), (0.0, 0.0, 0.54), 0.015, 0.015, 6, 0, False)

    # Hexagonal lantern base (grounded at Z=0.0..0.10), roof cap (Z=0.40..0.54), finial (Z=0.54..0.58)
    bsw.add_tapered_limb(bm, (0.0, 0.0, 0.0), (0.0, 0.0, 0.10), 0.11, 0.14, 6, 0, False)
    bsw.add_tapered_limb(bm, (0.0, 0.0, 0.39), (0.0, 0.0, 0.52), 0.16, 0.05, 6, 0, False)
    bsw.add_tapered_limb(bm, (0.0, 0.0, 0.51), (0.0, 0.0, 0.56), 0.035, 0.012, 6, 0, False)
    for k in range(6):
        ang = 2.0 * math.pi * k / 6.0
        px = 0.132 * math.cos(ang)
        py = 0.132 * math.sin(ang)
        bsw.add_tapered_limb(bm, (px * 0.92, py * 0.92, 0.10), (px, py, 0.40), 0.012, 0.012, 5, 0, False)
    iron_verts = set(bm.verts)

    # Inner hexagonal glowing amber glass lantern core (2-tier barrel Z=0.11..0.38, 36 glass tris)
    glass_rings = []
    for gz, gr in ((0.11, 0.095), (0.245, 0.116), (0.38, 0.105)):
        ring = []
        for k in range(6):
            ang = 2.0 * math.pi * k / 6.0
            ring.append(bm.verts.new((gr * math.cos(ang), gr * math.sin(ang), gz)))
        glass_rings.append(ring)
    bot_ctr = bm.verts.new((0.0, 0.0, 0.11))
    top_ctr = bm.verts.new((0.0, 0.0, 0.38))
    for k in range(6):
        kn = (k + 1) % 6
        bm.faces.new((glass_rings[0][k], glass_rings[0][kn], glass_rings[1][kn], glass_rings[1][k])).material_index = 0
        bm.faces.new((glass_rings[1][k], glass_rings[1][kn], glass_rings[2][kn], glass_rings[2][k])).material_index = 0
        bm.faces.new((glass_rings[0][kn], glass_rings[0][k], bot_ctr)).material_index = 0
        bm.faces.new((glass_rings[2][k], glass_rings[2][kn], top_ctr)).material_index = 0
    glass_verts = set(bm.verts) - iron_verts

    bmesh.ops.triangulate(bm, faces=bm.faces)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)

    # UV split: U in [0.06, 0.44] for forged iron, U in [0.59, 0.91] for glowing amber glass
    uv_layer = bm.loops.layers.uv.verify()
    bm.normal_update()
    for f in bm.faces:
        is_glass = all(v in glass_verts for v in f.verts)
        if is_glass:
            fc = f.calc_center_median()
            r_vec = mathutils.Vector((fc.x, fc.y, 0.0))
            tang = mathutils.Vector((-r_vec.y, r_vec.x, 0.0)).normalized() if r_vec.length > 1e-4 else mathutils.Vector((1.0, 0.0, 0.0))
            for loop in f.loops:
                co = loop.vert.co
                proj = max(-1.0, min(1.0, (co.x * tang.x + co.y * tang.y) / 0.065))
                u_val = 0.75 + 0.16 * proj
                v_val = 0.10 + 0.80 * max(0.0, min(1.0, (co.z - 0.11) / 0.27))
                set_uv_gltf(loop, uv_layer, u_val, v_val)
        else:
            for loop in f.loops:
                co = loop.vert.co
                raw_u = (co.x + co.y + 1.0) * 0.5
                raw_v = co.z / 0.75
                u_val = 0.06 + 0.38 * (raw_u % 1.0)
                v_val = 0.06 + 0.88 * (raw_v % 1.0)
                set_uv_gltf(loop, uv_layer, u_val, v_val)

    return _finalize_dressing_mesh("SM_Seles_PorchLantern", bm, [mat], col)


def build_creek_reeds(mat: bpy.types.Material, col: bpy.types.Collection) -> bpy.types.Object:
    """14 gently arcing sedge blades + 3 cattail stalks (1.10..1.65 m tall, grounded Z=0, V=0->1)."""
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.verify()
    rng = random.Random(601)

    # 14 curved tapered reed blades mapped into left sedge band u in [0.06, 0.66]
    n_blades = 14
    n_segs = 5
    for i in range(n_blades):
        ang = (2.0 * math.pi * i / n_blades) + rng.uniform(-0.18, 0.18)
        dist = 0.05 + 0.34 * math.sqrt((i + 0.5) / n_blades)
        bx = dist * math.cos(ang)
        by = dist * math.sin(ang)
        h = 1.10 + 0.35 * (1.0 - dist / 0.42) + rng.uniform(-0.04, 0.05)
        lean = 0.22 + 0.24 * (dist / 0.38)
        base_w = rng.uniform(0.045, 0.068)
        yaw = ang + rng.uniform(-0.40, 0.40)
        tx, ty = -math.sin(yaw), math.cos(yaw)
        lx, ly = math.cos(yaw), math.sin(yaw)

        rows = []
        for s in range(n_segs):
            t = s / n_segs
            w = base_w * (1.0 - 0.72 * t)
            reach = lean * (t * t)
            z = h * math.sin(t * math.pi * 0.5)
            cx = bx + reach * lx
            cy = by + reach * ly
            vl = bm.verts.new((cx - w * 0.5 * tx, cy - w * 0.5 * ty, z))
            vr = bm.verts.new((cx + w * 0.5 * tx, cy + w * 0.5 * ty, z))
            rows.append((vl, vr, t))
        tip_v = bm.verts.new((bx + lean * lx, by + lean * ly, h))

        u0, u1 = 0.08 + 0.14 * (i % 3), 0.24 + 0.18 * (i % 3)
        for s in range(n_segs - 1):
            vl0, vr0, t0 = rows[s]
            vl1, vr1, t1 = rows[s + 1]
            f = bm.faces.new((vl0, vr0, vr1, vl1))
            f.material_index = 0
            f.smooth = True
            for loop, uv in zip(f.loops, ((u0, t0), (u1, t0), (u1, t1), (u0, t1))):
                set_uv_gltf(loop, uv_layer, *uv)
        vl_top, vr_top, t_top = rows[-1]
        ft = bm.faces.new((vl_top, vr_top, tip_v))
        ft.material_index = 0
        ft.smooth = True
        for loop, uv in zip(ft.loops, ((u0, t_top), (u1, t_top), (0.5 * (u0 + u1), 1.0))):
            set_uv_gltf(loop, uv_layer, *uv)

    # 3 cattail stalks (stem + velvety head + top spike) mapped into right band u in [0.78, 0.96]
    cattails = (
        (0.06, -0.05, 1.65, 0.12, 0.4),
        (-0.11, 0.08, 1.52, 0.14, 2.5),
        (0.04, 0.13, 1.38, 0.11, 4.4),
    )
    n_sides = 6
    for cx0, cy0, h, lean, yaw in cattails:
        lx, ly = math.cos(yaw), math.sin(yaw)
        profile = (
            (0.00, 0.016),
            (0.33, 0.014),
            (0.65, 0.012),
            (0.67, 0.032),
            (0.79, 0.034),
            (0.90, 0.030),
            (0.92, 0.010),
        )
        rings = []
        for t, rad in profile:
            px = cx0 + lean * (t * t) * lx
            py = cy0 + lean * (t * t) * ly
            pz = h * t
            ring = []
            for k in range(n_sides):
                ang = 2.0 * math.pi * k / n_sides
                ring.append(bm.verts.new((px + rad * math.cos(ang), py + rad * math.sin(ang), pz)))
            rings.append((t, ring))

        bot_ctr = bm.verts.new((cx0, cy0, 0.0))
        tip_pt = bm.verts.new((cx0 + lean * lx, cy0 + lean * ly, h))
        for k in range(n_sides):
            kn = (k + 1) % n_sides
            fb = bm.faces.new((rings[0][1][kn], rings[0][1][k], bot_ctr))
            fb.material_index = 0
            fb.smooth = False
            for loop in fb.loops:
                set_uv_gltf(loop, uv_layer, 0.87, 0.0)

        for r in range(len(rings) - 1):
            t0, r0 = rings[r]
            t1, r1 = rings[r + 1]
            for k in range(n_sides):
                kn = (k + 1) % n_sides
                u_a = 0.78 + 0.18 * (k / n_sides)
                u_b = 0.78 + 0.18 * ((k + 1) / n_sides)
                fq = bm.faces.new((r0[k], r0[kn], r1[kn], r1[k]))
                fq.material_index = 0
                fq.smooth = True
                for loop, uv in zip(fq.loops, ((u_a, t0), (u_b, t0), (u_b, t1), (u_a, t1))):
                    set_uv_gltf(loop, uv_layer, *uv)

        t_last, r_last = rings[-1]
        for k in range(n_sides):
            kn = (k + 1) % n_sides
            u_a = 0.78 + 0.18 * (k / n_sides)
            u_b = 0.78 + 0.18 * ((k + 1) / n_sides)
            ft = bm.faces.new((r_last[k], r_last[kn], tip_pt))
            ft.material_index = 0
            ft.smooth = True
            for loop, uv in zip(ft.loops, ((u_a, t_last), (u_b, t_last), (0.5 * (u_a + u_b), 1.0))):
                set_uv_gltf(loop, uv_layer, *uv)

    return _finalize_dressing_mesh("SM_Seles_CreekReeds", bm, [mat], col, recalc_normals=False, verify_vertical_v=True)


def build_stepping_stone(mat: bpy.types.Material, col: bpy.types.Collection) -> bpy.types.Object:
    """Cluster of 3 weathered beveled highland flagstones (~1.05 x 0.85 m, top Z=+0.045 m, skirt Z=-0.05 m)."""
    bm = bmesh.new()
    rng = random.Random(602)
    slabs = (
        (-0.10, 0.05, 0.38, 0.30, 0.045, 0.15),
        (0.32, -0.17, 0.22, 0.19, 0.040, -0.35),
        (0.24, 0.22, 0.20, 0.17, 0.038, 0.65),
    )
    n_pts = 10
    for cx, cy, rx, ry, z_top, yaw in slabs:
        ca, sa = math.cos(yaw), math.sin(yaw)
        radii = [1.0 + 0.12 * math.sin(2.0 * k + cx * 5.0) + rng.uniform(-0.05, 0.05) for k in range(n_pts)]
        rings = []
        for z_ring, scale_r in ((-0.050, 1.12), (0.025, 1.00), (z_top, 0.84)):
            ring = []
            for k in range(n_pts):
                ang = 2.0 * math.pi * k / n_pts
                lx = rx * radii[k] * scale_r * math.cos(ang)
                ly = ry * radii[k] * scale_r * math.sin(ang)
                wx = cx + lx * ca - ly * sa
                wy = cy + lx * sa + ly * ca
                ring.append(bm.verts.new((wx, wy, z_ring)))
            rings.append(ring)

        bot_ctr = bm.verts.new((cx, cy, -0.050))
        top_ctr = bm.verts.new((cx, cy, z_top + 0.003))
        for k in range(n_pts):
            kn = (k + 1) % n_pts
            bm.faces.new((rings[0][kn], rings[0][k], bot_ctr)).material_index = 0
            bm.faces.new((rings[0][k], rings[0][kn], rings[1][kn], rings[1][k])).material_index = 0
            bm.faces.new((rings[1][k], rings[1][kn], rings[2][kn], rings[2][k])).material_index = 0
            bm.faces.new((rings[2][k], rings[2][kn], top_ctr)).material_index = 0

    bmesh.ops.triangulate(bm, faces=bm.faces)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    for f in bm.faces:
        f.smooth = False
    bsw.apply_box_uv(bm, uv_scale=0.8)
    return _finalize_dressing_mesh("SM_Seles_SteppingStone", bm, [mat], col)


def build_fallen_leaves(mat: bpy.types.Material, col: bpy.types.Collection) -> bpy.types.Object:
    """22 scattered 3D curved pointed autumn leaf cards (~1.4 m radius, Z=+0.015..+0.05 m)."""
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.verify()
    rng = random.Random(603)
    quadrants = ((0.0, 0.0), (0.5, 0.0), (0.0, 0.5), (0.5, 0.5))

    for i in range(22):
        ang = (2.0 * math.pi * i / 22.0) + rng.uniform(-0.22, 0.22)
        rad = 0.14 + 1.24 * math.sqrt((i + 0.4) / 22.0)
        cx = rad * math.cos(ang)
        cy = rad * math.sin(ang)
        yaw = rng.uniform(0.0, 2.0 * math.pi)
        ca, sa = math.cos(yaw), math.sin(yaw)

        half_len = rng.uniform(0.095, 0.145)
        half_w = rng.uniform(0.055, 0.088)
        z0 = rng.uniform(0.016, 0.032)
        curl = rng.uniform(0.008, 0.018)

        def _leaf_pt(lx: float, ly: float, dz: float) -> tuple[float, float, float]:
            return (cx + lx * ca - ly * sa, cy + lx * sa + ly * ca, max(0.015, min(0.050, z0 + dz)))

        v_stem = bm.verts.new(_leaf_pt(0.0, -half_len, 0.0))
        v_mid = bm.verts.new(_leaf_pt(0.0, 0.0, curl * 0.5))
        v_tip = bm.verts.new(_leaf_pt(0.0, half_len, curl * 1.1))
        v_l1 = bm.verts.new(_leaf_pt(-0.88 * half_w, -0.30 * half_len, curl * 0.9))
        v_r1 = bm.verts.new(_leaf_pt(0.88 * half_w, -0.30 * half_len, curl * 0.9))
        v_l2 = bm.verts.new(_leaf_pt(-0.74 * half_w, 0.34 * half_len, curl * 1.2))
        v_r2 = bm.verts.new(_leaf_pt(0.74 * half_w, 0.34 * half_len, curl * 1.2))

        qx, qy = quadrants[i % 4]

        def _q_uv(u_n: float, v_n: float) -> tuple[float, float]:
            return (qx + 0.06 + 0.38 * u_n, qy + 0.06 + 0.38 * v_n)

        leaf_tris = (
            ((v_stem, v_r1, v_mid), ((0.5, 0.0), (1.0, 0.35), (0.5, 0.5))),
            ((v_stem, v_mid, v_l1), ((0.5, 0.0), (0.5, 0.5), (0.0, 0.35))),
            ((v_mid, v_r1, v_r2), ((0.5, 0.5), (1.0, 0.35), (0.92, 0.68))),
            ((v_mid, v_l2, v_l1), ((0.5, 0.5), (0.08, 0.68), (0.0, 0.35))),
            ((v_mid, v_r2, v_tip), ((0.5, 0.5), (0.92, 0.68), (0.5, 1.0))),
            ((v_mid, v_tip, v_l2), ((0.5, 0.5), (0.5, 1.0), (0.08, 0.68))),
        )
        for tri_verts, tri_uvs in leaf_tris:
            f = bm.faces.new(tri_verts)
            f.material_index = 0
            f.smooth = True
            for loop, (un, vn) in zip(f.loops, tri_uvs):
                set_uv_gltf(loop, uv_layer, *_q_uv(un, vn))

    return _finalize_dressing_mesh("SM_Seles_FallenLeaves", bm, [mat], col, recalc_normals=False)


def build_waterfall(mat: bpy.types.Material, col: bpy.types.Collection) -> bpy.types.Object:
    """Curved 2-layer 7.5 m cascade sheet (4.2 m horizontal drop, 5.0 m width) + plunge apron (Z=0, V=0->1)."""
    bm = bmesh.new()

    def _build_cascade_layer(
        n_v: int,
        n_u: int,
        x_offset: float,
        width_scale: float,
        t_start: float,
        t_end: float,
        include_apron: bool,
    ) -> None:
        pts: list[list[tuple[float, float, float]]] = []
        uvs: list[list[tuple[float, float]]] = []
        for r in range(n_v + 1):
            t = t_start + (t_end - t_start) * (r / n_v)
            row_p, row_u = [], []
            for c in range(n_u + 1):
                u = c / n_u
                s = u * 2.0 - 1.0
                if include_apron and t <= 0.18:
                    sa = t / 0.18
                    x_base = 2.2 - 1.4 * sa
                    z_base = 0.22 * sa + 0.04 * math.sin(s * 5.0 * math.pi) * math.sin(sa * math.pi)
                    half_w = (3.20 - 0.70 * sa) * width_scale
                    arch = 0.55 * (1.0 - s * s)
                else:
                    sc = max(0.0, min(1.0, (t - 0.18) / 0.82)) if include_apron else t
                    x_base = -3.4 + 4.2 * (math.sin((1.0 - sc) * math.pi * 0.5) ** 0.78)
                    z_start = 0.22 if include_apron else 0.02
                    z_base = z_start + (7.50 - z_start) * sc
                    half_w = 2.50 * width_scale
                    arch = 0.45 * (1.0 - s * s) + 0.06 * math.cos(s * 3.0 * math.pi) * (1.0 - sc)
                px = x_base + x_offset + arch
                py = s * half_w
                pz = max(0.0, z_base)
                row_p.append((px, py, pz))
                row_u.append((u, t))
            pts.append(row_p)
            uvs.append(row_u)
        _add_uv_ribbon_grid(bm, pts, uvs, smooth=True)

    # Outer frothy veil with integrated flared plunge-pool foam apron at base Z=0
    _build_cascade_layer(n_v=22, n_u=14, x_offset=0.0, width_scale=1.0, t_start=0.0, t_end=1.0, include_apron=True)
    # Inner turbulent stream core layer offset slightly behind outer veil for volumetric depth
    _build_cascade_layer(n_v=16, n_u=12, x_offset=-0.24, width_scale=0.94, t_start=0.04, t_end=0.98, include_apron=False)

    return _finalize_dressing_mesh("SM_Seles_Waterfall", bm, [mat], col, recalc_normals=False, verify_vertical_v=True)


# ---------------------------------------------------------------------------
# Main Pipeline
# ---------------------------------------------------------------------------

def main() -> None:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    os.makedirs(MESH_DIR, exist_ok=True)
    os.makedirs(TEX_DIR, exist_ok=True)

    tex_paths = generate_dressing_textures()

    m_smoke = make_vfx_material("M_Seles_SmokePlume", tex_paths["VfxNoise"], (0.34, 0.30, 0.27))
    m_fire = make_vfx_material("M_Seles_FireFlame", tex_paths["VfxNoise"], (1.0, 0.45, 0.08))
    m_embers = make_vfx_material("M_Seles_Embers", tex_paths["VfxNoise"], (1.0, 0.55, 0.12))
    m_stardust = make_vfx_material("M_Seles_Stardust", tex_paths["VfxNoise"], (1.0, 0.94, 0.68))

    m_grass = bsw.make_pbr_material("M_Seles_FoliageGrass", tex_paths["FoliageGrass"])
    m_fern = bsw.make_pbr_material("M_Seles_FoliageFern", tex_paths["FoliageFern"])
    m_reeds = bsw.make_pbr_material("M_Seles_CreekReeds", tex_paths["CreekReeds"])
    m_leaves = bsw.make_pbr_material("M_Seles_FallenLeaves", tex_paths["FallenLeaves"])
    m_charred = bsw.make_pbr_material("M_Seles_CharredWood", tex_paths["CharredWood"])
    m_target = bsw.make_pbr_material("M_Seles_ArcheryTarget", tex_paths["ArcheryTarget"])
    m_wood = bsw.make_pbr_material("M_Seles_Wood", tex_paths["Wood"])
    m_stone = bsw.make_pbr_material("M_Seles_Stone", tex_paths["Stone"])
    m_lantern = bsw.make_pbr_material("M_Seles_Lantern", tex_paths["Lantern"])
    m_waterfall = make_vfx_material("M_Seles_Waterfall", tex_paths["VfxNoise"], (0.45, 0.78, 0.84))

    col = bpy.data.collections.new("SelesDressingAndVFX")
    bpy.context.scene.collection.children.link(col)

    objs = [
        build_smoke_plume(m_smoke, col),
        build_fire_flames(m_fire, col),
        build_ember_cloud(m_embers, col),
        build_stardust_glint(m_stardust, col),
        build_grass_tuft(m_grass, col),
        build_fern_bush(m_fern, col),
        build_charred_debris(m_charred, col),
        build_archery_target(m_target, col),
        build_weapon_rack(m_wood, col),
        build_log_pile(m_wood, col),
        build_porch_lantern(m_lantern, col),
        build_creek_reeds(m_reeds, col),
        build_stepping_stone(m_stone, col),
        build_fallen_leaves(m_leaves, col),
        build_waterfall(m_waterfall, col),
    ]

    for obj in objs:
        bsw.export_static_glb(obj, os.path.join(MESH_DIR, f"{obj.name}.glb"))

    log(f"completed {len(objs)} dressing & 3D VFX meshes + textures")


if __name__ == "__main__":
    main()
