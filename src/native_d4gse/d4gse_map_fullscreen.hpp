#pragma once
// W3a: mapa pelnoekranowa (definicje metod NativeSejmUI).
// Plik includowany wewnatrz namespace d4gse::ui (d4gse_ui.hpp, po klasie).
// Odbudowa 2026-12-09: plik zaginiony z OneDrive; uklad i zachowanie wg
// raportu W3a (2026-12-07-1930), mockupu W3 (2026-12-07-1800), review designu
// (2026-12-07-1955) i bug huntera (2026-12-07-2135). Zero nowych pol klasy
// i linii save'a.

// --- render_map_fullscreen -------------------------------------------------
// Mapa zajmuje cala szerokosc panelu (12..1268, 64..640); lista krajow
// (258 px) i inspektor (396 px) sa nakladkami z blokada klikniec (ACT_NONE),
// jak w mockupie W3. Dolne rzedy soczewek/warstw 648/676, stopka 704.
// Bufor warstwy mapy: przebudowa tylko przy zmianie kamery/trybu/zoom/filtra;
// hitboxy z bufora sa przesuwane o (map_x, map_y), zeby klik/drag dzialal.
void NativeSejmUI::render_map_fullscreen(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl,
                                         float pc_in_game,
                                         const Gdiplus::Font& f_h2, const Gdiplus::Font& f_body,
                                         const Gdiplus::Font& f_small,
                                         const Gdiplus::SolidBrush& c_white,
                                         const Gdiplus::SolidBrush& c_gold,
                                         const Gdiplus::SolidBrush& c_muted,
                                         const Gdiplus::SolidBrush& c_green,
                                         const Gdiplus::SolidBrush& c_red) {
    const float top_y = 64.0f;
    const float body_h = 576.0f;
    const float list_x = 12.0f, list_w = 258.0f;
    const float map_x = 12.0f, map_w = 1256.0f;
    const float insp_x = 872.0f, insp_w = 396.0f;

    // Kamera fullscreen jest zywa juz na wejsciu (zoom/pan/hitboxy licza od niej).
    map_canvas_x = map_x;
    map_canvas_y = top_y;
    map_canvas_w = map_w;
    map_canvas_h = body_h;

    const std::string player_cid = d4gse::world::WorldEngine::canonical_country_id(parl.country);
    const std::string view_country = (!map_world_mode && !map_inspect_country.empty())
        ? map_inspect_country : parl.country;
    const std::string active_cid = d4gse::world::WorldEngine::canonical_country_id(view_country);
    auto reg_idxs = filtered_map_region_indices(parl.world, view_country);

    auto is_at_war = [&](const std::string& raw_id) {
        const std::string cid = d4gse::world::WorldEngine::canonical_country_id(raw_id);
        for (const auto& w : parl.world.wars) {
            if (w.state != 0) continue;
            const std::string a = d4gse::world::WorldEngine::canonical_country_id(w.a);
            const std::string b = d4gse::world::WorldEngine::canonical_country_id(w.b);
            if ((a == player_cid && b == cid) || (b == player_cid && a == cid)) return true;
        }
        return false;
    };
    int active_wars = 0;
    for (const auto& w : parl.world.wars) if (w.state == 0) ++active_wars;

    // --- pasek gorny ------------------------------------------------------
    std::wstring title = map_world_mode ? L"MAPA \u015aWIATA" : L"MAPA KRAJU I REGIONY";
    title += L"  \u2022  T" + std::to_wstring(parl.turn);
    draw_clipped(g, title, f_h2, c_gold, 16.0f, 12.0f, 420.0f, 30.0f);
    wchar_t meta[128];
    std::swprintf(meta, 128, L"PC %d  \u2022  WOJNY %d  \u2022  ZOOM %.0f%%",
                  static_cast<int>(pc_in_game), active_wars, map_zoom * 100.0f);
    g.DrawString(meta, -1, &f_small, Gdiplus::PointF(444.0f, 18.0f), &c_muted);
    draw_btn(g, 700.0f, 14.0f, 96.0f, 30.0f, L"LISTA KRAJ\u00d3W",
             ACT_MAP_FS_TOGGLE, 0, false, true, map_fs_list_open != 0);
    draw_btn(g, 802.0f, 14.0f, 92.0f, 30.0f, L"INSPEKTOR",
             ACT_MAP_FS_TOGGLE, 1, false, true, map_fs_inspector_open != 0);
    draw_btn(g, 1152.0f, 14.0f, 112.0f, 30.0f, L"ZAMKNIJ MAP\u0118",
             ACT_MAP_FULLSCREEN, 0, false, true);

    // --- bufor warstwy mapy ----------------------------------------------
    const int dw = static_cast<int>(map_w);
    const int dh = static_cast<int>(body_h);
    // Klucz cache: turn + kamera + tryb + soczewki + warstwy + wybor + country.
    // map_fs_cache_war pakuje tez organizacje inspektora i sygnature wojen/dyplo
    // (UWAGA-1/2 z review 2135) bez dodawania pol do klasy.
    int war_sig = static_cast<int>(parl.world.wars.size() & 0x3F);
    for (const auto& w : parl.world.wars) {
        war_sig = (war_sig * 31 + static_cast<int>(w.state) +
                   static_cast<int>((w.a.size() + w.b.size()) & 0x1F)) & 0x3FFFF;
    }
    war_sig = (war_sig + static_cast<int>(parl.world.diplo_log.size() & 0x3F)) & 0x3FFFF;
    const int war_key = (map_war_layer ? 1 : 0) |
                        (std::clamp(map_insp_org, 0, 63) << 1) |
                        (war_sig << 7);

    const bool cache_hit = map_fs_layer_cache &&
        map_fs_cache_dw == dw && map_fs_cache_dh == dh &&
        std::fabs(map_fs_cache_zoom - map_zoom) < 0.0005f &&
        std::fabs(map_fs_cache_px - map_pan_x) < 0.01f &&
        std::fabs(map_fs_cache_py - map_pan_y) < 0.01f &&
        map_fs_cache_mode == (map_world_mode ? 1 : 0) &&
        map_fs_cache_color == map_color_mode &&
        map_fs_cache_gs == map_gs_lens &&
        map_fs_cache_war == war_key &&
        map_fs_cache_selc == selected_map_country &&
        map_fs_cache_selr == selected_map_region &&
        map_fs_cache_regions == map_fs_region_layer &&
        map_fs_cache_turn == parl.turn &&
        map_fs_cache_country == view_country;
    map_fs_last_was_cached = cache_hit ? 1 : 0;

    const auto build_t0 = std::chrono::steady_clock::now();
    bool built = false;
    if (!cache_hit) {
        map_fs_layer_cache = std::make_unique<Gdiplus::Bitmap>(dw, dh, PixelFormat32bppPARGB);
        built = map_fs_layer_cache && map_fs_layer_cache->GetLastStatus() == Gdiplus::Ok;
        if (built) {
            Gdiplus::Graphics gb(map_fs_layer_cache.get());
            gb.SetSmoothingMode(Gdiplus::SmoothingModeHighQuality);
            gb.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);
            const int hb_mark = static_cast<int>(hitboxes_.size());
            render_map_canvas_layer(gb, parl, 0.0f, 0.0f, map_w, body_h,
                                    view_country, active_cid, reg_idxs,
                                    c_white, c_gold, c_muted, c_green, c_red);
            if (map_fs_region_layer) draw_map_region_layer(gb, parl);
            // Hitboxy z bufora (canvas + pinezki dyplo) przesun na ekran.
            for (int hi = hb_mark; hi < static_cast<int>(hitboxes_.size()); ++hi) {
                auto& hb = hitboxes_[static_cast<size_t>(hi)];
                hb.x0 += map_x; hb.x1 += map_x;
                hb.y0 += top_y; hb.y1 += top_y;
            }
            map_fs_cache_dw = dw;
            map_fs_cache_dh = dh;
            map_fs_cache_zoom = map_zoom;
            map_fs_cache_px = map_pan_x;
            map_fs_cache_py = map_pan_y;
            map_fs_cache_mode = map_world_mode ? 1 : 0;
            map_fs_cache_color = map_color_mode;
            map_fs_cache_gs = map_gs_lens;
            map_fs_cache_war = war_key;
            map_fs_cache_selc = selected_map_country;
            map_fs_cache_selr = selected_map_region;
            map_fs_cache_regions = map_fs_region_layer;
            map_fs_cache_turn = parl.turn;
            map_fs_cache_country = view_country;
        } else {
            // Degradacja: rysuj bezposrednio (bez cache), zachowaj hitboxy.
            render_map_canvas_layer(g, parl, map_x, top_y, map_w, body_h,
                                    view_country, active_cid, reg_idxs,
                                    c_white, c_gold, c_muted, c_green, c_red);
            if (map_fs_region_layer) draw_map_region_layer(g, parl);
        }
    }
    // Bufor rysowal w ukladzie (0,0); przywroc kamere fullscreen.
    map_canvas_x = map_x;
    map_canvas_y = top_y;
    map_canvas_w = map_w;
    map_canvas_h = body_h;

    if (cache_hit || built) {
        g.DrawImage(map_fs_layer_cache.get(), Gdiplus::RectF(map_x, top_y, map_w, body_h));
        if (cache_hit) {
            add_hitbox(map_x, top_y, map_w, body_h, ACT_MAP_CANVAS_CLICK, 0);
            if (map_world_mode) {
                // Pinezki diplo_log: odtworz hitboxy (rysunek jest w buforze).
                const auto view = map_view_rect();
                for (int ci = 0; ci < static_cast<int>(parl.world.map_countries.size()); ++ci) {
                    const auto& wc = parl.world.map_countries[static_cast<size_t>(ci)];
                    if (wc.world_poly_parts.empty()) continue;
                    const auto it = std::find_if(parl.world.diplo_log.begin(), parl.world.diplo_log.end(),
                        [&](const auto& e) { return e.country_pl == wc.name_pl; });
                    if (it == parl.world.diplo_log.end()) continue;
                    const Gdiplus::PointF pt(view.x + wc.cx * view.w, view.y + wc.cy * view.h);
                    add_hitbox(pt.X - 5.0f, pt.Y - 5.0f, 12.0f, 12.0f, ACT_MAP_DIPLO_PIN, ci);
                }
            }
        }
    }
    map_fs_render_us_last = std::chrono::duration<double, std::micro>(
        std::chrono::steady_clock::now() - build_t0).count();

    // --- legenda soczewek (jak w karcie mapy) ------------------------------
    // W3a-R3: karta ma WPLYW (pasy influence_band_color + 0/50/100) i
    // KONTROLA TER. (4 koszyki + KRESKOWANIE: OKUPACJA) — przeniesione 1:1.
    // Lewy panel krajow moze byc otwarty — legenda startuje za nim.
    const float leg_x = map_fs_list_open ? (list_x + list_w + 14.0f) : (map_x + 12.0f);
    if (map_gs_lens == 0) {
        const float lg_x = leg_x, lg_y = top_y + 10.0f;
        const float lg_w = 120.0f, lg_h = 8.0f;
        const int steps = 30;
        for (int i = 0; i < steps; ++i) {
            Gdiplus::SolidBrush seg(influence_band_color(static_cast<int>(100.0f * i / (steps - 1))));
            g.FillRectangle(&seg, lg_x + lg_w * i / steps, lg_y, lg_w / steps + 0.5f, lg_h);
        }
        g.DrawRectangle(&Gdiplus::Pen(Gdiplus::Color(255, 51, 65, 85), 1.0f),
                        lg_x, lg_y, lg_w, lg_h);
        g.DrawString(L"0", -1, f_tag_.get(), Gdiplus::PointF(lg_x - 2.0f, lg_y + 9.0f), &c_muted);
        g.DrawString(L"50", -1, f_tag_.get(), Gdiplus::PointF(lg_x + lg_w * 0.5f - 6.0f, lg_y + 9.0f), &c_muted);
        g.DrawString(L"100", -1, f_tag_.get(), Gdiplus::PointF(lg_x + lg_w - 12.0f, lg_y + 9.0f), &c_muted);
        g.DrawString(L"WPLYW GRACZA", -1, f_tag_.get(),
                     Gdiplus::PointF(lg_x + lg_w + 10.0f, lg_y - 1.0f), &c_muted);
    } else if (!map_world_mode && map_gs_lens == 1) {
        const wchar_t* bkt_lbl[4] = {L"GRACZ", L"SOJUSZNIK", L"WROGI", L"NEUTRALNY"};
        const Gdiplus::Color bkt_col[4] = {
            Gdiplus::Color(255, 22, 163, 74), Gdiplus::Color(255, 34, 211, 238),
            Gdiplus::Color(255, 220, 38, 38), Gdiplus::Color(255, 100, 116, 139)};
        float blx = leg_x;
        const float bly = top_y + 10.0f;
        for (int bi = 0; bi < 4; ++bi) {
            g.FillRectangle(&Gdiplus::SolidBrush(bkt_col[bi]), blx, bly, 10.0f, 10.0f);
            g.DrawString(bkt_lbl[bi], -1, f_tag_.get(), Gdiplus::PointF(blx + 13.0f, bly - 1.0f), &c_muted);
            blx += 76.0f;
        }
        g.DrawString(L"KRESKOWANIE: OKUPACJA", -1, f_tag_.get(),
                     Gdiplus::PointF(blx + 8.0f, bly - 1.0f), &c_muted);
    }

    // --- panele nakladkowe ------------------------------------------------
    Gdiplus::SolidBrush pane_bg(Gdiplus::Color(242, 16, 24, 39));
    Gdiplus::Pen pane_pen(Gdiplus::Color(255, 42, 62, 92), 1.1f);
    auto draw_pane = [&](float x, float y, float w, float h) {
        fill_round_rect(g, pane_bg, x, y, w, h, 9.0f);
        draw_round_rect(g, pane_pen, x, y, w, h, 9.0f);
        add_hitbox(x, y, w, h, ACT_NONE); // blokada klikniec w mape pod panelem
    };

    // --- lista krajow (lewy overlay) -------------------------------------
    if (map_fs_list_open) {
        draw_pane(list_x, top_y, list_w, body_h);
        g.DrawString(L"KRAJE \u015aWIATA", -1, &f_h2,
                     Gdiplus::PointF(list_x + 12.0f, top_y + 10.0f), &c_gold);

        int n_ally = 0, n_enemy = 0, n_infl = 0;
        std::vector<int> shown;
        shown.reserve(parl.world.map_countries.size());
        for (int ci = 0; ci < static_cast<int>(parl.world.map_countries.size()); ++ci) {
            const auto& wc = parl.world.map_countries[static_cast<size_t>(ci)];
            const bool ally = wc.alliance || wc.defensive_pact;
            const bool enemy = is_at_war(wc.id) || wc.relations_with_player < 0;
            const bool infl = wc.infl_score >= 40;
            if (ally) ++n_ally;
            if (enemy) ++n_enemy;
            if (infl) ++n_infl;
            const bool keep = (map_fs_filter == 0) || (map_fs_filter == 1 && ally) ||
                              (map_fs_filter == 2 && enemy) || (map_fs_filter == 3 && infl);
            if (keep) shown.push_back(ci);
        }

        const wchar_t* filt_lbl[4] = {L"WSZYST.", L"SOJUSZ.", L"WROG.", L"WPLYW"};
        const float fgap = 4.0f;
        const float fw = (list_w - 24.0f - 3.0f * fgap) / 4.0f;
        for (int fi = 0; fi < 4; ++fi) {
            draw_btn(g, list_x + 12.0f + fi * (fw + fgap), top_y + 34.0f, fw, 24.0f,
                     filt_lbl[fi], ACT_MAP_FS_FILTER, fi, false, true, map_fs_filter == fi);
        }

        const int page_size = 11;
        const int page_count = std::max(1, (static_cast<int>(shown.size()) + page_size - 1) / page_size);
        map_fs_page = std::clamp(map_fs_page, 0, page_count - 1);
        const int first = map_fs_page * page_size;
        const int nshow = std::min(page_size, static_cast<int>(shown.size()) - first);
        for (int i = 0; i < nshow; ++i) {
            const int ci = shown[static_cast<size_t>(first + i)];
            const auto& wc = parl.world.map_countries[static_cast<size_t>(ci)];
            const float row_y = top_y + 64.0f + i * 40.0f;
            std::wstring label = utf8_w(shortened_utf8(wc.name_pl, 18));
            label += L"  [" + utf8_w(wc.iso3) + L"]";
            const bool sel = (ci == selected_map_country);
            draw_btn(g, list_x + 18.0f, row_y, list_w - 30.0f, 36.0f, label,
                     ACT_MAP_FS_COUNTRY, ci, false, true, sel);
            const bool ally = wc.alliance || wc.defensive_pact;
            Gdiplus::Color dot = is_at_war(wc.id) ? Gdiplus::Color(255, 239, 68, 68)
                : (wc.relations_with_player < 0 ? Gdiplus::Color(255, 245, 158, 11)
                : (ally ? Gdiplus::Color(255, 34, 211, 238)
                        : Gdiplus::Color(255, 100, 116, 139)));
            g.FillEllipse(&Gdiplus::SolidBrush(dot), list_x + 6.0f, row_y + 15.0f, 7.0f, 7.0f);
        }

        draw_btn(g, list_x + 12.0f, top_y + 540.0f, 52.0f, 30.0f, L"<",
                 ACT_MAP_FS_PAGE, -1, false, map_fs_page > 0);
        draw_btn(g, list_x + list_w - 64.0f, top_y + 540.0f, 52.0f, 30.0f, L">",
                 ACT_MAP_FS_PAGE, 1, false, map_fs_page + 1 < page_count);
        wchar_t pagebuf[96];
        std::swprintf(pagebuf, 96, L"%d / %d  \u2022  %d kraj\u00f3w",
                      map_fs_page + 1, page_count, static_cast<int>(shown.size()));
        g.DrawString(pagebuf, -1, &f_small,
                     Gdiplus::RectF(list_x + 68.0f, top_y + 546.0f, list_w - 136.0f, 20.0f),
                     sf_center_.get(), &c_muted);
    }

    // --- inspektor (prawy overlay) ---------------------------------------
    if (map_fs_inspector_open) {
        draw_pane(insp_x, top_y, insp_w, body_h);
        render_map_inspector(g, parl, pc_in_game, insp_x, top_y, insp_w, body_h,
                             active_cid, reg_idxs, f_h2, f_body, f_small,
                             c_white, c_gold, c_muted, c_green, c_red);
    }

    // --- W3a-R3: pasek regionow w trybie kraju (fullscreen) --------------
    // Odpowiednik paska z karty mapy: SZUKAJ REGIONU + lista paged (5/str).
    // Te same ACT i handlery (ACT_MAP_SEARCH_FOCUS/CLEAR, ACT_MAP_SELECT_LIST,
    // ACT_MAP_REGION_PAGE) — zero nowych kodow. Pasek miedzy lewym panelem
    // krajow a inspektorem, na gorze mapy nie zaslaniajac legendy.
    if (!map_world_mode && !reg_idxs.empty()) {
        const float strip_x0 = 284.0f;                    // za lewym panelem (12+258+odstęp)
        const float strip_x1 = map_fs_inspector_open ? (insp_x - 12.0f)
                                                   : (map_x + map_w - 12.0f);
        const float strip_y = top_y + body_h - 46.0f;    // 594, nad soczewkami 648
        const float strip_h = 36.0f;
        if (strip_x1 - strip_x0 > 200.0f) {
            draw_pane(strip_x0, strip_y, strip_x1 - strip_x0, strip_h);
            const float sx = strip_x0 + 8.0f;
            const std::wstring search_label = map_region_search.empty()
                ? L"SZUKAJ REGIONU" : L"SZUKAJ: " + utf8_w(map_region_search);
            draw_btn(g, sx, strip_y + 5.0f, 148.0f, 26.0f,
                     search_label, ACT_MAP_SEARCH_FOCUS, 0, false, true, map_search_focused);
            draw_btn(g, sx + 152.0f, strip_y + 5.0f, 24.0f, 26.0f,
                     L"X", ACT_MAP_SEARCH_CLEAR, 0, false, true);

            const int page_size = 5; // handler ACT_MAP_REGION_PAGE liczy strony po 5
            const int page_count = std::max(1, (static_cast<int>(reg_idxs.size()) + page_size - 1) / page_size);
            map_region_page = std::clamp(map_region_page, 0, page_count - 1);
            const int first = map_region_page * page_size;
            const int nshow = std::min(page_size, static_cast<int>(reg_idxs.size()) - first);
            const bool paged = page_count > 1;
            const float list_x = sx + 184.0f;
            const float list_w = strip_x1 - 8.0f - list_x;
            const float gap = 4.0f;
            const float nav_w = paged ? 26.0f : 0.0f;
            const float iw = (list_w - (nshow - 1) * gap - (paged ? 2.0f * (nav_w + gap) : 0.0f)) /
                             static_cast<float>(nshow);
            if (iw >= 18.0f) {
                float ix = list_x;
                if (paged) {
                    draw_btn(g, ix, strip_y + 5.0f, nav_w, 26.0f, L"<",
                             ACT_MAP_REGION_PAGE, -1, false, map_region_page > 0);
                    ix += nav_w + gap;
                }
                for (int i = 0; i < nshow; ++i) {
                    const int ridx = reg_idxs[static_cast<size_t>(first + i)];
                    std::wstring plbl = utf8_w(shortened_utf8(
                        parl.world.regions[static_cast<size_t>(ridx)].name_pl, 12));
                    draw_btn(g, ix + i * (iw + gap), strip_y + 5.0f, iw, 26.0f, plbl,
                             ACT_MAP_SELECT_LIST, ridx, selected_map_region == ridx, true);
                }
                if (paged) {
                    draw_btn(g, strip_x1 - 8.0f - nav_w, strip_y + 5.0f, nav_w, 26.0f, L">",
                             ACT_MAP_REGION_PAGE, 1, false, map_region_page + 1 < page_count);
                }
            }
        }
    }

    // --- dolny rzad soczewek 1. rzedu ------------------------------------
    const wchar_t* lens_lbl[9] = {L"KONTROLA", L"PRODUKCJA", L"INFRA.", L"NIEPOKOJE",
                                  L"LOJAL.", L"POPULACJA", L"RELACJE", L"TRAKTATY", L"ORG."};
    const float lens_gap = 6.0f;
    const float lens_w = (PANEL_W - 24.0f - 8.0f * lens_gap) / 9.0f;
    for (int li = 0; li < 9; ++li) {
        draw_btn(g, 12.0f + li * (lens_w + lens_gap), 648.0f, lens_w, 24.0f,
                 lens_lbl[li], ACT_MAP_COLOR_MODE, li, false, true,
                 map_color_mode == li && map_gs_lens < 0);
    }

    // --- dolny rzad warstw strategicznych (jeden FRONTY, bez duplikatu) ---
    const wchar_t* layer_lbl[5] = {L"WP\u0141YW", L"KONTROLA TER.", L"FRONTY",
                                   L"REGIONY", L"LOGISTYKA"};
    const float lay_w = 150.0f, lay_gap = 6.0f;
    for (int gi = 0; gi < 5; ++gi) {
        const bool enabled = (gi == 0) || (gi == 1 && !map_world_mode) ||
                             (gi == 2) || (gi == 3 && map_zoom >= 2.0f);
        const int action = gi <= 1 ? ACT_MAP_GS_LENS
            : (gi == 2 ? ACT_MAP_WAR_TOGGLE : (gi == 3 ? ACT_MAP_FS_REGION_LAYER : ACT_NONE));
        const bool active = (gi == 0 && map_gs_lens == 0) ||
                            (gi == 1 && map_gs_lens == 1) ||
                            (gi == 2 && map_war_layer) ||
                            (gi == 3 && map_fs_region_layer != 0);
        draw_btn(g, 12.0f + gi * (lay_w + lay_gap), 676.0f, lay_w, 24.0f,
                 layer_lbl[gi], action, gi <= 1 ? gi : 0, false, enabled, active);
    }

    wchar_t zoom_label[32];
    std::swprintf(zoom_label, 32, L"ZOOM %.0f%%", map_zoom * 100.0f);
    g.DrawString(zoom_label, -1, &f_small, Gdiplus::PointF(980.0f, 680.0f), &c_white);
    draw_btn(g, 1080.0f, 676.0f, 34.0f, 24.0f, L"\u2212", ACT_MAP_ZOOM, -1, false, map_zoom > 1.0f);
    draw_btn(g, 1118.0f, 676.0f, 48.0f, 24.0f, L"1:1", ACT_MAP_ZOOM, 0, false, true);
    draw_btn(g, 1170.0f, 676.0f, 34.0f, 24.0f, L"+", ACT_MAP_ZOOM, 1, false, map_zoom < 4.0f);

    // --- stopka (bez debug BUFOR z review designu) -----------------------
    std::wstring hint = L"SCROLL: ZOOM  |  DRAG: PAN";
    if (map_zoom < 2.0f) hint += L"  |  REGIONY: PRZYBLI\u017b DO 200%+";
    g.DrawString(hint.c_str(), -1, f_tag_.get(), Gdiplus::PointF(12.0f, 704.0f), &c_muted);
}

