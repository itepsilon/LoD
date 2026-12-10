"""Dart costume parts: crimson armor, leather gear, spiky hair, headband (model-space cm)."""
from __future__ import annotations

import math

import numpy as np

import dart_sdf as S
from dart_model import Part, Steps, apply, hand_steps, mesh, torso_core_steps
from dart_sdf import Field, Prim, box, ellipsoid, octahedron, ring, round_cone, sphere

FA_DIR_L = S.normalize((0.0, 5.6, -22.5))


def _hs(point, normal):
    return S.half_space(point, normal)


def _union_fns(*fns):
    return lambda p: np.minimum.reduce([np.broadcast_to(f(p), np.broadcast_shapes(*(a.shape for a in p))) for f in fns])


def _max_fns(*fns):
    return lambda p: np.maximum.reduce([np.broadcast_to(f(p), np.broadcast_shapes(*(a.shape for a in p))) for f in fns])


# ============================================================================= armor

def _torso_ref(field: Field) -> Field:
    return apply(field, torso_core_steps())


def _armor_ref(field: Field) -> Field:
    """Smooth, idealized cuirass form (no muscle lumps) used for plate shells."""
    st: Steps = [
        ("u", ellipsoid((0, 0.5, 131.0), (16.2, 10.9, 14.2)), 0.0),
        ("u", ellipsoid((0, 0.7, 114.0), (13.0, 9.2, 10.0)), 7.0),
        ("u", ellipsoid((0, -3.0, 142.5), (11.5, 6.4, 5.0)), 5.0),
    ]
    for sd in (-1.0, 1.0):
        st.append(("u", ellipsoid((sd * 6.6, 4.6, 136.0), (7.2, 5.4, 6.2)), 6.0))
    return apply(field, st)


def build_chest_plates() -> list[Part]:
    parts = []
    # Upper pectoral plate
    f = _armor_ref(Field((-19.0, -3.0, 124.0), (19.0, 15.0, 151.0), 0.2))
    f.shell(1.45, 0.42)
    f.intersect(_hs((0, -0.5, 0), (0, -1, 0)))
    f.intersect(_hs((0, 0, 147.2), (0, 0, 1)), 0.3)
    f.intersect(_hs((0, 0, 127.4), (0, 0.18, -1)), 0.3)
    for s in (-1.0, 1.0):
        f.intersect(_hs((s * 15.6, 0, 0), (s, 0, 0)), 0.3)
        f.cut(ellipsoid((s * 17.4, 1.5, 142.5), (4.3, 9.0, 9.5)), 0.4)
    f.cut(ellipsoid((0, 6.0, 152.0), (6.8, 9.0, 6.4)), 0.4)
    v, q = mesh(f, relax=4)
    parts.append(Part("ChestUpper", "CrimsonArmor", v, q, ("spine_02", "spine_01"), 2600))

    # Lower abdominal plate (tucks under the upper plate)
    f = _armor_ref(Field((-17.0, -2.0, 113.0), (17.0, 15.0, 131.0), 0.2))
    f.shell(1.05, 0.4)
    f.intersect(_hs((0, 0.0, 0), (0, -1, 0)))
    f.intersect(_hs((0, 0, 129.0), (0, 0, 1)), 0.3)
    f.intersect(_hs((0, 0, 117.2), (0, 0.12, -1)), 0.3)
    for s in (-1.0, 1.0):
        f.intersect(_hs((s * 13.2, 0, 0), (s, 0, 0)), 0.3)
    v, q = mesh(f, relax=4)
    parts.append(Part("ChestLower", "CrimsonArmor", v, q, ("spine_01", "spine_02"), 1400))

    # Back plate
    f = _armor_ref(Field((-19.0, -15.0, 118.0), (19.0, 3.0, 151.0), 0.2))
    f.shell(1.4, 0.42)
    f.intersect(_hs((0, 0.6, 0), (0, 1, 0)))
    f.intersect(_hs((0, 0, 147.6), (0, 0, 1)), 0.3)
    f.intersect(_hs((0, 0, 121.0), (0, 0, -1)), 0.3)
    for s in (-1.0, 1.0):
        f.intersect(_hs((s * 15.2, 0, 0), (s, 0, 0)), 0.3)
        f.cut(ellipsoid((s * 17.6, -1.0, 141.5), (4.4, 9.0, 9.5)), 0.4)
    f.cut(ellipsoid((0, -3.0, 153.0), (7.4, 6.0, 6.0)), 0.4)
    v, q = mesh(f, relax=4)
    parts.append(Part("BackPlate", "CrimsonArmor", v, q, ("spine_02", "spine_01"), 1800))
    return parts


