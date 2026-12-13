"""Normalizes a Hyper3D Rodin PBR .glb hero asset for Unreal Engine 5.8 (headless Blender 4.5+).

Usage:
    /Applications/Blender.app/Contents/MacOS/Blender --background --python \
        Content/SourceArt/Seles/prepare_seles_hero_asset.py -- \
        --input-glb <path> --out-name SM_Seles_ManorHouse --tex-prefix T_Seles_Manor \
        --target-tris 20000 --target-height-m 9.5 [--yaw-deg 0] [--sink-m 0] [--ao-floor 0.48] [--bake-ember-mask]

Outputs:
    Content/SourceArt/Seles/Meshes/<out-name>.glb
    Content/SourceArt/Seles/Textures/<tex-prefix>_{BC,N,ORM}.png  (2048x2048)
    Content/SourceArt/Seles/Previews/<out-name>_preview.png       (2-panel turnaround)
"""
from __future__ import annotations

import argparse
import math
import os
import sys
import time

import bmesh
import bpy
import mathutils
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))


def log(msg: str) -> None:
    print(f"[prepare_seles_hero] {msg}", flush=True)


def activate(obj: bpy.types.Object, others: list[bpy.types.Object] | None = None) -> None:
    if bpy.context.object is not None and bpy.context.object.mode != "OBJECT":
        bpy.ops.object.mode_set(mode="OBJECT")
    bpy.ops.object.select_all(action="DESELECT")
    for other in others or []:
        other.select_set(True)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj


def _pixels(img: bpy.types.Image) -> np.ndarray:
    buf = np.empty(img.size[0] * img.size[1] * 4, dtype=np.float32)
    img.pixels.foreach_get(buf)
    return buf.reshape(img.size[1], img.size[0], 4)


def _read_image_resized(img: bpy.types.Image, size: int) -> np.ndarray:
    img.colorspace_settings.name = "Non-Color"
    if img.size[0] != size or img.size[1] != size:
        img.scale(size, size)
    return _pixels(img)[..., :3].copy()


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


def _clear_custom_normals(obj: bpy.types.Object) -> None:
    activate(obj)
    if obj.data.has_custom_normals:
        bpy.ops.mesh.customdata_custom_splitnormals_clear()


def import_and_normalize_mesh(path: str, name: str) -> bpy.types.Object:
    """Imports a glTF/GLB, normalizes UV layer names, joins multiple meshes, and clears custom split normals."""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=path)
    added = [o for o in bpy.data.objects if o not in before]
    meshes = [o for o in added if o.type == "MESH"]
    if not meshes:
        raise RuntimeError(f"No mesh found in {path}")

    for m in meshes:
        mat_w = m.matrix_world.copy()
        m.parent = None
        m.matrix_world = mat_w
        if m.data.users > 1:
            m.data = m.data.copy()
        if m.data.uv_layers:
            m.data.uv_layers[0].name = "UVMap"
        _clear_custom_normals(m)
        activate(m)
        bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)

    obj = meshes[0]
    if len(meshes) > 1:
        activate(obj, meshes[1:])
        bpy.ops.object.join()

    for o in added:
        if o != obj and o.name in bpy.data.objects:
            bpy.data.objects.remove(o, do_unlink=True)

    obj.name = name
    obj.data.name = name
    for p in obj.data.polygons:
        p.use_smooth = True
    return obj


