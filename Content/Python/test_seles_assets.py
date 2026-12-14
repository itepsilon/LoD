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

WORLD_MESH_SPECS: dict[str, tuple[int, int, int, tuple[str, ...]]] = {
    # name -> (min_tris, max_tris, expected_slots, expected_materials)
    "SM_Seles_Terrain": (40000, 95000, 1, ("M_Seles_TerrainMaster",)),
    "SM_Seles_CreekWater": (80, 6000, 1, ("M_Seles_Water",)),
    "SM_Seles_VistaRing": (4000, 32000, 1, ("M_Seles_VistaMountains",)),
    "SM_Seles_FenceSplitRail": (40, 2000, 1, ("M_Seles_Wood",)),
    "SM_Seles_FencePalisade": (60, 2500, 1, ("M_Seles_Wood",)),
    "SM_Seles_Gravestone": (40, 2500, 1, ("M_Seles_Stone",)),
    "SM_Seles_TrainingDummy": (80, 3500, 1, ("M_Seles_Wood",)),
}

WORLD_TEX_PREFIXES = (
    "T_Seles_Grass",
    "T_Seles_DirtRoad",
    "T_Seles_Cobble",
    "T_Seles_ScorchedAsh",
    "T_Seles_CliffRock",
    "T_Seles_Wood",
    "T_Seles_Stone",
    "T_Seles_FoliagePine",
    "T_Seles_FoliageAutumn",
)

DRESSING_VFX_MESH_SPECS: dict[str, tuple[int, int, str]] = {
    "SM_Seles_SmokePlume": (120, 4000, "M_Seles_SmokePlume"),
    "SM_Seles_FireFlames": (60, 2500, "M_Seles_FireFlame"),
    "SM_Seles_EmberCloud": (80, 2500, "M_Seles_Embers"),
    "SM_Seles_StardustGlint": (8, 500, "M_Seles_Stardust"),
    "SM_Seles_GrassTuft": (24, 900, "M_Seles_FoliageGrass"),
    "SM_Seles_FernBush": (60, 1800, "M_Seles_FoliageFern"),
    "SM_Seles_CharredDebris": (60, 2500, "M_Seles_CharredWood"),
    "SM_Seles_ArcheryTarget": (80, 2500, "M_Seles_ArcheryTarget"),
    "SM_Seles_WeaponRack": (80, 3000, "M_Seles_Wood"),
    "SM_Seles_LogPile": (100, 3500, "M_Seles_Wood"),
    "SM_Seles_PorchLantern": (60, 2500, "M_Seles_Lantern"),
    "SM_Seles_CreekReeds": (40, 2200, "M_Seles_CreekReeds"),
    "SM_Seles_SteppingStone": (24, 900, "M_Seles_Stone"),
    "SM_Seles_FallenLeaves": (24, 1400, "M_Seles_FallenLeaves"),
    "SM_Seles_Waterfall": (80, 3000, "M_Seles_Waterfall"),
}

DRESSING_TEX_PREFIXES = (
    "T_Seles_FoliageGrass",
    "T_Seles_FoliageFern",
    "T_Seles_CharredWood",
    "T_Seles_ArcheryTarget",
    "T_Seles_Lantern",
    "T_Seles_CreekReeds",
    "T_Seles_FallenLeaves",
)

VERTICAL_V_GRADIENT_MESHES = (
    "SM_Seles_SmokePlume",
    "SM_Seles_FireFlames",
    "SM_Seles_EmberCloud",
    "SM_Seles_GrassTuft",
    "SM_Seles_FernBush",
    "SM_Seles_CreekReeds",
    "SM_Seles_Waterfall",
)

