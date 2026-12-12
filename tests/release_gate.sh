#!/bin/sh
set -eu
gate=$1
fixture=$2
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
for mode in equal over clock-error; do
    status=0
    WAKECHECK_FIXTURE=$mode sh "$gate" "$fixture" "$tmp/$mode" 10 1000 3 >"$tmp/$mode.log" 2>&1 || status=$?
    case "$mode" in
        equal) expected=0 ;;
        over) expected=1 ;;
        clock-error) expected=2 ;;
    esac
    [ "$status" -eq "$expected" ]
    [ "$(cat "$tmp/$mode/probe.exit")" -eq "$expected" ]
    if [ "$status" -eq 0 ]; then
        test -s "$tmp/$mode/deployment-simulated.txt"
    else
        test ! -e "$tmp/$mode/deployment-simulated.txt"
    fi
    if [ "$status" -le 1 ]; then
        test -s "$tmp/$mode/wakes.csv"
        test -s "$tmp/$mode/summary.json"
    fi
done
echo 'PASS release gate outcomes 0, 1 and 2, artifact retention and simulation marker'
