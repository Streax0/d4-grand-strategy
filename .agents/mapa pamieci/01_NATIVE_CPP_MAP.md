# Mapa kodu natywnego (`src/native_d4gse/`)

## Pliki i odpowiedzialność
- [d4gse_native_overlay.cpp](file:///c:/Users/damia/OneDrive/Pulpit/mod/src/native_d4gse/d4gse_native_overlay.cpp) — hooki SDL2/OpenGL i silnika D4, `hooked_swap_window` (L1938+), `poll_command_queue_on_main_thread` (L85+, throttle `120ms` + `GetFileAttributesA`), `install_engine_hooks` (L2316+), callbacki `UiCallbacks`.
- [d4gse_engine.hpp](file:///c:/Users/damia/OneDrive/Pulpit/mod/src/native_d4gse/d4gse_engine.hpp) — `GameBridge`, bezpieczny odczyt/zapis pamięci D4 (`safe_read`, `safe_write`, `RVA_*`, `read_all_policies`, `read_parties_and_voters`, `apply_neuron_delta`, `spend_pc`). Uwaga: w `SIM_ElectionResults + 0x4C` (`FUN_004ffef0`): `1=WIN`, `2=COALITION`, `3=LOSS`, `<=0` pomija pokazanie przycisku Kontynuuj!
- [d4gse_parliament.hpp](file:///c:/Users/damia/OneDrive/Pulpit/mod/src/native_d4gse/d4gse_parliament.hpp) — główny stan Sejmu/Senatu/Prezydenta/Rządu:
  - `save_state()` (L867)
  - `build_chamber_from_parties(...)` (L1722)
  - `step_ai_government_turn(...)` (L2360) & `step_ai_opposition_senate()` (L2440)
  - `diplomatic_sanctions_mission(...)` (L2607) — `-4 PC`, `-12` `international_sanctions`, `+ForeignRelations` gdy `judiciary_mode == 0 || media_freedom_mode == 0`
  - `intervene_currency_fx(...)` (L2635) — `-3 PC`, `-5 mld FX`, `-0.025 Inflation`, zdejmuje `CURRENCY_CRASH`
  - `collect_active_policy_ids()` (L4429, `reserve`)
  - `stage_regime_reform_bill(...)` (L4438) & `enact_regime_decree(...)` (L4493)
  - `step_inquiries_and_pacts()` — przy `iq.turns_left <= 0`: `corruption_evidence >= 70` -> `CaseType::MINISTER_TRIAL` (`STATE_TRIBUNAL`), `< 40` zdejmuje `scandal_active`
- [d4gse_ui.hpp](file:///c:/Users/damia/OneDrive/Pulpit/mod/src/native_d4gse/d4gse_ui.hpp) — GDI+ DIB -> OpenGL tekstura:
  - `DIBSurface` (L34)
  - `ACT_DIPLOMATIC_MISSION = 130` (L249), `ACT_FX_INTERVENTION = 131` (L250)
  - `ensure_ui_fonts()` / `release_ui_fonts()` (cache `FontFamily`, `Font`, `StringFormat` w `UIOverlay`)
  - `handle_click(...)` (L600) -> `ACT_DIPLOMATIC_MISSION` (L1070), `ACT_FX_INTERVENTION` (L1073)
  - `render_panel_bitmap(...)` (L1289), `render_tab_history(...)` (L2497, pokazuje `past_terms`), `render_tab_economy(...)` (L2992, przyciski misji dypl. i FX)
  - `fill_round_rect` / `draw_round_rect` — fast-path `FillRectangle`/`DrawRectangle` dla `r <= 0.5f`
- [d4gse_regime.hpp](file:///c:/Users/damia/OneDrive/Pulpit/mod/src/native_d4gse/d4gse_regime.hpp) — `RegimeEngine`, doktryny, sankcje, `step_turn`.
- [d4gse_economy.hpp](file:///c:/Users/damia/OneDrive/Pulpit/mod/src/native_d4gse/d4gse_economy.hpp) — `EconomyEngine`, cykl koniunkturalny, FX, `CURRENCY_CRASH`.
- [d4gse_courts.hpp](file:///c:/Users/damia/OneDrive/Pulpit/mod/src/native_d4gse/d4gse_courts.hpp) — TK, SN, TS (`STATE_TRIBUNAL`, `MINISTER_TRIAL`).
- [d4gse_constitution.hpp](file:///c:/Users/damia/OneDrive/Pulpit/mod/src/native_d4gse/d4gse_constitution.hpp) — przepisy konstytucyjne i presety.
- [winmm_d4gse.cpp](file:///c:/Users/damia/OneDrive/Pulpit/mod/src/native_d4gse/winmm_d4gse.cpp) — proxy `winmm.dll` ładujący `d4gse_native_overlay.dll`.
