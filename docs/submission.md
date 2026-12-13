# Wakecheck demo guide

**QNX Global Hackathon · Developer Tooling & Host Tools · Timothy Adewuyi**

The 2 minute 17 second demo follows a factory monitor that needs to poll a sensor every 10 ms. Wakecheck models that schedule with a periodic thread. The factory, vehicle and robot illustrations explain potential applications.

| Time | What to inspect |
| --- | --- |
| 0:00 | Compare scheduled releases with observed wake-ups. A late wake can cross several deadlines. |
| 0:33 | The probe sleeps until an absolute monotonic deadline and immediately reads the clock. [Measurement code](../src/measurement.c) |
| 0:45 | The terminal animation replays a [QNX 8 serial session](../evidence/demo-session.txt) with the wait shortened. Of 1,000 scheduled releases, 928 woke and 72 were skipped. Exit 1 signals a timing failure. |
| 1:11 | Release 85 woke 38,704,840 ns late. Its CSV row records three skipped releases. |
| 1:17 | A separate [idle and load experiment](../evidence/qnx-qemu-matrix-001/README.md) compares [idle](../evidence/qnx-qemu-matrix-001/results/p10-02/comparison/idle.csv) and [loaded](../evidence/qnx-qemu-matrix-001/results/p10-02/comparison/loaded.csv) data. Both failed. The 321.661 ms gap is elapsed time between two wakes, distinct from the maximum lateness of 321.355 ms. |
| 1:42 | The [three recipes](../examples/workloads/README.md) use different periods and budgets. [Guest checks](../evidence/qnx-workload-recipes-001/README.md) record all three runs. |
| 1:59 | The [release gate](../examples/release-gate/README.md) simulates deployment locally. Exit 0 allows it, 1 blocks it and 2 indicates an error. |

## Verify the comparison without a QNX installation

From the repository root, use Python 3 to recompute the twelve historical summaries from their CSV files.

```sh
matrix=evidence/qnx-qemu-matrix-001
python3 "$matrix/verify_csv.py" > build-summary.csv && diff -u "$matrix/summary.csv" build-summary.csv
```

An empty diff confirms the saved summaries. The [target setup](../docs/docker-setup.md) and [engineering validation](engineering-validation.md) describe how to collect new measurements. Timing depends on the guest and host workload. Production conclusions require target hardware.

[Source and media credits](../THIRD_PARTY.md)
