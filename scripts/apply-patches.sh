#!/usr/bin/env sh
# Apply the project's pinned patches to the ModernGekko submodule.
# Safe to run more than once, including after a patch file changes.

set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
TARGET="$ROOT/lib/ModernGekko"
PATCH_DIR="$ROOT/patches/moderngekko"

if [ ! -f "$TARGET/CMakeLists.txt" ]; then
    echo "error: ModernGekko is not checked out. Run 'make submodules' first." >&2
    exit 1
fi

found=0
all_applied=1
for patch in "$PATCH_DIR"/*.patch; do
    [ -f "$patch" ] || continue
    found=1
    if ! git -C "$TARGET" apply --reverse --check "$patch" >/dev/null 2>&1; then
        all_applied=0
        break
    fi
done

if [ "$found" -eq 0 ]; then
    echo "error: no ModernGekko patches found in $PATCH_DIR" >&2
    exit 1
fi

if [ "$all_applied" -eq 1 ]; then
    echo "ModernGekko patches are already applied."
    exit 0
fi

# A patch file may have changed since the last build, or an older patch set may
# still be in the working tree. Start from the pinned submodule revision so the
# current patch set always applies cleanly.
if [ -n "$(git -C "$TARGET" status --porcelain --untracked-files=no)" ]; then
    echo "Restoring lib/ModernGekko to the pinned revision before applying patches."
    git -C "$TARGET" checkout -- .
fi

for patch in "$PATCH_DIR"/*.patch; do
    [ -f "$patch" ] || continue
    name=$(basename -- "$patch")

    if git -C "$TARGET" apply --check "$patch" >/dev/null 2>&1; then
        git -C "$TARGET" apply "$patch"
        echo "Applied ModernGekko patch: $name"
        continue
    fi

    echo "error: cannot apply $name to lib/ModernGekko." >&2
    echo "The submodule is not at the pinned revision, or it has conflicting changes." >&2
    exit 1
done

echo "ModernGekko patches are ready."
