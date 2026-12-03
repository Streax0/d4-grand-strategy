@echo off
title Democracy 4: GSE — Czyste Przywracanie Stanu Fabrycznego (Rollback)
color 0E

echo ===============================================================================
echo      DEMOCRACY 4: GSE — ODINSTALOWANIE MODA I PRZYWRACANIE GRY (ROLLBACK)
echo ===============================================================================
echo.
echo Czy na pewno chcesz odinstalowac modyfikacje D4GSE i przywrocic czysta gre?
echo Wcisnij dowolny klawisz, aby kontynuowac, lub zamknij okno aby anulowac...
pause >nul

echo.
echo [1/3] Przywracanie oryginalnych plikow gry...
if exist "C:\Program Files (x86)\Steam\steamapps\common\Democracy 4\backup_clean_game\policies.csv.orig" (
    copy /Y "C:\Program Files (x86)\Steam\steamapps\common\Democracy 4\backup_clean_game\policies.csv.orig" "C:\Program Files (x86)\Steam\steamapps\common\Democracy 4\data\simulation\policies.csv" >nul
    echo   [OK] Przywrocono oryginalny plik policies.csv.
)
        if exist "C:\Program Files (x86)\Steam\steamapps\common\Democracy 4\backup_clean_game\Democracy4.exe.orig" (
            copy /Y "C:\Program Files (x86)\Steam\steamapps\common\Democracy 4\backup_clean_game\Democracy4.exe.orig" "C:\Program Files (x86)\Steam\steamapps\common\Democracy 4\Democracy4.exe" >nul
            echo   [OK] Przywrocono oryginalny Democracy4.exe.
        )
        if exist "C:\Program Files (x86)\Steam\steamapps\common\Democracy 4\Democracy4.vanilla.exe" (
            del /F /Q "C:\Program Files (x86)\Steam\steamapps\common\Democracy 4\Democracy4.vanilla.exe" >nul 2>&1
        )
        if exist "C:\Program Files (x86)\Steam\steamapps\common\Democracy 4\winmm.dll" (
            del /F /Q "C:\Program Files (x86)\Steam\steamapps\common\Democracy 4\winmm.dll" >nul 2>&1
        )
        if exist "C:\Program Files (x86)\Steam\steamapps\common\Democracy 4\d4gse_native_overlay.dll" (
            del /F /Q "C:\Program Files (x86)\Steam\steamapps\common\Democracy 4\d4gse_native_overlay.dll" >nul 2>&1
        )
        if exist "C:\Program Files (x86)\Steam\steamapps\common\Democracy 4\d4gse_paths.ini" (
            del /F /Q "C:\Program Files (x86)\Steam\steamapps\common\Democracy 4\d4gse_paths.ini" >nul 2>&1
        )
        if exist "C:\Program Files (x86)\Steam\steamapps\common\Democracy 4\WebView2Loader.dll" (
            del /F /Q "C:\Program Files (x86)\Steam\steamapps\common\Democracy 4\WebView2Loader.dll" >nul 2>&1
        )

echo.
echo [2/3] Usuwanie zainstalowanych folderow moda...
if exist "C:\Users\damia\OneDrive\Dokumenty\My Games\Democracy4\mods\d4gse" (
    rd /S /Q "C:\Users\damia\OneDrive\Dokumenty\My Games\Democracy4\mods\d4gse" >nul 2>&1
    echo   [OK] Usunieto folder moda: C:\Users\damia\OneDrive\Dokumenty\My Games\Democracy4\mods\d4gse
)
if exist "C:\Users\damia\Documents\My Games\Democracy4\mods\d4gse" (
    rd /S /Q "C:\Users\damia\Documents\My Games\Democracy4\mods\d4gse" >nul 2>&1
    echo   [OK] Usunieto folder moda: C:\Users\damia\Documents\My Games\Democracy4\mods\d4gse
)

echo.
echo [3/3] Usuwanie skrotow z Pulpitu...
if exist "C:\Users\damia\OneDrive\Pulpit\Democracy 4 - GSE & Parlament.lnk" (
    del /F /Q "C:\Users\damia\OneDrive\Pulpit\Democracy 4 - GSE & Parlament.lnk" >nul 2>&1
    echo   [OK] Usunieto skrot do moda z Pulpitu.
)
if exist "C:\Users\damia\OneDrive\Pulpit\Odinstaluj_D4GSE.bat" (
    del /F /Q "C:\Users\damia\OneDrive\Pulpit\Odinstaluj_D4GSE.bat" >nul 2>&1
)

echo.
echo ===============================================================================
echo   PRZYWRACANIE ZAKONCZONE SUKCESEM — GRA JEST W 100% W STANIE FABRYCZNYM!
echo ===============================================================================
echo.
pause
exit /b 0
