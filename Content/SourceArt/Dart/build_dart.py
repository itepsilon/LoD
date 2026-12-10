"""Headless Blender build for Dart's authored skeletal mesh.

Usage (from repo root):
  scripts/build-dart-blender.sh [--stage preview|full] [--tex-scale 0.25]

Stages:
  preview  sculpt all parts with flat PBR colors and render turnaround previews (fast iteration)
  full     sculpt -> decimate -> skin weights -> UV unwrap -> procedural OSL texture bake ->
           6-slot skinned glb export (Dart_Authored.glb) -> textured previews + pose test -> Dart.blend
"""
from __future__ import annotations

import argparse
import math
import os
import sys
import time

import bmesh
import bpy
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(REPO, "Content", "Python"))

import dart_costume  # noqa: E402
import dart_model  # noqa: E402
import dart_rig  # noqa: E402
import dart_shaders  # noqa: E402
import synth_battle_skeletal as sbs  # noqa: E402

SLOT_ORDER = ("CrimsonArmor", "HairBlonde", "HeadbandRed", "Skin", "DarkCloth", "BrownLeather")
SLOT_TEX_SIZE = {"CrimsonArmor": 2048, "HairBlonde": 1024, "HeadbandRed": 1024,
                 "Skin": 2048, "DarkCloth": 2048, "BrownLeather": 2048}
# Triangle budget per part (~51k total, comparable to a stylized console hero).
TRI_BUDGET = {
    "Head": 5200, "ArmR": 2600, "HandL": 1800, "HandR": 1800, "InnerTop": 3200, "SleeveL": 1600,
    "Trousers": 4200, "BootL": 2000, "BootR": 2000, "ChestUpper": 2000, "ChestLower": 1000,
    "BackPlate": 1400, "PauldronL": 2400, "VambraceL": 1400, "KneeL": 500, "KneeR": 500,
    "KneeStrapsL": 600, "KneeStrapsR": 600, "BeltMain": 1200, "BeltHip": 1000, "PouchR": 600,
    "PouchL": 600, "PouchBack": 600, "ArmorStraps": 1000, "WrapR": 1000, "GloveL": 1200,
    "GloveR": 1200, "Hair": 5500, "Headband": 1200,
}
SLOT_FLAT = {
    "CrimsonArmor": ((0.50, 0.07, 0.07), 0.75, 0.32),
    "HairBlonde": ((0.80, 0.58, 0.30), 0.0, 0.45),
    "HeadbandRed": ((0.50, 0.06, 0.07), 0.0, 0.7),
    "Skin": ((0.80, 0.55, 0.42), 0.0, 0.5),
    "DarkCloth": ((0.06, 0.065, 0.09), 0.0, 0.85),
    "BrownLeather": ((0.20, 0.11, 0.06), 0.0, 0.55),
}


def log(msg: str) -> None:
    print(f"[build_dart] {msg}", flush=True)


def slot_material_name(slot: str) -> str:
    return sbs.DART_MATERIAL_SLOTS[SLOT_ORDER.index(slot)]


# ----------------------------------------------------------------------------- scene helpers

def reset_scene() -> None:
    bpy.ops.wm.read_factory_settings(use_empty=True)


def to_blender(verts_cm: np.ndarray) -> np.ndarray:
    return np.asarray(verts_cm) * np.array([0.01, -0.01, 0.01])


def to_model(verts_m: np.ndarray) -> np.ndarray:
    return np.asarray(verts_m) * np.array([100.0, -100.0, 100.0])


def make_object(name: str, verts_cm: np.ndarray, faces, material: bpy.types.Material) -> bpy.types.Object:
    me = bpy.data.meshes.new(name)
    vb = to_blender(verts_cm)
    # model->Blender negates y (handedness flip), so reverse winding to stay outward.
    face_list = faces[:, ::-1].tolist() if isinstance(faces, np.ndarray) else [list(f)[::-1] for f in faces]
    me.from_pydata(vb.tolist(), [], face_list)
    me.validate(clean_customdata=False)
    me.materials.append(material)
    obj = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(obj)
    set_smooth(obj)
    return obj


def set_smooth(obj: bpy.types.Object) -> None:
    me = obj.data
    me.polygons.foreach_set("use_smooth", np.ones(len(me.polygons), dtype=bool))


def flat_material(slot: str) -> bpy.types.Material:
    name = f"Flat_{slot}"
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    col, metal, rough = SLOT_FLAT[slot]
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes["Principled BSDF"]
    bsdf.inputs["Base Color"].default_value = (*col, 1.0)
    bsdf.inputs["Metallic"].default_value = metal
    bsdf.inputs["Roughness"].default_value = rough
    return mat


