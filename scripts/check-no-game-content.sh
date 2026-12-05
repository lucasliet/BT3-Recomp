#!/usr/bin/env bash
# Fails when the tracked tree holds game content or code generated from the user's disc.
# A release serves GitHub's source archives of its tag, which are exactly the tracked files, so
# anything matched here would be published with it (ps2xRuntime/src/runner was once committed by
# accident as a symlink, see .gitignore).
#
# Usage: scripts/check-no-game-content.sh
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

FORBIDDEN=(
    '\.(iso|chd|cso)$'
    '(^|/)SLUS_216\.78$'
    '(^|/)DBZP\.BIN$'
    '^games/[^/]+/work(/|$)'
    '^ps2xRuntime/src/runner(/|$)'
    '^ps2xRuntime/src/runner_overlay(/|$)'
    '^ps2xRuntime/include/ps2_recompiled_(functions|stubs)\.h$'
    '^ps2xRuntime/include/ps2_overlay_functions\.h$'
    '^ps2xRuntime/src/lib/vu1_jit_gen\.inc$'
    '(^|/)data/(BIN|DATA|IRX)/'
    '(^|/)data/SYSTEM\.CNF$'
    '(^|/)music/'
)

pattern="$(IFS='|'; echo "${FORBIDDEN[*]}")"
matches="$(git -C "$ROOT" ls-files | grep -Ei -- "$pattern" || true)"

if [[ -n "$matches" ]]; then
    echo "error: game content or disc-generated code is tracked; remove it from the index:" >&2
    while IFS= read -r path; do echo "  $path" >&2; done <<<"$matches"
    exit 1
fi

echo "ok: no game content in $(git -C "$ROOT" ls-files | wc -l | tr -d ' ') tracked files"
