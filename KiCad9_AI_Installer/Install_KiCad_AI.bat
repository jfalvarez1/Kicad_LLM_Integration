@echo off
title KiCad 9 AI Tools Installer
cd /d "%~dp0"

echo.
echo ================================================================================
echo                        KiCad 9 AI Tools Installer
echo ================================================================================
echo.

REM Check for Python
python --version >nul 2>&1
if errorlevel 1 (
    echo ERROR: Python not found. Please install Python 3.8+ and add to PATH.
    echo Download from: https://www.python.org/downloads/
    pause
    exit /b 1
)

REM Launch GUI installer
python install_kicad_ai.py

pause
