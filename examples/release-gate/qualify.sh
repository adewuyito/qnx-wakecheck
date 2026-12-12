#!/bin/sh
# A local release qualification example. The deployment step is a file marker.
set -eu
if [ "$#" -ne 5 ]; then
    echo 'Usage: sh qualify.sh PROBE NEW_ARTIFACT_DIR PERIOD_MS BUDGET_US RELEASES' >&2
    exit 2
fi
probe=$1 out=$2 period=$3 budget=$4 releases=$5
if ! mkdir "$out"; then
    echo 'Release qualification needs a new writable artifact directory.' >&2
    exit 2
fi

echo 'Wakecheck Release Qualification'
printf 'Period %s ms | Budget %s us | Scheduled releases %s\n' "$period" "$budget" "$releases"
status=0
"$probe" --period-ms "$period" --budget-us "$budget" --samples "$releases" \
    --csv "$out/wakes.csv" --json "$out/summary.json" \
    >"$out/wakecheck.txt" 2>"$out/wakecheck.stderr" || status=$?
printf '%s\n' "$status" >"$out/probe.exit" || exit 2
cat "$out/wakecheck.txt"
if [ "$status" -le 1 ] && { [ ! -s "$out/wakes.csv" ] || [ ! -s "$out/summary.json" ]; }; then
    echo 'Release qualification did not receive both artifacts.' >&2
    status=2
fi
case "$status" in
    0)
        printf 'Wakecheck accepted the timing budget. Local simulation only.\n' >"$out/deployment-simulated.txt" || exit 2
        echo 'Timing check PASS. Simulated deployment permitted.'
        ;;
    1)
        echo 'Timing check FAIL. RELEASE BLOCKED.'
        ;;
    *)
        echo 'Measurement error. RELEASE BLOCKED.' >&2
        cat "$out/wakecheck.stderr" >&2
        status=2
        ;;
esac
printf 'Artifacts: %s\n' "$out"
exit "$status"
