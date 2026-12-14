"""Assembles the 3D Seles Village (unified 5-layer terrain + foam creek water + 12 Rodin hero/foliage
meshes + modular kit + dressing & animated 3D fire/smoke VFX) under golden-orange dusk lighting in
headless Blender 4.5+ and renders a 2x2 verification sheet:
  - Top-Left:     Bird's-eye overview matching Seles_Overview_Concept.jpg
  - Top-Right:    SE Arrival Trail -> Timber Gate, Creek Footbridge & Save Point street view
  - Bottom-Left:  Central Square Stone Well -> Manor House, Treasure Chest & Burned Cottages
  - Bottom-Right: NW Graveyard Stone Steps -> Ancient Oak, Stardust & North Training Yard

Run:
    /Applications/Blender.app/Contents/MacOS/Blender --background --python \
        Content/SourceArt/Seles/render_seles_overview.py
"""
from __future__ import annotations

import math
import os
import random
import sys

import bpy
import mathutils
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

from build_seles_world import (  # noqa: E402
    CREEK_POINTS_UE_M,
    ROAD_SEGMENTS_UE_M,
    _dist_point_segment_2d,
    _dist_polyline_2d,
    compute_terrain_splat_weights,
    sample_terrain_height_m,
    ue_to_bl,
)

MESH_DIR = os.path.join(HERE, "Meshes")
TEX_DIR = os.path.join(HERE, "Textures")
OUT_SHEET = os.path.join(HERE, "Previews", "Seles_3D_Overview.png")

# Material slot name -> texture file prefix (special keys for TerrainMaster / Water / VFX)
MATERIAL_TEX_MAP: dict[str, str | None] = {
    "M_Seles_TerrainMaster": "__TERRAIN_MASTER__",
    "M_Seles_VistaMountains": "__VISTA_RING__",
    "M_Seles_Grass": "T_Seles_Grass",
    "M_Seles_DirtRoad": "T_Seles_DirtRoad",
    "M_Seles_Cobble": "T_Seles_Cobble",
    "M_Seles_ScorchedAsh": "T_Seles_ScorchedAsh",
    "M_Seles_CliffRock": "T_Seles_CliffRock",
    "M_Seles_Wood": "T_Seles_Wood",
    "M_Seles_Stone": "T_Seles_Stone",
    "M_Seles_Water": None,
    "M_Seles_Manor": "T_Seles_Manor",
    "M_Seles_CottageIntact": "T_Seles_CottageIntact",
    "M_Seles_CottageShingled": "T_Seles_CottageShingled",
    "M_Seles_CottageBurned": "T_Seles_CottageBurned",
    "M_Seles_Well": "T_Seles_Well",
    "M_Seles_AncientTree": "T_Seles_AncientTree",
    "M_Seles_PineTree": "T_Seles_PineTree",
    "M_Seles_SpruceTree": "T_Seles_SpruceTree",
    "M_Seles_AutumnTree": "T_Seles_AutumnTree",
    "M_Seles_CliffBoulder": "T_Seles_CliffBoulder",
    "M_Seles_SavePoint": "T_Seles_SavePoint",
    "M_Seles_TreasureChest": "T_Seles_TreasureChest",
    "M_Seles_Footbridge": "T_Seles_Footbridge",
    "M_Seles_TimberGate": "T_Seles_TimberGate",
    "M_Seles_VillageClutter": "T_Seles_VillageClutter",
    "M_Seles_StoneWall": "T_Seles_StoneWall",
    "M_Seles_WildflowerBush": "T_Seles_WildflowerBush",
    "M_Seles_FoliageGrass": "T_Seles_FoliageGrass",
    "M_Seles_FoliageFern": "T_Seles_FoliageFern",
    "M_Seles_CreekReeds": "T_Seles_CreekReeds",
    "M_Seles_FallenLeaves": "T_Seles_FallenLeaves",
    "M_Seles_CharredWood": "T_Seles_CharredWood",
    "M_Seles_ArcheryTarget": "T_Seles_ArcheryTarget",
    "M_Seles_Lantern": "T_Seles_Lantern",
    "M_Seles_SmokePlume": "__VFX_SMOKE__",
    "M_Seles_FireFlame": "__VFX_FIRE__",
    "M_Seles_Embers": "__VFX_EMBERS__",
    "M_Seles_Stardust": "__VFX_STARDUST__",
    "M_Seles_Waterfall": "__VFX_WATERFALL__",
}

BUILT_MATERIALS: dict[str, bpy.types.Material] = {}


def log(msg: str) -> None:
    print(f"[render_seles_overview] {msg}", flush=True)


def _load_tex_node(nt: bpy.types.NodeTree, filename: str, non_color: bool) -> bpy.types.ShaderNodeTexImage:
    path = os.path.join(TEX_DIR, filename)
    node = nt.nodes.new("ShaderNodeTexImage")
    node.image = bpy.data.images.load(path, check_existing=True)
    if non_color:
        node.image.colorspace_settings.name = "Non-Color"
    return node


def _mix_rgba(nt: bpy.types.NodeTree, fac, a, b):
    node = nt.nodes.new("ShaderNodeMix")
    node.data_type = "RGBA"
    node.clamp_factor = True
    nt.links.new(fac, node.inputs[0])
    nt.links.new(a, node.inputs[6])
    nt.links.new(b, node.inputs[7])
    return node.outputs[2]


def _mix_float(nt: bpy.types.NodeTree, fac, a, b):
    node = nt.nodes.new("ShaderNodeMix")
    node.data_type = "FLOAT"
    node.clamp_factor = True
    nt.links.new(fac, node.inputs[0])
    nt.links.new(a, node.inputs[2])
    nt.links.new(b, node.inputs[3])
    return node.outputs[0]


def _mix_vec(nt: bpy.types.NodeTree, fac, a, b):
    node = nt.nodes.new("ShaderNodeMix")
    node.data_type = "VECTOR"
    node.clamp_factor = True
    nt.links.new(fac, node.inputs[0])
    nt.links.new(a, node.inputs[4])
    nt.links.new(b, node.inputs[5])
    return node.outputs[1]


def _add_channel_gated_emissive(
    nt: bpy.types.NodeTree,
    bsdf: bpy.types.ShaderNodeBsdfPrincipled,
    bc_socket,
    positive_chan: str,
    negative_chan: str,
    ramp_lo: float,
    ramp_hi: float,
    strength: float,
    override_color: tuple[float, float, float, float] | None = None,
) -> None:
    sep_bc = nt.nodes.new("ShaderNodeSeparateColor")
    sub = nt.nodes.new("ShaderNodeMath")
    sub.operation = "SUBTRACT"
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].position = ramp_lo
    ramp.color_ramp.elements[0].color = (0.0, 0.0, 0.0, 1.0)
    ramp.color_ramp.elements[1].position = ramp_hi
    ramp.color_ramp.elements[1].color = (1.0, 1.0, 1.0, 1.0)
    mul_em = nt.nodes.new("ShaderNodeMath")
    mul_em.operation = "MULTIPLY"
    mul_em.inputs[1].default_value = strength

    nt.links.new(bc_socket, sep_bc.inputs["Color"])
    nt.links.new(sep_bc.outputs[positive_chan], sub.inputs[0])
    nt.links.new(sep_bc.outputs[negative_chan], sub.inputs[1])
    nt.links.new(sub.outputs["Value"], ramp.inputs["Fac"])
    nt.links.new(ramp.outputs["Color"], mul_em.inputs[0])

    if override_color is not None:
        bsdf.inputs["Emission Color"].default_value = override_color
    else:
        nt.links.new(bc_socket, bsdf.inputs["Emission Color"])
    nt.links.new(mul_em.outputs["Value"], bsdf.inputs["Emission Strength"])


