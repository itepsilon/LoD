"""Unit tests for UE5 Seles 8-camera screenshot capture helpers and PNG validation."""
from __future__ import annotations

import math
import os
import sys
import tempfile
import unittest

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
if SCRIPT_DIR not in sys.path:
    sys.path.insert(0, SCRIPT_DIR)

import capture_seles_shots as css  # noqa: E402


EXPECTED_SHOT_SPECS: tuple[tuple[str, tuple[float, float, float], tuple[float, float, float]], ...] = (
    ("01_SE_Gate_Arrival", (-3150.0, 3500.0, 290.0), (-1750.0, 2100.0, 160.0)),
    ("02_Bridge_To_Square", (-2050.0, 2400.0, 230.0), (-500.0, 700.0, 180.0)),
    ("03_Central_Square_Well", (-800.0, 950.0, 260.0), (-350.0, -1800.0, 220.0)),
    ("04_Manor_And_Chest", (-960.0, -140.0, 210.0), (-740.0, -1720.0, 195.0)),
    ("05_Graveyard_AncientOak", (450.0, -1650.0, 210.0), (2550.0, -2650.0, 380.0)),
    ("06_Training_Yard_NorthGate", (2150.0, 50.0, 240.0), (3600.0, 100.0, 240.0)),
    ("07_Creek_Waterfall_BurnSite", (950.0, 3300.0, 320.0), (2900.0, 3800.0, 360.0)),
    ("08_BirdsEye_Overview", (-3900.0, 4100.0, 3600.0), (200.0, -150.0, 120.0)),
)


