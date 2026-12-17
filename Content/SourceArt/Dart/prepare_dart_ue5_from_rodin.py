"""Builds Dart's UE5 Manny/Quinn 91-bone SkeletalMesh + 28 Animations + 4K Crisp-Face PBR Atlas.

Inputs:
  --rodin-fbx       : Hyper3D Rodin UE5 FBX export (89-bone UE5 Manny rig + neural shell skinning + 10 native mocap clips)
  --extra-rodin-fbx : Additional Rodin UE5 warrior mocap FBX packs (repeatable)
  --rodin-tex-dir   : Original Rodin 2048px PBR texture folder (texture_diffuse/normal/roughness/metallic.png)
  --face-albedo     : Orthographic front-aligned crisp JRPG face albedo (T_Dart_FaceOrtho_Src.jpg)

Outputs (into Content/SourceArt/Dart/):
  - Textures/T_Dart_Atlas_{BC,N,ORM}.png (4096² split-atlas: 3072² body + 942² dedicated crisp face tile)
  - Dart_UE5.glb                         (50k-tri 6-slot mesh, 91 UE5 Manny bones incl. weapon_r/weapon_back, all 28 Anim_* clips)
  - Dart_UE5.blend                       (editable Blender master file)
  - Previews/Dart_UE5_{face,showcase}.png
"""
from __future__ import annotations

import argparse
import math
import os
import sys
import tempfile
import time

import bmesh
import bpy
from mathutils import Euler, Matrix, Quaternion, Vector
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, os.path.join(REPO, "Content", "Python"))

import synth_battle_skeletal as sbs  # noqa: E402

SLOT_ORDER = ("CrimsonArmor", "HairBlonde", "HeadbandRed", "Skin", "DarkCloth", "BrownLeather")

# Split-atlas UV layout inside 4096x4096 T_Dart_Atlas_{BC,N,ORM}.png:
#   Body (Rodin original UVs): [0.00 .. 0.75] x [0.00 .. 0.75]  (3072 x 3072 px)
#   Dedicated Front Face Tile: [0.76 .. 0.99] x [0.01 .. 0.24]  (942 x 942 px = 36x face texel boost!)
BODY_UV_SCALE = 0.75
FACE_U0, FACE_U1 = 0.76, 0.99
FACE_V0, FACE_V1 = 0.01, 0.24
# Exact orthographic camera used to capture self-aligned crisp face albedo on the 1.90 m UE5 Dart mesh
FACE_CAM_X = 0.0000
FACE_CAM_Z = 1.6650
FACE_CAM_SCALE = 0.26

# 1-to-1 bone correspondence from Rodin 52-bone Hips retarget FBX -> UE5 89-bone Manny skeleton
RODIN_TO_UE5_BONE_MAP: tuple[tuple[str, tuple[str, ...]], ...] = (
    ("Hips", ("pelvis",)),
    ("Spine", ("spine_01", "spine_02")),
    ("Spine1", ("spine_03",)),
    ("Spine2", ("spine_04", "spine_05")),
    ("Neck", ("neck_01",)),
    ("Head", ("head",)),
    ("LeftShoulder", ("clavicle_l",)),
    ("LeftArm", ("upperarm_l",)),
    ("LeftForeArm", ("lowerarm_l",)),
    ("LeftHand", ("hand_l",)),
    ("LeftHandThumb1", ("thumb_01_l",)),
    ("LeftHandThumb2", ("thumb_02_l",)),
    ("LeftHandThumb3", ("thumb_03_l",)),
    ("LeftHandIndex1", ("index_01_l",)),
    ("LeftHandIndex2", ("index_02_l",)),
    ("LeftHandIndex3", ("index_03_l",)),
    ("LeftHandMiddle1", ("middle_01_l",)),
    ("LeftHandMiddle2", ("middle_02_l",)),
    ("LeftHandMiddle3", ("middle_03_l",)),
    ("LeftHandRing1", ("ring_01_l",)),
    ("LeftHandRing2", ("ring_02_l",)),
    ("LeftHandRing3", ("ring_03_l",)),
    ("LeftHandPinky1", ("pinky_01_l",)),
    ("LeftHandPinky2", ("pinky_02_l",)),
    ("LeftHandPinky3", ("pinky_03_l",)),
    ("RightShoulder", ("clavicle_r",)),
    ("RightArm", ("upperarm_r",)),
    ("RightForeArm", ("lowerarm_r",)),
    ("RightHand", ("hand_r",)),
    ("RightHandThumb1", ("thumb_01_r",)),
    ("RightHandThumb2", ("thumb_02_r",)),
    ("RightHandThumb3", ("thumb_03_r",)),
    ("RightHandIndex1", ("index_01_r",)),
    ("RightHandIndex2", ("index_02_r",)),
    ("RightHandIndex3", ("index_03_r",)),
    ("RightHandMiddle1", ("middle_01_r",)),
    ("RightHandMiddle2", ("middle_02_r",)),
    ("RightHandMiddle3", ("middle_03_r",)),
    ("RightHandRing1", ("ring_01_r",)),
    ("RightHandRing2", ("ring_02_r",)),
    ("RightHandRing3", ("ring_03_r",)),
    ("RightHandPinky1", ("pinky_01_r",)),
    ("RightHandPinky2", ("pinky_02_r",)),
    ("RightHandPinky3", ("pinky_03_r",)),
    ("LeftUpLeg", ("thigh_l",)),
    ("LeftLeg", ("calf_l",)),
    ("LeftFoot", ("foot_l",)),
    ("LeftToeBase", ("ball_l",)),
    ("RightUpLeg", ("thigh_r",)),
    ("RightLeg", ("calf_r",)),
    ("RightFoot", ("foot_r",)),
    ("RightToeBase", ("ball_r",)),
)

# Right-hand curled sword-grip finger curls (+Z local flexion closes fingers tightly inward around the grip!)
RIGHT_FINGER_CURLS: dict[str, float] = {
    "index_01_r": 66.0, "index_02_r": 86.0, "index_03_r": 62.0,
    "middle_01_r": 70.0, "middle_02_r": 88.0, "middle_03_r": 64.0,
    "ring_01_r": 74.0, "ring_02_r": 90.0, "ring_03_r": 66.0,
    "pinky_01_r": 76.0, "pinky_02_r": 90.0, "pinky_03_r": 66.0,
    "thumb_01_r": 34.0, "thumb_02_r": 36.0, "thumb_03_r": 26.0,
}

# Mapping of Dart's locomotion/stance/reaction cues to Rodin's native UE5 mocap Actions
# Authentic PS1 Legend of Dragoon / Severed Chains stands: rock-steady grounded bases, ZERO boxer swaying,
# UPRIGHT VERTICAL two-handed broadsword Battle Ready (Idle), HORIZONTAL CROSS-CHEST Guard (DefendLoop),
# and exact coaxial palm + finger-wrap IK on BOTH hands!
RODIN_NATIVE_CLIPS: dict[str, dict] = {
    "Idle": {
        "source": "human_000091",  # rock-steady wide planted bladed fighter stance (zero drift!)
        "trim_frames": (1, 60),    # 1.97s seamless steady combat readiness loop
        "loop": True,
        "zero_xy_drift": True,
        "xy_scale": 0.0,           # rock-steady planted boots — zero swaying or hopping!
        "z_offset_cm": -7.8,       # athletic grounded inverted-V power crouch (flat boots, matches PS1 rip #1!)
        "z_amp_scale": 1.5,        # calm ~0.75 cm focused combat breathing
        "breath_chest_deg": 1.8,   # subtle natural chest expansion
        "leg_bend_deg": 9.5,       # athletic grounded knee bend
        "leg_spread_deg": 9.5,     # iconic PS1 wide inverted-V power footing (~86 cm stance, flat boots!)
        "yaw_deg": -16.0,          # left armored shoulder angled slightly forward (matches PS1 rip #1!)
        "head_yaw_deg": 14.0,      # piercing blue eyes locked straight forward on opponent
        "spine_pitch_deg": -2.5,   # focused athletic swordsman readiness
        "head_pitch_deg": 2.5,     # level confident gaze
        "right_arm_override": {
            "blend": 0.95,
            "upperarm_r": (34.0, -28.0, -24.0),  # right hand & crimson crossguard tucked at right-center chest!
            "lowerarm_r": (74.0, 0.0, -34.0),    # crisp two-handed bend with zero reach tension
            "hand_r": (0.0, 0.0, 0.0),
        },
        "weapon_world_dir_ue": (-0.50, 0.16, 0.85),  # iconic PS1 rip #1 ~60° upward-right diagonal broadsword!
        "weapon_edge_hint_ue": (0.0, 1.0, 0.0),      # wide flat silver blade facing camera/opponent!
        "align_right_hand_grip": True,               # align right fist cylinder coaxially around upper leather grip!
        "two_handed_grip_offset_cm": -12.5,          # exact 2-bone coaxial palm IK locks left hand tightly under right pinky!
        "curl_left_guard": True,
        "left_fist_scale": 1.0,
    },
    "AscendedIdle": {
        "source": "human_000091",  # wide planted bladed Dragoon power stance (67 cm footing, zero drift)
        "trim_frames": (1, 60),    # 1.97s loop
        "loop": True,
        "zero_xy_drift": True,
        "xy_scale": 0.0,
        "z_offset_cm": 4.5,        # subtle Dragoon power levitation
        "z_amp_scale": 2.2,        # calm ~1.1 cm luminous breathing hover
        "breath_chest_deg": 2.4,
        "yaw_deg": 16.0,
        "spine_pitch_deg": 6.0,    # proud open Dragoon chest
        "head_pitch_deg": -5.0,
        "left_arm_override": {
            "blend": 0.90,
            "upperarm_l": (46.0, 10.0, 18.0),
            "lowerarm_l": (60.0, 0.0, 22.0),
            "hand_l": (0.0, 0.0, 0.0),
        },
        "right_arm_override": {
            "blend": 0.90,
            "upperarm_r": (34.0, -10.0, -14.0),
            "lowerarm_r": (40.0, 0.0, -14.0),
            "hand_r": (0.0, 0.0, 0.0),
        },
        "curl_left_guard": True,
        "weapon_r_ue": (-78.0, 16.0, -8.0),
    },
    "DefendLoop": {
        "source": "human_000091",  # rock-steady wide planted bladed fighter stance (zero drift)
        "trim_frames": (1, 60),
        "loop": True,
        "zero_xy_drift": True,
        "xy_scale": 0.0,           # rock-solid immovable guard — zero swaying!
        "z_offset_cm": -11.8,      # deep braced PS1 defensive lunge crouch (grounded flat boots, matches PS1 rip #2!)
        "z_amp_scale": 1.1,        # ultra-steady ~0.50 cm braced guard breath
        "breath_chest_deg": 1.2,
        "leg_bend_deg": 13.0,      # deep low defensive knee bend
        "leg_spread_deg": 11.5,    # wide ~90 cm PS1 defensive lunge footing (flat boots!)
        "yaw_deg": 48.0,           # bladed sideways CCW stance: bare right arm forward, left shoulder tucked behind blade (PS1 rip #2!)
        "head_yaw_deg": -38.0,     # fierce steel-blue eyes peering straight ahead over the top edge of the horizontal blade!
        "spine_pitch_deg": -9.0,   # crouched compactly behind the horizontal broadblade wall
        "head_pitch_deg": 8.5,     # sharp alert gaze straight over the blade
        "right_arm_override": {
            "blend": 0.96,
            "upperarm_r": (52.0, 36.0, -40.0),  # swings bare right arm across sternum, raising hands HIGH to cheek/jaw on viewer's upper-right (PS1 rip #2!)
            "lowerarm_r": (90.0, 0.0, -35.0),   # crisp bent bare right elbow framing lower guard cleanly
            "hand_r": (0.0, 0.0, 0.0),
        },
        "weapon_world_dir_ue": (-0.95, 0.18, -0.22),  # PS1 rip #2 HORIZONTAL broadblade sweeping cleanly IN FRONT of right pauldron, chest & throat (zero shoulder clipping!)
        "weapon_edge_hint_ue": (0.0, 1.0, 0.0),        # WIDE FLAT STEEL FACE directly shielding chest/heart toward enemy (vertical crossguard!)
        "align_right_hand_grip": True,                 # right hand master grip coaxially under vertical crimson crossguard!
        "two_handed_grip_offset_cm": -11.5,            # left hand coaxial support grip cleanly behind right hand on pommel!
        "left_elbow_pole_bl": (0.76, 0.25, -0.60),     # left armored elbow tucked cleanly below/behind pommel
        "curl_left_guard": True,
        "left_fist_scale": 1.0,
    },
    "VictoryLoop": {
        "source": "human_000015",  # stationary cheering/triumph window (zero XY walk-in drift)
        "trim_frames": (279, 312), # 34-frame (1.10s) low-seam wide triumph bounce
        "loop": True,
        "zero_xy_drift": True,
        "xy_scale": 0.25,
        "z_offset_cm": 3.0,        # keep grounded bounce boots clear of floor >= 0 cm
        "yaw_deg": 0.0,
        "left_arm_override": {
            "blend": 0.80,
            "upperarm_l": (22.0, -22.0, 12.0),
            "lowerarm_l": (56.0, 0.0, 16.0),
            "hand_l": (0.0, 0.0, 0.0),
        },
        "right_arm_override": {
            "blend": 0.90,
            "upperarm_r": (136.0, -18.0, -8.0),
            "lowerarm_r": (20.0, 0.0, -8.0),
            "hand_r": (0.0, 0.0, 0.0),
        },
        "curl_left_guard": True,
        "weapon_r_ue": (-124.0, 14.0, 0.0),
    },
    "SlashKick": {
        "source": "human_000059",  # Rodin standing melee high kick
        "trim_frames": (1, 44),
        "resample_count": 30,      # crisp 0.97s combat Addition tempo with peak right at u=0.44
        "loop": False,
        "zero_xy_drift": True,
        "xy_anchor": "start",
        "xy_scale": 0.30,          # compact kick balance shift with 0 cm net XY drift
        "pin_end_xy": True,
        "yaw_deg": 0.0,
        "left_arm_override": {
            "blend": 0.82,
            "upperarm_l": (44.0, -26.0, 18.0),
            "lowerarm_l": (64.0, 0.0, 16.0),
            "hand_l": (0.0, 0.0, 0.0),
        },
        "right_arm_override": {
            "blend": 0.88,
            "upperarm_r": (-34.0, 34.0, 18.0),
            "lowerarm_r": (24.0, 0.0, -10.0),
            "hand_r": (0.0, 0.0, 0.0),
        },
        "curl_left_guard": True,
        "weapon_r_ue": (44.0, 22.0, -8.0),
    },
    "RunForward": {
        "source": "human_000029",  # clean athletic JRPG hero jog cycle (0.83s, shZ_mean=+0.3cm!)
        "trim_frames": (50, 75),
        "loop": True,
        "zero_xy_drift": True,
        "yaw_deg": 0.0,
        "spine_pitch_deg": -4.5,
        "head_pitch_deg": 4.0,
        "right_arm_override": {
            "blend": 0.72,
            "upperarm_r": (-10.0, 20.0, -8.0),
            "lowerarm_r": (26.0, 0.0, -6.0),
            "hand_r": (0.0, 0.0, 0.0),
        },
        "weapon_r_ue": (-106.0, 26.0, -10.0),
    },
    "ReturnHome": {
        "source": "human_000044",  # crisp 0.63s backward run (raw faces -Y -> rotate 180 deg)
        "trim_frames": None,
        "loop": True,
        "zero_xy_drift": True,
        "yaw_deg": 180.0,
        "right_arm_override": {
            "blend": 0.84,
            "upperarm_r": (-6.0, 12.0, -8.0),
            "lowerarm_r": (24.0, 0.0, -6.0),
            "hand_r": (0.0, 0.0, 0.0),
        },
        "weapon_r_ue": (-136.0, 14.0, 0.0),
    },
    "HitLight": {
        "source": "human_000026",  # natural backward head-hit recoil
        "trim_frames": (1, 24),    # punchy ~0.77s recoil & recovery
        "loop": False,
        "yaw_deg": 0.0,
        "right_arm_override": {
            "blend": 0.50,
            "upperarm_r": (18.0, 18.0, -6.0),
            "lowerarm_r": (34.0, 0.0, -6.0),
            "hand_r": (0.0, 0.0, 0.0),
        },
        "weapon_r_ue": (-124.0, 10.0, 0.0),
    },
    "HitHeavy": {
        "source": "human_000026",  # full stagger backward recoil
        "trim_frames": (1, 34),    # heavier 1.10s stagger
        "loop": False,
        "yaw_deg": 0.0,
        "right_arm_override": {
            "blend": 0.40,
            "upperarm_r": (26.0, 22.0, -8.0),
            "lowerarm_r": (38.0, 0.0, -6.0),
            "hand_r": (0.0, 0.0, 0.0),
        },
        "weapon_r_ue": (-118.0, 12.0, 0.0),
    },
    "DefeatCollapse": {
        "source": "human_000068",  # dramatic two-handed sword death falling backward
        "trim_frames": (1, 73),
        "loop": False,
        "yaw_deg": 0.0,
        "right_arm_override": None,
        "weapon_r_ue": (-90.0, 0.0, 0.0),
    },
}

