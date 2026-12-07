import json
import math
import os
import struct
import tempfile
import unittest

from Content.Python import synth_field_props


def _read_glb_primitives(glb_path: str):
    with open(glb_path, "rb") as f:
        magic, version, total_len = struct.unpack("<4sII", f.read(12))
        assert magic == b"glTF" and version == 2
        json_len, json_type = struct.unpack("<II", f.read(8))
        gltf = json.loads(f.read(json_len).decode("utf-8"))
        bin_len, bin_type = struct.unpack("<II", f.read(8))
        blob = f.read(bin_len)
    return gltf, blob


def _extract_vec3(gltf, blob, acc_idx):
    acc = gltf["accessors"][acc_idx]
    bv = gltf["bufferViews"][acc["bufferView"]]
    offset = bv.get("byteOffset", 0) + acc.get("byteOffset", 0)
    out = []
    for i in range(acc["count"]):
        out.append(struct.unpack_from("<fff", blob, offset + i * 12))
    return out


def _extract_indices(gltf, blob, acc_idx):
    acc = gltf["accessors"][acc_idx]
    bv = gltf["bufferViews"][acc["bufferView"]]
    offset = bv.get("byteOffset", 0) + acc.get("byteOffset", 0)
    fmt = "<I" if acc["componentType"] == 5125 else "<H"
    stride = 4 if acc["componentType"] == 5125 else 2
    return [struct.unpack_from(fmt, blob, offset + i * stride)[0] for i in range(acc["count"])]


class SynthFieldPropsTests(unittest.TestCase):
    def test_generates_four_valid_deterministic_outward_ccw_field_glbs(self) -> None:
        with tempfile.TemporaryDirectory() as d1, tempfile.TemporaryDirectory() as d2:
            paths1 = synth_field_props.generate_all(d1)
            paths2 = synth_field_props.generate_all(d2)

            self.assertEqual(set(paths1.keys()), set(synth_field_props.FIELD_MESH_KEYS))
            for key in synth_field_props.FIELD_MESH_KEYS:
                with open(paths1[key], "rb") as f1, open(paths2[key], "rb") as f2:
                    b1, b2 = f1.read(), f2.read()
                self.assertEqual(b1, b2, f"{key} must be deterministic byte-for-byte")

                gltf, blob = _read_glb_primitives(paths1[key])
                total_tris = 0
                min_y = 1e9
                max_y = -1e9
                for prim in gltf["meshes"][0]["primitives"]:
                    pos = _extract_vec3(gltf, blob, prim["attributes"]["POSITION"])
                    nrm = _extract_vec3(gltf, blob, prim["attributes"]["NORMAL"])
                    idx = _extract_indices(gltf, blob, prim["indices"])
                    self.assertGreater(len(idx), 0)
                    for p in pos:
                        min_y = min(min_y, p[1])
                        max_y = max(max_y, p[1])
                    for t in range(0, len(idx), 3):
                        p0, p1, p2 = pos[idx[t]], pos[idx[t + 1]], pos[idx[t + 2]]
                        e1 = (p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2])
                        e2 = (p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2])
                        cx = e1[1] * e2[2] - e1[2] * e2[1]
                        cy = e1[2] * e2[0] - e1[0] * e2[2]
                        cz = e1[0] * e2[1] - e1[1] * e2[0]
                        mag = math.sqrt(cx * cx + cy * cy + cz * cz)
                        self.assertGreater(mag, 1e-8, f"Degenerate triangle in {key}")
                        gn = (cx / mag, cy / mag, cz / mag)
                        for v_idx in (idx[t], idx[t + 1], idx[t + 2]):
                            vn = nrm[v_idx]
                            dot = gn[0] * vn[0] + gn[1] * vn[1] + gn[2] * vn[2]
                            self.assertGreater(dot, 0.999, f"Normal mismatch in {key}: dot={dot}")
                        total_tris += 1
                self.assertGreaterEqual(total_tris, 8)
                if key == "SM_Field_Walkway":
                    self.assertAlmostEqual(max_y, 0.0, places=3)
                elif key in ("SM_Field_Staircase", "SM_Field_Reliquary"):
                    self.assertAlmostEqual(min_y, 0.0, places=3)


if __name__ == "__main__":
    unittest.main()
