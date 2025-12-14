@echo off
title KiCad Build - Step 5: Test Unmodified Build
echo ============================================================
echo   KiCad Custom Build
echo   Step 5: Test Unmodified Build
echo ============================================================
echo.

set PROJECT_DIR=C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt
set CUSTOM_EESCHEMA=%PROJECT_DIR%\kicad-custom\bin\eeschema.exe
set STOCK_EESCHEMA=C:\Program Files\KiCad\9.0\bin\eeschema.exe

:: Check if custom build exists
if not exist "%CUSTOM_EESCHEMA%" (
    echo [ERROR] Custom eeschema.exe not found at:
    echo %CUSTOM_EESCHEMA%
    echo.
    echo Please run 04_build_kicad.bat first
    pause
    exit /b 1
)

echo Found custom eeschema at:
echo %CUSTOM_EESCHEMA%
echo.

:: Check if stock KiCad exists
if exist "%STOCK_EESCHEMA%" (
    echo Found stock KiCad at:
    echo %STOCK_EESCHEMA%
    echo.
    echo ============================================================
    echo   COMPARISON TEST
    echo ============================================================
    echo.
    echo We will now launch BOTH the stock and custom schematic editors.
    echo.
    echo Compare:
    echo   1. Window appearance and layout
    echo   2. Menus and toolbars
    echo   3. Opening a schematic file
    echo   4. Window title format
    echo.
    echo The window titles should be IDENTICAL at this point:
    echo   "filename --- Schematic Editor"
    echo.
    pause

    echo.
    echo Launching STOCK KiCad Schematic Editor...
    start "" "%STOCK_EESCHEMA%"

    timeout /t 3 >nul

    echo Launching CUSTOM KiCad Schematic Editor...
    start "" "%CUSTOM_EESCHEMA%"

    echo.
    echo ============================================================
    echo Both editors are now running. Compare them side by side.
    echo.
    echo If they match 100%%, the build is successful!
    echo.
    echo Close both editors when done testing.
    echo Then run 06_modify_title.bat to make the first modification.
    echo ============================================================
) else (
    echo Stock KiCad not found at expected location.
    echo.
    echo Launching custom eeschema only...
    start "" "%CUSTOM_EESCHEMA%"

    echo.
    echo Manually compare with your installed KiCad 9.0.
)

pause
