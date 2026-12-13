#!/usr/bin/env python3
"""Build a self-contained report from Wakecheck CSV and companion metadata."""
from __future__ import annotations

import argparse
import csv
from dataclasses import dataclass
from html import escape
from itertools import islice
import json
from math import log1p
from pathlib import Path
import re
from statistics import median_low
import tempfile
from typing import NamedTuple

HEADER = ["release_index", "deadline_ns", "wake_ns", "lateness_ns", "skipped_after"]
NS_PER_MS = 1_000_000
MAX_NS = (1 << 64) - 1
METRICS = [
    ("Median (p50)", "p50_lateness_ns", "ms"),
    ("p95", "p95_lateness_ns", "ms"),
    ("p99", "p99_lateness_ns", "ms"),
    ("Maximum", "max_lateness_ns", "ms"),
    ("Over-budget wakes", "over_budget", ""),
    ("Over-budget wake percentage", "over_budget_percentage", "%"),
    ("Observed wakes", "observed_wakes", ""),
    ("Skipped releases", "skipped_releases", ""),
    ("Skip percentage", "skip_percentage", "%"),
    ("Longest skip sequence", "longest_skip_sequence", ""),
]


@dataclass(frozen=True)
class Configuration:
    period_us: int
    budget_us: int
    releases: int


class Wake(NamedTuple):
    release: int
    lateness_ns: int
    wake_ns: int


class WakeInterval(NamedTuple):
    first: Wake
    last: Wake

    @property
    def duration_ns(self):
        return self.last.wake_ns - self.first.wake_ns


@dataclass
class Capture:
    path: Path
    summary: Path | None
    configuration: Configuration
    platform: dict
    wakes: list[Wake]
    gaps: list
    statistics: dict
    longest_interval: WakeInterval | None

    @property
    def reasons(self):
        return [
            label for field, label in [
                ("over_budget", "BUDGET_EXCEEDED"),
                ("skipped_releases", "RELEASES_SKIPPED"),
            ] if self.statistics[field]
        ]


def numbers(text):
    return {key: int(value) for key, value in re.findall(r"\b([a-z][a-z0-9_]*)=(\d+)\b", text)}


def lines(text):
    return dict(line.split("=", 1) for line in text.splitlines() if "=" in line)


def metadata(path):
    if path is None:
        return {}, {}, {}, None
    text = path.read_text(encoding="utf-8")
    if text.lstrip().startswith("{"):
        obj = json.loads(text)
        if obj.get("schema_version") != 1 or obj.get("tool") != "qnx-wakecheck":
            raise ValueError(f"{path.name}: expected a Wakecheck schema version 1 summary")
        return obj["configuration"], obj["platform"], obj["results"], obj["verdict"]
    values, fields = numbers(text), lines(text)
    system = re.search(r"^os=(\S+) release=(\S+) version=(.+) machine=(\S+)$", text, re.M)
    platform = {
        "backend": fields.get("backend"), "build_target": None,
        "cpu_count": values.get("cpus_online"),
        "scheduling_policy": values.get("scheduling_policy"),
        "scheduling_priority": values.get("scheduling_priority"),
        "clock_resolution_ns": values.get("clock_resolution_ns"),
    }
    if system:
        platform.update(zip(("os", "version", "os_build", "machine"), system.groups()))
    settings = {
        "period_us": values["period_ms"] * 1000 if "period_ms" in values else None,
        "budget_us": values.get("budget_us"),
        "scheduled_releases": values.get("scheduled_releases"),
    }
    if "sample_count" in values:
        values["observed_wakes"] = values["sample_count"]
    for key in ("skip_percentage", "over_budget_percentage"):
        value = re.search(rf"\b{key}=([0-9]+(?:\.[0-9]+)?|unavailable)\b", text)
        if value:
            values[key] = None if value[1] == "unavailable" else float(value[1])
    status = re.search(r"\bresult=(PASS|FAIL)\b", text)
    return settings, platform, values, {"status": status[1]} if status else None


