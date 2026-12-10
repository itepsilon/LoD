"""Dart part definitions: SDF sculpts + explicit ribbon meshes, all in model-space cm.

Model space: +X = character left, +Y = forward, +Z = up, floor at Z = 0 (UE mesh space).
Each builder returns Part objects consumed by build_dart.py (Blender side).
"""
from __future__ import annotations

from dataclasses import dataclass, field as dc_field

import numpy as np

import dart_sdf as S
from dart_sdf import Field, box, capsule, ellipsoid, octahedron, ring, round_cone, sphere, torus

Steps = list[tuple[str, S.Prim, float]]


@dataclass
class Part:
    name: str
    slot: str
    verts: np.ndarray
    faces: np.ndarray
    bones: tuple[str, ...]
    target_tris: int
    rigid: dict[str, float] | None = None
    tags: dict = dc_field(default_factory=dict)


def apply(field: Field, steps: Steps) -> Field:
    for op, prim, k in steps:
        if op == "u":
            field.union(prim, k)
        elif op == "s":
            field.subtract(prim, k)
        else:
            raise ValueError(op)
    return field


def mirror(steps_fn, side: float) -> Steps:
    return steps_fn(side)


def mesh(field: Field, relax: int = 6) -> tuple[np.ndarray, np.ndarray]:
    return S.mesh_field(field, relax=relax)


# ============================================================================= anatomy recipes

def head_steps() -> Steps:
    st: Steps = [
        ("u", ellipsoid((0, -1.0, 171.6), (7.8, 9.4, 9.2)), 0.0),            # cranium
        ("u", ellipsoid((0, 3.0, 166.8), (5.7, 6.6, 5.6)), 3.0),             # midface
        ("u", round_cone((0, 0.8, 164.4), (0, 6.3, 159.5), 5.4, 1.7), 2.6),   # V-shaped jaw to chin
        ("u", round_cone((0, -1.2, 146.5), (0, 0.3, 162.0), 5.2, 4.8), 2.5),  # neck
        ("u", sphere((0, 3.9, 156.6), 0.75), 1.0),                          # larynx
        ("u", round_cone((0, 8.75, 170.3), (0, 10.4, 166.6), 0.6, 0.82), 1.0),  # nose bridge
        ("u", sphere((0, 10.2, 166.3), 0.9), 0.5),                           # nose tip
    ]
    for s in (-1.0, 1.0):
        st += [
            ("u", ellipsoid((s * 4.8, -0.2, 163.0), (1.5, 3.3, 2.2)), 2.6),   # jaw angle
            ("u", ellipsoid((s * 4.5, 5.4, 167.3), (1.7, 1.7, 1.2)), 2.2),    # cheekbone
            ("u", capsule((s * 0.9, 8.45, 171.05), (s * 5.0, 6.9, 171.35), 0.7), 1.8),  # brow ridge
            ("u", ellipsoid((s * 1.02, 9.6, 166.0), (0.66, 0.76, 0.56)), 0.45),  # nostril wing
            ("u", ellipsoid((s * 7.8, -0.8, 168.2), (0.95, 2.2, 2.9), S.rot_axes(0, s * 12.0, s * -8.0)), 0.6),  # ear
        ]
    for s in (-1.0, 1.0):
        st += [
            ("s", ellipsoid((s * 3.2, 9.0, 169.2), (1.85, 1.15, 1.1)), 1.1),  # eye socket
            ("s", sphere((s * 8.6, -0.5, 168.4), 0.8), 0.4),                  # ear bowl
        ]
    for s in (-1.0, 1.0):
        st += [("u", sphere((s * 3.2, 7.05, 169.1), 1.22), 0.3)]             # eyeball
    st += [
        ("u", capsule((-1.6, 8.45, 163.45), (1.6, 8.45, 163.45), 0.34), 0.55),  # upper lip
        ("u", capsule((-1.3, 8.2, 162.6), (1.3, 8.2, 162.6), 0.4), 0.55),       # lower lip
        ("s", capsule((-1.85, 8.85, 163.02), (1.85, 8.85, 163.02), 0.12), 0.2),  # mouth line
    ]
    return st


