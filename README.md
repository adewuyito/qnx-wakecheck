# QNX Wakecheck

“Your app passes its functional tests. Does it still wake up on time when the system gets busy?”

A small C command-line tool for checking periodic **wake-up lateness**, with a bounded CPU-load reproduction harness. Intended QNX Global Hackathon category: **Developer Tooling & Host Tools**. It measures the wake timestamp against its scheduled release; it does not measure task completion or execution time.

**Status: cross-built with QNX SDP 8.0. The smoke program and deterministic tests passed on a QNX 8.0.0 guest under QEMU TCG.** The preferred setup is now the [official macOS/Linux Docker route](docs/docker-setup.md); the [standalone VM proposal](docs/vm-setup.md) is an unapproved fallback. See [environment evidence](docs/environment.md). The owner-authorized [private development repository](https://github.com/adewuyito/qnx-wakecheck) is for review and backup. Public release, YouTube upload and submission remain pending owner approval.

## Build and try locally

Requires a C11 compiler, Make and POSIX shell; no downloaded libraries. Separate host and QNX build directories prevent accidentally running a stale host binary as target evidence.

```sh
make
make test
./build/host/qnx-wakecheck --period-ms 10 --budget-us 1000 --samples 1000 --csv /tmp/wakes.csv
```

The command returns the measured verdict, so exit 1 is an expected failing check. macOS uses a monotonic deadline with relative `nanosleep`, recomputing remaining time after interruption. Its output says **HOST ONLY**. Linux uses the POSIX absolute sleep path but is also labelled **HOST ONLY**. Neither is QNX runtime evidence.

Add `--json summary.json` for a versioned machine-readable summary, or use both `--csv` and `--json` in the same run. `--version` prints the CLI version. [JSON, offline reports and release qualification](docs/engineering-validation.md).

## Build for QNX 8.0

Use licensed **QNX SDP 8.0 Linux host tools on x86 Linux**. On this Intel Mac, prefer QNX's [documented Docker workflow](https://qnx.software/en/blog/2026/how-to-use-macos-to-develop-for-qnx): obtain the SDK/Linux host tools through macOS QNX Software Center and execute them inside Ubuntu Docker. This does not make macOS a native SDP host. A separate Ubuntu Desktop VM is a fallback. QNX itself must run in a guest or on supported hardware. [Container setup and scoped launcher](docs/docker-setup.md), [general host prerequisites](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.qnxsdp.quickstart/topic/install_host.html).

```sh
sh scripts/docker.sh build-image
export QNX_SDP_DIR="$HOME/qnx800"
export QNX_CONFIG_DIR="$HOME/.qnx"
sh scripts/docker.sh qnx-build
sh scripts/docker.sh qnx-image
sh scripts/docker.sh qnx-run
```

For a direct build on a licensed Linux host, run from this repository in Bash:

```sh
source "$HOME/qnx800/qnxsdp-env.sh"  # adjust to the actual SDP installation
mkdir -p evidence/qnx-build
uname -a > evidence/qnx-build/host.txt
qcc -V > evidence/qnx-build/variants.txt 2>&1
qcc -Vgcc_ntox86_64 --version > evidence/qnx-build/compiler.txt 2>&1
make qnx > evidence/qnx-build/build.txt 2>&1
build_status=$?
printf '%s\n' "$build_status" > evidence/qnx-build/build.exit
test "$build_status" -eq 0
file build/qnx/* > evidence/qnx-build/file.txt
make qnx-test-build > evidence/qnx-build/test-build.txt 2>&1
```

`make qnx` uses `qcc -Vgcc_ntox86_64`, libc and the QNX pthread APIs. `make qnx QNX_VARIANT=gcc_ntoaarch64le` selects an AArch64 target when appropriate. Confirm the installed variant with `qcc -V`. Record the SDP package versions from QNX Software Center alongside the compiler version so a later run can identify which SDK update was used.

Run `make clean` before changing compiler, flags or QNX architecture; Make does not track changes to command-line build settings. Preserve evidence before cleaning if it includes binaries you need.

When using a separate target instead of the Docker guest, transfer `build/qnx/qnx-smoke` to the actual QNX 8.0 target. This sample refuses a non-QNX compilation. With a reachable SSH target (replace `TARGET_IP` and transfer options with the approved target connection):

```sh
scp build/qnx/qnx-smoke root@TARGET_IP:/tmp/qnx-smoke
ssh root@TARGET_IP 'uname -a; cd /tmp && ./qnx-smoke' > evidence/qnx-build/smoke-runtime.txt 2>&1
smoke_status=$?
printf '%s\n' "$smoke_status" > evidence/qnx-build/smoke-runtime.exit
test "$smoke_status" -eq 0
```

Verify that the output identifies **QNX 8.0** and shows the monotonic deadline and actual wake timestamp. A successful compile alone does not complete this milestone. Use the target console if SSH is unavailable, preserving the command and unedited output. Do not commit license files, proprietary SDK headers, system images, credentials or private IPs without review.

The verified QNX guest capture used a 10 ms period, a 1 ms wake-up budget, and 1,000 releases per condition. Both conditions failed. Idle had 513 over-budget wakes and 15 skipped releases, while load had 851 over-budget wakes and 149 skips. The [run record](evidence/qnx-qemu-001/README.md) includes p99, maxima, raw CSVs and the exact environment.

## Measurement semantics

- All scheduling and measurement use `CLOCK_MONOTONIC`. QNX/Linux sleep with `clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, ...)`. `EINTR` retries the same absolute deadline; other errors return 2. [QNX timing API](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/c/clock_nanosleep.html).
- `--samples N` defines **N scheduled releases**, at `epoch + k * period` for `k = 1..N`. The first release is one period after the epoch. There is no schedule drift. Measured sample count can be smaller than N.
- Immediately following a successful sleep, the first operation reads the monotonic clock. Lateness is `wake - scheduled deadline`, in integer nanoseconds. An unexpectedly early return is a measurement error. Clock resolution and wake timestamp overhead affect observations.
- When a wake reaches later releases, `floor(lateness / period)` later releases are skipped, capped at the remaining schedule. A wake exactly at the next release skips that release. For example, waking at 35 ms for a 10 ms release records 25 ms lateness, skips the 20 and 30 ms releases, then targets 40 ms. No catch-up iterations are counted as successful wakes.
- Releases already due before a sleep can be attempted (including preemption between iterations) are also skipped, with a separate `skipped_before_sleep` count. The next attempted sleep targets a future release. `sample_count + skipped_releases = scheduled_releases` for a completed measurement.
- **PASS** requires zero skipped releases and **every** measured lateness `<= budget_us * 1000`. Equality passes; one nanosecond over fails. The verdict is not based on p99. A zero budget is allowed.
- **p50, p90, p95 and p99** use nearest rank. Sort observed lateness ascending and select one-based rank `ceil(percent / 100 * sample_count)`. For 100 values p99 is the 99th, for a single value every percentile is that value, and p50 of an even-sized set uses the lower middle value. The mean is truncated to integer nanoseconds. Skips are excluded from latency statistics. With zero observed wakes, latency statistics and over-budget percentage are unavailable.
- Exit **0**: budget holds. Exit **1**: any over-budget wake or skipped release. Exit **2**: invalid arguments, allocation/clock/sleep/environment errors, or output failures. No valid timing verdict is claimed after an error.
- Integers only: period 1..60000 ms, budget 0..60000000 us, N 1..1000000, nominal schedule at most one hour. On the validated 64-bit builds the sample array uses 16 bytes per scheduled release. Sorting after the run adds 8 bytes per observed wake, for at most 24,000,000 bytes of owned arrays.

Skip percentage divides by scheduled releases. Over-budget percentage divides by observed wakes. Longest skip sequence counts contiguous missing release indices, including when skips before a sleep immediately follow skips after a wake.

Samples are collected in memory and printed/written only after measurement. Storage is allocated and sample pages touched before the epoch. CSV preserves release index, absolute deadline, wake timestamp, lateness in ns and releases skipped after that wake. Gaps in release indices, plus the summary, also reveal releases skipped before sleep. CSV output is written after measurement and overwrites the specified file; the comparison harness uses a new evidence directory to preserve prior results.

No priority, policy, affinity, timer resolution, memory-locking or power-setting changes are made by the CLI. It reports online CPU count, numeric thread scheduling policy and priority, OS, clock resolution and compiler identity. Record external affinity/partitioning, power and VM settings in scenario notes. This probe tests its own periodic thread under the recorded settings; it is not instrumentation inside an arbitrary application thread.

## Repeat idle and CPU load on one target

Copy both QNX executables, `scripts/compare.sh`, and `tests/` plus the three QNX test binaries if running tests. Run `test-timing`, `test-sleep` and `sh tests/cli.sh BIN_DIR` **on QNX**, not on the Linux cross-build host. Fixtures explicitly print `SIMULATED TEST FIXTURE`; their passing output proves timing logic, not target latency.

Create `target-notes.txt` with the actual board/model or QEMU version and full launch command, VM host CPU and load, vCPU count, SDP package versions, compiler/build evidence paths, scheduler policy/priority names, affinity or adaptive partition settings, power state, and known background processes. Record any unknowns honestly. Under QEMU, retain the generated image configuration and identify its package version without redistributing proprietary images.

From the target directory, assuming binaries are in `./bin`, eight visible CPUs and eight workers:

```sh
sh scripts/compare.sh ./bin run-001 'QNX 8.0 / actual target description' target-notes.txt 8 10 1000 1000
cat run-001/manifest.txt run-001/idle.txt run-001/idle.exit run-001/loaded.txt run-001/loaded.exit
```

Choose workers equal to the online CPU count initially (1..64). For more than 64 CPUs, constrain the target configuration or document that the scenario does not contend across all CPUs. The script preserves raw stdout, stderr, per-wake CSV, verdict exit codes, notes and worker logs. It refuses an existing output directory. Both runs use the same executable, target, period, budget, N and inherited scheduling settings. The harness returns 0 when capture completes, **even when Wakecheck returns 1**; inspect the `.exit` files. It returns 2 if measurement or worker readiness/liveness fails. A missing `complete=1` in the manifest means the scenario is incomplete.

Each worker runs an integer loop, checks the monotonic clock every 4096 operations and exits after a bounded duration: rounded nominal measurement duration plus 15 seconds for startup and evidence capture. The harness warms up workers for one second, verifies readiness/liveness, runs the measurement and terminates/reaps its own workers. Maximum scenario schedule is ten minutes per run; typical settings take about 21 seconds total. Worker expiry is cooperative when scheduled, not a hard real-time watchdog. If starvation or a paused VM outlasts the worker duration, the harness reports an incomplete scenario. Do not interpret it as a valid loaded comparison.

The workload is repeatable; the resulting latency is not guaranteed repeatable. Keep scheduler settings identical; use a time-sharing policy for equal-priority CPU workers. An inherited FIFO policy can starve the probe until workers expire, which invalidates this harness capture. Record and explicitly configure appropriate scheduling before both runs when necessary. Liveness proves that workers remained present, not a particular utilization percentage. Document background load and do not promise that this workload is a worst case.

Host harness example (not QNX evidence):

```sh
sh scripts/compare.sh build/host evidence/host-run-new 'macOS HOST ONLY' docs/host-notes.txt 8 10 1000 100
```

Report the actual idle and loaded verdicts even if both pass, both fail or loaded lateness is smaller. QEMU demonstrates functionality; it establishes neither production-hardware latency nor a worst-case bound. An observed PASS applies only to this finite run and configuration. A FAIL gives a reproducible starting point for investigating scheduling priority, CPU placement and contention, then rerunning under the same workload.

## Tests and delivery

`make test` runs the C and shell suites, including the release gate. `make test-tools` adds Python standard-library tests for JSON and offline reporting. Test fixtures are only linked into `fixture-wakecheck`, never the released CLI. Timing values are deliberately synthetic in those tests.

- [v1.0 engineering validation and exact reproduction commands](docs/engineering-validation.md)
- [Environment and verification record](docs/environment.md)
- [Evidence provenance and local-path redactions](evidence/README.md)
- [Preferred Docker build/target setup](docs/docker-setup.md)
- [Ubuntu VM setup proposal](docs/vm-setup.md)
- [Milestones and submission readiness](docs/milestones.md)
- [Submission description and 2:40 demo script](docs/submission.md)
- [Third-party material and AI assistance](THIRD_PARTY.md)
- [MIT license](LICENSE)

No dashboard, cloud service, Flutter UI or Rust toolchain is planned. Deadline: **December 15, 2026, 20:00 WAT / 19:00 UTC**; owner review target **December 14**. The official rules give December 15 at 14:00 EST and require a public open-source repo and public YouTube demo. Publication and entry remain owner-approved actions. [Official rules](https://qnx.devpost.com/rules).
