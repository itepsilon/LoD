"""Offscreen UE5 Metal RHI 8-camera Lumen screenshot capture and PNG validator for Seles Village."""
from __future__ import annotations

import argparse
import math
import os
import struct
import sys
import traceback
import zlib

try:
    import unreal  # type: ignore
except ImportError:
    unreal = None

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
PROJECT_ROOT = os.path.normpath(os.path.join(SCRIPT_DIR, "..", ".."))
DEFAULT_OUTPUT_DIR = os.path.join(PROJECT_ROOT, "Content", "SourceArt", "Seles", "Previews", "UE5_Shots")
SELES_MAP_PATH = "/Game/Maps/L_SelesVillage"

CAPTURE_WIDTH = 1600
CAPTURE_HEIGHT = 900
CAPTURE_FOV_DEG = 72.0

WARMUP_TICKS = 30
SETTLE_TICKS_PER_SHOT = 8

MIN_MEAN_LUMA = 0.14
MAX_MEAN_LUMA = 0.88
MIN_LUMA_STD = 0.005

PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"

SELES_SHOT_SPECS: tuple[tuple[str, tuple[float, float, float], tuple[float, float, float]], ...] = (
    ("01_SE_Gate_Arrival", (-3150.0, 3500.0, 290.0), (-1750.0, 2100.0, 160.0)),
    ("02_Bridge_To_Square", (-2050.0, 2400.0, 230.0), (-500.0, 700.0, 180.0)),
    ("03_Central_Square_Well", (-800.0, 950.0, 260.0), (-350.0, -1800.0, 220.0)),
    ("04_Manor_And_Chest", (-1250.0, -900.0, 230.0), (-550.0, -2300.0, 280.0)),
    ("05_Graveyard_AncientOak", (450.0, -1650.0, 210.0), (2550.0, -2650.0, 380.0)),
    ("06_Training_Yard_NorthGate", (2150.0, 50.0, 240.0), (3600.0, 100.0, 240.0)),
    ("07_Creek_Waterfall_BurnSite", (900.0, 3250.0, 320.0), (2850.0, 3750.0, 360.0)),
    ("08_BirdsEye_Overview", (-3900.0, 4100.0, 3600.0), (200.0, -150.0, 120.0)),
)

SHOW_FLAG_NAMES: tuple[str, ...] = (
    "Lighting",
    "GlobalIllumination",
    "LumenGlobalIllumination",
    "LumenReflections",
    "LumenScreenTraces",
    "LumenDetailTraces",
    "LumenGlobalTraces",
    "LumenFarFieldTraces",
    "LumenSecondaryBounces",
    "SkyLighting",
    "Atmosphere",
    "Fog",
    "VolumetricFog",
    "Cloud",
    "PostProcessing",
    "Tonemapper",
    "EyeAdaptation",
    "Bloom",
    "DynamicShadows",
    "AntiAliasing",
    "TemporalAA",
    "Translucency",
    "Particles",
    "StaticMeshes",
    "InstancedStaticMeshes",
    "NaniteMeshes",
)


def compute_look_at_rotator_deg(
    eye: tuple[float, float, float],
    target: tuple[float, float, float],
) -> tuple[float, float, float]:
    """Returns UE (pitch, yaw, roll) in degrees aiming +X from eye toward target."""
    dx = float(target[0]) - float(eye[0])
    dy = float(target[1]) - float(eye[1])
    dz = float(target[2]) - float(eye[2])
    dist_sq = dx * dx + dy * dy + dz * dz
    if dist_sq < 1e-8:
        raise ValueError(f"Eye {eye} and target {target} are coincident")
    horiz = math.hypot(dx, dy)
    yaw_deg = math.degrees(math.atan2(dy, dx))
    pitch_deg = math.degrees(math.atan2(dz, horiz))
    return (pitch_deg, yaw_deg, 0.0)


def linear_to_srgb_u8(val: float) -> int:
    """Converts normalized linear color [0..1] to 8-bit sRGB integer [0..255]."""
    clamped = max(0.0, min(1.0, float(val)))
    if clamped <= 0.0031308:
        srgb = clamped * 12.92
    else:
        srgb = 1.055 * (clamped ** (1.0 / 2.4)) - 0.055
    return max(0, min(255, int(round(srgb * 255.0))))


def srgb_u8_to_linear(val: int) -> float:
    """Converts 8-bit sRGB integer [0..255] to normalized linear value [0..1]."""
    c = max(0.0, min(1.0, float(val) / 255.0))
    if c <= 0.04045:
        return c / 12.92
    return ((c + 0.055) / 1.055) ** 2.4


