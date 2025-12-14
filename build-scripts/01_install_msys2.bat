@echo off
title KiCad Build Environment Setup - Step 1: Install MSYS2
echo ============================================================
echo   KiCad Custom Build Environment Setup
echo   Step 1: Download and Install MSYS2
echo ============================================================
echo.

:: Check if MSYS2 is already installed
if exist "C:\msys64\msys2_shell.cmd" (
    echo [OK] MSYS2 is already installed at C:\msys64
    echo.
    echo Run the next script: 02_install_dependencies.bat
    pause
    exit /b 0
)

echo MSYS2 is not installed. Downloading installer...
echo.

:: Create temp directory
if not exist "%TEMP%\kicad-setup" mkdir "%TEMP%\kicad-setup"

:: Download MSYS2 installer using PowerShell
echo Downloading MSYS2 installer (this may take a few minutes)...
powershell -Command "& {[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12; Invoke-WebRequest -Uri 'https://github.com/msys2/msys2-installer/releases/download/2024-01-13/msys2-x86_64-20240113.exe' -OutFile '%TEMP%\kicad-setup\msys2-installer.exe'}"

if not exist "%TEMP%\kicad-setup\msys2-installer.exe" (
    echo [ERROR] Failed to download MSYS2 installer.
    echo Please download manually from: https://www.msys2.org/
    echo Install to C:\msys64
    pause
    exit /b 1
)

echo.
echo [OK] Download complete!
echo.
echo ============================================================
echo   IMPORTANT: MSYS2 Installation Instructions
echo ============================================================
echo.
echo 1. The installer will now open
echo 2. Install to: C:\msys64 (default location)
echo 3. Keep "Run MSYS2 now" UNCHECKED at the end
echo 4. Click Finish
echo 5. Come back here and press any key to continue
echo.
pause

:: Run installer
start /wait "" "%TEMP%\kicad-setup\msys2-installer.exe"

:: Verify installation
if exist "C:\msys64\msys2_shell.cmd" (
    echo.
    echo [OK] MSYS2 installed successfully!
    echo.
    echo Now we need to update MSYS2 packages.
    echo This will open an MSYS2 terminal window.
    echo.
    echo In the MSYS2 window, run: pacman -Syu
    echo When prompted, type 'Y' to proceed.
    echo The window may close - that's normal.
    echo Reopen MSYS2 and run: pacman -Syu again
    echo.
    pause

    :: Open MSYS2 for initial update
    start "" "C:\msys64\ucrt64.exe"

    echo.
    echo After updating MSYS2, run: 02_install_dependencies.bat
) else (
    echo.
    echo [ERROR] MSYS2 installation not found.
    echo Please install MSYS2 manually to C:\msys64
)

pause
