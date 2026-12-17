"""Offscreen UE5 Metal RHI 8-camera Lumen showcase capture and PNG validator for Dart."""
from __future__ import annotations

import argparse
from dataclasses import dataclass
import math
import os
import sys
import traceback

try:
    import unreal  # type: ignore
except ImportError:
    unreal = None

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
if SCRIPT_DIR not in sys.path:
    sys.path.insert(0, SCRIPT_DIR)

import capture_seles_shots as css  # noqa: E402

PROJECT_ROOT = css.PROJECT_ROOT
DEFAULT_OUTPUT_DIR = os.path.join(PROJECT_ROOT, "Content", "SourceArt", "Dart", "Previews", "UE5_Shots")
SELES_MAP_PATH = css.SELES_MAP_PATH
BATTLE_ARENA_MAP_PATH = "/Game/Maps/L_BattleArena"

DART_SKELETAL_MESH_PATH = "/Game/Characters/Dart/SKM_Dart"
BROADBLADE_MESH_PATH = "/Game/Weapons/SM_Weapon_Broadblade"
ARENA_THEME_PATH = "/Game/Battle/Environment/DA_Arena_AstralSanctum"

CAPTURE_WIDTH = css.CAPTURE_WIDTH
CAPTURE_HEIGHT = css.CAPTURE_HEIGHT

WARMUP_TICKS = 30
POSE_SETTLE_TICKS = 4
SHOT_SETTLE_TICKS = 8

SELES_PLAZA_ORIGIN = (-350.0, 420.0, 0.0)
SELES_DART_FACING_YAW = 108.0

ARENA_ORIGIN = (0.0, 0.0, 0.0)
ARENA_DART_ORIGIN = (0.0, 0.0, 0.0)
ARENA_DART_FACING_YAW = 132.0

DART_SHOW_FLAG_NAMES: tuple[str, ...] = css.SHOW_FLAG_NAMES + ("SkeletalMeshes",)

# Reuse pure-Python PNG / math / validator helpers directly from capture_seles_shots (DRY).
compute_look_at_rotator_deg = css.compute_look_at_rotator_deg
linear_to_srgb_u8 = css.linear_to_srgb_u8
write_png_rgba = css.write_png_rgba
read_png_rgba = css.read_png_rgba
compute_png_luma_stats = css.compute_png_luma_stats
validate_png_shot = css.validate_png_shot


@dataclass(frozen=True)
class DartShotSpec:
    shot_name: str
    phase: str
    map_path: str
    anim_name: str
    norm_time: float
    weapon_socket: str
    fov_deg: float
    actor_origin: tuple[float, float, float]
    facing_yaw_deg: float
    eye: tuple[float, float, float]
    look: tuple[float, float, float]


def _orbit_eye(
    origin: tuple[float, float, float],
    azimuth_deg: float,
    distance: float,
    z_offset: float,
) -> tuple[float, float, float]:
    rad = math.radians(azimuth_deg)
    return (
        round(origin[0] + distance * math.cos(rad), 2),
        round(origin[1] + distance * math.sin(rad), 2),
        round(origin[2] + z_offset, 2),
    )


def _offset_z(point: tuple[float, float, float], z_offset: float) -> tuple[float, float, float]:
    return (point[0], point[1], round(point[2] + z_offset, 2))


def skeletal_actor_yaw_for_facing(facing_yaw_deg: float) -> float:
    """Matches AFieldHeroCharacter & ABattleCombatantActor (-90 deg SkeletalMeshComponent yaw)."""
    return float(facing_yaw_deg) - 90.0


