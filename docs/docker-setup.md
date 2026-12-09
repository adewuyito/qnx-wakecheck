# Docker route on the Intel Mac

Preferred setup as of December 9, 2026 WAT (December 8 UTC). The separate Ubuntu Desktop VM proposal is a fallback and has not been approved or provisioned.

QNX documents [a macOS + Ubuntu Docker build workflow](https://qnx.software/en/blog/2026/how-to-use-macos-to-develop-for-qnx), with [companion scripts](https://gitlab.com/qnx/projects/docker-mac). macOS does not execute the Linux SDP host binaries itself: QNX Software Center supplies the SDK and Linux host tools, and the container executes them. A standalone desktop VM is not required for this build route.

## What is implemented

`docker/Dockerfile` builds a small Ubuntu 22.04 amd64 development image containing a C toolchain, Make, file inspection, SSH client and headless x86 QEMU. Its Ubuntu base is pinned by digest. Apt dependencies come from Ubuntu repositories; installed package versions and the resulting image ID must also be retained for reproduction because repository contents can change.

The QNX companion repository was inspected at commit `e2b8d0a4871f5f4284bbf9582aa081f4517eba31`. Its broad privileged/home-directory launcher and large ROS-oriented dependency set are not executed or copied. Our independently written launcher:

- Uses an unprivileged user, drops capabilities, denies privilege escalation and limits CPU, RAM and process count.
- Mounts this project read-only, with only `build/` writable.
- For a QNX cross-build, also mounts the specifically selected SDK and activated QNX configuration read-only. It does not mount the home directory, Docker socket or arbitrary credentials.
- Disables networking for tests, the paused TCG probe and the cross-build. Local owner-activated licensing is assumed. A floating/network license would need a separately reviewed network configuration.
- Never copies an SDK or license into an image or the repository, and never accepts a license or activates one.

## Commands

From the project root:

```sh
sh scripts/docker.sh build-image
sh scripts/docker.sh linux-test
sh scripts/docker.sh tcg-probe
```

`linux-test` builds into `build/docker-linux`, preserving `build/host` and existing evidence. It prints **LINUX CONTAINER HOST TEST ONLY** and runs the deterministic suite. It does not test QNX runtime.

`tcg-probe` starts QEMU's TCG machine initialization, with the CPU deliberately paused and **no guest image attached**, then stops it after two seconds. The inner timeout exit 124 is expected; the wrapper returns 0 only for that expected result. This checks the emulator can initialize under the container restrictions. It does not boot QNX or execute `qnx-smoke`.

Override `WAKECHECK_DOCKER_IMAGE` for a different local tag. `WAKECHECK_BASE_IMAGE` explicitly overrides the pinned base when rebuilding; retain the chosen digest and build log.

## Docker credential-helper issue encountered

Docker Desktop started successfully using `docker desktop start --timeout 30`. Its existing credential helper stalled public registry access, so a second attempt used an isolated, anonymous client configuration for the public Ubuntu image. No normal Docker configuration or account was modified.

To use the same isolated setup on this Mac after the files under `build/` have been prepared:

```sh
mkdir -p build/docker-anonymous-client
printf '%s\n' '{"cliPluginsExtraDirs":["/Applications/Docker.app/Contents/Resources/cli-plugins"]}' \
    > build/docker-anonymous-client/config.json
DOCKER_CONFIG="$PWD/build/docker-anonymous-client" \
DOCKER_HOST="$(docker context inspect desktop-linux --format '{{.Endpoints.docker.Host}}')" \
DOCKER_CONTEXT= \
sh scripts/docker.sh build-image
```

The isolated configuration contains only the installed Docker CLI plugin directory, no credentials. Keep this workaround local; another host may not need it. Use the same environment for `linux-test` or `tcg-probe`. The default command uses the owner's existing Docker context normally. Review a credential-helper prompt personally if choosing to use the normal configuration; do not paste passwords into chat.

## Blocked owner step: QNX Software Center and entitlement

No local SDP 8.0 installation with Linux qcc or activated QNX configuration was found. The owner's entitlement status is unknown. Before `qnx-build` can succeed, the owner must:

1. Obtain/deploy the SDP 8.0 entitlement through [Get QNX](https://www.qnx.com/getqnx) and personally accept the license in myQNX.
2. Install **QNX Software Center for macOS Hosts** from the [QNX Download Center](https://www.qnx.com/download/index.html). This installation has not been performed or approved by the owner in this session. The article links its download entry; choose the macOS installer rather than Linux.
3. Sign into QSC, activate the deployed license, add **QNX Software Development Platform 8.0** (`com.qnx.qnx800`), and then add **QNX SDP Host Tools (Linux 64-bit)** from Manage Installation → Available. Inspect QSC's actual download/install size before proceeding; no 80 GiB Docker requirement is asserted.

After those owner-controlled steps, set the actual installed directories and run:

```sh
QNX_SDP_DIR="$HOME/qnx800" QNX_CONFIG_DIR="$HOME/.qnx" \
sh scripts/docker.sh qnx-build > qnx-container-build.txt 2>&1
status=$?
printf '%s\n' "$status" > qnx-container-build.exit
```

Use a new evidence directory for those logs. The launcher checks for the Linux qcc file before executing Docker. The container sources `qnxsdp-env.sh`, verifies that `QNX_HOST` points to Linux x86_64 tools, prints versions, cross-builds the CLI/load/smoke and compiles target tests. It does **not** execute target binaries on Linux. Read-only licensing may expose an activation/cache requirement; report its actual error rather than widening mounts or changing license state automatically.

## Actual QNX runtime gate

Once the licensed SDK is available, the next target experiment is a minimal x86_64 QNX 8.0 image under the installed QEMU with TCG. A container is the Linux build/emulator host, not the QNX target.

Generate the image in a fresh directory under `build/` using the installed SDP's `mkqnximage --type=qemu --arch=x86_64 --graphics=no` workflow. Inspect that version's `--help`, generated disk format and launch script. Then prepare and record the exact headless launch command with `-accel tcg`, one virtual CPU and suitable RAM. Do not assume nested KVM is available. Generated image names, firmware and disk arguments remain unverified until the licensed generator can run.

For a guest with SSH, use QEMU user networking with a guest SSH forward, and bind the Docker-published port only to `127.0.0.1`. This needs a separate runtime invocation with networking; the current `--network none` build/test runner intentionally has no published port. Alternatively use the guest serial console. No privileged container, KVM device or host-wide network is needed for the proposed TCG experiment.

Only after the guest identifies itself as QNX 8.0 and actually executes `qnx-smoke` does the runtime milestone pass. Preserve the image/toolchain versions, full emulator command, guest OS/version, smoke output and exit, then the same-target idle/load measurements. QEMU/TCG proves functionality, not production hardware latency or a worst-case bound. The December 10 go/no-go gate remains unchanged.

## Verified attempt

The image build and Linux deterministic suite succeeded. A live Linux CLI smoke executed the absolute-sleep path and reported budget FAIL (exit 1). The paused TCG initialization probe also succeeded. **No QNX cross-build or QNX guest execution has succeeded.** Full commands, versions, outputs and exit files are in `evidence/docker-attempt-001/`; see [the environment record](environment.md).

The last storage snapshot has about 12 GiB free on the Mac. Image creation is complete, but licensed SDK and guest-image sizes remain unknown. Inspect those actual sizes in QSC rather than applying the old desktop VM allowance. The setup record distinguishes Linux tests, emulator initialization, cross-build, and QNX execution separately.
