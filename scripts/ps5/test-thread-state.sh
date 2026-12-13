#!/usr/bin/env bash
set -euo pipefail

root="$(builtin cd "$(dirname "$0")/../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
"${CXX:-c++}" -std=c++20 -I"$root/ps2xRuntime/include" -I"$root/ps2xRuntime/src/lib" \
    "$root/scripts/ps5/tests/thread_wakeup_test.cpp" -o "$work/thread-wakeup-test"
"$work/thread-wakeup-test"