def config_for(args, companion, manifest):
    provided = (
        ("period_us", args.period_ms * 1000 if args.period_ms is not None else None,
         manifest.get("period_ms", 0) * 1000 if "period_ms" in manifest else None),
        ("budget_us", args.budget_us, manifest.get("budget_us")),
        ("scheduled_releases", args.samples, manifest.get("scheduled_releases")),
    )
    result = []
    for key, explicit, captured in provided:
        values = [v for v in (explicit, captured, companion.get(key)) if v is not None]
        if not values:
            raise ValueError(f"{key} is unavailable; supply a companion summary, manifest, or explicit setting")
        if any(type(value) is not int or value != values[0] for value in values):
            raise ValueError(f"conflicting or invalid values for {key}")
        result.append(values[0])
    period, budget, releases = result
    if (not 1000 <= period <= 60_000_000 or period % 1000 or not 0 <= budget <= 60_000_000
            or not 1 <= releases <= 1_000_000 or releases * period > 3_600_000_000):
        raise ValueError("configuration is outside Wakecheck limits")
    return Configuration(period, budget, releases)


def uint(value):
    if value is None or not re.fullmatch(r"[0-9]{1,20}", value):
        raise ValueError("expected an unsigned decimal integer")
    result = int(value)
    if result > MAX_NS:
        raise ValueError("integer exceeds uint64")
    return result


