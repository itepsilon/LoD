"""Prepares Hyper3D Rodin PBR Broadblade for Unreal Engine 5.8 (headless Blender 4.5+).

Inputs (--rodin-glb):
  - base_basic_pbr.glb (50k-tri UV-unwrapped Rodin PBR sword)

Outputs (into Content/SourceArt/Weapons/):
  - Textures/T_Broadblade_{BC,N,ORM}.png  (2048² PBR maps with baked AO + high-to-low normals)
  - Broadblade_Authored.glb               (~8k-tri aligned weapon mesh, grip centered at origin, tip along +Z)
  - Broadblade.blend                      (editable Blender project)
  - Previews/Broadblade_sheet.png         (front/side/3q turnaround + grip check)
"""
from __future__ import annotations

import argparse
import os
import sys
import time

import bmesh
import bpy
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))


def log(msg: str) -> None:
    print(f"[prepare_broadblade] {msg}", flush=True)


def activate(obj: bpy.types.Object, others: list[bpy.types.Object] | None = None) -> None:
    if bpy.context.object is not None and bpy.context.object.mode != "OBJECT":
        bpy.ops.object.mode_set(mode="OBJECT")
    bpy.ops.object.select_all(action="DESELECT")
    for o in others or []:
        o.select_set(True)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj


def _pixels(img: bpy.types.Image) -> np.ndarray:
    buf = np.empty(img.size[0] * img.size[1] * 4, dtype=np.float32)
    img.pixels.foreach_get(buf)
    return buf.reshape(img.size[1], img.size[0], 4)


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


def import_single_mesh(path: str, name: str) -> bpy.types.Object:
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=path)
    added = [o for o in bpy.data.objects if o not in before]
    meshes = [o for o in added if o.type == "MESH"]
    if not meshes:
        raise RuntimeError(f"No mesh found in {path}")
    obj = meshes[0]
    if len(meshes) > 1:
        activate(obj, meshes[1:])
        bpy.ops.object.join()
    bpy.context.view_layer.update()
    mat = obj.matrix_world.copy()
    obj.parent = None
    obj.matrix_world = mat
    activate(obj)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    for o in added:
        if o != obj and o.name in bpy.data.objects:
            bpy.data.objects.remove(o, do_unlink=True)
    obj.name = name
    obj.data.name = name
    obj.data.polygons.foreach_set("use_smooth", np.ones(len(obj.data.polygons), dtype=bool))
    return obj


