#!/bin/sh
# Linux containers are build/test hosts. Only a booted QNX target proves runtime.
set -eu
root=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
image=${WAKECHECK_DOCKER_IMAGE:-qnx-wakecheck-dev:ubuntu22.04}
mode=${1:-help}
case "$mode" in
    build-image)
        if [ "$#" -ne 1 ]; then exit 2; fi
        set -- docker build --platform linux/amd64 --progress plain --tag "$image" \
            --build-arg "WAKECHECK_UID=$(id -u)" --build-arg "WAKECHECK_GID=$(id -g)"
        if [ -n "${WAKECHECK_BASE_IMAGE:-}" ]; then
            set -- "$@" --build-arg "BASE_IMAGE=$WAKECHECK_BASE_IMAGE"
        fi
        exec "$@" "$root/docker"
        ;;
    linux-test|tcg-probe|qnx-build|qnx-image|qnx-run)
        if [ "$#" -ne 1 ]; then exit 2; fi
        ;;
    *)
        echo 'Usage: sh scripts/docker.sh build-image|linux-test|tcg-probe|qnx-build|qnx-image|qnx-run' >&2
        echo 'QNX commands require QNX_SDP_DIR and QNX_CONFIG_DIR (licensed by the owner).' >&2
        exit 2
        ;;
esac
mkdir -p "$root/build"
set -- docker run --rm --init --platform linux/amd64 \
    --network none --cap-drop ALL --security-opt no-new-privileges \
    --pids-limit 128 --cpus 2 --memory 1g \
    --user "$(id -u):$(id -g)" \
    --env HOME=/home/wakecheck \
    --env "WAKECHECK_QNX_MATRIX=${WAKECHECK_QNX_MATRIX:-0}" \
    --env "WAKECHECK_QNX_VALIDATION=${WAKECHECK_QNX_VALIDATION:-0}" \
    --tmpfs /home/wakecheck:rw,mode=1777,size=67108864 \
    --tmpfs /tmp:rw,exec,nosuid,nodev,size=134217728 \
    --mount "type=bind,source=$root,target=/workspace,readonly" \
    --mount "type=bind,source=$root/build,target=/workspace/build" \
    --workdir /workspace

case "$mode" in
    linux-test)
        command='set -e; echo "LINUX CONTAINER HOST TEST ONLY; NOT QNX RUNTIME"; uname -a; cat /etc/os-release; cc --version; make --version; make test BUILD=build/docker-linux'
        ;;
    tcg-probe)
        command='set -e; echo "TCG INITIALIZATION PROBE ONLY; NO QNX IMAGE IS BOOTED"; qemu-system-x86_64 --version; status=0; timeout --signal=TERM --kill-after=2s 2s qemu-system-x86_64 -accel tcg -machine pc -m 64 -nodefaults -display none -serial none -monitor none -S || status=$?; echo "qemu_exit=$status (124 expected: deliberately stopped paused emulator)"; test "$status" -eq 124'
        ;;
    qnx-run)
        command='exec bash scripts/qnx-run.sh'
        ;;
    qnx-build|qnx-image)
        if [ -z "${QNX_SDP_DIR:-}" ] || [ -z "${QNX_CONFIG_DIR:-}" ]; then
            echo 'Set QNX_SDP_DIR and QNX_CONFIG_DIR to the installed SDK and owner-activated configuration' >&2
            exit 2
        fi
        case "$QNX_SDP_DIR" in /*) ;; *) echo 'QNX_SDP_DIR must be absolute' >&2; exit 2;; esac
        case "$QNX_CONFIG_DIR" in /*) ;; *) echo 'QNX_CONFIG_DIR must be absolute' >&2; exit 2;; esac
        if [ ! -f "$QNX_SDP_DIR/qnxsdp-env.sh" ] || \
           [ ! -f "$QNX_SDP_DIR/host/linux/x86_64/usr/bin/qcc" ] || \
           [ ! -d "$QNX_CONFIG_DIR/license" ]; then
            echo 'Missing SDP environment, Linux qcc, or owner-activated QNX configuration' >&2
            exit 2
        fi
        set -- "$@" \
            --mount "type=bind,source=$QNX_SDP_DIR,target=$QNX_SDP_DIR,readonly" \
            --mount "type=bind,source=$QNX_CONFIG_DIR/license,target=/qnx-license,readonly" \
            --env "QNX_SDP_DIR=$QNX_SDP_DIR"
        command='
            set -e
            mkdir -m 700 "$HOME/.qnx"
            cp -RL /qnx-license "$HOME/.qnx/license"
            chmod -R u+rwX,go-rwx "$HOME/.qnx/license"
            source "$QNX_SDP_DIR/qnxsdp-env.sh"
            if [ "$QNX_HOST" != "$QNX_SDP_DIR/host/linux/x86_64" ]; then
                echo "Expected Linux x86_64 host tools" >&2
                exit 2
            fi
            if [ "$1" = qnx-build ]; then
                uname -sr
                cat /etc/os-release
                if command -v qconfig >/dev/null; then qconfig; fi
                timeout 30s qcc -Vgcc_ntox86_64 --version
                make qnx
                make qnx-test-build
                file build/qnx/qnx-wakecheck build/qnx/wakecheck-load build/qnx/qnx-smoke
            else
                sh scripts/qnx-image.sh
            fi'
        ;;
esac
exec "$@" "$image" bash --noprofile --norc -c "$command" bash "$mode"
