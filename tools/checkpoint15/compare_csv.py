"""Compare winding CSV exports written by two builds (checkpoint 15 before/after).

Usage: python compare_csv.py BEFORE_DIR AFTER_DIR OUTPUT_JSON

Input files are write_winding_csv exports (x,y,z,w[,w_fp64][,diagnostics...]).
Every CSV name present in BEFORE_DIR must exist in AFTER_DIR with the same
header and row count. Cells are compared exactly (NaN equals NaN); the report
also records the largest absolute difference per column so a reviewer can
judge any non-identical result. Exit code 1 when any file is missing,
mismatched or different. Standard library only.
"""
import csv
import json
import math
import sys
from pathlib import Path


def number(text):
    try:
        return float(text)
    except ValueError:
        return None


def same(a, b):
    if a == b:
        return True
    x, y = number(a), number(b)
    if x is None or y is None:
        return False
    return x == y or (math.isnan(x) and math.isnan(y))


def compare(before, after):
    with before.open(newline="", encoding="utf-8-sig") as f:
        rows_a = list(csv.reader(f))
    with after.open(newline="", encoding="utf-8-sig") as f:
        rows_b = list(csv.reader(f))
    result = {"file": before.name, "rows": max(len(rows_a) - 1, 0), "identical": True, "columns": {}}
    if not rows_a or not rows_b or rows_a[0] != rows_b[0] or len(rows_a) != len(rows_b):
        result.update(identical=False, error="header or row count differs",
                      header_before=rows_a[0] if rows_a else None, header_after=rows_b[0] if rows_b else None,
                      rows_after=max(len(rows_b) - 1, 0))
        return result
    for index, name in enumerate(rows_a[0]):
        differing, largest = 0, 0.0
        for row_a, row_b in zip(rows_a[1:], rows_b[1:]):
            a, b = row_a[index], row_b[index]
            if same(a, b):
                continue
            differing += 1
            x, y = number(a), number(b)
            if x is not None and y is not None and math.isfinite(x) and math.isfinite(y):
                largest = max(largest, abs(x - y))
            else:
                largest = math.inf
        if differing:
            result["identical"] = False
            result["columns"][name] = {"differing_rows": differing,
                                       "max_abs_difference": largest if math.isfinite(largest) else "non-finite"}
    return result


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    before, after, output = Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3])
    files = sorted(before.glob("*.csv"))
    report = {"before": str(before), "after": str(after), "files": [], "missing_after": [], "passed": True}
    if not files:
        report.update(passed=False, error="no CSV files in BEFORE_DIR")
    for path in files:
        other = after / path.name
        if not other.exists():
            report["missing_after"].append(path.name)
            report["passed"] = False
            continue
        item = compare(path, other)
        report["files"].append(item)
        report["passed"] &= item["identical"]
    output.write_text(json.dumps(report, indent=2), encoding="utf-8")
    for item in report["files"]:
        print(f"{'IDENTICAL' if item['identical'] else 'DIFFERENT'}  {item['file']}  ({item['rows']} rows)")
        for name, info in item["columns"].items():
            print(f"    {name}: {info['differing_rows']} rows, max |diff| {info['max_abs_difference']}")
    for name in report["missing_after"]:
        print(f"MISSING    {name}")
    print("Before/after numerical comparison " + ("PASSED" if report["passed"] else "FAILED"))
    sys.exit(0 if report["passed"] else 1)


if __name__ == "__main__":
    main()