# Field exploration clips (unarmed natural arm poise, sword sheathed diagonally on `weapon_back`!)
# Authentic calm grounded FieldIdle (human_000090: arms naturally down at sides, ZERO body swaying/bouncing!)
# and pure symmetric native Rodin UE5 locomotion (ZERO leg/foot/hip contrapposto hacks!).
RODIN_FIELD_CLIPS: dict[str, dict] = {
    "FieldIdle": {
        "source": "human_000090",  # calm grounded hero stand (39.8 cm stance, arms naturally relaxed at +-24 cm!)
        "trim_frames": (1, 90),    # ~3.0s calm breathing loop
        "loop": True,
        "zero_xy_drift": True,
        "xy_scale": 0.0,           # rock-steady planted feet — ZERO whole-body swaying!
        "z_amp_scale": 1.0,        # calm ~0.2..0.4 cm natural stillness (no bouncing!)
        "breath_chest_deg": 1.6,   # subtle lifelike chest breathing expansion
        "yaw_deg": 0.0,
        "spine_pitch_deg": 3.5,    # proud alert 23yo swordsman chest-out poise (never slouched!)
        "head_pitch_deg": -2.5,    # confident lifted gaze
        "left_arm_override": None,   # preserve Rodin's 100% natural relaxed arms down at Dart's sides!
        "right_arm_override": None,
        "curl_right_fist": False,
        "curl_natural_hands": True,
        "weapon_r_ue": (-132.0, 26.0, 0.0),
    },
    "FieldWalk": {
        "source": "human_000089",  # pure natural masculine walking cycle (32f, 1.03s, zero leg hacks!)
        "trim_frames": None,
        "loop": True,
        "zero_xy_drift": True,
        "yaw_deg": 0.0,
        "spine_pitch_deg": 5.0,    # spirited 23yo swordsman upright carriage (chest out, never slumped!)
        "head_pitch_deg": -4.0,    # confident alert eyes straight ahead
        "right_arm_override": None,
        "curl_right_fist": False,
        "curl_natural_hands": True,
        "weapon_r_ue": (-132.0, 26.0, 0.0),
    },
    "FieldRun": {
        "source": "human_000029",  # pure natural athletic JRPG run cycle (frames 50..75, 0.83s, zero leg hacks!)
        "trim_frames": (50, 75),
        "loop": True,
        "zero_xy_drift": True,
        "yaw_deg": 0.0,
        "spine_pitch_deg": -3.2,   # crisp agile 23yo swordsman sprint drive!
        "head_pitch_deg": 4.8,     # alert eyes locked proudly ahead along trail
        "right_arm_override": None,
        "curl_right_fist": False,
        "curl_natural_hands": True,
        "weapon_r_ue": (-132.0, 26.0, 0.0),
    },
}


def log(msg: str) -> None:
    print(f"[prepare_dart_ue5] {msg}", flush=True)


def slot_mat_name(slot: str) -> str:
    return sbs.DART_MATERIAL_SLOTS[SLOT_ORDER.index(slot)]


def activate(obj: bpy.types.Object, others: list[bpy.types.Object] | None = None) -> None:
    if bpy.context.object is not None and bpy.context.object.mode != "OBJECT":
        bpy.ops.object.mode_set(mode="OBJECT")
    bpy.ops.object.select_all(action="DESELECT")
    for o in others or []:
        o.select_set(True)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj


def set_action(arm: bpy.types.Object, act: bpy.types.Action | None) -> None:
    for pb in arm.pose.bones:
        pb.location = (0.0, 0.0, 0.0)
        pb.rotation_quaternion = (1.0, 0.0, 0.0, 0.0)
        pb.rotation_euler = (0.0, 0.0, 0.0)
        pb.scale = (1.0, 1.0, 1.0)
    if act is None:
        arm.animation_data.action = None
        return
    arm.animation_data.action = act
    if hasattr(act, "slots") and len(act.slots) > 0:
        arm.animation_data.action_slot = act.slots[0]


def _pixels(img: bpy.types.Image) -> np.ndarray:
    buf = np.empty(img.size[0] * img.size[1] * 4, dtype=np.float32)
    img.pixels.foreach_get(buf)
    return buf.reshape(img.size[1], img.size[0], 4)


def _save_png(arr: np.ndarray, path: str, non_color: bool = True) -> None:
    os.makedirs(os.path.dirname(path), exist_ok=True)
    h, w = arr.shape[:2]
    img = bpy.data.images.new(os.path.basename(path), w, h, alpha=False, float_buffer=False)
    if non_color:
        img.colorspace_settings.name = "Non-Color"
    rgba = np.ones((h, w, 4), dtype=np.float32)
    if arr.ndim == 2:
        rgba[..., 0] = rgba[..., 1] = rgba[..., 2] = arr
    else:
        rgba[..., :3] = arr[..., :3]
    img.pixels.foreach_set(np.clip(rgba, 0.0, 1.0).ravel())
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()
    bpy.data.images.remove(img)


def _resize_bilinear(img_arr: np.ndarray, out_h: int, out_w: int) -> np.ndarray:
    in_h, in_w = img_arr.shape[:2]
    ys = np.linspace(0, in_h - 1, out_h)
    xs = np.linspace(0, in_w - 1, out_w)
    y0 = np.floor(ys).astype(np.int32)
    x0 = np.floor(xs).astype(np.int32)
    y1 = np.minimum(y0 + 1, in_h - 1)
    x1 = np.minimum(x0 + 1, in_w - 1)
    wy = (ys - y0)[:, None, None]
    wx = (xs - x0)[None, :, None]
    if img_arr.ndim == 2:
        img_arr = img_arr[..., None]
        squeeze = True
    else:
        squeeze = False
    top = img_arr[y0][:, x0] * (1.0 - wx) + img_arr[y0][:, x1] * wx
    bot = img_arr[y1][:, x0] * (1.0 - wx) + img_arr[y1][:, x1] * wx
    out = top * (1.0 - wy) + bot * wy
    return out[..., 0] if squeeze else out


def resolve_rodin_tex_dir(rodin_tex_dir: str) -> str:
    """Resolves either a direct texture folder or a Rodin export parent containing textured_export/."""
    if os.path.isfile(os.path.join(rodin_tex_dir, "texture_diffuse.png")):
        return rodin_tex_dir
    sub = os.path.join(rodin_tex_dir, "textured_export")
    if os.path.isfile(os.path.join(sub, "texture_diffuse.png")):
        return sub
    return rodin_tex_dir


def normalize_imported_actions(actions: list[bpy.types.Action], scale_f: float) -> None:
    """Strips non-pose fcurves and scales pose.bones location fcurves from Rodin cm into meters."""
    for act in actions:
        for fc in list(act.fcurves):
            if not fc.data_path.startswith("pose.bones"):
                act.fcurves.remove(fc)
            elif abs(scale_f - 1.0) > 1e-4 and fc.data_path.endswith("location"):
                for kp in fc.keyframe_points:
                    kp.co[1] *= scale_f
                    kp.handle_left[1] *= scale_f
                    kp.handle_right[1] *= scale_f


def load_extra_rodin_actions(extra_fbx_paths: list[str]) -> None:
    """Imports additional Rodin UE5 FBX clips temporarily, normalizes their Actions, and cleans up temp objects."""
    for extra_path in extra_fbx_paths:
        before_objs = set(bpy.data.objects)
        before_acts = set(bpy.data.actions)
        before_meshes = set(bpy.data.meshes)
        before_arms = set(bpy.data.armatures)
        before_mats = set(bpy.data.materials)
        before_cams = set(bpy.data.cameras)
        before_lights = set(bpy.data.lights)

        bpy.ops.import_scene.fbx(filepath=extra_path, automatic_bone_orientation=False)

        new_objs = [o for o in bpy.data.objects if o not in before_objs]
        new_arms = [o for o in new_objs if o.type == "ARMATURE"]
        scale_f = float(new_arms[0].scale.x) if new_arms else 0.01
        new_acts = [a for a in bpy.data.actions if a not in before_acts]
        normalize_imported_actions(new_acts, scale_f)

        for o in new_objs:
            bpy.data.objects.remove(o, do_unlink=True)
        for coll, before_set in (
            (bpy.data.meshes, before_meshes),
            (bpy.data.armatures, before_arms),
            (bpy.data.materials, before_mats),
            (bpy.data.cameras, before_cams),
            (bpy.data.lights, before_lights),
        ):
            for db in [item for item in coll if item not in before_set]:
                if db.users == 0:
                    coll.remove(db)

        short_names = sorted(a.name.split("|")[-1] for a in new_acts)
        log(f"loaded {len(new_acts)} extra Rodin UE5 actions (scale={scale_f:.4f}) from {os.path.basename(extra_path)}: {short_names}")


def load_rodin_retarget_actions(arm: bpy.types.Object, retarget_fbx_paths: list[str]) -> dict[str, bpy.types.Action]:
    """Transfers Rodin 52-bone Hips retarget FBX clips onto the matching 89-bone UE5 Manny rig via exact world deltas."""
    transferred: dict[str, bpy.types.Action] = {}
    scene = bpy.context.scene
    pel_rest = arm.data.bones["pelvis"].matrix_local.to_3x3().normalized()

    for fbx_path in retarget_fbx_paths:
        clip_key = os.path.splitext(os.path.basename(fbx_path))[0]
        before_objs = set(bpy.data.objects)
        before_acts = set(bpy.data.actions)
        before_arms = set(bpy.data.armatures)

        bpy.ops.import_scene.fbx(filepath=fbx_path, automatic_bone_orientation=False)
        new_objs = [o for o in bpy.data.objects if o not in before_objs]
        new_arms = [o for o in new_objs if o.type == "ARMATURE"]
        new_acts = [a for a in bpy.data.actions if a not in before_acts]
        if not new_arms or not new_acts:
            log(f"WARN: no armature/action in retarget FBX {fbx_path}")
            continue

        src_arm = new_arms[0]
        src_act = new_acts[0]
        # Prefer animation name inside action if it looks like human_XXXXXX
        for part in src_act.name.split("|"):
            if part.startswith("human_"):
                clip_key = part.split(".")[0]
                break

        set_action(src_arm, src_act)
        sf0, sf1 = int(round(src_act.frame_range[0])), int(round(src_act.frame_range[1]))
        src_mw = src_arm.matrix_world.copy()
        src_mw3 = src_mw.to_3x3().normalized()
        hips_rest_w = src_mw @ src_arm.data.bones["Hips"].head_local
        src_rest_w3 = {
            b.name: (src_mw3 @ b.matrix_local.to_3x3().normalized()).normalized()
            for b in src_arm.data.bones
        }

        out_act = bpy.data.actions.new(name=f"Retarget_{clip_key}")
        out_act.use_fake_user = True
        set_action(arm, out_act)
        prev_rots: dict[str, Quaternion] = {}

        for f in range(sf0, sf1 + 1):
            scene.frame_set(f)
            bpy.context.view_layer.update()

            # Reset UE5 rig pose to bind before writing exact world deltas
            for pb in arm.pose.bones:
                pb.location = (0.0, 0.0, 0.0)
                pb.rotation_quaternion = (1.0, 0.0, 0.0, 0.0)
                pb.scale = (1.0, 1.0, 1.0)

            # Pelvis world translation delta (meters)
            hips_cur_w = src_mw @ src_arm.pose.bones["Hips"].head
            pel_delta_w = hips_cur_w - hips_rest_w
            arm.pose.bones["pelvis"].location = pel_rest.transposed() @ pel_delta_w

            # Transfer every mapped bone in strict parent-before-child order
            for src_bn, ue_bns in RODIN_TO_UE5_BONE_MAP:
                src_pb = src_arm.pose.bones.get(src_bn)
                if src_pb is None:
                    continue
                cur_w3 = (src_mw3 @ src_pb.matrix.to_3x3().normalized()).normalized()
                w_delta = (cur_w3 @ src_rest_w3[src_bn].transposed()).normalized()
                if len(ue_bns) == 1:
                    if ue_bns[0] in arm.pose.bones:
                        set_bone_world_delta(arm, ue_bns[0], w_delta, blend=1.0)
                        bpy.context.view_layer.update()
                else:
                    # Smoothly split Rodin single spine bone across paired UE5 spine bones
                    parent_bn = arm.data.bones[ue_bns[0]].parent.name
                    p_rest = arm.data.bones[parent_bn].matrix_local.to_3x3().normalized()
                    p_delta = (arm.pose.bones[parent_bn].matrix.to_3x3().normalized() @ p_rest.transposed()).normalized()
                    q_start = p_delta.to_quaternion().normalized()
                    q_end = w_delta.to_quaternion().normalized()
                    if q_start.dot(q_end) < 0.0:
                        q_end = -q_end
                    for idx_u, ue_bn in enumerate(ue_bns):
                        if ue_bn in arm.pose.bones:
                            frac = float(idx_u + 1) / float(len(ue_bns))
                            q_step = q_start.slerp(q_end, frac).normalized()
                            set_bone_world_delta(arm, ue_bn, q_step.to_matrix(), blend=1.0)
                            bpy.context.view_layer.update()

            for pb in arm.pose.bones:
                q = pb.rotation_quaternion.normalized()
                if pb.name in prev_rots and q.dot(prev_rots[pb.name]) < 0.0:
                    q = -q
                pb.rotation_quaternion = q
                prev_rots[pb.name] = q.copy()
            keyframe_all_pose_bones(arm, f)

        set_action(arm, None)
        transferred[clip_key] = out_act

        # Clean up temporary retarget armature/action
        for o in new_objs:
            bpy.data.objects.remove(o, do_unlink=True)
        for a in new_acts:
            if a.users == 0:
                bpy.data.actions.remove(a)
        for db in [item for item in bpy.data.armatures if item not in before_arms]:
            if db.users == 0:
                bpy.data.armatures.remove(db)

        log(f"transferred Rodin 52-bone retarget {clip_key} -> UE5 Manny ({sf1 - sf0 + 1} frames)")
    return transferred


# ----------------------------------------------------------------------------- Step 1: Normalize UE5 Armature Scale (0.01 -> 1.0) & Add weapon_r

def normalize_armature_scale_and_add_weapon_bone(
    arm: bpy.types.Object,
    mesh: bpy.types.Object,
    high: bpy.types.Object,
) -> Vector:
    """Converts Rodin's 0.01-scaled cm UE5 armature into clean unit-scale meters and adds weapon_r under hand_r."""
    scale_f = float(arm.scale.x)  # 0.01
    if abs(scale_f - 1.0) > 1e-4:
        # Capture TRUE world transform (in meters!) BEFORE changing arm.scale to 1.0!
        bpy.context.view_layer.update()
        mw_mesh = mesh.matrix_world.copy()

        # 1. Scale bone head/tail coordinates in edit mode by 0.01
        activate(arm)
        bpy.ops.object.mode_set(mode="EDIT")
        for eb in arm.data.edit_bones:
            eb.head = eb.head * scale_f
            eb.tail = eb.tail * scale_f
        bpy.ops.object.mode_set(mode="OBJECT")
        arm.scale = (1.0, 1.0, 1.0)

        # 2. Scale both low & high mesh vertices directly by scale_f into clean meters (0..1.90 m)!
        for obj in (mesh, high):
            obj.matrix_parent_inverse = Matrix.Identity(4)
            obj.location = (0.0, 0.0, 0.0)
            obj.rotation_euler = (0.0, 0.0, 0.0)
            obj.scale = (1.0, 1.0, 1.0)
            co = np.empty(len(obj.data.vertices) * 3, dtype=np.float32)
            obj.data.vertices.foreach_get("co", co)
            co *= scale_f
            obj.data.vertices.foreach_set("co", co)
            obj.data.update()
        mesh.parent = arm
        high.parent = None

        # 3. Strip object-level scale/location/rotation fcurves (which would snap arm.scale back to 0.01!)
        #    and scale every pose bone location fcurve in every imported Action by 0.01.
        normalize_imported_actions(list(bpy.data.actions), scale_f)
        arm.scale = (1.0, 1.0, 1.0)
        bpy.context.view_layer.update()
        co = np.array([v.co[:] for v in mesh.data.vertices], dtype=np.float64)
        log(f"normalized UE5 scale {scale_f:.4f} -> 1.0 | mesh bounds (m): {co.min(0).round(3)} .. {co.max(0).round(3)}")

    # Compute exact palm grip center inside Dart's right hand (between thumb_02_r and middle_01_r/ring_01_r)
    hr = arm.data.bones["hand_r"].head_local
    m1 = arm.data.bones["middle_01_r"].head_local
    r1 = arm.data.bones["ring_01_r"].head_local
    th = arm.data.bones["thumb_02_r"].head_local
    palm = (0.35 * m1 + 0.25 * r1 + 0.25 * th + 0.15 * hr)
    # Nudge slightly inward toward palm crease so handle sits snugly inside curled fingers
    palm = Vector((palm.x + 0.008, palm.y - 0.006, palm.z - 0.004))

    # Add `weapon_r` bone directly under `hand_r` with clean Blender world-Z-up rest axes!
    # Head = palm, Tail = palm + (0, 0, +0.12) -> bone local +Y = Blender +Z (= glTF +Y = UE +Z blade-up!),
    # bone local +X = Blender +X (left), bone local +Z = Blender -Y (forward)!
    activate(arm)
    bpy.ops.object.mode_set(mode="EDIT")
    eb_w = arm.data.edit_bones.get("weapon_r") or arm.data.edit_bones.new("weapon_r")
    eb_w.head = palm
    eb_w.tail = palm + Vector((0.0, 0.0, 0.12))
    eb_w.roll = 0.0
    eb_w.use_deform = False
    eb_w.parent = arm.data.edit_bones["hand_r"]
    eb_w.use_connect = False

    # Add `weapon_back` bone under `spine_03` for classic JRPG diagonal back-sheath in Field exploration!
    # Measured backplate armor max_Y=0.119 m, lower waist/belt p95_Y=0.098 m -> seat FLUSH at Y=0.132 m
    # tapering gently inward (-0.025 Y) along the spine so ZERO floating gap appears from any side/back angle!
    back_head = Vector((-0.142, 0.132, 1.545))
    back_blade_dir = Vector((0.365, -0.025, -0.931)).normalized()
    eb_b = arm.data.edit_bones.get("weapon_back") or arm.data.edit_bones.new("weapon_back")
    eb_b.head = back_head
    eb_b.tail = back_head + back_blade_dir * 0.12
    eb_b.align_roll(Vector((0.0, 1.0, 0.0)))
    eb_b.use_deform = False
    eb_b.parent = arm.data.edit_bones["spine_03"]
    eb_b.use_connect = False
    bpy.ops.object.mode_set(mode="OBJECT")
    bpy.context.view_layer.update()

    # Verify weapon_r & weapon_back bone world matrices
    b_w = arm.data.bones["weapon_r"]
    m_w = b_w.matrix_local.to_3x3().normalized()
    b_b = arm.data.bones["weapon_back"]
    m_b = b_b.matrix_local.to_3x3().normalized()
    log(
        f"added weapon_r under hand_r at {tuple(round(v, 4) for v in palm)} | "
        f"axes X={tuple(round(v,2) for v in m_w.col[0])} Y={tuple(round(v,2) for v in m_w.col[1])} Z={tuple(round(v,2) for v in m_w.col[2])}"
    )
    log(
        f"added weapon_back under spine_03 at {tuple(round(v, 4) for v in back_head)} | "
        f"axes X={tuple(round(v,2) for v in m_b.col[0])} Y={tuple(round(v,2) for v in m_b.col[1])} Z={tuple(round(v,2) for v in m_b.col[2])}"
    )
    return palm


