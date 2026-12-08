"""Checkpoint 15 helper: runtime estimates and the final summary.

  python summarize.py estimate BENCHMARK_JSON WIDTH HEIGHT WARMUPS ITERATIONS
      Print the estimated wall-clock minutes for a --benchmark run at
      WIDTH x HEIGHT, scaled linearly by query count from a completed
      benchmark JSON. Each method runs WARMUPS+ITERATIONS times plus one
      isolated memory pass, after its setup.

  python summarize.py report RESULTS_DIR
      Write RESULTS_DIR/summary.md from the files run_rtx_checks.ps1 saved:
      ctest logs, numeric/compare.json, benchmark/*.json, benchmark/ladder.jsonl
      and viewer/*.json. Standard library only.
"""
import json
import re
import sys
from pathlib import Path

TARGET_MS = 16.6
TARGET_BYTES = 256_000_000


def estimate_minutes(path, width, height, warmups, iterations):
    report = json.loads(Path(path).read_text(encoding="utf-8-sig"))
    scale = width * height / report["queries"]
    total_ms = 0.0
    for method in report["methods"]:
        total_ms += method["setup_wall_ms"] + method["run_wall_ms"]["mean"] * scale * (warmups + iterations + 1)
    return total_ms / 60000.0


def fmt(value, digits=3):
    if value is None:
        return "n/a"
    if isinstance(value, bool):
        return "yes" if value else "no"
    if isinstance(value, float):
        return f"{value:.{digits}f}"
    return str(value)


def ctest_lines(directory):
    lines = []
    for log in sorted(directory.glob("ctest-*.log")):
        text = log.read_text(encoding="utf-8-sig", errors="replace")
        match = re.search(r"(\d+)% tests passed, (\d+) tests failed out of (\d+)", text)
        failed = re.findall(r"^\s*\d+ - (\S+) \(", text, flags=re.M)
        if match:
            lines.append(f"| {log.stem} | {match.group(3)} | {match.group(2)} | {', '.join(failed) or '-'} |")
        else:
            lines.append(f"| {log.stem} | ? | ? | log has no CTest summary |")
    return lines


def benchmark_rows(directory):
    rows, gpu = [], None
    for path in sorted(directory.glob("*.json")):
        report = json.loads(path.read_text(encoding="utf-8-sig"))
        gpu = gpu or report.get("gpu")
        full = report["resolution"] == [1920, 1080]
        for method in report["methods"]:
            g, w = method["gpu_compute_ms"], method["run_wall_ms"]
            memory = method["isolated_memory"]
            submissions = [s["submissions"] for s in method["samples"]]
            rows.append("| " + " | ".join([
                report["case_id"], f"{report['resolution'][0]}x{report['resolution'][1]}",
                f"{report['warmups']}/{report['iterations']}", method["method"],
                fmt(g["mean"]), fmt(g["median"]), fmt(g["p95"]), fmt(w["mean"]),
                fmt(sum(submissions) / len(submissions), 1),
                fmt(memory["device_local_peak_overhead_excluding_input_mesh_bytes"] / 1e6, 1),
                fmt(method["gpu_compute_target_met"]) if full else "(not 1080p)",
                fmt(method["tracked_device_overhead_target_met"]),
                fmt(method["repeat_values_identical"]),
                str(method["samples"][0]["work"].get("invalid", "?")),
            ]) + " |")
    return rows, gpu


def report(results):
    results = Path(results)
    out = ["# Checkpoint 15 RTX run", ""]
    meta = results / "run.json"
    if meta.exists():
        info = json.loads(meta.read_text(encoding="utf-8-sig"))
        out += [f"- {k}: {v}" for k, v in info.items()]
    rows, gpu = benchmark_rows(results / "benchmark")
    if gpu:
        out.append(f"- GPU: {gpu.get('name')} (driver {gpu.get('driver')}, Vulkan {gpu.get('api')})")
    out += ["", "## Tests", "", "| Run | Tests | Failed | Failed names |", "| --- | --- | --- | --- |"]
    out += ctest_lines(results / "ctest") or ["| (none) | | | |"]
    out += ["", "## Before/after numerical comparison (commit 5cebab0 vs this build)", ""]
    compare = results / "numeric" / "compare.json"
    if compare.exists():
        c = json.loads(compare.read_text(encoding="utf-8-sig"))
        out.append(f"Result: **{'PASSED' if c['passed'] else 'FAILED'}** "
                   f"({sum(f['identical'] for f in c['files'])}/{len(c['files'])} CSVs identical, missing: {c['missing_after'] or 'none'})")
        for f in c["files"]:
            if not f["identical"]:
                out.append(f"- {f['file']}: {f.get('error') or f['columns']}")
    else:
        out.append("Not run.")
    out += ["", "## Warm benchmarks (Release, validation off)", "",
            "GPU = summed GPU timestamps of winding work only (upload/readback excluded). "
            f"GPU target {TARGET_MS} ms applies to 1920x1080. Memory = tracked device-local overhead "
            f"excluding input mesh (target {TARGET_BYTES / 1e6:.0f} MB).", "",
            "| Case | Resolution | Warmup/iter | Method | GPU mean ms | GPU median | GPU p95 | Wall mean ms | Submits/run | Overhead MB | 16.6 ms met | 256 MB met | Repeat identical | Invalid |",
            "| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |"]
    out += rows or ["| (none) |"]
    ladder = results / "benchmark" / "ladder.jsonl"
    if ladder.exists():
        out += ["", "### Resolution ladder decisions", ""]
        for line in ladder.read_text(encoding="utf-8-sig").splitlines():
            if line.strip():
                d = json.loads(line)
                out.append(f"- {d['case']} {d['pair']} {d['resolution']}: {d['status']}"
                           + (f" (estimated {d['estimate_minutes']:.1f} min)" if d.get("estimate_minutes") is not None else ""))
    out += ["", "## Viewer profiles (Release, hidden window)", ""]
    for path in sorted((results / "viewer").glob("*.json")):
        p = json.loads(path.read_text(encoding="utf-8-sig"))
        keys = ["window_extent", "frames", "first_field_publication_ms", "update_publication_wall_ms", "completed_updates",
                "cancelled_updates", "display_compute_mean_ms", "frame_gpu_commands_mean_ms", "frame_submission_wall_mean_ms",
                "tracked_device_local_peak_bytes", "tracked_device_local_overhead_excluding_method_inputs_bytes",
                "estimated_current_swapchain_image_bytes"]
        out.append(f"- **{path.stem}**: " + "; ".join(f"{k}={json.dumps(p.get(k))}" for k in keys if k in p))
    (results / "summary.md").write_text("\n".join(out) + "\n", encoding="utf-8")
    print(f"Wrote {results / 'summary.md'}")


def main():
    if len(sys.argv) == 7 and sys.argv[1] == "estimate":
        print(f"{estimate_minutes(sys.argv[2], *map(int, sys.argv[3:7])):.3f}")
    elif len(sys.argv) == 3 and sys.argv[1] == "report":
        report(sys.argv[2])
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
