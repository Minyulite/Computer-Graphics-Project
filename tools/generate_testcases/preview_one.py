"""Rebuild the preview PNG and HTML viewer for one existing testcase only.

    python tools/generate_testcases/preview_one.py testcases/01-typical/variants/small-hole/case.json [--step 6]

Reads the case's mesh.obj and slice from case.json; writes only
docs/previews/<id>.png and docs/previews/<id>.html. Meshes, manifests and
generator.json are left untouched (unlike generate.py, which rewrites them).
"""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from meshkit import edge_stats, read_obj, slice_points, winding  # noqa: E402
from render import case_figure, colorbar_png, heat_rgb, png_bytes, slice_corners  # noqa: E402
from viewer import build_html  # noqa: E402

PREV = Path(__file__).resolve().parents[2] / "docs" / "previews"


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("case", type=Path, help="path to a case.json (or its folder)")
    ap.add_argument("--step", type=int, default=6, help="preview pixel step (smaller = finer, slower; default 6)")
    a = ap.parse_args()
    case_path = a.case / "case.json" if a.case.is_dir() else a.case
    case = json.loads(case_path.read_text(encoding="utf-8"))
    V, F = read_obj(case_path.parent / case["mesh"])
    sl = case["slice"]
    P, w, h = slice_points(sl, a.step)
    wgrid = winding(V, F, P.reshape(-1, 3)).reshape(h, w)
    stats = edge_stats(V, F)
    name = case["id"].replace("/", "__")
    sub = (f"|V|={stats['vertices']}  |F|={stats['faces']}  |B|/|F|={stats['boundary_ratio_B_over_F']:.4g}  "
           f"closed={stats['closed_consistent']}  comparison={' vs '.join(case['comparison'])}")
    PREV.mkdir(parents=True, exist_ok=True)
    case_figure(case["id"], sub, V, F, sl, wgrid, PREV / f"{name}.png")
    html = build_html(case["id"], sub.replace("  ", "\n"), V, F, slice_corners(sl), png_bytes(heat_rgb(wgrid)), colorbar_png())
    (PREV / f"{name}.html").write_text(html, encoding="utf-8")
    print(f"{case['id']}: {w}x{h} field, w in [{wgrid.min():.4f}, {wgrid.max():.4f}] -> {PREV / name}.png/.html")


if __name__ == "__main__":
    main()
