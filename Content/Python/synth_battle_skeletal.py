"""Deterministic pure-Python binary glTF 2.0 (.glb) generator for Ascendant starter rigs, clips, and weapons.

Coordinate convention verified against UE 5.8 Interchange GLTFCore ConversionUtilities.h:
  UE mesh space (cm): +X = character left, -X = character right, +Y = character forward (Actor +X after -90 deg Yaw), +Z = up
  ConvertVec3(gltf) = (gltf.x, gltf.z, gltf.y) * 100
  => ue_cm_to_gltf_m(ux, uy, uz) = (ux / 100.0, uz / 100.0, uy / 100.0)
  ConvertQuat(gltf) = (-gltf.x, -gltf.z, -gltf.y, gltf.w)
  => ue_quat_to_gltf(qx, qy, qz, qw) = (-qx, -qz, -qy, qw)
"""

from __future__ import annotations

import json
import math
import os
import struct
from typing import Callable

BONE_HIERARCHY: list[tuple[str, str | None]] = [
    ("root", None),
    ("pelvis", "root"),
    ("spine_01", "pelvis"),
    ("spine_02", "spine_01"),
    ("neck_01", "spine_02"),
    ("head", "neck_01"),
    ("clavicle_l", "spine_02"),
    ("upperarm_l", "clavicle_l"),
    ("lowerarm_l", "upperarm_l"),
    ("hand_l", "lowerarm_l"),
    ("clavicle_r", "spine_02"),
    ("upperarm_r", "clavicle_r"),
    ("lowerarm_r", "upperarm_r"),
    ("hand_r", "lowerarm_r"),
    ("weapon_r", "hand_r"),
    ("thigh_l", "pelvis"),
    ("calf_l", "thigh_l"),
    ("foot_l", "calf_l"),
    ("thigh_r", "pelvis"),
    ("calf_r", "thigh_r"),
    ("foot_r", "calf_r"),
]

BONE_INDEX: dict[str, int] = {name: idx for idx, (name, _) in enumerate(BONE_HIERARCHY)}

HUMANOID_CUES: list[str] = [
    "Idle",
    "AscendedIdle",
    "RunForward",
    "ReturnHome",
    "SlashA",
    "SlashB",
    "StrikeFinisher",
    "DialSlash",
    "WhiffRecoil",
    "EnemyAttack",
    "EnemyHeavyAttack",
    "CounterAttack",
    "EnemyBuff",
    "HitLight",
    "HitHeavy",
    "DefendLoop",
    "AscendTransform",
    "VictoryLoop",
    "DefeatCollapse",
]

DART_ADDITION_CUES: list[str] = [
    "SlashSpin",
    "SlashThrust",
    "SlashUppercut",
    "SlashLeapSlam",
    "SlashKick",
]

DART_BATTLE_CUES: list[str] = HUMANOID_CUES + DART_ADDITION_CUES

DART_FIELD_CUES: list[str] = [
    "FieldIdle",
    "FieldIdleFidget",
    "FieldWalk",
    "FieldRun",
]

BRUTE_CUES: list[str] = [
    "Idle",
    "RunForward",
    "ReturnHome",
    "EnemyAttack",
    "EnemyHeavyAttack",
    "CounterAttack",
    "EnemyBuff",
    "HitLight",
    "HitHeavy",
    "DefeatCollapse",
    "VictoryLoop",
]

WISP_CUES: list[str] = [
    "Idle",
    "RunForward",
    "ReturnHome",
    "EnemyAttack",
    "CounterAttack",
    "EnemyBuff",
    "HitLight",
    "HitHeavy",
    "DefeatCollapse",
    "VictoryLoop",
]

IMPACT_NORMALIZED_TIMES: dict[str, float] = {
    "SlashA": 0.45,
    "SlashB": 0.45,
    "StrikeFinisher": 0.48,
    "DialSlash": 0.45,
    "EnemyAttack": 0.45,
    "EnemyHeavyAttack": 0.48,
    "CounterAttack": 0.45,
    "SlashSpin": 0.48,
    "SlashThrust": 0.42,
    "SlashUppercut": 0.46,
    "SlashLeapSlam": 0.52,
    "SlashKick": 0.44,
}

DART_MATERIAL_SLOTS: tuple[str, ...] = (
    "Slot_0_CrimsonArmor",
    "Slot_1_HairBlonde",
    "Slot_2_HeadbandRed",
    "Slot_3_Skin",
    "Slot_4_DarkCloth",
    "Slot_5_BrownLeather",
)

DART_GLTF_MATERIALS: list[dict] = [
    {"name": "Slot_0_CrimsonArmor", "pbrMetallicRoughness": {"baseColorFactor": [0.62, 0.11, 0.10, 1.0], "metallicFactor": 0.72, "roughnessFactor": 0.30}},
    {"name": "Slot_1_HairBlonde",   "pbrMetallicRoughness": {"baseColorFactor": [0.82, 0.63, 0.38, 1.0], "metallicFactor": 0.05, "roughnessFactor": 0.44}},
    {"name": "Slot_2_HeadbandRed",  "pbrMetallicRoughness": {"baseColorFactor": [0.58, 0.10, 0.11, 1.0], "metallicFactor": 0.00, "roughnessFactor": 0.74}},
    {"name": "Slot_3_Skin",         "pbrMetallicRoughness": {"baseColorFactor": [0.84, 0.62, 0.50, 1.0], "metallicFactor": 0.00, "roughnessFactor": 0.54}},
    {"name": "Slot_4_DarkCloth",    "pbrMetallicRoughness": {"baseColorFactor": [0.11, 0.12, 0.16, 1.0], "metallicFactor": 0.02, "roughnessFactor": 0.84}},
    {"name": "Slot_5_BrownLeather", "pbrMetallicRoughness": {"baseColorFactor": [0.26, 0.15, 0.09, 1.0], "metallicFactor": 0.08, "roughnessFactor": 0.56}},
]


def _v3_add(a: tuple[float, float, float], b: tuple[float, float, float]) -> tuple[float, float, float]:
    return (a[0] + b[0], a[1] + b[1], a[2] + b[2])


def _v3_sub(a: tuple[float, float, float], b: tuple[float, float, float]) -> tuple[float, float, float]:
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def _v3_scale(v: tuple[float, float, float], s: float) -> tuple[float, float, float]:
    return (v[0] * s, v[1] * s, v[2] * s)


def _v3_dot(a: tuple[float, float, float], b: tuple[float, float, float]) -> float:
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def _v3_cross(a: tuple[float, float, float], b: tuple[float, float, float]) -> tuple[float, float, float]:
    return (
        a[1] * b[2] - a[2] * b[1],
        a[2] * b[0] - a[0] * b[2],
        a[0] * b[1] - a[1] * b[0],
    )


def _v3_len(v: tuple[float, float, float]) -> float:
    return math.sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2])


def _v3_norm(
    v: tuple[float, float, float],
    fallback: tuple[float, float, float] = (0.0, 0.0, 1.0),
) -> tuple[float, float, float]:
    mag = _v3_len(v)
    if mag < 1e-8:
        return fallback
    return (v[0] / mag, v[1] / mag, v[2] / mag)


def ue_cm_to_gltf_m(p: tuple[float, float, float]) -> tuple[float, float, float]:
    return (p[0] / 100.0, p[2] / 100.0, p[1] / 100.0)


def ue_dir_to_gltf(d: tuple[float, float, float]) -> tuple[float, float, float]:
    gx, gy, gz = d[0], d[2], d[1]
    mag = math.sqrt(gx * gx + gy * gy + gz * gz)
    if mag < 1e-8:
        return (0.0, 1.0, 0.0)
    return (gx / mag, gy / mag, gz / mag)


def quat_mul(a: tuple[float, float, float, float], b: tuple[float, float, float, float]) -> tuple[float, float, float, float]:
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (
        aw * bx + ax * bw + ay * bz - az * by,
        aw * by - ax * bz + ay * bw + az * bx,
        aw * bz + ax * by - ay * bx + az * bw,
        aw * bw - ax * bx - ay * by - az * bz,
    )


def euler_deg_ue_to_gltf_quat(rx: float, ry: float, rz: float) -> tuple[float, float, float, float]:
    """Converts UE mesh-space Euler rotations (degrees around +X left, +Y forward, +Z up) to glTF quaternion."""
    hx, hy, hz = math.radians(rx) * 0.5, math.radians(ry) * 0.5, math.radians(rz) * 0.5
    qx = (math.sin(hx), 0.0, 0.0, math.cos(hx))
    qy = (0.0, math.sin(hy), 0.0, math.cos(hy))
    qz = (0.0, 0.0, math.sin(hz), math.cos(hz))
    # Apply Z then Y then X in UE space
    ux, uy, uz, uw = quat_mul(qz, quat_mul(qy, qx))
    gx, gy, gz, gw = -ux, -uz, -uy, uw
    mag = math.sqrt(gx * gx + gy * gy + gz * gz + gw * gw)
    if mag < 1e-8:
        return (0.0, 0.0, 0.0, 1.0)
    return (gx / mag, gy / mag, gz / mag, gw / mag)


class MeshBuilder:
    """Builds outward-CCW triangulated geometry in glTF right-handed space with optional bone skinning."""

    def __init__(self, skinned: bool) -> None:
        self.skinned = skinned
        self.positions: list[tuple[float, float, float]] = []
        self.normals: list[tuple[float, float, float]] = []
        self.uvs: list[tuple[float, float]] = []
        self.joints: list[tuple[int, int, int, int]] = []
        self.weights: list[tuple[float, float, float, float]] = []
        self.indices: list[int] = []

    def add_face_ue(
        self,
        verts_ue: list[tuple[float, float, float]],
        outward_dir_ue: tuple[float, float, float],
        bone_idx: int = 0,
        secondary_bone: int = 0,
        secondary_weight: float = 0.0,
    ) -> None:
        pts = [ue_cm_to_gltf_m(v) for v in verts_ue]
        norm = ue_dir_to_gltf(outward_dir_ue)
        w1 = max(0.0, min(1.0, secondary_weight))
        w0 = 1.0 - w1
        base = len(self.positions)
        for k, pt in enumerate(pts):
            self.positions.append(pt)
            self.normals.append(norm)
            self.uvs.append((0.0 if k in (0, 3) else 1.0, 0.0 if k in (0, 1) else 1.0))
            if self.skinned:
                self.joints.append((bone_idx, secondary_bone, 0, 0))
                self.weights.append((w0, w1, 0.0, 0.0))

        tris = [(0, 1, 2)] if len(pts) == 3 else [(0, 1, 2), (0, 2, 3)]
        for a, b, c in tris:
            p0, p1, p2 = pts[a], pts[b], pts[c]
            e1 = (p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2])
            e2 = (p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2])
            cx = e1[1] * e2[2] - e1[2] * e2[1]
            cy = e1[2] * e2[0] - e1[0] * e2[2]
            cz = e1[0] * e2[1] - e1[1] * e2[0]
            if cx * norm[0] + cy * norm[1] + cz * norm[2] < 0.0:
                b, c = c, b
            self.indices.extend([base + a, base + b, base + c])

    def add_tapered_box_ue(
        self,
        center_bottom_ue: tuple[float, float, float],
        height_z: float,
        bot_hx: float,
        bot_hy: float,
        top_hx: float,
        top_hy: float,
        bone_idx: int = 0,
        top_bone_idx: int | None = None,
    ) -> None:
        cx, cy, cz = center_bottom_ue
        z0, z1 = cz, cz + height_z
        b0 = (cx - bot_hx, cy - bot_hy, z0)
        b1 = (cx + bot_hx, cy - bot_hy, z0)
        b2 = (cx + bot_hx, cy + bot_hy, z0)
        b3 = (cx - bot_hx, cy + bot_hy, z0)
        t0 = (cx - top_hx, cy - top_hy, z1)
        t1 = (cx + top_hx, cy - top_hy, z1)
        t2 = (cx + top_hx, cy + top_hy, z1)
        t3 = (cx - top_hx, cy + top_hy, z1)
        sec = bone_idx if top_bone_idx is None else top_bone_idx
        sec_w = 0.0 if top_bone_idx is None else 0.25

        self.add_face_ue([b0, b1, b2, b3], (0.0, 0.0, -1.0), bone_idx)
        self.add_face_ue([t0, t3, t2, t1], (0.0, 0.0, 1.0), sec)
        self.add_face_ue([b3, b2, t2, t3], (0.0, 1.0, 0.0), bone_idx, sec, sec_w)
        self.add_face_ue([b1, b0, t0, t1], (0.0, -1.0, 0.0), bone_idx, sec, sec_w)
        self.add_face_ue([b2, b1, t1, t2], (1.0, 0.0, 0.0), bone_idx, sec, sec_w)
        self.add_face_ue([b0, b3, t3, t0], (-1.0, 0.0, 0.0), bone_idx, sec, sec_w)

    def add_octahedron_ue(
        self,
        center_ue: tuple[float, float, float],
        rx: float,
        ry: float,
        rz: float,
        bone_idx: int = 0,
    ) -> None:
        cx, cy, cz = center_ue
        top = (cx, cy, cz + rz)
        bot = (cx, cy, cz - rz)
        ring = [
            (cx + rx, cy, cz),
            (cx, cy + ry, cz),
            (cx - rx, cy, cz),
            (cx, cy - ry, cz),
        ]
        for i in range(4):
            a = ring[i]
            b = ring[(i + 1) % 4]
            out_up = ((a[0] + b[0]) * 0.5 - cx, (a[1] + b[1]) * 0.5 - cy, rz * 0.5)
            out_dn = ((a[0] + b[0]) * 0.5 - cx, (a[1] + b[1]) * 0.5 - cy, -rz * 0.5)
            self.add_face_ue([a, b, top], out_up, bone_idx)
            self.add_face_ue([b, a, bot], out_dn, bone_idx)

    def add_limb_ue(
        self,
        p0_ue: tuple[float, float, float],
        p1_ue: tuple[float, float, float],
        r0: float,
        r1: float,
        bone_idx: int,
    ) -> None:
        dx, dy, dz = p1_ue[0] - p0_ue[0], p1_ue[1] - p0_ue[1], p1_ue[2] - p0_ue[2]
        length = math.sqrt(dx * dx + dy * dy + dz * dz)
        if length < 1e-4:
            return
        ax, ay, az = dx / length, dy / length, dz / length
        ref = (0.0, 1.0, 0.0) if abs(ay) < 0.9 else (1.0, 0.0, 0.0)
        # u = normalize(cross(axis, ref)), v = cross(axis, u)
        ux = ay * ref[2] - az * ref[1]
        uy = az * ref[0] - ax * ref[2]
        uz = ax * ref[1] - ay * ref[0]
        um = math.sqrt(ux * ux + uy * uy + uz * uz)
        ux, uy, uz = ux / um, uy / um, uz / um
        vx = ay * uz - az * uy
        vy = az * ux - ax * uz
        vz = ax * uy - ay * ux

        sides = 6
        ring0: list[tuple[float, float, float]] = []
        ring1: list[tuple[float, float, float]] = []
        dirs: list[tuple[float, float, float]] = []
        for s in range(sides):
            ang = 2.0 * math.pi * s / sides
            ca, sa = math.cos(ang), math.sin(ang)
            nx = ca * ux + sa * vx
            ny = ca * uy + sa * vy
            nz = ca * uz + sa * vz
            dirs.append((nx, ny, nz))
            ring0.append((p0_ue[0] + nx * r0, p0_ue[1] + ny * r0, p0_ue[2] + nz * r0))
            ring1.append((p1_ue[0] + nx * r1, p1_ue[1] + ny * r1, p1_ue[2] + nz * r1))

        for s in range(sides):
            sn = (s + 1) % sides
            out = (
                dirs[s][0] + dirs[sn][0],
                dirs[s][1] + dirs[sn][1],
                dirs[s][2] + dirs[sn][2],
            )
            self.add_face_ue([ring0[s], ring0[sn], ring1[sn], ring1[s]], out, bone_idx)
        for s in range(1, sides - 1):
            self.add_face_ue([ring0[0], ring0[s + 1], ring0[s]], (-ax, -ay, -az), bone_idx)
            self.add_face_ue([ring1[0], ring1[s], ring1[s + 1]], (ax, ay, az), bone_idx)


class MultiSlotMeshBuilder:
    """Manages ordered material slots, each backed by a skinned MeshBuilder."""

    def __init__(self, slot_names: tuple[str, ...], materials: list[dict], skinned: bool = True) -> None:
        self.slot_names = slot_names
        self.materials = materials
        self.builders: dict[str, MeshBuilder] = {name: MeshBuilder(skinned=skinned) for name in slot_names}

    def slot(self, name: str) -> MeshBuilder:
        return self.builders[name]


def build_humanoid_skeleton_ue() -> dict[str, tuple[float, float, float]]:
    return {
        "root": (0.0, 0.0, 0.0),
        "pelvis": (0.0, 0.0, 96.0),
        "spine_01": (0.0, 0.0, 112.0),
        "spine_02": (0.0, 0.0, 134.0),
        "neck_01": (0.0, 0.0, 152.0),
        "head": (0.0, 0.0, 162.0),
        "clavicle_l": (12.0, 0.0, 146.0),
        "upperarm_l": (24.0, 0.0, 144.0),
        "lowerarm_l": (28.0, 4.0, 114.0),
        "hand_l": (28.0, 10.0, 88.0),
        "clavicle_r": (-12.0, 0.0, 146.0),
        "upperarm_r": (-24.0, 0.0, 144.0),
        "lowerarm_r": (-28.0, 4.0, 114.0),
        "hand_r": (-28.0, 10.0, 88.0),
        "weapon_r": (-28.0, 16.0, 88.0),
        "thigh_l": (11.0, 0.0, 92.0),
        "calf_l": (12.0, 2.0, 48.0),
        "foot_l": (12.0, 4.0, 8.0),
        "thigh_r": (-11.0, 0.0, 92.0),
        "calf_r": (-12.0, 2.0, 48.0),
        "foot_r": (-12.0, 4.0, 8.0),
    }


def build_brute_skeleton_ue() -> dict[str, tuple[float, float, float]]:
    return {
        "root": (0.0, 0.0, 0.0),
        "pelvis": (0.0, 0.0, 92.0),
        "spine_01": (0.0, 2.0, 114.0),
        "spine_02": (0.0, 6.0, 144.0),
        "neck_01": (0.0, 12.0, 164.0),
        "head": (0.0, 16.0, 174.0),
        "clavicle_l": (20.0, 4.0, 156.0),
        "upperarm_l": (40.0, 4.0, 152.0),
        "lowerarm_l": (46.0, 10.0, 114.0),
        "hand_l": (46.0, 18.0, 78.0),
        "clavicle_r": (-20.0, 4.0, 156.0),
        "upperarm_r": (-40.0, 4.0, 152.0),
        "lowerarm_r": (-46.0, 10.0, 114.0),
        "hand_r": (-46.0, 18.0, 78.0),
        "weapon_r": (-46.0, 24.0, 78.0),
        "thigh_l": (18.0, 0.0, 88.0),
        "calf_l": (20.0, 2.0, 46.0),
        "foot_l": (20.0, 6.0, 10.0),
        "thigh_r": (-18.0, 0.0, 88.0),
        "calf_r": (-20.0, 2.0, 46.0),
        "foot_r": (-20.0, 6.0, 10.0),
    }


