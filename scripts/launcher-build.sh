#!/usr/bin/env sh
# Build the game and package it as Spongebob/Spongebob.exe with Game.iso or
# Game.ciso. Called by the Build button in launcher.exe. Can also be run by hand:
#   sh scripts/launcher-build.sh "/path/to/SpongeBob.iso"
#   sh scripts/launcher-build.sh "/path/to/SpongeBob.ciso"

set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
IMAGE=${1:-}

fail()
{
    printf 'error: %s\n' "$*" >&2
    exit 1
}

[ -n "$IMAGE" ] || fail "no ISO or CISO path given"
[ -f "$IMAGE" ] || fail "disc image not found: $IMAGE"
[ -f "$ROOT/launcher.exe" ] || fail "launcher.exe not found in $ROOT (run 'make launcher' or git pull first)"

image_name=${IMAGE##*/}
case "$(printf '%s' "${image_name##*.}" | tr 'A-Z' 'a-z')" in
    iso)
        IMAGE_KIND=iso
        GAME_IMAGE=Game.iso
        ;;
    ciso)
        IMAGE_KIND=ciso
        GAME_IMAGE=Game.ciso
        ;;
    *)
        fail "disc image must be a .iso or .ciso file: $IMAGE"
        ;;
esac

PYTHON=${PYTHON:-}
if [ -z "$PYTHON" ]; then
    if [ -n "${LOCALAPPDATA:-}" ]; then
        links=$(cygpath -u "$LOCALAPPDATA" 2>/dev/null || printf '%s' "$LOCALAPPDATA")/Microsoft/WinGet/Links
        if [ -d "$links" ]; then
            PATH="$PATH:$links"
            export PATH
        fi
    fi
    if command -v python >/dev/null 2>&1; then
        PYTHON=python
    elif command -v python3 >/dev/null 2>&1; then
        PYTHON=python3
    else
        fail "Python 3 was not found in PATH"
    fi
fi

# Reuse the extracted game only when it came from this disc image.
stamp=$(stat -c '%s:%Y:%n' "$IMAGE" 2>/dev/null || printf '%s' "$IMAGE")
stamp_file="$ROOT/extracted/.iso-stamp"
if [ -f "$ROOT/extracted/GQPE78/sys/main.dol" ] && [ -f "$stamp_file" ] && [ "$(cat "$stamp_file")" = "$stamp" ]; then
    printf '==> Using the extracted game from the selected disc image.\n'
else
    printf '==> Extracting the game from the selected disc image.\n'
    rm -rf "$ROOT/extracted/GQPE78"
fi

printf '==> Building the tools and the game module. This can take several minutes.\n'
if ! make -C "$ROOT" recompile ISO="$IMAGE" PYTHON="$PYTHON"; then
    fail "make recompile failed"
fi

mkdir -p "$ROOT/extracted"
printf '%s\n' "$stamp" > "$stamp_file"

ACTIVE_FILE="$ROOT/build/modules/GQPE78/active-module.txt"
MODULE=
if [ -f "$ACTIVE_FILE" ]; then
    line=$(sed -n '1p' "$ACTIVE_FILE" | tr -d '\r')
    case "$line" in
        [A-Za-z]:*|/*) MODULE="$line" ;;
        *) MODULE="$ROOT/$line" ;;
    esac
fi
if [ ! -f "$MODULE" ]; then
    MODULE=$(ls -t "$ROOT"/build/modules/GQPE78/*/gGQPE78_recomp.dll 2>/dev/null | sed -n '1p' || true)
fi
[ -f "$MODULE" ] || fail "the built game module was not found under build/modules/GQPE78"

RUNNER="$ROOT/lib/ModernGekko/build/moderngekko-run.exe"
[ -f "$RUNNER" ] || fail "moderngekko-run.exe was not found in $ROOT/lib/ModernGekko/build"

DOLRECOMP="$ROOT/lib/DolRecomp/build/dolrecomp.exe"
if [ ! -f "$DOLRECOMP" ]; then
    DOLRECOMP="$ROOT/lib/DolRecomp/build/dolrecomp"
fi
[ -f "$DOLRECOMP" ] || fail "dolrecomp was not found in $ROOT/lib/DolRecomp/build"

