# QNX verification of the workload recipes

On December 12, 2026, the three recipe commands ran on the existing QNX 8.0.0 x86_64 guest under QEMU 6.2.0 TCG. The guest booted from the v1 validation image with one vCPU and 512 MiB RAM, using its snapshot mode. The smoke test ran before the recipes. The recipes ran in sequence with inherited scheduling and without a CPU worker. [Guest version](results/uname.txt) · [Smoke test](results/smoke.txt) · [QEMU invocation](qemu.txt)

| Recipe | Period | Budget | Observed wakes | Skipped releases | Over-budget wakes | Gate and probe exit |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| [Factory](results/factory.command) | 10 ms | 1 ms | 937 | 63 | 834 | 1 (FAIL) |
| [Vehicle telemetry](results/vehicle-telemetry.command) | 20 ms | 2 ms | 919 | 81 | 317 | 1 (FAIL) |
| [Robotics](results/robotics.command) | 5 ms | 0.5 ms | 939 | 61 | 927 | 1 (FAIL) |

Each command scheduled 1,000 releases. The CSV-derived wake, skip and over-budget counts agreed with the JSON. Each gate blocked the local simulation and saved both exports. The serial wrapper and [artifact checks](results/checks.exit) returned 0. The first serial attempt hit the guest console's line length limit before any recipe ran. The completed retry sent the same recipe script in shorter chunks. [Verification output](verification.txt)

These are command checks using the periodic probe on this emulated guest. The factory demo uses the separate, historical matched `p10-02` pair. To reproduce the command checks, boot the v1 image or use a QNX target with the cross-built binary and gate script, then run the three commands linked in the table from a fresh writable directory. See the [recipe guide](../../examples/workloads/README.md) for setup and offline report commands.