def build_wisp_skeleton_ue() -> dict[str, tuple[float, float, float]]:
    return {
        "root": (0.0, 0.0, 0.0),
        "pelvis": (0.0, 0.0, 118.0),
        "spine_01": (0.0, 0.0, 128.0),
        "spine_02": (0.0, 0.0, 140.0),
        "neck_01": (0.0, 0.0, 154.0),
        "head": (0.0, 0.0, 164.0),
        "clavicle_l": (16.0, -4.0, 140.0),
        "upperarm_l": (32.0, -8.0, 146.0),
        "lowerarm_l": (48.0, -10.0, 156.0),
        "hand_l": (60.0, -8.0, 162.0),
        "clavicle_r": (-16.0, -4.0, 140.0),
        "upperarm_r": (-32.0, -8.0, 146.0),
        "lowerarm_r": (-48.0, -10.0, 156.0),
        "hand_r": (-60.0, -8.0, 162.0),
        "weapon_r": (-60.0, -4.0, 162.0),
        "thigh_l": (12.0, 0.0, 102.0),
        "calf_l": (10.0, 0.0, 74.0),
        "foot_l": (6.0, 0.0, 48.0),
        "thigh_r": (-12.0, 0.0, 102.0),
        "calf_r": (-10.0, 0.0, 74.0),
        "foot_r": (-6.0, 0.0, 48.0),
    }


def build_humanoid_mesh(bones: dict[str, tuple[float, float, float]]) -> MeshBuilder:
    mb = MeshBuilder(skinned=True)
    mb.add_tapered_box_ue((0.0, 0.0, 88.0), 22.0, 14.0, 10.0, 13.0, 10.0, BONE_INDEX["pelvis"], BONE_INDEX["spine_01"])
    mb.add_tapered_box_ue((0.0, 0.0, 108.0), 24.0, 13.0, 10.0, 16.0, 12.0, BONE_INDEX["spine_01"], BONE_INDEX["spine_02"])
    mb.add_tapered_box_ue((0.0, 0.0, 130.0), 22.0, 16.0, 12.0, 19.0, 13.0, BONE_INDEX["spine_02"])
    mb.add_tapered_box_ue((0.0, 0.0, 150.0), 10.0, 6.0, 6.0, 5.5, 5.5, BONE_INDEX["neck_01"])
    mb.add_tapered_box_ue((0.0, 1.0, 158.0), 22.0, 9.0, 10.0, 8.0, 9.5, BONE_INDEX["head"])
    # Helmet crest
    mb.add_tapered_box_ue((0.0, 0.0, 178.0), 8.0, 2.5, 11.0, 1.5, 8.0, BONE_INDEX["head"])

    # Pauldrons & arms
    for side in ("l", "r"):
        sign = 1.0 if side == "l" else -1.0
        mb.add_tapered_box_ue((sign * 22.0, 0.0, 138.0), 14.0, 9.0, 11.0, 7.0, 9.0, BONE_INDEX[f"clavicle_{side}"])
        mb.add_limb_ue(bones[f"upperarm_{side}"], bones[f"lowerarm_{side}"], 6.5, 5.5, BONE_INDEX[f"upperarm_{side}"])
        mb.add_limb_ue(bones[f"lowerarm_{side}"], bones[f"hand_{side}"], 5.5, 4.5, BONE_INDEX[f"lowerarm_{side}"])
        mb.add_tapered_box_ue(
            (bones[f"hand_{side}"][0], bones[f"hand_{side}"][1], bones[f"hand_{side}"][2] - 6.0),
            9.0, 4.0, 4.5, 4.5, 5.0, BONE_INDEX[f"hand_{side}"],
        )
        # Legs & boots
        mb.add_limb_ue(bones[f"thigh_{side}"], bones[f"calf_{side}"], 8.5, 6.5, BONE_INDEX[f"thigh_{side}"])
        mb.add_limb_ue(bones[f"calf_{side}"], bones[f"foot_{side}"], 6.5, 5.0, BONE_INDEX[f"calf_{side}"])
        mb.add_tapered_box_ue((bones[f"foot_{side}"][0], bones[f"foot_{side}"][1] + 5.0, 0.0), 10.0, 5.5, 11.0, 5.0, 8.0, BONE_INDEX[f"foot_{side}"])
    return mb


DART_AUTHORED_GLB: str = os.path.normpath(
    os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "SourceArt", "Dart", "Dart_Authored.glb")
)
BROADBLADE_AUTHORED_GLB: str = os.path.normpath(
    os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "SourceArt", "Weapons", "Broadblade_Authored.glb")
)

_GLTF_COMPONENT_FORMATS: dict[int, str] = {5120: "b", 5121: "B", 5122: "h", 5123: "H", 5125: "I", 5126: "f"}
_GLTF_TYPE_COUNTS: dict[str, int] = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}
_GLTF_NORMALIZED_DIVISORS: dict[int, float] = {5120: 127.0, 5121: 255.0, 5122: 32767.0, 5123: 65535.0}


def _read_glb_document(path: str) -> tuple[dict, bytes]:
    with open(path, "rb") as f:
        data = f.read()
    magic, version, _total = struct.unpack_from("<III", data, 0)
    if magic != 0x46546C67 or version != 2:
        raise ValueError(f"{path} is not a glTF 2.0 binary")
    json_len, json_type = struct.unpack_from("<II", data, 12)
    if json_type != 0x4E4F534A:
        raise ValueError(f"{path} missing JSON chunk")
    doc = json.loads(data[20 : 20 + json_len].decode("utf-8"))
    bin_offset = 20 + json_len
    bin_len, bin_type = struct.unpack_from("<II", data, bin_offset)
    if bin_type != 0x004E4942:
        raise ValueError(f"{path} missing BIN chunk")
    return doc, data[bin_offset + 8 : bin_offset + 8 + bin_len]


def _read_gltf_accessor(doc: dict, blob: bytes, accessor_idx: int) -> list[tuple]:
    acc = doc["accessors"][accessor_idx]
    bv = doc["bufferViews"][acc["bufferView"]]
    comp_type = acc["componentType"]
    num_comps = _GLTF_TYPE_COUNTS[acc["type"]]
    elem_fmt = f"<{num_comps}{_GLTF_COMPONENT_FORMATS[comp_type]}"
    elem_size = struct.calcsize(elem_fmt)
    stride = bv.get("byteStride", elem_size)
    base = bv.get("byteOffset", 0) + acc.get("byteOffset", 0)
    divisor = _GLTF_NORMALIZED_DIVISORS.get(comp_type, 1.0) if acc.get("normalized", False) else 1.0
    out: list[tuple] = []
    for i in range(acc["count"]):
        vals = struct.unpack_from(elem_fmt, blob, base + i * stride)
        out.append(tuple(v / divisor for v in vals) if divisor != 1.0 else vals)
    return out


def _f32(v: float) -> float:
    return struct.unpack("<f", struct.pack("<f", v))[0]


def _validate_authored_joint_rest(doc: dict, blob: bytes, joint_names: list[str]) -> None:
    """Ensures the authored skin was bound in the exact synthesized humanoid rest pose."""
    skin = doc["skins"][0]
    if "inverseBindMatrices" not in skin:
        return
    expected_ue = build_humanoid_skeleton_ue()
    ibms = _read_gltf_accessor(doc, blob, skin["inverseBindMatrices"])
    for name, m in zip(joint_names, ibms):
        if name not in expected_ue:
            continue
        # Column-major affine inverse: world_pos = -R^T * t
        r = ((m[0], m[4], m[8]), (m[1], m[5], m[9]), (m[2], m[6], m[10]))
        t = (m[12], m[13], m[14])
        world = tuple(-(r[0][k] * t[0] + r[1][k] * t[1] + r[2][k] * t[2]) for k in range(3))
        exp = ue_cm_to_gltf_m(expected_ue[name])
        err = max(abs(world[k] - exp[k]) for k in range(3))
        if err > 0.005:
            raise ValueError(f"Authored joint {name} rest {world} deviates from synthesized rest {exp} by {err:.4f} m")


def load_authored_multislot_mesh(
    path: str,
    slot_names: tuple[str, ...],
    materials: list[dict],
) -> MultiSlotMeshBuilder:
    """Loads a Blender-authored skinned glb into a MultiSlotMeshBuilder (glTF space, BONE_INDEX joints).

    Primitives are mapped to slots by material name; joints are remapped by skin joint node names.
    Degenerate triangles are dropped, and corners whose smooth normal faces away from their
    triangle are split onto a face-normal duplicate so every corner stays outward-CCW.
    """
    if not os.path.isfile(path):
        raise FileNotFoundError(f"Authored mesh not found: {path} (run scripts/build-dart-blender.sh)")
    doc, blob = _read_glb_document(path)
    if not doc.get("skins"):
        raise ValueError(f"{path} has no skin")
    joint_names = [doc["nodes"][j]["name"] for j in doc["skins"][0]["joints"]]
    unknown = [n for n in joint_names if n not in BONE_INDEX]
    if unknown:
        raise ValueError(f"{path} has joints not in BONE_HIERARCHY: {unknown}")
    _validate_authored_joint_rest(doc, blob, joint_names)
    joint_remap = [BONE_INDEX[n] for n in joint_names]

    mat_names = [m.get("name", "") for m in doc.get("materials", [])]
    multi = MultiSlotMeshBuilder(slot_names, materials, skinned=True)
    for mesh in doc["meshes"]:
        for prim in mesh["primitives"]:
            mat_name = mat_names[prim["material"]] if "material" in prim else ""
            slot_name = next((s for s in slot_names if s == mat_name or s in mat_name), None)
            if slot_name is None:
                raise ValueError(f"{path} primitive material '{mat_name}' matches no slot in {slot_names}")
            mb = multi.slot(slot_name)
            attrs = prim["attributes"]
            positions = _read_gltf_accessor(doc, blob, attrs["POSITION"])
            normals = _read_gltf_accessor(doc, blob, attrs["NORMAL"])
            uvs = _read_gltf_accessor(doc, blob, attrs["TEXCOORD_0"])
            joints = _read_gltf_accessor(doc, blob, attrs["JOINTS_0"])
            weights = _read_gltf_accessor(doc, blob, attrs["WEIGHTS_0"])
            indices = [i[0] for i in _read_gltf_accessor(doc, blob, prim["indices"])]

            base = len(mb.positions)
            for p, n, uv, jt, wt in zip(positions, normals, uvs, joints, weights):
                pairs = sorted(
                    ((float(w), joint_remap[int(j)]) for j, w in zip(jt, wt) if w > 0.0),
                    key=lambda e: (-e[0], e[1]),
                )[:4]
                total = sum(w for w, _ in pairs)
                if total <= 0.0:
                    raise ValueError(f"{path} slot {slot_name} has an unweighted vertex")
                pairs += [(0.0, 0)] * (4 - len(pairs))
                ws = [_f32(w / total) for w, _ in pairs]
                ws[0] = _f32(1.0 - sum(ws[1:]))
                n_len = math.sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]) or 1.0
                mb.positions.append((p[0], p[1], p[2]))
                mb.normals.append((_f32(n[0] / n_len), _f32(n[1] / n_len), _f32(n[2] / n_len)))
                mb.uvs.append((uv[0], uv[1]))
                mb.joints.append(tuple(j for _, j in pairs))
                mb.weights.append(tuple(ws))

            for t in range(0, len(indices) - 2, 3):
                tri = [base + indices[t], base + indices[t + 1], base + indices[t + 2]]
                p0, p1, p2 = (mb.positions[i] for i in tri)
                e1 = (p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2])
                e2 = (p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2])
                c = (e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0])
                c_len = math.sqrt(c[0] * c[0] + c[1] * c[1] + c[2] * c[2])
                if c_len < 1e-10:
                    continue
                face_n = (_f32(c[0] / c_len), _f32(c[1] / c_len), _f32(c[2] / c_len))
                for k in range(3):
                    n = mb.normals[tri[k]]
                    if c[0] * n[0] + c[1] * n[1] + c[2] * n[2] <= c_len * 1e-4:
                        src = tri[k]
                        mb.positions.append(mb.positions[src])
                        mb.normals.append(face_n)
                        mb.uvs.append(mb.uvs[src])
                        mb.joints.append(mb.joints[src])
                        mb.weights.append(mb.weights[src])
                        tri[k] = len(mb.positions) - 1
                mb.indices.extend(tri)

    for slot_name in slot_names:
        if not multi.slot(slot_name).indices:
            raise ValueError(f"{path} provides no triangles for slot {slot_name}")
    return multi


def build_dart_mesh(bones: dict[str, tuple[float, float, float]]) -> MultiSlotMeshBuilder:
    """Loads Dart's Blender-authored 6-slot mesh (see Content/SourceArt/Dart/build_dart.py)."""
    del bones  # Authored mesh is bound to build_humanoid_skeleton_ue() rest pose (validated on load).
    return load_authored_multislot_mesh(DART_AUTHORED_GLB, DART_MATERIAL_SLOTS, DART_GLTF_MATERIALS)


def build_brute_mesh(bones: dict[str, tuple[float, float, float]]) -> MeshBuilder:
    mb = MeshBuilder(skinned=True)
    mb.add_tapered_box_ue((0.0, 0.0, 82.0), 28.0, 24.0, 18.0, 22.0, 18.0, BONE_INDEX["pelvis"], BONE_INDEX["spine_01"])
    mb.add_tapered_box_ue((0.0, 2.0, 108.0), 32.0, 23.0, 18.0, 32.0, 24.0, BONE_INDEX["spine_01"], BONE_INDEX["spine_02"])
    mb.add_tapered_box_ue((0.0, 6.0, 136.0), 30.0, 32.0, 24.0, 36.0, 26.0, BONE_INDEX["spine_02"])
    mb.add_tapered_box_ue((0.0, 14.0, 162.0), 24.0, 13.0, 14.0, 11.0, 12.0, BONE_INDEX["head"])

    for side in ("l", "r"):
        sign = 1.0 if side == "l" else -1.0
        mb.add_tapered_box_ue((sign * 36.0, 4.0, 142.0), 22.0, 16.0, 18.0, 12.0, 14.0, BONE_INDEX[f"clavicle_{side}"])
        mb.add_limb_ue(bones[f"upperarm_{side}"], bones[f"lowerarm_{side}"], 12.0, 10.0, BONE_INDEX[f"upperarm_{side}"])
        mb.add_limb_ue(bones[f"lowerarm_{side}"], bones[f"hand_{side}"], 11.0, 12.0, BONE_INDEX[f"lowerarm_{side}"])
        mb.add_tapered_box_ue(
            (bones[f"hand_{side}"][0], bones[f"hand_{side}"][1], bones[f"hand_{side}"][2] - 12.0),
            16.0, 10.0, 10.0, 11.0, 11.0, BONE_INDEX[f"hand_{side}"],
        )
        mb.add_limb_ue(bones[f"thigh_{side}"], bones[f"calf_{side}"], 13.0, 10.5, BONE_INDEX[f"thigh_{side}"])
        mb.add_limb_ue(bones[f"calf_{side}"], bones[f"foot_{side}"], 11.0, 9.5, BONE_INDEX[f"calf_{side}"])
        mb.add_tapered_box_ue((bones[f"foot_{side}"][0], bones[f"foot_{side}"][1] + 6.0, 0.0), 14.0, 10.0, 16.0, 9.0, 13.0, BONE_INDEX[f"foot_{side}"])
    return mb


def build_wisp_mesh(bones: dict[str, tuple[float, float, float]]) -> MeshBuilder:
    mb = MeshBuilder(skinned=True)
    # Central crystalline core & crown
    mb.add_octahedron_ue((0.0, 0.0, 126.0), 20.0, 20.0, 26.0, BONE_INDEX["spine_01"])
    mb.add_octahedron_ue((0.0, 0.0, 164.0), 12.0, 12.0, 16.0, BONE_INDEX["head"])
    # Articulated wing shards & floating tail spikes
    for side in ("l", "r"):
        sign = 1.0 if side == "l" else -1.0
        mb.add_octahedron_ue(bones[f"upperarm_{side}"], 14.0, 7.0, 20.0, BONE_INDEX[f"upperarm_{side}"])
        mb.add_octahedron_ue(bones[f"lowerarm_{side}"], 12.0, 6.0, 24.0, BONE_INDEX[f"lowerarm_{side}"])
        mb.add_octahedron_ue((bones[f"hand_{side}"][0] + sign * 4.0, bones[f"hand_{side}"][1], bones[f"hand_{side}"][2]), 8.0, 5.0, 16.0, BONE_INDEX[f"hand_{side}"])
        mb.add_limb_ue(bones[f"thigh_{side}"], bones[f"calf_{side}"], 6.5, 4.5, BONE_INDEX[f"thigh_{side}"])
        mb.add_limb_ue(bones[f"calf_{side}"], bones[f"foot_{side}"], 4.5, 1.5, BONE_INDEX[f"calf_{side}"])
    return mb


def load_authored_static_mesh(path: str) -> MeshBuilder:
    """Loads a Blender-authored static glb into a MeshBuilder (glTF space, outward-CCW guaranteed)."""
    doc, blob = _read_glb_document(path)
    mb = MeshBuilder(skinned=False)
    for mesh in doc["meshes"]:
        for prim in mesh["primitives"]:
            attrs = prim["attributes"]
            positions = _read_gltf_accessor(doc, blob, attrs["POSITION"])
            normals = _read_gltf_accessor(doc, blob, attrs["NORMAL"])
            uvs = _read_gltf_accessor(doc, blob, attrs["TEXCOORD_0"]) if "TEXCOORD_0" in attrs else [(0.0, 0.0)] * len(positions)
            indices = [i[0] for i in _read_gltf_accessor(doc, blob, prim["indices"])]

            base = len(mb.positions)
            for p, n, uv in zip(positions, normals, uvs):
                n_len = math.sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]) or 1.0
                mb.positions.append((p[0], p[1], p[2]))
                mb.normals.append((_f32(n[0] / n_len), _f32(n[1] / n_len), _f32(n[2] / n_len)))
                mb.uvs.append((uv[0], uv[1]))

            for t in range(0, len(indices) - 2, 3):
                tri = [base + indices[t], base + indices[t + 1], base + indices[t + 2]]
                p0, p1, p2 = (mb.positions[i] for i in tri)
                e1 = (p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2])
                e2 = (p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2])
                c = (e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0])
                c_len = math.sqrt(c[0] * c[0] + c[1] * c[1] + c[2] * c[2])
                if c_len < 1e-10:
                    continue
                face_n = (_f32(c[0] / c_len), _f32(c[1] / c_len), _f32(c[2] / c_len))
                for k in range(3):
                    n = mb.normals[tri[k]]
                    if c[0] * n[0] + c[1] * n[1] + c[2] * n[2] <= c_len * 1e-4:
                        src = tri[k]
                        mb.positions.append(mb.positions[src])
                        mb.normals.append(face_n)
                        mb.uvs.append(mb.uvs[src])
                        tri[k] = len(mb.positions) - 1
                mb.indices.extend(tri)
    return mb