DART_SHOT_SPECS: tuple[DartShotSpec, ...] = (
    # Phase A: /Game/Maps/L_SelesVillage (unarmed exploration, Broadblade on weapon_back)
    DartShotSpec(
        shot_name="01_Seles_FieldStand_Front",
        phase="seles",
        map_path=SELES_MAP_PATH,
        anim_name="Anim_FieldIdle",
        norm_time=0.30,
        weapon_socket="weapon_back",
        fov_deg=48.0,
        actor_origin=SELES_PLAZA_ORIGIN,
        facing_yaw_deg=SELES_DART_FACING_YAW,
        eye=_orbit_eye(SELES_PLAZA_ORIGIN, SELES_DART_FACING_YAW - 24.0, 405.0, 108.0),
        look=_offset_z(SELES_PLAZA_ORIGIN, 96.0),
    ),
    DartShotSpec(
        shot_name="02_Seles_FieldStand_Back",
        phase="seles",
        map_path=SELES_MAP_PATH,
        anim_name="Anim_FieldIdle",
        norm_time=0.30,
        weapon_socket="weapon_back",
        fov_deg=48.0,
        actor_origin=SELES_PLAZA_ORIGIN,
        facing_yaw_deg=SELES_DART_FACING_YAW,
        eye=_orbit_eye(SELES_PLAZA_ORIGIN, SELES_DART_FACING_YAW + 152.0, 385.0, 118.0),
        look=_offset_z(SELES_PLAZA_ORIGIN, 100.0),
    ),
    DartShotSpec(
        shot_name="03_Seles_FieldFidget",
        phase="seles",
        map_path=SELES_MAP_PATH,
        anim_name="Anim_FieldIdleFidget",
        norm_time=0.31,
        weapon_socket="weapon_back",
        fov_deg=48.0,
        actor_origin=SELES_PLAZA_ORIGIN,
        facing_yaw_deg=SELES_DART_FACING_YAW,
        eye=_orbit_eye(SELES_PLAZA_ORIGIN, SELES_DART_FACING_YAW - 30.0, 395.0, 106.0),
        look=_offset_z(SELES_PLAZA_ORIGIN, 96.0),
    ),
    DartShotSpec(
        shot_name="04_Seles_Face_CloseUp",
        phase="seles",
        map_path=SELES_MAP_PATH,
        anim_name="Anim_FieldIdle",
        norm_time=0.20,
        weapon_socket="weapon_back",
        fov_deg=36.0,
        actor_origin=SELES_PLAZA_ORIGIN,
        facing_yaw_deg=SELES_DART_FACING_YAW,
        eye=_orbit_eye(SELES_PLAZA_ORIGIN, SELES_DART_FACING_YAW - 15.0, 142.0, 164.0),
        look=_offset_z(SELES_PLAZA_ORIGIN, 161.0),
    ),
    # Phase B: /Game/Maps/L_BattleArena (Astral Sanctum battle stance & Additions, Broadblade on weapon_r)
    DartShotSpec(
        shot_name="05_Battle_ReadyStance",
        phase="arena",
        map_path=BATTLE_ARENA_MAP_PATH,
        anim_name="Anim_Idle",
        norm_time=0.25,
        weapon_socket="weapon_r",
        fov_deg=50.0,
        actor_origin=ARENA_DART_ORIGIN,
        facing_yaw_deg=ARENA_DART_FACING_YAW,
        eye=_orbit_eye(ARENA_DART_ORIGIN, ARENA_DART_FACING_YAW - 32.0, 445.0, 112.0),
        look=_offset_z(ARENA_DART_ORIGIN, 102.0),
    ),
    DartShotSpec(
        shot_name="06_Battle_Addition_Spin",
        phase="arena",
        map_path=BATTLE_ARENA_MAP_PATH,
        anim_name="Anim_SlashSpin",
        norm_time=0.45,
        weapon_socket="weapon_r",
        fov_deg=56.0,
        actor_origin=ARENA_DART_ORIGIN,
        facing_yaw_deg=ARENA_DART_FACING_YAW,
        eye=_orbit_eye(ARENA_DART_ORIGIN, 62.0, 465.0, 152.0),
        look=_offset_z(ARENA_DART_ORIGIN, 106.0),
    ),
    DartShotSpec(
        shot_name="07_Battle_Addition_LeapSlam",
        phase="arena",
        map_path=BATTLE_ARENA_MAP_PATH,
        anim_name="Anim_SlashLeapSlam",
        norm_time=0.43,
        weapon_socket="weapon_r",
        fov_deg=56.0,
        actor_origin=ARENA_DART_ORIGIN,
        facing_yaw_deg=ARENA_DART_FACING_YAW,
        eye=_orbit_eye(ARENA_DART_ORIGIN, 76.0, 535.0, 112.0),
        look=_offset_z(ARENA_DART_ORIGIN, 148.0),
    ),
    DartShotSpec(
        shot_name="08_Battle_DefendGuard",
        phase="arena",
        map_path=BATTLE_ARENA_MAP_PATH,
        anim_name="Anim_DefendLoop",
        norm_time=0.50,
        weapon_socket="weapon_r",
        fov_deg=52.0,
        actor_origin=ARENA_DART_ORIGIN,
        facing_yaw_deg=ARENA_DART_FACING_YAW,
        eye=_orbit_eye(ARENA_DART_ORIGIN, ARENA_DART_FACING_YAW + 16.0, 475.0, 114.0),
        look=_offset_z(ARENA_DART_ORIGIN, 108.0),
    ),
)

