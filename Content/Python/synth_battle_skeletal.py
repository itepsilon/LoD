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

    def add_lofted_tube_ue(
        self,
        rings: list[tuple[tuple[float, float, float], float, float, int, int, float]],
        sides: int = 12,
        cap_bottom: bool = False,
        cap_top: bool = False,
    ) -> None:
        """Lofts an elliptical tube with smooth outward normals and isolated flat end caps."""
        num_rings = len(rings)
        if num_rings < 2 or sides < 3:
            return

        centers = [r[0] for r in rings]
        tangents: list[tuple[float, float, float]] = []
        for i in range(num_rings):
            if i == 0:
                t_raw = _v3_sub(centers[1], centers[0])
            elif i == num_rings - 1:
                t_raw = _v3_sub(centers[num_rings - 1], centers[num_rings - 2])
            else:
                t_raw = _v3_sub(centers[i + 1], centers[i - 1])
            tangents.append(_v3_norm(t_raw, (0.0, 0.0, 1.0)))

        ring_pts_ue: list[list[tuple[float, float, float]]] = []
        pts_gltf: list[tuple[float, float, float]] = []
        rad_gltf: list[tuple[float, float, float]] = []
        uvs_grid: list[tuple[float, float]] = []
        joints_grid: list[tuple[int, int, int, int]] = []
        weights_grid: list[tuple[float, float, float, float]] = []

        for i, (center_ue, rx, ry, bone_a, bone_b, w_b_raw) in enumerate(rings):
            t = tangents[i]
            if abs(t[0]) < 0.9:
                u = _v3_norm(_v3_sub((1.0, 0.0, 0.0), _v3_scale(t, t[0])), (1.0, 0.0, 0.0))
                v = _v3_norm(_v3_cross(t, u), (0.0, 1.0, 0.0))
            else:
                v = _v3_norm(_v3_sub((0.0, 1.0, 0.0), _v3_scale(t, t[1])), (0.0, 1.0, 0.0))
                u = _v3_norm(_v3_cross(v, t), (0.0, 0.0, 1.0))

            safe_rx = max(rx, 0.1)
            safe_ry = max(ry, 0.1)
            w_b = max(0.0, min(1.0, w_b_raw))
            w_a = 1.0 - w_b
            v_coord = i / float(num_rings - 1)

            cur_ring_ue: list[tuple[float, float, float]] = []
            for s in range(sides):
                ang = 2.0 * math.pi * s / float(sides)
                ca, sa = math.cos(ang), math.sin(ang)
                pt_ue = _v3_add(
                    center_ue,
                    _v3_add(_v3_scale(u, safe_rx * ca), _v3_scale(v, safe_ry * sa)),
                )
                rad_ue = _v3_norm(
                    _v3_add(_v3_scale(u, ca / safe_rx), _v3_scale(v, sa / safe_ry)),
                    (1.0, 0.0, 0.0),
                )
                cur_ring_ue.append(pt_ue)
                pts_gltf.append(ue_cm_to_gltf_m(pt_ue))
                rad_gltf.append(ue_dir_to_gltf(rad_ue))
                uvs_grid.append((s / float(sides), v_coord))
                joints_grid.append((bone_a, bone_b, 0, 0))
                weights_grid.append((w_a, w_b, 0.0, 0.0))
            ring_pts_ue.append(cur_ring_ue)

        num_grid = num_rings * sides
        accum_n: list[list[float]] = [[0.0, 0.0, 0.0] for _ in range(num_grid)]
        side_tris: list[tuple[int, int, int, tuple[float, float, float]]] = []

        for i in range(num_rings - 1):
            row0 = i * sides
            row1 = (i + 1) * sides
            for s in range(sides):
                sn = (s + 1) % sides
                v00, v01 = row0 + s, row0 + sn
                v11, v10 = row1 + sn, row1 + s
                hint = _v3_norm(
                    _v3_add(
                        _v3_add(rad_gltf[v00], rad_gltf[v01]),
                        _v3_add(rad_gltf[v11], rad_gltf[v10]),
                    ),
                    rad_gltf[v00],
                )
                for a, b, c in ((v00, v01, v11), (v00, v11, v10)):
                    e1 = _v3_sub(pts_gltf[b], pts_gltf[a])
                    e2 = _v3_sub(pts_gltf[c], pts_gltf[a])
                    fc = _v3_cross(e1, e2)
                    mag = _v3_len(fc)
                    if mag < 1e-12:
                        continue
                    if _v3_dot(fc, hint) < 0.0:
                        b, c = c, b
                        fc = (-fc[0], -fc[1], -fc[2])
                    tri_n = (fc[0] / mag, fc[1] / mag, fc[2] / mag)
                    side_tris.append((a, b, c, tri_n))
                    for idx in (a, b, c):
                        accum_n[idx][0] += fc[0]
                        accum_n[idx][1] += fc[1]
                        accum_n[idx][2] += fc[2]

        smooth_n: list[tuple[float, float, float]] = [
            _v3_norm((accum_n[k][0], accum_n[k][1], accum_n[k][2]), rad_gltf[k])
            for k in range(num_grid)
        ]

        base = len(self.positions)
        for k in range(num_grid):
            self.positions.append(pts_gltf[k])
            self.normals.append(smooth_n[k])
            self.uvs.append(uvs_grid[k])
            if self.skinned:
                self.joints.append(joints_grid[k])
                self.weights.append(weights_grid[k])

        for a, b, c, tri_n in side_tris:
            tri_indices: list[int] = []
            for local_v in (a, b, c):
                sn_v = smooth_n[local_v]
                if _v3_dot(tri_n, sn_v) >= 0.15:
                    tri_indices.append(base + local_v)
                else:
                    blended = _v3_norm(
                        _v3_add(_v3_scale(sn_v, 0.25), _v3_scale(tri_n, 0.75)),
                        tri_n,
                    )
                    if _v3_dot(tri_n, blended) < 0.15:
                        blended = tri_n
                    split_idx = len(self.positions)
                    self.positions.append(pts_gltf[local_v])
                    self.normals.append(blended)
                    self.uvs.append(uvs_grid[local_v])
                    if self.skinned:
                        self.joints.append(joints_grid[local_v])
                        self.weights.append(weights_grid[local_v])
                    tri_indices.append(split_idx)
            self.indices.extend(tri_indices)

        # Emit flat end caps with isolated vertices so cap normals never pollute smooth side walls
        if cap_bottom:
            c0, _rx0, _ry0, b0_a, b0_b, w0_b = rings[0]
            cap_out = _v3_scale(tangents[0], -1.0)
            r0 = ring_pts_ue[0]
            for s in range(sides):
                sn = (s + 1) % sides
                self.add_face_ue([c0, r0[sn], r0[s]], cap_out, b0_a, b0_b, w0_b)

        if cap_top:
            c1, _rx1, _ry1, b1_a, b1_b, w1_b = rings[-1]
            cap_out = tangents[-1]
            r1 = ring_pts_ue[-1]
            for s in range(sides):
                sn = (s + 1) % sides
                self.add_face_ue([c1, r1[s], r1[sn]], cap_out, b1_a, b1_b, w1_b)

    def add_oriented_box_ue(
        self,
        center_ue: tuple[float, float, float],
        axis_x_ue: tuple[float, float, float],
        axis_y_ue: tuple[float, float, float],
        axis_z_ue: tuple[float, float, float],
        hx: float,
        hy: float,
        hz: float,
        bone_idx: int = 0,
        secondary_bone: int = 0,
        secondary_weight: float = 0.0,
    ) -> None:
        ex = _v3_norm(axis_x_ue, (1.0, 0.0, 0.0))
        ey_raw = _v3_sub(axis_y_ue, _v3_scale(ex, _v3_dot(axis_y_ue, ex)))
        if _v3_len(ey_raw) < 1e-6:
            ref = (0.0, 1.0, 0.0) if abs(ex[1]) < 0.9 else (0.0, 0.0, 1.0)
            ey_raw = _v3_sub(ref, _v3_scale(ex, _v3_dot(ref, ex)))
        ey = _v3_norm(ey_raw, (0.0, 1.0, 0.0))
        ez_raw = _v3_sub(
            _v3_sub(axis_z_ue, _v3_scale(ex, _v3_dot(axis_z_ue, ex))),
            _v3_scale(ey, _v3_dot(axis_z_ue, ey)),
        )
        ez = _v3_norm(ez_raw, _v3_norm(_v3_cross(ex, ey), (0.0, 0.0, 1.0)))

        def corner(sx: float, sy: float, sz: float) -> tuple[float, float, float]:
            return (
                center_ue[0] + ex[0] * (sx * hx) + ey[0] * (sy * hy) + ez[0] * (sz * hz),
                center_ue[1] + ex[1] * (sx * hx) + ey[1] * (sy * hy) + ez[1] * (sz * hz),
                center_ue[2] + ex[2] * (sx * hx) + ey[2] * (sy * hy) + ez[2] * (sz * hz),
            )

        c000 = corner(-1.0, -1.0, -1.0)
        c100 = corner(1.0, -1.0, -1.0)
        c110 = corner(1.0, 1.0, -1.0)
        c010 = corner(-1.0, 1.0, -1.0)
        c001 = corner(-1.0, -1.0, 1.0)
        c101 = corner(1.0, -1.0, 1.0)
        c111 = corner(1.0, 1.0, 1.0)
        c011 = corner(-1.0, 1.0, 1.0)

        self.add_face_ue([c000, c100, c110, c010], _v3_scale(ez, -1.0), bone_idx, secondary_bone, secondary_weight)
        self.add_face_ue([c001, c011, c111, c101], ez, bone_idx, secondary_bone, secondary_weight)
        self.add_face_ue([c010, c110, c111, c011], ey, bone_idx, secondary_bone, secondary_weight)
        self.add_face_ue([c100, c000, c001, c101], _v3_scale(ey, -1.0), bone_idx, secondary_bone, secondary_weight)
        self.add_face_ue([c110, c100, c101, c111], ex, bone_idx, secondary_bone, secondary_weight)
        self.add_face_ue([c000, c010, c011, c001], _v3_scale(ex, -1.0), bone_idx, secondary_bone, secondary_weight)

    def add_spike_ue(
        self,
        base_center_ue: tuple[float, float, float],
        tip_ue: tuple[float, float, float],
        base_rx: float,
        base_ry: float,
        up_hint_ue: tuple[float, float, float],
        bone_idx: int = 0,
        secondary_bone: int = 0,
        secondary_weight: float = 0.0,
    ) -> None:
        axis = _v3_sub(tip_ue, base_center_ue)
        if _v3_len(axis) < 1e-4:
            return
        d = _v3_norm(axis)
        v_raw = _v3_sub(up_hint_ue, _v3_scale(d, _v3_dot(up_hint_ue, d)))
        if _v3_len(v_raw) < 1e-4:
            ref = (0.0, 0.0, 1.0) if abs(d[2]) < 0.9 else (1.0, 0.0, 0.0)
            v_raw = _v3_sub(ref, _v3_scale(d, _v3_dot(ref, d)))
        v = _v3_norm(v_raw)
        u = _v3_norm(_v3_cross(v, d))

        base_ring = [
            _v3_add(base_center_ue, _v3_scale(u, base_rx)),
            _v3_add(base_center_ue, _v3_scale(v, base_ry)),
            _v3_add(base_center_ue, _v3_scale(u, -base_rx)),
            _v3_add(base_center_ue, _v3_scale(v, -base_ry)),
        ]
        self.add_face_ue(base_ring, _v3_scale(d, -1.0), bone_idx, secondary_bone, secondary_weight)

        for i in range(4):
            a = base_ring[i]
            b = base_ring[(i + 1) % 4]
            face_n = _v3_cross(_v3_sub(b, a), _v3_sub(tip_ue, a))
            mid_out = _v3_sub(_v3_scale(_v3_add(a, b), 0.5), base_center_ue)
            if _v3_dot(face_n, mid_out) < 0.0:
                face_n = _v3_scale(face_n, -1.0)
            self.add_face_ue([a, b, tip_ue], face_n, bone_idx, secondary_bone, secondary_weight)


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


