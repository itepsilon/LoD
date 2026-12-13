"""Prepares Hyper3D Rodin textured Dart for Unreal Engine 5.8 (headless Blender 4.5+).

Inputs (--rodin-dir):
  - base.glb               (1M-tri UV-unwrapped Rodin sculpt)
  - texture_diffuse.png    (2048² PBR albedo)
  - texture_metallic.png   (2048² metallic)
  - texture_roughness.png  (2048² roughness)
  - texture_normal.png     (2048² tangent-space normal)

Outputs (into Content/SourceArt/Dart/):
  - Textures/T_Dart_Atlas_{BC,N,ORM}.png (2048² PBR maps, high-to-low normal + AO baked)
  - Dart_Authored.glb                    (6-slot 21-bone skinned ~40k-tri mesh matching BONE_HIERARCHY)
  - Dart.blend                           (editable Blender project)
  - Previews/Dart_{front,side,back,face,threequarter,sheet,pose_threequarter}.png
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

import dart_rig  # noqa: E402
import synth_battle_skeletal as sbs  # noqa: E402

SLOT_ORDER = ("CrimsonArmor", "HairBlonde", "HeadbandRed", "Skin", "DarkCloth", "BrownLeather")


def log(msg: str) -> None:
    print(f"[prepare_rodin_dart] {msg}", flush=True)


def slot_mat_name(slot: str) -> str:
    return sbs.DART_MATERIAL_SLOTS[SLOT_ORDER.index(slot)]


def to_blender(cm: np.ndarray) -> np.ndarray:
    return np.asarray(cm, dtype=np.float64) * np.array([0.01, -0.01, 0.01])


def to_ue_cm(m: np.ndarray) -> np.ndarray:
    return np.asarray(m, dtype=np.float64) * np.array([100.0, -100.0, 100.0])


def activate(obj: bpy.types.Object, others: list[bpy.types.Object] | None = None) -> None:
    if bpy.context.object is not None and bpy.context.object.mode != "OBJECT":
        bpy.ops.object.mode_set(mode="OBJECT")
    bpy.ops.object.select_all(action="DESELECT")
    for o in others or []:
        o.select_set(True)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj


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


# ----------------------------------------------------------------------------- decimation + Cycles bakes

def decimate_mesh(obj: bpy.types.Object, target_tris: int) -> None:
    cur_polys = len(obj.data.polygons)
    t0 = time.time()
    # 1. Weld duplicate/split vertices (preserves loop UVs!) and remove any loose verts
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    loose = [v for v in bm.verts if not v.link_faces]
    if loose:
        bmesh.ops.delete(bm, geom=loose, context="VERTS")
    bm.to_mesh(obj.data)
    bm.free()
    obj.data.update()
    log(f"welded mesh -> {len(obj.data.vertices)} verts, {len(obj.data.polygons)} polys in {time.time()-t0:.1f}s")

    if len(obj.data.polygons) <= target_tris:
        log(f"skip decimate: {len(obj.data.polygons)} <= {target_tris}")
        return

    t1 = time.time()
    ratio = float(target_tris) / float(len(obj.data.polygons))
    activate(obj)
    mod = obj.modifiers.new("Decimate", "DECIMATE")
    mod.decimate_type = "COLLAPSE"
    mod.ratio = ratio
    mod.use_collapse_triangulate = True
    bpy.ops.object.modifier_apply(modifier=mod.name)

    # Remove any degenerate/loose remnants after collapse
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    loose = [v for v in bm.verts if not v.link_faces]
    if loose:
        bmesh.ops.delete(bm, geom=loose, context="VERTS")
    bm.to_mesh(obj.data)
    bm.free()
    obj.data.polygons.foreach_set("use_smooth", np.ones(len(obj.data.polygons), dtype=bool))
    log(f"decimated {cur_polys} -> {len(obj.data.polygons)} polys (verts={len(obj.data.vertices)}) in {time.time()-t1:.1f}s")


def bake_rodin_maps(
    low: bpy.types.Object,
    high: bpy.types.Object,
    rodin_dir: str,
    tex_dir: str,
    size: int = 2048,
) -> dict[str, str]:
    """Bakes high-to-low tangent normals (preserving Rodin's normal detail) + AO, and packs BC/N/ORM."""
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.shading_system = False
    scene.render.bake.margin = 16

    albedo_path = os.path.join(rodin_dir, "texture_diffuse.png")
    metallic_path = os.path.join(rodin_dir, "texture_metallic.png")
    roughness_path = os.path.join(rodin_dir, "texture_roughness.png")
    normal_path = os.path.join(rodin_dir, "texture_normal.png")

    def load_raw(path: str) -> tuple[bpy.types.Image, np.ndarray]:
        im = bpy.data.images.load(path)
        im.colorspace_settings.name = "Non-Color"
        im.reload()
        return im, _pixels(im).copy()

    bc_img, bc_rgba = load_raw(albedo_path)
    met_img, met_rgba = load_raw(metallic_path)
    rgh_img, rgh_rgba = load_raw(roughness_path)
    bc = bc_rgba[..., :3].copy()
    met = met_rgba[..., 0].copy()
    rgh = rgh_rgba[..., 0].copy()

    # Put Rodin's tangent normal map onto `high` so selected-to-active bake captures
    # both the 1M-tri sculpted micro-geometry AND Rodin's fine normal map detail!
    high_mat = bpy.data.materials.new("RodinHighNormal")
    high_mat.use_nodes = True
    hnt = high_mat.node_tree
    hbsdf = hnt.nodes["Principled BSDF"]
    h_nrm_img = bpy.data.images.load(normal_path)
    h_nrm_img.colorspace_settings.name = "Non-Color"
    h_nrm_tex = hnt.nodes.new("ShaderNodeTexImage")
    h_nrm_tex.image = h_nrm_img
    h_nmap = hnt.nodes.new("ShaderNodeNormalMap")
    hnt.links.new(h_nrm_tex.outputs["Color"], h_nmap.inputs["Color"])
    hnt.links.new(h_nmap.outputs["Normal"], hbsdf.inputs["Normal"])
    high.data.materials.clear()
    high.data.materials.append(high_mat)

    # 1. High-to-low Tangent-Space Normal Map bake
    t0 = time.time()
    bake_mat = bpy.data.materials.new("BakeHighLow")
    bake_mat.use_nodes = True
    nt = bake_mat.node_tree
    nrm_img = bpy.data.images.new("T_Dart_Atlas_N", size, size, alpha=False, float_buffer=False)
    nrm_img.colorspace_settings.name = "Non-Color"
    tgt = nt.nodes.new("ShaderNodeTexImage")
    tgt.image = nrm_img
    nt.nodes.active = tgt
    low.data.materials.clear()
    low.data.materials.append(bake_mat)

    high.hide_render = False
    low.hide_render = False
    activate(low, [high])
    scene.cycles.samples = 8
    scene.render.bake.use_selected_to_active = True
    scene.render.bake.cage_extrusion = 0.02
    scene.render.bake.max_ray_distance = 0.05
    bpy.ops.object.bake(type="NORMAL", normal_space="TANGENT", margin=16, use_clear=True)
    nrm_arr = _pixels(nrm_img)[..., :3].copy()
    log(f"baked 2048px high-to-low normal map in {time.time()-t0:.1f}s")

    # 2. Ambient Occlusion bake on low mesh (32 samples)
    t0 = time.time()
    ao_img = bpy.data.images.new("TmpAO", size, size, alpha=False, float_buffer=False)
    ao_img.colorspace_settings.name = "Non-Color"
    tgt.image = ao_img
    scene.render.bake.use_selected_to_active = False
    scene.cycles.samples = 32
    activate(low)
    bpy.ops.object.bake(type="AO", margin=16, use_clear=True)
    ao_arr = _pixels(ao_img)[..., 0].copy()
    log(f"baked 2048px AO in {time.time()-t0:.1f}s")

    # Pack ORM: R = AO (lifted slightly so crevices don't crush black), G = Roughness, B = Metallic
    orm = np.zeros((size, size, 3), dtype=np.float32)
    orm[..., 0] = np.clip(0.35 + 0.65 * ao_arr, 0.0, 1.0)
    orm[..., 1] = np.clip(rgh, 0.14, 0.96)
    orm[..., 2] = np.clip(met, 0.0, 1.0)

    paths = {
        "BC": os.path.join(tex_dir, "T_Dart_Atlas_BC.png"),
        "N": os.path.join(tex_dir, "T_Dart_Atlas_N.png"),
        "ORM": os.path.join(tex_dir, "T_Dart_Atlas_ORM.png"),
    }
    _save_png(bc, paths["BC"], non_color=True)
    _save_png(nrm_arr, paths["N"], non_color=True)
    _save_png(orm, paths["ORM"], non_color=True)

    for im in (bc_img, met_img, rgh_img, h_nrm_img, nrm_img, ao_img):
        bpy.data.images.remove(im)
    bpy.data.materials.remove(high_mat)
    bpy.data.materials.remove(bake_mat)
    return paths


# ----------------------------------------------------------------------------- topology helpers + alignment + 6-slot split

def _mesh_adjacency(me: bpy.types.Mesh) -> tuple[np.ndarray, list[list[int]]]:
    ed = np.empty(len(me.edges) * 2, dtype=np.int64)
    me.edges.foreach_get("vertices", ed)
    edges = ed.reshape(-1, 2)
    adj: list[list[int]] = [[] for _ in range(len(me.vertices))]
    for a, b in edges:
        adj[a].append(b)
        adj[b].append(a)
    return edges, adj


def _bfs_component(adj: list[list[int]], seeds: np.ndarray, allowed: np.ndarray) -> np.ndarray:
    n = len(adj)
    mask = np.zeros(n, dtype=bool)
    if len(seeds) == 0:
        return mask
    q = [int(s) for s in seeds if allowed[s]]
    for s in q:
        mask[s] = True
    while q:
        u = q.pop()
        for v in adj[u]:
            if not mask[v] and allowed[v]:
                mask[v] = True
                q.append(v)
    return mask


def detect_limb_masks_ue(me: bpy.types.Mesh, ue: np.ndarray) -> dict[str, np.ndarray]:
    """Topologically separates both arms (z < 124) and both legs (z < 85) with zero hip/pocket bleed."""
    _, adj = _mesh_adjacency(me)
    x, z = ue[:, 0], ue[:, 2]

    arm_l = _bfs_component(adj, np.nonzero((z > 94.0) & (z < 108.0) & (x > 25.0))[0], z < 124.0)
    arm_r = _bfs_component(adj, np.nonzero((z > 94.0) & (z < 108.0) & (x < -25.0))[0], z < 124.0)
    leg_l = _bfs_component(adj, np.nonzero((z < 20.0) & (x > 3.0))[0], z < 85.0)
    leg_r = _bfs_component(adj, np.nonzero((z < 20.0) & (x < -3.0))[0], z < 85.0)

    # Sanity check: ensure no BFS leaked into the torso/whole mesh
    for name, m, limit in (("arm_l", arm_l, 3500), ("arm_r", arm_r, 3500), ("leg_l", leg_l, 7000), ("leg_r", leg_r, 7000)):
        if m.sum() == 0 or m.sum() > limit:
            raise RuntimeError(f"Limb BFS '{name}' unexpected size {int(m.sum())} (expected 1..{limit})")
    log(
        f"topological limb masks: arm_l={int(arm_l.sum())} arm_r={int(arm_r.sum())} "
        f"leg_l={int(leg_l.sum())} leg_r={int(leg_r.sum())}"
    )
    return {"arm_l": arm_l, "arm_r": arm_r, "leg_l": leg_l, "leg_r": leg_r}


def _smoothstep(e0: float, e1: float, x: np.ndarray) -> np.ndarray:
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def align_to_ue_rest_pose(obj: bpy.types.Object) -> dict[str, np.ndarray]:
    """Scales to 190.5 cm, squares body yaw, centers pelvis, and aligns each limb onto its bones cleanly."""
    me = obj.data
    co = np.array([v.co[:] for v in me.vertices], dtype=np.float64)
    h_raw = float(co[:, 2].max() - co[:, 2].min())
    sc = 190.5 / h_raw
    ue = np.stack([co[:, 0], -co[:, 1], co[:, 2] - co[:, 2].min()], axis=1) * sc

    # 1. Detect clean topological limb masks BEFORE any alignment
    limbs = detect_limb_masks_ue(me, ue)

    # 2. Measure true body yaw from symmetric ribs + knees + feet (immune to asymmetric left pauldron)
    yaw_samples = []
    for z0, z1, xabs in ((112, 126, 8), (44, 52, 6), (2, 14, 6)):
        ml = (ue[:, 2] >= z0) & (ue[:, 2] <= z1) & (ue[:, 0] > xabs)
        mr = (ue[:, 2] >= z0) & (ue[:, 2] <= z1) & (ue[:, 0] < -xabs)
        if ml.any() and mr.any():
            l_pt, r_pt = ue[ml].mean(0), ue[mr].mean(0)
            yaw_samples.append(-math.atan2(l_pt[1] - r_pt[1], l_pt[0] - r_pt[0]))
    yaw = float(np.median(yaw_samples)) if yaw_samples else 0.0
    yaw = max(math.radians(-24.0), min(math.radians(24.0), yaw))
    cy, sy = math.cos(yaw), math.sin(yaw)

    # Center X/Y on torso/pelvis core (excluding arms)
    core = (~limbs["arm_l"]) & (~limbs["arm_r"]) & (ue[:, 2] >= 90.0) & (ue[:, 2] <= 140.0)
    cx_t = float(ue[core, 0].mean())
    cy_t = float(ue[core, 1].mean())
    dx, dy = ue[:, 0] - cx_t, ue[:, 1] - cy_t
    ue[:, 0] = dx * cy - dy * sy
    ue[:, 1] = dx * sy + dy * cy

    # Re-center X on pelvis midline (between leg_l and leg_r inner thighs) and Y on pelvis core
    pelvis_m = (~limbs["arm_l"]) & (~limbs["arm_r"]) & (ue[:, 2] >= 92.0) & (ue[:, 2] <= 102.0)
    if pelvis_m.any():
        ue[:, 0] -= float(ue[pelvis_m, 0].mean())
        ue[:, 1] -= float(ue[pelvis_m, 1].mean())
    ue[:, 2] -= ue[:, 2].min()

    # Raw Rodin head already faces forward (0 deg); counter-rotate head smoothly above neck
    # so squaring the contrapposto lower body doesn't turn his face sideways.
    head_core = (ue[:, 2] >= 158.0) & (ue[:, 2] <= 174.0) & (np.abs(ue[:, 0]) < 10.0) & (ue[:, 1] > -12.0)
    if head_core.any() and abs(yaw) > math.radians(2.0):
        hcx = float(ue[head_core, 0].mean())
        hcy = float(ue[head_core, 1].mean())
        head_yaw = -yaw * 0.85
        hw = _smoothstep(150.0, 160.0, ue[:, 2])
        hc = np.cos(head_yaw * hw)
        hs = np.sin(head_yaw * hw)
        hx = ue[:, 0] - hcx
        hy = ue[:, 1] - hcy
        ue[:, 0] = hcx + hx * hc - hy * hs
        ue[:, 1] = hcy + hx * hs + hy * hc
        log(f"counter-rotated head by {math.degrees(head_yaw):+.1f} deg around ({hcx:+.1f},{hcy:+.1f})")

    log(f"squared body yaw by {math.degrees(yaw):+.2f} deg; bounds={ue.min(0).round(1)}..{ue.max(0).round(1)}")

    # 3. Limb-isolated rest-pose alignment (zero cross-limb distortion!)
    rest = sbs.build_humanoid_skeleton_ue()

    # Legs: align knee center to calf_{l,r} and foot center to foot_{l,r} smoothly along each leg only
    for side in ("l", "r"):
        lm = limbs[f"leg_{side}"]
        z_leg = ue[lm, 2]
        knee_m = lm & (ue[:, 2] >= 44.0) & (ue[:, 2] <= 52.0)
        foot_m = lm & (ue[:, 2] >= 2.0) & (ue[:, 2] <= 14.0)
        if knee_m.any() and foot_m.any():
            kc = ue[knee_m].mean(0)
            fc = ue[foot_m].mean(0)
            dk = np.array(rest[f"calf_{side}"]) - kc
            df = np.array(rest[f"foot_{side}"]) - fc
            # Piecewise smooth XY shift: 0 at hip (z=85) -> dk at knee (z=48) -> df at foot (z=8)
            z_knots = np.array([0.0, 8.0, 48.0, 74.0, 85.0])
            dx_knots = np.array([df[0], df[0], dk[0], dk[0] * 0.35, 0.0])
            dy_knots = np.array([df[1], df[1], dk[1], dk[1] * 0.35, 0.0])
            ue[lm, 0] += np.interp(z_leg, z_knots, dx_knots)
            ue[lm, 1] += np.interp(z_leg, z_knots, dy_knots)
            log(f"leg_{side} aligned: knee_delta=({dk[0]:+.1f},{dk[1]:+.1f}) foot_delta=({df[0]:+.1f},{df[1]:+.1f})")

    # Arms: align elbow & hand cleanly onto lowerarm_{l,r} and hand_{l,r} along each arm only
    for side in ("l", "r"):
        am = limbs[f"arm_{side}"]
        z_arm = ue[am, 2]
        elbow_m = am & (ue[:, 2] >= 110.0) & (ue[:, 2] <= 118.0)
        hand_m = am & (ue[:, 2] >= 86.0) & (ue[:, 2] <= 96.0)
        if elbow_m.any() and hand_m.any():
            ec = ue[elbow_m].mean(0)
            hc = ue[hand_m].mean(0)
            de = (np.array(rest[f"lowerarm_{side}"]) - ec) * np.array([0.75, 0.75, 0.0])
            dh = (np.array(rest[f"hand_{side}"]) - hc) * np.array([0.95, 0.95, 0.85])
            z_knots = np.array([75.0, 88.0, 114.0, 124.0])
            for axis in range(3):
                d_knots = np.array([dh[axis], dh[axis], de[axis], 0.0])
                ue[am, axis] += np.interp(z_arm, z_knots, d_knots)
            log(f"arm_{side} aligned: hand_measured={hc.round(1)} -> target={np.array(rest[f'hand_{side}']).round(1)}")

    ue[:, 2] -= ue[:, 2].min()

    bl = to_blender(ue)
    me.vertices.foreach_set("co", bl.ravel())
    me.update()
    log(f"aligned UE bounds: {ue.min(0).round(2)} .. {ue.max(0).round(2)}")
    return limbs


def build_atlas_material(name: str, paths: dict[str, str]) -> bpy.types.Material:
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


def assign_six_semantic_slots(obj: bpy.types.Object, paths: dict[str, str]) -> None:
    """Assigns every polygon into one of the 6 DART_MATERIAL_SLOTS using UV albedo + 3D region."""
    bc_tmp = bpy.data.images.load(paths["BC"], check_existing=False)
    bc_tmp.colorspace_settings.name = "Non-Color"
    bc_tmp.reload()
    bc = _pixels(bc_tmp)[..., :3].copy()
    bh, bw = bc.shape[:2]
    bpy.data.images.remove(bc_tmp)

    me = obj.data
    me.materials.clear()
    for slot in SLOT_ORDER:
        me.materials.append(build_atlas_material(slot_mat_name(slot), paths))

    uv_layer = me.uv_layers.active.data
    verts_ue = to_ue_cm(np.array([v.co[:] for v in me.vertices], dtype=np.float64))

    counts = [0] * 6
    for poly in me.polygons:
        c = verts_ue[list(poly.vertices)].mean(axis=0)
        x, y, z = float(c[0]), float(c[1]), float(c[2])
        uvs = np.array([uv_layer[li].uv[:] for li in poly.loop_indices])
        um = int(np.clip(uvs[:, 0].mean(), 0.0, 0.9999) * (bw - 1))
        vm = int(np.clip(uvs[:, 1].mean(), 0.0, 0.9999) * (bh - 1))
        r, g, b = float(bc[vm, um, 0]), float(bc[vm, um, 1]), float(bc[vm, um, 2])
        is_red = (r > 0.14) and (r > g * 1.45) and (r > b * 1.45)
        is_bright_warm = (r > 0.30) and (g > 0.18) and (r > b * 1.35)
        is_brown = (r > 0.12) and (r > b * 1.25) and (g > b * 1.05) and not is_red

        if z > 154.0:
            if is_red or (y < -10.0 and z < 176.0 and r > g * 1.25):
                slot_idx = 2  # HeadbandRed
            elif z > 174.0 or (y < -2.5 and z > 162.0) or (abs(x) > 7.2 and z > 160.0):
                slot_idx = 1  # HairBlonde
            elif z < 158.0 and (r + g + b) < 0.65:
                slot_idx = 4  # DarkCloth collar
            else:
                slot_idx = 3  # Skin
        elif y < -11.5 and z > 125.0 and abs(x) < 18.0 and (is_red or r > g * 1.3):
            slot_idx = 2  # Trailing HeadbandRed tails behind upper back
        elif x < -17.0 and 80.0 <= z <= 162.0:
            if z > 104.0:
                slot_idx = 3
            elif z > 84.0:
                slot_idx = 5
            else:
                slot_idx = 3
        elif x > 17.0 and 80.0 <= z <= 162.0:
            if is_red or z > 132.0:
                slot_idx = 0
            elif z > 90.0 and (r + g + b) < 0.48:
                slot_idx = 4
            elif z > 85.0:
                slot_idx = 5
            else:
                slot_idx = 3
        elif 106.0 <= z <= 154.0:
            slot_idx = 0 if is_red else 4
        elif 85.0 <= z < 106.0:
            slot_idx = 5 if (is_brown or is_bright_warm) else 4
        elif 38.0 <= z < 60.0 and y > 0.0 and is_red:
            slot_idx = 0
        elif z < 40.0:
            slot_idx = 5
        else:
            slot_idx = 5 if (40.0 <= z <= 58.0 and is_brown) else 4

        poly.material_index = slot_idx
        counts[slot_idx] += 1

    log("6-slot polygon counts: " + ", ".join(f"{SLOT_ORDER[i]}={counts[i]}" for i in range(6)))


# ----------------------------------------------------------------------------- armature + automatic gap skinning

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
    leaf_dir = {"head": (0, 0, 0.14), "hand_l": (0, -0.04, -0.12), "hand_r": (0, -0.04, -0.12),
                "foot_l": (0, -0.12, -0.04), "foot_r": (0, -0.12, -0.04), "weapon_r": (0, -0.1, 0)}
    preferred = {"root": "pelvis", "pelvis": "spine_01", "spine_02": "neck_01"}
    for name, parent in sbs.BONE_HIERARCHY:
        eb = data.edit_bones.new(name)
        head = to_blender(np.array(rest[name]))
        kid = preferred.get(name) or (children.get(name, [None])[0])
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


def rig_with_heat_and_fallback(mesh_obj: bpy.types.Object, arm: bpy.types.Object, limbs: dict[str, np.ndarray]) -> None:
    """Binds mesh to DartRig using exact topological 4-limb masks (zero cross-limb pulling)."""
    mesh_obj.parent = arm
    mod = mesh_obj.modifiers.new("Armature", "ARMATURE")
    mod.object = arm

    me = mesh_obj.data
    n_verts = len(me.vertices)
    deform_bones = [name for name, _ in sbs.BONE_HIERARCHY if name not in ("root", "weapon_r")]
    b2c = {b: i for i, b in enumerate(deform_bones)}
    vgs = [mesh_obj.vertex_groups.get(b) or mesh_obj.vertex_groups.new(name=b) for b in deform_bones]

    co = to_ue_cm(np.array([v.co[:] for v in me.vertices], dtype=np.float64))
    x, _y, z = co[:, 0], co[:, 1], co[:, 2]
    w = np.zeros((n_verts, len(deform_bones)), dtype=np.float64)

    def assign_region(mask: np.ndarray, bones: tuple[str, ...], power: float = 6.0) -> None:
        if not mask.any():
            return
        sub_w = dart_rig.distance_weights(co[mask], bones, power=power)
        cols = [b2c[b] for b in bones]
        w[np.ix_(mask, cols)] = sub_w

    # Re-detect limb masks on cleaned mesh (in case clean_mesh dissolved any degenerate vertex)
    if len(limbs["arm_l"]) != n_verts:
        limbs = detect_limb_masks_ue(me, co)

    is_head = (z >= 153.0) & (np.abs(x) < 19.0)
    # Below z=124: ONLY topological arm components! Above z=124: deltoid/pauldron shoulder caps.
    is_arm_l = (~is_head) & (limbs["arm_l"] | ((z >= 124.0) & (z <= 156.0) & (x > 16.0)))
    is_arm_r = (~is_head) & (limbs["arm_r"] | ((z >= 124.0) & (z <= 156.0) & (x < -16.0)))
    # Below z=85: ONLY topological leg components! Upper thigh band (85..92) split cleanly at centered x=0.
    is_leg_l = (~is_head) & (~is_arm_l) & (~is_arm_r) & (limbs["leg_l"] | ((z >= 85.0) & (z < 92.0) & (x >= 0.0)))
    is_leg_r = (~is_head) & (~is_arm_l) & (~is_arm_r) & (limbs["leg_r"] | ((z >= 85.0) & (z < 92.0) & (x < 0.0)))
    is_torso = ~(is_head | is_arm_l | is_arm_r | is_leg_l | is_leg_r)

    assign_region(is_head, ("head", "neck_01", "spine_02"), power=5.0)
    high_head = is_head & (z > 161.5)
    w[high_head, :] = 0.0
    w[high_head, b2c["head"]] = 1.0

    arm_l_upper = is_arm_l & (z >= 122.0)
    arm_l_lower = is_arm_l & (z < 122.0)
    assign_region(arm_l_upper, ("spine_02", "clavicle_l", "upperarm_l"), power=4.5)
    assign_region(arm_l_lower, ("upperarm_l", "lowerarm_l", "hand_l"), power=6.0)

    arm_r_upper = is_arm_r & (z >= 122.0)
    arm_r_lower = is_arm_r & (z < 122.0)
    assign_region(arm_r_upper, ("spine_02", "clavicle_r", "upperarm_r"), power=4.5)
    assign_region(arm_r_lower, ("upperarm_r", "lowerarm_r", "hand_r"), power=6.0)

    assign_region(is_leg_l, ("pelvis", "thigh_l", "calf_l", "foot_l"), power=5.5)
    assign_region(is_leg_r, ("pelvis", "thigh_r", "calf_r", "foot_r"), power=5.5)
    assign_region(is_torso, ("pelvis", "spine_01", "spine_02", "neck_01", "clavicle_l", "clavicle_r", "thigh_l", "thigh_r"), power=5.0)

    # Region-safe weight smoothing: keep legs isolated and hanging forearms/hands (< 116 cm)
    # isolated from hips/pouches, while smoothing cleanly across the armpit crease (z ~ 120..132 cm).
    edges, _ = _mesh_adjacency(me)
    ea, eb = edges[:, 0], edges[:, 1]
    cross_leg = (is_leg_l[ea] & is_leg_r[eb]) | (is_leg_r[ea] & is_leg_l[eb])
    arm_any = is_arm_l | is_arm_r
    cross_arm_low = (arm_any[ea] != arm_any[eb]) & (np.minimum(z[ea], z[eb]) < 116.0)
    safe_edges = edges[~(cross_leg | cross_arm_low)]
    w = dart_rig.smooth_weights(w, safe_edges, iterations=6)
    # Keep skull/hair/headband rigidly pinned to head bone after smoothing
    w[high_head, :] = 0.0
    w[high_head, b2c["head"]] = 1.0
    w = dart_rig.limit_and_normalize(w, max_influences=4, min_weight=0.01)

    for vg in vgs:
        vg.remove(range(n_verts))
    for j, vg in enumerate(vgs):
        col = w[:, j]
        for vi in np.nonzero(col > 0.0)[0]:
            vg.add([int(vi)], float(col[vi]), "REPLACE")
    log(f"topological skin weights assigned: head={int(is_head.sum())} armL={int(is_arm_l.sum())} "
        f"armR={int(is_arm_r.sum())} legL={int(is_leg_l.sum())} legR={int(is_leg_r.sum())} torso={int(is_torso.sum())}")


def clean_mesh(obj: bpy.types.Object) -> None:
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=1e-6)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(obj.data)
    bm.free()
    obj.data.polygons.foreach_set("use_smooth", np.ones(len(obj.data.polygons), dtype=bool))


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
    bg.inputs["Color"].default_value = (0.30, 0.28, 0.28, 1.0)
    bg.inputs["Strength"].default_value = 0.85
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

    add_light("Key", 3.2, (52, 0, -32), 0.25)
    add_light("Fill", 1.1, (70, 0, 140), 0.6)
    add_light("Rim", 2.2, (105, 0, 175), 0.15)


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
    for name in views or ["front", "side", "back", "face", "threequarter"]:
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
        out.filepath_raw = os.path.join(out_dir, f"{tag}_sheet.png")
        out.file_format = "PNG"
        out.save()
        bpy.data.images.remove(out)
    return paths