HERO_MESH_SPECS: dict[str, tuple[int, int, float, float, str]] = {
    # name -> (min_tris, max_tris, min_height_m, max_height_m, expected_material)
    "SM_Seles_ManorHouse": (8000, 30000, 7.5, 11.5, "M_Seles_Manor"),
    "SM_Seles_CottageIntact": (6000, 22000, 4.8, 7.8, "M_Seles_CottageIntact"),
    "SM_Seles_CottageShingled": (8000, 22000, 5.2, 7.6, "M_Seles_CottageShingled"),
    "SM_Seles_CottageBurned": (6000, 24000, 4.2, 7.5, "M_Seles_CottageBurned"),
    "SM_Seles_Well": (2500, 14000, 2.6, 4.2, "M_Seles_Well"),
    "SM_Seles_AncientTree": (6000, 26000, 9.5, 14.5, "M_Seles_AncientTree"),
    "SM_Seles_PineTree": (4000, 16000, 8.8, 12.2, "M_Seles_PineTree"),
    "SM_Seles_AutumnTree": (4000, 16000, 7.0, 10.0, "M_Seles_AutumnTree"),
    "SM_Seles_CliffBoulder": (2000, 8000, 2.0, 3.6, "M_Seles_CliffBoulder"),
    "SM_Seles_SavePoint": (3000, 10000, 2.0, 3.2, "M_Seles_SavePoint"),
    "SM_Seles_TreasureChest": (2000, 8000, 0.7, 1.5, "M_Seles_TreasureChest"),
    "SM_Seles_Footbridge": (1500, 12000, 0.4, 2.2, "M_Seles_Footbridge"),
    "SM_Seles_TimberGate": (1500, 12000, 3.4, 5.6, "M_Seles_TimberGate"),
    "SM_Seles_SpruceTree": (4000, 16000, 9.5, 13.0, "M_Seles_SpruceTree"),
    "SM_Seles_VillageClutter": (3000, 14000, 1.3, 2.5, "M_Seles_VillageClutter"),
    "SM_Seles_StoneWall": (2000, 10000, 0.95, 1.75, "M_Seles_StoneWall"),
    "SM_Seles_WildflowerBush": (1500, 9000, 0.70, 1.55, "M_Seles_WildflowerBush"),
}

HERO_TEX_PREFIXES = (
    "T_Seles_Manor",
    "T_Seles_CottageIntact",
    "T_Seles_CottageShingled",
    "T_Seles_CottageBurned",
    "T_Seles_Well",
    "T_Seles_AncientTree",
    "T_Seles_PineTree",
    "T_Seles_AutumnTree",
    "T_Seles_CliffBoulder",
    "T_Seles_SavePoint",
    "T_Seles_TreasureChest",
    "T_Seles_Footbridge",
    "T_Seles_TimberGate",
    "T_Seles_SpruceTree",
    "T_Seles_VillageClutter",
    "T_Seles_StoneWall",
    "T_Seles_WildflowerBush",
)


def read_png_dimensions(path: str) -> tuple[int, int]:
    with open(path, "rb") as f:
        header = f.read(24)
    if len(header) < 24 or header[:8] != b"\x89PNG\r\n\x1a\n" or header[12:16] != b"IHDR":
        raise AssertionError(f"Invalid PNG header: {path}")
    return struct.unpack(">II", header[16:24])


