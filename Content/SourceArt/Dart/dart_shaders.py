"""Procedural OSL paint shaders for Dart's 6 material slots + Cycles bake helpers (Blender only).

Shaders work in model-space cm (x = left, y = forward, z = up) derived from object-space P.
Each shader outputs Col (linear albedo), Rough, Metal and Height (0..1 bump height).
"""
from __future__ import annotations

import os

import bpy
import numpy as np

OSL_COMMON = r"""
point model_pos() {
    point o = transform("object", P) * 100.0;
    return point(o[0], -o[1], o[2]);
}
float fbm(point p, int octaves) {
    float s = 0.0, a = 0.5, f = 1.0;
    for (int i = 0; i < octaves; i++) { s += a * noise("uperlin", p * f); f *= 2.03; a *= 0.5; }
    return s;
}
void voronoi(point p, output float f1, output float f2, output point cell) {
    point ip = floor(p);
    f1 = 1e9; f2 = 1e9; cell = ip;
    for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) for (int k = -1; k <= 1; k++) {
        point c = ip + vector(i, j, k);
        vector jit = cellnoise(c);
        float d = distance(p, c + jit);
        if (d < f1) { f2 = f1; f1 = d; cell = c; } else if (d < f2) { f2 = d; }
    }
}
float box_mask(point m, point c, vector h, float soft) {
    vector q = abs(m - c) - h;
    float d = max(q[0], max(q[1], q[2]));
    return 1.0 - smoothstep(-soft, soft, d);
}
"""

OSL_ARMOR = OSL_COMMON + r"""
shader dart_armor(float Pointiness = 0.5, output color Col = 0, output float Rough = 0.3,
                  output float Metal = 0.85, output float Height = 0.0) {
    point m = model_pos();
    float f1, f2; point cell;
    voronoi(m / 1.7, f1, f2, cell);
    float scale_edge = smoothstep(0.0, 0.1, f2 - f1);
    float var = cellnoise(cell);
    float grime = fbm(m * 0.28, 4);
    float wear = smoothstep(0.54, 0.66, Pointiness + 0.05 * (noise("snoise", m * 0.9)));
    float cavity = smoothstep(0.47, 0.38, Pointiness);
    color base = color(0.40, 0.03, 0.035) * (0.9 + 0.16 * var);
    color groove = color(0.16, 0.012, 0.016);
    Col = mix(groove, base, 0.55 + 0.45 * scale_edge);
    Col *= 0.86 + 0.22 * grime;
    Col = mix(Col, color(0.06, 0.012, 0.01), cavity * 0.6);
    Col = mix(Col, color(0.66, 0.42, 0.34), wear * 0.55);
    Rough = clamp(0.24 + 0.16 * (1.0 - scale_edge) + 0.14 * grime + 0.2 * cavity - 0.08 * wear + 0.06 * var, 0.12, 0.9);
    Metal = mix(0.78, 0.95, wear);
    Height = 0.45 * scale_edge + 0.2 * grime;
}
"""

OSL_HAIR = OSL_COMMON + r"""
shader dart_hair(float Pointiness = 0.5, output color Col = 0, output float Rough = 0.4,
                 output float Metal = 0.0, output float Height = 0.0) {
    point m = model_pos();
    vector d = m - point(0.0, -1.5, 172.7);
    float r = length(d);
    float hl = hypot(d[0], d[1]) + 1e-4;
    float el = atan2(d[2], hl);
    point sp = point(d[0] / hl * 26.0, d[1] / hl * 26.0, el * 2.5 + r * 0.06);
    float strands = noise("uperlin", sp);
    float fine = noise("uperlin", point(sp[0] * 3.1, sp[1] * 3.1, sp[2] * 1.4));
    float tip = smoothstep(9.5, 18.0, r);
    color root = color(0.30, 0.16, 0.045);
    color mid = color(0.74, 0.43, 0.10);
    color hi = color(1.0, 0.76, 0.30);
    Col = mix(root, mid, smoothstep(8.0, 11.5, r));
    Col = mix(Col, hi, clamp(0.45 * tip + 0.45 * strands * fine + 0.1 * strands, 0.0, 1.0));
    Col *= mix(0.55, 1.0, smoothstep(0.38, 0.5, Pointiness));
    Rough = 0.34 + 0.2 * (1.0 - strands);
    Metal = 0.0;
    Height = 0.6 * strands + 0.4 * fine;
}
"""

