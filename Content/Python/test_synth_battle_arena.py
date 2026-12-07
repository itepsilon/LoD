import json
import math
import os
import struct
import sys
import tempfile
import unittest

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
if SCRIPT_DIR not in sys.path:
    sys.path.insert(0, SCRIPT_DIR)

import synth_battle_arena


def parse_glb(path: str) -> tuple[dict, bytes]:
    with open(path, "rb") as f:
        raw = f.read()
    magic, version, total_len = struct.unpack_from("<III", raw, 0)
    assert magic == 0x46546C67, f"Invalid glTF magic in {path}"
    assert version == 2, f"Unexpected glTF version {version}"
    assert total_len == len(raw), f"Length mismatch {total_len} != {len(raw)}"

    json_len, json_type = struct.unpack_from("<II", raw, 12)
    assert json_type == 0x4E4F534A
    doc = json.loads(raw[20 : 20 + json_len].decode("utf-8"))

    bin_offset = 20 + json_len
    bin_len, bin_type = struct.unpack_from("<II", raw, bin_offset)
    assert bin_type == 0x004E4942
    bin_blob = raw[bin_offset + 8 : bin_offset + 8 + bin_len]
    return doc, bin_blob


def read_accessor_vec3(doc: dict, blob: bytes, acc_idx: int) -> list[tuple[float, float, float]]:
    acc = doc["accessors"][acc_idx]
    bv = doc["bufferViews"][acc["bufferView"]]
    offset = bv.get("byteOffset", 0) + acc.get("byteOffset", 0)
    count = acc["count"]
    return [struct.unpack_from("<3f", blob, offset + i * 12) for i in range(count)]


def read_accessor_indices(doc: dict, blob: bytes, acc_idx: int) -> list[int]:
    acc = doc["accessors"][acc_idx]
    bv = doc["bufferViews"][acc["bufferView"]]
    offset = bv.get("byteOffset", 0) + acc.get("byteOffset", 0)
    count = acc["count"]
    comp = acc["componentType"]
    if comp == 5123:
        return [struct.unpack_from("<H", blob, offset + i * 2)[0] for i in range(count)]
    if comp == 5125:
        return [struct.unpack_from("<I", blob, offset + i * 4)[0] for i in range(count)]
    raise AssertionError(f"Unsupported index componentType {comp}")


class SynthBattleArenaTests(unittest.TestCase):
    def test_generates_seven_valid_deterministic_outward_ccw_glbs(self) -> None:
        with tempfile.TemporaryDirectory() as dir_a, tempfile.TemporaryDirectory() as dir_b:
            rel_a = os.path.relpath(dir_a)
            paths_a = synth_battle_arena.generate_all(rel_a)
            paths_b = synth_battle_arena.generate_all(dir_b)

            self.assertEqual(set(paths_a.keys()), set(synth_battle_arena.ARENA_MESH_KEYS))
            for key in synth_battle_arena.ARENA_MESH_KEYS:
                path_a = paths_a[key]
                path_b = paths_b[key]
                self.assertTrue(os.path.isabs(path_a), f"{key} path must be absolute")
                self.assertTrue(os.path.isfile(path_a), f"{key} missing at {path_a}")

                with open(path_a, "rb") as fa, open(path_b, "rb") as fb:
                    bytes_a = fa.read()
                    bytes_b = fb.read()
                self.assertEqual(bytes_a, bytes_b, f"{key} must be byte-for-byte deterministic")

                doc, blob = parse_glb(path_a)
                for bv in doc["bufferViews"]:
                    self.assertEqual(bv.get("byteOffset", 0) % 4, 0, f"{key} bufferView misaligned")

                prims = doc["meshes"][0]["primitives"]
                expected_prim_count = 2 if key in synth_battle_arena.TWO_MATERIAL_MESH_KEYS else 1
                self.assertEqual(len(prims), expected_prim_count, f"{key} primitive count")

                total_tris = 0
                max_gltf_y = -1e9
                min_gltf_y = 1e9
                for prim_idx, prim in enumerate(prims):
                    self.assertEqual(prim["material"], prim_idx)
                    positions = read_accessor_vec3(doc, blob, prim["attributes"]["POSITION"])
                    normals = read_accessor_vec3(doc, blob, prim["attributes"]["NORMAL"])
                    indices = read_accessor_indices(doc, blob, prim["indices"])
                    self.assertEqual(len(indices) % 3, 0)
                    total_tris += len(indices) // 3

                    for px, py, pz in positions:
                        self.assertTrue(math.isfinite(px) and math.isfinite(py) and math.isfinite(pz))
                        max_gltf_y = max(max_gltf_y, py)
                        min_gltf_y = min(min_gltf_y, py)

                    for t in range(0, len(indices), 3):
                        i0, i1, i2 = indices[t], indices[t + 1], indices[t + 2]
                        p0, p1, p2 = positions[i0], positions[i1], positions[i2]
                        e1 = (p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2])
                        e2 = (p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2])
                        cx = e1[1] * e2[2] - e1[2] * e2[1]
                        cy = e1[2] * e2[0] - e1[0] * e2[2]
                        cz = e1[0] * e2[1] - e1[1] * e2[0]
                        area2 = math.sqrt(cx * cx + cy * cy + cz * cz)
                        self.assertGreater(area2, 1e-7, f"Degenerate triangle in {key} prim {prim_idx}")
                        n = normals[i0]
                        dot = (cx * n[0] + cy * n[1] + cz * n[2]) / area2
                        self.assertGreater(dot, 0.25, f"Inverted winding in {key} prim {prim_idx} tri {t // 3}")

                self.assertGreaterEqual(total_tris, 32, f"{key} should have rich faceted geometry")
                if key == "SM_Arena_Dais":
                    self.assertAlmostEqual(max_gltf_y, 0.0, places=5)
                    self.assertLess(min_gltf_y, -0.70)
                if key == "SM_Arena_Balustrade":
                    self.assertLessEqual(max_gltf_y, 0.85)


if __name__ == "__main__":
    unittest.main()
