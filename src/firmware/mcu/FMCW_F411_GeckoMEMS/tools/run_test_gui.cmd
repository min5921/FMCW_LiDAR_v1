@echo off
setlocal
cd /d "%~dp0"
if exist "..\build\python-uart\Scripts\python.exe" (
    "..\build\python-uart\Scripts\python.exe" f411_test.py %*
) else (
    python f411_test.py %*
)
if errorlevel 1 pause