def _png_chunk(chunk_type: bytes, data: bytes) -> bytes:
    crc = zlib.crc32(chunk_type + data) & 0xFFFFFFFF
    return struct.pack(">I", len(data)) + chunk_type + data + struct.pack(">I", crc)


def write_png_rgba(path: str, width: int, height: int, rgba_bytes: bytes) -> None:
    """Writes an 8-bit RGBA PNG atomically without external dependencies."""
    expected_len = width * height * 4
    if len(rgba_bytes) != expected_len:
        raise ValueError(f"Expected {expected_len} RGBA bytes for {width}x{height}, got {len(rgba_bytes)}")
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    stride = width * 4
    raw = bytearray((stride + 1) * height)
    for row in range(height):
        dst_row = row * (stride + 1)
        src_row = row * stride
        raw[dst_row] = 0
        raw[dst_row + 1 : dst_row + 1 + stride] = rgba_bytes[src_row : src_row + stride]

    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    idat = zlib.compress(bytes(raw), level=6)
    png_data = PNG_SIGNATURE + _png_chunk(b"IHDR", ihdr) + _png_chunk(b"IDAT", idat) + _png_chunk(b"IEND", b"")
    tmp_path = f"{path}.tmp"
    with open(tmp_path, "wb") as f:
        f.write(png_data)
    os.replace(tmp_path, path)


def _paeth_predictor(a: int, b: int, c: int) -> int:
    p = a + b - c
    pa = abs(p - a)
    pb = abs(p - b)
    pc = abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    if pb <= pc:
        return b
    return c


def read_png_rgba(path: str) -> tuple[int, int, bytes]:
    """Reads an 8-bit RGB or RGBA PNG and returns (width, height, rgba_bytes)."""
    if not os.path.isfile(path):
        raise RuntimeError(f"Missing PNG file: {path}")
    with open(path, "rb") as f:
        data = f.read()
    if len(data) < 33 or data[:8] != PNG_SIGNATURE:
        raise RuntimeError(f"Invalid PNG signature in {path}")

    pos = 8
    width = height = bit_depth = color_type = -1
    idat_chunks: list[bytes] = []
    seen_iend = False
    while pos + 12 <= len(data):
        length = struct.unpack_from(">I", data, pos)[0]
        ctype = data[pos + 4 : pos + 8]
        chunk_end = pos + 8 + length
        if chunk_end + 4 > len(data):
            raise RuntimeError(f"Truncated PNG chunk {ctype!r} in {path}")
        payload = data[pos + 8 : chunk_end]
        expected_crc = struct.unpack_from(">I", data, chunk_end)[0]
        actual_crc = zlib.crc32(ctype + payload) & 0xFFFFFFFF
        if expected_crc != actual_crc:
            raise RuntimeError(f"PNG CRC mismatch in chunk {ctype!r} of {path}")
        if ctype == b"IHDR":
            if len(payload) != 13:
                raise RuntimeError(f"Invalid IHDR length in {path}")
            width, height, bit_depth, color_type, comp, filt, interlace = struct.unpack(">IIBBBBB", payload)
            if bit_depth != 8 or color_type not in (2, 6) or comp != 0 or filt != 0 or interlace != 0:
                raise RuntimeError(
                    f"Unsupported PNG format in {path}: depth={bit_depth}, color={color_type}, interlace={interlace}"
                )
        elif ctype == b"IDAT":
            idat_chunks.append(payload)
        elif ctype == b"IEND":
            seen_iend = True
            break
        pos = chunk_end + 4

    if width <= 0 or height <= 0 or not idat_chunks or not seen_iend:
        raise RuntimeError(f"Incomplete PNG structure in {path}")

    bpp = 4 if color_type == 6 else 3
    stride = width * bpp
    raw = zlib.decompress(b"".join(idat_chunks))
    expected_raw_len = (stride + 1) * height
    if len(raw) != expected_raw_len:
        raise RuntimeError(f"Decompressed PNG byte count {len(raw)} != {expected_raw_len} in {path}")

    rgba = bytearray(width * height * 4)
    prev_row = bytearray(stride)
    for row in range(height):
        row_start = row * (stride + 1)
        filt = raw[row_start]
        src = raw[row_start + 1 : row_start + 1 + stride]
        recon = bytearray(stride)
        if filt == 0:
            recon[:] = src
        elif filt == 1:
            for i in range(stride):
                left = recon[i - bpp] if i >= bpp else 0
                recon[i] = (src[i] + left) & 0xFF
        elif filt == 2:
            for i in range(stride):
                recon[i] = (src[i] + prev_row[i]) & 0xFF
        elif filt == 3:
            for i in range(stride):
                left = recon[i - bpp] if i >= bpp else 0
                up = prev_row[i]
                recon[i] = (src[i] + ((left + up) >> 1)) & 0xFF
        elif filt == 4:
            for i in range(stride):
                left = recon[i - bpp] if i >= bpp else 0
                up = prev_row[i]
                up_left = prev_row[i - bpp] if i >= bpp else 0
                recon[i] = (src[i] + _paeth_predictor(left, up, up_left)) & 0xFF
        else:
            raise RuntimeError(f"Unsupported PNG filter {filt} in {path}")
        prev_row = recon

        dst_base = row * width * 4
        if bpp == 4:
            rgba[dst_base : dst_base + width * 4] = recon
        else:
            for px in range(width):
                s_idx = px * 3
                d_idx = dst_base + px * 4
                rgba[d_idx] = recon[s_idx]
                rgba[d_idx + 1] = recon[s_idx + 1]
                rgba[d_idx + 2] = recon[s_idx + 2]
                rgba[d_idx + 3] = 255

    return width, height, bytes(rgba)