def build_weapon_broadblade() -> MeshBuilder:
    if os.path.isfile(BROADBLADE_AUTHORED_GLB):
        return load_authored_static_mesh(BROADBLADE_AUTHORED_GLB)
    mb = MeshBuilder(skinned=False)
    # Grip (z=-14..+6), pommel, crossguard, beveled broad blade extending along +Z (upward from hand grip)
    mb.add_tapered_box_ue((0.0, 0.0, -20.0), 6.0, 4.0, 4.0, 3.0, 3.0)
    mb.add_tapered_box_ue((0.0, 0.0, -14.0), 20.0, 2.2, 2.6, 2.2, 2.6)
    mb.add_tapered_box_ue((0.0, 0.0, 6.0), 5.0, 14.0, 4.0, 12.0, 3.5)
    mb.add_tapered_box_ue((0.0, 0.0, 11.0), 76.0, 5.5, 1.8, 4.2, 1.4)
    mb.add_tapered_box_ue((0.0, 0.0, 87.0), 18.0, 4.2, 1.4, 0.4, 0.4)
    return mb


def build_weapon_rapier_lance() -> MeshBuilder:
    mb = MeshBuilder(skinned=False)
    mb.add_tapered_box_ue((0.0, 0.0, -16.0), 5.0, 3.2, 3.2, 2.4, 2.4)
    mb.add_tapered_box_ue((0.0, 0.0, -11.0), 17.0, 1.8, 2.0, 1.8, 2.0)
    mb.add_octahedron_ue((0.0, 0.0, 9.0), 7.5, 7.5, 5.5)
    mb.add_tapered_box_ue((0.0, 0.0, 12.0), 92.0, 2.4, 2.4, 1.0, 1.0)
    mb.add_tapered_box_ue((0.0, 0.0, 104.0), 16.0, 1.0, 1.0, 0.25, 0.25)
    return mb


def build_weapon_warhammer() -> MeshBuilder:
    mb = MeshBuilder(skinned=False)
    mb.add_tapered_box_ue((0.0, 0.0, -24.0), 96.0, 2.6, 2.6, 2.8, 2.8)
    # Heavy twin-faced maul head aligned along +Y (forward strike face)
    mb.add_tapered_box_ue((0.0, 0.0, 66.0), 22.0, 9.5, 22.0, 9.0, 20.0)
    mb.add_tapered_box_ue((0.0, 0.0, 88.0), 14.0, 4.0, 4.0, 0.5, 0.5)
    return mb


def _pose_value(
    keys: list[tuple[float, tuple[float, float, float]]],
    u: float,
) -> tuple[float, float, float]:
    if u <= keys[0][0]:
        return keys[0][1]
    if u >= keys[-1][0]:
        return keys[-1][1]
    for i in range(len(keys) - 1):
        t0, v0 = keys[i]
        t1, v1 = keys[i + 1]
        if t0 <= u <= t1:
            span = max(1e-6, t1 - t0)
            a = (u - t0) / span
            # Smoothstep for expressive anticipation and follow-through
            s = a * a * (3.0 - 2.0 * a)
            return (
                v0[0] + (v1[0] - v0[0]) * s,
                v0[1] + (v1[1] - v0[1]) * s,
                v0[2] + (v1[2] - v0[2]) * s,
            )
    return keys[-1][1]