def extract_and_bake_pbr(low: bpy.types.Object, high: bpy.types.Object, tex_dir: str, size: int = 2048) -> dict[str, str]:
    """Unpacks Rodin's BC/ORM/N maps, bakes high-to-low normal + AO on `low`, and saves 2048² PNGs."""
    # Find Rodin's packed images by role from `high`'s material
    bc_img = mr_img = n_img = None
    for im in bpy.data.images:
        lname = im.name.lower()
        if "normal" in lname:
            n_img = im
        elif "diffuse" in lname or "albedo" in lname or "basecolor" in lname:
            bc_img = im
        elif "metallic" in lname or "roughness" in lname:
            mr_img = im
    if bc_img is None or mr_img is None or n_img is None:
        raise RuntimeError(f"Expected diffuse/metallic-roughness/normal images in GLB; got {[i.name for i in bpy.data.images]}")

    # Read raw sRGB bytes for diffuse (Non-Color reload avoids double-gamma) and raw linear bytes for MR
    bc_img.colorspace_settings.name = "Non-Color"
    bc_arr = _pixels(bc_img)[..., :3].copy()
    mr_img.colorspace_settings.name = "Non-Color"
    mr_arr = _pixels(mr_img)[..., :3].copy()
    rgh_arr = mr_arr[..., 1].copy()
    met_arr = mr_arr[..., 2].copy()

    # Cycles bake: high-to-low tangent normal (incorporating Rodin's normal map) + AO
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.shading_system = False
    scene.render.bake.margin = 16

    high_mat = bpy.data.materials.new("HighNormMat")
    high_mat.use_nodes = True
    hnt = high_mat.node_tree
    hbsdf = hnt.nodes["Principled BSDF"]
    n_img.colorspace_settings.name = "Non-Color"
    hn_tex = hnt.nodes.new("ShaderNodeTexImage")
    hn_tex.image = n_img
    hn_map = hnt.nodes.new("ShaderNodeNormalMap")
    hnt.links.new(hn_tex.outputs["Color"], hn_map.inputs["Color"])
    hnt.links.new(hn_map.outputs["Normal"], hbsdf.inputs["Normal"])
    high.data.materials.clear()
    high.data.materials.append(high_mat)

    bake_mat = bpy.data.materials.new("BakeMat")
    bake_mat.use_nodes = True
    nt = bake_mat.node_tree
    nrm_out = bpy.data.images.new("T_Broadblade_N", size, size, alpha=False, float_buffer=False)
    nrm_out.colorspace_settings.name = "Non-Color"
    tgt = nt.nodes.new("ShaderNodeTexImage")
    tgt.image = nrm_out
    nt.nodes.active = tgt
    low.data.materials.clear()
    low.data.materials.append(bake_mat)

    t0 = time.time()
    high.hide_render = False
    low.hide_render = False
    activate(low, [high])
    scene.cycles.samples = 8
    scene.render.bake.use_selected_to_active = True
    scene.render.bake.cage_extrusion = 0.015
    scene.render.bake.max_ray_distance = 0.04
    bpy.ops.object.bake(type="NORMAL", normal_space="TANGENT", margin=16, use_clear=True)
    nrm_arr = _pixels(nrm_out)[..., :3].copy()
    log(f"baked 2048px high-to-low normal map in {time.time()-t0:.1f}s")

    t0 = time.time()
    ao_out = bpy.data.images.new("TmpAO", size, size, alpha=False, float_buffer=False)
    ao_out.colorspace_settings.name = "Non-Color"
    tgt.image = ao_out
    scene.render.bake.use_selected_to_active = False
    scene.cycles.samples = 24
    activate(low)
    bpy.ops.object.bake(type="AO", margin=16, use_clear=True)
    ao_arr = _pixels(ao_out)[..., 0].copy()
    log(f"baked 2048px AO in {time.time()-t0:.1f}s")

    orm_arr = np.zeros((size, size, 3), dtype=np.float32)
    orm_arr[..., 0] = np.clip(0.35 + 0.65 * ao_arr, 0.0, 1.0)
    orm_arr[..., 1] = np.clip(rgh_arr, 0.12, 0.95)
    orm_arr[..., 2] = np.clip(met_arr, 0.0, 1.0)

    paths = {
        "BC": os.path.join(tex_dir, "T_Broadblade_BC.png"),
        "N": os.path.join(tex_dir, "T_Broadblade_N.png"),
        "ORM": os.path.join(tex_dir, "T_Broadblade_ORM.png"),
    }
    _save_png(bc_arr, paths["BC"], non_color=True)
    _save_png(nrm_arr, paths["N"], non_color=True)
    _save_png(orm_arr, paths["ORM"], non_color=True)

    for im in (nrm_out, ao_out):
        bpy.data.images.remove(im)
    bpy.data.materials.remove(high_mat)
    bpy.data.materials.remove(bake_mat)
    return paths