def build_pauldron() -> Part:
    """Three overlapping curved lames over the LEFT shoulder (upper lames overlap lower ones)."""
    sc = S.v3((24.0, 0.0, 142.5))
    a = S.normalize(S.normalize((4.0, 4.0, -30.0)) * 0.82 + S.v3((0.55, 0.0, 0.0)))
    axes = S.frame_from_axis(a, (0, 1, 0))
    out = S.v3((1.0, 0.0, 0.0))
    f = Field((12.0, -14.0, 120.0), (39.0, 14.0, 156.0), 0.17)
    tiers = [
        (sc + a * 1.5 + out * 0.0, (7.7, 9.8, 12.0), -12.0, 3.4, 14.6),
        (sc + a * 4.6 + out * 0.7, (7.3, 9.3, 12.0), 2.5, 7.6, 18.0),
        (sc + a * 7.8 + out * 1.3, (6.9, 8.8, 12.0), 6.7, 11.6, 19.5),
    ]
    for center, radii, s0, s1, x_in in tiers:
        lf = f.empty_like()
        lf.union(ellipsoid(center, radii, axes))
        lf.shell(0.0, 0.42)
        lf.intersect(_hs(sc + a * s1, a), 0.3)
        lf.intersect(_hs(sc + a * s0, -a), 0.3)
        lf.intersect(_hs((x_in, 0, 142.5), (-1, 0, 0.3)), 0.4)
        # rolled lower lip on each lame
        lip_c = sc + a * (s1 - 0.45)
        lip_r = float(np.sqrt(max(radii[0] * radii[1] * (1.0 - ((s1 - 0.45 - np.dot(center - sc, a)) / radii[2]) ** 2), 1.0)))
        lf.union(S.torus(lip_c + (center - sc - a * np.dot(center - sc, a)), lip_r, 0.42, axes), 0.2)
        lf.intersect(_hs((x_in - 0.3, 0, 142.5), (-1, 0, 0.3)), 0.4)
        f.merge_min(lf)
    v, q = mesh(f, relax=4)
    return Part("PauldronL", "CrimsonArmor", v, q, ("clavicle_l", "upperarm_l"), 2600,
                rigid={"upperarm_l": 0.7, "clavicle_l": 0.3})


def _hex_vambrace() -> Prim:
    a = S.v3((28.0, 4.0, 113.8))
    b = S.v3((28.0, 9.55, 91.3))
    axis = S.normalize(b - a)
    length = float(np.linalg.norm(b - a))
    frame = S.frame_from_axis(axis, (1, 0, 0))
    r0, r1 = 4.75, 3.55

    def fn(p):
        x, y, z = p[0] - a[0], p[1] - a[1], p[2] - a[2]
        u = x * frame[0, 0] + y * frame[0, 1] + z * frame[0, 2]
        v = x * frame[1, 0] + y * frame[1, 1] + z * frame[1, 2]
        s = x * frame[2, 0] + y * frame[2, 1] + z * frame[2, 2]
        t = np.clip(s / length, 0.0, 1.0)
        r = r0 + (r1 - r0) * t
        d = None
        for k in range(6):
            th = math.radians(30.0 + 60.0 * k)
            dk = u * math.cos(th) + v * math.sin(th) - r * 0.93
            d = dk if d is None else np.maximum(d, dk)
        side = np.abs(d) - 0.42
        caps = np.maximum(-s, s - length)
        return np.maximum(side, caps)

    return Prim(fn, np.minimum(a, b) - 6.0, np.maximum(a, b) + 6.0)


def build_vambrace() -> Part:
    f = Field((21.0, -4.0, 87.0), (36.0, 16.0, 123.0), 0.16)
    f.union(_hex_vambrace())
    f.union(round_cone((29.6, 1.9, 113.4), (30.8, -0.9, 119.6), 1.5, 0.12), 0.3)   # elbow spike
    f.union(round_cone((31.9, 5.2, 108.5), (31.6, 8.4, 95.5), 0.75, 0.45), 0.25)    # outer ridge
    f.union(ring((28.0, 9.4, 92.4), 3.75, 0.4, 0.55, S.frame_from_axis(FA_DIR_L, (1, 0, 0)), 1.0, 1.0), 0.2)  # wrist trim
    v, q = mesh(f, relax=3)
    return Part("VambraceL", "CrimsonArmor", v, q, ("lowerarm_l",), 1800, rigid={"lowerarm_l": 1.0})


def build_knee_guard(side: float) -> Part:
    s = side
    x0, x1 = sorted((s * 3.5, s * 21.0))
    f = Field((x0, -6.0, 40.0), (x1, 14.5, 61.0), 0.12)
    f.union(octahedron((s * 12.3, 10.0, 50.8), (5.3, 2.6, 8.4), S.rot_axes(-4, 0, 0)))
    f.union(octahedron((s * 12.3, 9.2, 50.8), (6.0, 1.8, 9.4), S.rot_axes(-4, 0, 0)), 0.0)
    v, q = mesh(f, relax=2)
    sfx = "l" if s > 0 else "r"
    return Part(f"Knee{sfx.upper()}", "CrimsonArmor", v, q, (f"thigh_{sfx}", f"calf_{sfx}"), 600,
                rigid={f"calf_{sfx}": 0.6, f"thigh_{sfx}": 0.4})


