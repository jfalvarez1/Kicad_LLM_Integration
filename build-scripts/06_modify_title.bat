@echo off
title KiCad Build - Step 6: Modify Window Title
echo ============================================================
echo   KiCad Custom Build
echo   Step 6: Modify Window Title
echo ============================================================
echo.

set PROJECT_DIR=C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt
set SOURCE_FILE=%PROJECT_DIR%\kicad-source\eeschema\sch_edit_frame.cpp

:: Check if source file exists
if not exist "%SOURCE_FILE%" (
    echo [ERROR] Source file not found:
    echo %SOURCE_FILE%
    echo.
    echo Please run 03_clone_kicad.bat first
    pause
    exit /b 1
)

echo Source file: %SOURCE_FILE%
echo.
echo This script will modify the window title from:
echo   "Schematic Editor"
echo to:
echo   "Schematic Editor LLM"
echo.
echo This is a simple text replacement in the source code.
echo.
pause

:: Create backup
echo Creating backup of original file...
copy "%SOURCE_FILE%" "%SOURCE_FILE%.backup" >nul
echo [OK] Backup created: %SOURCE_FILE%.backup
echo.

:: Use PowerShell to do the replacement
echo Applying modification...
powershell -Command "(Get-Content '%SOURCE_FILE%') -replace '\"Schematic Editor\"', '\"Schematic Editor LLM\"' | Set-Content '%SOURCE_FILE%'"

:: Verify the change
findstr /C:"Schematic Editor LLM" "%SOURCE_FILE%" >nul
if %errorlevel%==0 (
    echo.
    echo [OK] Modification applied successfully!
    echo.
    echo The window title will now show "Schematic Editor LLM"
    echo.
    echo Run 07_rebuild.bat to compile with the modification.
) else (
    echo.
    echo [WARNING] Could not verify modification.
    echo The exact string may have changed in the source.
    echo.
    echo You may need to manually edit the file:
    echo %SOURCE_FILE%
    echo.
    echo Look for the updateTitle^(^) function and change
    echo "Schematic Editor" to "Schematic Editor LLM"
)

pause
