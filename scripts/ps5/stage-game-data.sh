#!/usr/bin/env bash
# Puts the game files the PS5 title boots from into a staged title folder, in the disc-image layout
# ps2xRuntime/src/platform/ps5/ps5_boot_env.c looks for:
#   <title dir>/data/SLUS_216.78   the boot ELF, extracted from the ISO
#   <title dir>/data/BIN/DBZP.BIN  the game overlay, which the guest opens as a host file (not via the disc)
#   <title dir>/data/game.iso      the ISO itself (hard link when possible, else a copy)
# scripts/ps5/deploy.sh then uploads them with the rest of the title. Both files are the user's own
# disc content: dist/ is git-ignored and they must never be committed or redistributed.
#
# Usage: scripts/ps5/stage-game-data.sh <bt3-usa.iso> [dist/ps5/PPSA91678]
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BOOT_ELF="SLUS_216.78"
# sha256 of the USA boot ELF; the generated code in the eboot.bin only matches this executable.
BOOT_ELF_SHA256="$(grep -oE '^ELF_SHA256 = "[0-9a-f]{64}"' "$ROOT/games/bt3/setup.py" | grep -oE '[0-9a-f]{64}' || true)"

if [[ $# -lt 1 || ! -f "$1" ]]; then
    echo "usage: $0 <bt3-usa.iso> [title dir]  (got '${1:-}', which is not a file)" >&2
    exit 2
fi
ISO="$(realpath "$1")"
TITLE_DIR="${2:-$ROOT/dist/ps5/PPSA91678}"
if [[ ! -s "$TITLE_DIR/eboot.bin" ]]; then
    echo "no staged title at $TITLE_DIR (expected eboot.bin); build the ps2x_ps5_title target first" >&2
    exit 2
fi

DATA_DIR="$TITLE_DIR/data"
mkdir -p "$DATA_DIR"
echo "==> extracting $BOOT_ELF and BIN/DBZP.BIN"
bsdtar -xf "$ISO" -C "$DATA_DIR" "$BOOT_ELF" BIN/DBZP.BIN
chmod -R u+w "$DATA_DIR/$BOOT_ELF" "$DATA_DIR/BIN"
if [[ -n "$BOOT_ELF_SHA256" ]]; then
    echo "$BOOT_ELF_SHA256  $DATA_DIR/$BOOT_ELF" | sha256sum --check --strict --quiet || {
        echo "$BOOT_ELF does not match the USA executable (SLUS-21678) the code was generated from" >&2
        exit 1
    }
fi

echo "==> placing the disc image"
rm -f "$DATA_DIR/game.iso"
ln "$ISO" "$DATA_DIR/game.iso" 2>/dev/null || cp --reflink=auto "$ISO" "$DATA_DIR/game.iso"
du -sh "$DATA_DIR"
echo "==> done: scripts/ps5/deploy.sh <ps5-ip> $TITLE_DIR"
