"""Ablation inputs from the proposal: query resolution (Ablation 2) and mesh-size scaling.

Run through generate.py (`--parts resolution,scaling`). Reads the base case.json files,
so the base part must have been generated first. Scaling meshes are large and ignored by
git; regenerate them with this script.
"""
from __future__ import annotations

import json
import time

import numpy as np

from generate import PREV, SEED, TC, emit, heat
from meshkit import dump_json, edge_stats, read_obj, slice_points, winding, write_obj
from render import family_montage
from shapes import octa_lattice, trefoil_tube


def _load(case_id: str) -> dict:
    return json.loads((TC / case_id / "case.json").read_text())


def _samples(case_id: str):
    d = np.loadtxt(TC / case_id / "expected_samples.csv", delimiter=",", skiprows=1)
    return d[:, :3], d[:, 3]


def lattice_alignment(sl: dict, pitch: float) -> dict:
    """How many pixel centres, evaluated with the contract formula in FP32 and FP64, land exactly
    on multiples of `pitch`. Division by a non-power-of-two width rounds, so e.g. at 1920x1080
    only about half the rows are exact and the rest miss by about one ulp."""
    out = {}
    W, H = sl["resolution"]
    ex, ey = sl["extent"]
    o = sl["origin"]
    for dt in (np.float32, np.float64):
        for axis, n, e, oo in (("x", W, ex, o[0]), ("y", H, ey, o[1])):
            k = np.arange(n, dtype=dt)
            q = (dt(oo) + ((k + dt(0.5)) / dt(n) - dt(0.5)) * dt(e)).astype(np.float64)
            dev = np.abs(q / pitch - np.round(q / pitch)) * pitch
            out[f"{np.dtype(dt).name.replace('float', 'fp')}_exact_fraction_{axis}"] = float(np.mean(dev == 0))
            out[f"{np.dtype(dt).name.replace('float', 'fp')}_max_deviation_{axis}"] = float(dev.max())
    return out