def align_sword_to_grip(obj: bpy.types.Object, target_length_m: float = 1.24) -> None:
    """Scales sword to ~1.24m (matching build_weapon_broadblade 125cm), centers X/Y, and puts grip center at Z=0."""
    me = obj.data
    co = np.array([v.co[:] for v in me.vertices], dtype=np.float64)
    z_min, z_max = float(co[:, 2].min()), float(co[:, 2].max())
    raw_len = z_max - z_min
    scale = target_length_m / max(raw_len, 1e-4)

    # Locate the narrowest section in the lower handle region (t in 0.12..0.28) = grip center!
    best_z = z_min + 0.21 * raw_len
    best_span = 1e9
    for i in range(12, 29):
        zc = z_min + (i / 100.0) * raw_len
        m = np.abs(co[:, 2] - zc) < raw_len * 0.025
        if m.any():
            span = float(co[m, 0].max() - co[m, 0].min())
            if span < best_span:
                best_span = span
                best_z = zc

    # Center X/Y on the grip/blade core
    cx = float(0.5 * (co[:, 0].min() + co[:, 0].max()))
    cy = float(0.5 * (co[:, 1].min() + co[:, 1].max()))
    co[:, 0] = (co[:, 0] - cx) * scale
    co[:, 1] = (co[:, 1] - cy) * scale
    co[:, 2] = (co[:, 2] - best_z) * scale

    me.vertices.foreach_set("co", co.ravel())
    me.update()
    log(
        f"aligned broadblade: len={target_length_m:.2f}m grip_z_raw={best_z:.3f} -> Z=0; "
        f"bounds_m={co.min(0).round(3)}..{co.max(0).round(3)}"
    )


