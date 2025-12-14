@echo off
title KiCad 9 AI Tools Installer (CLI)
cd /d "%~dp0"

REM Check for Python
python --version >nul 2>&1
if errorlevel 1 (
    echo ERROR: Python not found. Please install Python 3.8+ and add to PATH.
    pause
    exit /b 1
)

REM Launch CLI installer with all options
python install_kicad_ai.py --cli %*

pause
