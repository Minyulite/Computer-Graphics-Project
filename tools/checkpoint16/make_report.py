"""Checkpoint 16 report: tables and figures from a run_experiments.ps1 results folder.

    python tools/checkpoint16/make_report.py results/checkpoint16/<timestamp>

Reads accuracy/ and ablation/ (index.jsonl, evaluation CSVs and .summary.json),
benchmark/ (benchmark JSON, ladder.jsonl) and the repository's testcases/*
generator.json (triangle and boundary-edge counts). Writes results.md,
figures/*.png and tables/*.csv inside the results folder. Needs numpy and
matplotlib; nothing is uploaded or fetched.
"""
from __future__ import annotations

import csv
import json
import sys
from pathlib import Path

import numpy as np
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402

REPO = Path(__file__).resolve().parents[2]
METHODS = ["brute_force", "paper_base", "paper_robust", "ray_retry"]
# Fixed method -> colour/marker mapping (categorical slots 1-4 of the reference palette).
COLOR = {"brute_force": "#257de0", "paper_base": "#f47230", "paper_robust": "#00b894", "ray_retry": "#f2a600"}
MARKER = {"brute_force": "o", "paper_base": "s", "paper_robust": "^", "ray_retry": "D"}
TEXT, GRID = "#191919", "#d9d9d9"
plt.rcParams.update({"font.size": 9, "axes.edgecolor": GRID, "axes.labelcolor": TEXT, "xtick.color": TEXT,
                     "ytick.color": TEXT, "axes.grid": True, "grid.color": GRID, "grid.linewidth": 0.6,
                     "axes.spines.top": False, "axes.spines.right": False, "figure.dpi": 150})


