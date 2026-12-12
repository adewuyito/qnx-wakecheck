#!/bin/bash
# Run inside Docker. Use the guest's serial console over container loopback.
set -eu
guest=/workspace/build/qnx-guest
check=/data/home/root/wakecheck/check.sh
capture_timeout=90
if [ "${WAKECHECK_QNX_MATRIX:-0}" = 1 ]; then
    guest=/workspace/build/qnx-guest-matrix
    check="$check matrix"
    # The serial export follows all six pairs and can take several minutes.
    capture_timeout=1200
fi
if [ "${WAKECHECK_QNX_VALIDATION:-0}" = 1 ]; then
    guest=/workspace/build/qnx-guest-v1
    check="$check validation"
    capture_timeout=180
fi
image=$guest/image
out=$(mktemp -d "$guest/run.XXXXXX")
printf 'QNX run directory: %s\n' "$out"

qemu-system-x86_64 --version > "$out/qemu-version.txt"
qemu-img info "$image/output/disk-qemu.vmdk" > "$out/image-info.txt"
(
    set -x
    exec qemu-system-x86_64 -accel tcg -machine pc -cpu max -smp 1 -m 512 \
        -kernel "$image/output/ifs.bin" \
        -drive "file=$image/output/disk-qemu.vmdk,format=vmdk,if=ide" -snapshot \
        -display none -monitor none -nic none \
        -serial "tcp:127.0.0.1:4555,server=on,wait=off,logfile=$out/serial.txt"
) > "$out/qemu.txt" 2>&1 &
qemu_pid=$!
stop_guest() {
    kill "$qemu_pid" 2>/dev/null || :
    wait_status=0
    wait "$qemu_pid" || wait_status=$?
    printf '%s\n' "$wait_status" > "$out/qemu.exit"
}
trap stop_guest EXIT
trap 'exit 2' HUP INT TERM

end=$((SECONDS + 90))
until grep -qs 'Startup complete' "$out/serial.txt"; do
    if (( SECONDS >= end )) || ! kill -0 "$qemu_pid" 2>/dev/null; then
        cat "$out/qemu.txt" >&2
        echo 'QNX startup did not complete' >&2
        exit 2
    fi
    sleep 1
done

exec 3<>/dev/tcp/127.0.0.1/4555
printf '\rsh %s\r' "$check" >&3
in_archive=0
received=0
end=$((SECONDS + capture_timeout))
while (( SECONDS < end )); do
    if ! IFS= read -r -t 2 line <&3; then
        kill -0 "$qemu_pid" 2>/dev/null || break
        continue
    fi
    line=${line//$'\r'/}
    case "$line" in
        WAKECHECK_ARCHIVE_BEGIN) in_archive=1 ;;
        WAKECHECK_ARCHIVE_END)
            received=$in_archive
            break
            ;;
        *) if (( in_archive )); then printf '%s\n' "$line"; fi ;;
    esac
done > "$out/results.b64"
if (( ! received )); then
    echo 'QNX guest did not return a complete evidence archive' >&2
    exit 2
fi

base64 -d "$out/results.b64" > "$out/results.tar.gz"
mkdir "$out/results"
tar -xzf "$out/results.tar.gz" -C "$out/results"
cat "$out/results/uname.txt" "$out/results/smoke.txt"
if [ -f "$out/results/matrix.txt" ]; then cat "$out/results/matrix.txt"; fi
if [ -f "$out/results/compare.txt" ]; then cat "$out/results/compare.txt"; fi
checks_status=$(cat "$out/results/checks.exit")
if [ "$checks_status" -ne 0 ]; then exit "$checks_status"; fi
if [ -d "$out/results/comparison" ]; then
    cat "$out/results/comparison/idle.txt" "$out/results/comparison/loaded.txt"
fi
