"""Idempotent headless Unreal Engine 5.8 seeder for Seles Village 3D assets and L_SelesVillage."""
from __future__ import annotations

import hashlib
import os
import sys
import time
import unreal

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
if SCRIPT_DIR not in sys.path:
    sys.path.append(SCRIPT_DIR)

SELES_SOURCE_DIR = os.path.normpath(os.path.join(SCRIPT_DIR, "..", "SourceArt", "Seles"))
SELES_TEX_DIR = os.path.join(SELES_SOURCE_DIR, "Textures")
SELES_MESH_DIR = os.path.join(SELES_SOURCE_DIR, "Meshes")

SELES_DEST_TEX = "/Game/Environment/Seles/Textures"
SELES_DEST_MAT = "/Game/Environment/Seles/Materials"
SELES_DEST_MESH = "/Game/Environment/Seles/Meshes"
SELES_DEST_VFX = "/Game/Environment/Seles/VFX"
SELES_MAP_PATH = "/Game/Maps/L_SelesVillage"
NIAGARA_TEMPLATE_DIR = "/Niagara/DefaultAssets/Templates/Systems"
FOUNTAIN_TEMPLATE = f"{NIAGARA_TEMPLATE_DIR}/FountainLightweight"
STAMP_SUBDIR = "SelesSeedStamps"
MAT_RECIPE_VERSION = "seles_mat_v3"
MESH_RECIPE_VERSION = "seles_mesh_v3"
VFX_RECIPE_VERSION = "seles_vfx_v2"

WORLD_TEXTURE_PREFIXES: tuple[str, ...] = (
    "T_Seles_Grass",
    "T_Seles_DirtRoad",
    "T_Seles_Cobble",
    "T_Seles_ScorchedAsh",
    "T_Seles_CliffRock",
    "T_Seles_Wood",
    "T_Seles_Stone",
    "T_Seles_FoliagePine",
    "T_Seles_FoliageAutumn",
)

HERO_TEXTURE_PREFIXES: tuple[str, ...] = (
    "T_Seles_Manor",
    "T_Seles_CottageIntact",
    "T_Seles_CottageShingled",
    "T_Seles_CottageBurned",
    "T_Seles_Well",
    "T_Seles_AncientTree",
    "T_Seles_PineTree",
    "T_Seles_SpruceTree",
    "T_Seles_AutumnTree",
    "T_Seles_CliffBoulder",
    "T_Seles_SavePoint",
    "T_Seles_TreasureChest",
    "T_Seles_Footbridge",
    "T_Seles_TimberGate",
    "T_Seles_VillageClutter",
    "T_Seles_StoneWall",
    "T_Seles_WildflowerBush",
)

DRESSING_TEXTURE_PREFIXES: tuple[str, ...] = (
    "T_Seles_FoliageGrass",
    "T_Seles_FoliageFern",
    "T_Seles_CharredWood",
    "T_Seles_ArcheryTarget",
    "T_Seles_Lantern",
    "T_Seles_CreekReeds",
    "T_Seles_FallenLeaves",
)

ALL_TEXTURE_PREFIXES: tuple[str, ...] = (
    WORLD_TEXTURE_PREFIXES + HERO_TEXTURE_PREFIXES + DRESSING_TEXTURE_PREFIXES
)

TERRAIN_LAYER_NAMES: tuple[tuple[str, str], ...] = (
    ("Grass", "T_Seles_Grass"),
    ("DirtRoad", "T_Seles_DirtRoad"),
    ("Cobble", "T_Seles_Cobble"),
    ("ScorchedAsh", "T_Seles_ScorchedAsh"),
    ("CliffRock", "T_Seles_CliffRock"),
)

# (mesh_name, expected_material_names, build_nanite, use_complex_as_simple)
SELES_MESH_SPECS: tuple[tuple[str, tuple[str, ...], bool, bool], ...] = (
    ("SM_Seles_Terrain", ("M_Seles_TerrainMaster",), True, True),
    ("SM_Seles_VistaRing", ("M_Seles_VistaMountains",), True, False),
    ("SM_Seles_CreekWater", ("M_Seles_Water",), False, False),
    ("SM_Seles_Waterfall", ("M_Seles_Waterfall",), False, False),
    ("SM_Seles_ManorHouse", ("M_Seles_Manor",), True, True),
    ("SM_Seles_CottageIntact", ("M_Seles_CottageIntact",), True, True),
    ("SM_Seles_CottageShingled", ("M_Seles_CottageShingled",), True, True),
    ("SM_Seles_CottageBurned", ("M_Seles_CottageBurned",), True, True),
    ("SM_Seles_Well", ("M_Seles_Well",), True, True),
    ("SM_Seles_AncientTree", ("M_Seles_AncientTree",), True, True),
    ("SM_Seles_PineTree", ("M_Seles_PineTree",), True, False),
    ("SM_Seles_SpruceTree", ("M_Seles_SpruceTree",), True, False),
    ("SM_Seles_AutumnTree", ("M_Seles_AutumnTree",), True, False),
    ("SM_Seles_CliffBoulder", ("M_Seles_CliffBoulder",), True, True),
    ("SM_Seles_SavePoint", ("M_Seles_SavePoint",), True, True),
    ("SM_Seles_TreasureChest", ("M_Seles_TreasureChest",), True, True),
    ("SM_Seles_Footbridge", ("M_Seles_Footbridge",), True, True),
    ("SM_Seles_TimberGate", ("M_Seles_TimberGate",), True, False),
    ("SM_Seles_FenceSplitRail", ("M_Seles_Wood",), True, True),
    ("SM_Seles_FencePalisade", ("M_Seles_Wood",), True, True),
    ("SM_Seles_StoneWall", ("M_Seles_StoneWall",), True, True),
    ("SM_Seles_Gravestone", ("M_Seles_Stone",), True, True),
    ("SM_Seles_TrainingDummy", ("M_Seles_Wood",), True, True),
    ("SM_Seles_ArcheryTarget", ("M_Seles_ArcheryTarget",), True, True),
    ("SM_Seles_WeaponRack", ("M_Seles_Wood",), True, True),
    ("SM_Seles_LogPile", ("M_Seles_Wood",), True, True),
    ("SM_Seles_VillageClutter", ("M_Seles_VillageClutter",), True, True),
    ("SM_Seles_CharredDebris", ("M_Seles_CharredWood",), True, True),
    ("SM_Seles_PorchLantern", ("M_Seles_Lantern",), True, True),
    ("SM_Seles_SmokePlume", ("M_Seles_SmokePlume",), False, False),
    ("SM_Seles_FireFlames", ("M_Seles_FireFlame",), False, False),
    ("SM_Seles_EmberCloud", ("M_Seles_Embers",), False, False),
    ("SM_Seles_StardustGlint", ("M_Seles_Stardust",), False, False),
    ("SM_Seles_GrassTuft", ("M_Seles_FoliageGrass",), False, False),
    ("SM_Seles_FernBush", ("M_Seles_FoliageFern",), False, False),
    ("SM_Seles_WildflowerBush", ("M_Seles_WildflowerBush",), False, False),
    ("SM_Seles_CreekReeds", ("M_Seles_CreekReeds",), False, False),
    ("SM_Seles_SteppingStone", ("M_Seles_Stone",), True, False),
    ("SM_Seles_FallenLeaves", ("M_Seles_FallenLeaves",), False, False),
)

SELES_VFX_NAMES: tuple[str, ...] = (
    "NS_Seles_SmokePlume",
    "NS_Seles_Embers",
)

EMISSIVE_GATE_SPECS: dict[str, tuple[str, str, float, tuple[float, float, float], float, float | None]] = {
    # mat_name -> (pos_chan, neg_chan, power_exp, emissive_rgb, strength, pulse_period)
    "M_Seles_CottageBurned": ("R", "B", 4.0, (1.0, 0.35, 0.04), 5.0, None),
    "M_Seles_SavePoint": ("B", "R", 1.8, (0.15, 0.78, 1.0), 6.5, 2.4),
    "M_Seles_Lantern": ("R", "B", 2.0, (1.0, 0.68, 0.24), 8.0, None),
    "M_Seles_CharredWood": ("R", "B", 3.5, (1.0, 0.32, 0.04), 4.5, None),
}

GROUND_FOLIAGE_MATS: frozenset[str] = frozenset({
    "M_Seles_FoliageGrass",
    "M_Seles_FoliageFern",
    "M_Seles_WildflowerBush",
    "M_Seles_CreekReeds",
    "M_Seles_FallenLeaves",
})

CANOPY_TREE_MATS: frozenset[str] = frozenset({
    "M_Seles_PineTree",
    "M_Seles_SpruceTree",
    "M_Seles_AutumnTree",
    "M_Seles_AncientTree",
})

FOLIAGE_WIND_AMP: dict[str, float] = {
    "M_Seles_FoliageGrass": 6.5,
    "M_Seles_FoliageFern": 5.5,
    "M_Seles_WildflowerBush": 3.8,
    "M_Seles_CreekReeds": 5.5,
}


def _sbc():
    """Returns the seed_battle_content module without causing circular top-level imports."""
    main_mod = sys.modules.get("__main__")
    if main_mod is not None and getattr(main_mod, "__file__", "").endswith("seed_battle_content.py"):
        return main_mod
    import seed_battle_content
    return seed_battle_content


def _stamp_dir() -> str:
    path = os.path.join(unreal.Paths.project_intermediate_dir(), STAMP_SUBDIR)
    os.makedirs(path, exist_ok=True)
    return path


def _read_stamp(name: str) -> str | None:
    stamp_path = os.path.join(_stamp_dir(), f"{name}.sha256")
    if not os.path.isfile(stamp_path):
        return None
    with open(stamp_path, "r", encoding="utf-8") as f:
        return f.read().strip()


def _write_stamp(name: str, value: str) -> None:
    stamp_path = os.path.join(_stamp_dir(), f"{name}.sha256")
    with open(stamp_path, "w", encoding="utf-8") as f:
        f.write(value)


def _load_cached_asset(
    asset_path: str, stamp_name: str, expected_digest: str, expected_cls: type
) -> unreal.Object | None:
    sbc = _sbc()
    if _read_stamp(stamp_name) == expected_digest and sbc.ASSET_SUBSYSTEM.does_asset_exist(asset_path):
        obj = sbc.ASSET_SUBSYSTEM.load_asset(asset_path)
        if isinstance(obj, expected_cls):
            return obj
    return None


def _import_vfx_noise_texture() -> unreal.Texture2D:
    """Imports T_Seles_VfxNoise.png as linear TC_MASKS for animated water/smoke/fire/ember shaders."""
    sbc = _sbc()
    name = "T_Seles_VfxNoise"
    src = os.path.join(SELES_TEX_DIR, f"{name}.png")
    if not os.path.isfile(src):
        raise RuntimeError(f"Missing VFX noise texture {src}")
    asset_path = f"{SELES_DEST_TEX}/{name}"
    digest = f"{sbc.sha256_file(src)}:vfx_noise_v1"

    cached = _load_cached_asset(asset_path, name, digest, unreal.Texture2D)
    if cached is not None:
        return cached

    task = unreal.AssetImportTask()
    task.set_editor_property("filename", src)
    task.set_editor_property("destination_path", SELES_DEST_TEX)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    sbc.ASSET_TOOLS.import_asset_tasks([task])

    tex = sbc.ASSET_SUBSYSTEM.load_asset(asset_path)
    if not isinstance(tex, unreal.Texture2D):
        raise RuntimeError(f"Failed to import linear VFX texture {asset_path}")
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    tex.set_editor_property("srgb", False)
    if hasattr(tex, "post_edit_change"):
        tex.post_edit_change()
    sbc.save_asset_checked(tex, asset_path)
    _write_stamp(name, digest)
    return tex


