"""Signed-distance-field sculpting toolkit (numpy) used by build_dart.py.

All coordinates are "model space" centimeters: +X = character left, +Y = forward, +Z = up
(identical to the UE mesh space used by synth_battle_skeletal). Negative distance = inside.
"""
from __future__ import annotations

import math
from typing import Callable, Sequence

import numpy as np

Vec = Sequence[float]
Coords = tuple[np.ndarray, np.ndarray, np.ndarray]
SdfFn = Callable[[Coords], np.ndarray]


# ----------------------------------------------------------------------------- vector helpers

def v3(x: Vec) -> np.ndarray:
    return np.asarray(x, dtype=np.float64)


def normalize(x: Vec) -> np.ndarray:
    a = v3(x)
    n = float(np.linalg.norm(a))
    return a / n if n > 1e-12 else a


def frame_from_axis(w: Vec, up_hint: Vec = (0.0, 1.0, 0.0)) -> np.ndarray:
    """Orthonormal rows (u, v, w) with w = normalized axis."""
    w_n = normalize(w)
    hint = v3(up_hint)
    if abs(float(np.dot(hint, w_n))) > 0.95:
        hint = v3((1.0, 0.0, 0.0)) if abs(w_n[0]) < 0.9 else v3((0.0, 0.0, 1.0))
    u = normalize(np.cross(hint, w_n))
    v = np.cross(w_n, u)
    return np.stack([u, v, w_n])


def rot_axes(rx: float = 0.0, ry: float = 0.0, rz: float = 0.0) -> np.ndarray:
    """Rows = local axes after XYZ-euler rotation (degrees)."""
    ax, ay, az = (math.radians(a) for a in (rx, ry, rz))
    cx, sx, cy, sy, cz, sz = math.cos(ax), math.sin(ax), math.cos(ay), math.sin(ay), math.cos(az), math.sin(az)
    mx = np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]])
    my = np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]])
    mz = np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]])
    m = mz @ my @ mx
    return m.T  # rows are rotated basis vectors


def _local(p: Coords, c: np.ndarray, axes: np.ndarray | None) -> Coords:
    x, y, z = p[0] - c[0], p[1] - c[1], p[2] - c[2]
    if axes is None:
        return x, y, z
    return (
        x * axes[0, 0] + y * axes[0, 1] + z * axes[0, 2],
        x * axes[1, 0] + y * axes[1, 1] + z * axes[1, 2],
        x * axes[2, 0] + y * axes[2, 1] + z * axes[2, 2],
    )


# ----------------------------------------------------------------------------- primitives

class Prim:
    """An SDF closure with a conservative world-space bounding box."""

    def __init__(self, fn: SdfFn, bmin: Vec, bmax: Vec) -> None:
        self.fn = fn
        self.bmin = v3(bmin)
        self.bmax = v3(bmax)

    def __call__(self, p: Coords) -> np.ndarray:
        return self.fn(p)


def _bounds_sphere(c: np.ndarray, r: float) -> tuple[np.ndarray, np.ndarray]:
    return c - r, c + r


def sphere(c: Vec, r: float) -> Prim:
    cc = v3(c)
    return Prim(lambda p: np.sqrt((p[0] - cc[0]) ** 2 + (p[1] - cc[1]) ** 2 + (p[2] - cc[2]) ** 2) - r,
                *_bounds_sphere(cc, r))


def ellipsoid(c: Vec, radii: Vec, axes: np.ndarray | None = None) -> Prim:
    cc, rr = v3(c), v3(radii)

    def fn(p: Coords) -> np.ndarray:
        x, y, z = _local(p, cc, axes)
        k0 = np.sqrt((x / rr[0]) ** 2 + (y / rr[1]) ** 2 + (z / rr[2]) ** 2)
        k1 = np.sqrt((x / rr[0] ** 2) ** 2 + (y / rr[1] ** 2) ** 2 + (z / rr[2] ** 2) ** 2)
        return k0 * (k0 - 1.0) / np.maximum(k1, 1e-9)

    return Prim(fn, *_bounds_sphere(cc, float(rr.max())))


def round_cone(a: Vec, b: Vec, ra: float, rb: float) -> Prim:
    """Tapered capsule from a (radius ra) to b (radius rb)."""
    aa, bb = v3(a), v3(b)
    ba = bb - aa
    l2 = float(np.dot(ba, ba))
    rr = ra - rb
    a2 = l2 - rr * rr
    il2 = 1.0 / l2

    def fn(p: Coords) -> np.ndarray:
        px, py, pz = p[0] - aa[0], p[1] - aa[1], p[2] - aa[2]
        y = px * ba[0] + py * ba[1] + pz * ba[2]
        z = y - l2
        qx, qy, qz = px * l2 - ba[0] * y, py * l2 - ba[1] * y, pz * l2 - ba[2] * y
        x2 = qx * qx + qy * qy + qz * qz
        y2 = y * y * l2
        z2 = z * z * l2
        k = math.copysign(1.0, rr) * rr * rr * x2
        d_tip = np.sqrt(x2 + z2) * il2 - rb
        d_base = np.sqrt(x2 + y2) * il2 - ra
        d_side = (np.sqrt(np.maximum(x2 * a2 * il2, 0.0)) + y * rr) * il2 - ra
        return np.where(np.sign(z) * a2 * z2 > k, d_tip, np.where(np.sign(y) * a2 * y2 < k, d_base, d_side))

    r = max(ra, rb)
    return Prim(fn, np.minimum(aa, bb) - r, np.maximum(aa, bb) + r)