OSL_HEADBAND = OSL_COMMON + r"""
shader dart_headband(float Pointiness = 0.5, output color Col = 0, output float Rough = 0.75,
                     output float Metal = 0.0, output float Height = 0.0) {
    point m = model_pos();
    float weave = 0.5 + 0.25 * sin(m[0] * 18.0 + m[1] * 18.0) + 0.25 * sin(m[2] * 22.0);
    float folds = fbm(m * vector(0.35, 0.35, 1.6), 3);
    color base = color(0.30, 0.022, 0.028);
    Col = base * (0.7 + 0.25 * weave + 0.35 * folds);
    Col = mix(Col, color(0.08, 0.008, 0.01), smoothstep(0.47, 0.38, Pointiness) * 0.6);
    Rough = 0.72 + 0.12 * (1.0 - weave);
    Metal = 0.0;
    Height = 0.35 * weave + 0.65 * folds;
}
"""

OSL_SKIN = OSL_COMMON + r"""
float eye_paint(point m, float side, output color c, output float rough) {
    float ex = (m[0] - side * 3.15) * side;
    float ez = m[2] - 169.1;
    float t = ex / 1.32;
    float upper = 0.42 - 0.34 * t * t + 0.08 * t;
    float lower = -0.34 + 0.22 * t * t;
    float inside = (abs(t) < 1.0 && ez < upper && ez > lower && m[1] > 6.6) ? 1.0 : 0.0;
    float k = 0.0;
    c = color(0);
    rough = 0.5;
    if (inside > 0.5) {
        float ir = hypot(ex + 0.04, ez - 0.04);
        color sclera = color(0.76, 0.75, 0.74);
        color iris = mix(color(0.14, 0.34, 0.72), color(0.02, 0.08, 0.28), smoothstep(0.22, 0.62, ir));
        c = sclera;
        if (ir < 0.65) c = iris;
        if (ir < 0.24) c = color(0.01);
        if (hypot(ex + 0.2, ez - 0.14) < 0.09) c = color(0.95);
        c = mix(c, color(0.20, 0.12, 0.10), smoothstep(upper - 0.22, upper, ez) * 0.78);
        rough = 0.12;
        k = 1.0;
    }
    float lash = (abs(t) < 1.14 && ez > upper - 0.04 && ez < upper + 0.2 + 0.12 * max(t, 0.0)) ? 1.0 : 0.0;
    if (lash > 0.5 && m[1] > 6.4) { c = color(0.04, 0.025, 0.02); rough = 0.5; k = 1.0; }
    float crease = abs(ez - (upper + 0.48 - 0.08 * t * t));
    if (abs(t) < 1.0 && crease < 0.06 && m[1] > 6.4 && k < 0.5) { c = color(0.42, 0.24, 0.17); k = 0.5; }
    return k;
}

shader dart_skin(float Pointiness = 0.5, output color Col = 0, output float Rough = 0.5,
                 output float Metal = 0.0, output float Height = 0.0) {
    point m = model_pos();
    color skin = color(0.60, 0.37, 0.27);
    float vn = fbm(m * 0.7, 3);
    Col = skin * (0.93 + 0.12 * vn);
    Rough = 0.5 + 0.08 * vn;
    Height = 0.5 * noise("uperlin", m * 6.0) + 0.3 * vn;
    // warm cavities and knuckles
    Col = mix(Col, color(0.42, 0.20, 0.15), smoothstep(0.48, 0.40, Pointiness) * 0.5);
    if (m[2] > 150.0 && m[1] > 3.0) {
        // cheeks & nose warmth
        float blush = exp(-pow(hypot(abs(m[0]) - 4.0, m[2] - 166.0) / 2.0, 2.0));
        float nose = exp(-pow(hypot(m[0], m[2] - 165.8) / 1.3, 2.0));
        Col = mix(Col, color(0.62, 0.30, 0.24), 0.25 * blush + 0.2 * nose);
        // brows
        for (int i = 0; i < 2; i++) {
            float side = i == 0 ? -1.0 : 1.0;
            float bx = m[0] * side;
            if (bx > 0.8 && bx < 4.9 && m[1] > 5.5) {
                float u = (bx - 0.8) / 4.1;
                float zc = 170.35 + 0.36 * u - 0.28 * u * u;
                float th = 0.34 * (1.0 - 0.45 * u);
                float strokes = 0.65 + 0.35 * noise("uperlin", point(bx * 9.0, m[2] * 3.0, 0));
                if (abs(m[2] - zc) < th) Col = mix(Col, color(0.28, 0.16, 0.06), 0.9 * strokes);
            }
            color ec; float er;
            float k = eye_paint(m, side, ec, er);
            if (k > 0.0) { Col = mix(Col, ec, k); Rough = mix(Rough, er, k); }
        }
        // lips
        if (abs(m[0]) < 1.9 && m[2] > 162.05 && m[2] < 163.85 && m[1] > 7.4) {
            float lw = 1.0 - smoothstep(1.2, 1.9, abs(m[0]));
            Col = mix(Col, color(0.56, 0.27, 0.24), 0.45 * lw);
            Rough = mix(Rough, 0.38, lw);
            if (abs(m[2] - 163.0) < 0.06 && abs(m[0]) < 1.75) Col = color(0.24, 0.10, 0.08);
        }
    }
    // fingernails: fingertips are the lowest skin points of the hands
    if (abs(m[0]) > 22.0 && m[2] < 75.5 && m[2] > 68.0) {
        Col = mix(Col, color(0.72, 0.50, 0.44), smoothstep(73.8, 72.6, m[2]) * 0.5);
    }
    Metal = 0.0;
}
"""