# Optional real UE5 Metal RHI Seles Village walk & run stride verification shots (enabled via CAPTURE_DART_LOCOMOTION=1)
DART_LOCOMOTION_SHOT_SPECS: tuple[DartShotSpec, ...] = (
    DartShotSpec(
        shot_name="09_Seles_Walk_StrideA",
        phase="seles",
        map_path=SELES_MAP_PATH,
        anim_name="Anim_FieldWalk",
        norm_time=0.25,
        weapon_socket="weapon_back",
        fov_deg=48.0,
        actor_origin=SELES_PLAZA_ORIGIN,
        facing_yaw_deg=SELES_DART_FACING_YAW,
        eye=_orbit_eye(SELES_PLAZA_ORIGIN, SELES_DART_FACING_YAW - 48.0, 415.0, 108.0),
        look=_offset_z(SELES_PLAZA_ORIGIN, 96.0),
    ),
    DartShotSpec(
        shot_name="10_Seles_Walk_StrideB",
        phase="seles",
        map_path=SELES_MAP_PATH,
        anim_name="Anim_FieldWalk",
        norm_time=0.75,
        weapon_socket="weapon_back",
        fov_deg=48.0,
        actor_origin=SELES_PLAZA_ORIGIN,
        facing_yaw_deg=SELES_DART_FACING_YAW,
        eye=_orbit_eye(SELES_PLAZA_ORIGIN, SELES_DART_FACING_YAW - 48.0, 415.0, 108.0),
        look=_offset_z(SELES_PLAZA_ORIGIN, 96.0),
    ),
    DartShotSpec(
        shot_name="11_Seles_Run_StrideA",
        phase="seles",
        map_path=SELES_MAP_PATH,
        anim_name="Anim_FieldRun",
        norm_time=0.20,
        weapon_socket="weapon_back",
        fov_deg=48.0,
        actor_origin=SELES_PLAZA_ORIGIN,
        facing_yaw_deg=SELES_DART_FACING_YAW,
        eye=_orbit_eye(SELES_PLAZA_ORIGIN, SELES_DART_FACING_YAW - 52.0, 415.0, 108.0),
        look=_offset_z(SELES_PLAZA_ORIGIN, 96.0),
    ),
    DartShotSpec(
        shot_name="12_Seles_Run_StrideB",
        phase="seles",
        map_path=SELES_MAP_PATH,
        anim_name="Anim_FieldRun",
        norm_time=0.70,
        weapon_socket="weapon_back",
        fov_deg=48.0,
        actor_origin=SELES_PLAZA_ORIGIN,
        facing_yaw_deg=SELES_DART_FACING_YAW,
        eye=_orbit_eye(SELES_PLAZA_ORIGIN, SELES_DART_FACING_YAW - 52.0, 415.0, 108.0),
        look=_offset_z(SELES_PLAZA_ORIGIN, 96.0),
    ),
)


def _active_capture_specs() -> tuple[DartShotSpec, ...]:
    if os.environ.get("CAPTURE_DART_LOCOMOTION") == "1":
        # Put all Seles shots together (01..04 + 09..12) before switching maps to BattleArena (05..08)!
        seles_all = tuple(s for s in DART_SHOT_SPECS if s.phase == "seles") + DART_LOCOMOTION_SHOT_SPECS
        arena_all = tuple(s for s in DART_SHOT_SPECS if s.phase == "arena")
        return seles_all + arena_all
    return DART_SHOT_SPECS


def validate_all_dart_shots(
    output_dir: str = DEFAULT_OUTPUT_DIR,
    expected_width: int = CAPTURE_WIDTH,
    expected_height: int = CAPTURE_HEIGHT,
) -> dict[str, dict[str, float]]:
    """Validates all 8 Dart PNG renders using capture_seles_shots.validate_all_shots."""
    compat_specs = tuple((s.shot_name, s.eye, s.look) for s in DART_SHOT_SPECS)
    return css.validate_all_shots(
        output_dir=output_dir,
        specs=compat_specs,
        expected_width=expected_width,
        expected_height=expected_height,
    )


def build_arena_layout(
    center: tuple[float, float, float] = ARENA_ORIGIN,
) -> dict[str, list]:
    """Mirrors FBattleArenaLayout::Build(InArenaCenter) deterministically in pure Python."""
    cx, cy, cz = center

    def ring_xf(
        radius: float,
        angle_deg: float,
        z_offset: float,
        extra_yaw_deg: float = 0.0,
        scale: float = 1.0,
        pitch_deg: float = 0.0,
        roll_deg: float = 0.0,
    ) -> dict[str, tuple[float, float, float]]:
        rad = math.radians(angle_deg)
        return {
            "location": (cx + math.cos(rad) * radius, cy + math.sin(rad) * radius, cz + z_offset),
            "rotation": (pitch_deg, angle_deg + 180.0 + extra_yaw_deg, roll_deg),
            "scale": (scale, scale, scale),
        }

    col_radius = 1320.0
    bal_radius = 1275.0
    braz_radius = 1100.0
    col_angles = (15.0, 42.0, 138.0, 165.0, 195.0, 225.0, 255.0, 285.0, 315.0, 345.0)
    arch_angles = (151.5, 210.0, 270.0, 328.5)
    bal_angles = (0.0, 28.5, 151.5, 180.0, 210.0, 240.0, 270.0, 300.0, 330.0, 90.0)
    braz_angles = (28.0, 152.0, 204.0, 248.0, 292.0, 336.0)
    mono_angles = (18.0, 162.0, 196.0, 228.0, 256.0, 284.0, 312.0, 342.0)
    mono_radii = (1740.0, 1740.0, 1860.0, 1700.0, 1920.0, 1920.0, 1700.0, 1860.0)
    mono_heights = (210.0, 225.0, 320.0, 260.0, 390.0, 375.0, 255.0, 315.0)

    braziers = [ring_xf(braz_radius, deg, 0.0) for deg in braz_angles]
    brazier_lights = [
        (b["location"][0], b["location"][1], b["location"][2] + 162.0) for b in braziers
    ]
    monoliths = []
    for idx, (deg, rad_m, h_m) in enumerate(zip(mono_angles, mono_radii, mono_heights)):
        monoliths.append(
            ring_xf(
                rad_m,
                deg,
                h_m,
                scale=1.0 if (idx % 2 == 0) else 0.86,
                pitch_deg=7.0 if (idx % 2 == 0) else -6.0,
                roll_deg=5.0 if (idx % 3 == 0) else -4.0,
            )
        )

    return {
        "columns": [ring_xf(col_radius, deg, 0.0) for deg in col_angles],
        "broken_arches": [ring_xf(col_radius, deg, 430.0, extra_yaw_deg=90.0) for deg in arch_angles],
        "balustrades": [ring_xf(bal_radius, deg, 0.0, extra_yaw_deg=90.0) for deg in bal_angles],
        "braziers": braziers,
        "brazier_lights": brazier_lights,
        "monoliths": monoliths,
    }


