# Periodic workload recipes

Use these examples to check whether a periodic Wakecheck probe stays within your workload's wake-up budget. The settings are illustrative. Choose a period, budget and run length from your application's timing requirements. The probe measures its own wake-ups. Use representative application load on the target when investigating timing regressions.

## Run the recipes

From the repository root, build the native probe and set the two paths below. Native runs are labeled **HOST ONLY**. For a QNX measurement, follow the [QNX build instructions](../../README.md#build-for-qnx-80), copy the cross-built executable and `examples/release-gate/qualify.sh` to the target, and set `PROBE` and `GATE` to their paths there. Run the same commands from a writable directory on that target.

```sh
make
PROBE=./build/host/qnx-wakecheck
GATE=./examples/release-gate/qualify.sh
```

The positional settings are **period in ms**, **wake-up budget in µs**, and **scheduled releases**. Each command takes a new artifact directory. Use a fresh name when repeating a recipe. Run each command separately to inspect its own exit status.

### Factory sensor polling

A periodic monitor polls machine sensors every 10 ms. A late wake delays a polling opportunity, and a skipped release means the probe missed one. Investigate whether contention can create gaps that would leave the monitor working with older readings.

```sh
sh "$GATE" "$PROBE" factory 10 1000 1000
```

### Vehicle telemetry collection

A collector samples vehicle telemetry every 20 ms. Late wakes and skipped releases matter when the collector relies on regularly spaced observations. Investigate whether competing CPU work introduces gaps in that cadence.

```sh
sh "$GATE" "$PROBE" vehicle-telemetry 20 2000 1000
```

### Robot sensor updates

A sensor reader checks for a new update every 5 ms. Investigate whether work on the same CPU can cause the reader to wake after its 500 µs allowance or miss an update opportunity.

```sh
sh "$GATE" "$PROBE" robotics 5 500 1000
```

## Read the artifacts

Each recipe saves `probe.exit`, `wakecheck.txt`, and `wakecheck.stderr`. A completed measurement also saves `wakes.csv` and `summary.json`. The [release gate](../release-gate/README.md) permits the local simulation only on exit **0**, when every scheduled wake stayed at or below budget and none was skipped. Exit **1** blocks it on an over-budget wake or skipped release. Exit **2** blocks it on an input, measurement, or artifact error. A successful simulation creates `deployment-simulated.txt` in the artifact directory.

All three commands were exercised on the QNX 8.0.0 QEMU guest and produced complete artifacts. [Recipe verification and raw results](../../evidence/qnx-workload-recipes-001/README.md)

From the host checkout, run the report tool on a completed capture. When the capture comes from QNX, copy the CSV and JSON from the target first.

```sh
python3 tools/report.py --input factory/wakes.csv --summary factory/summary.json \
    --factory-replay --output factory-report.html
```

## Replay the historical factory example

Open [the p10-02 report](factory-p10-02.html) directly in a browser. Its three tracks use one time axis for scheduled releases, observed wakes, and skips. Each view zooms in on its longest interval between consecutive observed probe wakes. Both views use the same time scale, and their axes show elapsed time from each run's schedule epoch. The caption identifies the bracketing releases. The report also shows observed wakes out of scheduled releases and the separate longest skip sequence.

The data is the periodic Wakecheck probe on **QNX 8.0.0 in x86_64 QEMU TCG** at a 10 ms period and a 1 ms budget. Factory polling is the illustrative interpretation. Idle and one-worker load both failed the timing check. Their longest intervals were 277.719 ms and 321.661 ms, respectively. See the [original matrix capture](../../evidence/qnx-qemu-matrix-001/README.md) for timing and workload provenance.

Use `--gap-threshold-ms 50` to show how often adjacent probe wakes were more than an illustrative 50 ms apart. This analysis also shows the median interval, choosing the lower middle value for an even count. An interval equal to the threshold is excluded. The Wakecheck verdict still follows the configured wake-up budget and skipped-release count.

Regenerate the report to a fresh path from the repository root.

```sh
pair=evidence/qnx-qemu-matrix-001/results/p10-02/comparison
python3 tools/report.py --baseline "$pair/idle.csv" --candidate "$pair/loaded.csv" \
    --baseline-summary "$pair/idle.txt" --candidate-summary "$pair/loaded.txt" \
    --manifest "$pair/manifest.txt" --historical --factory-replay --gap-threshold-ms 50 \
    --output factory-p10-02-review.html
```

Run the host and report checks from the repository root.

```sh
make BUILD=build/cross-industry-verify/host test test-tools
python3 evidence/qnx-qemu-matrix-001/verify_csv.py | cmp - evidence/qnx-qemu-matrix-001/summary.csv
```
