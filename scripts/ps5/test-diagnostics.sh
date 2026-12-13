#!/usr/bin/env bash
set -euo pipefail

root="$(builtin cd "$(dirname "$0")/../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
for configuration in desktop desktop-off ps5 ps5-on; do
    flags=()
    case "$configuration" in
        desktop)
            flags+=(-DRUNTIME_LOG_EXPECTED=1)
            ;;
        desktop-off)
            flags+=(-DPS2_RUNTIME_LOGS=0 -DRUNTIME_LOG_EXPECTED=0)
            ;;
        ps5)
            flags+=(-D__PS5__ -DRUNTIME_LOG_EXPECTED=0)
            ;;
        ps5-on)
            flags+=(-D__PS5__ -DPS2_RUNTIME_LOGS=1 -DRUNTIME_LOG_EXPECTED=1)
            ;;
    esac
    for test_source in diagnostics_test runtime_log_test; do
        "${CXX:-c++}" -std=c++20 -I"$root/ps2xRuntime/include" "${flags[@]}" \
            "$root/scripts/ps5/tests/$test_source.cpp" -o "$work/$configuration-$test_source"
        "$work/$configuration-$test_source"
    done
done
