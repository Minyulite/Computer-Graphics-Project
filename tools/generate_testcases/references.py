"""Checkpoint 16 reference samples that address testcases/REVIEW_NOTES.md items 1 and 2.

    python tools/generate_testcases/references.py

1. `02-edge-vertex/variants/aligned-slice-64x36`: the base case's own slice sampled
   at 64 x 36 pixel centres (the evaluation/benchmark resolution). The slice plane z = 1
   is a lattice plane of the mesh, so every +x ray crosses the surface on a mesh edge,
   unlike the random saved samples.
   Expected values are FP64 brute force on FP32-effective inputs and must agree with
   the analytic octahedron classification (|x|+|y|+|z| < 2).
2. Fractional FP64 references for the open meshes that had `expected_samples: null`:
   `01-typical/variants/small-hole` and `03-high-boundary/variants/soup-shrink-{0.7,0.9}`,
   sampled on each case's own slice at 64 x 36.

Every sample is at a distance greater than the manifest's surface-exclusion distance
(float64 point-to-triangle minimum over all faces), so each value is well defined and
the evaluation's distance-filtered saved-sample check covers every row. Meshes and
existing samples are not modified. Only numpy is required.
"""
from __future__ import annotations

import json
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from meshkit import dump_json, edge_stats, read_obj, slice_points, to_f32, winding  # noqa: E402

TC = HERE.parent.parent / "testcases"
GRID = (64, 36)