def build_knee_straps(side: float) -> Part:
    s = side
    x0, x1 = sorted((s * 3.0, s * 21.5))
    f = Field((x0, -6.5, 41.0), (x1, 12.5, 59.0), 0.13)
    for z, r in ((55.4, 7.05), (45.6, 6.75)):
        f.union(ring((s * 12.2, 3.0, z), r, 0.32, 0.75, S.rot_axes(-3, 0, 0), 1.0, 1.0), 0.1)
    f.union(box((s * 18.9, 3.4, 45.6), (0.4, 1.2, 1.0), None, 0.15), 0.05)  # side buckle
    v, q = mesh(f, relax=3)
    sfx = "l" if s > 0 else "r"
    return Part(f"KneeStraps{sfx.upper()}", "BrownLeather", v, q, (f"thigh_{sfx}", f"calf_{sfx}"), 900)


# ============================================================================= leather

def _waist_steps() -> Steps:
    return [
        ("u", ellipsoid((0, -0.8, 97.0), (15.6, 11.0, 10.5)), 0.0),
        ("u", ellipsoid((0, 0.2, 103.5), (14.5, 10.3, 5.5)), 3.0),
    ]


def build_belts() -> list[Part]:
    parts = []
    f = apply(Field((-19.0, -15.0, 94.0), (19.0, 15.0, 108.0), 0.17), _waist_steps())
    f.shell(0.75, 0.36)
    f.intersect(lambda p: np.abs(p[2] - 103.0) - 1.45, 0.15)
    # main buckle: frame with hole + prong
    f.union(box((0, 11.25, 103.0), (2.1, 0.4, 1.85), None, 0.25), 0.1)
    f.subtract(box((0, 11.5, 103.0), (1.35, 1.0, 1.05), None, 0.2), 0.05)
    f.union(box((0, 11.05, 103.0), (1.6, 0.35, 0.6), None, 0.2), 0.05)  # strap tongue through buckle
    v, q = mesh(f, relax=3)
    parts.append(Part("BeltMain", "BrownLeather", v, q, ("pelvis", "spine_01"), 1600))

    f = apply(Field((-19.0, -15.0, 90.0), (19.0, 15.0, 104.0), 0.17), _waist_steps())
    f.shell(0.8, 0.34)
    f.intersect(lambda p: np.abs(p[2] - (97.6 + 0.11 * p[0])) - 1.2, 0.15)
    f.union(box((6.0, 11.0, 98.3), (1.6, 0.4, 1.5), S.rot_axes(0, -6.0, 18.0), 0.2), 0.1)
    f.subtract(box((6.0, 11.3, 98.3), (0.95, 1.0, 0.8), S.rot_axes(0, -6.0, 18.0), 0.15), 0.05)
    v, q = mesh(f, relax=3)
    parts.append(Part("BeltHip", "BrownLeather", v, q, ("pelvis",), 1400))
    return parts


def _pouch(center, outward, size, name) -> Part:
    n = S.normalize(outward)
    w = S.v3((0.0, 0.0, 1.0))
    v_axis = np.cross(w, n)
    axes = np.stack([n, v_axis, w])
    c = S.v3(center)
    lo, hi = c - 7.0, c + 7.0
    f = Field(lo, hi, 0.15)
    hx, hy, hz = size
    f.union(box(c, (hx, hy, hz), axes, 0.75))
    f.union(box(c + n * 0.35 + w * (hz * 0.55), (hx * 0.72, hy + 0.15, hz * 0.5), axes, 0.45), 0.15)  # flap
    f.union(box(c + n * (hx + 0.35) + w * (hz * 0.1), (0.3, 0.75, 0.6), axes, 0.15), 0.05)  # flap clasp
    v, q = mesh(f, relax=3)
    return Part(name, "BrownLeather", v, q, ("pelvis", "thigh_l" if c[0] > 0 else "thigh_r"), 800)


def build_pouches() -> list[Part]:
    return [
        _pouch((-15.6, 4.6, 92.8), (-0.86, 0.5, 0.0), (2.1, 4.2, 4.4), "PouchR"),
        _pouch((16.2, 2.0, 93.4), (0.95, 0.3, 0.0), (1.9, 3.7, 4.0), "PouchL"),
        _pouch((-8.4, -12.3, 95.5), (-0.32, -0.95, 0.0), (1.8, 3.6, 3.7), "PouchBack"),
    ]