def seed_seles_textures() -> tuple[dict[str, dict[str, unreal.Texture2D]], unreal.Texture2D]:
    """Imports all 33 Seles PBR texture trios (99 PNGs) plus linear T_Seles_VfxNoise.png."""
    sbc = _sbc()
    textures: dict[str, dict[str, unreal.Texture2D]] = {}
    for prefix in ALL_TEXTURE_PREFIXES:
        textures[prefix] = sbc._import_pbr_atlas_textures(
            SELES_TEX_DIR,
            SELES_DEST_TEX,
            prefix,
            STAMP_SUBDIR,
        )
    vfx_noise = _import_vfx_noise_texture()
    return textures, vfx_noise


def _texture_set_digest(prefix: str) -> str:
    sbc = _sbc()
    h = hashlib.sha256()
    h.update(MAT_RECIPE_VERSION.encode("utf-8"))
    for kind in ("BC", "N", "ORM"):
        src = os.path.join(SELES_TEX_DIR, f"{prefix}_{kind}.png")
        h.update(f"{kind}:{sbc.sha256_file(src)}".encode("utf-8"))
    return h.hexdigest()


# ---------------------------------------------------------------------------
# Material Graph Builder Helpers
# ---------------------------------------------------------------------------

def _new_material_graph(mat_name: str) -> tuple[unreal.Material, type[unreal.MaterialEditingLibrary]]:
    sbc = _sbc()
    mat = sbc.load_or_create_material(SELES_DEST_MAT, mat_name)
    mel = unreal.MaterialEditingLibrary
    mel.delete_all_material_expressions(mat)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    mat.set_editor_property("two_sided", False)
    mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)
    return mat, mel


def _connect(
    mel: type[unreal.MaterialEditingLibrary],
    from_expr: unreal.MaterialExpression,
    from_pin: str,
    to_expr: unreal.MaterialExpression,
    to_pin: str,
) -> None:
    if not mel.connect_material_expressions(from_expr, from_pin, to_expr, to_pin):
        raise RuntimeError(f"Failed connecting {from_expr.get_class().get_name()}.{from_pin} -> {to_expr.get_class().get_name()}.{to_pin}")


def _connect_prop(
    mel: type[unreal.MaterialEditingLibrary],
    from_expr: unreal.MaterialExpression,
    from_pin: str,
    prop: unreal.MaterialProperty,
) -> None:
    if not mel.connect_material_property(from_expr, from_pin, prop):
        raise RuntimeError(f"Failed connecting {from_expr.get_class().get_name()}.{from_pin} -> {prop}")


def _const(mel: type[unreal.MaterialEditingLibrary], mat: unreal.Material, val: float, x: int, y: int) -> unreal.MaterialExpressionConstant:
    n = mel.create_material_expression(mat, unreal.MaterialExpressionConstant.static_class(), x, y)
    n.set_editor_property("r", float(val))
    return n


def _const3(
    mel: type[unreal.MaterialEditingLibrary],
    mat: unreal.Material,
    rgb: tuple[float, float, float],
    x: int,
    y: int,
) -> unreal.MaterialExpressionConstant3Vector:
    n = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector.static_class(), x, y)
    n.set_editor_property("constant", unreal.LinearColor(r=rgb[0], g=rgb[1], b=rgb[2], a=1.0))
    return n


def _scalar_param(
    mel: type[unreal.MaterialEditingLibrary], mat: unreal.Material, name: str, val: float, x: int, y: int
) -> unreal.MaterialExpressionScalarParameter:
    n = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter.static_class(), x, y)
    n.set_editor_property("parameter_name", unreal.Name(name))
    n.set_editor_property("default_value", float(val))
    return n


def _vec_param(
    mel: type[unreal.MaterialEditingLibrary],
    mat: unreal.Material,
    name: str,
    rgb: tuple[float, float, float],
    x: int,
    y: int,
) -> unreal.MaterialExpressionVectorParameter:
    n = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter.static_class(), x, y)
    n.set_editor_property("parameter_name", unreal.Name(name))
    n.set_editor_property("default_value", unreal.LinearColor(r=rgb[0], g=rgb[1], b=rgb[2], a=1.0))
    return n


def _create_tex_param(
    mel: type[unreal.MaterialEditingLibrary],
    mat: unreal.Material,
    param_name: str,
    tex: unreal.Texture2D,
    sampler_type: unreal.MaterialSamplerType,
    pos_x: int,
    pos_y: int,
    world_group_sampler: bool = False,
) -> unreal.MaterialExpressionTextureSampleParameter2D:
    node = mel.create_material_expression(
        mat,
        unreal.MaterialExpressionTextureSampleParameter2D.static_class(),
        pos_x,
        pos_y,
    )
    node.set_editor_property("parameter_name", unreal.Name(param_name))
    node.set_editor_property("texture", tex)
    node.set_editor_property("sampler_type", sampler_type)
    if world_group_sampler:
        node.set_editor_property("sampler_source", unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
    return node


def _tex_sample(
    mel: type[unreal.MaterialEditingLibrary],
    mat: unreal.Material,
    tex: unreal.Texture2D,
    sampler_type: unreal.MaterialSamplerType,
    uv_expr: unreal.MaterialExpression,
    x: int,
    y: int,
) -> unreal.MaterialExpressionTextureSample:
    node = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample.static_class(), x, y)
    node.set_editor_property("texture", tex)
    node.set_editor_property("sampler_type", sampler_type)
    node.set_editor_property("sampler_source", unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
    _connect(mel, uv_expr, "", node, "UVs")
    return node


def _bin_op(
    mel: type[unreal.MaterialEditingLibrary],
    mat: unreal.Material,
    cls: type,
    a: unreal.MaterialExpression,
    a_pin: str,
    b: unreal.MaterialExpression | float,
    b_pin: str,
    x: int,
    y: int,
) -> unreal.MaterialExpression:
    n = mel.create_material_expression(mat, cls.static_class(), x, y)
    _connect(mel, a, a_pin, n, "A")
    if isinstance(b, (int, float)):
        n.set_editor_property("const_b", float(b))
    else:
        _connect(mel, b, b_pin, n, "B")
    return n


def _lerp(
    mel: type[unreal.MaterialEditingLibrary],
    mat: unreal.Material,
    a: unreal.MaterialExpression | float,
    a_pin: str,
    b: unreal.MaterialExpression | float,
    b_pin: str,
    alpha: unreal.MaterialExpression,
    alpha_pin: str,
    x: int,
    y: int,
) -> unreal.MaterialExpressionLinearInterpolate:
    n = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate.static_class(), x, y)
    if isinstance(a, (int, float)):
        n.set_editor_property("const_a", float(a))
    else:
        _connect(mel, a, a_pin, n, "A")
    if isinstance(b, (int, float)):
        n.set_editor_property("const_b", float(b))
    else:
        _connect(mel, b, b_pin, n, "B")
    _connect(mel, alpha, alpha_pin, n, "Alpha")
    return n


def _clamp01(
    mel: type[unreal.MaterialEditingLibrary],
    mat: unreal.Material,
    expr: unreal.MaterialExpression,
    pin: str,
    x: int,
    y: int,
) -> unreal.MaterialExpressionClamp:
    n = mel.create_material_expression(mat, unreal.MaterialExpressionClamp.static_class(), x, y)
    n.set_editor_property("min_default", 0.0)
    n.set_editor_property("max_default", 1.0)
    _connect(mel, expr, pin, n, "")
    return n


def _one_minus(
    mel: type[unreal.MaterialEditingLibrary],
    mat: unreal.Material,
    expr: unreal.MaterialExpression,
    pin: str,
    x: int,
    y: int,
) -> unreal.MaterialExpressionOneMinus:
    n = mel.create_material_expression(mat, unreal.MaterialExpressionOneMinus.static_class(), x, y)
    _connect(mel, expr, pin, n, "")
    return n


def _power(
    mel: type[unreal.MaterialEditingLibrary],
    mat: unreal.Material,
    expr: unreal.MaterialExpression,
    pin: str,
    exp_val: float,
    x: int,
    y: int,
) -> unreal.MaterialExpressionPower:
    n = mel.create_material_expression(mat, unreal.MaterialExpressionPower.static_class(), x, y)
    n.set_editor_property("const_exponent", float(exp_val))
    _connect(mel, expr, pin, n, "Base")
    return n


def _sine(
    mel: type[unreal.MaterialEditingLibrary],
    mat: unreal.Material,
    expr: unreal.MaterialExpression,
    pin: str,
    period: float,
    x: int,
    y: int,
) -> unreal.MaterialExpressionSine:
    n = mel.create_material_expression(mat, unreal.MaterialExpressionSine.static_class(), x, y)
    n.set_editor_property("period", float(period))
    _connect(mel, expr, pin, n, "")
    return n


def _mask(
    mel: type[unreal.MaterialEditingLibrary],
    mat: unreal.Material,
    expr: unreal.MaterialExpression,
    pin: str,
    r: bool,
    g: bool,
    b: bool,
    a: bool,
    x: int,
    y: int,
) -> unreal.MaterialExpressionComponentMask:
    n = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask.static_class(), x, y)
    n.set_editor_property("r", r)
    n.set_editor_property("g", g)
    n.set_editor_property("b", b)
    n.set_editor_property("a", a)
    _connect(mel, expr, pin, n, "")
    return n


def _append(
    mel: type[unreal.MaterialEditingLibrary],
    mat: unreal.Material,
    a: unreal.MaterialExpression,
    a_pin: str,
    b: unreal.MaterialExpression,
    b_pin: str,
    x: int,
    y: int,
) -> unreal.MaterialExpressionAppendVector:
    n = mel.create_material_expression(mat, unreal.MaterialExpressionAppendVector.static_class(), x, y)
    _connect(mel, a, a_pin, n, "A")
    _connect(mel, b, b_pin, n, "B")
    return n


def _panner(
    mel: type[unreal.MaterialEditingLibrary],
    mat: unreal.Material,
    coord: unreal.MaterialExpression,
    speed_x: float,
    speed_y: float,
    x: int,
    y: int,
) -> unreal.MaterialExpressionPanner:
    n = mel.create_material_expression(mat, unreal.MaterialExpressionPanner.static_class(), x, y)
    n.set_editor_property("speed_x", float(speed_x))
    n.set_editor_property("speed_y", float(speed_y))
    _connect(mel, coord, "", n, "Coordinate")
    return n


def _depth_fade(
    mel: type[unreal.MaterialEditingLibrary],
    mat: unreal.Material,
    fade_distance: float,
    x: int,
    y: int,
) -> unreal.MaterialExpressionDepthFade:
    n = mel.create_material_expression(mat, unreal.MaterialExpressionDepthFade.static_class(), x, y)
    n.set_editor_property("fade_distance_default", float(fade_distance))
    n.set_editor_property("opacity_default", 1.0)
    return n


def _world_xy_scaled(
    mel: type[unreal.MaterialEditingLibrary],
    mat: unreal.Material,
    scale: float,
    x: int,
    y: int,
) -> tuple[unreal.MaterialExpressionWorldPosition, unreal.MaterialExpression]:
    wp = mel.create_material_expression(mat, unreal.MaterialExpressionWorldPosition.static_class(), x - 360, y)
    xy = _mask(mel, mat, wp, "", True, True, False, False, x - 180, y)
    scaled = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, xy, "", scale, "", x, y)
    return wp, scaled


