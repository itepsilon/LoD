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

import synth_battle_skeletal


def parse_glb(path: str) -> tuple[dict, bytes]:
    with open(path, "rb") as f:
        data = f.read()
    magic, version, total_len = struct.unpack_from("<III", data, 0)
    if magic != 0x46546C67:
        raise AssertionError(f"Bad GLB magic: {hex(magic)}")
    if version != 2:
        raise AssertionError(f"Bad GLB version: {version}")
    if total_len != len(data):
        raise AssertionError(f"GLB length mismatch: header={total_len}, actual={len(data)}")

    json_len, json_type = struct.unpack_from("<II", data, 12)
    if json_type != 0x4E4F534A or (json_len % 4) != 0:
        raise AssertionError("Bad JSON chunk")
    gltf = json.loads(data[20 : 20 + json_len].decode("utf-8").strip())

    bin_offset = 20 + json_len
    bin_len, bin_type = struct.unpack_from("<II", data, bin_offset)
    if bin_type != 0x004E4942 or (bin_len % 4) != 0:
        raise AssertionError("Bad BIN chunk")
    bin_blob = data[bin_offset + 8 : bin_offset + 8 + bin_len]
    return gltf, bin_blob


def read_accessor(gltf: dict, blob: bytes, accessor_idx: int) -> list:
    acc = gltf["accessors"][accessor_idx]
    bv = gltf["bufferViews"][acc["bufferView"]]
    offset = bv.get("byteOffset", 0) + acc.get("byteOffset", 0)
    count = acc["count"]
    comp_map = {5121: "B", 5123: "H", 5125: "I", 5126: "f"}
    type_counts = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}
    fmt_char = comp_map[acc["componentType"]]
    num_comps = type_counts[acc["type"]]
    elem_fmt = f"<{num_comps}{fmt_char}"
    stride = struct.calcsize(elem_fmt)
    out = []
    for i in range(count):
        vals = struct.unpack_from(elem_fmt, blob, offset + i * stride)
        out.append(vals[0] if num_comps == 1 else vals)
    return out


