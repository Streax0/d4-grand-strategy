@echo off
setlocal enabledelayedexpansion
title Democracy 4: Grand Strategy Expansion — One-Click Master Installer
color 0B

echo ===============================================================================
echo        DEMOCRACY 4: GRAND STRATEGY EXPANSION (D4GSE) MASTER INSTALLER
echo ===============================================================================
echo.
echo [1/2] Locating Python 3 environment...

set "PY_CMD="

:: 1. Check AppData standard Python installation
if exist "%LOCALAPPDATA%\Programs\Python\Python313\python.exe" (
    set "PY_CMD=%LOCALAPPDATA%\Programs\Python\Python313\python.exe"
) else if exist "C:\Users\damia\AppData\Local\Programs\Python\Python313\python.exe" (
    set "PY_CMD=C:\Users\damia\AppData\Local\Programs\Python\Python313\python.exe"
)

:: 2. Check PATH python
if not defined PY_CMD (
    where python >nul 2>&1
    if !ERRORLEVEL! EQU 0 (
        set "PY_CMD=python"
    )
)

:: 3. Check py launcher
if not defined PY_CMD (
    where py >nul 2>&1
    if !ERRORLEVEL! EQU 0 (
        set "PY_CMD=py -3"
    )
)

if not defined PY_CMD (
    echo [ERROR] Python 3.x was not detected on this machine.
    echo Please ensure Python 3 is installed or added to PATH.
    pause
    exit /b 1
)

echo [OK] Using Python: %PY_CMD%
echo.
echo [2/2] Running D4GSE Master Installer...
echo.

%PY_CMD% "%~dp0install_d4gse_full.py"

echo.
echo ===============================================================================
echo  Press any key to close this installer window...
echo ===============================================================================
pause >nul
