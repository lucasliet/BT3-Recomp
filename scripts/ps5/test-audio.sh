#!/usr/bin/env bash
set -euo pipefail
root="$(builtin cd "$(dirname "$0")/../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
"${CXX:-c++}" -std=c++20 -I"$root/ps2xRuntime/include" -I"$root/ps2xRuntime/src/lib" \
    -ffunction-sections -Wl,--gc-sections "$root/ps2xRuntime/src/lib/ps2_audio.cpp" \
    "$root/scripts/ps5/tests/audio_stream_test.cpp" -o "$work/audio-test"
env -i "$work/audio-test" 2>"$work/default.log" || { cat "$work/default.log"; exit 1; }
grep -q 'Cannot open stereo stream at 24000 Hz' "$work/default.log"
if grep -E '^\[(sndplay|bgmtime|bgmdiag|sepair)\]' "$work/default.log"; then
    exit 1
fi
env -i PS2X_SNDDIAG=1 "$work/audio-test" 2>"$work/trace.log" || { cat "$work/trace.log"; exit 1; }
grep -q 'pair STARTED with 8192 frames (rate=24000)' "$work/trace.log"