def build_pbr_material(name: str, paths: dict[str, str]) -> bpy.types.Material:
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes["Principled BSDF"]

    def tex(path: str, non_color: bool):
        n = nt.nodes.new("ShaderNodeTexImage")
        n.image = bpy.data.images.load(path, check_existing=True)
        if non_color:
            n.image.colorspace_settings.name = "Non-Color"
        return n

    bc = tex(paths["BC"], False)
    orm = tex(paths["ORM"], True)
    nrm = tex(paths["N"], True)
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    nmap = nt.nodes.new("ShaderNodeNormalMap")
    nt.links.new(bc.outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(orm.outputs["Color"], sep.inputs["Color"])
    nt.links.new(sep.outputs["Green"], bsdf.inputs["Roughness"])
    nt.links.new(sep.outputs["Blue"], bsdf.inputs["Metallic"])
    nt.links.new(nrm.outputs["Color"], nmap.inputs["Color"])
    nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def render_previews(obj: bpy.types.Object, out_dir: str) -> None:
    os.makedirs(out_dir, exist_ok=True)
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_EEVEE_NEXT"
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"

    world = bpy.data.worlds.new("PreviewWorld")
    world.use_nodes = True
    bg = world.node_tree.nodes["Background"]
    bg.inputs["Color"].default_value = (0.28, 0.27, 0.28, 1.0)
    bg.inputs["Strength"].default_value = 0.9
    scene.world = world

    for name, e, rot in (("Key", 3.5, (50, 0, -35)), ("Fill", 1.3, (70, 0, 140)), ("Rim", 2.5, (105, 0, 175))):
        l = bpy.data.lights.new(name, "SUN")
        l.energy = e
        lo = bpy.data.objects.new(name, l)
        lo.rotation_euler = tuple(np.radians(rot))
        scene.collection.objects.link(lo)

    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    scene.collection.objects.link(cam)
    scene.camera = cam

    co = np.array([v.co[:] for v in obj.data.vertices])
    mid_z = float(0.5 * (co[:, 2].min() + co[:, 2].max()))
    views = [
        ("front", (0.0, -3.5, mid_z), (90, 0, 0), True, 1.45),
        ("side", (-3.5, 0.0, mid_z), (90, 0, -90), True, 1.45),
        ("threequarter", (-1.1, -1.8, mid_z + 0.05), (87, 0, -32), False, 0.0),
        ("hilt", (-0.55, -0.95, 0.08), (85, 0, -30), False, 0.0),
    ]
    paths = []
    for tag, loc, rot, ortho, oscale in views:
        cam.location = loc
        cam.rotation_euler = tuple(np.radians(rot))
        if ortho:
            cam.data.type = "ORTHO"
            cam.data.ortho_scale = oscale
        else:
            cam.data.type = "PERSP"
            cam.data.lens = 65
        scene.render.resolution_x, scene.render.resolution_y = 600, 1000
        p = os.path.join(out_dir, f"Broadblade_{tag}.png")
        scene.render.filepath = p
        bpy.ops.render.render(write_still=True)
        paths.append(p)

    imgs = []
    for p in paths:
        im = bpy.data.images.load(p)
        w, h = im.size
        px = np.empty(w * h * 4, dtype=np.float32)
        im.pixels.foreach_get(px)
        imgs.append(px.reshape(h, w, 4))
        bpy.data.images.remove(im)
    sheet = np.concatenate(imgs, axis=1)
    out = bpy.data.images.new("sheet", sheet.shape[1], sheet.shape[0], alpha=True)
    out.pixels.foreach_set(sheet.ravel())
    out.filepath_raw = os.path.join(out_dir, "Broadblade_sheet.png")
    out.file_format = "PNG"
    out.save()
    bpy.data.images.remove(out)
    log(f"rendered {os.path.join(out_dir, 'Broadblade_sheet.png')}")


def main() -> None:
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    ap = argparse.ArgumentParser()
    ap.add_argument("--rodin-glb", required=True)
    ap.add_argument("--out-dir", default=HERE)
    ap.add_argument("--target-tris", type=int, default=8000)
    ap.add_argument("--length-m", type=float, default=1.20)
    ap.add_argument("--xy-ratio", type=float, default=0.72)
    args = ap.parse_args(argv)

    bpy.ops.wm.read_factory_settings(use_empty=True)
    high = import_single_mesh(args.rodin_glb, "BroadbladeHigh")
    # Slim X/Y slightly before baking so grip (~5.5cm) & crossguard (~27cm) fit Dart's hand cleanly with exact normals
    if abs(args.xy_ratio - 1.0) > 1e-4:
        for v in high.data.vertices:
            v.co.x *= args.xy_ratio
            v.co.y *= args.xy_ratio
        high.data.update()
    low = high.copy()
    low.data = high.data.copy()
    low.name = "SM_Weapon_Broadblade"
    low.data.name = "SM_Weapon_Broadblade"
    bpy.context.scene.collection.objects.link(low)

    # Weld and decimate cleanly to ~8k tris
    bm = bmesh.new()
    bm.from_mesh(low.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    bm.to_mesh(low.data)
    bm.free()
    if len(low.data.polygons) > args.target_tris:
        activate(low)
        mod = low.modifiers.new("Decimate", "DECIMATE")
        mod.decimate_type = "COLLAPSE"
        mod.ratio = float(args.target_tris) / float(len(low.data.polygons))
        mod.use_collapse_triangulate = True
        bpy.ops.object.modifier_apply(modifier=mod.name)
    bm = bmesh.new()
    bm.from_mesh(low.data)
    bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=1e-6)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(low.data)
    bm.free()
    low.data.polygons.foreach_set("use_smooth", np.ones(len(low.data.polygons), dtype=bool))
    log(f"decimated broadblade -> {len(low.data.polygons)} polys, {len(low.data.vertices)} verts")

    tex_dir = os.path.join(args.out_dir, "Textures")
    paths = extract_and_bake_pbr(low, high, tex_dir, size=2048)
    bpy.data.objects.remove(high, do_unlink=True)

    align_sword_to_grip(low, target_length_m=args.length_m)

    low.data.materials.clear()
    low.data.materials.append(build_pbr_material("M_Weapon_Broadblade", paths))

    glb_path = os.path.join(args.out_dir, "Broadblade_Authored.glb")
    activate(low)
    bpy.ops.export_scene.gltf(
        filepath=glb_path,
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
    )
    log(f"exported {glb_path}")

    render_previews(low, os.path.join(args.out_dir, "Previews"))

    for im in list(bpy.data.images):
        if im.packed_file is not None:
            bpy.data.images.remove(im)
        elif im.filepath:
            im.filepath = bpy.path.relpath(im.filepath, start=args.out_dir)
    bpy.ops.wm.save_as_mainfile(
        filepath=os.path.join(args.out_dir, "Broadblade.blend"),
        compress=True,
        relative_remap=True,
    )
    log("saved Broadblade.blend")


if __name__ == "__main__":
    main()