def activate(obj: bpy.types.Object, others: list[bpy.types.Object] | None = None) -> None:
    if bpy.context.object is not None and bpy.context.object.mode != "OBJECT":
        bpy.ops.object.mode_set(mode="OBJECT")
    bpy.ops.object.select_all(action="DESELECT")
    for o in others or []:
        o.select_set(True)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj


def apply_modifiers(obj: bpy.types.Object) -> None:
    dg = bpy.context.evaluated_depsgraph_get()
    me = bpy.data.meshes.new_from_object(obj.evaluated_get(dg))
    old = obj.data
    obj.modifiers.clear()
    obj.data = me
    bpy.data.meshes.remove(old)


def tri_count(obj: bpy.types.Object) -> int:
    return sum(len(p.vertices) - 2 for p in obj.data.polygons)


def decimate(obj: bpy.types.Object, target_tris: int) -> None:
    tris = tri_count(obj)
    if tris <= target_tris:
        return
    mod = obj.modifiers.new("Decimate", "DECIMATE")
    mod.decimate_type = "COLLAPSE"
    mod.ratio = target_tris / tris
    mod.use_collapse_triangulate = True
    apply_modifiers(obj)


def recalc_outward(obj: bpy.types.Object) -> None:
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-6)
    bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=1e-6)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(obj.data)
    bm.free()
    set_smooth(obj)


def mesh_arrays(obj: bpy.types.Object) -> tuple[np.ndarray, np.ndarray]:
    me = obj.data
    co = np.empty(len(me.vertices) * 3)
    me.vertices.foreach_get("co", co)
    ed = np.empty(len(me.edges) * 2, dtype=np.int64)
    me.edges.foreach_get("vertices", ed)
    return to_model(co.reshape(-1, 3)), ed.reshape(-1, 2)


def assign_weights(obj: bpy.types.Object, part: dart_model.Part) -> None:
    verts, edges = mesh_arrays(obj)
    names, w = dart_rig.compute_part_weights(part.name, part.bones, part.rigid, verts, edges)
    for j, bone in enumerate(names):
        vg = obj.vertex_groups.get(bone) or obj.vertex_groups.new(name=bone)
        col = w[:, j]
        for vi in np.nonzero(col > 0.0)[0]:
            vg.add([int(vi)], float(col[vi]), "REPLACE")


def join(objs: list[bpy.types.Object], name: str) -> bpy.types.Object:
    activate(objs[0], objs[1:])
    bpy.ops.object.join()
    obj = bpy.context.view_layer.objects.active
    obj.name = name
    obj.data.name = name
    return obj


def uv_unwrap(obj: bpy.types.Object) -> None:
    activate(obj)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(62.0), island_margin=0.004, area_weight=0.0,
                             correct_aspect=True, scale_to_bounds=False)
    bpy.ops.uv.pack_islands(rotate=True, margin=0.004)
    bpy.ops.object.mode_set(mode="OBJECT")


# ----------------------------------------------------------------------------- rig + export

def build_armature() -> bpy.types.Object:
    rest = sbs.build_humanoid_skeleton_ue()
    data = bpy.data.armatures.new("DartRig")
    arm = bpy.data.objects.new("DartRig", data)
    bpy.context.scene.collection.objects.link(arm)
    activate(arm)
    bpy.ops.object.mode_set(mode="EDIT")
    children: dict[str, list[str]] = {}
    for name, parent in sbs.BONE_HIERARCHY:
        if parent:
            children.setdefault(parent, []).append(name)
    leaf_dir = {"head": (0, 0, 0.12), "hand_l": (0, -0.04, -0.12), "hand_r": (0, -0.04, -0.12),
                "foot_l": (0, -0.12, -0.04), "foot_r": (0, -0.12, -0.04), "weapon_r": (0, -0.1, 0)}
    preferred_child = {"root": "pelvis", "pelvis": "spine_01", "spine_02": "neck_01"}
    for name, parent in sbs.BONE_HIERARCHY:
        eb = data.edit_bones.new(name)
        head = to_blender(np.array(rest[name]))
        kid = preferred_child.get(name) or (children.get(name, [None])[0])
        if name in leaf_dir or kid is None or name == "hand_r":
            tail = head + np.array(leaf_dir.get(name, (0, 0, 0.08)))
        else:
            tail = to_blender(np.array(rest[kid]))
            if np.linalg.norm(tail - head) < 1e-3:
                tail = head + np.array((0, 0, 0.08))
        eb.head, eb.tail = head.tolist(), tail.tolist()
        eb.use_deform = name not in ("root", "weapon_r")
        if parent:
            eb.parent = data.edit_bones[parent]
            eb.use_connect = False
    bpy.ops.object.mode_set(mode="OBJECT")
    return arm


