"""Deterministic pure-Python glTF 2.0 (.glb) field prop synthesizer for L_SanctumApproach."""

from __future__ import annotations

import os

try:
    from Content.Python.synth_battle_arena import ArchMeshBuilder, export_arch_glb
except ImportError:
    from synth_battle_arena import ArchMeshBuilder, export_arch_glb

FIELD_MESH_KEYS: tuple[str, ...] = (
    "SM_Field_Walkway",
    "SM_Field_Staircase",
    "SM_Field_Reliquary",
    "SM_Field_ThreatSigil",
)


def _add_extruded_x_segment(
    mb: ArchMeshBuilder,
    x0: float,
    x1: float,
    y0: float,
    y1: float,
    zb0: float,
    zb1: float,
    zt0: float,
    zt1: float,
    cap_front_x0: bool = False,
    cap_back_x1: bool = False,
) -> None:
    """Add a closed convex hexahedral prism along X with linear bottom/top Z profiles."""
    # Bottom face
    b_norm = (zb1 - zb0, 0.0, -(x1 - x0))
    mb.add_face_ue(
        [(x0, y0, zb0), (x1, y0, zb1), (x1, y1, zb1), (x0, y1, zb0)],
        b_norm,
    )
    # Top face
    t_norm = (zt0 - zt1, 0.0, (x1 - x0))
    mb.add_face_ue(
        [(x0, y0, zt0), (x0, y1, zt0), (x1, y1, zt1), (x1, y0, zt1)],
        t_norm,
    )
    # -Y side
    mb.add_face_ue(
        [(x0, y0, zb0), (x1, y0, zb1), (x1, y0, zt1), (x0, y0, zt0)],
        (0.0, -1.0, 0.0),
    )
    # +Y side
    mb.add_face_ue(
        [(x1, y1, zb1), (x0, y1, zb0), (x0, y1, zt0), (x1, y1, zt1)],
        (0.0, 1.0, 0.0),
    )
    if cap_front_x0 and zt0 > zb0 + 1e-4:
        mb.add_face_ue(
            [(x0, y0, zb0), (x0, y1, zb0), (x0, y1, zt0), (x0, y0, zt0)],
            (-1.0, 0.0, 0.0),
        )
    if cap_back_x1 and zt1 > zb1 + 1e-4:
        mb.add_face_ue(
            [(x1, y1, zb1), (x1, y0, zb1), (x1, y0, zt1), (x1, y1, zt1)],
            (1.0, 0.0, 0.0),
        )


def build_walkway() -> list[tuple[str, ArchMeshBuilder]]:
    """1200 x 1200 x 80 cm beveled stone causeway slab (Z = -80..0, exact Z=0 top) + inlaid gold-rune side ribs."""
    stone = ArchMeshBuilder()
    # Lower beveled skirt (Z = -80..-58)
    stone.add_tapered_box_ue((0.0, 0.0, -80.0), 22.0, 578.0, 578.0, 600.0, 600.0)
    # Central walkable stone deck (Z = -58..0)
    stone.add_tapered_box_ue((0.0, 0.0, -58.0), 58.0, 600.0, 544.0, 600.0, 544.0)
    # Flanking recessed trough bases and outer stone curbs
    for sign in (-1.0, 1.0):
        stone.add_tapered_box_ue((0.0, sign * 560.0, -58.0), 52.0, 600.0, 16.0, 600.0, 16.0)
        stone.add_tapered_box_ue((0.0, sign * 588.0, -58.0), 58.0, 600.0, 12.0, 600.0, 12.0)

    trim = ArchMeshBuilder()
    for sign in (-1.0, 1.0):
        for cx in (-450.0, -150.0, 150.0, 450.0):
            trim.add_tapered_box_ue((cx, sign * 560.0, -6.0), 5.8, 125.0, 13.0, 122.0, 11.0)
    return [("M_Arena_Stone", stone), ("M_Arena_TrimGold", trim)]