def _build_sway_wpo(
    mel: type[unreal.MaterialEditingLibrary],
    mat: unreal.Material,
    uv_v: unreal.MaterialExpression,
    wp: unreal.MaterialExpression,
    freq_x: float,
    freq_y: float,
    amp_x: float,
    amp_y: float,
    amp_z: float,
    spatial_scale: float,
    y_base: int,
) -> unreal.MaterialExpression:
    """Builds smooth vertex wind/flicker WPO anchored at TexCoord.V=0."""
    t_node = mel.create_material_expression(mat, unreal.MaterialExpressionTime.static_class(), -1100, y_base)
    wp_x = _mask(mel, mat, wp, "", True, False, False, False, -1100, y_base + 120)
    wp_y = _mask(mel, mat, wp, "", False, True, False, False, -1100, y_base + 220)
    wp_z = _mask(mel, mat, wp, "", False, False, True, False, -1100, y_base + 320)

    px = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, wp_x, "", spatial_scale, "", -920, y_base + 120)
    py = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, wp_y, "", spatial_scale * 0.85, "", -920, y_base + 220)
    pz = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, wp_z, "", spatial_scale * 0.7, "", -920, y_base + 320)

    tx = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, t_node, "", freq_x, "", -920, y_base)
    ax = _bin_op(mel, mat, unreal.MaterialExpressionAdd, tx, "", _bin_op(mel, mat, unreal.MaterialExpressionAdd, px, "", pz, "", -760, y_base + 140), "", -600, y_base)
    wx = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, _sine(mel, mat, ax, "", 1.0, -440, y_base), "", amp_x, "", -280, y_base)

    ty = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, t_node, "", freq_y, "", -920, y_base + 420)
    ay = _bin_op(mel, mat, unreal.MaterialExpressionAdd, ty, "", py, "", -600, y_base + 260)
    wy = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, _sine(mel, mat, ay, "", 1.0, -440, y_base + 260), "", amp_y, "", -280, y_base + 260)

    dxy = _append(mel, mat, wx, "", wy, "", -140, y_base + 120)
    if abs(amp_z) > 1e-5:
        tz = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, t_node, "", freq_x * 1.25, "", -760, y_base + 480)
        az = _bin_op(mel, mat, unreal.MaterialExpressionAdd, tz, "", px, "", -600, y_base + 420)
        wz = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, _sine(mel, mat, az, "", 1.0, -440, y_base + 420), "", amp_z, "", -280, y_base + 420)
    else:
        wz = _const(mel, mat, 0.0, -280, y_base + 420)

    vec3 = _append(mel, mat, dxy, "", wz, "", 0, y_base + 220)
    return _bin_op(mel, mat, unreal.MaterialExpressionMultiply, vec3, "", uv_v, "", 160, y_base + 220)


def _compile_and_save_material(mat: unreal.Material, full_path: str) -> None:
    sbc = _sbc()
    errs = list(unreal.MaterialEditingLibrary.recompile_material(mat))
    if errs:
        raise RuntimeError(f"{full_path} shader compile errors: {errs}")
    sbc.save_asset_checked(mat, full_path)


# ---------------------------------------------------------------------------
# Specialized Seles Village Shader Recipes
# ---------------------------------------------------------------------------

def _sample_dual_axis_rock(
    mel: type[unreal.MaterialEditingLibrary],
    mat: unreal.Material,
    tex_set: dict[str, unreal.Texture2D],
    wp: unreal.MaterialExpression,
    vnormal: unreal.MaterialExpression,
    world_scale: float,
    param_prefix: str,
    y_base: int,
    include_orm: bool = True,
) -> tuple[unreal.MaterialExpression, unreal.MaterialExpression, unreal.MaterialExpression | None]:
    """Dual-axis XZ/YZ world-projected rock sampling with shared world-group samplers."""
    uv_xz = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, _mask(mel, mat, wp, "", True, False, True, False, -1580, y_base), "", world_scale, "", -1400, y_base)
    uv_yz = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, _mask(mel, mat, wp, "", False, True, True, False, -1580, y_base + 220), "", world_scale, "", -1400, y_base + 220)

    abs_nx = mel.create_material_expression(mat, unreal.MaterialExpressionAbs.static_class(), -1420, y_base + 420)
    _connect(mel, _mask(mel, mat, vnormal, "", True, False, False, False, -1580, y_base + 420), "", abs_nx, "")
    yz_alpha = _clamp01(
        mel,
        mat,
        _bin_op(
            mel,
            mat,
            unreal.MaterialExpressionMultiply,
            _bin_op(mel, mat, unreal.MaterialExpressionSubtract, abs_nx, "", 0.35, "", -1260, y_base + 420),
            "",
            1.0 / 0.30,
            "",
            -1100,
            y_base + 420,
        ),
        "",
        -940,
        y_base + 420,
    )

    bc_xz = _create_tex_param(mel, mat, f"{param_prefix}_BC", tex_set["BC"], unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, -1200, y_base, True)
    nrm_xz = _create_tex_param(mel, mat, f"{param_prefix}_N", tex_set["N"], unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, -1200, y_base + 110, True)
    bc_yz = _create_tex_param(mel, mat, f"{param_prefix}_YZ_BC", tex_set["BC"], unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, -1200, y_base + 220, True)
    nrm_yz = _create_tex_param(mel, mat, f"{param_prefix}_YZ_N", tex_set["N"], unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, -1200, y_base + 330, True)
    for node in (bc_xz, nrm_xz):
        _connect(mel, uv_xz, "", node, "UVs")
    for node in (bc_yz, nrm_yz):
        _connect(mel, uv_yz, "", node, "UVs")

    bc = _lerp(mel, mat, bc_xz, "RGB", bc_yz, "RGB", yz_alpha, "", -820, y_base + 40)
    nrm = _lerp(mel, mat, nrm_xz, "RGB", nrm_yz, "RGB", yz_alpha, "", -820, y_base + 180)
    orm: unreal.MaterialExpression | None = None
    if include_orm:
        orm_xz = _create_tex_param(mel, mat, f"{param_prefix}_ORM", tex_set["ORM"], unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, -980, y_base + 220, True)
        orm_yz = _create_tex_param(mel, mat, f"{param_prefix}_YZ_ORM", tex_set["ORM"], unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, -980, y_base + 330, True)
        _connect(mel, uv_xz, "", orm_xz, "UVs")
        _connect(mel, uv_yz, "", orm_yz, "UVs")
        orm = _lerp(mel, mat, orm_xz, "RGB", orm_yz, "RGB", yz_alpha, "", -700, y_base + 290)
    return bc, nrm, orm


