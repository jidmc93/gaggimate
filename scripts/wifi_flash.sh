#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
HOST="gaggimate.local"
DO_BUILD=1

for arg in "$@"; do
    case "$arg" in
        --no-build)
            DO_BUILD=0
            ;;
        -h|--help)
            echo "Usage: $0 [host] [--no-build]"
            echo "  host        Display hostname or IP (default: gaggimate.local)"
            echo "  --no-build  Skip compiling [env:display] before uploading"
            exit 0
            ;;
        *)
            HOST="$arg"
            ;;
    esac
done

if [[ "$DO_BUILD" -eq 1 ]]; then
    PIO_BIN="$(command -v pio || echo /opt/homebrew/bin/pio)"
    "$PIO_BIN" run -d "$REPO_ROOT" -e display
fi

BIN="$REPO_ROOT/.pio/build/display/firmware.bin"
if [[ ! -f "$BIN" ]]; then
    echo "Firmware binary not found: $BIN" >&2
    exit 1
fi

MAGIC="$(od -An -tx1 -N1 "$BIN" | tr -d ' \n')"
if [[ "$MAGIC" != "e9" ]]; then
    echo "Invalid ESP32 firmware magic byte (expected e9, got $MAGIC): $BIN" >&2
    exit 1
fi

SIZE="$(wc -c < "$BIN" | tr -d ' ')"
echo "Uploading $BIN ($SIZE bytes) to http://$HOST/api/ota/upload ..."
curl --fail-with-body --progress-bar \
    -X POST \
    -H "Content-Type: application/octet-stream" \
    --data-binary "@${BIN}" \
    "http://${HOST}/api/ota/upload"
echo