def compute_png_luma_stats(rgba_bytes: bytes) -> dict[str, float]:
    """Computes Rec.709 sRGB luminance statistics across RGBA bytes."""
    if not rgba_bytes or len(rgba_bytes) % 4 != 0:
        raise ValueError("Invalid RGBA pixel buffer")
    pixel_count = len(rgba_bytes) // 4
    step = 4 if pixel_count >= 160000 else 1
    sampled = 0
    luma_sum = 0.0
    luma_sq_sum = 0.0
    min_luma = 1.0
    max_luma = 0.0
    clipped = 0
    crushed = 0
    alpha_min = 255

    inv_255 = 1.0 / 255.0
    for idx in range(0, pixel_count, step):
        off = idx * 4
        r = rgba_bytes[off] * inv_255
        g = rgba_bytes[off + 1] * inv_255
        b = rgba_bytes[off + 2] * inv_255
        a = rgba_bytes[off + 3]
        luma = 0.2126 * r + 0.7152 * g + 0.0722 * b
        luma_sum += luma
        luma_sq_sum += luma * luma
        if luma < min_luma:
            min_luma = luma
        if luma > max_luma:
            max_luma = luma
        if luma >= 0.98:
            clipped += 1
        if luma <= 0.02:
            crushed += 1
        if a < alpha_min:
            alpha_min = a
        sampled += 1

    mean_luma = luma_sum / sampled
    var_luma = max(0.0, (luma_sq_sum / sampled) - (mean_luma * mean_luma))
    return {
        "mean_srgb_luma": mean_luma,
        "std_srgb_luma": math.sqrt(var_luma),
        "min_srgb_luma": min_luma,
        "max_srgb_luma": max_luma,
        "clipped_white_frac": clipped / sampled,
        "crushed_black_frac": crushed / sampled,
        "alpha_min": float(alpha_min),
    }


def validate_png_shot(
    path: str,
    expected_width: int = CAPTURE_WIDTH,
    expected_height: int = CAPTURE_HEIGHT,
    min_luma: float = MIN_MEAN_LUMA,
    max_luma: float = MAX_MEAN_LUMA,
) -> dict[str, float]:
    """Validates a captured shot PNG exists, matches dimensions, and is properly exposed."""
    width, height, rgba_bytes = read_png_rgba(path)
    if width != expected_width or height != expected_height:
        raise RuntimeError(f"{path} dimensions {width}x{height} != expected {expected_width}x{expected_height}")
    stats = compute_png_luma_stats(rgba_bytes)
    mean_luma = stats["mean_srgb_luma"]
    std_luma = stats["std_srgb_luma"]
    if mean_luma < min_luma or mean_luma > max_luma:
        raise RuntimeError(
            f"{path} mean sRGB luma {mean_luma:.4f} outside [{min_luma:.2f}, {max_luma:.2f}] (stats={stats})"
        )
    if std_luma < MIN_LUMA_STD:
        raise RuntimeError(f"{path} image contrast std {std_luma:.5f} < {MIN_LUMA_STD} (flat/unrendered frame)")
    return stats


