#!/usr/bin/env bash
set -euo pipefail

root="$(builtin cd "$(dirname "$0")/../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
for platform in desktop ps5; do
    flags=()
    if [[ "$platform" == ps5 ]]; then
        flags+=(-D__PS5__)
    fi
    "${CXX:-c++}" -std=c++20 -I"$root/ps2xRuntime/include" "${flags[@]}" \
        "$root/scripts/ps5/tests/diagnostics_test.cpp" -o "$work/$platform"
    "$work/$platform"
done