def build_straps() -> Part:
    f = _armor_ref(Field((-19.0, -13.0, 118.0), (19.0, 13.0, 154.0), 0.18))
    f.shell(1.0, 0.3)
    over_shoulder = _union_fns(
        lambda p: np.maximum(np.abs(p[0] - 11.6) - 1.25, 140.0 - p[2]),
        lambda p: np.maximum(np.abs(p[0] + 11.6) - 1.25, 140.0 - p[2]),
        lambda p: np.maximum(np.abs(p[2] - 125.0) - 1.0, 12.8 - np.abs(p[0])),
    )
    f.intersect(over_shoulder, 0.1)
    v, q = mesh(f, relax=3)
    return Part("ArmorStraps", "BrownLeather", v, q, ("spine_02", "spine_01", "clavicle_l", "clavicle_r"), 1400)


def build_wrist_wrap_r() -> Part:
    fa = S.normalize((0.0, 6.0, -26.0))
    frame = S.frame_from_axis(fa, (1, 0, 0))
    a = S.v3((-28.0, 4.3, 113.0))
    f = Field((-34.0, 3.0, 86.0), (-22.0, 15.0, 104.0), 0.13)
    for i in range(7):
        s = 10.2 + i * 1.75
        c = a + fa * s
        r = 3.8 + (2.45 - 3.8) * (s / 23.6) + 0.32
        tilt = S.rot_axes(9.0 if i % 2 else -9.0, 0, 0)
        f.union(ring(c, r, 0.36, 0.95, tilt @ frame, 1.0, 1.0), 0.25)
    v, q = mesh(f, relax=3)
    return Part("WrapR", "BrownLeather", v, q, ("lowerarm_r", "hand_r"), 1200)


def build_glove(side: float) -> Part:
    s = side
    wrist = S.v3((s * 28.0, 10.0, 88.0))
    d = S.normalize((0.0, 0.22, -0.975))
    x0, x1 = sorted((s * 23.0, s * 33.5))
    f = apply(Field((x0, 3.0, 70.0), (x1, 20.0, 94.0), 0.14), hand_steps(s))
    f.union(round_cone(wrist - d * 4.0, wrist + d * 1.0, 2.65, 2.3), 0.8)  # glove cuff over the wrist
    f.d -= 0.24
    f.intersect(_hs(wrist + d * 11.3, d), 0.2)
    f.intersect(_hs(wrist - d * 3.6, -d), 0.2)
    palm_n = S.v3((-s, 0.0, 0.0))
    v_dir = S.normalize((0.0, 0.975, 0.22))
    thumb_base = wrist + d * 2.6 + v_dir * 2.6 + palm_n * 0.9
    t_dir = S.normalize(d * 0.55 + v_dir * 0.6 + palm_n * 0.55)
    t_tip = thumb_base + t_dir * 3.6 + S.normalize(t_dir + d * 0.5 + palm_n * 0.2) * 2.9
    f.subtract(sphere(t_tip, 1.9), 0.2)
    v, q = mesh(f, relax=3)
    sfx = "l" if s > 0 else "r"
    return Part(f"Glove{sfx.upper()}", "BrownLeather", v, q, (f"lowerarm_{sfx}", f"hand_{sfx}"), 1500)


# ============================================================================= hair & headband

HAIR_CAP = ((0.0, -1.5, 172.7), (8.75, 10.5, 10.0))


def _hair_cap_field(field: Field) -> Field:
    field.union(ellipsoid(*HAIR_CAP))
    field.intersect(_hs((0, 0, 167.0), (0, 0.6, -1.0)), 0.6)
    field.cut(ellipsoid((0, 9.5, 166.5), (7.6, 4.5, 5.6)), 0.6)
    return field


def _catmull_rom(points: list[np.ndarray], samples: int) -> np.ndarray:
    pts = [points[0]] + points + [points[-1]]
    out = []
    segs = len(points) - 1
    for i in range(samples + 1):
        t = i / samples * segs
        k = min(int(t), segs - 1)
        u = t - k
        p0, p1, p2, p3 = pts[k], pts[k + 1], pts[k + 2], pts[k + 3]
        out.append(0.5 * ((2 * p1) + (-p0 + p2) * u + (2 * p0 - 5 * p1 + 4 * p2 - p3) * u * u
                          + (-p0 + 3 * p1 - 3 * p2 + p3) * u * u * u))
    return np.array(out)