def validate_all_shots(
    output_dir: str = DEFAULT_OUTPUT_DIR,
    specs: tuple[tuple[str, tuple[float, float, float], tuple[float, float, float]], ...] = SELES_SHOT_SPECS,
    expected_width: int = CAPTURE_WIDTH,
    expected_height: int = CAPTURE_HEIGHT,
) -> dict[str, dict[str, float]]:
    """Validates all 8 shot PNGs in output_dir and returns luminance diagnostics per shot."""
    results: dict[str, dict[str, float]] = {}
    for shot_name, _eye, _look in specs:
        png_path = os.path.join(output_dir, f"{shot_name}.png")
        results[shot_name] = validate_png_shot(
            png_path,
            expected_width=expected_width,
            expected_height=expected_height,
        )
    return results


# ---------------------------------------------------------------------------
# Unreal Engine 5.8 Metal RHI Capture State Machine
# ---------------------------------------------------------------------------

_ACTIVE_CAPTURE_STATE: dict[str, object] = {}


def _log(msg: str) -> None:
    if unreal is not None:
        unreal.log(f"[SelesCapture] {msg}")
    else:
        print(f"[SelesCapture] {msg}", flush=True)


def _log_error(msg: str) -> None:
    if unreal is not None:
        unreal.log_error(f"[SelesCapture] {msg}")
    else:
        print(f"[SelesCapture] ERROR: {msg}", file=sys.stderr, flush=True)


def _find_seles_stage(world: object) -> object:
    actors = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.SelesVillageStage)
    if not actors:
        raise RuntimeError("No ASelesVillageStage found in loaded map")
    return actors[0]


def _configure_capture_component(capture_comp: object, stage: object, render_target: object) -> None:
    capture_comp.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_TONE_CURVE_HDR)
    capture_comp.set_editor_property("capture_every_frame", False)
    capture_comp.set_editor_property("capture_on_movement", False)
    capture_comp.set_editor_property("always_persist_rendering_state", True)
    capture_comp.set_editor_property("fov_angle", float(CAPTURE_FOV_DEG))
    capture_comp.set_editor_property("texture_target", render_target)

    show_flags = []
    for flag_name in SHOW_FLAG_NAMES:
        setting = unreal.EngineShowFlagsSetting()
        setting.set_editor_property("show_flag_name", flag_name)
        setting.set_editor_property("enabled", True)
        show_flags.append(setting)
    capture_comp.set_editor_property("show_flag_settings", show_flags)

    pp_comps = stage.get_components_by_class(unreal.PostProcessComponent)
    if pp_comps:
        pp_settings = pp_comps[0].get_editor_property("settings")
        capture_comp.set_editor_property("post_process_settings", pp_settings)
        capture_comp.set_editor_property("post_process_blend_weight", 1.0)
    else:
        _log("Warning: ASelesVillageStage had no PostProcessComponent; using default capture post-process")


def _export_render_target_to_png(world: object, render_target: object, out_dir: str, shot_name: str) -> str:
    os.makedirs(out_dir, exist_ok=True)
    png_path = os.path.join(out_dir, f"{shot_name}.png")
    if os.path.isfile(png_path):
        os.remove(png_path)

    # First attempt native UE5 export_render_target; verify opaque 8-bit PNG output
    unreal.RenderingLibrary.export_render_target(world, render_target, out_dir, f"{shot_name}.png")
    if os.path.isfile(png_path):
        try:
            w, h, rgba = read_png_rgba(png_path)
            if w == CAPTURE_WIDTH and h == CAPTURE_HEIGHT:
                stats = compute_png_luma_stats(rgba)
                if stats["alpha_min"] >= 255.0:
                    return png_path
                # SceneCapture often leaves alpha=0 or inverted opacity; normalize alpha=255
                fixed = bytearray(rgba)
                fixed[3::4] = b"\xff" * (w * h)
                write_png_rgba(png_path, w, h, bytes(fixed))
                return png_path
        except Exception as exc:
            _log(f"export_render_target output unusable for {shot_name} ({exc}); falling back to read_render_target")

    # Remove any non-PNG sidecar (e.g. .hdr/.exr) if export_render_target produced one
    for ext in ("", ".hdr", ".HDR", ".exr", ".EXR"):
        sidecar = os.path.join(out_dir, f"{shot_name}{ext}")
        if sidecar != png_path and os.path.isfile(sidecar):
            os.remove(sidecar)

    colors = unreal.RenderingLibrary.read_render_target(world, render_target, True)
    if not colors or len(colors) != CAPTURE_WIDTH * CAPTURE_HEIGHT:
        raw_colors = unreal.RenderingLibrary.read_render_target_raw(world, render_target, True)
        if not raw_colors or len(raw_colors) != CAPTURE_WIDTH * CAPTURE_HEIGHT:
            raise RuntimeError(f"Failed reading pixels from render target for {shot_name}")
        buf = bytearray(CAPTURE_WIDTH * CAPTURE_HEIGHT * 4)
        for idx, lc in enumerate(raw_colors):
            off = idx * 4
            buf[off] = linear_to_srgb_u8(lc.r)
            buf[off + 1] = linear_to_srgb_u8(lc.g)
            buf[off + 2] = linear_to_srgb_u8(lc.b)
            buf[off + 3] = 255
        write_png_rgba(png_path, CAPTURE_WIDTH, CAPTURE_HEIGHT, bytes(buf))
        return png_path

    buf = bytearray(CAPTURE_WIDTH * CAPTURE_HEIGHT * 4)
    for idx, c in enumerate(colors):
        off = idx * 4
        buf[off] = int(c.r) & 0xFF
        buf[off + 1] = int(c.g) & 0xFF
        buf[off + 2] = int(c.b) & 0xFF
        buf[off + 3] = 255
    write_png_rgba(png_path, CAPTURE_WIDTH, CAPTURE_HEIGHT, bytes(buf))
    return png_path


