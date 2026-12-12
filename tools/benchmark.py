#!/usr/bin/env python3
"""Compare the baseline and current serializers with one synthetic dataset."""

import argparse
import csv
import hashlib
from pathlib import Path
import statistics
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
FLAGS = [
    "-O2", "-std=c11", "-Wall", "-Wextra", "-Wpedantic", "-Werror",
    "-D_POSIX_C_SOURCE=200809L", "-D_DARWIN_C_SOURCE", "-D_QNX_SOURCE", "-pthread",
]


def compile_case(cc, source, out, old):
    directory = source / "src"
    files = ["timing.c", "platform.c"]
    if not old:
        files.append("measurement.c")
    subprocess.run([
        cc, *FLAGS, "-I", str(directory),
        *(["-DWC_BASELINE"] if old else []),
        str(ROOT / "tools/benchmark.c"), *(str(directory / name) for name in files),
        "-o", str(out),
    ], check=True)


def run_report(directory):
    fixture = ROOT / "evidence/qnx-qemu-matrix-001/results/p10-02/comparison"
    start = time.perf_counter_ns()
    subprocess.run([
        sys.executable, str(ROOT / "tools/report.py"),
        "--baseline", str(fixture / "idle.csv"), "--baseline-summary", str(fixture / "idle.txt"),
        "--candidate", str(fixture / "loaded.csv"), "--candidate-summary", str(fixture / "loaded.txt"),
        "--manifest", str(fixture / "manifest.txt"), "--historical",
        "--output", str(directory / "report.html"),
    ], check=True)
    return time.perf_counter_ns() - start


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--baseline", type=Path, required=True, help="baseline Git source tree")
    parser.add_argument("--cc", default="cc")
    args = parser.parse_args()
    print(subprocess.check_output([args.cc, "--version"], text=True).splitlines()[0])
    print("100,000 identical synthetic input wakes per case; six alternating trials; process CPU time for summary and CSV")
    with tempfile.TemporaryDirectory() as temp:
        directory = Path(temp)
        compile_case(args.cc, args.baseline.resolve(), directory / "baseline", old=True)
        compile_case(args.cc, ROOT, directory / "updated", old=False)
        results = {"baseline": [], "updated": []}
        reports = []
        writer = csv.writer(sys.stdout, lineterminator="\n")
        writer.writerow(["trial", "version", "sample_bytes", "array_bytes_per_observation",
                         "summary_cpu_ns", "csv_cpu_ns", "p99_ns", "over_budget"])
        identity = None
        for trial in range(1, 7):
            order = ("baseline", "updated") if trial % 2 else ("updated", "baseline")
            for version in order:
                path = directory / "wakes.csv"
                row = list(map(int, subprocess.check_output([directory / version, path], text=True).split(",")))
                verification = (*row[-2:], hashlib.sha256(path.read_bytes()).hexdigest())
                if identity is None:
                    identity = verification
                if verification != identity:
                    raise RuntimeError("CSV bytes, p99 or over-budget count disagree")
                results[version].append(row)
                writer.writerow([trial, version, *row])
            reports.append(run_report(directory))
        print(f"Verified common p99_ns={identity[0]} over_budget={identity[1]} csv_sha256={identity[2]}")
        for version, rows in results.items():
            for index, name in [(2, "summary_cpu"), (3, "csv_cpu")]:
                data = [row[index] / 1_000_000 for row in rows]
                print(f"{version} {name}_ms median={statistics.median(data):.3f} "
                      f"range={min(data):.3f}–{max(data):.3f}")
        data = [ns / 1_000_000 for ns in reports]
        print(f"updated report_wall_ms median={statistics.median(data):.3f} "
              f"range={min(data):.3f}–{max(data):.3f} (baseline has no report)")


if __name__ == "__main__":
    main()
