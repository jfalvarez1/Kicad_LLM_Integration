#!/usr/bin/env bash
# Configure and build the patched KiCad in the MSYS2 UCRT64 environment.
#
#   C:\msys64\usr\bin\bash.exe -lc "/c/Users/<you>/projects/Kicad_LLM_Integration/tools/build_kicad.sh"
#
#   --target eeschema   build only the schematic editor (much faster while iterating)
#   --jobs N            override parallelism
#   --clean             delete the build directory first
#
# Parallelism defaults to 6 rather than nproc: KiCad's translation units are memory-hungry
# and this machine has 31 GB of RAM, so a full -j16 reliably drives it into swap.

set -euo pipefail

REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SRC="$REPO/kicad-source"
BUILD="$SRC/build/release"
PREFIX="$REPO/kicad-custom"

TARGET=""
JOBS=6
CLEAN=0

while [ $# -gt 0 ]; do
    case "$1" in
        --target) TARGET="$2"; shift 2 ;;
        --jobs)   JOBS="$2";   shift 2 ;;
        --clean)  CLEAN=1;     shift ;;
        *) echo "unknown argument: $1" >&2; exit 2 ;;
    esac
done

export PATH="/ucrt64/bin:/usr/bin:$PATH"

if [ ! -x /ucrt64/bin/g++.exe ]; then
    echo "UCRT64 toolchain not found - run tools/install_msys2_deps.sh first." >&2
    exit 1
fi

if [ ! -d "$SRC" ]; then
    echo "kicad-source/ missing - run: python tools/bootstrap.py" >&2
    exit 1
fi

if [ "$CLEAN" = "1" ]; then
    echo "removing $BUILD"
    rm -rf "$BUILD"
fi

# KiCad's FindOCC does not look in MSYS2's layout, where the headers live in an
# opencascade/ subdirectory rather than directly on the include path.
OCC_INC=/ucrt64/include/opencascade
if [ ! -f "$OCC_INC/Standard_Version.hxx" ]; then
    echo "OpenCascade headers not at $OCC_INC - is mingw-w64-ucrt-x86_64-opencascade installed?" >&2
    exit 1
fi

echo "=== configuring ==="
cmake -S "$SRC" -B "$BUILD" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$PREFIX" \
    -DOCC_INCLUDE_DIR="$OCC_INC" \
    -DKICAD_SCRIPTING_WXPYTHON=ON \
    -DKICAD_BUILD_QA_TESTS=OFF \
    -DKICAD_BUILD_I18N=OFF \
    -DKICAD_USE_PCH=ON \
    -DKICAD_UPDATE_CHECK=OFF \
    -DKICAD_USE_SENTRY=OFF \
    -Wno-dev

echo
echo "=== building (jobs=$JOBS${TARGET:+, target=$TARGET}) ==="
if [ -n "$TARGET" ]; then
    cmake --build "$BUILD" --parallel "$JOBS" --target "$TARGET"
else
    cmake --build "$BUILD" --parallel "$JOBS"
fi

echo
echo "build products in $BUILD"
ls -la "$BUILD"/eeschema/*.exe "$BUILD"/eeschema/*.dll 2>/dev/null || true