def flat_cone(a: Vec, b: Vec, ra: float, rb: float, flat_normal: Vec, flat: float = 0.55) -> Prim:
    """Round cone squashed along `flat_normal` (blade-like hair clump / strap)."""
    base = round_cone(a, b, ra, rb)
    aa, nn = v3(a), normalize(flat_normal)
    stretch = 1.0 / flat

    def fn(p: Coords) -> np.ndarray:
        h = (p[0] - aa[0]) * nn[0] + (p[1] - aa[1]) * nn[1] + (p[2] - aa[2]) * nn[2]
        e = h * (stretch - 1.0)
        q = (p[0] + e * nn[0], p[1] + e * nn[1], p[2] + e * nn[2])
        return base.fn(q) * flat

    return Prim(fn, base.bmin, base.bmax)


def capsule(a: Vec, b: Vec, r: float) -> Prim:
    return round_cone(a, b, r, r * 0.9999)


def box(c: Vec, half: Vec, axes: np.ndarray | None = None, rounding: float = 0.0) -> Prim:
    cc, hh = v3(c), v3(half) - rounding

    def fn(p: Coords) -> np.ndarray:
        x, y, z = _local(p, cc, axes)
        qx, qy, qz = np.abs(x) - hh[0], np.abs(y) - hh[1], np.abs(z) - hh[2]
        outside = np.sqrt(np.maximum(qx, 0) ** 2 + np.maximum(qy, 0) ** 2 + np.maximum(qz, 0) ** 2)
        inside = np.minimum(np.maximum(qx, np.maximum(qy, qz)), 0.0)
        return outside + inside - rounding

    r = float(np.linalg.norm(v3(half)))
    return Prim(fn, cc - r, cc + r)


def ring(c: Vec, radius: float, half_width: float, half_height: float, axes: np.ndarray | None = None,
         rx_scale: float = 1.0, ry_scale: float = 1.0) -> Prim:
    """Flat band (rectangular cross-section torus) around local Z; elliptical via rx/ry scale."""
    cc = v3(c)

    def fn(p: Coords) -> np.ndarray:
        x, y, z = _local(p, cc, axes)
        rad = np.sqrt((x / rx_scale) ** 2 + (y / ry_scale) ** 2)
        qx = np.abs(rad - radius) - half_width
        qz = np.abs(z) - half_height
        return np.sqrt(np.maximum(qx, 0) ** 2 + np.maximum(qz, 0) ** 2) + np.minimum(np.maximum(qx, qz), 0.0)

    r = radius * max(rx_scale, ry_scale) + half_width + half_height
    return Prim(fn, cc - r, cc + r)


def torus(c: Vec, major: float, minor: float, axes: np.ndarray | None = None) -> Prim:
    cc = v3(c)

    def fn(p: Coords) -> np.ndarray:
        x, y, z = _local(p, cc, axes)
        q = np.sqrt(x * x + y * y) - major
        return np.sqrt(q * q + z * z) - minor

    r = major + minor
    return Prim(fn, cc - r, cc + r)


def octahedron(c: Vec, radii: Vec, axes: np.ndarray | None = None) -> Prim:
    """Faceted diamond (scaled octahedron bound)."""
    cc, rr = v3(c), v3(radii)
    scale = float(rr.min())

    def fn(p: Coords) -> np.ndarray:
        x, y, z = _local(p, cc, axes)
        return (np.abs(x) / rr[0] + np.abs(y) / rr[1] + np.abs(z) / rr[2] - 1.0) * scale * 0.577

    return Prim(fn, cc - rr.max(), cc + rr.max())


def half_space(point: Vec, normal: Vec) -> SdfFn:
    """Distance to plane; negative on the side opposite to `normal` (i.e. keeps -normal side)."""
    pp, nn = v3(point), normalize(normal)
    return lambda p: (p[0] - pp[0]) * nn[0] + (p[1] - pp[1]) * nn[1] + (p[2] - pp[2]) * nn[2]


# ----------------------------------------------------------------------------- boolean ops

