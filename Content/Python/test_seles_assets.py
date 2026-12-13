"""Integrity tests for Seles 3D environment GLBs and 2K PBR textures."""
from __future__ import annotations

import os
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
    return {
        "slots": len(prims),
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


if __name__ == "__main__":
    unittest.main()