def bind_to_armature(mesh_obj: bpy.types.Object, arm: bpy.types.Object) -> None:
    mesh_obj.parent = arm
    mod = mesh_obj.modifiers.new("Armature", "ARMATURE")
    mod.object = arm


def export_glb(mesh_obj: bpy.types.Object, arm: bpy.types.Object, path: str) -> None:
    activate(mesh_obj, [arm])
    bpy.ops.export_scene.gltf(
        filepath=path,
        export_format="GLB",
        use_selection=True,
        export_animations=False,
        export_skins=True,
        export_materials="EXPORT",
        export_image_format="NONE",
        export_yup=True,
        export_apply=False,
        export_texcoords=True,
        export_normals=True,
        export_tangents=False,
        export_morph=False,
    )


# ----------------------------------------------------------------------------- preview rendering

def setup_preview_scene() -> None:
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_EEVEE_NEXT"
    scene.render.film_transparent = False
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"
    world = bpy.data.worlds.get("PreviewWorld") or bpy.data.worlds.new("PreviewWorld")
    world.use_nodes = True
    bg = world.node_tree.nodes["Background"]
    bg.inputs["Color"].default_value = (0.32, 0.29, 0.29, 1.0)
    bg.inputs["Strength"].default_value = 0.8
    scene.world = world
    if "Key" in bpy.data.objects:
        return

    def add_light(name: str, energy: float, rot: tuple[float, float, float], size: float) -> None:
        light = bpy.data.lights.new(name, "SUN")
        light.energy = energy
        light.angle = size
        obj = bpy.data.objects.new(name, light)
        obj.rotation_euler = tuple(np.radians(rot))
        scene.collection.objects.link(obj)

    add_light("Key", 3.4, (52, 0, -32), 0.25)
    add_light("Fill", 1.0, (70, 0, 140), 0.6)
    add_light("Rim", 2.4, (105, 0, 175), 0.15)


def render_views(out_dir: str, tag: str, views: list[str] | None = None) -> list[str]:
    scene = bpy.context.scene
    os.makedirs(out_dir, exist_ok=True)
    cam = bpy.data.objects.get("PreviewCam")
    if cam is None:
        cam = bpy.data.objects.new("PreviewCam", bpy.data.cameras.new("PreviewCam"))
        scene.collection.objects.link(cam)
    scene.camera = cam
    all_views = {
        "front": ((0.0, -6.0, 0.98), (90, 0, 0), True, 2.15),
        "side": ((-6.0, 0.0, 0.98), (90, 0, -90), True, 2.15),
        "back": ((0.0, 6.0, 0.98), (90, 0, 180), True, 2.15),
        "face": ((0.0, -1.25, 1.69), (90, 0, 0), False, 0.0),
        "threequarter": ((-1.75, -2.75, 1.12), (86, 0, -32), False, 0.0),
    }
    paths = []
    for name in views or ["front", "side", "back", "face"]:
        loc, rot, ortho, scale = all_views[name]
        cam.location = loc
        cam.rotation_euler = tuple(np.radians(rot))
        if ortho:
            cam.data.type = "ORTHO"
            cam.data.ortho_scale = scale
            scene.render.resolution_x, scene.render.resolution_y = 700, 1100
        else:
            cam.data.type = "PERSP"
            cam.data.lens = 85 if name == "face" else 50
            scene.render.resolution_x, scene.render.resolution_y = (900, 1100) if name == "face" else (800, 1100)
        path = os.path.join(out_dir, f"{tag}_{name}.png")
        scene.render.filepath = path
        bpy.ops.render.render(write_still=True)
        paths.append(path)
    if len(paths) > 1:
        compose_sheet(paths, os.path.join(out_dir, f"{tag}_sheet.png"))
    return paths


def compose_sheet(paths: list[str], out_path: str) -> None:
    imgs = []
    for p in paths:
        img = bpy.data.images.load(p)
        w, h = img.size
        px = np.empty(w * h * 4, dtype=np.float32)
        img.pixels.foreach_get(px)
        imgs.append(px.reshape(h, w, 4))
        bpy.data.images.remove(img)
    h = max(i.shape[0] for i in imgs)
    sheet = np.concatenate([np.pad(i, ((h - i.shape[0], 0), (0, 0), (0, 0))) for i in imgs], axis=1)
    out = bpy.data.images.new("sheet", sheet.shape[1], sheet.shape[0], alpha=True)
    out.pixels.foreach_set(sheet.ravel())
    out.filepath_raw = out_path
    out.file_format = "PNG"
    out.save()
    bpy.data.images.remove(out)


