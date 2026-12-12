#!/bin/sh
# Run on the measured target. No privileges, affinity or priority changes.
set -eu
if [ "$#" -ne 5 ] && [ "$#" -ne 8 ]; then
    echo 'Usage: sh scripts/compare.sh BIN_DIR NEW_OUTPUT_DIR TARGET_LABEL NOTES_FILE WORKERS [PERIOD_MS BUDGET_US SAMPLES]' >&2
    exit 2
fi
bin=$1 out=$2 label=$3 notes=$4 workers=$5
period=${6:-10} budget=${7:-1000} samples=${8:-1000}
validate() {
    case "$1" in ''|*[!0-9]*|0[0-9]*) echo 'Use canonical nonnegative decimal integers' >&2; exit 2;; esac
    if ! [ "$1" -ge "$2" ] || ! [ "$1" -le "$3" ]; then
        echo 'Scenario argument outside bounds' >&2
        exit 2
    fi
}
validate "$workers" 1 64
validate "$period" 1 60000
validate "$budget" 0 60000000
validate "$samples" 1 1000000
if [ $((period * samples)) -gt 600000 ]; then
    echo 'Comparison schedule is limited to ten minutes per run' >&2
    exit 2
fi
if [ ! -x "$bin/qnx-wakecheck" ] || [ ! -x "$bin/wakecheck-load" ] || [ ! -f "$notes" ]; then
    echo 'Need both target executables and a notes file' >&2
    exit 2
fi
# mkdir intentionally refuses to overwrite any earlier evidence.
mkdir "$out"
cp "$notes" "$out/notes.txt"
pids=''
cleanup() {
    for pid in $pids; do kill "$pid" 2>/dev/null || :; done
    for pid in $pids; do wait "$pid" 2>/dev/null || :; done
}
trap cleanup EXIT
trap 'exit 2' HUP INT TERM
# Allow for warmup, process startup, and writing evidence on slow emulators.
nominal_seconds=$(((period * samples + 999) / 1000))
seconds=${WAKECHECK_WORKER_SECONDS:-$((nominal_seconds + 15))}
validate "$seconds" "$((nominal_seconds + 2))" 3600
{
    date -u '+captured_utc=%Y-%m-%dT%H:%M:%SZ'
    printf 'target=%s\nworkers=%s\nworker_seconds=%s\nwarmup_seconds=1\n' "$label" "$workers" "$seconds"
    printf 'period_ms=%s\nbudget_us=%s\nscheduled_releases=%s\n' "$period" "$budget" "$samples"
    echo 'affinity=inherited; no affinity, scheduling policy or priority changes by harness'
    echo 'load=one integer-loop process per worker; 4096 operations between monotonic clock checks'
    printf 'command=%s/qnx-wakecheck --period-ms %s --budget-us %s --samples %s --csv RUN.csv' "$bin" "$period" "$budget" "$samples"
    if [ "${WAKECHECK_CAPTURE_JSON:-0}" = 1 ]; then printf ' --json RUN.json'; fi
    printf '\n'
    uname -a
} >"$out/manifest.txt"
measure() {
    name=$1
    status=0
    set -- --period-ms "$period" --budget-us "$budget" --samples "$samples" --csv "$out/$name.csv"
    if [ "${WAKECHECK_CAPTURE_JSON:-0}" = 1 ]; then set -- "$@" --json "$out/$name.json"; fi
    "$bin/qnx-wakecheck" "$@" >"$out/$name.txt" 2>"$out/$name.stderr" || status=$?
    printf '%s\n' "$status" >"$out/$name.exit"
    if [ "$status" -gt 1 ]; then
        echo "Measurement error in $name; inspect $out/$name.stderr" >&2
        exit 2
    fi
}
measure idle
i=0
while [ "$i" -lt "$workers" ]; do
    "$bin/wakecheck-load" "$seconds" >"$out/worker-$i.txt" 2>"$out/worker-$i.stderr" &
    pids="$pids $!"
    i=$((i + 1))
done
sleep 1
check_workers() {
    for pid in $pids; do
        if ! kill -0 "$pid" 2>/dev/null; then
            echo 'Load worker ended before the loaded measurement completed' >&2
            exit 2
        fi
    done
    i=0
    while [ "$i" -lt "$workers" ]; do
        if ! grep '^worker_started ' "$out/worker-$i.txt" >/dev/null; then
            echo 'Load worker did not report ready' >&2
            exit 2
        fi
        i=$((i + 1))
    done
}
check_workers
measure loaded
check_workers
cleanup
pids=''
echo 'complete=1' >>"$out/manifest.txt"
printf 'Captured %s/idle.txt and %s/loaded.txt; inspect .exit files (harness success is not a budget PASS).\n' "$out" "$out"
