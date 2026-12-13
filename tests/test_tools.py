#!/usr/bin/env python3
"""Host-side JSON, output error and offline report integration tests."""
import csv
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
BIN = Path(sys.argv.pop(1) if len(sys.argv) > 1 else "build/host").resolve()
PAIR = ROOT / "evidence/qnx-qemu-matrix-001/results/p10-02/comparison"


class Integration(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.directory = Path(folder.name)

    def probe(self, mode, *args, expected=0, **kwargs):
        result = subprocess.run([BIN / "fixture-wakecheck", *args], text=True,
                                stderr=subprocess.PIPE,
                                env=dict(os.environ, WAKECHECK_FIXTURE=mode), **kwargs)
        self.assertEqual(result.returncode, expected, result.stderr)
        return result

    def report(self, *args, expected=0):
        result = subprocess.run([sys.executable, ROOT / "tools/report.py", *args],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, expected, result.stderr)
        return result.stderr

    def test_percentiles_and_csv_consistency(self):
        raw, summary = self.directory / "raw.csv", self.directory / "summary.json"
        for mode, samples, expected, p50, mean, maximum in [
            ("equal", 1, 0, 1000000, 1000000, 1000000),
            ("equal", 7, 0, 1000000, 1000000, 1000000),
            ("percentile", 3, 0, 99000, 99000, 100000),
            ("percentile", 4, 0, 98000, 98500, 100000),
            ("outlier", 5, 1, 0, 180000000000, 900000000001),
            ("over", 3, 1, 1000001, 1000001, 1000001),
        ]:
            with self.subTest(mode=mode, samples=samples):
                result = self.probe(mode, "--samples", str(samples), "--csv", raw, "--json", summary,
                                    expected=expected, stdout=subprocess.PIPE)
                data = json.loads(summary.read_text())
                self.assertEqual(data["platform"]["build_target"], "simulated")
                self.assertEqual(data["schema_version"], 1)
                self.assertEqual(data["verdict"]["exit_code"], expected)
                stats = data["results"]
                with raw.open(newline="") as file:
                    values = sorted(int(row["lateness_ns"]) for row in csv.DictReader(file))
                self.assertEqual((stats["p50_lateness_ns"], stats["mean_lateness_ns"],
                                  stats["max_lateness_ns"]), (p50, mean, maximum))
                for percentile in (50, 90, 95, 99):
                    index = (percentile * len(values) + 99) // 100 - 1
                    self.assertEqual(stats[f"p{percentile}_lateness_ns"], values[index])
                self.assertIn(f'p99_lateness_ns={stats["p99_lateness_ns"]}', result.stdout)
                self.assertEqual(stats["over_budget"], sum(value > 1_000_000 for value in values))

    def test_release_gap_percentages_and_empty_wakes(self):
        raw, summary = self.directory / "raw.csv", self.directory / "summary.json"
        for mode, n, count, skipped, streak, percent in [
            ("skip", 5, 3, 2, 2, 100 / 3),
            ("joined-skips", 6, 3, 3, 3, 100 / 3),
            ("all-skipped", 5, 0, 5, 5, None),
        ]:
            self.probe(mode, "--samples", str(n), "--csv", raw, "--json", summary,
                       expected=1, stdout=subprocess.DEVNULL)
            data = json.loads(summary.read_text())
            stats = data["results"]
            self.assertEqual((stats["observed_wakes"], stats["skipped_releases"],
                              stats["longest_skip_sequence"]), (count, skipped, streak))
            self.assertAlmostEqual(stats["skip_percentage"], skipped / n * 100, places=4)
            if percent is None:
                self.assertIsNone(stats["over_budget_percentage"])
                self.assertIsNone(stats["p95_lateness_ns"])
                self.assertEqual(data["verdict"]["reasons"], ["RELEASES_SKIPPED"])
            else:
                self.assertAlmostEqual(stats["over_budget_percentage"], percent, places=4)

    def test_output_failures_and_escaping(self):
        summary = self.directory / "summary.json"
        self.probe("escaping", "--samples", "1", "--json", summary, stdout=subprocess.DEVNULL)
        backend = json.loads(summary.read_text())["platform"]["backend"]
        self.assertEqual(backend, 'SIMULATED TEST FIXTURE: "quoted" ' + chr(92) + ' path\n')
        read_fd, write_fd = os.pipe()
        os.close(read_fd)
        try:
            self.probe("equal", "--samples", "1", expected=2, stdout=write_fd)
        finally:
            os.close(write_fd)
        if os.geteuid() != 0:
            with tempfile.TemporaryDirectory(dir=self.directory) as temp:
                path = Path(temp)
                path.chmod(0o555)
                try:
                    self.probe("equal", "--samples", "1", "--json", path / "summary.json",
                               expected=2, stdout=subprocess.DEVNULL)
                finally:
                    path.chmod(0o755)
        if Path("/dev/full").exists():
            self.probe("equal", "--samples", "1", "--csv", "/dev/full",
                       expected=2, stdout=subprocess.DEVNULL)

    def test_historical_reports(self):
        output = self.directory / "report.html"
        self.report("--baseline", PAIR / "idle.csv", "--candidate", PAIR / "loaded.csv",
                    "--baseline-summary", PAIR / "idle.txt", "--candidate-summary", PAIR / "loaded.txt",
                    "--manifest", PAIR / "manifest.txt", "--historical", "--factory-replay",
                    "--gap-threshold-ms", "50", "--output", output)
        text = output.read_text()
        for fragment in ("Historical evidence", "Both runs fail", "51.451 ms", "90.291 ms",
                         "326", "QNX 8.0 x86_64 QEMU TCG", "Scheduled release index", "20 log-spaced",
                         "Factory sensor polling replay", "QNX 8.0.0", "10 ms period · 1 ms budget",
                         "277,719,004 ns", "releases 3 → 4", "854 / 1,000 observed wakes",
                         "321,660,637 ns", "releases 658 → 659", "674 / 1,000 observed wakes",
                         "10 of 853 intervals above 50 ms", "16 of 673 intervals above 50 ms",
                         "Time from schedule epoch (ms)", "Longest skip sequence"):
            self.assertIn(fragment, text)
        self.assertNotIn("<script", text)
        self.assertNotIn("http", text)

    def test_missing_metadata_invalid_csv_and_safe_offline_output(self):
        raw = self.directory / "literal <wake> & samples.csv"
        raw.write_bytes((PAIR / "idle.csv").read_bytes())
        output = self.directory / "single.html"
        error = self.report("--input", raw, "--output", output, expected=2)
        self.assertIn("unavailable", error)
        settings = ("--period-ms", "10", "--budget-us", "1000", "--samples", "1000")
        self.report("--input", raw, *settings, "--output", output)
        html = output.read_text()
        self.assertIn("literal &lt;wake&gt; &amp; samples.csv", html)
        self.assertIn("Unavailable", html)
        self.report("--input", raw, *settings, "--output", raw, expected=2)
        raw.write_text(raw.read_text().replace("lateness_ns", "wrong_header", 1))
        self.assertIn("unexpected Wakecheck CSV header",
                      self.report("--input", raw, *settings, "--output", output, expected=2))
        self.assertEqual(output.read_text(), html)

    def test_incompatible_comparison(self):
        raw, summary = self.directory / "other.csv", self.directory / "other.json"
        self.probe("equal", "--period-ms", "25", "--samples", "3", "--csv", raw, "--json", summary,
                   stdout=subprocess.DEVNULL)
        error = self.report("--baseline", PAIR / "idle.csv", "--baseline-summary", PAIR / "idle.txt",
                            "--candidate", raw, "--candidate-summary", summary,
                            "--output", self.directory / "invalid.html", expected=2)
        self.assertIn("matching period, budget and scheduled releases", error)

    def test_current_text_summary(self):
        raw, summary = self.directory / "raw.csv", self.directory / "summary.txt"
        with summary.open("w") as stream:
            self.probe("skip", "--samples", "3", "--csv", raw, expected=1, stdout=stream)
        self.report("--input", raw, "--summary", summary, "--output", self.directory / "current.html")

    def test_no_interval_with_fewer_than_two_wakes(self):
        raw, summary, output = [self.directory / name for name in ("wakes.csv", "summary.json", "report.html")]
        for mode, scheduled, observed, status in [("equal", 1, 1, 0), ("all-skipped", 5, 0, 1)]:
            with self.subTest(mode=mode):
                self.probe(mode, "--samples", str(scheduled), "--csv", raw, "--json", summary,
                           expected=status, stdout=subprocess.DEVNULL)
                self.report("--input", raw, "--summary", summary, "--output", output)
                html = output.read_text()
                self.assertIn("Longest interval unavailable", html)
                self.assertIn(f"{observed} / {scheduled} observed wakes", html)
                self.assertNotIn('class="interval-plot"', html)

    def test_interval_preserves_nanoseconds_and_uses_wakes(self):
        raw = self.directory / "large-monotonic-clock.csv"
        output = self.directory / "single.html"
        epoch = (1 << 64) - 20_000_000
        rows = [(1, 0, 0), (2, 0, 0), (4, 100000, 0), (5, 1999999, 1), (7, 0, 0)]
        with raw.open("w", newline="") as file:
            writer = csv.writer(file)
            writer.writerow(["release_index", "deadline_ns", "wake_ns", "lateness_ns", "skipped_after"])
            for release, late, skipped in rows:
                deadline = epoch + release * 1_000_000
                writer.writerow([release, deadline, deadline + late, late, skipped])
        self.report("--input", raw, "--period-ms", "1", "--budget-us", "1000", "--samples", "7",
                    "--gap-threshold-ms", "1", "--output", output)
        html = output.read_text()
        self.assertIn("title='2,899,999 ns'>2.900 ms", html)
        self.assertIn("releases 4 → 5 · 5 / 7 observed wakes", html)
        self.assertIn("Median interval 1.000 ms · 2 of 4 intervals above 1 ms", html)
        self.assertIn("Longest skip sequence</th><td>1", html)


if __name__ == "__main__":
    unittest.main()