def _add_ribbon_chain_ue(
    mb: MeshBuilder,
    waypoints: list[tuple[float, float, float]],
    tip_ue: tuple[float, float, float],
    half_widths: list[float],
    half_thickness: float,
    bone_weights: list[tuple[int, int, float]],
) -> None:
    """Emits a smooth overlapping chain of oriented ribbon segments ending in a tapered spike tip."""
    for i in range(len(waypoints) - 1):
        p0, p1 = waypoints[i], waypoints[i + 1]
        seg = _v3_sub(p1, p0)
        seg_len = _v3_len(seg)
        if seg_len < 1e-4:
            continue
        az = _v3_norm(seg)
        ax = _v3_norm(_v3_sub((1.0, 0.0, 0.0), _v3_scale(az, az[0])), (1.0, 0.0, 0.0))
        ay = _v3_norm(_v3_cross(az, ax), (0.0, 1.0, 0.0))
        center = _v3_scale(_v3_add(p0, p1), 0.5)
        b_a, b_b, w_b = bone_weights[i]
        mb.add_oriented_box_ue(
            center,
            ax,
            ay,
            az,
            half_widths[i],
            half_thickness,
            seg_len * 0.5 + 0.4,
            b_a,
            b_b,
            w_b,
        )
    last_base = waypoints[-1]
    b_a, b_b, w_b = bone_weights[-1]
    mb.add_spike_ue(
        last_base,
        tip_ue,
        half_widths[-1],
        half_thickness * 1.1,
        (0.0, 1.0, 0.0),
        b_a,
        b_b,
        w_b,
    )


