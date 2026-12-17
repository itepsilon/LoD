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


def ue_convert_vec3(gltf_v: tuple[float, float, float]) -> tuple[float, float, float]:
    return (gltf_v[0] * 100.0, gltf_v[2] * 100.0, gltf_v[1] * 100.0)


def ue_convert_quat(gltf_q: tuple[float, float, float, float]) -> tuple[float, float, float, float]:
    return (-gltf_q[0], -gltf_q[2], -gltf_q[1], gltf_q[3])


def ue_quat_mul(
    a: tuple[float, float, float, float],
    b: tuple[float, float, float, float],
) -> tuple[float, float, float, float]:
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (
        aw * bx + ax * bw + ay * bz - az * by,
        aw * by - ax * bz + ay * bw + az * bx,
        aw * bz + ax * by - ay * bx + az * bw,
        aw * bw - ax * bx - ay * by - az * bz,
    )


def ue_quat_rotate_vec(
    q: tuple[float, float, float, float],
    v: tuple[float, float, float],
) -> tuple[float, float, float]:
    qx, qy, qz, qw = q
    vx, vy, vz = v
    tx = 2.0 * (qy * vz - qz * vy)
    ty = 2.0 * (qz * vx - qx * vz)
    tz = 2.0 * (qx * vy - qy * vx)
    return (
        vx + qw * tx + (qy * tz - qz * ty),
        vy + qw * ty + (qz * tx - qx * tz),
        vz + qw * tz + (qx * ty - qy * tx),
    )


def ue_quat_slerp(
    q0: tuple[float, float, float, float],
    q1: tuple[float, float, float, float],
    alpha: float,
) -> tuple[float, float, float, float]:
    dot = q0[0] * q1[0] + q0[1] * q1[1] + q0[2] * q1[2] + q0[3] * q1[3]
    if dot < 0.0:
        q1 = (-q1[0], -q1[1], -q1[2], -q1[3])
        dot = -dot
    if dot > 0.9995:
        res = tuple(q0[i] * (1.0 - alpha) + q1[i] * alpha for i in range(4))
        mag = math.sqrt(sum(c * c for c in res))
        return tuple(c / mag for c in res)  # type: ignore[return-value]
    theta_0 = math.acos(min(1.0, max(-1.0, dot)))
    theta = theta_0 * alpha
    s0 = math.cos(theta) - dot * math.sin(theta) / math.sin(theta_0)
    s1 = math.sin(theta) / math.sin(theta_0)
    return tuple(s0 * q0[i] + s1 * q1[i] for i in range(4))  # type: ignore[return-value]


def evaluate_glb_pose_ue(
    gltf: dict,
    blob: bytes,
    anim_name: str,
    normalized_time: float,
) -> dict[str, tuple[tuple[float, float, float], tuple[float, float, float, float]]]:
    anim = next(a for a in gltf["animations"] if a["name"] == anim_name)
    nodes = gltf["nodes"]
    num_nodes = len(nodes)
    local_pos = [ue_convert_vec3(tuple(n.get("translation", (0.0, 0.0, 0.0)))) for n in nodes]
    local_rot = [ue_convert_quat(tuple(n.get("rotation", (0.0, 0.0, 0.0, 1.0)))) for n in nodes]

    base_times = read_accessor(gltf, blob, anim["samplers"][0]["input"])
    target_t = max(0.0, min(1.0, normalized_time)) * base_times[-1]

    for ch in anim["channels"]:
        node_idx = ch["target"]["node"]
        sampler = anim["samplers"][ch["sampler"]]
        times = read_accessor(gltf, blob, sampler["input"])
        outputs = read_accessor(gltf, blob, sampler["output"])
        seg = len(times) - 2
        if target_t <= times[0]:
            seg = 0
        else:
            for i in range(len(times) - 1):
                if times[i] <= target_t <= times[i + 1]:
                    seg = i
                    break
        span = max(1e-6, times[seg + 1] - times[seg])
        alpha = max(0.0, min(1.0, (target_t - times[seg]) / span))
        if ch["target"]["path"] == "translation":
            v0 = ue_convert_vec3(outputs[seg])
            v1 = ue_convert_vec3(outputs[seg + 1])
            local_pos[node_idx] = tuple(v0[k] * (1.0 - alpha) + v1[k] * alpha for k in range(3))  # type: ignore[assignment]
        elif ch["target"]["path"] == "rotation":
            q0 = ue_convert_quat(outputs[seg])
            q1 = ue_convert_quat(outputs[seg + 1])
            local_rot[node_idx] = ue_quat_slerp(q0, q1, alpha)

    parent_of: dict[int, int] = {}
    for p_idx, node in enumerate(nodes):
        for c_idx in node.get("children", []):
            parent_of[c_idx] = p_idx

    world_pos: dict[int, tuple[float, float, float]] = {}
    world_rot: dict[int, tuple[float, float, float, float]] = {}

    def resolve_world(idx: int) -> tuple[tuple[float, float, float], tuple[float, float, float, float]]:
        if idx in world_pos:
            return world_pos[idx], world_rot[idx]
        if idx not in parent_of:
            wp, wr = local_pos[idx], local_rot[idx]
        else:
            pp, pr = resolve_world(parent_of[idx])
            rotated = ue_quat_rotate_vec(pr, local_pos[idx])
            wp = (pp[0] + rotated[0], pp[1] + rotated[1], pp[2] + rotated[2])
            wr = ue_quat_mul(pr, local_rot[idx])
        world_pos[idx] = wp
        world_rot[idx] = wr
        return wp, wr

    joint_indices = gltf["skins"][0]["joints"] if gltf.get("skins") else list(range(num_nodes))
    out: dict[str, tuple[tuple[float, float, float], tuple[float, float, float, float]]] = {}
    for idx in joint_indices:
        name = nodes[idx].get("name")
        if name:
            out[name] = resolve_world(idx)
    return out


def write_tiny_authored_glb(path: str, head_ibm_offset_m: float = 0.0) -> None:
    """Writes a 2-primitive skinned glb whose skin joints are [head, pelvis] (non-hierarchy order)."""
    sbs = synth_battle_skeletal
    writer = sbs.GlbWriter()
    rest = sbs.build_humanoid_skeleton_ue()
    joint_names = ["head", "pelvis"]
    nodes = [{"name": n, "translation": list(sbs.ue_cm_to_gltf_m(rest[n]))} for n in joint_names]
    ibm = bytearray()
    for n in joint_names:
        wx, wy, wz = sbs.ue_cm_to_gltf_m(rest[n])
        if n == "head":
            wx += head_ibm_offset_m
        ibm.extend(struct.pack("<16f", 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, -wx, -wy, -wz, 1))
    ibm_acc = writer.add_accessor(bytes(ibm), 5126, 2, "MAT4")

    def prim(z0: float, mat_idx: int, joint: int) -> dict:
        pos = [(0.0, z0, 0.0), (0.1, z0, 0.0), (0.0, z0 + 0.1, 0.0)]
        nrm = [(0.0, 0.0, 1.0)] * 3
        uvs = [(0.0, 0.0), (1.0, 0.0), (0.0, 1.0)]
        return {
            "attributes": {
                "POSITION": writer.add_accessor(b"".join(struct.pack("<3f", *p) for p in pos), 5126, 3, "VEC3",
                                                min_vals=[0.0, z0, 0.0], max_vals=[0.1, z0 + 0.1, 0.0]),
                "NORMAL": writer.add_accessor(b"".join(struct.pack("<3f", *n) for n in nrm), 5126, 3, "VEC3"),
                "TEXCOORD_0": writer.add_accessor(b"".join(struct.pack("<2f", *u) for u in uvs), 5126, 3, "VEC2"),
                "JOINTS_0": writer.add_accessor(struct.pack("<12B", joint, 1 - joint, 0, 0, joint, 1 - joint, 0, 0,
                                                            joint, 1 - joint, 0, 0), 5121, 3, "VEC4"),
                "WEIGHTS_0": writer.add_accessor(struct.pack("<12f", 3, 1, 0, 0, 1, 0, 0, 0, 2, 2, 0, 0),
                                                 5126, 3, "VEC4"),
            },
            "indices": writer.add_accessor(struct.pack("<3H", 0, 1, 2), 5123, 3, "SCALAR"),
            "material": mat_idx,
        }

    doc = {
        "asset": {"version": "2.0"},
        "nodes": nodes + [{"name": "Body", "mesh": 0, "skin": 0}],
        "materials": [{"name": "Slot_3_Skin"}, {"name": "Slot_0_CrimsonArmor.001"}],
        "meshes": [{"primitives": [prim(1.0, 0, 0), prim(1.5, 1, 1)]}],
        "skins": [{"joints": [0, 1], "inverseBindMatrices": ibm_acc}],
    }
    writer.write_glb(path, doc)