def build_terrain_master_material() -> bpy.types.Material:
    """5-layer vertex-color + slope-masked world-aligned terrain shader matching M_Seles_TerrainMaster."""
    mat = bpy.data.materials.new("PBR_M_Seles_TerrainMaster")
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes["Principled BSDF"]

    geom = nt.nodes.new("ShaderNodeNewGeometry")
    coord = nt.nodes.new("ShaderNodeVectorMath")
    coord.operation = "SCALE"
    coord.inputs["Scale"].default_value = 0.22
    nt.links.new(geom.outputs["Position"], coord.inputs[0])

    # Macro organic color modulation on grass/meadow so fields break up naturally
    macro_noise = nt.nodes.new("ShaderNodeTexNoise")
    macro_noise.inputs["Scale"].default_value = 0.055
    macro_noise.inputs["Detail"].default_value = 3.0
    nt.links.new(geom.outputs["Position"], macro_noise.inputs["Vector"])
    macro_map = nt.nodes.new("ShaderNodeMapRange")
    macro_map.inputs["From Min"].default_value = 0.25
    macro_map.inputs["From Max"].default_value = 0.75
    macro_map.inputs["To Min"].default_value = 0.84
    macro_map.inputs["To Max"].default_value = 1.16
    nt.links.new(macro_noise.outputs["Fac"], macro_map.inputs["Value"])

    # Vertex splat weights attribute (R=DirtRoad, G=Cobble, B=ScorchedAsh, A=CliffRock; residual=Grass)
    attr = nt.nodes.new("ShaderNodeAttribute")
    attr.attribute_name = "SplatWeights"
    sep_w = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(attr.outputs["Color"], sep_w.inputs["Color"])

    # Steep-slope cliff granite mask from world normal Z
    sep_n = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(geom.outputs["Normal"], sep_n.inputs["Vector"])
    slope_rng = nt.nodes.new("ShaderNodeMapRange")
    slope_rng.clamp = True
    slope_rng.inputs["From Min"].default_value = 0.62
    slope_rng.inputs["From Max"].default_value = 0.86
    slope_rng.inputs["To Min"].default_value = 1.0
    slope_rng.inputs["To Max"].default_value = 0.0
    nt.links.new(sep_n.outputs["Z"], slope_rng.inputs["Value"])

    cliff_max = nt.nodes.new("ShaderNodeMath")
    cliff_max.operation = "MAXIMUM"
    nt.links.new(attr.outputs["Alpha"], cliff_max.inputs[0])
    nt.links.new(slope_rng.outputs["Result"], cliff_max.inputs[1])

    def sample_layer(prefix: str):
        bc = _load_tex_node(nt, f"{prefix}_BC.png", False)
        orm = _load_tex_node(nt, f"{prefix}_ORM.png", True)
        nrm = _load_tex_node(nt, f"{prefix}_N.png", True)
        for tex in (bc, orm, nrm):
            nt.links.new(coord.outputs["Vector"], tex.inputs["Vector"])
        sep_orm = nt.nodes.new("ShaderNodeSeparateColor")
        nt.links.new(orm.outputs["Color"], sep_orm.inputs["Color"])
        nmap = nt.nodes.new("ShaderNodeNormalMap")
        nt.links.new(nrm.outputs["Color"], nmap.inputs["Color"])
        return bc.outputs["Color"], sep_orm.outputs["Green"], nmap.outputs["Normal"]

    grass_bc, grass_r, grass_n = sample_layer("T_Seles_Grass")
    dirt_bc, dirt_r, dirt_n = sample_layer("T_Seles_DirtRoad")
    cob_bc, cob_r, cob_n = sample_layer("T_Seles_Cobble")
    ash_bc, ash_r, ash_n = sample_layer("T_Seles_ScorchedAsh")
    cliff_bc, cliff_r, cliff_n = sample_layer("T_Seles_CliffRock")

    # Apply subtle macro meadow variation to Grass base color
    grass_var = nt.nodes.new("ShaderNodeVectorMath")
    grass_var.operation = "SCALE"
    nt.links.new(grass_bc, grass_var.inputs[0])
    nt.links.new(macro_map.outputs["Result"], grass_var.inputs["Scale"])

    col = grass_var.outputs["Vector"]
    rgh = grass_r
    nrm = grass_n
    for w_sock, l_col, l_rgh, l_nrm in (
        (sep_w.outputs["Red"], dirt_bc, dirt_r, dirt_n),
        (sep_w.outputs["Green"], cob_bc, cob_r, cob_n),
        (sep_w.outputs["Blue"], ash_bc, ash_r, ash_n),
        (cliff_max.outputs["Value"], cliff_bc, cliff_r, cliff_n),
    ):
        col = _mix_rgba(nt, w_sock, col, l_col)
        rgh = _mix_float(nt, w_sock, rgh, l_rgh)
        nrm = _mix_vec(nt, w_sock, nrm, l_nrm)

    nt.links.new(col, bsdf.inputs["Base Color"])
    nt.links.new(rgh, bsdf.inputs["Roughness"])
    nt.links.new(nrm, bsdf.inputs["Normal"])
    return mat


