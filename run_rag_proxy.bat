@echo off
REM Start the retrieval proxy that grounds AI answers in your own EE library.
REM
REM Leave this window open while you use the AI Assistant. Close it to go back to
REM plain, ungrounded answers.
REM
REM ai_providers.ini must point at http://localhost:11435 under [Ollama] - the
REM installer below sets that for you if you have not done it already.

setlocal
cd /d "%~dp0"

where python >nul 2>&1
if errorlevel 1 (
    echo Python is not on PATH.
    pause
    exit /b 1
)

if not exist "tools\ee_kb\ee_kb.sqlite" (
    echo No knowledge base yet. Build it first with:
    echo     python tools\ee_kb\ee_kb.py build
    pause
    exit /b 1
)

echo Starting the EE retrieval proxy. Leave this window open.
echo.
python tools\ee_kb\rag_proxy.py %*

REM If it exits immediately the reason is above; hold the window so it can be read.
pause
endlocal