# ---------------------------------------------------------------------------
# Unreal Engine 5.8 Metal RHI Capture State Machine
# ---------------------------------------------------------------------------

_ACTIVE_CAPTURE_STATE: dict[str, object] = {}


def _log(msg: str) -> None:
    if unreal is not None:
        unreal.log(f"[DartCapture] {msg}")
    else:
        print(f"[DartCapture] {msg}", flush=True)


def _log_error(msg: str) -> None:
    if unreal is not None:
        unreal.log_error(f"[DartCapture] {msg}")
    else:
        print(f"[DartCapture] ERROR: {msg}", file=sys.stderr, flush=True)


def _to_ue_transform(spec: dict[str, tuple[float, float, float]]) -> object:
    lx, ly, lz = spec["location"]
    pitch, yaw, roll = spec["rotation"]
    sx, sy, sz = spec["scale"]
    return unreal.Transform(
        location=unreal.Vector(lx, ly, lz),
        rotation=unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw),
        scale=unreal.Vector(sx, sy, sz),
    )


def _query_ground_z(world: object, x: float, y: float, fallback_z: float = 0.0) -> float:
    start = unreal.Vector(float(x), float(y), 500.0)
    end = unreal.Vector(float(x), float(y), -500.0)
    hit = unreal.SystemLibrary.line_trace_single(
        world,
        start,
        end,
        unreal.TraceTypeQuery.ECC_VISIBILITY,
        True,
        [],
        unreal.DrawDebugTrace.NONE,
        True,
    )
    if hit is not None:
        tup = hit.to_tuple()
        if tup and bool(tup[0]):
            impact = tup[4]
            return float(impact.z)
    return float(fallback_z)


def _populate_hism_from_theme(
    hism: object,
    mesh: object,
    xf_specs: list[dict[str, tuple[float, float, float]]],
    mat0: object,
    mat1: object | None = None,
) -> None:
    hism.clear_instances()
    if mesh is None or not xf_specs:
        hism.set_visibility(False)
        return
    hism.set_static_mesh(mesh)
    if mat0 is not None:
        hism.set_material(0, mat0)
    if mat1 is not None and len(mesh.get_editor_property("static_materials")) > 1:
        hism.set_material(1, mat1)
    for spec in xf_specs:
        hism.add_instance(_to_ue_transform(spec), False)
    hism.set_visibility(True)


def _configure_battle_arena_theme(world: object, actor_subsys: object) -> tuple[object, object]:
    """Ensures a transient ABattleArena themed with DA_Arena_AstralSanctum is active."""
    existing = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.BattleArena)
    spawned_arena = None
    if existing:
        arena = existing[0]
    else:
        arena = actor_subsys.spawn_actor_from_class(
            unreal.BattleArena,
            unreal.Vector(0.0, 0.0, 0.0),
            unreal.Rotator(0.0, 0.0, 0.0),
            transient=True,
        )
        if arena is None:
            raise RuntimeError("Failed spawning transient ABattleArena in L_BattleArena")
        spawned_arena = arena

    theme = unreal.EditorAssetLibrary.load_asset(ARENA_THEME_PATH)
    if theme is None:
        raise RuntimeError(f"Missing BattleArenaTheme asset: {ARENA_THEME_PATH}")

    # Hide greybox fallback floor & pillars just like ABattleArena::SetArenaTheme
    arena.get_editor_property("floor_mesh").set_visibility(False)
    arena.get_editor_property("pillar_ring").set_visibility(False)

    stone_mat = theme.get_editor_property("stone_material")
    trim_mat = theme.get_editor_property("trim_material")
    rune_mat = theme.get_editor_property("rune_emissive_material")

    dais_comp = arena.get_editor_property("dais_comp")
    dais_mesh = theme.get_editor_property("dais_mesh")
    dais_comp.set_static_mesh(dais_mesh)
    if stone_mat is not None:
        dais_comp.set_material(0, stone_mat)
    dais_comp.set_visibility(True)

    rune_ring_comp = arena.get_editor_property("rune_ring_comp")
    rune_mesh = theme.get_editor_property("rune_ring_mesh")
    rune_ring_comp.set_static_mesh(rune_mesh)
    rune_ring_comp.set_relative_location(unreal.Vector(0.0, 0.0, 0.5), False, True)
    if rune_mat is not None:
        rune_ring_comp.set_material(0, rune_mat)
    rune_ring_comp.set_visibility(True)

    layout = build_arena_layout(ARENA_ORIGIN)
    _populate_hism_from_theme(
        arena.get_editor_property("columns_hism"),
        theme.get_editor_property("column_mesh"),
        layout["columns"],
        stone_mat,
        trim_mat,
    )
    _populate_hism_from_theme(
        arena.get_editor_property("broken_arches_hism"),
        theme.get_editor_property("broken_arch_mesh"),
        layout["broken_arches"],
        trim_mat,
        stone_mat,
    )
    _populate_hism_from_theme(
        arena.get_editor_property("balustrades_hism"),
        theme.get_editor_property("balustrade_mesh"),
        layout["balustrades"],
        stone_mat,
        trim_mat,
    )
    _populate_hism_from_theme(
        arena.get_editor_property("braziers_hism"),
        theme.get_editor_property("brazier_mesh"),
        layout["braziers"],
        stone_mat,
        rune_mat,
    )
    _populate_hism_from_theme(
        arena.get_editor_property("monoliths_hism"),
        theme.get_editor_property("monolith_mesh"),
        layout["monoliths"],
        stone_mat,
        rune_mat,
    )

    brazier_color = theme.get_editor_property("brazier_color")
    brazier_intensity = float(theme.get_editor_property("brazier_light_intensity"))
    brazier_lights = list(arena.get_editor_property("brazier_lights"))
    for idx, light in enumerate(brazier_lights):
        if idx < len(layout["brazier_lights"]):
            lx, ly, lz = layout["brazier_lights"][idx]
            light.set_relative_location(unreal.Vector(lx, ly, lz), False, True)
            light.set_light_color(brazier_color)
            light.set_intensity(brazier_intensity)
            light.set_visibility(True)
        else:
            light.set_intensity(0.0)
            light.set_visibility(False)

    sun_light = arena.get_editor_property("sun_light")
    sun_light.set_relative_rotation(theme.get_editor_property("sun_rotation"), False, True)
    sun_light.set_light_color(theme.get_editor_property("sun_color"))
    sun_light.set_intensity(float(theme.get_editor_property("sun_intensity")))

    sky_light = arena.get_editor_property("sky_light")
    sky_light.set_intensity(float(theme.get_editor_property("sky_intensity")))

    _log("Configured transient ABattleArena with DA_Arena_AstralSanctum theme & lighting")
    return arena, spawned_arena


