"""Integrity tests for Seles 3D environment GLBs and 2K PBR textures."""
from __future__ import annotations

import os
import struct
import sys
import unittest

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, SCRIPT_DIR)

from test_synth_battle_skeletal import parse_glb, read_accessor  # noqa: E402

SELES_DIR = os.path.normpath(os.path.join(SCRIPT_DIR, "..", "SourceArt", "Seles"))
MESH_DIR = os.path.join(SELES_DIR, "Meshes")
TEX_DIR = os.path.join(SELES_DIR, "Textures")

WORLD_MESH_SPECS: dict[str, tuple[int, int, int]] = {
    # name -> (min_tris, max_tris, expected_slots)
    "SM_Seles_Terrain": (12000, 90000, 4),
    "SM_Seles_CreekWater": (80, 6000, 1),
    "SM_Seles_PineTree": (200, 6000, 2),
    "SM_Seles_AutumnTree": (200, 8000, 2),
    "SM_Seles_FenceSplitRail": (40, 2000, 1),
    "SM_Seles_FencePalisade": (60, 2500, 1),
    "SM_Seles_StoneWall": (40, 2500, 1),
    "SM_Seles_Gravestone": (40, 2500, 1),
    "SM_Seles_TrainingDummy": (80, 3500, 1),
    "SM_Seles_VillageClutter": (80, 4500, 1),
}

WORLD_TEX_PREFIXES = (
    "T_Seles_Grass",
    "T_Seles_DirtRoad",
    "T_Seles_Cobble",
    "T_Seles_ScorchedAsh",
    "T_Seles_Wood",
    "T_Seles_Stone",
    "T_Seles_FoliagePine",
    "T_Seles_FoliageAutumn",
)

HERO_MESH_SPECS: dict[str, tuple[int, int, float, float, str]] = {
    # name -> (min_tris, max_tris, min_height_m, max_height_m, expected_material)
    "SM_Seles_ManorHouse": (8000, 30000, 7.5, 11.5, "M_Seles_Manor"),
    "SM_Seles_CottageIntact": (6000, 22000, 4.8, 7.8, "M_Seles_CottageIntact"),
    "SM_Seles_CottageBurned": (6000, 24000, 4.2, 7.5, "M_Seles_CottageBurned"),
    "SM_Seles_Well": (2500, 14000, 2.6, 4.2, "M_Seles_Well"),
    "SM_Seles_AncientTree": (6000, 26000, 9.5, 14.5, "M_Seles_AncientTree"),
    "SM_Seles_Footbridge": (1500, 12000, 0.4, 2.2, "M_Seles_Footbridge"),
    "SM_Seles_TimberGate": (1500, 12000, 3.4, 5.6, "M_Seles_TimberGate"),
}

HERO_TEX_PREFIXES = (
    "T_Seles_Manor",
    "T_Seles_CottageIntact",
    "T_Seles_CottageBurned",
    "T_Seles_Well",
    "T_Seles_AncientTree",
    "T_Seles_Footbridge",
    "T_Seles_TimberGate",
)


def read_png_dimensions(path: str) -> tuple[int, int]:
    with open(path, "rb") as f:
        header = f.read(24)
    if len(header) < 24 or header[:8] != b"\x89PNG\r\n\x1a\n" or header[12:16] != b"IHDR":
        raise AssertionError(f"Invalid PNG header: {path}")
    return struct.unpack(">II", header[16:24])


def inspect_static_glb(path: str) -> dict:
    gltf, blob = parse_glb(path)
    assert "skins" not in gltf, f"{path} should be a StaticMesh without skins"
    prims = gltf["meshes"][0]["primitives"]
    total_tris = 0
    min_pt = [1e9, 1e9, 1e9]
    max_pt = [-1e9, -1e9, -1e9]
    inverted = 0
    for prim in prims:
        positions = read_accessor(gltf, blob, prim["attributes"]["POSITION"])
        normals = read_accessor(gltf, blob, prim["attributes"]["NORMAL"])
        uvs = read_accessor(gltf, blob, prim["attributes"]["TEXCOORD_0"])
        indices = read_accessor(gltf, blob, prim["indices"])
        assert len(uvs) == len(positions), f"{path} UV count mismatch"
        total_tris += len(indices) // 3
        for p in positions:
            for k in range(3):
                min_pt[k] = min(min_pt[k], p[k])
                max_pt[k] = max(max_pt[k], p[k])
        step = max(1, (len(indices) // 3) // 250) * 3
        for t in range(0, len(indices), step):
            p0, p1, p2 = positions[indices[t]], positions[indices[t + 1]], positions[indices[t + 2]]
            e1 = (p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2])
            e2 = (p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2])
            cx = e1[1] * e2[2] - e1[2] * e2[1]
            cy = e1[2] * e2[0] - e1[0] * e2[2]
            cz = e1[0] * e2[1] - e1[1] * e2[0]
            n = normals[indices[t]]
            if cx * n[0] + cy * n[1] + cz * n[2] < -1e-6:
                inverted += 1
    materials = gltf.get("materials", [])
    mat_names = [
        materials[p["material"]].get("name", "") if "material" in p and p["material"] < len(materials) else ""
        for p in prims
    ]
    return {
        "slots": len(prims),
        "material_names": mat_names,
        "tris": total_tris,
        "min_gltf": tuple(min_pt),
        "max_gltf": tuple(max_pt),
        "inverted_samples": inverted,
    }


