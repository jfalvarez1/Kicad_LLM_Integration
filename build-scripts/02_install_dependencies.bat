@echo off
title KiCad Build Environment Setup - Step 2: Install Dependencies
echo ============================================================
echo   KiCad Custom Build Environment Setup
echo   Step 2: Install Build Dependencies
echo ============================================================
echo.

:: Check if MSYS2 is installed
if not exist "C:\msys64\usr\bin\bash.exe" (
    echo [ERROR] MSYS2 is not installed at C:\msys64
    echo Please run 01_install_msys2.bat first
    pause
    exit /b 1
)

echo [OK] MSYS2 found at C:\msys64
echo.
echo This script will install all KiCad build dependencies.
echo This may take 15-30 minutes and download several GB.
echo.
pause

:: Create a shell script to run inside MSYS2
echo Creating dependency installation script...

(
echo #!/bin/bash
echo echo "============================================"
echo echo "Installing KiCad build dependencies..."
echo echo "============================================"
echo echo ""
echo.
echo # Update package database
echo pacman -Sy --noconfirm
echo.
echo # Install all required packages
echo pacman -S --needed --noconfirm \
echo     base-devel \
echo     git \
echo     mingw-w64-ucrt-x86_64-toolchain \
echo     mingw-w64-ucrt-x86_64-cmake \
echo     mingw-w64-ucrt-x86_64-boost \
echo     mingw-w64-ucrt-x86_64-cairo \
echo     mingw-w64-ucrt-x86_64-curl \
echo     mingw-w64-ucrt-x86_64-glew \
echo     mingw-w64-ucrt-x86_64-glm \
echo     mingw-w64-ucrt-x86_64-ngspice \
echo     mingw-w64-ucrt-x86_64-opencascade \
echo     mingw-w64-ucrt-x86_64-python \
echo     mingw-w64-ucrt-x86_64-wxPython \
echo     mingw-w64-ucrt-x86_64-wxwidgets3.2-msw \
echo     mingw-w64-ucrt-x86_64-zlib \
echo     mingw-w64-ucrt-x86_64-libgit2 \
echo     mingw-w64-ucrt-x86_64-protobuf \
echo     mingw-w64-ucrt-x86_64-nng \
echo     mingw-w64-ucrt-x86_64-swig
echo.
echo echo ""
echo echo "============================================"
echo echo "Dependencies installed successfully!"
echo echo "============================================"
echo echo ""
echo echo "You can close this window now."
echo read -p "Press Enter to continue..."
) > "%TEMP%\install_deps.sh"

:: Convert to Unix line endings
powershell -Command "(Get-Content '%TEMP%\install_deps.sh') -join \"`n\" | Set-Content -NoNewline '%TEMP%\install_deps_unix.sh'"

echo.
echo Running dependency installation in MSYS2...
echo This will open a new terminal window.
echo.

:: Run the script in MSYS2 UCRT64 environment
start /wait "" "C:\msys64\ucrt64.exe" /c/Users/juanf/AppData/Local/Temp/install_deps.sh

echo.
echo ============================================================
echo   Dependency Installation Complete
echo ============================================================
echo.
echo If the installation completed without errors,
echo run the next script: 03_clone_kicad.bat
echo.
pause
