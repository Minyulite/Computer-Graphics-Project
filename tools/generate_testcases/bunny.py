"""Demo-only open mesh: the Stanford Bunny with its natural base holes plus punched holes.

    python tools/generate_testcases/bunny.py [--ply PATH] [--preview-step 6]

Source: Stanford 3D Scanning Repository, Stanford University Computer Graphics
Laboratory (http://graphics.stanford.edu/data/3Dscanrep/), bunny.tar.gz ->
bunny/reconstruction/bun_zipper_res2.ply. The archive is not committed; download
it to build/external/bunny/ and extract it there first.

Writes testcases/01-typical/variants/bunny-holes/ and its preview. This case is
for the live viewer only; it is not part of run_experiments.ps1 or the report.
The mesh keeps the scan's connectivity: no welding, hole filling or reorienting.
"""
from __future__ import annotations

import argparse
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from generate import PREV, RETRY, TC, emit, evaluation, heat  # noqa: E402
from meshkit import edge_stats  # noqa: E402
from shapes import punch_hole  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
DEFAULT_PLY = ROOT / "build/external/bunny/bunny/reconstruction/bun_zipper_res2.ply"
HEIGHT = 6.0        # world units, comparable to the trefoil tube
HOLE_RADIUS = 0.55  # ~3 pixels at 64x36 on this slice
SOURCE = ("Stanford Bunny, Stanford 3D Scanning Repository, Stanford University Computer Graphics Laboratory "
          "(http://graphics.stanford.edu/data/3Dscanrep/), bun_zipper_res2.ply")


def read_ascii_ply(path: Path) -> tuple[np.ndarray, np.ndarray]:
    lines = path.read_text().splitlines()
    nv = nf = 0
    header_end = None
    for i, line in enumerate(lines):
        tok = line.split()
        if tok[:2] == ["element", "vertex"]:
            nv = int(tok[2])
        elif tok[:2] == ["element", "face"]:
            nf = int(tok[2])
        elif tok[:1] == ["end_header"]:
            header_end = i + 1
            break
    if lines[1].split()[:2] != ["format", "ascii"] or header_end is None:
        raise ValueError(f"{path}: expected an ASCII PLY")
    V = np.array([[float(t) for t in lines[header_end + i].split()[:3]] for i in range(nv)])
    F = []
    for line in lines[header_end + nv: header_end + nv + nf]:
        tok = line.split()
        if tok[0] != "3":
            raise ValueError("only triangle faces are supported")
        F.append([int(t) for t in tok[1:4]])
    return V, np.array(F, dtype=np.int64)


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--ply", type=Path, default=DEFAULT_PLY)
    ap.add_argument("--preview-step", type=int, default=6)
    a = ap.parse_args()
    if not a.ply.exists():
        sys.exit(f"Missing {a.ply}: download bunny.tar.gz from graphics.stanford.edu/pub/3Dscanrep/ and extract it there.")

    V, F = read_ascii_ply(a.ply)
    original = edge_stats(V, F)
    # Scan is y-up; rotate +90 deg about x (det +1, so face orientation is preserved) to make it z-up,
    # then scale to HEIGHT and put the base on z = 0 with x/y centred.
    V = np.column_stack([V[:, 0], -V[:, 2], V[:, 1]])
    V *= HEIGHT / np.ptp(V[:, 2])
    V -= [V[:, 0].mean(), V[:, 1].mean(), V[:, 2].min()]

    # Punch holes where the vertical slice plane y = 0 crosses the surface, so the field visibly dips.
    near = np.where(np.abs(V[:, 1]) < 0.15)[0]
    picks = {"back (max x)": V[near[np.argmax(V[near, 0])]].copy(),
             "front (min x)": V[near[np.argmin(V[near, 0])]].copy(),
             "top (max z)": V[near[np.argmax(V[near, 2])]].copy()}
    holes = []
    for label, centre in picks.items():
        V, F, removed = punch_hole(V, F, centre, HOLE_RADIUS)
        holes.append({"where": label, "center": centre.tolist(), "radius": HOLE_RADIUS, "faces_removed": removed})

    lo, hi = V.min(0), V.max(0)
    width = max(hi[0] - lo[0], (hi[2] - lo[2]) * 16 / 9) * 1.1
    sl = {"origin": [round(float((lo[0] + hi[0]) / 2), 6), 0.0, round(float((lo[2] + hi[2]) / 2), 6)],
          "axis_u": [1.0, 0.0, 0.0], "axis_v": [0.0, 0.0, 1.0],
          "extent": [round(float(width), 4), round(float(width * 9 / 16), 4)], "resolution": [1920, 1080]}
    case = {"schema_version": 1, "id": "01-typical/bunny-holes", "status": "ready",
            "purpose": "Demo only: scanned open mesh (Stanford Bunny, natural base holes plus three punched holes); "
                       "shows fractional winding numbers around real openings in the viewer.",
            "comparison": ["brute_force", "ray_retry"], "mesh": "mesh.obj", "slice": sl,
            "ray_direction": [1.0, 0.0, 0.0], "retry": RETRY, "evaluation": evaluation(0.01, None)}
    out = TC / "01-typical" / "variants" / "bunny-holes"
    wgrid = heat(V, F, sl, a.preview_step)
    stats = emit(out, case, V, F, wgrid, "Stanford Bunny with natural and punched holes (demo only)", a.preview_step,
                 extra={"source": SOURCE, "demo_only": True, "scale_height": HEIGHT,
                        "original_stats": original, "holes": holes})
    fractional = int(((wgrid > 0.02) & (wgrid < 0.98)).sum())
    print(f"|B|={stats['boundary_edges_B']} (scan alone {original['boundary_edges_B']}), "
          f"signed volume {stats['signed_volume']:.3f}, w in [{wgrid.min():.4f}, {wgrid.max():.4f}], "
          f"{fractional}/{wgrid.size} preview pixels fractional -> {PREV / '01-typical__bunny-holes'}.png/.html")


if __name__ == "__main__":
    main()
