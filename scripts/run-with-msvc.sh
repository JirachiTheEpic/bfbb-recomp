#!/usr/bin/env sh
# Run a command inside the Visual Studio x64 (MSVC) developer environment on
# Windows. On Linux and macOS this runs the command directly.
set -eu

if [ "${OS:-}" != "Windows_NT" ] && ! uname -s | grep -qiE '^(MINGW|MSYS|CYGWIN)'; then
    exec "$@"
fi

fail()
{
    printf 'error: %s\n' "$*" >&2
    exit 1
}

to_posix()
{
    cygpath -u "$1" 2>/dev/null || printf '%s\n' "$1"
}

to_windows()
{
    cygpath -w "$1" 2>/dev/null || printf '%s\n' "$1"
}

# Locate vswhere.exe from the Visual Studio Installer.
vswhere=
for base in \
    "$(printenv 'ProgramFiles(x86)' 2>/dev/null || true)" \
    "$(printenv ProgramFiles 2>/dev/null || true)" \
    "$(printenv ProgramW6432 2>/dev/null || true)"
do
    [ -n "$base" ] || continue
    candidate="$(to_posix "$base")/Microsoft Visual Studio/Installer/vswhere.exe"
    if [ -f "$candidate" ]; then
        vswhere=$candidate
        break
    fi
done
if [ -z "$vswhere" ]; then
    if command -v vswhere.exe >/dev/null 2>&1; then
        vswhere=vswhere.exe
    elif [ -f "/c/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe" ]; then
        vswhere="/c/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe"
    else
        fail "Visual Studio Installer (vswhere.exe) was not found. Install Visual Studio Build Tools with the Desktop development with C++ workload."
    fi
fi

install_win=$("$vswhere" -latest -products '*' \
    -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 \
    -property installationPath 2>/dev/null | tr -d '\r' | sed -n '1p')
[ -n "$install_win" ] || fail "Visual Studio Build Tools with the C++ workload were not found."
install_dir=$(to_posix "$install_win")

vsdevcmd="$install_dir/Common7/Tools/VsDevCmd.bat"
if [ ! -f "$vsdevcmd" ]; then
    vsdevcmd="$install_dir/VC/Auxiliary/Build/vcvars64.bat"
fi
[ -f "$vsdevcmd" ] || fail "The Visual Studio developer environment script was not found under $install_win."

# Ask VsDevCmd to set up the x64 environment, then import it into this shell.
tmpdir=$(mktemp -d "${TMPDIR:-/tmp}/bfbb-msvc.XXXXXX")
cleanup()
{
    rm -rf "$tmpdir"
}
trap cleanup EXIT HUP INT TERM

batch="$tmpdir/vcvars.cmd"
envfile="$tmpdir/env.txt"
printf '@echo off\r\ncall "%s" -no_logo -arch=amd64 -host_arch=amd64 >nul\r\nif errorlevel 1 exit /b 1\r\nset\r\n' \
    "$(to_windows "$vsdevcmd")" > "$batch"

cmd_exe=cmd.exe
if ! command -v "$cmd_exe" >/dev/null 2>&1; then
    cmd_exe=/c/Windows/System32/cmd.exe
fi
if ! "$cmd_exe" //c "$(to_windows "$batch")" > "$envfile" 2>/dev/null; then
    fail "Failed to load the Visual Studio MSVC environment."
fi
tr -d '\r' < "$envfile" > "$tmpdir/env-clean.txt"

win_path=
while IFS= read -r line || [ -n "$line" ]; do
    case "$line" in
        *=*) ;;
        *) continue ;;
    esac
    name=${line%%=*}
    value=${line#*=}
    case "$name" in
        [Pp][Aa][Tt][Hh])
            [ -n "$win_path" ] || win_path=$value
            continue
            ;;
        ''|*[!A-Za-z0-9_]*) continue ;;
    esac
    case "$name" in
        [Pp][Ss][Mm][Oo][Dd][Uu][Ll][Ee][Pp][Aa][Tt][Hh]|CC|CXX) continue ;;
    esac
    export "$name=$value"
done < "$tmpdir/env-clean.txt"

[ -n "$win_path" ] || fail "The Visual Studio environment did not provide PATH."

# Add the Visual Studio paths after the Git Bash paths, so Unix tools still win.
old_ifs=$IFS
IFS=';'
set -f
extra_path=
for entry in $win_path; do
    [ -n "$entry" ] || continue
    posix_entry=$(to_posix "$entry") || continue
    extra_path="$extra_path:$posix_entry"
done
set +f
IFS=$old_ifs
PATH="$PATH$extra_path"
export PATH

CC=cl
CXX=cl
export CC CXX

if ! command -v cl >/dev/null 2>&1 && ! command -v cl.exe >/dev/null 2>&1; then
    fail "MSVC cl.exe was not found after loading the Visual Studio environment."
fi

status=0
"$@" || status=$?
exit "$status"
