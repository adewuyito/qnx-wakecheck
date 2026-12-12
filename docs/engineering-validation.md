# Wakecheck v1.0 engineering validation

Wakecheck now records a compact sample, computes a fuller distribution after the timed loop, and exports an optional JSON summary. The Python report and local release gate use the same exit and release-accounting contract. Existing CSV captures and the selected historical demo pair remain intact.

## Audit and engineering decisions

| Finding | Resolution |
| --- | --- |
| A nanosecond deadline could narrow silently when converted to a smaller `time_t`. | Verify the conversion and the final absolute deadline before arming any release. Keep the same deadline on EINTR. |
| A closed stdout pipe could terminate the probe via SIGPIPE and bypass exit 2. | Treat the broken pipe as an output error and check write/flush/close failures. |
| Different path spellings can name the same output inode. | Compare opened file identities before truncating, including stdout when it is a regular file. Reject destinations that could block waiting for a FIFO reader. |
| Five 64-bit integers were stored per observed wake, although the epoch and release index determine the deadline, lateness and skip count. | Store wake time and release index. Reconstruct derived values outside the timed loop. |
| Optional environment queries previously made a clock measurement fail even when the clock itself worked. | Report unavailable diagnostics explicitly. Clock and sleep failures still return 2. |

The baseline audit found no demonstrated release drift, premature sort or allocation inside the timing loop, or defect in the existing p99 convention. The loop still reads the clock before arming a release and immediately after sleep. The first read distinguishes releases that were already due from late observed wakes. On macOS the relative sleep adapter also reads the clock when calculating its remaining delay. That read keeps the fallback as close to an absolute schedule as the host API allows.

The parser caps the schedule at one hour and validates the release count before allocation. Each reconstructed deadline is within the checked horizon. The loop stores two fields and skips division when lateness is below a period or there are no later releases. The sample array is touched before measuring. Sorting, allocation for sorting, formatting and I/O happen after the timed loop. The mean is the floor of the exact mean in nanoseconds. An overflow in its sum uses separate quotient and remainder accumulation.

## How to use the new outputs

```sh
make
./build/host/qnx-wakecheck --version
./build/host/qnx-wakecheck --period-ms 10 --budget-us 1000 --samples 1000 \
    --csv wakes.csv --json summary.json
python3 tools/report.py --input wakes.csv --summary summary.json --output report.html
```

The same options work with `./build/qnx/qnx-wakecheck` on QNX. The previous options and header of the five-column CSV are unchanged. The original stdout keys, host-only labels and QNX absolute-clock backend remain available. `--version` reports 1.0.0.

JSON schema 1 has `tool`, `tool_version`, `platform`, `configuration`, `results` and `verdict`. The period and budget are integer microseconds. Latencies and clock resolution are integer nanoseconds. The verdict includes a status, timing exit code and zero or more reason codes (`BUDGET_EXCEEDED`, `RELEASES_SKIPPED`). When the probe has zero observed wakes, latency fields and over-budget percentage are `null`. Missing diagnostics are also `null` in JSON and `unavailable` on stdout.

p50, p90, p95 and p99 use nearest rank `ceil(p × observed_wakes / 100)` on sorted observations. For an even count, p50 takes the lower of the middle two. Skip percentage divides by scheduled releases, while over-budget percentage divides by observed wakes. Percentages round to four decimal places. The longest skip sequence includes all contiguous missing indices, across both skip mechanisms. Equality with the budget passes, and any skipped release fails the timing check.

CSV, JSON and redirected stdout must use distinct destinations. A failure opening, writing or closing an output returns 2. Writes to multiple destinations are independent, so a completed artifact or partial file can remain after a later output error. Automation should use the process exit and retain stderr. The verdict inside an already written JSON file describes the measured timing, including if a later stdout error prevents normal CLI completion.

The report accepts matching text or JSON summaries, a completed comparison manifest, or explicit `--period-ms`, `--budget-us` and `--samples` when metadata is missing. It validates CSV timestamps and accounting, independently recomputes statistics and rejects incompatible comparison settings. A CSV alone cannot establish that a capture finished. Use the companion summary and completed manifest when available to confirm the record. Charts are inline SVG with log-scaled lateness, and missing provenance stays labelled as unavailable. The resulting HTML opens directly from disk.

The [release qualification example](../examples/release-gate/README.md) uses the actual CLI exit, keeps both measurement artifacts and only writes a simulated deployment marker after exit 0.

## Performance comparison

The baseline is commit `d661c36`. Binary sizes are unstripped on Intel macOS and QNX x86_64. The post-processing fixture uses Apple clang 16.0.0, the same optimization settings and six alternating trials of 100,000 synthetic wakes per implementation. CPU times are medians with the observed ranges in parentheses. The offline report timing uses the actual historical pair and includes Python startup. [Raw performance results](../evidence/qnx-v1-validation-001/performance.txt)

| Measurement | Baseline | v1.0 |
| --- | ---: | ---: |
| macOS executable, bytes | 14,376 | 23,320 |
| QNX executable, bytes | 18,712 | 27,616 |
| Sample record, bytes | 40 | 16 |
| Sample record plus sort scratch, bytes per observation in a complete run | 48 | 24 |
| Allocations and synchronous output calls inside the timed loop, by code inspection | 0 | 0 |
| Summary CPU time, ms | 52.216 (50.646–61.314) | 52.394 (51.790–57.333) |
| CSV CPU time, ms | 154.704 (150.139–271.033) | 158.124 (147.811–175.251) |
| Offline report wall time, ms | Unavailable | 558.230 (541.351–631.303) |