def build_vista_ring_material() -> bpy.types.Material:
    """Alpine forest -> highland granite -> sunlit snowcap shader driven by VistaWeights COLOR_0."""
    mat = bpy.data.materials.new("PBR_M_Seles_VistaMountains")
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes["Principled BSDF"]

    geom = nt.nodes.new("ShaderNodeNewGeometry")
    coord = nt.nodes.new("ShaderNodeVectorMath")
    coord.operation = "SCALE"
    coord.inputs["Scale"].default_value = 0.055
    nt.links.new(geom.outputs["Position"], coord.inputs[0])

    grass_bc = _load_tex_node(nt, "T_Seles_Grass_BC.png", False)
    cliff_bc = _load_tex_node(nt, "T_Seles_CliffRock_BC.png", False)
    nt.links.new(coord.outputs["Vector"], grass_bc.inputs["Vector"])
    nt.links.new(coord.outputs["Vector"], cliff_bc.inputs["Vector"])

    forest_tint = nt.nodes.new("ShaderNodeVectorMath")
    forest_tint.operation = "MULTIPLY"
    forest_tint.inputs[1].default_value = (0.48, 0.56, 0.44)
    nt.links.new(grass_bc.outputs["Color"], forest_tint.inputs[0])

    attr = nt.nodes.new("ShaderNodeAttribute")
    attr.attribute_name = "SplatWeights"
    sep_w = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(attr.outputs["Color"], sep_w.inputs["Color"])

    snow_rgb = nt.nodes.new("ShaderNodeRGB")
    snow_rgb.outputs["Color"].default_value = (0.86, 0.90, 0.95, 1.0)

    col = _mix_rgba(nt, sep_w.outputs["Green"], forest_tint.outputs["Vector"], cliff_bc.outputs["Color"])
    col = _mix_rgba(nt, sep_w.outputs["Blue"], col, snow_rgb.outputs["Color"])
    nt.links.new(col, bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 0.86
    return mat


def build_vfx_preview_material(mat_name: str, kind: str) -> bpy.types.Material:
    mat = bpy.data.materials.new(f"PBR_{mat_name}")
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes["Principled BSDF"]

    vfx_tex = _load_tex_node(nt, "T_Seles_VfxNoise.png", True)
    sep_rgb = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(vfx_tex.outputs["Color"], sep_rgb.inputs["Color"])

    tc = nt.nodes.new("ShaderNodeTexCoord")
    sep_uv = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(tc.outputs["UV"], sep_uv.inputs["Vector"])

    # In Blender UV space, bottom is V=0 or V=1 depending on glTF; sin(pi * v) fades both ends cleanly!
    mul_pi = nt.nodes.new("ShaderNodeMath")
    mul_pi.operation = "MULTIPLY"
    mul_pi.inputs[1].default_value = math.pi
    nt.links.new(sep_uv.outputs["Y"], mul_pi.inputs[0])
    sin_v = nt.nodes.new("ShaderNodeMath")
    sin_v.operation = "SINE"
    nt.links.new(mul_pi.outputs["Value"], sin_v.inputs[0])
    clamp_v = nt.nodes.new("ShaderNodeClamp")
    nt.links.new(sin_v.outputs["Value"], clamp_v.inputs["Value"])

    if kind == "__VFX_SMOKE__":
        bsdf.inputs["Base Color"].default_value = (0.34, 0.30, 0.27, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.92
        lw = nt.nodes.new("ShaderNodeLayerWeight")
        lw.inputs["Blend"].default_value = 0.35
        inv_f = nt.nodes.new("ShaderNodeMath")
        inv_f.operation = "SUBTRACT"
        inv_f.inputs[0].default_value = 1.0
        nt.links.new(lw.outputs["Facing"], inv_f.inputs[1])

        mul_a = nt.nodes.new("ShaderNodeMath")
        mul_a.operation = "MULTIPLY"
        nt.links.new(sep_rgb.outputs["Red"], mul_a.inputs[0])
        nt.links.new(clamp_v.outputs["Result"], mul_a.inputs[1])
        mul_edge = nt.nodes.new("ShaderNodeMath")
        mul_edge.operation = "MULTIPLY"
        nt.links.new(mul_a.outputs["Value"], mul_edge.inputs[0])
        nt.links.new(inv_f.outputs["Value"], mul_edge.inputs[1])
        scale_a = nt.nodes.new("ShaderNodeMath")
        scale_a.operation = "MULTIPLY"
        scale_a.inputs[1].default_value = 0.55
        nt.links.new(mul_edge.outputs["Value"], scale_a.inputs[0])
        nt.links.new(scale_a.outputs["Value"], bsdf.inputs["Alpha"])
    elif kind == "__VFX_FIRE__":
        bsdf.inputs["Base Color"].default_value = (0.0, 0.0, 0.0, 1.0)
        bsdf.inputs["Emission Color"].default_value = (1.0, 0.42, 0.05, 1.0)
        mul_a = nt.nodes.new("ShaderNodeMath")
        mul_a.operation = "MULTIPLY"
        nt.links.new(sep_rgb.outputs["Green"], mul_a.inputs[0])
        nt.links.new(clamp_v.outputs["Result"], mul_a.inputs[1])
        mul_em = nt.nodes.new("ShaderNodeMath")
        mul_em.operation = "MULTIPLY"
        mul_em.inputs[1].default_value = 7.5
        nt.links.new(mul_a.outputs["Value"], mul_em.inputs[0])
        nt.links.new(mul_em.outputs["Value"], bsdf.inputs["Emission Strength"])
        nt.links.new(mul_a.outputs["Value"], bsdf.inputs["Alpha"])
    elif kind == "__VFX_EMBERS__":
        bsdf.inputs["Base Color"].default_value = (0.0, 0.0, 0.0, 1.0)
        bsdf.inputs["Emission Color"].default_value = (1.0, 0.52, 0.08, 1.0)
        mul_em = nt.nodes.new("ShaderNodeMath")
        mul_em.operation = "MULTIPLY"
        mul_em.inputs[1].default_value = 9.0
        nt.links.new(sep_rgb.outputs["Blue"], mul_em.inputs[0])
        nt.links.new(mul_em.outputs["Value"], bsdf.inputs["Emission Strength"])
        nt.links.new(sep_rgb.outputs["Blue"], bsdf.inputs["Alpha"])
    elif kind == "__VFX_WATERFALL__":
        bsdf.inputs["Base Color"].default_value = (0.64, 0.86, 0.94, 1.0)
        bsdf.inputs["Emission Color"].default_value = (0.76, 0.92, 0.98, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.24
        add_n = nt.nodes.new("ShaderNodeMath")
        add_n.operation = "MAXIMUM"
        nt.links.new(sep_rgb.outputs["Red"], add_n.inputs[0])
        nt.links.new(sep_rgb.outputs["Green"], add_n.inputs[1])
        mul_em = nt.nodes.new("ShaderNodeMath")
        mul_em.operation = "MULTIPLY"
        mul_em.inputs[1].default_value = 0.45
        nt.links.new(add_n.outputs["Value"], mul_em.inputs[0])
        nt.links.new(mul_em.outputs["Value"], bsdf.inputs["Emission Strength"])
        mul_a = nt.nodes.new("ShaderNodeMath")
        mul_a.operation = "MULTIPLY"
        nt.links.new(add_n.outputs["Value"], mul_a.inputs[0])
        nt.links.new(clamp_v.outputs["Result"], mul_a.inputs[1])
        bias_a = nt.nodes.new("ShaderNodeMapRange")
        bias_a.clamp = True
        bias_a.inputs["From Min"].default_value = 0.15
        bias_a.inputs["From Max"].default_value = 0.85
        bias_a.inputs["To Min"].default_value = 0.18
        bias_a.inputs["To Max"].default_value = 0.82
        nt.links.new(mul_a.outputs["Value"], bias_a.inputs["Value"])
        nt.links.new(bias_a.outputs["Result"], bsdf.inputs["Alpha"])
    else:
        # __VFX_STARDUST__: radial UV falloff from (0.5, 0.5) so sparkle fades softly
        bsdf.inputs["Base Color"].default_value = (1.0, 0.94, 0.68, 1.0)
        bsdf.inputs["Emission Color"].default_value = (1.0, 0.94, 0.68, 1.0)
        sub_uv = nt.nodes.new("ShaderNodeVectorMath")
        sub_uv.operation = "SUBTRACT"
        sub_uv.inputs[1].default_value = (0.5, 0.5, 0.0)
        nt.links.new(tc.outputs["UV"], sub_uv.inputs[0])
        len_uv = nt.nodes.new("ShaderNodeVectorMath")
        len_uv.operation = "LENGTH"
        nt.links.new(sub_uv.outputs["Vector"], len_uv.inputs[0])
        rad_rng = nt.nodes.new("ShaderNodeMapRange")
        rad_rng.clamp = True
        rad_rng.inputs["From Min"].default_value = 0.0
        rad_rng.inputs["From Max"].default_value = 0.42
        rad_rng.inputs["To Min"].default_value = 1.0
        rad_rng.inputs["To Max"].default_value = 0.0
        nt.links.new(len_uv.outputs["Value"], rad_rng.inputs["Value"])
        pow_uv = nt.nodes.new("ShaderNodeMath")
        pow_uv.operation = "POWER"
        pow_uv.inputs[1].default_value = 2.6
        nt.links.new(rad_rng.outputs["Result"], pow_uv.inputs[0])
        mul_em = nt.nodes.new("ShaderNodeMath")
        mul_em.operation = "MULTIPLY"
        mul_em.inputs[1].default_value = 12.0
        nt.links.new(pow_uv.outputs["Value"], mul_em.inputs[0])
        nt.links.new(mul_em.outputs["Value"], bsdf.inputs["Emission Strength"])
        nt.links.new(pow_uv.outputs["Value"], bsdf.inputs["Alpha"])

    return mat


def build_material(mat_name: str) -> bpy.types.Material:
    if mat_name in BUILT_MATERIALS:
        return BUILT_MATERIALS[mat_name]

    prefix = MATERIAL_TEX_MAP.get(mat_name)
    if prefix == "__TERRAIN_MASTER__":
        mat = build_terrain_master_material()
        BUILT_MATERIALS[mat_name] = mat
        return mat

    if prefix == "__VISTA_RING__":
        mat = build_vista_ring_material()
        BUILT_MATERIALS[mat_name] = mat
        return mat

    if prefix and prefix.startswith("__VFX_"):
        mat = build_vfx_preview_material(mat_name, prefix)
        BUILT_MATERIALS[mat_name] = mat
        return mat

    mat = bpy.data.materials.new(f"PBR_{mat_name}")
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes["Principled BSDF"]

    if mat_name == "M_Seles_Water" or prefix is None:
        bsdf.inputs["Base Color"].default_value = (0.06, 0.22, 0.27, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.08
        bsdf.inputs["Alpha"].default_value = 0.78
        noise = nt.nodes.new("ShaderNodeTexNoise")
        noise.inputs["Scale"].default_value = 8.0
        noise.inputs["Detail"].default_value = 4.0
        bump = nt.nodes.new("ShaderNodeBump")
        bump.inputs["Strength"].default_value = 0.14
        nt.links.new(noise.outputs["Fac"], bump.inputs["Height"])
        nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
        BUILT_MATERIALS[mat_name] = mat
        return mat

    bc = _load_tex_node(nt, f"{prefix}_BC.png", False)
    orm = _load_tex_node(nt, f"{prefix}_ORM.png", True)
    nrm = _load_tex_node(nt, f"{prefix}_N.png", True)
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    nmap = nt.nodes.new("ShaderNodeNormalMap")

    nt.links.new(bc.outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(orm.outputs["Color"], sep.inputs["Color"])
    nt.links.new(sep.outputs["Green"], bsdf.inputs["Roughness"])
    nt.links.new(sep.outputs["Blue"], bsdf.inputs["Metallic"])
    nt.links.new(nrm.outputs["Color"], nmap.inputs["Color"])
    nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])

    if mat_name == "M_Seles_CottageBurned":
        _add_channel_gated_emissive(nt, bsdf, bc.outputs["Color"], "Red", "Blue", 0.58, 0.78, 5.5)
    elif mat_name == "M_Seles_SavePoint":
        _add_channel_gated_emissive(
            nt, bsdf, bc.outputs["Color"], "Blue", "Red", 0.18, 0.42, 6.0, (0.18, 0.78, 1.0, 1.0)
        )
    elif mat_name == "M_Seles_Lantern":
        _add_channel_gated_emissive(
            nt, bsdf, bc.outputs["Color"], "Red", "Blue", 0.42, 0.68, 6.5, (1.0, 0.72, 0.28, 1.0)
        )
    elif mat_name == "M_Seles_CharredWood":
        _add_channel_gated_emissive(nt, bsdf, bc.outputs["Color"], "Red", "Blue", 0.55, 0.78, 2.8)

    BUILT_MATERIALS[mat_name] = mat
    return mat


def load_glb_mesh_template(mesh_name: str) -> bpy.types.Mesh:
    path = os.path.join(MESH_DIR, f"{mesh_name}.glb")
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=path)
    added = [o for o in bpy.data.objects if o not in before]
    meshes = [o for o in added if o.type == "MESH"]
    obj = meshes[0]
    mesh = obj.data
    mesh.name = f"Template_{mesh_name}"
    if mesh.color_attributes:
        mesh.color_attributes[0].name = "SplatWeights"
    for idx, slot in enumerate(list(mesh.materials)):
        clean_name = slot.name.split(".")[0] if slot else ""
        if clean_name in MATERIAL_TEX_MAP:
            mesh.materials[idx] = build_material(clean_name)
    for o in added:
        bpy.data.objects.remove(o, do_unlink=True)
    return mesh


def place_instance(
    mesh: bpy.types.Mesh,
    name: str,
    x_ue_m: float,
    y_ue_m: float,
    z_ue_m: float | None = None,
    yaw_ue_deg: float = 0.0,
    scale: tuple[float, float, float] = (1.0, 1.0, 1.0),
    z_offset_m: float = 0.0,
    col: bpy.types.Collection | None = None,
) -> bpy.types.Object:
    z = (sample_terrain_height_m(x_ue_m, y_ue_m) if z_ue_m is None else z_ue_m) + z_offset_m
    obj = bpy.data.objects.new(name, mesh)
    obj.location = ue_to_bl(x_ue_m, y_ue_m, z)
    obj.rotation_euler = (0.0, 0.0, -math.radians(yaw_ue_deg))
    obj.scale = scale
    target_col = col or bpy.context.scene.collection
    target_col.objects.link(obj)
    return obj


def place_segment_chain(
    mesh: bpy.types.Mesh,
    prefix: str,
    lines: tuple[tuple[tuple[float, float], tuple[float, float]], ...],
    spacing_m: float,
) -> None:
    """Places evenly spaced chain segments (walls, palisades, fences) along UE-meter polylines."""
    idx = 0
    for (ax, ay), (bx, by) in lines:
        dist = math.hypot(bx - ax, by - ay)
        segs = max(1, round(dist / spacing_m))
        yaw = math.degrees(math.atan2(by - ay, bx - ax))
        for k in range(segs):
            t = (k + 0.5) / segs
            place_instance(mesh, f"{prefix}_{idx}", ax + (bx - ax) * t, ay + (by - ay) * t, yaw_ue_deg=yaw)
            idx += 1


def _add_point_light(
    col: bpy.types.Collection,
    name: str,
    x_ue_m: float,
    y_ue_m: float,
    z_ue_m: float,
    energy: float,
    color: tuple[float, float, float],
    soft_size: float = 0.45,
) -> None:
    light_data = bpy.data.lights.new(name, "POINT")
    light_data.energy = energy
    light_data.color = color
    light_data.shadow_soft_size = soft_size
    lo = bpy.data.objects.new(name, light_data)
    lo.location = ue_to_bl(x_ue_m, y_ue_m, z_ue_m)
    col.objects.link(lo)


def _look_at(cam: bpy.types.Object, eye_ue: tuple[float, float, float], target_ue: tuple[float, float, float]) -> None:
    eye_bl = mathutils.Vector(ue_to_bl(*eye_ue))
    tgt_bl = mathutils.Vector(ue_to_bl(*target_ue))
    cam.location = eye_bl
    cam.rotation_euler = (tgt_bl - eye_bl).to_track_quat("-Z", "Y").to_euler()


def _min_road_distance_m(x: float, y: float) -> float:
    best = 1e9
    for p0, p1, half_w in ROAD_SEGMENTS_UE_M:
        d, _ = _dist_point_segment_2d(x, y, p0[0], p0[1], p1[0], p1[1])
        best = min(best, d - half_w)
    return best


def build_scene() -> None:
    BUILT_MATERIALS.clear()
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    col = scene.collection

    template_names = (
        "SM_Seles_Terrain",
        "SM_Seles_VistaRing",
        "SM_Seles_CreekWater",
        "SM_Seles_Waterfall",
        "SM_Seles_ManorHouse",
        "SM_Seles_CottageIntact",
        "SM_Seles_CottageShingled",
        "SM_Seles_CottageBurned",
        "SM_Seles_Well",
        "SM_Seles_AncientTree",
        "SM_Seles_Footbridge",
        "SM_Seles_TimberGate",
        "SM_Seles_PineTree",
        "SM_Seles_SpruceTree",
        "SM_Seles_AutumnTree",
        "SM_Seles_CliffBoulder",
        "SM_Seles_SavePoint",
        "SM_Seles_TreasureChest",
        "SM_Seles_FenceSplitRail",
        "SM_Seles_FencePalisade",
        "SM_Seles_StoneWall",
        "SM_Seles_Gravestone",
        "SM_Seles_TrainingDummy",
        "SM_Seles_VillageClutter",
        "SM_Seles_SmokePlume",
        "SM_Seles_FireFlames",
        "SM_Seles_EmberCloud",
        "SM_Seles_StardustGlint",
        "SM_Seles_GrassTuft",
        "SM_Seles_FernBush",
        "SM_Seles_WildflowerBush",
        "SM_Seles_CreekReeds",
        "SM_Seles_SteppingStone",
        "SM_Seles_FallenLeaves",
        "SM_Seles_CharredDebris",
        "SM_Seles_ArcheryTarget",
        "SM_Seles_WeaponRack",
        "SM_Seles_LogPile",
        "SM_Seles_PorchLantern",
    )
    templates = {name: load_glb_mesh_template(name) for name in template_names}

    # Terrain, Alpine Vista Ring, Creek Water & Waterfall
    place_instance(templates["SM_Seles_Terrain"], "Terrain", 0.0, 0.0, z_ue_m=0.0)
    place_instance(templates["SM_Seles_VistaRing"], "VistaRing", 0.0, 0.0, z_ue_m=0.0)
    place_instance(templates["SM_Seles_CreekWater"], "CreekWater", 0.0, 0.0, z_ue_m=0.0)
    place_instance(templates["SM_Seles_Waterfall"], "Waterfall", 33.5, 41.5, yaw_ue_deg=-148.0, z_offset_m=-0.35)

    # Hero Landmarks (Blender -Y = UE +Y front facing; Footbridge along X)
    place_instance(templates["SM_Seles_Well"], "Well", 0.0, 0.0, yaw_ue_deg=15.0)
    place_instance(templates["SM_Seles_ManorHouse"], "ManorHouse", -5.5, -23.5, yaw_ue_deg=18.0)
    place_instance(templates["SM_Seles_CottageIntact"], "IntactCottage_1", 11.5, -6.5, yaw_ue_deg=68.0)
    place_instance(templates["SM_Seles_CottageShingled"], "ShingledCottage_1", 23.0, 20.5, yaw_ue_deg=122.0)
    place_instance(templates["SM_Seles_CottageShingled"], "ShingledCottage_2", 11.5, 27.5, yaw_ue_deg=168.0)

    burned_specs = (
        ("BurnedCottage_1", -15.5, -4.5, -65.0),
        ("BurnedCottage_2", 12.5, 9.5, 128.0),
        ("BurnedCottage_3", -3.5, 17.5, -148.0),
    )
    for idx, (label, bx, by, byaw) in enumerate(burned_specs):
        place_instance(templates["SM_Seles_CottageBurned"], label, bx, by, yaw_ue_deg=byaw)
        gz = sample_terrain_height_m(bx, by)
        _add_point_light(col, f"FireLight_{label}", bx, by, gz + 1.50, 290.0, (1.0, 0.36, 0.06), 0.55)
        place_instance(templates["SM_Seles_FireFlames"], f"FireFlames_{label}", bx, by, z_ue_m=gz + 0.90, yaw_ue_deg=idx * 55.0)
        place_instance(templates["SM_Seles_SmokePlume"], f"SmokePlume_{label}", bx, by, z_ue_m=gz + 2.40, yaw_ue_deg=idx * 70.0)
        place_instance(templates["SM_Seles_EmberCloud"], f"EmberCloud_{label}", bx, by, z_ue_m=gz + 2.10, yaw_ue_deg=idx * 90.0)

    place_instance(templates["SM_Seles_AncientTree"], "AncientTree", 28.5, -29.5, yaw_ue_deg=25.0)
    place_instance(templates["SM_Seles_Footbridge"], "Footbridge", -17.5, 21.0, z_ue_m=-0.04, yaw_ue_deg=-45.0)
    place_instance(templates["SM_Seles_TimberGate"], "SE_Gate", -23.5, 27.0, yaw_ue_deg=-135.0)
    place_instance(templates["SM_Seles_TimberGate"], "North_Gate", 38.5, 4.5, yaw_ue_deg=-74.0)

    # Iconic Legend of Dragoon Seles Landmarks
    place_instance(templates["SM_Seles_SavePoint"], "SavePoint", -10.5, 13.5, yaw_ue_deg=-135.0)
    _add_point_light(
        col,
        "SavePointLight",
        -10.5,
        13.5,
        sample_terrain_height_m(-10.5, 13.5) + 1.65,
        140.0,
        (0.22, 0.72, 1.0),
        0.35,
    )
    place_instance(templates["SM_Seles_TreasureChest"], "TreasureChest", -10.8, -7.8, yaw_ue_deg=30.0)
    place_instance(templates["SM_Seles_StardustGlint"], "StardustGlint", 24.1, -24.2, z_offset_m=0.42, yaw_ue_deg=20.0)

    # Modular Graveyard: 12 Headstones + Low Stone Walls
    for row in range(2):
        for col_i in range(6):
            gx = 17.2 + row * 4.8
            gy = -29.5 + col_i * 2.0 + (0.4 if col_i >= 3 else -0.4)
            place_instance(templates["SM_Seles_Gravestone"], f"Gravestone_{row}_{col_i}", gx, gy, yaw_ue_deg=-90.0)

    stone_wall_lines = (
        ((14.2, -32.8), (30.5, -32.8)),
        ((30.5, -32.8), (30.5, -17.2)),
        ((14.2, -17.2), (30.5, -17.2)),
        ((14.2, -32.8), (14.2, -23.4)),
        ((14.2, -19.2), (14.2, -17.2)),
    )
    place_segment_chain(templates["SM_Seles_StoneWall"], "StoneWall", stone_wall_lines, 3.0)

    palisade_lines = (
        ((-25.4, 25.1), (-31.2, 19.3)),
        ((-21.6, 28.9), (-15.8, 34.7)),
        ((23.5, -7.8), (36.0, -7.8)),
        ((36.0, -7.8), (37.8, 1.5)),
        ((23.5, 5.8), (35.5, 6.2)),
        ((23.5, -7.8), (23.5, -2.5)),
        ((23.5, 3.0), (23.5, 5.8)),
    )
    place_segment_chain(templates["SM_Seles_FencePalisade"], "Palisade", palisade_lines, 3.15)

    split_lines = (
        ((-12.0, -28.0), (-12.0, -17.0)),
        ((-12.0, -28.0), (1.0, -28.0)),
        ((-23.0, -12.0), (-23.0, 2.0)),
        ((-23.0, 2.0), (-19.0, 12.0)),
        ((-27.5, 34.5), (-34.5, 42.5)),
        ((-31.5, 30.5), (-38.5, 38.5)),
    )
    place_segment_chain(templates["SM_Seles_FenceSplitRail"], "SplitRail", split_lines, 3.15)

    # North Training Yard Kit + Village Clutter
    for i, (tx, ty, tyaw) in enumerate(((29.5, -4.5, 160.0), (32.5, -2.5, 175.0), (31.0, 1.5, -165.0))):
        place_instance(templates["SM_Seles_TrainingDummy"], f"TrainingDummy_{i}", tx, ty, yaw_ue_deg=tyaw)
    for i, (ax, ay, ayaw) in enumerate(((34.5, -3.5, 90.0), (35.0, -0.8, 95.0))):
        place_instance(templates["SM_Seles_ArcheryTarget"], f"ArcheryTarget_{i}", ax, ay, yaw_ue_deg=ayaw)
    place_instance(templates["SM_Seles_WeaponRack"], "WeaponRack", 33.5, -5.2, yaw_ue_deg=180.0)
    place_instance(templates["SM_Seles_LogPile"], "LogPile", 34.2, 1.8, yaw_ue_deg=80.0)

    for i, (cx, cy, cyaw) in enumerate(((-12.5, -14.5, 35.0), (-9.0, 5.5, -55.0), (6.5, -7.5, 110.0), (17.5, 15.0, -125.0))):
        place_instance(templates["SM_Seles_VillageClutter"], f"Clutter_{i}", cx, cy, yaw_ue_deg=cyaw)

    # Porch Lanterns bolted flush to real posts (Manor porch post, Central well post, SE gate inner post)
    lantern_specs = (
        (-5.37, -19.86, 1.85, 18.0),
        (0.08, 1.08, 1.65, 105.0),
        (-22.42, 28.08, 2.25, -225.0),
    )
    for i, (lx, ly, lz_off, lyaw) in enumerate(lantern_specs):
        place_instance(templates["SM_Seles_PorchLantern"], f"PorchLantern_{i}", lx, ly, z_offset_m=lz_off, yaw_ue_deg=lyaw)
        _add_point_light(
            col,
            f"LanternLight_{i}",
            lx,
            ly,
            sample_terrain_height_m(lx, ly) + lz_off + 0.25,
            85.0,
            (1.0, 0.68, 0.30),
            0.25,
        )

    # Stratified Granite Cliff Outcrops & Creek Boulders (~45 instances)
    cliff_boulder_specs = (
        # NW Graveyard cliff backdrop & flanking steps
        (36.0, -34.0, 1.35, 15.0, -0.45), (38.5, -28.0, 1.45, 72.0, -0.45), (37.5, -20.0, 1.25, 130.0, -0.40),
        (26.0, -37.5, 1.30, 40.0, -0.40), (18.0, -37.0, 1.15, 195.0, -0.35), (10.5, -35.5, 1.25, 260.0, -0.35),
        (32.5, -14.5, 1.05, 88.0, -0.30), (10.5, -22.8, 0.65, 25.0, -0.20), (9.8, -16.2, 0.68, 145.0, -0.20),
        (5.2, -21.0, 0.60, 210.0, -0.18), (6.0, -15.5, 0.58, 305.0, -0.18),
        # West & North cliff rim
        (-10.0, -38.5, 1.40, 55.0, -0.45), (-24.0, -38.0, 1.35, 115.0, -0.45), (-35.0, -34.0, 1.40, 230.0, -0.45),
        (-40.0, -14.0, 1.45, 18.0, -0.45), (-40.5, 2.0, 1.35, 145.0, -0.45), (-41.5, 16.0, 1.40, 285.0, -0.45),
        (43.0, -14.0, 1.35, 95.0, -0.45), (44.0, 16.0, 1.40, 210.0, -0.45), (36.0, 32.0, 1.30, 320.0, -0.40),
        (22.0, 39.5, 1.35, 42.0, -0.40), (8.0, 38.5, 1.30, 175.0, -0.40), (-6.0, 37.5, 1.35, 255.0, -0.40),
        # Rocky mountain creek banks & channel outcrops (clear of footbridge at (-17.5, +21.0))
        (28.0, 38.5, 0.80, 35.0, -0.25), (20.5, 33.2, 0.72, 120.0, -0.25), (16.0, 38.8, 0.85, 210.0, -0.28),
        (8.5, 34.0, 0.68, 75.0, -0.22), (4.5, 29.8, 0.74, 160.0, -0.25), (-1.5, 22.8, 0.62, 240.0, -0.20),
        (-5.5, 26.8, 0.78, 12.0, -0.25), (-10.5, 20.5, 0.65, 98.0, -0.20), (-12.5, 24.8, 0.70, 188.0, -0.22),
        (-22.5, 18.0, 0.72, 275.0, -0.25), (-25.0, 13.5, 0.76, 48.0, -0.25), (-28.5, 15.2, 0.65, 140.0, -0.22),
        (-33.5, 9.0, 0.82, 225.0, -0.28), (-37.0, 6.5, 0.75, 315.0, -0.25), (-40.5, 1.5, 0.85, 82.0, -0.28),
        # Village ridge accents
        (-21.0, -16.5, 0.75, 65.0, -0.22), (-15.0, -27.5, 0.80, 155.0, -0.25), (16.5, 29.0, 0.72, 245.0, -0.22),
        (27.0, 26.5, 0.78, 10.0, -0.25), (30.5, 14.0, 0.70, 118.0, -0.22), (-33.0, 26.0, 0.68, 200.0, -0.22),
        (-26.0, 37.5, 0.75, 290.0, -0.24),
    )
    for idx, (rx, ry, rscale, ryaw, z_off) in enumerate(cliff_boulder_specs):
        place_instance(
            templates["SM_Seles_CliffBoulder"],
            f"CliffBoulder_{idx}",
            rx,
            ry,
            yaw_ue_deg=ryaw,
            scale=(rscale, rscale, rscale),
            z_offset_m=z_off,
        )

    # Charred Debris clusters around the 3 burned cottage perimeters (~36 instances)
    rng = random.Random(20261213)
    debris_idx = 0
    for _, bx, by, _ in burned_specs:
        for k in range(12):
            ang = (2.0 * math.pi * k / 12.0) + rng.uniform(-0.18, 0.18)
            rad = rng.uniform(3.4, 5.2)
            dx = bx + rad * math.cos(ang)
            dy = by + rad * math.sin(ang)
            dsc = rng.uniform(0.65, 1.05)
            place_instance(
                templates["SM_Seles_CharredDebris"],
                f"CharredDebris_{debris_idx}",
                dx,
                dy,
                yaw_ue_deg=rng.uniform(0.0, 360.0),
                scale=(dsc, dsc, dsc),
                z_offset_m=-0.04,
            )
            debris_idx += 1

    # Deterministic Grass Tufts (~260) & Woodland Ferns (~95) avoiding cobble plaza, bridge, roads & burn ash
    grass_count = 0
    fern_count = 0
    attempts = 0
    while (grass_count < 260 or fern_count < 95) and attempts < 5000:
        attempts += 1
        gx = rng.uniform(-36.0, 39.0)
        gy = rng.uniform(-35.0, 38.0)
        if math.hypot(gx, gy) < 12.4:
            continue
        if math.hypot(gx + 17.5, gy - 21.0) < 4.5:
            continue
        if any(math.hypot(gx - bx, gy - by) < 5.2 for _, bx, by, _ in burned_specs):
            continue
        if math.hypot(gx - (-5.5), gy - (-23.5)) < 4.8:
            continue
        if any(math.hypot(gx - cx, gy - cy) < 3.6 for cx, cy in ((11.5, -6.5), (23.0, 20.5), (11.5, 27.5))):
            continue
        if _min_road_distance_m(gx, gy) < 0.25:
            continue
        # Exclude graveyard stone stair treads & cheek curbs
        d_stair, _ = _dist_point_segment_2d(gx, gy, 7.0, -18.5, 13.5, -21.0)
        if d_stair < 2.6:
            continue
        # Exclude north training dirt ellipse
        if math.hypot((gx - 30.0) / 7.8, (gy + 1.5) / 6.8) < 1.0:
            continue
        _, _, b_ash, a_cliff = compute_terrain_splat_weights(gx, gy)
        if b_ash > 0.25:
            continue
        d_creek = _dist_polyline_2d(gx, gy, CREEK_POINTS_UE_M)
        if d_creek < 1.5:
            continue

        # Prefer ferns near creek banks, graveyard rim, & steep rock ledges
        prefer_fern = (1.6 <= d_creek <= 4.8) or (a_cliff > 0.35) or (gx > 14.0 and gy < -15.0)
        if fern_count < 95 and (prefer_fern or grass_count >= 260):
            fsc = rng.uniform(0.75, 1.25)
            place_instance(
                templates["SM_Seles_FernBush"],
                f"FernBush_{fern_count}",
                gx,
                gy,
                yaw_ue_deg=rng.uniform(0.0, 360.0),
                scale=(fsc, fsc, fsc),
                z_offset_m=-0.03,
            )
            fern_count += 1
        elif grass_count < 260:
            gsc = rng.uniform(0.85, 1.35)
            place_instance(
                templates["SM_Seles_GrassTuft"],
                f"GrassTuft_{grass_count}",
                gx,
                gy,
                yaw_ue_deg=rng.uniform(0.0, 360.0),
                scale=(gsc, gsc, gsc * rng.uniform(0.85, 1.15)),
                z_offset_m=-0.03,
            )
            grass_count += 1

    # Perimeter Mountain Pines, Alpine Spruce & Golden-Amber Autumn Trees (Hyper3D Rodin 2K PBR)
    pine_coords = (
        (-38, -32, 1.10), (-34, -20, 1.00), (-36, -6, 1.15), (-34, 8, 1.00), (-38, 22, 1.10),
        (-28, -36, 1.05), (-16, -38, 1.20), (-2, -37, 1.05), (10, -37, 1.15), (36, -36, 1.10),
        (38, -22, 1.00), (40, -10, 1.15), (42, 14, 1.10), (36, 26, 1.05), (32, 34, 1.10),
        (18, 36, 1.00), (4, 34, 1.15), (-10, 33, 1.05), (-22, 37, 1.00), (-38, 46, 1.10),
        (45, -2, 1.15), (46, 10, 1.05), (26, 32, 1.00), (-26, -24, 0.95), (2, 38, 1.00),
    )
    for idx, (px, py, ps) in enumerate(pine_coords):
        place_instance(templates["SM_Seles_PineTree"], f"Pine_{idx}", px, py, yaw_ue_deg=(idx * 47.0) % 360.0, scale=(ps, ps, ps))

    spruce_coords = (
        (-42, -26, 1.08), (-42, -12, 1.02), (-42, 14, 1.12), (-32, -32, 0.96), (-22, -38, 1.10),
        (-8, -40, 1.04), (6, -39, 1.12), (20, -39, 1.06), (34, -39, 1.14), (42, -30, 1.08),
        (44, -18, 1.00), (44, 22, 1.12), (38, 36, 1.04), (24, 41, 1.10), (10, 41, 1.02),
        (-4, 40, 1.08), (-16, 41, 1.00), (-32, 42, 1.12), (-44, 28, 1.06), (-28, -14, 0.92),
        (22, 33, 0.94), (-14, 28, 0.90), (35, -18, 0.95), (-46, -2, 1.15), (48, 28, 1.12),
    )
    for idx, (sx, sy, ss) in enumerate(spruce_coords):
        place_instance(templates["SM_Seles_SpruceTree"], f"Spruce_{idx}", sx, sy, yaw_ue_deg=(idx * 53.0) % 360.0, scale=(ss, ss, ss))

    autumn_coords = (
        (-18, -29, 0.95), (6, -30, 0.90), (19, 31, 0.95), (-9, 25, 0.90),
        (-29, 14, 0.95), (34, -15, 0.90), (18, -11, 0.85), (-25, -10, 0.90),
    )
    for idx, (ax, ay, asc) in enumerate(autumn_coords):
        place_instance(templates["SM_Seles_AutumnTree"], f"Autumn_{idx}", ax, ay, yaw_ue_deg=(idx * 63.0) % 360.0, scale=(asc, asc, asc))

    # Storytelling Dressing: Wildflower Bushes, Creek Reeds, Stepping Stones & Fallen Leaves
    wildflower_specs = (
        (-8.8, -19.2, 0.95), (-2.2, -19.5, 0.90), (-10.5, -22.8, 1.00), (0.5, -24.5, 0.92),
        (8.8, -4.5, 0.88), (14.2, -8.5, 0.94), (20.2, 18.2, 0.92), (25.5, 22.8, 0.96),
        (8.8, 25.5, 0.90), (14.5, 29.2, 0.95), (4.8, 4.2, 0.85), (-4.8, -4.8, 0.86),
        (-12.2, 12.2, 0.92), (-14.5, 16.5, 0.90), (15.0, -25.0, 0.88), (27.5, -24.5, 0.92),
        (-19.5, 25.8, 0.90), (-26.5, 29.5, 0.95), (6.5, 16.5, 0.92), (-18.5, -12.5, 0.94),
    )
    for idx, (wx, wy, ws) in enumerate(wildflower_specs):
        place_instance(templates["SM_Seles_WildflowerBush"], f"WildflowerBush_{idx}", wx, wy, yaw_ue_deg=(idx * 67.0) % 360.0, scale=(ws, ws, ws))

    reed_count = 0
    for _ in range(900):
        if reed_count >= 65:
            break
        rx = rng.uniform(-44.0, 32.0)
        ry = rng.uniform(-6.0, 42.0)
        if math.hypot(rx + 17.5, ry - 21.0) < 4.3:
            continue
        dc = _dist_polyline_2d(rx, ry, CREEK_POINTS_UE_M)
        if 1.55 <= dc <= 3.15:
            rsc = rng.uniform(0.82, 1.18)
            place_instance(templates["SM_Seles_CreekReeds"], f"CreekReeds_{reed_count}", rx, ry, yaw_ue_deg=rng.uniform(0.0, 360.0), scale=(rsc, rsc, rsc), z_offset_m=-0.04)
            reed_count += 1

    stepping_paths = (
        ((-4.2, -13.5), (-5.2, -19.0), 5),
        ((6.8, -3.5), (10.2, -5.8), 4),
        ((-12.5, 13.0), (-15.0, 17.2), 4),
        ((-20.2, 23.8), (-22.6, 26.2), 4),
    )
    stone_idx = 0
    for (sx0, sy0), (sx1, sy1), cnt in stepping_paths:
        yaw_s = math.degrees(math.atan2(sy1 - sy0, sx1 - sx0))
        for k in range(cnt):
            t = (k + 0.5) / cnt
            place_instance(templates["SM_Seles_SteppingStone"], f"SteppingStone_{stone_idx}", sx0 + (sx1 - sx0) * t, sy0 + (sy1 - sy0) * t, yaw_ue_deg=yaw_s + (k % 2) * 18.0)
            stone_idx += 1

    for idx, (lx, ly) in enumerate(((26.5, -28.0), (30.5, -28.0), (27.8, -31.5), (21.5, -26.5), (24.0, -22.5), (-18.0, -29.0), (6.0, -30.0), (19.0, 31.0), (-9.0, 25.0), (-25.0, -10.0))):
        place_instance(templates["SM_Seles_FallenLeaves"], f"FallenLeaves_{idx}", lx, ly, yaw_ue_deg=(idx * 41.0) % 360.0)

    # Warm Golden Late-Afternoon Lighting matching Seles_Overview_Concept.jpg
    scene.render.engine = "BLENDER_EEVEE_NEXT"
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"

    world = bpy.data.worlds.new("SelesAfternoonWorld")
    world.use_nodes = True
    wnt = world.node_tree
    bg = wnt.nodes["Background"]
    bg.inputs["Color"].default_value = (0.56, 0.68, 0.84, 1.0)
    bg.inputs["Strength"].default_value = 0.95
    scene.world = world

    sun = bpy.data.lights.new("AfternoonSun", "SUN")
    sun.energy = 5.2
    sun.color = (1.0, 0.85, 0.64)
    sun.angle = math.radians(2.2)
    sun_obj = bpy.data.objects.new("AfternoonSun", sun)
    sun_obj.rotation_euler = (math.radians(55.0), 0.0, math.radians(-136.0))
    col.objects.link(sun_obj)

    fill = bpy.data.lights.new("SkyFill", "SUN")
    fill.energy = 1.25
    fill.color = (0.68, 0.80, 0.98)
    fill_obj = bpy.data.objects.new("SkyFill", fill)
    fill_obj.rotation_euler = (math.radians(40.0), 0.0, math.radians(44.0))
    col.objects.link(fill_obj)

    log(f"assembled 3D Seles village scene (grass={grass_count}, ferns={fern_count}, reeds={reed_count}, stones={stone_idx}, debris={debris_idx})")


def render_overview_sheet() -> None:
    scene = bpy.context.scene
    cam = bpy.data.objects.new("OverviewCam", bpy.data.cameras.new("OverviewCam"))
    cam.data.clip_end = 900.0
    scene.collection.objects.link(cam)
    scene.camera = cam

    views = [
        # (tag, lens_mm, eye_ue_m, target_ue_m)
        ("birdseye", 30.0, (-45.0, -4.0, 36.0), (7.0, 1.0, 1.5)),
        ("se_gate_bridge", 28.0, (-28.5, 32.0, 2.5), (-11.0, 14.5, 1.6)),
        ("central_square", 28.0, (-12.5, 11.5, 2.7), (0.0, -6.5, 2.0)),
        ("graveyard_oak", 28.0, (5.5, -17.5, 2.6), (24.0, -26.5, 4.2)),
    ]

    os.makedirs(os.path.dirname(OUT_SHEET), exist_ok=True)
    panel_imgs: list[np.ndarray] = []
    panel_paths: list[str] = []
    for tag, lens, eye, tgt in views:
        cam.data.lens = lens
        _look_at(cam, eye, tgt)
        scene.render.resolution_x, scene.render.resolution_y = 1280, 720
        p = os.path.join(HERE, "Previews", f"_tmp_{tag}.png")
        scene.render.filepath = p
        bpy.ops.render.render(write_still=True)
        panel_paths.append(p)

    for p in panel_paths:
        im = bpy.data.images.load(p)
        w, h = im.size
        px = np.empty(w * h * 4, dtype=np.float32)
        im.pixels.foreach_get(px)
        panel_imgs.append(px.reshape(h, w, 4))
        bpy.data.images.remove(im)
        os.remove(p)

    # Note: Blender image pixel rows run bottom-to-top, so row 0 is bottom, row 1 is top
    top_row = np.concatenate([panel_imgs[0], panel_imgs[1]], axis=1)
    bot_row = np.concatenate([panel_imgs[2], panel_imgs[3]], axis=1)
    sheet = np.concatenate([bot_row, top_row], axis=0)

    out = bpy.data.images.new("SelesOverviewSheet", sheet.shape[1], sheet.shape[0], alpha=True)
    out.pixels.foreach_set(sheet.ravel())
    out.filepath_raw = OUT_SHEET
    out.file_format = "PNG"
    out.save()
    bpy.data.images.remove(out)
    log(f"saved {OUT_SHEET} ({sheet.shape[1]}x{sheet.shape[0]})")


def main() -> None:
    build_scene()
    render_overview_sheet()


if __name__ == "__main__":
    main()
