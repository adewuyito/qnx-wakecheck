# Local release qualification

Run the gate on the QNX target using the cross-built `qnx-wakecheck`. The example runs one wake-up check and preserves its exit code in a new artifact directory. The simulated deployment is a local text file.

```sh
sh qualify.sh ./qnx-wakecheck release-artifacts 10 1000 1000
```

The arguments are the probe executable, a new artifact directory, period in milliseconds, budget in microseconds, and scheduled releases. Copy `qualify.sh` and the cross-built probe to the target, or use the existing Docker/QEMU v1 validation workflow, which embeds the example and tests its three outcomes on the guest.

| Probe exit | Gate exit | Outcome |
| --- | --- | --- |
| 0 | 0 | Creates `deployment-simulated.txt` only after validating that both artifacts exist |
| 1 | 1 | Reports a timing-budget failure and retains the CSV and JSON |
| 2 | 2 | Reports a measurement/configuration error and retains diagnostics and any files produced |

The gate saves `probe.exit`, `wakecheck.txt`, and `wakecheck.stderr` as well as `wakes.csv` and `summary.json` when produced. Missing required artifacts and unexpected process exits are measurement errors. Upload the directory as job artifacts in a real pipeline and allow a subsequent deployment job only when the gate job exits 0. This script itself uses no network and performs no deployment.

`make test` exercises all three outcomes with deterministic fixtures. Results from a native Linux or macOS probe carry host-only labels.
