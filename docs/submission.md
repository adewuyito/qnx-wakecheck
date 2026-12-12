# Submission draft — owner review required

Category: **Developer Tooling & Host Tools**.

The QNX cross-build, guest tests and idle/load capture are complete. The demo recording and owner review remain pending.

## Short description

QNX Wakecheck gives developers a repeatable pass/fail check for periodic wake-up lateness. A small C probe uses absolute monotonic release times, measures immediately after waking, and reports p99, maximum lateness, over-budget wakes and skipped releases. A bounded CPU-load harness preserves matching idle/load runs and raw per-wake data. Its exit code makes a wake-up budget usable in a test script.

The QNX connection is the SDP 8.0 `qcc` build target, a QNX-only runtime smoke sample, and a target-side probe using `clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME)`. The [QNX 8.0.0 run record](../evidence/qnx-qemu-001/README.md) includes the build commands, guest smoke result and measured data. QEMU establishes that the tool runs on QNX. Hardware latency and worst-case behavior require hardware tests.

Created during the hackathon period beginning December 8, 2026, from an empty workspace. MIT license. AI assisted implementation and documentation are disclosed in `THIRD_PARTY.md`. No third-party runtime libraries are bundled.

## Demo script — 2 minutes 40 seconds

Use the final matrix's [p10-02 pair](../evidence/qnx-qemu-matrix-001/results/p10-02/). Its loaded p99 is the median of the three complete 10 ms runs. Start with the version and smoke output, then show the saved command and matching idle/load reports. Use a cut between the command and its output to stay under three minutes. Use original terminal footage and narration. Keep account, address and license details out of frame.

| Time | Screen/action | Narration |
| --- | --- | --- |
| 0:00–0:15 | Terminal with project name and example command | “Your app passes its functional tests. Does it still wake up on time when the system gets busy? Wakecheck tests a periodic thread's wake-up budget.” |
| 0:15–0:35 | QNX terminal: `uname -a`, smoke output; build host's captured qcc/SDP version | “This is QNX 8.0.0 on QEMU 6.2 with TCG, one virtual CPU and 512 MiB RAM. Wakecheck was built with QNX SDP 8.0 and GCC 12.2.” |
| 0:35–0:55 | CLI `--help`, then the real command | “A 10 millisecond period, one millisecond wake-up budget and 1,000 scheduled releases. The schedule uses absolute monotonic times. The timestamp is taken as soon as the thread wakes.” |
| 0:55–1:25 | Show the actual comparison command and cut to the saved run | “First idle, then the same settings with one bounded CPU worker. We save raw samples and scheduling metadata, and report after the measured loop.” |
| 1:25–1:55 | Show the matching p10-02 `idle.txt`, `loaded.txt` and their exit files | “Both runs failed the 1 millisecond budget. We recorded 146 skipped releases at idle and 326 with one CPU worker, out of 1,000 scheduled each time. The p99 rose from 51.451 to 90.291 milliseconds. This is the median loaded p99 among our three 10 millisecond repeats.” |
| 1:55–2:15 | Open a few CSV rows and the matching summary | “Each timestamp is compared to its scheduled release. Equality at the budget passes. Any wake over budget or any skipped release returns one; measurement errors return two.” |
| 2:15–2:30 | Show rerun command and target notes | “This gives a developer a repeatable case to investigate CPU contention, scheduling priority or CPU placement, then rerun the same check. It measures wake-up lateness, not task completion.” |
| 2:30–2:40 | Terminal with source/license/evidence files | “These observations apply to this run. QEMU verifies functionality. Test production hardware for timing conclusions. The source is MIT licensed, with reproduction steps and AI assistance disclosed.” |

If both runs fail, say so and point to the baseline problem. If the difference is small or load improves a statistic, say so; do not imply a universal contention penalty. Use the actual budget throughout. If the live harness errors, retain its output and repair/re-record honestly.

## Publication review checklist

- Confirm target footage is QNX 8.0, and cross-build/test/capture evidence is complete.
- Confirm source license is detectable and reproduction uses actual target/toolchain settings.
- Replace evidence placeholders with real reviewed paths and describe observed behavior accurately.
- Review original footage/narration and materials/AI disclosure.
- The owner authorized the [private development repository](https://github.com/adewuyito/qnx-wakecheck). Public visibility, public YouTube upload, and Devpost entry/terms still require owner approval.