# ----------------------------------------------------------------------------- Step 2: Face-Preserving Decimation + 6 Semantic Slots + Split-Atlas UVs

def refine_face_proportions_to_portrait(low: bpy.types.Object, high: bpy.types.Object) -> None:
    """Applies a subtle, ultra-smooth symmetric 3D sculpt match (jaw V-taper + nose-wing refinement) to match portrait."""
    for obj in (low, high):
        me = obj.data
        for v in me.vertices:
            x, y, z = float(v.co.x), float(v.co.y), float(v.co.z)
            # Only operate on front face region (y_bl < -0.025 = front of head in Blender meters)
            if y >= -0.025 or z < 1.595 or z > 1.690 or abs(x) > 0.085:
                continue
            dx_scale = 1.0
            # 1. Sleek V-tapered lower jaw corners (z = 1.605..1.660 m, |x| = 0.022..0.072 m): max -5.5% (~3.2 mm)
            wz_jaw = math.exp(-0.5 * ((z - 1.630) / 0.018) ** 2)
            wy_jaw = max(0.0, min(1.0, (-0.028 - y) / 0.045))
            wx_jaw = max(0.0, min(1.0, (abs(x) - 0.016) / 0.022)) * max(0.0, min(1.0, (0.078 - abs(x)) / 0.018))
            dx_scale -= 0.055 * wz_jaw * wy_jaw * wx_jaw
            # 2. Delicate sculpted nose alae refinement (z = 1.646..1.668 m, y < -0.105 m, |x| < 0.028 m): max -7% (~1.4 mm)
            wz_nose = math.exp(-0.5 * ((z - 1.656) / 0.008) ** 2)
            wy_nose = max(0.0, min(1.0, (-0.102 - y) / 0.022))
            wx_nose = math.exp(-0.5 * (abs(x) / 0.018) ** 2)
            dx_scale -= 0.070 * wz_nose * wy_nose * wx_nose
            if abs(dx_scale - 1.0) > 1e-4:
                v.co.x = x * dx_scale
        me.update()
    log("applied smooth symmetric 3D jaw/nose sculpt match to portrait proportions")


def decimate_preserving_face(mesh_obj: bpy.types.Object, target_tris: int = 60000) -> None:
    """Clears FBX custom split normals and decimates 1M-tri Rodin mesh smoothly to ~60k tris preserving Rodin skin weights."""
    t0 = time.time()
    me = mesh_obj.data
    cur = len(me.polygons)

    # Clear FBX custom split normals BEFORE decimation (prevents crumpled hard-faceted cheek/collar/pauldron normals!)
    activate(mesh_obj)
    if me.has_custom_normals:
        bpy.ops.mesh.customdata_custom_splitnormals_clear()
    me.polygons.foreach_set("use_smooth", np.ones(len(me.polygons), dtype=bool))

    if cur > target_tris:
        mod = mesh_obj.modifiers.new("Decimate", "DECIMATE")
        mod.decimate_type = "COLLAPSE"
        mod.ratio = float(target_tris) / float(cur)
        mod.use_collapse_triangulate = True
        bpy.ops.object.modifier_move_to_index(modifier=mod.name, index=0)
        bpy.ops.object.modifier_apply(modifier=mod.name)

    # Clean degenerate/loose geometry while preserving all vertex groups
    bm = bmesh.new()
    bm.from_mesh(mesh_obj.data)
    loose = [v for v in bm.verts if not v.link_faces]
    if loose:
        bmesh.ops.delete(bm, geom=loose, context="VERTS")
    bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=1e-6)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(mesh_obj.data)
    bm.free()

    activate(mesh_obj)
    if mesh_obj.data.has_custom_normals:
        bpy.ops.mesh.customdata_custom_splitnormals_clear()
    mesh_obj.data.polygons.foreach_set("use_smooth", np.ones(len(mesh_obj.data.polygons), dtype=bool))

    # Limit to 4 bone influences per vertex & normalize (UE5 GPU skinning requirement)
    bpy.ops.object.vertex_group_limit_total(group_select_mode="ALL", limit=4)
    bpy.ops.object.vertex_group_normalize_all(group_select_mode="ALL", lock_active=False)

    co2 = np.array([v.co[:] for v in mesh_obj.data.vertices], dtype=np.float64)
    face_tris = sum(
        1 for p in mesh_obj.data.polygons
        if (1.58 <= co2[list(p.vertices), 2].mean() <= 1.745
            and co2[list(p.vertices), 1].mean() < -0.02
            and abs(co2[list(p.vertices), 0].mean() - FACE_CAM_X) < 0.085)
    )
    log(
        f"decimated {cur} -> {len(mesh_obj.data.polygons)} tris ({len(mesh_obj.data.vertices)} verts, "
        f"face={face_tris} tris, custom_normals={mesh_obj.data.has_custom_normals}) in {time.time()-t0:.1f}s"
    )


def assign_six_slots_and_remap_face_uvs(
    mesh_obj: bpy.types.Object,
    rodin_bc_path: str,
) -> np.ndarray:
    """Assigns the 6 DART_MATERIAL_SLOTS and remaps front-face skin UVs into the dedicated 942px face tile.

    Returns a boolean mask over polygons indicating which polygons were mapped to the Face Tile.
    """
    bc_tmp = bpy.data.images.load(rodin_bc_path, check_existing=False)
    bc_tmp.colorspace_settings.name = "Non-Color"
    bc_tmp.reload()
    bc = _pixels(bc_tmp)[..., :3].copy()
    bh, bw = bc.shape[:2]
    bpy.data.images.remove(bc_tmp)

    me = mesh_obj.data
    me.materials.clear()
    for slot in SLOT_ORDER:
        mat = bpy.data.materials.new(slot_mat_name(slot))
        mat.use_nodes = True
        me.materials.append(mat)

    uv_layer = me.uv_layers.active.data
    verts_bl = np.array([v.co[:] for v in me.vertices], dtype=np.float64)
    # Convert Blender meters (+X L, -Y Fwd, +Z Up) -> UE cm (+X L, +Y Fwd, +Z Up)
    verts_ue = verts_bl * np.array([100.0, -100.0, 100.0])

    counts = [0] * 6
    face_poly_mask = np.zeros(len(me.polygons), dtype=bool)
    for pi, poly in enumerate(me.polygons):
        c = verts_ue[list(poly.vertices)].mean(axis=0)
        x, y, z = float(c[0]), float(c[1]), float(c[2])
        uvs = np.array([uv_layer[li].uv[:] for li in poly.loop_indices])
        um = int(np.clip(uvs[:, 0].mean(), 0.0, 0.9999) * (bw - 1))
        vm = int(np.clip(uvs[:, 1].mean(), 0.0, 0.9999) * (bh - 1))
        r, g, b = float(bc[vm, um, 0]), float(bc[vm, um, 1]), float(bc[vm, um, 2])
        is_red = (r > 0.14) and (r > g * 1.45) and (r > b * 1.45)
        is_true_red = (r > 0.18) and (r > g * 1.85) and (r > b * 1.85)
        is_dark_collar = (r + g + b) < 0.42 and (r - b) < 0.08
        is_warm_skin = (r > b * 1.15) and ((r + g + b) >= 0.42)
        is_bright_warm = (r > 0.30) and (g > 0.18) and (r > b * 1.35)
        is_brown = (r > 0.12) and (r > b * 1.25) and (g > b * 1.05) and not is_red

        if z > 154.0:
            if (z >= 170.5 and (is_red or r > g * 1.35)) or (y < -9.2 and z < 176.0 and abs(x) < 16.5 and (is_true_red or r > g * 1.35)):
                slot_idx = 2  # HeadbandRed (forehead band >= 170.5 cm or trailing back tails)
            elif z <= 162.5 and abs(x) > 10.2 and y > -9.2 and (is_red or r > b * 1.15) and not (z > 160.2 and g > 0.35 and r > 0.45):
                slot_idx = 0  # Upper 3-tiered CrimsonArmor shoulder pauldron flanges (never leak into Skin/Headband!)
            elif z <= 162.5 and y >= -8.0 and (is_true_red or (is_red and abs(x) > 6.5) or (z <= 156.5 and r > g * 1.30 and r > b * 1.30)):
                slot_idx = 0  # CrimsonArmor (upper chestplate rim / pauldron flanges)
            elif (
                z > 175.0
                or (y < -1.5 and z > 161.0)
                or (abs(x) > 7.8 and z > 160.0)
                or (z > 167.0 and y > 13.8 and abs(x) > 3.2)
            ):
                slot_idx = 1  # HairBlonde (crown, back/sides, and protruding front bangs — never eye sockets!)
            elif z <= 161.8 and ((r + g + b) < 0.78 and r < b * 1.28) and not (z > 159.4 and abs(x) < 4.5 and y > 5.5 and (r + g + b) > 0.55):
                slot_idx = 4  # High charcoal turtleneck collar (strictly DarkCloth — zero skin bleed onto knit!)
            elif z <= 157.8 and abs(x) >= 6.0 and y > 2.0:
                slot_idx = 5 if is_brown else (0 if (r > g * 1.25 and r > b * 1.25) else 4)  # Chest straps / collar edge
            else:
                slot_idx = 3  # Skin (face/eyes/upper neck above turtleneck rim/ears)
        elif y < -10.0 and z > 125.0 and abs(x) < 16.5 and (is_true_red or r > g * 1.3):
            slot_idx = 2  # Trailing HeadbandRed tails
        elif x < -15.5 and 80.0 <= z <= 164.0:
            if (is_red or (r > b * 1.15 and z > 144.0)) and z > 125.0:
                slot_idx = 0  # Matching right 3-tiered CrimsonArmor shoulder pauldron!
            elif z > 106.0:
                slot_idx = 3 if (is_warm_skin or not is_dark_collar) else 4  # Bare right bicep/elbow Skin
            elif z > 84.0:
                slot_idx = 5 if (is_brown or is_bright_warm or (r > b * 1.12)) else 4  # Right brown leather forearm wrap / glove
            else:
                slot_idx = 3 if is_warm_skin else 4
        elif x > 15.5 and 80.0 <= z <= 164.0:
            if is_red or z > 134.0:
                slot_idx = 0  # Left pauldron/vambrace CrimsonArmor
            elif z > 90.0 and (r + g + b) < 0.48:
                slot_idx = 4
            elif z > 84.0:
                slot_idx = 5 if is_brown else 4
            else:
                slot_idx = 3 if is_warm_skin else 4
        elif 106.0 <= z <= 154.0:
            if z >= 146.0 and abs(x) > 10.2 and (is_red or r > b * 1.15):
                slot_idx = 0  # Shoulder pauldron crimson plates
            elif is_red or (z >= 145.0 and r > g * 1.30 and r > b * 1.30):
                slot_idx = 0  # Chestplate crimson armor & upper clasps
            elif z >= 138.0 and 5.5 <= abs(x) <= 12.5 and y > 3.0 and is_brown:
                slot_idx = 5  # Weathered brown leather chest straps
            else:
                slot_idx = 4  # High charcoal turtleneck & undershirt
        elif 85.0 <= z < 106.0:
            slot_idx = 5 if (is_brown or is_bright_warm) else 4
        elif 38.0 <= z < 60.0 and y > 0.0 and is_red:
            slot_idx = 0
        elif z < 40.0:
            slot_idx = 5
        else:
            slot_idx = 5 if (40.0 <= z <= 58.0 and is_brown) else 4

        poly.material_index = slot_idx

    # Build edge adjacency once for both neck/collar smoothing and face hole-fill
    edge_to_polys: dict[tuple[int, int], list[int]] = {}
    for pi, poly in enumerate(me.polygons):
        vs = list(poly.vertices)
        for k in range(len(vs)):
            a, b = vs[k], vs[(k + 1) % len(vs)]
            key = (a, b) if a < b else (b, a)
            edge_to_polys.setdefault(key, []).append(pi)

    # 3 passes of majority-neighbor topological smoothing across Slot_3_Skin <-> Slot_4_DarkCloth (150..164 cm),
    # Slot_2_HeadbandRed <-> Slot_3_Skin (>= 170.0 cm), and Slot_0_CrimsonArmor <-> (HeadbandRed/Skin) on upper pauldrons!
    for _pass in range(3):
        cur_mats = [p.material_index for p in me.polygons]
        for pi, poly in enumerate(me.polygons):
            cur_m = cur_mats[pi]
            if cur_m not in (0, 2, 3, 4):
                continue
            c_ue = verts_ue[list(poly.vertices)].mean(axis=0)
            cx, cz = float(c_ue[0]), float(c_ue[2])
            vs = list(poly.vertices)
            nbrs: set[int] = set()
            for k in range(len(vs)):
                a, b = vs[k], vs[(k + 1) % len(vs)]
                key = (a, b) if a < b else (b, a)
                for np_i in edge_to_polys.get(key, ()):
                    if np_i != pi:
                        nbrs.add(np_i)
            if cur_m in (2, 3) and 148.0 <= cz <= 163.5 and abs(cx) > 9.5:
                n_arm = sum(1 for npi in nbrs if cur_mats[npi] == 0)
                if n_arm >= 2:
                    poly.material_index = 0
                    continue
            if cur_m in (3, 4) and 150.0 <= cz <= 164.0 and abs(cx) <= 10.5:
                n_skin = sum(1 for npi in nbrs if cur_mats[npi] == 3)
                n_dark = sum(1 for npi in nbrs if cur_mats[npi] == 4)
                if cur_m == 3 and n_dark >= 2 and n_dark > n_skin:
                    poly.material_index = 4
                elif cur_m == 4 and n_skin >= 2 and n_skin > n_dark:
                    poly.material_index = 3
            elif cur_m in (2, 3) and cz >= 170.0:
                n_band = sum(1 for npi in nbrs if cur_mats[npi] == 2)
                n_skin = sum(1 for npi in nbrs if cur_mats[npi] == 3)
                if cur_m == 3 and n_band >= 2 and n_band > n_skin:
                    poly.material_index = 2
                elif cur_m == 2 and n_skin >= 2 and n_skin > n_band:
                    poly.material_index = 3

    for p in me.polygons:
        counts[p.material_index] += 1

    # Identify front-facing face skin polygons (full chin tip down to 1.592m + jaw/cheeks/brows; exclude recessed neck!)
    for pi, poly in enumerate(me.polygons):
        c_bl = verts_bl[list(poly.vertices)].mean(axis=0)
        if (
            poly.material_index == 3
            and 1.592 <= c_bl[2] <= 1.745
            and c_bl[1] < -0.028
            and not (c_bl[2] < 1.615 and c_bl[1] > -0.078)
            and abs(c_bl[0] - FACE_CAM_X) < 0.068
            and poly.normal.y < 0.08
        ):
            face_poly_mask[pi] = True

    # Topological hole-fill on face_poly_mask: include any tiny overhang/crease triangle
    # (e.g. under brow ridge, nostrils, or chin tip) surrounded by >= 2 face polygons so zero gaps occur!
    for _pass in range(2):
        to_add = []
        for pi, poly in enumerate(me.polygons):
            if face_poly_mask[pi] or poly.material_index != 3:
                continue
            c_bl = verts_bl[list(poly.vertices)].mean(axis=0)
            if c_bl[2] < 1.592 or (c_bl[2] < 1.615 and c_bl[1] > -0.078):
                continue
            vs = list(poly.vertices)
            nbr_in = 0
            for k in range(len(vs)):
                a, b = vs[k], vs[(k + 1) % len(vs)]
                key = (a, b) if a < b else (b, a)
                if any(face_poly_mask[np_i] for np_i in edge_to_polys.get(key, ()) if np_i != pi):
                    nbr_in += 1
            if nbr_in >= 2:
                to_add.append(pi)
        for pi in to_add:
            face_poly_mask[pi] = True

    # Remap UVs: body polygons scaled cleanly into [0..0.75, 0..0.75], front face projected into [0.76..0.99, 0.01..0.24]!
    for pi, poly in enumerate(me.polygons):
        if face_poly_mask[pi]:
            for li, vi in zip(poly.loop_indices, poly.vertices):
                vx, _vy, vz = verts_bl[vi]
                u_img = max(0.005, min(0.995, 0.5 + (vx - FACE_CAM_X) / FACE_CAM_SCALE))
                v_img = max(0.005, min(0.995, 0.5 + (vz - FACE_CAM_Z) / FACE_CAM_SCALE))
                uv_layer[li].uv = (
                    FACE_U0 + u_img * (FACE_U1 - FACE_U0),
                    FACE_V0 + v_img * (FACE_V1 - FACE_V0),
                )
        else:
            for li in poly.loop_indices:
                u, v = uv_layer[li].uv
                uv_layer[li].uv = (u * BODY_UV_SCALE, v * BODY_UV_SCALE)

    log(
        "6-slot counts: "
        + ", ".join(f"{SLOT_ORDER[i]}={counts[i]}" for i in range(6))
        + f" | dedicated crisp face tris={int(face_poly_mask.sum())}"
    )
    return face_poly_mask


# ----------------------------------------------------------------------------- Step 3: Build 4096² Split-Atlas (Body 3072² + Crisp Face 942²)

def _sample_bilinear_arr(arr: np.ndarray, fx: np.ndarray, fy: np.ndarray) -> np.ndarray:
    """Vectorized bilinear sampler on HxWxC float array (origin at bottom-left, fx/fy in [0..1])."""
    h, w = arr.shape[:2]
    x = np.clip(fx * (w - 1), 0.0, w - 1.001)
    y = np.clip(fy * (h - 1), 0.0, h - 1.001)
    x0 = np.floor(x).astype(np.int32)
    y0 = np.floor(y).astype(np.int32)
    x1 = np.minimum(x0 + 1, w - 1)
    y1 = np.minimum(y0 + 1, h - 1)
    wx = (x - x0)[..., None].astype(np.float32)
    wy = (y - y0)[..., None].astype(np.float32)
    return (
        arr[y0, x0] * (1.0 - wx) * (1.0 - wy)
        + arr[y0, x1] * wx * (1.0 - wy)
        + arr[y1, x0] * (1.0 - wx) * wy
        + arr[y1, x1] * wx * wy
    )


