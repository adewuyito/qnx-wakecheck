#!/usr/bin/env python3
"""Verify a matrix capture with Python's standard library and print derived CSV."""
import csv
from pathlib import Path
import re
import sys

RELEASES = 1000
MS_NS = 1_000_000
RESULTS = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).parent / "results"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def read_exit(path):
    return int(path.read_text().strip())


def read_numbers(text):
    return {key: int(value) for key, value in re.findall(r"\b([a-z][a-z0-9_]*)=(\d+)\b", text)}


def verify_run(comparison, condition, period):
    report = (comparison / f"{condition}.txt").read_text()
    cli_exit = read_exit(comparison / f"{condition}.exit")
    require(cli_exit in (0, 1), f"{condition}: measurement error (exit {cli_exit})")
    require("os=QNX release=8.0.0 " in report, f"{condition}: expected QNX 8.0.0")
    stats = read_numbers(report)
    require(
        (stats["period_ms"], stats["budget_us"], stats["scheduled_releases"])
        == (period, 1000, RELEASES),
        f"{condition}: unexpected probe settings",
    )
    require(
        (stats["cpus_online"], stats["scheduling_policy"], stats["scheduling_priority"])
        == (1, 2, 10),
        f"{condition}: expected one vCPU and SCHED_RR at priority 10",
    )
    latencies = []
    accounted_through = 0
    skipped_before = 0
    skipped_after = 0
    epoch = None
    with (comparison / f"{condition}.csv").open(newline="") as raw:
        rows = csv.DictReader(raw)
        require(
            rows.fieldnames == ["release_index", "deadline_ns", "wake_ns", "lateness_ns", "skipped_after"],
            f"{condition}: unexpected CSV header",
        )
        for row in rows:
            index, deadline, wake, observed, after = (
                int(row[column]) for column in rows.fieldnames
            )
            require(accounted_through < index <= RELEASES, f"{condition}: invalid release {index}")
            start = deadline - index * period * MS_NS
            if epoch is None:
                epoch = start
            require(start == epoch, f"{condition}: inconsistent deadline at release {index}")
            lateness = wake - deadline
            require(lateness == observed >= 0, f"{condition}: inconsistent wake at release {index}")
            require(
                after == min(lateness // (period * MS_NS), RELEASES - index),
                f"{condition}: inconsistent skipped-after count at release {index}",
            )
            skipped_before += index - accounted_through - 1
            skipped_after += after
            accounted_through = index + after
            latencies.append(lateness)
    skipped_before += RELEASES - accounted_through
    measured = len(latencies)
    skipped = skipped_before + skipped_after
    require(measured + skipped == RELEASES, f"{condition}: releases do not reconcile")
    ordered = sorted(latencies)
    p99 = ordered[(99 * measured + 99) // 100 - 1] if measured else None
    maximum = ordered[-1] if measured else None
    counts = {budget: sum(late > budget * MS_NS for late in ordered) for budget in (1, 2, 5)}
    verdicts = {budget: "FAIL" if count or skipped else "PASS" for budget, count in counts.items()}
    expected = {
        "sample_count": measured,
        "skipped_releases": skipped,
        "skipped_before_sleep": skipped_before,
        "p99_lateness_ns": p99,
        "max_lateness_ns": maximum,
        "over_budget": counts[1],
    }
    for field, value in expected.items():
        require(stats.get(field) == value, f"{condition}: {field} disagrees with raw CSV")
    require(cli_exit == int(verdicts[1] == "FAIL"), f"{condition}: exit disagrees with raw CSV")
    require(f"result={verdicts[1]}" in report, f"{condition}: verdict disagrees with raw CSV")
    return [
        condition, measured, skipped, skipped_before, p99, maximum, counts[1],
        cli_exit, counts[2], verdicts[2], counts[5], verdicts[5],
    ]


def verify_pair(pair, period):
    harness_exit = read_exit(pair / "compare.exit")
    if harness_exit:
        explanation = (pair / "compare.txt").read_text().strip()
        raise ValueError(f"harness exit {harness_exit}: {explanation}")
    comparison = pair / "comparison"
    manifest = (comparison / "manifest.txt").read_text()
    settings = read_numbers(manifest)
    require("QNX noname 8.0.0 " in manifest, "missing QNX 8.0.0 guest version")
    require(
        (settings["complete"], settings["workers"], settings["worker_seconds"], settings["warmup_seconds"])
        == (1, 1, 45, 1),
        "unexpected harness completion or worker settings",
    )
    worker = read_numbers((comparison / "worker-0.txt").read_text())
    require(
        (worker["seconds"], worker["scheduling_policy"], worker["scheduling_priority"])
        == (45, 2, 10),
        "unexpected CPU worker settings",
    )
    runs = [verify_run(comparison, condition, period) for condition in ("idle", "loaded")]
    return [[pair.name, period, harness_exit, *run] for run in runs]


writer = csv.writer(sys.stdout, lineterminator="\n")
writer.writerow([
    "pair", "period_ms", "harness_exit", "condition", "measured_wakes", "skipped_releases",
    "skipped_before_sleep", "p99_ns", "max_ns", "over_1ms", "actual_cli_exit_1ms",
    "over_2ms", "hypothetical_verdict_2ms", "over_5ms", "hypothetical_verdict_5ms",
])
incomplete = 0
for period in (10, 25):
    for repeat in range(1, 4):
        pair = RESULTS / f"p{period}-{repeat:02}"
        try:
            writer.writerows(verify_pair(pair, period))
        except (OSError, ValueError, KeyError) as error:
            print(f"Excluded {pair.name}: {error}", file=sys.stderr)
            incomplete += 1
if incomplete:
    sys.exit(2)
