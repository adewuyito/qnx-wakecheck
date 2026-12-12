#!/bin/sh
set -eu
bin=${1:-build/host}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
run() {
    expected=$1
    shift
    status=0
    "$@" >"$tmp/out" 2>"$tmp/err" || status=$?
    if [ "$status" -ne "$expected" ]; then
        cat "$tmp/out" "$tmp/err"
        printf 'Expected exit %s, got %s\n' "$expected" "$status" >&2
        exit 1
    fi
}
contains() { grep -F "$1" "$tmp/out" >/dev/null; }
run 0 "$bin/qnx-wakecheck" --help
run 0 "$bin/qnx-wakecheck" --version
contains 'qnx-wakecheck 1.0.0'
run 2 "$bin/qnx-wakecheck" --period-ms 0
run 2 "$bin/qnx-wakecheck" --samples 0
run 2 "$bin/qnx-wakecheck" --budget-us -1
run 2 "$bin/qnx-wakecheck" --period-ms 1.5
run 2 "$bin/qnx-wakecheck" --samples 18446744073709551616
run 2 "$bin/qnx-wakecheck" --samples 1000001
run 2 "$bin/qnx-wakecheck" --period-ms 60000 --samples 61
run 2 "$bin/qnx-wakecheck" --samples
run 2 "$bin/qnx-wakecheck" --samples 1 --samples 2
run 2 "$bin/qnx-wakecheck" --unknown
run 0 env WAKECHECK_FIXTURE=equal "$bin/fixture-wakecheck" --samples 3 --csv "$tmp/raw.csv"
contains 'sample_count=3 skipped_releases=0'
contains 'over_budget=0 result=PASS'
test "$(wc -l < "$tmp/raw.csv" | tr -d ' ')" -eq 4
run 1 env WAKECHECK_FIXTURE=over "$bin/fixture-wakecheck" --samples 3
contains 'over_budget=3 result=FAIL'
for mode in skip exact-skip; do
    run 1 env WAKECHECK_FIXTURE="$mode" "$bin/fixture-wakecheck" --samples 5 --budget-us 60000000 --csv "$tmp/raw.csv"
    contains 'sample_count=3 skipped_releases=2'
    contains 'over_budget=0 result=FAIL'
    grep '^4,1040000000,1040000000,0,0$' "$tmp/raw.csv" >/dev/null
done
run 1 env WAKECHECK_FIXTURE=before "$bin/fixture-wakecheck" --samples 5
contains 'sample_count=2 skipped_releases=3 skipped_before_sleep=3'
run 1 env WAKECHECK_FIXTURE=all-skipped "$bin/fixture-wakecheck" --samples 5
contains 'sample_count=0 skipped_releases=5'
contains 'p99_lateness_ns=unavailable'
run 1 env WAKECHECK_FIXTURE=skip "$bin/fixture-wakecheck" --samples 2
contains 'sample_count=1 skipped_releases=1'
run 0 env WAKECHECK_FIXTURE=percentile "$bin/fixture-wakecheck" --samples 100
contains 'p99_lateness_ns=99000 max_lateness_ns=100000'
for mode in early clock-error sleep-error overflow; do
    run 2 env WAKECHECK_FIXTURE="$mode" "$bin/fixture-wakecheck" --samples 1
done
run 2 "$bin/fixture-wakecheck" --samples 1 --csv "$tmp/missing/raw.csv"
run 2 "$bin/fixture-wakecheck" --samples 1 --json "$tmp/missing/summary.json"
run 2 "$bin/fixture-wakecheck" --samples 1 --json
run 2 "$bin/fixture-wakecheck" --samples 1 --csv "$tmp/raw.csv" --json "$tmp/raw.csv"
ln "$tmp/raw.csv" "$tmp/alias.json"
cp "$tmp/raw.csv" "$tmp/before.csv"
run 2 "$bin/fixture-wakecheck" --samples 1 --csv "$tmp/raw.csv" --json "$tmp/alias.json"
cmp "$tmp/before.csv" "$tmp/raw.csv"
run 2 "$bin/fixture-wakecheck" --samples 1 --csv "$tmp/out"
run 2 "$bin/fixture-wakecheck" --samples 1 --policy rr
grep 'scheduling overrides are unsupported' "$tmp/err" >/dev/null
run 2 "$bin/fixture-wakecheck" --samples 1 --priority 15
run 0 "$bin/fixture-wakecheck" --period-ms 1 --samples 1 --budget-us 0
contains 'over_budget=0 result=PASS'
run 0 "$bin/fixture-wakecheck" --period-ms 60000 --samples 60 --budget-us 0
contains 'sample_count=60 skipped_releases=0'
run 1 env WAKECHECK_FIXTURE=joined-skips "$bin/fixture-wakecheck" --samples 6 \
    --budget-us 60000000 --csv "$tmp/joined.csv" --json "$tmp/joined.json"
contains 'sample_count=3 skipped_releases=3 skipped_before_sleep=2'
contains 'longest_skip_sequence=3 skip_percentage=50.0000 over_budget_percentage=0.0000'
grep -F '"reasons": ["RELEASES_SKIPPED"]' "$tmp/joined.json" >/dev/null
grep '^5,1050000000,1050000000,0,0$' "$tmp/joined.csv" >/dev/null
run 2 "$bin/wakecheck-load" 0
run 2 "$bin/wakecheck-load" 3601
run 2 "$bin/wakecheck-load" -1
printf 'PASS CLI validation, CSV, percentile sorting, exit codes, simulated missed releases and errors\n'
