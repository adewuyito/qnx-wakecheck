#!/bin/sh
# Executed by the QNX guest's serial shell.
set -eu
bin=/data/home/root/wakecheck
out=$(mktemp -d /data/home/root/wakecheck-results.XXXXXX)
cd "$out"
uname -a > uname.txt
cat > notes.txt <<'NOTES'
QNX 8.0 x86_64 guest in QEMU TCG inside Ubuntu 22.04 Docker Desktop on an Intel Mac.
512 MiB RAM and one virtual CPU. One CPU load worker competes with the probe.
Scheduling and affinity are inherited and unchanged between runs.
Background host load was not isolated. The target is an emulator.
NOTES

capture() {
    name=$1
    shift
    status=0
    "$@" > "$name.txt" 2>&1 || status=$?
    printf '%s\n' "$status" > "$name.exit"
    return "$status"
}

run_checks() {
    capture smoke "$bin/qnx-smoke" &&
        grep -E '^QNX runtime smoke: QNX 8\.0([. ]|$)' smoke.txt >/dev/null &&
        capture timing "$bin/test-timing" &&
        capture sleep "$bin/test-sleep" &&
        capture cli sh "$bin/cli.sh" "$bin" &&
        capture compare sh "$bin/compare.sh" "$bin" comparison 'QNX 8.0 x86_64 QEMU TCG' notes.txt 1 10 1000 1000
}

status=0
run_checks || status=$?
printf '%s\n' "$status" > checks.exit
tar -czf "$out.tar.gz" .
printf '\nWAKECHECK_ARCHIVE_BEGIN\n'
base64 "$out.tar.gz"
printf '\nWAKECHECK_ARCHIVE_END\n'
exit "$status"