def _step(sl: dict, width: int = 256) -> int:
    return max(1, sl["resolution"][0] // width)


# ------------------------------------------------------------------ Ablation 2
def build_resolution() -> None:
    """Same mesh and field, different query counts: 512^2, 1024^2, 1920x1080 (base), 2560x1440."""
    print("resolution variants (Ablation 2)")
    items = []

    # 01: square resolutions need a square extent so pixels stay square.
    base = _load("01-typical")
    V, F = read_obj(TC / "01-typical" / "mesh.obj")
    ex = base["slice"]["extent"][0]
    for name, res, ext in [("res-512", [512, 512], [ex, ex]), ("res-1024", [1024, 1024], [ex, ex]),
                           ("res-1440p", [2560, 1440], base["slice"]["extent"])]:
        sl = dict(base["slice"], resolution=res, extent=ext)
        case = dict(base, id=f"01-typical/{name}", mesh="../../mesh.obj", slice=sl,
                    purpose=f"Ablation 2 (query count): case 01 at {res[0]}x{res[1]}.",
                    evaluation=dict(base["evaluation"], expected_samples="../../expected_samples.csv"))
        w = heat(V, F, sl, _step(sl))
        emit(TC / "01-typical" / "variants" / name, case, V, F, w, f"knot at {res}", _step(sl), mesh_written=False,
             extra={"queries": res[0] * res[1]})
        items.append((f"01 {res[0]}x{res[1]} ({res[0] * res[1] / 1e6:.2f} M queries)", w, sl))

    # 02: keep pixel pitch dyadic and the lattice spacing an integer number of pixels,
    # with pixel centres on multiples of the pitch, so rays still hit edges/vertices exactly.
    base = _load("02-edge-vertex")
    gen = json.loads((TC / "02-edge-vertex" / "generator.json").read_text())
    h = gen["lattice_spacing"]
    z0 = base["slice"]["origin"][2]
    V, F = read_obj(TC / "02-edge-vertex" / "mesh.obj")
    for name, res, pitch in [("res-512", [512, 512], 2.0 ** -7), ("res-1024", [1024, 1024], 2.0 ** -8),
                             ("res-1440p", [2560, 1440], 2.0 ** -8)]:
        assert (h / pitch) == int(h / pitch)
        sl = dict(base["slice"], resolution=res, extent=[res[0] * pitch, res[1] * pitch],
                  origin=[pitch / 2, pitch / 2, z0])
        align = lattice_alignment(sl, pitch)
        if res[0] & (res[0] - 1) == 0:  # power-of-two widths are exact in the contract formula
            assert align["fp32_exact_fraction_x"] == 1.0 and align["fp32_exact_fraction_y"] == 1.0
        case = dict(base, id=f"02-edge-vertex/{name}", mesh="../../mesh.obj", slice=sl,
                    purpose=f"Ablation 2 (query count): case 02 at {res[0]}x{res[1]}, still lattice-aligned "
                            f"(pitch 2^{int(np.log2(pitch))}, lattice every {int(h / pitch)} px).",
                    evaluation=dict(base["evaluation"], expected_samples="../../expected_samples.csv"))
        w = heat(V, F, sl, _step(sl))
        emit(TC / "02-edge-vertex" / "variants" / name, case, V, F, w, f"octahedron at {res}", _step(sl),
             mesh_written=False, extra={"queries": res[0] * res[1], "pixel_pitch": pitch, "lattice_px": int(h / pitch),
                                        "pixel_alignment": align})
        items.append((f"02 {res[0]}x{res[1]}", w, sl))
    family_montage("Ablation 2: query resolution (same meshes, same colour scale)", items,
                   PREV / "overview-resolution.png", ncols=3)


# ------------------------------------------------------------------ mesh-size scaling
def _write_large(case_dir, case, V, F, extra):
    """Mesh + manifests only: no per-case PNG/HTML (rasterising 1M+ faces in Python is too slow)."""
    stats = edge_stats(V, F)
    write_obj(case_dir / "mesh.obj", V, F, [f"generated by tools/generate_testcases/generate.py: {case['id']}"])
    dump_json(case_dir / "case.json", case)
    dump_json(case_dir / "generator.json", {"seed": SEED, "stats": stats, **extra})
    print(f"  {case['id']}: {stats['faces']} faces, closed={stats['closed_consistent']}")
    assert stats["closed_consistent"]
    return stats


def build_scaling(previews: bool = True) -> None:
    """Proposal 'Scaling Experiments': ~100K and ~1M+ face versions of cases 01 and 02."""
    print("scaling variants")
    items = []
    S1, w1 = _samples("01-typical")
    base1 = _load("01-typical")
    for name, seg, sides in [("scale-100k", 1250, 40), ("scale-1m", 5000, 100)]:
        t = time.time()
        V, F, meta = trefoil_tube(seg, sides, 1.6)
        meta.pop("centerline")
        err = np.abs(winding(V, F, S1) - w1).max()
        assert err < 1e-9, f"{name}: expected samples mismatch {err}"
        case = dict(base1, id=f"01-typical/{name}", mesh="mesh.obj",
                    purpose=f"Scaling: case 01 knot tessellated to {2 * seg * sides:,} faces.",
                    evaluation=dict(base1["evaluation"], expected_samples="../../expected_samples.csv"))
        d = TC / "01-typical" / "variants" / name
        stats = _write_large(d, case, V, F, meta | {"expected_samples_max_error": float(err)})
        sl = case["slice"]
        stp = 12 if len(F) < 300_000 else 24
        if previews:
            w = heat(V, F, sl, stp)
            items.append((f"01 {stats['faces']:,} faces (preview every {stp} px)", w, sl))
        print(f"    {time.time() - t:.0f}s")

    S2, w2 = _samples("02-edge-vertex")
    base2 = _load("02-edge-vertex")
    for name, n in [("scale-131k", 128), ("scale-2m", 512)]:
        t = time.time()
        V, F, meta = octa_lattice(n, 2.0)
        sub = np.random.default_rng(SEED).choice(len(S2), 100, replace=False)
        err = np.abs(winding(V, F, S2[sub]) - w2[sub]).max()
        assert err < 1e-9, f"{name}: expected samples mismatch {err}"
        h = meta["lattice_spacing"]
        case = dict(base2, id=f"02-edge-vertex/{name}", mesh="mesh.obj",
                    purpose=f"Scaling: case 02 octahedron with n={n} ({8 * n * n:,} faces); lattice every "
                            f"{int(h / 2 ** -8)} px, same slice, so rays still hit edges/vertices exactly.",
                    evaluation=dict(base2["evaluation"], expected_samples="../../expected_samples.csv"))
        d = TC / "02-edge-vertex" / "variants" / name
        stats = _write_large(d, case, V, F, meta | {"expected_samples_checked": 100,
                                                    "expected_samples_max_error": float(err),
                                                    "pixel_alignment": lattice_alignment(case["slice"], 2.0 ** -8)})
        sl = case["slice"]
        if previews and len(F) < 300_000:
            w = heat(V, F, sl, 12)
            items.append((f"02 {stats['faces']:,} faces (preview every 12 px)", w, sl))
        print(f"    {time.time() - t:.0f}s")
    if previews:
        family_montage("Scaling: finer tessellations (CPU reference, coarse preview)", items,
                       PREV / "overview-scaling.png", ncols=3)
