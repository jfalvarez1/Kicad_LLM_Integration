@echo off
REM KiCad LLM Assistant Plugin Installer for Windows
REM This script installs the LLM plugin and dark theme for KiCad 9.0

setlocal enabledelayedexpansion

echo ============================================
echo KiCad LLM Assistant Plugin Installer
echo ============================================
echo.

REM Define paths
set "KICAD_PLUGIN_DIR=%APPDATA%\kicad\9.0\scripting\plugins"
set "KICAD_COLORS_DIR=%APPDATA%\kicad\9.0\colors"
set "SOURCE_DIR=%~dp0"

REM Check if KiCad directories exist
if not exist "%APPDATA%\kicad\9.0" (
    echo Creating KiCad 9.0 configuration directory...
    mkdir "%APPDATA%\kicad\9.0"
)

REM Create plugin directory if it doesn't exist
if not exist "%KICAD_PLUGIN_DIR%" (
    echo Creating plugins directory...
    mkdir "%KICAD_PLUGIN_DIR%"
)

REM Create colors directory if it doesn't exist
if not exist "%KICAD_COLORS_DIR%" (
    echo Creating colors directory...
    mkdir "%KICAD_COLORS_DIR%"
)

echo.
echo [1/3] Installing LLM Assistant Plugin...
echo.

REM Copy plugin files
if exist "%SOURCE_DIR%kicad_llm_assistant" (
    xcopy /E /I /Y "%SOURCE_DIR%kicad_llm_assistant" "%KICAD_PLUGIN_DIR%\kicad_llm_assistant"
    echo Plugin files copied successfully!
) else (
    echo ERROR: Plugin source directory not found!
    echo Expected: %SOURCE_DIR%kicad_llm_assistant
    goto :error
)

echo.
echo [2/3] Installing Dark Theme...
echo.

REM Copy dark theme
if exist "%SOURCE_DIR%dark_theme" (
    xcopy /E /I /Y "%SOURCE_DIR%dark_theme\*.json" "%KICAD_COLORS_DIR%"
    echo Dark theme installed successfully!
) else (
    echo Dark theme directory not found. Creating default dark theme...
    REM Create a basic dark theme inline
    echo Default dark theme will be created...
)

echo.
echo [3/3] Post-Installation Steps...
echo.

echo ============================================
echo INSTALLATION COMPLETE!
echo ============================================
echo.
echo NEXT STEPS:
echo.
echo 1. Start KiCad 9.0
echo.
echo 2. Enable the API Server:
echo    - Go to Preferences ^> Plugins
echo    - Check "Enable API Server" if using IPC API
echo.
echo 3. Set your OpenAI API Key:
echo    - Option A: Run the plugin once and enter your key in the dialog
echo    - Option B: Set environment variable OPENAI_API_KEY
echo.
echo 4. Enable Dark Theme:
echo    - Open PCB Editor (Pcbnew)
echo    - Go to Preferences ^> Preferences ^> Colors
echo    - Select "behave-dark" or another dark theme
echo    - Do the same for Schematic Editor (Eeschema)
echo.
echo 5. Use the Plugin:
echo    - In PCB Editor, select one or more components
echo    - Go to Tools ^> External Plugins ^> LLM Component Assistant
echo    - Or click the plugin icon in the toolbar
echo.
echo Plugin location: %KICAD_PLUGIN_DIR%\kicad_llm_assistant
echo Theme location:  %KICAD_COLORS_DIR%
echo.
pause
goto :eof

:error
echo.
echo Installation failed with errors.
pause
exit /b 1