def build_clip_tracks(
    cue: str,
    archetype: str,
    rest_pelvis_z_cm: float,
) -> tuple[float, dict[str, list[tuple[float, tuple[float, float, float]]]], list[tuple[float, tuple[float, float, float]]] | None]:
    """Returns (duration_seconds, bone_euler_deg_keys, optional_pelvis_translation_offset_cm_keys)."""
    wisp_scale = 0.6 if archetype == "Wisp" else 1.0
    is_dart = archetype == "Dart"
    pelvis_offset: list[tuple[float, tuple[float, float, float]]] | None = None

    if cue == "Idle":
        if is_dart:
            pelvis_offset = [(0.0, (0.0, 0.0, -2.5)), (0.5, (0.0, 0.0, -5.2)), (1.0, (0.0, 0.0, -2.5))]
            return 1.2, {
                "pelvis": [(0.0, (0.0, 0.0, -18.0)), (0.5, (0.0, 0.0, -20.0)), (1.0, (0.0, 0.0, -18.0))],
                "spine_01": [(0.0, (-6.0, 0.0, 6.0)), (0.5, (-9.0, 0.0, 4.0)), (1.0, (-6.0, 0.0, 6.0))],
                "head": [(0.0, (6.0, 0.0, 12.0)), (0.5, (8.0, 0.0, 14.0)), (1.0, (6.0, 0.0, 12.0))],
                "upperarm_r": [(0.0, (18.0, 18.0, -10.0)), (0.5, (14.0, 16.0, -12.0)), (1.0, (18.0, 18.0, -10.0))],
                "lowerarm_r": [(0.0, (48.0, 0.0, -12.0)), (0.5, (44.0, 0.0, -12.0)), (1.0, (48.0, 0.0, -12.0))],
                "weapon_r": [(0.0, (-84.0, 14.0, 0.0)), (0.5, (-80.0, 16.0, 0.0)), (1.0, (-84.0, 14.0, 0.0))],
                "upperarm_l": [(0.0, (32.0, -18.0, 14.0)), (0.5, (28.0, -16.0, 12.0)), (1.0, (32.0, -18.0, 14.0))],
                "lowerarm_l": [(0.0, (62.0, 0.0, 18.0)), (0.5, (58.0, 0.0, 18.0)), (1.0, (62.0, 0.0, 18.0))],
                "thigh_l": [(0.0, (20.0, -10.0, -4.0)), (0.5, (26.0, -11.0, -4.0)), (1.0, (20.0, -10.0, -4.0))],
                "calf_l": [(0.0, (-34.0, 0.0, 0.0)), (0.5, (-44.0, 0.0, 0.0)), (1.0, (-34.0, 0.0, 0.0))],
                "foot_l": [(0.0, (14.0, 6.0, 0.0)), (0.5, (18.0, 6.0, 0.0)), (1.0, (14.0, 6.0, 0.0))],
                "thigh_r": [(0.0, (-10.0, 10.0, 4.0)), (0.5, (-14.0, 11.0, 4.0)), (1.0, (-10.0, 10.0, 4.0))],
                "calf_r": [(0.0, (-18.0, 0.0, 0.0)), (0.5, (-26.0, 0.0, 0.0)), (1.0, (-18.0, 0.0, 0.0))],
                "foot_r": [(0.0, (20.0, -6.0, 0.0)), (0.5, (26.0, -6.0, 0.0)), (1.0, (20.0, -6.0, 0.0))],
            }, pelvis_offset
        pelvis_offset = [(0.0, (0.0, 0.0, 0.0)), (0.5, (0.0, 0.0, 3.5 if archetype == "Wisp" else -1.8)), (1.0, (0.0, 0.0, 0.0))]
        return 1.4, {
            "spine_01": [(0.0, (-4.0, 0.0, 4.0)), (0.5, (-7.0, 0.0, 2.0)), (1.0, (-4.0, 0.0, 4.0))],
            "upperarm_r": [(0.0, (22.0, 14.0, -8.0)), (0.5, (18.0, 12.0, -10.0)), (1.0, (22.0, 14.0, -8.0))],
            "lowerarm_r": [(0.0, (42.0, 0.0, -10.0)), (0.5, (38.0, 0.0, -10.0)), (1.0, (42.0, 0.0, -10.0))],
            "weapon_r": [(0.0, (-82.0, 0.0, 0.0)), (0.5, (-76.0, 0.0, 0.0)), (1.0, (-82.0, 0.0, 0.0))],
            "upperarm_l": [(0.0, (16.0, -16.0, 8.0)), (0.5, (12.0, -14.0, 6.0)), (1.0, (16.0, -16.0, 8.0))],
            "lowerarm_l": [(0.0, (28.0, 0.0, 6.0)), (0.5, (24.0, 0.0, 6.0)), (1.0, (28.0, 0.0, 6.0))],
            "thigh_l": [(0.0, (14.0 * wisp_scale, 0.0, 0.0)), (0.5, (18.0 * wisp_scale, 0.0, 0.0)), (1.0, (14.0 * wisp_scale, 0.0, 0.0))],
            "calf_l": [(0.0, (-22.0 * wisp_scale, 0.0, 0.0)), (0.5, (-28.0 * wisp_scale, 0.0, 0.0)), (1.0, (-22.0 * wisp_scale, 0.0, 0.0))],
            "thigh_r": [(0.0, (-8.0 * wisp_scale, 0.0, 0.0)), (0.5, (-6.0 * wisp_scale, 0.0, 0.0)), (1.0, (-8.0 * wisp_scale, 0.0, 0.0))],
            "calf_r": [(0.0, (-14.0 * wisp_scale, 0.0, 0.0)), (0.5, (-18.0 * wisp_scale, 0.0, 0.0)), (1.0, (-14.0 * wisp_scale, 0.0, 0.0))],
        }, pelvis_offset

    if cue == "AscendedIdle":
        if is_dart:
            pelvis_offset = [(0.0, (0.0, 0.0, 8.0)), (0.5, (0.0, 0.0, 14.0)), (1.0, (0.0, 0.0, 8.0))]
            return 1.2, {
                "pelvis": [(0.0, (0.0, 0.0, -16.0)), (0.5, (0.0, 0.0, -16.0)), (1.0, (0.0, 0.0, -16.0))],
                "spine_01": [(0.0, (6.0, 0.0, 4.0)), (0.5, (10.0, 0.0, 4.0)), (1.0, (6.0, 0.0, 4.0))],
                "spine_02": [(0.0, (8.0, 0.0, 4.0)), (0.5, (12.0, 0.0, 4.0)), (1.0, (8.0, 0.0, 4.0))],
                "head": [(0.0, (-6.0, 0.0, 10.0)), (0.5, (-10.0, 0.0, 10.0)), (1.0, (-6.0, 0.0, 10.0))],
                "upperarm_r": [(0.0, (36.0, 34.0, -12.0)), (0.5, (42.0, 38.0, -14.0)), (1.0, (36.0, 34.0, -12.0))],
                "lowerarm_r": [(0.0, (34.0, 0.0, -12.0)), (0.5, (30.0, 0.0, -14.0)), (1.0, (34.0, 0.0, -12.0))],
                "weapon_r": [(0.0, (-74.0, 14.0, 0.0)), (0.5, (-78.0, 16.0, 0.0)), (1.0, (-74.0, 14.0, 0.0))],
                "upperarm_l": [(0.0, (44.0, -34.0, 14.0)), (0.5, (50.0, -38.0, 16.0)), (1.0, (44.0, -34.0, 14.0))],
                "lowerarm_l": [(0.0, (48.0, 0.0, 16.0)), (0.5, (44.0, 0.0, 18.0)), (1.0, (48.0, 0.0, 16.0))],
                "thigh_l": [(0.0, (18.0, -10.0, -4.0)), (0.5, (22.0, -11.0, -4.0)), (1.0, (18.0, -10.0, -4.0))],
                "calf_l": [(0.0, (-30.0, 0.0, 0.0)), (0.5, (-36.0, 0.0, 0.0)), (1.0, (-30.0, 0.0, 0.0))],
                "thigh_r": [(0.0, (-12.0, 10.0, 4.0)), (0.5, (-16.0, 11.0, 4.0)), (1.0, (-12.0, 10.0, 4.0))],
                "calf_r": [(0.0, (-22.0, 0.0, 0.0)), (0.5, (-28.0, 0.0, 0.0)), (1.0, (-22.0, 0.0, 0.0))],
            }, pelvis_offset
        pelvis_offset = [(0.0, (0.0, 0.0, 8.0)), (0.5, (0.0, 0.0, 14.0)), (1.0, (0.0, 0.0, 8.0))]
        return 1.2, {
            "spine_02": [(0.0, (8.0, 0.0, 0.0)), (0.5, (12.0, 0.0, 0.0)), (1.0, (8.0, 0.0, 0.0))],
            "upperarm_r": [(0.0, (26.0, 32.0, -12.0)), (0.5, (32.0, 36.0, -14.0)), (1.0, (26.0, 32.0, -12.0))],
            "lowerarm_r": [(0.0, (34.0, 0.0, -12.0)), (0.5, (30.0, 0.0, -14.0)), (1.0, (34.0, 0.0, -12.0))],
            "weapon_r": [(0.0, (-84.0, 0.0, 0.0)), (0.5, (-88.0, 0.0, 0.0)), (1.0, (-84.0, 0.0, 0.0))],
            "upperarm_l": [(0.0, (20.0, -34.0, 12.0)), (0.5, (26.0, -38.0, 14.0)), (1.0, (20.0, -34.0, 12.0))],
            "thigh_l": [(0.0, (16.0, 0.0, 0.0)), (0.5, (20.0, 0.0, 0.0)), (1.0, (16.0, 0.0, 0.0))],
            "calf_l": [(0.0, (-28.0, 0.0, 0.0)), (0.5, (-34.0, 0.0, 0.0)), (1.0, (-28.0, 0.0, 0.0))],
            "thigh_r": [(0.0, (-12.0, 0.0, 0.0)), (0.5, (-16.0, 0.0, 0.0)), (1.0, (-12.0, 0.0, 0.0))],
            "calf_r": [(0.0, (-20.0, 0.0, 0.0)), (0.5, (-26.0, 0.0, 0.0)), (1.0, (-20.0, 0.0, 0.0))],
        }, pelvis_offset

    if cue == "RunForward":
        # 4-phase athletic run cycle: 0.00 R-contact / L-pushoff, 0.25 R-stance / L-tuck pass,
        # 0.50 L-contact / R-pushoff, 0.75 L-stance / R-tuck pass.
        pelvis_offset = [
            (0.00, (0.0, 0.0, -3.2)),
            (0.25, (0.0, 0.0, 2.4)),
            (0.50, (0.0, 0.0, -3.2)),
            (0.75, (0.0, 0.0, 2.4)),
            (1.00, (0.0, 0.0, -3.2)),
        ]
        return 0.58, {
            "spine_01": [
                (0.00, (-14.0, 0.0, -6.0)),
                (0.25, (-12.0, 0.0, 0.0)),
                (0.50, (-14.0, 0.0, 6.0)),
                (0.75, (-12.0, 0.0, 0.0)),
                (1.00, (-14.0, 0.0, -6.0)),
            ],
            "head": [
                (0.00, (10.0, 0.0, 4.0)),
                (0.50, (10.0, 0.0, -4.0)),
                (1.00, (10.0, 0.0, 4.0)),
            ],
            # Right arm keeps a controlled athletic sword carry; left arm counter-pumps cleanly
            "upperarm_r": [
                (0.00, (-18.0, 14.0, -4.0)),
                (0.25, (-4.0, 14.0, -4.0)),
                (0.50, (14.0, 12.0, -4.0)),
                (0.75, (-4.0, 14.0, -4.0)),
                (1.00, (-18.0, 14.0, -4.0)),
            ],
            "lowerarm_r": [
                (0.00, (30.0, 0.0, -6.0)),
                (0.50, (42.0, 0.0, -6.0)),
                (1.00, (30.0, 0.0, -6.0)),
            ],
            "weapon_r": [
                (0.00, (-72.0, 0.0, 0.0)),
                (0.50, (-84.0, 0.0, 0.0)),
                (1.00, (-72.0, 0.0, 0.0)),
            ],
            "upperarm_l": [
                (0.00, (32.0, -10.0, 4.0)),
                (0.25, (4.0, -10.0, 2.0)),
                (0.50, (-22.0, -12.0, 0.0)),
                (0.75, (4.0, -10.0, 2.0)),
                (1.00, (32.0, -10.0, 4.0)),
            ],
            "lowerarm_l": [
                (0.00, (54.0, 0.0, 4.0)),
                (0.50, (38.0, 0.0, 4.0)),
                (1.00, (54.0, 0.0, 4.0)),
            ],
            "thigh_l": [
                (0.00, (-28.0 * wisp_scale, 0.0, 0.0)),
                (0.25, (10.0 * wisp_scale, 0.0, 0.0)),
                (0.50, (32.0 * wisp_scale, 0.0, 0.0)),
                (0.75, (2.0 * wisp_scale, 0.0, 0.0)),
                (1.00, (-28.0 * wisp_scale, 0.0, 0.0)),
            ],
            "calf_l": [
                (0.00, (-28.0 * wisp_scale, 0.0, 0.0)),
                (0.25, (-72.0 * wisp_scale, 0.0, 0.0)),
                (0.50, (-24.0 * wisp_scale, 0.0, 0.0)),
                (0.75, (-14.0 * wisp_scale, 0.0, 0.0)),
                (1.00, (-28.0 * wisp_scale, 0.0, 0.0)),
            ],
            "foot_l": [
                (0.00, (-20.0 * wisp_scale, 0.0, 0.0)),
                (0.25, (-8.0 * wisp_scale, 0.0, 0.0)),
                (0.50, (8.0 * wisp_scale, 0.0, 0.0)),
                (0.75, (4.0 * wisp_scale, 0.0, 0.0)),
                (1.00, (-20.0 * wisp_scale, 0.0, 0.0)),
            ],
            "thigh_r": [
                (0.00, (32.0 * wisp_scale, 0.0, 0.0)),
                (0.25, (2.0 * wisp_scale, 0.0, 0.0)),
                (0.50, (-28.0 * wisp_scale, 0.0, 0.0)),
                (0.75, (10.0 * wisp_scale, 0.0, 0.0)),
                (1.00, (32.0 * wisp_scale, 0.0, 0.0)),
            ],
            "calf_r": [
                (0.00, (-24.0 * wisp_scale, 0.0, 0.0)),
                (0.25, (-14.0 * wisp_scale, 0.0, 0.0)),
                (0.50, (-28.0 * wisp_scale, 0.0, 0.0)),
                (0.75, (-72.0 * wisp_scale, 0.0, 0.0)),
                (1.00, (-24.0 * wisp_scale, 0.0, 0.0)),
            ],
            "foot_r": [
                (0.00, (8.0 * wisp_scale, 0.0, 0.0)),
                (0.25, (4.0 * wisp_scale, 0.0, 0.0)),
                (0.50, (-20.0 * wisp_scale, 0.0, 0.0)),
                (0.75, (-8.0 * wisp_scale, 0.0, 0.0)),
                (1.00, (8.0 * wisp_scale, 0.0, 0.0)),
            ],
        }, pelvis_offset

    if cue == "ReturnHome":
        pelvis_offset = [(0.0, (0.0, 0.0, 0.0)), (0.45, (0.0, 0.0, 18.0)), (1.0, (0.0, 0.0, 0.0))]
        return 0.40, {
            "spine_01": [(0.0, (-10.0, 0.0, 0.0)), (0.45, (14.0, 0.0, 0.0)), (1.0, (-4.0, 0.0, 0.0))],
            "thigh_l": [(0.0, (14.0, 0.0, 0.0)), (0.45, (36.0, 0.0, 0.0)), (1.0, (14.0, 0.0, 0.0))],
            "calf_l": [(0.0, (-22.0, 0.0, 0.0)), (0.45, (-58.0, 0.0, 0.0)), (1.0, (-22.0, 0.0, 0.0))],
            "thigh_r": [(0.0, (-8.0, 0.0, 0.0)), (0.45, (24.0, 0.0, 0.0)), (1.0, (-8.0, 0.0, 0.0))],
            "calf_r": [(0.0, (-14.0, 0.0, 0.0)), (0.45, (-44.0, 0.0, 0.0)), (1.0, (-14.0, 0.0, 0.0))],
            "upperarm_r": [(0.0, (22.0, 14.0, 0.0)), (0.45, (48.0, 26.0, 0.0)), (1.0, (22.0, 14.0, 0.0))],
            "lowerarm_r": [(0.0, (42.0, 0.0, 0.0)), (0.45, (52.0, 0.0, 0.0)), (1.0, (42.0, 0.0, 0.0))],
            "weapon_r": [(0.0, (-82.0, 0.0, 0.0)), (0.45, (-96.0, 0.0, 0.0)), (1.0, (-82.0, 0.0, 0.0))],
        }, pelvis_offset

    if cue == "SlashA":
        # Full-body diagonal right-high to left-low cleave peaking at ImpactNormalizedTime = 0.45
        if is_dart:
            pelvis_offset = [
                (0.00, (-2.0, -5.0, -4.0)),
                (0.26, (-4.0, -10.0, -8.0)),
                (0.45, (3.0, 15.0, -11.0)),
                (0.76, (3.0, 11.0, -8.0)),
                (1.00, (0.0, 0.0, -2.5)),
            ]
            return 0.62, {
                "pelvis": [(0.0, (0.0, 0.0, 12.0)), (0.26, (0.0, 0.0, 24.0)), (0.45, (0.0, 0.0, -18.0)), (0.76, (0.0, 0.0, -24.0)), (1.0, (0.0, 0.0, -18.0))],
                "spine_01": [(0.0, (-4.0, 0.0, 20.0)), (0.26, (10.0, -6.0, 32.0)), (0.45, (-20.0, 6.0, -22.0)), (0.76, (-16.0, 4.0, -26.0)), (1.0, (-6.0, 0.0, 6.0))],
                "spine_02": [(0.0, (0.0, 0.0, 8.0)), (0.26, (8.0, 0.0, 14.0)), (0.45, (-10.0, 0.0, -10.0)), (0.76, (-8.0, 0.0, -12.0)), (1.0, (0.0, 0.0, 0.0))],
                "head": [(0.0, (4.0, 0.0, -26.0)), (0.26, (-8.0, 0.0, -42.0)), (0.45, (20.0, 0.0, 38.0)), (0.76, (16.0, 0.0, 44.0)), (1.0, (6.0, 0.0, 12.0))],
                "upperarm_r": [(0.0, (78.0, 28.0, 12.0)), (0.26, (138.0, -28.0, 28.0)), (0.45, (68.0, 20.0, -26.0)), (0.76, (48.0, 26.0, -38.0)), (1.0, (18.0, 18.0, -10.0))],
                "lowerarm_r": [(0.0, (46.0, 0.0, 0.0)), (0.26, (50.0, 0.0, 0.0)), (0.45, (14.0, 0.0, 0.0)), (0.76, (24.0, 0.0, 0.0)), (1.0, (48.0, 0.0, -12.0))],
                "weapon_r": [(0.0, (-90.0, 0.0, 0.0)), (0.26, (-100.0, 0.0, 0.0)), (0.45, (-132.0, -18.0, 0.0)), (0.76, (-136.0, -20.0, 0.0)), (1.0, (-84.0, 14.0, 0.0))],
                "upperarm_l": [(0.0, (28.0, -22.0, 8.0)), (0.26, (46.0, -20.0, 14.0)), (0.45, (-28.0, -38.0, 20.0)), (0.76, (-24.0, -34.0, 16.0)), (1.0, (32.0, -18.0, 14.0))],
                "lowerarm_l": [(0.0, (48.0, 0.0, 8.0)), (0.26, (58.0, 0.0, 10.0)), (0.45, (38.0, 0.0, 6.0)), (1.0, (62.0, 0.0, 18.0))],
                "thigh_l": [(0.0, (18.0, -10.0, 0.0)), (0.26, (22.0, -11.0, 0.0)), (0.45, (42.0, -10.0, 0.0)), (0.76, (38.0, -10.0, 0.0)), (1.0, (20.0, -10.0, -4.0))],
                "calf_l": [(0.0, (-28.0, 0.0, 0.0)), (0.26, (-36.0, 0.0, 0.0)), (0.45, (-58.0, 0.0, 0.0)), (0.76, (-52.0, 0.0, 0.0)), (1.0, (-34.0, 0.0, 0.0))],
                "foot_l": [(0.0, (10.0, 6.0, 0.0)), (0.45, (14.0, 6.0, 0.0)), (1.0, (14.0, 6.0, 0.0))],
                "thigh_r": [(0.0, (-12.0, 10.0, 0.0)), (0.26, (-18.0, 11.0, 0.0)), (0.45, (-30.0, 10.0, 0.0)), (0.76, (-26.0, 10.0, 0.0)), (1.0, (-10.0, 10.0, 4.0))],
                "calf_r": [(0.0, (-18.0, 0.0, 0.0)), (0.26, (-26.0, 0.0, 0.0)), (0.45, (-22.0, 0.0, 0.0)), (1.0, (-18.0, 0.0, 0.0))],
                "foot_r": [(0.0, (18.0, -6.0, 0.0)), (0.45, (6.0, -6.0, 0.0)), (1.0, (20.0, -6.0, 0.0))],
            }, pelvis_offset
        pelvis_offset = [
            (0.00, (0.0, -4.0, -2.0)),
            (0.28, (-2.0, -8.0, -4.0)),
            (0.45, (2.0, 10.0, -7.0)),
            (0.75, (2.0, 8.0, -5.0)),
            (1.00, (0.0, 0.0, 0.0)),
        ]
        return 0.60, {
            "spine_01": [(0.0, (-4.0, 0.0, 26.0)), (0.28, (8.0, -4.0, 36.0)), (0.45, (-18.0, 4.0, -24.0)), (0.75, (-14.0, 2.0, -32.0)), (1.0, (-4.0, 0.0, 4.0))],
            "spine_02": [(0.0, (0.0, 0.0, 10.0)), (0.28, (6.0, 0.0, 14.0)), (0.45, (-8.0, 0.0, -10.0)), (0.75, (-6.0, 0.0, -12.0)), (1.0, (0.0, 0.0, 0.0))],
            "head": [(0.0, (4.0, 0.0, -28.0)), (0.28, (-6.0, 0.0, -38.0)), (0.45, (18.0, 0.0, 26.0)), (0.75, (14.0, 0.0, 32.0)), (1.0, (4.0, 0.0, -4.0))],
            "upperarm_r": [(0.0, (70.0, 24.0, 10.0)), (0.28, (132.0, -24.0, 26.0)), (0.45, (64.0, 16.0, -24.0)), (0.75, (46.0, 22.0, -34.0)), (1.0, (22.0, 14.0, -8.0))],
            "lowerarm_r": [(0.0, (44.0, 0.0, 0.0)), (0.28, (48.0, 0.0, 0.0)), (0.45, (16.0, 0.0, 0.0)), (0.75, (24.0, 0.0, 0.0)), (1.0, (42.0, 0.0, -10.0))],
            "weapon_r": [(0.0, (-88.0, 0.0, 0.0)), (0.28, (-98.0, 0.0, 0.0)), (0.45, (-138.0, -14.0, 0.0)), (0.75, (-142.0, -16.0, 0.0)), (1.0, (-82.0, 0.0, 0.0))],
            "upperarm_l": [(0.0, (24.0, -20.0, 6.0)), (0.28, (38.0, -18.0, 12.0)), (0.45, (-24.0, -32.0, 18.0)), (0.75, (-20.0, -28.0, 14.0)), (1.0, (16.0, -16.0, 8.0))],
            "lowerarm_l": [(0.0, (42.0, 0.0, 6.0)), (0.28, (54.0, 0.0, 8.0)), (0.45, (34.0, 0.0, 4.0)), (1.0, (28.0, 0.0, 6.0))],
            "thigh_l": [(0.0, (14.0 * wisp_scale, 0.0, 0.0)), (0.28, (18.0 * wisp_scale, 0.0, 0.0)), (0.45, (36.0 * wisp_scale, 0.0, 0.0)), (0.75, (32.0 * wisp_scale, 0.0, 0.0)), (1.0, (14.0 * wisp_scale, 0.0, 0.0))],
            "calf_l": [(0.0, (-22.0 * wisp_scale, 0.0, 0.0)), (0.28, (-28.0 * wisp_scale, 0.0, 0.0)), (0.45, (-46.0 * wisp_scale, 0.0, 0.0)), (0.75, (-42.0 * wisp_scale, 0.0, 0.0)), (1.0, (-22.0 * wisp_scale, 0.0, 0.0))],
            "foot_l": [(0.0, (8.0 * wisp_scale, 0.0, 0.0)), (0.45, (10.0 * wisp_scale, 0.0, 0.0)), (1.0, (8.0 * wisp_scale, 0.0, 0.0))],
            "thigh_r": [(0.0, (-10.0 * wisp_scale, 0.0, 0.0)), (0.28, (-16.0 * wisp_scale, 0.0, 0.0)), (0.45, (-24.0 * wisp_scale, 0.0, 0.0)), (0.75, (-20.0 * wisp_scale, 0.0, 0.0)), (1.0, (-8.0 * wisp_scale, 0.0, 0.0))],
            "calf_r": [(0.0, (-14.0 * wisp_scale, 0.0, 0.0)), (0.28, (-22.0 * wisp_scale, 0.0, 0.0)), (0.45, (-18.0 * wisp_scale, 0.0, 0.0)), (1.0, (-14.0 * wisp_scale, 0.0, 0.0))],
            "foot_r": [(0.0, (4.0 * wisp_scale, 0.0, 0.0)), (0.45, (-12.0 * wisp_scale, 0.0, 0.0)), (1.0, (4.0 * wisp_scale, 0.0, 0.0))],
        }, pelvis_offset

    if cue == "SlashB":
        # Full-body coiled backhand rising cross-slash peaking at 0.45
        if is_dart:
            pelvis_offset = [
                (0.00, (0.0, -3.0, -5.0)),
                (0.26, (3.0, -7.0, -11.0)),
                (0.45, (-3.0, 14.0, -3.0)),
                (0.76, (-2.0, 10.0, -4.0)),
                (1.00, (0.0, 0.0, -2.5)),
            ]
            return 0.62, {
                "pelvis": [(0.0, (0.0, 0.0, -14.0)), (0.26, (0.0, 0.0, -26.0)), (0.45, (0.0, 0.0, 14.0)), (0.76, (0.0, 0.0, 20.0)), (1.0, (0.0, 0.0, -18.0))],
                "spine_01": [(0.0, (-10.0, 0.0, -20.0)), (0.26, (-16.0, 4.0, -32.0)), (0.45, (-8.0, -4.0, 22.0)), (0.76, (-4.0, -2.0, 28.0)), (1.0, (-6.0, 0.0, 6.0))],
                "spine_02": [(0.0, (0.0, 0.0, -8.0)), (0.26, (-6.0, 0.0, -14.0)), (0.45, (8.0, 0.0, 12.0)), (0.76, (6.0, 0.0, 14.0)), (1.0, (0.0, 0.0, 0.0))],
                "head": [(0.0, (10.0, 0.0, 28.0)), (0.26, (18.0, 0.0, 48.0)), (0.45, (2.0, 0.0, -34.0)), (0.76, (2.0, 0.0, -42.0)), (1.0, (6.0, 0.0, 12.0))],
                "upperarm_r": [(0.0, (34.0, -18.0, -30.0)), (0.26, (44.0, -24.0, -44.0)), (0.45, (82.0, 22.0, 18.0)), (0.76, (94.0, 28.0, 28.0)), (1.0, (18.0, 18.0, -10.0))],
                "lowerarm_r": [(0.0, (48.0, 0.0, 0.0)), (0.26, (54.0, 0.0, 0.0)), (0.45, (14.0, 0.0, 0.0)), (0.76, (20.0, 0.0, 0.0)), (1.0, (48.0, 0.0, -12.0))],
                "weapon_r": [(0.0, (-90.0, 0.0, 0.0)), (0.26, (-96.0, 0.0, 0.0)), (0.45, (-104.0, 22.0, 0.0)), (0.76, (-110.0, 26.0, 0.0)), (1.0, (-84.0, 14.0, 0.0))],
                "upperarm_l": [(0.0, (-10.0, -24.0, 12.0)), (0.26, (-22.0, -28.0, 18.0)), (0.45, (36.0, -24.0, -10.0)), (0.76, (32.0, -24.0, -12.0)), (1.0, (32.0, -18.0, 14.0))],
                "lowerarm_l": [(0.0, (36.0, 0.0, 6.0)), (0.26, (46.0, 0.0, 8.0)), (0.45, (44.0, 0.0, 6.0)), (1.0, (62.0, 0.0, 18.0))],
                "thigh_l": [(0.0, (18.0, -10.0, 0.0)), (0.26, (30.0, -11.0, 0.0)), (0.45, (-22.0, -10.0, 0.0)), (0.76, (-16.0, -10.0, 0.0)), (1.0, (20.0, -10.0, -4.0))],
                "calf_l": [(0.0, (-28.0, 0.0, 0.0)), (0.26, (-50.0, 0.0, 0.0)), (0.45, (-24.0, 0.0, 0.0)), (1.0, (-34.0, 0.0, 0.0))],
                "foot_l": [(0.0, (10.0, 6.0, 0.0)), (0.45, (14.0, 6.0, 0.0)), (1.0, (14.0, 6.0, 0.0))],
                "thigh_r": [(0.0, (-8.0, 10.0, 0.0)), (0.26, (22.0, 11.0, 0.0)), (0.45, (38.0, 10.0, 0.0)), (0.76, (32.0, 10.0, 0.0)), (1.0, (-10.0, 10.0, 4.0))],
                "calf_r": [(0.0, (-18.0, 0.0, 0.0)), (0.26, (-44.0, 0.0, 0.0)), (0.45, (-48.0, 0.0, 0.0)), (1.0, (-18.0, 0.0, 0.0))],
                "foot_r": [(0.0, (14.0, -6.0, 0.0)), (0.45, (14.0, -6.0, 0.0)), (1.0, (20.0, -6.0, 0.0))],
            }, pelvis_offset
        pelvis_offset = [
            (0.00, (0.0, -2.0, -4.0)),
            (0.28, (2.0, -6.0, -9.0)),
            (0.45, (-2.0, 10.0, 2.0)),
            (0.75, (-2.0, 8.0, 0.0)),
            (1.00, (0.0, 0.0, 0.0)),
        ]
        return 0.60, {
            "spine_01": [(0.0, (-10.0, 0.0, -24.0)), (0.28, (-16.0, 4.0, -38.0)), (0.45, (-10.0, -4.0, 22.0)), (0.75, (-6.0, -2.0, 30.0)), (1.0, (-4.0, 0.0, 4.0))],
            "spine_02": [(0.0, (0.0, 0.0, -8.0)), (0.28, (-6.0, 0.0, -14.0)), (0.45, (8.0, 0.0, 10.0)), (0.75, (6.0, 0.0, 12.0)), (1.0, (0.0, 0.0, 0.0))],
            "head": [(0.0, (10.0, 0.0, 26.0)), (0.28, (18.0, 0.0, 42.0)), (0.45, (4.0, 0.0, -26.0)), (0.75, (4.0, 0.0, -34.0)), (1.0, (4.0, 0.0, -4.0))],
            "upperarm_r": [(0.0, (32.0, -18.0, -30.0)), (0.28, (42.0, -24.0, -44.0)), (0.45, (76.0, 18.0, 18.0)), (0.75, (86.0, 24.0, 28.0)), (1.0, (22.0, 14.0, -8.0))],
            "lowerarm_r": [(0.0, (48.0, 0.0, 0.0)), (0.28, (54.0, 0.0, 0.0)), (0.45, (16.0, 0.0, 0.0)), (0.75, (22.0, 0.0, 0.0)), (1.0, (42.0, 0.0, -10.0))],
            "weapon_r": [(0.0, (-90.0, 0.0, 0.0)), (0.28, (-96.0, 0.0, 0.0)), (0.45, (-104.0, 18.0, 0.0)), (0.75, (-110.0, 22.0, 0.0)), (1.0, (-82.0, 0.0, 0.0))],
            "upperarm_l": [(0.0, (-12.0, -24.0, 12.0)), (0.28, (-24.0, -28.0, 18.0)), (0.45, (32.0, -20.0, -10.0)), (0.75, (28.0, -22.0, -12.0)), (1.0, (16.0, -16.0, 8.0))],
            "lowerarm_l": [(0.0, (36.0, 0.0, 6.0)), (0.28, (46.0, 0.0, 8.0)), (0.45, (42.0, 0.0, 4.0)), (1.0, (28.0, 0.0, 6.0))],
            "thigh_l": [(0.0, (16.0 * wisp_scale, 0.0, 0.0)), (0.28, (28.0 * wisp_scale, 0.0, 0.0)), (0.45, (-18.0 * wisp_scale, 0.0, 0.0)), (0.75, (-12.0 * wisp_scale, 0.0, 0.0)), (1.0, (14.0 * wisp_scale, 0.0, 0.0))],
            "calf_l": [(0.0, (-26.0 * wisp_scale, 0.0, 0.0)), (0.28, (-48.0 * wisp_scale, 0.0, 0.0)), (0.45, (-22.0 * wisp_scale, 0.0, 0.0)), (1.0, (-22.0 * wisp_scale, 0.0, 0.0))],
            "thigh_r": [(0.0, (-6.0 * wisp_scale, 0.0, 0.0)), (0.28, (22.0 * wisp_scale, 0.0, 0.0)), (0.45, (30.0 * wisp_scale, 0.0, 0.0)), (0.75, (26.0 * wisp_scale, 0.0, 0.0)), (1.0, (-8.0 * wisp_scale, 0.0, 0.0))],
            "calf_r": [(0.0, (-16.0 * wisp_scale, 0.0, 0.0)), (0.28, (-42.0 * wisp_scale, 0.0, 0.0)), (0.45, (-38.0 * wisp_scale, 0.0, 0.0)), (1.0, (-14.0 * wisp_scale, 0.0, 0.0))],
        }, pelvis_offset

    if cue == "StrikeFinisher":
        # High overhead leaping cleave peaking at ImpactNormalizedTime = 0.48
        if is_dart:
            pelvis_offset = [(0.0, (0.0, -4.0, -5.0)), (0.27, (0.0, 4.0, 24.0)), (0.48, (0.0, 16.0, -11.0)), (0.78, (0.0, 12.0, -7.0)), (1.0, (0.0, 0.0, -2.5))]
            return 0.74, {
                "pelvis": [(0.0, (0.0, 0.0, 8.0)), (0.27, (0.0, 0.0, 14.0)), (0.48, (0.0, 0.0, -14.0)), (0.78, (0.0, 0.0, -18.0)), (1.0, (0.0, 0.0, -18.0))],
                "spine_01": [(0.0, (12.0, 0.0, 12.0)), (0.27, (24.0, 0.0, 16.0)), (0.48, (-28.0, 0.0, -16.0)), (0.78, (-22.0, 0.0, -20.0)), (1.0, (-6.0, 0.0, 6.0))],
                "spine_02": [(0.0, (6.0, 0.0, 6.0)), (0.27, (12.0, 0.0, 8.0)), (0.48, (-10.0, 0.0, -8.0)), (0.78, (-8.0, 0.0, -10.0)), (1.0, (0.0, 0.0, 0.0))],
                "head": [(0.0, (-14.0, 0.0, -16.0)), (0.27, (-28.0, 0.0, -20.0)), (0.48, (28.0, 0.0, 24.0)), (0.78, (22.0, 0.0, 28.0)), (1.0, (6.0, 0.0, 12.0))],
                "upperarm_r": [(0.0, (104.0, 14.0, 0.0)), (0.27, (154.0, -14.0, 10.0)), (0.48, (64.0, 10.0, -10.0)), (0.78, (50.0, 14.0, -14.0)), (1.0, (18.0, 18.0, -10.0))],
                "lowerarm_r": [(0.0, (42.0, 0.0, 0.0)), (0.27, (32.0, 0.0, 0.0)), (0.48, (14.0, 0.0, 0.0)), (1.0, (48.0, 0.0, -12.0))],
                "weapon_r": [(0.0, (-92.0, 0.0, 0.0)), (0.27, (-96.0, 0.0, 0.0)), (0.48, (-158.0, 0.0, 0.0)), (0.78, (-164.0, 0.0, 0.0)), (1.0, (-84.0, 14.0, 0.0))],
                "upperarm_l": [(0.0, (92.0, -16.0, 0.0)), (0.27, (140.0, 14.0, -8.0)), (0.48, (-16.0, -32.0, 18.0)), (1.0, (32.0, -18.0, 14.0))],
                "lowerarm_l": [(0.0, (44.0, 0.0, 0.0)), (0.27, (40.0, 0.0, 0.0)), (0.48, (34.0, 0.0, 6.0)), (1.0, (62.0, 0.0, 18.0))],
                "thigh_l": [(0.0, (18.0, -10.0, 0.0)), (0.27, (42.0, -10.0, 0.0)), (0.48, (46.0, -10.0, 0.0)), (1.0, (20.0, -10.0, -4.0))],
                "calf_l": [(0.0, (-28.0, 0.0, 0.0)), (0.27, (-68.0, 0.0, 0.0)), (0.48, (-64.0, 0.0, 0.0)), (1.0, (-34.0, 0.0, 0.0))],
                "foot_l": [(0.0, (10.0, 6.0, 0.0)), (0.27, (-16.0, 6.0, 0.0)), (0.48, (18.0, 6.0, 0.0)), (1.0, (14.0, 6.0, 0.0))],
                "thigh_r": [(0.0, (-8.0, 10.0, 0.0)), (0.27, (22.0, 10.0, 0.0)), (0.48, (-28.0, 10.0, 0.0)), (1.0, (-10.0, 10.0, 4.0))],
                "calf_r": [(0.0, (-16.0, 0.0, 0.0)), (0.27, (-44.0, 0.0, 0.0)), (0.48, (-24.0, 0.0, 0.0)), (1.0, (-18.0, 0.0, 0.0))],
                "foot_r": [(0.0, (8.0, -6.0, 0.0)), (0.27, (-14.0, -6.0, 0.0)), (0.48, (8.0, -6.0, 0.0)), (1.0, (20.0, -6.0, 0.0))],
            }, pelvis_offset
        pelvis_offset = [(0.0, (0.0, -4.0, -4.0)), (0.28, (0.0, 4.0, 22.0)), (0.48, (0.0, 14.0, -9.0)), (0.78, (0.0, 10.0, -5.0)), (1.0, (0.0, 0.0, 0.0))]
        return 0.72, {
            "spine_01": [(0.0, (10.0, 0.0, 12.0)), (0.28, (22.0, 0.0, 16.0)), (0.48, (-28.0, 0.0, -18.0)), (0.78, (-22.0, 0.0, -22.0)), (1.0, (-4.0, 0.0, 4.0))],
            "spine_02": [(0.0, (4.0, 0.0, 6.0)), (0.28, (10.0, 0.0, 8.0)), (0.48, (-10.0, 0.0, -8.0)), (0.78, (-8.0, 0.0, -10.0)), (1.0, (0.0, 0.0, 0.0))],
            "head": [(0.0, (-12.0, 0.0, -14.0)), (0.28, (-26.0, 0.0, -18.0)), (0.48, (28.0, 0.0, 20.0)), (0.78, (22.0, 0.0, 24.0)), (1.0, (4.0, 0.0, -4.0))],
            "upperarm_r": [(0.0, (96.0, 14.0, 0.0)), (0.28, (148.0, -14.0, 10.0)), (0.48, (66.0, 8.0, -14.0)), (0.78, (50.0, 12.0, -18.0)), (1.0, (22.0, 14.0, -8.0))],
            "lowerarm_r": [(0.0, (42.0, 0.0, 0.0)), (0.28, (36.0, 0.0, 0.0)), (0.48, (14.0, 0.0, 0.0)), (1.0, (42.0, 0.0, -10.0))],
            "weapon_r": [(0.0, (-92.0, 0.0, 0.0)), (0.28, (-96.0, 0.0, 0.0)), (0.48, (-148.0, 0.0, 0.0)), (0.78, (-152.0, 0.0, 0.0)), (1.0, (-82.0, 0.0, 0.0))],
            "upperarm_l": [(0.0, (86.0, -16.0, 0.0)), (0.28, (134.0, 14.0, -8.0)), (0.48, (-12.0, -28.0, 16.0)), (1.0, (16.0, -16.0, 8.0))],
            "lowerarm_l": [(0.0, (44.0, 0.0, 0.0)), (0.28, (42.0, 0.0, 0.0)), (0.48, (30.0, 0.0, 6.0)), (1.0, (28.0, 0.0, 6.0))],
            "thigh_l": [(0.0, (16.0 * wisp_scale, 0.0, 0.0)), (0.28, (38.0 * wisp_scale, 0.0, 0.0)), (0.48, (40.0 * wisp_scale, 0.0, 0.0)), (1.0, (14.0 * wisp_scale, 0.0, 0.0))],
            "calf_l": [(0.0, (-26.0 * wisp_scale, 0.0, 0.0)), (0.28, (-64.0 * wisp_scale, 0.0, 0.0)), (0.48, (-58.0 * wisp_scale, 0.0, 0.0)), (1.0, (-22.0 * wisp_scale, 0.0, 0.0))],
            "foot_l": [(0.0, (8.0 * wisp_scale, 0.0, 0.0)), (0.28, (-16.0 * wisp_scale, 0.0, 0.0)), (0.48, (12.0 * wisp_scale, 0.0, 0.0)), (1.0, (8.0 * wisp_scale, 0.0, 0.0))],
            "thigh_r": [(0.0, (-8.0 * wisp_scale, 0.0, 0.0)), (0.28, (20.0 * wisp_scale, 0.0, 0.0)), (0.48, (-18.0 * wisp_scale, 0.0, 0.0)), (1.0, (-8.0 * wisp_scale, 0.0, 0.0))],
            "calf_r": [(0.0, (-14.0 * wisp_scale, 0.0, 0.0)), (0.28, (-42.0 * wisp_scale, 0.0, 0.0)), (0.48, (-24.0 * wisp_scale, 0.0, 0.0)), (1.0, (-14.0 * wisp_scale, 0.0, 0.0))],
            "foot_r": [(0.0, (4.0 * wisp_scale, 0.0, 0.0)), (0.28, (-14.0 * wisp_scale, 0.0, 0.0)), (0.48, (-10.0 * wisp_scale, 0.0, 0.0)), (1.0, (4.0 * wisp_scale, 0.0, 0.0))],
        }, pelvis_offset

    if cue == "DialSlash":
        if is_dart:
            pelvis_offset = [(0.0, (-2.0, -4.0, 2.0)), (0.45, (2.0, 15.0, -4.0)), (1.0, (0.0, 0.0, 6.0))]
            return 0.46, {
                "pelvis": [(0.0, (0.0, 0.0, 14.0)), (0.45, (0.0, 0.0, -20.0)), (1.0, (0.0, 0.0, -16.0))],
                "spine_01": [(0.0, (-6.0, 0.0, 26.0)), (0.45, (-22.0, 4.0, -26.0)), (1.0, (-4.0, 0.0, 4.0))],
                "spine_02": [(0.0, (0.0, 0.0, 10.0)), (0.45, (-8.0, 0.0, -12.0)), (1.0, (0.0, 0.0, 0.0))],
                "head": [(0.0, (6.0, 0.0, -34.0)), (0.45, (24.0, 0.0, 42.0)), (1.0, (4.0, 0.0, 10.0))],
                "upperarm_r": [(0.0, (104.0, -20.0, 28.0)), (0.45, (72.0, 16.0, -24.0)), (1.0, (36.0, 34.0, -12.0))],
                "lowerarm_r": [(0.0, (44.0, 0.0, 0.0)), (0.45, (14.0, 0.0, 0.0)), (1.0, (34.0, 0.0, -12.0))],
                "weapon_r": [(0.0, (-96.0, 0.0, 0.0)), (0.45, (-132.0, -12.0, 0.0)), (1.0, (-74.0, 14.0, 0.0))],
                "upperarm_l": [(0.0, (36.0, -24.0, 12.0)), (0.45, (-24.0, -36.0, 18.0)), (1.0, (44.0, -34.0, 14.0))],
                "lowerarm_l": [(0.0, (44.0, 0.0, 6.0)), (0.45, (30.0, 0.0, 4.0)), (1.0, (48.0, 0.0, 16.0))],
                "thigh_l": [(0.0, (18.0, -10.0, 0.0)), (0.45, (38.0, -10.0, 0.0)), (1.0, (18.0, -10.0, -4.0))],
                "calf_l": [(0.0, (-28.0, 0.0, 0.0)), (0.45, (-52.0, 0.0, 0.0)), (1.0, (-30.0, 0.0, 0.0))],
                "thigh_r": [(0.0, (-10.0, 10.0, 0.0)), (0.45, (-26.0, 10.0, 0.0)), (1.0, (-12.0, 10.0, 4.0))],
                "calf_r": [(0.0, (-18.0, 0.0, 0.0)), (0.45, (-26.0, 0.0, 0.0)), (1.0, (-22.0, 0.0, 0.0))],
            }, pelvis_offset
        pelvis_offset = [(0.0, (0.0, -4.0, 4.0)), (0.45, (2.0, 12.0, -2.0)), (1.0, (0.0, 0.0, 6.0))]
        return 0.44, {
            "spine_01": [(0.0, (-6.0, 0.0, 30.0)), (0.45, (-20.0, 4.0, -30.0)), (1.0, (-4.0, 0.0, 4.0))],
            "spine_02": [(0.0, (0.0, 0.0, 10.0)), (0.45, (-8.0, 0.0, -12.0)), (1.0, (0.0, 0.0, 0.0))],
            "head": [(0.0, (6.0, 0.0, -32.0)), (0.45, (22.0, 0.0, 32.0)), (1.0, (4.0, 0.0, -4.0))],
            "upperarm_r": [(0.0, (98.0, -18.0, 28.0)), (0.45, (68.0, 14.0, -22.0)), (1.0, (26.0, 18.0, -10.0))],
            "lowerarm_r": [(0.0, (44.0, 0.0, 0.0)), (0.45, (14.0, 0.0, 0.0)), (1.0, (34.0, 0.0, -10.0))],
            "weapon_r": [(0.0, (-96.0, 0.0, 0.0)), (0.45, (-136.0, 0.0, 0.0)), (1.0, (-84.0, 0.0, 0.0))],
            "upperarm_l": [(0.0, (34.0, -22.0, 12.0)), (0.45, (-22.0, -34.0, 18.0)), (1.0, (18.0, -26.0, 10.0))],
            "lowerarm_l": [(0.0, (44.0, 0.0, 6.0)), (0.45, (28.0, 0.0, 4.0)), (1.0, (30.0, 0.0, 6.0))],
            "thigh_l": [(0.0, (16.0 * wisp_scale, 0.0, 0.0)), (0.45, (32.0 * wisp_scale, 0.0, 0.0)), (1.0, (16.0 * wisp_scale, 0.0, 0.0))],
            "calf_l": [(0.0, (-26.0 * wisp_scale, 0.0, 0.0)), (0.45, (-46.0 * wisp_scale, 0.0, 0.0)), (1.0, (-28.0 * wisp_scale, 0.0, 0.0))],
            "thigh_r": [(0.0, (-10.0 * wisp_scale, 0.0, 0.0)), (0.45, (-22.0 * wisp_scale, 0.0, 0.0)), (1.0, (-12.0 * wisp_scale, 0.0, 0.0))],
            "calf_r": [(0.0, (-16.0 * wisp_scale, 0.0, 0.0)), (0.45, (-24.0 * wisp_scale, 0.0, 0.0)), (1.0, (-20.0 * wisp_scale, 0.0, 0.0))],
        }, pelvis_offset

    if cue == "SlashSpin":
        # Full 360-deg hip-to-shoulder rotational cleave peaking at ImpactNormalizedTime = 0.48
        pelvis_offset = [
            (0.00, (0.0, 0.0, -4.0)),
            (0.16, (0.0, -4.0, -7.0)),
            (0.32, (0.0, 2.0, -5.0)),
            (0.48, (2.0, 8.0, -7.0)),
            (0.74, (2.0, 6.0, -6.0)),
            (1.00, (0.0, 0.0, -2.5)),
        ]
        return 0.78, {
            "pelvis": [
                (0.00, (0.0, 0.0, -18.0)),
                (0.16, (0.0, 0.0, 28.0)),
                (0.32, (0.0, 0.0, -150.0)),
                (0.48, (0.0, 0.0, -356.0)),
                (0.74, (0.0, 0.0, -384.0)),
                (1.00, (0.0, 0.0, -378.0)),
            ],
            "spine_01": [(0.00, (-6.0, 0.0, 8.0)), (0.16, (-10.0, 0.0, 22.0)), (0.32, (-12.0, 0.0, -12.0)), (0.48, (-16.0, 4.0, -22.0)), (0.74, (-12.0, 2.0, -18.0)), (1.00, (-6.0, 0.0, 6.0))],
            "spine_02": [(0.00, (0.0, 0.0, 4.0)), (0.16, (0.0, 0.0, 10.0)), (0.48, (-6.0, 0.0, -10.0)), (1.00, (0.0, 0.0, 0.0))],
            "head": [(0.00, (6.0, 0.0, 12.0)), (0.16, (8.0, 0.0, -26.0)), (0.32, (8.0, 0.0, 16.0)), (0.48, (14.0, 0.0, 26.0)), (0.74, (10.0, 0.0, 22.0)), (1.00, (6.0, 0.0, 12.0))],
            "upperarm_r": [(0.00, (18.0, 18.0, -10.0)), (0.16, (58.0, 52.0, 32.0)), (0.48, (84.0, 34.0, 14.0)), (0.74, (64.0, 48.0, -34.0)), (1.00, (18.0, 18.0, -10.0))],
            "lowerarm_r": [(0.00, (48.0, 0.0, -12.0)), (0.16, (32.0, 0.0, -8.0)), (0.48, (14.0, 0.0, -6.0)), (0.74, (24.0, 0.0, -10.0)), (1.00, (48.0, 0.0, -12.0))],
            "weapon_r": [(0.00, (-84.0, 14.0, 0.0)), (0.16, (-96.0, -56.0, 0.0)), (0.48, (-138.0, -28.0, 0.0)), (0.74, (-126.0, -54.0, 0.0)), (1.00, (-84.0, 14.0, 0.0))],
            "upperarm_l": [(0.00, (32.0, -18.0, 14.0)), (0.16, (44.0, -28.0, 18.0)), (0.48, (-18.0, -44.0, 22.0)), (0.74, (-12.0, -34.0, 18.0)), (1.00, (32.0, -18.0, 14.0))],
            "lowerarm_l": [(0.00, (62.0, 0.0, 18.0)), (0.16, (66.0, 0.0, 14.0)), (0.48, (32.0, 0.0, 8.0)), (1.00, (62.0, 0.0, 18.0))],
            "thigh_l": [(0.00, (20.0, -10.0, -4.0)), (0.16, (28.0, -13.0, -8.0)), (0.48, (32.0, -16.0, -10.0)), (0.74, (28.0, -13.0, -6.0)), (1.00, (20.0, -10.0, -4.0))],
            "calf_l": [(0.00, (-34.0, 0.0, 0.0)), (0.16, (-44.0, 0.0, 0.0)), (0.48, (-46.0, 0.0, 0.0)), (1.00, (-34.0, 0.0, 0.0))],
            "foot_l": [(0.00, (14.0, 6.0, 0.0)), (0.48, (14.0, 8.0, 0.0)), (1.00, (14.0, 6.0, 0.0))],
            "thigh_r": [(0.00, (-10.0, 10.0, 4.0)), (0.16, (18.0, 13.0, 8.0)), (0.48, (-16.0, 16.0, 10.0)), (0.74, (-14.0, 13.0, 6.0)), (1.00, (-10.0, 10.0, 4.0))],
            "calf_r": [(0.00, (-18.0, 0.0, 0.0)), (0.16, (-34.0, 0.0, 0.0)), (0.48, (-24.0, 0.0, 0.0)), (1.00, (-18.0, 0.0, 0.0))],
            "foot_r": [(0.00, (20.0, -6.0, 0.0)), (0.48, (16.0, -6.0, 0.0)), (1.00, (20.0, -6.0, 0.0))],
        }, pelvis_offset

    if cue == "SlashThrust":
        # Deep piercing lunge stab peaking at ImpactNormalizedTime = 0.42
        pelvis_offset = [
            (0.00, (0.0, -2.0, -3.0)),
            (0.20, (-2.0, -9.0, -7.0)),
            (0.42, (2.0, 18.0, -12.0)),
            (0.70, (2.0, 12.0, -8.0)),
            (1.00, (0.0, 0.0, -2.5)),
        ]
        return 0.64, {
            "pelvis": [(0.00, (0.0, 0.0, -16.0)), (0.20, (0.0, 0.0, 20.0)), (0.42, (0.0, 0.0, -8.0)), (0.70, (0.0, 0.0, -14.0)), (1.00, (0.0, 0.0, -18.0))],
            "spine_01": [(0.00, (-6.0, 0.0, 6.0)), (0.20, (-8.0, 0.0, 18.0)), (0.42, (-22.0, 4.0, -10.0)), (0.70, (-16.0, 2.0, -10.0)), (1.00, (-6.0, 0.0, 6.0))],
            "spine_02": [(0.00, (0.0, 0.0, 0.0)), (0.20, (2.0, 0.0, 8.0)), (0.42, (-8.0, 0.0, -6.0)), (1.00, (0.0, 0.0, 0.0))],
            "head": [(0.00, (6.0, 0.0, 12.0)), (0.20, (8.0, 0.0, -24.0)), (0.42, (24.0, 0.0, 22.0)), (0.70, (18.0, 0.0, 20.0)), (1.00, (6.0, 0.0, 12.0))],
            "upperarm_r": [(0.00, (18.0, 18.0, -10.0)), (0.20, (-24.0, 20.0, 14.0)), (0.42, (92.0, 6.0, 14.0)), (0.70, (74.0, 10.0, 8.0)), (1.00, (18.0, 18.0, -10.0))],
            "lowerarm_r": [(0.00, (48.0, 0.0, -12.0)), (0.20, (84.0, 0.0, -14.0)), (0.42, (6.0, 0.0, 0.0)), (0.70, (22.0, 0.0, -4.0)), (1.00, (48.0, 0.0, -12.0))],
            "weapon_r": [(0.00, (-84.0, 14.0, 0.0)), (0.20, (-108.0, 8.0, 0.0)), (0.42, (-158.0, 0.0, 0.0)), (0.70, (-144.0, 6.0, 0.0)), (1.00, (-84.0, 14.0, 0.0))],
            "upperarm_l": [(0.00, (32.0, -18.0, 14.0)), (0.20, (42.0, -16.0, 12.0)), (0.42, (-32.0, -34.0, 18.0)), (0.70, (-20.0, -26.0, 14.0)), (1.00, (32.0, -18.0, 14.0))],
            "lowerarm_l": [(0.00, (62.0, 0.0, 18.0)), (0.20, (68.0, 0.0, 14.0)), (0.42, (30.0, 0.0, 6.0)), (1.00, (62.0, 0.0, 18.0))],
            "thigh_l": [(0.00, (20.0, -10.0, -4.0)), (0.20, (26.0, -11.0, 0.0)), (0.42, (48.0, -10.0, 0.0)), (0.70, (38.0, -10.0, 0.0)), (1.00, (20.0, -10.0, -4.0))],
            "calf_l": [(0.00, (-34.0, 0.0, 0.0)), (0.20, (-42.0, 0.0, 0.0)), (0.42, (-66.0, 0.0, 0.0)), (0.70, (-54.0, 0.0, 0.0)), (1.00, (-34.0, 0.0, 0.0))],
            "foot_l": [(0.00, (14.0, 6.0, 0.0)), (0.42, (18.0, 6.0, 0.0)), (1.00, (14.0, 6.0, 0.0))],
            "thigh_r": [(0.00, (-10.0, 10.0, 4.0)), (0.20, (-16.0, 10.0, 0.0)), (0.42, (-34.0, 10.0, 0.0)), (0.70, (-26.0, 10.0, 0.0)), (1.00, (-10.0, 10.0, 4.0))],
            "calf_r": [(0.00, (-18.0, 0.0, 0.0)), (0.20, (-24.0, 0.0, 0.0)), (0.42, (-14.0, 0.0, 0.0)), (1.00, (-18.0, 0.0, 0.0))],
            "foot_r": [(0.00, (20.0, -6.0, 0.0)), (0.42, (-8.0, -6.0, 0.0)), (1.00, (20.0, -6.0, 0.0))],
        }, pelvis_offset

    if cue == "SlashUppercut":
        # Crouch-to-tiptoe ascending diagonal cleave peaking at ImpactNormalizedTime = 0.46
        pelvis_offset = [
            (0.00, (0.0, 0.0, -4.0)),
            (0.20, (-3.0, -6.0, -14.0)),
            (0.46, (2.0, 8.0, 6.0)),
            (0.74, (2.0, 6.0, 2.0)),
            (1.00, (0.0, 0.0, -2.5)),
        ]
        return 0.68, {
            "pelvis": [(0.00, (0.0, 0.0, -16.0)), (0.20, (0.0, 0.0, 28.0)), (0.46, (0.0, 0.0, -12.0)), (0.74, (0.0, 0.0, -18.0)), (1.00, (0.0, 0.0, -18.0))],
            "spine_01": [(0.00, (-6.0, 0.0, 6.0)), (0.20, (-24.0, 6.0, 26.0)), (0.46, (10.0, -4.0, -12.0)), (0.74, (10.0, -2.0, -18.0)), (1.00, (-6.0, 0.0, 6.0))],
            "spine_02": [(0.00, (0.0, 0.0, 0.0)), (0.20, (-10.0, 0.0, 10.0)), (0.46, (6.0, 0.0, -4.0)), (1.00, (0.0, 0.0, 0.0))],
            "head": [(0.00, (6.0, 0.0, 12.0)), (0.20, (24.0, 0.0, -34.0)), (0.46, (-8.0, 0.0, 24.0)), (0.74, (-6.0, 0.0, 28.0)), (1.00, (6.0, 0.0, 12.0))],
            "upperarm_r": [(0.00, (18.0, 18.0, -10.0)), (0.20, (14.0, 36.0, 16.0)), (0.46, (82.0, 12.0, -8.0)), (0.74, (132.0, -14.0, -20.0)), (1.00, (18.0, 18.0, -10.0))],
            "lowerarm_r": [(0.00, (48.0, 0.0, -12.0)), (0.20, (22.0, 0.0, -10.0)), (0.46, (16.0, 0.0, 0.0)), (0.74, (18.0, 0.0, 0.0)), (1.00, (48.0, 0.0, -12.0))],
            "weapon_r": [(0.00, (-84.0, 14.0, 0.0)), (0.20, (-124.0, 18.0, 0.0)), (0.46, (-170.0, -8.0, 0.0)), (0.74, (-164.0, -18.0, 0.0)), (1.00, (-84.0, 14.0, 0.0))],
            "upperarm_l": [(0.00, (32.0, -18.0, 14.0)), (0.20, (44.0, -18.0, 10.0)), (0.46, (-22.0, -30.0, 14.0)), (1.00, (32.0, -18.0, 14.0))],
            "lowerarm_l": [(0.00, (62.0, 0.0, 18.0)), (0.20, (66.0, 0.0, 12.0)), (0.46, (34.0, 0.0, 6.0)), (1.00, (62.0, 0.0, 18.0))],
            "thigh_l": [(0.00, (20.0, -10.0, -4.0)), (0.20, (44.0, -11.0, 0.0)), (0.46, (18.0, -10.0, 0.0)), (0.74, (22.0, -10.0, 0.0)), (1.00, (20.0, -10.0, -4.0))],
            "calf_l": [(0.00, (-34.0, 0.0, 0.0)), (0.20, (-68.0, 0.0, 0.0)), (0.46, (-18.0, 0.0, 0.0)), (1.00, (-34.0, 0.0, 0.0))],
            "foot_l": [(0.00, (14.0, 6.0, 0.0)), (0.20, (24.0, 6.0, 0.0)), (0.46, (-14.0, 6.0, 0.0)), (1.00, (14.0, 6.0, 0.0))],
            "thigh_r": [(0.00, (-10.0, 10.0, 4.0)), (0.20, (28.0, 11.0, 0.0)), (0.46, (-14.0, 10.0, 0.0)), (1.00, (-10.0, 10.0, 4.0))],
            "calf_r": [(0.00, (-18.0, 0.0, 0.0)), (0.20, (-52.0, 0.0, 0.0)), (0.46, (-12.0, 0.0, 0.0)), (1.00, (-18.0, 0.0, 0.0))],
            "foot_r": [(0.00, (20.0, -6.0, 0.0)), (0.20, (22.0, -6.0, 0.0)), (0.46, (-12.0, -6.0, 0.0)), (1.00, (20.0, -6.0, 0.0))],
        }, pelvis_offset

    if cue == "SlashLeapSlam":
        # Airborne +50 cm vault + overhead windup -> crushing plunge slam at ImpactNormalizedTime = 0.52
        pelvis_offset = [
            (0.00, (0.0, 0.0, -3.0)),
            (0.14, (0.0, -4.0, -12.0)),
            (0.32, (0.0, 4.0, 50.0)),
            (0.52, (0.0, 14.0, -8.0)),
            (0.74, (0.0, 10.0, -12.0)),
            (1.00, (0.0, 0.0, -2.5)),
        ]
        return 0.90, {
            "pelvis": [(0.00, (0.0, 0.0, -14.0)), (0.14, (0.0, 0.0, 6.0)), (0.32, (-8.0, 0.0, 10.0)), (0.52, (0.0, 0.0, -14.0)), (0.74, (0.0, 0.0, -16.0)), (1.00, (0.0, 0.0, -18.0))],
            "spine_01": [(0.00, (-6.0, 0.0, 6.0)), (0.14, (-18.0, 0.0, 10.0)), (0.32, (18.0, 0.0, 12.0)), (0.52, (-30.0, 0.0, -14.0)), (0.74, (-24.0, 0.0, -16.0)), (1.00, (-6.0, 0.0, 6.0))],
            "spine_02": [(0.00, (0.0, 0.0, 0.0)), (0.32, (10.0, 0.0, 6.0)), (0.52, (-12.0, 0.0, -6.0)), (1.00, (0.0, 0.0, 0.0))],
            "head": [(0.00, (6.0, 0.0, 12.0)), (0.14, (16.0, 0.0, -10.0)), (0.32, (-22.0, 0.0, -16.0)), (0.52, (28.0, 0.0, 22.0)), (0.74, (22.0, 0.0, 24.0)), (1.00, (6.0, 0.0, 12.0))],
            "upperarm_r": [(0.00, (24.0, 18.0, -10.0)), (0.14, (86.0, 16.0, 0.0)), (0.32, (128.0, -16.0, 10.0)), (0.52, (64.0, 12.0, -10.0)), (0.74, (52.0, 14.0, -12.0)), (1.00, (18.0, 18.0, -10.0))],
            "lowerarm_r": [(0.00, (48.0, 0.0, -12.0)), (0.32, (20.0, 0.0, 0.0)), (0.52, (12.0, 0.0, 0.0)), (1.00, (48.0, 0.0, -12.0))],
            "weapon_r": [(0.00, (-84.0, 14.0, 0.0)), (0.32, (-134.0, 0.0, 0.0)), (0.52, (-158.0, 0.0, 0.0)), (0.74, (-162.0, 0.0, 0.0)), (1.00, (-84.0, 14.0, 0.0))],
            "upperarm_l": [(0.00, (32.0, -18.0, 14.0)), (0.14, (78.0, -16.0, 0.0)), (0.32, (144.0, 16.0, -10.0)), (0.52, (-20.0, -34.0, 18.0)), (1.00, (32.0, -18.0, 14.0))],
            "lowerarm_l": [(0.00, (62.0, 0.0, 18.0)), (0.32, (34.0, 0.0, 0.0)), (0.52, (34.0, 0.0, 6.0)), (1.00, (62.0, 0.0, 18.0))],
            "thigh_l": [(0.00, (20.0, -10.0, -4.0)), (0.14, (44.0, -10.0, 0.0)), (0.32, (58.0, -10.0, 0.0)), (0.52, (44.0, -10.0, 0.0)), (0.74, (46.0, -10.0, 0.0)), (1.00, (20.0, -10.0, -4.0))],
            "calf_l": [(0.00, (-34.0, 0.0, 0.0)), (0.14, (-72.0, 0.0, 0.0)), (0.32, (-96.0, 0.0, 0.0)), (0.52, (-64.0, 0.0, 0.0)), (0.74, (-68.0, 0.0, 0.0)), (1.00, (-34.0, 0.0, 0.0))],
            "foot_l": [(0.00, (14.0, 6.0, 0.0)), (0.32, (-22.0, 6.0, 0.0)), (0.52, (18.0, 6.0, 0.0)), (1.00, (14.0, 6.0, 0.0))],
            "thigh_r": [(0.00, (-10.0, 10.0, 4.0)), (0.14, (32.0, 10.0, 0.0)), (0.32, (38.0, 10.0, 0.0)), (0.52, (-24.0, 10.0, 0.0)), (1.00, (-10.0, 10.0, 4.0))],
            "calf_r": [(0.00, (-18.0, 0.0, 0.0)), (0.14, (-58.0, 0.0, 0.0)), (0.32, (-76.0, 0.0, 0.0)), (0.52, (-22.0, 0.0, 0.0)), (1.00, (-18.0, 0.0, 0.0))],
            "foot_r": [(0.00, (20.0, -6.0, 0.0)), (0.32, (-18.0, -6.0, 0.0)), (0.52, (10.0, -6.0, 0.0)), (1.00, (20.0, -6.0, 0.0))],
        }, pelvis_offset

    if cue == "SlashKick":
        # Athletic high front-side combat kick with swept-back broadblade counterbalance at ImpactNormalizedTime = 0.44
        pelvis_offset = [
            (0.00, (0.0, 0.0, -2.5)),
            (0.18, (2.0, -4.0, -6.0)),
            (0.44, (4.0, 12.0, -2.0)),
            (0.74, (2.0, 4.0, -5.0)),
            (1.00, (0.0, 0.0, -2.5)),
        ]
        return 0.78, {
            "pelvis": [(0.00, (0.0, 0.0, -16.0)), (0.18, (4.0, 0.0, -28.0)), (0.44, (18.0, -10.0, 12.0)), (0.74, (4.0, 0.0, -10.0)), (1.00, (0.0, 0.0, -18.0))],
            "spine_01": [(0.00, (-6.0, 0.0, 6.0)), (0.18, (-8.0, 0.0, 12.0)), (0.44, (14.0, -6.0, -10.0)), (1.00, (-6.0, 0.0, 6.0))],
            "head": [(0.00, (6.0, 0.0, 12.0)), (0.44, (-16.0, 8.0, -4.0)), (1.00, (6.0, 0.0, 12.0))],
            "upperarm_r": [(0.00, (18.0, 18.0, -10.0)), (0.18, (4.0, 22.0, 6.0)), (0.44, (-44.0, 32.0, 18.0)), (0.74, (-10.0, 24.0, 6.0)), (1.00, (18.0, 18.0, -10.0))],
            "lowerarm_r": [(0.00, (48.0, 0.0, -12.0)), (0.44, (22.0, 0.0, -10.0)), (1.00, (48.0, 0.0, -12.0))],
            "weapon_r": [(0.00, (-84.0, 14.0, 0.0)), (0.44, (108.0, 22.0, 0.0)), (1.00, (-84.0, 14.0, 0.0))],
            "upperarm_l": [(0.00, (32.0, -18.0, 14.0)), (0.44, (48.0, -24.0, 18.0)), (1.00, (32.0, -18.0, 14.0))],
            "lowerarm_l": [(0.00, (62.0, 0.0, 18.0)), (0.44, (68.0, 0.0, 14.0)), (1.00, (62.0, 0.0, 18.0))],
            "thigh_l": [(0.00, (20.0, -10.0, -4.0)), (0.18, (24.0, -8.0, 0.0)), (0.44, (14.0, -6.0, 0.0)), (1.00, (20.0, -10.0, -4.0))],
            "calf_l": [(0.00, (-34.0, 0.0, 0.0)), (0.18, (-38.0, 0.0, 0.0)), (0.44, (-22.0, 0.0, 0.0)), (1.00, (-34.0, 0.0, 0.0))],
            "foot_l": [(0.00, (14.0, 6.0, 0.0)), (0.44, (10.0, 4.0, 0.0)), (1.00, (14.0, 6.0, 0.0))],
            "thigh_r": [(0.00, (-10.0, 10.0, 4.0)), (0.18, (46.0, 8.0, 0.0)), (0.44, (86.0, 10.0, 0.0)), (0.74, (32.0, 10.0, 0.0)), (1.00, (-10.0, 10.0, 4.0))],
            "calf_r": [(0.00, (-18.0, 0.0, 0.0)), (0.18, (-78.0, 0.0, 0.0)), (0.44, (-6.0, 0.0, 0.0)), (0.74, (-54.0, 0.0, 0.0)), (1.00, (-18.0, 0.0, 0.0))],
            "foot_r": [(0.00, (20.0, -6.0, 0.0)), (0.44, (-18.0, 0.0, 0.0)), (1.00, (20.0, -6.0, 0.0))],
        }, pelvis_offset

    if cue == "WhiffRecoil":
        pelvis_offset = [(0.0, (0.0, 4.0, -3.0)), (0.35, (0.0, -8.0, -5.0)), (1.0, (0.0, 0.0, 0.0))]
        return 0.42, {
            "spine_01": [(0.0, (-16.0, 0.0, -24.0)), (0.35, (22.0, -10.0, 18.0)), (1.0, (-4.0, 0.0, 4.0))],
            "head": [(0.0, (14.0, 0.0, 20.0)), (0.35, (14.0, 6.0, -16.0)), (1.0, (4.0, 0.0, -4.0))],
            "upperarm_r": [(0.0, (48.0, 20.0, -20.0)), (0.35, (84.0, -16.0, 34.0)), (1.0, (22.0, 14.0, -8.0))],
            "lowerarm_r": [(0.0, (20.0, 0.0, 0.0)), (0.35, (38.0, 0.0, 0.0)), (1.0, (42.0, 0.0, -10.0))],
            "weapon_r": [(0.0, (-148.0, 0.0, 0.0)), (0.35, (-84.0, 0.0, 0.0)), (1.0, (-82.0, 0.0, 0.0))],
            "upperarm_l": [(0.0, (14.0, -20.0, 0.0)), (0.35, (54.0, -34.0, -16.0)), (1.0, (16.0, -16.0, 8.0))],
            "thigh_l": [(0.0, (22.0 * wisp_scale, 0.0, 0.0)), (0.35, (18.0 * wisp_scale, 0.0, 0.0)), (1.0, (14.0 * wisp_scale, 0.0, 0.0))],
            "calf_l": [(0.0, (-34.0 * wisp_scale, 0.0, 0.0)), (0.35, (-34.0 * wisp_scale, 0.0, 0.0)), (1.0, (-22.0 * wisp_scale, 0.0, 0.0))],
            "thigh_r": [(0.0, (-12.0 * wisp_scale, 0.0, 0.0)), (0.35, (14.0 * wisp_scale, 0.0, 0.0)), (1.0, (-8.0 * wisp_scale, 0.0, 0.0))],
            "calf_r": [(0.0, (-18.0 * wisp_scale, 0.0, 0.0)), (0.35, (-32.0 * wisp_scale, 0.0, 0.0)), (1.0, (-14.0 * wisp_scale, 0.0, 0.0))],
        }, pelvis_offset

    if cue in ("EnemyAttack", "CounterAttack"):
        pelvis_offset = [(0.0, (0.0, -6.0, -3.0)), (0.45, (0.0, 10.0, -6.0)), (1.0, (0.0, 0.0, 0.0))]
        return 0.56, {
            "spine_01": [(0.0, (12.0, 0.0, 28.0)), (0.45, (-24.0, 4.0, -30.0)), (1.0, (-4.0, 0.0, 4.0))],
            "spine_02": [(0.0, (4.0, 0.0, 8.0)), (0.45, (-8.0, 0.0, -10.0)), (1.0, (0.0, 0.0, 0.0))],
            "head": [(0.0, (-12.0, 0.0, -28.0)), (0.45, (24.0, 0.0, 30.0)), (1.0, (4.0, 0.0, -4.0))],
            "upperarm_r": [(0.0, (108.0, -16.0, 22.0)), (0.45, (64.0, 12.0, -22.0)), (1.0, (22.0, 14.0, -8.0))],
            "lowerarm_r": [(0.0, (48.0, 0.0, 0.0)), (0.45, (16.0, 0.0, 0.0)), (1.0, (42.0, 0.0, -10.0))],
            "weapon_r": [(0.0, (-96.0, 0.0, 0.0)), (0.45, (-138.0, 0.0, 0.0)), (1.0, (-82.0, 0.0, 0.0))],
            "upperarm_l": [(0.0, (64.0, -24.0, 0.0)), (0.45, (-14.0, -34.0, 16.0)), (1.0, (16.0, -16.0, 8.0))],
            "lowerarm_l": [(0.0, (48.0, 0.0, 6.0)), (0.45, (32.0, 0.0, 4.0)), (1.0, (28.0, 0.0, 6.0))],
            "thigh_l": [(0.0, (16.0 * wisp_scale, 0.0, 0.0)), (0.45, (34.0 * wisp_scale, 0.0, 0.0)), (1.0, (14.0 * wisp_scale, 0.0, 0.0))],
            "calf_l": [(0.0, (-26.0 * wisp_scale, 0.0, 0.0)), (0.45, (-46.0 * wisp_scale, 0.0, 0.0)), (1.0, (-22.0 * wisp_scale, 0.0, 0.0))],
            "thigh_r": [(0.0, (-12.0 * wisp_scale, 0.0, 0.0)), (0.45, (-22.0 * wisp_scale, 0.0, 0.0)), (1.0, (-8.0 * wisp_scale, 0.0, 0.0))],
            "calf_r": [(0.0, (-18.0 * wisp_scale, 0.0, 0.0)), (0.45, (-20.0 * wisp_scale, 0.0, 0.0)), (1.0, (-14.0 * wisp_scale, 0.0, 0.0))],
        }, pelvis_offset

    if cue == "EnemyHeavyAttack":
        pelvis_offset = [(0.0, (0.0, 0.0, 0.0)), (0.30, (0.0, 0.0, 12.0)), (0.48, (0.0, 0.0, -10.0)), (1.0, (0.0, 0.0, 0.0))]
        return 0.72, {
            "spine_01": [(0.0, (22.0, 0.0, 0.0)), (0.30, (32.0, 0.0, 0.0)), (0.48, (-36.0, 0.0, 0.0)), (1.0, (-4.0, 0.0, 4.0))],
            "upperarm_r": [(0.0, (118.0, 16.0, 0.0)), (0.30, (152.0, -12.0, 0.0)), (0.48, (66.0, 8.0, -12.0)), (1.0, (22.0, 14.0, -8.0))],
            "lowerarm_r": [(0.0, (40.0, 0.0, 0.0)), (0.30, (32.0, 0.0, 0.0)), (0.48, (14.0, 0.0, 0.0)), (1.0, (42.0, 0.0, -10.0))],
            "weapon_r": [(0.0, (-96.0, 0.0, 0.0)), (0.30, (-106.0, 0.0, 0.0)), (0.48, (-160.0, 0.0, 0.0)), (1.0, (-82.0, 0.0, 0.0))],
            "upperarm_l": [(0.0, (118.0, -16.0, 0.0)), (0.30, (152.0, 12.0, 0.0)), (0.48, (66.0, -8.0, 12.0)), (1.0, (16.0, -16.0, 8.0))],
            "lowerarm_l": [(0.0, (40.0, 0.0, 0.0)), (0.30, (32.0, 0.0, 0.0)), (0.48, (14.0, 0.0, 0.0)), (1.0, (28.0, 0.0, 6.0))],
            "thigh_l": [(0.0, (14.0 * wisp_scale, 0.0, 0.0)), (0.30, (28.0 * wisp_scale, 0.0, 0.0)), (0.48, (38.0 * wisp_scale, 0.0, 0.0)), (1.0, (14.0 * wisp_scale, 0.0, 0.0))],
            "calf_l": [(0.0, (-22.0 * wisp_scale, 0.0, 0.0)), (0.30, (-48.0 * wisp_scale, 0.0, 0.0)), (0.48, (-60.0 * wisp_scale, 0.0, 0.0)), (1.0, (-22.0 * wisp_scale, 0.0, 0.0))],
            "thigh_r": [(0.0, (-8.0 * wisp_scale, 0.0, 0.0)), (0.30, (20.0 * wisp_scale, 0.0, 0.0)), (0.48, (26.0 * wisp_scale, 0.0, 0.0)), (1.0, (-8.0 * wisp_scale, 0.0, 0.0))],
            "calf_r": [(0.0, (-14.0 * wisp_scale, 0.0, 0.0)), (0.30, (-38.0 * wisp_scale, 0.0, 0.0)), (0.48, (-46.0 * wisp_scale, 0.0, 0.0)), (1.0, (-14.0 * wisp_scale, 0.0, 0.0))],
        }, pelvis_offset

    if cue == "EnemyBuff":
        pelvis_offset = [(0.0, (0.0, 0.0, 0.0)), (0.45, (0.0, 0.0, 8.0)), (1.0, (0.0, 0.0, 0.0))]
        return 0.70, {
            "spine_01": [(0.0, (-12.0, 0.0, 0.0)), (0.45, (20.0, 0.0, 0.0)), (1.0, (-4.0, 0.0, 4.0))],
            "upperarm_r": [(0.0, (22.0, 14.0, 0.0)), (0.45, (132.0, -34.0, 20.0)), (1.0, (22.0, 14.0, -8.0))],
            "upperarm_l": [(0.0, (22.0, -14.0, 0.0)), (0.45, (132.0, 34.0, -20.0)), (1.0, (16.0, -16.0, 8.0))],
            "weapon_r": [(0.0, (-82.0, 0.0, 0.0)), (0.45, (-95.0, 0.0, 0.0)), (1.0, (-82.0, 0.0, 0.0))],
            "head": [(0.0, (-10.0, 0.0, 0.0)), (0.45, (24.0, 0.0, 0.0)), (1.0, (0.0, 0.0, 0.0))],
        }, pelvis_offset

    if cue == "HitLight":
        pelvis_offset = [(0.0, (0.0, 0.0, 0.0)), (0.30, (0.0, -6.0, -3.0)), (1.0, (0.0, 0.0, 0.0))]
        return 0.36, {
            "spine_01": [(0.0, (-4.0, 0.0, 4.0)), (0.30, (24.0, -8.0, -12.0)), (1.0, (-4.0, 0.0, 4.0))],
            "spine_02": [(0.0, (0.0, 0.0, 0.0)), (0.30, (10.0, -4.0, -6.0)), (1.0, (0.0, 0.0, 0.0))],
            "head": [(0.0, (0.0, 0.0, 0.0)), (0.30, (22.0, 0.0, -14.0)), (1.0, (0.0, 0.0, 0.0))],
            "upperarm_r": [(0.0, (22.0, 14.0, -8.0)), (0.30, (44.0, 28.0, 0.0)), (1.0, (22.0, 14.0, -8.0))],
            "lowerarm_r": [(0.0, (42.0, 0.0, -10.0)), (0.30, (54.0, 0.0, -6.0)), (1.0, (42.0, 0.0, -10.0))],
            "upperarm_l": [(0.0, (16.0, -16.0, 8.0)), (0.30, (42.0, -28.0, 0.0)), (1.0, (16.0, -16.0, 8.0))],
            "lowerarm_l": [(0.0, (28.0, 0.0, 6.0)), (0.30, (48.0, 0.0, 8.0)), (1.0, (28.0, 0.0, 6.0))],
            "weapon_r": [(0.0, (-82.0, 0.0, 0.0)), (0.30, (-70.0, 0.0, 0.0)), (1.0, (-82.0, 0.0, 0.0))],
            "thigh_l": [(0.0, (14.0 * wisp_scale, 0.0, 0.0)), (0.30, (22.0 * wisp_scale, 0.0, 0.0)), (1.0, (14.0 * wisp_scale, 0.0, 0.0))],
            "calf_l": [(0.0, (-22.0 * wisp_scale, 0.0, 0.0)), (0.30, (-34.0 * wisp_scale, 0.0, 0.0)), (1.0, (-22.0 * wisp_scale, 0.0, 0.0))],
            "thigh_r": [(0.0, (-8.0 * wisp_scale, 0.0, 0.0)), (0.30, (6.0 * wisp_scale, 0.0, 0.0)), (1.0, (-8.0 * wisp_scale, 0.0, 0.0))],
            "calf_r": [(0.0, (-14.0 * wisp_scale, 0.0, 0.0)), (0.30, (-28.0 * wisp_scale, 0.0, 0.0)), (1.0, (-14.0 * wisp_scale, 0.0, 0.0))],
        }, pelvis_offset

    if cue == "HitHeavy":
        pelvis_offset = [(0.0, (0.0, 0.0, 0.0)), (0.35, (0.0, -14.0, -6.0)), (1.0, (0.0, 0.0, 0.0))]
        return 0.48, {
            "spine_01": [(0.0, (-4.0, 0.0, 4.0)), (0.35, (38.0, -10.0, -18.0)), (1.0, (-4.0, 0.0, 4.0))],
            "spine_02": [(0.0, (0.0, 0.0, 0.0)), (0.35, (14.0, -6.0, -8.0)), (1.0, (0.0, 0.0, 0.0))],
            "head": [(0.0, (0.0, 0.0, 0.0)), (0.35, (32.0, 0.0, -16.0)), (1.0, (0.0, 0.0, 0.0))],
            "upperarm_r": [(0.0, (22.0, 14.0, -8.0)), (0.35, (64.0, 34.0, 0.0)), (1.0, (22.0, 14.0, -8.0))],
            "lowerarm_r": [(0.0, (42.0, 0.0, -10.0)), (0.35, (58.0, 0.0, -4.0)), (1.0, (42.0, 0.0, -10.0))],
            "upperarm_l": [(0.0, (16.0, -16.0, 8.0)), (0.35, (64.0, -34.0, 0.0)), (1.0, (16.0, -16.0, 8.0))],
            "lowerarm_l": [(0.0, (28.0, 0.0, 6.0)), (0.35, (52.0, 0.0, 8.0)), (1.0, (28.0, 0.0, 6.0))],
            "weapon_r": [(0.0, (-82.0, 0.0, 0.0)), (0.35, (-68.0, 0.0, 0.0)), (1.0, (-82.0, 0.0, 0.0))],
            "thigh_l": [(0.0, (10.0 * wisp_scale, 0.0, 0.0)), (0.35, (28.0 * wisp_scale, 0.0, 0.0)), (1.0, (10.0 * wisp_scale, 0.0, 0.0))],
            "calf_l": [(0.0, (-16.0 * wisp_scale, 0.0, 0.0)), (0.35, (-46.0 * wisp_scale, 0.0, 0.0)), (1.0, (-16.0 * wisp_scale, 0.0, 0.0))],
            "thigh_r": [(0.0, (-6.0 * wisp_scale, 0.0, 0.0)), (0.35, (24.0 * wisp_scale, 0.0, 0.0)), (1.0, (-6.0 * wisp_scale, 0.0, 0.0))],
            "calf_r": [(0.0, (-10.0 * wisp_scale, 0.0, 0.0)), (0.35, (-42.0 * wisp_scale, 0.0, 0.0)), (1.0, (-10.0 * wisp_scale, 0.0, 0.0))],
        }, pelvis_offset

    if cue == "DefendLoop":
        if is_dart:
            pelvis_offset = [(0.0, (0.0, 0.0, -12.0)), (0.5, (0.0, 0.0, -14.2)), (1.0, (0.0, 0.0, -12.0))]
            return 1.0, {
                "pelvis": [(0.0, (0.0, 0.0, -18.0)), (0.5, (0.0, 0.0, -18.0)), (1.0, (0.0, 0.0, -18.0))],
                "spine_01": [(0.0, (-14.0, 0.0, -6.0)), (0.5, (-16.0, 0.0, -8.0)), (1.0, (-14.0, 0.0, -6.0))],
                "head": [(0.0, (14.0, 0.0, 22.0)), (0.5, (16.0, 0.0, 24.0)), (1.0, (14.0, 0.0, 22.0))],
                "upperarm_r": [(0.0, (60.0, -12.0, -20.0)), (0.5, (62.0, -12.0, -22.0)), (1.0, (60.0, -12.0, -20.0))],
                "lowerarm_r": [(0.0, (68.0, 0.0, -22.0)), (0.5, (70.0, 0.0, -24.0)), (1.0, (68.0, 0.0, -22.0))],
                "weapon_r": [(0.0, (-72.0, 42.0, 20.0)), (0.5, (-70.0, 44.0, 20.0)), (1.0, (-72.0, 42.0, 20.0))],
                "upperarm_l": [(0.0, (56.0, 12.0, 20.0)), (0.5, (58.0, 12.0, 22.0)), (1.0, (56.0, 12.0, 20.0))],
                "lowerarm_l": [(0.0, (68.0, 0.0, 20.0)), (0.5, (70.0, 0.0, 22.0)), (1.0, (68.0, 0.0, 20.0))],
                "thigh_l": [(0.0, (36.0, -14.0, -12.0)), (0.5, (39.0, -14.0, -12.0)), (1.0, (36.0, -14.0, -12.0))],
                "calf_l": [(0.0, (-58.0, 0.0, 0.0)), (0.5, (-64.0, 0.0, 0.0)), (1.0, (-58.0, 0.0, 0.0))],
                "foot_l": [(0.0, (22.0, 8.0, 8.0)), (0.5, (25.0, 8.0, 8.0)), (1.0, (22.0, 8.0, 8.0))],
                "thigh_r": [(0.0, (18.0, 14.0, 12.0)), (0.5, (21.0, 14.0, 12.0)), (1.0, (18.0, 14.0, 12.0))],
                "calf_r": [(0.0, (-40.0, 0.0, 0.0)), (0.5, (-46.0, 0.0, 0.0)), (1.0, (-40.0, 0.0, 0.0))],
                "foot_r": [(0.0, (22.0, -8.0, -8.0)), (0.5, (25.0, -8.0, -8.0)), (1.0, (22.0, -8.0, -8.0))],
            }, pelvis_offset
        pelvis_offset = [(0.0, (0.0, 0.0, -8.0)), (0.5, (0.0, 0.0, -10.0)), (1.0, (0.0, 0.0, -8.0))]
        return 1.0, {
            "spine_01": [(0.0, (-14.0, 0.0, -14.0)), (0.5, (-16.0, 0.0, -16.0)), (1.0, (-14.0, 0.0, -14.0))],
            "head": [(0.0, (14.0, 0.0, 14.0)), (0.5, (16.0, 0.0, 16.0)), (1.0, (14.0, 0.0, 14.0))],
            "upperarm_r": [(0.0, (56.0, -10.0, -18.0)), (0.5, (58.0, -10.0, -20.0)), (1.0, (56.0, -10.0, -18.0))],
            "lowerarm_r": [(0.0, (66.0, 0.0, -16.0)), (0.5, (68.0, 0.0, -18.0)), (1.0, (66.0, 0.0, -16.0))],
            "weapon_r": [(0.0, (-74.0, 34.0, 16.0)), (0.5, (-72.0, 36.0, 16.0)), (1.0, (-74.0, 34.0, 16.0))],
            "upperarm_l": [(0.0, (52.0, 10.0, 18.0)), (0.5, (54.0, 10.0, 20.0)), (1.0, (52.0, 10.0, 18.0))],
            "lowerarm_l": [(0.0, (64.0, 0.0, 16.0)), (0.5, (66.0, 0.0, 18.0)), (1.0, (64.0, 0.0, 16.0))],
            "thigh_l": [(0.0, (34.0, 0.0, 0.0)), (0.5, (36.0, 0.0, 0.0)), (1.0, (34.0, 0.0, 0.0))],
            "calf_l": [(0.0, (-56.0, 0.0, 0.0)), (0.5, (-60.0, 0.0, 0.0)), (1.0, (-56.0, 0.0, 0.0))],
            "foot_l": [(0.0, (22.0, 0.0, 0.0)), (0.5, (24.0, 0.0, 0.0)), (1.0, (22.0, 0.0, 0.0))],
            "thigh_r": [(0.0, (24.0, 0.0, 0.0)), (0.5, (26.0, 0.0, 0.0)), (1.0, (24.0, 0.0, 0.0))],
            "calf_r": [(0.0, (-44.0, 0.0, 0.0)), (0.5, (-48.0, 0.0, 0.0)), (1.0, (-44.0, 0.0, 0.0))],
            "foot_r": [(0.0, (20.0, 0.0, 0.0)), (0.5, (22.0, 0.0, 0.0)), (1.0, (20.0, 0.0, 0.0))],
        }, pelvis_offset

    if cue == "AscendTransform":
        pelvis_offset = [(0.0, (0.0, 0.0, -10.0)), (0.35, (0.0, 0.0, -12.0)), (0.70, (0.0, 0.0, 20.0)), (1.0, (0.0, 0.0, 10.0))]
        return 0.90, {
            "spine_01": [(0.0, (-22.0, 0.0, 0.0)), (0.35, (-26.0, 0.0, 0.0)), (0.70, (24.0, 0.0, 0.0)), (1.0, (10.0, 0.0, 0.0))],
            "spine_02": [(0.0, (-8.0, 0.0, 0.0)), (0.35, (-10.0, 0.0, 0.0)), (0.70, (14.0, 0.0, 0.0)), (1.0, (6.0, 0.0, 0.0))],
            "upperarm_r": [(0.0, (48.0, 12.0, -18.0)), (0.35, (54.0, 14.0, -22.0)), (0.70, (128.0, -44.0, 18.0)), (1.0, (32.0, 34.0, -14.0))],
            "lowerarm_r": [(0.0, (54.0, 0.0, 0.0)), (0.35, (58.0, 0.0, 0.0)), (0.70, (18.0, 0.0, 0.0)), (1.0, (34.0, 0.0, -12.0))],
            "weapon_r": [(0.0, (-90.0, 0.0, 0.0)), (0.35, (-95.0, 0.0, 0.0)), (0.70, (-100.0, 0.0, 0.0)), (1.0, (-84.0, 0.0, 0.0))],
            "upperarm_l": [(0.0, (48.0, -12.0, 18.0)), (0.35, (54.0, -14.0, 22.0)), (0.70, (128.0, 44.0, -18.0)), (1.0, (24.0, -36.0, 12.0))],
            "lowerarm_l": [(0.0, (54.0, 0.0, 0.0)), (0.35, (58.0, 0.0, 0.0)), (0.70, (18.0, 0.0, 0.0)), (1.0, (28.0, 0.0, 10.0))],
            "head": [(0.0, (-20.0, 0.0, 0.0)), (0.70, (28.0, 0.0, 0.0)), (1.0, (8.0, 0.0, 0.0))],
            "thigh_l": [(0.0, (34.0, 0.0, 0.0)), (0.35, (38.0, 0.0, 0.0)), (0.70, (18.0, 0.0, 0.0)), (1.0, (16.0, 0.0, 0.0))],
            "calf_l": [(0.0, (-56.0, 0.0, 0.0)), (0.35, (-62.0, 0.0, 0.0)), (0.70, (-28.0, 0.0, 0.0)), (1.0, (-28.0, 0.0, 0.0))],
            "thigh_r": [(0.0, (30.0, 0.0, 0.0)), (0.35, (34.0, 0.0, 0.0)), (0.70, (-10.0, 0.0, 0.0)), (1.0, (-12.0, 0.0, 0.0))],
            "calf_r": [(0.0, (-50.0, 0.0, 0.0)), (0.35, (-56.0, 0.0, 0.0)), (0.70, (-18.0, 0.0, 0.0)), (1.0, (-20.0, 0.0, 0.0))],
        }, pelvis_offset

    if cue == "VictoryLoop":
        pelvis_offset = [(0.0, (0.0, 0.0, -2.0)), (0.5, (0.0, 0.0, 4.0)), (1.0, (0.0, 0.0, -2.0))]
        return 1.4, {
            "spine_01": [(0.0, (8.0, 0.0, 10.0)), (0.5, (12.0, 0.0, 6.0)), (1.0, (8.0, 0.0, 10.0))],
            "spine_02": [(0.0, (4.0, 0.0, 4.0)), (0.5, (6.0, 0.0, 2.0)), (1.0, (4.0, 0.0, 4.0))],
            "head": [(0.0, (-4.0, 0.0, -10.0)), (0.5, (-2.0, 0.0, -6.0)), (1.0, (-4.0, 0.0, -10.0))],
            "upperarm_r": [(0.0, (148.0, -16.0, 0.0)), (0.5, (158.0, -20.0, 0.0)), (1.0, (148.0, -16.0, 0.0))],
            "lowerarm_r": [(0.0, (18.0, 0.0, 0.0)), (0.5, (10.0, 0.0, 0.0)), (1.0, (18.0, 0.0, 0.0))],
            "weapon_r": [(0.0, (-135.0, 0.0, 0.0)), (0.5, (-142.0, 0.0, 0.0)), (1.0, (-135.0, 0.0, 0.0))],
            "upperarm_l": [(0.0, (18.0, -22.0, 8.0)), (0.5, (24.0, -26.0, 6.0)), (1.0, (18.0, -22.0, 8.0))],
            "lowerarm_l": [(0.0, (48.0, 0.0, 12.0)), (0.5, (52.0, 0.0, 10.0)), (1.0, (48.0, 0.0, 12.0))],
            "thigh_l": [(0.0, (16.0 * wisp_scale, 0.0, 0.0)), (0.5, (12.0 * wisp_scale, 0.0, 0.0)), (1.0, (16.0 * wisp_scale, 0.0, 0.0))],
            "calf_l": [(0.0, (-22.0 * wisp_scale, 0.0, 0.0)), (0.5, (-16.0 * wisp_scale, 0.0, 0.0)), (1.0, (-22.0 * wisp_scale, 0.0, 0.0))],
            "thigh_r": [(0.0, (-10.0 * wisp_scale, 0.0, 0.0)), (0.5, (-8.0 * wisp_scale, 0.0, 0.0)), (1.0, (-10.0 * wisp_scale, 0.0, 0.0))],
            "calf_r": [(0.0, (-12.0 * wisp_scale, 0.0, 0.0)), (0.5, (-10.0 * wisp_scale, 0.0, 0.0)), (1.0, (-12.0 * wisp_scale, 0.0, 0.0))],
        }, pelvis_offset

    # DefeatCollapse: drop pelvis smoothly onto the arena floor with all joints >= 0 cm
    drop_z = -(rest_pelvis_z_cm - 18.0)
    pelvis_offset = [(0.0, (0.0, 0.0, 0.0)), (0.35, (0.0, -10.0, drop_z * 0.25)), (1.0, (0.0, -34.0, drop_z))]
    return 0.72, {
        "pelvis": [(0.0, (0.0, 0.0, 0.0)), (0.35, (30.0, 0.0, 0.0)), (1.0, (80.0, 0.0, 0.0))],
        "spine_01": [(0.0, (0.0, 0.0, 0.0)), (1.0, (6.0, 0.0, -6.0))],
        "head": [(0.0, (0.0, 0.0, 0.0)), (1.0, (-12.0, 0.0, 12.0))],
        "upperarm_r": [(0.0, (22.0, 14.0, 0.0)), (1.0, (-26.0, 64.0, 0.0))],
        "lowerarm_r": [(0.0, (42.0, 0.0, 0.0)), (1.0, (14.0, 0.0, 0.0))],
        "weapon_r": [(0.0, (-82.0, 0.0, 0.0)), (0.35, (-45.0, 0.0, 0.0)), (1.0, (-10.0, 0.0, 0.0))],
        "upperarm_l": [(0.0, (16.0, -16.0, 0.0)), (1.0, (-20.0, -62.0, 0.0))],
        "lowerarm_l": [(0.0, (28.0, 0.0, 0.0)), (1.0, (14.0, 0.0, 0.0))],
        "thigh_l": [(0.0, (0.0, 0.0, 0.0)), (0.35, (34.0, -6.0, 0.0)), (1.0, (16.0, -10.0, 0.0))],
        "calf_l": [(0.0, (0.0, 0.0, 0.0)), (0.35, (-60.0, 0.0, 0.0)), (1.0, (-18.0, 0.0, 0.0))],
        "thigh_r": [(0.0, (0.0, 0.0, 0.0)), (0.35, (32.0, 6.0, 0.0)), (1.0, (14.0, 10.0, 0.0))],
        "calf_r": [(0.0, (0.0, 0.0, 0.0)), (0.35, (-56.0, 0.0, 0.0)), (1.0, (-16.0, 0.0, 0.0))],
    }, pelvis_offset


