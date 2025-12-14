@echo off
title Ask Gemini - KiCad Assistant
echo Starting Ask Gemini...
echo.
echo This standalone app works with BOTH Schematic and PCB Editor!
echo Just paste component info or type any electronics question.
echo.
start "" "C:\Program Files\KiCad\9.0\bin\pythonw.exe" "%APPDATA%\kicad\9.0\scripting\ask_gemini.pyw"
