@echo off
title KiCad Build - Step 4: Configure and Build
echo ============================================================
echo   KiCad Custom Build
echo   Step 4: Configure and Build (Unmodified)
echo ============================================================
echo.

set PROJECT_DIR=C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt
set SOURCE_DIR=%PROJECT_DIR%\kicad-source
set BUILD_DIR=%SOURCE_DIR%\build\release
set INSTALL_DIR=%PROJECT_DIR%\kicad-custom

:: Check if source exists
if not exist "%SOURCE_DIR%\CMakeLists.txt" (
    echo [ERROR] KiCad source not found at %SOURCE_DIR%
    echo Please run 03_clone_kicad.bat first
    pause
    exit /b 1
)

echo Source directory: %SOURCE_DIR%
echo Build directory:  %BUILD_DIR%
echo Install directory: %INSTALL_DIR%
echo.
echo This is the FIRST BUILD - it will take 30-60 minutes.
echo.
echo Make sure you have:
echo - At least 8 GB RAM
echo - Several GB free disk space
echo - No other heavy programs running
echo.
pause

:: Create build script
(
echo #!/bin/bash
echo echo "============================================"
echo echo "Configuring and Building KiCad..."
echo echo "============================================"
echo echo ""
echo.
echo # Navigate to source
echo cd "/c/Users/juanf/Desktop/Claude/Kicad_Chatgpt/kicad-source"
echo.
echo # Create build directory
echo mkdir -p build/release
echo cd build/release
echo.
echo # Configure with CMake
echo echo "Running CMake configuration..."
echo cmake ../.. \
echo     -DCMAKE_BUILD_TYPE=Release \
echo     -G "MSYS Makefiles" \
echo     -DCMAKE_PREFIX_PATH=/ucrt64 \
echo     -DCMAKE_INSTALL_PREFIX="/c/Users/juanf/Desktop/Claude/Kicad_Chatgpt/kicad-custom" \
echo     -DDEFAULT_INSTALL_PATH=/ucrt64 \
echo     -DOCC_INCLUDE_DIR=/ucrt64/include/opencascade
echo.
echo if [ $? -ne 0 ]; then
echo     echo ""
echo     echo "[ERROR] CMake configuration failed!"
echo     read -p "Press Enter to exit..."
echo     exit 1
echo fi
echo.
echo echo ""
echo echo "CMake configuration complete. Starting build..."
echo echo "This will take 30-60 minutes..."
echo echo ""
echo.
echo # Get number of CPU cores
echo CORES=$^(nproc^)
echo echo "Building with $CORES parallel jobs..."
echo.
echo # Build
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
echo echo "Build complete. Installing..."
echo make install
echo.
echo echo ""
echo echo "============================================"
echo echo "BUILD COMPLETE!"
echo echo "============================================"
echo echo ""
echo echo "The custom KiCad is installed at:"
echo echo "/c/Users/juanf/Desktop/Claude/Kicad_Chatgpt/kicad-custom"
echo echo ""
echo echo "To run the schematic editor:"
echo echo "/c/Users/juanf/Desktop/Claude/Kicad_Chatgpt/kicad-custom/bin/eeschema.exe"
echo echo ""
echo read -p "Press Enter to continue..."
) > "%TEMP%\build_kicad.sh"

:: Run in MSYS2
echo.
echo Starting build in MSYS2...
echo.
start /wait "" "C:\msys64\ucrt64.exe" /c/Users/juanf/AppData/Local/Temp/build_kicad.sh

:: Check if build succeeded
if exist "%INSTALL_DIR%\bin\eeschema.exe" (
    echo.
    echo ============================================================
    echo   BUILD SUCCESSFUL!
    echo ============================================================
    echo.
    echo Your custom KiCad Schematic Editor is at:
    echo %INSTALL_DIR%\bin\eeschema.exe
    echo.
    echo Run 05_test_build.bat to verify it matches stock KiCad.
) else (
    echo.
    echo [WARNING] eeschema.exe not found in install directory.
    echo Build may have failed. Check the MSYS2 output above.
)

pause
