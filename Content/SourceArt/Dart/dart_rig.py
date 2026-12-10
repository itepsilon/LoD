"""Skin weight computation for Dart parts on the 21-bone humanoid rig (numpy, model-space cm)."""
from __future__ import annotations

import numpy as np

import synth_battle_skeletal as sbs

REST = {k: np.asarray(v, dtype=np.float64) for k, v in sbs.build_humanoid_skeleton_ue().items()}


def _tail(bone: str) -> np.ndarray:
    chain = {
        "pelvis": "spine_01", "spine_01": "spine_02", "spine_02": "neck_01", "neck_01": "head",
        "clavicle_l": "upperarm_l", "upperarm_l": "lowerarm_l", "lowerarm_l": "hand_l",
        "clavicle_r": "upperarm_r", "upperarm_r": "lowerarm_r", "lowerarm_r": "hand_r",
        "thigh_l": "calf_l", "calf_l": "foot_l", "thigh_r": "calf_r", "calf_r": "foot_r",
    }
    if bone in chain:
        return REST[chain[bone]]
    h = REST[bone]
    if bone == "head":
        return h + np.array([0.0, 0.0, 22.0])
    if bone.startswith("hand_"):
        return h + np.array([0.0, 4.0, -17.0])
    if bone.startswith("foot_"):
        return np.array([h[0], 18.0, 2.0])
    return h + np.array([0.0, 0.0, 5.0])


SEGMENTS = {name: (REST[name], _tail(name)) for name, _ in sbs.BONE_HIERARCHY if name not in ("root", "weapon_r")}


def _seg_dist(p: np.ndarray, a: np.ndarray, b: np.ndarray) -> np.ndarray:
    ab = b - a
    t = np.clip(((p - a) @ ab) / float(ab @ ab), 0.0, 1.0)
    return np.linalg.norm(p - (a + t[:, None] * ab), axis=1)


def _smoothstep(e0: float, e1: float, x: np.ndarray) -> np.ndarray:
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def distance_weights(verts: np.ndarray, bones: tuple[str, ...], power: float = 6.0) -> np.ndarray:
    """(N, len(bones)) inverse-distance weights with left/right gating across the midline."""
    w = np.zeros((len(verts), len(bones)))
    for j, b in enumerate(bones):
        d = np.maximum(_seg_dist(verts, *SEGMENTS[b]), 0.5)
        wj = d ** -power
        if b.endswith("_l"):
            wj *= _smoothstep(-3.0, 3.0, verts[:, 0])
        elif b.endswith("_r"):
            wj *= _smoothstep(-3.0, 3.0, -verts[:, 0])
        w[:, j] = wj
    w /= np.maximum(w.sum(axis=1, keepdims=True), 1e-30)
    return w


def head_weights(verts: np.ndarray) -> tuple[tuple[str, ...], np.ndarray]:
    """Skull/face rigid to head along a jaw-line plane; neck blends to neck_01 and spine_02."""
    y, z = verts[:, 1], verts[:, 2]
    head = _smoothstep(-1.2, 1.2, z - (160.0 - 0.5 * y))
    spine = 1.0 - _smoothstep(147.0, 151.0, z)
    neck = np.clip(1.0 - head - spine, 0.0, 1.0)
    w = np.stack([head, neck, spine], axis=1)
    w /= np.maximum(w.sum(axis=1, keepdims=True), 1e-9)
    return ("head", "neck_01", "spine_02"), w


def smooth_weights(w: np.ndarray, edges: np.ndarray, iterations: int = 3) -> np.ndarray:
    if len(edges) == 0 or iterations <= 0:
        return w
    n = len(w)
    e = np.concatenate([edges, edges[:, ::-1]])
    deg = np.bincount(e[:, 0], minlength=n).astype(np.float64)
    for _ in range(iterations):
        acc = np.zeros_like(w)
        np.add.at(acc, e[:, 0], w[e[:, 1]])
        avg = acc / np.maximum(deg, 1.0)[:, None]
        has = deg > 0
        w = np.where(has[:, None], 0.5 * w + 0.5 * avg, w)
    return w


def limit_and_normalize(w: np.ndarray, max_influences: int = 4, min_weight: float = 0.01) -> np.ndarray:
    w = w.copy()
    if w.shape[1] > max_influences:
        drop = np.argsort(w, axis=1)[:, :-max_influences]
        np.put_along_axis(w, drop, 0.0, axis=1)
    w[w < min_weight] = 0.0
    s = w.sum(axis=1, keepdims=True)
    return w / np.maximum(s, 1e-12)


def compute_part_weights(part_name: str, bones: tuple[str, ...], rigid: dict[str, float] | None,
                         verts: np.ndarray, edges: np.ndarray) -> tuple[tuple[str, ...], np.ndarray]:
    if rigid:
        names = tuple(rigid.keys())
        w = np.tile(np.array([rigid[n] for n in names], dtype=np.float64), (len(verts), 1))
        return names, w / w.sum(axis=1, keepdims=True)
    if part_name == "Head":
        names, w = head_weights(verts)
        return names, limit_and_normalize(smooth_weights(w, edges, 2))
    w = distance_weights(verts, bones)
    return bones, limit_and_normalize(smooth_weights(w, edges, 3))