class TestSynthBattleSkeletal(unittest.TestCase):
    def test_generates_valid_rigs_animations_and_weapons(self) -> None:
        with tempfile.TemporaryDirectory() as tmpdir:
            paths = synth_battle_skeletal.generate_all(tmpdir)
            expected_keys = {
                "Humanoid",
                "Brute",
                "Wisp",
                "SM_Weapon_Broadblade",
                "SM_Weapon_RapierLance",
                "SM_Weapon_Warhammer",
            }
            self.assertEqual(set(paths.keys()), expected_keys)
            for key, path in paths.items():
                self.assertTrue(os.path.isfile(path), f"Missing {key}: {path}")
                self.assertGreater(os.path.getsize(path), 512, f"Too small {key}")

            expected_anim_counts = {
                "Humanoid": len(synth_battle_skeletal.HUMANOID_CUES),
                "Brute": len(synth_battle_skeletal.BRUTE_CUES),
                "Wisp": len(synth_battle_skeletal.WISP_CUES),
            }
            self.assertEqual(expected_anim_counts["Humanoid"], 19)
            self.assertEqual(expected_anim_counts["Brute"], 11)
            self.assertEqual(expected_anim_counts["Wisp"], 10)

            for archetype, expected_clips in expected_anim_counts.items():
                gltf, blob = parse_glb(paths[archetype])
                self.assertEqual(len(gltf["skins"]), 1)
                joints = gltf["skins"][0]["joints"]
                self.assertEqual(len(joints), 21, f"{archetype} must have 21 joints")
                joint_names = [gltf["nodes"][j]["name"] for j in joints]
                self.assertEqual(joint_names, [b[0] for b in synth_battle_skeletal.BONE_HIERARCHY])

                # Verify weapon_r is a child of hand_r
                hand_r_node = joints[joint_names.index("hand_r")]
                weapon_r_node = joints[joint_names.index("weapon_r")]
                self.assertIn(weapon_r_node, gltf["nodes"][hand_r_node].get("children", []))

                # Verify inverseBindMatrices count & valid 4x4 translation matrices
                ibms = read_accessor(gltf, blob, gltf["skins"][0]["inverseBindMatrices"])
                self.assertEqual(len(ibms), 21)
                for mat in ibms:
                    self.assertAlmostEqual(mat[0], 1.0, places=5)
                    self.assertAlmostEqual(mat[5], 1.0, places=5)
                    self.assertAlmostEqual(mat[10], 1.0, places=5)
                    self.assertAlmostEqual(mat[15], 1.0, places=5)

                # Verify normalized vertex weights, valid indices, and outward CCW normals
                prim = gltf["meshes"][0]["primitives"][0]
                positions = read_accessor(gltf, blob, prim["attributes"]["POSITION"])
                normals = read_accessor(gltf, blob, prim["attributes"]["NORMAL"])
                weights = read_accessor(gltf, blob, prim["attributes"]["WEIGHTS_0"])
                indices = read_accessor(gltf, blob, prim["indices"])
                self.assertGreater(len(positions), 100)
                self.assertEqual(len(indices) % 3, 0)
                for w in weights:
                    self.assertAlmostEqual(sum(w), 1.0, places=4)
                for t in range(0, len(indices), 3):
                    p0, p1, p2 = positions[indices[t]], positions[indices[t + 1]], positions[indices[t + 2]]
                    e1 = (p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2])
                    e2 = (p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2])
                    cx = e1[1] * e2[2] - e1[2] * e2[1]
                    cy = e1[2] * e2[0] - e1[0] * e2[2]
                    cz = e1[0] * e2[1] - e1[1] * e2[0]
                    n = normals[indices[t]]
                    self.assertGreater(cx * n[0] + cy * n[1] + cz * n[2], 0.0, f"{archetype} triangle {t // 3} inverted")

                # Verify animation clips and unit quaternions
                anims = gltf["animations"]
                self.assertEqual(len(anims), expected_clips)
                anim_names = [a["name"] for a in anims]
                self.assertEqual(len(set(anim_names)), expected_clips)
                for anim in anims:
                    self.assertTrue(anim["name"].startswith("Anim_"))
                    for ch in anim["channels"]:
                        sampler = anim["samplers"][ch["sampler"]]
                        times = read_accessor(gltf, blob, sampler["input"])
                        self.assertGreaterEqual(len(times), 2)
                        self.assertGreater(times[-1], 0.1)
                        if ch["target"]["path"] == "rotation":
                            quats = read_accessor(gltf, blob, sampler["output"])
                            for q in quats:
                                mag = math.sqrt(q[0] ** 2 + q[1] ** 2 + q[2] ** 2 + q[3] ** 2)
                                self.assertAlmostEqual(mag, 1.0, places=4)

            # Verify static weapon meshes have outward CCW winding and non-degenerate bounds
            for weapon_key in ("SM_Weapon_Broadblade", "SM_Weapon_RapierLance", "SM_Weapon_Warhammer"):
                gltf, blob = parse_glb(paths[weapon_key])
                self.assertNotIn("skins", gltf)
                prim = gltf["meshes"][0]["primitives"][0]
                positions = read_accessor(gltf, blob, prim["attributes"]["POSITION"])
                normals = read_accessor(gltf, blob, prim["attributes"]["NORMAL"])
                indices = read_accessor(gltf, blob, prim["indices"])
                self.assertGreater(len(positions), 24)
                ys = [p[1] for p in positions]
                self.assertGreater(max(ys) - min(ys), 0.7, f"{weapon_key} blade/haft length too short")
                for t in range(0, len(indices), 3):
                    p0, p1, p2 = positions[indices[t]], positions[indices[t + 1]], positions[indices[t + 2]]
                    e1 = (p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2])
                    e2 = (p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2])
                    cx = e1[1] * e2[2] - e1[2] * e2[1]
                    cy = e1[2] * e2[0] - e1[0] * e2[2]
                    cz = e1[0] * e2[1] - e1[1] * e2[0]
                    n = normals[indices[t]]
                    self.assertGreater(cx * n[0] + cy * n[1] + cz * n[2], 0.0, f"{weapon_key} triangle {t // 3} inverted")


if __name__ == "__main__":
    unittest.main()
