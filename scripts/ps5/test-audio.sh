#!/usr/bin/env bash
set -euo pipefail
root="$(builtin cd "$(dirname "$0")/../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
"${CXX:-c++}" -std=c++20 -I"$root/ps2xRuntime/include" -I"$root/ps2xRuntime/src/lib" \
    -ffunction-sections -Wl,--gc-sections "$root/ps2xRuntime/src/lib/ps2_audio.cpp" \
    "$root/scripts/ps5/tests/audio_stream_test.cpp" -o "$work/audio-test"
env -i "$work/audio-test"