def render_self_aligned_face_albedo(
    high: bpy.types.Object,
    rodin_bc_path: str,
    out_path: str,
    res: int = 1024,
    portrait_ref_path: str | None = None,
) -> str:
    """Renders 0px-aligned orthographic face albedo, landmark-warping Dart's approved portrait onto the 3D face."""
    scene = bpy.context.scene
    prev_engine = scene.render.engine
    prev_vt = scene.view_settings.view_transform
    prev_rx, prev_ry = scene.render.resolution_x, scene.render.resolution_y
    prev_cam = scene.camera
    prev_hidden = {o: o.hide_render for o in bpy.data.objects}

    for o in bpy.data.objects:
        o.hide_render = (o != high)

    saved_mats = list(high.data.materials)
    em_mat = bpy.data.materials.new("TmpFlatFaceAlbedo")
    em_mat.use_nodes = True
    nt = em_mat.node_tree
    nt.nodes.clear()
    out_n = nt.nodes.new("ShaderNodeOutputMaterial")
    em_n = nt.nodes.new("ShaderNodeEmission")
    tex_n = nt.nodes.new("ShaderNodeTexImage")
    im_src = bpy.data.images.load(rodin_bc_path, check_existing=False)
    tex_n.image = im_src
    nt.links.new(tex_n.outputs["Color"], em_n.inputs["Color"])
    nt.links.new(em_n.outputs["Emission"], out_n.inputs["Surface"])
    high.data.materials.clear()
    high.data.materials.append(em_mat)

    cam_data = bpy.data.cameras.new("TmpFaceOrthoCam")
    cam_data.type = "ORTHO"
    cam_data.ortho_scale = FACE_CAM_SCALE
    cam = bpy.data.objects.new("TmpFaceOrthoCam", cam_data)
    scene.collection.objects.link(cam)
    cam.location = (FACE_CAM_X, -1.0, FACE_CAM_Z)
    cam.rotation_euler = (math.radians(90.0), 0.0, 0.0)
    scene.camera = cam

    scene.render.engine = "BLENDER_EEVEE_NEXT"
    scene.view_settings.view_transform = "Standard"
    scene.render.resolution_x = res
    scene.render.resolution_y = res
    scene.render.image_settings.file_format = "PNG"
    tmp_png = out_path + ".raw.png"
    scene.render.filepath = tmp_png
    bpy.ops.render.render(write_still=True)

    im_cap = bpy.data.images.load(tmp_png, check_existing=False)
    im_cap.colorspace_settings.name = "Non-Color"
    im_cap.reload()
    arr = _pixels(im_cap)[..., :3].copy()
    bpy.data.images.remove(im_cap)

    h, w = arr.shape[:2]
    yy, xx = np.mgrid[0:h, 0:w]
    u = (xx + 0.5) / float(w)
    v = (yy + 0.5) / float(h)  # bottom-left origin in Blender pixels

    if portrait_ref_path and os.path.isfile(portrait_ref_path):
        im_ref = bpy.data.images.load(portrait_ref_path, check_existing=False)
        im_ref.colorspace_settings.name = "Non-Color"
        im_ref.reload()
        ref_arr = _pixels(im_ref)[..., :3].copy()
        bpy.data.images.remove(im_ref)

        # Sub-pixel verified landmark mapping from approved portrait -> 0px-aligned 3D ortho face (y_top = 1 - v):
        # Eyes: REF (0.4378, 0.5630) -> ORTHO (0.3520, 0.6405); vertical knots: headband, eyes, nose, lips, chin
        ref_lx, ref_rx = 0.4378, 0.5630
        ort_lx, ort_rx = 0.3520, 0.6405
        sx = (ref_rx - ref_lx) / (ort_rx - ort_lx)
        fx_ref = ref_lx + (u - ort_lx) * sx

        oy_top = 1.0 - v
        o_knots = np.array([0.000, 0.303, 0.356, 0.542, 0.614, 0.654, 0.775, 1.000], dtype=np.float32)
        r_knots = np.array([0.220, 0.356, 0.383, 0.470, 0.500, 0.520, 0.576, 0.680], dtype=np.float32)
        ry_top = np.interp(oy_top, o_knots, r_knots).astype(np.float32)
        fy_ref = 1.0 - ry_top  # convert back to Blender bottom-left v

        warped = _sample_bilinear_arr(ref_arr, fx_ref, fy_ref)

        # Smooth continuous de-lighting: gently lift midtone cheek skin so UE5 Lumen drives dynamic shading,
        # while leaving dark eyelashes, pupils, brows, and lip line 100% crisp & untouched (zero hard box seams!)
        luma_w = 0.299 * warped[..., 0] + 0.587 * warped[..., 1] + 0.114 * warped[..., 2]
        skin_lift_w = np.clip((luma_w - 0.16) / 0.28, 0.0, 1.0)[..., None].astype(np.float32)
        warped_lifted = np.power(np.clip(warped, 1e-4, 1.0), 0.87).astype(np.float32)
        warped = warped * (1.0 - 0.78 * skin_lift_w) + warped_lifted * (0.78 * skin_lift_w)

        # Sample clean portrait cheek skin tone (between eyes and mouth) to smoothly fill outer hair-bang overlap
        cheek_patch = warped[int(0.42 * h):int(0.52 * h), int(0.32 * w):int(0.42 * w)]
        cheek_skin = np.median(cheek_patch.reshape(-1, 3), axis=0).astype(np.float32)

        # Keep 100% sharp portrait across the inner face oval (both eyes, brows, nose, cheeks, lips, chin),
        # smoothly tapering along a continuous notch-free curve so 2D side hair bangs & cheek wisps NEVER paint onto 3D cheeks!
        t_v = np.clip((v - 0.22) / 0.42, 0.0, 1.0)
        jaw_half_w = 0.140 + 0.074 * (0.5 - 0.5 * np.cos(math.pi * t_v))  # smooth 0.140 (chin) -> 0.214 (eyes/brows)
        t_side = np.clip((np.abs(u - 0.498) - jaw_half_w) / 0.036, 0.0, 1.0)
        w_side_skin = (0.5 - 0.5 * np.cos(math.pi * t_side)).astype(np.float32)
        t_bot = np.clip((0.215 - v) / 0.045, 0.0, 1.0)
        t_top = np.clip((v - 0.680) / 0.026, 0.0, 1.0)
        w_outer = np.maximum(w_side_skin, np.maximum(0.5 - 0.5 * np.cos(math.pi * t_bot), 0.5 - 0.5 * np.cos(math.pi * t_top)))[..., None].astype(np.float32)
        arr = warped * (1.0 - w_outer) + cheek_skin[None, None, :] * w_outer
        # Subtle steel-blue iris vibrancy boost inside the two iris discs so Dart's blue eyes shine vividly under Seles sun!
        for cx_iris, cy_iris in ((0.352, 0.644), (0.640, 0.646)):
            r_iris = np.sqrt(((u - cx_iris) / 0.025) ** 2 + ((v - cy_iris) / 0.018) ** 2)
            luma_e = 0.299 * arr[..., 0] + 0.587 * arr[..., 1] + 0.114 * arr[..., 2]
            ring_w = np.clip((1.0 - r_iris) / 0.28, 0.0, 1.0) * np.clip((r_iris - 0.24) / 0.18, 0.0, 1.0)
            valid_eye = (luma_e > 0.07) & (luma_e < 0.65) & (arr[..., 2] > arr[..., 0] * 0.92)
            w_blue = np.where(valid_eye, ring_w * 0.45, 0.0)[..., None].astype(np.float32)
            lum_s = np.clip(luma_e * 2.1 + 0.12, 0.22, 0.96)[..., None]
            vivid_blue = np.array([0.20, 0.54, 0.96], dtype=np.float32)[None, None, :] * lum_s
            arr = arr * (1.0 - w_blue) + vivid_blue * w_blue
        log(f"projected landmark-aligned portrait likeness -> {out_path} (from {os.path.basename(portrait_ref_path)})")
    else:
        for cx_iris, cy_iris in ((0.352, 0.644), (0.640, 0.648)):
            r_iris = np.sqrt(((u - cx_iris) / 0.023) ** 2 + ((v - cy_iris) / 0.017) ** 2)
            luma = 0.299 * arr[..., 0] + 0.587 * arr[..., 1] + 0.114 * arr[..., 2]
            ring_w = np.clip((1.0 - r_iris) / 0.25, 0.0, 1.0) * np.clip((r_iris - 0.28) / 0.18, 0.0, 1.0)
            valid_eye = (luma > 0.08) & (luma < 0.56) & (v < cy_iris + 0.012)
            w_blue = np.where(valid_eye, ring_w * 0.72, 0.0)[..., None].astype(np.float32)
            lum_scale = np.clip(luma * 2.15 + 0.14, 0.20, 0.95)[..., None]
            steel_blue = np.array([0.24, 0.52, 0.92], dtype=np.float32)[None, None, :] * lum_scale
            arr = arr * (1.0 - w_blue) + steel_blue * w_blue
        log(f"rendered self-aligned 1024px face albedo with steel-blue iris polish -> {out_path}")

    _save_png(arr, out_path, non_color=True)
    if os.path.isfile(tmp_png):
        os.remove(tmp_png)

    # Restore scene cleanly
    high.data.materials.clear()
    for m in saved_mats:
        high.data.materials.append(m)
    bpy.data.materials.remove(em_mat)
    bpy.data.images.remove(im_src)
    bpy.data.objects.remove(cam, do_unlink=True)
    bpy.data.cameras.remove(cam_data)
    for o, h_flag in prev_hidden.items():
        if o.name in bpy.data.objects:
            o.hide_render = h_flag
    scene.render.engine = prev_engine
    scene.view_settings.view_transform = prev_vt
    scene.render.resolution_x, scene.render.resolution_y = prev_rx, prev_ry
    scene.camera = prev_cam
    return out_path