def _configure_dart_capture_component(
    capture_comp: object,
    stage_or_arena: object,
    render_target: object,
) -> None:
    capture_comp.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_TONE_CURVE_HDR)
    capture_comp.set_editor_property("capture_every_frame", False)
    capture_comp.set_editor_property("capture_on_movement", False)
    capture_comp.set_editor_property("always_persist_rendering_state", True)
    capture_comp.set_editor_property("fov_angle", 48.0)
    capture_comp.set_editor_property("texture_target", render_target)

    show_flags = []
    for flag_name in DART_SHOW_FLAG_NAMES:
        setting = unreal.EngineShowFlagsSetting()
        setting.set_editor_property("show_flag_name", flag_name)
        setting.set_editor_property("enabled", True)
        show_flags.append(setting)
    capture_comp.set_editor_property("show_flag_settings", show_flags)

    pp_comps = stage_or_arena.get_components_by_class(unreal.PostProcessComponent)
    if pp_comps:
        pp_settings = pp_comps[0].get_editor_property("settings")
        capture_comp.set_editor_property("post_process_settings", pp_settings)
        capture_comp.set_editor_property("post_process_blend_weight", 1.0)
    else:
        _log(f"Warning: {stage_or_arena.get_name()} had no PostProcessComponent")


def _spawn_showcase_dart(
    actor_subsys: object,
    location: tuple[float, float, float],
    facing_yaw_deg: float,
) -> tuple[object, object, object, object]:
    skm = unreal.EditorAssetLibrary.load_asset(DART_SKELETAL_MESH_PATH)
    sm_blade = unreal.EditorAssetLibrary.load_asset(BROADBLADE_MESH_PATH)
    if skm is None or sm_blade is None:
        raise RuntimeError(f"Missing Dart or Broadblade asset: skm={skm}, blade={sm_blade}")

    sk_yaw = skeletal_actor_yaw_for_facing(facing_yaw_deg)
    dart_actor = actor_subsys.spawn_actor_from_class(
        unreal.SkeletalMeshActor,
        unreal.Vector(location[0], location[1], location[2]),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=sk_yaw),
        transient=True,
    )
    if dart_actor is None:
        raise RuntimeError("Failed spawning transient SkeletalMeshActor for Dart")

    skel_comp = dart_actor.skeletal_mesh_component
    skel_comp.set_skeletal_mesh_asset(skm)
    skel_comp.set_update_animation_in_editor(True)
    skel_comp.set_editor_property(
        "visibility_based_anim_tick_option",
        unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES,
    )

    weapon_actor = actor_subsys.spawn_actor_from_class(
        unreal.StaticMeshActor,
        unreal.Vector(location[0], location[1], location[2]),
        unreal.Rotator(0.0, 0.0, 0.0),
        transient=True,
    )
    if weapon_actor is None:
        actor_subsys.destroy_actor(dart_actor)
        raise RuntimeError("Failed spawning transient StaticMeshActor for Broadblade")

    weapon_comp = weapon_actor.static_mesh_component
    weapon_comp.set_mobility(unreal.ComponentMobility.MOVABLE)
    weapon_comp.set_static_mesh(sm_blade)
    # Match DA_Hero_Dart WeaponTint (0.86, 0.88, 0.94) applied by FieldHeroCharacter / BattleCombatantActor
    try:
        mid = weapon_comp.create_dynamic_material_instance(0)
        if mid is not None:
            mid.set_vector_parameter_value("BaseColor", unreal.LinearColor(0.86, 0.88, 0.94, 1.0))
    except Exception:
        pass

    return dart_actor, skel_comp, weapon_actor, weapon_comp


