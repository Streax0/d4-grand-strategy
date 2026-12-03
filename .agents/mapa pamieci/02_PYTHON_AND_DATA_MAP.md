# Mapa danych, Pythona i testów

## Instalator i weryfikacja
- [install_d4gse_full.py](file:///c:/Users/damia/OneDrive/Pulpit/mod/install_d4gse_full.py) — główny one-click installer (kopiuje dane moda, `winmm.dll`, `d4gse_native_overlay.dll`, tworzy skrót + `Odinstaluj_D4GSE.bat` w folderze gry, uruchamia post-install check).
- [verify_d4gse.ps1](file:///c:/Users/damia/OneDrive/Pulpit/mod/verify_d4gse.ps1) — dodatkowa weryfikacja instalacji.
- [Launch_D4GSE.bat](file:///c:/Users/damia/OneDrive/Pulpit/mod/Launch_D4GSE.bat), [🏛️ PARLAMENT.bat](file:///c:/Users/damia/OneDrive/Pulpit/mod/%F0%9F%8F%9B%EF%B8%8F%20PARLAMENT.bat) — wymagane przez instalator.

## Statystyki zasobów (zweryfikowane przez `install_d4gse_full.py`)
- Polityki: `229`
- Sytuacje: `7`
- Dylematy: `21`
- Wydarzenia: `15`
- Ikony wektorowe SVG: `769`
- Presety krajów: `50`
- Konstytucja (przepisy): `50/50`

## Moduły Python (`src/`)
- `src/parliament/` — logika parlamentu / głosowań / negocjacji dla warstwy Python i testów.
- `src/companion/` — companion / bridge.

## Testy (`tests/`)
- Testy Python (`72` testy): `test_allocation.py`, `test_cli_ext.py`, `test_confidence.py`, `test_dashboard.py`, `test_integration.py`, `test_models.py`, `test_native_architecture.py`, `test_negotiation.py`, `test_parliament_overhaul_v2.py`, `test_parser.py`, `test_sync.py`, `test_voting.py`.
- Test C++: [test_native_legislation_scenarios.cpp](file:///c:/Users/damia/OneDrive/Pulpit/mod/tests/test_native_legislation_scenarios.cpp) — pełne scenariusze A-Z+ (w tym `diplomatic_sanctions_mission` i `intervene_currency_fx`).
