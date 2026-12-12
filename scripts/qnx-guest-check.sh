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
        capture cli sh "$bin/cli.sh" "$bin"
}

run_matrix() {
    export WAKECHECK_WORKER_SECONDS=45
    overall=0
    for period in 10 25; do
        for repeat in 1 2 3; do
            pair="p${period}-0$repeat"
            mkdir "$pair"
            cp notes.txt "$pair/"
            if (cd "$pair" &&
                printf '%s\n' "WAKECHECK_WORKER_SECONDS=45 sh $bin/compare.sh $bin comparison 'QNX 8.0 x86_64 QEMU TCG' notes.txt 1 $period 1000 1000" > command.txt &&
                capture compare sh "$bin/compare.sh" "$bin" comparison 'QNX 8.0 x86_64 QEMU TCG' notes.txt 1 "$period" 1000 1000); then
                echo "$pair: complete (harness exit 0)"
            else
                echo "$pair: incomplete (see $pair/compare.txt)"
                overall=2
            fi
        done
    done
    return "$overall"
}

status=0
run_checks || status=$?
if [ "$status" -eq 0 ]; then
    if [ "${1:-}" = matrix ]; then
        run_matrix > matrix.txt || status=$?
    elif [ "${1:-}" = validation ]; then
        capture release_gate sh "$bin/release_gate.sh" "$bin/qualify.sh" "$bin/fixture-wakecheck" || status=$?
        if [ "$status" -eq 0 ]; then
            export WAKECHECK_CAPTURE_JSON=1
            capture compare sh "$bin/compare.sh" "$bin" comparison 'QNX 8.0 x86_64 QEMU TCG' notes.txt 1 10 1000 200 || status=$?
        fi
    else
        capture compare sh "$bin/compare.sh" "$bin" comparison 'QNX 8.0 x86_64 QEMU TCG' notes.txt 1 10 1000 1000 || status=$?
    fi
fi
printf '%s\n' "$status" > checks.exit
tar -czf "$out.tar.gz" .
printf '\nWAKECHECK_ARCHIVE_BEGIN\n'
base64 "$out.tar.gz"
printf '\nWAKECHECK_ARCHIVE_END\n'
exit "$status"
