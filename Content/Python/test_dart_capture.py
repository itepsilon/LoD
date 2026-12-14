"""Unit tests for UE5 Dart 8-shot Metal RHI capture harness and PNG validation."""
from __future__ import annotations

import os
import subprocess
import sys
import tempfile
import types
import unittest
from unittest import mock

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
if SCRIPT_DIR not in sys.path:
    sys.path.insert(0, SCRIPT_DIR)

import capture_seles_shots as css  # noqa: E402
import capture_dart_shots as cds  # noqa: E402


EXPECTED_SHOT_NAMES: tuple[str, ...] = (
    "01_Seles_FieldStand_Front",
    "02_Seles_FieldStand_Back",
    "03_Seles_FieldFidget",
    "04_Seles_Face_CloseUp",
    "05_Battle_ReadyStance",
    "06_Battle_Addition_Spin",
    "07_Battle_Addition_LeapSlam",
    "08_Battle_DefendGuard",
)

EXPECTED_ANIM_NAMES: dict[str, str] = {
    "01_Seles_FieldStand_Front": "Anim_FieldIdle",
    "02_Seles_FieldStand_Back": "Anim_FieldIdle",
    "03_Seles_FieldFidget": "Anim_FieldIdleFidget",
    "04_Seles_Face_CloseUp": "Anim_FieldIdle",
    "05_Battle_ReadyStance": "Anim_Idle",
    "06_Battle_Addition_Spin": "Anim_SlashSpin",
    "07_Battle_Addition_LeapSlam": "Anim_SlashLeapSlam",
    "08_Battle_DefendGuard": "Anim_DefendLoop",
}