def point_triangle_distance(P: np.ndarray, V: np.ndarray, F: np.ndarray, budget: int = 2_000_000) -> np.ndarray:
    """Unsigned float64 minimum distance from each point to every triangle (Ericson's closest point)."""
    A, B, C = (V[F[:, k]] for k in range(3))
    AB, AC = B - A, C - A
    out = np.full(len(P), np.inf)
    step = max(1, budget // len(F))
    for s in range(0, len(P), step):
        p = P[s:s + step, None, :]
        ap, bp, cp = p - A, p - B, p - C
        d1, d2 = (AB * ap).sum(-1), (AC * ap).sum(-1)
        d3, d4 = (AB * bp).sum(-1), (AC * bp).sum(-1)
        d5, d6 = (AB * cp).sum(-1), (AC * cp).sum(-1)
        va, vb, vc = d3 * d6 - d5 * d4, d5 * d2 - d1 * d6, d1 * d4 - d3 * d2
        with np.errstate(divide="ignore", invalid="ignore"):
            denom = va + vb + vc
            v_in, w_in = vb / denom, vc / denom
            t_ab = d1 / (d1 - d3)
            t_ac = d2 / (d2 - d6)
            t_bc = (d4 - d3) / ((d4 - d3) + (d5 - d6))
        q = A + v_in[..., None] * AB + w_in[..., None] * AC                  # interior
        regions = [
            ((d1 <= 0) & (d2 <= 0), np.broadcast_to(A, q.shape)),
            ((d3 >= 0) & (d4 <= d3), np.broadcast_to(B, q.shape)),
            ((d6 >= 0) & (d5 <= d6), np.broadcast_to(C, q.shape)),
            ((vc <= 0) & (d1 >= 0) & (d3 <= 0), A + t_ab[..., None] * AB),
            ((vb <= 0) & (d2 >= 0) & (d6 <= 0), A + t_ac[..., None] * AC),
            ((va <= 0) & ((d4 - d3) >= 0) & ((d5 - d6) >= 0), B + t_bc[..., None] * (C - B)),
        ]
        for mask, point in reversed(regions):  # Earlier regions take precedence, as in Ericson.
            q = np.where(mask[..., None], point, q)
        dist = np.sqrt(((p - q) ** 2).sum(-1))
        out[s:s + step] = np.nanmin(dist, axis=1)
    return out


def grid_points(case: dict) -> np.ndarray:
    sl = dict(case["slice"], resolution=list(GRID))
    P, _, _ = slice_points(sl)
    return to_f32(P.reshape(-1, 3))


def write_values(path: Path, P: np.ndarray, w: np.ndarray) -> None:
    with open(path, "w", newline="\n") as f:
        f.write("x,y,z,w_expected\n")
        for (x, y, z), value in zip(P, w):
            f.write(f"{x:.17g},{y:.17g},{z:.17g},{value:.17g}\n")  # exact float32 coordinates


def samples_for(case: dict, mesh_path: Path):
    V, F = read_obj(mesh_path)
    V = to_f32(V)
    P = grid_points(case)
    limit = case["evaluation"]["surface_exclusion_distance"]
    distance = point_triangle_distance(P, V, F)
    keep = distance > limit
    P = P[keep]
    w = winding(V, F, P)
    if not np.isfinite(w).all():
        raise SystemExit(f"{case['id']}: non-finite reference value")
    return V, F, P, w, int((~keep).sum()), float(distance[keep].min())


def aligned_slice() -> None:
    base_dir = TC / "02-edge-vertex"
    base = json.loads((base_dir / "case.json").read_text())
    out = base_dir / "variants" / "aligned-slice-64x36"
    out.mkdir(parents=True, exist_ok=True)
    case = dict(base, id="02-edge-vertex/aligned-slice-64x36", mesh="../../mesh.obj",
                purpose="Saved samples on the base slice's own 64x36 pixel centres, whose +x rays cross "
                        "the surface on mesh edges (REVIEW_NOTES item 1). Analytic 0/1 values.")
    case["evaluation"] = dict(base["evaluation"], expected_samples="expected_samples.csv")
    V, F, P, w, dropped, nearest = samples_for(case, base_dir / "mesh.obj")
    analytic = (np.abs(P).sum(1) < 2.0).astype(float)
    error = np.abs(w - analytic).max()
    assert error < 1e-9, f"aligned slice reference disagrees with analytic octahedron: {error}"
    write_values(out / "expected_samples.csv", P, analytic)
    dump_json(out / "case.json", case)
    dump_json(out / "generator.json", {
        "source": "tools/generate_testcases/references.py", "grid": list(GRID), "stats": edge_stats(V, F),
        "samples": len(P), "dropped_within_exclusion_distance": dropped, "nearest_kept_distance": nearest,
        "inside": int(analytic.sum()), "max_fp64_vs_analytic": float(error),
        "pixel_alignment": "z = 1 is a lattice plane of the subdivided octahedron (spacing 1/16), so every +x ray crosses the surface on a mesh edge"})
    print(f"  {case['id']}: {len(P)} samples ({int(analytic.sum())} inside), dropped {dropped}, FP64 vs analytic {error:.2e}")


def fractional(case_dir: Path) -> None:
    path = case_dir / "case.json"
    case = json.loads(path.read_text())
    V, F, P, w, dropped, nearest = samples_for(case, case_dir / case["mesh"])
    frac = np.abs(w - np.round(w)) > 1e-3
    assert frac.sum() >= 10, f"{case['id']}: expected fractional values, found {int(frac.sum())}"
    write_values(case_dir / "expected_samples.csv", P, w)
    case["evaluation"] = dict(case["evaluation"], expected_samples="expected_samples.csv")
    dump_json(path, case)
    meta_path = case_dir / "generator.json"
    meta = json.loads(meta_path.read_text()) if meta_path.exists() else {}
    meta["expected_samples"] = {
        "source": "tools/generate_testcases/references.py (float64 brute force on float32-effective inputs)",
        "grid": list(GRID), "samples": len(P), "fractional_samples": int(frac.sum()),
        "dropped_within_exclusion_distance": dropped, "nearest_kept_distance": nearest,
        "w_min": float(w.min()), "w_max": float(w.max())}
    dump_json(meta_path, meta)
    print(f"  {case['id']}: {len(P)} samples, {int(frac.sum())} fractional, w in [{w.min():.4f}, {w.max():.4f}], dropped {dropped}")


def main() -> None:
    print("checkpoint 16 reference samples")
    aligned_slice()
    for rel in ("01-typical/variants/small-hole", "03-high-boundary/variants/soup-shrink-0.7",
                "03-high-boundary/variants/soup-shrink-0.9"):
        fractional(TC / rel)


if __name__ == "__main__":
    main()