def _hair_blade(points, width0: float, thick0: float, roll_deg: float = 0.0,
                samples: int = 10) -> tuple[np.ndarray, list[list[int]]]:
    """Explicit Catmull-Rom hair lock with a sharp lenticular/diamond cross-section tapering to a point."""
    c = _catmull_rom([S.v3(p) for p in points], samples)
    head_c = S.v3(HAIR_CAP[0])
    n = len(c)
    tangents = np.gradient(c, axis=0)
    tangents /= np.maximum(np.linalg.norm(tangents, axis=1, keepdims=True), 1e-8)

    # 6-vertex lenticular/faceted cross-section: crisp side edges, subtle central ridge on outside
    profile = np.array([
        (1.0, 0.0),
        (0.45, 0.72),
        (0.0, 1.0),
        (-0.45, 0.72),
        (-1.0, 0.0),
        (0.0, -0.55),
    ])
    sides = len(profile)
    verts = []
    for i in range(n - 1):
        u = i / (n - 1)
        t = tangents[i]
        radial = S.normalize(c[i] - head_c)
        out_n = radial - t * np.dot(radial, t)
        if np.linalg.norm(out_n) < 1e-4:
            out_n = S.v3((0.0, 1.0, 0.0)) - t * t[1]
        out_n = S.normalize(out_n)
        side_w = S.normalize(np.cross(t, out_n))
        ang = math.radians(roll_deg) * (0.4 + 0.6 * u)
        ca, sa = math.cos(ang), math.sin(ang)
        side_w, out_n = side_w * ca + out_n * sa, out_n * ca - side_w * sa
        # Smoothly swell slightly near root then taper sharply to tip
        taper = ((1.0 - u) ** 0.85) * (0.85 + 0.35 * math.sin(math.pi * min(u * 2.5, 1.0)))
        hw = 0.5 * width0 * taper
        ht = 0.5 * thick0 * taper
        for px, py in profile:
            verts.append(c[i] + side_w * (hw * px) + out_n * (ht * py))

    tip_idx = len(verts)
    verts.append(c[-1])
    base_idx = len(verts)
    verts.append(c[0])
    verts_arr = np.array(verts)

    faces: list[list[int]] = []
    for i in range(n - 2):
        for k in range(sides):
            a = i * sides + k
            b = i * sides + (k + 1) % sides
            faces.append([a, b, b + sides, a + sides])
    # Pointed tip fan
    last_ring = (n - 2) * sides
    for k in range(sides):
        a = last_ring + k
        b = last_ring + (k + 1) % sides
        faces.append([a, b, tip_idx])
    # Root cap
    for k in range(sides):
        a = k
        b = (k + 1) % sides
        faces.append([base_idx, b, a])

    # Verify outward orientation against ring 0 center
    p = verts_arr[faces[0]]
    fn = np.cross(p[1] - p[0], p[2] - p[0])
    if np.dot(fn, p.mean(0) - c[0]) < 0:
        faces = [f[::-1] for f in faces]
    return verts_arr, faces


def _blade_spike(base, direction, length, width, thick, bend=(0.0, 0.0, 0.0), roll_deg=0.0,
                 samples=9) -> tuple[np.ndarray, list[list[int]]]:
    b = S.v3(base)
    d = S.normalize(direction)
    bend_v = S.v3(bend)
    p1 = b + d * (length * 0.38) + bend_v * 0.18
    p2 = b + d * (length * 0.72) + bend_v * 0.55
    p3 = b + d * length + bend_v
    return _hair_blade([b, p1, p2, p3], width, thick, roll_deg=roll_deg, samples=samples)