def read_json(path: Path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def read_jsonl(path: Path) -> list[dict]:
    if not path.exists():
        return []
    return [json.loads(line) for line in path.read_text(encoding="utf-8-sig").splitlines() if line.strip()]


def fmt(value, digits=3, sci=False):
    if value is None:
        return "n/a"
    if isinstance(value, bool):
        return "yes" if value else "no"
    if isinstance(value, float):
        return f"{value:.{digits}e}" if sci else f"{value:.{digits}f}"
    return str(value)


def pct(value):
    return "n/a" if value is None else f"{100 * value:.2f}%"


def mesh_stats(case_id: str) -> dict:
    """Triangle/boundary counts from the repository's generator.json for a case id."""
    base, _, variant = case_id.partition("/")
    folder = REPO / "testcases" / base / ("variants/" + variant if variant else "")
    path = folder / "generator.json"
    if path.exists():
        stats = read_json(path).get("stats", {})
        return {"faces": stats.get("faces"), "boundary": stats.get("boundary_edges_B")}
    return {"faces": None, "boundary": None}


def table(header: list[str], rows: list[list], path: Path | None = None) -> str:
    if path:
        path.parent.mkdir(parents=True, exist_ok=True)
        with open(path, "w", newline="", encoding="utf-8") as f:
            csv.writer(f).writerows([header, *rows])
    lines = ["| " + " | ".join(header) + " |", "|" + "---|" * len(header)]
    lines += ["| " + " | ".join(str(c) for c in row) + " |" for row in rows]
    return "\n".join(lines)


# Accuracy ------------------------------------------------------------------------------
def accuracy_records(folder: Path) -> list[dict]:
    """One record per (run, method), deduplicated so a method measured twice on one query set appears once."""
    records, seen = [], set()
    for entry in read_jsonl(folder / "index.jsonl"):
        summary_path = folder / (entry["csv"] + ".summary.json")
        if not summary_path.exists():
            records.append({**entry, "method": entry["pair"], "error": True})
            continue
        summary = read_json(summary_path)
        expected = summary.get("reference_vs_saved_expected", {}).get("distance_filtered")
        for m in summary["methods"]:
            key = (entry["case"], entry["source"], m["method"])
            if key in seen:
                continue
            seen.add(key)
            f, w = m["distance_filtered"], m["work_eligible_queries"]
            records.append({**entry, "error": False, "method": m["method"], "queries": summary["queries"],
                            "excluded": summary["excluded"], "eligible": summary["eligible"],
                            "mae": f["mae_finite_pairs"], "max": f["max_error_finite_pairs"],
                            "agreement": f["classification_agreement"], "nonfinite": f["nonfinite_values"],
                            "passed": f["passed"], "patch": w["patch_fraction"], "retried": w["retried_fraction"],
                            "fallback": w["fallback_fraction"], "compute_ms": m["timing"]["compute_ms"],
                            "expected_mae": expected and expected["mae_finite_pairs"],
                            "expected_max": expected and expected["max_error_finite_pairs"],
                            "expected_passed": expected and expected["passed"]})
    return records


def accuracy_section(out: Path) -> list[str]:
    records = accuracy_records(out / "accuracy")
    if not records:
        return ["## Accuracy", "", "No accuracy runs in this folder."]
    header = ["case", "queries", "method", "eligible", "MAE", "max abs err", "class. agree", "patch", "retried",
              "fallback", "target", "ref vs saved (max)"]
    rows = []
    for r in records:
        if r["error"]:
            rows.append([r["case"], r["source"], r["method"], "run failed", *[""] * 8])
            continue
        rows.append([r["case"], r["source"], r["method"], f"{r['eligible']}/{r['queries']}", fmt(r["mae"], 2, True),
                     fmt(r["max"], 2, True), pct(r["agreement"]), pct(r["patch"]), pct(r["retried"]),
                     pct(r["fallback"]), "pass" if r["passed"] else "MISS",
                     "-" if r["expected_max"] is None else f"{fmt(r['expected_max'], 1, True)} ({'ok' if r['expected_passed'] else 'MISS'})"])
    missed = [r for r in records if not r["error"] and not r["passed"]]
    lines = ["## Accuracy (FP64 Vulkan reference, distance-filtered)", "",
             "Targets: MAE <= 1e-4 and classification agreement >= 99.99% over queries farther than the "
             "manifest's surface-exclusion distance. Work fractions are over eligible queries. The last column "
             "checks the FP64 reference against the saved expected values.", "",
             table(header, rows, out / "tables" / "accuracy.csv"), ""]
    lines.append(f"Target missed in {len(missed)} of {sum(not r['error'] for r in records)} method/query-set rows"
                 + (": " + ", ".join(f"{r['case']} {r['source']} {r['method']}" for r in missed) if missed else "."))
    return lines


def ablation_section(out: Path) -> list[str]:
    records = accuracy_records(out / "ablation")
    if not records:
        return []
    rows = [[r["case"], r["source"].removeprefix("slice"), r["method"], f"{r['excluded']}/{r['queries']}",
             fmt(r["mae"], 2, True), fmt(r["max"], 2, True), pct(r["agreement"]), pct(r["patch"] if r["method"] == "paper_robust" else r["retried"])]
            for r in records if not r["error"]]
    return ["## Resolution ablation at a fixed extent", "",
            "Base manifests with `--resolution`: the slice keeps its physical extent, so only the sampling density "
            "changes (the `res-*` variants also change the extent and are not used here).", "",
            table(["case", "resolution", "method", "excluded", "MAE", "max abs err", "class. agree", "patch / retried"],
                  rows, out / "tables" / "ablation.csv")]


# Heatmaps ------------------------------------------------------------------------------
def heatmap(csv_path: Path, figure: Path, title: str) -> bool:
    summary = read_json(Path(str(csv_path) + ".summary.json"))
    width, height = summary["resolution"] if summary.get("resolution") else (None, None)
    if not width:
        return False
    data = np.genfromtxt(csv_path, delimiter=",", names=True)
    methods = [m["method"] for m in summary["methods"]]
    excluded = data["excluded"].astype(bool).reshape(height, width)
    grid = lambda column: np.ma.masked_where(excluded, data[column].reshape(height, width))  # noqa: E731
    panels = [("FP64 reference", grid("w_reference_fp64"), "value")]
    panels += [(m, grid(f"{m}_w"), "value") for m in methods]
    panels += [(f"|{m} - reference|", grid(f"{m}_abs_error"), "error") for m in methods]
    values = np.concatenate([p[1].compressed() for p in panels if p[2] == "value"] or [np.zeros(1)])
    errors = np.concatenate([p[1].compressed() for p in panels if p[2] == "error"] or [np.zeros(1)])
    values=values[np.isfinite(values)]; errors=errors[np.isfinite(errors)]
    vmin, vmax = min(0.,float(values.min())) if values.size else 0., max(1.,float(values.max())) if values.size else 1.
    floor = 1e-9
    emax = max(float(errors.max()) if errors.size else floor, 1e-4)
    fig, axes = plt.subplots(2, 3, figsize=(11, 4.6), constrained_layout=True)
    value_cmap = plt.get_cmap("Blues").copy(); value_cmap.set_bad("#ff00ff")
    error_cmap = plt.get_cmap("Oranges").copy(); error_cmap.set_bad("#ff00ff")
    layout = [panels[0], panels[1], panels[2], None, panels[3], panels[4]]
    for ax, panel in zip(axes.flat, layout):
        ax.grid(False)
        if panel is None:
            ax.axis("off")
            ax.text(0, 0.5, f"{width} x {height} slice\n{summary['excluded']} grey pixels are within the\n"
                    f"surface-exclusion distance ({summary['surface_exclusion_distance']})\nand are not scored. Magenta = invalid.",
                    color=TEXT, va="center", transform=ax.transAxes)
            continue
        name, image, kind = panel
        if kind == "value":
            im = ax.imshow(image, origin="lower", cmap=value_cmap, vmin=vmin, vmax=vmax, interpolation="nearest")
            fig.colorbar(im, ax=ax, shrink=0.85, label="winding number")
        else:
            clipped = np.ma.maximum(image, floor)
            im = ax.imshow(clipped, origin="lower", cmap=error_cmap, norm=matplotlib.colors.LogNorm(floor, emax),
                           interpolation="nearest")
            fig.colorbar(im, ax=ax, shrink=0.85, label=f"absolute error (log, floor {floor:g})")
        overlay=np.zeros((height,width,4)); overlay[excluded]=[.74,.74,.74,1]
        ax.imshow(overlay,origin="lower",interpolation="nearest")
        ax.set_title(name, color=TEXT, fontsize=9)
        ax.set_xticks([]); ax.set_yticks([])
    fig.suptitle(title, color=TEXT)
    figure.parent.mkdir(parents=True, exist_ok=True)
    fig.savefig(figure); plt.close(fig)
    return True


def heatmap_section(out: Path) -> list[str]:
    lines = ["## Slice heatmaps", ""]
    candidates = []
    for folder in ("accuracy", "ablation"):
        for entry in read_jsonl(out / folder / "index.jsonl"):
            if entry["source"].startswith("slice") and entry["manifest_pair"] and (out / folder / entry["csv"]).exists():
                candidates.append((folder, entry))
    # Base cases at every resolution, plus variants chosen for the robustness argument.
    wanted = lambda e: e["variant"] is None or e["variant"] in {  # noqa: E731
        "small-hole", "aligned-slice-64x36", "offset-1e-06", "soup-shrink-0.7", "unweld-r1.0"}
    done = set()
    for folder, entry in candidates:
        key = (entry["case"], entry["source"])
        if not wanted(entry) or key in done:
            continue
        done.add(key)
        name = f"heatmap__{entry['tag']}.png"
        if heatmap(out / folder / entry["csv"], out / "figures" / name, f"{entry['case']}  {entry['source']}  ({entry['pair']})"):
            lines += [f"![{entry['case']} {entry['source']}](figures/{name})", ""]
    return lines if len(lines) > 2 else []


# Performance ---------------------------------------------------------------------------
def benchmark_records(out: Path) -> list[dict]:
    records = []
    for path in sorted((out / "benchmark").glob("*.json")):
        report = read_json(path)
        for m in report["methods"]:
            dispatches = sorted({s["dispatches"] for s in m["samples"]})
            records.append({"case": report["case_id"], "resolution": tuple(report["resolution"]), "queries": report["queries"],
                            "method": m["method"], "gpu_mean": m["gpu_compute_ms"]["mean"], "gpu_median": m["gpu_compute_ms"]["median"],
                            "gpu_p95": m["gpu_compute_ms"]["p95"], "wall_mean": m["run_wall_ms"]["mean"], "setup": m["setup_wall_ms"],
                            "dispatches": "/".join(map(str, dispatches)), "peak_bytes": m["isolated_memory"]["device_local_peak_overhead_excluding_input_mesh_bytes"],
                            "total_peak_bytes":m["isolated_memory"]["peak_bytes"], "warmups":report["warmups"],
                            "invalid_counts":"/".join(map(str,sorted({s['work']['invalid'] for s in m['samples']}))),
                            "identical": m["repeat_values_identical"], "runs": len(m["samples"]),
                            "fingerprint": m["samples"][0]["fingerprint"] if m["samples"] else None, "gpu": report["gpu"]["name"]})
    return records


def line_plot(ax, series: dict[str, list[tuple[float, float]]], xlabel: str, ylabel: str, logx=True):
    """One line per method; identity is carried by colour, marker shape and the legend."""
    for method in METHODS:
        points = sorted(series.get(method, []))
        if not points:
            continue
        x, y = zip(*points)
        ax.plot(x, y, color=COLOR[method], marker=MARKER[method], markersize=5, linewidth=2, label=method)
    ax.set_xscale("log" if logx else "linear"); ax.set_yscale("log")
    ax.set_xlabel(xlabel); ax.set_ylabel(ylabel)


def performance_section(out: Path) -> list[str]:
    records = benchmark_records(out)
    if not records:
        return ["## Performance", "", "No benchmark runs in this folder."]
    figures = out / "figures"; figures.mkdir(parents=True, exist_ok=True)
    lines = ["## Performance (Release, validation off)", "", f"GPU: {records[0]['gpu']}. Times are GPU timestamp "
             "compute milliseconds per full evaluation (mean over measured runs, order alternated); memory is the "
             "device-local overhead excluding original mesh storage. Warmup count is explicit; zero means a cold allocation sample. "
             "The tracker excludes driver-private allocations and swapchains. The memory target is 256,000,000 bytes.", ""]
    baseline={(r['case'],r['resolution']):r['gpu_mean'] for r in records if r['method']=='brute_force'}
    rows = [[r["case"], f"{r['resolution'][0]}x{r['resolution'][1]}", r["method"], fmt(r["gpu_mean"], 2), fmt(r["gpu_median"], 2),
             fmt(r["gpu_p95"], 2), fmt(r['queries']/r['gpu_mean']/1000,2) if r['gpu_mean'] else 'n/a',
             fmt(baseline.get((r['case'],r['resolution']),0)/r['gpu_mean'],2) if baseline.get((r['case'],r['resolution'])) and r['gpu_mean'] else 'n/a',
             fmt(r["setup"], 1), r["dispatches"], fmt(r["peak_bytes"] / 1e6, 2), r["warmups"], r["runs"],
             r["invalid_counts"],fmt(r["identical"]), r["fingerprint"]] for r in records]
    lines += [table(["case", "resolution", "method", "GPU mean ms", "median", "p95", "Mqueries/s", "speedup vs BF", "setup ms", "dispatches",
                     "overhead MB", "warmups", "runs", "raw invalid", "repeat identical", "fingerprint"], rows, out / "tables" / "performance.csv"), ""]

    bases = sorted({r["case"] for r in records if "/" not in r["case"]})
    if bases:
        fig, axes = plt.subplots(1, len(bases), figsize=(4 * len(bases), 3.4), constrained_layout=True, squeeze=False)
        for ax, case in zip(axes[0], bases):
            series = {}
            for r in records:
                if r["case"] == case:
                    series.setdefault(r["method"], []).append((r["queries"], r["gpu_mean"]))
            line_plot(ax, series, "queries (slice pixels)", "GPU compute ms")
            ax.set_title(case, color=TEXT)
        axes[0][0].legend(frameon=False, fontsize=8)
        fig.savefig(figures / "resolution_scaling.png"); plt.close(fig)
        lines += ["### Resolution ladder (fixed extent)", "", "![GPU time vs query count](figures/resolution_scaling.png)", ""]
        ladder = read_jsonl(out / "benchmark" / "ladder.jsonl")
        skipped = [e for e in ladder if e["status"].startswith("skipped")]
        if skipped:
            lines += ["Skipped ladder steps (estimate from the previous step):", "",
                      table(["case", "pair", "resolution", "status", "estimate min"],
                            [[e["case"], e["pair"], e["resolution"], e["status"], fmt(e["estimate_minutes"], 1)] for e in skipped]), ""]

    for prefix, label, key, xlabel in (("01-typical", "triangle count (case 01)", "faces", "triangles"),
                                       ("02-edge-vertex", "triangle count (case 02)", "faces", "triangles"),
                                       ("03-high-boundary", "boundary edges (case 03)", "boundary", "oriented boundary edges |B|")):
        group = [r for r in records if r["case"].split("/")[0] == prefix and r["resolution"] == (64, 36)
                 and (r["case"] == prefix or r["case"].split("/")[1].startswith(("scale", "unweld")))]
        series = {}
        table_rows = []
        for r in group:
            x = mesh_stats(r["case"])[key]
            if x is None:
                continue
            series.setdefault(r["method"], []).append((x, r["gpu_mean"]))
            table_rows.append([r["case"], x, r["method"], fmt(r["gpu_mean"], 2), r["dispatches"]])
        if len({p[0] for s in series.values() for p in s}) < 2:
            continue
        fig, ax = plt.subplots(figsize=(5.2, 3.4), constrained_layout=True)
        line_plot(ax, series, xlabel, "GPU compute ms (64 x 36)",logx=key!="boundary")
        if key=="boundary": ax.set_xscale("symlog",linthresh=1); ax.set_xlim(left=0)  # counts are never negative
        ax.set_title(label, color=TEXT); ax.legend(frameon=False, fontsize=8)
        name = f"sweep_{prefix}.png"
        fig.savefig(figures / name); plt.close(fig)
        lines += [f"### Sweep: {label}", "", f"![{label}](figures/{name})", "",
                  table(["case", xlabel, "method", "GPU mean ms", "dispatches"], sorted(table_rows, key=lambda r: (r[2], r[1]))), ""]
    return lines


def main() -> None:
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    out = Path(sys.argv[1]).resolve()
    run = read_json(out / "run.json") if (out / "run.json").exists() else {}
    lines = ["# Checkpoint 16 results", "",
             f"Commit `{run.get('commit', '?')}` on `{run.get('branch', '?')}`, started {run.get('started', '?')}"
             + (" (uncommitted changes present)" if run.get("uncommitted_changes") else "") + ".", ""]
    if run.get("skipped_manifests"):
        lines += ["**Manifests not run:** " + "; ".join(run["skipped_manifests"]), ""]
    failures = out / "failures.txt"
    if failures.exists():
        lines += ["**Runs that did not complete:**", ""] + [f"- {l}" for l in failures.read_text(encoding="utf-8-sig").splitlines() if l.strip()] + [""]
    for section in (accuracy_section, ablation_section, performance_section, heatmap_section):
        lines += section(out) + [""]
    (out / "results.md").write_text("\n".join(lines), encoding="utf-8")
    print(f"Wrote {out / 'results.md'}")


if __name__ == "__main__":
    main()
