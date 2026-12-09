# Environment and verification record

Discovery and implementation date: **December 8, 2026**. Raw discovery was captured at approximately 22:35 UTC / 23:35 WAT; see the timestamp in [environment-discovery.txt](../evidence/environment-discovery.txt).

## Existing workspace and host

The initial workspace was empty, with no Git repository, license or project files. No existing work was overwritten. A local Git repository was initialized on `main`; initially it had no remotes or commits. This first section records initial discovery; the later Docker continuation and private GitHub repository are recorded below.

Actual host: Intel MacBookAir, macOS **15.8.1** (build 24H212), Darwin 24.6.0, x86_64. Intel Core i5-1030NG7 at nominal 1.10 GHz, 8 online logical CPUs, 8 GiB RAM. Available disk space was about **17 GiB**. Apple clang **16.0.0** and GNU Make **3.81** are installed.

`qcc`, `qemu-system-x86_64`, VirtualBox, Multipass, Lima and UTM CLI were not on PATH. No QNX environment variables were set. Targeted filename searches under Applications, /opt, local binaries, Downloads, Documents and Development found no usable QNX SDP installation, qcc executable or `.qcow2`/`.vmdk`/`.vdi` VM image. Common top-level VM/SDP directory names were checked. These searches do not establish that no remote target exists; none was supplied or connected to this workspace.

Docker Desktop CLI is installed and the selected context is `desktop-linux`, but both container and image listing failed because its daemon socket does not exist. It was not started or installed. No usable Linux guest or bootable QNX target was identified. No unrelated project files were modified.