def arm_steps(side: float) -> Steps:
    """Bare muscular arm from inside the shoulder to the wrist (side=-1 right, +1 left)."""
    s = side
    up_dir = S.normalize((s * 4.0, 4.0, -30.0))
    fa_dir = S.normalize((0.0, 6.0, -26.0))
    up_axes = S.frame_from_axis(up_dir, (0, 1, 0))
    fa_axes = S.frame_from_axis(fa_dir, (0, 1, 0))
    return [
        ("u", capsule((s * 16.5, -0.6, 145.0), (s * 24.0, 0.0, 142.5), 4.9), 0.0),
        ("u", ellipsoid((s * 25.0, 0.3, 141.0), (5.3, 5.7, 6.6), up_axes), 2.0),   # deltoid
        ("u", ellipsoid((s * 23.6, 3.4, 139.4), (3.0, 2.8, 5.4), up_axes), 1.2),  # front delt
        ("u", ellipsoid((s * 23.8, -3.2, 139.6), (3.0, 2.8, 5.4), up_axes), 1.2),  # rear delt
        ("u", round_cone((s * 24.6, 0.0, 141.5), (s * 27.8, 3.6, 115.5), 4.3, 3.5), 2.0),
        ("u", ellipsoid((s * 26.4, 3.0, 128.0), (3.2, 2.9, 7.4), up_axes), 1.5),  # biceps
        ("u", ellipsoid((s * 26.0, -2.3, 130.5), (3.3, 3.0, 8.4), up_axes), 1.5),  # triceps
        ("u", sphere((s * 28.0, 3.4, 114.6), 3.2), 1.4),                           # elbow
        ("u", round_cone((s * 28.0, 4.3, 113.0), (s * 28.0, 9.7, 90.0), 3.8, 2.45), 1.4),
        ("u", ellipsoid((s * 29.1, 5.6, 107.5), (2.9, 2.8, 6.4), fa_axes), 1.2),  # brachioradialis
        ("u", ellipsoid((s * 26.9, 4.9, 106.0), (2.5, 2.5, 6.0), fa_axes), 1.2),  # flexors
    ]


def hand_steps(side: float) -> Steps:
    """Relaxed hand, palm facing the thigh, fingers slightly curled (side=-1 right, +1 left)."""
    s = side
    wrist = S.v3((s * 28.0, 10.0, 88.0))
    d = S.normalize((0.0, 0.22, -0.975))
    v = S.normalize((0.0, 0.975, 0.22))
    palm_n = S.v3((-s, 0.0, 0.0))
    st: Steps = [
        ("u", ellipsoid(wrist + d * 0.6, (1.85, 2.6, 2.4), np.stack([S.v3((1, 0, 0)), v, d])), 0.0),
        ("u", box(wrist + d * 5.0 + palm_n * 0.1, (1.45, 4.0, 4.4), np.stack([S.v3((1, 0, 0)), v, d]), 1.15), 1.0),
        ("u", ellipsoid(wrist + d * 5.6 + palm_n * 0.9 - v * 2.4, (1.0, 1.6, 3.0), np.stack([S.v3((1, 0, 0)), v, d])), 0.8),
    ]
    knuckle_c = wrist + d * 9.3
    fingers = [(2.75, 6.9, 0.86), (0.92, 7.5, 0.9), (-0.92, 7.0, 0.86), (-2.7, 5.7, 0.76)]
    curls = (18.0, 32.0, 24.0)
    for off, length, rad in fingers:
        p = knuckle_c + v * off
        direction = d.copy()
        seg_len = (length * 0.45, length * 0.32, length * 0.23)
        r = rad
        st.append(("u", sphere(p - palm_n * 0.15, rad * 1.02), 0.5))
        for i, (ln, curl) in enumerate(zip(seg_len, curls)):
            ang = np.radians(curl)
            direction = S.normalize(direction * np.cos(ang) + palm_n * np.sin(ang))
            q = p + direction * ln
            r_next = r * (0.9 if i < 2 else 0.82)
            st.append(("u", round_cone(p, q, r, r_next), 0.15 if i else 0.35))
            p, r = q, r_next
    thumb_base = wrist + d * 2.6 + v * 2.6 + palm_n * 0.9
    t_dir = S.normalize(d * 0.55 + v * 0.6 + palm_n * 0.55)
    t1 = thumb_base + t_dir * 3.6
    t_dir2 = S.normalize(t_dir + d * 0.5 + palm_n * 0.2)
    t2 = t1 + t_dir2 * 2.9
    st += [
        ("u", ellipsoid(thumb_base - t_dir * 0.6, (1.5, 1.6, 2.4), S.frame_from_axis(t_dir)), 0.9),  # thenar
        ("u", round_cone(thumb_base, t1, 1.15, 1.0), 0.5),
        ("u", round_cone(t1, t2, 1.0, 0.85), 0.2),
    ]
    return st