def _seed_seles_terrain_master_material(textures: dict[str, dict[str, unreal.Texture2D]]) -> unreal.Material:
    """5-layer world-aligned height-modulated terrain shader with dual-axis XZ/YZ triplanar cliffs (SSM_WRAP_WORLD_GROUP_SETTINGS)."""
    mat_name = "M_Seles_TerrainMaster"
    full_path = f"{SELES_DEST_MAT}/{mat_name}"
    h = hashlib.sha256()
    h.update(f"{MAT_RECIPE_VERSION}:terrain_master_v4".encode("utf-8"))
    for _, prefix in TERRAIN_LAYER_NAMES:
        h.update(_texture_set_digest(prefix).encode("utf-8"))
    digest = h.hexdigest()

    cached = _load_cached_asset(full_path, mat_name, digest, unreal.Material)
    if cached is not None:
        return cached

    mat, mel = _new_material_graph(mat_name)
    wp, tile_uv = _world_xy_scaled(mel, mat, 0.0028, -1500, -400)
    vcol = mel.create_material_expression(mat, unreal.MaterialExpressionVertexColor.static_class(), -1160, 1460)
    vnormal = mel.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS.static_class(), -1780, 1520)

    # Dual-octave sampler-free ALU anti-tiling breakup (0.00024 + 0.0014) -> albedo 0.86..1.14, roughness +-0.08
    macro_xy = _mask(mel, mat, wp, "", True, True, False, False, -1680, -960)
    macro_pos = _append(mel, mat, macro_xy, "", _const(mel, mat, 0.0, -1680, -840), "", -1480, -920)

    def _alu_noise(scale: float, y_pos: int) -> unreal.MaterialExpressionNoise:
        noise = mel.create_material_expression(mat, unreal.MaterialExpressionNoise.static_class(), -1280, y_pos)
        noise.set_editor_property("noise_function", unreal.NoiseFunction.NOISEFUNCTION_VALUE_ALU)
        noise.set_editor_property("scale", float(scale))
        noise.set_editor_property("levels", 2)
        noise.set_editor_property("turbulence", False)
        _connect(mel, macro_pos, "", noise, "World Position")
        return noise

    n_low = _alu_noise(0.00024, -1040)
    n_mid = _alu_noise(0.0014, -840)
    n_sum = _bin_op(
        mel,
        mat,
        unreal.MaterialExpressionAdd,
        _bin_op(mel, mat, unreal.MaterialExpressionMultiply, n_low, "", 0.65, "", -1080, -1040),
        "",
        _bin_op(mel, mat, unreal.MaterialExpressionMultiply, n_mid, "", 0.35, "", -1080, -840),
        "",
        -900,
        -940,
    )
    macro_01 = _clamp01(
        mel,
        mat,
        _bin_op(
            mel,
            mat,
            unreal.MaterialExpressionAdd,
            _bin_op(mel, mat, unreal.MaterialExpressionMultiply, n_sum, "", 0.5, "", -740, -940),
            "",
            0.5,
            "",
            -580,
            -940,
        ),
        "",
        -420,
        -940,
    )
    macro_tint = _lerp(mel, mat, 0.86, "", 1.14, "", macro_01, "", -260, -980)
    rough_delta = _lerp(mel, mat, -0.08, "", 0.08, "", macro_01, "", -260, -820)

    # Sample Grass, DirtRoad, Cobble, ScorchedAsh (12 reads) + dual-axis XZ/YZ CliffRock (6 reads) = 18 shared-sampler reads
    layer_samples: dict[str, tuple[unreal.MaterialExpression, unreal.MaterialExpression, unreal.MaterialExpression]] = {}
    for idx, (layer_key, tex_prefix) in enumerate(TERRAIN_LAYER_NAMES):
        tex_set = textures[tex_prefix]
        y_off = -560 + idx * 360
        if layer_key == "CliffRock":
            c_bc, c_nrm, c_orm = _sample_dual_axis_rock(mel, mat, tex_set, wp, vnormal, 0.0024, layer_key, y_off, True)
            assert c_orm is not None
            layer_samples[layer_key] = (c_bc, c_nrm, c_orm)
            continue
        bc = _create_tex_param(mel, mat, f"{layer_key}_BC", tex_set["BC"], unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, -1200, y_off, True)
        nrm = _create_tex_param(mel, mat, f"{layer_key}_N", tex_set["N"], unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, -1200, y_off + 110, True)
        orm = _create_tex_param(mel, mat, f"{layer_key}_ORM", tex_set["ORM"], unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, -1200, y_off + 220, True)
        for node in (bc, nrm, orm):
            _connect(mel, tile_uv, "", node, "UVs")
        layer_samples[layer_key] = (bc, nrm, orm)

    def _apply_breakup(layer_key: str, y_off: int) -> tuple[unreal.MaterialExpression, unreal.MaterialExpression]:
        l_bc, _, l_orm = layer_samples[layer_key]
        mod_bc = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, l_bc, "RGB", macro_tint, "", -840, y_off)
        ao_ch = _mask(mel, mat, l_orm, "RGB", True, False, False, False, -980, y_off + 120)
        rough_ch = _mask(mel, mat, l_orm, "RGB", False, True, False, False, -980, y_off + 200)
        metal_ch = _mask(mel, mat, l_orm, "RGB", False, False, True, False, -980, y_off + 280)
        mod_rough = _clamp01(mel, mat, _bin_op(mel, mat, unreal.MaterialExpressionAdd, rough_ch, "", rough_delta, "", -800, y_off + 200), "", -640, y_off + 200)
        mod_orm = _append(mel, mat, _append(mel, mat, ao_ch, "", mod_rough, "", -500, y_off + 160), "", metal_ch, "", -360, y_off + 220)
        return mod_bc, mod_orm

    grass_bc, grass_orm = _apply_breakup("Grass", -560)
    dirt_bc, dirt_orm = _apply_breakup("DirtRoad", -200)
    cobble_bc, cobble_orm = _apply_breakup("Cobble", 160)

    def _height_blend_mask(
        vcol_expr: unreal.MaterialExpression,
        vcol_pin: str,
        height_expr: unreal.MaterialExpression,
        height_pin: str,
        x_pos: int,
        y_pos: int,
    ) -> unreal.MaterialExpressionClamp:
        """Height-modulated vertex blend: Clamp(((vcol * 2 - 1) + (height - 0.48) * 0.85) / 0.32 + 0.5, 0, 1)."""
        v_bias = _bin_op(
            mel,
            mat,
            unreal.MaterialExpressionSubtract,
            _bin_op(mel, mat, unreal.MaterialExpressionMultiply, vcol_expr, vcol_pin, 2.0, "", x_pos - 520, y_pos - 40),
            "",
            1.0,
            "",
            x_pos - 360,
            y_pos - 40,
        )
        h_bias = _bin_op(
            mel,
            mat,
            unreal.MaterialExpressionMultiply,
            _bin_op(mel, mat, unreal.MaterialExpressionSubtract, height_expr, height_pin, 0.48, "", x_pos - 520, y_pos + 60),
            "",
            0.85,
            "",
            x_pos - 360,
            y_pos + 60,
        )
        combined = _bin_op(mel, mat, unreal.MaterialExpressionAdd, v_bias, "", h_bias, "", x_pos - 220, y_pos)
        scaled = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, combined, "", 1.0 / 0.32, "", x_pos - 90, y_pos)
        shifted = _bin_op(mel, mat, unreal.MaterialExpressionAdd, scaled, "", 0.5, "", x_pos + 40, y_pos)
        return _clamp01(mel, mat, shifted, "", x_pos + 170, y_pos)

    normal_z = _mask(mel, mat, vnormal, "", False, False, True, False, -1480, 1660)
    # Steep slope granite cliff factor: 1 - Clamp((NormalZ - 0.62) / 0.24, 0, 1)
    slope_ramp = _clamp01(
        mel,
        mat,
        _bin_op(
            mel,
            mat,
            unreal.MaterialExpressionMultiply,
            _bin_op(mel, mat, unreal.MaterialExpressionSubtract, normal_z, "", 0.62, "", -1280, 1660),
            "",
            1.0 / 0.24,
            "",
            -1100,
            1660,
        ),
        "",
        -920,
        1660,
    )
    slope_mask_raw = _one_minus(mel, mat, slope_ramp, "", -740, 1660)
    # Protect Cobble stairs & curbs (vcol.G=1.0, vcol.A=0.0, NormalZ~0) from slope CliffRock override
    cobble_protect = _one_minus(
        mel,
        mat,
        _clamp01(
            mel,
            mat,
            _bin_op(mel, mat, unreal.MaterialExpressionMultiply, vcol, "G", 2.0, "", -920, 1480),
            "",
            -760,
            1480,
        ),
        "",
        -640,
        1480,
    )
    slope_mask = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, slope_mask_raw, "", cobble_protect, "", -580, 1660)
    cliff_alpha = _bin_op(mel, mat, unreal.MaterialExpressionMax, vcol, "A", slope_mask, "", -440, 1580)
    cliff_height_r = _mask(mel, mat, layer_samples["CliffRock"][2], "", True, False, False, False, -560, 1740)

    dirt_mask = _height_blend_mask(vcol, "R", layer_samples["DirtRoad"][2], "R", -260, 1220)
    cobble_mask = _height_blend_mask(vcol, "G", layer_samples["Cobble"][2], "R", -260, 1380)
    ash_mask = _height_blend_mask(vcol, "B", layer_samples["ScorchedAsh"][2], "R", -260, 1540)
    cliff_mask = _height_blend_mask(cliff_alpha, "", cliff_height_r, "", -260, 1700)

    cur_bc: unreal.MaterialExpression = grass_bc
    cur_bc_pin = ""
    cur_nrm: unreal.MaterialExpression = layer_samples["Grass"][1]
    cur_nrm_pin = "RGB"
    cur_orm: unreal.MaterialExpression = grass_orm
    cur_orm_pin = ""

    blend_steps: tuple[tuple[str, unreal.MaterialExpression | None, str, unreal.MaterialExpression | None, str, unreal.MaterialExpression], ...] = (
        ("DirtRoad", dirt_bc, "", dirt_orm, "", dirt_mask),
        ("Cobble", cobble_bc, "", cobble_orm, "", cobble_mask),
        ("ScorchedAsh", None, "RGB", None, "RGB", ash_mask),
        ("CliffRock", None, "", None, "", cliff_mask),
    )
    for step_idx, (layer_key, custom_bc, custom_bc_pin, custom_orm, custom_orm_pin, mask_expr) in enumerate(blend_steps):
        l_bc, l_nrm, l_orm = layer_samples[layer_key]
        x_col = -200 + step_idx * 200
        nrm_pin = "" if layer_key == "CliffRock" else "RGB"
        cur_bc = _lerp(
            mel,
            mat,
            cur_bc,
            cur_bc_pin,
            custom_bc if custom_bc is not None else l_bc,
            custom_bc_pin if custom_bc is not None else ("RGB" if layer_key != "CliffRock" else ""),
            mask_expr,
            "",
            x_col,
            -320,
        )
        cur_bc_pin = ""
        cur_nrm = _lerp(mel, mat, cur_nrm, cur_nrm_pin, l_nrm, nrm_pin, mask_expr, "", x_col, 160)
        cur_nrm_pin = ""
        cur_orm = _lerp(
            mel,
            mat,
            cur_orm,
            cur_orm_pin,
            custom_orm if custom_orm is not None else l_orm,
            custom_orm_pin if custom_orm is not None else ("RGB" if layer_key != "CliffRock" else ""),
            mask_expr,
            "",
            x_col,
            620,
        )
        cur_orm_pin = ""

    _connect_prop(mel, cur_bc, cur_bc_pin, unreal.MaterialProperty.MP_BASE_COLOR)
    _connect_prop(mel, cur_nrm, cur_nrm_pin, unreal.MaterialProperty.MP_NORMAL)
    _connect_prop(mel, _mask(mel, mat, cur_orm, cur_orm_pin, True, False, False, False, 660, 540), "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    _connect_prop(mel, _mask(mel, mat, cur_orm, cur_orm_pin, False, True, False, False, 660, 640), "", unreal.MaterialProperty.MP_ROUGHNESS)
    _connect_prop(mel, _mask(mel, mat, cur_orm, cur_orm_pin, False, False, True, False, 660, 740), "", unreal.MaterialProperty.MP_METALLIC)

    _compile_and_save_material(mat, full_path)
    _write_stamp(mat_name, digest)
    return mat


def _seed_seles_vista_mountains_material(textures: dict[str, dict[str, unreal.Texture2D]]) -> unreal.Material:
    """720m distant alpine horizon ring shader driven by VertexColor (R=Forest, G=Granite, B=Snow) + world-projected CliffRock."""
    mat_name = "M_Seles_VistaMountains"
    full_path = f"{SELES_DEST_MAT}/{mat_name}"
    h = hashlib.sha256()
    h.update(f"{MAT_RECIPE_VERSION}:vista_mountains_v3".encode("utf-8"))
    h.update(_texture_set_digest("T_Seles_CliffRock").encode("utf-8"))
    digest = h.hexdigest()

    cached = _load_cached_asset(full_path, mat_name, digest, unreal.Material)
    if cached is not None:
        return cached

    mat, mel = _new_material_graph(mat_name)
    wp = mel.create_material_expression(mat, unreal.MaterialExpressionWorldPosition.static_class(), -1780, -120)
    vnormal = mel.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS.static_class(), -1780, 120)
    vcol = mel.create_material_expression(mat, unreal.MaterialExpressionVertexColor.static_class(), -1180, -480)

    cliff_bc, cliff_nrm, _ = _sample_dual_axis_rock(mel, mat, textures["T_Seles_CliffRock"], wp, vnormal, 0.0012, "VistaCliff", 0, False)
    rock_lum = _mask(mel, mat, cliff_bc, "", False, True, False, False, -620, -40)
    rock_detail = _clamp01(
        mel,
        mat,
        _bin_op(
            mel,
            mat,
            unreal.MaterialExpressionMultiply,
            _bin_op(mel, mat, unreal.MaterialExpressionSubtract, rock_lum, "", 0.06, "", -480, -40),
            "",
            1.0 / 0.22,
            "",
            -340,
            -40,
        ),
        "",
        -200,
        -40,
    )
    # Multi-scale ALU breakup adds crisp distant forest/ridge relief on large vista faces
    vista_noise = mel.create_material_expression(mat, unreal.MaterialExpressionNoise.static_class(), -620, 140)
    vista_noise.set_editor_property("noise_function", unreal.NoiseFunction.NOISEFUNCTION_VALUE_ALU)
    vista_noise.set_editor_property("scale", 0.0016)
    vista_noise.set_editor_property("levels", 3)
    vista_noise.set_editor_property("turbulence", False)
    _connect(mel, wp, "", vista_noise, "World Position")
    vista_noise_01 = _clamp01(
        mel,
        mat,
        _bin_op(
            mel,
            mat,
            unreal.MaterialExpressionAdd,
            _bin_op(mel, mat, unreal.MaterialExpressionMultiply, vista_noise, "", 0.5, "", -460, 140),
            "",
            0.5,
            "",
            -320,
            140,
        ),
        "",
        -200,
        140,
    )
    detail_01 = _lerp(mel, mat, rock_detail, "", vista_noise_01, "", _const(mel, mat, 0.35, -200, 50), "", -60, 20)

    forest_tint = _bin_op(
        mel,
        mat,
        unreal.MaterialExpressionMultiply,
        _const3(mel, mat, (0.035, 0.088, 0.030), -440, -680),
        "",
        _lerp(mel, mat, 0.78, "", 1.24, "", detail_01, "", -120, -620),
        "",
        80,
        -660,
    )
    granite_tint = _bin_op(
        mel,
        mat,
        unreal.MaterialExpressionMultiply,
        _const3(mel, mat, (0.14, 0.13, 0.115), -440, -480),
        "",
        _lerp(mel, mat, 0.72, "", 1.32, "", detail_01, "", -120, -420),
        "",
        80,
        -460,
    )
    snow_tint = _bin_op(
        mel,
        mat,
        unreal.MaterialExpressionMultiply,
        _const3(mel, mat, (0.58, 0.64, 0.70), -440, -280),
        "",
        _lerp(mel, mat, 0.90, "", 1.08, "", detail_01, "", -120, -220),
        "",
        80,
        -260,
    )

    w_rg = _bin_op(mel, mat, unreal.MaterialExpressionAdd, vcol, "R", vcol, "G", -840, -520)
    w_rgb = _bin_op(mel, mat, unreal.MaterialExpressionAdd, w_rg, "", vcol, "B", -680, -480)
    w_sum = _bin_op(mel, mat, unreal.MaterialExpressionMax, w_rgb, "", _const(mel, mat, 0.001, -680, -360), "", -520, -420)

    c_r = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, forest_tint, "", vcol, "R", 260, -620)
    c_g = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, granite_tint, "", vcol, "G", 260, -460)
    c_b = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, snow_tint, "", vcol, "B", 260, -300)
    c_sum = _bin_op(mel, mat, unreal.MaterialExpressionAdd, _bin_op(mel, mat, unreal.MaterialExpressionAdd, c_r, "", c_g, "", 420, -540), "", c_b, "", 560, -420)
    base_col = _bin_op(mel, mat, unreal.MaterialExpressionDivide, c_sum, "", w_sum, "", 720, -420)
    _connect_prop(mel, base_col, "", unreal.MaterialProperty.MP_BASE_COLOR)

    r_r = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, vcol, "R", 0.92, "", 260, 40)
    r_g = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, vcol, "G", 0.88, "", 260, 140)
    r_b = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, vcol, "B", 0.85, "", 260, 240)
    r_sum = _bin_op(mel, mat, unreal.MaterialExpressionAdd, _bin_op(mel, mat, unreal.MaterialExpressionAdd, r_r, "", r_g, "", 420, 90), "", r_b, "", 560, 160)
    rough = _clamp01(mel, mat, _bin_op(mel, mat, unreal.MaterialExpressionDivide, r_sum, "", w_sum, "", 720, 160), "", 880, 160)
    _connect_prop(mel, rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    nrm_soft = _clamp01(
        mel,
        mat,
        _bin_op(
            mel,
            mat,
            unreal.MaterialExpressionAdd,
            _bin_op(mel, mat, unreal.MaterialExpressionMultiply, vcol, "B", 0.60, "", -420, 320),
            "",
            _bin_op(mel, mat, unreal.MaterialExpressionMultiply, vcol, "R", 0.25, "", -420, 420),
            "",
            -240,
            360,
        ),
        "",
        -80,
        360,
    )
    final_nrm = _lerp(mel, mat, cliff_nrm, "", _const3(mel, mat, (0.0, 0.0, 1.0), -240, 480), "", nrm_soft, "", 160, 320)
    _connect_prop(mel, final_nrm, "", unreal.MaterialProperty.MP_NORMAL)

    spec = _lerp(mel, mat, 0.32, "", 0.48, "", _clamp01(mel, mat, vcol, "B", -80, 560), "", 160, 540)
    _connect_prop(mel, spec, "", unreal.MaterialProperty.MP_SPECULAR)
    _connect_prop(mel, _const(mel, mat, 0.0, 420, 440), "", unreal.MaterialProperty.MP_METALLIC)
    _connect_prop(mel, _const(mel, mat, 1.0, 420, 540), "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)

    _compile_and_save_material(mat, full_path)
    _write_stamp(mat_name, digest)
    return mat


def _seed_seles_waterfall_material(vfx_noise: unreal.Texture2D) -> unreal.Material:
    """Translucent mountain cascade shader: downward-panning whitewater streaks (V=1 crest -> V=0 plunge apron) & DepthFade(60)."""
    mat_name = "M_Seles_Waterfall"
    full_path = f"{SELES_DEST_MAT}/{mat_name}"
    digest = hashlib.sha256(f"{MAT_RECIPE_VERSION}:waterfall_v2".encode("utf-8")).hexdigest()

    cached = _load_cached_asset(full_path, mat_name, digest, unreal.Material)
    if cached is not None:
        return cached

    mat, mel = _new_material_graph(mat_name)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE)

    uv = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate.static_class(), -1460, -140)
    uv_u = _mask(mel, mat, uv, "", True, False, False, False, -1240, 120)
    uv_v = _mask(mel, mat, uv, "", False, True, False, False, -1240, 240)

    sc1 = _append(mel, mat, _const(mel, mat, 2.4, -1420, -360), "", _const(mel, mat, 0.85, -1420, -260), "", -1240, -320)
    sc2 = _append(mel, mat, _const(mel, mat, 3.8, -1420, -100), "", _const(mel, mat, 1.35, -1420, 0), "", -1240, -60)
    # Positive speed_y pans streaks downward from top crest (V=1) to plunge apron (V=0)
    pan1 = _panner(mel, mat, _bin_op(mel, mat, unreal.MaterialExpressionMultiply, uv, "", sc1, "", -1060, -300), 0.03, 0.65, -880, -300)
    pan2 = _panner(mel, mat, _bin_op(mel, mat, unreal.MaterialExpressionMultiply, uv, "", sc2, "", -1060, -60), -0.04, 1.05, -880, -60)

    s1 = _tex_sample(mel, mat, vfx_noise, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, pan1, -680, -300)
    s2 = _tex_sample(mel, mat, vfx_noise, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, pan2, -680, -60)
    streaks = _clamp01(
        mel,
        mat,
        _bin_op(
            mel,
            mat,
            unreal.MaterialExpressionAdd,
            _bin_op(mel, mat, unreal.MaterialExpressionMultiply, s1, "G", 0.62, "", -440, -280),
            "",
            _bin_op(mel, mat, unreal.MaterialExpressionMultiply, s2, "G", 0.38, "", -440, -60),
            "",
            -260,
            -160,
        ),
        "",
        -100,
        -160,
    )

    # Bottom plunge splash flare strongest near V=0
    inv_v = _one_minus(mel, mat, _clamp01(mel, mat, uv_v, "", -1040, 340), "", -880, 340)
    splash_flare = _power(mel, mat, inv_v, "", 2.2, -700, 340)
    splash_noise = _lerp(mel, mat, 0.45, "", 1.0, "", s1, "R", -540, 240)
    splash_boost = _bin_op(
        mel,
        mat,
        unreal.MaterialExpressionMultiply,
        _bin_op(mel, mat, unreal.MaterialExpressionMultiply, splash_flare, "", splash_noise, "", -360, 280),
        "",
        0.65,
        "",
        -200,
        280,
    )
    foam_raw = _clamp01(
        mel,
        mat,
        _bin_op(
            mel,
            mat,
            unreal.MaterialExpressionSubtract,
            _bin_op(
                mel,
                mat,
                unreal.MaterialExpressionAdd,
                _bin_op(mel, mat, unreal.MaterialExpressionMultiply, streaks, "", 1.15, "", 40, -160),
                "",
                splash_boost,
                "",
                180,
                -40,
            ),
            "",
            0.16,
            "",
            320,
            -40,
        ),
        "",
        460,
        -40,
    )
    foam_mask = _power(mel, mat, foam_raw, "", 1.35, 620, -40)

    core_col = _vec_param(mel, mat, "StreamTint", (0.32, 0.68, 0.72), 360, -440)
    crest_col = _vec_param(mel, mat, "FoamTint", (0.92, 0.96, 0.98), 360, -280)
    base_col = _lerp(mel, mat, core_col, "RGB", crest_col, "RGB", foam_mask, "", 820, -240)
    _connect_prop(mel, base_col, "", unreal.MaterialProperty.MP_BASE_COLOR)

    rough = _lerp(mel, mat, 0.10, "", 0.42, "", foam_mask, "", 820, 40)
    _connect_prop(mel, rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    spec = _scalar_param(mel, mat, "Specular", 0.78, 620, 140)
    _connect_prop(mel, spec, "", unreal.MaterialProperty.MP_SPECULAR)

    # Subtle ripple normal for golden late-afternoon specular glints
    nrm_x = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, _bin_op(mel, mat, unreal.MaterialExpressionSubtract, s1, "G", 0.5, "", -420, 440), "", 0.24, "", -240, 440)
    nrm_y = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, _bin_op(mel, mat, unreal.MaterialExpressionSubtract, s2, "G", 0.5, "", -420, 560), "", 0.30, "", -240, 560)
    nrm = _append(mel, mat, _append(mel, mat, nrm_x, "", nrm_y, "", -60, 480), "", _const(mel, mat, 1.0, -60, 600), "", 120, 520)
    _connect_prop(mel, nrm, "", unreal.MaterialProperty.MP_NORMAL)

    # Vertical edge fade Sine(V, period=2.0) + horizontal feather + DepthFade(60.0)
    v_env = _clamp01(mel, mat, _sine(mel, mat, uv_v, "", 2.0, -880, 180), "", -700, 180)
    u_env = _clamp01(mel, mat, _bin_op(mel, mat, unreal.MaterialExpressionMultiply, _sine(mel, mat, uv_u, "", 2.0, -880, 60), "", 1.4, "", -700, 60), "", -520, 60)
    edge_env = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, v_env, "", u_env, "", -340, 120)
    df = _depth_fade(mel, mat, 60.0, -340, 220)
    core_op = _lerp(mel, mat, 0.56, "", 0.94, "", foam_mask, "", 620, 260)
    final_op = _clamp01(
        mel,
        mat,
        _bin_op(
            mel,
            mat,
            unreal.MaterialExpressionMultiply,
            core_op,
            "",
            _bin_op(mel, mat, unreal.MaterialExpressionMultiply, edge_env, "", df, "", 420, 260),
            "",
            820,
            260,
        ),
        "",
        980,
        260,
    )
    _connect_prop(mel, final_op, "", unreal.MaterialProperty.MP_OPACITY)

    _compile_and_save_material(mat, full_path)
    _write_stamp(mat_name, digest)
    return mat


