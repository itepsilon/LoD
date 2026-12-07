"""Deterministic pure-Python glTF 2.0 (.glb) architectural kit synthesizer for Ascendant's Shattered Astral Sanctum.

Coordinate convention verified against UE 5.8 Interchange GLTFCore ConversionUtilities.h:
  ConvertVec3(gltf) = (gltf.x, gltf.z, gltf.y) * 100
  => ue_cm_to_gltf_m(ux, uy, uz) = (ux / 100.0, uz / 100.0, uy / 100.0)
"""

from __future__ import annotations

import json
import math
import os
import struct

ARENA_MESH_KEYS: tuple[str, ...] = (
    "SM_Arena_Dais",
    "SM_Arena_RuneRing",
    "SM_Arena_Column",
    "SM_Arena_BrokenArch",
    "SM_Arena_Balustrade",
    "SM_Arena_Brazier",
    "SM_Arena_Monolith",
)

TWO_MATERIAL_MESH_KEYS: frozenset[str] = frozenset(
    {
        "SM_Arena_Brazier",
        "SM_Arena_Monolith",
    }
)


def ue_cm_to_gltf_m(p: tuple[float, float, float]) -> tuple[float, float, float]:
    return (p[0] / 100.0, p[2] / 100.0, p[1] / 100.0)


def ue_dir_to_gltf(d: tuple[float, float, float]) -> tuple[float, float, float]:
    gx, gy, gz = d[0], d[2], d[1]
    mag = math.sqrt(gx * gx + gy * gy + gz * gz)
    if mag < 1e-8:
        return (0.0, 1.0, 0.0)
    return (gx / mag, gy / mag, gz / mag)