class GlbWriter:
    def __init__(self) -> None:
        self.bin_data = bytearray()
        self.buffer_views: list[dict] = []
        self.accessors: list[dict] = []

    def _align4(self) -> None:
        pad = (-len(self.bin_data)) % 4
        if pad:
            self.bin_data.extend(b"\x00" * pad)

    def add_accessor(
        self,
        raw_bytes: bytes,
        component_type: int,
        count: int,
        acc_type: str,
        target: int | None = None,
        min_vals: list[float] | None = None,
        max_vals: list[float] | None = None,
    ) -> int:
        self._align4()
        offset = len(self.bin_data)
        self.bin_data.extend(raw_bytes)
        bv: dict = {"buffer": 0, "byteOffset": offset, "byteLength": len(raw_bytes)}
        if target is not None:
            bv["target"] = target
        bv_idx = len(self.buffer_views)
        self.buffer_views.append(bv)

        acc: dict = {
            "bufferView": bv_idx,
            "componentType": component_type,
            "count": count,
            "type": acc_type,
        }
        if min_vals is not None:
            acc["min"] = min_vals
        if max_vals is not None:
            acc["max"] = max_vals
        acc_idx = len(self.accessors)
        self.accessors.append(acc)
        return acc_idx

    def write_glb(self, out_path: str, gltf_doc: dict) -> None:
        self._align4()
        gltf_doc["buffers"] = [{"byteLength": len(self.bin_data)}]
        gltf_doc["bufferViews"] = self.buffer_views
        gltf_doc["accessors"] = self.accessors

        json_bytes = json.dumps(gltf_doc, separators=(",", ":")).encode("utf-8")
        json_pad = (-len(json_bytes)) % 4
        json_bytes += b" " * json_pad

        total_len = 12 + 8 + len(json_bytes) + 8 + len(self.bin_data)
        header = struct.pack("<III", 0x46546C67, 2, total_len)
        json_chunk = struct.pack("<II", len(json_bytes), 0x4E4F534A) + json_bytes
        bin_chunk = struct.pack("<II", len(self.bin_data), 0x004E4942) + bytes(self.bin_data)

        os.makedirs(os.path.dirname(os.path.abspath(out_path)), exist_ok=True)
        with open(out_path, "wb") as f:
            f.write(header)
            f.write(json_chunk)
            f.write(bin_chunk)


