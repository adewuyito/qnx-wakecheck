# QNX 8.0.0 guest verification

Captured December 9, 2026 at 12:46 UTC on an Intel Mac running Docker Desktop. The Ubuntu 22.04 container cross-built the program with the owner's licensed QNX SDP 8.0 and booted a headless QNX 8.0.0 guest under QEMU 6.2.0 TCG. The guest had one vCPU and 512 MiB RAM. The probe and worker inherited QNX `SCHED_RR` at priority 10.

- [Toolchain and SDP package versions](toolchain.txt), [qcc command and build log](cross-build.txt), [image generation command and exit](image-build.txt)
- [QEMU command and shutdown](qemu.txt), [QEMU version](qemu-version.txt), [serial boot output](serial-boot.txt)
- [Guest OS](results/uname.txt), [absolute sleep smoke output](results/smoke.txt), [smoke exit](results/smoke.exit)
- [Timing test](results/timing.txt), [sleep fixture test](results/sleep.txt), [CLI tests](results/cli.txt). Each exited 0 in the guest.
- [Wrapper output](run.txt), [comparison manifest](results/comparison/manifest.txt), [comparison exit](results/compare.exit), [CSV verification](csv-verification.txt)

Both conditions used a 10 ms period, a 1,000 µs budget and 1,000 scheduled releases. The load condition used one CPU worker with a 25-second upper limit, a one-second warmup and the same scheduling settings. The comparison recognized both verdicts and completed with exit 0.

| Condition | Measured wakes | p99 (ms) | Maximum (ms) | Over budget | Skipped | Verdict |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| Idle | 985 | 12.806 | 26.977 | 513 | 15 | FAIL (1) |
| One CPU worker | 851 | 24.575 | 762.673 | 851 | 149 | FAIL (1) |

[Idle output](results/comparison/idle.txt), [idle CSV](results/comparison/idle.csv), [loaded output](results/comparison/loaded.txt), [loaded CSV](results/comparison/loaded.csv).

The idle baseline already failed. The loaded run had more over-budget wakes and skips in this session. QEMU TCG verifies functionality. The measurements apply to this guest and run; hardware latency and worst-case bounds require separate measurement.

The [first attempt](first-attempt-incomplete/compare.txt) used a 13-second worker limit and failed the post-run liveness check. It has separate [raw output and samples](first-attempt-incomplete/comparison/) and is excluded from the completed comparison.

The cross-build and image logs redact the local home path. The serial excerpt ends before the encoded results archive and removes terminal control characters. Unmodified guest reports and raw samples are kept in `results/`. Full originals, proprietary images, and generated keys remain on the local machine under ignored `build/` and `.local/`.