SYS_DIR="$ROOT/lib/ModernGekko/build/Sys"
[ -d "$SYS_DIR" ] || fail "the runtime Sys folder was not found in $ROOT/lib/ModernGekko/build"

DIST="$ROOT/Spongebob"
STAGING="$ROOT/.Spongebob.staging"
rm -rf "$STAGING"
mkdir -p "$STAGING"
trap 'rm -rf "$STAGING"' EXIT HUP INT TERM

printf '==> Packaging Spongebob.exe and its runtime files.\n'
cp "$ROOT/launcher.exe" "$STAGING/Spongebob.exe"
cp "$RUNNER" "$STAGING/moderngekko-run.exe"
cp "$MODULE" "$STAGING/gGQPE78_recomp.dll"
cp "$DOLRECOMP" "$STAGING/dolrecomp.exe"

cp -R "$SYS_DIR" "$STAGING/Sys"
mkdir -p "$STAGING/Sys/GameSettings"
cp -f "$ROOT/config/GQPE78.ini" "$STAGING/Sys/GameSettings/GQPE78.ini"

# Copy any runtime DLLs that sit beside the runner.
for dll in "$ROOT"/lib/ModernGekko/build/*.dll; do
    if [ -f "$dll" ]; then
        cp -f "$dll" "$STAGING/"
    fi
done

# Copy the Microsoft C++ runtime DLLs so the package runs on clean PCs.
copy_vc_runtime()
{
    dest=$1
    redist=
    if [ -n "${VCToolsRedistDir:-}" ]; then
        redist=$(cygpath -u "$VCToolsRedistDir" 2>/dev/null || printf '%s' "$VCToolsRedistDir")
    fi
    if [ -z "$redist" ] || [ ! -d "$redist" ]; then
        vswhere=
        for base in \
            "$(printenv 'ProgramFiles(x86)' 2>/dev/null || true)" \
            "$(printenv ProgramFiles 2>/dev/null || true)" \
            "$(printenv ProgramW6432 2>/dev/null || true)"
        do
            [ -n "$base" ] || continue
            candidate="$(cygpath -u "$base" 2>/dev/null || printf '%s' "$base")/Microsoft Visual Studio/Installer/vswhere.exe"
            if [ -f "$candidate" ]; then
                vswhere=$candidate
                break
            fi
        done
        if [ -z "$vswhere" ] && [ -f "/c/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe" ]; then
            vswhere="/c/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe"
        fi
        if [ -n "$vswhere" ]; then
            install=$("$vswhere" -latest -products '*' \
                -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 \
                -property installationPath 2>/dev/null | tr -d '\r' | sed -n '1p')
            if [ -n "$install" ]; then
                install_u=$(cygpath -u "$install" 2>/dev/null || printf '%s' "$install")
                for candidate in "$install_u"/VC/Redist/MSVC/*/x64; do
                    if [ -d "$candidate" ]; then
                        redist=$candidate
                    fi
                done
            fi
        fi
    fi
    if [ -n "$redist" ] && [ -d "$redist/x64" ]; then
        redist="$redist/x64"
    fi
    if [ -z "$redist" ] || [ ! -d "$redist" ]; then
        return 0
    fi
    for crt in "$redist"/Microsoft.VC*.CRT; do
        if [ -d "$crt" ]; then
            for dll in "$crt"/*.dll; do
                if [ -f "$dll" ]; then
                    cp -f "$dll" "$dest/"
                fi
            done
        fi
    done
}
copy_vc_runtime "$STAGING"

printf '==> Copying the selected disc image to %s. This can take a moment.\n' "$GAME_IMAGE"
cp -f "$IMAGE" "$STAGING/$GAME_IMAGE"
printf '[launcher]\nimage=%s\n' "$IMAGE_KIND" > "$STAGING/launcher.ini"

rm -rf "$DIST" || fail "could not replace $DIST (close Spongebob.exe and try again)"
mv "$STAGING" "$DIST"
trap - EXIT HUP INT TERM

printf '==> Build complete.\n'
printf '    %s\n' "$DIST/Spongebob.exe"
printf '    %s\n' "$DIST/$GAME_IMAGE"
