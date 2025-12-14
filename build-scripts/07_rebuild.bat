@echo off
title KiCad Build - Step 7: Rebuild with Modifications
echo ============================================================
echo   KiCad Custom Build
echo   Step 7: Rebuild with Modifications (Incremental)
echo ============================================================
echo.

set PROJECT_DIR=C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt
set BUILD_DIR=%PROJECT_DIR%\kicad-source\build\release
set INSTALL_DIR=%PROJECT_DIR%\kicad-custom

:: Check if build directory exists
if not exist "%BUILD_DIR%\Makefile" (
    echo [ERROR] Build directory not configured.
    echo Please run 04_build_kicad.bat first
    pause
    exit /b 1
)

echo Build directory: %BUILD_DIR%
echo.
echo This is an INCREMENTAL rebuild.
echo Only modified files will be recompiled.
echo This should take only 2-5 minutes.
echo.
pause

:: Create rebuild script
(
echo #!/bin/bash
echo echo "============================================"
echo echo "Rebuilding KiCad ^(incremental^)..."
echo echo "============================================"
echo echo ""
echo.
echo cd "/c/Users/juanf/Desktop/Claude/Kicad_Chatgpt/kicad-source/build/release"
echo.
echo # Get number of CPU cores
echo CORES=$^(nproc^)
echo echo "Building with $CORES parallel jobs..."
echo.
echo # Rebuild
echo make -j$CORES
echo.
echo if [ $? -ne 0 ]; then
echo     echo ""
echo     echo "[ERROR] Build failed!"
echo     read -p "Press Enter to exit..."
echo     exit 1
echo fi
echo.
echo echo ""
echo echo "Reinstalling..."
echo make install
echo.
echo echo ""
echo echo "============================================"
echo echo "REBUILD COMPLETE!"
echo echo "============================================"
echo echo ""
echo read -p "Press Enter to continue..."
) > "%TEMP%\rebuild_kicad.sh"

:: Run in MSYS2
echo Starting incremental rebuild in MSYS2...
echo.
start /wait "" "C:\msys64\ucrt64.exe" /c/Users/juanf/AppData/Local/Temp/rebuild_kicad.sh

:: Verify
if exist "%INSTALL_DIR%\bin\eeschema.exe" (
    echo.
    echo ============================================================
    echo   REBUILD COMPLETE!
    echo ============================================================
    echo.
    echo Run 08_verify_modification.bat to test the modified version.
) else (
    echo.
    echo [ERROR] Rebuild may have failed.
)

pause