class TestDartCaptureSpecs(unittest.TestCase):
    def test_eight_shot_names_order_and_resolution(self) -> None:
        self.assertEqual(cds.CAPTURE_WIDTH, 1600)
        self.assertEqual(cds.CAPTURE_HEIGHT, 900)
        self.assertEqual(len(cds.DART_SHOT_SPECS), 8)
        self.assertEqual(tuple(s.shot_name for s in cds.DART_SHOT_SPECS), EXPECTED_SHOT_NAMES)

    def test_four_seles_and_four_battle_arena_phase_split_and_sockets(self) -> None:
        seles_shots = [s for s in cds.DART_SHOT_SPECS if s.phase == "seles"]
        arena_shots = [s for s in cds.DART_SHOT_SPECS if s.phase == "arena"]
        self.assertEqual(len(seles_shots), 4)
        self.assertEqual(len(arena_shots), 4)
        self.assertEqual(
            [s.shot_name for s in seles_shots],
            list(EXPECTED_SHOT_NAMES[:4]),
        )
        self.assertEqual(
            [s.shot_name for s in arena_shots],
            list(EXPECTED_SHOT_NAMES[4:]),
        )
        for shot in seles_shots:
            self.assertEqual(shot.map_path, cds.SELES_MAP_PATH)
            self.assertEqual(shot.weapon_socket, "weapon_back")
        for shot in arena_shots:
            self.assertEqual(shot.map_path, cds.BATTLE_ARENA_MAP_PATH)
            self.assertEqual(shot.weapon_socket, "weapon_r")

    def test_clips_normalized_times_and_portrait_fov(self) -> None:
        for shot in cds.DART_SHOT_SPECS:
            self.assertEqual(shot.anim_name, EXPECTED_ANIM_NAMES[shot.shot_name])
            self.assertGreaterEqual(shot.norm_time, 0.0)
            self.assertLessEqual(shot.norm_time, 1.0)
            self.assertGreaterEqual(shot.fov_deg, 28.0)
            self.assertLessEqual(shot.fov_deg, 75.0)
            rot = cds.compute_look_at_rotator_deg(shot.eye, shot.look)
            self.assertEqual(len(rot), 3)

        face_shot = next(s for s in cds.DART_SHOT_SPECS if s.shot_name == "04_Seles_Face_CloseUp")
        self.assertAlmostEqual(face_shot.fov_deg, 36.0, places=3)

        spin_shot = next(s for s in cds.DART_SHOT_SPECS if s.shot_name == "06_Battle_Addition_Spin")
        self.assertGreaterEqual(spin_shot.norm_time, 0.40)
        self.assertLessEqual(spin_shot.norm_time, 0.48)

        leap_shot = next(s for s in cds.DART_SHOT_SPECS if s.shot_name == "07_Battle_Addition_LeapSlam")
        self.assertGreaterEqual(leap_shot.norm_time, 0.32)
        self.assertLessEqual(leap_shot.norm_time, 0.46)

    def test_orientation_and_dry_reuse_of_seles_helpers(self) -> None:
        # SkeletalMeshComponent in AFieldHeroCharacter & ABattleCombatantActor has RelativeRotation (0, -90, 0)
        self.assertAlmostEqual(cds.skeletal_actor_yaw_for_facing(0.0), -90.0)
        self.assertAlmostEqual(cds.skeletal_actor_yaw_for_facing(90.0), 0.0)
        self.assertAlmostEqual(cds.skeletal_actor_yaw_for_facing(180.0), 90.0)

        # Verify DRY reuse of PNG & math helpers directly from capture_seles_shots
        self.assertIs(cds.write_png_rgba, css.write_png_rgba)
        self.assertIs(cds.read_png_rgba, css.read_png_rgba)
        self.assertIs(cds.validate_png_shot, css.validate_png_shot)
        self.assertIs(cds.compute_look_at_rotator_deg, css.compute_look_at_rotator_deg)
        self.assertIn("SkeletalMeshes", cds.DART_SHOW_FLAG_NAMES)

    def test_arena_layout_counts_match_cpp_placement(self) -> None:
        layout = cds.build_arena_layout((0.0, 0.0, 0.0))
        self.assertEqual(len(layout["columns"]), 10)
        self.assertEqual(len(layout["broken_arches"]), 4)
        self.assertEqual(len(layout["balustrades"]), 10)
        self.assertEqual(len(layout["braziers"]), 6)
        self.assertEqual(len(layout["brazier_lights"]), 6)
        self.assertEqual(len(layout["monoliths"]), 8)

    def test_validate_only_cli_passes_valid_set_and_rejects_missing_or_corrupt_shots(self) -> None:
        w, h = 8, 6
        valid_px = bytearray()
        for y in range(h):
            for x in range(w):
                valid_px.extend((95 + x * 12, 105 + y * 15, 90 + (x + y) * 6, 255))

        with tempfile.TemporaryDirectory() as tmp:
            for idx, name in enumerate(EXPECTED_SHOT_NAMES):
                if idx == 7:
                    continue
                css.write_png_rgba(os.path.join(tmp, f"{name}.png"), w, h, bytes(valid_px))

            # Missing 8th shot -> fails
            with self.assertRaises(RuntimeError):
                cds.validate_all_dart_shots(tmp, expected_width=w, expected_height=h)

            # Write 8th shot -> passes
            css.write_png_rgba(os.path.join(tmp, f"{EXPECTED_SHOT_NAMES[7]}.png"), w, h, bytes(valid_px))
            all_stats = cds.validate_all_dart_shots(tmp, expected_width=w, expected_height=h)
            self.assertEqual(len(all_stats), 8)

            # Overwrite one shot with flat unrendered gray -> fails
            css.write_png_rgba(os.path.join(tmp, f"{EXPECTED_SHOT_NAMES[2]}.png"), w, h, bytes([128, 128, 128, 255] * (w * h)))
            with self.assertRaises(RuntimeError):
                cds.validate_all_dart_shots(tmp, expected_width=w, expected_height=h)

            # Overwrite with valid pixels -> CLI --validate-only checks real 1600x900 dimensions, so 8x6 fails CLI
            css.write_png_rgba(os.path.join(tmp, f"{EXPECTED_SHOT_NAMES[2]}.png"), w, h, bytes(valid_px))
            proc_bad_dim = subprocess.run(
                [sys.executable, os.path.join(SCRIPT_DIR, "capture_dart_shots.py"), "--validate-only", "--output-dir", tmp],
                capture_output=True,
                text=True,
            )
            self.assertNotEqual(proc_bad_dim.returncode, 0)

        # Verify real 1600x900 CLI --validate-only passes when all 8 varied shots exist
        with tempfile.TemporaryDirectory() as tmp_full:
            fw, fh = 1600, 900
            row_even = (bytes((95, 115, 130, 255)) * 800) + (bytes((155, 135, 110, 255)) * 800)
            full_px = row_even * fh
            first_png = os.path.join(tmp_full, f"{EXPECTED_SHOT_NAMES[0]}.png")
            css.write_png_rgba(first_png, fw, fh, full_px)
            with open(first_png, "rb") as src_f:
                png_blob = src_f.read()
            for name in EXPECTED_SHOT_NAMES[1:]:
                with open(os.path.join(tmp_full, f"{name}.png"), "wb") as dst_f:
                    dst_f.write(png_blob)
            proc_ok = subprocess.run(
                [sys.executable, os.path.join(SCRIPT_DIR, "capture_dart_shots.py"), "--validate-only", "--output-dir", tmp_full],
                capture_output=True,
                text=True,
            )
            self.assertEqual(proc_ok.returncode, 0, proc_ok.stderr)
            self.assertIn("VALIDATE OK", proc_ok.stdout)

    def test_query_ground_z_uses_non_deprecated_ecc_visibility(self) -> None:
        recorded_channels: list[object] = []

        class _HitResult:
            def __init__(self, hit_ok: bool, z: float) -> None:
                self._hit_ok = hit_ok
                self._z = z

            def to_tuple(self) -> tuple[object, ...]:
                return (self._hit_ok, False, 0.0, 0.0, types.SimpleNamespace(z=self._z))

        class _FakeTraceTypeQuery:
            ECC_VISIBILITY = "ECC_VISIBILITY_TOKEN"

        class _FakeSystemLibrary:
            @staticmethod
            def line_trace_single(world, start, end, trace_channel, *args):
                recorded_channels.append(trace_channel)
                if getattr(world, "should_hit", True):
                    return _HitResult(True, 1.5)
                return _HitResult(False, 0.0)

        fake_unreal = types.SimpleNamespace(
            Vector=lambda x, y, z: (x, y, z),
            TraceTypeQuery=_FakeTraceTypeQuery,
            DrawDebugTrace=types.SimpleNamespace(NONE="NONE"),
            SystemLibrary=_FakeSystemLibrary,
        )
        with mock.patch.object(cds, "unreal", fake_unreal):
            z_hit = cds._query_ground_z(types.SimpleNamespace(should_hit=True), -350.0, 420.0, fallback_z=99.0)
            z_miss = cds._query_ground_z(types.SimpleNamespace(should_hit=False), -350.0, 420.0, fallback_z=99.0)

        self.assertEqual(recorded_channels, ["ECC_VISIBILITY_TOKEN", "ECC_VISIBILITY_TOKEN"])
        self.assertAlmostEqual(z_hit, 1.5)
        self.assertAlmostEqual(z_miss, 99.0)


if __name__ == "__main__":
    unittest.main()