def smin(a: np.ndarray, b: np.ndarray, k: float) -> np.ndarray:
    if k <= 0.0:
        return np.minimum(a, b)
    h = np.clip(0.5 + 0.5 * (b - a) / k, 0.0, 1.0)
    return b + (a - b) * h - k * h * (1.0 - h)


def smax(a: np.ndarray, b: np.ndarray, k: float) -> np.ndarray:
    return -smin(-a, -b, k)


# ----------------------------------------------------------------------------- grid field

class Field:
    """Dense SDF grid over an axis-aligned box. Primitives are composited inside local windows."""

    def __init__(self, lo: Vec, hi: Vec, res: float) -> None:
        self.lo = v3(lo)
        self.res = float(res)
        self.shape = tuple(int(math.ceil((h - l) / res)) + 1 for l, h in zip(self.lo, v3(hi)))
        self.d = np.full(self.shape, 1.0e3, dtype=np.float32)

    def empty_like(self) -> "Field":
        other = Field.__new__(Field)
        other.lo, other.res, other.shape = self.lo.copy(), self.res, self.shape
        other.d = np.full(self.shape, 1.0e3, dtype=np.float32)
        return other

    def merge_min(self, other: "Field") -> "Field":
        self.d = np.minimum(self.d, other.d)
        return self

    def _window(self, bmin: np.ndarray, bmax: np.ndarray, margin: float) -> tuple[slice, slice, slice] | None:
        i0 = np.floor((bmin - margin - self.lo) / self.res).astype(int)
        i1 = np.ceil((bmax + margin - self.lo) / self.res).astype(int) + 1
        i0 = np.clip(i0, 0, self.shape)
        i1 = np.clip(i1, 0, self.shape)
        if np.any(i1 <= i0):
            return None
        return tuple(slice(int(a), int(b)) for a, b in zip(i0, i1))  # type: ignore[return-value]

    def coords(self, win: tuple[slice, slice, slice] | None = None) -> Coords:
        if win is None:
            win = tuple(slice(0, n) for n in self.shape)  # type: ignore[assignment]
        axes = [self.lo[i] + self.res * np.arange(win[i].start, win[i].stop, dtype=np.float64) for i in range(3)]
        return (axes[0][:, None, None], axes[1][None, :, None], axes[2][None, None, :])

    # Extra window margin keeps exact distances available for later shell/offset operations.
    MARGIN = 3.0

    def union(self, prim: Prim, k: float = 0.0) -> "Field":
        win = self._window(prim.bmin, prim.bmax, k + 2.0 * self.res + self.MARGIN)
        if win is not None:
            self.d[win] = smin(self.d[win], prim(self.coords(win)).astype(np.float32), k)
        return self

    def subtract(self, prim: Prim, k: float = 0.0) -> "Field":
        win = self._window(prim.bmin, prim.bmax, k + 2.0 * self.res + self.MARGIN)
        if win is not None:
            self.d[win] = smax(self.d[win], -prim(self.coords(win)).astype(np.float32), k)
        return self

    def evaluate(self, fn: SdfFn) -> np.ndarray:
        return np.broadcast_to(fn(self.coords()), self.shape).astype(np.float32)

    def intersect(self, fn: SdfFn, k: float = 0.0) -> "Field":
        self.d = smax(self.d, self.evaluate(fn), k).astype(np.float32)
        return self

    def cut(self, fn: SdfFn, k: float = 0.0) -> "Field":
        """Removes the region where fn < 0."""
        self.d = smax(self.d, -self.evaluate(fn), k).astype(np.float32)
        return self

    def shell(self, offset: float, half_thickness: float) -> "Field":
        self.d = (np.abs(self.d - offset) - half_thickness).astype(np.float32)
        return self

    def copy_from(self, other: "Field") -> "Field":
        """Resamples another field's distances onto this grid (trilinear)."""
        x, y, z = self.coords()
        pts = np.stack(np.broadcast_arrays(x, y, z), axis=-1).reshape(-1, 3)
        self.d = other.sample(pts).reshape(self.shape).astype(np.float32)
        return self

    def sample(self, pts: np.ndarray) -> np.ndarray:
        """Trilinear interpolation of the field at model-space points (N, 3)."""
        g = (pts - self.lo) / self.res
        g = np.clip(g, 0.0, np.array(self.shape) - 1.000001)
        i = np.floor(g).astype(int)
        f = g - i
        d = self.d
        out = np.zeros(len(pts))
        for dx in (0, 1):
            for dy in (0, 1):
                for dz in (0, 1):
                    w = (f[:, 0] if dx else 1 - f[:, 0]) * (f[:, 1] if dy else 1 - f[:, 1]) * (f[:, 2] if dz else 1 - f[:, 2])
                    out += w * d[i[:, 0] + dx, i[:, 1] + dy, i[:, 2] + dz]
        return out

    def gradient(self, pts: np.ndarray) -> np.ndarray:
        h = self.res * 0.5
        g = np.zeros_like(pts)
        for a in range(3):
            off = np.zeros(3)
            off[a] = h
            g[:, a] = (self.sample(pts + off) - self.sample(pts - off)) / (2 * h)
        n = np.linalg.norm(g, axis=1, keepdims=True)
        return g / np.maximum(n, 1e-9)


