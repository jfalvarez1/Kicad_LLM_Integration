@echo off
title KiCad Schematic Viewer - Synthwave Edition
echo Starting Schematic Viewer...
echo.
echo This tool parses KiCad .kicad_sch files and lets you:
echo   - View all components in your schematic
echo   - Select components and ask Gemini about them
echo   - Analyze the entire circuit with AI
echo.
start "" "C:\Program Files\KiCad\9.0\bin\pythonw.exe" "%APPDATA%\kicad\9.0\scripting\schematic_viewer.pyw"