def read_csv(path, config):
    wakes, gaps = [], []
    previous, after_total, epoch = 0, 0, None
    period = config.period_us * 1000
    with path.open(newline="", encoding="utf-8") as raw:
        reader = csv.DictReader(raw, strict=True)
        if reader.fieldnames != HEADER:
            raise ValueError(f"{path.name}: unexpected Wakecheck CSV header")
        for row in reader:
            try:
                if None in row:
                    raise ValueError("extra CSV columns")
                index, deadline, wake, late, after = (uint(row[key]) for key in HEADER)
                if not previous < index <= config.releases:
                    raise ValueError("release index is repeated, skipped-after, out of order or out of range")
                start = deadline - index * period
                if start < 0 or start + config.releases * period > MAX_NS or (epoch is not None and epoch != start):
                    raise ValueError("deadline disagrees with the absolute schedule")
                if late != wake - deadline:
                    raise ValueError("lateness disagrees with wake minus deadline")
                if after != min(late // period, config.releases - index):
                    raise ValueError("skipped_after disagrees with lateness")
                last = wakes[-1].release if wakes else 0
                if index > last + 1:
                    gaps.append((last + 1, index - 1))
                wakes.append(Wake(index, late, wake))
                epoch, previous = start, index + after
                after_total += after
            except ValueError as error:
                raise ValueError(f"{path.name}:{reader.line_num}: {error}") from error
    last = wakes[-1].release if wakes else 0
    if last < config.releases:
        gaps.append((last + 1, config.releases))
    return wakes, gaps, after_total


def describe(path, summary, args, manifest):
    companion, platform, expected, verdict = metadata(summary)
    config = config_for(args, companion, manifest)
    wakes, gaps, after = read_csv(path, config)
    latency = sorted(wake.lateness_ns for wake in wakes)
    n = len(latency)
    skipped = sum(last - first + 1 for first, last in gaps)
    if n + skipped != config.releases:
        raise ValueError(f"{path.name}: releases do not reconcile")
    over = sum(late > config.budget_us * 1000 for late in latency)
    stats = {
        "observed_wakes": n, "over_budget": over, "skipped_releases": skipped,
        "skipped_before_sleep": skipped - after,
        "longest_skip_sequence": max((last - first + 1 for first, last in gaps), default=0),
        "skip_percentage": 100 * skipped / config.releases,
        "over_budget_percentage": 100 * over / n if n else None,
        "min_lateness_ns": latency[0] if n else None,
        "max_lateness_ns": latency[-1] if n else None,
        "mean_lateness_ns": sum(latency) // n if n else None,
        **{f"p{p}_lateness_ns": latency[(p * n + 99) // 100 - 1] if n else None
           for p in (50, 90, 95, 99)},
    }
    for key, value in stats.items():
        if key in expected:
            reported = expected[key]
            if isinstance(value, float):
                valid = type(reported) in (float, int) and abs(reported - value) <= 0.00005 + 1e-10
            else:
                valid = type(reported) is type(value) and reported == value
            if not valid:
                raise ValueError(f"{path.name}: companion {key} disagrees with CSV")
    intervals = (WakeInterval(first, last) for first, last in zip(wakes, islice(wakes, 1, None)))
    longest_interval = max(intervals, key=lambda interval: interval.duration_ns, default=None)
    capture = Capture(path, summary, config, platform, wakes, gaps, stats, longest_interval)
    if verdict:
        status = "FAIL" if capture.reasons else "PASS"
        if (verdict.get("status") != status
                or ("exit_code" in verdict and verdict["exit_code"] != int(bool(capture.reasons)))
                or ("reasons" in verdict and verdict["reasons"] != capture.reasons)):
            raise ValueError(f"{path.name}: companion verdict disagrees with CSV")
    return capture


def display(value, units=""):
    if value is None or value == "unavailable":
        return "Unavailable"
    if units == "ms":
        return f"{value / NS_PER_MS:,.3f} ms"
    if units == "%":
        return f"{value:,.4f}%"
    return f"{value:,}" if isinstance(value, int) else str(value)


def comparison_table(captures):
    paired = len(captures) == 2
    columns = "".join(f"<th>{label}</th>" for label, _ in captures)
    if paired:
        columns += "<th>Absolute change</th><th>Relative change</th>"
    rows = []
    for label, key, units in METRICS:
        values = [capture.statistics[key] for _, capture in captures]
        cells = "".join(f"<td>{display(value, units)}</td>" for value in values)
        if paired:
            base, candidate = values
            if base is None or candidate is None:
                cells += "<td>Unavailable</td><td>Unavailable</td>"
            else:
                change = candidate - base
                delta = display(abs(change), units)
                if units == "%":
                    delta = f"{abs(change):,.4f} pp"
                if change:
                    delta = ("+" if change > 0 else "−") + delta
                ratio = f"{100 * change / base:+.1f}%" if base else "Undefined"
                cells += f"<td>{delta}</td><td>{ratio}</td>"
        rows.append(f"<tr><th scope='row'>{label}</th>{cells}</tr>")
    return f"<div class='scroll'><table><thead><tr><th>Metric</th>{columns}</tr></thead><tbody>{''.join(rows)}</tbody></table></div>"


def interval_timeline(capture, window_ns):
    interval = capture.longest_interval
    period = capture.configuration.period_us * 1000
    epoch = interval.first.wake_ns - interval.first.lateness_ns - interval.first.release * period
    first_ns = interval.first.wake_ns - epoch
    last_ns = interval.last.wake_ns - epoch
    left = max(0, (first_ns + last_ns - window_ns) // 2)
    right = left + window_ns
    first = max(1, (left + period - 1) // period)
    last = min(capture.configuration.releases, right // period)
    stride = max(1, (last - first + 200) // 200)

    def x(time_ns):
        return 112 + 618 * (time_ns - left) / window_ns

    def ticks(releases, y):
        return "".join(f"M{x(release * period):.2f} {y}v10" for release in releases)

    skipped = set()
    for start, end in capture.gaps:
        start, end = max(start, first), min(end, last)
        if start <= end:
            skipped.update(range((start - first) // stride, (end - first) // stride + 1))
    scheduled_marks = ticks(range(first, last + 1, stride), 21)
    skipped_marks = ticks((first + bucket * stride for bucket in sorted(skipped)), 73)
    wake_marks = {round(x(wake.wake_ns - epoch), 1) for wake in capture.wakes
                  if left <= wake.wake_ns - epoch <= right}
    dots = "".join(f"<circle class='wake' cx='{mark:.1f}' cy='52' r='2.5'/>"
                   for mark in sorted(wake_marks))
    start_x, end_x = x(first_ns), x(last_ns)
    sampling = f" One scheduled tick and skip marker at most per {stride} releases." if stride > 1 else ""
    return f"""<figure class="interval-plot"><svg role="img"
    aria-label="Scheduled releases, observed wakes and skips around the longest interval" viewBox="0 0 760 128">
    <rect class="interval-band" x="{start_x:.2f}" y="10" width="{end_x - start_x:.2f}" height="77"/>
    <path class="axis" d="M112 26H730M112 52H730M112 78H730M112 95H730"/>
    <text x="8" y="30">Scheduled</text><text x="8" y="56">Observed wakes</text><text x="8" y="82">Skipped</text>
    <path class="scheduled-mark" d="{scheduled_marks}"/><path class="skip" d="{skipped_marks}"/>
    <path class="interval-line" d="M{start_x:.2f} 52H{end_x:.2f}"/>{dots}
    <circle class="interval-end" cx="{start_x:.2f}" cy="52" r="4"/>
    <circle class="interval-end" cx="{end_x:.2f}" cy="52" r="4"/>
    <text x="112" y="111">{left / NS_PER_MS:,.3f}</text>
    <text x="730" y="111" text-anchor="end">{right / NS_PER_MS:,.3f}</text>
    <text x="421" y="125" text-anchor="middle">Time from schedule epoch (ms)</text></svg>
    {f'<figcaption>{sampling.strip()}</figcaption>' if sampling else ''}</figure>"""


def replay(captures, target, factory, threshold_ms):
    config = captures[0][1].configuration
    window_ns = max((capture.longest_interval.duration_ns for _, capture in captures
                     if capture.longest_interval), default=0) + 8 * config.period_us * 1000
    views = []
    for label, capture in captures:
        interval = capture.longest_interval
        verdict = "FAIL" if capture.reasons else "PASS"
        coverage = f"{len(capture.wakes):,} / {config.releases:,} observed wakes"
        os_release = " ".join(str(capture.platform[key]) for key in ("os", "version")
                              if capture.platform.get(key))
        source = " · ".join(escape(value) for value in (capture.path.name, os_release, target) if value)
        if interval:
            detail = (f"<strong title='{interval.duration_ns:,} ns'>{display(interval.duration_ns, 'ms')}</strong> longest interval · "
                      f"releases {interval.first.release:,} → {interval.last.release:,}")
            plot = interval_timeline(capture, window_ns)
        else:
            detail = "Longest interval unavailable. At least two observed wakes are required."
            plot = ""
        interval_stats = ""
        if interval and threshold_ms is not None:
            durations = [last.wake_ns - first.wake_ns
                         for first, last in zip(capture.wakes, islice(capture.wakes, 1, None))]
            over = sum(duration > threshold_ms * NS_PER_MS for duration in durations)
            interval_stats = (f"<p class='subtle'>Median interval {display(median_low(durations), 'ms')} · "
                              f"{over:,} of {len(durations):,} intervals above {threshold_ms:,} ms</p>")
        views.append(f"""<div class="replay-case"><h3>{label} <span class="{verdict.lower()}">{verdict}</span></h3>
        <p class="subtle">{source}</p><p>{detail} · {coverage}</p>{interval_stats}{plot}</div>""")
    title = "Factory sensor polling replay" if factory else "Intervals between observed wakes"
    description = ("Factory polling is illustrative. Each scheduled release represents a polling opportunity. " if factory else "")
    description += ("The tracks replay the periodic Wakecheck probe. The shaded interval and its endpoints "
                    "show the longest elapsed time between consecutive observed wakes.")
    if threshold_ms is not None:
        description += " The interval threshold is for analysis. Verdicts use the wake-up budget and skipped releases."
    return f"""<section><h2>{title}</h2>
    <p>{config.period_us / 1000:g} ms period · {config.budget_us / 1000:g} ms budget · {config.releases:,} scheduled releases</p>
    <p class="subtle">{description}</p>{''.join(views)}</section>"""


def timeline(capture, ceiling):
    releases = capture.configuration.releases
    stride = (releases + 799) // 800
    budget = capture.configuration.budget_us * 1000
    peaks = {}
    for wake in capture.wakes:
        bucket = (wake.release - 1) // stride
        peaks[bucket] = max(wake.lateness_ns, peaks.get(bucket, 0))
    def x(release):
        return 58 + 606 * (release - 1) / max(1, releases - 1)
    top = log1p(ceiling / NS_PER_MS)

    def y(late):
        return 150 - 125 * log1p(late / NS_PER_MS) / top
    skips = set()
    for first, last in capture.gaps:
        skips.update(range((first - 1) // stride, (last - 1) // stride + 1))
    points = ''.join(
        f"<circle cx='{x(bucket * stride + 1):.2f}' cy='{y(late):.2f}' r='2.1' "
        f"class='{'late' if late > budget else 'wake'}'/>" for bucket, late in sorted(peaks.items())
    )
    gaps = ''.join(f"<path class='skip' d='M {x(bucket * stride + 1):.2f} 156v7'/>" for bucket in sorted(skips))
    sampling = f"One peak per {stride} releases." if stride > 1 else "One dot per observed wake."
    return f"""<figure><svg role="img" aria-label="Wake lateness by scheduled release" viewBox="0 0 690 205">
    <path class="axis" d="M58 25V150H665"/>
    <text x="12" y="19">ms</text><text x="5" y="32">{ceiling / NS_PER_MS:.3g}</text><text x="38" y="150">0</text>
    {points}{gaps}<path class="budget" d="M58 {y(budget):.2f}H665"/>
    <text x="58" y="181">1</text><text x="662" y="181" text-anchor="end">{releases:,}</text>
    <text x="353" y="199" text-anchor="middle">Scheduled release index</text></svg>
    <figcaption>{sampling} Log-scaled lateness with zero shown. Dashed line marks the
    <strong>{budget / NS_PER_MS:g} ms budget</strong>. Red dots exceed it. Amber ticks identify skips.</figcaption></figure>"""


def distribution(capture, ceiling, bins, ymax):
    bars = []
    for index, count in enumerate(bins):
        height = 112 * count / ymax
        bars.append(f"<rect class='wake' x='{58 + index * 30.3:.2f}' y='{142 - height:.2f}' width='29' height='{height:.2f}'/>")
    return f"""<figure><svg role="img" aria-label="Observed wake lateness histogram" viewBox="0 0 690 194">
    <path class="axis" d="M58 30V142H665"/>{''.join(bars)}
    <text x="12" y="19">Wakes</text><text x="10" y="37">{ymax:,}</text><text x="38" y="142">0</text>
    <text x="58" y="162">0</text><text x="665" y="162" text-anchor="end">{ceiling / NS_PER_MS:.3g}</text>
    <text x="353" y="183" text-anchor="middle">Wake lateness (ms)</text></svg>
    <figcaption>20 log-spaced bins with zero shown. Histogram includes observed wakes only.</figcaption></figure>"""


STYLE = """
:root { color-scheme: light; color: #192838; background: #f5f7fa;
        font: 15px/1.5 system-ui, sans-serif; }
body { margin: 0; } main { max-width: 1180px; margin: 0 auto; padding: 28px 24px 44px; }
h1 { font-size: 2rem; margin: 0 0 4px; } h2 { font-size: 1.35rem; margin: 0 0 12px; }
h3 { font-size: 1rem; margin: 22px 0 4px; } p { margin: 6px 0 12px; }
section, article { background: #fff; border: 1px solid #d5dde6; border-radius: 8px; padding: 16px; }
section, .grid { margin-top: 16px; }
.grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(min(100%, 380px), 1fr)); gap: 16px; }
.pass { color: #166534; } .fail { color: #a81d2f; } .warning { color: #8a5100; }
.subtle, figcaption, dt { color: #46586b; } .scroll { overflow-x: auto; }
table { width: 100%; border-collapse: collapse; font-variant-numeric: tabular-nums; }
th, td { padding: 7px 9px; border-bottom: 1px solid #e4e9ef; text-align: right; white-space: nowrap; }
th:first-child { text-align: left; } dl { display: grid; grid-template-columns: max-content 1fr; gap: 3px 12px; }
dd { margin: 0; overflow-wrap: anywhere; } figure { margin: 0; } svg { width: 100%; height: auto; }
svg text { fill: #46586b; font: 12px system-ui, sans-serif; }
.axis { stroke: #aab6c2; fill: none; } .wake { fill: #285e8e; }
.late { fill: #b72636; } .skip { stroke: #ae6300; stroke-width: 2; }
.budget { stroke: #25384c; stroke-dasharray: 5 4; }
.replay-case + .replay-case { border-top: 1px solid #e4e9ef; margin-top: 14px; padding-top: 4px; }
.replay-case h3 { margin-top: 12px; } .replay-case p { margin: 2px 0 6px; }
.interval-plot { max-width: 900px; } .scheduled-mark { stroke: #697d91; }
.interval-band { fill: #e5eef9; } .interval-line { stroke: #285e8e; stroke-width: 2; }
.interval-end { fill: #285e8e; stroke: white; stroke-width: 1.2; }
@media print { :root { background: #fff; } main { padding: 0; } section, figure { break-inside: avoid; }
               .grid { display: block; } article { margin: 12px 0; } }
"""


def render(captures, manifest_name, target, historical, factory, threshold_ms):
    config = captures[0][1].configuration
    ceiling = max(config.budget_us * 1000, 1, *(
        capture.statistics["max_lateness_ns"] or 0 for _, capture in captures
    ))
    histograms = []
    top = log1p(ceiling / NS_PER_MS)
    for _, capture in captures:
        bins = [0] * 20
        for wake in capture.wakes:
            bins[min(19, int(20 * log1p(wake.lateness_ns / NS_PER_MS) / top))] += 1
        histograms.append(bins)
    ymax = max(1, *(max(bins) for bins in histograms))
    heading = "Both runs fail the configured timing check." if len(captures) == 2 and all(
        capture.reasons for _, capture in captures
    ) else "Verdicts apply to the captured wakes and scheduled releases below."
    cards = []
    for (label, capture), bins in zip(captures, histograms):
        policy = capture.platform.get("scheduling_policy_name") or capture.platform.get("scheduling_policy")
        fields = {
            "CSV": capture.path.name, "Companion": capture.summary.name if capture.summary else None,
            "Target": target, "Manifest": manifest_name, "OS": capture.platform.get("os"),
            "OS release": capture.platform.get("version"), "OS build": capture.platform.get("os_build"),
            "Build target": capture.platform.get("build_target"), "Backend": capture.platform.get("backend"),
            "Clock": capture.platform.get("clock"), "Clock resolution (ns)": capture.platform.get("clock_resolution_ns"),
            "Online CPUs": capture.platform.get("cpu_count"), "Policy": policy,
            "Priority": capture.platform.get("scheduling_priority"),
        }
        provenance = "".join(f"<dt>{key}</dt><dd>{escape(display(value))}</dd>" for key, value in fields.items())
        verdict = "FAIL" if capture.reasons else "PASS"
        reasons = escape(", ".join(capture.reasons) or "Every scheduled wake satisfied the budget.")
        cards.append(f"""<article><h2>{label} <span class="{verdict.lower()}">{verdict}</span></h2>
        <p>{reasons}</p><h3>Wake-up lateness timeline</h3>{timeline(capture, ceiling)}
        <h3>Wake-up lateness distribution</h3>{distribution(capture, ceiling, bins, ymax)}
        <h3>Environment and provenance</h3><dl>{provenance}</dl></article>""")
    banner = "<p class='warning'><strong>Historical evidence.</strong> This report was generated from saved captures.</p>" if historical else ""
    return f"""<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Wakecheck measurement report</title><style>{STYLE}</style>
<body><main><h1>Wakecheck measurement report</h1><p class="subtle">{heading}</p>{banner}
{replay(captures, target, factory, threshold_ms)}<section><h2>Measurement summary</h2>
{comparison_table(captures)}</section><div class="grid">{''.join(cards)}</div></main></body></html>
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    inputs = parser.add_mutually_exclusive_group(required=True)
    inputs.add_argument("--input", type=Path)
    inputs.add_argument("--baseline", type=Path)
    parser.add_argument("--candidate", type=Path)
    parser.add_argument("--summary", type=Path, help="JSON or text summary for a single run")
    parser.add_argument("--baseline-summary", type=Path)
    parser.add_argument("--candidate-summary", type=Path)
    parser.add_argument("--manifest", type=Path, help="shared Wakecheck harness manifest")
    parser.add_argument("--period-ms", type=int)
    parser.add_argument("--budget-us", type=int)
    parser.add_argument("--samples", type=int)
    parser.add_argument("--historical", action="store_true")
    parser.add_argument("--factory-replay", action="store_true", help="frame the probe replay as an illustrative polling example")
    parser.add_argument("--gap-threshold-ms", type=int, metavar="MS",
                        help="show the median and count of observed-wake intervals strictly above MS")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    if args.gap_threshold_ms is not None and args.gap_threshold_ms < 0:
        parser.error("--gap-threshold-ms must be non-negative")
    if args.input:
        if args.candidate or args.baseline_summary or args.candidate_summary:
            parser.error("comparison inputs require --baseline and --candidate")
        sources = [("Measurement", args.input, args.summary)]
    else:
        if not args.candidate or args.summary:
            parser.error("comparison requires --candidate; use the per-run summary options")
        sources = [("Baseline", args.baseline, args.baseline_summary),
                   ("Candidate", args.candidate, args.candidate_summary)]
    input_paths = [p for _, csv_path, summary in sources for p in (csv_path, summary) if p]
    if args.manifest:
        input_paths.append(args.manifest)
    temporary = None
    try:
        if any(args.output.resolve() == p.resolve() or (args.output.exists() and args.output.samefile(p))
               for p in input_paths):
            raise ValueError("report output would overwrite an input")
        manifest = args.manifest.read_text(encoding="utf-8") if args.manifest else ""
        if args.manifest and lines(manifest).get("complete") != "1":
            raise ValueError("manifest does not mark the capture complete")
        captures = [(label, describe(path, summary, args, numbers(manifest))) for label, path, summary in sources]
        if len(captures) == 2 and captures[0][1].configuration != captures[1][1].configuration:
            raise ValueError("comparison requires matching period, budget and scheduled releases")
        content = render(captures, args.manifest.name if args.manifest else None,
                         lines(manifest).get("target"), args.historical, args.factory_replay, args.gap_threshold_ms)
        with tempfile.NamedTemporaryFile(mode="w", encoding="utf-8", dir=args.output.parent,
                                         prefix=".wakecheck-", delete=False) as file:
            temporary = Path(file.name)
            file.write(content)
        temporary.replace(args.output)
    except (OSError, ValueError, KeyError, TypeError, AttributeError, csv.Error) as error:
        parser.exit(2, f"report error: {error}\n")
    finally:
        if temporary:
            temporary.unlink(missing_ok=True)


if __name__ == "__main__":
    main()
