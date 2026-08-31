@echo off
REM Launch the LLM fork, with retrieval grounding switched on automatically.
REM
REM   run_eeschema.bat                     open empty
REM   run_eeschema.bat myboard.kicad_sch   open a schematic
REM   run_eeschema.bat /plain              skip the retrieval proxy
REM
REM libkigal.dll lives in common\gal and libkiapi.dll in api\, neither beside the exe,
REM so both directories must be on PATH or the kiface loader fails with only a generic
REM "Error loading editor."

setlocal
set "ROOT=%~dp0"
set "BUILD=%ROOT%kicad-source\build\release"

if not exist "%BUILD%\eeschema\eeschema.exe" (
    echo Not built yet. From an MSYS2 shell run:
    echo     bash tools/build_kicad.sh --target eeschema --jobs 6
    pause
    exit /b 1
)

REM ---- retrieval grounding -------------------------------------------------
REM Answers get cited against your own datasheets and notes. Skipped with /plain,
REM and skipped silently if the knowledge base has not been built.
set "GROUND=1"
if /I "%~1"=="/plain" ( set "GROUND=0" & shift )
if not exist "%ROOT%tools\ee_kb\ee_kb.sqlite" set "GROUND=0"

if "%GROUND%"=="1" (
    REM Start the proxy only if nothing is already answering on 11435.
    netstat -an | findstr /C:"127.0.0.1:11435" | findstr LISTENING >nul 2>&1
    if errorlevel 1 (
        echo Starting the retrieval proxy...
        start "EE retrieval proxy" /MIN cmd /c ""%ROOT%run_rag_proxy.bat""
        REM give it a moment to bind before KiCad asks anything of it
        ping -n 4 127.0.0.1 >nul
    )
    python "%ROOT%tools\ee_kb\set_endpoint.py" grounded
) else (
    python "%ROOT%tools\ee_kb\set_endpoint.py" direct
)

set "PATH=C:\msys64\ucrt64\bin;%BUILD%\api;%BUILD%\common;%BUILD%\common\gal;%BUILD%\eeschema;%PATH%"

start "" "%BUILD%\eeschema\eeschema.exe" %*
endlocal