OSL_CLOTH = OSL_COMMON + r"""
shader dart_cloth(float Pointiness = 0.5, output color Col = 0, output float Rough = 0.85,
                  output float Metal = 0.0, output float Height = 0.0) {
    point m = model_pos();
    float weave = 0.5 + 0.25 * sin((m[0] + m[1]) * 14.0) * sin(m[2] * 14.0)
                + 0.25 * noise("uperlin", m * vector(4.0, 4.0, 0.8));
    float folds = fbm(m * vector(0.3, 0.3, 0.9), 4);
    float seam = 1.0 - smoothstep(0.0, 0.09, abs(m[0])) * 0.0;
    color base = color(0.021, 0.025, 0.040);
    Col = base * (0.7 + 0.35 * weave + 0.6 * folds);
    Col = mix(Col, color(0.008, 0.009, 0.014), smoothstep(0.48, 0.40, Pointiness) * 0.7);
    // worn highlights on raised folds
    Col = mix(Col, color(0.05, 0.055, 0.075), smoothstep(0.53, 0.6, Pointiness) * 0.5);
    Rough = 0.82 + 0.1 * (1.0 - weave);
    Metal = 0.0;
    Height = 0.3 * weave + 0.7 * folds * seam;
}
"""

OSL_LEATHER_TEMPLATE = OSL_COMMON + r"""
shader dart_leather(float Pointiness = 0.5, output color Col = 0, output float Rough = 0.55,
                    output float Metal = 0.0, output float Height = 0.0) {
    point m = model_pos();
    float f1, f2; point cell;
    voronoi(m / 0.32, f1, f2, cell);
    float grain = smoothstep(0.0, 0.2, f2 - f1);
    float mott = fbm(m * 0.45, 4);
    float wear = smoothstep(0.53, 0.64, Pointiness + 0.04 * noise("snoise", m * 1.3));
    float cavity = smoothstep(0.47, 0.38, Pointiness);
    color base = color(0.115, 0.052, 0.022);
    Col = base * (0.62 + 0.3 * grain + 0.55 * mott);
    Col = mix(Col, color(0.30, 0.17, 0.08), wear * 0.6);
    Col = mix(Col, color(0.03, 0.015, 0.008), cavity * 0.6);
    Rough = 0.5 + 0.15 * (1.0 - grain) + 0.1 * mott - 0.12 * wear;
    Height = 0.4 * grain + 0.6 * mott;
    Metal = 0.0;
    // boot soles
    if (m[2] < 2.25 && abs(m[0]) > 4.0) { Col = color(0.025, 0.02, 0.018) * (0.8 + 0.4 * mott); Rough = 0.82; }
    // metal hardware (buckles, clasps)
    float hw = 0.0;
    {HARDWARE}
    if (hw > 0.0) {
        Col = mix(Col, color(0.56, 0.47, 0.34) * (0.75 + 0.4 * mott), hw);
        Metal = mix(Metal, 1.0, hw);
        Rough = mix(Rough, 0.3 + 0.2 * mott, hw);
    }
}
"""