def build_staircase() -> list[tuple[str, ArchMeshBuilder]]:
    """960 x 1200 x 240 cm 12-step ceremonial staircase (X=0..960, Y=-600..+600, Z=0..240) with flanking curb stringers."""
    stone = ArchMeshBuilder()
    trim = ArchMeshBuilder()

    # 12 central steps (Y = -540..+540), 80 cm tread x 20 cm rise, clean sloped underside starting at X = 240
    for step_idx in range(12):
        x0 = step_idx * 80.0
        x1 = (step_idx + 1) * 80.0
        zt = (step_idx + 1) * 20.0
        zb0 = max(0.0, (step_idx - 3) * 20.0)
        zb1 = max(0.0, (step_idx - 2) * 20.0)
        _add_extruded_x_segment(
            stone,
            x0,
            x1,
            -540.0,
            540.0,
            zb0,
            zb1,
            zt,
            zt,
            cap_front_x0=True,
            cap_back_x1=(step_idx == 11),
        )

    # Flanking stone curb stringers split at X = 240 for planar undersides, plus recessed gold trim channel
    def _stringer_top(x: float) -> float:
        return 32.0 + (240.0 - 32.0) * (x / 960.0)

    def _stringer_bot(x: float) -> float:
        return max(0.0, (x / 960.0) * 240.0 - 60.0)

    x_segments = ((0.0, 240.0, True, False), (240.0, 960.0, False, True))
    for sign in (-1.0, 1.0):
        inner_y = (540.0, 560.0) if sign > 0 else (-560.0, -540.0)
        mid_y = (560.0, 580.0) if sign > 0 else (-580.0, -560.0)
        outer_y = (580.0, 600.0) if sign > 0 else (-600.0, -580.0)

        for x0, x1, cap_x0, cap_x1 in x_segments:
            zb0, zb1 = _stringer_bot(x0), _stringer_bot(x1)
            zt0, zt1 = _stringer_top(x0), _stringer_top(x1)
            _add_extruded_x_segment(stone, x0, x1, inner_y[0], inner_y[1], zb0, zb1, zt0, zt1, cap_x0, cap_x1)
            _add_extruded_x_segment(stone, x0, x1, outer_y[0], outer_y[1], zb0, zb1, zt0, zt1, cap_x0, cap_x1)
            _add_extruded_x_segment(stone, x0, x1, mid_y[0], mid_y[1], zb0, zb1, zt0 - 4.0, zt1 - 4.0, cap_x0, cap_x1)
            _add_extruded_x_segment(
                trim,
                x0,
                x1,
                mid_y[0] + 1.0,
                mid_y[1] - 1.0,
                zt0 - 4.0,
                zt1 - 4.0,
                zt0 - 0.5,
                zt1 - 0.5,
                cap_x0,
                cap_x1,
            )

    return [("M_Arena_Stone", stone), ("M_Arena_TrimGold", trim)]


def build_reliquary() -> list[tuple[str, ArchMeshBuilder]]:
    """110 x 75 x 85 cm (Z=0..85) faceted reliquary plinth (slot 0) + emissive rune gem/clasp (slot 1)."""
    stone = ArchMeshBuilder()
    # Faceted plinth base (Z = 0..14)
    stone.add_tapered_box_ue((0.0, 0.0, 0.0), 14.0, 55.0, 37.5, 49.0, 32.5)
    # Main reliquary chest body (Z = 14..56)
    stone.add_tapered_box_ue((0.0, 0.0, 14.0), 42.0, 47.0, 30.5, 51.0, 33.5)
    # Sculpted corner band ribs
    for sx in (-1.0, 1.0):
        for sy in (-1.0, 1.0):
            stone.add_tapered_box_ue((sx * 46.5, sy * 30.0, 14.0), 44.0, 6.0, 5.0, 6.5, 5.5)
    # Beveled chest lid (Z = 56..76)
    stone.add_tapered_box_ue((0.0, 0.0, 56.0), 20.0, 52.5, 34.5, 40.0, 23.0)

    rune = ArchMeshBuilder()
    # Inlaid top faceted rune gem (Z = 75.5..85)
    rune.add_prism_frustum_ue(8, 75.5, 80.5, 16.0, 12.0, cap_bottom=True, cap_top=False)
    rune.add_prism_frustum_ue(8, 80.5, 85.0, 12.0, 4.0, cap_bottom=False, cap_top=True)
    # Front and back rune lockplates
    for sy in (-1.0, 1.0):
        rune.add_tapered_box_ue((0.0, sy * 33.0, 44.0), 16.0, 9.0, 2.5, 7.0, 2.0)

    return [("M_Arena_Stone", stone), ("M_Arena_RuneEmissive", rune)]


def build_threat_sigil() -> list[tuple[str, ArchMeshBuilder]]:
    """28 x 28 x 44 cm centered octahedral diamond crystal (Z = -22..+22, M_Arena_RuneEmissive)."""
    rune = ArchMeshBuilder()
    eq = (
        (14.0, 0.0, 0.0),
        (0.0, 14.0, 0.0),
        (-14.0, 0.0, 0.0),
        (0.0, -14.0, 0.0),
    )
    top_apex = (0.0, 0.0, 22.0)
    bot_apex = (0.0, 0.0, -22.0)

    for i in range(4):
        v0 = eq[i]
        v1 = eq[(i + 1) % 4]
        mx = 0.5 * (v0[0] + v1[0])
        my = 0.5 * (v0[1] + v1[1])
        rune.add_face_ue([v0, v1, top_apex], (mx, my, 8.0))
        rune.add_face_ue([v1, v0, bot_apex], (mx, my, -8.0))

    return [("M_Arena_RuneEmissive", rune)]


def generate_all(output_dir: str) -> dict[str, str]:
    abs_dir = os.path.abspath(output_dir)
    os.makedirs(abs_dir, exist_ok=True)
    recipes = {
        "SM_Field_Walkway": build_walkway,
        "SM_Field_Staircase": build_staircase,
        "SM_Field_Reliquary": build_reliquary,
        "SM_Field_ThreatSigil": build_threat_sigil,
    }
    out_paths: dict[str, str] = {}
    for key in FIELD_MESH_KEYS:
        glb_path = os.path.join(abs_dir, f"{key}.glb")
        export_arch_glb(glb_path, key, recipes[key]())
        out_paths[key] = glb_path
    return out_paths


if __name__ == "__main__":
    import sys as _sys

    target = _sys.argv[1] if len(_sys.argv) > 1 else os.path.join(os.getcwd(), "Intermediate", "FieldSeed")
    generated = generate_all(target)
    for k, p in generated.items():
        print(f"{k}: {p}")
