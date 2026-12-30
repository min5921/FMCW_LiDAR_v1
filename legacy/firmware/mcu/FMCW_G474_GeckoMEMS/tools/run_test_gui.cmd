@echo off
setlocal
cd /d "%~dp0"
if exist "..\build\python-uart\Scripts\python.exe" (
    "..\build\python-uart\Scripts\python.exe" g474_test.py %*
) else (
    python g474_test.py %*
)
if errorlevel 1 pause
