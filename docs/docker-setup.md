# Docker route on the Intel Mac

Preferred setup as of December 9, 2026 WAT (December 8 UTC). The separate Ubuntu Desktop VM proposal is a fallback and has not been approved or provisioned.

QNX documents [a macOS + Ubuntu Docker build workflow](https://qnx.software/en/blog/2026/how-to-use-macos-to-develop-for-qnx), with [companion scripts](https://gitlab.com/qnx/projects/docker-mac). macOS does not execute the Linux SDP host binaries itself: QNX Software Center supplies the SDK and Linux host tools, and the container executes them. A standalone desktop VM is not required for this build route.

## What is implemented

`docker/Dockerfile` builds a small Ubuntu 22.04 amd64 development image containing a C toolchain, Make, file inspection, SSH client and headless x86 QEMU. Its Ubuntu base is pinned by digest. Apt dependencies come from Ubuntu repositories; installed package versions and the resulting image ID must also be retained for reproduction because repository contents can change.

The QNX companion repository was inspected at commit `e2b8d0a4871f5f4284bbf9582aa081f4517eba31`. Its broad privileged/home-directory launcher and large ROS-oriented dependency set are not executed or copied. Our independently written launcher:

- Uses an unprivileged user, drops capabilities, denies privilege escalation and limits CPU, RAM and process count.
- Mounts this project read-only, with only `build/` writable.
- For a QNX build or image generation, mounts the SDK and the activated configuration’s `license/` directory read-only. It copies the license files into the container’s private tmpfs because the tools need a writable configuration. The container discards the copy on exit.
- Runs the build and guest with Docker networking disabled. The QNX guest has no network adapter. The serial console uses container loopback with no published port.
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

## Licensed SDK setup

For a fresh machine, accept and deploy the SDP 8.0 entitlement in [myQNX](https://www.qnx.com/getqnx). Install **QNX Software Center for macOS Hosts**, sign in and activate the deployed license. Add **QNX Software Development Platform 8.0** (`com.qnx.qnx800`), then add **QNX SDP Host Tools (Linux 64-bit)** under Manage Installation → Available. [QNX’s macOS Docker walkthrough](https://qnx.software/en/blog/2026/how-to-use-macos-to-develop-for-qnx).

Rebuild the development image after updating this checkout. The image registers the invoking UID and GID so SDK helpers can resolve the non-root user. From the project root, adjust the SDK paths if needed:

```sh
sh scripts/docker.sh build-image
export QNX_SDP_DIR="$HOME/qnx800"
export QNX_CONFIG_DIR="$HOME/.qnx"
sh scripts/docker.sh qnx-build
sh scripts/docker.sh qnx-image
sh scripts/docker.sh qnx-run
```

`qnx-build` checks the Linux host tools, prints the qcc variant version, and builds the app, smoke program and tests. `qnx-image` stages those files in the data partition and builds a headless x86-64 QNX image using the installed `mkqnximage`. It creates `build/qnx-guest` only if absent. After rebuilding the application or changing the target scripts, move the existing guest directory aside before generating a new image.

`qnx-run` boots that image with QEMU TCG, one vCPU and 512 MiB RAM. It uses a snapshot of the guest disk and sends the test command over the serial console. The guest runs `qnx-smoke` first, verifies the QNX version, runs the test suite and then captures idle and load. It returns the results archive over the same console. Inspect the reported `build/qnx-guest/run.*/results/` directory for the individual exit codes, guest logs and raw comparison CSVs. The wrapper checks the run completed, while the two verdict files record whether the budget held.

The emulator is suitable for verifying functionality. Treat its latency values as observations of the recorded run and configuration. Preserve the raw console output and generated image under ignored `build/`. The SDK and license stay outside the repository.

See the [environment record](environment.md) for the observed toolchain and target results.
