@echo off
REM Launch the LLM fork straight from the build tree.
REM
REM   run_eeschema.bat                     open empty
REM   run_eeschema.bat myboard.kicad_sch   open a schematic
REM
REM libkigal.dll lives in common\gal and libkiapi.dll in api\, neither beside the exe,
REM so both directories have to be on PATH or the kiface loader fails with only a
REM generic "Error loading editor."

setlocal
set "ROOT=%~dp0"
set "BUILD=%ROOT%kicad-source\build\release"

if not exist "%BUILD%\eeschema\eeschema.exe" (
    echo Not built yet. From an MSYS2 shell run:
    echo     bash tools/build_kicad.sh --target eeschema --jobs 6
    exit /b 1
)

set "PATH=C:\msys64\ucrt64\bin;%BUILD%\api;%BUILD%\common;%BUILD%\common\gal;%BUILD%\eeschema;%PATH%"

start "" "%BUILD%\eeschema\eeschema.exe" %*
endlocal