def build_hair() -> Part:
    """Layered anime hair: smooth skull cap + explicit sharp tapered Catmull-Rom hair blades."""
    # Clean base skull cap (keeps scalp covered beneath the layered blades)
    cap_f = _hair_cap_field(Field((-11.0, -13.0, 162.0), (11.0, 11.0, 185.0), 0.36))
    cap_v, cap_q = mesh(cap_f, relax=4)
    all_verts: list[np.ndarray] = [cap_v]
    all_faces: list[list[int]] = cap_q.tolist()
    offset = len(cap_v)

    def add_blade(v_b: np.ndarray, f_b: list[list[int]]) -> None:
        nonlocal offset
        all_verts.append(v_b)
        all_faces.extend([[i + offset for i in face] for face in f_b])
        offset += len(v_b)

    # 1. Swept bangs over the red headband & layered cheek-framing locks (off-center part matching turnaround)
    bangs = [
        # Light wispy center-left strand brushing down over the red headband
        ([(-0.6, 3.8, 181.6), (-0.4, 8.6, 179.4), (-0.8, 10.6, 175.4), (-1.5, 10.1, 171.6)], 1.6, 0.7, -8.0),
        # Layered left-sweeping brow locks
        ([(-1.2, 3.8, 181.6), (-3.6, 8.2, 179.2), (-6.2, 9.8, 175.0), (-7.8, 8.0, 169.4)], 3.4, 1.35, -20.0),
        ([(-2.8, 3.4, 181.2), (-6.0, 7.2, 178.4), (-8.4, 8.2, 173.4), (-9.0, 6.2, 165.6)], 3.4, 1.35, -24.0),
        ([(-4.6, 2.2, 180.0), (-8.2, 5.8, 176.2), (-9.5, 6.2, 170.0), (-8.6, 4.8, 162.8)], 3.0, 1.2, -18.0),
        # Layered right-sweeping brow locks (slightly fuller on the right side like the portrait)
        ([(0.8, 3.8, 181.6), (3.4, 8.4, 179.2), (6.0, 9.8, 175.0), (7.6, 8.0, 169.2)], 3.6, 1.4, 20.0),
        ([(2.6, 3.4, 181.2), (5.8, 7.4, 178.4), (8.4, 8.2, 173.4), (9.2, 6.0, 165.4)], 3.4, 1.35, 24.0),
        ([(4.6, 2.2, 180.0), (8.2, 5.8, 176.2), (9.6, 6.2, 170.0), (8.8, 4.8, 162.6)], 3.0, 1.2, 18.0),
        # Sideburn wisps framing the cheekbones & ears
        ([(-6.0, 1.8, 176.2), (-8.2, 4.2, 172.0), (-8.8, 4.2, 166.8), (-7.8, 3.8, 162.2)], 2.2, 0.85, -10.0),
        ([(6.2, 1.8, 176.2), (8.4, 4.2, 172.0), (9.0, 4.2, 166.8), (8.0, 3.8, 162.0)], 2.2, 0.85, 10.0),
    ]
    for pts, w, th, roll in bangs:
        add_blade(*_hair_blade(pts, w, th, roll_deg=roll, samples=10))

    # 2. Front crest & swept-back/upward windswept anime spikes (matching turnaround silhouette)
    spikes = [
        # Front-upper crest sweeping up and slightly asymmetrically to the side/back
        ((-1.6, 3.6, 181.2), (-0.18, 0.22, 1.0), 10.0, 4.5, 1.9, (-1.0, -1.0, -0.4), -12.0),
        ((1.8, 3.6, 181.2), (0.32, 0.25, 1.0), 9.4, 4.3, 1.8, (1.4, -0.8, -0.4), 14.0),
        ((-4.2, 2.8, 180.4), (-0.52, 0.18, 0.92), 10.2, 4.4, 1.8, (-1.6, -1.2, -0.8), -18.0),
        ((4.4, 2.6, 180.4), (0.58, 0.16, 0.92), 10.0, 4.4, 1.8, (1.8, -1.2, -0.8), 18.0),
        # Tall crown blades sweeping up and backward
        ((0.0, 0.4, 181.8), (0.08, -0.35, 1.0), 11.2, 5.0, 2.1, (0.6, -2.6, -0.5), 6.0),
        ((-3.4, 0.4, 181.0), (-0.38, -0.25, 0.96), 11.0, 4.8, 2.0, (-1.4, -2.0, -0.6), -16.0),
        ((3.6, 0.4, 181.0), (0.45, -0.22, 0.96), 10.8, 4.8, 2.0, (1.6, -2.0, -0.6), 16.0),
        ((-1.8, -3.5, 181.0), (-0.24, -0.72, 0.85), 11.2, 5.0, 2.1, (-0.8, -2.2, -1.2), -10.0),
        ((2.0, -3.5, 181.0), (0.28, -0.72, 0.85), 11.0, 5.0, 2.1, (0.8, -2.2, -1.2), 10.0),
        ((0.0, -6.2, 179.8), (0.0, -0.95, 0.55), 11.0, 5.2, 2.1, (0.0, -1.4, -2.0), 0.0),
        # Swept-up side-temple spikes (angled upward & back rather than flat sideways)
        ((-6.0, 0.4, 178.8), (-0.85, -0.15, 0.65), 10.4, 4.6, 1.9, (-1.0, -1.8, -1.0), -20.0),
        ((6.2, 0.4, 178.8), (0.88, -0.12, 0.65), 10.8, 4.6, 1.9, (1.2, -1.8, -1.0), 20.0),
        ((-6.6, 0.8, 176.8), (-0.88, -0.22, 0.35), 8.6, 4.0, 1.7, (-0.6, -1.6, -1.2), -16.0),
        ((6.8, 0.8, 176.8), (0.9, -0.2, 0.35), 9.0, 4.0, 1.7, (0.8, -1.6, -1.2), 16.0),
        ((-6.2, -3.8, 178.4), (-0.78, -0.68, 0.48), 10.2, 4.6, 1.9, (-0.6, -1.4, -1.4), -18.0),
        ((6.4, -3.8, 178.4), (0.8, -0.68, 0.48), 10.4, 4.6, 1.9, (0.6, -1.4, -1.4), 18.0),
        # Rear crown and mid-back layers (sweeping above and below the headband knot)
        ((-7.0, -2.4, 176.2), (-0.85, -0.65, 0.12), 8.8, 4.0, 1.7, (0.0, -1.2, -1.4), -12.0),
        ((7.2, -2.4, 176.2), (0.85, -0.65, 0.12), 8.8, 4.0, 1.7, (0.0, -1.2, -1.4), 12.0),
        ((-4.2, -8.2, 177.2), (-0.42, -1.0, 0.2), 9.6, 4.4, 1.8, (-0.5, -0.5, -1.8), -10.0),
        ((4.4, -8.2, 177.2), (0.42, -1.0, 0.2), 9.6, 4.4, 1.8, (0.5, -0.5, -1.8), 10.0),
        ((0.0, -9.2, 177.5), (0.0, -1.0, 0.25), 9.6, 4.6, 1.9, (0.0, -0.3, -2.0), 0.0),
        # Lower rear nape spikes tucked neatly below the red headband
        ((-3.6, -8.6, 169.4), (-0.32, -0.75, -0.72), 7.8, 3.6, 1.5, (0.0, 0.4, -0.6), -8.0),
        ((3.8, -8.6, 169.4), (0.32, -0.75, -0.72), 7.8, 3.6, 1.5, (0.0, 0.4, -0.6), 8.0),
        ((0.0, -9.0, 169.0), (0.0, -0.68, -0.82), 7.6, 3.8, 1.5, (0.0, 0.5, -0.5), 0.0),
        ((-6.4, -5.2, 169.6), (-0.68, -0.6, -0.58), 7.2, 3.4, 1.4, (0.0, 0.2, -0.6), -12.0),
        ((6.6, -5.2, 169.6), (0.68, -0.6, -0.58), 7.2, 3.4, 1.4, (0.0, 0.2, -0.6), 12.0),
    ]
    for base, dirn, ln, w, th, bend, roll in spikes:
        add_blade(*_blade_spike(base, dirn, ln, w, th, bend=bend, roll_deg=roll, samples=9))

    # 3. Secondary filler blades to make the crown feel dense and richly layered
    rng = np.random.default_rng(1207)
    golden = math.pi * (3.0 - math.sqrt(5.0))
    c, rad = S.v3(HAIR_CAP[0]), S.v3(HAIR_CAP[1])
    for i in range(20):
        zf = 0.92 - 0.65 * (i / 19.0)
        th_a = golden * i
        rr = math.sqrt(max(0.0, 1.0 - zf * zf))
        nrm = S.v3((math.cos(th_a) * rr, math.sin(th_a) * rr, zf))
        base = c + nrm * rad * 0.85
        if base[1] > 3.5 and base[2] < 179.5:
            continue
        if 171.2 < base[2] < 176.8:
            continue
        sweep = S.normalize(nrm + S.v3((0.0, -0.48, 0.38)))
        add_blade(*_blade_spike(
            base, sweep,
            6.5 + 2.8 * rng.random(),
            3.0 + 1.0 * rng.random(),
            1.3 + 0.4 * rng.random(),
            bend=tuple(rng.normal(0.0, 0.7, 3) + np.array([0.0, -0.6, -0.8])),
            roll_deg=float(rng.uniform(-20.0, 20.0)),
            samples=7,
        ))

    verts = np.vstack(all_verts)
    return Part("Hair", "HairBlonde", verts, all_faces, ("head",), 7500,
                rigid={"head": 1.0}, tags={"no_decimate": True, "explicit": True})