def torso_core_steps() -> Steps:
    """Torso volume used both for the inner top and as the armor/strap reference surface."""
    st: Steps = [
        ("u", ellipsoid((0, -0.4, 100.0), (13.8, 9.4, 7.5)), 0.0),
        ("u", ellipsoid((0, 0.6, 111.5), (12.4, 8.7, 10.0)), 8.0),
        ("u", ellipsoid((0, 0.3, 130.5), (16.0, 10.4, 13.6)), 8.0),
        ("u", ellipsoid((0, -3.2, 142.5), (11.0, 5.8, 5.0)), 4.0),
    ]
    for s in (-1.0, 1.0):
        st += [
            ("u", ellipsoid((s * 6.8, 4.2, 135.5), (6.8, 4.8, 5.4)), 4.0),   # pec
            ("u", ellipsoid((s * 11.0, -2.0, 128.0), (4.4, 6.2, 9.5)), 5.0),  # lat
            ("u", capsule((s * 5.5, -0.8, 148.6), (s * 17.5, -0.6, 145.8), 4.2), 4.0),  # trapezius
        ]
    return st


def collar_steps() -> Steps:
    return [
        ("u", round_cone((0, -0.8, 145.0), (0, -0.1, 158.0), 7.6, 6.7), 3.0),
        ("u", torus((0, -0.3, 157.4), 6.85, 0.95, S.rot_axes(-8, 0, 0)), 0.8),
    ]


def leg_trouser_steps(side: float) -> Steps:
    s = side
    leg_axes = S.frame_from_axis((s * 2.2, 2.4, -41.0), (0, 1, 0))
    return [
        ("u", ellipsoid((s * 6.6, -5.4, 92.0), (7.6, 6.6, 8.2)), 3.0),     # seat
        ("u", round_cone((s * 10.0, 0.0, 93.0), (s * 12.2, 2.5, 52.0), 9.0, 7.0), 3.0),
        ("u", sphere((s * 12.2, 3.0, 50.0), 6.9), 2.0),                     # knee
        ("u", round_cone((s * 12.2, 2.6, 50.0), (s * 12.0, 3.5, 41.0), 7.0, 6.1), 2.0),
        ("u", ellipsoid((s * 12.0, 3.4, 45.6), (7.5, 7.5, 3.2)), 1.6),     # bloused over boot cuff
        ("u", box((s * 18.9, 0.9, 71.0), (1.3, 4.3, 5.3), leg_axes, 0.9), 0.6),   # cargo pocket
        ("u", box((s * 19.3, 0.9, 76.2), (1.2, 4.6, 1.25), leg_axes, 0.5), 0.3),  # pocket flap
    ]


def boot_steps(side: float) -> Steps:
    s = side
    return [
        ("u", round_cone((s * 12.0, 3.6, 40.0), (s * 12.0, 4.0, 10.0), 6.5, 5.1), 0.0),
        ("u", ellipsoid((s * 12.0, 4.0, 8.0), (5.2, 6.0, 5.0)), 2.0),
        ("u", box((s * 12.0, 8.6, 4.2), (4.9, 11.2, 3.4), None, 2.6), 2.0),
        ("u", ellipsoid((s * 12.0, 16.6, 4.4), (4.6, 4.6, 3.4)), 1.5),
        ("u", box((s * 12.0, 0.0, 1.6), (4.4, 4.4, 1.6), None, 1.2), 0.6),        # heel block
        ("u", ellipsoid((s * 12.0, 11.4, 1.1), (5.0, 10.6, 1.25)), 0.4),          # contoured forefoot sole
        ("u", box((s * 12.0, 8.2, 0.95), (4.7, 11.4, 0.95), None, 0.85), 0.5),    # flat ground tread
        ("u", round_cone((s * 12.0, 3.5, 44.0), (s * 12.0, 3.6, 36.5), 7.7, 7.1), 0.0),  # folded cuff
        ("s", round_cone((s * 12.0, 3.5, 48.0), (s * 12.0, 3.5, 40.5), 6.3, 6.0), 0.3),  # cuff opening
        ("u", ring((s * 12.0, 4.6, 10.0), 5.4, 0.45, 0.85, S.rot_axes(18, 0, 0), 1.0, 1.12), 0.2),  # ankle strap
        ("u", ring((s * 12.0, 4.0, 22.0), 5.75, 0.4, 0.8, None, 1.0, 1.05), 0.2),   # shaft strap
        ("u", box((s * 17.4, 5.0, 10.4), (0.45, 1.3, 1.2), S.rot_axes(0, 0, 0), 0.2), 0.0),  # buckle
    ]


# ============================================================================= part builders

