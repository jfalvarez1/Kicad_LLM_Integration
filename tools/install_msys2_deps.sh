#!/usr/bin/env bash
# Install everything needed to build KiCad 10 in the MSYS2 UCRT64 environment.
#
# Run from an MSYS2 shell, or from Windows:
#   C:\msys64\usr\bin\bash.exe -lc "/c/Users/<you>/projects/Kicad_LLM_Integration/tools/install_msys2_deps.sh"
#
# The package list is derived from the find_package() calls in KiCad 10.0.6's top-level
# CMakeLists.txt, plus the extras its install-deps.sh names for Linux. Every name here was
# checked against the UCRT64 sync database - note the capital P in wxPython, and that
# gettext ships split into -runtime and -tools.

set -euo pipefail

P=mingw-w64-ucrt-x86_64

PACKAGES=(
    # toolchain (a group: gcc, binutils, crt, gdb, ...)
    "$P-toolchain"
    "$P-cmake"
    "$P-ninja"
    "$P-pkgconf"

    # core KiCad dependencies
    "$P-boost"
    "$P-cairo"
    "$P-curl"
    "$P-fontconfig"
    "$P-freetype"
    "$P-glew"
    "$P-glm"
    "$P-harfbuzz"
    "$P-libgit2"
    "$P-libsecret"
    "$P-ngspice"
    "$P-nng"
    "$P-nlohmann-json"
    "$P-opencascade"
    "$P-openssl"
    "$P-pixman"
    "$P-protobuf"
    "$P-unixodbc"
    "$P-zlib"
    "$P-zstd"

    # translations
    "$P-gettext-runtime"
    "$P-gettext-tools"

    # scripting
    "$P-python"
    "$P-swig"
    "$P-wxPython"

    # GUI
    "$P-wxwidgets3.2-common"
    "$P-wxwidgets3.2-msw"
)

echo "Installing ${#PACKAGES[@]} package specs into UCRT64 ..."
echo "(opencascade and wxPython are large; expect a few GB of downloads)"
echo

pacman -S --needed --noconfirm "${PACKAGES[@]}"

echo
echo "=== verifying the toolchain landed ==="
for exe in gcc g++ cmake ninja; do
    if [ -x "/ucrt64/bin/$exe.exe" ]; then
        printf "  %-8s %s\n" "$exe" "$(/ucrt64/bin/$exe.exe --version 2>&1 | head -1)"
    else
        printf "  %-8s MISSING\n" "$exe"
    fi
done
