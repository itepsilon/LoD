"""Prepares Hunyuan3D-2.1 AI-generated Dart for Unreal Engine 5.8 (headless Blender 4.5+).

Inputs (default: scratch/hy3d_dart or --input-dir):
  - shape.glb                (high-poly Stage 1 AI sculpt for high-to-low normal bake)
  - textured.glb             (40k UV-unwrapped Stage 2 mesh)
  - textured.jpg             (2048² PBR albedo)
  - textured_metallic.jpg    (2048² metallic)
  - textured_roughness.jpg   (2048² roughness)
  - dart_front_rgba.png      (crisp segmented front panel from character sheet for face projection)

Outputs (into Content/SourceArt/Dart/):
  - Textures/T_Dart_Atlas_{BC,N,ORM}.png (2048² PBR maps)
  - Dart_Authored.glb                    (6-slot 21-bone skinned mesh matching BONE_HIERARCHY)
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
    print(f"[prepare_dart] {msg}", flush=True)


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
    # Apply object world transform directly to mesh vertices and clear parents/empties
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


# ----------------------------------------------------------------------------- Cycles bakes (pre-warp!)

def bake_face_projection_and_maps(
    low: bpy.types.Object,
    high: bpy.types.Object,
    front_rgba_path: str,
    albedo_path: str,
    metallic_path: str,
    roughness_path: str,
    tex_dir: str,
    size: int = 2048,
) -> dict[str, str]:
    """Bakes crisp front-projected face onto albedo, high-to-low tangent normals, and packed ORM."""
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.shading_system = False
    scene.render.bake.margin = 16

    co = np.array([v.co[:] for v in low.data.vertices], dtype=np.float64)
    x_min, x_max = float(co[:, 0].min()), float(co[:, 0].max())
    z_min, z_max = float(co[:, 2].min()), float(co[:, 2].max())

    # 1. Inspect front_rgba foreground bbox so orthographic X/Z maps 1:1 to reference pixels
    ref_img = bpy.data.images.load(front_rgba_path)
    ref_px = _pixels(ref_img)
    rh, rw = ref_px.shape[:2]
    ys, xs = np.where(ref_px[:, :, 3] > 0.1)
    u0, u1 = float(xs.min()) / rw, float(xs.max() + 1) / rw
    v0, v1 = float(ys.min()) / rh, float(ys.max() + 1) / rh  # Blender image v=0 is bottom!
    log(f"front_rgba UV bbox: u=[{u0:.4f},{u1:.4f}] v=[{v0:.4f},{v1:.4f}]")

    # Bake Object-Space position + normal maps onto UV (2048²) so we can do exact numpy face projection
    # with smooth feathering and color-match in <2 seconds!
    def bake_emit_expr(name: str, setup_fn) -> np.ndarray:
        mat = bpy.data.materials.new(name)
        mat.use_nodes = True
        nt = mat.node_tree
        nt.nodes.clear()
        out = nt.nodes.new("ShaderNodeOutputMaterial")
        emit = nt.nodes.new("ShaderNodeEmission")
        nt.links.new(emit.outputs["Emission"], out.inputs["Surface"])
        setup_fn(nt, emit)
        img = bpy.data.images.new(name, size, size, alpha=False, float_buffer=True)
        img.colorspace_settings.name = "Non-Color"
        tgt = nt.nodes.new("ShaderNodeTexImage")
        tgt.image = img
        nt.nodes.active = tgt
        low.data.materials.clear()
        low.data.materials.append(mat)
        activate(low)
        scene.cycles.samples = 1
        bpy.ops.object.bake(type="EMIT", margin=16, use_clear=True)
        arr = _pixels(img).copy()
        bpy.data.images.remove(img)
        bpy.data.materials.remove(mat)
        return arr

    # Bake normalized position ((co - min) / (max - min)) into [0..1]
    def setup_pos(nt, emit):
        tc = nt.nodes.new("ShaderNodeTexCoord")
        sep = nt.nodes.new("ShaderNodeSeparateXYZ")
        comb = nt.nodes.new("ShaderNodeCombineXYZ")
        nt.links.new(tc.outputs["Object"], sep.inputs["Vector"])
        for ch, lo, hi in (("X", x_min, x_max), ("Y", -0.5, 0.5), ("Z", z_min, z_max)):
            mr = nt.nodes.new("ShaderNodeMapRange")
            mr.clamp = False
            mr.inputs["From Min"].default_value = lo
            mr.inputs["From Max"].default_value = hi
            nt.links.new(sep.outputs[ch], mr.inputs["Value"])
            nt.links.new(mr.outputs["Result"], comb.inputs[ch])
        nt.links.new(comb.outputs["Vector"], emit.inputs["Color"])

    def setup_nrm(nt, emit):
        geo = nt.nodes.new("ShaderNodeNewGeometry")
        # Map normal [-1,1] -> [0,1]
        vm = nt.nodes.new("ShaderNodeVectorMath")
        vm.operation = "MULTIPLY_ADD"
        vm.inputs[1].default_value = (0.5, 0.5, 0.5)
        vm.inputs[2].default_value = (0.5, 0.5, 0.5)
        nt.links.new(geo.outputs["Normal"], vm.inputs[0])
        nt.links.new(vm.outputs["Vector"], emit.inputs["Color"])

    t0 = time.time()
    pos_uv = bake_emit_expr("BakePos", setup_pos)
    nrm_uv = bake_emit_expr("BakeNrm", setup_nrm) * 2.0 - 1.0
    log(f"baked UV pos/nrm in {time.time()-t0:.1f}s")

    # Load Stage 2 textures in raw 0..1 sRGB byte space (set colorspace BEFORE touching pixels!)
    def load_raw(path: str) -> tuple[bpy.types.Image, np.ndarray]:
        im = bpy.data.images.load(path)
        im.colorspace_settings.name = "Non-Color"
        im.reload()
        return im, _pixels(im).copy()

    ref_img.colorspace_settings.name = "Non-Color"
    ref_img.reload()
    ref_srgb = _pixels(ref_img).copy()
    bc_img, bc_rgba = load_raw(albedo_path)
    met_img, met_rgba = load_raw(metallic_path)
    rgh_img, rgh_rgba = load_raw(roughness_path)
    bc = bc_rgba[..., :3].copy()
    met = met_rgba[..., 0].copy()
    rgh = rgh_rgba[..., 0].copy()

    # Exact orthographic face projection using uniform aspect-ratio scale anchored to face center!
    # In dart_front_rgba.png (1072x1072): nose bridge at u=528/1072=0.4925, eyes z_norm=0.905, lips 0.875, chin 0.858.
    px_raw = x_min + pos_uv[..., 0] * (x_max - x_min)
    pz_norm = pos_uv[..., 2]
    ny = nrm_uv[..., 1]  # Blender -Y is front

    # Exact 3D face center X on the nose bridge / inner face (avoids asymmetric hair pulling median right)
    face_cx_3d = -0.010
    z_offset_2d = 0.012  # aligns 2D eye/nose/lip height cleanly onto 3D eye sockets, nose tip, and chin
    scale_uv_per_m = (v1 - v0) / (z_max - z_min)
    u_face_2d = 528.0 / float(rw)

    u = np.clip(u_face_2d + (px_raw - face_cx_3d) * scale_uv_per_m, 0.0, 0.9999) * (rw - 1)
    v = np.clip(v0 + (pz_norm + z_offset_2d) * (v1 - v0), 0.0, 0.9999) * (rh - 1)
    iu = np.floor(u).astype(np.int32)
    iv = np.floor(v).astype(np.int32)
    fu = (u - iu)[..., None]
    fv = (v - iv)[..., None]
    iu1 = np.minimum(iu + 1, rw - 1)
    iv1 = np.minimum(iv + 1, rh - 1)
    sampled = (
        ref_srgb[iv, iu] * (1 - fu) * (1 - fv)
        + ref_srgb[iv, iu1] * fu * (1 - fv)
        + ref_srgb[iv1, iu] * (1 - fu) * fv
        + ref_srgb[iv1, iu1] * fu * fv
    )

    # Smooth face mask strictly inside the inner face (cheek-to-cheek, chin to lower headband edge)
    dx = (px_raw - face_cx_3d) / 0.048
    dz = (pz_norm - 0.880) / 0.036
    ell = np.sqrt(dx * dx + dz * dz)
    spatial_w = np.clip((1.0 - ell) / 0.25, 0.0, 1.0)
    brow_clip = np.clip((0.913 - pz_norm) / 0.007, 0.0, 1.0)
    facing_w = np.clip((-ny - 0.28) / 0.28, 0.0, 1.0)
    alpha_w = np.clip((sampled[..., 3] - 0.5) / 0.4, 0.0, 1.0)
    face_w = spatial_w * brow_clip * facing_w * alpha_w
    face_w = face_w * face_w * (3.0 - 2.0 * face_w)

    # Blend crisp reference face onto albedo & keep face skin matte/non-metallic
    bc = bc * (1.0 - face_w[..., None]) + sampled[..., :3] * face_w[..., None]
    met = met * (1.0 - face_w)
    rgh = rgh * (1.0 - face_w) + 0.54 * face_w
    log(f"projected crisp front face onto {(face_w > 0.1).sum()} UV texels (face_cx_3d={face_cx_3d:.4f}, mean_bc={bc.mean():.3f})")

    # 2. High-to-low Tangent-Space Normal Map bake (320k shape.glb -> 40k textured.glb)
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
    scene.render.bake.cage_extrusion = 0.03
    scene.render.bake.max_ray_distance = 0.06
    bpy.ops.object.bake(type="NORMAL", normal_space="TANGENT", margin=16, use_clear=True)
    nrm_arr = _pixels(nrm_img)[..., :3].copy()
    log(f"baked 2048px high-to-low normal map in {time.time()-t0:.1f}s")

    # 3. Ambient Occlusion bake on low mesh (32 samples)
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
    orm[..., 1] = np.clip(rgh, 0.16, 0.96)
    orm[..., 2] = np.clip(met, 0.0, 1.0)

    paths = {
        "BC": os.path.join(tex_dir, "T_Dart_Atlas_BC.png"),
        "N": os.path.join(tex_dir, "T_Dart_Atlas_N.png"),
        "ORM": os.path.join(tex_dir, "T_Dart_Atlas_ORM.png"),
    }
    _save_png(bc, paths["BC"], non_color=True)    # bc is already sRGB-encoded values!
    _save_png(nrm_arr, paths["N"], non_color=True)
    _save_png(orm, paths["ORM"], non_color=True)

    for im in (ref_img, bc_img, met_img, rgh_img, nrm_img, ao_img):
        bpy.data.images.remove(im)
    bpy.data.materials.remove(bake_mat)
    return paths


# ----------------------------------------------------------------------------- alignment + 6-slot split

def align_to_ue_rest_pose(obj: bpy.types.Object) -> None:
    """Scales to 190.5 cm, squares torso yaw (+14 deg), grounds feet at Z=0, and gently aligns hands/feet."""
    co = np.array([v.co[:] for v in obj.data.vertices], dtype=np.float64)
    # 1. Convert to UE cm and scale to 190.5 cm height
    h_raw = float(co[:, 2].max() - co[:, 2].min())
    sc = 190.5 / h_raw
    ue = np.stack([co[:, 0], -co[:, 1], co[:, 2] - co[:, 2].min()], axis=1) * sc

    # 2. Measure shoulder yaw from upper arms (Z 136..148) and rotate square to X-axis
    sh_l = ue[(ue[:, 2] > 136) & (ue[:, 2] < 148) & (ue[:, 0] > 16)].mean(0)
    sh_r = ue[(ue[:, 2] > 136) & (ue[:, 2] < 148) & (ue[:, 0] < -16)].mean(0)
    yaw = -math.atan2(sh_l[1] - sh_r[1], sh_l[0] - sh_r[0])
    # Clamp yaw correction conservatively (around +12..18 deg)
    yaw = max(math.radians(-25.0), min(math.radians(25.0), yaw))
    cy, sy = math.cos(yaw), math.sin(yaw)
    cx_t = float(ue[(ue[:, 2] > 100) & (ue[:, 2] < 145) & (np.abs(ue[:, 0]) < 16), 0].mean())
    cy_t = float(ue[(ue[:, 2] > 100) & (ue[:, 2] < 145) & (np.abs(ue[:, 0]) < 16), 1].mean())
    dx, dy = ue[:, 0] - cx_t, ue[:, 1] - cy_t
    ue[:, 0] = dx * cy - dy * sy
    ue[:, 1] = dx * sy + dy * cy
    ue[:, 2] -= ue[:, 2].min()
    log(f"squared torso yaw by {math.degrees(yaw):.1f} deg; bounds={ue.min(0).round(1)}..{ue.max(0).round(1)}")

    # 3. Gentle smooth Gaussian adjustment on arms/legs so hands sit near hand_r/hand_l and feet near foot_r/foot_l
    rest = sbs.build_humanoid_skeleton_ue()

    def reg_mean(z0, z1, x0, x1):
        m = (ue[:, 2] >= z0) & (ue[:, 2] <= z1) & (ue[:, 0] >= x0) & (ue[:, 0] <= x1)
        return ue[m].mean(0) if m.any() else None

    anchors: list[tuple[np.ndarray, np.ndarray, float]] = []
    # Right hand -> hand_r (-28, 10, 88) so weapon_r broadblade sits cleanly in Dart's right hand
    hr = reg_mean(82, 94, -35, -18)
    if hr is not None:
        target = np.array(rest["hand_r"])
        anchors.append((hr, (target - hr) * np.array([1.0, 0.85, 0.8]), 24.0))
    hl = reg_mean(82, 94, 18, 35)
    if hl is not None:
        target = np.array(rest["hand_l"])
        anchors.append((hl, (target - hl) * np.array([1.0, 0.85, 0.8]), 24.0))
    # Feet gentle horizontal centering toward foot_l/foot_r (preserve Z=0 floor!)
    fl = reg_mean(2, 16, 0, 30)
    if fl is not None:
        target = np.array(rest["foot_l"])
        anchors.append((fl, np.array([(target[0] - fl[0]) * 0.65, (target[1] - fl[1]) * 0.55, 0.0]), 30.0))
    fr = reg_mean(2, 16, -30, 0)
    if fr is not None:
        target = np.array(rest["foot_r"])
        anchors.append((fr, np.array([(target[0] - fr[0]) * 0.65, (target[1] - fr[1]) * 0.55, 0.0]), 30.0))

    disp = np.zeros_like(ue)
    for src_pt, delta, sigma in anchors:
        d2 = np.sum((ue - src_pt) ** 2, axis=1)
        w = np.exp(-d2 / (2.0 * sigma * sigma))
        # Gate left/right anchors across midline so legs/arms never pull the opposite limb
        if src_pt[0] > 8.0:
            w *= np.clip((ue[:, 0] - 2.0) / 8.0, 0.0, 1.0)
        elif src_pt[0] < -8.0:
            w *= np.clip((-ue[:, 0] - 2.0) / 8.0, 0.0, 1.0)
        disp += w[:, None] * delta[None, :]
    ue += disp
    ue[:, 2] -= ue[:, 2].min()

    # Write back to Blender mesh coordinates
    bl = to_blender(ue)
    obj.data.vertices.foreach_set("co", bl.ravel())
    obj.data.update()
    log(f"aligned UE bounds: {ue.min(0).round(2)} .. {ue.max(0).round(2)}")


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

        # Slot indices: 0=CrimsonArmor, 1=HairBlonde, 2=HeadbandRed, 3=Skin, 4=DarkCloth, 5=BrownLeather
        if z > 154.0:
            # Head / Hair / Headband / Neck
            if is_red or (y < -10.0 and z < 176.0 and r > g * 1.25):
                slot_idx = 2  # HeadbandRed
            elif z > 174.0 or (y < -2.5 and z > 162.0) or (abs(x) > 7.2 and z > 160.0):
                slot_idx = 1  # HairBlonde
            elif z < 158.0 and (r + g + b) < 0.65:
                slot_idx = 4  # DarkCloth collar
            else:
                slot_idx = 3  # Skin (face / neck)
        elif y < -11.5 and z > 125.0 and abs(x) < 15.0 and (is_red or r > g * 1.3):
            slot_idx = 2  # Trailing HeadbandRed tails behind upper back
        elif x < -17.0 and 80.0 <= z <= 162.0:
            # Bare muscular RIGHT arm (NEVER CrimsonArmor!)
            if z > 104.0:
                slot_idx = 3  # Skin (shoulder/bicep/upper forearm)
            elif z > 84.0:
                slot_idx = 5  # BrownLeather (wrist wrap + fingerless glove)
            else:
                slot_idx = 3  # Skin (exposed fingers)
        elif x > 17.0 and 80.0 <= z <= 162.0:
            # Armored LEFT arm (3-tier pauldron + dark sleeve + vambrace + glove)
            if is_red or z > 132.0:
                slot_idx = 0  # CrimsonArmor
            elif z > 90.0 and (r + g + b) < 0.48:
                slot_idx = 4  # DarkCloth sleeve
            elif z > 85.0:
                slot_idx = 5  # BrownLeather glove
            else:
                slot_idx = 3  # Skin fingers
        elif 106.0 <= z <= 154.0:
            # Torso cuirass / backplate / dark tunic
            slot_idx = 0 if is_red else 4
        elif 85.0 <= z < 106.0:
            # Waist belts & pouches
            slot_idx = 5 if (is_brown or is_bright_warm) else 4
        elif 38.0 <= z < 60.0 and y > 0.0 and is_red:
            # Diamond knee guards
            slot_idx = 0
        elif z < 40.0:
            # Folded-cuff boots
            slot_idx = 5
        else:
            # Cargo trousers / knee straps
            slot_idx = 5 if (40.0 <= z <= 58.0 and is_brown) else 4

        poly.material_index = slot_idx
        counts[slot_idx] += 1

    log("6-slot polygon counts: " + ", ".join(f"{SLOT_ORDER[i]}={counts[i]}" for i in range(6)))


# ----------------------------------------------------------------------------- armature + skinning + export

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


def rig_with_heat_and_fallback(mesh_obj: bpy.types.Object, arm: bpy.types.Object) -> None:
    """Binds mesh to DartRig with anatomical region-gated smooth skinning (zero cross-limb tearing)."""
    mesh_obj.parent = arm
    mod = mesh_obj.modifiers.new("Armature", "ARMATURE")
    mod.object = arm

    me = mesh_obj.data
    n_verts = len(me.vertices)
    deform_bones = [name for name, _ in sbs.BONE_HIERARCHY if name not in ("root", "weapon_r")]
    b2c = {b: i for i, b in enumerate(deform_bones)}
    vgs = [mesh_obj.vertex_groups.get(b) or mesh_obj.vertex_groups.new(name=b) for b in deform_bones]

    co = to_ue_cm(np.array([v.co[:] for v in me.vertices], dtype=np.float64))
    x, y, z = co[:, 0], co[:, 1], co[:, 2]
    w = np.zeros((n_verts, len(deform_bones)), dtype=np.float64)

    def assign_region(mask: np.ndarray, bones: tuple[str, ...], power: float = 6.0) -> None:
        if not mask.any():
            return
        sub_w = dart_rig.distance_weights(co[mask], bones, power=power)
        cols = [b2c[b] for b in bones]
        w[np.ix_(mask, cols)] = sub_w

    # Strict anatomical regions using the measured arm-to-hip/torso gap curves (zero thigh/pocket leakage!)
    is_head = (z >= 153.0) & (np.abs(x) < 19.0)
    arm_l_thresh = np.interp(z, [81.0, 90.0, 98.0, 106.0, 114.0, 126.0, 140.0], [22.8, 23.0, 24.0, 23.4, 19.5, 14.5, 16.0])
    arm_r_thresh = np.interp(z, [81.0, 104.0, 114.0, 126.0, 140.0], [-25.2, -26.2, -22.5, -18.5, -17.0])
    is_arm_l = (~is_head) & (x > arm_l_thresh) & (z >= 81.0) & (z <= 156.0)
    is_arm_r = (~is_head) & (x < arm_r_thresh) & (z >= 81.0) & (z <= 156.0)
    is_leg_l = (~is_head) & (~is_arm_l) & (~is_arm_r) & (z < 92.0) & (x >= 0.0)
    is_leg_r = (~is_head) & (~is_arm_l) & (~is_arm_r) & (z < 92.0) & (x < 0.0)
    is_torso = ~(is_head | is_arm_l | is_arm_r | is_leg_l | is_leg_r)

    # Head: rigid above Z=162, smooth neck blend below
    assign_region(is_head, ("head", "neck_01", "spine_02"), power=5.0)
    high_head = is_head & (z > 161.5)
    w[high_head, :] = 0.0
    w[high_head, b2c["head"]] = 1.0

    # Arms (shoulder zone includes clavicle/spine_02; lower arm & hand strictly arm bones)
    arm_l_upper = is_arm_l & (z >= 132.0)
    arm_l_lower = is_arm_l & (z < 132.0)
    assign_region(arm_l_upper, ("spine_02", "clavicle_l", "upperarm_l"), power=5.0)
    assign_region(arm_l_lower, ("upperarm_l", "lowerarm_l", "hand_l"), power=6.0)

    arm_r_upper = is_arm_r & (z >= 132.0)
    arm_r_lower = is_arm_r & (z < 132.0)
    assign_region(arm_r_upper, ("spine_02", "clavicle_r", "upperarm_r"), power=5.0)
    assign_region(arm_r_lower, ("upperarm_r", "lowerarm_r", "hand_r"), power=6.0)

    # Legs (strictly pelvis/thigh/calf/foot on their own side)
    assign_region(is_leg_l, ("pelvis", "thigh_l", "calf_l", "foot_l"), power=6.0)
    assign_region(is_leg_r, ("pelvis", "thigh_r", "calf_r", "foot_r"), power=6.0)

    # Torso & pelvis
    assign_region(is_torso, ("pelvis", "spine_01", "spine_02", "neck_01", "clavicle_l", "clavicle_r", "thigh_l", "thigh_r"), power=5.5)

    # Smooth along mesh topology edges (4 passes for organic shoulder/hip/knee transitions)
    ed = np.empty(len(me.edges) * 2, dtype=np.int64)
    me.edges.foreach_get("vertices", ed)
    w = dart_rig.smooth_weights(w, ed.reshape(-1, 2), iterations=4)
    w = dart_rig.limit_and_normalize(w, max_influences=4, min_weight=0.01)

    for vg in vgs:
        vg.remove(range(n_verts))
    for j, vg in enumerate(vgs):
        col = w[:, j]
        for vi in np.nonzero(col > 0.0)[0]:
            vg.add([int(vi)], float(col[vi]), "REPLACE")
    log(f"region-gated skin weights assigned: head={int(is_head.sum())} armL={int(is_arm_l.sum())} "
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
    ap.add_argument("--hy3d-dir", required=True)
    ap.add_argument("--front-rgba", required=True)
    ap.add_argument("--out-dir", default=HERE)
    ap.add_argument("--preview-dir", default=os.path.join(HERE, "Previews"))
    ap.add_argument("--tag", default="Dart")
    args = ap.parse_args(argv)

    bpy.ops.wm.read_factory_settings(use_empty=True)
    low = import_single_mesh(os.path.join(args.hy3d_dir, "textured.glb"), "SKM_Dart")
    high = import_single_mesh(os.path.join(args.hy3d_dir, "shape.glb"), "DartHigh")
    log(f"imported low={len(low.data.polygons)} polys, high={len(high.data.polygons)} polys")

    tex_dir = os.path.join(args.out_dir, "Textures")
    paths = bake_face_projection_and_maps(
        low=low,
        high=high,
        front_rgba_path=args.front_rgba,
        albedo_path=os.path.join(args.hy3d_dir, "textured.jpg"),
        metallic_path=os.path.join(args.hy3d_dir, "textured_metallic.jpg"),
        roughness_path=os.path.join(args.hy3d_dir, "textured_roughness.jpg"),
        tex_dir=tex_dir,
        size=2048,
    )
    bpy.data.objects.remove(high, do_unlink=True)

    align_to_ue_rest_pose(low)
    clean_mesh(low)
    assign_six_semantic_slots(low, paths)

    arm = build_armature()
    rig_with_heat_and_fallback(low, arm)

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