SLOT_SHADERS = {
    "CrimsonArmor": ("dart_armor", OSL_ARMOR),
    "HairBlonde": ("dart_hair", OSL_HAIR),
    "HeadbandRed": ("dart_headband", OSL_HEADBAND),
    "Skin": ("dart_skin", OSL_SKIN),
    "DarkCloth": ("dart_cloth", OSL_CLOTH),
}


def leather_source(hardware_boxes: list[tuple[tuple[float, float, float], tuple[float, float, float]]]) -> str:
    lines = [
        f"hw = max(hw, box_mask(m, point({c[0]:.3f}, {c[1]:.3f}, {c[2]:.3f}), vector({h[0]:.3f}, {h[1]:.3f}, {h[2]:.3f}), 0.06));"
        for c, h in hardware_boxes
    ]
    return OSL_LEATHER_TEMPLATE.replace("{HARDWARE}", "\n    ".join(lines))


# ----------------------------------------------------------------------------- material graphs

def enable_osl() -> None:
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.shading_system = True


def build_paint_material(name: str, slot: str, osl_source: str) -> bpy.types.Material:
    enable_osl()
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    out.name = "Output"
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    txt = bpy.data.texts.new(f"{slot}.osl")
    txt.write(osl_source)
    script = nt.nodes.new("ShaderNodeScript")
    script.name = "Paint"
    script.mode = "INTERNAL"
    script.script = txt
    if "Col" not in script.outputs:
        raise RuntimeError(f"OSL compile failed for {slot}")
    nt.links.new(geo.outputs["Pointiness"], script.inputs["Pointiness"])
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.name = "BSDF"
    nt.links.new(script.outputs["Col"], bsdf.inputs["Base Color"])
    nt.links.new(script.outputs["Rough"], bsdf.inputs["Roughness"])
    nt.links.new(script.outputs["Metal"], bsdf.inputs["Metallic"])
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.55
    bump.inputs["Distance"].default_value = 0.0012
    nt.links.new(script.outputs["Height"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    emit = nt.nodes.new("ShaderNodeEmission")
    emit.name = "Emit"
    combine = nt.nodes.new("ShaderNodeCombineColor")
    combine.name = "RM"
    nt.links.new(script.outputs["Rough"], combine.inputs["Red"])
    nt.links.new(script.outputs["Metal"], combine.inputs["Green"])
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    target = nt.nodes.new("ShaderNodeTexImage")
    target.name = "BakeTarget"
    return mat


def _new_image(name: str, size: int, non_color: bool) -> bpy.types.Image:
    img = bpy.data.images.new(name, size, size, alpha=False, float_buffer=False)
    if non_color:
        img.colorspace_settings.name = "Non-Color"
    return img


def _bake(obj: bpy.types.Object, mat: bpy.types.Material, img: bpy.types.Image, bake_type: str,
          emit_from: str | None, samples: int) -> None:
    nt = mat.node_tree
    out, emit, bsdf = nt.nodes["Output"], nt.nodes["Emit"], nt.nodes["BSDF"]
    for link in list(out.inputs["Surface"].links):
        nt.links.remove(link)
    for link in list(emit.inputs["Color"].links):
        nt.links.remove(link)
    if emit_from == "Col":
        nt.links.new(nt.nodes["Paint"].outputs["Col"], emit.inputs["Color"])
    elif emit_from == "RM":
        nt.links.new(nt.nodes["RM"].outputs["Color"], emit.inputs["Color"])
    nt.links.new((emit.outputs["Emission"] if emit_from else bsdf.outputs["BSDF"]), out.inputs["Surface"])
    target = nt.nodes["BakeTarget"]
    target.image = img
    nt.nodes.active = target
    scene = bpy.context.scene
    scene.cycles.samples = samples
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    kwargs = {"type": bake_type, "margin": 16, "use_clear": True}
    if bake_type == "NORMAL":
        kwargs.update({"normal_space": "TANGENT"})
    bpy.ops.object.bake(**kwargs)
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])