def transform_to_metric_target(
    obj: bpy.types.Object,
    yaw_deg: float,
    target_height_m: float | None,
    target_width_m: float | None,
    sink_m: float,
    scale_y: float = 1.0,
    compress_below_z: float | None = None,
    compress_below_factor: float = 1.0,
) -> tuple[np.ndarray, np.ndarray]:
    """Rotates around Z, uniformly scales to target height or width, centers XY, and grounds bottom at Z = -sink_m."""
    me = obj.data
    co = np.empty(len(me.vertices) * 3, dtype=np.float64)
    me.vertices.foreach_get("co", co)
    co = co.reshape(-1, 3)

    if abs(yaw_deg) > 1e-6:
        rad = math.radians(yaw_deg)
        c, s = math.cos(rad), math.sin(rad)
        x_rot = co[:, 0] * c - co[:, 1] * s
        y_rot = co[:, 0] * s + co[:, 1] * c
        co[:, 0] = x_rot
        co[:, 1] = y_rot

    mins = co.min(axis=0)
    maxs = co.max(axis=0)
    if target_width_m is not None:
        span = float(maxs[0] - mins[0])
        scale = target_width_m / max(span, 1e-4)
    elif target_height_m is not None:
        span = float(maxs[2] - mins[2])
        scale = target_height_m / max(span, 1e-4)
    else:
        raise ValueError("Either --target-height-m or --target-width-m must be provided")

    cx = 0.5 * (mins[0] + maxs[0])
    cy = 0.5 * (mins[1] + maxs[1])
    z_min = mins[2]

    co[:, 0] = (co[:, 0] - cx) * scale
    co[:, 1] = (co[:, 1] - cy) * scale * scale_y
    co[:, 2] = (co[:, 2] - z_min) * scale

    if compress_below_z is not None and compress_below_factor < 1.0:
        below = co[:, 2] < compress_below_z
        co[below, 2] = compress_below_z - (compress_below_z - co[below, 2]) * compress_below_factor
        co[:, 2] -= co[:, 2].min()

    co[:, 2] -= sink_m

    me.vertices.foreach_set("co", co.ravel())
    me.update()
    bmin = co.min(axis=0)
    bmax = co.max(axis=0)
    log(
        f"scaled '{obj.name}' (scale={scale:.4f}, yaw={yaw_deg:.1f} deg, sink={sink_m:.3f}m): "
        f"bounds={bmin.round(3)}..{bmax.round(3)}, size={(bmax - bmin).round(3)}"
    )
    return bmin, bmax


def reground_mesh(obj: bpy.types.Object, sink_m: float) -> None:
    """Re-grounds bottom vertex precisely to Z = -sink_m after decimation."""
    me = obj.data
    co = np.empty(len(me.vertices) * 3, dtype=np.float64)
    me.vertices.foreach_get("co", co)
    co = co.reshape(-1, 3)
    co[:, 2] -= float(co[:, 2].min()) + sink_m
    me.vertices.foreach_set("co", co.ravel())
    me.update()


def _trace_tex_image(socket: bpy.types.NodeSocket, visited: set[int] | None = None) -> bpy.types.Image | None:
    if not socket.is_linked:
        return None
    if visited is None:
        visited = set()
    node = socket.links[0].from_node
    if id(node) in visited:
        return None
    visited.add(id(node))
    if node.type == "TEX_IMAGE" and node.image is not None:
        return node.image
    for inp in node.inputs:
        img = _trace_tex_image(inp, visited)
        if img is not None:
            return img
    return None


def find_rodin_pbr_images(obj: bpy.types.Object) -> tuple[bpy.types.Image, bpy.types.Image | None, bpy.types.Image | None]:
    """Resolves BaseColor, MetallicRoughness, and Normal images from material node links or image names."""
    bc_img = mr_img = n_img = None
    for mat in obj.data.materials:
        if mat is None or not mat.use_nodes:
            continue
        for node in mat.node_tree.nodes:
            if node.type == "BSDF_PRINCIPLED":
                bc_img = bc_img or _trace_tex_image(node.inputs["Base Color"])
                mr_img = mr_img or _trace_tex_image(node.inputs["Roughness"]) or _trace_tex_image(node.inputs["Metallic"])
                n_img = n_img or _trace_tex_image(node.inputs["Normal"])

    for im in bpy.data.images:
        lname = im.name.lower()
        if n_img is None and "normal" in lname:
            n_img = im
        elif bc_img is None and any(k in lname for k in ("diffuse", "albedo", "basecolor", "base_color")):
            bc_img = im
        elif mr_img is None and any(k in lname for k in ("metallic", "roughness", "orm")):
            mr_img = im

    if bc_img is None:
        raise RuntimeError(f"Could not find BaseColor image; available={[i.name for i in bpy.data.images]}")
    return bc_img, mr_img, n_img