def _apply_shot_pose_and_attach_weapon(
    skel_comp: object,
    weapon_comp: object,
    anim_cache: dict[str, object],
    shot: DartShotSpec,
) -> None:
    anim_seq = anim_cache.get(shot.anim_name)
    if anim_seq is None:
        anim_path = f"/Game/Characters/Dart/{shot.anim_name}"
        anim_seq = unreal.EditorAssetLibrary.load_asset(anim_path)
        if anim_seq is None:
            raise RuntimeError(f"Missing Dart animation asset: {anim_path}")
        anim_cache[shot.anim_name] = anim_seq

    if not skel_comp.does_socket_exist(shot.weapon_socket):
        raise RuntimeError(f"SKM_Dart missing expected socket {shot.weapon_socket!r}")

    play_len = float(anim_seq.get_play_length())
    pos_sec = max(0.0, min(1.0, float(shot.norm_time))) * play_len

    skel_comp.set_animation_mode(unreal.AnimationMode.ANIMATION_CUSTOM_MODE)
    skel_comp.override_animation_data(anim_seq, False, False, pos_sec, 1.0)
    sni = skel_comp.get_anim_instance()
    if sni is not None:
        sni.set_animation_asset(anim_seq)
        sni.set_playing(False)
        sni.set_position(pos_sec, False)

    ok_attach = weapon_comp.attach_to_component(
        skel_comp,
        shot.weapon_socket,
        unreal.AttachmentRule.SNAP_TO_TARGET,
        unreal.AttachmentRule.SNAP_TO_TARGET,
        unreal.AttachmentRule.KEEP_RELATIVE,
        False,
    )
    if not ok_attach:
        raise RuntimeError(f"Failed attaching Broadblade to socket {shot.weapon_socket!r}")
    weapon_comp.set_relative_location_and_rotation(
        unreal.Vector(0.0, 0.0, 0.0),
        unreal.Rotator(0.0, 0.0, 0.0),
        False,
        True,
    )


def _pose_camera(
    capture_actor: object,
    capture_comp: object,
    level_subsys: object,
    shot: DartShotSpec,
    z_ground: float,
) -> None:
    eye = _offset_z(shot.eye, z_ground)
    look = _offset_z(shot.look, z_ground)
    pitch, yaw, roll = compute_look_at_rotator_deg(eye, look)
    loc = unreal.Vector(eye[0], eye[1], eye[2])
    rot = unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)
    capture_actor.set_actor_location_and_rotation(loc, rot, False, True)
    capture_comp.set_editor_property("fov_angle", float(shot.fov_deg))
    if level_subsys is not None:
        try:
            level_subsys.set_level_viewport_camera_info(loc, rot)
            level_subsys.set_level_viewport_fov(float(shot.fov_deg))
        except Exception:
            pass


def _cleanup_phase_actors(state: dict[str, object]) -> None:
    actor_subsys = state.get("actor_subsys") or unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for key in ("weapon_actor", "dart_actor", "capture_actor", "spawned_arena"):
        actor = state.pop(key, None)
        if actor is not None:
            try:
                actor_subsys.destroy_actor(actor)
            except Exception:
                pass
    rt = state.pop("render_target", None)
    if rt is not None:
        try:
            unreal.RenderingLibrary.release_render_target2d(rt)
        except Exception:
            pass


def _cleanup_capture_state(state: dict[str, object]) -> None:
    handle = state.pop("tick_handle", None)
    if handle is not None:
        try:
            unreal.unregister_slate_post_tick_callback(handle)
        except Exception:
            pass
    _cleanup_phase_actors(state)