def pose_test(arm: bpy.types.Object, out_dir: str, tag: str) -> None:
    """Renders an action pose to eyeball skin deformation (then restores the rest pose)."""
    activate(arm)
    bpy.ops.object.mode_set(mode="POSE")
    poses = {
        "upperarm_l": (0, -60, 0), "lowerarm_l": (-50, 0, 0), "upperarm_r": (-40, 20, 0),
        "lowerarm_r": (-70, 0, 0), "thigh_r": (-40, 0, 0), "calf_r": (60, 0, 0),
        "thigh_l": (20, 0, 0), "head": (0, 0, 25), "spine_02": (10, 0, 10),
    }
    for name, (rx, ry, rz) in poses.items():
        pb = arm.pose.bones[name]
        pb.rotation_mode = "XYZ"
        pb.rotation_euler = tuple(math.radians(a) for a in (rx, ry, rz))
    bpy.ops.object.mode_set(mode="OBJECT")
    render_views(out_dir, f"{tag}_pose", ["threequarter"])
    for pb in arm.pose.bones:
        pb.rotation_euler = (0.0, 0.0, 0.0)


# ----------------------------------------------------------------------------- pipeline

def sculpt_parts() -> list[dart_model.Part]:
    t0 = time.time()
    parts = dart_model.build_body_parts() + dart_costume.build_costume_parts()
    log(f"sculpted {len(parts)} parts in {time.time() - t0:.1f}s")
    return parts


def run_preview(args: argparse.Namespace) -> None:
    for part in sculpt_parts():
        make_object(part.name, part.verts, part.faces, flat_material(part.slot))
    setup_preview_scene()
    render_views(args.preview_dir, args.tag)
    log("preview rendered")


def run_full(args: argparse.Namespace) -> None:
    parts = sculpt_parts()
    by_slot: dict[str, list[bpy.types.Object]] = {s: [] for s in SLOT_ORDER}
    for part in parts:
        obj = make_object(part.name, part.verts, part.faces, flat_material(part.slot))
        if not part.tags.get("no_decimate"):
            decimate(obj, TRI_BUDGET.get(part.name, part.target_tris))
        recalc_outward(obj)
        assign_weights(obj, part)
        by_slot[part.slot].append(obj)
        log(f"  {part.name:14s} {part.slot:12s} tris={tri_count(obj)}")

    slot_objs = {slot: join(objs, f"Dart_{slot}") for slot, objs in by_slot.items()}
    for slot, obj in slot_objs.items():
        uv_unwrap(obj)
    log("uv unwrapped")

    tex_dir = os.path.join(args.out_dir, "Textures")
    hardware = dart_costume.hardware_boxes()
    final_mats: dict[str, bpy.types.Material] = {}
    for slot in SLOT_ORDER:
        obj = slot_objs[slot]
        src = dart_shaders.leather_source(hardware) if slot == "BrownLeather" else dart_shaders.SLOT_SHADERS[slot][1]
        paint = dart_shaders.build_paint_material(f"Paint_{slot}", slot, src)
        obj.data.materials.clear()
        obj.data.materials.append(paint)
        size = max(128, int(SLOT_TEX_SIZE[slot] * args.tex_scale))
        t0 = time.time()
        paths = dart_shaders.bake_slot(obj, slot, paint, tex_dir, size)
        final = dart_shaders.build_textured_material(slot_material_name(slot), paths)
        obj.data.materials.clear()
        obj.data.materials.append(final)
        final_mats[slot] = final
        log(f"  baked {slot} {size}px in {time.time() - t0:.1f}s")

    body = join([slot_objs[s] for s in SLOT_ORDER], "SKM_Dart")
    log(f"SKM_Dart tris={tri_count(body)} verts={len(body.data.vertices)} "
        f"materials={[m.name for m in body.data.materials]}")

    arm = build_armature()
    bind_to_armature(body, arm)
    glb_path = os.path.join(args.out_dir, "Dart_Authored.glb")
    export_glb(body, arm, glb_path)
    log(f"exported {glb_path}")

    setup_preview_scene()
    render_views(args.preview_dir, args.tag, ["front", "side", "back", "face", "threequarter"])
    pose_test(arm, args.preview_dir, args.tag)
    log("previews rendered")

    for img in bpy.data.images:
        if img.filepath:
            img.filepath = bpy.path.relpath(img.filepath, start=args.out_dir)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(args.out_dir, "Dart.blend"), compress=True,
                                relative_remap=True)
    log("saved Dart.blend")


def main() -> None:
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    ap = argparse.ArgumentParser()
    ap.add_argument("--stage", default="full", choices=("preview", "full"))
    ap.add_argument("--out-dir", default=HERE)
    ap.add_argument("--preview-dir", default=os.path.join(HERE, "Previews"))
    ap.add_argument("--tag", default="Dart")
    ap.add_argument("--tex-scale", type=float, default=1.0)
    args = ap.parse_args(argv)

    reset_scene()
    if args.stage == "preview":
        run_preview(args)
    else:
        run_full(args)


if __name__ == "__main__":
    main()