def extract_and_bake_pbr(
    low: bpy.types.Object,
    high: bpy.types.Object,
    tex_dir: str,
    tex_prefix: str,
    size: int = 2048,
    bake_ember_mask: bool = False,
    ao_floor: float = 0.48,
) -> dict[str, str]:
    """Extracts Rodin PBR textures at 2048x2048, bakes clean Cycles AO on `low`, and writes BC/N/ORM PNGs."""
    bc_img, mr_img, n_img = find_rodin_pbr_images(high)

    bc_arr = _read_image_resized(bc_img, size)
    if mr_img is not None:
        mr_arr = _read_image_resized(mr_img, size)
        rgh_arr = mr_arr[..., 1].copy()
        met_arr = mr_arr[..., 2].copy()
    else:
        rgh_arr = np.full((size, size), 0.78, dtype=np.float32)
        met_arr = np.zeros((size, size), dtype=np.float32)

    if n_img is not None:
        nrm_arr = _read_image_resized(n_img, size)
    else:
        nrm_arr = np.empty((size, size, 3), dtype=np.float32)
        nrm_arr[..., 0] = 0.5
        nrm_arr[..., 1] = 0.5
        nrm_arr[..., 2] = 1.0

    # Cycles 2K AO bake on `low` only (hide `high` so there is zero self-intersection shadow!)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.shading_system = False
    scene.cycles.samples = 20
    scene.render.bake.margin = 16
    scene.render.bake.use_selected_to_active = False
    if scene.world is None:
        scene.world = bpy.data.worlds.new("BakeWorld")
    if hasattr(scene.world, "light_settings"):
        scene.world.light_settings.distance = 2.5

    bake_mat = bpy.data.materials.new("BakeMat")
    bake_mat.use_nodes = True
    nt = bake_mat.node_tree
    ao_out = bpy.data.images.new("TmpAO", size, size, alpha=False, float_buffer=False)
    ao_out.colorspace_settings.name = "Non-Color"
    tgt = nt.nodes.new("ShaderNodeTexImage")
    tgt.image = ao_out
    nt.nodes.active = tgt
    low.data.materials.clear()
    low.data.materials.append(bake_mat)

    t0 = time.time()
    high.hide_render = True
    low.hide_render = False
    activate(low)
    bpy.ops.object.bake(type="AO", margin=16, use_clear=True)
    ao_arr = _pixels(ao_out)[..., 0].copy()
    log(f"baked 2048px AO for '{tex_prefix}' in {time.time() - t0:.1f}s")

    orm_arr = np.zeros((size, size, 3), dtype=np.float32)
    orm_arr[..., 0] = np.clip(ao_floor + (1.0 - ao_floor) * ao_arr, 0.0, 1.0)
    orm_arr[..., 1] = np.clip(rgh_arr, 0.14, 0.96)
    orm_arr[..., 2] = np.clip(met_arr, 0.0, 1.0)

    if bake_ember_mask:
        # Bake a 3D procedural ember & scorch char mask via Cycles EMIT using local object geometry
        # R = ember intensity inside hearth & collapsed roof cavity, G = scorch/char darkening around roof hole
        ember_mat = bpy.data.materials.new("EmberBakeMat")
        ember_mat.use_nodes = True
        ent = ember_mat.node_tree
        ent.nodes.clear()

        geom = ent.nodes.new("ShaderNodeNewGeometry")
        sep_pos = ent.nodes.new("ShaderNodeSeparateXYZ")
        sep_nrm = ent.nodes.new("ShaderNodeSeparateXYZ")
        ent.links.new(geom.outputs["Position"], sep_pos.inputs["Vector"])
        ent.links.new(geom.outputs["Normal"], sep_nrm.inputs["Vector"])

        def _range_mask(coord_sock, lo: float, hi: float, feather: float):
            r_lo = ent.nodes.new("ShaderNodeMapRange")
            r_lo.clamp = True
            r_lo.inputs["From Min"].default_value = lo - feather
            r_lo.inputs["From Max"].default_value = lo + feather
            ent.links.new(coord_sock, r_lo.inputs["Value"])

            r_hi = ent.nodes.new("ShaderNodeMapRange")
            r_hi.clamp = True
            r_hi.inputs["From Min"].default_value = hi - feather
            r_hi.inputs["From Max"].default_value = hi + feather
            r_hi.inputs["To Min"].default_value = 1.0
            r_hi.inputs["To Max"].default_value = 0.0
            ent.links.new(coord_sock, r_hi.inputs["Value"])

            mul = ent.nodes.new("ShaderNodeMath")
            mul.operation = "MULTIPLY"
            ent.links.new(r_lo.outputs["Result"], mul.inputs[0])
            ent.links.new(r_hi.outputs["Result"], mul.inputs[1])
            return mul.outputs["Value"]

        def _mul(a, b):
            m = ent.nodes.new("ShaderNodeMath")
            m.operation = "MULTIPLY"
            ent.links.new(a, m.inputs[0])
            ent.links.new(b, m.inputs[1])
            return m.outputs["Value"]

        def _max(a, b):
            m = ent.nodes.new("ShaderNodeMath")
            m.operation = "MAXIMUM"
            ent.links.new(a, m.inputs[0])
            ent.links.new(b, m.inputs[1])
            return m.outputs["Value"]

        # Upward-ish surfaces only for floor/rubble coals (nrm.z > -0.1)
        up_rng = ent.nodes.new("ShaderNodeMapRange")
        up_rng.clamp = True
        up_rng.inputs["From Min"].default_value = -0.2
        up_rng.inputs["From Max"].default_value = 0.35
        ent.links.new(sep_nrm.outputs["Z"], up_rng.inputs["Value"])

        # Zone 1: Interior floor hearth & burned floor rubble
        z1 = _mul(_mul(_range_mask(sep_pos.outputs["X"], -2.7, 2.7, 0.45), _range_mask(sep_pos.outputs["Y"], -1.85, 1.85, 0.35)), _range_mask(sep_pos.outputs["Z"], 0.12, 1.9, 0.35))
        # Zone 2: Collapsed roof rubble cavity & charred crossbeams
        z2 = _mul(_mul(_range_mask(sep_pos.outputs["X"], -0.6, 2.8, 0.45), _range_mask(sep_pos.outputs["Y"], -1.75, 1.75, 0.35)), _range_mask(sep_pos.outputs["Z"], 1.9, 3.6, 0.45))
        ember_zone = _mul(_max(z1, z2), up_rng.outputs["Result"])

        # Voronoi glowing crack seams + Noise clustering
        vor = ent.nodes.new("ShaderNodeTexVoronoi")
        vor.feature = "DISTANCE_TO_EDGE"
        vor.inputs["Scale"].default_value = 6.5
        ent.links.new(geom.outputs["Position"], vor.inputs["Vector"])

        crack = ent.nodes.new("ShaderNodeMapRange")
        crack.clamp = True
        crack.inputs["From Min"].default_value = 0.0
        crack.inputs["From Max"].default_value = 0.24
        crack.inputs["To Min"].default_value = 1.0
        crack.inputs["To Max"].default_value = 0.0
        ent.links.new(vor.outputs["Distance"], crack.inputs["Value"])

        noise = ent.nodes.new("ShaderNodeTexNoise")
        noise.inputs["Scale"].default_value = 1.9
        noise.inputs["Detail"].default_value = 4.0
        ent.links.new(geom.outputs["Position"], noise.inputs["Vector"])

        n_rng = ent.nodes.new("ShaderNodeMapRange")
        n_rng.clamp = True
        n_rng.inputs["From Min"].default_value = 0.36
        n_rng.inputs["From Max"].default_value = 0.72
        ent.links.new(noise.outputs["Fac"], n_rng.inputs["Value"])

        ember_val = _mul(_mul(ember_zone, crack.outputs["Result"]), n_rng.outputs["Result"])

        # Soot zone around collapsed roof hole & upper eaves
        soot_zone = _mul(_mul(_range_mask(sep_pos.outputs["X"], -1.8, 3.6, 0.9), _range_mask(sep_pos.outputs["Y"], -2.7, 2.7, 0.6)), _range_mask(sep_pos.outputs["Z"], 2.0, 5.8, 0.6))
        soot_val = _mul(soot_zone, n_rng.outputs["Result"])

        comb = ent.nodes.new("ShaderNodeCombineColor")
        ent.links.new(ember_val, comb.inputs["Red"])
        ent.links.new(soot_val, comb.inputs["Green"])

        em = ent.nodes.new("ShaderNodeEmission")
        ent.links.new(comb.outputs["Color"], em.inputs["Color"])
        out_n = ent.nodes.new("ShaderNodeOutputMaterial")
        ent.links.new(em.outputs["Emission"], out_n.inputs["Surface"])

        ember_img = bpy.data.images.new("TmpEmber", size, size, alpha=False, float_buffer=False)
        ember_img.colorspace_settings.name = "Non-Color"
        tgt_e = ent.nodes.new("ShaderNodeTexImage")
        tgt_e.image = ember_img
        ent.nodes.active = tgt_e

        low.data.materials.clear()
        low.data.materials.append(ember_mat)
        activate(low)
        bpy.ops.object.bake(type="EMIT", margin=8, use_clear=True)
        e_arr = _pixels(ember_img)[..., :2].copy()
        ember_m = np.clip(e_arr[..., 0] * 1.45, 0.0, 1.0)
        soot_m = np.clip(e_arr[..., 1] * 0.65, 0.0, 0.65)

        # Apply soot char darkening first, then glowing orange-amber embers on top
        bc_arr = bc_arr * (1.0 - soot_m[..., None] * 0.70)
        ember_col = np.array([1.0, 0.36, 0.04], dtype=np.float32)
        bc_arr = bc_arr * (1.0 - ember_m[..., None]) + ember_col[None, None, :] * ember_m[..., None]
        orm_arr[..., 1] = orm_arr[..., 1] * (1.0 - ember_m) + 0.22 * ember_m

        ember_pct = float((ember_m > 0.35).mean()) * 100.0
        log(f"baked 3D ember & soot mask ({ember_pct:.2f}% glowing ember texels) for '{tex_prefix}'")
        bpy.data.images.remove(ember_img)
        bpy.data.materials.remove(ember_mat)

    paths = {
        "BC": os.path.join(tex_dir, f"{tex_prefix}_BC.png"),
        "N": os.path.join(tex_dir, f"{tex_prefix}_N.png"),
        "ORM": os.path.join(tex_dir, f"{tex_prefix}_ORM.png"),
    }
    _save_png(bc_arr, paths["BC"], non_color=True)
    _save_png(nrm_arr, paths["N"], non_color=True)
    _save_png(orm_arr, paths["ORM"], non_color=True)

    bpy.data.images.remove(ao_out)
    bpy.data.materials.remove(bake_mat)
    return paths


