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
MAT_RECIPE_VERSION = "seles_mat_v1"
VFX_RECIPE_VERSION = "seles_vfx_v1"

WORLD_TEXTURE_PREFIXES: tuple[str, ...] = (
    "T_Seles_Grass",
    "T_Seles_DirtRoad",
    "T_Seles_Cobble",
    "T_Seles_ScorchedAsh",
    "T_Seles_Wood",
    "T_Seles_Stone",
    "T_Seles_FoliagePine",
    "T_Seles_FoliageAutumn",
)

HERO_TEXTURE_PREFIXES: tuple[str, ...] = (
    "T_Seles_Manor",
    "T_Seles_CottageIntact",
    "T_Seles_CottageBurned",
    "T_Seles_Well",
    "T_Seles_AncientTree",
    "T_Seles_Footbridge",
    "T_Seles_TimberGate",
)

ALL_TEXTURE_PREFIXES: tuple[str, ...] = WORLD_TEXTURE_PREFIXES + HERO_TEXTURE_PREFIXES

# (mesh_name, expected_material_names, build_nanite, use_complex_as_simple)
SELES_MESH_SPECS: tuple[tuple[str, tuple[str, ...], bool, bool], ...] = (
    ("SM_Seles_Terrain", ("M_Seles_Grass", "M_Seles_DirtRoad", "M_Seles_Cobble", "M_Seles_ScorchedAsh"), True, True),
    ("SM_Seles_CreekWater", ("M_Seles_Water",), False, False),
    ("SM_Seles_PineTree", ("M_Seles_Wood", "M_Seles_FoliagePine"), True, False),
    ("SM_Seles_AutumnTree", ("M_Seles_Wood", "M_Seles_FoliageAutumn"), True, False),
    ("SM_Seles_FenceSplitRail", ("M_Seles_Wood",), True, True),
    ("SM_Seles_FencePalisade", ("M_Seles_Wood",), True, True),
    ("SM_Seles_StoneWall", ("M_Seles_Stone",), True, True),
    ("SM_Seles_Gravestone", ("M_Seles_Stone",), True, True),
    ("SM_Seles_TrainingDummy", ("M_Seles_Wood",), True, True),
    ("SM_Seles_VillageClutter", ("M_Seles_Wood",), True, True),
    ("SM_Seles_ManorHouse", ("M_Seles_Manor",), True, True),
    ("SM_Seles_CottageIntact", ("M_Seles_CottageIntact",), True, True),
    ("SM_Seles_CottageBurned", ("M_Seles_CottageBurned",), True, True),
    ("SM_Seles_Well", ("M_Seles_Well",), True, True),
    ("SM_Seles_AncientTree", ("M_Seles_AncientTree",), True, True),
    ("SM_Seles_Footbridge", ("M_Seles_Footbridge",), True, True),
    ("SM_Seles_TimberGate", ("M_Seles_TimberGate",), True, False),
)

SELES_VFX_NAMES: tuple[str, ...] = (
    "NS_Seles_SmokePlume",
    "NS_Seles_Embers",
)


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


def _load_cached_asset(asset_path: str, stamp_name: str, expected_digest: str, expected_cls: type) -> unreal.Object | None:
    sbc = _sbc()
    if _read_stamp(stamp_name) == expected_digest and sbc.ASSET_SUBSYSTEM.does_asset_exist(asset_path):
        obj = sbc.ASSET_SUBSYSTEM.load_asset(asset_path)
        if isinstance(obj, expected_cls):
            return obj
    return None


def seed_seles_textures() -> dict[str, dict[str, unreal.Texture2D]]:
    """Imports all 15 Seles 2K/1K PBR texture sets (45 PNGs) into /Game/Environment/Seles/Textures/."""
    sbc = _sbc()
    textures: dict[str, dict[str, unreal.Texture2D]] = {}
    for prefix in ALL_TEXTURE_PREFIXES:
        textures[prefix] = sbc._import_pbr_atlas_textures(
            SELES_TEX_DIR,
            SELES_DEST_TEX,
            prefix,
            STAMP_SUBDIR,
        )
    return textures