[QNX's installation guide](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.qnxsdp.quickstart/topic/install_host.html) excludes macOS as an SDP host and requires supported x86 Linux/Windows plus a licensed account. The detailed support release-note link redirected to a login; public [QNX GA host notes](https://myqnx.com/developers/docs/relnotes8.0/com.qnx.doc.release_notes/topic/sdp8_rn.html) and [QEMU guidance](https://qnx.github.io/codelabs/setup-qsti-qemu-on-ubuntu/index.html) support choosing Ubuntu Desktop 22.04 amd64 for the proposal. No account was accessed or license accepted.

## Commands actually run

- Discovery: `uname -a`, `uname -m`, `sw_vers`, CPU/RAM `sysctl` queries, `df -h .`, `cc --version`, `make --version`, PATH/environment checks, targeted `rg --files` searches, `docker context ls`, `docker ps -a`, `docker image ls`. [Raw host discovery](../evidence/environment-discovery.txt).
- `make test` passed with `-O2 -std=c11 -Wall -Wextra -Wpedantic -Werror`. [Output](../evidence/host-tests.txt).
- `make test BUILD=build/sanitized CFLAGS='-O1 -g -std=c11 -Wall -Wextra -Wpedantic -Werror -fsanitize=address,undefined -fno-omit-frame-pointer'` passed. [Output](../evidence/host-sanitizers.txt).
- `sh -n scripts/compare.sh tests/cli.sh` passed shell syntax checking.
- `make qnx` was attempted and failed with `qcc: No such file or directory`, exit 2. [Output](../evidence/qnx-build-attempt.txt). No QNX executable was produced or executed.
- `sh scripts/compare.sh build/host evidence/host-run-001 'macOS 15.8.1 Intel HOST ONLY; not QNX' docs/host-notes.txt 8 10 1000 100` completed with harness exit 0. [Harness output](../evidence/host-comparison.txt).
- A Python standard-library CSV check independently recomputed deadline/wake differences, release accounting, nearest-rank p99, maximum and strict budget exceedances for both host runs, and checked matching scheduling metadata. [Result](../evidence/host-csv-verification.txt).

An initial build exposed unavailable macOS `sched_getscheduler`/`sched_getparam` APIs and a hidden CPU-count extension. The implementation now uses `pthread_getschedparam` and macOS `sysctlbyname`; the corrected build and tests passed. This is a host portability correction, not proof of QNX compatibility.

## Actual host observations — not QNX evidence

The real host comparison used 10 ms periods, a 1000 µs budget and 100 scheduled releases in each run. Both produced 100 measured wakes, zero skipped releases and **FAIL**, exit 1. Idle p99 was **2,376,000 ns**, maximum **2,414,000 ns**, with **49** wakes over budget. Loaded p99 was **4,701,000 ns**, maximum **5,109,000 ns**, with **34** wakes over budget. The loaded tail increased while the over-budget count decreased in this finite run; this is not a universal performance conclusion.

Both reported 8 online CPUs, policy **1** (macOS `SCHED_OTHER`) and priority **31**. The eight workers reported the same settings. Each worker was bounded to 4 seconds; measurement started after a 1-second warmup and workers were terminated/reaped at completion. No affinity, power or background-app isolation was imposed. The manifest contains `complete=1`. All eight worker logs are retained.

- [Idle raw output](../evidence/host-run-001/idle.txt), [exit status](../evidence/host-run-001/idle.exit), [per-wake CSV](../evidence/host-run-001/idle.csv)
- [Loaded raw output](../evidence/host-run-001/loaded.txt), [exit status](../evidence/host-run-001/loaded.exit), [per-wake CSV](../evidence/host-run-001/loaded.csv)
- [Manifest](../evidence/host-run-001/manifest.txt), [scenario notes](../evidence/host-run-001/notes.txt)

Synthetic fixtures in deterministic tests are explicitly labelled and separate from these real host measurements. Neither kind of host validation is a QNX runtime test.

## Docker continuation — December 9 WAT

The owner asked to try Docker before provisioning a separate Ubuntu Desktop VM. QNX's [macOS container workflow](https://qnx.software/en/blog/2026/how-to-use-macos-to-develop-for-qnx) confirms that its Linux host binaries can execute in an Ubuntu container on this Mac, with SDK/tools supplied through macOS QNX Software Center. The earlier implication that a standalone Linux desktop VM was required was too narrow. The old 80 GiB allowance belongs only to that unapproved VM proposal.

Commands and actual results, under [docker-attempt-001](../evidence/docker-attempt-001/):

- `docker desktop start --timeout 30` succeeded, exit 0. Server 29.1.3, Linux x86_64, 8 visible CPUs and about 4.1 GB assigned memory. The existing Alpine image executed a bounded `uname`/OS command successfully; no database was started. [Discovery](../evidence/docker-attempt-001/discovery.txt), [existing-image smoke](../evidence/docker-attempt-001/existing-container.txt).
- The normal Docker credential-helper path stalled; a public Ubuntu pull timed out at 120 seconds. An isolated anonymous client configuration successfully pulled the public image without changing the owner's Docker account/config. [Original pull](../evidence/docker-attempt-001/ubuntu-pull.txt), [successful anonymous pull](../evidence/docker-attempt-001/ubuntu-anonymous-pull.txt).
- `sh scripts/docker.sh build-image` succeeded with Ubuntu 22.04 pinned by digest. Apt reported 111 MB of package archives and 399 MB additional installed package space. Actual image identity and package versions are retained; these figures exclude the licensed SDK and a QNX image, whose download/install sizes remain unknown. [Build log](../evidence/docker-attempt-001/image-build.txt), [image inspection](../evidence/docker-attempt-001/image-inspect.json), [packages](../evidence/docker-attempt-001/packages.txt), [storage](../evidence/docker-attempt-001/storage.txt).
- `sh scripts/docker.sh linux-test` passed, exit 0: Ubuntu 22.04.5, Linuxkit kernel 6.12.54, GCC 11.4.0 and Make 4.3. It compiled all portable binaries and passed the deterministic suite. This is **Linux host validation**, not QNX runtime. [Output](../evidence/docker-attempt-001/linux-test.txt).
- A live Linux CLI smoke also ran with 10 ms periods, 1000 µs budget and 10 releases. It measured all 10 wakes, reported five over-budget wakes, no skips and exit 1. This exercises the real Linux absolute-sleep backend; it is a short functional observation, not QNX evidence or a latency bound. [Command/output](../evidence/docker-attempt-001/linux-live-smoke.txt), [CSV](../evidence/docker-attempt-001/linux-live-smoke.csv).
- `sh scripts/docker.sh tcg-probe` passed its initialization check, wrapper exit 0. QEMU 6.2.0 initialized with TCG, paused CPU and no guest image; the planned two-second timeout returned inner exit 124. It did **not boot QNX**. [Output](../evidence/docker-attempt-001/tcg-probe.txt).
- The missing-SDK cross-build preflight now exits 2 without starting a container. An initial shell-dependent exit 1 was found and corrected with explicit validation; that initial output is preserved too. No qcc cross-build succeeded. [Current preflight](../evidence/docker-attempt-001/qnx-build-preflight.txt).

The container image contains only Ubuntu/tooling dependencies, no proprietary SDK or licenses. The new launcher does not use privileged mode, mount the home directory or expose the Docker socket. Existing C source and previous macOS evidence were preserved. See [the scoped Docker setup](docker-setup.md) for mount details and exact reproduction commands.

The last storage snapshot showed about **12 GiB free** on the Mac and **1.6 GiB actually allocated** to Docker's sparse disk file, which also includes engine/build-cache data. Docker reported the development image's content size as 167,137,240 bytes; that is not its complete host disk footprint. Check QSC's actual SDK download/install requirement before proceeding; the licensed SDK and QNX image have not been downloaded.

## Initial blocker before the owner installed SDP

The first Docker attempt lacked an installed SDP 8.0 and an activated license. The owner subsequently completed setup in QNX Software Center and installed the Linux host tools. The next section records verification after that change.

## Private GitHub repository

The owner authorized committing and pushing the project to the `adewuyito` GitHub account. A **private** development repository was created at [adewuyito/qnx-wakecheck](https://github.com/adewuyito/qnx-wakecheck). This is review/backup storage; public visibility, YouTube upload and hackathon submission remain unapproved.

Before the initial push, the candidate files were checked for credential-like values, proprietary SDK/license files, binary artifacts and absolute local home paths. Build outputs and local-only originals are ignored. Five logs have explicitly marked local-path/session-ID redactions; their full originals were preserved in ignored `.local/evidence-originals/`. See [evidence provenance](../evidence/README.md). Timing samples and version/verdict values were preserved. The commit author uses the authenticated account's GitHub noreply address.

`make test` and shell syntax checks passed before the initial commit. Those checks covered the initial host implementation.


## QNX 8.0 target verification — December 9, 2026

The macOS owner activated QNX SDP 8.0 and installed the Linux x86-64 host tools. The restricted Ubuntu container used the owner’s existing activation and GCC 12.2.0 (`gcc_ntox86_64`). The compiler emitted x86-64 executables using `/usr/lib/ldqnx-64.so.2`. The optional `qconfig` command was absent. The launcher prints the compiler version directly and keeps the license’s writable working copy on tmpfs.

QEMU 6.2.0 booted the image generated by the installed `mkqnximage`. The guest identified itself as **QNX 8.0.0**, kernel build `2026/10/30-09:10:05EDT`, machine `x86pc`, architecture `x86_64`. `qnx-smoke` executed the absolute monotonic sleep and exited 0. The timing, interrupted-sleep fixture and CLI test groups each exited 0 on the guest. This meets the December 10 build-and-run milestone.

The first SSH-based boot reached the QNX console but the forwarded SSH connection timed out. The working runner embeds the cross-built binaries in the licensed data image, starts a snapshot with one vCPU and 512 MiB RAM, and issues the test command over serial. It uses a loopback serial endpoint within a network-isolated container. Neither the generated image nor the installed SDK or license is tracked.

The first serial idle/load capture was incomplete. Both probe executions produced data, but the 13-second worker expired before the harness's post-run liveness check. The runner preserves that result separately. The harness now uses a bounded window of nominal run duration plus 15 seconds and cleans the workers up as soon as capture completes.


The second capture completed with one worker, a 25-second upper limit and one second of warmup. Both conditions used `SCHED_RR` at priority 10, a 10 ms period, 1 ms budget and 1,000 scheduled releases. Idle measured 985 wakes, with p99 12.806 ms, maximum 26.977 ms, 513 over budget and 15 skipped releases. Under load it measured 851 wakes, with p99 24.575 ms, maximum 762.673 ms, 851 over budget and 149 skipped releases. Both probes exited 1 and the harness exited 0. CSV verification independently reproduced the counts, percentile and maximum.

These are observations of a QEMU TCG session on a shared macOS host. An idle failure is a baseline finding in this environment. A skipped release is independently grounds for failure even if the measured p99 is within budget. The results establish that the QNX tool and reproduction path work. Production hardware latency and a worst-case bound remain unmeasured.

The [QNX run record](../evidence/qnx-qemu-001/README.md) links the full commands, toolchain versions, exits, raw CSVs and first incomplete capture.