# ----------------------------------------------------------------------------- meshing

def surface_nets(field: Field, iso: float = 0.0) -> tuple[np.ndarray, np.ndarray]:
    """Naive surface nets: returns (verts (N,3) model cm, quads (M,4)) with outward CCW winding."""
    d = field.d - iso
    inside = d < 0.0
    cshape = tuple(n - 1 for n in field.shape)
    ncell = int(np.prod(cshape))
    acc = np.zeros((ncell, 3))
    cnt = np.zeros(ncell)
    edges: list[tuple[int, np.ndarray, np.ndarray]] = []

    for a in range(3):
        sl0 = [slice(None)] * 3
        sl1 = [slice(None)] * 3
        sl0[a] = slice(0, -1)
        sl1[a] = slice(1, None)
        d0, d1 = d[tuple(sl0)], d[tuple(sl1)]
        mask = inside[tuple(sl0)] != inside[tuple(sl1)]
        idx = np.argwhere(mask)
        if len(idx) == 0:
            continue
        t = d0[mask] / (d0[mask] - d1[mask])
        pos = idx.astype(np.float64)
        pos[:, a] += t
        lower_inside = inside[tuple(sl0)][mask]
        b, c = (a + 1) % 3, (a + 2) % 3
        for ob in (0, -1):
            for oc in (0, -1):
                cell = idx.copy()
                cell[:, b] += ob
                cell[:, c] += oc
                ok = (cell[:, b] >= 0) & (cell[:, b] < cshape[b]) & (cell[:, c] >= 0) & (cell[:, c] < cshape[c])
                lin = np.ravel_multi_index(cell[ok].T, cshape)
                np.add.at(acc, lin, pos[ok])
                np.add.at(cnt, lin, 1.0)
        edges.append((a, idx, lower_inside))

    active = np.nonzero(cnt)[0]
    vid = np.full(ncell, -1, dtype=np.int64)
    vid[active] = np.arange(len(active))
    verts = field.lo + field.res * (acc[active] / cnt[active, None])

    quads: list[np.ndarray] = []
    for a, idx, lower_inside in edges:
        b, c = (a + 1) % 3, (a + 2) % 3
        ring = []
        ok = np.ones(len(idx), dtype=bool)
        for ob, oc in ((-1, -1), (0, -1), (0, 0), (-1, 0)):
            cell = idx.copy()
            cell[:, b] += ob
            cell[:, c] += oc
            ok &= (cell[:, b] >= 0) & (cell[:, b] < cshape[b]) & (cell[:, c] >= 0) & (cell[:, c] < cshape[c])
            ok &= cell[:, a] < cshape[a]
            ring.append(cell)
        ring_ids = []
        for cell in ring:
            cl = np.clip(cell, 0, np.array(cshape) - 1)
            ring_ids.append(vid[np.ravel_multi_index(cl.T, cshape)])
        q = np.stack(ring_ids, axis=1)[ok]
        li = lower_inside[ok]
        q[~li] = q[~li][:, ::-1]
        quads.append(q)
    faces = np.concatenate(quads) if quads else np.zeros((0, 4), dtype=np.int64)
    faces = faces[np.all(faces >= 0, axis=1)]
    return verts, faces


def relax_on_surface(field: Field, verts: np.ndarray, faces: np.ndarray, iterations: int = 6,
                     lam: float = 0.5) -> np.ndarray:
    """Laplacian relaxation followed by projection back onto the iso-surface each iteration."""
    n = len(verts)
    if n == 0:
        return verts
    e = np.concatenate([faces[:, [0, 1]], faces[:, [1, 2]], faces[:, [2, 3]], faces[:, [3, 0]]])
    e = np.concatenate([e, e[:, ::-1]])
    deg = np.bincount(e[:, 0], minlength=n).astype(np.float64)
    p = verts.copy()
    for _ in range(iterations):
        nb = np.zeros_like(p)
        np.add.at(nb, e[:, 0], p[e[:, 1]])
        avg = nb / np.maximum(deg, 1)[:, None]
        p = p + lam * (avg - p)
        dist = np.clip(field.sample(p), -2.0 * field.res, 2.0 * field.res)
        p = p - dist[:, None] * field.gradient(p)
    return p


def mesh_field(field: Field, relax: int = 6) -> tuple[np.ndarray, np.ndarray]:
    verts, faces = surface_nets(field)
    verts = relax_on_surface(field, verts, faces, iterations=relax)
    return verts, faces