def _texture_set_digest(prefix: str) -> str:
    sbc = _sbc()
    h = hashlib.sha256()
    h.update(MAT_RECIPE_VERSION.encode("utf-8"))
    for kind in ("BC", "N", "ORM"):
        src = os.path.join(SELES_TEX_DIR, f"{prefix}_{kind}.png")
        h.update(f"{kind}:{sbc.sha256_file(src)}".encode("utf-8"))
    return h.hexdigest()


def _create_tex_param(
    mel: type[unreal.MaterialEditingLibrary],
    mat: unreal.Material,
    param_name: str,
    tex: unreal.Texture2D,
    sampler_type: unreal.MaterialSamplerType,
    pos_x: int,
    pos_y: int,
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
    return node


def _compile_and_save_material(mat: unreal.Material, full_path: str) -> None:
    sbc = _sbc()
    errs = list(unreal.MaterialEditingLibrary.recompile_material(mat))
    if errs:
        raise RuntimeError(f"{full_path} shader compile errors: {errs}")
    sbc.save_asset_checked(mat, full_path)


def _seed_seles_pbr_material(
    prefix: str,
    tex_set: dict[str, unreal.Texture2D],
) -> unreal.Material:
    sbc = _sbc()
    suffix = prefix.removeprefix("T_Seles_")
    mat_name = f"M_Seles_{suffix}"
    full_path = f"{SELES_DEST_MAT}/{mat_name}"
    digest = _texture_set_digest(prefix)

    cached = _load_cached_asset(full_path, mat_name, digest, unreal.Material)
    if cached is not None:
        return cached

    mat = sbc.load_or_create_material(SELES_DEST_MAT, mat_name)
    mel = unreal.MaterialEditingLibrary
    mel.delete_all_material_expressions(mat)
    mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)

    bc = _create_tex_param(mel, mat, "BaseColorTex", tex_set["BC"], unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, -980, -300)
    orm = _create_tex_param(mel, mat, "ORMTex", tex_set["ORM"], unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, -980, 20)
    nrm = _create_tex_param(mel, mat, "NormalTex", tex_set["N"], unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, -980, 320)

    if not mel.connect_material_property(bc, "RGB", unreal.MaterialProperty.MP_BASE_COLOR):
        raise RuntimeError(f"{mat_name}: failed connecting BaseColorTex")
    if not mel.connect_material_property(orm, "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION):
        raise RuntimeError(f"{mat_name}: failed connecting ORMTex.R -> AO")
    if not mel.connect_material_property(orm, "G", unreal.MaterialProperty.MP_ROUGHNESS):
        raise RuntimeError(f"{mat_name}: failed connecting ORMTex.G -> Roughness")
    if not mel.connect_material_property(orm, "B", unreal.MaterialProperty.MP_METALLIC):
        raise RuntimeError(f"{mat_name}: failed connecting ORMTex.B -> Metallic")
    if not mel.connect_material_property(nrm, "RGB", unreal.MaterialProperty.MP_NORMAL):
        raise RuntimeError(f"{mat_name}: failed connecting NormalTex -> Normal")

    if mat_name == "M_Seles_CottageBurned":
        # Gate glowing ember emissive strictly on bright orange-red roof/hearth pixels (R - B)^4.
        sub_rb = mel.create_material_expression(mat, unreal.MaterialExpressionSubtract.static_class(), -680, 560)
        mel.connect_material_expressions(bc, "R", sub_rb, "A")
        mel.connect_material_expressions(bc, "B", sub_rb, "B")

        clamp_rb = mel.create_material_expression(mat, unreal.MaterialExpressionClamp.static_class(), -520, 560)
        clamp_rb.set_editor_property("min_default", 0.0)
        clamp_rb.set_editor_property("max_default", 1.0)
        mel.connect_material_expressions(sub_rb, "", clamp_rb, "")

        power_rb = mel.create_material_expression(mat, unreal.MaterialExpressionPower.static_class(), -360, 560)
        power_rb.set_editor_property("const_exponent", 4.0)
        mel.connect_material_expressions(clamp_rb, "", power_rb, "Base")

        em_col = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter.static_class(), -560, 740)
        em_col.set_editor_property("parameter_name", unreal.Name("EmissiveColor"))
        em_col.set_editor_property("default_value", unreal.LinearColor(r=1.0, g=0.35, b=0.04, a=1.0))

        em_str = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter.static_class(), -560, 900)
        em_str.set_editor_property("parameter_name", unreal.Name("EmissiveStrength"))
        em_str.set_editor_property("default_value", 5.0)

        em_tint = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply.static_class(), -360, 780)
        mel.connect_material_expressions(em_col, "RGB", em_tint, "A")
        mel.connect_material_expressions(em_str, "", em_tint, "B")

        em_final = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply.static_class(), -180, 660)
        mel.connect_material_expressions(power_rb, "", em_final, "A")
        mel.connect_material_expressions(em_tint, "", em_final, "B")
        if not mel.connect_material_property(em_final, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR):
            raise RuntimeError("M_Seles_CottageBurned: failed connecting ember emissive")

    _compile_and_save_material(mat, full_path)
    _write_stamp(mat_name, digest)
    return mat


