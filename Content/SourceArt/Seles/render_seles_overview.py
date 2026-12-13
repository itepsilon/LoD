"""Assembles the 3D Seles Village (terrain + water + 7 Rodin hero meshes + modular kit)
under golden-orange dusk lighting in headless Blender 4.5+ and renders a 2x2 verification sheet:
  - Top-Left:     Bird's-eye overview matching Seles_Overview_Concept.jpg
  - Top-Right:    SE Arrival Trail -> Timber Gate & Creek Footbridge street view
  - Bottom-Left:  Central Square Stone Well -> Manor House & Burned Cottages
  - Bottom-Right: NW Graveyard Stone Steps -> Ancient Oak & North Training Yard

Run:
    /Applications/Blender.app/Contents/MacOS/Blender --background --python \
        Content/SourceArt/Seles/render_seles_overview.py
"""
from __future__ import annotations

import math
import os
import sys

import bpy
import mathutils
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

from build_seles_world import sample_terrain_height_m, ue_to_bl  # noqa: E402

MESH_DIR = os.path.join(HERE, "Meshes")
TEX_DIR = os.path.join(HERE, "Textures")
OUT_SHEET = os.path.join(HERE, "Previews", "Seles_3D_Overview.png")

# Material slot name -> texture file prefix (None for translucent water)
MATERIAL_TEX_MAP: dict[str, str | None] = {
    "M_Seles_Grass": "T_Seles_Grass",
    "M_Seles_DirtRoad": "T_Seles_DirtRoad",
    "M_Seles_Cobble": "T_Seles_Cobble",
    "M_Seles_ScorchedAsh": "T_Seles_ScorchedAsh",
    "M_Seles_Wood": "T_Seles_Wood",
    "M_Seles_Stone": "T_Seles_Stone",
    "M_Seles_FoliagePine": "T_Seles_FoliagePine",
    "M_Seles_FoliageAutumn": "T_Seles_FoliageAutumn",
    "M_Seles_Water": None,
    "M_Seles_Manor": "T_Seles_Manor",
    "M_Seles_CottageIntact": "T_Seles_CottageIntact",
    "M_Seles_CottageBurned": "T_Seles_CottageBurned",
    "M_Seles_Well": "T_Seles_Well",
    "M_Seles_AncientTree": "T_Seles_AncientTree",
    "M_Seles_Footbridge": "T_Seles_Footbridge",
    "M_Seles_TimberGate": "T_Seles_TimberGate",
}


BUILT_MATERIALS: dict[str, bpy.types.Material] = {}


def log(msg: str) -> None:
    print(f"[render_seles_overview] {msg}", flush=True)


def build_material(mat_name: str) -> bpy.types.Material:
    if mat_name in BUILT_MATERIALS:
        return BUILT_MATERIALS[mat_name]

    mat = bpy.data.materials.new(f"PBR_{mat_name}")
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes["Principled BSDF"]

    prefix = MATERIAL_TEX_MAP.get(mat_name)
    if mat_name == "M_Seles_Water" or prefix is None:
        bsdf.inputs["Base Color"].default_value = (0.06, 0.22, 0.27, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.08
        bsdf.inputs["Alpha"].default_value = 0.78
        BUILT_MATERIALS[mat_name] = mat
        return mat

    def load_tex(suffix: str, non_color: bool) -> bpy.types.ShaderNodeTexImage:
        path = os.path.join(TEX_DIR, f"{prefix}_{suffix}.png")
        node = nt.nodes.new("ShaderNodeTexImage")
        node.image = bpy.data.images.load(path, check_existing=True)
        if non_color:
            node.image.colorspace_settings.name = "Non-Color"
        return node

    bc = load_tex("BC", False)
    orm = load_tex("ORM", True)
    nrm = load_tex("N", True)
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    nmap = nt.nodes.new("ShaderNodeNormalMap")

    nt.links.new(bc.outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(orm.outputs["Color"], sep.inputs["Color"])
    nt.links.new(sep.outputs["Green"], bsdf.inputs["Roughness"])
    nt.links.new(sep.outputs["Blue"], bsdf.inputs["Metallic"])
    nt.links.new(nrm.outputs["Color"], nmap.inputs["Color"])
    nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])

    if mat_name == "M_Seles_CottageBurned":
        sep_bc = nt.nodes.new("ShaderNodeSeparateColor")
        sub_rb = nt.nodes.new("ShaderNodeMath")
        sub_rb.operation = "SUBTRACT"
        ramp = nt.nodes.new("ShaderNodeValToRGB")
        ramp.color_ramp.elements[0].position = 0.58
        ramp.color_ramp.elements[0].color = (0.0, 0.0, 0.0, 1.0)
        ramp.color_ramp.elements[1].position = 0.78
        ramp.color_ramp.elements[1].color = (1.0, 1.0, 1.0, 1.0)
        mul_em = nt.nodes.new("ShaderNodeMath")
        mul_em.operation = "MULTIPLY"
        mul_em.inputs[1].default_value = 5.5
        nt.links.new(bc.outputs["Color"], sep_bc.inputs["Color"])
        nt.links.new(sep_bc.outputs["Red"], sub_rb.inputs[0])
        nt.links.new(sep_bc.outputs["Blue"], sub_rb.inputs[1])
        nt.links.new(sub_rb.outputs["Value"], ramp.inputs["Fac"])
        nt.links.new(ramp.outputs["Color"], mul_em.inputs[0])
        nt.links.new(bc.outputs["Color"], bsdf.inputs["Emission Color"])
        nt.links.new(mul_em.outputs["Value"], bsdf.inputs["Emission Strength"])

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