def _pack_mesh_primitive(writer: GlbWriter, mb: MeshBuilder, material_index: int = 0) -> dict:
    pos_bytes = b"".join(struct.pack("<3f", *p) for p in mb.positions)
    min_p = [min(p[i] for p in mb.positions) for i in range(3)]
    max_p = [max(p[i] for p in mb.positions) for i in range(3)]
    pos_acc = writer.add_accessor(pos_bytes, 5126, len(mb.positions), "VEC3", target=34962, min_vals=min_p, max_vals=max_p)

    nrm_bytes = b"".join(struct.pack("<3f", *n) for n in mb.normals)
    nrm_acc = writer.add_accessor(nrm_bytes, 5126, len(mb.normals), "VEC3", target=34962)

    uv_bytes = b"".join(struct.pack("<2f", *u) for u in mb.uvs)
    uv_acc = writer.add_accessor(uv_bytes, 5126, len(mb.uvs), "VEC2", target=34962)

    if len(mb.positions) > 65535:
        idx_bytes = struct.pack(f"<{len(mb.indices)}I", *mb.indices)
        idx_acc = writer.add_accessor(idx_bytes, 5125, len(mb.indices), "SCALAR", target=34963)
    else:
        idx_bytes = struct.pack(f"<{len(mb.indices)}H", *mb.indices)
        idx_acc = writer.add_accessor(idx_bytes, 5123, len(mb.indices), "SCALAR", target=34963)

    attrs: dict[str, int] = {"POSITION": pos_acc, "NORMAL": nrm_acc, "TEXCOORD_0": uv_acc}
    if mb.skinned:
        j_bytes = b"".join(struct.pack("<4B", *j) for j in mb.joints)
        w_bytes = b"".join(struct.pack("<4f", *w) for w in mb.weights)
        attrs["JOINTS_0"] = writer.add_accessor(j_bytes, 5121, len(mb.joints), "VEC4", target=34962)
        attrs["WEIGHTS_0"] = writer.add_accessor(w_bytes, 5126, len(mb.weights), "VEC4", target=34962)

    return {"attributes": attrs, "indices": idx_acc, "material": material_index}


