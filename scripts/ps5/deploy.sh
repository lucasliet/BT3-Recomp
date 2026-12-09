#!/usr/bin/env bash
# Uploads a staged title folder to a jailbroken PS5 over its FTP payload and asks ShadowMountPlus
# to rescan, so the title appears (or is replaced) on the home screen. Close the title first.
#
# Usage: scripts/ps5/deploy.sh [--eboot-only] <ps5-host> <dist/ps5/TITLE_ID dir> [ftp-port=2121] [smp-api-port=10101]
# The files go to /data/homebrew/<TITLE_ID>/; eboot.bin is uploaded last, as the boilerplate does,
# so a half-uploaded folder never carries a new executable with old data.
set -euo pipefail

EBOOT_ONLY=false
if [[ "${1:-}" == "--eboot-only" ]]; then
    EBOOT_ONLY=true
    shift
fi
if (( $# < 2 || $# > 4 )); then
    echo "Usage: $0 [--eboot-only] <ps5-host> <title-dir> [ftp-port] [smp-api-port]" >&2
    exit 2
fi

HOST="$1"
DIST="$(realpath "$2")"
FTP_PORT="${3:-2121}"
API_PORT="${4:-10101}"
TITLE_ID="$(basename "$DIST")"
REMOTE="/data/homebrew/$TITLE_ID"
FTP="ftp://$HOST:$FTP_PORT"
if [[ ! -s "$DIST/eboot.bin" ]]; then
    echo "Missing or empty executable: $DIST/eboot.bin" >&2
    exit 1
fi

upload() {
    local relative="$1"
    curl -sS --ftp-create-dirs -T "$DIST/$relative" "$FTP$REMOTE/$relative"
}

echo "==> uploading $TITLE_ID to $HOST:$REMOTE"
if [[ "$EBOOT_ONLY" == false ]]; then
    while IFS= read -r -d '' file; do
        relative="${file#"$DIST"/}"
        [[ "$relative" == "eboot.bin" ]] && continue
        upload "$relative"
    done < <(find "$DIST" -type f -print0 | sort -z)
fi

TEMP_EBOOT="$REMOTE/eboot.bin.upload.$$"
curl -sS --ftp-create-dirs -T "$DIST/eboot.bin" "$FTP$TEMP_EBOOT" \
    --quote "-RNFR $TEMP_EBOOT" --quote "-RNTO $REMOTE/eboot.bin"

echo "==> asking ShadowMountPlus to rescan"
if ! scan=$(curl -fsS -X POST "http://$HOST:$API_PORT/api/v1/scan" -H 'Content-Type: application/json' -d '{}'); then
    echo "Executable uploaded, but rescan failed. Check the ShadowMountPlus API on port $API_PORT." >&2
    exit 1
fi
if ! grep -Eq '"(scan_)?queued"[[:space:]]*:[[:space:]]*true' <<< "$scan"; then
    echo "Executable uploaded, but ShadowMountPlus did not queue the rescan: $scan" >&2
    exit 1
fi
echo "==> done; open $TITLE_ID from the Games row"