def pose_test(arm: bpy.types.Object, out_dir: str, tag: str) -> None:
    activate(arm)
    bpy.ops.object.mode_set(mode="POSE")
    poses = {
        "upperarm_l": (0, -55, 0), "lowerarm_l": (-45, 0, 0), "upperarm_r": (-35, 18, 0),
        "lowerarm_r": (-65, 0, 0), "thigh_r": (-35, 0, 0), "calf_r": (55, 0, 0),
        "thigh_l": (18, 0, 0), "head": (0, 0, 20), "spine_02": (8, 0, 8),
    }
    for name, (rx, ry, rz) in poses.items():
        pb = arm.pose.bones[name]
        pb.rotation_mode = "XYZ"
        pb.rotation_euler = tuple(math.radians(a) for a in (rx, ry, rz))
    bpy.ops.object.mode_set(mode="OBJECT")
    render_views(out_dir, f"{tag}_pose", ["threequarter"])
    for pb in arm.pose.bones:
        pb.rotation_euler = (0.0, 0.0, 0.0)


# ----------------------------------------------------------------------------- main

def main() -> None:
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    ap = argparse.ArgumentParser()
    ap.add_argument("--rodin-dir", required=True)
    ap.add_argument("--out-dir", default=HERE)
    ap.add_argument("--preview-dir", default=os.path.join(HERE, "Previews"))
    ap.add_argument("--tag", default="Dart")
    ap.add_argument("--target-tris", type=int, default=40000)
    ap.add_argument("--reuse-textures", action="store_true")
    args = ap.parse_args(argv)

    bpy.ops.wm.read_factory_settings(use_empty=True)
    high = import_single_mesh(os.path.join(args.rodin_dir, "base.glb"), "DartHigh")
    low = high.copy()
    low.data = high.data.copy()
    low.name = "SKM_Dart"
    low.data.name = "SKM_Dart"
    bpy.context.scene.collection.objects.link(low)
    log(f"imported high={len(high.data.polygons)} polys")

    decimate_mesh(low, args.target_tris)

    tex_dir = os.path.join(args.out_dir, "Textures")
    if args.reuse_textures:
        paths = {
            "BC": os.path.join(tex_dir, "T_Dart_Atlas_BC.png"),
            "N": os.path.join(tex_dir, "T_Dart_Atlas_N.png"),
            "ORM": os.path.join(tex_dir, "T_Dart_Atlas_ORM.png"),
        }
        log("reusing existing T_Dart_Atlas_{BC,N,ORM}.png")
    else:
        paths = bake_rodin_maps(
            low=low,
            high=high,
            rodin_dir=args.rodin_dir,
            tex_dir=tex_dir,
            size=2048,
        )
    bpy.data.objects.remove(high, do_unlink=True)

    limbs = align_to_ue_rest_pose(low)
    clean_mesh(low)
    assign_six_semantic_slots(low, paths)

    arm = build_armature()
    rig_with_heat_and_fallback(low, arm, limbs)

    glb_path = os.path.join(args.out_dir, "Dart_Authored.glb")
    export_glb(low, arm, glb_path)
    log(f"exported {glb_path}")

    setup_preview_scene()
    render_views(args.preview_dir, args.tag)
    pose_test(arm, args.preview_dir, args.tag)
    log("previews rendered")

    for img in bpy.data.images:
        if img.filepath:
            img.filepath = bpy.path.relpath(img.filepath, start=args.out_dir)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(args.out_dir, "Dart.blend"), compress=True,
                                relative_remap=True)
    log("saved Dart.blend")


if __name__ == "__main__":
    main()
