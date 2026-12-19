#!/usr/bin/env sh
# Apply the project's pinned patches to the ModernGekko submodule, its nested
# RecompCore tree, and DolRecomp.
# Safe to run more than once, including after patch files change or are removed.

set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
TARGET="$ROOT/lib/ModernGekko"
RECOMPCORE="$TARGET/vendor/dolphin"
DOLRECOMP="$ROOT/lib/DolRecomp"
PATCH_DIR="$ROOT/patches/moderngekko"

if [ ! -f "$TARGET/CMakeLists.txt" ]; then
    echo "error: ModernGekko is not checked out. Run 'make submodules' first." >&2
    exit 1
fi
if [ ! -f "$RECOMPCORE/CMakeLists.txt" ]; then
    echo "error: RecompCore is not checked out. Run 'make submodules' first." >&2
    exit 1
fi
if [ ! -f "$DOLRECOMP/CMakeLists.txt" ]; then
    echo "error: DolRecomp is not checked out. Run 'make submodules' first." >&2
    exit 1
fi

found=0
for patch in "$PATCH_DIR"/*.patch; do
    [ -f "$patch" ] || continue
    found=1
    break
done

if [ "$found" -eq 0 ]; then
    echo "error: no ModernGekko patches found in $PATCH_DIR" >&2
    exit 1
fi

# Always start from the pinned submodule revision. This removes old or removed
# patches so the current patch set always gives the same source tree.
restore_tree() {
    target=$1
    label=$2
    if [ -n "$(git -C "$target" status --porcelain --untracked-files=no)" ]; then
        echo "Restoring $label to the pinned revision before applying patches."
        git -C "$target" checkout -- .
    fi
}

apply_snapshot() {
    target=$1
    patch_dir=$2
    label=$3
    marker="$target/.bfbb-patches-applied"

    if [ -f "$marker" ]; then
        echo "$label patches already applied."
        return
    fi

    for patch in "$patch_dir"/*.patch; do
        [ -f "$patch" ] || continue
        name=$(basename -- "$patch")
        if ! git -C "$target" apply --check "$patch" >/dev/null 2>&1; then
            echo "error: cannot apply $name to $label." >&2
            echo "The release source files may be modified or incomplete." >&2
            exit 1
        fi
        git -C "$target" apply "$patch"
        echo "Applied $label patch: $name"
    done
    : > "$marker"
}

apply_dir() {
    target=$1
    patch_dir=$2
    label=$3
    if [ ! -e "$target/.git" ]; then
        apply_snapshot "$target" "$patch_dir" "$label"
        return
    fi
    restore_tree "$target" "$label"
    for patch in "$patch_dir"/*.patch; do
        [ -f "$patch" ] || continue
        name=$(basename -- "$patch")

        if git -C "$target" apply --check "$patch" >/dev/null 2>&1; then
            git -C "$target" apply "$patch"
            echo "Applied $label patch: $name"
            continue
        fi

        echo "error: cannot apply $name to $label." >&2
        echo "The submodule is not at the pinned revision, or it has conflicting changes." >&2
        exit 1
    done
}

apply_dir "$TARGET" "$PATCH_DIR" "ModernGekko"
apply_dir "$RECOMPCORE" "$ROOT/patches/recompcore" "RecompCore"
apply_dir "$DOLRECOMP" "$ROOT/patches/dolrecomp" "DolRecomp"

echo "Project patches are ready."