def _look_at(cam: bpy.types.Object, eye_ue: tuple[float, float, float], target_ue: tuple[float, float, float]) -> None:
    eye_bl = mathutils.Vector(ue_to_bl(*eye_ue))
    tgt_bl = mathutils.Vector(ue_to_bl(*target_ue))
    cam.location = eye_bl
    cam.rotation_euler = (tgt_bl - eye_bl).to_track_quat("-Z", "Y").to_euler()


def build_scene() -> None:
    BUILT_MATERIALS.clear()
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    col = scene.collection

    # Load all templates
    templates = {
        name: load_glb_mesh_template(name)
        for name in (
            "SM_Seles_Terrain",
            "SM_Seles_CreekWater",
            "SM_Seles_ManorHouse",
            "SM_Seles_CottageIntact",
            "SM_Seles_CottageBurned",
            "SM_Seles_Well",
            "SM_Seles_AncientTree",
            "SM_Seles_Footbridge",
            "SM_Seles_TimberGate",
            "SM_Seles_PineTree",
            "SM_Seles_AutumnTree",
            "SM_Seles_FenceSplitRail",
            "SM_Seles_FencePalisade",
            "SM_Seles_StoneWall",
            "SM_Seles_Gravestone",
            "SM_Seles_TrainingDummy",
            "SM_Seles_VillageClutter",
        )
    }

    # Terrain & Water
    place_instance(templates["SM_Seles_Terrain"], "Terrain", 0.0, 0.0, z_ue_m=0.0)
    place_instance(templates["SM_Seles_CreekWater"], "CreekWater", 0.0, 0.0, z_ue_m=0.0)

    # 7 Hero Landmarks (Blender -Y = UE +Y front facing; Footbridge along X)
    place_instance(templates["SM_Seles_Well"], "Well", 0.0, 0.0, yaw_ue_deg=15.0)
    place_instance(templates["SM_Seles_ManorHouse"], "ManorHouse", -5.5, -23.5, yaw_ue_deg=18.0)
    place_instance(templates["SM_Seles_CottageIntact"], "IntactCottage_1", 11.5, -6.5, yaw_ue_deg=68.0)
    place_instance(templates["SM_Seles_CottageIntact"], "IntactCottage_2", 23.0, 20.5, yaw_ue_deg=122.0)
    place_instance(templates["SM_Seles_CottageIntact"], "IntactCottage_3", 11.5, 27.5, yaw_ue_deg=168.0)

    burned_specs = (
        ("BurnedCottage_1", -15.5, -4.5, -65.0),
        ("BurnedCottage_2", 12.5, 9.5, 128.0),
        ("BurnedCottage_3", -3.5, 17.5, -148.0),
    )
    for label, bx, by, byaw in burned_specs:
        place_instance(templates["SM_Seles_CottageBurned"], label, bx, by, yaw_ue_deg=byaw)
        # Warm flickering dusk fire point light inside burned ruin
        fz = sample_terrain_height_m(bx, by) + 1.20
        light_data = bpy.data.lights.new(f"FireLight_{label}", "POINT")
        light_data.energy = 260.0
        light_data.color = (1.0, 0.36, 0.06)
        light_data.shadow_soft_size = 0.55
        lo = bpy.data.objects.new(f"FireLight_{label}", light_data)
        lo.location = ue_to_bl(bx, by, fz)
        col.objects.link(lo)

    place_instance(templates["SM_Seles_AncientTree"], "AncientTree", 28.5, -29.5, yaw_ue_deg=25.0)
    # Footbridge over creek at (-17.5, +21.0), road crosses at yaw_ue = -45 deg
    place_instance(templates["SM_Seles_Footbridge"], "Footbridge", -17.5, 21.0, z_ue_m=-0.04, yaw_ue_deg=-45.0)
    # SE & North Timber Gates (arch opening along local Y -> UE yaw -135 and -74)
    place_instance(templates["SM_Seles_TimberGate"], "SE_Gate", -23.5, 27.0, yaw_ue_deg=-135.0)
    place_instance(templates["SM_Seles_TimberGate"], "North_Gate", 38.5, 4.5, yaw_ue_deg=-74.0)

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
    sw_idx = 0
    for (ax, ay), (bx, by) in stone_wall_lines:
        dist = math.hypot(bx - ax, by - ay)
        segs = max(1, round(dist / 3.0))
        yaw = math.degrees(math.atan2(by - ay, bx - ax))
        for k in range(segs):
            t = (k + 0.5) / segs
            place_instance(templates["SM_Seles_StoneWall"], f"StoneWall_{sw_idx}", ax + (bx - ax) * t, ay + (by - ay) * t, yaw_ue_deg=yaw)
            sw_idx += 1

    # Palisade fences flanking SE Gate perpendicular to road and enclosing North Training Yard
    palisade_lines = (
        ((-25.4, 25.1), (-31.2, 19.3)),
        ((-21.6, 28.9), (-15.8, 34.7)),
        ((23.5, -7.8), (36.0, -7.8)),
        ((36.0, -7.8), (37.8, 1.5)),
        ((23.5, 5.8), (35.5, 6.2)),
        ((23.5, -7.8), (23.5, -2.5)),
        ((23.5, 3.0), (23.5, 5.8)),
    )
    pal_idx = 0
    for (ax, ay), (bx, by) in palisade_lines:
        dist = math.hypot(bx - ax, by - ay)
        segs = max(1, round(dist / 3.15))
        yaw = math.degrees(math.atan2(by - ay, bx - ax))
        for k in range(segs):
            t = (k + 0.5) / segs
            place_instance(templates["SM_Seles_FencePalisade"], f"Palisade_{pal_idx}", ax + (bx - ax) * t, ay + (by - ay) * t, yaw_ue_deg=yaw)
            pal_idx += 1

    # Split-rail fences along manor & arrival meadow
    split_lines = (
        ((-12.0, -28.0), (-12.0, -17.0)),
        ((-12.0, -28.0), (1.0, -28.0)),
        ((-23.0, -12.0), (-23.0, 2.0)),
        ((-23.0, 2.0), (-19.0, 12.0)),
        ((-27.5, 34.5), (-34.5, 42.5)),
        ((-31.5, 30.5), (-38.5, 38.5)),
    )
    sr_idx = 0
    for (ax, ay), (bx, by) in split_lines:
        dist = math.hypot(bx - ax, by - ay)
        segs = max(1, round(dist / 3.15))
        yaw = math.degrees(math.atan2(by - ay, bx - ax))
        for k in range(segs):
            t = (k + 0.5) / segs
            place_instance(templates["SM_Seles_FenceSplitRail"], f"SplitRail_{sr_idx}", ax + (bx - ax) * t, ay + (by - ay) * t, yaw_ue_deg=yaw)
            sr_idx += 1

    # Training dummies + village clutter
    for i, (tx, ty, tyaw) in enumerate(((29.5, -4.5, 160.0), (32.5, -2.5, 175.0), (31.0, 1.5, -165.0))):
        place_instance(templates["SM_Seles_TrainingDummy"], f"TrainingDummy_{i}", tx, ty, yaw_ue_deg=tyaw)
    for i, (cx, cy, cyaw) in enumerate(((-12.5, -14.5, 35.0), (-9.0, 5.5, -55.0), (6.5, -7.5, 110.0), (17.5, 15.0, -125.0))):
        place_instance(templates["SM_Seles_VillageClutter"], f"Clutter_{i}", cx, cy, yaw_ue_deg=cyaw)

    # Perimeter Mountain Pines & Golden-Amber Autumn Trees
    pine_coords = (
        (-38, -32, 1.1), (-34, -20, 1.0), (-36, -6, 1.15), (-34, 8, 1.0), (-38, 22, 1.1),
        (-28, -36, 1.05), (-16, -38, 1.2), (-2, -37, 1.05), (10, -37, 1.15), (36, -36, 1.1),
        (38, -22, 1.0), (40, -10, 1.15), (42, 14, 1.1), (36, 26, 1.05), (32, 34, 1.1),
        (18, 36, 1.0), (4, 34, 1.15), (-10, 33, 1.05), (-22, 37, 1.0), (-38, 46, 1.1),
        (45, -2, 1.15), (46, 10, 1.05), (26, 32, 1.0), (-26, -24, 0.95), (2, 38, 1.0),
    )
    for idx, (px, py, ps) in enumerate(pine_coords):
        place_instance(templates["SM_Seles_PineTree"], f"Pine_{idx}", px, py, yaw_ue_deg=(idx * 47.0) % 360.0, scale=(ps, ps, ps))

    autumn_coords = (
        (-18, -29, 0.95), (6, -30, 0.9), (19, 31, 0.95), (-9, 25, 0.9),
        (-29, 14, 0.95), (34, -15, 0.9), (18, -11, 0.85), (-25, -10, 0.9),
    )
    for idx, (ax, ay, asc) in enumerate(autumn_coords):
        place_instance(templates["SM_Seles_AutumnTree"], f"Autumn_{idx}", ax, ay, yaw_ue_deg=(idx * 63.0) % 360.0, scale=(asc, asc, asc))

    # Golden-Orange Dusk Lighting matching Spec 5.1 & Seles_Overview_Concept.jpg
    scene.render.engine = "BLENDER_EEVEE_NEXT"
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"

    world = bpy.data.worlds.new("SelesDuskWorld")
    world.use_nodes = True
    wnt = world.node_tree
    bg = wnt.nodes["Background"]
    bg.inputs["Color"].default_value = (0.48, 0.30, 0.20, 1.0)
    bg.inputs["Strength"].default_value = 0.85
    scene.world = world

    sun = bpy.data.lights.new("DuskSun", "SUN")
    sun.energy = 4.8
    sun.color = (1.0, 0.62, 0.32)
    sun.angle = math.radians(2.5)
    sun_obj = bpy.data.objects.new("DuskSun", sun)
    # Low warm raking dusk sun from West-Southwest
    sun_obj.rotation_euler = (math.radians(68.0), 0.0, math.radians(-125.0))
    col.objects.link(sun_obj)

    fill = bpy.data.lights.new("SkyFill", "SUN")
    fill.energy = 1.1
    fill.color = (0.62, 0.70, 0.92)
    fill_obj = bpy.data.objects.new("SkyFill", fill)
    fill_obj.rotation_euler = (math.radians(40.0), 0.0, math.radians(55.0))
    col.objects.link(fill_obj)

    log("assembled 3D Seles village scene")


def render_overview_sheet() -> None:
    scene = bpy.context.scene
    cam = bpy.data.objects.new("OverviewCam", bpy.data.cameras.new("OverviewCam"))
    cam.data.clip_end = 500.0
    scene.collection.objects.link(cam)
    scene.camera = cam

    views = [
        # (tag, lens_mm, eye_ue_m, target_ue_m)
        ("birdseye", 30.0, (-45.0, -4.0, 36.0), (7.0, 1.0, 1.5)),
        ("se_gate_bridge", 28.0, (-28.5, 32.0, 2.4), (-11.0, 14.5, 1.8)),
        ("central_square", 28.0, (-12.5, 11.5, 2.6), (0.0, -6.5, 2.2)),
        ("graveyard_oak", 28.0, (5.5, -17.5, 2.5), (24.0, -26.5, 4.5)),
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
