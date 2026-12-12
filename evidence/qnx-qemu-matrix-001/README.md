# QNX 8.0.0 final validation matrix

The matrix uses the Wakecheck and load-worker binaries from the verified QNX build. The matrix image is generated under `build/qnx-guest-matrix` and the original image and run record are retained. Image and binary checksums, Docker identity, and the source base commit are in [environment.txt](environment.txt).

## Reproduction

From the repository root with the local licensed SDP and development Docker image available:

```sh
WAKECHECK_QNX_MATRIX=1 QNX_SDP_DIR="$HOME/qnx800" QNX_CONFIG_DIR="$HOME/.qnx" \
    sh scripts/docker.sh qnx-image
WAKECHECK_QNX_MATRIX=1 sh scripts/docker.sh qnx-run
python3 evidence/qnx-qemu-matrix-001/verify_csv.py
```

Generate the image in a fresh checkout or move an old `build/qnx-guest-matrix` directory aside first. Each runner invocation allocates a fresh local run directory. For a new capture, pass its extracted `results/` directory to `verify_csv.py` as an argument.

The QEMU configuration matches the verified run: QEMU TCG, one vCPU, 512 MiB RAM, `pc` machine, `max` CPU and a snapshot IDE disk. The guest runs on an Intel Mac through Docker Desktop. Idle and loaded conditions alternate within a pair, with idle first. The capture first runs all three 10 ms pairs and then all three 25 ms pairs in the same guest boot. Both conditions use a 1 ms budget and 1,000 scheduled releases. Loaded runs use one CPU worker with a 45-second cap and one second of warmup. The probe and load worker are expected to inherit `SCHED_RR`, policy 2, at priority 10.

No screen recording runs during collection. Background host load is uncontrolled and sampled in [host-load.txt](host-load.txt). The ordering and small number of repeats limit causal interpretation. Results describe this QEMU setup. Physical hardware latency and a worst-case bound remain unmeasured.

The verifier reconstructs each run's scheduled epoch from the release indices and deadlines. It subtracts the deadline from each wake timestamp, reconstructs missing releases from release-index gaps, and verifies that wakes and skips total 1,000. It independently computes the p99 at rank `ceil(0.99 × measured wakes)` and the maximum from measured wakes. Budget counts include only lateness strictly greater than the threshold. Any skipped release causes a FAIL verdict at every threshold. The 2 ms and 5 ms columns use the same captured samples.

Harness exit 0 means capture completed. Actual Wakecheck exit 0 means the 1 ms budget passed, exit 1 means budget failure, and exit 2 means an input or measurement error. Pairs with a harness error or invalid output are excluded from the completed comparison and retained as evidence.

## Capture record

The guest identified itself as `QNX noname 8.0.0 2026/10/30-09:10:05EDT x86pc x86_64`. The [original guest smoke](results/smoke.txt), timing, sleep, and CLI tests exited 0. The [retry guest](retry/) also passed the same checks. The CLI used the QNX absolute monotonic sleep backend and the verified QNX GCC 12.2.0 binaries.

The [first wrapper](runner.txt) exited 2 because the serial transfer exceeded its then 600-second deadline. Four verified pairs and the rejected pair had arrived intact. The runner preserved the truncated stream. A saved disk overlay let the [recovery boot](recovery-run.txt) export the remaining `p25-03` evidence without rerunning its measurements. The seven files already received for that pair matched the recovery byte-for-byte. The recovery command, QEMU launch, and original aggregate harness status are preserved alongside the results. Matrix mode now allows 1,200 seconds for measurements and export.

The [original p25-01](incomplete-attempts/p25-01-original/) returned harness exit 2. Its worker reached the 45-second cap before the final liveness check. Its idle and loaded CLI outputs are retained, but neither is included in the completed matrix. A [fresh boot of the same image](retry-run.txt) repeated that pair with identical settings. The replacement appears in `results/p25-01`. The truncated p25-03 transfer is also retained separately from the complete recovered pair.

## Results

All six included pairs returned harness exit 0. All 12 actual 1 ms CLI exits were **1 (FAIL)**. Every hypothetical 2 ms and 5 ms verdict was also **FAIL**. All runs observed over-budget wakes and skipped releases. The original wrapper's export timeout and the rejected pair's harness error are separate from these CLI verdicts.

| Pair | Wakes/skips, idle → load | p99 ms, idle → load | Max ms, idle → load | Over 1/2/5 ms, idle → load |
| --- | ---: | ---: | ---: | ---: |
| [p10-01](results/p10-01/) | 954/46 → 950/50 | 15.553 → 23.667 | 89.048 → 259.974 | 657/115/24 → 948/638/309 |
| [p10-02](results/p10-02/) | 854/146 → 674/326 | 51.451 → 90.291 | 270.733 → 321.355 | 849/344/63 → 673/604/336 |
| [p10-03](results/p10-03/) | 832/168 → 574/426 | 53.105 → 155.667 | 396.471 → 538.943 | 797/298/77 → 573/527/355 |
| [p25-01](results/p25-01/) | 972/28 → 928/72 | 47.299 → 65.069 | 96.848 → 260.474 | 972/712/40 → 894/678/338 |
| [p25-02](results/p25-02/) | 986/14 → 941/59 | 32.126 → 56.057 | 47.022 → 254.693 | 827/111/29 → 839/667/273 |
| [p25-03](results/p25-03/) | 922/78 → 980/20 | 74.458 → 34.859 | 498.253 → 70.858 | 839/268/53 → 823/636/216 |

Each row reports the two conditions of one matched pair. Wakes plus skips sum to 1,000 per condition. Counts and metrics above were recomputed from [the raw CSVs](results/) and checked against the device reports. [Full precision and verdicts](summary.csv).

Load raised p99 and skips in all three 10 ms pairs. At 25 ms it raised them in the replacement p25-01 and in p25-02, but both fell in p25-03. The 10 ms p99 range was 15.553–53.105 ms idle and 23.667–155.667 ms loaded. The 25 ms range was 32.126–74.458 ms idle and 34.859–65.069 ms loaded.

At 25 ms the median skips were lower in this capture: idle went from 146 to 28 and load from 326 to 59. Idle skip ranges were 46–168 at 10 ms and 14–78 at 25 ms. Loaded skip ranges were 50–426 and 20–72. The ranges overlap. The period groups ran in order, host load fluctuated, and one 25 ms pair was retried, so these observations apply to the recorded emulation sessions.

## Demo selection

Use [p10-02](results/p10-02/). Its 90.291 ms loaded p99 is the exact median of the three complete 10 ms loaded runs. Keep its original idle partner. Show 51.451 → 90.291 ms p99, 146 → 326 skipped releases, and the two actual FAIL verdicts against 1 ms. If showing counts over budget, use 849 of 854 observed wakes idle and 673 of 674 with load. Fewer wakes were measured with load because more releases were skipped.