class ArchMeshBuilder:
    """Outward-CCW static mesh primitive builder in UE centimeter coordinates."""

    def __init__(self) -> None:
        self.positions: list[tuple[float, float, float]] = []
        self.normals: list[tuple[float, float, float]] = []
        self.uvs: list[tuple[float, float]] = []
        self.indices: list[int] = []

    def add_face_ue(
        self,
        verts_ue: list[tuple[float, float, float]],
        outward_dir_ue: tuple[float, float, float],
        uv_scale: float = 0.005,
    ) -> None:
        pts = [ue_cm_to_gltf_m(v) for v in verts_ue]
        hint_norm = ue_dir_to_gltf(outward_dir_ue)
        ax, ay, az = abs(outward_dir_ue[0]), abs(outward_dir_ue[1]), abs(outward_dir_ue[2])

        def calc_uv(v_ue: tuple[float, float, float]) -> tuple[float, float]:
            if az >= ax and az >= ay:
                return (v_ue[0] * uv_scale, v_ue[1] * uv_scale)
            if ax >= ay:
                return (v_ue[1] * uv_scale, v_ue[2] * uv_scale)
            return (v_ue[0] * uv_scale, v_ue[2] * uv_scale)

        tris = [(0, 1, 2)] if len(pts) == 3 else [(0, 1, 2), (0, 2, 3)]
        for a, b, c in tris:
            p0, p1, p2 = pts[a], pts[b], pts[c]
            e1 = (p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2])
            e2 = (p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2])
            cx = e1[1] * e2[2] - e1[2] * e2[1]
            cy = e1[2] * e2[0] - e1[0] * e2[2]
            cz = e1[0] * e2[1] - e1[1] * e2[0]
            if cx * hint_norm[0] + cy * hint_norm[1] + cz * hint_norm[2] < 0.0:
                b, c = c, b
                cx, cy, cz = -cx, -cy, -cz
            mag = math.sqrt(cx * cx + cy * cy + cz * cz)
            tri_norm = hint_norm if mag < 1e-12 else (cx / mag, cy / mag, cz / mag)
            base = len(self.positions)
            for idx in (a, b, c):
                self.positions.append(pts[idx])
                self.normals.append(tri_norm)
                self.uvs.append(calc_uv(verts_ue[idx]))
            self.indices.extend([base, base + 1, base + 2])

    def add_tapered_box_ue(
        self,
        center_bottom_ue: tuple[float, float, float],
        height_z: float,
        bot_hx: float,
        bot_hy: float,
        top_hx: float,
        top_hy: float,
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

        self.add_face_ue([b0, b1, b2, b3], (0.0, 0.0, -1.0))
        self.add_face_ue([t0, t3, t2, t1], (0.0, 0.0, 1.0))
        self.add_face_ue([b3, b2, t2, t3], (0.0, 1.0, height_z * 0.02))
        self.add_face_ue([b1, b0, t0, t1], (0.0, -1.0, height_z * 0.02))
        self.add_face_ue([b2, b1, t1, t2], (1.0, 0.0, height_z * 0.02))
        self.add_face_ue([b0, b3, t3, t0], (-1.0, 0.0, height_z * 0.02))

    def add_prism_frustum_ue(
        self,
        sides: int,
        z_bot: float,
        z_top: float,
        r_bot: float,
        r_top: float,
        phase_rad: float = 0.0,
        cap_bottom: bool = True,
        cap_top: bool = True,
        top_z_mod_fn=None,
    ) -> None:
        bot_ring: list[tuple[float, float, float]] = []
        top_ring: list[tuple[float, float, float]] = []
        for i in range(sides):
            ang = phase_rad + (2.0 * math.pi * i) / sides
            c, s = math.cos(ang), math.sin(ang)
            zt = z_top if top_z_mod_fn is None else top_z_mod_fn(i, ang, z_top)
            bot_ring.append((c * r_bot, s * r_bot, z_bot))
            top_ring.append((c * r_top, s * r_top, zt))

        slope_z = (r_bot - r_top) * 0.35
        for i in range(sides):
            j = (i + 1) % sides
            mid_x = (bot_ring[i][0] + bot_ring[j][0]) * 0.5
            mid_y = (bot_ring[i][1] + bot_ring[j][1]) * 0.5
            self.add_face_ue([bot_ring[i], bot_ring[j], top_ring[j], top_ring[i]], (mid_x, mid_y, slope_z))
            if cap_top:
                self.add_face_ue([(0.0, 0.0, z_top), top_ring[i], top_ring[j]], (0.0, 0.0, 1.0))
            if cap_bottom:
                self.add_face_ue([(0.0, 0.0, z_bot), bot_ring[j], bot_ring[i]], (0.0, 0.0, -1.0))

    def add_annulus_ring_ue(
        self,
        sides: int,
        z_bot: float,
        z_top: float,
        r_inner: float,
        r_outer: float,
    ) -> None:
        for i in range(sides):
            a0 = (2.0 * math.pi * i) / sides
            a1 = (2.0 * math.pi * (i + 1)) / sides
            c0, s0 = math.cos(a0), math.sin(a0)
            c1, s1 = math.cos(a1), math.sin(a1)
            am = 0.5 * (a0 + a1)
            cm, sm = math.cos(am), math.sin(am)

            ib0, ib1 = (c0 * r_inner, s0 * r_inner, z_bot), (c1 * r_inner, s1 * r_inner, z_bot)
            it0, it1 = (c0 * r_inner, s0 * r_inner, z_top), (c1 * r_inner, s1 * r_inner, z_top)
            ob0, ob1 = (c0 * r_outer, s0 * r_outer, z_bot), (c1 * r_outer, s1 * r_outer, z_bot)
            ot0, ot1 = (c0 * r_outer, s0 * r_outer, z_top), (c1 * r_outer, s1 * r_outer, z_top)

            self.add_face_ue([it0, ot0, ot1, it1], (0.0, 0.0, 1.0))
            self.add_face_ue([ib0, ib1, ob1, ob0], (0.0, 0.0, -1.0))
            self.add_face_ue([ob0, ob1, ot1, ot0], (cm, sm, 0.0))
            self.add_face_ue([ib1, ib0, it0, it1], (-cm, -sm, 0.0))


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
        json_bytes += b" " * ((-len(json_bytes)) % 4)

        total_len = 12 + 8 + len(json_bytes) + 8 + len(self.bin_data)
        header = struct.pack("<III", 0x46546C67, 2, total_len)
        json_chunk = struct.pack("<II", len(json_bytes), 0x4E4F534A) + json_bytes
        bin_chunk = struct.pack("<II", len(self.bin_data), 0x004E4942) + bytes(self.bin_data)

        os.makedirs(os.path.dirname(os.path.abspath(out_path)), exist_ok=True)
        with open(out_path, "wb") as f:
            f.write(header)
            f.write(json_chunk)
            f.write(bin_chunk)


def _pack_primitive(writer: GlbWriter, mb: ArchMeshBuilder, mat_index: int) -> dict:
    pos_bytes = b"".join(struct.pack("<3f", *p) for p in mb.positions)
    min_p = [min(p[i] for p in mb.positions) for i in range(3)]
    max_p = [max(p[i] for p in mb.positions) for i in range(3)]
    pos_acc = writer.add_accessor(pos_bytes, 5126, len(mb.positions), "VEC3", target=34962, min_vals=min_p, max_vals=max_p)

    nrm_bytes = b"".join(struct.pack("<3f", *n) for n in mb.normals)
    nrm_acc = writer.add_accessor(nrm_bytes, 5126, len(mb.normals), "VEC3", target=34962)

    uv_bytes = b"".join(struct.pack("<2f", *u) for u in mb.uvs)
    uv_acc = writer.add_accessor(uv_bytes, 5126, len(mb.uvs), "VEC2", target=34962)

    if len(mb.positions) <= 65535:
        idx_bytes = b"".join(struct.pack("<H", idx) for idx in mb.indices)
        idx_acc = writer.add_accessor(idx_bytes, 5123, len(mb.indices), "SCALAR", target=34963)
    else:
        idx_bytes = b"".join(struct.pack("<I", idx) for idx in mb.indices)
        idx_acc = writer.add_accessor(idx_bytes, 5125, len(mb.indices), "SCALAR", target=34963)

    return {
        "attributes": {"POSITION": pos_acc, "NORMAL": nrm_acc, "TEXCOORD_0": uv_acc},
        "indices": idx_acc,
        "material": mat_index,
    }


def export_arch_glb(out_path: str, mesh_name: str, builders: list[tuple[str, ArchMeshBuilder]]) -> None:
    writer = GlbWriter()
    primitives: list[dict] = []
    materials: list[dict] = []
    for mat_idx, (mat_name, mb) in enumerate(builders):
        primitives.append(_pack_primitive(writer, mb, mat_idx))
        materials.append(
            {
                "name": mat_name,
                "pbrMetallicRoughness": {
                    "baseColorFactor": [0.52, 0.55, 0.62, 1.0],
                    "metallicFactor": 0.15,
                    "roughnessFactor": 0.65,
                },
            }
        )
    gltf_doc = {
        "asset": {"version": "2.0", "generator": "Ascendant synth_battle_arena"},
        "scene": 0,
        "scenes": [{"name": mesh_name, "nodes": [0]}],
        "nodes": [{"name": mesh_name, "mesh": 0}],
        "materials": materials,
        "meshes": [{"name": mesh_name, "primitives": primitives}],
    }
    writer.write_glb(out_path, gltf_doc)


def build_dais() -> list[tuple[str, ArchMeshBuilder]]:
    """Stepped 16-sided sanctum fighting dais with exact Z = 0.0 top deck and 3 descending stone tiers."""
    stone = ArchMeshBuilder()
    phase = math.pi / 16.0
    stone.add_prism_frustum_ue(16, -24.0, 0.0, 1455.0, 1425.0, phase_rad=phase, cap_bottom=False, cap_top=True)
    stone.add_prism_frustum_ue(16, -54.0, -24.0, 1545.0, 1515.0, phase_rad=phase, cap_bottom=False, cap_top=True)
    stone.add_prism_frustum_ue(16, -86.0, -54.0, 1635.0, 1605.0, phase_rad=phase, cap_bottom=True, cap_top=True)
    return [("M_Arena_Stone", stone)]


def build_rune_ring() -> list[tuple[str, ArchMeshBuilder]]:
    """Concentric inlaid astrolabe rune rings + 8 cardinal pointer wedges (embedded -0.6 cm so Z=+0.5 sits flush)."""
    rune = ArchMeshBuilder()
    rune.add_annulus_ring_ue(48, -0.6, 1.4, 620.0, 652.0)
    rune.add_annulus_ring_ue(48, -0.6, 1.4, 848.0, 882.0)
    rune.add_annulus_ring_ue(32, -0.6, 1.2, 240.0, 266.0)
    for k in range(8):
        ang = (2.0 * math.pi * k) / 8.0
        c, s = math.cos(ang), math.sin(ang)
        tx, ty = -s, c
        r0, r1 = 656.0, 844.0
        hw0, hw1 = 18.0, 7.0
        z0, z1 = -0.6, 1.6
        b0 = (c * r0 - tx * hw0, s * r0 - ty * hw0, z0)
        b1 = (c * r1 - tx * hw1, s * r1 - ty * hw1, z0)
        b2 = (c * r1 + tx * hw1, s * r1 + ty * hw1, z0)
        b3 = (c * r0 + tx * hw0, s * r0 + ty * hw0, z0)
        t0 = (b0[0], b0[1], z1)
        t1 = (b1[0], b1[1], z1)
        t2 = (b2[0], b2[1], z1)
        t3 = (b3[0], b3[1], z1)
        rune.add_face_ue([t0, t1, t2, t3], (0.0, 0.0, 1.0))
        rune.add_face_ue([b0, b3, b2, b1], (0.0, 0.0, -1.0))
        rune.add_face_ue([b0, b1, t1, t0], (-tx, -ty, 0.0))
        rune.add_face_ue([b2, b3, t3, t2], (tx, ty, 0.0))
        rune.add_face_ue([b1, b2, t2, t1], (c, s, 0.0))
        rune.add_face_ue([b3, b0, t0, t3], (-c, -s, 0.0))
    return [("M_Arena_RuneEmissive", rune)]


def build_column() -> list[tuple[str, ArchMeshBuilder]]:
    """12-flute sanctum column (486 cm tall) with stepped plinth, fluted shaft, capital, and weathered crown."""
    stone = ArchMeshBuilder()
    stone.add_tapered_box_ue((0.0, 0.0, 0.0), 28.0, 74.0, 74.0, 70.0, 70.0)
    stone.add_prism_frustum_ue(12, 28.0, 56.0, 66.0, 58.0, cap_bottom=False, cap_top=True)

    sides = 24
    z_levels = [56.0, 175.0, 295.0, 412.0]
    tapers = [1.0, 0.96, 0.92, 0.88]
    rings: list[list[tuple[float, float, float]]] = []
    for z_val, tap in zip(z_levels, tapers):
        ring: list[tuple[float, float, float]] = []
        for i in range(sides):
            ang = (2.0 * math.pi * i) / sides
            rad = (54.0 if (i % 2 == 0) else 45.5) * tap
            ring.append((math.cos(ang) * rad, math.sin(ang) * rad, z_val))
        rings.append(ring)

    for seg in range(len(rings) - 1):
        rb, rt = rings[seg], rings[seg + 1]
        for i in range(sides):
            j = (i + 1) % sides
            mx = 0.5 * (rb[i][0] + rb[j][0])
            my = 0.5 * (rb[i][1] + rb[j][1])
            stone.add_face_ue([rb[i], rb[j], rt[j], rt[i]], (mx, my, 4.0))

    stone.add_prism_frustum_ue(12, 412.0, 438.0, 50.0, 68.0, cap_bottom=True, cap_top=True)
    stone.add_tapered_box_ue((0.0, 0.0, 438.0), 24.0, 72.0, 72.0, 74.0, 74.0)
    stone.add_prism_frustum_ue(
        8,
        462.0,
        486.0,
        58.0,
        46.0,
        cap_bottom=False,
        cap_top=True,
        top_z_mod_fn=lambda idx, _a, zt: zt - (14.0 if idx in (2, 3, 4) else (6.0 if idx in (1, 5) else 0.0)),
    )
    return [("M_Arena_Stone", stone)]


def build_broken_arch() -> list[tuple[str, ArchMeshBuilder]]:
    """Fractured entablature & arch springer pair spanning 680 cm along local X with a shattered center gap."""
    stone = ArchMeshBuilder()
    for sign in (-1.0, 1.0):
        stone.add_tapered_box_ue((sign * 270.0, 0.0, -36.0), 46.0, 72.0, 46.0, 68.0, 44.0)
        stone.add_tapered_box_ue((sign * 215.0, 0.0, 10.0), 44.0, 118.0, 42.0, 108.0, 40.0)
        stone.add_tapered_box_ue((sign * 145.0, 0.0, 42.0), 36.0, 76.0, 38.0, 58.0, 34.0)
    return [("M_Arena_TrimGold", stone)]


def build_balustrade() -> list[tuple[str, ArchMeshBuilder]]:
    """Low carved sanctum parapet curb (340 cm long, 78 cm tall — strictly <= 85 cm camera floor budget)."""
    stone = ArchMeshBuilder()
    stone.add_tapered_box_ue((0.0, 0.0, 0.0), 18.0, 170.0, 24.0, 166.0, 21.0)
    for bx in (-136.0, -68.0, 0.0, 68.0, 136.0):
        stone.add_tapered_box_ue((bx, 0.0, 18.0), 42.0, 14.0, 14.0, 11.0, 11.0)
    stone.add_tapered_box_ue((0.0, 0.0, 60.0), 18.0, 172.0, 25.0, 164.0, 19.0)
    return [("M_Arena_Stone", stone)]


def build_brazier() -> list[tuple[str, ArchMeshBuilder]]:
    """Carved stone fire-bowl pedestal (slot 0) + glowing faceted ember crystal core (slot 1)."""
    stone = ArchMeshBuilder()
    stone.add_prism_frustum_ue(8, 0.0, 24.0, 52.0, 42.0, cap_bottom=True, cap_top=True)
    stone.add_prism_frustum_ue(8, 24.0, 92.0, 30.0, 24.0, cap_bottom=False, cap_top=False)
    stone.add_prism_frustum_ue(10, 92.0, 132.0, 28.0, 58.0, cap_bottom=True, cap_top=True)

    ember = ArchMeshBuilder()
    ember.add_prism_frustum_ue(8, 126.0, 144.0, 42.0, 28.0, cap_bottom=True, cap_top=False)
    ember.add_prism_frustum_ue(8, 144.0, 158.0, 28.0, 6.0, cap_bottom=False, cap_top=True)
    return [("M_Arena_Stone", stone), ("M_Arena_RuneEmissive", ember)]


def _monolith_shaft_radius_at_z(z: float) -> float:
    return 58.0 + (48.0 - 58.0) * ((z - (-110.0)) / 215.0)


def build_monolith() -> list[tuple[str, ArchMeshBuilder]]:
    """Levitating faceted crystal-stone obelisk shard (360 cm tall, slot 0) + inlaid rune strip (slot 1)."""
    stone = ArchMeshBuilder()
    stone.add_prism_frustum_ue(6, -180.0, -110.0, 10.0, 58.0, cap_bottom=True, cap_top=False)
    stone.add_prism_frustum_ue(6, -110.0, 105.0, 58.0, 48.0, cap_bottom=False, cap_top=False)
    stone.add_prism_frustum_ue(6, 105.0, 180.0, 48.0, 8.0, cap_bottom=False, cap_top=True)

    rune = ArchMeshBuilder()
    for sign in (-1.0, 1.0):
        for cz in (-75.0, -10.0, 55.0):
            cx = sign * (_monolith_shaft_radius_at_z(cz + 21.0) + 1.5)
            rune.add_tapered_box_ue((cx, 0.0, cz), 42.0, 4.5, 11.0, 3.5, 7.0)
    return [("M_Arena_Stone", stone), ("M_Arena_RuneEmissive", rune)]


def generate_all(output_dir: str) -> dict[str, str]:
    abs_dir = os.path.abspath(output_dir)
    os.makedirs(abs_dir, exist_ok=True)
    recipes = {
        "SM_Arena_Dais": build_dais,
        "SM_Arena_RuneRing": build_rune_ring,
        "SM_Arena_Column": build_column,
        "SM_Arena_BrokenArch": build_broken_arch,
        "SM_Arena_Balustrade": build_balustrade,
        "SM_Arena_Brazier": build_brazier,
        "SM_Arena_Monolith": build_monolith,
    }
    out_paths: dict[str, str] = {}
    for key in ARENA_MESH_KEYS:
        glb_path = os.path.join(abs_dir, f"{key}.glb")
        export_arch_glb(glb_path, key, recipes[key]())
        out_paths[key] = glb_path
    return out_paths


if __name__ == "__main__":
    import sys as _sys

    target = _sys.argv[1] if len(_sys.argv) > 1 else os.path.join(os.getcwd(), "Intermediate", "ArenaSeed")
    generated = generate_all(target)
    for k, p in generated.items():
        print(f"{k}: {p}")