class TestSelesCaptureHelpers(unittest.TestCase):
    def test_shot_specs_match_eight_canonical_cameras(self) -> None:
        self.assertEqual(css.CAPTURE_WIDTH, 1600)
        self.assertEqual(css.CAPTURE_HEIGHT, 900)
        self.assertAlmostEqual(css.CAPTURE_FOV_DEG, 72.0, places=3)
        self.assertEqual(tuple(css.SELES_SHOT_SPECS), EXPECTED_SHOT_SPECS)

    def test_compute_look_at_rotator_deg_matches_ue_axes(self) -> None:
        self.assertEqual(css.compute_look_at_rotator_deg((0.0, 0.0, 0.0), (100.0, 0.0, 0.0)), (0.0, 0.0, 0.0))
        pitch, yaw, roll = css.compute_look_at_rotator_deg((0.0, 0.0, 0.0), (0.0, 100.0, 0.0))
        self.assertAlmostEqual(pitch, 0.0, places=5)
        self.assertAlmostEqual(yaw, 90.0, places=5)
        self.assertEqual(roll, 0.0)

        pitch, yaw, roll = css.compute_look_at_rotator_deg((0.0, 0.0, 100.0), (100.0, 0.0, 0.0))
        self.assertAlmostEqual(pitch, -45.0, places=5)
        self.assertAlmostEqual(yaw, 0.0, places=5)
        self.assertEqual(roll, 0.0)

        # Verify forward vector matches target direction for BirdsEye camera
        eye, target = EXPECTED_SHOT_SPECS[7][1], EXPECTED_SHOT_SPECS[7][2]
        p_deg, y_deg, _ = css.compute_look_at_rotator_deg(eye, target)
        pr, yr = math.radians(p_deg), math.radians(y_deg)
        fwd = (math.cos(pr) * math.cos(yr), math.cos(pr) * math.sin(yr), math.sin(pr))
        dx, dy, dz = target[0] - eye[0], target[1] - eye[1], target[2] - eye[2]
        dist = math.sqrt(dx * dx + dy * dy + dz * dz)
        dot = (fwd[0] * dx + fwd[1] * dy + fwd[2] * dz) / dist
        self.assertGreater(dot, 0.999999)

        with self.assertRaises(ValueError):
            css.compute_look_at_rotator_deg((1.0, 2.0, 3.0), (1.0, 2.0, 3.0))

    def test_linear_srgb_conversion_monotonic_and_accurate(self) -> None:
        self.assertEqual(css.linear_to_srgb_u8(0.0), 0)
        self.assertEqual(css.linear_to_srgb_u8(1.0), 255)
        self.assertEqual(css.linear_to_srgb_u8(-0.2), 0)
        self.assertEqual(css.linear_to_srgb_u8(2.0), 255)
        mid = css.linear_to_srgb_u8(0.214041)
        self.assertTrue(126 <= mid <= 129, f"Expected mid-gray ~127, got {mid}")
        self.assertFalse(hasattr(css, "srgb_u8_to_linear"), "Unused srgb_u8_to_linear helper should be removed")

    def test_png_roundtrip_and_validation_catches_dark_bright_and_flat_frames(self) -> None:
        w, h = 8, 6
        with tempfile.TemporaryDirectory() as tmp:
            # Valid varied mid-bright frame -> passes
            valid_px = bytearray()
            for y in range(h):
                for x in range(w):
                    r = 100 + x * 12
                    g = 110 + y * 15
                    b = 90 + (x + y) * 6
                    valid_px.extend((r, g, b, 255))
            good_path = os.path.join(tmp, "good.png")
            css.write_png_rgba(good_path, w, h, bytes(valid_px))
            with open(good_path, "rb") as f:
                self.assertEqual(f.read(8), b"\x89PNG\r\n\x1a\n")
            stats = css.validate_png_shot(good_path, expected_width=w, expected_height=h)
            self.assertGreaterEqual(stats["mean_srgb_luma"], 0.14)
            self.assertLessEqual(stats["mean_srgb_luma"], 0.88)
            self.assertEqual(stats["alpha_min"], 255.0)

            # Black / unrendered frame -> fails
            black_path = os.path.join(tmp, "black.png")
            css.write_png_rgba(black_path, w, h, bytes([12, 12, 12, 255] * (w * h)))
            with self.assertRaises(RuntimeError):
                css.validate_png_shot(black_path, expected_width=w, expected_height=h)

            # Blown-out overexposed frame -> fails
            white_path = os.path.join(tmp, "white.png")
            css.write_png_rgba(white_path, w, h, bytes([245, 245, 245, 255] * (w * h)))
            with self.assertRaises(RuntimeError):
                css.validate_png_shot(white_path, expected_width=w, expected_height=h)

            # Flat single-color frame inside luminance range -> fails std check
            flat_path = os.path.join(tmp, "flat.png")
            css.write_png_rgba(flat_path, w, h, bytes([128, 128, 128, 255] * (w * h)))
            with self.assertRaises(RuntimeError):
                css.validate_png_shot(flat_path, expected_width=w, expected_height=h)

            # Wrong dimensions -> fails
            with self.assertRaises(RuntimeError):
                css.validate_png_shot(good_path, expected_width=16, expected_height=h)

    def test_validate_all_shots_requires_all_eight_files(self) -> None:
        w, h = 4, 4
        px = bytearray()
        for y in range(h):
            for x in range(w):
                px.extend((90 + x * 25, 110 + y * 25, 100, 255))
        with tempfile.TemporaryDirectory() as tmp:
            for idx, (name, _eye, _look) in enumerate(EXPECTED_SHOT_SPECS):
                if idx == 7:
                    continue
                css.write_png_rgba(os.path.join(tmp, f"{name}.png"), w, h, bytes(px))
            with self.assertRaises(RuntimeError):
                css.validate_all_shots(tmp, expected_width=w, expected_height=h)
            last_name = EXPECTED_SHOT_SPECS[7][0]
            css.write_png_rgba(os.path.join(tmp, f"{last_name}.png"), w, h, bytes(px))
            all_stats = css.validate_all_shots(tmp, expected_width=w, expected_height=h)
            self.assertEqual(len(all_stats), 8)


if __name__ == "__main__":
    unittest.main()