def export_character_glb(
    out_path: str,
    archetype: str,
    mesh_name: str,
    bones_ue: dict[str, tuple[float, float, float]],
    mesh_builder: MeshBuilder | MultiSlotMeshBuilder,
    cues: list[str],
) -> None:
    writer = GlbWriter()
    if isinstance(mesh_builder, MultiSlotMeshBuilder):
        primitives = [
            _pack_mesh_primitive(writer, mesh_builder.slot(slot_name), material_index=idx)
            for idx, slot_name in enumerate(mesh_builder.slot_names)
        ]
        materials = mesh_builder.materials
    else:
        primitives = [_pack_mesh_primitive(writer, mesh_builder, material_index=0)]
        materials = [
            {
                "name": "M_Greybox",
                "pbrMetallicRoughness": {"baseColorFactor": [0.7, 0.7, 0.72, 1.0], "metallicFactor": 0.15, "roughnessFactor": 0.6},
            }
        ]

    # Nodes 0..20 = joints; Node 21 = skinned mesh node
    world_gltf: dict[str, tuple[float, float, float]] = {
        name: ue_cm_to_gltf_m(bones_ue[name]) for name, _ in BONE_HIERARCHY
    }
    children_map: dict[int, list[int]] = {}
    nodes: list[dict] = []
    for idx, (name, parent_name) in enumerate(BONE_HIERARCHY):
        wx, wy, wz = world_gltf[name]
        if parent_name is None:
            lx, ly, lz = wx, wy, wz
        else:
            px, py, pz = world_gltf[parent_name]
            lx, ly, lz = wx - px, wy - py, wz - pz
            children_map.setdefault(BONE_INDEX[parent_name], []).append(idx)
        nodes.append({"name": name, "translation": [lx, ly, lz], "rotation": [0.0, 0.0, 0.0, 1.0]})
    for parent_idx, kids in children_map.items():
        nodes[parent_idx]["children"] = kids

    mesh_node_idx = len(nodes)
    nodes.append({"name": mesh_name, "mesh": 0, "skin": 0})

    # Column-major inverse bind matrices (pure negative world translation since rest rotations are identity)
    ibm_bytes = bytearray()
    for name, _ in BONE_HIERARCHY:
        wx, wy, wz = world_gltf[name]
        ibm_bytes.extend(
            struct.pack(
                "<16f",
                1.0, 0.0, 0.0, 0.0,
                0.0, 1.0, 0.0, 0.0,
                0.0, 0.0, 1.0, 0.0,
                -wx, -wy, -wz, 1.0,
            )
        )
    ibm_acc = writer.add_accessor(bytes(ibm_bytes), 5126, len(BONE_HIERARCHY), "MAT4")

    # Sample animations at 30 fps
    animations: list[dict] = []
    pelvis_rest_ue = bones_ue["pelvis"]
    for cue in cues:
        duration, rot_tracks, pelvis_offset_keys = build_clip_tracks(cue, archetype, pelvis_rest_ue[2])
        num_frames = max(2, int(round(duration * 30.0)) + 1)
        times = [duration * (f / (num_frames - 1)) for f in range(num_frames)]
        time_bytes = b"".join(struct.pack("<f", t) for t in times)
        time_acc = writer.add_accessor(time_bytes, 5126, num_frames, "SCALAR", min_vals=[times[0]], max_vals=[times[-1]])

        samplers: list[dict] = []
        channels: list[dict] = []
        for bone_name, key_list in rot_tracks.items():
            node_idx = BONE_INDEX[bone_name]
            q_bytes = bytearray()
            prev_q: tuple[float, float, float, float] | None = None
            for f in range(num_frames):
                u = f / (num_frames - 1)
                rx, ry, rz = _pose_value(key_list, u)
                q = euler_deg_ue_to_gltf_quat(rx, ry, rz)
                if prev_q is not None and (q[0] * prev_q[0] + q[1] * prev_q[1] + q[2] * prev_q[2] + q[3] * prev_q[3]) < 0.0:
                    q = (-q[0], -q[1], -q[2], -q[3])
                prev_q = q
                q_bytes.extend(struct.pack("<4f", *q))
            out_acc = writer.add_accessor(bytes(q_bytes), 5126, num_frames, "VEC4")
            sampler_idx = len(samplers)
            samplers.append({"input": time_acc, "interpolation": "LINEAR", "output": out_acc})
            channels.append({"sampler": sampler_idx, "target": {"node": node_idx, "path": "rotation"}})

        if pelvis_offset_keys is not None:
            pelvis_idx = BONE_INDEX["pelvis"]
            t_bytes = bytearray()
            for f in range(num_frames):
                u = f / (num_frames - 1)
                ox, oy, oz = _pose_value(pelvis_offset_keys, u)
                p_ue = (pelvis_rest_ue[0] + ox, pelvis_rest_ue[1] + oy, pelvis_rest_ue[2] + oz)
                t_bytes.extend(struct.pack("<3f", *ue_cm_to_gltf_m(p_ue)))
            out_acc = writer.add_accessor(bytes(t_bytes), 5126, num_frames, "VEC3")
            sampler_idx = len(samplers)
            samplers.append({"input": time_acc, "interpolation": "LINEAR", "output": out_acc})
            channels.append({"sampler": sampler_idx, "target": {"node": pelvis_idx, "path": "translation"}})

        animations.append({"name": f"Anim_{cue}", "samplers": samplers, "channels": channels})

    gltf_doc = {
        "asset": {"version": "2.0", "generator": "Ascendant synth_battle_skeletal"},
        "scene": 0,
        "scenes": [{"name": mesh_name, "nodes": [0, mesh_node_idx]}],
        "nodes": nodes,
        "materials": materials,
        "meshes": [{"name": mesh_name, "primitives": primitives}],
        "skins": [{"name": f"{mesh_name}_Skin", "inverseBindMatrices": ibm_acc, "skeleton": 0, "joints": list(range(len(BONE_HIERARCHY)))}],
        "animations": animations,
    }
    writer.write_glb(out_path, gltf_doc)


