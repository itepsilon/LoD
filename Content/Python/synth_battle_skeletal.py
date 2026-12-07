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
}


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


def build_weapon_broadblade() -> MeshBuilder:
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
    pelvis_offset: list[tuple[float, tuple[float, float, float]]] | None = None

    if cue == "Idle":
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
        pelvis_offset = [(0.0, (0.0, 0.0, -4.0)), (0.25, (0.0, 0.0, 2.0)), (0.5, (0.0, 0.0, -4.0)), (0.75, (0.0, 0.0, 2.0)), (1.0, (0.0, 0.0, -4.0))]
        return 0.50, {
            "spine_01": [(0.0, (-22.0, 0.0, -8.0)), (0.5, (-22.0, 0.0, 8.0)), (1.0, (-22.0, 0.0, -8.0))],
            "upperarm_r": [(0.0, (-26.0, 12.0, 0.0)), (0.5, (44.0, 10.0, 0.0)), (1.0, (-26.0, 12.0, 0.0))],
            "lowerarm_r": [(0.0, (48.0, 0.0, 0.0)), (0.5, (56.0, 0.0, 0.0)), (1.0, (48.0, 0.0, 0.0))],
            "weapon_r": [(0.0, (-80.0, 0.0, 0.0)), (0.5, (-100.0, 0.0, 0.0)), (1.0, (-80.0, 0.0, 0.0))],
            "upperarm_l": [(0.0, (44.0, -10.0, 0.0)), (0.5, (-26.0, -12.0, 0.0)), (1.0, (44.0, -10.0, 0.0))],
            "lowerarm_l": [(0.0, (56.0, 0.0, 0.0)), (0.5, (48.0, 0.0, 0.0)), (1.0, (56.0, 0.0, 0.0))],
            "thigh_l": [(0.0, (-34.0 * wisp_scale, 0.0, 0.0)), (0.5, (42.0 * wisp_scale, 0.0, 0.0)), (1.0, (-34.0 * wisp_scale, 0.0, 0.0))],
            "calf_l": [(0.0, (-32.0 * wisp_scale, 0.0, 0.0)), (0.5, (-60.0 * wisp_scale, 0.0, 0.0)), (1.0, (-32.0 * wisp_scale, 0.0, 0.0))],
            "thigh_r": [(0.0, (42.0 * wisp_scale, 0.0, 0.0)), (0.5, (-34.0 * wisp_scale, 0.0, 0.0)), (1.0, (42.0 * wisp_scale, 0.0, 0.0))],
            "calf_r": [(0.0, (-60.0 * wisp_scale, 0.0, 0.0)), (0.5, (-32.0 * wisp_scale, 0.0, 0.0)), (1.0, (-60.0 * wisp_scale, 0.0, 0.0))],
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
        # Diagonal right-high to left-low strike peaking at ImpactNormalizedTime = 0.45
        return 0.60, {
            "spine_01": [(0.0, (-4.0, 0.0, 34.0)), (0.28, (8.0, 0.0, 44.0)), (0.45, (-20.0, 0.0, -28.0)), (0.75, (-16.0, 0.0, -36.0)), (1.0, (-4.0, 0.0, 4.0))],
            "upperarm_r": [(0.0, (70.0, 24.0, 10.0)), (0.28, (128.0, -22.0, 24.0)), (0.45, (62.0, 16.0, -24.0)), (0.75, (48.0, 22.0, -34.0)), (1.0, (22.0, 14.0, -8.0))],
            "lowerarm_r": [(0.0, (44.0, 0.0, 0.0)), (0.28, (46.0, 0.0, 0.0)), (0.45, (18.0, 0.0, 0.0)), (0.75, (22.0, 0.0, 0.0)), (1.0, (42.0, 0.0, -10.0))],
            "weapon_r": [(0.0, (-92.0, 0.0, 0.0)), (0.28, (-108.0, 0.0, 0.0)), (0.45, (-148.0, 0.0, 0.0)), (0.75, (-154.0, 0.0, 0.0)), (1.0, (-82.0, 0.0, 0.0))],
            "upperarm_l": [(0.0, (16.0, -22.0, 0.0)), (0.45, (-18.0, -30.0, 18.0)), (1.0, (16.0, -16.0, 8.0))],
        }, None

    if cue == "SlashB":
        # Backhand rising cross-slash peaking at 0.45
        return 0.60, {
            "spine_01": [(0.0, (-10.0, 0.0, -30.0)), (0.28, (-16.0, 0.0, -44.0)), (0.45, (-12.0, 0.0, 22.0)), (0.75, (-6.0, 0.0, 32.0)), (1.0, (-4.0, 0.0, 4.0))],
            "upperarm_r": [(0.0, (32.0, -18.0, -30.0)), (0.28, (42.0, -24.0, -44.0)), (0.45, (76.0, 18.0, 18.0)), (0.75, (84.0, 24.0, 28.0)), (1.0, (22.0, 14.0, -8.0))],
            "lowerarm_r": [(0.0, (48.0, 0.0, 0.0)), (0.28, (54.0, 0.0, 0.0)), (0.45, (16.0, 0.0, 0.0)), (0.75, (22.0, 0.0, 0.0)), (1.0, (42.0, 0.0, -10.0))],
            "weapon_r": [(0.0, (-96.0, 0.0, 0.0)), (0.28, (-104.0, 0.0, 0.0)), (0.45, (-152.0, 20.0, 0.0)), (0.75, (-158.0, 24.0, 0.0)), (1.0, (-82.0, 0.0, 0.0))],
        }, None

    if cue == "StrikeFinisher":
        # High overhead leaping cleave peaking at ImpactNormalizedTime = 0.48
        pelvis_offset = [(0.0, (0.0, 0.0, 0.0)), (0.28, (0.0, 0.0, 20.0)), (0.48, (0.0, 0.0, -8.0)), (0.78, (0.0, 0.0, -4.0)), (1.0, (0.0, 0.0, 0.0))]
        return 0.72, {
            "spine_01": [(0.0, (12.0, 0.0, 14.0)), (0.28, (24.0, 0.0, 18.0)), (0.48, (-30.0, 0.0, -20.0)), (0.78, (-24.0, 0.0, -24.0)), (1.0, (-4.0, 0.0, 4.0))],
            "upperarm_r": [(0.0, (96.0, 14.0, 0.0)), (0.28, (144.0, -14.0, 10.0)), (0.48, (66.0, 8.0, -14.0)), (0.78, (52.0, 12.0, -18.0)), (1.0, (22.0, 14.0, -8.0))],
            "lowerarm_r": [(0.0, (42.0, 0.0, 0.0)), (0.28, (36.0, 0.0, 0.0)), (0.48, (14.0, 0.0, 0.0)), (1.0, (42.0, 0.0, -10.0))],
            "weapon_r": [(0.0, (-95.0, 0.0, 0.0)), (0.28, (-108.0, 0.0, 0.0)), (0.48, (-158.0, 0.0, 0.0)), (0.78, (-164.0, 0.0, 0.0)), (1.0, (-82.0, 0.0, 0.0))],
            "upperarm_l": [(0.0, (86.0, -16.0, 0.0)), (0.28, (128.0, 14.0, -8.0)), (0.48, (16.0, -24.0, 12.0)), (1.0, (16.0, -16.0, 8.0))],
            "thigh_l": [(0.0, (14.0 * wisp_scale, 0.0, 0.0)), (0.28, (34.0 * wisp_scale, 0.0, 0.0)), (0.48, (36.0 * wisp_scale, 0.0, 0.0)), (1.0, (14.0 * wisp_scale, 0.0, 0.0))],
            "calf_l": [(0.0, (-22.0 * wisp_scale, 0.0, 0.0)), (0.28, (-56.0 * wisp_scale, 0.0, 0.0)), (0.48, (-58.0 * wisp_scale, 0.0, 0.0)), (1.0, (-22.0 * wisp_scale, 0.0, 0.0))],
            "thigh_r": [(0.0, (-8.0 * wisp_scale, 0.0, 0.0)), (0.28, (18.0 * wisp_scale, 0.0, 0.0)), (0.48, (-14.0 * wisp_scale, 0.0, 0.0)), (1.0, (-8.0 * wisp_scale, 0.0, 0.0))],
            "calf_r": [(0.0, (-14.0 * wisp_scale, 0.0, 0.0)), (0.28, (-36.0 * wisp_scale, 0.0, 0.0)), (0.48, (-24.0 * wisp_scale, 0.0, 0.0)), (1.0, (-14.0 * wisp_scale, 0.0, 0.0))],
        }, pelvis_offset

    if cue == "DialSlash":
        return 0.44, {
            "spine_01": [(0.0, (-6.0, 0.0, 32.0)), (0.45, (-22.0, 0.0, -34.0)), (1.0, (-4.0, 0.0, 4.0))],
            "upperarm_r": [(0.0, (96.0, -18.0, 28.0)), (0.45, (68.0, 14.0, -22.0)), (1.0, (26.0, 18.0, -10.0))],
            "lowerarm_r": [(0.0, (44.0, 0.0, 0.0)), (0.45, (14.0, 0.0, 0.0)), (1.0, (34.0, 0.0, -10.0))],
            "weapon_r": [(0.0, (-104.0, 0.0, 0.0)), (0.45, (-152.0, 0.0, 0.0)), (1.0, (-84.0, 0.0, 0.0))],
        }, None

    if cue == "WhiffRecoil":
        return 0.42, {
            "spine_01": [(0.0, (-16.0, 0.0, -24.0)), (0.35, (22.0, -10.0, 18.0)), (1.0, (-4.0, 0.0, 4.0))],
            "upperarm_r": [(0.0, (48.0, 20.0, -20.0)), (0.35, (84.0, -16.0, 34.0)), (1.0, (22.0, 14.0, -8.0))],
            "lowerarm_r": [(0.0, (20.0, 0.0, 0.0)), (0.35, (38.0, 0.0, 0.0)), (1.0, (42.0, 0.0, -10.0))],
            "weapon_r": [(0.0, (-148.0, 0.0, 0.0)), (0.35, (-84.0, 0.0, 0.0)), (1.0, (-82.0, 0.0, 0.0))],
            "upperarm_l": [(0.0, (14.0, -20.0, 0.0)), (0.35, (54.0, -34.0, -16.0)), (1.0, (16.0, -16.0, 8.0))],
        }, None

    if cue in ("EnemyAttack", "CounterAttack"):
        return 0.56, {
            "spine_01": [(0.0, (12.0, 0.0, 30.0)), (0.45, (-26.0, 0.0, -32.0)), (1.0, (-4.0, 0.0, 4.0))],
            "upperarm_r": [(0.0, (108.0, -16.0, 22.0)), (0.45, (64.0, 12.0, -22.0)), (1.0, (22.0, 14.0, -8.0))],
            "lowerarm_r": [(0.0, (48.0, 0.0, 0.0)), (0.45, (16.0, 0.0, 0.0)), (1.0, (42.0, 0.0, -10.0))],
            "weapon_r": [(0.0, (-104.0, 0.0, 0.0)), (0.45, (-152.0, 0.0, 0.0)), (1.0, (-82.0, 0.0, 0.0))],
            "upperarm_l": [(0.0, (64.0, -24.0, 0.0)), (0.45, (18.0, -36.0, 12.0)), (1.0, (16.0, -16.0, 8.0))],
        }, None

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
        return 0.36, {
            "spine_01": [(0.0, (0.0, 0.0, 0.0)), (0.30, (24.0, -8.0, -12.0)), (1.0, (-4.0, 0.0, 4.0))],
            "head": [(0.0, (0.0, 0.0, 0.0)), (0.30, (22.0, 0.0, -14.0)), (1.0, (0.0, 0.0, 0.0))],
            "upperarm_r": [(0.0, (22.0, 14.0, 0.0)), (0.30, (44.0, 28.0, 0.0)), (1.0, (22.0, 14.0, -8.0))],
            "upperarm_l": [(0.0, (16.0, -16.0, 0.0)), (0.30, (40.0, -28.0, 0.0)), (1.0, (16.0, -16.0, 8.0))],
            "weapon_r": [(0.0, (-82.0, 0.0, 0.0)), (0.30, (-70.0, 0.0, 0.0)), (1.0, (-82.0, 0.0, 0.0))],
        }, None

    if cue == "HitHeavy":
        pelvis_offset = [(0.0, (0.0, 0.0, 0.0)), (0.35, (0.0, -14.0, -6.0)), (1.0, (0.0, 0.0, 0.0))]
        return 0.48, {
            "spine_01": [(0.0, (0.0, 0.0, 0.0)), (0.35, (42.0, -12.0, -20.0)), (1.0, (-4.0, 0.0, 4.0))],
            "head": [(0.0, (0.0, 0.0, 0.0)), (0.35, (36.0, 0.0, -18.0)), (1.0, (0.0, 0.0, 0.0))],
            "upperarm_r": [(0.0, (22.0, 14.0, 0.0)), (0.35, (68.0, 34.0, 0.0)), (1.0, (22.0, 14.0, -8.0))],
            "upperarm_l": [(0.0, (16.0, -16.0, 0.0)), (0.35, (68.0, -34.0, 0.0)), (1.0, (16.0, -16.0, 8.0))],
            "weapon_r": [(0.0, (-82.0, 0.0, 0.0)), (0.35, (-68.0, 0.0, 0.0)), (1.0, (-82.0, 0.0, 0.0))],
            "thigh_l": [(0.0, (10.0 * wisp_scale, 0.0, 0.0)), (0.35, (28.0 * wisp_scale, 0.0, 0.0)), (1.0, (10.0 * wisp_scale, 0.0, 0.0))],
            "calf_l": [(0.0, (-16.0 * wisp_scale, 0.0, 0.0)), (0.35, (-46.0 * wisp_scale, 0.0, 0.0)), (1.0, (-16.0 * wisp_scale, 0.0, 0.0))],
            "thigh_r": [(0.0, (-6.0 * wisp_scale, 0.0, 0.0)), (0.35, (24.0 * wisp_scale, 0.0, 0.0)), (1.0, (-6.0 * wisp_scale, 0.0, 0.0))],
            "calf_r": [(0.0, (-10.0 * wisp_scale, 0.0, 0.0)), (0.35, (-42.0 * wisp_scale, 0.0, 0.0)), (1.0, (-10.0 * wisp_scale, 0.0, 0.0))],
        }, pelvis_offset

    if cue == "DefendLoop":
        pelvis_offset = [(0.0, (0.0, 0.0, -8.0)), (0.5, (0.0, 0.0, -10.0)), (1.0, (0.0, 0.0, -8.0))]
        return 1.0, {
            "spine_01": [(0.0, (-14.0, 0.0, -14.0)), (0.5, (-16.0, 0.0, -16.0)), (1.0, (-14.0, 0.0, -14.0))],
            "upperarm_r": [(0.0, (56.0, -10.0, -18.0)), (0.5, (58.0, -10.0, -20.0)), (1.0, (56.0, -10.0, -18.0))],
            "lowerarm_r": [(0.0, (66.0, 0.0, -16.0)), (0.5, (68.0, 0.0, -18.0)), (1.0, (66.0, 0.0, -16.0))],
            "weapon_r": [(0.0, (-115.0, 32.0, 0.0)), (0.5, (-115.0, 32.0, 0.0)), (1.0, (-115.0, 32.0, 0.0))],
            "upperarm_l": [(0.0, (52.0, 10.0, 18.0)), (0.5, (54.0, 10.0, 20.0)), (1.0, (52.0, 10.0, 18.0))],
            "lowerarm_l": [(0.0, (64.0, 0.0, 16.0)), (0.5, (66.0, 0.0, 18.0)), (1.0, (64.0, 0.0, 16.0))],
            "thigh_l": [(0.0, (34.0, 0.0, 0.0)), (0.5, (36.0, 0.0, 0.0)), (1.0, (34.0, 0.0, 0.0))],
            "calf_l": [(0.0, (-56.0, 0.0, 0.0)), (0.5, (-60.0, 0.0, 0.0)), (1.0, (-56.0, 0.0, 0.0))],
            "thigh_r": [(0.0, (24.0, 0.0, 0.0)), (0.5, (26.0, 0.0, 0.0)), (1.0, (24.0, 0.0, 0.0))],
            "calf_r": [(0.0, (-44.0, 0.0, 0.0)), (0.5, (-48.0, 0.0, 0.0)), (1.0, (-44.0, 0.0, 0.0))],
        }, pelvis_offset

    if cue == "AscendTransform":
        pelvis_offset = [(0.0, (0.0, 0.0, -10.0)), (0.35, (0.0, 0.0, -12.0)), (0.70, (0.0, 0.0, 20.0)), (1.0, (0.0, 0.0, 10.0))]
        return 0.90, {
            "spine_01": [(0.0, (-22.0, 0.0, 0.0)), (0.35, (-26.0, 0.0, 0.0)), (0.70, (24.0, 0.0, 0.0)), (1.0, (10.0, 0.0, 0.0))],
            "upperarm_r": [(0.0, (48.0, 12.0, -18.0)), (0.35, (54.0, 14.0, -22.0)), (0.70, (128.0, -44.0, 18.0)), (1.0, (32.0, 34.0, -14.0))],
            "lowerarm_r": [(0.0, (54.0, 0.0, 0.0)), (0.35, (58.0, 0.0, 0.0)), (0.70, (18.0, 0.0, 0.0)), (1.0, (34.0, 0.0, -12.0))],
            "weapon_r": [(0.0, (-90.0, 0.0, 0.0)), (0.35, (-95.0, 0.0, 0.0)), (0.70, (-100.0, 0.0, 0.0)), (1.0, (-84.0, 0.0, 0.0))],
            "upperarm_l": [(0.0, (48.0, -12.0, 18.0)), (0.35, (54.0, -14.0, 22.0)), (0.70, (128.0, 44.0, -18.0)), (1.0, (24.0, -36.0, 12.0))],
            "head": [(0.0, (-20.0, 0.0, 0.0)), (0.70, (28.0, 0.0, 0.0)), (1.0, (8.0, 0.0, 0.0))],
            "thigh_l": [(0.0, (34.0, 0.0, 0.0)), (0.35, (38.0, 0.0, 0.0)), (0.70, (18.0, 0.0, 0.0)), (1.0, (16.0, 0.0, 0.0))],
            "calf_l": [(0.0, (-56.0, 0.0, 0.0)), (0.35, (-62.0, 0.0, 0.0)), (0.70, (-28.0, 0.0, 0.0)), (1.0, (-28.0, 0.0, 0.0))],
            "thigh_r": [(0.0, (30.0, 0.0, 0.0)), (0.35, (34.0, 0.0, 0.0)), (0.70, (-10.0, 0.0, 0.0)), (1.0, (-12.0, 0.0, 0.0))],
            "calf_r": [(0.0, (-50.0, 0.0, 0.0)), (0.35, (-56.0, 0.0, 0.0)), (0.70, (-18.0, 0.0, 0.0)), (1.0, (-20.0, 0.0, 0.0))],
        }, pelvis_offset

    if cue == "VictoryLoop":
        pelvis_offset = [(0.0, (0.0, 0.0, 0.0)), (0.5, (0.0, 0.0, 6.0)), (1.0, (0.0, 0.0, 0.0))]
        return 1.2, {
            "spine_01": [(0.0, (8.0, 0.0, 8.0)), (0.5, (12.0, 0.0, 4.0)), (1.0, (8.0, 0.0, 8.0))],
            "upperarm_r": [(0.0, (148.0, -16.0, 0.0)), (0.5, (158.0, -20.0, 0.0)), (1.0, (148.0, -16.0, 0.0))],
            "lowerarm_r": [(0.0, (18.0, 0.0, 0.0)), (0.5, (10.0, 0.0, 0.0)), (1.0, (18.0, 0.0, 0.0))],
            "weapon_r": [(0.0, (-135.0, 0.0, 0.0)), (0.5, (-142.0, 0.0, 0.0)), (1.0, (-135.0, 0.0, 0.0))],
            "upperarm_l": [(0.0, (22.0, -24.0, 0.0)), (0.5, (28.0, -28.0, 0.0)), (1.0, (22.0, -24.0, 0.0))],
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


def _pack_mesh_primitive(writer: GlbWriter, mb: MeshBuilder) -> dict:
    pos_bytes = b"".join(struct.pack("<3f", *p) for p in mb.positions)
    min_p = [min(p[i] for p in mb.positions) for i in range(3)]
    max_p = [max(p[i] for p in mb.positions) for i in range(3)]
    pos_acc = writer.add_accessor(pos_bytes, 5126, len(mb.positions), "VEC3", target=34962, min_vals=min_p, max_vals=max_p)

    nrm_bytes = b"".join(struct.pack("<3f", *n) for n in mb.normals)
    nrm_acc = writer.add_accessor(nrm_bytes, 5126, len(mb.normals), "VEC3", target=34962)

    uv_bytes = b"".join(struct.pack("<2f", *u) for u in mb.uvs)
    uv_acc = writer.add_accessor(uv_bytes, 5126, len(mb.uvs), "VEC2", target=34962)

    idx_bytes = b"".join(struct.pack("<H", idx) for idx in mb.indices)
    idx_acc = writer.add_accessor(idx_bytes, 5123, len(mb.indices), "SCALAR", target=34963)

    attrs: dict[str, int] = {"POSITION": pos_acc, "NORMAL": nrm_acc, "TEXCOORD_0": uv_acc}
    if mb.skinned:
        j_bytes = b"".join(struct.pack("<4B", *j) for j in mb.joints)
        w_bytes = b"".join(struct.pack("<4f", *w) for w in mb.weights)
        attrs["JOINTS_0"] = writer.add_accessor(j_bytes, 5121, len(mb.joints), "VEC4", target=34962)
        attrs["WEIGHTS_0"] = writer.add_accessor(w_bytes, 5126, len(mb.weights), "VEC4", target=34962)

    return {"attributes": attrs, "indices": idx_acc, "material": 0}


def export_character_glb(
    out_path: str,
    archetype: str,
    mesh_name: str,
    bones_ue: dict[str, tuple[float, float, float]],
    mesh_builder: MeshBuilder,
    cues: list[str],
) -> None:
    writer = GlbWriter()
    primitive = _pack_mesh_primitive(writer, mesh_builder)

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
            for f in range(num_frames):
                u = f / (num_frames - 1)
                rx, ry, rz = _pose_value(key_list, u)
                q_bytes.extend(struct.pack("<4f", *euler_deg_ue_to_gltf_quat(rx, ry, rz)))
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
        "materials": [{"name": "M_Greybox", "pbrMetallicRoughness": {"baseColorFactor": [0.7, 0.7, 0.72, 1.0], "metallicFactor": 0.15, "roughnessFactor": 0.6}}],
        "meshes": [{"name": mesh_name, "primitives": [primitive]}],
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

    specs: list[tuple[str, str, Callable[[], dict[str, tuple[float, float, float]]], Callable[[dict[str, tuple[float, float, float]]], MeshBuilder], list[str]]] = [
        ("Humanoid", "SKM_Humanoid", build_humanoid_skeleton_ue, build_humanoid_mesh, HUMANOID_CUES),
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