class TestSelesAssets(unittest.TestCase):
    def test_concept_blueprint_staged(self) -> None:
        self.assertTrue(os.path.isfile(os.path.join(SELES_DIR, "Concept", "Seles_Overview_Concept.jpg")))

    def test_world_and_modular_meshes(self) -> None:
        for name, (min_t, max_t, slots) in WORLD_MESH_SPECS.items():
            path = os.path.join(MESH_DIR, f"{name}.glb")
            self.assertTrue(os.path.isfile(path), f"Missing {path}")
            info = inspect_static_glb(path)
            self.assertEqual(info["slots"], slots, f"{name} slot count mismatch")
            self.assertGreaterEqual(info["tris"], min_t, f"{name} too few tris: {info['tris']}")
            self.assertLessEqual(info["tris"], max_t, f"{name} too many tris: {info['tris']}")
            self.assertLessEqual(info["inverted_samples"], 2, f"{name} has inverted normals")
            if name not in ("SM_Seles_Terrain", "SM_Seles_CreekWater"):
                self.assertGreaterEqual(info["min_gltf"][1], -0.15, f"{name} sunk below Z=0: {info['min_gltf']}")
                self.assertLessEqual(info["min_gltf"][1], 0.08, f"{name} floating above Z=0: {info['min_gltf']}")

    def test_world_pbr_textures_present(self) -> None:
        for prefix in WORLD_TEX_PREFIXES:
            for suffix in ("BC", "N", "ORM"):
                p = os.path.join(TEX_DIR, f"{prefix}_{suffix}.png")
                self.assertTrue(os.path.isfile(p), f"Missing texture {p}")
                self.assertGreater(os.path.getsize(p), 4096, f"Suspiciously small texture {p}")

    def test_hero_landmark_meshes_and_textures(self) -> None:
        for name, (min_t, max_t, min_h, max_h, expected_mat) in HERO_MESH_SPECS.items():
            path = os.path.join(MESH_DIR, f"{name}.glb")
            self.assertTrue(os.path.isfile(path), f"Missing {path}")
            info = inspect_static_glb(path)
            self.assertEqual(info["slots"], 1, f"{name} expected 1 material slot, got {info['slots']}")
            self.assertEqual(
                info["material_names"],
                [expected_mat],
                f"{name} material slot name mismatch: {info['material_names']}",
            )
            self.assertGreaterEqual(info["tris"], min_t, f"{name} too few tris: {info['tris']}")
            self.assertLessEqual(info["tris"], max_t, f"{name} too many tris: {info['tris']}")
            self.assertLessEqual(info["inverted_samples"], 2, f"{name} has inverted normals: {info['inverted_samples']}")
            self.assertGreaterEqual(info["min_gltf"][1], -0.15, f"{name} sunk below Z=0: {info['min_gltf']}")
            self.assertLessEqual(info["min_gltf"][1], 0.08, f"{name} floating above Z=0: {info['min_gltf']}")
            height_m = info["max_gltf"][1] - info["min_gltf"][1]
            self.assertGreaterEqual(height_m, min_h, f"{name} height {height_m:.2f}m < {min_h}m")
            self.assertLessEqual(height_m, max_h, f"{name} height {height_m:.2f}m > {max_h}m")
            if name == "SM_Seles_Footbridge":
                span_x = info["max_gltf"][0] - info["min_gltf"][0]
                span_y = info["max_gltf"][2] - info["min_gltf"][2]
                self.assertGreaterEqual(span_x, 4.8, f"Footbridge length along X {span_x:.2f}m < 4.8m")
                self.assertGreaterEqual(span_y, 2.2, f"Footbridge width along Y {span_y:.2f}m < 2.2m")

        for prefix in HERO_TEX_PREFIXES:
            for suffix in ("BC", "N", "ORM"):
                p = os.path.join(TEX_DIR, f"{prefix}_{suffix}.png")
                self.assertTrue(os.path.isfile(p), f"Missing hero texture {p}")
                self.assertGreater(os.path.getsize(p), 16384, f"Suspiciously small hero texture {p}")
                self.assertEqual(read_png_dimensions(p), (2048, 2048), f"{p} is not 2048x2048")

    def test_timber_gate_has_walkable_opening(self) -> None:
        path = os.path.join(MESH_DIR, "SM_Seles_TimberGate.glb")
        self.assertTrue(os.path.isfile(path), f"Missing {path}")
        gltf, blob = parse_glb(path)
        prim = gltf["meshes"][0]["primitives"][0]
        positions = read_accessor(gltf, blob, prim["attributes"]["POSITION"])
        indices = read_accessor(gltf, blob, prim["indices"])

        xs = [p[0] for p in positions]
        width_m = max(xs) - min(xs)
        self.assertGreaterEqual(width_m, 3.8, f"TimberGate X width {width_m:.2f}m < 3.8m")

        # Archway opens along Blender Y (glTF Z), so central |X| < 1.60m for Z_bl (glTF Y) in [0.30, 3.00]m must be clear (>= 3.2m x >= 3.0m passage)
        blocking_tris = 0
        for t in range(0, len(indices), 3):
            tri_pts = (positions[indices[t]], positions[indices[t + 1]], positions[indices[t + 2]])
            tri_min_x = min(p[0] for p in tri_pts)
            tri_max_x = max(p[0] for p in tri_pts)
            tri_min_z = min(p[1] for p in tri_pts)
            tri_max_z = max(p[1] for p in tri_pts)
            if tri_max_x > -1.60 and tri_min_x < 1.60 and tri_max_z > 0.30 and tri_min_z < 3.00:
                blocking_tris += 1
        self.assertEqual(blocking_tris, 0, f"TimberGate center arch has {blocking_tris} blocking triangles")


if __name__ == "__main__":
    unittest.main()