def read_color_accessor(
    gltf: dict, blob: bytes, accessor_idx: int
) -> list[tuple[float, float, float, float]]:
    """Reads glTF COLOR_0 accessor (VEC3/VEC4, FLOAT or normalized UNSIGNED_BYTE/UNSIGNED_SHORT)."""
    acc = gltf["accessors"][accessor_idx]
    bv = gltf["bufferViews"][acc["bufferView"]]
    offset = bv.get("byteOffset", 0) + acc.get("byteOffset", 0)
    count = acc["count"]
    comp_type = acc["componentType"]
    comp_map = {5121: ("B", 255.0), 5123: ("H", 65535.0), 5126: ("f", 1.0)}
    if comp_type not in comp_map:
        raise AssertionError(f"Unsupported COLOR_0 componentType: {comp_type}")
    fmt_char, denom = comp_map[comp_type]
    num_comps = {"VEC3": 3, "VEC4": 4}[acc["type"]]
    elem_fmt = f"<{num_comps}{fmt_char}"
    stride = bv.get("byteStride") or struct.calcsize(elem_fmt)
    scale = (1.0 / denom) if (comp_type != 5126 and acc.get("normalized", True)) else 1.0
    out: list[tuple[float, float, float, float]] = []
    for i in range(count):
        vals = struct.unpack_from(elem_fmt, blob, offset + i * stride)
        if num_comps == 3:
            out.append((vals[0] * scale, vals[1] * scale, vals[2] * scale, 1.0))
        else:
            out.append((vals[0] * scale, vals[1] * scale, vals[2] * scale, vals[3] * scale))
    return out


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
        for name, (min_t, max_t, slots, expected_mats) in WORLD_MESH_SPECS.items():
            path = os.path.join(MESH_DIR, f"{name}.glb")
            self.assertTrue(os.path.isfile(path), f"Missing {path}")
            info = inspect_static_glb(path)
            self.assertEqual(info["slots"], slots, f"{name} slot count mismatch")
            self.assertEqual(
                info["material_names"],
                list(expected_mats),
                f"{name} material slot name mismatch: {info['material_names']}",
            )
            self.assertGreaterEqual(info["tris"], min_t, f"{name} too few tris: {info['tris']}")
            self.assertLessEqual(info["tris"], max_t, f"{name} too many tris: {info['tris']}")
            self.assertLessEqual(info["inverted_samples"], 2, f"{name} has inverted normals")
            if name not in ("SM_Seles_Terrain", "SM_Seles_CreekWater", "SM_Seles_VistaRing"):
                self.assertGreaterEqual(info["min_gltf"][1], -0.15, f"{name} sunk below Z=0: {info['min_gltf']}")
                self.assertLessEqual(info["min_gltf"][1], 0.08, f"{name} floating above Z=0: {info['min_gltf']}")

    def test_vista_ring_has_alpine_horizon_and_vertex_colors(self) -> None:
        path = os.path.join(MESH_DIR, "SM_Seles_VistaRing.glb")
        self.assertTrue(os.path.isfile(path), f"Missing {path}")
        gltf, blob = parse_glb(path)
        prim = gltf["meshes"][0]["primitives"][0]
        self.assertIn("COLOR_0", prim["attributes"], "SM_Seles_VistaRing missing COLOR_0 VistaWeights")
        positions = read_accessor(gltf, blob, prim["attributes"]["POSITION"])
        colors = read_color_accessor(gltf, blob, prim["attributes"]["COLOR_0"])
        xs = [p[0] for p in positions]
        zs = [p[2] for p in positions]
        ys = [p[1] for p in positions]
        self.assertGreaterEqual(max(xs) - min(xs), 620.0, "VistaRing X span < 620 m")
        self.assertGreaterEqual(max(zs) - min(zs), 620.0, "VistaRing Z(UE Y) span < 620 m")
        self.assertGreaterEqual(max(ys), 55.0, "VistaRing peaks too low (< 55 m)")
        self.assertGreater(max(c[0] for c in colors), 0.7, "VistaRing forest channel R missing")
        self.assertGreater(max(c[1] for c in colors), 0.7, "VistaRing granite channel G missing")
        self.assertGreater(max(c[2] for c in colors), 0.5, "VistaRing snowcap channel B missing")

    def test_terrain_has_rgba_vertex_splat_weights(self) -> None:
        path = os.path.join(MESH_DIR, "SM_Seles_Terrain.glb")
        self.assertTrue(os.path.isfile(path), f"Missing {path}")
        gltf, blob = parse_glb(path)
        prims = gltf["meshes"][0]["primitives"]
        self.assertEqual(len(prims), 1, f"SM_Seles_Terrain expected 1 primitive, got {len(prims)}")
        attrs = prims[0]["attributes"]
        self.assertIn("COLOR_0", attrs, "SM_Seles_Terrain missing COLOR_0 vertex color attribute")
        positions = read_accessor(gltf, blob, attrs["POSITION"])
        colors = read_color_accessor(gltf, blob, attrs["COLOR_0"])
        self.assertEqual(len(colors), len(positions), "COLOR_0 count mismatch")

        max_r = max(c[0] for c in colors)
        max_g = max(c[1] for c in colors)
        max_b = max(c[2] for c in colors)
        max_a = max(c[3] for c in colors)
        self.assertGreater(max_r, 0.85, f"DirtRoad (R) max too low: {max_r}")
        self.assertGreater(max_g, 0.85, f"Cobble (G) max too low: {max_g}")
        self.assertGreater(max_b, 0.85, f"ScorchedAsh (B) max too low: {max_b}")
        self.assertGreater(max_a, 0.85, f"CliffRock (A) max too low: {max_a}")

        mean_grass = sum(max(0.0, 1.0 - min(1.0, c[0] + c[1] + c[2] + c[3])) for c in colors) / len(colors)
        self.assertGreater(mean_grass, 0.15, f"Residual Grass mean too low: {mean_grass}")

    def test_terrain_stair_bed_depressed_and_steps_cobble_painted(self) -> None:
        import math

        path = os.path.join(MESH_DIR, "SM_Seles_Terrain.glb")
        self.assertTrue(os.path.isfile(path), f"Missing {path}")
        gltf, blob = parse_glb(path)
        prim = gltf["meshes"][0]["primitives"][0]
        positions = read_accessor(gltf, blob, prim["attributes"]["POSITION"])
        normals = read_accessor(gltf, blob, prim["attributes"]["NORMAL"])
        colors = read_color_accessor(gltf, blob, prim["attributes"]["COLOR_0"])

        ax, ay, bx, by = 7.0, -18.5, 13.5, -21.0
        dx, dy = bx - ax, by - ay
        l2 = dx * dx + dy * dy
        bed_verts = 0
        tread_zs: set[int] = set()
        for p, n, c in zip(positions, normals, colors):
            x_ue, z_ue, y_ue = p[0], p[1], p[2]
            t = max(0.0, min(1.0, ((x_ue - ax) * dx + (y_ue - ay) * dy) / l2))
            px, py = ax + t * dx, ay + t * dy
            d = math.hypot(x_ue - px, y_ue - py)
            if d <= 1.25 and 0.10 <= t <= 0.90 and 0.50 <= n[1] <= 0.985:
                bed_verts += 1
                self.assertLessEqual(
                    z_ue,
                    2.20 * t - 0.35,
                    f"Terrain grid vertex inside stair footprint not depressed: t={t:.2f} d={d:.2f} z={z_ue:.3f}",
                )
            if 1.56 <= d <= 1.66 and 0.02 <= t <= 0.98 and n[1] > 0.998:
                tread_zs.add(round(z_ue * 100.0))
                self.assertGreater(c[1], 0.98, f"Stair tread missing Cobble G=1.0 vertex color: {c}")
                self.assertLess(c[0] + c[2] + c[3], 0.05, f"Stair tread has non-Cobble splat weights: {c}")
            if 1.58 <= d <= 1.91 and 0.02 <= t <= 0.98 and abs(n[1]) < 0.05:
                self.assertGreater(c[1], 0.98, f"Stair cheek curb missing Cobble G=1.0 vertex color: {c}")
                self.assertLess(c[0] + c[2] + c[3], 0.05, f"Stair cheek curb has non-Cobble splat weights: {c}")

        self.assertGreaterEqual(bed_verts, 25, f"Expected >=25 depressed stair bed vertices, got {bed_verts}")
        self.assertEqual(len(tread_zs), 11, f"Expected 11 distinct stone stair tread elevations, got {sorted(tread_zs)}")

    def test_world_pbr_textures_present(self) -> None:
        for prefix in WORLD_TEX_PREFIXES:
            for suffix in ("BC", "N", "ORM"):
                p = os.path.join(TEX_DIR, f"{prefix}_{suffix}.png")
                self.assertTrue(os.path.isfile(p), f"Missing texture {p}")
                self.assertGreater(os.path.getsize(p), 4096, f"Suspiciously small texture {p}")
                if prefix in ("T_Seles_Grass", "T_Seles_DirtRoad", "T_Seles_Cobble", "T_Seles_ScorchedAsh", "T_Seles_CliffRock"):
                    self.assertEqual(read_png_dimensions(p), (2048, 2048), f"{p} is not 2048x2048")

    def test_dressing_and_vfx_meshes_and_textures(self) -> None:
        for name, (min_t, max_t, expected_mat) in DRESSING_VFX_MESH_SPECS.items():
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
            self.assertEqual(info["inverted_samples"], 0, f"{name} has inverted normals: {info['inverted_samples']}")
            self.assertGreaterEqual(info["min_gltf"][1], -0.15, f"{name} sunk below Z=0: {info['min_gltf']}")
            self.assertLessEqual(info["min_gltf"][1], 0.08, f"{name} floating above Z=0: {info['min_gltf']}")

            if name in VERTICAL_V_GRADIENT_MESHES:
                gltf, blob = parse_glb(path)
                prim = gltf["meshes"][0]["primitives"][0]
                positions = read_accessor(gltf, blob, prim["attributes"]["POSITION"])
                uvs = read_accessor(gltf, blob, prim["attributes"]["TEXCOORD_0"])
                ys = [p[1] for p in positions]
                y_min, y_max = min(ys), max(ys)
                span = max(y_max - y_min, 1e-4)
                bot_vs = [uv[1] for p, uv in zip(positions, uvs) if p[1] <= y_min + 0.08 * span]
                top_vs = [uv[1] for p, uv in zip(positions, uvs) if p[1] >= y_max - 0.08 * span]
                self.assertTrue(bot_vs and top_vs, f"{name} missing base/top vertices")
                self.assertLess(sum(bot_vs) / len(bot_vs), 0.25, f"{name} base V should be near 0")
                self.assertGreater(sum(top_vs) / len(top_vs), 0.75, f"{name} top V should be near 1")

        vfx_noise = os.path.join(TEX_DIR, "T_Seles_VfxNoise.png")
        self.assertTrue(os.path.isfile(vfx_noise), f"Missing VFX noise texture {vfx_noise}")
        self.assertGreater(os.path.getsize(vfx_noise), 16384, f"Suspiciously small VFX texture {vfx_noise}")
        self.assertEqual(read_png_dimensions(vfx_noise), (1024, 1024), f"{vfx_noise} is not 1024x1024")

        for prefix in DRESSING_TEX_PREFIXES:
            for suffix in ("BC", "N", "ORM"):
                p = os.path.join(TEX_DIR, f"{prefix}_{suffix}.png")
                self.assertTrue(os.path.isfile(p), f"Missing dressing texture {p}")
                self.assertGreater(os.path.getsize(p), 4096, f"Suspiciously small dressing texture {p}")
                self.assertEqual(read_png_dimensions(p), (1024, 1024), f"{p} is not 1024x1024")

    def test_archery_target_and_porch_lantern_uv_atlas_regions(self) -> None:
        def _tri_us(mesh_name: str) -> list[tuple[float, float, float]]:
            path = os.path.join(MESH_DIR, f"{mesh_name}.glb")
            self.assertTrue(os.path.isfile(path), f"Missing {path}")
            gltf, blob = parse_glb(path)
            prim = gltf["meshes"][0]["primitives"][0]
            uvs = read_accessor(gltf, blob, prim["attributes"]["TEXCOORD_0"])
            indices = read_accessor(gltf, blob, prim["indices"])
            return [
                (uvs[indices[t]][0], uvs[indices[t + 1]][0], uvs[indices[t + 2]][0])
                for t in range(0, len(indices), 3)
            ]

        target_tris = _tri_us("SM_Seles_ArcheryTarget")
        bullseye_cnt = sum(1 for u0, u1, u2 in target_tris if max(u0, u1, u2) < 0.70)
        wood_cnt = sum(1 for u0, u1, u2 in target_tris if min(u0, u1, u2) > 0.70)
        self.assertGreaterEqual(
            bullseye_cnt / len(target_tris),
            0.25,
            f"ArcheryTarget bullseye UV share too low: {bullseye_cnt}/{len(target_tris)}",
        )
        self.assertGreaterEqual(
            wood_cnt / len(target_tris),
            0.25,
            f"ArcheryTarget wood UV share too low: {wood_cnt}/{len(target_tris)}",
        )

        lantern_tris = _tri_us("SM_Seles_PorchLantern")
        glass_tris = [us for us in lantern_tris if min(us) > 0.50]
        iron_cnt = sum(1 for u0, u1, u2 in lantern_tris if max(u0, u1, u2) < 0.50)
        self.assertGreaterEqual(
            len(glass_tris) / len(lantern_tris),
            0.08,
            f"PorchLantern glass UV share too low: {len(glass_tris)}/{len(lantern_tris)}",
        )
        self.assertGreaterEqual(
            iron_cnt / len(lantern_tris),
            0.40,
            f"PorchLantern iron UV share too low: {iron_cnt}/{len(lantern_tris)}",
        )
        max_glass_span = max(max(us) - min(us) for us in glass_tris)
        self.assertLessEqual(max_glass_span, 0.35, f"PorchLantern glass panel UV seam wrap: span={max_glass_span:.3f}")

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
            elif name == "SM_Seles_StoneWall":
                span_x = info["max_gltf"][0] - info["min_gltf"][0]
                span_y = info["max_gltf"][2] - info["min_gltf"][2]
                self.assertGreaterEqual(span_x, 3.2, f"StoneWall length along X {span_x:.2f}m < 3.2m")
                self.assertGreater(
                    span_x,
                    span_y * 2.0,
                    f"StoneWall must run along X (span_x={span_x:.2f}m, span_y={span_y:.2f}m)",
                )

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

        # Archway opens along Blender Y (glTF Z), so central |X| < 1.60m for Z_bl (glTF Y) in [0.05, 3.00]m must be clear (>= 3.2m x >= 3.0m passage)
        blocking_tris = 0
        for t in range(0, len(indices), 3):
            tri_pts = (positions[indices[t]], positions[indices[t + 1]], positions[indices[t + 2]])
            tri_min_x = min(p[0] for p in tri_pts)
            tri_max_x = max(p[0] for p in tri_pts)
            tri_min_z = min(p[1] for p in tri_pts)
            tri_max_z = max(p[1] for p in tri_pts)
            if tri_max_x > -1.60 and tri_min_x < 1.60 and tri_max_z > 0.05 and tri_min_z < 3.00:
                blocking_tris += 1
        self.assertEqual(blocking_tris, 0, f"TimberGate center arch has {blocking_tris} blocking triangles")


if __name__ == "__main__":
    unittest.main()
