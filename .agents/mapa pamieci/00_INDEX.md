# D4GSE v5.0 — Mapa Pamięci (Index)

> Zwięzły indeks projektu do oszczędzania tokenów. Zawsze sprawdź tutaj zamiast skanować całe pliki.

## Szybkie komendy (PowerShell, cwd: `c:\Users\damia\OneDrive\Pulpit\mod`)

- **Build natywnego overlay DLL (x86):**
  `powershell -ExecutionPolicy Bypass -File "src\native_d4gse\build_native_overlay.ps1"`
- **Kompilacja i test C++ (x86):**
  `cmd /c '"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x86 && cl /nologo /std:c++17 /EHsc /O2 /Isrc\native_d4gse tests\test_native_legislation_scenarios.cpp /Fe:tests\test_native_legislation_scenarios.exe && tests\test_native_legislation_scenarios.exe'`
- **Testy Python (`72` testy):**
  `$env:NO_PROXY="127.0.0.1,localhost"; python -m unittest discover -s "tests" -p "test_*.py"`
- **Deploy do gry (`Democracy 4` musi być zamknięte!):**
  `python "install_d4gse_full.py" --yes`

## Kluczowe ścieżki
- **Mod docelowy:** `C:\Users\damia\OneDrive\Dokumenty\My Games\Democracy4\mods\d4gse`
- **Gra (Steam):** `C:\Program Files (x86)\Steam\steamapps\common\Democracy 4\Democracy4.exe`
- **Natywny C++ overlay + silnik:** [src/native_d4gse/](file:///c:/Users/damia/OneDrive/Pulpit/mod/src/native_d4gse)
- **Dane moda (polityki, sytuacje, presety, tłumaczenia, SVG):** [data/](file:///c:/Users/damia/OneDrive/Pulpit/mod/data), [translations/](file:///c:/Users/damia/OneDrive/Pulpit/mod/translations)
- **Instalator:** [install_d4gse_full.py](file:///c:/Users/damia/OneDrive/Pulpit/mod/install_d4gse_full.py)

## Twarde zasady / Pułapki
1. **Architektura x86 (32-bit):** `Democracy4.exe` jest 32-bitowy — `d4gse_native_overlay.dll` i `winmm.dll` MUSZĄ być budowane przez `vcvars32.bat` / `vcvarsall.bat x86`.
2. **NO_PROXY:** Testy Python HTTP wymagają `$env:NO_PROXY="127.0.0.1,localhost"`.
3. **Kolejność zwalniania GDI+:** Wszystkie obiekty GDI+ w `UIOverlay` (`release_ui_fonts()`, `DIBSurface::release()`) MUSZĄ być zwolnione przed `Gdiplus::GdiplusShutdown`.
4. **Czystość katalogu:** Nie zostawiaj `.obj`, `.exp`, `.lib`, `.exe` testowych w katalogu głównym ani w `tests/` — `install_d4gse_full.py` filtruje `MOD_JUNK_SUFFIXES`, ale root ma być czysty.
5. **Brak zgadywania RVA/offsetów:** Adresy pamięci silnika D4 są w [d4gse_engine.hpp](file:///c:/Users/damia/OneDrive/Pulpit/mod/src/native_d4gse/d4gse_engine.hpp).