def _pixels(img: bpy.types.Image) -> np.ndarray:
    buf = np.empty(img.size[0] * img.size[1] * 4, dtype=np.float32)
    img.pixels.foreach_get(buf)
    return buf.reshape(img.size[1], img.size[0], 4)


def _save(img: bpy.types.Image, path: str) -> None:
    os.makedirs(os.path.dirname(path), exist_ok=True)
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()


def bake_slot(obj: bpy.types.Object, slot: str, mat: bpy.types.Material, out_dir: str, size: int) -> dict[str, str]:
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.shading_system = True
    scene.render.bake.margin = 16

    bc = _new_image(f"T_Dart_{slot}_BC", size, non_color=False)
    _bake(obj, mat, bc, "EMIT", "Col", 4)
    rm = _new_image(f"Tmp_{slot}_RM", size, non_color=True)
    _bake(obj, mat, rm, "EMIT", "RM", 4)
    ao = _new_image(f"Tmp_{slot}_AO", size, non_color=True)
    _bake(obj, mat, ao, "AO", None, 48)
    nrm = _new_image(f"T_Dart_{slot}_N", size, non_color=True)
    _bake(obj, mat, nrm, "NORMAL", None, 4)

    orm = _new_image(f"T_Dart_{slot}_ORM", size, non_color=True)
    p_rm, p_ao = _pixels(rm), _pixels(ao)
    packed = np.ones_like(p_rm)
    packed[..., 0] = np.clip(0.35 + 0.65 * p_ao[..., 0], 0.0, 1.0)
    packed[..., 1] = p_rm[..., 0]
    packed[..., 2] = p_rm[..., 1]
    orm.pixels.foreach_set(packed.ravel())
    # darken albedo slightly in occluded cavities for readability at game distance
    p_bc = _pixels(bc)
    p_bc[..., :3] *= (0.55 + 0.45 * p_ao[..., :1])
    bc.pixels.foreach_set(p_bc.ravel())

    paths = {
        "BC": os.path.join(out_dir, f"T_Dart_{slot}_BC.png"),
        "N": os.path.join(out_dir, f"T_Dart_{slot}_N.png"),
        "ORM": os.path.join(out_dir, f"T_Dart_{slot}_ORM.png"),
    }
    _save(bc, paths["BC"])
    _save(nrm, paths["N"])
    _save(orm, paths["ORM"])
    for tmp in (rm, ao):
        bpy.data.images.remove(tmp)
    return paths


def build_textured_material(name: str, paths: dict[str, str]) -> bpy.types.Material:
    """Game-equivalent material from baked textures (used for previews and the saved .blend)."""
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes["Principled BSDF"]

    def tex(path: str, non_color: bool) -> bpy.types.Node:
        node = nt.nodes.new("ShaderNodeTexImage")
        node.image = bpy.data.images.load(path, check_existing=True)
        if non_color:
            node.image.colorspace_settings.name = "Non-Color"
        return node

    bc, orm, nrm = tex(paths["BC"], False), tex(paths["ORM"], True), tex(paths["N"], True)
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    nmap = nt.nodes.new("ShaderNodeNormalMap")
    nt.links.new(bc.outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(orm.outputs["Color"], sep.inputs["Color"])
    nt.links.new(sep.outputs["Green"], bsdf.inputs["Roughness"])
    nt.links.new(sep.outputs["Blue"], bsdf.inputs["Metallic"])
    nt.links.new(nrm.outputs["Color"], nmap.inputs["Color"])
    nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])
    return mat
