@echo off
setlocal
cd /d "%~dp0"
if defined CONDA_PREFIX if exist "%CONDA_PREFIX%\python.exe" (
    "%CONDA_PREFIX%\python.exe" h750_gecko_test.py %*
    goto :finished
)
if exist "%USERPROFILE%\miniconda3\envs\min\python.exe" (
    "%USERPROFILE%\miniconda3\envs\min\python.exe" h750_gecko_test.py %*
    goto :finished
)
python h750_gecko_test.py %*
:finished
if errorlevel 1 pause