def _cleanup_capture_state(state: dict[str, object]) -> None:
    handle = state.pop("tick_handle", None)
    if handle is not None:
        try:
            unreal.unregister_slate_post_tick_callback(handle)
        except Exception:
            pass
    actor = state.pop("capture_actor", None)
    if actor is not None:
        try:
            actor_subsys = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
            actor_subsys.destroy_actor(actor)
        except Exception:
            pass
    rt = state.pop("render_target", None)
    if rt is not None:
        try:
            unreal.RenderingLibrary.release_render_target2d(rt)
        except Exception:
            pass


def _request_clean_editor_exit() -> None:
    if hasattr(unreal, "EditorPythonScripting"):
        unreal.EditorPythonScripting.set_keep_python_script_alive(False)
    else:
        unreal.SystemLibrary.quit_editor()


def _pose_capture_and_viewport(
    capture_actor: object,
    level_subsys: object,
    eye: tuple[float, float, float],
    look: tuple[float, float, float],
) -> None:
    pitch, yaw, roll = compute_look_at_rotator_deg(eye, look)
    loc = unreal.Vector(eye[0], eye[1], eye[2])
    rot = unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)
    capture_actor.set_actor_location_and_rotation(loc, rot, False, True)
    if level_subsys is not None:
        try:
            level_subsys.set_level_viewport_camera_info(loc, rot)
            level_subsys.set_level_viewport_fov(float(CAPTURE_FOV_DEG))
        except Exception:
            pass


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
            # Guard against re-entrant slate tick pumps inside finish_loading_before_screenshot()
            state["phase"] = "finishing"
            _log("Flushing shader/asset compilation via finish_loading_before_screenshot()...")
            unreal.AutomationLibrary.finish_loading_before_screenshot()
            _log("Shader/asset compilation flushed; starting Metal RHI warmup ticks...")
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

        capture_actor = state["capture_actor"]
        capture_comp = state["capture_comp"]
        level_subsys = state.get("level_subsys")
        world = state["world"]
        rt = state["render_target"]
        out_dir = str(state["output_dir"])
        shot_idx = int(state["shot_idx"])

        if phase == "pose_shot":
            shot_name, eye, look = SELES_SHOT_SPECS[shot_idx]
            _pose_capture_and_viewport(capture_actor, level_subsys, eye, look)
            capture_comp.set_editor_property("capture_every_frame", True)
            state["shot_ticks"] = 0
            state["phase"] = "settle_shot"
            return

        if phase == "settle_shot":
            state["shot_ticks"] = int(state["shot_ticks"]) + 1
            if int(state["shot_ticks"]) < SETTLE_TICKS_PER_SHOT:
                return
            shot_name, _eye, _look = SELES_SHOT_SPECS[shot_idx]
            capture_comp.set_editor_property("capture_every_frame", False)
            capture_comp.capture_scene()
            png_path = _export_render_target_to_png(world, rt, out_dir, shot_name)
            stats = validate_png_shot(png_path)
            _log(
                f"Captured {shot_name}.png: mean_luma={stats['mean_srgb_luma']:.4f}, "
                f"std={stats['std_srgb_luma']:.4f}, min={stats['min_srgb_luma']:.3f}, "
                f"max={stats['max_srgb_luma']:.3f}, clipped={stats['clipped_white_frac']:.4f}"
            )
            shot_idx += 1
            if shot_idx >= len(SELES_SHOT_SPECS):
                validate_all_shots(out_dir)
                state["done"] = True
                _cleanup_capture_state(state)
                unreal.log_warning("CAPTURE OK")
                _request_clean_editor_exit()
                return
            state["shot_idx"] = shot_idx
            state["phase"] = "pose_shot"
            return

    except Exception as exc:
        state["done"] = True
        _log_error(f"CAPTURE FAIL: {exc}\n{traceback.format_exc()}")
        _cleanup_capture_state(state)
        _request_clean_editor_exit()