def build_head() -> Part:
    f = apply(Field((-10.5, -12.0, 144.0), (10.5, 14.0, 182.0), 0.2), head_steps())
    v, q = mesh(f)
    return Part("Head", "Skin", v, q, ("head", "neck_01", "spine_02"), 7000)


def build_right_arm() -> Part:
    f = apply(Field((-36.0, -9.0, 86.0), (-12.0, 16.0, 153.0), 0.28), arm_steps(-1.0))
    v, q = mesh(f)
    return Part("ArmR", "Skin", v, q, ("spine_02", "clavicle_r", "upperarm_r", "lowerarm_r", "hand_r"), 3200)


def build_hand(side: float) -> Part:
    x0, x1 = sorted((side * 23.0, side * 33.5))
    f = apply(Field((x0, 3.0, 66.0), (x1, 20.0, 92.0), 0.15), hand_steps(side))
    v, q = mesh(f)
    sfx = "L" if side > 0 else "R"
    return Part(f"Hand{sfx}", "Skin", v, q, (f"lowerarm_{sfx.lower()}", f"hand_{sfx.lower()}"), 2600)


def build_inner_top() -> Part:
    f = Field((-22.0, -14.0, 94.0), (22.0, 14.0, 160.0), 0.33)
    apply(f, torso_core_steps())
    apply(f, collar_steps())
    # Hollow the collar top so the neck sits inside a rolled rim.
    f.subtract(round_cone((0, -0.4, 150.0), (0, 0.4, 166.0), 5.95, 5.6), 0.3)
    f.intersect(S.half_space((0, 0, 158.6), (0, 0.16, 1.0)), 0.3)
    v, q = mesh(f)
    return Part("InnerTop", "DarkCloth", v, q, ("pelvis", "spine_01", "spine_02", "neck_01", "clavicle_l", "clavicle_r"), 4200)


def build_left_sleeve() -> Part:
    f = Field((12.0, -9.0, 86.0), (36.0, 16.0, 153.0), 0.3)
    s = 1.0
    up_axes = S.frame_from_axis((4.0, 4.0, -30.0), (0, 1, 0))
    apply(f, [
        ("u", capsule((s * 16.5, -0.6, 145.0), (s * 24.0, 0.0, 142.5), 5.2), 0.0),
        ("u", ellipsoid((s * 25.0, 0.3, 141.0), (5.6, 6.0, 6.8), up_axes), 2.0),
        ("u", round_cone((s * 24.6, 0.0, 141.5), (s * 27.8, 3.6, 115.5), 4.9, 4.2), 2.0),
        ("u", sphere((s * 28.0, 3.4, 114.6), 4.0), 1.4),
        ("u", round_cone((s * 28.0, 4.3, 113.0), (s * 28.0, 9.7, 90.0), 4.1, 2.9), 1.4),
    ])
    v, q = mesh(f)
    return Part("SleeveL", "DarkCloth", v, q, ("spine_02", "clavicle_l", "upperarm_l", "lowerarm_l", "hand_l"), 2200)


def build_trousers() -> Part:
    f = Field((-23.0, -15.0, 28.0), (23.0, 15.0, 108.0), 0.38)
    apply(f, [
        ("u", ellipsoid((0, -0.8, 97.0), (15.6, 11.0, 10.5)), 0.0),
        ("u", ellipsoid((0, 0.2, 103.5), (14.5, 10.3, 5.5)), 3.0),
    ])
    apply(f, leg_trouser_steps(1.0))
    apply(f, leg_trouser_steps(-1.0))
    f.intersect(S.half_space((0, 0, 106.8), (0, 0, 1)), 0.0)
    v, q = mesh(f)
    return Part("Trousers", "DarkCloth", v, q, ("pelvis", "spine_01", "thigh_l", "calf_l", "thigh_r", "calf_r"), 5200)


def build_boot(side: float) -> Part:
    x0, x1 = sorted((side * 3.5, side * 20.5))
    f = apply(Field((x0, -7.5, 0.0), (x1, 23.0, 46.0), 0.28), boot_steps(side))
    f.intersect(S.half_space((0, 0, 0.0), (0, 0, -1)), 0.0)
    v, q = mesh(f)
    sfx = "l" if side > 0 else "r"
    return Part(f"Boot{sfx.upper()}", "BrownLeather", v, q, (f"calf_{sfx}", f"foot_{sfx}"), 2600)


def build_body_parts() -> list[Part]:
    return [
        build_head(),
        build_right_arm(),
        build_hand(1.0),
        build_hand(-1.0),
        build_inner_top(),
        build_left_sleeve(),
        build_trousers(),
        build_boot(1.0),
        build_boot(-1.0),
    ]