// --- draw_map_region_layer --------------------------------------------------
// Warstwa granic regionow (LOD): tylko widok kraju, zoom >= 2, decymacja
// wierzcholkow co 2 (zoom < 3) lub co 1, pomijanie regionow < 6 px,
// limit 900 poligonow na klatke, scratch bufor bez alokacji w petli.
void NativeSejmUI::draw_map_region_layer(Gdiplus::Graphics& g, const parl::ParliamentEngine& parl) {
    if (!map_fs_region_layer || map_world_mode || map_zoom < 2.0f) return;
    const auto view = map_view_rect();
    const int step = map_zoom >= 3.0f ? 1 : 2;
    Gdiplus::Pen border(Gdiplus::Color(130, 250, 204, 21), 1.0f);
    int drawn = 0;
    for (const auto& reg : parl.world.regions) {
        if (drawn >= 900) break;
        if (reg.poly_parts.empty()) continue;
        for (const auto& poly : reg.poly_parts) {
            if (poly.size() < 3) continue;
            float min_x = poly[0].first, max_x = min_x;
            float min_y = poly[0].second, max_y = min_y;
            for (const auto& p : poly) {
                min_x = std::min(min_x, p.first);
                max_x = std::max(max_x, p.first);
                min_y = std::min(min_y, p.second);
                max_y = std::max(max_y, p.second);
            }
            if ((max_x - min_x) * view.w < 6.0f && (max_y - min_y) * view.h < 6.0f) continue;
            map_fs_pts_scratch.clear();
            map_fs_pts_scratch.reserve(poly.size() / static_cast<size_t>(step) + 2);
            for (size_t i = 0; i < poly.size(); i += static_cast<size_t>(step)) {
                map_fs_pts_scratch.emplace_back(view.x + poly[i].first * view.w,
                                                view.y + poly[i].second * view.h);
            }
            if (map_fs_pts_scratch.size() < 3) continue;
            g.DrawPolygon(&border, map_fs_pts_scratch.data(),
                          static_cast<INT>(map_fs_pts_scratch.size()));
            if (++drawn >= 900) break;
        }
    }
}