def _setup_phase(state: dict[str, object], phase_name: str) -> None:
    editor_subsys = state["editor_subsys"]
    level_subsys = state["level_subsys"]
    actor_subsys = state["actor_subsys"]

    if phase_name == "seles":
        map_path = SELES_MAP_PATH
        world = editor_subsys.get_editor_world()
        if world is None or "L_SelesVillage" not in world.get_name():
            _log(f"Loading map {map_path}...")
            if not level_subsys.load_level(map_path):
                raise RuntimeError(f"Failed loading {map_path}")
            world = editor_subsys.get_editor_world()
        if world is None:
            raise RuntimeError("Editor world is None for L_SelesVillage")
        env_actor = css._find_seles_stage(world)
        spawned_arena = None
        actor_xy = SELES_PLAZA_ORIGIN
        z_ground = _query_ground_z(world, actor_xy[0], actor_xy[1], fallback_z=0.0)
        facing_yaw = SELES_DART_FACING_YAW
        _log(f"Phase A (L_SelesVillage): ground Z at {actor_xy[:2]} = {z_ground:.2f} cm")
    elif phase_name == "arena":
        map_path = BATTLE_ARENA_MAP_PATH
        _log(f"Loading map {map_path}...")
        if not level_subsys.load_level(map_path):
            raise RuntimeError(f"Failed loading {map_path}")
        world = editor_subsys.get_editor_world()
        if world is None or "L_BattleArena" not in world.get_name():
            raise RuntimeError(f"Failed verifying loaded map {map_path}")
        env_actor, spawned_arena = _configure_battle_arena_theme(world, actor_subsys)
        actor_xy = ARENA_DART_ORIGIN
        z_ground = _query_ground_z(world, actor_xy[0], actor_xy[1], fallback_z=0.0)
        facing_yaw = ARENA_DART_FACING_YAW
        _log(f"Phase B (L_BattleArena): ground Z at {actor_xy[:2]} = {z_ground:.2f} cm")
    else:
        raise RuntimeError(f"Unknown phase: {phase_name}")

    try:
        level_subsys.editor_set_game_view(True)
    except Exception:
        pass

    rt_format = getattr(
        unreal.TextureRenderTargetFormat,
        "RTF_RGBA8_SRGB",
        unreal.TextureRenderTargetFormat.RTF_RGBA8,
    )
    rt = unreal.RenderingLibrary.create_render_target2d(
        world,
        CAPTURE_WIDTH,
        CAPTURE_HEIGHT,
        rt_format,
        unreal.LinearColor(0.0, 0.0, 0.0, 1.0),
        False,
        False,
    )
    if rt is None:
        raise RuntimeError("Failed creating 1600x900 render target")

    dart_loc = (actor_xy[0], actor_xy[1], z_ground)
    dart_actor, skel_comp, weapon_actor, weapon_comp = _spawn_showcase_dart(
        actor_subsys, dart_loc, facing_yaw
    )

    first_shot = next(s for s in DART_SHOT_SPECS if s.phase == phase_name)
    eye0 = _offset_z(first_shot.eye, z_ground)
    look0 = _offset_z(first_shot.look, z_ground)
    pitch, yaw, roll = compute_look_at_rotator_deg(eye0, look0)
    capture_actor = actor_subsys.spawn_actor_from_class(
        unreal.SceneCapture2D,
        unreal.Vector(eye0[0], eye0[1], eye0[2]),
        unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw),
        transient=True,
    )
    if capture_actor is None:
        actor_subsys.destroy_actor(weapon_actor)
        actor_subsys.destroy_actor(dart_actor)
        if spawned_arena is not None:
            actor_subsys.destroy_actor(spawned_arena)
        unreal.RenderingLibrary.release_render_target2d(rt)
        raise RuntimeError("Failed spawning transient ASceneCapture2D")

    capture_comp = capture_actor.capture_component2d
    _configure_dart_capture_component(capture_comp, env_actor, rt)

    state.update(
        {
            "world": world,
            "env_actor": env_actor,
            "spawned_arena": spawned_arena,
            "render_target": rt,
            "dart_actor": dart_actor,
            "skel_comp": skel_comp,
            "weapon_actor": weapon_actor,
            "weapon_comp": weapon_comp,
            "capture_actor": capture_actor,
            "capture_comp": capture_comp,
            "z_ground": z_ground,
            "active_phase": phase_name,
            "phase": "finish_loading",
            "tick_count": 0,
            "shot_ticks": 0,
        }
    )