def build_4k_split_atlas(
    low: bpy.types.Object,
    high: bpy.types.Object,
    rodin_tex_dir: str,
    face_albedo_path: str,
    tex_dir: str,
    size: int = 4096,
    portrait_ref_path: str | None = None,
) -> dict[str, str]:
    """Composites the 4096² BC/N/ORM split-atlas with 6K Rodin Gen-2.5-Max body maps + 0px-aligned portrait face + Cycles AO."""
    t0 = time.time()
    body_px = int(round(size * BODY_UV_SCALE))  # 3072
    fu0, fu1 = int(round(FACE_U0 * size)), int(round(FACE_U1 * size))
    fv0, fv1 = int(round(FACE_V0 * size)), int(round(FACE_V1 * size))
    fw, fh = fu1 - fu0, fv1 - fv0  # 942 x 942

    def load_raw(path: str) -> np.ndarray:
        im = bpy.data.images.load(path, check_existing=False)
        im.colorspace_settings.name = "Non-Color"
        im.reload()
        arr = _pixels(im)[..., :3].copy()
        bpy.data.images.remove(im)
        return arr

    rodin_bc_file = os.path.join(rodin_tex_dir, "texture_diffuse.png")
    if face_albedo_path == "auto" or not os.path.isfile(face_albedo_path):
        auto_face_path = os.path.join(tex_dir, "T_Dart_FaceOrtho_Src.png")
        face_albedo_path = render_self_aligned_face_albedo(
            high, rodin_bc_file, auto_face_path, res=1024, portrait_ref_path=portrait_ref_path
        )

    body_bc = load_raw(rodin_bc_file)
    body_met = load_raw(os.path.join(rodin_tex_dir, "texture_metallic.png"))[..., 0]
    body_rgh = load_raw(os.path.join(rodin_tex_dir, "texture_roughness.png"))[..., 0]
    face_bc = load_raw(face_albedo_path)

    fh_src, fw_src = face_bc.shape[:2]

    # 1. Assemble 4096² BaseColor atlas with generous oval covering the ENTIRE chin & jaw cleanly (zero chin seam!)
    base_skin = np.median(
        face_bc[int(0.42 * fh_src):int(0.52 * fh_src), int(0.32 * fw_src):int(0.42 * fw_src)].reshape(-1, 3),
        axis=0,
    ).astype(np.float32)
    bc_atlas = np.full((size, size, 3), 0.15, dtype=np.float32)
    bc_atlas[:body_px, :body_px] = _resize_bilinear(body_bc, body_px, body_px)
    # Fill face margin slightly wider than [fv0:fv1, fu0:fu1] so mipmaps never bleed dark grey across seam!
    face_resized = _resize_bilinear(face_bc, fh, fw)
    yy_px, xx_px = np.mgrid[0:fh, 0:fw]
    u_tile = (xx_px + 0.5) / float(fw)
    v_tile = (yy_px + 0.5) / float(fh)
    # Wide vertical oval (ry=0.37 centered at v=0.49) preserves 100% sharpness across brows, eyes, nose, lips & full chin tip!
    d_oval = np.sqrt(((u_tile - 0.50) / 0.35) ** 2 + ((v_tile - 0.49) / 0.37) ** 2)
    feather_d = 18.0 / (0.35 * float(min(fh, fw)))
    t_oval = np.clip((1.0 - d_oval) / feather_d, 0.0, 1.0)
    alpha_face = (0.5 - 0.5 * np.cos(math.pi * t_oval)).astype(np.float32)[..., None]
    face_blended = face_resized * alpha_face + base_skin[None, None, :] * (1.0 - alpha_face)

    pad = 24
    bc_atlas[max(0, fv0 - pad):min(size, fv1 + pad), max(0, fu0 - pad):min(size, fu1 + pad)] = base_skin
    bc_atlas[fv0:fv1, fu0:fu1] = face_blended

    # 2. Assemble 4096² Tangent Normal Atlas cleanly:
    #    - Body quadrant [0..3072, 0..3072]: Rodin's studio tangent normals gently refined (0.68x xy) so forged armor reads sleek brushed steel!
    #    - Face tile [fu0..fu1, fv0..fv1]: smooth neutral (0.5, 0.5, 1.0) so 3D sculpted eyelids/nose/lips shade porcelain-clean!
    flat_n = np.array([0.5, 0.5, 1.0], dtype=np.float32)
    nrm_atlas = np.broadcast_to(flat_n, (size, size, 3)).copy()
    rodin_nrm_orig = _resize_bilinear(load_raw(os.path.join(rodin_tex_dir, "texture_normal.png")), body_px, body_px)
    nxy = (rodin_nrm_orig[..., :2] - 0.5) * 0.68
    nz = np.sqrt(np.clip(1.0 - 4.0 * (nxy[..., 0] ** 2 + nxy[..., 1] ** 2), 0.01, 1.0)) * 0.5 + 0.5
    body_nrm_clean = np.empty_like(rodin_nrm_orig)
    body_nrm_clean[..., :2] = nxy + 0.5
    body_nrm_clean[..., 2] = nz
    nrm_atlas[:body_px, :body_px] = np.clip(body_nrm_clean, 0.0, 1.0)
    log(f"assembled clean 4096px tangent normal atlas (sleek brushed body normals + smooth face) in {time.time()-t0:.1f}s")

    # 3. Bake clean 2048px Ambient Occlusion on low mesh alone (high hidden so zero z-fighting!)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.shading_system = False
    scene.render.bake.margin = 16

    saved_mats = list(low.data.materials)
    saved_mat_indices = [p.material_index for p in low.data.polygons]

    bake_mat = bpy.data.materials.new("BakeAO")
    bake_mat.use_nodes = True
    bnt = bake_mat.node_tree
    ao_img = bpy.data.images.new("TmpAO", 2048, 2048, alpha=False, float_buffer=False)
    ao_img.colorspace_settings.name = "Non-Color"
    tgt = bnt.nodes.new("ShaderNodeTexImage")
    tgt.image = ao_img
    bnt.nodes.active = tgt
    low.data.materials.clear()
    low.data.materials.append(bake_mat)
    for p in low.data.polygons:
        p.material_index = 0

    high.hide_render = True
    low.hide_render = False
    t1 = time.time()
    scene.render.bake.use_selected_to_active = False
    scene.cycles.samples = 16
    activate(low)
    bpy.ops.object.bake(type="AO", margin=16, use_clear=True)
    ao_2k = _pixels(ao_img)[..., 0].copy()
    ao_4k = _resize_bilinear(ao_2k, size, size)
    log(f"baked clean AO in {time.time()-t1:.1f}s")

    # 3b. Bake exact 2048px UV slot mask (R = CrimsonArmor, G = BrownLeather) with 12px margin bleed (~0.3s!)
    mask_img = bpy.data.images.new("TmpSlotMask", 2048, 2048, alpha=False, float_buffer=False)
    mask_img.colorspace_settings.name = "Non-Color"
    mask_mats: list[bpy.types.Material] = []
    for si in range(len(saved_mats)):
        mm = bpy.data.materials.new(f"BakeMask_{si}")
        mm.use_nodes = True
        mnt = mm.node_tree
        mnt.nodes.clear()
        mout = mnt.nodes.new("ShaderNodeOutputMaterial")
        mem = mnt.nodes.new("ShaderNodeEmission")
        col_m = (1.0, 0.0, 0.0, 1.0) if si == 0 else ((0.0, 1.0, 0.0, 1.0) if si == 5 else (0.0, 0.0, 0.0, 1.0))
        mem.inputs["Color"].default_value = col_m
        mnt.links.new(mem.outputs["Emission"], mout.inputs["Surface"])
        mtgt = mnt.nodes.new("ShaderNodeTexImage")
        mtgt.image = mask_img
        mnt.nodes.active = mtgt
        mask_mats.append(mm)
    low.data.materials.clear()
    for mm in mask_mats:
        low.data.materials.append(mm)
    for p, mi in zip(low.data.polygons, saved_mat_indices):
        p.material_index = mi
    scene.cycles.samples = 1
    scene.render.bake.margin = 12
    activate(low)
    bpy.ops.object.bake(type="EMIT", margin=12, use_clear=True)
    slot_mask_2k = _pixels(mask_img)[..., :3].copy()
    armor_mask = _resize_bilinear(slot_mask_2k[..., 0], size, size) > 0.45
    leather_mask = _resize_bilinear(slot_mask_2k[..., 1], size, size) > 0.45
    bpy.data.images.remove(mask_img)
    for mm in mask_mats:
        bpy.data.materials.remove(mm)

    # Restore 6 semantic material slots
    low.data.materials.clear()
    for m in saved_mats:
        low.data.materials.append(m)
    for p, mi in zip(low.data.polygons, saved_mat_indices):
        p.material_index = mi

    # 4. Assemble 4096² Forged-Metal ORM & Calibrated Metallic F0 BaseColor:
    #    Rodin's raw metallic map painted 0.00 metallic and 0.66 matte clay roughness on Dart's plate armor!
    #    Bake TRUE forged brushed crimson steel (Metallic 0.84..0.96, Roughness 0.13..0.44, rich metallic F0 + worn bevel edge sheen)
    #    directly into T_Dart_Atlas_{BC,ORM}.png so BOTH Blender and UE5 Metal RHI render authentic forged plate armor!
    orm_atlas = np.zeros((size, size, 3), dtype=np.float32)
    orm_atlas[..., 0] = np.clip(0.48 + 0.52 * ao_4k, 0.0, 1.0)
    orm_atlas[..., 1] = 0.55
    orm_atlas[:body_px, :body_px, 1] = np.clip(_resize_bilinear(body_rgh, body_px, body_px), 0.14, 0.96)
    orm_atlas[:body_px, :body_px, 2] = np.clip(_resize_bilinear(body_met, body_px, body_px), 0.0, 1.0)

    # Compute armor forged-steel micro-detail (high-pass bevel curvature + fine brushed metal grain)
    bc_luma = (0.299 * bc_atlas[..., 0] + 0.587 * bc_atlas[..., 1] + 0.114 * bc_atlas[..., 2]).astype(np.float32)
    # Fast separable box-blur (radius 11 px) for crisp forged plate edge & ridge detection
    def _box_blur_1d(arr2d: np.ndarray, rad: int, axis: int) -> np.ndarray:
        pad_w = [(rad, rad), (0, 0)] if axis == 0 else [(0, 0), (rad, rad)]
        p = np.pad(arr2d, pad_w, mode="edge")
        cs = np.cumsum(p, axis=axis, dtype=np.float64)
        k = float(2 * rad + 1)
        if axis == 0:
            zero = np.zeros((1, arr2d.shape[1]), dtype=np.float64)
            cs = np.concatenate([zero, cs], axis=0)
            return ((cs[2 * rad + 1:] - cs[:-2 * rad - 1]) / k).astype(np.float32)
        zero = np.zeros((arr2d.shape[0], 1), dtype=np.float64)
        cs = np.concatenate([zero, cs], axis=1)
        return ((cs[:, 2 * rad + 1:] - cs[:, :-2 * rad - 1]) / k).astype(np.float32)

    luma_blur = _box_blur_1d(_box_blur_1d(bc_luma, 10, 0), 10, 1)
    hp_edge = (bc_luma - luma_blur).astype(np.float32)

    # Deterministic brushed forged-steel directional micro-grain (subtle anisotropic streaks, zero salt-and-pepper noise)
    rng = np.random.default_rng(19991202)
    grain_coarse = rng.normal(0.0, 1.0, (size // 2, size // 16)).astype(np.float32)
    brushed_grain = _resize_bilinear(grain_coarse, size, size)
    brushed_grain = np.clip(brushed_grain * 0.45, -1.0, 1.0)

    # Apply authentic forged brushed crimson steel across Slot_0_CrimsonArmor pixels
    armor_ao = np.clip(0.48 + 0.52 * ao_4k, 0.0, 1.0)
    armor_rgh = np.clip(
        0.22
        - 0.10 * np.clip(hp_edge * 7.0, -0.55, 1.0)
        + 0.16 * (1.0 - ao_4k)
        + brushed_grain * 0.042,
        0.12,
        0.44,
    )
    armor_met = np.clip(
        0.87 + 0.09 * ao_4k + 0.05 * np.clip(hp_edge * 6.0, 0.0, 1.0),
        0.82,
        0.96,
    )
    orm_atlas[..., 0] = np.where(armor_mask, armor_ao, orm_atlas[..., 0])
    orm_atlas[..., 1] = np.where(armor_mask, armor_rgh, orm_atlas[..., 1])
    orm_atlas[..., 2] = np.where(armor_mask, armor_met, orm_atlas[..., 2])

    # Calibrate CrimsonArmor BaseColor to deep forged wine-crimson steel F0 + silver-crimson forged bevel wear!
    tone_a = np.clip((bc_luma - 0.10) / 0.30, 0.18, 1.25)[..., None]
    edge_wear = np.clip((hp_edge - 0.012) * 8.0, 0.0, 1.0)[..., None]
    base_steel = np.array([0.56, 0.105, 0.115], dtype=np.float32)[None, None, :] * (0.50 + 0.56 * tone_a)
    bevel_steel = np.array([0.82, 0.40, 0.38], dtype=np.float32)[None, None, :]
    forged_bc = np.clip(
        base_steel * (1.0 - 0.45 * edge_wear)
        + bevel_steel * (0.45 * edge_wear)
        + brushed_grain[..., None] * 0.024,
        0.05,
        0.94,
    )
    bc_atlas = np.where(armor_mask[..., None], forged_bc, bc_atlas)

    # Also detect metal belt & boot buckles inside Slot_5_BrownLeather (low-saturation neutral grey steel) -> metallic hardware!
    bc_max = np.max(bc_atlas, axis=-1)
    bc_min = np.min(bc_atlas, axis=-1)
    bc_sat = (bc_max - bc_min) / np.maximum(bc_max, 1e-4)
    buckle_mask = leather_mask & (bc_sat < 0.22) & (bc_luma > 0.24)
    orm_atlas[..., 1] = np.where(buckle_mask, 0.22, orm_atlas[..., 1])
    orm_atlas[..., 2] = np.where(buckle_mask, 0.88, orm_atlas[..., 2])
    log(
        f"baked authentic forged-steel PBR: armor_px={int(armor_mask.sum())} "
        f"(Met={float(orm_atlas[..., 2][armor_mask].mean()):.2f}, Rgh={float(orm_atlas[..., 1][armor_mask].mean()):.2f}), "
        f"buckle_px={int(buckle_mask.sum())}"
    )

    # Clean skin roughness on Face Tile (0.48 skin, 0.12 glossy wet sclera/irises in exact eye band v=0.61..0.68!)
    face_rgh = np.full((fh, fw), 0.48, dtype=np.float32)
    ey0, ey1 = int(0.61 * fh), int(0.68 * fh)
    ex0, ex1 = int(0.25 * fw), int(0.75 * fw)
    eye_patch = face_resized[ey0:ey1, ex0:ex1]
    is_eye_gloss = (
        (eye_patch[..., 2] > eye_patch[..., 0] * 1.02)
        | (eye_patch[..., 1] > eye_patch[..., 0] * 1.02)
        | ((eye_patch[..., 0] > 0.72) & (eye_patch[..., 2] > 0.68))
    )
    face_rgh[ey0:ey1, ex0:ex1] = np.where(is_eye_gloss, 0.12, 0.48)
    orm_atlas[fv0:fv1, fu0:fu1, 1] = face_rgh
    orm_atlas[fv0:fv1, fu0:fu1, 2] = 0.0

    paths = {
        "BC": os.path.join(tex_dir, "T_Dart_Atlas_BC.png"),
        "N": os.path.join(tex_dir, "T_Dart_Atlas_N.png"),
        "ORM": os.path.join(tex_dir, "T_Dart_Atlas_ORM.png"),
    }
    _save_png(bc_atlas, paths["BC"], non_color=True)
    _save_png(nrm_atlas, paths["N"], non_color=True)
    _save_png(orm_atlas, paths["ORM"], non_color=True)

    bpy.data.images.remove(ao_img)
    bpy.data.materials.remove(bake_mat)
    log(f"saved 4096² T_Dart_Atlas_{{BC,N,ORM}}.png in {time.time()-t0:.1f}s")
    return paths


def wire_materials(mesh_obj: bpy.types.Object, paths: dict[str, str]) -> None:
    bc = bpy.data.images.load(paths["BC"], check_existing=True)
    orm = bpy.data.images.load(paths["ORM"], check_existing=True)
    orm.colorspace_settings.name = "Non-Color"
    nrm = bpy.data.images.load(paths["N"], check_existing=True)
    nrm.colorspace_settings.name = "Non-Color"
    for mat in mesh_obj.data.materials:
        mat.use_nodes = True
        nt = mat.node_tree
        nt.nodes.clear()
        out = nt.nodes.new("ShaderNodeOutputMaterial")
        bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
        nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
        t_bc = nt.nodes.new("ShaderNodeTexImage"); t_bc.image = bc
        t_orm = nt.nodes.new("ShaderNodeTexImage"); t_orm.image = orm
        t_n = nt.nodes.new("ShaderNodeTexImage"); t_n.image = nrm
        sep = nt.nodes.new("ShaderNodeSeparateColor")
        nm = nt.nodes.new("ShaderNodeNormalMap")
        nt.links.new(t_bc.outputs["Color"], bsdf.inputs["Base Color"])
        nt.links.new(t_orm.outputs["Color"], sep.inputs["Color"])
        nt.links.new(sep.outputs["Green"], bsdf.inputs["Roughness"])
        nt.links.new(sep.outputs["Blue"], bsdf.inputs["Metallic"])
        nt.links.new(t_n.outputs["Color"], nm.inputs["Color"])
        nt.links.new(nm.outputs["Normal"], bsdf.inputs["Normal"])
        if "CrimsonArmor" in mat.name:
            # Lacquered forged crimson steel top-coat for crisp specular edge highlights in Blender & glTF!
            if "Coat Weight" in bsdf.inputs:
                bsdf.inputs["Coat Weight"].default_value = 0.55
                bsdf.inputs["Coat Roughness"].default_value = 0.09
            if "Specular IOR Level" in bsdf.inputs:
                bsdf.inputs["Specular IOR Level"].default_value = 0.90


# ----------------------------------------------------------------------------- Step 4: Native UE5 Mocap Layering + Beat-Synced Combat Clips

def ue_euler_to_bl_rot3(rx_ue: float, ry_ue: float, rz_ue: float) -> Matrix:
    """Converts UE mesh-space Euler (deg around +X left, +Y forward, +Z up) into a Blender 3x3 world rotation matrix.

    Verified against synth_battle_skeletal.euler_deg_ue_to_gltf_quat():
      glTF_q = (-ux, -uz, -uy, uw) -> Blender world (+X=glTF +X, +Y=glTF -Z, +Z=glTF +Y):
      bl_q = (w=uw, x=-ux, y=+uy, z=-uz)
    """
    gx, gy, gz, gw = sbs.euler_deg_ue_to_gltf_quat(rx_ue, ry_ue, rz_ue)
    # glTF (x, y, z) -> Blender (x, -z, y) preserves handedness!
    q_bl = Quaternion((gw, gx, -gz, gy)).normalized()
    return q_bl.to_matrix()


def set_bone_world_delta(
    arm: bpy.types.Object,
    bone_name: str,
    desired_world_delta: Matrix,
    blend: float = 1.0,
) -> None:
    """Sets pose_bone rotation_quaternion so bone's world orientation becomes desired_world_delta @ rest_rot.

    Works identically regardless of UE5 Manny's mirrored left/right local bone axes!
    """
    pb = arm.pose.bones[bone_name]
    b = arm.data.bones[bone_name]
    b_rest = b.matrix_local.to_3x3().normalized()
    if pb.parent is not None:
        p_rest = b.parent.matrix_local.to_3x3().normalized()
        p_anim = pb.parent.matrix.to_3x3().normalized()
        r_parent_delta = p_anim @ p_rest.transposed()
    else:
        r_parent_delta = Matrix.Identity(3)

    # M_basis = b_rest^T @ (r_parent_delta^T @ desired_world_delta) @ b_rest
    m_basis = b_rest.transposed() @ (r_parent_delta.transposed() @ desired_world_delta) @ b_rest
    q_target = m_basis.to_quaternion().normalized()
    if blend >= 0.999:
        pb.rotation_quaternion = q_target
    else:
        cur = pb.rotation_quaternion.normalized()
        if cur.dot(q_target) < 0.0:
            q_target = -q_target
        pb.rotation_quaternion = cur.slerp(q_target, blend).normalized()


def apply_curled_right_fist(arm: bpy.types.Object, scale: float = 1.0) -> None:
    """Curls all 5 UE5 Manny right-hand fingers tightly INWARD (+Z flexion + verified thumb wrap) around the sword grip."""
    for fname, deg in RIGHT_FINGER_CURLS.items():
        pb = arm.pose.bones.get(fname)
        if pb is None:
            continue
        d = deg * scale
        if fname.startswith("thumb_01"):
            pb.rotation_quaternion = Euler((math.radians(25.0 * scale), math.radians(-20.0 * scale), math.radians(10.0 * scale)), "XYZ").to_quaternion()
        elif fname.startswith("thumb_02"):
            pb.rotation_quaternion = Euler((math.radians(10.0 * scale), math.radians(-10.0 * scale), math.radians(5.0 * scale)), "XYZ").to_quaternion()
        elif fname.startswith("thumb_"):
            pb.rotation_quaternion = Euler((math.radians(8.0 * scale), math.radians(-8.0 * scale), math.radians(4.0 * scale)), "XYZ").to_quaternion()
        else:
            # Verified +Z local rotation curls right fingers INWARD toward the right palm & around the leather grip!
            pb.rotation_quaternion = Euler((0.0, 0.0, math.radians(+d)), "XYZ").to_quaternion()


def apply_curled_left_guard_hand(arm: bpy.types.Object, scale: float = 0.42) -> None:
    """Curls all 5 UE5 Manny left-hand fingers INWARD (+Z flexion + verified thumb wrap) tightly around grip or natural poise."""
    for fname, deg in RIGHT_FINGER_CURLS.items():
        l_name = fname[:-2] + "_l"
        pb = arm.pose.bones.get(l_name)
        if pb is None:
            continue
        d = deg * scale
        if l_name.startswith("thumb_01"):
            q = Euler((math.radians(10.0 * scale), math.radians(-20.0 * scale), math.radians(10.0 * scale)), "XYZ").to_quaternion()
        elif l_name.startswith("thumb_02"):
            q = Euler((math.radians(4.0 * scale), math.radians(-10.0 * scale), math.radians(5.0 * scale)), "XYZ").to_quaternion()
        elif l_name.startswith("thumb_"):
            q = Euler((math.radians(3.0 * scale), math.radians(-8.0 * scale), math.radians(4.0 * scale)), "XYZ").to_quaternion()
        else:
            # Verified +Z local rotation curls left fingers INWARD toward the left palm (never backward hyperextension)!
            q = Euler((0.0, 0.0, math.radians(+d)), "XYZ").to_quaternion()
        if scale >= 0.85:
            pb.rotation_quaternion = q.normalized()
        else:
            cur = pb.rotation_quaternion.normalized()
            if cur.dot(q) < 0.0:
                q = -q
            pb.rotation_quaternion = cur.slerp(q, min(1.0, scale + 0.35)).normalized()


def _hand_grip_rest_frame(arm: bpy.types.Object, side: str) -> tuple[Matrix, Vector]:
    """Returns (M_rest_3x3, palm_offset_from_wrist_m) defining the closed-fist grip cylinder frame in rest world space.

    Columns of M_rest_3x3:
      col 0 = fist cylinder axis (pinky -> index/thumb, aligns with weapon_r +Y blade axis toward crossguard!)
      col 1 = wrist-to-knuckles direction (orthogonalized against col 0, aligns with forearm approach)
      col 2 = col 0 x col 1 (palm normal / right-handed completion)
    """
    b_ha = arm.data.bones[f"hand_{side}"]
    b_idx = arm.data.bones[f"index_01_{side}"]
    b_mid = arm.data.bones[f"middle_01_{side}"]
    b_pnk = arm.data.bones[f"pinky_01_{side}"]

    e0 = (b_idx.head_local - b_pnk.head_local).normalized()
    raw_e1 = (b_mid.head_local - b_ha.head_local).normalized()
    e1 = (raw_e1 - e0 * raw_e1.dot(e0)).normalized()
    e2 = e0.cross(e1).normalized()
    m_rest = Matrix((e0, e1, e2)).transposed()  # columns = e0, e1, e2

    # Exact closed-fist grip center (weapon_r rest position on right, exact X-mirror on left!)
    w_rest = arm.data.bones["weapon_r"].head_local.copy()
    if side == "l":
        w_rest.x = -w_rest.x
    palm_off = w_rest - b_ha.head_local
    return m_rest, palm_off


def _build_hand_world_delta_for_grip(
    m_rest: Matrix,
    blade_axis_w: Vector,
    forearm_dir_w: Vector,
) -> Matrix:
    """Computes hand world-delta 3x3 matrix aligning fist cylinder col 0 with blade_axis_w and col 1 with forearm."""
    t0 = blade_axis_w.normalized()
    proj = forearm_dir_w - t0 * forearm_dir_w.dot(t0)
    if proj.length < 1e-4:
        proj = Vector((0.0, -1.0, 0.0)) - t0 * (-t0.y)
    t1 = proj.normalized()
    t2 = t0.cross(t1).normalized()
    m_tgt = Matrix((t0, t1, t2)).transposed()
    return m_tgt @ m_rest.transposed()


def align_right_hand_to_weapon_grip(arm: bpy.types.Object) -> None:
    """Aligns hand_r's closed-fist cylinder coaxially with weapon_r's broadblade axis while keeping blade orientation locked."""
    pb_wr = arm.pose.bones["weapon_r"]
    b_wr = arm.data.bones["weapon_r"]
    # Capture desired weapon_r world delta BEFORE rotating hand_r so broadblade angle stays 100% locked!
    desired_wr_delta = pb_wr.matrix.to_3x3().normalized() @ b_wr.matrix_local.to_3x3().normalized().transposed()
    blade_axis_w = (pb_wr.matrix.to_3x3() @ Vector((0.0, 1.0, 0.0))).normalized()
    forearm_r = (arm.pose.bones["hand_r"].head - arm.pose.bones["lowerarm_r"].head).normalized()

    m_rest_r, _ = _hand_grip_rest_frame(arm, "r")
    r_hand_r = _build_hand_world_delta_for_grip(m_rest_r, blade_axis_w, forearm_r)
    set_bone_world_delta(arm, "hand_r", r_hand_r, blend=1.0)
    bpy.context.view_layer.update()

    # Re-lock weapon_r to exact desired world orientation (now sitting dead-center inside Dart's aligned right fist!)
    set_bone_world_delta(arm, "weapon_r", desired_wr_delta, blend=1.0)
    bpy.context.view_layer.update()


def solve_left_arm_two_handed_grip_ik(
    arm: bpy.types.Object,
    grip_offset_m: float = -0.120,
    pole_bl: tuple[float, float, float] = (0.80, 0.28, -0.52),
) -> None:
    """Solves exact 2-bone coaxial palm IK on clavicle_l -> upperarm_l -> lowerarm_l -> hand_l onto the sword handle."""
    wp_mat = arm.pose.bones["weapon_r"].matrix
    target = wp_mat @ Vector((0.0, grip_offset_m, 0.0))
    blade_axis_w = (wp_mat.to_3x3() @ Vector((0.0, 1.0, 0.0))).normalized()

    # Gently protract clavicle_l forward/inward (~16 deg) like a real swordsman reaching across the chest
    if "clavicle_l" in arm.pose.bones:
        b_cl = arm.data.bones["clavicle_l"]
        pb_cl = arm.pose.bones["clavicle_l"]
        cur_cl = pb_cl.matrix.to_3x3().normalized() @ b_cl.matrix_local.to_3x3().normalized().transposed()
        set_bone_world_delta(arm, "clavicle_l", cur_cl @ ue_euler_to_bl_rot3(4.0, 0.0, -16.0), blend=1.0)
        bpy.context.view_layer.update()

    b_ua = arm.data.bones["upperarm_l"]
    b_la = arm.data.bones["lowerarm_l"]
    b_ha = arm.data.bones["hand_l"]
    pb_ua = arm.pose.bones["upperarm_l"]
    pb_la = arm.pose.bones["lowerarm_l"]
    pb_ha = arm.pose.bones["hand_l"]

    len1 = float((b_la.head_local - b_ua.head_local).length)
    len2 = float((b_ha.head_local - b_la.head_local).length)
    rest_u = (b_la.head_local - b_ua.head_local).normalized()
    m_rest_l, palm_off_l_rest = _hand_grip_rest_frame(arm, "l")
    sh_pos = pb_ua.head.copy()

    pole = Vector(pole_bl).normalized()
    l_dir = (target - sh_pos).normalized()
    r_hand_l = Matrix.Identity(3)

    # 2 closed-form iterations converge wrist_target + coaxial fist orientation to < 0.2 mm error!
    for _iter in range(2):
        r_hand_l = _build_hand_world_delta_for_grip(m_rest_l, blade_axis_w, l_dir)
        wrist_target = target - (r_hand_l @ palm_off_l_rest)

        to_tgt = wrist_target - sh_pos
        d = float(to_tgt.length)
        max_d = (len1 + len2) * 0.985
        min_d = abs(len1 - len2) + 0.03
        if d < 1e-5:
            return
        if d > max_d:
            to_tgt = to_tgt.normalized() * max_d
            d = max_d
        elif d < min_d:
            to_tgt = to_tgt.normalized() * min_d
            d = min_d

        fwd_dir = to_tgt / d
        cos_a = max(-1.0, min(1.0, (len1 * len1 + d * d - len2 * len2) / (2.0 * len1 * d)))
        sin_a = math.sqrt(max(0.0, 1.0 - cos_a * cos_a))

        bend_dir = pole - fwd_dir * pole.dot(fwd_dir)
        if bend_dir.length < 1e-4:
            bend_dir = Vector((1.0, 0.0, 0.0)) - fwd_dir * fwd_dir.x
        bend_dir.normalize()

        elbow_pos = sh_pos + fwd_dir * (len1 * cos_a) + bend_dir * (len1 * sin_a)
        u_dir = (elbow_pos - sh_pos).normalized()
        l_dir = (sh_pos + to_tgt - elbow_pos).normalized()

        q_u = rest_u.rotation_difference(u_dir)
        set_bone_world_delta(arm, "upperarm_l", q_u.to_matrix(), blend=1.0)
        bpy.context.view_layer.update()

        cur_l = (pb_ha.head - pb_la.head).normalized()
        q_l_fix = cur_l.rotation_difference(l_dir)
        cur_la_delta = pb_la.matrix.to_3x3().normalized() @ b_la.matrix_local.to_3x3().normalized().transposed()
        set_bone_world_delta(arm, "lowerarm_l", q_l_fix.to_matrix() @ cur_la_delta, blend=1.0)
        bpy.context.view_layer.update()

    # Zero left twist bones gently so forearm armor plates don't wring
    for tw in ("upperarm_twist_01_l", "upperarm_twist_02_l", "lowerarm_twist_01_l", "lowerarm_twist_02_l"):
        if tw in arm.pose.bones:
            arm.pose.bones[tw].rotation_quaternion = Quaternion((1.0, 0.0, 0.0, 0.0))

    # Lock hand_l coaxially onto the lower leather grip (left palm & curled fingers wrap tightly around handle!)
    set_bone_world_delta(arm, "hand_l", r_hand_l, blend=1.0)
    bpy.context.view_layer.update()


def keyframe_all_pose_bones(arm: bpy.types.Object, frame: int) -> None:
    for pb in arm.pose.bones:
        pb.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if pb.name == "pelvis":
            pb.keyframe_insert(data_path="location", frame=frame)


def build_native_mocap_action(
    arm: bpy.types.Object,
    cue: str,
    spec: dict,
    src_actions: dict[str, bpy.types.Action],
) -> bpy.types.Action:
    """Bakes a Rodin native UE5 mocap Action into Anim_<cue>, preserving all 91 UE5 bones + warrior posture layering."""
    src_act = src_actions[spec["source"]]
    sf0, sf1 = int(round(src_act.frame_range[0])), int(round(src_act.frame_range[1]))
    if spec.get("frame_sequence"):
        raw_seq = [float(f) for f in spec["frame_sequence"]]
    else:
        if spec.get("trim_frames"):
            t0, t1 = spec["trim_frames"]
            sf0, sf1 = max(sf0, t0), min(sf1, t1)
        if spec.get("resample_count"):
            cnt = int(spec["resample_count"])
            raw_seq = [sf0 + (sf1 - sf0) * (k / max(1, cnt - 1)) for k in range(cnt)]
        else:
            raw_seq = [float(f) for f in range(sf0, sf1 + 1)]

    n_frames = len(raw_seq)
    out_act = bpy.data.actions.new(name=f"Anim_{cue}")
    out_act.use_fake_user = True

    yaw_deg = float(spec.get("yaw_deg", 0.0))
    r_yaw = Matrix.Rotation(math.radians(yaw_deg), 3, "Z") if abs(yaw_deg) > 1e-3 else Matrix.Identity(3)
    level_sh = float(spec.get("level_shoulders", 0.0))
    level_cl = float(spec.get("level_clavicles", 0.0))
    spine_pitch = float(spec.get("spine_pitch_deg", 0.0))
    head_pitch = float(spec.get("head_pitch_deg", 0.0))
    head_yaw = float(spec.get("head_yaw_deg", 0.0))
    breath_chest = float(spec.get("breath_chest_deg", 0.0))
    leg_bend = float(spec.get("leg_bend_deg", 0.0))
    leg_spread = float(spec.get("leg_spread_deg", 0.0))
    two_hand_cm = spec.get("two_handed_grip_offset_cm", None)
    left_fist_scale = float(spec.get("left_fist_scale", 0.48))
    weapon_rot_ue = ue_euler_to_bl_rot3(*spec.get("weapon_r_ue", (-130.0, 10.0, 0.0)))
    pel_rest = arm.data.bones["pelvis"].matrix_local.to_3x3().normalized()

    def bone_world_delta(bname: str) -> Matrix:
        brest = arm.data.bones[bname].matrix_local.to_3x3().normalized()
        return arm.pose.bones[bname].matrix.to_3x3().normalized() @ brest.transposed()

    # Sample every frame from Rodin's native UE5 action
    sampled_world: list[tuple[Vector, dict[str, Quaternion]]] = []
    scene = bpy.context.scene
    set_action(arm, src_act)
    for fi_idx, f_float in enumerate(raw_seq):
        f_int = int(math.floor(f_float))
        f_sub = float(f_float - f_int)
        scene.frame_set(f_int, subframe=f_sub)
        bpy.context.view_layer.update()

        # 1. Optional facing/contrapposto yaw adjustment on pelvis world rotation & translation
        if abs(yaw_deg) > 1e-3:
            pel_pb = arm.pose.bones["pelvis"]
            pel_w = bone_world_delta("pelvis")
            set_bone_world_delta(arm, "pelvis", r_yaw @ pel_w, blend=1.0)
            loc_w = pel_rest @ pel_pb.location
            pel_pb.location = pel_rest.transposed() @ (r_yaw @ loc_w)
            bpy.context.view_layer.update()

        # 2. Level clavicles gently while PRESERVING upperarm_l/r world orientations
        if level_cl > 1e-3:
            ua_l_w = bone_world_delta("upperarm_l")
            ua_r_w = bone_world_delta("upperarm_r")
            sp5_w = bone_world_delta("spine_05")
            for cl in ("clavicle_l", "clavicle_r"):
                set_bone_world_delta(arm, cl, sp5_w, blend=level_cl * 0.55)
            bpy.context.view_layer.update()
            set_bone_world_delta(arm, "upperarm_l", ua_l_w, blend=1.0)
            set_bone_world_delta(arm, "upperarm_r", ua_r_w, blend=1.0)
            bpy.context.view_layer.update()

        # 3. Level shoulder line (shL.z == shR.z) across spine while keeping head upright
        if level_sh > 1e-3:
            ul = arm.pose.bones["upperarm_l"].head
            ur = arm.pose.bones["upperarm_r"].head
            sh_w = max(0.10, math.hypot(ul.x - ur.x, ul.y - ur.y))
            sh_roll = math.atan2(ul.z - ur.z, sh_w)
            fix_rad = sh_roll * level_sh
            if abs(fix_rad) > 1e-4:
                for sp_bone, frac in (("spine_01", 0.45), ("spine_03", 0.35), ("spine_05", 0.20)):
                    r_fix = Matrix.Rotation(fix_rad * frac, 3, "Y")
                    set_bone_world_delta(arm, sp_bone, r_fix @ bone_world_delta(sp_bone), blend=1.0)
                    bpy.context.view_layer.update()
                set_bone_world_delta(arm, "head", Matrix.Rotation(-fix_rad, 3, "Y") @ bone_world_delta("head"), blend=1.0)
                bpy.context.view_layer.update()

        # 4. Optional spine athletic sprint/power pitch + subtle calm chest breathing + counter head pitch
        breath_wave = math.sin(2.0 * math.pi * (fi_idx / max(1, n_frames - 1))) if abs(breath_chest) > 1e-3 else 0.0
        eff_spine_pitch = spine_pitch + breath_chest * breath_wave
        if abs(eff_spine_pitch) > 1e-3:
            for sp_bone, frac in (("spine_01", 0.45), ("spine_03", 0.35), ("spine_05", 0.20)):
                set_bone_world_delta(arm, sp_bone, bone_world_delta(sp_bone) @ ue_euler_to_bl_rot3(eff_spine_pitch * frac, 0.0, 0.0), blend=1.0)
                bpy.context.view_layer.update()
            hp = (head_pitch if abs(head_pitch) > 1e-3 else -spine_pitch * 0.85) - breath_chest * breath_wave * 0.80
            set_bone_world_delta(arm, "head", bone_world_delta("head") @ ue_euler_to_bl_rot3(hp, 0.0, 0.0), blend=1.0)
            bpy.context.view_layer.update()

        # 4b. Optional counter-yaw on neck_01 + head so Dart locks eyes straight ahead in bladed combat stances!
        if abs(head_yaw) > 1e-3:
            for h_bone, frac in (("neck_01", 0.35), ("head", 0.65)):
                if h_bone in arm.pose.bones:
                    r_hy = Matrix.Rotation(math.radians(head_yaw * frac), 3, "Z")
                    set_bone_world_delta(arm, h_bone, r_hy @ bone_world_delta(h_bone), blend=1.0)
                    bpy.context.view_layer.update()

        # 5. Straighten Rodin contrapposto left/right turnout + optional wide combat leg spread & knee bend
        for side in ("l", "r"):
            th_yaw = float(spec.get(f"thigh_{side}_yaw_deg", 0.0))
            ft_yaw = float(spec.get(f"foot_{side}_yaw_deg", 0.0))
            if abs(th_yaw) > 1e-3:
                r_th = Matrix.Rotation(math.radians(th_yaw), 3, "Z")
                set_bone_world_delta(arm, f"thigh_{side}", r_th @ bone_world_delta(f"thigh_{side}"), blend=1.0)
                bpy.context.view_layer.update()
            if abs(leg_spread) > 1e-3:
                sp_sgn = -1.0 if side == "l" else 1.0
                set_bone_world_delta(arm, f"thigh_{side}", bone_world_delta(f"thigh_{side}") @ ue_euler_to_bl_rot3(0.0, sp_sgn * leg_spread, 0.0), blend=1.0)
                bpy.context.view_layer.update()
                set_bone_world_delta(arm, f"foot_{side}", bone_world_delta(f"foot_{side}") @ ue_euler_to_bl_rot3(0.0, -sp_sgn * leg_spread, 0.0), blend=1.0)
                bpy.context.view_layer.update()
            if abs(leg_bend) > 1e-3:
                set_bone_world_delta(arm, f"thigh_{side}", bone_world_delta(f"thigh_{side}") @ ue_euler_to_bl_rot3(leg_bend, 0.0, 0.0), blend=1.0)
                bpy.context.view_layer.update()
                set_bone_world_delta(arm, f"calf_{side}", bone_world_delta(f"calf_{side}") @ ue_euler_to_bl_rot3(-2.0 * leg_bend, 0.0, 0.0), blend=1.0)
                bpy.context.view_layer.update()
                set_bone_world_delta(arm, f"foot_{side}", bone_world_delta(f"foot_{side}") @ ue_euler_to_bl_rot3(leg_bend, 0.0, 0.0), blend=1.0)
                bpy.context.view_layer.update()
            if abs(ft_yaw) > 1e-3:
                r_ft = Matrix.Rotation(math.radians(ft_yaw), 3, "Z")
                set_bone_world_delta(arm, f"foot_{side}", r_ft @ bone_world_delta(f"foot_{side}"), blend=1.0)
                bpy.context.view_layer.update()

        # 6. Smooth right/left arm posture overrides (keeps organic Rodin weight & breathing!)
        for side, arm_key in (("l", "left_arm_override"), ("r", "right_arm_override")):
            arm_ov = spec.get(arm_key)
            if arm_ov is None:
                continue
            alpha = float(arm_ov.get("blend", 0.88))
            acc = bone_world_delta("spine_05")
            for bprefix in ("upperarm", "lowerarm", "hand"):
                bname = f"{bprefix}_{side}"
                if bname in arm_ov:
                    acc = acc @ ue_euler_to_bl_rot3(*arm_ov[bname])
                    set_bone_world_delta(arm, bname, acc, blend=alpha)
                    bpy.context.view_layer.update()
            for tw in (f"upperarm_twist_01_{side}", f"upperarm_twist_02_{side}", f"lowerarm_twist_01_{side}", f"lowerarm_twist_02_{side}"):
                if tw in arm.pose.bones:
                    arm.pose.bones[tw].rotation_quaternion = arm.pose.bones[tw].rotation_quaternion.slerp(Quaternion((1, 0, 0, 0)), alpha * 0.75)

        # Keep weapon_back rigidly locked to spine_03 rest offset
        if "weapon_back" in arm.pose.bones:
            arm.pose.bones["weapon_back"].rotation_quaternion = Quaternion((1.0, 0.0, 0.0, 0.0))

        # Orient weapon_r cleanly (either exact world blade direction for authentic LoD stances, or relative to hand_r)
        if "weapon_world_dir_ue" in spec:
            ux, uy, uz = spec["weapon_world_dir_ue"]
            ehx, ehy, ehz = spec.get("weapon_edge_hint_ue", (0.0, 1.0, 0.0))
            # Convert UE (+X Left, +Y Fwd, +Z Up) -> Blender (+X Left, -Y Fwd, +Z Up)
            w_y = Vector((ux, -uy, uz)).normalized()
            hint_bl = Vector((ehx, -ehy, ehz)).normalized()
            # weapon_r rest axes: X=(+1,0,0), Y=(0,0,+1)=blade tip, Z=(0,-1,0)=forward edge!
            w_z = hint_bl - w_y * hint_bl.dot(w_y)
            if w_z.length < 1e-4:
                w_z = Vector((0.0, -1.0, 0.0)) - w_y * (-w_y.y)
            w_z.normalize()
            w_x = w_y.cross(w_z).normalized()
            m_wr_tgt = Matrix((w_x, w_y, w_z)).transposed()
            b_wr_rest = arm.data.bones["weapon_r"].matrix_local.to_3x3().normalized()
            set_bone_world_delta(arm, "weapon_r", m_wr_tgt @ b_wr_rest.transposed(), blend=1.0)
        else:
            hr_rest = arm.data.bones["hand_r"].matrix_local.to_3x3().normalized()
            hr_delta = arm.pose.bones["hand_r"].matrix.to_3x3().normalized() @ hr_rest.transposed()
            set_bone_world_delta(arm, "weapon_r", hr_delta @ weapon_rot_ue, blend=1.0)
        bpy.context.view_layer.update()

        # Align right fist cylinder coaxially around weapon_r's upper leather grip before solving left hand IK!
        if spec.get("align_right_hand_grip", False):
            align_right_hand_to_weapon_grip(arm)

        # Optional exact 2-bone coaxial IK locking left hand onto the broadblade's lower leather grip!
        if two_hand_cm is not None:
            pole_bl = spec.get("left_elbow_pole_bl", (0.80, 0.28, -0.52))
            solve_left_arm_two_handed_grip_ik(arm, grip_offset_m=float(two_hand_cm) * 0.01, pole_bl=pole_bl)

        # 7. Finger grip curls (battle sword fist + guard/two-handed grip curl, or natural hero semi-curl in Field)
        if spec.get("curl_right_fist", True):
            apply_curled_right_fist(arm, scale=1.0)
            if spec.get("curl_left_guard", False):
                apply_curled_left_guard_hand(arm, scale=left_fist_scale)
            bpy.context.view_layer.update()
        elif spec.get("curl_natural_hands", False):
            apply_curled_right_fist(arm, scale=0.35)
            apply_curled_left_guard_hand(arm, scale=0.35)
            bpy.context.view_layer.update()

        # Snapshot world-space pelvis delta (meters) + all bone local quaternions
        pel_world_m = pel_rest @ arm.pose.bones["pelvis"].location
        rots = {pb.name: pb.rotation_quaternion.copy().normalized() for pb in arm.pose.bones}
        sampled_world.append((pel_world_m, rots))

    # Post-process pelvis XY centering & vertical bounce shaping in world meters
    anchor_xy = (sampled_world[0][0].x, sampled_world[0][0].y) if spec.get("xy_anchor") == "start" else (
        sum(pw.x for pw, _ in sampled_world) / len(sampled_world),
        sum(pw.y for pw, _ in sampled_world) / len(sampled_world),
    )
    mean_z = sum(pw.z for pw, _ in sampled_world) / len(sampled_world)
    zero_xy = bool(spec.get("zero_xy_drift", False))
    xy_scale = float(spec.get("xy_scale", 1.0))
    z_amp_scale = float(spec.get("z_amp_scale", 1.0))
    z_off_m = float(spec.get("z_offset_cm", 0.0)) * 0.01

    sampled: list[tuple[Vector, dict[str, Quaternion]]] = []
    for fi, (pw, rots) in enumerate(sampled_world):
        if zero_xy:
            nx = (pw.x - anchor_xy[0]) * xy_scale
            ny = (pw.y - anchor_xy[1]) * xy_scale
        else:
            nx, ny = pw.x, pw.y
        nz = mean_z + (pw.z - mean_z) * z_amp_scale + z_off_m
        if spec.get("pin_end_xy", False) and (fi == 0 or fi == len(sampled_world) - 1):
            nx, ny = 0.0, 0.0
        sampled.append((pel_rest.transposed() @ Vector((nx, ny, nz)), rots))

    # Seamless multi-frame smoothstep residual loop closure (preserves natural bounce while guaranteeing 0.0 cm seam!)
    if spec.get("loop", False) and len(sampled) >= 8:
        loc0, rot0 = sampled[0]
        loc_end, rot_end = sampled[-1]
        delta_loc = loc0 - loc_end
        delta_rot: dict[str, Quaternion] = {}
        for bn, q_end in rot_end.items():
            q0 = rot0[bn]
            if q_end.dot(q0) < 0.0:
                q0 = -q0
            delta_rot[bn] = (q_end.inverted() @ q0).normalized()
        k_blend = min(14, max(8, len(sampled) // 4))
        start_idx = len(sampled) - k_blend
        q_ident = Quaternion((1.0, 0.0, 0.0, 0.0))
        for idx in range(start_idx, len(sampled)):
            t = (idx - start_idx) / max(1, k_blend - 1)
            w_close = t * t * (3.0 - 2.0 * t)
            loc_i, rot_i = sampled[idx]
            new_loc = loc_i + delta_loc * w_close
            new_rot = {}
            for bn, q in rot_i.items():
                dq = q_ident.slerp(delta_rot[bn], w_close)
                new_rot[bn] = (q @ dq).normalized()
            sampled[idx] = (new_loc, new_rot)

    # Ensure quaternion sign continuity across frames
    for i in range(1, len(sampled)):
        prev_r = sampled[i - 1][1]
        cur_r = sampled[i][1]
        for bn in cur_r:
            if cur_r[bn].dot(prev_r[bn]) < 0.0:
                cur_r[bn] = -cur_r[bn]

    # Write keyframes onto out_act (frames 0..n_frames-1 at 30 fps so glTF times[0] == 0.0)
    set_action(arm, out_act)
    for fi, (pel_loc, rots) in enumerate(sampled):
        frame = fi
        arm.pose.bones["pelvis"].location = pel_loc
        for bn, q in rots.items():
            arm.pose.bones[bn].rotation_quaternion = q
        keyframe_all_pose_bones(arm, frame)

    log(f"baked native UE5 mocap Anim_{cue:16s} <- {spec['source']} ({n_frames} frames, {(n_frames-1)/30.0:.2f}s)")
    return out_act


def _smoothstep(edge0: float, edge1: float, x: float) -> float:
    t = max(0.0, min(1.0, (x - edge0) / max(1e-6, edge1 - edge0)))
    return t * t * (3.0 - 2.0 * t)


def build_field_idle_fidget_action(
    arm: bpy.types.Object,
    field_idle_act: bpy.types.Action,
) -> bpy.types.Action:
    """Authors ~3.2s one-shot Anim_FieldIdleFidget starting/ending seamlessly on Anim_FieldIdle frame 0.

    Mid-clip choreography: shifts weight onto left hip, rests left armored hand on hip, taps right boot
    impatiently twice on the ground, glances eagerly left and right, then returns cleanly to FieldIdle@0.
    """
    n_frames = 97  # 3.20s at 30 fps
    scene = bpy.context.scene
    set_action(arm, field_idle_act)
    scene.frame_set(int(round(field_idle_act.frame_range[0])))
    bpy.context.view_layer.update()

    base_pel_loc = arm.pose.bones["pelvis"].location.copy()
    base_rots = {pb.name: pb.rotation_quaternion.copy().normalized() for pb in arm.pose.bones}
    pel_rest = arm.data.bones["pelvis"].matrix_local.to_3x3().normalized()

    def bone_world_delta(bname: str) -> Matrix:
        brest = arm.data.bones[bname].matrix_local.to_3x3().normalized()
        return arm.pose.bones[bname].matrix.to_3x3().normalized() @ brest.transposed()

    out_act = bpy.data.actions.new(name="Anim_FieldIdleFidget")
    out_act.use_fake_user = True
    set_action(arm, out_act)

    glance_keys = [
        (0.00, 0.0), (0.18, 0.0), (0.31, 24.0), (0.43, 20.0),
        (0.57, -26.0), (0.69, -22.0), (0.83, 0.0), (1.00, 0.0),
    ]

    def interp_scalar(keys: list[tuple[float, float]], u: float) -> float:
        for i in range(len(keys) - 1):
            t0, v0 = keys[i]
            t1, v1 = keys[i + 1]
            if t0 <= u <= t1:
                return v0 + (v1 - v0) * _smoothstep(t0, t1, u)
        return keys[-1][1]

    def boot_tap_pulse(u: float) -> float:
        # Two crisp lift-and-tap pulses peaking at u=0.31 and u=0.55
        p = 0.0
        for t_start, t_peak, t_end in ((0.24, 0.31, 0.39), (0.48, 0.55, 0.63)):
            if t_start <= u <= t_peak:
                p = max(p, _smoothstep(t_start, t_peak, u))
            elif t_peak < u <= t_end:
                p = max(p, 1.0 - _smoothstep(t_peak, t_end, u))
        return p

    prev_rots: dict[str, Quaternion] = {}
    for fi in range(n_frames):
        u = fi / (n_frames - 1)
        frame = fi

        # Reset strictly to FieldIdle frame 0 base pose
        arm.pose.bones["pelvis"].location = base_pel_loc.copy()
        for bn, q in base_rots.items():
            arm.pose.bones[bn].rotation_quaternion = q.copy()
        bpy.context.view_layer.update()

        w_pose = _smoothstep(0.02, 0.16, u) * (1.0 - _smoothstep(0.80, 0.98, u))
        tap = boot_tap_pulse(u) * w_pose
        head_yaw = interp_scalar(glance_keys, u) * w_pose

        if w_pose > 1e-4:
            # 1. Confident weight shift onto left hip (+X UE) keeping planted left boot grounded above z=0
            pel_shift_bl = Vector((0.030 * w_pose, 0.0, 0.002 * w_pose))
            arm.pose.bones["pelvis"].location = base_pel_loc + pel_rest.transposed() @ pel_shift_bl
            set_bone_world_delta(arm, "pelvis", bone_world_delta("pelvis") @ ue_euler_to_bl_rot3(0.0, -4.5 * w_pose, -7.0 * w_pose), blend=1.0)
            bpy.context.view_layer.update()

            # Counter-balance torso upright + subtle chest turn
            set_bone_world_delta(arm, "spine_01", bone_world_delta("spine_01") @ ue_euler_to_bl_rot3(0.0, 4.0 * w_pose, 5.0 * w_pose), blend=1.0)
            bpy.context.view_layer.update()

            # 2. Eager left & right head glance
            set_bone_world_delta(arm, "neck_01", bone_world_delta("neck_01") @ ue_euler_to_bl_rot3(-2.0 * w_pose, 0.0, head_yaw * 0.35), blend=1.0)
            bpy.context.view_layer.update()
            set_bone_world_delta(arm, "head", bone_world_delta("head") @ ue_euler_to_bl_rot3(-3.0 * w_pose, 0.0, head_yaw * 0.65), blend=1.0)
            bpy.context.view_layer.update()

            # 3. Left armored hand resting confidently on left hip; right arm stays naturally relaxed at side (zero A-pose stick-out!)
            sp5 = bone_world_delta("spine_05")
            acc_l = sp5 @ ue_euler_to_bl_rot3(-18.0, -8.0, 14.0)
            set_bone_world_delta(arm, "upperarm_l", acc_l, blend=w_pose * 0.90)
            bpy.context.view_layer.update()
            acc_l = bone_world_delta("upperarm_l") @ ue_euler_to_bl_rot3(72.0, 0.0, 56.0)
            set_bone_world_delta(arm, "lowerarm_l", acc_l, blend=w_pose * 0.90)
            bpy.context.view_layer.update()
            acc_l = bone_world_delta("lowerarm_l") @ ue_euler_to_bl_rot3(0.0, 18.0, -10.0)
            set_bone_world_delta(arm, "hand_l", acc_l, blend=w_pose * 0.88)
            bpy.context.view_layer.update()

            # 4. Two impatient right-boot taps (thigh + knee + ankle lift & tap!)
            r_hip_lift = 3.0 * w_pose + 10.0 * tap
            r_knee_bend = -6.0 * w_pose - 20.0 * tap
            r_ankle_flex = 3.0 * w_pose + 24.0 * tap
            set_bone_world_delta(arm, "thigh_r", bone_world_delta("thigh_r") @ ue_euler_to_bl_rot3(r_hip_lift, 0.0, 0.0), blend=1.0)
            bpy.context.view_layer.update()
            set_bone_world_delta(arm, "calf_r", bone_world_delta("calf_r") @ ue_euler_to_bl_rot3(r_knee_bend, 0.0, 0.0), blend=1.0)
            bpy.context.view_layer.update()
            set_bone_world_delta(arm, "foot_r", bone_world_delta("foot_r") @ ue_euler_to_bl_rot3(r_ankle_flex, 0.0, 0.0), blend=1.0)
            bpy.context.view_layer.update()

        if "weapon_back" in arm.pose.bones:
            arm.pose.bones["weapon_back"].rotation_quaternion = Quaternion((1.0, 0.0, 0.0, 0.0))

        for pb in arm.pose.bones:
            q = pb.rotation_quaternion.normalized()
            if pb.name in prev_rots and q.dot(prev_rots[pb.name]) < 0.0:
                q = -q
            pb.rotation_quaternion = q
            prev_rots[pb.name] = q.copy()

        keyframe_all_pose_bones(arm, frame)

    log(f"authored Anim_FieldIdleFidget ({n_frames} frames, {(n_frames - 1) / 30.0:.2f}s)")
    return out_act


def build_combat_action_on_ue5(arm: bpy.types.Object, cue: str) -> bpy.types.Action:
    """Authors beat-synced JRPG combat clips (SlashA/B, StrikeFinisher, DefendLoop, etc.) natively on the 90-bone UE5 rig."""
    rest_pelvis_z_cm = float(arm.data.bones["pelvis"].head_local.z * 100.0)
    duration, rot_tracks, pelvis_offset_keys = sbs.build_clip_tracks(cue, "Dart", rest_pelvis_z_cm)
    num_frames = max(2, int(round(duration * 30.0)) + 1)

    # Map synth_battle_skeletal's 21-bone tracks smoothly onto UE5 Manny's 90-bone chain
    # (distributing spine bend across spine_01..spine_05 for silky organic torso curvature!)
    out_act = bpy.data.actions.new(name=f"Anim_{cue}")
    out_act.use_fake_user = True
    set_action(arm, out_act)

    pel_rest = arm.data.bones["pelvis"].matrix_local.to_3x3().normalized()

    # Ordered parent-before-child traversal for clean world-delta application
    ue5_spine_weights = [
        ("spine_01", "spine_01", 0.34),
        ("spine_02", "spine_01", 0.33),
        ("spine_03", "spine_01", 0.33),
        ("spine_04", "spine_02", 0.50),
        ("spine_05", "spine_02", 0.50),
    ]

    prev_rots: dict[str, Quaternion] = {}
    for fi in range(num_frames):
        u = fi / (num_frames - 1)
        frame = fi
        for pb in arm.pose.bones:
            pb.location = (0.0, 0.0, 0.0)
            pb.rotation_quaternion = (1.0, 0.0, 0.0, 0.0)
            pb.scale = (1.0, 1.0, 1.0)

        # Pelvis world delta & translation offset (UE cm -> Blender meters: x, -y, z)
        w_deltas: dict[str, Matrix] = {}
        pel_e = sbs._pose_value(rot_tracks["pelvis"], u) if "pelvis" in rot_tracks else (0.0, 0.0, 0.0)
        w_deltas["pelvis"] = ue_euler_to_bl_rot3(*pel_e)
        set_bone_world_delta(arm, "pelvis", w_deltas["pelvis"])
        if pelvis_offset_keys is not None:
            ox, oy, oz = sbs._pose_value(pelvis_offset_keys, u)
            off_bl = Vector((ox * 0.01, -oy * 0.01, oz * 0.01))
            arm.pose.bones["pelvis"].location = pel_rest.transposed() @ off_bl
        bpy.context.view_layer.update()

        # Spine chain (smooth curvature across spine_01..05)
        acc_sp = w_deltas["pelvis"]
        for s_bone, src_key, frac in ue5_spine_weights:
            e = sbs._pose_value(rot_tracks[src_key], u) if src_key in rot_tracks else (0.0, 0.0, 0.0)
            acc_sp = acc_sp @ ue_euler_to_bl_rot3(e[0] * frac, e[1] * frac, e[2] * frac)
            w_deltas[s_bone] = acc_sp
            set_bone_world_delta(arm, s_bone, acc_sp)
            bpy.context.view_layer.update()

        # Neck + Head
        head_e = sbs._pose_value(rot_tracks["head"], u) if "head" in rot_tracks else (0.0, 0.0, 0.0)
        w_n1 = acc_sp @ ue_euler_to_bl_rot3(head_e[0] * 0.35, head_e[1] * 0.35, head_e[2] * 0.35)
        set_bone_world_delta(arm, "neck_01", w_n1)
        bpy.context.view_layer.update()
        w_hd = acc_sp @ ue_euler_to_bl_rot3(*head_e)
        set_bone_world_delta(arm, "head", w_hd)
        bpy.context.view_layer.update()

        # Left & Right Arms (24% clavicle follow for athletic pauldron/deltoid sweep + natural left guard semi-curl!)
        for side in ("l", "r"):
            ua = f"upperarm_{side}"
            la = f"lowerarm_{side}"
            ha = f"hand_{side}"
            ue_u = sbs._pose_value(rot_tracks[ua], u) if ua in rot_tracks else (0.0, 0.0, 0.0)
            ue_l = sbs._pose_value(rot_tracks[la], u) if la in rot_tracks else (0.0, 0.0, 0.0)
            ue_h = sbs._pose_value(rot_tracks[ha], u) if ha in rot_tracks else (0.0, 0.0, 0.0)
            w_cl = acc_sp @ ue_euler_to_bl_rot3(ue_u[0] * 0.24, ue_u[1] * 0.24, ue_u[2] * 0.24)
            set_bone_world_delta(arm, f"clavicle_{side}", w_cl)
            bpy.context.view_layer.update()
            w_ua = acc_sp @ ue_euler_to_bl_rot3(*ue_u)
            set_bone_world_delta(arm, ua, w_ua)
            bpy.context.view_layer.update()
            w_la = w_ua @ ue_euler_to_bl_rot3(*ue_l)
            set_bone_world_delta(arm, la, w_la)
            bpy.context.view_layer.update()
            w_ha = w_la @ ue_euler_to_bl_rot3(*ue_h)
            set_bone_world_delta(arm, ha, w_ha)
            bpy.context.view_layer.update()

        # Curl right-hand fingers snugly around broadblade + left guard fingers naturally + set weapon_r!
        apply_curled_right_fist(arm, scale=1.0)
        apply_curled_left_guard_hand(arm, scale=0.45)
        bpy.context.view_layer.update()
        we_e = sbs._pose_value(rot_tracks["weapon_r"], u) if "weapon_r" in rot_tracks else (-84.0, 0.0, 0.0)
        hr_rest = arm.data.bones["hand_r"].matrix_local.to_3x3().normalized()
        hr_delta = arm.pose.bones["hand_r"].matrix.to_3x3().normalized() @ hr_rest.transposed()
        set_bone_world_delta(arm, "weapon_r", hr_delta @ ue_euler_to_bl_rot3(*we_e))
        bpy.context.view_layer.update()

        # Legs (thigh, calf, foot) — clean symmetrical 40-deg A-pose rig (ZERO legacy left-foot contrapposto twists!)
        for side in ("l", "r"):
            th, ca, ft = f"thigh_{side}", f"calf_{side}", f"foot_{side}"
            et = sbs._pose_value(rot_tracks[th], u) if th in rot_tracks else (0.0, 0.0, 0.0)
            ec = sbs._pose_value(rot_tracks[ca], u) if ca in rot_tracks else (0.0, 0.0, 0.0)
            ef = sbs._pose_value(rot_tracks[ft], u) if ft in rot_tracks else (0.0, 0.0, 0.0)
            w_th = w_deltas["pelvis"] @ ue_euler_to_bl_rot3(*et)
            set_bone_world_delta(arm, th, w_th)
            bpy.context.view_layer.update()
            w_ca = w_th @ ue_euler_to_bl_rot3(*ec)
            set_bone_world_delta(arm, ca, w_ca)
            bpy.context.view_layer.update()
            w_ft = w_ca @ ue_euler_to_bl_rot3(*ef)
            set_bone_world_delta(arm, ft, w_ft)
            bpy.context.view_layer.update()

        # Quaternion sign continuity
        for pb in arm.pose.bones:
            q = pb.rotation_quaternion.normalized()
            if pb.name in prev_rots and q.dot(prev_rots[pb.name]) < 0.0:
                q = -q
            pb.rotation_quaternion = q
            prev_rots[pb.name] = q.copy()

        keyframe_all_pose_bones(arm, frame)

    log(f"authored UE5 beat-synced Anim_{cue:16s} ({num_frames} frames, {duration:.2f}s)")
    return out_act


# ----------------------------------------------------------------------------- Step 5: Preview Rendering

def render_previews(
    arm: bpy.types.Object,
    mesh: bpy.types.Object,
    out_dir: str,
) -> None:
    os.makedirs(out_dir, exist_ok=True)
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_EEVEE_NEXT"
    scene.render.fps = 30
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"

    # Procedural HDRI studio reflection dome so forged metallic crimson armor & silver Broadblade gleam with real studio specular bands!
    world = bpy.data.worlds.new("PreviewW")
    world.use_nodes = True
    wnt = world.node_tree
    wnt.nodes.clear()
    w_out = wnt.nodes.new("ShaderNodeOutputWorld")
    w_bg = wnt.nodes.new("ShaderNodeBackground")
    w_bg.inputs["Strength"].default_value = 1.45
    w_tc = wnt.nodes.new("ShaderNodeTexCoord")
    w_sep = wnt.nodes.new("ShaderNodeSeparateXYZ")
    # Vertical sky/studio gradient: warm dark studio floor -> neutral steel horizon -> cool sky dome -> bright overhead softbox
    w_ramp = wnt.nodes.new("ShaderNodeValToRGB")
    cr = w_ramp.color_ramp
    cr.elements[0].position = 0.00; cr.elements[0].color = (0.10, 0.11, 0.14, 1.0)
    cr.elements[1].position = 0.45; cr.elements[1].color = (0.20, 0.23, 0.29, 1.0)
    e2 = cr.elements.new(0.52); e2.color = (0.95, 0.92, 0.88, 1.0)  # bright studio horizon key-strip for razor armor reflection!
    e3 = cr.elements.new(0.60); e3.color = (0.26, 0.34, 0.48, 1.0)  # crisp sky blue-slate band
    e4 = cr.elements.new(0.84); e4.color = (1.60, 1.55, 1.48, 1.0)  # bright overhead studio softbox!
    # Map Z from [-1..1] -> [0..1]
    w_map = wnt.nodes.new("ShaderNodeMapRange")
    w_map.inputs["From Min"].default_value = -1.0
    w_map.inputs["From Max"].default_value = 1.0
    w_map.inputs["To Min"].default_value = 0.0
    w_map.inputs["To Max"].default_value = 1.0
    wnt.links.new(w_tc.outputs["Generated"], w_sep.inputs["Vector"])
    wnt.links.new(w_sep.outputs["Z"], w_map.inputs["Value"])
    wnt.links.new(w_map.outputs["Result"], w_ramp.inputs["Fac"])
    wnt.links.new(w_ramp.outputs["Color"], w_bg.inputs["Color"])
    wnt.links.new(w_bg.outputs["Background"], w_out.inputs["Surface"])
    scene.world = world
    for name, e, rot in (("Key", 3.4, (48, 0, -28)), ("Fill", 1.2, (68, 0, 140)), ("Rim", 2.6, (108, 0, 172))):
        l = bpy.data.lights.new(name, "SUN"); l.energy = e
        lo = bpy.data.objects.new(name, l); lo.rotation_euler = tuple(np.radians(rot))
        scene.collection.objects.link(lo)

    bpy.ops.mesh.primitive_plane_add(size=12.0, location=(0.0, 0.0, 0.0))
    floor = bpy.context.active_object
    fmat = bpy.data.materials.new("FloorMat")
    fmat.use_nodes = True
    fmat.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.35, 0.35, 0.37, 1.0)
    fmat.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.85
    floor.data.materials.append(fmat)

    # Import Broadblade for showcase attachment
    before = set(bpy.data.objects)
    before_m = set(bpy.data.materials)
    bpy.ops.import_scene.gltf(filepath=sbs.BROADBLADE_AUTHORED_GLB)
    sword = [o for o in bpy.data.objects if o not in before and o.type == "MESH"][0]
    for sm in [m for m in bpy.data.materials if m not in before_m]:
        sm.use_nodes = True
        nt = sm.node_tree
        nt.nodes.clear()
        out = nt.nodes.new("ShaderNodeOutputMaterial")
        bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
        nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
        tdir = os.path.join(REPO, "Content/SourceArt/Weapons/Textures")
        bc = bpy.data.images.load(os.path.join(tdir, "T_Broadblade_BC.png"), check_existing=True)
        orm = bpy.data.images.load(os.path.join(tdir, "T_Broadblade_ORM.png"), check_existing=True); orm.colorspace_settings.name = "Non-Color"
        nrm = bpy.data.images.load(os.path.join(tdir, "T_Broadblade_N.png"), check_existing=True); nrm.colorspace_settings.name = "Non-Color"
        t1 = nt.nodes.new("ShaderNodeTexImage"); t1.image = bc
        t2 = nt.nodes.new("ShaderNodeTexImage"); t2.image = orm
        t3 = nt.nodes.new("ShaderNodeTexImage"); t3.image = nrm
        sep = nt.nodes.new("ShaderNodeSeparateColor")
        nm = nt.nodes.new("ShaderNodeNormalMap")
        nt.links.new(t1.outputs["Color"], bsdf.inputs["Base Color"])
        nt.links.new(t2.outputs["Color"], sep.inputs["Color"])
        nt.links.new(sep.outputs["Green"], bsdf.inputs["Roughness"])
        nt.links.new(sep.outputs["Blue"], bsdf.inputs["Metallic"])
        nt.links.new(t3.outputs["Color"], nm.inputs["Color"])
        nt.links.new(nm.outputs["Normal"], bsdf.inputs["Normal"])

    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    scene.collection.objects.link(cam)
    scene.camera = cam

    # 1. Close-up Face Render (900x1000, 85mm portrait lens on clean forward-facing FieldIdle!)
    set_action(arm, bpy.data.actions["Anim_FieldIdle"])
    scene.frame_set(15)
    bpy.context.view_layer.update()
    sword.hide_render = True
    cam.data.type = "PERSP"
    cam.data.lens = 85
    cam.location = (-0.18, -1.10, 1.67)
    cam.rotation_euler = tuple(np.radians((90, 0, -9)))
    scene.render.resolution_x, scene.render.resolution_y = 900, 1000
    scene.render.filepath = os.path.join(out_dir, "Dart_UE5_face.png")
    bpy.ops.render.render(write_still=True)

    # 2. 12-panel Full-Body + Sword Showcase (4x3 grid: Field Stand/Fidget/Walk/Run, Battle Ready + 5 Additions + Defend)
    sword.hide_render = False
    sword_local_fix = Matrix.Rotation(math.radians(-90.0), 4, "X")
    cam.data.lens = 45
    scene.render.resolution_x, scene.render.resolution_y = 520, 720
    shots = [
        ("Anim_FieldIdle", 0.25, (-0.35, -3.0, 1.02), (88, 0, -6), "weapon_back", "s1_field_idle_front"),
        ("Anim_FieldIdle", 0.25, (0.35, 3.0, 1.08), (88, 0, 174), "weapon_back", "s1_field_idle_back"),
        ("Anim_FieldIdleFidget", 0.31, (-0.95, -2.85, 1.02), (88, 0, -18), "weapon_back", "s1_field_fidget"),
        ("Anim_FieldWalk", 0.25, (-2.2, -2.4, 1.02), (88, 0, -42), "weapon_back", "s1_field_walk"),
        ("Anim_FieldRun", 0.22, (-2.8, -1.3, 1.02), (88, 0, -65), "weapon_back", "s2_field_run"),
        ("Anim_Idle", 0.30, (-0.95, -3.20, 1.18), (86, 0, -17), "weapon_r", "s2_battle_idle"),
        ("Anim_SlashSpin", 0.40, (-3.55, -2.65, 1.22), (84, 0, -52), "weapon_r", "s2_slash_spin"),
        ("Anim_SlashThrust", 0.42, (-3.9, -0.75, 1.12), (86, 0, -88), "weapon_r", "s2_slash_thrust"),
        ("Anim_SlashUppercut", 0.46, (-3.0, -3.0, 1.35), (84, 0, -42), "weapon_r", "s3_slash_uppercut"),
        ("Anim_SlashLeapSlam", 0.32, (-3.7, -3.7, 1.72), (84, 0, -42), "weapon_r", "s3_slash_leap_slam"),
        ("Anim_SlashKick", 0.44, (-3.8, -0.25, 1.12), (86, 0, -88), "weapon_r", "s3_slash_kick"),
        ("Anim_DefendLoop", 0.50, (-0.85, -3.15, 1.15), (86, 0, -15), "weapon_r", "s3_defend"),
    ]
    with tempfile.TemporaryDirectory() as tmp_dir:
        paths = []
        for act_name, u, loc, rot, attach_bone, tag in shots:
            act = bpy.data.actions[act_name]
            set_action(arm, act)
            f0, f1 = act.frame_range
            scene.frame_set(int(round(f0 + u * (f1 - f0))))
            bpy.context.view_layer.update()
            sword.matrix_world = arm.matrix_world @ arm.pose.bones[attach_bone].matrix @ sword_local_fix
            bpy.context.view_layer.update()
            cam.location = loc
            cam.rotation_euler = tuple(np.radians(rot))
            p = os.path.join(tmp_dir, f"{tag}.png")
            scene.render.filepath = p
            bpy.ops.render.render(write_still=True)
            paths.append(p)

        imgs = []
        for p in paths:
            im = bpy.data.images.load(p)
            w, h = im.size
            px = np.empty(w * h * 4, dtype=np.float32)
            im.pixels.foreach_get(px)
            imgs.append(px.reshape(h, w, 4))
            bpy.data.images.remove(im)
    row1 = np.concatenate(imgs[0:4], axis=1)
    row2 = np.concatenate(imgs[4:8], axis=1)
    row3 = np.concatenate(imgs[8:12], axis=1)
    sheet = np.concatenate([row3, row2, row1], axis=0)
    out_im = bpy.data.images.new("ue5_showcase", sheet.shape[1], sheet.shape[0], alpha=True)
    out_im.pixels.foreach_set(sheet.ravel())
    out_im.filepath_raw = os.path.join(out_dir, "Dart_UE5_showcase.png")
    out_im.file_format = "PNG"
    out_im.save()
    bpy.data.images.remove(out_im)
    # Remove preview objects before saving blend
    for o in (floor, sword, cam):
        bpy.data.objects.remove(o, do_unlink=True)
    log(f"rendered Dart_UE5_face.png and Dart_UE5_showcase.png into {out_dir}")


# ----------------------------------------------------------------------------- Main

def main() -> None:
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    ap = argparse.ArgumentParser()
    ap.add_argument("--rodin-fbx", required=True)
    ap.add_argument("--extra-rodin-fbx", action="append", default=[])
    ap.add_argument("--retarget-fbx", action="append", default=[])
    ap.add_argument("--rodin-tex-dir", required=True)
    ap.add_argument("--face-albedo", default="auto")
    ap.add_argument("--face-portrait", default=os.path.join(HERE, "Textures", "T_Dart_FacePortrait_Ref.jpg"))
    ap.add_argument("--out-dir", default=HERE)
    ap.add_argument("--preview-dir", default=os.path.join(HERE, "Previews"))
    ap.add_argument("--target-tris", type=int, default=72000)
    ap.add_argument("--reuse-textures", action="store_true")
    args = ap.parse_args(argv)
    rodin_tex_dir = resolve_rodin_tex_dir(args.rodin_tex_dir)

    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=args.rodin_fbx, automatic_bone_orientation=False)
    arm = [o for o in bpy.data.objects if o.type == "ARMATURE"][0]
    mesh = [o for o in bpy.data.objects if o.type == "MESH"][0]
    mesh.name = "SKM_Dart"
    mesh.data.name = "SKM_Dart"
    if not arm.animation_data:
        arm.animation_data_create()

    # Keep a clean high-res un-decimated copy for 4K high-to-low normal baking
    high = mesh.copy()
    high.data = mesh.data.copy()
    high.name = "DartHigh"
    high.modifiers.clear()
    high.parent = None
    bpy.context.scene.collection.objects.link(high)

    # 1. Normalize armature scale 0.01 -> 1.0 (and bake meters into low + high) and add weapon_r bone in Dart's right palm
    normalize_armature_scale_and_add_weapon_bone(arm, mesh, high)

    # 1b. Subtle symmetric 3D jawline & nose-wing sculpt match to Dart's approved portrait proportions
    refine_face_proportions_to_portrait(mesh, high)

    # 2. Face-preserving decimation to 72k tris (retaining all 52 Rodin neural skin vertex groups!)
    decimate_preserving_face(mesh, target_tris=args.target_tris)

    # 3. Assign the 6 DART_MATERIAL_SLOTS + remap front face UVs into the 942x942 crisp Face Tile
    assign_six_slots_and_remap_face_uvs(mesh, os.path.join(rodin_tex_dir, "texture_diffuse.png"))

    # 4. Build 4096² split-atlas PBR textures (BC/N/ORM)
    tex_dir = os.path.join(args.out_dir, "Textures")
    if args.reuse_textures:
        tex_paths = {k: os.path.join(tex_dir, f"T_Dart_Atlas_{k}.png") for k in ("BC", "N", "ORM")}
        log("reusing existing 4096² T_Dart_Atlas_{BC,N,ORM}.png")
    else:
        tex_paths = build_4k_split_atlas(
            mesh, high, rodin_tex_dir, args.face_albedo, tex_dir, size=4096, portrait_ref_path=args.face_portrait
        )
    bpy.data.objects.remove(high, do_unlink=True)
    wire_materials(mesh, tex_paths)

    # 5. Load any extra Rodin UE5 FBX mocap packs & 52-bone retarget FBX clips
    if args.extra_rodin_fbx:
        load_extra_rodin_actions(args.extra_rodin_fbx)
    src_actions: dict[str, bpy.types.Action] = {}
    for a in list(bpy.data.actions):
        raw_short = a.name.split("|")[-1]
        base_short = raw_short.split(".")[0] if "." in raw_short and raw_short.split(".")[-1].isdigit() else raw_short
        if base_short not in src_actions:
            src_actions[base_short] = a
    if args.retarget_fbx:
        retargeted = load_rodin_retarget_actions(arm, args.retarget_fbx)
        for k, a in retargeted.items():
            if k not in src_actions:
                src_actions[k] = a
    log(f"loaded Rodin native UE5 actions ({len(src_actions)}): {sorted(src_actions)}")

    # Build ALL 24 battle Anim_<cue> Actions + 4 Field exploration clips cleanly on the 91-bone UE5 Manny skeleton!
    final_actions: list[bpy.types.Action] = []
    for cue in sbs.DART_BATTLE_CUES:
        if cue in RODIN_NATIVE_CLIPS:
            final_actions.append(build_native_mocap_action(arm, cue, RODIN_NATIVE_CLIPS[cue], src_actions))
        else:
            final_actions.append(build_combat_action_on_ue5(arm, cue))
    field_idle_act = build_native_mocap_action(arm, "FieldIdle", RODIN_FIELD_CLIPS["FieldIdle"], src_actions)
    final_actions.append(field_idle_act)
    final_actions.append(build_field_idle_fidget_action(arm, field_idle_act))
    for field_cue in ("FieldWalk", "FieldRun"):
        final_actions.append(build_native_mocap_action(arm, field_cue, RODIN_FIELD_CLIPS[field_cue], src_actions))

    # Remove raw Rodin source actions so ONLY the 28 Anim_* clips are exported into Dart_UE5.glb!
    final_set = set(final_actions)
    for act in list(bpy.data.actions):
        if act not in final_set:
            bpy.data.actions.remove(act)

    # Push each of the 28 Anim_* actions into NLA tracks (needed for deterministic glTF multi-action export!)
    set_action(arm, None)
    for track in list(arm.animation_data.nla_tracks):
        arm.animation_data.nla_tracks.remove(track)
    for act in final_actions:
        tr = arm.animation_data.nla_tracks.new()
        tr.name = act.name
        st = tr.strips.new(act.name, int(round(act.frame_range[0])), act)
        st.name = act.name
        tr.mute = True

    # Reset to clean unit-scale rest pose before glTF export
    set_action(arm, None)
    arm.scale = (1.0, 1.0, 1.0)
    bpy.context.view_layer.update()
    assert abs(arm.scale.x - 1.0) < 1e-4, f"Expected unit arm scale, got {arm.scale}"

    # 6. Export Dart_UE5.glb (unit scale, 91 UE5 Manny bones incl. weapon_r/weapon_back, 6 slots, all 28 Anim_* clips!)
    glb_path = os.path.join(args.out_dir, "Dart_UE5.glb")
    activate(mesh, [arm])
    bpy.ops.export_scene.gltf(
        filepath=glb_path,
        export_format="GLB",
        use_selection=True,
        export_animations=True,
        export_animation_mode="ACTIONS",
        export_nla_strips=False,
        export_bake_animation=True,
        export_optimize_animation_size=False,
        export_force_sampling=True,
        export_skins=True,
        export_all_influences=False,
        export_materials="EXPORT",
        export_image_format="NONE",
        export_yup=True,
        export_apply=False,
        export_texcoords=True,
        export_normals=True,
        export_tangents=False,
        export_morph=False,
    )
    log(f"exported {glb_path} ({os.path.getsize(glb_path) / (1024*1024):.1f} MB)")

    # 7. Render crisp face portrait + 12-panel showcase
    render_previews(arm, mesh, args.preview_dir)

    # 8. Save editable Dart_UE5.blend
    for im in list(bpy.data.images):
        if im.packed_file is not None:
            bpy.data.images.remove(im)
        elif im.filepath:
            im.filepath = bpy.path.relpath(im.filepath, start=args.out_dir)
    bpy.ops.wm.save_as_mainfile(
        filepath=os.path.join(args.out_dir, "Dart_UE5.blend"),
        compress=True,
        relative_remap=True,
    )
    log("saved Dart_UE5.blend")


if __name__ == "__main__":
    main()