def _seed_seles_water_material() -> unreal.Material:
    sbc = _sbc()
    mat_name = "M_Seles_Water"
    full_path = f"{SELES_DEST_MAT}/{mat_name}"
    digest = hashlib.sha256(f"{MAT_RECIPE_VERSION}:water_v1".encode("utf-8")).hexdigest()

    cached = _load_cached_asset(full_path, mat_name, digest, unreal.Material)
    if cached is not None:
        return cached

    mat = sbc.load_or_create_material(SELES_DEST_MAT, mat_name)
    mel = unreal.MaterialEditingLibrary
    mel.delete_all_material_expressions(mat)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE)
    mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)

    base_col = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter.static_class(), -420, -240)
    base_col.set_editor_property("parameter_name", unreal.Name("BaseColor"))
    base_col.set_editor_property("default_value", unreal.LinearColor(r=0.07, g=0.22, b=0.26, a=1.0))
    mel.connect_material_property(base_col, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)

    rough = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter.static_class(), -420, -60)
    rough.set_editor_property("parameter_name", unreal.Name("Roughness"))
    rough.set_editor_property("default_value", 0.08)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    spec = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter.static_class(), -420, 40)
    spec.set_editor_property("parameter_name", unreal.Name("Specular"))
    spec.set_editor_property("default_value", 0.65)
    mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)

    opacity = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter.static_class(), -420, 140)
    opacity.set_editor_property("parameter_name", unreal.Name("Opacity"))
    opacity.set_editor_property("default_value", 0.72)
    mel.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)

    # Procedural animated world-space ripple panner for mountain creek highlights
    wp = mel.create_material_expression(mat, unreal.MaterialExpressionWorldPosition.static_class(), -1160, 280)
    mask_xy = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask.static_class(), -960, 280)
    mask_xy.set_editor_property("r", True)
    mask_xy.set_editor_property("g", True)
    mask_xy.set_editor_property("b", False)
    mask_xy.set_editor_property("a", False)
    mel.connect_material_expressions(wp, "", mask_xy, "")

    uv_scale = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply.static_class(), -800, 280)
    uv_scale.set_editor_property("const_b", 0.008)
    mel.connect_material_expressions(mask_xy, "", uv_scale, "A")

    panner = mel.create_material_expression(mat, unreal.MaterialExpressionPanner.static_class(), -640, 280)
    panner.set_editor_property("speed_x", 0.14)
    panner.set_editor_property("speed_y", 0.05)
    mel.connect_material_expressions(uv_scale, "", panner, "Coordinate")

    def _ripple_axis(use_r: bool, period: float, amp: float, y_offset: int) -> unreal.MaterialExpressionMultiply:
        comp = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask.static_class(), -440, y_offset)
        comp.set_editor_property("r", use_r)
        comp.set_editor_property("g", not use_r)
        comp.set_editor_property("b", False)
        comp.set_editor_property("a", False)
        mel.connect_material_expressions(panner, "", comp, "")

        sine = mel.create_material_expression(mat, unreal.MaterialExpressionSine.static_class(), -300, y_offset)
        sine.set_editor_property("period", period)
        mel.connect_material_expressions(comp, "", sine, "")

        mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply.static_class(), -160, y_offset)
        mul.set_editor_property("const_b", amp)
        mel.connect_material_expressions(sine, "", mul, "A")
        return mul

    wave_u = _ripple_axis(True, 1.0, 0.06, 260)
    wave_v = _ripple_axis(False, 0.65, 0.04, 380)

    ripple_xy = mel.create_material_expression(mat, unreal.MaterialExpressionAppendVector.static_class(), -20, 300)
    mel.connect_material_expressions(wave_u, "", ripple_xy, "A")
    mel.connect_material_expressions(wave_v, "", ripple_xy, "B")

    z_one = mel.create_material_expression(mat, unreal.MaterialExpressionConstant.static_class(), -20, 440)
    z_one.set_editor_property("r", 1.0)

    ripple_nrm = mel.create_material_expression(mat, unreal.MaterialExpressionAppendVector.static_class(), 120, 320)
    mel.connect_material_expressions(ripple_xy, "", ripple_nrm, "A")
    mel.connect_material_expressions(z_one, "", ripple_nrm, "B")
    mel.connect_material_property(ripple_nrm, "", unreal.MaterialProperty.MP_NORMAL)

    _compile_and_save_material(mat, full_path)
    _write_stamp(mat_name, digest)
    return mat