class TestSynthBattleSkeletal(unittest.TestCase):
    def test_authored_loader_maps_slots_joints_and_weights(self) -> None:
        sbs = synth_battle_skeletal
        with tempfile.TemporaryDirectory() as tmpdir:
            path = os.path.join(tmpdir, "tiny.glb")
            write_tiny_authored_glb(path)
            slots = ("Slot_0_CrimsonArmor", "Slot_3_Skin")
            multi = sbs.load_authored_multislot_mesh(path, slots, [{"name": s} for s in slots])
            skin = multi.slot("Slot_3_Skin")
            armor = multi.slot("Slot_0_CrimsonArmor")
            self.assertEqual(skin.indices, [0, 1, 2])
            self.assertEqual(armor.indices, [0, 1, 2])
            self.assertAlmostEqual(skin.positions[0][1], 1.0, places=5)
            self.assertAlmostEqual(armor.positions[0][1], 1.5, places=5)
            head, pelvis = sbs.BONE_INDEX["head"], sbs.BONE_INDEX["pelvis"]
            # Vertex 0 of skin prim: joints (head, pelvis) weights (3, 1) -> normalized 0.75/0.25, sorted desc
            self.assertEqual(skin.joints[0][:2], (head, pelvis))
            self.assertAlmostEqual(skin.weights[0][0], 0.75, places=5)
            self.assertAlmostEqual(skin.weights[0][1], 0.25, places=5)
            # Armor prim joint index 1 -> pelvis
            self.assertEqual(armor.joints[1][0], pelvis)
            for mb in (skin, armor):
                for w in mb.weights:
                    self.assertAlmostEqual(sum(w), 1.0, places=5)
            with self.assertRaises(ValueError):
                sbs.load_authored_multislot_mesh(path, ("Slot_3_Skin", "Slot_1_HairBlonde"), [{}, {}])

    def test_authored_loader_rejects_mismatched_rest_pose(self) -> None:
        with tempfile.TemporaryDirectory() as tmpdir:
            path = os.path.join(tmpdir, "bad.glb")
            write_tiny_authored_glb(path, head_ibm_offset_m=0.05)
            slots = ("Slot_0_CrimsonArmor", "Slot_3_Skin")
            with self.assertRaises(ValueError):
                synth_battle_skeletal.load_authored_multislot_mesh(path, slots, [{}, {}])

    def test_pack_primitive_uses_uint32_above_65535_vertices(self) -> None:
        sbs = synth_battle_skeletal
        mb = sbs.MeshBuilder(skinned=False)
        count = 70000
        mb.positions = [(float(i), 0.0, 0.0) for i in range(count)]
        mb.normals = [(0.0, 1.0, 0.0)] * count
        mb.uvs = [(0.0, 0.0)] * count
        mb.indices = [0, 1, count - 1]
        writer = sbs.GlbWriter()
        prim = sbs._pack_mesh_primitive(writer, mb)
        self.assertEqual(writer.accessors[prim["indices"]]["componentType"], 5125)
        small = sbs.MeshBuilder(skinned=False)
        small.positions, small.normals, small.uvs, small.indices = mb.positions[:3], mb.normals[:3], mb.uvs[:3], [0, 1, 2]
        prim_small = sbs._pack_mesh_primitive(writer, small)
        self.assertEqual(writer.accessors[prim_small["indices"]]["componentType"], 5123)

    def test_generates_valid_rigs_animations_and_weapons(self) -> None:
        with tempfile.TemporaryDirectory() as tmpdir:
            paths = synth_battle_skeletal.generate_all(tmpdir)
            expected_keys = {
                "Humanoid",
                "Dart",
                "Brute",
                "Wisp",
                "SM_Weapon_Broadblade",
                "SM_Weapon_RapierLance",
                "SM_Weapon_Warhammer",
            }
            self.assertEqual(set(paths.keys()), expected_keys)
            for key, path in paths.items():
                self.assertTrue(os.path.isabs(path), f"Path must be absolute for {key}: {path}")
                self.assertTrue(os.path.isfile(path), f"Missing {key}: {path}")
                self.assertGreater(os.path.getsize(path), 512, f"Too small {key}")

            expected_anim_counts = {
                "Humanoid": len(synth_battle_skeletal.HUMANOID_CUES),
                "Dart": len(synth_battle_skeletal.DART_BATTLE_CUES),
                "Brute": len(synth_battle_skeletal.BRUTE_CUES),
                "Wisp": len(synth_battle_skeletal.WISP_CUES),
            }
            self.assertEqual(expected_anim_counts["Humanoid"], 19)
            self.assertEqual(expected_anim_counts["Dart"], 24)
            self.assertEqual(expected_anim_counts["Brute"], 11)
            self.assertEqual(expected_anim_counts["Wisp"], 10)
            self.assertEqual(
                synth_battle_skeletal.DART_ADDITION_CUES,
                ["SlashSpin", "SlashThrust", "SlashUppercut", "SlashLeapSlam", "SlashKick"],
            )
            self.assertEqual(
                synth_battle_skeletal.DART_FIELD_CUES,
                ["FieldIdle", "FieldIdleFidget", "FieldWalk", "FieldRun"],
            )
            self.assertAlmostEqual(synth_battle_skeletal.IMPACT_NORMALIZED_TIMES["SlashSpin"], 0.48)
            self.assertAlmostEqual(synth_battle_skeletal.IMPACT_NORMALIZED_TIMES["SlashThrust"], 0.42)
            self.assertAlmostEqual(synth_battle_skeletal.IMPACT_NORMALIZED_TIMES["SlashUppercut"], 0.46)
            self.assertAlmostEqual(synth_battle_skeletal.IMPACT_NORMALIZED_TIMES["SlashLeapSlam"], 0.52)
            self.assertAlmostEqual(synth_battle_skeletal.IMPACT_NORMALIZED_TIMES["SlashKick"], 0.44)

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

                # Verify normalized vertex weights, valid indices, and outward CCW normals across all primitives
                primitives = gltf["meshes"][0]["primitives"]
                self.assertGreaterEqual(len(primitives), 1)
                total_positions = 0
                for prim_idx, prim in enumerate(primitives):
                    positions = read_accessor(gltf, blob, prim["attributes"]["POSITION"])
                    normals = read_accessor(gltf, blob, prim["attributes"]["NORMAL"])
                    weights = read_accessor(gltf, blob, prim["attributes"]["WEIGHTS_0"])
                    indices = read_accessor(gltf, blob, prim["indices"])
                    self.assertGreater(len(positions), 12, f"{archetype} prim {prim_idx} too sparse")
                    total_positions += len(positions)
                    self.assertEqual(len(indices) % 3, 0)
                    for w in weights:
                        self.assertAlmostEqual(sum(w), 1.0, places=4)
                    for t in range(0, len(indices), 3):
                        i0, i1, i2 = indices[t], indices[t + 1], indices[t + 2]
                        p0, p1, p2 = positions[i0], positions[i1], positions[i2]
                        e1 = (p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2])
                        e2 = (p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2])
                        cx = e1[1] * e2[2] - e1[2] * e2[1]
                        cy = e1[2] * e2[0] - e1[0] * e2[2]
                        cz = e1[0] * e2[1] - e1[1] * e2[0]
                        for corner_idx, v_idx in enumerate((i0, i1, i2)):
                            n = normals[v_idx]
                            self.assertGreater(
                                cx * n[0] + cy * n[1] + cz * n[2],
                                0.0,
                                f"{archetype} prim {prim_idx} triangle {t // 3} corner {corner_idx} inverted",
                            )
                self.assertGreater(total_positions, 100)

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

    def test_ue_forward_kinematics_directions_and_floor_clearance(self) -> None:
        with tempfile.TemporaryDirectory() as tmpdir:
            paths = synth_battle_skeletal.generate_all(tmpdir)

            strike_checks = [
                ("SlashA", 0.45),
                ("SlashB", 0.45),
                ("StrikeFinisher", 0.48),
                ("DialSlash", 0.45),
                ("EnemyAttack", 0.45),
                ("EnemyHeavyAttack", 0.48),
                ("CounterAttack", 0.45),
            ]
            for archetype in ("Humanoid", "Dart"):
                rig_gltf, rig_blob = parse_glb(paths[archetype])
                for cue, norm_t in strike_checks:
                    pose = evaluate_glb_pose_ue(rig_gltf, rig_blob, f"Anim_{cue}", norm_t)
                    hand_pos = pose["hand_r"][0]
                    wr_pos, wr_rot = pose["weapon_r"]
                    blade_off = ue_quat_rotate_vec(wr_rot, (0.0, 0.0, 80.0))
                    blade_tip = (wr_pos[0] + blade_off[0], wr_pos[1] + blade_off[1], wr_pos[2] + blade_off[2])
                    self.assertGreater(hand_pos[1], 20.0, f"{archetype} {cue}@{norm_t} hand_r not forward: {hand_pos}")
                    self.assertGreater(blade_tip[1], 45.0, f"{archetype} {cue}@{norm_t} blade tip not forward: {blade_tip}")

                defend_pose = evaluate_glb_pose_ue(rig_gltf, rig_blob, "Anim_DefendLoop", 0.50)
                defend_hand = defend_pose["hand_r"][0]
                defend_wr_pos, defend_wr_rot = defend_pose["weapon_r"]
                defend_tip_off = ue_quat_rotate_vec(defend_wr_rot, (0.0, 0.0, 80.0))
                defend_tip = (
                    defend_wr_pos[0] + defend_tip_off[0],
                    defend_wr_pos[1] + defend_tip_off[1],
                    defend_wr_pos[2] + defend_tip_off[2],
                )
                self.assertGreater(defend_hand[1], 15.0, f"{archetype} DefendLoop hand_r not forward: {defend_hand}")
                self.assertGreater(defend_tip[1], 15.0, f"{archetype} DefendLoop blade tip not forward: {defend_tip}")
                for side in ("l", "r"):
                    calf_pos = defend_pose[f"calf_{side}"][0]
                    foot_pos = defend_pose[f"foot_{side}"][0]
                    self.assertGreaterEqual(calf_pos[1], foot_pos[1], f"{archetype} DefendLoop {side} knee not forward of foot")
                    self.assertLess(foot_pos[2], calf_pos[2], f"{archetype} DefendLoop {side} foot not below knee")

                for u in (0.0, 0.25, 0.50, 0.75):
                    run_pose = evaluate_glb_pose_ue(rig_gltf, rig_blob, "Anim_RunForward", u)
                    self.assertGreater(
                        run_pose["head"][0][1],
                        run_pose["pelvis"][0][1],
                        f"{archetype} RunForward@{u} torso not leaning forward",
                    )
                    for side in ("l", "r"):
                        calf_pos = run_pose[f"calf_{side}"][0]
                        foot_pos = run_pose[f"foot_{side}"][0]
                        self.assertLessEqual(
                            foot_pos[1],
                            calf_pos[1] + 12.0,
                            f"{archetype} RunForward@{u} {side} shin bent forward",
                        )
                        self.assertLess(foot_pos[2], calf_pos[2], f"{archetype} RunForward@{u} {side} foot above knee")

            # Verify Dart's 5 new Addition cues on the pure-Python Dart.glb fallback rig
            dart_gltf, dart_blob = parse_glb(paths["Dart"])
            for cue, norm_t in (("SlashThrust", 0.42), ("SlashUppercut", 0.46), ("SlashLeapSlam", 0.52)):
                p = evaluate_glb_pose_ue(dart_gltf, dart_blob, f"Anim_{cue}", norm_t)
                wr_pos, wr_rot = p["weapon_r"]
                off = ue_quat_rotate_vec(wr_rot, (0.0, 0.0, 80.0))
                tip = (wr_pos[0] + off[0], wr_pos[1] + off[1], wr_pos[2] + off[2])
                self.assertGreater(p["hand_r"][0][1], 15.0, f"Dart {cue}@{norm_t} hand_r not forward")
                self.assertGreater(tip[1], 35.0, f"Dart {cue}@{norm_t} blade tip not forward: {tip}")
                self.assertGreater(tip[2], 5.0, f"Dart {cue}@{norm_t} blade clipped floor: {tip}")
            leap_peak = max(evaluate_glb_pose_ue(dart_gltf, dart_blob, "Anim_SlashLeapSlam", k / 16.0)["pelvis"][0][2] for k in range(17))
            leap_start = evaluate_glb_pose_ue(dart_gltf, dart_blob, "Anim_SlashLeapSlam", 0.0)["pelvis"][0][2]
            self.assertGreaterEqual(leap_peak - leap_start, 28.0, "Dart SlashLeapSlam pure-Python peak lift < 28 cm")
            kick_peak = max(evaluate_glb_pose_ue(dart_gltf, dart_blob, "Anim_SlashKick", k / 16.0)["foot_r"][0][2] for k in range(4, 12))
            self.assertGreaterEqual(kick_peak, 45.0, f"Dart SlashKick pure-Python foot_r height < 45 cm: {kick_peak:.1f}")
            dart_spin_yaws = []
            for k in range(33):
                rot = evaluate_glb_pose_ue(dart_gltf, dart_blob, "Anim_SlashSpin", k / 32.0)["pelvis"][1]
                fwd = ue_quat_rotate_vec(rot, (0.0, 1.0, 0.0))
                dart_spin_yaws.append(math.degrees(math.atan2(fwd[0], fwd[1])))
            dart_spin_sweep = sum(abs((b - a + 180.0) % 360.0 - 180.0) for a, b in zip(dart_spin_yaws, dart_spin_yaws[1:]))
            self.assertGreaterEqual(dart_spin_sweep, 180.0, f"Dart SlashSpin pure-Python yaw sweep < 180 deg: {dart_spin_sweep:.1f}")

            for archetype in ("Humanoid", "Dart", "Brute", "Wisp"):
                gltf, blob = parse_glb(paths[archetype])
                for cue, norm_t in (("HitLight", 0.30), ("HitHeavy", 0.35)):
                    hit_pose = evaluate_glb_pose_ue(gltf, blob, f"Anim_{cue}", norm_t)
                    self.assertLess(
                        hit_pose["head"][0][1],
                        hit_pose["pelvis"][0][1] - 5.0,
                        f"{archetype} {cue}@{norm_t} did not recoil backward",
                    )

                defeat_end = evaluate_glb_pose_ue(gltf, blob, "Anim_DefeatCollapse", 1.00)
                self.assertLess(
                    defeat_end["pelvis"][0][2],
                    35.0,
                    f"{archetype} DefeatCollapse pelvis too high: {defeat_end['pelvis'][0]}",
                )
                for u in (0.0, 0.25, 0.50, 0.75, 1.0):
                    defeat_pose = evaluate_glb_pose_ue(gltf, blob, "Anim_DefeatCollapse", u)
                    for bone_name, (pos, _rot) in defeat_pose.items():
                        self.assertGreaterEqual(
                            pos[2],
                            -0.5,
                            f"{archetype} DefeatCollapse@{u} {bone_name} clipped underground: {pos}",
                        )

    def test_generate_all_is_deterministic_byte_for_byte(self) -> None:
        with tempfile.TemporaryDirectory() as dir_a, tempfile.TemporaryDirectory() as dir_b:
            paths_a = synth_battle_skeletal.generate_all(dir_a)
            paths_b = synth_battle_skeletal.generate_all(dir_b)
            self.assertEqual(set(paths_a.keys()), set(paths_b.keys()))
            for key in paths_a:
                with open(paths_a[key], "rb") as fa, open(paths_b[key], "rb") as fb:
                    self.assertEqual(fa.read(), fb.read(), f"Non-deterministic GLB bytes for {key}")

    def test_dart_turnaround_six_slots_and_asymmetry(self) -> None:
        with tempfile.TemporaryDirectory() as tmpdir:
            paths = synth_battle_skeletal.generate_all(tmpdir)
            gltf, blob = parse_glb(paths["Dart"])

            expected_slots = list(synth_battle_skeletal.DART_MATERIAL_SLOTS)
            self.assertEqual(len(expected_slots), 6)
            mat_names = [m["name"] for m in gltf["materials"]]
            self.assertEqual(mat_names, expected_slots)

            primitives = gltf["meshes"][0]["primitives"]
            self.assertEqual(len(primitives), 6)
            self.assertEqual([p["material"] for p in primitives], list(range(6)))

            total_tris = 0
            slot_positions_ue: dict[str, list[tuple[float, float, float]]] = {}
            for slot_idx, prim in enumerate(primitives):
                slot_name = expected_slots[slot_idx]
                positions_gltf = read_accessor(gltf, blob, prim["attributes"]["POSITION"])
                indices = read_accessor(gltf, blob, prim["indices"])
                self.assertGreater(len(positions_gltf), 200, f"Slot {slot_name} too sparse")
                self.assertGreater(len(indices), 600, f"Slot {slot_name} missing triangles")
                total_tris += len(indices) // 3
                slot_positions_ue[slot_name] = [ue_convert_vec3(p) for p in positions_gltf]

                # Authored UV layout spans the texture (not per-face 0/1 quads only)
                uvs = read_accessor(gltf, blob, prim["attributes"]["TEXCOORD_0"])
                distinct_uvs = {(round(u, 3), round(v, 3)) for u, v in uvs}
                self.assertGreater(len(distinct_uvs), 100, f"Slot {slot_name} lacks an unwrapped UV layout")
                self.assertGreater(max(u for u, _ in uvs) - min(u for u, _ in uvs), 0.5, f"Slot {slot_name} UV U extent")
                self.assertGreater(max(v for _, v in uvs) - min(v for _, v in uvs), 0.5, f"Slot {slot_name} UV V extent")

                # Normalized skin weights
                weights = read_accessor(gltf, blob, prim["attributes"]["WEIGHTS_0"])
                for w in weights:
                    self.assertAlmostEqual(sum(w), 1.0, places=3)

            self.assertGreaterEqual(total_tris, 20000, f"Expected high-quality Dart mesh >= 20000 tris, got {total_tris}")
            self.assertLessEqual(total_tris, 80000, f"Dart mesh exceeds 80000 tri game budget: {total_tris}")

            # Ground contact floor clearance across all slots
            min_z = min(v[2] for verts in slot_positions_ue.values() for v in verts)
            self.assertGreaterEqual(min_z, -0.05)
            self.assertLessEqual(min_z, 1.0)

            # Spiky blonde hair extends above head crown; red headband tails trail behind (-Y)
            max_hair_z = max(v[2] for v in slot_positions_ue["Slot_1_HairBlonde"])
            self.assertGreater(max_hair_z, 184.0, f"Expected tall spiky hair > 184 cm, got {max_hair_z}")
            min_headband_y = min(v[1] for v in slot_positions_ue["Slot_2_HeadbandRed"])
            self.assertLess(min_headband_y, -14.0, f"Expected trailing headband tails Y < -14 cm, got {min_headband_y}")

            # Signature turnaround asymmetry:
            # Left shoulder/arm (+X > 20 cm, Z 100..160 cm) has CrimsonArmor (3-tier pauldron + vambrace)
            # Right shoulder/arm (-X < -20 cm, Z 100..155 cm) has bare muscular Skin and ZERO CrimsonArmor
            left_arm_armor = [v for v in slot_positions_ue["Slot_0_CrimsonArmor"] if v[0] > 20.0 and 95.0 <= v[2] <= 162.0]
            right_arm_armor = [v for v in slot_positions_ue["Slot_0_CrimsonArmor"] if v[0] < -20.0 and 95.0 <= v[2] <= 162.0]
            right_arm_skin = [v for v in slot_positions_ue["Slot_3_Skin"] if v[0] < -20.0 and 100.0 <= v[2] <= 155.0]
            self.assertGreater(len(left_arm_armor), 40, "Expected left arm 3-tier pauldron and vambrace in CrimsonArmor")
            self.assertEqual(len(right_arm_armor), 0, "Right arm must stay unarmored (no right pauldron/vambrace)")
            self.assertGreater(len(right_arm_skin), 40, "Expected bare muscular right arm in Skin slot")

    def test_dart_ue5_rig_slots_and_animations(self) -> None:
        dart_ue5_glb = os.path.normpath(
            os.path.join(SCRIPT_DIR, "..", "SourceArt", "Dart", "Dart_UE5.glb")
        )
        if not os.path.isfile(dart_ue5_glb):
            self.skipTest("Dart_UE5.glb not present")
        gltf, blob = parse_glb(dart_ue5_glb)

        # Native UE5 Manny/Quinn 89-bone rig + weapon_r bone under hand_r
        self.assertEqual(len(gltf["skins"]), 1)
        joints = gltf["skins"][0]["joints"]
        self.assertGreaterEqual(len(joints), 89, f"Expected UE5 Manny rig >= 89 bones, got {len(joints)}")
        joint_names = [gltf["nodes"][j]["name"] for j in joints]
        for required in ("pelvis", "spine_01", "spine_03", "head", "upperarm_r", "upperarm_twist_01_r", "hand_r", "middle_01_r", "weapon_r", "weapon_back"):
            self.assertIn(required, joint_names, f"Missing UE5 bone {required}")
        hand_r_node = joints[joint_names.index("hand_r")]
        weapon_r_node = joints[joint_names.index("weapon_r")]
        spine_03_node = joints[joint_names.index("spine_03")]
        weapon_back_node = joints[joint_names.index("weapon_back")]
        self.assertIn(weapon_r_node, gltf["nodes"][hand_r_node].get("children", []), "weapon_r must be a child of hand_r")
        self.assertIn(weapon_back_node, gltf["nodes"][spine_03_node].get("children", []), "weapon_back must be a child of spine_03")

        # Exact 6 semantic material slots matching DART_MATERIAL_SLOTS
        expected_slots = list(synth_battle_skeletal.DART_MATERIAL_SLOTS)
        prims = gltf["meshes"][0]["primitives"]
        self.assertEqual(len(prims), 6)
        mat_names = [gltf["materials"][p["material"]]["name"] for p in prims]
        for expected in expected_slots:
            self.assertTrue(any(expected in m for m in mat_names), f"Missing Dart slot {expected} in {mat_names}")

        # Polycount budget & grounded height (~1.90 m)
        total_tris = 0
        min_y, max_y = 1e9, -1e9
        for prim in prims:
            positions = read_accessor(gltf, blob, prim["attributes"]["POSITION"])
            indices = read_accessor(gltf, blob, prim["indices"])
            weights = read_accessor(gltf, blob, prim["attributes"]["WEIGHTS_0"])
            total_tris += len(indices) // 3
            for p in positions:
                min_y = min(min_y, p[1])
                max_y = max(max_y, p[1])
            for w in weights:
                self.assertAlmostEqual(sum(w), 1.0, places=3)
        self.assertGreaterEqual(total_tris, 20000)
        self.assertLessEqual(total_tris, 80000)
        self.assertGreaterEqual(min_y, -0.02)
        self.assertLessEqual(min_y, 0.02)
        self.assertGreater(max_y, 1.80)

        # All 24 expected Battle Anim_* clips + 4 unarmed Field clips present with positive durations
        anims = {a["name"]: a for a in gltf["animations"]}
        expected_cues = list(synth_battle_skeletal.DART_BATTLE_CUES) + list(synth_battle_skeletal.DART_FIELD_CUES)
        self.assertEqual(len(expected_cues), 28)
        for cue in expected_cues:
            aname = f"Anim_{cue}"
            self.assertIn(aname, anims, f"Missing UE5 animation {aname}")
            anim = anims[aname]
            self.assertGreater(len(anim["channels"]), 20)
            samp0 = anim["samplers"][anim["channels"][0]["sampler"]]
            times = read_accessor(gltf, blob, samp0["input"])
            self.assertGreater(times[-1], 0.1)

        # Verify weapon_back diagonal sheath in FieldIdle (hilt over right shoulder, tip down-left behind back, above ground)
        fid_pose = evaluate_glb_pose_ue(gltf, blob, "Anim_FieldIdle", 0.25)
        wb_pos, wb_rot = fid_pose["weapon_back"]
        blade_tip_off = ue_quat_rotate_vec(wb_rot, (0.0, 0.0, 114.0))
        blade_tip = (wb_pos[0] + blade_tip_off[0], wb_pos[1] + blade_tip_off[1], wb_pos[2] + blade_tip_off[2])
        self.assertLess(wb_pos[1], -10.0, f"weapon_back hilt should sit behind Dart's back (UE -Y), got {wb_pos}")
        self.assertGreater(wb_pos[2], 140.0, f"weapon_back hilt should sit near right shoulder, got {wb_pos}")
        self.assertGreater(blade_tip[2], 35.0, f"weapon_back blade tip must stay clear of floor, got {blade_tip}")
        self.assertLess(blade_tip[2], wb_pos[2] - 75.0, f"weapon_back blade must point downward across back, got {blade_tip}")

        # Verify Battle RunForward keeps sword in natural forward grip (tip ahead of hand_r, not flipped backward!)
        brun_pose = evaluate_glb_pose_ue(gltf, blob, "Anim_RunForward", 0.25)
        wr_pos, wr_rot = brun_pose["weapon_r"]
        run_tip_off = ue_quat_rotate_vec(wr_rot, (0.0, 0.0, 114.0))
        run_tip = (wr_pos[0] + run_tip_off[0], wr_pos[1] + run_tip_off[1], wr_pos[2] + run_tip_off[2])
        self.assertGreater(run_tip[1], wr_pos[1] + 25.0, f"Battle RunForward sword should point forward, not reverse-grip back: wr={wr_pos} tip={run_tip}")
        self.assertGreater(run_tip[2], 15.0, f"Battle RunForward sword tip must stay clear of floor: {run_tip}")

    def test_dart_ue5_neck_face_and_ao_quality(self) -> None:
        prep_py = os.path.normpath(
            os.path.join(SCRIPT_DIR, "..", "SourceArt", "Dart", "prepare_dart_ue5_from_rodin.py")
        )
        with open(prep_py, encoding="utf-8") as f:
            prep_src = f.read()
        self.assertIn('"--extra-rodin-fbx"', prep_src)
        self.assertIn('action="append"', prep_src)

        dart_ue5_glb = os.path.normpath(
            os.path.join(SCRIPT_DIR, "..", "SourceArt", "Dart", "Dart_UE5.glb")
        )
        orm_png = os.path.normpath(
            os.path.join(SCRIPT_DIR, "..", "SourceArt", "Dart", "Textures", "T_Dart_Atlas_ORM.png")
        )
        if not os.path.isfile(dart_ue5_glb) or not os.path.isfile(orm_png):
            self.skipTest("Dart_UE5.glb or T_Dart_Atlas_ORM.png not present")

        gltf, blob = parse_glb(dart_ue5_glb)
        prims = gltf["meshes"][0]["primitives"]
        mat_names = [gltf["materials"][p["material"]]["name"] for p in prims]

        def prim_for(slot_substring: str) -> dict:
            for p, m in zip(prims, mat_names):
                if slot_substring in m:
                    return p
            raise AssertionError(f"Missing slot {slot_substring} in {mat_names}")

        # 1. HeadbandRed must NOT grab front face/lips/chin/neck triangles (154 <= z < 168.5 cm)
        band_prim = prim_for("HeadbandRed")
        band_pos = [ue_convert_vec3(p) for p in read_accessor(gltf, blob, band_prim["attributes"]["POSITION"])]
        band_idx = read_accessor(gltf, blob, band_prim["indices"])
        bad_band = []
        for t in range(0, len(band_idx), 3):
            vs = [band_pos[band_idx[t + k]] for k in range(3)]
            cx = sum(v[0] for v in vs) / 3.0
            cy = sum(v[1] for v in vs) / 3.0
            cz = sum(v[2] for v in vs) / 3.0
            if 154.0 <= cz < 168.5 and cy > -6.0 and abs(cx) < 8.0:
                bad_band.append((round(cx, 2), round(cy, 2), round(cz, 2)))
        self.assertEqual(bad_band, [], f"Misclassified HeadbandRed tris on front face/neck: {bad_band[:5]}")

        # 2. DarkCloth collar wraps smoothly above 158 cm (up to ~162 cm) without hard 158 cm slice
        dark_prim = prim_for("DarkCloth")
        dark_pos = [ue_convert_vec3(p) for p in read_accessor(gltf, blob, dark_prim["attributes"]["POSITION"])]
        dark_idx = read_accessor(gltf, blob, dark_prim["indices"])
        collar_above_158 = 0
        for t in range(0, len(dark_idx), 3):
            vs = [dark_pos[dark_idx[t + k]] for k in range(3)]
            cx = sum(v[0] for v in vs) / 3.0
            cz = sum(v[2] for v in vs) / 3.0
            if 158.2 <= cz <= 163.0 and abs(cx) < 12.0:
                collar_above_158 += 1
        self.assertGreater(collar_above_158, 20, f"Expected DarkCloth collar tris in 158.2..163 cm, got {collar_above_158}")

        # 3. Skin face-tile UVs cover crisp front face (>= 159.5 cm) without projecting lower-neck collar (< 159.0 cm)
        skin_prim = prim_for("Skin")
        skin_pos = [ue_convert_vec3(p) for p in read_accessor(gltf, blob, skin_prim["attributes"]["POSITION"])]
        skin_uvs = read_accessor(gltf, blob, skin_prim["attributes"]["TEXCOORD_0"])
        skin_idx = read_accessor(gltf, blob, skin_prim["indices"])
        low_neck_in_face_tile = []
        for t in range(0, len(skin_idx), 3):
            idxs = [skin_idx[t + k] for k in range(3)]
            cz = sum(skin_pos[i][2] for i in idxs) / 3.0
            min_u = min(skin_uvs[i][0] for i in idxs)
            if cz < 159.0 and min_u >= 0.75:
                low_neck_in_face_tile.append(round(cz, 2))
        self.assertEqual(low_neck_in_face_tile, [], f"Lower-neck tris < 159 cm mapped onto face tile: {low_neck_in_face_tile[:5]}")

        # 4. 4K ORM AO floor lifted from 0.48 (min uint8 R >= 121) + authentic forged-steel metallic/roughness on CrimsonArmor
        import capture_seles_shots
        orm_w, orm_h, rgba = capture_seles_shots.read_png_rgba(orm_png)
        min_ao_u8 = min(rgba[0::4])
        self.assertGreaterEqual(min_ao_u8, 121, f"Expected AO floor >= 0.48 (122/255), got {min_ao_u8}/255")

        armor_prim = prim_for("CrimsonArmor")
        armor_uvs = read_accessor(gltf, blob, armor_prim["attributes"]["TEXCOORD_0"])
        met_samples = []
        rgh_samples = []
        for u_val, v_val in armor_uvs[::4]:
            px = min(orm_w - 1, max(0, int(u_val * orm_w)))
            py = min(orm_h - 1, max(0, int(v_val * orm_h)))
            off = (py * orm_w + px) * 4
            rgh_samples.append(rgba[off + 1] / 255.0)
            met_samples.append(rgba[off + 2] / 255.0)
        mean_armor_met = sum(met_samples) / len(met_samples)
        mean_armor_rgh = sum(rgh_samples) / len(rgh_samples)
        self.assertGreaterEqual(mean_armor_met, 0.80, f"CrimsonArmor ORM Metallic too low (reads plastic!): {mean_armor_met:.2f}")
        self.assertLessEqual(mean_armor_rgh, 0.36, f"CrimsonArmor ORM Roughness too matte: {mean_armor_rgh:.2f}")

    def test_dart_ue5_energetic_stances_fidget_and_additions(self) -> None:
        dart_ue5_glb = os.path.normpath(
            os.path.join(SCRIPT_DIR, "..", "SourceArt", "Dart", "Dart_UE5.glb")
        )
        if not os.path.isfile(dart_ue5_glb):
            self.skipTest("Dart_UE5.glb not present")
        gltf, blob = parse_glb(dart_ue5_glb)

        anims = {a["name"]: a for a in gltf["animations"]}
        expected_28 = [f"Anim_{c}" for c in synth_battle_skeletal.DART_BATTLE_CUES + synth_battle_skeletal.DART_FIELD_CUES]
        self.assertEqual(len(expected_28), 28)
        for aname in expected_28:
            self.assertIn(aname, anims, f"Missing clip {aname} in Dart_UE5.glb")

        def blade_tip_ue(pose: dict, length_cm: float = 114.0) -> tuple[float, float, float]:
            wr_pos, wr_rot = pose["weapon_r"]
            off = ue_quat_rotate_vec(wr_rot, (0.0, 0.0, length_cm))
            return (wr_pos[0] + off[0], wr_pos[1] + off[1], wr_pos[2] + off[2])

        def dist3(a: tuple[float, float, float], b: tuple[float, float, float]) -> float:
            return math.sqrt((a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2 + (a[2] - b[2]) ** 2)

        def point_to_segment_dist(
            p: tuple[float, float, float],
            a: tuple[float, float, float],
            b: tuple[float, float, float],
        ) -> float:
            ab = (b[0] - a[0], b[1] - a[1], b[2] - a[2])
            ap = (p[0] - a[0], p[1] - a[1], p[2] - a[2])
            ab_len2 = ab[0] ** 2 + ab[1] ** 2 + ab[2] ** 2
            if ab_len2 < 1e-8:
                return dist3(p, a)
            t = max(0.0, min(1.0, (ap[0] * ab[0] + ap[1] * ab[1] + ap[2] * ab[2]) / ab_len2))
            proj = (a[0] + t * ab[0], a[1] + t * ab[1], a[2] + t * ab[2])
            return dist3(p, proj)

        def anim_times(aname: str) -> list[float]:
            anim = anims[aname]
            samp = anim["samplers"][anim["channels"][0]["sampler"]]
            return [float(t) for t in read_accessor(gltf, blob, samp["input"])]

        def anim_duration(aname: str) -> float:
            return anim_times(aname)[-1]

        def quat_yaw_deg(q: tuple[float, float, float, float]) -> float:
            fwd = ue_quat_rotate_vec(q, (0.0, 1.0, 0.0))
            return math.degrees(math.atan2(fwd[0], fwd[1]))

        # 0. Frame-0 timestamp integrity & loop closure / single-frame smoothness on looping stances
        for aname in expected_28:
            t0 = anim_times(aname)[0]
            self.assertLessEqual(abs(t0), 1e-4, f"{aname} first keyframe timestamp {t0:.4f} != 0.0")

        loop_step_limits = {
            "Anim_FieldIdle": 1.2,
            "Anim_Idle": 1.2,
            "Anim_DefendLoop": 1.2,
            "Anim_AscendedIdle": 1.2,
            "Anim_VictoryLoop": 1.8,
        }
        for aname, max_step_cm in loop_step_limits.items():
            p0 = evaluate_glb_pose_ue(gltf, blob, aname, 0.0)
            p1 = evaluate_glb_pose_ue(gltf, blob, aname, 1.0)
            for bname in ("pelvis", "foot_l", "foot_r", "hand_l", "hand_r", "head"):
                close_d = dist3(p0[bname][0], p1[bname][0])
                self.assertLessEqual(close_d, 0.5, f"{aname} loop closure delta on {bname} = {close_d:.2f} cm > 0.5")
            ts = anim_times(aname)
            dur = ts[-1]
            frame_poses = [evaluate_glb_pose_ue(gltf, blob, aname, t / dur) for t in ts]
            pel_steps = [dist3(a["pelvis"][0], b["pelvis"][0]) for a, b in zip(frame_poses, frame_poses[1:])]
            self.assertLessEqual(
                max(pel_steps),
                max_step_cm,
                f"{aname} pelvis single-frame jump {max(pel_steps):.2f} cm > {max_step_cm}",
            )
            for idx, p in enumerate(frame_poses):
                for bname in ("ball_l", "ball_r", "foot_l", "foot_r"):
                    self.assertGreaterEqual(p[bname][0][2], -0.5, f"{aname}@{idx} {bname} clipped floor: {p[bname][0]}")

        def lower_grip_ue(pose: dict, offset_cm: float = -12.5) -> tuple[float, float, float]:
            wr_pos, wr_rot = pose["weapon_r"]
            off = ue_quat_rotate_vec(wr_rot, (0.0, 0.0, offset_cm))
            return (wr_pos[0] + off[0], wr_pos[1] + off[1], wr_pos[2] + off[2])

        def left_palm_ue(pose: dict) -> tuple[float, float, float]:
            ha_l = pose["hand_l"][0]
            m1_l = pose.get("middle_01_l", pose["hand_l"])[0]
            return (
                ha_l[0] + 0.78 * (m1_l[0] - ha_l[0]),
                ha_l[1] + 0.78 * (m1_l[1] - ha_l[1]),
                ha_l[2] + 0.78 * (m1_l[2] - ha_l[2]),
            )

        def finger_radial_to_handle_ue(pose: dict, bone_name: str) -> float:
            wr_pos, wr_rot = pose["weapon_r"]
            axis = ue_quat_rotate_vec(wr_rot, (0.0, 0.0, 1.0))
            p = pose[bone_name][0]
            v = (p[0] - wr_pos[0], p[1] - wr_pos[1], p[2] - wr_pos[2])
            proj = v[0] * axis[0] + v[1] * axis[1] + v[2] * axis[2]
            perp = (v[0] - proj * axis[0], v[1] - proj * axis[1], v[2] - proj * axis[2])
            return math.sqrt(perp[0] ** 2 + perp[1] ** 2 + perp[2] ** 2)

        # 1. Authentic calm grounded Anim_FieldIdle kinematics (zero whole-body swaying, natural relaxed arms)
        fid_poses = [evaluate_glb_pose_ue(gltf, blob, "Anim_FieldIdle", k / 24.0) for k in range(25)]
        fid_gaps = [
            math.hypot(p["foot_l"][0][0] - p["foot_r"][0][0], p["foot_l"][0][1] - p["foot_r"][0][1])
            for p in fid_poses
        ]
        fid_pelx = [p["pelvis"][0][0] for p in fid_poses]
        fid_pely = [p["pelvis"][0][1] for p in fid_poses]
        fid_pelz = [p["pelvis"][0][2] for p in fid_poses]
        self.assertGreaterEqual(sum(fid_gaps) / len(fid_gaps), 30.0, f"FieldIdle foot separation too narrow: {fid_gaps[:5]}")
        self.assertLessEqual(max(fid_pelx) - min(fid_pelx), 1.5, f"FieldIdle pelvis sways laterally: {min(fid_pelx):.2f}..{max(fid_pelx):.2f}")
        self.assertLessEqual(max(fid_pely) - min(fid_pely), 1.5, f"FieldIdle pelvis sways fore/aft: {min(fid_pely):.2f}..{max(fid_pely):.2f}")
        self.assertLessEqual(max(fid_pelz) - min(fid_pelz), 1.5, f"FieldIdle pelvis bounces excessively: {min(fid_pelz):.2f}..{max(fid_pelz):.2f}")
        for idx, p in enumerate(fid_poses):
            sh_diff = abs(p["upperarm_l"][0][2] - p["upperarm_r"][0][2])
            self.assertLessEqual(sh_diff, 4.0, f"FieldIdle@{idx} shoulder tilt {sh_diff:.2f} cm > 4.0")
            self.assertLessEqual(abs(p["hand_l"][0][0]), 32.0, f"FieldIdle@{idx} left arm stuck out in A-pose: x={p['hand_l'][0][0]:.1f}")
            self.assertLessEqual(abs(p["hand_r"][0][0]), 32.0, f"FieldIdle@{idx} right arm stuck out in A-pose: x={p['hand_r'][0][0]:.1f}")

        # 2. Authentic LoD two-handed Anim_Idle (Battle Ready) kinematics & blade clearance from left forearm/hand
        idl_poses = [evaluate_glb_pose_ue(gltf, blob, "Anim_Idle", k / 24.0) for k in range(25)]
        idl_gaps = [
            math.hypot(p["foot_l"][0][0] - p["foot_r"][0][0], p["foot_l"][0][1] - p["foot_r"][0][1])
            for p in idl_poses
        ]
        idl_pelx = [p["pelvis"][0][0] for p in idl_poses]
        idl_pely = [p["pelvis"][0][1] for p in idl_poses]
        idl_pelz = [p["pelvis"][0][2] for p in idl_poses]
        idl_tipz = [blade_tip_ue(p)[2] for p in idl_poses]
        self.assertGreaterEqual(sum(idl_gaps) / len(idl_gaps), 36.0, f"Battle Idle foot separation too narrow: {idl_gaps[:5]}")
        self.assertLessEqual(max(idl_pelx) - min(idl_pelx), 1.5, f"Battle Idle pelvis sways laterally: {min(idl_pelx):.2f}..{max(idl_pelx):.2f}")
        self.assertLessEqual(max(idl_pely) - min(idl_pely), 1.5, f"Battle Idle pelvis sways fore/aft: {min(idl_pely):.2f}..{max(idl_pely):.2f}")
        self.assertGreaterEqual(max(idl_pelz) - min(idl_pelz), 0.3, f"Battle Idle lacks subtle combat breath: {min(idl_pelz):.2f}..{max(idl_pelz):.2f}")
        self.assertLessEqual(max(idl_pelz) - min(idl_pelz), 2.0, f"Battle Idle bounces excessively: {min(idl_pelz):.2f}..{max(idl_pelz):.2f}")
        self.assertGreaterEqual(min(idl_tipz), 180.0, f"Battle Idle broadblade not held upright vertical: minZ={min(idl_tipz):.1f}")
        idl_grip_err = max(dist3(left_palm_ue(p), lower_grip_ue(p)) for p in idl_poses)
        self.assertLessEqual(idl_grip_err, 8.0, f"Battle Idle left palm off broadblade lower grip: {idl_grip_err:.1f} cm")
        self.assertLessEqual(max(finger_radial_to_handle_ue(p, "middle_03_r") for p in idl_poses), 4.5, "Battle Idle right fingers not wrapped tightly around handle")
        self.assertLessEqual(max(finger_radial_to_handle_ue(p, "middle_03_l") for p in idl_poses), 4.5, "Battle Idle left fingers not wrapped tightly around handle")
        min_guard_clear = min(
            min(
                point_to_segment_dist(p["lowerarm_l"][0], p["weapon_r"][0], blade_tip_ue(p)),
                point_to_segment_dist(p["hand_l"][0], p["weapon_r"][0], blade_tip_ue(p)),
            )
            for p in idl_poses
        )
        self.assertGreaterEqual(
            min_guard_clear,
            10.0,
            f"Battle Idle broadblade too close to lowerarm_l/hand_l: {min_guard_clear:.1f} cm",
        )

        # 3. Anim_FieldIdleFidget kinematics: >= 2.2s, starts/ends cleanly on FieldIdle@0, grounded, 2 right-boot taps + head glances
        self.assertGreaterEqual(anim_duration("Anim_FieldIdleFidget"), 2.2)
        fid0 = fid_poses[0]
        fidget_poses = [evaluate_glb_pose_ue(gltf, blob, "Anim_FieldIdleFidget", k / 60.0) for k in range(61)]
        for end_idx in (0, -1):
            for bname in ("pelvis", "hand_l", "hand_r", "foot_l", "foot_r"):
                self.assertLessEqual(
                    dist3(fidget_poses[end_idx][bname][0], fid0[bname][0]),
                    0.5,
                    f"FieldIdleFidget end({end_idx}) {bname} does not close smoothly onto FieldIdle@0",
                )
        for idx, p in enumerate(fidget_poses):
            for bname in ("ball_l", "ball_r", "foot_l", "foot_r"):
                self.assertGreaterEqual(p[bname][0][2], -0.5, f"FieldIdleFidget@{idx} {bname} clipped floor: {p[bname][0]}")
        max_arm_diff = max(
            max(dist3(p["hand_l"][0], fid0["hand_l"][0]), dist3(p["hand_r"][0], fid0["hand_r"][0]))
            for p in fidget_poses
        )
        foot_r_zs = [p["foot_r"][0][2] for p in fidget_poses]
        head_yaws = [quat_yaw_deg(p["head"][1]) for p in fidget_poses]
        self.assertGreaterEqual(max_arm_diff, 12.0, f"FieldIdleFidget arms barely move: max_diff={max_arm_diff:.1f}")
        self.assertGreaterEqual(max(foot_r_zs) - min(foot_r_zs), 2.5, f"FieldIdleFidget lacks boot-tap lift: {min(foot_r_zs):.1f}..{max(foot_r_zs):.1f}")
        # Verify two distinct tap peaks separated by an intermediate downward touch
        min_frz = min(foot_r_zs)
        tap_peaks = [
            i for i in range(1, len(foot_r_zs) - 1)
            if foot_r_zs[i] >= foot_r_zs[i - 1]
            and foot_r_zs[i] >= foot_r_zs[i + 1]
            and (foot_r_zs[i] - min_frz) >= 2.0
            and (foot_r_zs[i] > foot_r_zs[i - 1] or foot_r_zs[i] > foot_r_zs[i + 1])
        ]
        self.assertGreaterEqual(len(tap_peaks), 2, f"FieldIdleFidget expected >= 2 boot-tap peaks, got {tap_peaks}: {foot_r_zs[::3]}")
        trough_between = min(foot_r_zs[tap_peaks[0] : tap_peaks[-1] + 1])
        self.assertLessEqual(trough_between - min_frz, 1.2, f"FieldIdleFidget lacks down-tap trough between taps: {trough_between - min_frz:.2f}")
        self.assertGreaterEqual(max(head_yaws) - min(head_yaws), 18.0, f"FieldIdleFidget head yaw range too small: {min(head_yaws):.1f}..{max(head_yaws):.1f}")

        # 3b. VictoryLoop, DefendLoop, AscendedIdle, FieldRun invariants
        vic_poses = [evaluate_glb_pose_ue(gltf, blob, "Anim_VictoryLoop", k / 24.0) for k in range(25)]
        vic_pelz = [p["pelvis"][0][2] for p in vic_poses]
        vic_tipz = [blade_tip_ue(p)[2] for p in vic_poses]
        self.assertGreaterEqual(max(vic_pelz) - min(vic_pelz), 1.5, f"VictoryLoop lacks energetic bounce: {min(vic_pelz):.2f}..{max(vic_pelz):.2f}")
        self.assertGreaterEqual(max(vic_tipz), 180.0, f"VictoryLoop sword not held high aloft: maxTipZ={max(vic_tipz):.1f}")
        self.assertGreaterEqual(max(p["hand_l"][0][2] for p in vic_poses), 112.0, "VictoryLoop left fist not raised to chest triumph")

        def_poses = [evaluate_glb_pose_ue(gltf, blob, "Anim_DefendLoop", k / 16.0) for k in range(17)]
        def_avg_pelz = sum(p["pelvis"][0][2] for p in def_poses) / len(def_poses)
        def_avg_gap = sum(math.hypot(p["foot_l"][0][0] - p["foot_r"][0][0], p["foot_l"][0][1] - p["foot_r"][0][1]) for p in def_poses) / len(def_poses)
        fid_avg_pelz = sum(fid_pelz) / len(fid_pelz)
        self.assertLessEqual(def_avg_pelz, fid_avg_pelz - 6.0, f"DefendLoop stance not braced below FieldIdle: avg pelZ={def_avg_pelz:.1f} vs {fid_avg_pelz:.1f}")
        self.assertGreaterEqual(def_avg_gap, 40.0, f"DefendLoop foot gap too narrow: {def_avg_gap:.1f}")
        self.assertGreaterEqual(min(p["hand_l"][0][1] for p in def_poses), 15.0, "DefendLoop left guard hand not forward")
        def_grip_err = max(dist3(left_palm_ue(p), lower_grip_ue(p)) for p in def_poses)
        self.assertLessEqual(def_grip_err, 8.0, f"DefendLoop left palm off broadblade lower grip: {def_grip_err:.1f} cm")
        self.assertLessEqual(max(finger_radial_to_handle_ue(p, "middle_03_r") for p in def_poses), 4.5, "DefendLoop right fingers not wrapped tightly around handle")
        self.assertLessEqual(max(finger_radial_to_handle_ue(p, "middle_03_l") for p in def_poses), 4.5, "DefendLoop left fingers not wrapped tightly around handle")
        # Authentic PS1 LoD horizontal cross-chest guard: hands raised on left-front (+X), broadblade sweeps horizontally across torso centerline to far right (-X)!
        self.assertGreaterEqual(
            min(p["weapon_r"][0][0] for p in def_poses),
            2.0,
            f"DefendLoop crossguard not positioned across centerline (+X): min wrX={min(p['weapon_r'][0][0] for p in def_poses):.1f}",
        )
        self.assertLessEqual(
            max(blade_tip_ue(p)[0] for p in def_poses),
            -40.0,
            f"DefendLoop broadblade tip does not sweep across chest to -X: max tipX={max(blade_tip_ue(p)[0] for p in def_poses):.1f}",
        )
        self.assertGreaterEqual(
            min(abs(blade_tip_ue(p)[0] - p["weapon_r"][0][0]) for p in def_poses),
            75.0,
            "DefendLoop broadblade not braced horizontally across chest",
        )
        self.assertLessEqual(max(blade_tip_ue(p)[2] for p in def_poses), 185.0, "DefendLoop broadblade held vertical instead of horizontal")

        asc_poses = [evaluate_glb_pose_ue(gltf, blob, "Anim_AscendedIdle", k / 16.0) for k in range(17)]
        asc_avg_gap = sum(math.hypot(p["foot_l"][0][0] - p["foot_r"][0][0], p["foot_l"][0][1] - p["foot_r"][0][1]) for p in asc_poses) / len(asc_poses)
        self.assertGreaterEqual(asc_avg_gap, 40.0, f"AscendedIdle foot gap too narrow: {asc_avg_gap:.1f}")
        self.assertGreaterEqual(max(blade_tip_ue(p)[2] for p in asc_poses), 150.0, "AscendedIdle broadblade not raised aloft")
        self.assertGreaterEqual(max(p["hand_l"][0][2] for p in asc_poses), 125.0, "AscendedIdle left gauntlet not raised")

        run_poses = [evaluate_glb_pose_ue(gltf, blob, "Anim_FieldRun", k / 24.0) for k in range(25)]
        run_lean = sum(p["head"][0][1] - p["pelvis"][0][1] for p in run_poses) / len(run_poses)
        run_sh_tilt = max(abs(p["upperarm_l"][0][2] - p["upperarm_r"][0][2]) for p in run_poses)
        self.assertGreaterEqual(run_lean, 8.0, f"FieldRun lacks forward sprint lean: {run_lean:.1f} cm")
        self.assertLessEqual(run_sh_tilt, 6.0, f"FieldRun shoulder tilt too high: {run_sh_tilt:.1f} cm")
        self.assertGreaterEqual(max(p["foot_l"][0][1] for p in run_poses) - min(p["foot_l"][0][1] for p in run_poses), 30.0)
        self.assertGreaterEqual(max(p["foot_r"][0][1] for p in run_poses) - min(p["foot_r"][0][1] for p in run_poses), 30.0)

        # 4. Addition choreography invariants
        leap_poses = [evaluate_glb_pose_ue(gltf, blob, "Anim_SlashLeapSlam", k / 24.0) for k in range(25)]
        leap_pelz = [p["pelvis"][0][2] for p in leap_poses]
        leap_apex_tipz = max(blade_tip_ue(p)[2] for k, p in enumerate(leap_poses) if 0.20 <= k / 24.0 <= 0.40)
        leap_imp = evaluate_glb_pose_ue(gltf, blob, "Anim_SlashLeapSlam", 0.52)
        leap_imp_tip = blade_tip_ue(leap_imp)
        self.assertGreaterEqual(
            max(leap_pelz) - leap_pelz[0],
            28.0,
            f"SlashLeapSlam lift too small: start={leap_pelz[0]:.1f} peak={max(leap_pelz):.1f}",
        )
        self.assertGreater(leap_imp_tip[1], 50.0, f"SlashLeapSlam@0.52 blade tip not forward: {leap_imp_tip}")
        self.assertGreater(leap_imp_tip[2], 5.0, f"SlashLeapSlam@0.52 blade tip clipped floor: {leap_imp_tip}")
        self.assertGreaterEqual(leap_apex_tipz - leap_imp_tip[2], 60.0, f"SlashLeapSlam did not plunge cleanly: apex={leap_apex_tipz:.1f} imp={leap_imp_tip[2]:.1f}")

        spin_poses = [evaluate_glb_pose_ue(gltf, blob, "Anim_SlashSpin", k / 32.0) for k in range(33)]
        yaws = [quat_yaw_deg(p["pelvis"][1]) for p in spin_poses]
        total_yaw_sweep = 0.0
        for a, b in zip(yaws, yaws[1:]):
            delta = (b - a + 180.0) % 360.0 - 180.0
            total_yaw_sweep += abs(delta)
        spin_imp = evaluate_glb_pose_ue(gltf, blob, "Anim_SlashSpin", 0.48)
        spin_imp_tip = blade_tip_ue(spin_imp)
        self.assertGreaterEqual(total_yaw_sweep, 180.0, f"SlashSpin yaw sweep too small: {total_yaw_sweep:.1f} deg")
        self.assertGreaterEqual(math.hypot(spin_imp_tip[0], spin_imp_tip[1]), 95.0, f"SlashSpin@0.48 blade sweep radius too small: {spin_imp_tip}")
        self.assertGreaterEqual(spin_imp["pelvis"][0][2], 75.0, f"SlashSpin@0.48 pelvis dropped too low: {spin_imp['pelvis'][0]}")

        kick_poses = [evaluate_glb_pose_ue(gltf, blob, "Anim_SlashKick", k / 24.0) for k in range(25)]
        kick_impact_peak = max(
            max(p["foot_r"][0][2], p["foot_l"][0][2])
            for k, p in enumerate(kick_poses)
            if 0.30 <= k / 24.0 <= 0.58
        )
        kick_imp = evaluate_glb_pose_ue(gltf, blob, "Anim_SlashKick", 0.44)
        kick_imp_tip = blade_tip_ue(kick_imp)
        self.assertGreaterEqual(kick_impact_peak, 45.0, f"SlashKick foot height too low at impact: {kick_impact_peak:.1f} cm")
        self.assertGreaterEqual(max(kick_imp["foot_r"][0][2], kick_imp["foot_l"][0][2]), 55.0, f"SlashKick@0.44 kick foot too low: fr={kick_imp['foot_r'][0][2]:.1f}")
        self.assertLessEqual(kick_imp_tip[1], -35.0, f"SlashKick@0.44 sword not swept back out of kick arc: {kick_imp_tip}")
        self.assertGreaterEqual(kick_imp_tip[2], 25.0, f"SlashKick@0.44 sword tip too close to floor: {kick_imp_tip}")

        thrust_imp = evaluate_glb_pose_ue(gltf, blob, "Anim_SlashThrust", 0.42)
        upper_wind = evaluate_glb_pose_ue(gltf, blob, "Anim_SlashUppercut", 0.20)
        upper_imp = evaluate_glb_pose_ue(gltf, blob, "Anim_SlashUppercut", 0.46)
        thrust_tip = blade_tip_ue(thrust_imp)
        upper_wind_tip = blade_tip_ue(upper_wind)
        upper_imp_tip = blade_tip_ue(upper_imp)
        self.assertGreater(thrust_imp["hand_r"][0][1], 20.0, f"SlashThrust hand_r not forward: {thrust_imp['hand_r'][0]}")
        self.assertGreater(thrust_tip[1], 65.0, f"SlashThrust blade tip not forward: {thrust_tip}")
        self.assertGreater(thrust_tip[2], 15.0, f"SlashThrust blade tip floor clearance: {thrust_tip}")
        self.assertGreater(upper_imp["hand_r"][0][1], 15.0, f"SlashUppercut hand_r not forward: {upper_imp['hand_r'][0]}")
        self.assertGreater(upper_imp_tip[2] - upper_wind_tip[2], 35.0, f"SlashUppercut did not rise cleanly: wind={upper_wind_tip} imp={upper_imp_tip}")
        self.assertGreaterEqual(dist3(thrust_tip, upper_imp_tip), 30.0, "SlashThrust and SlashUppercut impact poses not distinct")


if __name__ == "__main__":
    unittest.main()