def build_headband() -> Part:
    f = Field((-11.5, -14.0, 168.0), (11.5, 13.0, 179.0), 0.13)
    f.union(ellipsoid((0, -1.0, 171.6), (7.8, 9.4, 9.2)))
    f.merge_min(_hair_cap_field(f.empty_like()))
    f.shell(0.55, 0.3)
    f.intersect(lambda p: np.abs(p[2] - (174.0 - 0.04 * p[1])) - 1.7, 0.12)
    # rear knot
    f.union(ellipsoid((0.0, -12.4, 174.3), (1.7, 1.3, 1.5)), 0.3)
    f.union(ellipsoid((-1.8, -12.5, 175.2), (1.3, 0.9, 1.0), S.rot_axes(0, 30, 0)), 0.25)
    f.union(ellipsoid((1.8, -12.5, 175.2), (1.3, 0.9, 1.0), S.rot_axes(0, -30, 0)), 0.25)
    v, q = mesh(f, relax=3)
    return Part("Headband", "HeadbandRed", v, q, ("head",), 1600, rigid={"head": 1.0})


def ribbon(points, width0: float, width1: float, thickness: float, twist_deg: float,
           samples: int = 30, sides: int = 10) -> tuple[np.ndarray, np.ndarray]:
    """Flat elliptical-section ribbon along a Catmull-Rom path; returns (verts, quads) closed at both ends."""
    c = _catmull_rom([S.v3(p) for p in points], samples)
    n = len(c)
    tangents = np.gradient(c, axis=0)
    tangents /= np.linalg.norm(tangents, axis=1, keepdims=True)
    side_ref = S.v3((1.0, 0.0, 0.0))
    verts = []
    for i in range(n):
        t = tangents[i]
        w = S.normalize(side_ref - t * np.dot(side_ref, t))
        nrm = np.cross(t, w)
        ang = math.radians(twist_deg) * math.sin(math.pi * i / (n - 1))
        w, nrm = w * math.cos(ang) + nrm * math.sin(ang), nrm * math.cos(ang) - w * math.sin(ang)
        u = i / (n - 1)
        half_w = 0.5 * (width0 + (width1 - width0) * u) * (1.0 - 0.85 * max(0.0, u - 0.9) / 0.1)
        half_t = 0.5 * thickness
        for k in range(sides):
            th = 2 * math.pi * k / sides
            verts.append(c[i] + w * (half_w * math.cos(th)) + nrm * (half_t * math.sin(th)))
    verts = np.array(verts)
    quads = []
    for i in range(n - 1):
        for k in range(sides):
            a = i * sides + k
            b = i * sides + (k + 1) % sides
            quads.append([a, b, b + sides, a + sides])
    # caps (fan via center vertices)
    cap0 = len(verts)
    verts = np.vstack([verts, c[0], c[-1]])
    tris = []
    for k in range(sides):
        a, b = k, (k + 1) % sides
        tris.append([cap0, b, a])
        a2, b2 = (n - 1) * sides + k, (n - 1) * sides + (k + 1) % sides
        tris.append([cap0 + 1, a2, b2])
    faces: list[list[int]] = quads + tris
    # orient outward: check first quad against centerline
    p = verts[faces[0]]
    fn = np.cross(p[1] - p[0], p[2] - p[0])
    if np.dot(fn, p.mean(0) - c[0]) < 0:
        faces = [f[::-1] for f in faces]
    return verts, faces


