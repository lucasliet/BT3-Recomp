#!/usr/bin/env bash
# Builds and runs the asm fiber backend on this x86-64 host (Linux or macOS): the same
# port_coroutine_swap the PS5 title uses, plus the snapshot/restore that rollback relies on.
# Usage: scripts/ps5/test-fiber-asm.sh   (needs a host C++20 compiler: c++, clang++ or g++)
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
OUT="${TMPDIR:-/tmp}/ps2x-fiber-asm-test"
CXX="${CXX:-$(command -v c++ || command -v clang++ || command -v g++)}"
[[ "$(uname -m)" == "x86_64" ]] || { echo "needs an x86-64 host" >&2; exit 2; }

"$CXX" -std=c++20 -O2 -Wall -DPS2X_FIBER_FORCE_ASM \
    -I"$ROOT/ps2xRuntime/include" \
    "$ROOT/ps2xRuntime/src/lib/ps2_fiber.cpp" \
    "$ROOT/ps2xRuntime/src/platform/ps5/ps5_coroutine_x86_64.S" \
    "$ROOT/scripts/ps5/tests/fiber_asm_test.cpp" \
    -o "$OUT"
"$OUT"
