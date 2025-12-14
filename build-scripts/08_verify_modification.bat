@echo off
title KiCad Build - Step 8: Verify Modification
echo ============================================================
echo   KiCad Custom Build
echo   Step 8: Verify Window Title Modification
echo ============================================================
echo.

set PROJECT_DIR=C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt
set CUSTOM_EESCHEMA=%PROJECT_DIR%\kicad-custom\bin\eeschema.exe

:: Check if custom build exists
if not exist "%CUSTOM_EESCHEMA%" (
    echo [ERROR] Custom eeschema.exe not found
    pause
    exit /b 1
)

echo ============================================================
echo   VERIFICATION TEST
echo ============================================================
echo.
echo The modified Schematic Editor will now launch.
echo.
echo VERIFY:
echo   1. Open any schematic file ^(.kicad_sch^)
echo   2. Check the window title
echo   3. It should show:
echo.
echo      "filename --- Schematic Editor LLM"
echo.
echo   4. Everything else should work exactly like stock KiCad
echo.
pause

echo.
echo Launching CUSTOM KiCad Schematic Editor LLM...
start "" "%CUSTOM_EESCHEMA%"

echo.
echo ============================================================
echo   SUCCESS CRITERIA
echo ============================================================
echo.
echo If the title shows "Schematic Editor LLM":
echo   CONGRATULATIONS! You've successfully built a custom KiCad!
echo.
echo If the title still shows "Schematic Editor":
echo   The modification may not have been applied correctly.
echo   Check 06_modify_title.bat output.
echo.
echo ============================================================
echo   NEXT STEPS
echo ============================================================
echo.
echo Now that you've verified you can build and modify KiCad,
echo you can add more features:
echo.
echo   - Add new menu items
echo   - Create plugin architecture
echo   - Add LLM/AI integration
echo.
echo All modifications go in the kicad-source folder,
echo then rebuild with 07_rebuild.bat
echo.
echo ============================================================
pause
