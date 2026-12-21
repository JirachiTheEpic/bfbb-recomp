#!/usr/bin/env sh
# Extract a GameCube ISO or CISO into the project's game directory, then verify it.
# If a verified extraction already exists, reuse it and do not need a disc image.

set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
ISO=${1:-}
DEST=${2:-}
PYTHON=${PYTHON:-python3}
DOLRECOMP=${DOLRECOMP:-"$ROOT/lib/DolRecomp/build/dolrecomp"}

if [ -z "$DEST" ]; then
    echo "error: no destination directory given" >&2
    exit 2
fi

if [ -f "$DEST/sys/main.dol" ]; then
    if "$PYTHON" "$ROOT/scripts/verify_game.py" "$DEST"; then
        echo "Using existing verified extraction at $DEST."
        exit 0
    fi
    echo "error: the existing extraction at $DEST failed verification." >&2
    echo "Remove that directory and run again with ISO=/path/to/bfbb.iso." >&2
    exit 1
fi

if [ -z "$ISO" ]; then
    echo "error: no extracted game at $DEST." >&2
    echo "Pass ISO=/path/to/SpongeBob.iso or /path/to/SpongeBob.ciso (NTSC-U GameCube, GQPE78)." >&2
    exit 1
fi

if [ ! -f "$ISO" ]; then
    echo "error: disc image not found: $ISO" >&2
    exit 1
fi

if [ ! -x "$DOLRECOMP" ]; then
    echo "error: DolRecomp was not built at $DOLRECOMP" >&2
    exit 1
fi

PARENT=$(dirname -- "$DEST")
STAGING="$PARENT/.$(basename -- "$DEST").staging"
trap 'rm -rf "$STAGING"' EXIT HUP INT TERM

rm -rf "$STAGING"
mkdir -p "$PARENT"

echo "==> Extracting GameCube disc image: $ISO"
"$DOLRECOMP" extract --native-only "$ISO" "$STAGING"

echo "==> Checking the extracted release"
"$PYTHON" "$ROOT/scripts/verify_game.py" "$STAGING"

rm -rf "$DEST"
mv "$STAGING" "$DEST"
trap - EXIT HUP INT TERM
echo "==> Verified game files are in $DEST."