def seed_seles_materials(textures: dict[str, dict[str, unreal.Texture2D]]) -> dict[str, unreal.Material]:
    """Creates/updates all 15 PBR materials plus translucent M_Seles_Water."""
    materials: dict[str, unreal.Material] = {}
    for prefix in ALL_TEXTURE_PREFIXES:
        mat = _seed_seles_pbr_material(prefix, textures[prefix])
        materials[mat.get_name()] = mat
    water = _seed_seles_water_material()
    materials[water.get_name()] = water
    return materials


def _extract_imported_static_mesh(imported_objects: list[unreal.Object], expected_name: str) -> unreal.StaticMesh:
    sbc = _sbc()
    found: unreal.StaticMesh | None = None
    for obj in imported_objects:
        if isinstance(obj, unreal.StaticMesh):
            if obj.get_name() == expected_name or found is None:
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
        f":nanite={int(build_nanite)}:complex={int(use_complex_as_simple)}:v1"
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

    if use_complex_as_simple:
        body_setup = mesh.get_editor_property("body_setup")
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
    """Imports all 17 Seles StaticMeshes into /Game/Environment/Seles/Meshes/."""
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
            ns_asset = sbc.ASSET_SUBSYSTEM.load_asset(dest_path)
        else:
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
    textures = seed_seles_textures()
    materials = seed_seles_materials(textures)
    meshes = seed_seles_meshes(materials)
    vfx = seed_seles_vfx()
    seed_seles_map()
    elapsed = time.monotonic() - t0
    unreal.log(
        f"Seles Village seeded in {elapsed:.2f}s: "
        f"{len(textures)} texture sets, {len(materials)} materials, "
        f"{len(meshes)} meshes, {len(vfx)} VFX, map {SELES_MAP_PATH}"
    )


if __name__ == "__main__":
    seed_all()
    unreal.log_warning("SEED OK")