def _on_slate_post_tick(delta_seconds: float) -> None:
    state = _ACTIVE_CAPTURE_STATE
    if not state or state.get("done"):
        return

    try:
        phase = state["phase"]
        state["tick_count"] = int(state["tick_count"]) + 1

        if phase == "finish_loading":
            if int(state["tick_count"]) < 3:
                return
            state["phase"] = "finishing"
            _log(f"[{state['active_phase']}] Flushing shaders via finish_loading_before_screenshot()...")
            unreal.AutomationLibrary.finish_loading_before_screenshot()
            _log(f"[{state['active_phase']}] Shaders ready; warming up Metal RHI Lumen ({WARMUP_TICKS} ticks)...")
            state["phase"] = "warmup"
            state["tick_count"] = 0
            return

        if phase == "finishing":
            return

        if phase == "warmup":
            if int(state["tick_count"]) < WARMUP_TICKS:
                return
            state["phase"] = "pose_shot"
            return

        specs = state["specs"]
        shot_idx = int(state["shot_idx"])
        shot = specs[shot_idx]

        if shot.phase != state["active_phase"]:
            _cleanup_phase_actors(state)
            _setup_phase(state, shot.phase)
            return

        skel_comp = state["skel_comp"]
        weapon_comp = state["weapon_comp"]
        capture_actor = state["capture_actor"]
        capture_comp = state["capture_comp"]
        level_subsys = state["level_subsys"]
        world = state["world"]
        rt = state["render_target"]
        out_dir = str(state["output_dir"])
        z_ground = float(state["z_ground"])
        anim_cache = state["anim_cache"]

        if phase == "pose_shot":
            _apply_shot_pose_and_attach_weapon(skel_comp, weapon_comp, anim_cache, shot)
            _pose_camera(capture_actor, capture_comp, level_subsys, shot, z_ground)
            capture_comp.set_editor_property("capture_every_frame", True)
            state["shot_ticks"] = 0
            state["phase"] = "settle_pose"
            return

        if phase == "settle_pose":
            state["shot_ticks"] = int(state["shot_ticks"]) + 1
            if int(state["shot_ticks"]) < POSE_SETTLE_TICKS:
                return
            pel = skel_comp.get_socket_transform("pelvis", unreal.RelativeTransformSpace.RTS_WORLD).translation
            sock_xf = skel_comp.get_socket_transform(shot.weapon_socket, unreal.RelativeTransformSpace.RTS_WORLD).translation
            _log(
                f"Pose settled {shot.shot_name} ({shot.anim_name}@{shot.norm_time:.2f}): "
                f"pelvis=({pel.x:.1f},{pel.y:.1f},{pel.z:.1f}) {shot.weapon_socket}=({sock_xf.x:.1f},{sock_xf.y:.1f},{sock_xf.z:.1f})"
            )
            state["shot_ticks"] = 0
            state["phase"] = "settle_shot"
            return

        if phase == "settle_shot":
            state["shot_ticks"] = int(state["shot_ticks"]) + 1
            if int(state["shot_ticks"]) < SHOT_SETTLE_TICKS:
                return
            capture_comp.set_editor_property("capture_every_frame", False)
            capture_comp.capture_scene()
            png_path = css._export_render_target_to_png(world, rt, out_dir, shot.shot_name)
            stats = validate_png_shot(png_path)
            _log(
                f"Captured {shot.shot_name}.png: mean_luma={stats['mean_srgb_luma']:.4f}, "
                f"std={stats['std_srgb_luma']:.4f}, min={stats['min_srgb_luma']:.3f}, "
                f"max={stats['max_srgb_luma']:.3f}, clipped={stats['clipped_white_frac']:.4f}"
            )
            shot_idx += 1
            if shot_idx >= len(specs):
                validate_all_dart_shots(out_dir)
                state["done"] = True
                _cleanup_capture_state(state)
                unreal.log_warning("CAPTURE OK")
                css._request_clean_editor_exit()
                return
            state["shot_idx"] = shot_idx
            state["phase"] = "pose_shot"
            return

    except Exception as exc:
        state["done"] = True
        _log_error(f"CAPTURE FAIL: {exc}\n{traceback.format_exc()}")
        _cleanup_capture_state(state)
        css._request_clean_editor_exit()


def run_ue5_capture(output_dir: str = DEFAULT_OUTPUT_DIR) -> None:
    """Initializes two-phase Metal RHI offscreen capture for Dart across Seles & Battle Arena."""
    if unreal is None:
        raise RuntimeError("run_ue5_capture must execute inside UnrealEditor")

    if hasattr(unreal, "EditorPythonScripting"):
        unreal.EditorPythonScripting.set_keep_python_script_alive(True)

    os.makedirs(output_dir, exist_ok=True)
    editor_subsys = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    level_subsys = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_subsys = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    specs = _active_capture_specs()
    _ACTIVE_CAPTURE_STATE.clear()
    _ACTIVE_CAPTURE_STATE.update(
        {
            "editor_subsys": editor_subsys,
            "level_subsys": level_subsys,
            "actor_subsys": actor_subsys,
            "output_dir": output_dir,
            "anim_cache": {},
            "specs": specs,
            "shot_idx": 0,
            "done": False,
        }
    )
    _setup_phase(_ACTIVE_CAPTURE_STATE, specs[0].phase)
    handle = unreal.register_slate_post_tick_callback(_on_slate_post_tick)
    _ACTIVE_CAPTURE_STATE["tick_handle"] = handle
    _log(f"Registered Dart capture state machine ({len(specs)} shots across Seles + BattleArena)")


def _main() -> None:
    if unreal is not None:
        try:
            run_ue5_capture(DEFAULT_OUTPUT_DIR)
        except Exception as exc:
            _log_error(f"CAPTURE FAIL: {exc}\n{traceback.format_exc()}")
            _cleanup_capture_state(_ACTIVE_CAPTURE_STATE)
            css._request_clean_editor_exit()
        return

    parser = argparse.ArgumentParser(description="Validate UE5 Dart 8-shot Metal RHI PNG screenshots.")
    parser.add_argument("--validate-only", action="store_true", help="Validate all 8 PNG shots on disk.")
    parser.add_argument("--output-dir", default=DEFAULT_OUTPUT_DIR, help="Directory containing PNG shots.")
    args = parser.parse_args()
    if args.validate_only:
        all_stats = validate_all_dart_shots(args.output_dir)
        for shot_name, st in all_stats.items():
            print(
                f"{shot_name}: mean_luma={st['mean_srgb_luma']:.4f} "
                f"std={st['std_srgb_luma']:.4f} clipped={st['clipped_white_frac']:.4f}"
            )
        print("VALIDATE OK")
    else:
        parser.print_help()
        sys.exit(2)


if __name__ == "__main__":
    _main()