def _seed_seles_water_material(vfx_noise: unreal.Texture2D) -> unreal.Material:
    """Translucent refractive sunlit mountain creek water with dual-octave counter-scrolling ripples & DepthFade(36) foam."""
    mat_name = "M_Seles_Water"
    full_path = f"{SELES_DEST_MAT}/{mat_name}"
    digest = hashlib.sha256(f"{MAT_RECIPE_VERSION}:water_v4".encode("utf-8")).hexdigest()

    cached = _load_cached_asset(full_path, mat_name, digest, unreal.Material)
    if cached is not None:
        return cached

    mat, mel = _new_material_graph(mat_name)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE)

    _, uv_ripple1 = _world_xy_scaled(mel, mat, 0.008, -1180, 260)
    uv_ripple2 = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, uv_ripple1, "", 1.85, "", -1000, 440)
    uv_foam = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, uv_ripple1, "", 0.55, "", -1000, -140)

    pan1 = _panner(mel, mat, uv_ripple1, 0.08, 0.03, -820, 260)
    pan2 = _panner(mel, mat, uv_ripple2, -0.06, 0.09, -820, 440)
    pan_foam = _panner(mel, mat, uv_foam, 0.06, -0.04, -820, -140)

    foam_tex = _tex_sample(mel, mat, vfx_noise, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, pan_foam, -640, -140)
    rip1_tex = _tex_sample(mel, mat, vfx_noise, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, pan1, -640, 260)
    rip2_tex = _tex_sample(mel, mat, vfx_noise, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, pan2, -640, 440)

    # Shoreline foam (DepthFade 36 cm) & shallow-to-deep color absorption (DepthFade 120 cm)
    df_shore = _depth_fade(mel, mat, 36.0, -760, -340)
    shore_inv = _one_minus(mel, mat, df_shore, "", -580, -340)
    foam_mod = _bin_op(
        mel,
        mat,
        unreal.MaterialExpressionAdd,
        _const(mel, mat, 0.35, -560, -200),
        "",
        _bin_op(mel, mat, unreal.MaterialExpressionMultiply, foam_tex, "R", 1.35, "", -440, -140),
        "",
        -320,
        -220,
    )
    foam_mask = _clamp01(mel, mat, _bin_op(mel, mat, unreal.MaterialExpressionMultiply, shore_inv, "", foam_mod, "", -200, -300), "", -40, -300)

    df_depth = _depth_fade(mel, mat, 120.0, -760, -520)
    shallow_col = _vec_param(mel, mat, "ShallowTint", (0.16, 0.48, 0.46), -520, -640)
    deep_col = _vec_param(mel, mat, "DeepTint", (0.04, 0.20, 0.28), -520, -480)
    water_col = _lerp(mel, mat, shallow_col, "RGB", deep_col, "RGB", df_depth, "", -220, -520)
    foam_col = _const3(mel, mat, (0.90, 0.93, 0.90), -220, -380)
    final_col = _lerp(mel, mat, water_col, "", foam_col, "", foam_mask, "", 60, -420)
    _connect_prop(mel, final_col, "", unreal.MaterialProperty.MP_BASE_COLOR)

    rough = _lerp(mel, mat, 0.05, "", 0.42, "", foam_mask, "", 60, -120)
    _connect_prop(mel, rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    spec = _scalar_param(mel, mat, "Specular", 0.82, -220, 40)
    _connect_prop(mel, spec, "", unreal.MaterialProperty.MP_SPECULAR)

    refract = _lerp(mel, mat, 1.04, "", 1.0, "", foam_mask, "", 60, -20)
    _connect_prop(mel, refract, "", unreal.MaterialProperty.MP_REFRACTION)

    base_op = _lerp(mel, mat, 0.44, "", 0.82, "", df_depth, "", -220, 140)
    foam_op = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, foam_mask, "", 0.50, "", -220, 240)
    final_op = _clamp01(mel, mat, _bin_op(mel, mat, unreal.MaterialExpressionAdd, base_op, "", foam_op, "", -20, 160), "", 140, 160)
    _connect_prop(mel, final_op, "", unreal.MaterialProperty.MP_OPACITY)

    # Organic dual-octave counter-scrolled FBM ripple normals (avoids periodic parallel stripes)
    def _noise_axis(tex1: unreal.MaterialExpression, ch1: str, amp1: float, tex2: unreal.MaterialExpression, ch2: str, amp2: float, y_off: int) -> unreal.MaterialExpression:
        d1 = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, _bin_op(mel, mat, unreal.MaterialExpressionSubtract, tex1, ch1, 0.5, "", -460, y_off), "", amp1, "", -300, y_off)
        d2 = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, _bin_op(mel, mat, unreal.MaterialExpressionSubtract, tex2, ch2, 0.5, "", -460, y_off + 90), "", amp2, "", -300, y_off + 90)
        return _bin_op(mel, mat, unreal.MaterialExpressionAdd, d1, "", d2, "", -140, y_off + 40)

    u_sum = _noise_axis(rip1_tex, "G", 0.24, rip2_tex, "B", 0.18, 260)
    v_sum = _noise_axis(rip1_tex, "R", 0.24, rip2_tex, "G", 0.18, 440)
    ripple_xy = _append(mel, mat, u_sum, "", v_sum, "", 40, 360)
    ripple_nrm = _append(mel, mat, ripple_xy, "", _const(mel, mat, 1.0, 40, 480), "", 200, 380)
    _connect_prop(mel, ripple_nrm, "", unreal.MaterialProperty.MP_NORMAL)

    _compile_and_save_material(mat, full_path)
    _write_stamp(mat_name, digest)
    return mat