def export_static_mesh_glb(out_path: str, mesh_name: str, mesh_builder: MeshBuilder) -> None:
    writer = GlbWriter()
    primitive = _pack_mesh_primitive(writer, mesh_builder)
    gltf_doc = {
        "asset": {"version": "2.0", "generator": "Ascendant synth_battle_skeletal"},
        "scene": 0,
        "scenes": [{"name": mesh_name, "nodes": [0]}],
        "nodes": [{"name": mesh_name, "mesh": 0}],
        "materials": [{"name": "M_Greybox", "pbrMetallicRoughness": {"baseColorFactor": [0.78, 0.80, 0.85, 1.0], "metallicFactor": 0.55, "roughnessFactor": 0.35}}],
        "meshes": [{"name": mesh_name, "primitives": [primitive]}],
    }
    writer.write_glb(out_path, gltf_doc)


def generate_all(output_dir: str) -> dict[str, str]:
    abs_output_dir = os.path.abspath(output_dir)
    os.makedirs(abs_output_dir, exist_ok=True)
    outputs: dict[str, str] = {}

    specs: list[
        tuple[
            str,
            str,
            Callable[[], dict[str, tuple[float, float, float]]],
            Callable[[dict[str, tuple[float, float, float]]], MeshBuilder | MultiSlotMeshBuilder],
            list[str],
        ]
    ] = [
        ("Humanoid", "SKM_Humanoid", build_humanoid_skeleton_ue, build_humanoid_mesh, HUMANOID_CUES),
        ("Dart", "SKM_Dart", build_humanoid_skeleton_ue, build_dart_mesh, DART_BATTLE_CUES),
        ("Brute", "SKM_Brute", build_brute_skeleton_ue, build_brute_mesh, BRUTE_CUES),
        ("Wisp", "SKM_Wisp", build_wisp_skeleton_ue, build_wisp_mesh, WISP_CUES),
    ]
    for key, mesh_name, skel_fn, mesh_fn, cues in specs:
        out_path = os.path.join(abs_output_dir, f"{key}.glb")
        bones = skel_fn()
        export_character_glb(out_path, key, mesh_name, bones, mesh_fn(bones), cues)
        outputs[key] = out_path

    weapon_specs: list[tuple[str, Callable[[], MeshBuilder]]] = [
        ("SM_Weapon_Broadblade", build_weapon_broadblade),
        ("SM_Weapon_RapierLance", build_weapon_rapier_lance),
        ("SM_Weapon_Warhammer", build_weapon_warhammer),
    ]
    for weapon_name, builder_fn in weapon_specs:
        out_path = os.path.join(abs_output_dir, f"{weapon_name}.glb")
        export_static_mesh_glb(out_path, weapon_name, builder_fn())
        outputs[weapon_name] = out_path

    return outputs
