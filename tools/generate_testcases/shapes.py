"""Procedural triangle meshes and boundary-complexity transforms. numpy only."""
from __future__ import annotations

import numpy as np

from meshkit import edge_stats, to_f32


# ------------------------------------------------------------------ helpers
def compact(V: np.ndarray, F: np.ndarray) -> tuple[np.ndarray, np.ndarray]:
    """Drop unused vertices, preserving vertex and face order."""
    used = np.unique(F)
    remap = np.full(len(V), -1, dtype=np.int64)
    remap[used] = np.arange(len(used))
    return V[used], remap[F]


def fix_outward(V: np.ndarray, F: np.ndarray) -> np.ndarray:
    """Flip every face if the signed volume is negative so normals point outward."""
    tri = V[F]
    vol = np.einsum("ij,ij->i", tri[:, 0], np.cross(tri[:, 1], tri[:, 2])).sum()
    return F[:, ::-1].copy() if vol < 0 else F


# ------------------------------------------------------------------ case 01: knot
def _trefoil(t: np.ndarray):
    c3, s3, c2, s2 = np.cos(3 * t), np.sin(3 * t), np.cos(2 * t), np.sin(2 * t)
    r = 2 + c3
    p = np.stack([r * c2, r * s2, s3], axis=-1)
    d = np.stack([-3 * s3 * c2 - 2 * r * s2, -3 * s3 * s2 + 2 * r * c2, 3 * c3], axis=-1)
    return p, d


def trefoil_tube(segments: int = 240, sides: int = 40, stretch: float = 1.6) -> tuple[np.ndarray, np.ndarray, dict]:
    """Closed, genus-1, outward-oriented tube around a (2,3) torus knot.

    The tube radius is derived from the curve's self-clearance and curvature so that it
    cannot self-intersect. `stretch` scales x afterwards (>= 1 only increases clearance)
    so the knot fills a 16:9 slice. Ring spacing is uniform in arc length.
    """
    # dense curve -> arc-length reparametrisation
    td = np.linspace(0, 2 * np.pi, 20001)
    pd, dd = _trefoil(td)
    seg = np.linalg.norm(np.diff(pd, axis=0), axis=1)
    arc = np.concatenate([[0], np.cumsum(seg)])
    t = np.interp(np.linspace(0, arc[-1], segments, endpoint=False), arc, td)
    P, D = _trefoil(t)
    T = D / np.linalg.norm(D, axis=1, keepdims=True)

    # tube radius from clearance between distant strands and from curvature
    pc, dc = _trefoil(np.linspace(0, 2 * np.pi, 1200, endpoint=False))
    idx = np.arange(len(pc))
    sep = np.minimum(np.abs(idx[:, None] - idx[None, :]), len(pc) - np.abs(idx[:, None] - idx[None, :]))
    dist = np.linalg.norm(pc[:, None] - pc[None, :], axis=2)
    clearance = dist[sep > 80].min()
    tt = np.linspace(0, 2 * np.pi, 4001)
    h = tt[1] - tt[0]
    pp, _ = _trefoil(tt)
    d1 = (np.roll(pp, -1, 0) - np.roll(pp, 1, 0)) / (2 * h)
    d2 = (np.roll(pp, -1, 0) - 2 * pp + np.roll(pp, 1, 0)) / h**2
    kappa = np.linalg.norm(np.cross(d1, d2), axis=1) / np.linalg.norm(d1, axis=1) ** 3
    radius = float(min(0.42 * clearance, 0.55 / kappa.max()))

    # parallel-transport frames, with the closing twist distributed evenly
    N = np.zeros_like(T)
    n0 = np.cross(T[0], [0.0, 0.0, 1.0])
    N[0] = n0 / np.linalg.norm(n0)
    for i in range(1, segments):
        n = N[i - 1] - np.dot(N[i - 1], T[i]) * T[i]
        N[i] = n / np.linalg.norm(n)
    n_end = N[-1] - np.dot(N[-1], T[0]) * T[0]
    n_end /= np.linalg.norm(n_end)
    b0 = np.cross(T[0], N[0])
    theta = np.arctan2(np.dot(n_end, b0), np.dot(n_end, N[0]))
    B = np.cross(T, N)
    a = (-theta * np.arange(segments) / segments)[:, None]
    N, B = N * np.cos(a) + B * np.sin(a), -N * np.sin(a) + B * np.cos(a)

    phi = np.linspace(0, 2 * np.pi, sides, endpoint=False)
    ring = (np.cos(phi)[None, :, None] * N[:, None, :] + np.sin(phi)[None, :, None] * B[:, None, :])
    V = (P[:, None, :] + radius * ring).reshape(-1, 3)

    i, j = np.meshgrid(np.arange(segments), np.arange(sides), indexing="ij")
    i1, j1 = (i + 1) % segments, (j + 1) % sides
    a_, b_, c_, d_ = (i * sides + j), (i1 * sides + j), (i1 * sides + j1), (i * sides + j1)
    F = np.concatenate([np.stack([a_, b_, c_], -1).reshape(-1, 3), np.stack([a_, c_, d_], -1).reshape(-1, 3)])
    V[:, 0] *= stretch
    V = to_f32(V)
    F = fix_outward(V, F)
    centerline = to_f32(P * np.array([stretch, 1.0, 1.0]))
    meta = {"shape": "trefoil_tube", "segments": segments, "sides": sides, "stretch_x": stretch,
            "tube_radius": radius, "curve_clearance": float(clearance), "max_curvature": float(kappa.max())}
    return V, F, meta | {"centerline": centerline}


