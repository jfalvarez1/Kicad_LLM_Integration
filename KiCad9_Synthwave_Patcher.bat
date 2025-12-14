@echo off
title KiCad 9 Synthwave Theme Patcher
echo ============================================
echo   KiCad 9 Synthwave Theme Patcher
echo   Retrowave UI for Electronics Design
echo ============================================
echo.

:: Check for Python
where python >nul 2>&1
if %errorlevel% neq 0 (
    echo ERROR: Python not found in PATH!
    echo Please install Python 3.8+ from https://www.python.org/
    pause
    exit /b 1
)

:: Run the patcher
python "%~dp0kicad9_synthwave_patcher.py" %*

if %errorlevel% neq 0 (
    echo.
    echo An error occurred. Press any key to exit...
    pause >nul
)