def build_headband_tails() -> Part:
    v1, q1 = ribbon([(-0.9, -13.0, 173.8), (-2.2, -15.8, 167.0), (-4.0, -19.5, 159.5),
                     (-5.4, -23.5, 152.0), (-6.4, -26.5, 144.5)], 2.9, 2.1, 0.32, 55.0)
    v2, q2 = ribbon([(0.9, -13.0, 174.0), (2.6, -16.2, 168.5), (4.6, -20.5, 162.5),
                     (6.8, -24.5, 157.5), (8.6, -27.5, 152.5)], 2.7, 2.0, 0.32, -65.0)
    verts = np.vstack([v1, v2])
    faces = q1 + [[i + len(v1) for i in f] for f in q2]
    return Part("HeadbandTails", "HeadbandRed", verts, faces, ("head", "neck_01", "spine_02"), 1400,
                tags={"no_decimate": True, "explicit": True})


def build_costume_parts() -> list[Part]:
    parts: list[Part] = []
    parts += build_chest_plates()
    parts.append(build_pauldron())
    parts.append(build_vambrace())
    parts += [build_knee_guard(1.0), build_knee_guard(-1.0), build_knee_straps(1.0), build_knee_straps(-1.0)]
    parts += build_belts()
    parts += build_pouches()
    parts.append(build_straps())
    parts.append(build_wrist_wrap_r())
    parts += [build_glove(1.0), build_glove(-1.0)]
    parts.append(build_hair())
    parts.append(build_headband())
    parts.append(build_headband_tails())
    return parts


def hardware_boxes() -> list[tuple[tuple[float, float, float], tuple[float, float, float]]]:
    """Axis-aligned metal regions (buckles/clasps) for the leather paint shader."""
    boxes = [
        ((0.0, 11.25, 103.0), (2.2, 0.75, 1.95)),
        ((6.0, 11.0, 98.3), (1.75, 1.0, 1.6)),
    ]
    for s in (-1.0, 1.0):
        boxes.append(((s * 17.4, 5.0, 10.4), (0.7, 1.5, 1.4)))
        boxes.append(((s * 18.9, 3.4, 45.6), (0.6, 1.4, 1.2)))
    for center, outward, size in (
        ((-15.6, 4.6, 92.8), (-0.86, 0.5, 0.0), (2.1, 4.2, 4.4)),
        ((16.2, 2.0, 93.4), (0.95, 0.3, 0.0), (1.9, 3.7, 4.0)),
        ((-8.4, -12.3, 95.5), (-0.32, -0.95, 0.0), (1.8, 3.6, 3.7)),
    ):
        n = S.normalize(outward)
        c = S.v3(center) + n * (size[0] + 0.35) + S.v3((0, 0, 1)) * (size[2] * 0.1)
        boxes.append((tuple(c), (0.75, 0.75, 0.7)))
    return boxes