A complete 1,000-release run uses 16,000 bytes for the preallocated sample array and adds 8,000 bytes after measurement for the sort. At the limit of 1,000,000 releases, the two arrays use at most 24,000,000 bytes combined. These figures exclude allocator bookkeeping, sort implementation overhead and output buffers. Excessive release counts and schedules beyond one hour are rejected, and failed allocations return 2. The larger binaries include the added statistics, runtime metadata and JSON serialization. The processing times overlap, so the observed improvement is in sample storage. All 12 fixture executions produced identical CSV bytes, p99 and over-budget counts.

## Test and QNX runtime results

The macOS clean suite, macOS AddressSanitizer and UndefinedBehaviorSanitizer suite with additional compiler warnings, and Ubuntu 22.04 Docker host tests passed. Each macOS run included seven Python report and output tests. [macOS tests](../evidence/qnx-v1-validation-001/host-tests.txt) · [Sanitizer results](../evidence/qnx-v1-validation-001/sanitizers.txt) · [Linux host tests](../evidence/qnx-v1-validation-001/linux-tests.txt)

The new build cross-compiled with QNX SDP 8.0 GCC 12.2.0 and booted QNX 8.0.0 in QEMU 6.2.0 TCG on one vCPU with 512 MiB RAM. Guest smoke, timing, interrupted-sleep, CLI and release-gate fixture checks all exited 0. The idle and loaded measurements each scheduled 200 releases with a 10 ms period and a 1 ms budget. Both inherited `SCHED_RR` at priority 10. The loaded run used one bounded worker at the same priority, with a one-second warmup and a 17-second self-stop bound. [Guest transcript](../evidence/qnx-v1-validation-001/guest/guest-log.txt) · [Run settings](../evidence/qnx-v1-validation-001/guest/results/comparison/manifest.txt)

| Final guest run | Observed | Skipped | Over budget | p99, ms | Maximum, ms | CLI exit |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Idle | 186 | 14 | 186 | 68.239 | 70.252 | 1 |
| Loaded | 153 | 47 | 153 | 124.096 | 179.474 | 1 |

Both exits are valid timing failures. The harness exit of 0 confirms the runs completed and the artifacts were collected. Independent CSV calculations agreed with stdout and JSON for both the final pair and the earlier v1 pair. All 278 files in the pre-change evidence and submission manifest passed their SHA-256 checks. The historical `p10-02` pair remains the demo pair. Its p99 was 51.451 ms idle and 90.291 ms loaded, and it skipped 146 and 326 of 1,000 releases, respectively. Both runs failed at 1 ms. [Artifact index](../evidence/qnx-v1-validation-001/README.md) · [Historical demo report](../evidence/qnx-v1-validation-001/historical-p10-02.html)

## Reproduction

Use the licensed QNX SDK and existing Ubuntu Docker image. QNX and native host builds have separate output directories.

```sh
make BUILD=build/v1-clean test test-tools
make BUILD=build/v1-sanitized \
    CFLAGS='-O1 -g -std=c11 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror -fsanitize=address,undefined -fno-omit-frame-pointer' \
    test test-tools
sh scripts/docker.sh linux-test

export QNX_SDP_DIR="$HOME/qnx800" QNX_CONFIG_DIR="$HOME/.qnx"
sh scripts/docker.sh qnx-build
WAKECHECK_QNX_VALIDATION=1 sh scripts/docker.sh qnx-image
WAKECHECK_QNX_VALIDATION=1 sh scripts/docker.sh qnx-run
```

Image generation uses `build/qnx-guest-v1`. Set aside any earlier directory of that name before generating a new image. The validation mode runs guest smoke, C and CLI tests, deterministic gate checks, and one idle/load pair of 200 releases at a 10 ms period and 1 ms budget. It stores evidence in the newly printed guest run directory. The matrix and original guest image directories are separate.

Reproduce the historical demonstration report from the existing captures:

```sh
pair=evidence/qnx-qemu-matrix-001/results/p10-02/comparison
python3 tools/report.py --baseline "$pair/idle.csv" --candidate "$pair/loaded.csv" \
    --baseline-summary "$pair/idle.txt" --candidate-summary "$pair/loaded.txt" \
    --manifest "$pair/manifest.txt" --historical --output historical-p10-02.html
```

Reproduce the post-processing comparison with the original source:

```sh
mkdir -p .local/engineering-baseline
git archive d661c36 | tar -xf - -C .local/engineering-baseline
make -C .local/engineering-baseline all
sh .local/engineering-baseline/scripts/docker.sh qnx-build
wc -c .local/engineering-baseline/build/host/qnx-wakecheck build/v1-clean/qnx-wakecheck
wc -c .local/engineering-baseline/build/qnx/qnx-wakecheck build/qnx/qnx-wakecheck
python3 tools/benchmark.py --baseline .local/engineering-baseline
```

The fixture supplies the same 100,000 synthetic wakes to both implementations and checks exact CSV hashes, p99 and threshold counts. It alternates execution order across six trials. It measures process CPU time for summary calculation and CSV serialization, and wall time for the reporting command including Python startup. It measures neither wake-up behavior nor disk durability.

## Remaining limits

Scheduling diagnostics use the QNX SDK's effective thread policy and priority query and print a symbolic name when recognized. Configuration remains inherited. QNX policy and priority overrides were deferred because a one-vCPU TCG session cannot safely qualify priority changes or FIFO interactions for this tool's intended production targets. Both requests fail clearly with exit 2. [QNX scheduling query](https://qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/p/pthread_getschedparam.html) · [QNX scheduling policies](https://qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/p/pthread_setschedparam.html)

Wake-up lateness is measured for the probe's periodic thread. This excludes execution time, task completion latency and end-to-end application response time. Scheduler noise and host load affect the QEMU results. Physical hardware latency and a worst-case bound remain unmeasured. The optional PASS → FAIL → PASS experiment was deferred after the QEMU baseline failed the fixed budget.
