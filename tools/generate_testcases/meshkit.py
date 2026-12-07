"""Mesh I/O, topology statistics and a float64 brute-force winding-number reference.

Only numpy is required. Face indices are 0-based in memory and 1-based in OBJ files.
"""
from __future__ import annotations

import json
import re
from pathlib import Path

import numpy as np


# ----------------------------------------------------------------------------- OBJ
def to_f32(V: np.ndarray) -> np.ndarray:
    """Round to float32 and return as float64, so files and references agree exactly."""
    return np.asarray(V, dtype=np.float32).astype(np.float64)


def write_obj(path: Path, V: np.ndarray, F: np.ndarray, header: list[str] | None = None) -> None:
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    V32 = np.asarray(V, dtype=np.float32)
    with open(path, "w", newline="\n") as f:
        for line in header or []:
            f.write(f"# {line}\n")
        np.savetxt(f, V32, fmt="v %.9g %.9g %.9g")
        np.savetxt(f, np.asarray(F) + 1, fmt="f %d %d %d")


def read_obj(path: Path) -> tuple[np.ndarray, np.ndarray]:
    V, F = [], []
    for line in Path(path).read_text().splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        tok = line.split()
        if tok[0] == "v":
            V.append([float(t) for t in tok[1:4]])
        elif tok[0] == "f":
            F.append([int(t) - 1 for t in tok[1:4]])
    return np.array(V, dtype=np.float64), np.array(F, dtype=np.int64)


def dump_json(path: Path, obj) -> None:
    """json.dumps with number lists collapsed onto one line (matches the template style)."""
    text = json.dumps(obj, indent=2)
    pat = re.compile(r"\[\s+([^\[\]{}]*?)\s+\]")
    text = pat.sub(lambda m: "[" + re.sub(r"\s*\n\s*", " ", m.group(1)) + "]", text)
    # outer lists of inner lists: collapse again now that inner lists are single-line
    text = re.sub(r"\[\s*\n\s*(\[[^\n]*\](?:,\s*\n\s*\[[^\n]*\])*)\s*\n\s*\]",
                  lambda m: "[" + re.sub(r",\s*\n\s*", ", ", m.group(1)) + "]", text)
    Path(path).parent.mkdir(parents=True, exist_ok=True)
    Path(path).write_text(text + "\n", newline="\n")


# ------------------------------------------------------------------------ topology
def edge_stats(V: np.ndarray, F: np.ndarray) -> dict:
    """Oriented edge statistics.

    For each undirected edge, f = uses in the stored direction and b = uses against it.
    A consistently oriented closed surface has f == b for every edge. The boundary size
    |B| is the sum of |f - b|, so the ratio |B|/|F| matches the proposal's definition
    even for non-manifold input.
    """
    nV, nF = len(V), len(F)
    e = np.concatenate([F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]]])
    lo, hi = np.minimum(e[:, 0], e[:, 1]), np.maximum(e[:, 0], e[:, 1])
    fwd = (e[:, 0] < e[:, 1]).astype(np.int64)
    key = lo.astype(np.int64) * nV + hi
    uniq, inv = np.unique(key, return_inverse=True)
    f_cnt = np.bincount(inv, weights=fwd, minlength=len(uniq)).astype(np.int64)
    tot = np.bincount(inv, minlength=len(uniq))
    b_cnt = tot - f_cnt
    imbalance = np.abs(f_cnt - b_cnt)
    B = int(imbalance.sum())
    used = np.zeros(nV, bool)
    used[np.unique(F)] = True
    tri = V[F]
    vol = float(np.einsum("ij,ij->i", tri[:, 0], np.cross(tri[:, 1], tri[:, 2])).sum() / 6.0)
    return {
        "vertices": nV,
        "faces": nF,
        "edges": int(len(uniq)),
        "euler_characteristic": int(used.sum() - len(uniq) + nF),
        "boundary_edges_B": B,
        "boundary_ratio_B_over_F": B / nF,
        "edges_used_once": int((tot == 1).sum()),
        "non_manifold_edges": int((tot > 2).sum()),
        "orientation_inconsistent_edges": int(((tot == 2) & (imbalance == 2)).sum()),
        "closed_consistent": bool(B == 0),
        "signed_volume": vol,
        "degenerate_faces": int((np.linalg.norm(np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]), axis=1) == 0).sum()),
    }


# ------------------------------------------------------------------ winding number
def winding(V: np.ndarray, F: np.ndarray, Q: np.ndarray, budget: int = 1_500_000) -> np.ndarray:
    """Exact generalized winding number by summing signed solid angles (float64).

    Van Oosterom & Strackee: tan(omega/2) = a.(b x c) / (|a||b||c| + (a.b)|c| + (a.c)|b| + (b.c)|a|).
    """
    A, B, C = (V[F[:, k]] for k in range(3))
    nF = len(F)
    Q = np.asarray(Q, dtype=np.float64).reshape(-1, 3)
    out = np.empty(len(Q))
    step = max(1, budget // nF)
    for s in range(0, len(Q), step):
        q = Q[s:s + step]
        ax, ay, az = (A[None, :, k] - q[:, None, k] for k in range(3))
        bx, by, bz = (B[None, :, k] - q[:, None, k] for k in range(3))
        cx, cy, cz = (C[None, :, k] - q[:, None, k] for k in range(3))
        la = np.sqrt(ax * ax + ay * ay + az * az)
        lb = np.sqrt(bx * bx + by * by + bz * bz)
        lc = np.sqrt(cx * cx + cy * cy + cz * cz)
        num = ax * (by * cz - bz * cy) + ay * (bz * cx - bx * cz) + az * (bx * cy - by * cx)
        den = (la * lb * lc
               + (ax * bx + ay * by + az * bz) * lc
               + (ax * cx + ay * cy + az * cz) * lb
               + (bx * cx + by * cy + bz * cz) * la)
        out[s:s + step] = 2.0 * np.arctan2(num, den).sum(axis=1) / (4.0 * np.pi)
    return out


# --------------------------------------------------------------------------- slice
def slice_points(sl: dict, step: int = 1) -> tuple[np.ndarray, int, int]:
    """Query points per the testcase contract, optionally sub-sampling every `step`-th pixel.

    Returns (points[h, w, 3], w, h) with row index j following axis_v.
    """
    W, H = sl["resolution"]
    o, u, v = (np.asarray(sl[k], dtype=np.float64) for k in ("origin", "axis_u", "axis_v"))
    ex, ey = sl["extent"]
    ii = np.arange(step // 2, W, step)
    jj = np.arange(step // 2, H, step)
    fu = ((ii + 0.5) / W - 0.5) * ex
    fv = ((jj + 0.5) / H - 0.5) * ey
    P = o + fu[None, :, None] * u + fv[:, None, None] * v
    return P, len(ii), len(jj)