def build_dart_mesh(bones: dict[str, tuple[float, float, float]]) -> MultiSlotMeshBuilder:
    """Sculpts Dart's turnaround-accurate 6-slot 21-bone heroic rig in UE mesh space (cm)."""
    multi = MultiSlotMeshBuilder(DART_MATERIAL_SLOTS, DART_GLTF_MATERIALS, skinned=True)
    armor = multi.slot("Slot_0_CrimsonArmor")
    hair = multi.slot("Slot_1_HairBlonde")
    headband = multi.slot("Slot_2_HeadbandRed")
    skin = multi.slot("Slot_3_Skin")
    cloth = multi.slot("Slot_4_DarkCloth")
    leather = multi.slot("Slot_5_BrownLeather")

    b_pelvis = BONE_INDEX["pelvis"]
    b_sp1 = BONE_INDEX["spine_01"]
    b_sp2 = BONE_INDEX["spine_02"]
    b_neck = BONE_INDEX["neck_01"]
    b_head = BONE_INDEX["head"]
    b_clav_l = BONE_INDEX["clavicle_l"]
    b_ua_l = BONE_INDEX["upperarm_l"]
    b_la_l = BONE_INDEX["lowerarm_l"]
    b_hand_l = BONE_INDEX["hand_l"]
    b_clav_r = BONE_INDEX["clavicle_r"]
    b_ua_r = BONE_INDEX["upperarm_r"]
    b_la_r = BONE_INDEX["lowerarm_r"]
    b_hand_r = BONE_INDEX["hand_r"]
    b_thigh_l = BONE_INDEX["thigh_l"]
    b_calf_l = BONE_INDEX["calf_l"]
    b_foot_l = BONE_INDEX["foot_l"]
    b_thigh_r = BONE_INDEX["thigh_r"]
    b_calf_r = BONE_INDEX["calf_r"]
    b_foot_r = BONE_INDEX["foot_r"]

    # ------------------------------------------------------------------
    # 1. Head, Sculpted Face/Jaw/Nose/Brow/Ears, Stand-Up Collar,
    #    Red Forehead Headband + Trailing Tails & Layered Spiky Blonde Hair
    # ------------------------------------------------------------------
    # High stand-up charcoal turtleneck collar (DarkCloth)
    cloth.add_lofted_tube_ue(
        [
            ((0.0, 0.0, 146.0), 10.4, 9.2, b_sp2, b_neck, 0.30),
            ((0.0, 0.2, 150.0), 8.2, 7.8, b_neck, b_sp2, 0.30),
            ((0.0, 0.4, 154.0), 7.5, 7.3, b_neck, b_head, 0.15),
            ((0.0, 0.5, 157.8), 7.4, 7.2, b_neck, b_head, 0.30),
        ],
        sides=12,
        cap_bottom=True,
        cap_top=True,
    )

    # Sculpted neck (Skin)
    skin.add_lofted_tube_ue(
        [
            ((0.0, 0.0, 148.0), 6.2, 6.0, b_neck, b_sp2, 0.35),
            ((0.0, 0.2, 153.5), 5.8, 5.6, b_neck, b_head, 0.20),
            ((0.0, 0.5, 158.5), 5.6, 5.6, b_neck, b_head, 0.60),
            ((0.0, 0.8, 161.5), 6.0, 6.2, b_head, b_neck, 0.20),
        ],
        sides=12,
        cap_bottom=True,
        cap_top=True,
    )

    # Smooth contoured cranium / jaw / chin / cheekbones (Skin)
    skin.add_lofted_tube_ue(
        [
            ((0.0, 3.0, 157.0), 3.4, 3.2, b_head, b_neck, 0.15),
            ((0.0, 2.5, 159.5), 5.8, 6.8, b_head, b_neck, 0.10),
            ((0.0, 1.8, 163.0), 7.8, 8.8, b_head, b_head, 0.0),
            ((0.0, 1.4, 167.0), 8.6, 9.7, b_head, b_head, 0.0),
            ((0.0, 1.0, 171.5), 8.9, 10.0, b_head, b_head, 0.0),
            ((0.0, 0.6, 175.5), 8.4, 9.4, b_head, b_head, 0.0),
            ((0.0, 0.2, 178.8), 5.4, 6.0, b_head, b_head, 0.0),
        ],
        sides=14,
        cap_bottom=True,
        cap_top=True,
    )

    # Sculpted nose bridge & tip (+Y), subtle brow ridges, and left/right ears (±9.0 cm)
    skin.add_oriented_box_ue(
        (0.0, 10.6, 166.8),
        (1.0, 0.0, 0.0),
        (0.0, 0.96, -0.28),
        (0.0, 0.28, 0.96),
        0.95,
        1.35,
        2.1,
        b_head,
    )
    skin.add_spike_ue((0.0, 10.6, 165.4), (0.0, 12.2, 165.1), 1.0, 0.85, (0.0, 0.0, 1.0), b_head)
    for sign in (1.0, -1.0):
        # Brow ridge
        skin.add_oriented_box_ue(
            (sign * 3.1, 10.2, 169.3),
            (0.95, -sign * 0.31, 0.0),
            (sign * 0.31, 0.95, 0.0),
            (0.0, 0.0, 1.0),
            2.6,
            0.85,
            0.75,
            b_head,
        )
        # Ear
        skin.add_oriented_box_ue(
            (sign * 9.0, 0.1, 166.5),
            (0.92, -sign * 0.39, 0.0),
            (sign * 0.39, 0.92, 0.0),
            (0.0, 0.0, 1.0),
            1.05,
            1.75,
            2.75,
            b_head,
        )

    # Snug crimson forehead headband (HeadbandRed)
    headband.add_lofted_tube_ue(
        [
            ((0.0, 0.9, 169.8), 9.3, 10.4, b_head, b_head, 0.0),
            ((0.0, 0.9, 171.3), 9.5, 10.6, b_head, b_head, 0.0),
            ((0.0, 0.8, 173.1), 9.5, 10.5, b_head, b_head, 0.0),
            ((0.0, 0.7, 174.6), 9.2, 10.2, b_head, b_head, 0.0),
        ],
        sides=16,
        cap_bottom=True,
        cap_top=True,
    )
    # Rear headband tie knot
    headband.add_oriented_box_ue(
        (0.0, -10.6, 171.6),
        (1.0, 0.0, 0.0),
        (0.0, 1.0, 0.0),
        (0.0, 0.0, 1.0),
        2.3,
        1.7,
        2.0,
        b_head,
    )
    for sign in (1.0, -1.0):
        headband.add_oriented_box_ue(
            (sign * 2.1, -10.2, 171.6),
            (0.88, sign * 0.47, 0.0),
            (-sign * 0.47, 0.88, 0.0),
            (0.0, 0.0, 1.0),
            1.4,
            1.3,
            1.7,
            b_head,
        )
    # Two asymmetric trailing red cloth tails sweeping behind neck & upper back (Y down to -27.5 cm)
    _add_ribbon_chain_ue(
        headband,
        [
            (1.1, -10.8, 170.4),
            (3.2, -14.8, 163.8),
            (5.1, -19.2, 155.8),
            (6.5, -23.0, 146.8),
            (7.5, -25.8, 138.0),
        ],
        (8.3, -27.6, 132.5),
        [1.45, 1.65, 1.85, 1.95],
        0.55,
        [
            (b_head, b_neck, 0.15),
            (b_head, b_neck, 0.45),
            (b_neck, b_sp2, 0.50),
            (b_sp2, b_neck, 0.25),
        ],
    )
    _add_ribbon_chain_ue(
        headband,
        [
            (-1.1, -10.8, 170.0),
            (-3.4, -14.4, 163.2),
            (-5.3, -18.3, 155.2),
            (-6.6, -21.6, 147.2),
        ],
        (-7.5, -23.6, 141.0),
        [1.35, 1.55, 1.75],
        0.55,
        [
            (b_head, b_neck, 0.20),
            (b_neck, b_sp2, 0.45),
            (b_sp2, b_neck, 0.25),
        ],
    )

    # Fitted golden-blonde hair crown cap + layered anime hair spikes (HairBlonde)
    hair.add_lofted_tube_ue(
        [
            ((0.0, 0.4, 172.8), 9.5, 10.5, b_head, b_head, 0.0),
            ((0.0, 0.2, 176.0), 9.8, 10.6, b_head, b_head, 0.0),
            ((0.0, -0.2, 179.2), 8.6, 9.2, b_head, b_head, 0.0),
            ((0.0, -0.5, 181.5), 4.8, 5.2, b_head, b_head, 0.0),
        ],
        sides=14,
        cap_bottom=True,
        cap_top=True,
    )
    hair_spikes: list[tuple[tuple[float, float, float], tuple[float, float, float], float, float, tuple[float, float, float]]] = [
        # Tall upward-flaring crown hero spikes (reaching Z = 189..192.5 cm)
        ((0.0, 3.0, 178.5), (0.5, 5.2, 192.5), 3.2, 2.6, (0.0, 1.0, 0.0)),
        ((3.5, 1.6, 179.0), (8.8, 2.6, 191.5), 3.4, 2.7, (0.0, 1.0, 0.0)),
        ((-3.5, 1.6, 179.0), (-8.8, 2.6, 191.5), 3.4, 2.7, (0.0, 1.0, 0.0)),
        ((2.4, -2.5, 179.5), (6.8, -6.5, 191.0), 3.4, 2.7, (0.0, 1.0, 0.0)),
        ((-2.4, -2.5, 179.5), (-6.8, -6.5, 191.0), 3.4, 2.7, (0.0, 1.0, 0.0)),
        ((0.0, -4.5, 179.0), (0.0, -10.5, 189.5), 3.5, 2.8, (1.0, 0.0, 0.0)),
        # Twin front sweeping bangs & forehead locks framing brow/cheeks
        ((4.6, 8.8, 174.5), (8.6, 12.2, 165.4), 2.4, 1.9, (0.0, 0.0, 1.0)),
        ((-4.6, 8.8, 174.5), (-8.6, 12.2, 165.4), 2.4, 1.9, (0.0, 0.0, 1.0)),
        ((1.8, 9.6, 174.0), (2.9, 12.4, 167.2), 2.1, 1.6, (0.0, 0.0, 1.0)),
        ((-1.8, 9.6, 174.0), (-2.9, 12.4, 167.2), 2.1, 1.6, (0.0, 0.0, 1.0)),
        ((0.0, 9.8, 174.2), (0.4, 12.2, 168.4), 1.8, 1.4, (0.0, 0.0, 1.0)),
        ((0.0, 7.6, 176.2), (0.0, 12.8, 184.8), 2.8, 2.2, (1.0, 0.0, 0.0)),
        # Swept side-temple spikes flaring to ±17.5 cm
        ((7.8, 2.2, 176.5), (16.8, 2.0, 184.2), 3.0, 2.4, (0.0, 0.0, 1.0)),
        ((-7.8, 2.2, 176.5), (-16.8, 2.0, 184.2), 3.0, 2.4, (0.0, 0.0, 1.0)),
        ((8.2, -1.2, 175.0), (17.5, -3.5, 178.5), 3.0, 2.4, (0.0, 0.0, 1.0)),
        ((-8.2, -1.2, 175.0), (-17.5, -3.5, 178.5), 3.0, 2.4, (0.0, 0.0, 1.0)),
        ((8.4, 2.8, 172.0), (12.0, 4.8, 163.8), 2.2, 1.7, (0.0, 1.0, 0.0)),
        ((-8.4, 2.8, 172.0), (-12.0, 4.8, 163.8), 2.2, 1.7, (0.0, 1.0, 0.0)),
        # Layered rear spikes fanning above & around the headband knot
        ((6.5, -6.0, 176.5), (14.2, -13.5, 183.0), 3.0, 2.3, (0.0, 0.0, 1.0)),
        ((-6.5, -6.0, 176.5), (-14.2, -13.5, 183.0), 3.0, 2.3, (0.0, 0.0, 1.0)),
        ((3.2, -7.8, 176.0), (8.2, -16.2, 181.5), 2.9, 2.3, (0.0, 0.0, 1.0)),
        ((-3.2, -7.8, 176.0), (-8.2, -16.2, 181.5), 2.9, 2.3, (0.0, 0.0, 1.0)),
        ((0.0, -8.5, 175.8), (0.0, -17.5, 180.5), 3.0, 2.4, (1.0, 0.0, 0.0)),
        ((5.2, -7.8, 172.5), (11.5, -15.0, 171.5), 2.5, 1.9, (0.0, 0.0, 1.0)),
        ((-5.2, -7.8, 172.5), (-11.5, -15.0, 171.5), 2.5, 1.9, (0.0, 0.0, 1.0)),
        ((0.0, -8.8, 172.0), (0.0, -15.5, 168.0), 2.4, 1.9, (1.0, 0.0, 0.0)),
    ]
    for base_c, tip_c, rx, ry, up_hint in hair_spikes:
        hair.add_spike_ue(base_c, tip_c, rx, ry, up_hint, b_head)

    # ------------------------------------------------------------------
    # 2. Torso — Sleeveless Charcoal Tunic, Segmented Crimson Cuirass &
    #    Leather Harness Straps
    # ------------------------------------------------------------------
    cloth.add_lofted_tube_ue(
        [
            ((0.0, 0.0, 93.0), 14.6, 10.2, b_pelvis, b_sp1, 0.15),
            ((0.0, 0.0, 99.0), 13.5, 9.6, b_pelvis, b_sp1, 0.45),
            ((0.0, 0.2, 108.0), 14.2, 10.2, b_sp1, b_pelvis, 0.20),
            ((0.0, 0.4, 118.0), 15.8, 11.0, b_sp1, b_sp2, 0.35),
            ((0.0, 0.6, 128.0), 17.8, 11.8, b_sp2, b_sp1, 0.30),
            ((0.0, 0.5, 138.0), 19.0, 12.0, b_sp2, b_sp2, 0.0),
            ((0.0, 0.3, 145.5), 17.4, 10.6, b_sp2, b_neck, 0.15),
            ((0.0, 0.0, 149.8), 12.4, 8.6, b_sp2, b_neck, 0.40),
        ],
        sides=12,
        cap_bottom=True,
        cap_top=True,
    )

    # Fitted dark charcoal left upper sleeve (+X only; right arm is sleeveless/bare!)
    cloth.add_lofted_tube_ue(
        [
            ((21.2, 0.0, 147.8), 6.2, 6.6, b_clav_l, b_ua_l, 0.45),
            ((23.6, 0.3, 143.2), 7.2, 7.4, b_ua_l, b_clav_l, 0.25),
            ((25.4, 1.3, 134.0), 6.5, 6.6, b_ua_l, b_ua_l, 0.0),
            ((26.8, 2.6, 123.5), 6.0, 6.1, b_ua_l, b_la_l, 0.25),
            ((27.8, 3.8, 114.5), 5.6, 5.7, b_la_l, b_ua_l, 0.35),
        ],
        sides=12,
        cap_bottom=True,
        cap_top=True,
    )

    # Segmented Crimson Plate Cuirass (strictly |X| < 18.5 cm so right arm X < -20 stays 100% unarmored)
    # Front upper pectoral plates with angled sternum keel ridge & collar gorget
    armor.add_oriented_box_ue(
        (7.0, 11.8, 135.5),
        (0.94, -0.34, 0.0),
        (0.34, 0.94, 0.0),
        (0.0, 0.0, 1.0),
        8.0,
        2.1,
        8.4,
        b_sp2,
    )
    armor.add_oriented_box_ue(
        (-7.0, 11.8, 135.5),
        (0.94, 0.34, 0.0),
        (-0.34, 0.94, 0.0),
        (0.0, 0.0, 1.0),
        8.0,
        2.1,
        8.4,
        b_sp2,
    )
    armor.add_oriented_box_ue(
        (0.0, 13.7, 135.0),
        (1.0, 0.0, 0.0),
        (0.0, 1.0, 0.0),
        (0.0, 0.0, 1.0),
        2.2,
        1.4,
        9.2,
        b_sp2,
    )
    armor.add_oriented_box_ue(
        (0.0, 10.6, 144.8),
        (1.0, 0.0, 0.0),
        (0.0, 0.90, 0.44),
        (0.0, -0.44, 0.90),
        10.2,
        1.8,
        3.2,
        b_sp2,
    )
    # Front mid-rib & lower abdominal plates + angled side rib plates
    for sign in (1.0, -1.0):
        armor.add_oriented_box_ue(
            (sign * 5.8, 11.5, 122.0),
            (0.95, -sign * 0.31, 0.0),
            (sign * 0.31, 0.95, 0.0),
            (0.0, 0.0, 1.0),
            6.5,
            1.9,
            5.6,
            b_sp1,
            b_sp2,
            0.50,
        )
        armor.add_oriented_box_ue(
            (sign * 11.6, 7.6, 117.0),
            (0.67, -sign * 0.74, 0.0),
            (sign * 0.74, 0.67, 0.0),
            (0.0, 0.0, 1.0),
            5.0,
            1.7,
            8.0,
            b_sp1,
            b_sp2,
            0.35,
        )
    armor.add_oriented_box_ue(
        (0.0, 11.5, 110.5),
        (1.0, 0.0, 0.0),
        (0.0, 1.0, 0.0),
        (0.0, 0.0, 1.0),
        9.0,
        1.9,
        6.0,
        b_sp1,
        b_pelvis,
        0.25,
    )

    # Sculpted crimson backplate (proud of charcoal tunic by ~2.2 cm)
    for sign in (1.0, -1.0):
        armor.add_oriented_box_ue(
            (sign * 6.8, -11.4, 135.0),
            (0.94, sign * 0.34, 0.0),
            (-sign * 0.34, 0.94, 0.0),
            (0.0, 0.0, 1.0),
            7.6,
            2.1,
            8.8,
            b_sp2,
        )
        armor.add_oriented_box_ue(
            (sign * 11.6, -7.2, 122.0),
            (0.71, sign * 0.71, 0.0),
            (-sign * 0.71, 0.71, 0.0),
            (0.0, 0.0, 1.0),
            4.8,
            1.6,
            9.2,
            b_sp2,
            b_sp1,
            0.40,
        )
    armor.add_oriented_box_ue(
        (0.0, -13.0, 127.0),
        (1.0, 0.0, 0.0),
        (0.0, 1.0, 0.0),
        (0.0, 0.0, 1.0),
        2.5,
        1.5,
        14.8,
        b_sp2,
        b_sp1,
        0.40,
    )
    armor.add_oriented_box_ue(
        (0.0, -10.8, 112.5),
        (1.0, 0.0, 0.0),
        (0.0, 1.0, 0.0),
        (0.0, 0.0, 1.0),
        10.4,
        1.9,
        7.6,
        b_sp1,
        b_pelvis,
        0.25,
    )

    # Dual shoulder-harness leather straps & side cuirass buckle straps (BrownLeather)
    for side_idx, sign in enumerate((1.0, -1.0)):
        clav_b = b_clav_l if side_idx == 0 else b_clav_r
        leather.add_oriented_box_ue(
            (sign * 10.8, 6.0, 144.8),
            (1.0, 0.0, 0.0),
            (0.0, 0.88, -0.47),
            (0.0, 0.47, 0.88),
            2.3,
            5.0,
            1.25,
            b_sp2,
            clav_b,
            0.35,
        )
        leather.add_oriented_box_ue(
            (sign * 10.8, 0.2, 148.0),
            (1.0, 0.0, 0.0),
            (0.0, 1.0, 0.0),
            (0.0, 0.0, 1.0),
            2.4,
            5.2,
            1.2,
            b_sp2,
            clav_b,
            0.35,
        )
        leather.add_oriented_box_ue(
            (sign * 10.8, -5.8, 144.6),
            (1.0, 0.0, 0.0),
            (0.0, 0.88, 0.47),
            (0.0, -0.47, 0.88),
            2.3,
            5.0,
            1.25,
            b_sp2,
            clav_b,
            0.35,
        )
        # Side cuirass buckle straps
        leather.add_oriented_box_ue(
            (sign * 15.8, 0.2, 114.0),
            (1.0, 0.0, 0.0),
            (0.0, 1.0, 0.0),
            (0.0, 0.0, 1.0),
            1.2,
            6.2,
            1.4,
            b_sp1,
            b_sp2,
            0.30,
        )
        leather.add_oriented_box_ue(
            (sign * 16.8, 0.2, 123.0),
            (1.0, 0.0, 0.0),
            (0.0, 1.0, 0.0),
            (0.0, 0.0, 1.0),
            1.2,
            6.4,
            1.4,
            b_sp2,
            b_sp1,
            0.40,
        )

    # ------------------------------------------------------------------
    # 3A. Left Arm (+X, Armored): 3-Tier Laminated Crimson Pauldron,
    #     Sculpted Crimson Forearm Vambrace, Fingerless Glove + Exposed Fingers
    # ------------------------------------------------------------------
    # Tier 1: Upper dome plate & outer bevel lip (clavicle_l -> upperarm_l)
    armor.add_oriented_box_ue(
        (26.2, 0.0, 149.2),
        (0.93, 0.0, -0.37),
        (0.0, 1.0, 0.0),
        (0.37, 0.0, 0.93),
        6.4,
        9.4,
        2.3,
        b_clav_l,
        b_ua_l,
        0.30,
    )
    armor.add_oriented_box_ue(
        (31.8, 0.0, 145.6),
        (0.62, 0.0, -0.78),
        (0.0, 1.0, 0.0),
        (0.78, 0.0, 0.62),
        4.2,
        9.2,
        1.9,
        b_clav_l,
        b_ua_l,
        0.50,
    )
    armor.add_oriented_box_ue(
        (26.4, 0.0, 151.6),
        (0.93, 0.0, -0.37),
        (0.0, 1.0, 0.0),
        (0.37, 0.0, 0.93),
        5.0,
        2.1,
        1.3,
        b_clav_l,
        b_ua_l,
        0.25,
    )
    # Tier 2: Mid flared overlapping lame (upperarm_l)
    armor.add_oriented_box_ue(
        (32.2, 0.5, 138.8),
        (0.94, 0.0, 0.34),
        (0.0, 1.0, 0.0),
        (-0.34, 0.0, 0.94),
        2.1,
        9.0,
        4.6,
        b_ua_l,
        b_clav_l,
        0.20,
    )
    armor.add_oriented_box_ue(
        (27.6, 7.2, 138.8),
        (0.71, -0.71, 0.0),
        (0.71, 0.71, 0.0),
        (0.0, 0.0, 1.0),
        5.0,
        1.9,
        4.4,
        b_ua_l,
        b_clav_l,
        0.20,
    )
    armor.add_oriented_box_ue(
        (27.6, -6.4, 138.8),
        (0.71, 0.71, 0.0),
        (-0.71, 0.71, 0.0),
        (0.0, 0.0, 1.0),
        5.0,
        1.9,
        4.4,
        b_ua_l,
        b_clav_l,
        0.20,
    )
    # Tier 3: Lower overlapping flared lame (upperarm_l)
    armor.add_oriented_box_ue(
        (33.0, 1.0, 130.6),
        (0.96, 0.0, 0.28),
        (0.0, 1.0, 0.0),
        (-0.28, 0.0, 0.96),
        2.0,
        8.2,
        4.2,
        b_ua_l,
    )
    armor.add_oriented_box_ue(
        (28.4, 6.8, 130.6),
        (0.71, -0.71, 0.0),
        (0.71, 0.71, 0.0),
        (0.0, 0.0, 1.0),
        4.6,
        1.8,
        4.0,
        b_ua_l,
    )
    armor.add_oriented_box_ue(
        (28.4, -5.2, 130.6),
        (0.71, 0.71, 0.0),
        (-0.71, 0.71, 0.0),
        (0.0, 0.0, 1.0),
        4.6,
        1.8,
        4.0,
        b_ua_l,
    )

    # Sculpted crimson left forearm vambrace + outer shield + elbow cop + wrist flange
    armor.add_lofted_tube_ue(
        [
            ((28.0, 4.1, 113.5), 6.3, 6.5, b_la_l, b_ua_l, 0.20),
            ((28.2, 5.6, 107.0), 6.2, 6.4, b_la_l, b_la_l, 0.0),
            ((28.2, 7.6, 98.5), 5.6, 5.8, b_la_l, b_la_l, 0.0),
            ((28.1, 9.2, 91.5), 5.2, 5.4, b_la_l, b_hand_l, 0.20),
        ],
        sides=10,
        cap_bottom=True,
        cap_top=True,
    )
    la_l_axis = _v3_norm(_v3_sub(bones["hand_l"], bones["lowerarm_l"]))
    la_l_ay = _v3_norm(_v3_cross(la_l_axis, (1.0, 0.0, 0.0)), (0.0, 1.0, 0.0))
    armor.add_oriented_box_ue(
        (33.8, 6.6, 102.5),
        (1.0, 0.0, 0.0),
        la_l_ay,
        la_l_axis,
        1.6,
        4.2,
        10.6,
        b_la_l,
    )
    armor.add_oriented_box_ue(
        (31.2, 1.5, 114.8),
        (0.71, -0.71, 0.0),
        (0.71, 0.71, 0.0),
        (0.0, 0.0, 1.0),
        3.6,
        3.6,
        3.8,
        b_la_l,
        b_ua_l,
        0.35,
    )
    armor.add_oriented_box_ue(
        (28.2, 9.0, 92.2),
        (1.0, 0.0, 0.0),
        la_l_ay,
        la_l_axis,
        5.8,
        5.8,
        1.6,
        b_la_l,
        b_hand_l,
        0.25,
    )

    # ------------------------------------------------------------------
    # 3B. Right Arm (-X, Bare Muscular Arm): Smooth 12-Sided Skin Loft,
    #     Wrapped Brown Leather Wrist Bracer, Fingerless Glove + Fingers
    #     (ZERO CrimsonArmor on X < -20 cm!)
    # ------------------------------------------------------------------
    skin.add_lofted_tube_ue(
        [
            ((-20.4, 0.0, 148.2), 5.4, 5.8, b_clav_r, b_ua_r, 0.45),
            ((-22.8, 0.2, 144.0), 7.6, 7.8, b_ua_r, b_clav_r, 0.25),
            ((-24.8, 0.8, 137.5), 7.0, 7.2, b_ua_r, b_ua_r, 0.0),
            ((-26.2, 1.8, 129.0), 6.8, 7.0, b_ua_r, b_ua_r, 0.0),
            ((-27.2, 3.0, 121.0), 6.0, 6.1, b_ua_r, b_la_r, 0.20),
            ((-28.0, 4.0, 114.0), 5.4, 5.5, b_la_r, b_ua_r, 0.40),
            ((-28.2, 5.4, 108.5), 5.7, 5.8, b_la_r, b_ua_r, 0.10),
            ((-28.1, 6.6, 103.5), 5.3, 5.4, b_la_r, b_la_r, 0.0),
        ],
        sides=12,
        cap_bottom=True,
        cap_top=True,
    )

    # Wrapped brown leather right forearm wrist bracer (Z = 90..105 cm)
    leather.add_lofted_tube_ue(
        [
            ((-28.1, 6.2, 104.8), 5.8, 5.9, b_la_r, b_la_r, 0.0),
            ((-28.1, 7.2, 100.0), 5.6, 5.7, b_la_r, b_la_r, 0.0),
            ((-28.0, 8.4, 95.0), 5.2, 5.3, b_la_r, b_hand_r, 0.10),
            ((-28.0, 9.6, 90.2), 4.9, 5.0, b_la_r, b_hand_r, 0.30),
        ],
        sides=12,
        cap_bottom=True,
        cap_top=True,
    )
    la_r_axis = _v3_norm(_v3_sub(bones["hand_r"], bones["lowerarm_r"]))
    la_r_ay = _v3_norm(_v3_cross(la_r_axis, (1.0, 0.0, 0.0)), (0.0, 1.0, 0.0))
    for band_z, band_y, band_r in ((102.6, 6.7, 6.1), (97.6, 7.8, 5.8), (92.8, 9.0, 5.4)):
        leather.add_oriented_box_ue(
            (-28.1, band_y, band_z),
            (1.0, 0.0, 0.0),
            la_r_ay,
            la_r_axis,
            band_r,
            band_r,
            1.15,
            b_la_r,
            b_hand_r,
            0.15 if band_z < 95.0 else 0.0,
        )

    # Fingerless combat gloves (BrownLeather) + exposed fingers & thumbs (Skin) for both hands
    for side_idx, sign in enumerate((1.0, -1.0)):
        hand_b = b_hand_l if side_idx == 0 else b_hand_r
        hx_base = sign * 28.0
        # Glove palm/backhand & knuckle guard
        leather.add_oriented_box_ue(
            (hx_base, 10.4, 86.4),
            (1.0, 0.0, 0.0),
            (0.0, 1.0, 0.0),
            (0.0, 0.0, 1.0),
            3.3,
            4.3,
            3.7,
            hand_b,
        )
        leather.add_oriented_box_ue(
            (hx_base + sign * 1.6, 11.4, 83.4),
            (1.0, 0.0, 0.0),
            (0.0, 1.0, 0.0),
            (0.0, 0.0, 1.0),
            2.1,
            3.9,
            1.15,
            hand_b,
        )
        # 4 exposed fingers curled subtly inward + thumb (Skin)
        for fi, fy in enumerate((8.0, 9.6, 11.2, 12.7)):
            skin.add_oriented_box_ue(
                (hx_base + sign * 0.4, fy, 80.5 - (0.3 if fi in (0, 3) else 0.0)),
                (0.95, 0.0, sign * 0.31),
                (0.0, 1.0, 0.0),
                (-sign * 0.31, 0.0, 0.95),
                1.05,
                0.70,
                2.25,
                hand_b,
            )
        skin.add_oriented_box_ue(
            (hx_base - sign * 2.5, 13.8, 84.5),
            (0.80, -sign * 0.60, 0.0),
            (sign * 0.60, 0.80, 0.0),
            (0.0, 0.0, 1.0),
            1.15,
            1.8,
            1.15,
            hand_b,
        )

    # ------------------------------------------------------------------
    # 4. Waist Utility Belt, Buckle, Cross-Strap & 4 3D Utility Pouches
    # ------------------------------------------------------------------
    leather.add_lofted_tube_ue(
        [
            ((0.0, 0.0, 94.0), 15.6, 11.4, b_pelvis, b_sp1, 0.10),
            ((0.0, 0.0, 97.2), 15.8, 11.6, b_pelvis, b_sp1, 0.15),
            ((0.0, 0.0, 100.4), 15.5, 11.3, b_pelvis, b_sp1, 0.25),
        ],
        sides=14,
        cap_bottom=True,
        cap_top=True,
    )
    # Front rectangular belt buckle (outer frame + stepped plate)
    leather.add_oriented_box_ue(
        (0.0, 12.2, 97.2),
        (1.0, 0.0, 0.0),
        (0.0, 1.0, 0.0),
        (0.0, 0.0, 1.0),
        3.8,
        1.4,
        3.4,
        b_pelvis,
    )
    leather.add_oriented_box_ue(
        (0.0, 13.2, 97.2),
        (1.0, 0.0, 0.0),
        (0.0, 1.0, 0.0),
        (0.0, 0.0, 1.0),
        2.4,
        0.8,
        2.1,
        b_pelvis,
    )
    # Angled diagonal hip belt strap (front & back cross-straps)
    leather.add_oriented_box_ue(
        (0.0, 11.8, 92.8),
        (0.96, 0.0, 0.28),
        (0.0, 1.0, 0.0),
        (-0.28, 0.0, 0.96),
        14.8,
        1.1,
        1.65,
        b_pelvis,
    )
    leather.add_oriented_box_ue(
        (0.0, -11.6, 92.8),
        (0.96, 0.0, 0.28),
        (0.0, 1.0, 0.0),
        (-0.28, 0.0, 0.96),
        14.8,
        1.1,
        1.65,
        b_pelvis,
    )
    # 2 large rectangular hip utility pouches (±16 cm, +Y front-side) + 2 rear waist pouches (-Y back)
    for sign in (1.0, -1.0):
        # Hip utility pouch + beveled flap lid
        leather.add_oriented_box_ue(
            (sign * 15.8, 5.2, 91.8),
            (0.91, -sign * 0.42, 0.0),
            (sign * 0.42, 0.91, 0.0),
            (0.0, 0.0, 1.0),
            3.0,
            4.2,
            5.4,
            b_pelvis,
        )
        leather.add_oriented_box_ue(
            (sign * 16.2, 5.4, 96.2),
            (0.91, -sign * 0.42, 0.0),
            (sign * 0.42, 0.91, 0.0),
            (0.0, 0.0, 1.0),
            3.3,
            4.5,
            1.6,
            b_pelvis,
        )
        # Rear waist pouch + beveled flap lid
        leather.add_oriented_box_ue(
            (sign * 8.2, -12.4, 93.4),
            (0.96, sign * 0.28, 0.0),
            (-sign * 0.28, 0.96, 0.0),
            (0.0, 0.0, 1.0),
            4.4,
            2.8,
            4.6,
            b_pelvis,
        )
        leather.add_oriented_box_ue(
            (sign * 8.2, -12.8, 97.1),
            (0.96, sign * 0.28, 0.0),
            (-sign * 0.28, 0.96, 0.0),
            (0.0, 0.0, 1.0),
            4.6,
            3.1,
            1.4,
            b_pelvis,
        )

    # ------------------------------------------------------------------
    # 5. Pleated Dark Navy-Charcoal Trousers, Diamond-Faceted Crimson
    #    Knee Guards + Leather Straps & Folded-Cuff Boots (Z = 0.0 cm)
    # ------------------------------------------------------------------
    # Pelvis seat bridge
    cloth.add_lofted_tube_ue(
        [
            ((0.0, 0.0, 84.5), 14.6, 10.2, b_pelvis, b_pelvis, 0.0),
            ((0.0, 0.0, 89.5), 15.2, 10.8, b_pelvis, b_pelvis, 0.0),
            ((0.0, 0.0, 94.8), 14.8, 10.4, b_pelvis, b_sp1, 0.10),
        ],
        sides=12,
        cap_bottom=True,
        cap_top=True,
    )

    for side_idx, sign in enumerate((1.0, -1.0)):
        thigh_b = b_thigh_l if side_idx == 0 else b_thigh_r
        calf_b = b_calf_l if side_idx == 0 else b_calf_r
        foot_b = b_foot_l if side_idx == 0 else b_foot_r

        # Pleated trouser leg stopping cleanly inside folded boot cuff at Z = 33.5 cm
        cloth.add_lofted_tube_ue(
            [
                ((sign * 10.5, 0.0, 93.0), 8.6, 9.0, b_pelvis, thigh_b, 0.50),
                ((sign * 11.2, 0.3, 82.0), 8.8, 9.2, thigh_b, b_pelvis, 0.15),
                ((sign * 11.6, 0.9, 68.0), 8.4, 8.7, thigh_b, thigh_b, 0.0),
                ((sign * 11.8, 1.5, 56.0), 7.4, 7.7, thigh_b, calf_b, 0.25),
                ((sign * 12.0, 2.0, 48.0), 7.0, 7.2, calf_b, thigh_b, 0.40),
                ((sign * 12.0, 2.5, 39.5), 6.8, 7.0, calf_b, calf_b, 0.0),
                ((sign * 12.0, 2.9, 33.5), 6.2, 6.4, calf_b, calf_b, 0.0),
            ],
            sides=12,
            cap_bottom=True,
            cap_top=True,
        )
        # Subtle upper-thigh cargo pocket + flap trim
        cloth.add_oriented_box_ue(
            (sign * 19.0, 0.5, 74.0),
            (1.0, 0.0, 0.0),
            (0.0, 1.0, 0.0),
            (0.0, 0.0, 1.0),
            1.4,
            4.2,
            5.8,
            thigh_b,
        )
        cloth.add_oriented_box_ue(
            (sign * 19.4, 0.5, 78.8),
            (1.0, 0.0, 0.0),
            (0.0, 1.0, 0.0),
            (0.0, 0.0, 1.0),
            1.6,
            4.4,
            1.2,
            thigh_b,
        )

        # Diamond-faceted crimson knee guard (rotated 45 deg + protruding center diamond ridge)
        armor.add_oriented_box_ue(
            (sign * 12.0, 8.6, 48.0),
            (0.7071, 0.0, 0.7071),
            (0.0, 1.0, 0.0),
            (-0.7071, 0.0, 0.7071),
            4.8,
            1.8,
            4.8,
            calf_b,
            thigh_b,
            0.25,
        )
        armor.add_oriented_box_ue(
            (sign * 12.0, 10.2, 48.0),
            (0.7071, 0.0, 0.7071),
            (0.0, 1.0, 0.0),
            (-0.7071, 0.0, 0.7071),
            3.0,
            1.4,
            3.0,
            calf_b,
            thigh_b,
            0.25,
        )
        for wing in (1.0, -1.0):
            armor.add_oriented_box_ue(
                (sign * 12.0 + wing * 5.2, 6.2, 48.0),
                (0.85, -wing * 0.53, 0.0),
                (wing * 0.53, 0.85, 0.0),
                (0.0, 0.0, 1.0),
                1.4,
                3.2,
                4.2,
                calf_b,
                thigh_b,
                0.25,
            )

        # Horizontal brown leather knee straps wrapping around calf_l/r
        for strap_z0, strap_z1 in ((50.0, 52.0), (44.0, 46.0)):
            leather.add_lofted_tube_ue(
                [
                    ((sign * 12.0, 2.0, strap_z0), 7.5, 7.7, calf_b, thigh_b, 0.25),
                    ((sign * 12.0, 2.0, strap_z1), 7.5, 7.7, calf_b, thigh_b, 0.25),
                ],
                sides=10,
                cap_bottom=True,
                cap_top=True,
            )

        # Folded-cuff mid-calf brown leather boot top collar (Z = 31.5..37.2 cm)
        leather.add_lofted_tube_ue(
            [
                ((sign * 12.0, 2.8, 31.5), 7.5, 7.8, calf_b, calf_b, 0.0),
                ((sign * 12.0, 2.9, 34.5), 7.9, 8.2, calf_b, calf_b, 0.0),
                ((sign * 12.0, 2.9, 37.2), 7.4, 7.7, calf_b, calf_b, 0.0),
            ],
            sides=12,
            cap_bottom=True,
            cap_top=True,
        )
        # Mid-calf leather boot shaft (Z = 9.5..33.0 cm)
        leather.add_lofted_tube_ue(
            [
                ((sign * 12.0, 2.9, 33.0), 6.9, 7.1, calf_b, calf_b, 0.0),
                ((sign * 12.0, 3.3, 24.0), 6.3, 6.6, calf_b, calf_b, 0.0),
                ((sign * 12.0, 3.7, 15.0), 5.7, 6.1, calf_b, foot_b, 0.25),
                ((sign * 12.0, 4.0, 9.5), 5.8, 6.5, foot_b, calf_b, 0.35),
            ],
            sides=12,
            cap_bottom=True,
            cap_top=True,
        )
        # Boot cuff decorative outer buckle + ankle & instep leather buckle straps
        leather.add_oriented_box_ue(
            (sign * 19.6, 3.0, 33.8),
            (1.0, 0.0, 0.0),
            (0.0, 1.0, 0.0),
            (0.0, 0.0, 1.0),
            0.9,
            1.6,
            1.6,
            calf_b,
        )
        leather.add_oriented_box_ue(
            (sign * 12.0, 4.0, 12.4),
            (1.0, 0.0, 0.0),
            (0.0, 1.0, 0.0),
            (0.0, 0.0, 1.0),
            6.2,
            6.6,
            1.3,
            foot_b,
            calf_b,
            0.45,
        )
        leather.add_oriented_box_ue(
            (sign * 18.4, 4.0, 12.4),
            (1.0, 0.0, 0.0),
            (0.0, 1.0, 0.0),
            (0.0, 0.0, 1.0),
            0.9,
            1.6,
            1.6,
            foot_b,
            calf_b,
            0.45,
        )
        leather.add_oriented_box_ue(
            (sign * 12.0, 11.2, 7.6),
            (1.0, 0.0, 0.0),
            (0.0, 0.90, -0.44),
            (0.0, 0.44, 0.90),
            5.6,
            2.2,
            1.4,
            foot_b,
        )
        # Sculpted boot vamp, heel, toe box & flat soles touching Z = 0.0 cm
        leather.add_tapered_box_ue((sign * 12.0, 5.2, 2.6), 7.6, 5.6, 8.2, 5.3, 7.2, foot_b)
        leather.add_tapered_box_ue((sign * 12.0, 14.2, 2.6), 5.6, 5.3, 5.6, 4.2, 4.0, foot_b)
        leather.add_oriented_box_ue(
            (sign * 12.0, 19.2, 4.6),
            (1.0, 0.0, 0.0),
            (0.0, 0.92, -0.39),
            (0.0, 0.39, 0.92),
            4.0,
            2.2,
            1.8,
            foot_b,
        )
        # Thick flat boot soles touching Z = 0.0 cm
        leather.add_tapered_box_ue((sign * 12.0, 2.0, 0.0), 2.8, 5.8, 5.6, 5.7, 5.4, foot_b)
        leather.add_tapered_box_ue((sign * 12.0, 13.0, 0.0), 2.6, 5.7, 8.6, 5.4, 8.0, foot_b)

    return multi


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


def _pack_mesh_primitive(writer: GlbWriter, mb: MeshBuilder, material_index: int = 0) -> dict:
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
        ("Dart", "SKM_Dart", build_humanoid_skeleton_ue, build_dart_mesh, HUMANOID_CUES),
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