def run_ue5_capture(output_dir: str = DEFAULT_OUTPUT_DIR) -> None:
    """Initializes Metal RHI offscreen capture for /Game/Maps/L_SelesVillage."""
    if unreal is None:
        raise RuntimeError("run_ue5_capture must execute inside UnrealEditor")

    editor_subsys = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    level_subsys = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_subsys = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    world = editor_subsys.get_editor_world()
    if world is None or "L_SelesVillage" not in world.get_name():
        _log(f"Loading map {SELES_MAP_PATH}...")
        if not level_subsys.load_level(SELES_MAP_PATH):
            raise RuntimeError(f"Failed loading {SELES_MAP_PATH}")
        world = editor_subsys.get_editor_world()
        if world is None:
            raise RuntimeError("Editor world is None after loading L_SelesVillage")

    stage = _find_seles_stage(world)
    if hasattr(unreal, "EditorPythonScripting"):
        unreal.EditorPythonScripting.set_keep_python_script_alive(True)
    _log(f"Verified ASelesVillageStage: {stage.get_name()} in world {world.get_name()}")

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

    first_name, first_eye, first_look = SELES_SHOT_SPECS[0]
    pitch, yaw, roll = compute_look_at_rotator_deg(first_eye, first_look)
    capture_actor = actor_subsys.spawn_actor_from_class(
        unreal.SceneCapture2D,
        unreal.Vector(first_eye[0], first_eye[1], first_eye[2]),
        unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw),
        transient=True,
    )
    if capture_actor is None:
        unreal.RenderingLibrary.release_render_target2d(rt)
        raise RuntimeError("Failed spawning transient ASceneCapture2D")

    capture_comp = capture_actor.capture_component2d
    _configure_capture_component(capture_comp, stage, rt)
    _pose_capture_and_viewport(capture_actor, level_subsys, first_eye, first_look)

    os.makedirs(output_dir, exist_ok=True)
    _ACTIVE_CAPTURE_STATE.clear()
    _ACTIVE_CAPTURE_STATE.update(
        {
            "world": world,
            "stage": stage,
            "level_subsys": level_subsys,
            "capture_actor": capture_actor,
            "capture_comp": capture_comp,
            "render_target": rt,
            "output_dir": output_dir,
            "phase": "finish_loading",
            "tick_count": 0,
            "shot_idx": 0,
            "shot_ticks": 0,
            "done": False,
        }
    )
    handle = unreal.register_slate_post_tick_callback(_on_slate_post_tick)
    _ACTIVE_CAPTURE_STATE["tick_handle"] = handle
    _log(f"Registered slate capture state machine (warmup={WARMUP_TICKS} ticks, first={first_name})")


def _main() -> None:
    if unreal is not None:
        try:
            run_ue5_capture(DEFAULT_OUTPUT_DIR)
        except Exception as exc:
            _log_error(f"CAPTURE FAIL: {exc}\n{traceback.format_exc()}")
            _cleanup_capture_state(_ACTIVE_CAPTURE_STATE)
            _request_clean_editor_exit()
        return

    parser = argparse.ArgumentParser(description="Validate UE5 Seles Village captured PNG screenshots.")
    parser.add_argument("--validate-only", action="store_true", help="Validate all 8 PNG shots on disk.")
    parser.add_argument("--output-dir", default=DEFAULT_OUTPUT_DIR, help="Directory containing PNG shots.")
    args = parser.parse_args()
    if args.validate_only:
        all_stats = validate_all_shots(args.output_dir)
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
