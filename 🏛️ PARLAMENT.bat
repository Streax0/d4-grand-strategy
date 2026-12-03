@echo off
setlocal
title Democracy 4: Parliament Overhaul

set "GAME_DIR="
if exist "%~dp0d4gse_paths.ini" (
  for /f "tokens=1,* delims==" %%A in ('findstr /i "^GameDir=" "%~dp0d4gse_paths.ini"') do set "GAME_DIR=%%B"
)

if defined GAME_DIR if exist "%GAME_DIR%\Democracy4.exe" (
  start "" "%GAME_DIR%\Democracy4.exe"
  exit /b 0
)

start "" "steam://rungameid/1410710"
endlocal