def decimate_and_clean(low: bpy.types.Object, target_tris: int) -> int:
    """Welds close vertices, collapses to target_tris, triangulates, and recalculates outward normals."""
    bm = bmesh.new()
    bm.from_mesh(low.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    bm.to_mesh(low.data)
    bm.free()

    poly_count = len(low.data.polygons)
    if poly_count > target_tris:
        activate(low)
        mod = low.modifiers.new("Decimate", "DECIMATE")
        mod.decimate_type = "COLLAPSE"
        mod.ratio = float(target_tris) / float(poly_count)
        mod.use_collapse_triangulate = True
        bpy.ops.object.modifier_apply(modifier=mod.name)

    bm = bmesh.new()
    bm.from_mesh(low.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=1e-5)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(low.data)
    bm.free()

    _clear_custom_normals(low)
    activate(low)
    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(42.0))
    for p in low.data.polygons:
        p.material_index = 0
    low.data.update()

    # Self-check sampled face vs vertex normals (must match glTF corner normals)
    low.data.calc_normals_split() if hasattr(low.data, "calc_normals_split") else None
    inverted = 0
    step = max(1, len(low.data.polygons) // 250)
    loops = low.data.loops
    for idx in range(0, len(low.data.polygons), step):
        poly = low.data.polygons[idx]
        n = loops[poly.loop_start].normal
        if poly.normal.dot(n) < -1e-6:
            inverted += 1
    log(f"decimated '{low.name}': {len(low.data.polygons)} tris, {len(low.data.vertices)} verts, sampled_inverted={inverted}")
    return len(low.data.polygons)


def build_pbr_material(name: str, paths: dict[str, str], ember_preview: bool = False) -> bpy.types.Material:
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes["Principled BSDF"]

    def tex(path: str, non_color: bool) -> bpy.types.ShaderNodeTexImage:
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

    if ember_preview:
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

    return mat


def _look_at(cam_obj: bpy.types.Object, eye: tuple[float, float, float], target: tuple[float, float, float]) -> None:
    cam_obj.location = eye
    direction = mathutils.Vector(target) - mathutils.Vector(eye)
    cam_obj.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()


def render_turnaround_preview(obj: bpy.types.Object, out_path: str) -> None:
    """Renders a clean 2-panel front-3/4 + rear-3/4 verification sheet."""
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_EEVEE_NEXT"
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"

    world = bpy.data.worlds.new("PreviewWorld")
    world.use_nodes = True
    bg = world.node_tree.nodes["Background"]
    bg.inputs["Color"].default_value = (0.28, 0.25, 0.24, 1.0)
    bg.inputs["Strength"].default_value = 0.9
    scene.world = world

    for lname, energy, color, rot in (
        ("Key", 3.6, (1.0, 0.85, 0.68), (52, 0, -35)),
        ("Fill", 1.3, (0.72, 0.80, 1.0), (65, 0, 145)),
        ("Rim", 2.0, (1.0, 0.72, 0.45), (105, 0, 175)),
    ):
        l = bpy.data.lights.new(lname, "SUN")
        l.energy = energy
        l.color = color
        lo = bpy.data.objects.new(lname, l)
        lo.rotation_euler = tuple(np.radians(rot))
        scene.collection.objects.link(lo)

    cam = bpy.data.objects.new("PreviewCam", bpy.data.cameras.new("PreviewCam"))
    cam.data.lens = 42
    scene.collection.objects.link(cam)
    scene.camera = cam

    co = np.empty(len(obj.data.vertices) * 3, dtype=np.float32)
    obj.data.vertices.foreach_get("co", co)
    co = co.reshape(-1, 3)
    bmin = co.min(axis=0)
    bmax = co.max(axis=0)
    center = 0.5 * (bmin + bmax)
    radius = float(np.linalg.norm(bmax - bmin)) * 0.5
    dist = max(radius * 2.35, 3.0)

    tmp_paths: list[str] = []
    angles_deg = (0.0, 145.0)  # Panel 0: Dead-on Blender -Y front view; Panel 1: Rear-right 3/4 view
    for idx, az_deg in enumerate(angles_deg):
        az = math.radians(az_deg)
        eye = (
            float(center[0] + dist * math.sin(az)),
            float(center[1] - dist * math.cos(az)),
            float(center[2] + dist * 0.38),
        )
        _look_at(cam, eye, (float(center[0]), float(center[1]), float(center[2])))
        scene.render.resolution_x, scene.render.resolution_y = 768, 768
        p = f"{out_path}.panel{idx}.png"
        scene.render.filepath = p
        bpy.ops.render.render(write_still=True)
        tmp_paths.append(p)

    imgs = []
    for p in tmp_paths:
        im = bpy.data.images.load(p)
        w, h = im.size
        px = np.empty(w * h * 4, dtype=np.float32)
        im.pixels.foreach_get(px)
        imgs.append(px.reshape(h, w, 4))
        bpy.data.images.remove(im)
        os.remove(p)

    sheet = np.concatenate(imgs, axis=1)
    out = bpy.data.images.new("PreviewSheet", sheet.shape[1], sheet.shape[0], alpha=True)
    out.pixels.foreach_set(sheet.ravel())
    out.filepath_raw = out_path
    out.file_format = "PNG"
    out.save()
    bpy.data.images.remove(out)
    log(f"rendered turnaround preview {out_path}")


def main() -> None:
    argv = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
    ap = argparse.ArgumentParser()
    ap.add_argument("--input-glb", required=True)
    ap.add_argument("--out-name", required=True)
    ap.add_argument("--tex-prefix", required=True)
    ap.add_argument("--mat-name", default=None)
    ap.add_argument("--target-tris", type=int, required=True)
    ap.add_argument("--target-height-m", type=float, default=None)
    ap.add_argument("--target-width-m", type=float, default=None)
    ap.add_argument("--yaw-deg", type=float, default=0.0)
    ap.add_argument("--sink-m", type=float, default=0.0)
    ap.add_argument("--scale-y", type=float, default=1.0)
    ap.add_argument("--compress-below-z", type=float, default=None)
    ap.add_argument("--compress-below-factor", type=float, default=1.0)
    ap.add_argument("--bake-ember-mask", action="store_true")
    ap.add_argument("--ao-floor", type=float, default=0.48)
    ap.add_argument("--skip-preview", action="store_true")
    ap.add_argument("--out-dir", default=HERE)
    args = ap.parse_args(argv)

    mat_name = args.mat_name or args.tex_prefix.replace("T_", "M_", 1)

    bpy.ops.wm.read_factory_settings(use_empty=True)
    high = import_and_normalize_mesh(args.input_glb, f"{args.out_name}_High")
    transform_to_metric_target(
        high,
        yaw_deg=args.yaw_deg,
        target_height_m=args.target_height_m,
        target_width_m=args.target_width_m,
        sink_m=args.sink_m,
        scale_y=args.scale_y,
        compress_below_z=args.compress_below_z,
        compress_below_factor=args.compress_below_factor,
    )

    low = high.copy()
    low.data = high.data.copy()
    low.name = args.out_name
    low.data.name = args.out_name
    bpy.context.scene.collection.objects.link(low)

    decimate_and_clean(low, args.target_tris)
    reground_mesh(low, args.sink_m)

    tex_dir = os.path.join(args.out_dir, "Textures")
    paths = extract_and_bake_pbr(
        low,
        high,
        tex_dir,
        args.tex_prefix,
        size=2048,
        bake_ember_mask=args.bake_ember_mask,
        ao_floor=args.ao_floor,
    )
    bpy.data.objects.remove(high, do_unlink=True)

    low.data.materials.clear()
    low.data.materials.append(build_pbr_material(mat_name, paths, ember_preview=args.bake_ember_mask))
    low.data.validate(verbose=False)

    glb_path = os.path.join(args.out_dir, "Meshes", f"{args.out_name}.glb")
    os.makedirs(os.path.dirname(glb_path), exist_ok=True)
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

    if not args.skip_preview:
        preview_path = os.path.join(args.out_dir, "Previews", f"{args.out_name}_preview.png")
        render_turnaround_preview(low, preview_path)


if __name__ == "__main__":
    main()