def _seed_seles_smoke_plume_material(vfx_noise: unreal.Texture2D) -> unreal.Material:
    """Translucent 3D rising daylight smoke ribbons with dual upward-scrolling FBM noise, DepthFade(120), & wind billow."""
    mat_name = "M_Seles_SmokePlume"
    full_path = f"{SELES_DEST_MAT}/{mat_name}"
    digest = hashlib.sha256(f"{MAT_RECIPE_VERSION}:smoke_v4".encode("utf-8")).hexdigest()

    cached = _load_cached_asset(full_path, mat_name, digest, unreal.Material)
    if cached is not None:
        return cached

    mat, mel = _new_material_graph(mat_name)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE)

    uv = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate.static_class(), -1420, -160)
    uv_v = _mask(mel, mat, uv, "", False, True, False, False, -1220, 120)

    scale1 = _append(mel, mat, _const(mel, mat, 1.15, -1380, -340), "", _const(mel, mat, 0.75, -1380, -240), "", -1220, -300)
    scale2 = _append(mel, mat, _const(mel, mat, 2.05, -1380, -60), "", _const(mel, mat, 1.35, -1380, 40), "", -1220, -20)
    pan1 = _panner(mel, mat, _bin_op(mel, mat, unreal.MaterialExpressionMultiply, uv, "", scale1, "", -1040, -280), 0.04, -0.16, -860, -280)
    pan2 = _panner(mel, mat, _bin_op(mel, mat, unreal.MaterialExpressionMultiply, uv, "", scale2, "", -1040, -40), -0.03, -0.26, -860, -40)

    s1 = _tex_sample(mel, mat, vfx_noise, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, pan1, -660, -280)
    s2 = _tex_sample(mel, mat, vfx_noise, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, pan2, -660, -40)
    noise = _bin_op(
        mel,
        mat,
        unreal.MaterialExpressionAdd,
        _bin_op(mel, mat, unreal.MaterialExpressionMultiply, s1, "R", 0.65, "", -420, -260),
        "",
        _bin_op(mel, mat, unreal.MaterialExpressionMultiply, s2, "G", 0.35, "", -420, -60),
        "",
        -240,
        -160,
    )

    v_env = _clamp01(mel, mat, _sine(mel, mat, uv_v, "", 2.0, -960, 120), "", -760, 120)
    df = _depth_fade(mel, mat, 120.0, -760, 260)
    vn_ws = mel.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS.static_class(), -760, 360)
    cam_ws = mel.create_material_expression(mat, unreal.MaterialExpressionCameraVectorWS.static_class(), -760, 460)
    ndotv = _bin_op(mel, mat, unreal.MaterialExpressionDotProduct, vn_ws, "", cam_ws, "", -560, 400)
    abs_ndotv = mel.create_material_expression(mat, unreal.MaterialExpressionAbs.static_class(), -400, 400)
    _connect(mel, ndotv, "", abs_ndotv, "")
    edge_soft = _power(mel, mat, _clamp01(mel, mat, abs_ndotv, "", -240, 400), "", 1.5, -80, 400)
    opacity = _clamp01(
        mel,
        mat,
        _bin_op(
            mel,
            mat,
            unreal.MaterialExpressionMultiply,
            _bin_op(mel, mat, unreal.MaterialExpressionMultiply, noise, "", v_env, "", -60, -40),
            "",
            _bin_op(
                mel,
                mat,
                unreal.MaterialExpressionMultiply,
                _bin_op(mel, mat, unreal.MaterialExpressionMultiply, df, "", 0.68, "", -240, 240),
                "",
                edge_soft,
                "",
                -40,
                280,
            ),
            "",
            120,
            60,
        ),
        "",
        280,
        60,
    )
    _connect_prop(mel, opacity, "", unreal.MaterialProperty.MP_OPACITY)

    smoke_col = _lerp(
        mel,
        mat,
        _const3(mel, mat, (0.52, 0.50, 0.48), -440, -480),
        "",
        _const3(mel, mat, (0.76, 0.68, 0.58), -440, -360),
        "",
        _clamp01(mel, mat, uv_v, "", -580, -380),
        "",
        -160,
        -420,
    )
    _connect_prop(mel, smoke_col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    _connect_prop(mel, _const(mel, mat, 0.92, -160, -260), "", unreal.MaterialProperty.MP_ROUGHNESS)

    # Subtle warm ember under-bounce near hearth base fading quickly up plume
    low_glow = _bin_op(
        mel,
        mat,
        unreal.MaterialExpressionMultiply,
        _const3(mel, mat, (0.35, 0.16, 0.05), -440, 420),
        "",
        _bin_op(
            mel,
            mat,
            unreal.MaterialExpressionMultiply,
            _one_minus(mel, mat, _clamp01(mel, mat, uv_v, "", -640, 380), "", -460, 380),
            "",
            _bin_op(mel, mat, unreal.MaterialExpressionMultiply, v_env, "", 0.6, "", -460, 500),
            "",
            -260,
            440,
        ),
        "",
        -40,
        420,
    )
    _connect_prop(mel, low_glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    wp = mel.create_material_expression(mat, unreal.MaterialExpressionWorldPosition.static_class(), -1320, 620)
    wpo = _build_sway_wpo(mel, mat, uv_v, wp, 0.28, 0.22, 20.0, 14.0, 0.0, 0.0022, 620)
    _connect_prop(mel, wpo, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)

    _compile_and_save_material(mat, full_path)
    _write_stamp(mat_name, digest)
    return mat


def _seed_seles_additive_vfx_material(
    mat_name: str, vfx_noise: unreal.Texture2D, kind: str
) -> unreal.Material:
    """Builds unlit additive animated 3D VFX materials (FireFlame, Embers, Stardust)."""
    full_path = f"{SELES_DEST_MAT}/{mat_name}"
    digest = hashlib.sha256(f"{MAT_RECIPE_VERSION}:{kind}_v3".encode("utf-8")).hexdigest()

    cached = _load_cached_asset(full_path, mat_name, digest, unreal.Material)
    if cached is not None:
        return cached

    mat, mel = _new_material_graph(mat_name)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)

    uv = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate.static_class(), -1420, -120)

    if kind == "fire":
        uv_v = _mask(mel, mat, uv, "", False, True, False, False, -1200, 140)
        sc1 = _append(mel, mat, _const(mel, mat, 1.35, -1380, -320), "", _const(mel, mat, 0.85, -1380, -220), "", -1200, -280)
        sc2 = _append(mel, mat, _const(mel, mat, 2.25, -1380, -60), "", _const(mel, mat, 1.45, -1380, 40), "", -1200, -20)
        p1 = _panner(mel, mat, _bin_op(mel, mat, unreal.MaterialExpressionMultiply, uv, "", sc1, "", -1020, -260), 0.08, -0.85, -840, -260)
        p2 = _panner(mel, mat, _bin_op(mel, mat, unreal.MaterialExpressionMultiply, uv, "", sc2, "", -1020, -20), -0.11, -1.25, -840, -20)
        s1 = _tex_sample(mel, mat, vfx_noise, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, p1, -640, -260)
        s2 = _tex_sample(mel, mat, vfx_noise, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, p2, -640, -20)
        wisp = _bin_op(
            mel,
            mat,
            unreal.MaterialExpressionAdd,
            _bin_op(mel, mat, unreal.MaterialExpressionMultiply, s1, "G", 0.72, "", -420, -260),
            "",
            _bin_op(mel, mat, unreal.MaterialExpressionMultiply, s2, "R", 0.28, "", -420, -20),
            "",
            -240,
            -140,
        )
        v_env = _clamp01(mel, mat, _sine(mel, mat, uv_v, "", 2.0, -960, 140), "", -760, 140)
        mask = _clamp01(
            mel,
            mat,
            _bin_op(mel, mat, unreal.MaterialExpressionMultiply, _bin_op(mel, mat, unreal.MaterialExpressionMultiply, wisp, "", v_env, "", -60, -40), "", 1.45, "", 100, -40),
            "",
            260,
            -40,
        )
        ramp_t = _clamp01(mel, mat, _bin_op(mel, mat, unreal.MaterialExpressionMultiply, uv_v, "", 1.15, "", -760, -460), "", -560, -460)
        flame_col = _lerp(
            mel,
            mat,
            _const3(mel, mat, (1.0, 0.94, 0.52), -540, -640),
            "",
            _const3(mel, mat, (1.0, 0.24, 0.02), -540, -540),
            "",
            ramp_t,
            "",
            -260,
            -520,
        )
        emissive = _bin_op(
            mel,
            mat,
            unreal.MaterialExpressionMultiply,
            _bin_op(mel, mat, unreal.MaterialExpressionMultiply, flame_col, "", mask, "", 280, -320),
            "",
            16.0,
            "",
            460,
            -320,
        )
        _connect_prop(mel, emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        _connect_prop(mel, _depth_fade(mel, mat, 35.0, 260, 120), "", unreal.MaterialProperty.MP_OPACITY)

        wp = mel.create_material_expression(mat, unreal.MaterialExpressionWorldPosition.static_class(), -1320, 420)
        wpo = _build_sway_wpo(mel, mat, uv_v, wp, 1.55, 1.30, 8.0, 8.0, 4.0, 0.04, 420)
        _connect_prop(mel, wpo, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)

    elif kind == "embers":
        uv_v = _mask(mel, mat, uv, "", False, True, False, False, -1200, 140)
        sc = _append(mel, mat, _const(mel, mat, 1.75, -1380, -240), "", _const(mel, mat, 1.15, -1380, -140), "", -1200, -200)
        p = _panner(mel, mat, _bin_op(mel, mat, unreal.MaterialExpressionMultiply, uv, "", sc, "", -1000, -180), 0.05, -0.55, -800, -180)
        s = _tex_sample(mel, mat, vfx_noise, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, p, -600, -180)
        sparks = _power(mel, mat, _clamp01(mel, mat, s, "B", -420, -180), "", 3.0, -240, -180)
        v_env = _clamp01(mel, mat, _sine(mel, mat, uv_v, "", 2.0, -960, 140), "", -760, 140)
        spark_mask = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, sparks, "", v_env, "", -40, -60)
        emissive = _bin_op(
            mel,
            mat,
            unreal.MaterialExpressionMultiply,
            _const3(mel, mat, (1.0, 0.45, 0.06), -40, -240),
            "",
            _bin_op(mel, mat, unreal.MaterialExpressionMultiply, spark_mask, "", 20.0, "", 120, -60),
            "",
            300,
            -120,
        )
        _connect_prop(mel, emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        _connect_prop(mel, _depth_fade(mel, mat, 25.0, 140, 140), "", unreal.MaterialProperty.MP_OPACITY)

        wp = mel.create_material_expression(mat, unreal.MaterialExpressionWorldPosition.static_class(), -1320, 420)
        wpo = _build_sway_wpo(mel, mat, uv_v, wp, 0.45, 0.37, 16.0, 16.0, 8.0, 0.015, 420)
        _connect_prop(mel, wpo, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)

    else:
        # Stardust: radial diamond mask * pulsing Sine(Time) * (1.0, 0.94, 0.68) * 12.0
        half2 = _append(mel, mat, _const(mel, mat, 0.5, -1380, 40), "", _const(mel, mat, 0.5, -1380, 140), "", -1200, 80)
        delta_uv = _bin_op(mel, mat, unreal.MaterialExpressionSubtract, uv, "", half2, "", -1020, -40)
        abs_uv = mel.create_material_expression(mat, unreal.MaterialExpressionAbs.static_class(), -860, -40)
        _connect(mel, delta_uv, "", abs_uv, "")
        du = _mask(mel, mat, abs_uv, "", True, False, False, False, -680, -100)
        dv = _mask(mel, mat, abs_uv, "", False, True, False, False, -680, 20)
        diamond_dist = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, _bin_op(mel, mat, unreal.MaterialExpressionAdd, du, "", dv, "", -500, -40), "", 2.0, "", -340, -40)
        diamond_mask = _power(mel, mat, _one_minus(mel, mat, _clamp01(mel, mat, diamond_dist, "", -180, -40), "", -20, -40), "", 2.2, 140, -40)

        t_node = mel.create_material_expression(mat, unreal.MaterialExpressionTime.static_class(), -500, 220)
        pulse = _bin_op(
            mel,
            mat,
            unreal.MaterialExpressionAdd,
            _bin_op(mel, mat, unreal.MaterialExpressionMultiply, _sine(mel, mat, t_node, "", 1.8, -320, 220), "", 0.25, "", -140, 220),
            "",
            0.75,
            "",
            40,
            220,
        )
        emissive = _bin_op(
            mel,
            mat,
            unreal.MaterialExpressionMultiply,
            _const3(mel, mat, (1.0, 0.94, 0.68), 40, -220),
            "",
            _bin_op(
                mel,
                mat,
                unreal.MaterialExpressionMultiply,
                _bin_op(mel, mat, unreal.MaterialExpressionMultiply, diamond_mask, "", pulse, "", 280, 60),
                "",
                12.0,
                "",
                440,
                60,
            ),
            "",
            600,
            -40,
        )
        _connect_prop(mel, emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        _connect_prop(mel, diamond_mask, "", unreal.MaterialProperty.MP_OPACITY)

    _compile_and_save_material(mat, full_path)
    _write_stamp(mat_name, digest)
    return mat


def _seed_seles_pbr_material(
    prefix: str,
    tex_set: dict[str, unreal.Texture2D],
) -> unreal.Material:
    suffix = prefix.removeprefix("T_Seles_")
    mat_name = f"M_Seles_{suffix}"
    full_path = f"{SELES_DEST_MAT}/{mat_name}"
    digest = _texture_set_digest(prefix)
    if mat_name == "M_Seles_WildflowerBush":
        digest = hashlib.sha256(f"{digest}:sss_v2".encode("utf-8")).hexdigest()

    cached = _load_cached_asset(full_path, mat_name, digest, unreal.Material)
    if cached is not None:
        return cached

    mat, mel = _new_material_graph(mat_name)
    is_ground_foliage = mat_name in GROUND_FOLIAGE_MATS
    is_canopy_tree = mat_name in CANOPY_TREE_MATS

    bc = _create_tex_param(mel, mat, "BaseColorTex", tex_set["BC"], unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, -980, -300)
    orm = _create_tex_param(mel, mat, "ORMTex", tex_set["ORM"], unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, -980, 20)
    nrm = _create_tex_param(mel, mat, "NormalTex", tex_set["N"], unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, -980, 320)

    _connect_prop(mel, bc, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    _connect_prop(mel, orm, "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    _connect_prop(mel, orm, "G", unreal.MaterialProperty.MP_ROUGHNESS)
    _connect_prop(mel, orm, "B", unreal.MaterialProperty.MP_METALLIC)
    _connect_prop(mel, nrm, "RGB", unreal.MaterialProperty.MP_NORMAL)

    if is_ground_foliage:
        mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
        mat.set_editor_property("two_sided", True)
        sss_rgb = (0.36, 0.44, 0.24) if mat_name == "M_Seles_WildflowerBush" else (0.68, 0.76, 0.42)
        sss_col = _bin_op(
            mel,
            mat,
            unreal.MaterialExpressionMultiply,
            bc,
            "RGB",
            _const3(mel, mat, sss_rgb, -680, -440),
            "",
            -440,
            -380,
        )
        _connect_prop(mel, sss_col, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
    elif is_canopy_tree:
        mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_SUBSURFACE)
        # Leaf-gated subsurface scatter: Clamp((BC.G + BC.R*0.5 - BC.B*1.2) * 1.4, 0, 1) * BC * (0.45, 0.50, 0.28)
        gr_sum = _bin_op(
            mel,
            mat,
            unreal.MaterialExpressionAdd,
            bc,
            "G",
            _bin_op(mel, mat, unreal.MaterialExpressionMultiply, bc, "R", 0.5, "", -740, -520),
            "",
            -580,
            -500,
        )
        b_sub = _bin_op(
            mel,
            mat,
            unreal.MaterialExpressionSubtract,
            gr_sum,
            "",
            _bin_op(mel, mat, unreal.MaterialExpressionMultiply, bc, "B", 1.2, "", -740, -420),
            "",
            -420,
            -480,
        )
        leaf_gate = _clamp01(
            mel,
            mat,
            _bin_op(mel, mat, unreal.MaterialExpressionMultiply, b_sub, "", 1.4, "", -260, -480),
            "",
            -100,
            -480,
        )
        sss_tint = _bin_op(
            mel,
            mat,
            unreal.MaterialExpressionMultiply,
            bc,
            "RGB",
            _const3(mel, mat, (0.45, 0.50, 0.28), -260, -340),
            "",
            -80,
            -340,
        )
        sss_col = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, leaf_gate, "", sss_tint, "", 100, -400)
        _connect_prop(mel, sss_col, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)

    if mat_name in FOLIAGE_WIND_AMP:
        wp = mel.create_material_expression(mat, unreal.MaterialExpressionWorldPosition.static_class(), -1320, 660)
        if mat_name == "M_Seles_WildflowerBush":
            # Rodin asset uses UV atlas islands, so anchor sway at instance-local ground Z=0
            local_pos = mel.create_material_expression(mat, unreal.MaterialExpressionLocalPosition.static_class(), -1480, 520)
            local_pos.set_editor_property("included_offsets", unreal.PositionIncludedOffsets.EXCLUDE_OFFSETS)
            local_pos.set_editor_property("local_origin", unreal.LocalPositionOrigin.INSTANCE)
            local_z = _mask(mel, mat, local_pos, "", False, False, True, False, -1280, 520)
            anchor_mask = _clamp01(mel, mat, _bin_op(mel, mat, unreal.MaterialExpressionMultiply, local_z, "", 0.01, "", -1120, 520), "", -960, 520)
        else:
            uv = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate.static_class(), -1320, 520)
            anchor_mask = _mask(mel, mat, uv, "", False, True, False, False, -1120, 520)
        amp = FOLIAGE_WIND_AMP[mat_name]
        wpo = _build_sway_wpo(mel, mat, anchor_mask, wp, 0.42, 0.34, amp, amp * 0.65, 0.0, 0.011, 660)
        _connect_prop(mel, wpo, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)

    if mat_name in EMISSIVE_GATE_SPECS:
        pos_ch, neg_ch, exp_val, em_rgb, strength, pulse_period = EMISSIVE_GATE_SPECS[mat_name]
        diff = _bin_op(mel, mat, unreal.MaterialExpressionSubtract, bc, pos_ch, bc, neg_ch, -680, 560)
        gate = _power(mel, mat, _clamp01(mel, mat, diff, "", -520, 560), "", exp_val, -360, 560)
        if pulse_period is not None:
            t_node = mel.create_material_expression(mat, unreal.MaterialExpressionTime.static_class(), -680, 440)
            pulse = _bin_op(
                mel,
                mat,
                unreal.MaterialExpressionAdd,
                _bin_op(mel, mat, unreal.MaterialExpressionMultiply, _sine(mel, mat, t_node, "", pulse_period, -520, 440), "", 0.22, "", -360, 440),
                "",
                0.78,
                "",
                -220,
                440,
            )
            gate = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, gate, "", pulse, "", -120, 520)
        em_col = _vec_param(mel, mat, "EmissiveColor", em_rgb, -560, 740)
        em_str = _scalar_param(mel, mat, "EmissiveStrength", strength, -560, 900)
        em_tint = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, em_col, "RGB", em_str, "", -360, 780)
        em_final = _bin_op(mel, mat, unreal.MaterialExpressionMultiply, gate, "", em_tint, "", -100, 660)
        _connect_prop(mel, em_final, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    _compile_and_save_material(mat, full_path)
    _write_stamp(mat_name, digest)
    return mat


def seed_seles_materials(
    textures: dict[str, dict[str, unreal.Texture2D]],
    vfx_noise: unreal.Texture2D,
) -> dict[str, unreal.Material]:
    """Creates/updates all 33 PBR materials + TerrainMaster + VistaMountains + Water + Waterfall + 4 animated VFX materials."""
    materials: dict[str, unreal.Material] = {}
    for prefix in ALL_TEXTURE_PREFIXES:
        mat = _seed_seles_pbr_material(prefix, textures[prefix])
        materials[mat.get_name()] = mat

    terrain_mat = _seed_seles_terrain_master_material(textures)
    materials[terrain_mat.get_name()] = terrain_mat

    vista_mat = _seed_seles_vista_mountains_material(textures)
    materials[vista_mat.get_name()] = vista_mat

    water_mat = _seed_seles_water_material(vfx_noise)
    materials[water_mat.get_name()] = water_mat

    waterfall_mat = _seed_seles_waterfall_material(vfx_noise)
    materials[waterfall_mat.get_name()] = waterfall_mat

    smoke_mat = _seed_seles_smoke_plume_material(vfx_noise)
    materials[smoke_mat.get_name()] = smoke_mat

    for mat_name, kind in (
        ("M_Seles_FireFlame", "fire"),
        ("M_Seles_Embers", "embers"),
        ("M_Seles_Stardust", "stardust"),
    ):
        vfx_mat = _seed_seles_additive_vfx_material(mat_name, vfx_noise, kind)
        materials[vfx_mat.get_name()] = vfx_mat

    return materials


# ---------------------------------------------------------------------------
# StaticMesh Importer & Stage Map Seeder
# ---------------------------------------------------------------------------

def _extract_imported_static_mesh(imported_objects: list[unreal.Object], expected_name: str) -> unreal.StaticMesh:
    sbc = _sbc()
    found: unreal.StaticMesh | None = None
    for obj in imported_objects:
        if isinstance(obj, unreal.StaticMesh):
            if obj.get_name() == expected_name:
                found = obj
                break
            if found is None:
                found = obj
    if found is None:
        raise RuntimeError(f"No StaticMesh imported for {expected_name}")
    if found.get_name() != expected_name:
        current_path = found.get_path_name().split(".")[0]
        target_path = f"{SELES_DEST_MESH}/{expected_name}"
        if not sbc.ASSET_SUBSYSTEM.rename_asset(current_path, target_path):
            raise RuntimeError(f"Failed renaming {current_path} -> {target_path}")
        found = sbc.ASSET_SUBSYSTEM.load_asset(target_path)
        if not isinstance(found, unreal.StaticMesh):
            raise RuntimeError(f"Reloaded renamed StaticMesh invalid at {target_path}")
    return found


def _assign_static_mesh_materials(
    mesh: unreal.StaticMesh,
    expected_mat_names: tuple[str, ...],
    materials: dict[str, unreal.Material],
) -> None:
    static_mats = list(mesh.get_editor_property("static_materials"))
    if len(static_mats) != len(expected_mat_names):
        raise RuntimeError(
            f"{mesh.get_name()} imported {len(static_mats)} material slots, expected {len(expected_mat_names)}"
        )

    expected_set = set(expected_mat_names)
    assigned_names: set[str] = set()
    summary: list[str] = []
    for idx, slot in enumerate(static_mats):
        raw_name = str(slot.get_editor_property("material_slot_name"))
        imported_name = str(slot.get_editor_property("imported_material_slot_name"))
        matched_name = None
        for candidate in (raw_name, imported_name):
            if candidate in expected_set:
                matched_name = candidate
                break
            for target_name in expected_mat_names:
                if target_name in candidate:
                    matched_name = target_name
                    break
            if matched_name is not None:
                break
        if matched_name is None:
            matched_name = expected_mat_names[idx]
        mat = materials[matched_name]
        mesh.set_material(idx, mat)
        assigned_names.add(matched_name)
        summary.append(f"[{idx}] {raw_name} ({imported_name}) -> {matched_name}")

    if assigned_names != expected_set:
        raise RuntimeError(
            f"{mesh.get_name()} slot assignment incomplete: expected={sorted(expected_set)}, "
            f"assigned={sorted(assigned_names)}; {'; '.join(summary)}"
        )
    unreal.log(f"{mesh.get_name()} materials mapped: " + "; ".join(summary))


def _import_seles_mesh(
    mesh_name: str,
    expected_mat_names: tuple[str, ...],
    build_nanite: bool,
    use_complex_as_simple: bool,
    materials: dict[str, unreal.Material],
) -> unreal.StaticMesh:
    sbc = _sbc()
    glb_path = os.path.join(SELES_MESH_DIR, f"{mesh_name}.glb")
    if not os.path.isfile(glb_path):
        raise RuntimeError(f"Missing Seles GLB mesh {glb_path}")

    full_path = f"{SELES_DEST_MESH}/{mesh_name}"
    digest = (
        f"{sbc.sha256_file(glb_path)}:{','.join(expected_mat_names)}"
        f":nanite={int(build_nanite)}:complex={int(use_complex_as_simple)}:{MESH_RECIPE_VERSION}"
    )
    cached = _load_cached_asset(full_path, mesh_name, digest, unreal.StaticMesh)
    if cached is not None:
        return cached

    manager = unreal.InterchangeManager.get_interchange_manager_scripted()
    source_data = unreal.InterchangeManager.create_source_data(glb_path)
    params, _keep_pipeline_alive = sbc.make_interchange_import_params(
        use_source_name=True,
        build_nanite=build_nanite,
        import_materials=False,
    )
    imported_objects = manager.import_asset(SELES_DEST_MESH, source_data, params)
    if not imported_objects:
        raise RuntimeError(f"Interchange failed importing Seles mesh {glb_path}")

    mesh = _extract_imported_static_mesh(imported_objects, mesh_name)

    # Guard against Interchange collapsing multi-slot materials when import_materials=False
    if len(expected_mat_names) > 1 and len(list(mesh.get_editor_property("static_materials"))) < len(expected_mat_names):
        unreal.log(
            f"{mesh_name} import_materials=False collapsed slots; retrying with import_materials=True"
        )
        params, _keep_pipeline_alive = sbc.make_interchange_import_params(
            use_source_name=True,
            build_nanite=build_nanite,
            import_materials=True,
        )
        imported_objects = manager.import_asset(SELES_DEST_MESH, source_data, params)
        if not imported_objects:
            raise RuntimeError(f"Interchange failed re-importing multi-slot Seles mesh {glb_path}")
        mesh = _extract_imported_static_mesh(imported_objects, mesh_name)
        for obj in imported_objects:
            if isinstance(obj, unreal.MaterialInterface):
                sbc.ASSET_SUBSYSTEM.delete_asset(obj.get_path_name().split(".")[0])

    _assign_static_mesh_materials(mesh, expected_mat_names, materials)

    nanite_settings = mesh.get_editor_property("nanite_settings")
    if bool(nanite_settings.enabled) != build_nanite:
        nanite_settings.enabled = build_nanite
        mesh.set_editor_property("nanite_settings", nanite_settings)

    body_setup = mesh.get_editor_property("body_setup")
    if use_complex_as_simple:
        if body_setup is None:
            raise RuntimeError(f"{mesh_name} has no body_setup for CTF_USE_COMPLEX_AS_SIMPLE")
        body_setup.set_editor_property(
            "collision_trace_flag",
            unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE,
        )

    sbc.save_asset_checked(mesh, full_path)
    _write_stamp(mesh_name, digest)
    return mesh


def seed_seles_meshes(materials: dict[str, unreal.Material]) -> dict[str, unreal.StaticMesh]:
    """Imports all 39 Seles StaticMeshes into /Game/Environment/Seles/Meshes/."""
    meshes: dict[str, unreal.StaticMesh] = {}
    for mesh_name, mat_names, build_nanite, use_complex in SELES_MESH_SPECS:
        meshes[mesh_name] = _import_seles_mesh(
            mesh_name,
            mat_names,
            build_nanite,
            use_complex,
            materials,
        )
    return meshes


def seed_seles_vfx() -> dict[str, unreal.NiagaraSystem]:
    """Duplicates Niagara FountainLightweight into NS_Seles_SmokePlume and NS_Seles_Embers."""
    sbc = _sbc()
    scanned = False
    systems: dict[str, unreal.NiagaraSystem] = {}
    for vfx_name in SELES_VFX_NAMES:
        dest_path = f"{SELES_DEST_VFX}/{vfx_name}"
        cached = _load_cached_asset(dest_path, vfx_name, VFX_RECIPE_VERSION, unreal.NiagaraSystem)
        if cached is not None:
            systems[vfx_name] = cached
            continue

        if not scanned:
            asset_registry = unreal.AssetRegistryHelpers.get_asset_registry()
            asset_registry.scan_paths_synchronous([NIAGARA_TEMPLATE_DIR], True)
            scanned = True

        if sbc.ASSET_SUBSYSTEM.does_asset_exist(dest_path):
            if not sbc.ASSET_SUBSYSTEM.delete_asset(dest_path):
                raise RuntimeError(f"Failed deleting stale NiagaraSystem {dest_path}")
        ns_asset = sbc.ASSET_SUBSYSTEM.duplicate_asset(FOUNTAIN_TEMPLATE, dest_path)
        if ns_asset is None or not isinstance(ns_asset, unreal.NiagaraSystem):
            raise RuntimeError(f"Failed to seed NiagaraSystem {dest_path} from {FOUNTAIN_TEMPLATE}")
        sbc.save_asset_checked(ns_asset, dest_path)
        _write_stamp(vfx_name, VFX_RECIPE_VERSION)
        systems[vfx_name] = ns_asset
    return systems


def seed_seles_map() -> None:
    """Builds playable /Game/Maps/L_SelesVillage with ASelesFieldGameMode and pre-placed ASelesVillageStage."""
    sbc = _sbc()
    world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    if world is None:
        raise RuntimeError("Failed to create blank map for L_SelesVillage")
    world.get_world_settings().set_editor_property(
        "default_game_mode",
        unreal.SelesFieldGameMode.static_class(),
    )

    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    stage = actor_subsystem.spawn_actor_from_class(
        unreal.SelesVillageStage,
        unreal.Vector(0.0, 0.0, 0.0),
        unreal.Rotator(0.0, 0.0, 0.0),
    )
    if stage is None or not isinstance(stage, unreal.SelesVillageStage):
        raise RuntimeError("Failed to spawn ASelesVillageStage in L_SelesVillage")

    if sbc.ASSET_SUBSYSTEM.does_asset_exist(SELES_MAP_PATH):
        if not sbc.ASSET_SUBSYSTEM.delete_asset(SELES_MAP_PATH):
            raise RuntimeError(f"Failed to replace existing map {SELES_MAP_PATH}")
    if not unreal.EditorLoadingAndSavingUtils.save_map(world, SELES_MAP_PATH):
        raise RuntimeError(f"Failed to save map {SELES_MAP_PATH}")


def seed_all() -> None:
    """Seeds all Seles Village textures, materials, meshes, Niagara VFX, and /Game/Maps/L_SelesVillage."""
    t0 = time.monotonic()
    textures, vfx_noise = seed_seles_textures()
    materials = seed_seles_materials(textures, vfx_noise)
    meshes = seed_seles_meshes(materials)
    vfx = seed_seles_vfx()
    seed_seles_map()
    elapsed = time.monotonic() - t0
    unreal.log(
        f"Seles Village seeded in {elapsed:.2f}s: "
        f"{len(textures)} PBR texture sets + T_Seles_VfxNoise, {len(materials)} materials, "
        f"{len(meshes)} meshes, {len(vfx)} VFX, map {SELES_MAP_PATH}"
    )


if __name__ == "__main__":
    seed_all()
    unreal.log_warning("SEED OK")
