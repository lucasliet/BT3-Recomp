#!/usr/bin/env bash
# Builds the PS5 title from the player's ISO and prepares it for installation.
# Usage: scripts/ps5/build.sh [--jobs N] [--install-deps] [--dry-run] <iso> [ps5-host]
set -euo pipefail

ROOT="$(builtin cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
JOBS="${PS2X_BUILD_JOBS:-$(nproc)}"
INSTALL_DEPS=false
DRY_RUN=false
ISO=""
PS5_HOST=""

usage() {
    printf '%s\n' "Usage: scripts/ps5/build.sh [--jobs N] [--install-deps] [--dry-run] <iso> [ps5-host]" >&2
}

while (( $# > 0 )); do
    case "$1" in
        --jobs)
            [[ $# -ge 2 ]] || { usage; exit 2; }
            JOBS="$2"
            shift 2
            ;;
        --jobs=*)
            JOBS="${1#*=}"
            shift
            ;;
        --install-deps)
            INSTALL_DEPS=true
            shift
            ;;
        --dry-run)
            DRY_RUN=true
            shift
            ;;
        --help|-h)
            usage
            exit 0
            ;;
        -*)
            usage
            exit 2
            ;;
        *)
            if [[ -z "$ISO" ]]; then
                ISO="$1"
            elif [[ -z "$PS5_HOST" ]]; then
                PS5_HOST="$1"
            else
                usage
                exit 2
            fi
            shift
            ;;
    esac
done

if [[ -z "$ISO" || ! "$JOBS" =~ ^[1-9][0-9]*$ || ! -r "$ISO" ]]; then
    [[ -n "$ISO" ]] || echo "Specify the path to your BT3 USA ISO." >&2
    [[ "$JOBS" =~ ^[1-9][0-9]*$ ]] || echo "--jobs must be a positive integer (got '$JOBS')." >&2
    [[ -r "$ISO" ]] || echo "ISO is not a readable file: '$ISO'." >&2
    usage
    exit 2
fi
ISO="$(realpath "$ISO")"

if [[ "$(uname -s)" != Linux || "$(uname -m)" != x86_64 ]]; then
    echo "The PS5 build requires Linux x86-64. On Windows use WSL 2; on macOS use an Ubuntu amd64 VM." >&2
    exit 1
fi
if [[ ! -r /proc/cpuinfo ]] || ! grep -q -m1 'sse4_1' /proc/cpuinfo; then
    echo "The build requires a CPU with SSE4.1 support." >&2
    exit 1
fi

if ! command -v uv > /dev/null; then
    echo "Missing uv. Install it using https://docs.astral.sh/uv/getting-started/installation/." >&2
    exit 1
fi

run() {
    if [[ "$DRY_RUN" == true ]]; then
        printf ' '
        printf ' %q' "$@"
        printf '\n'
        return
    fi
    "$@"
}

if [[ "$INSTALL_DEPS" == true ]]; then
    run uv run --no-project python "$ROOT/games/bt3/setup.py" "$ISO" \
        --deps-only --install-deps --jobs "$JOBS" --non-interactive --plain
else
    run uv run --no-project python "$ROOT/games/bt3/setup.py" "$ISO" \
        --check --jobs "$JOBS" --non-interactive --plain
fi

required_commands=(uv cmake ninja make git curl unzip xz bsdtar realpath pkg-config patch)
missing_commands=()
for command_name in "${required_commands[@]}"; do
    command -v "$command_name" > /dev/null || missing_commands+=("$command_name")
done
if (( ${#missing_commands[@]} > 0 )); then
    echo "Missing build commands: ${missing_commands[*]}" >&2
    echo "Install the Linux dependencies from docs/ps5/README.md, or rerun with --install-deps." >&2
    exit 1
fi

run uv run --no-project python "$ROOT/games/bt3/setup.py" "$ISO" \
    --gen-only --jobs "$JOBS" --non-interactive --plain
run "$ROOT/scripts/ps5/setup-toolchain.sh"
run "$ROOT/scripts/ps5/build-gl-sdk.sh"
PS2X_BUILD_JOBS="$JOBS" run bash "$ROOT/scripts/ps5/build-mpeg2-sdk.sh"
run "$ROOT/scripts/ps5/configure.sh"
run cmake --build "$ROOT/build-ps5" --target ps2x_ps5_title -j "$JOBS"
run "$ROOT/scripts/ps5/stage-game-data.sh" "$ISO"
if [[ -n "$PS5_HOST" ]]; then
    run "$ROOT/scripts/ps5/deploy.sh" "$PS5_HOST" "$ROOT/dist/ps5/PPSA91678"
fi
if [[ "$DRY_RUN" == true ]]; then
    echo "Dry run complete. No files were changed and nothing was uploaded."
else
    echo "Build ready: $ROOT/dist/ps5/PPSA91678 (do not redistribute this game folder)."
fi
