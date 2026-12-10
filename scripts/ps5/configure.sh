#!/usr/bin/env bash
# Phase 1 spike: configures this tree for the PS5 (runtime only, see cmake/ps5/PS5Options.cmake).
# Prepare the toolchain once with scripts/ps5/setup-toolchain.sh and scripts/ps5/build-gl-sdk.sh,
# and generate the game code first (games/bt3/setup.py, phase 0).
#
# Usage: scripts/ps5/configure.sh [extra cmake args...]
# Then:  cmake --build build-ps5 --target ps2_runtime -- -k 0 2>&1 | tee build-ps5/spike.log
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
# shellcheck disable=SC1091
source "$ROOT/.toolchain/ps5/env.sh"

cmake -S "$ROOT" -B "$ROOT/build-ps5" -GNinja \
    -DCMAKE_TOOLCHAIN_FILE="$ROOT/cmake/toolchains/PS5.cmake" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_CXX_SCAN_FOR_MODULES=OFF \
    -DPS2X_PS5_MPEG2_PREFIX="$ROOT/.toolchain/ps5/ffmpeg-mpeg2-sdk" \
    "$@"
