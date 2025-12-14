@echo off
title KiCad Build Environment Setup - Step 3: Clone Source Code
echo ============================================================
echo   KiCad Custom Build Environment Setup
echo   Step 3: Clone KiCad Source Code
echo ============================================================
echo.

set PROJECT_DIR=C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt
set SOURCE_DIR=%PROJECT_DIR%\kicad-source

:: Check if source already exists
if exist "%SOURCE_DIR%\.git" (
    echo [OK] KiCad source already cloned at:
    echo      %SOURCE_DIR%
    echo.
    echo To update, run: git pull
    echo.
    echo Run the next script: 04_build_kicad.bat
    pause
    exit /b 0
)

:: Check if MSYS2 is installed
if not exist "C:\msys64\usr\bin\git.exe" (
    echo [ERROR] Git not found in MSYS2
    echo Please run 02_install_dependencies.bat first
    pause
    exit /b 1
)

echo Cloning KiCad 9.0 source from GitLab...
echo This will download approximately 1.5 GB.
echo.
echo Target directory: %SOURCE_DIR%
echo.
pause

:: Create shell script for cloning
(
echo #!/bin/bash
echo echo "Cloning KiCad source code..."
echo cd "/c/Users/juanf/Desktop/Claude/Kicad_Chatgpt"
echo.
echo # Clone the repository
echo git clone https://gitlab.com/kicad/code/kicad.git kicad-source
echo.
echo if [ $? -eq 0 ]; then
echo     cd kicad-source
echo     echo ""
echo     echo "Checking out KiCad 9.0 branch..."
echo     git checkout origin/9.0
echo     echo ""
echo     echo "============================================"
echo     echo "KiCad source cloned successfully!"
echo     echo "============================================"
echo else
echo     echo ""
echo     echo "[ERROR] Failed to clone KiCad source"
echo fi
echo echo ""
echo read -p "Press Enter to continue..."
) > "%TEMP%\clone_kicad.sh"

:: Run in MSYS2
start /wait "" "C:\msys64\ucrt64.exe" /c/Users/juanf/AppData/Local/Temp/clone_kicad.sh

:: Verify
if exist "%SOURCE_DIR%\.git" (
    echo.
    echo [OK] KiCad source cloned successfully!
    echo.
    echo Run the next script: 04_build_kicad.bat
) else (
    echo.
    echo [ERROR] Clone may have failed. Check the MSYS2 output.
)

pause