# ------------------------------------------------------------- case 02: lattice octahedron
def octa_lattice(n: int = 32, size: float = 2.0) -> tuple[np.ndarray, np.ndarray, dict]:
    """Octahedron |x|+|y|+|z| = size, each face subdivided into n^2 triangles.

    Vertices sit on the integer lattice scaled by size/n. With size/n a power of two every
    coordinate is exactly representable in FP32, and rays parallel to an axis through lattice
    lines pass exactly through vertices or along edge interiors. Welded; outward oriented.
    """
    h = size / n
    key: dict[tuple[int, int, int], int] = {}
    pts: list[tuple[int, int, int]] = []

    def vid(p):
        if p not in key:
            key[p] = len(pts)
            pts.append(p)
        return key[p]

    faces = []
    for sx in (1, -1):
        for sy in (1, -1):
            for sz in (1, -1):
                flip = sx * sy * sz < 0

                def P(a, b):
                    return vid((sx * a, sy * b, sz * (n - a - b)))
                for a in range(n):
                    for b in range(n - a):
                        t = (P(a, b), P(a + 1, b), P(a, b + 1))
                        faces.append(t[::-1] if flip else t)
                        if a + b <= n - 2:
                            t = (P(a + 1, b), P(a + 1, b + 1), P(a, b + 1))
                            faces.append(t[::-1] if flip else t)
    V = to_f32(np.array(pts, dtype=np.float64) * h)
    F = np.array(faces, dtype=np.int64)
    meta = {"shape": "octahedron_lattice", "n": n, "size": size, "lattice_spacing": h}
    return V, fix_outward(V, F), meta


# ------------------------------------------------- case 03 / variants: boundary tools
def detach_triangles(V: np.ndarray, F: np.ndarray, k: int, rng: np.random.Generator) -> tuple[np.ndarray, np.ndarray]:
    """Give `k` random triangles private vertices (positions unchanged, no geometric gap)."""
    order = rng.permutation(len(F))[:k]
    Vn = np.concatenate([V, V[F[order]].reshape(-1, 3)])
    Fn = F.copy()
    Fn[order] = len(V) + np.arange(3 * k).reshape(k, 3)
    return compact(Vn, Fn)


def unweld_to_ratio(V, F, target: float, seed: int) -> tuple[np.ndarray, np.ndarray, dict]:
    """Detach triangles until |B|/|F| is as close as possible to `target` (binary search on k)."""
    def build(k):
        return detach_triangles(V, F, k, np.random.default_rng(seed))
    lo, hi = 0, len(F)
    best = (0, 1e9, None)
    while lo <= hi:
        mid = (lo + hi) // 2
        Vm, Fm = build(mid)
        r = edge_stats(Vm, Fm)["boundary_ratio_B_over_F"]
        if abs(r - target) < best[1]:
            best = (mid, abs(r - target), (Vm, Fm, r))
        if r < target:
            lo = mid + 1
        else:
            hi = mid - 1
    Vm, Fm, r = best[2]
    return Vm, Fm, {"detached_triangles": best[0], "target_ratio": target, "measured_ratio": r, "seed": seed}


def shrink_soup(V: np.ndarray, F: np.ndarray, factor: float) -> tuple[np.ndarray, np.ndarray]:
    """Triangle soup with real gaps: each triangle is scaled toward its centroid."""
    tri = V[F]
    c = tri.mean(axis=1, keepdims=True)
    tri = c + factor * (tri - c)
    return to_f32(tri.reshape(-1, 3)), np.arange(3 * len(F)).reshape(-1, 3)


def punch_hole(V: np.ndarray, F: np.ndarray, center, radius: float) -> tuple[np.ndarray, np.ndarray, int]:
    """Delete faces whose centroid lies within `radius` of `center` (a real opening)."""
    cen = V[F].mean(axis=1)
    keep = np.linalg.norm(cen - np.asarray(center), axis=1) > radius
    Vn, Fn = compact(V, F[keep])
    return Vn, Fn, int((~keep).sum())
