// d4gse_regime_tree.hpp — DRZEWKO USTROJOW (wishlist pkt 2, wariant AMB).
// Dane: data\d4gse\regime_transitions.json (kolumny/wezly/krawedzie/koszty).
// Drzewko jest read-only mapa nawigacyjna: klik w wezel = wybor (szczegoly +
// przycisk REFORMA w dolnym boxie karty USTROJ, ACT_REGIME_REFORM -> istniejacy
// przeplyw referendum); modal SCIEZKA USTROJU zostaje na ACT_REGIME_PATH —
// zero nowego przeplywu gry. Stany wezlow liczone wg dostepnosci przekazanej
// z RegimeEngine (suma warstw: is_path_unlocked + check_regime_prerequisites —
// zrodlo prawdy); JSON trzyma topologie i koszty (balans 10/15 PC wg swiata).
// Wzor: d4gse_focus.hpp (dane w JSON, w C++ tylko interpreter); helpery
// JSON: d4gse_json.hpp. Wiring UI (sub-widok karty USTROJ) — wg spec plannera.
#pragma once

#include "d4gse_json.hpp"

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

// Render GDI+ — sekcja kompilowana tylko tam, gdzie dostepny jest gdiplus.h
// (DLL: ui.hpp includuje gdiplus wczesniej; testy: link z gdiplus.lib).
#include <windows.h>
#include <gdiplus.h>

namespace d4gse::regimetree {

enum class NodeState { ACTIVE = 0, AVAILABLE = 1, BLOCKED = 2 };

struct RegimeNodeDef {
    std::string id;
    std::string name_pl;
    int col = 0;
    int row = 0;
};

struct RegimeTransitionDef {
    std::string to;
    int pc_cost = 4;
    std::vector<std::string> reqs_pl;
};

struct RegimeEdgeDef {
    std::string from;
    std::string to;
    int pc_cost = 10;     // koszty NA KRAWEDZI (tier1=10, tier2=15)
    int legit_delta = 0;  // wplyw przejscia na legitymizacje (konsolidacja 2026-12-08)
};

struct RegimeTreeData {
    std::vector<std::pair<std::string, std::string>> columns; // id, name_pl
    std::vector<RegimeNodeDef> nodes;
    std::vector<RegimeTransitionDef> transitions;
    std::vector<RegimeEdgeDef> edges;
    bool loaded = false;

    const RegimeNodeDef* find_node(const std::string& id) const {
        for (const auto& n : nodes) if (n.id == id) return &n;
        return nullptr;
    }
    const RegimeTransitionDef* find_transition(const std::string& to) const {
        for (const auto& t : transitions) if (t.to == to) return &t;
        return nullptr;
    }
    bool has_edge(const std::string& from, const std::string& to) const {
        for (const auto& e : edges) if (e.from == from && e.to == to) return true;
        return false;
    }

    // --- wczytanie danych (RAZ przy init; wzor FocusEngine::load_tree_json) ---
    bool load_json(const std::string& path) {
        std::string txt;
        if (!jsonutil::read_file(path, txt)) return false;
        RegimeTreeData tmp;
        for (const auto& obj : jsonutil::extract_obj_arr(txt, "columns")) {
            const std::string cid = jsonutil::extract_str(obj, "id");
            if (!cid.empty())
                tmp.columns.push_back({cid, jsonutil::extract_str(obj, "name_pl", cid)});
        }
        for (const auto& obj : jsonutil::extract_obj_arr(txt, "nodes")) {
            RegimeNodeDef n;
            n.id = jsonutil::extract_str(obj, "id");
            n.name_pl = jsonutil::extract_str(obj, "name_pl", n.id);
            n.col = std::clamp(static_cast<int>(jsonutil::extract_num(obj, "col", 0)), 0, 7);
            n.row = std::clamp(static_cast<int>(jsonutil::extract_num(obj, "row", 0)), 0, 15);
            if (!n.id.empty() && !tmp.find_node(n.id)) tmp.nodes.push_back(std::move(n));
        }
        for (const auto& obj : jsonutil::extract_obj_arr(txt, "transitions")) {
            RegimeTransitionDef t;
            t.to = jsonutil::extract_str(obj, "to");
            t.pc_cost = std::clamp(static_cast<int>(jsonutil::extract_num(obj, "pc_cost", 4)), 0, 100);
            for (const auto& r : jsonutil::extract_str_arr(obj, "reqs"))
                if (!r.empty()) t.reqs_pl.push_back(r);
            if (!t.to.empty() && !tmp.find_transition(t.to)) tmp.transitions.push_back(std::move(t));
        }
        for (const auto& obj : jsonutil::extract_obj_arr(txt, "edges")) {
            RegimeEdgeDef e;
            e.from = jsonutil::extract_str(obj, "from");
            e.to = jsonutil::extract_str(obj, "to");
            e.pc_cost = std::clamp(static_cast<int>(jsonutil::extract_num(obj, "pc_cost", 10)), 0, 100);
            e.legit_delta = std::clamp(static_cast<int>(jsonutil::extract_num(obj, "legit_delta", 0)), -100, 100);
            if (!e.from.empty() && !e.to.empty() && e.from != e.to &&
                !tmp.has_edge(e.from, e.to))
                tmp.edges.push_back(std::move(e));
        }
        // Drzewko bez wezlow nie ma sensu; kolumny moga byc puste (fallback: col z danych).
        if (tmp.nodes.empty()) return false;
        // Krawedzie tylko miedzy znanymi wezlami.
        tmp.edges.erase(std::remove_if(tmp.edges.begin(), tmp.edges.end(),
                                       [&](const RegimeEdgeDef& e) {
                                           return !tmp.find_node(e.from) || !tmp.find_node(e.to);
                                       }),
                        tmp.edges.end());
        *this = std::move(tmp);
        loaded = true;
        return true;
    }
};

// Dostepnosc przejscia dostarcza silnik (RegimeEngine): brzmi "target osiagalny
// z OBECNEGO ustroju przy obecnym stanie instytucji" i zwraca pierwszy brak.
using AvailabilityFn = std::function<bool(const std::string& target_id, std::string& out_missing)>;

struct NodeView {
    const RegimeNodeDef* def = nullptr;
    float x = 0.0f, y = 0.0f;
    NodeState state = NodeState::BLOCKED;
    std::string missing_pl; // pierwszy brak (dla ZABLOKOWANY)
    int pc_cost = 4;
};

struct TreeView {
    std::vector<NodeView> nodes;
    int available_count = 0;
    int total = 0;
    std::string current_id;
    const NodeView* find(const std::string& id) const {
        for (const auto& n : nodes) if (n.def && n.def->id == id) return &n;
        return nullptr;
    }
};

// Rozmieszczenie wezlow: kolumny rozlozone rownomiernie na szerokosci platna,
// wezly w kolumnie — pionowo. Wezel 150x54 wg mockupu designu (widok 3).
inline void layout(const RegimeTreeData& data, float canvas_w, float canvas_h,
                   const RegimeNodeDef& n, float& out_x, float& out_y,
                   float node_w = 150.0f, float node_h = 54.0f) {
    // Szerokosc kolumny = liczba roznych col w danych (max+1).
    int max_col = 0;
    for (const auto& nd : data.nodes) max_col = (std::max)(max_col, nd.col);
    const int col_count = max_col + 1;
    int max_row_in_col = 0;
    for (const auto& nd : data.nodes)
        if (nd.col == n.col) max_row_in_col = (std::max)(max_row_in_col, nd.row);
    const float pitch_x = col_count > 1 ? (canvas_w - node_w) / static_cast<float>(col_count - 1) : 0.0f;
    const float rows = max_row_in_col + 1;
    const float pitch_y = rows > 1 ? (canvas_h - node_h) / (rows - 1) : 0.0f;
    out_x = n.col * pitch_x;
    out_y = rows > 1 ? n.row * pitch_y : (canvas_h - node_h) * 0.5f;
}

// Stany: AKTYWNY = ustrój obecny; DOSTEPNY = przejscie w danych + silnik
// potwierdza spelnienie wymogow; ZABLOKOWANY = reszta (z pierwszym brakiem).
inline TreeView evaluate(const RegimeTreeData& data, const std::string& current_id,
                         const AvailabilityFn& is_available,
                         float canvas_w = 1250.0f, float canvas_h = 520.0f) {
    TreeView v;
    v.total = static_cast<int>(data.nodes.size());
    v.current_id = current_id;
    for (const auto& n : data.nodes) {
        NodeView nv;
        nv.def = &n;
        layout(data, canvas_w, canvas_h, n, nv.x, nv.y);
        if (n.id == current_id) {
            nv.state = NodeState::ACTIVE;
        } else {
            const RegimeTransitionDef* t = data.find_transition(n.id);
            std::string miss;
            const bool ok = t && is_available && is_available(n.id, miss);
            if (ok) {
                nv.state = NodeState::AVAILABLE;
                // Koszt przejscia = minimum po krawedziach wchodzacych
                // (koszty NA KRAWEDZI od konsolidacji 2026-12-08);
                // fallback: pc_cost z transitions (stary format danych).
                int best = t->pc_cost;
                for (const auto& e : data.edges)
                    if (e.to == n.id) best = (std::min)(best, e.pc_cost);
                nv.pc_cost = best;
            } else {
                nv.state = NodeState::BLOCKED;
                nv.missing_pl = t ? miss : std::string("Brak przejscia w danych");
            }
        }
        if (nv.state == NodeState::AVAILABLE) ++v.available_count;
        v.nodes.push_back(std::move(nv));
    }
    return v;
}

// --- Render GDI+ (wzorzec render_focus_panel: fonty/kolory przekazywane z UI,
// brak wlasnych zasobow; klik przez hit_node, zero nowego przeplywu gry) ---

inline constexpr float kNodeW = 150.0f;
inline constexpr float kNodeH = 54.0f;
inline constexpr float kCanvasW = 1250.0f;
inline constexpr float kCanvasH = 520.0f;

inline std::wstring utf8_to_w(const std::string& s) {
    if (s.empty()) return std::wstring();
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(n, L'\0');
    if (n) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), &w[0], n);
    return w;
}

struct TreeStyle {
    const Gdiplus::Font* f_h2 = nullptr;
    const Gdiplus::Font* f_body = nullptr;
    const Gdiplus::Font* f_small = nullptr;
    const Gdiplus::Brush* c_white = nullptr;   // tekst wezla
    const Gdiplus::Brush* c_muted = nullptr;   // legenda, kolumny swiatow
    const Gdiplus::Brush* c_gold = nullptr;    // AKTYWNY
    const Gdiplus::Brush* c_green = nullptr;   // DOSTEPNY + krawedzie do DOSTEPNEGO
    const Gdiplus::Brush* c_red = nullptr;     // akcent braku (tekst ZABLOKOWANY)
    const Gdiplus::Brush* c_panel = nullptr;   // tlo wezla
    const Gdiplus::Pen* p_frame = nullptr;     // ramki (szary)
    const Gdiplus::Pen* p_edge = nullptr;      // krawedzie neutralne (szare)
};

inline Gdiplus::Color status_fill(NodeState st) {
    switch (st) {
        case NodeState::ACTIVE:    return Gdiplus::Color(48, 245, 158, 11);   // zloty, polprzezroczysty
        case NodeState::AVAILABLE: return Gdiplus::Color(40, 16, 185, 129);   // zielony
        default:                   return Gdiplus::Color(28, 255, 255, 255);  // przygaszony
    }
}

inline Gdiplus::Color status_border(NodeState st) {
    switch (st) {
        case NodeState::ACTIVE:    return Gdiplus::Color(255, 245, 158, 11);
        case NodeState::AVAILABLE: return Gdiplus::Color(255, 16, 185, 129);
        default:                   return Gdiplus::Color(160, 100, 116, 139);
    }
}

// Rysuje drzewko w prostokacie (x,y,w,h): skaluje logiczne plotno 1250x520
// (kCanvasW/H) uniformnie i centruje. Legenda + licznik dostepnych + pasek
// dolny (obecny ustroj + legitymizacja). Zadnych stanow zapisywanych.
inline void render_regime_tree(Gdiplus::Graphics& g, const RegimeTreeData& data,
                               const TreeView& view,
                               float x, float y, float w, float h,
                               const TreeStyle& s,
                               const std::string& current_name_pl,
                               int current_legitimacy,
                               int selected_index = -1) {
    const float scale = (std::min)(w / kCanvasW, (h - 60.0f) / kCanvasH);
    const float ox = x + (w - kCanvasW * scale) * 0.5f;
    const float oy = y + 26.0f;
    auto pt = [&](float nx, float ny) { return Gdiplus::PointF(ox + nx * scale, oy + ny * scale); };
    auto sz = [&](float v) { return v * scale; };

    // Naglowki kolumn-swiatow.
    int max_col = 0;
    for (const auto& n : data.nodes) max_col = (std::max)(max_col, n.col);
    for (int c = 0; c <= max_col && c < static_cast<int>(data.columns.size()); ++c) {
        // Srodek kolumny = srednia pozycji jej wezlow (z widoku — layout policzony).
        float sum = 0.0f; int cnt = 0;
        for (const auto& nv : view.nodes)
            if (nv.def && nv.def->col == c) { sum += nv.x + kNodeW * 0.5f; ++cnt; }
        if (!cnt) continue;
        const Gdiplus::PointF cp = pt(sum / static_cast<float>(cnt) - 30.0f, -20.0f);
        g.DrawString(utf8_to_w(data.columns[static_cast<size_t>(c)].second).c_str(), -1,
                     s.f_small, cp, s.c_muted);
    }

    // Krawedzie: strzalka od prawej krawedzi zrodla do lewej celu (tylko
    // sasiednie swiaty — krawedzie z danych sa juz przefiltrowane pod czytelnosc).
    for (const auto& e : data.edges) {
        const NodeView* a = view.find(e.from);
        const NodeView* b = view.find(e.to);
        if (!a || !b) continue;
        const Gdiplus::PointF p0 = pt(a->x + kNodeW, a->y + kNodeH * 0.5f);
        const Gdiplus::PointF p1 = pt(b->x, b->y + kNodeH * 0.5f);
        if (p0.X >= p1.X) continue; // bez strzalek w lewo/na miejscu (czytelnosc mockupu)
        const Gdiplus::Pen* pen = s.p_edge;
        if (a->state == NodeState::ACTIVE && b->state == NodeState::AVAILABLE) pen = nullptr;
        Gdiplus::Pen green(Gdiplus::Color(255, 16, 185, 129));
        green.SetWidth(2.0f);
        g.DrawLine(pen ? pen : &green, p0, p1);
        // Glowka strzalki.
        const Gdiplus::PointF t1(p1.X - sz(8.0f), p1.Y - sz(4.0f));
        const Gdiplus::PointF t2(p1.X - sz(8.0f), p1.Y + sz(4.0f));
        g.DrawLine(pen ? pen : &green, t1, p1);
        g.DrawLine(pen ? pen : &green, t2, p1);
    }

    // Wezly 150x54: nazwa + status obwodka/wypelnienie wg mockupu.
    for (size_t i = 0; i < view.nodes.size(); ++i) {
        const NodeView& nv = view.nodes[i];
        if (!nv.def) continue;
        const Gdiplus::PointF p = pt(nv.x, nv.y);
        Gdiplus::SolidBrush fill(status_fill(nv.state));
        g.FillRectangle(&fill, p.X, p.Y, sz(kNodeW), sz(kNodeH));
        Gdiplus::Pen border(status_border(nv.state), nv.state == NodeState::ACTIVE ? 2.5f : 1.5f);
        if (static_cast<int>(i) == selected_index) border.SetWidth(3.0f);
        g.DrawRectangle(&border, p.X, p.Y, sz(kNodeW), sz(kNodeH));
        const std::wstring name = utf8_to_w(nv.def->name_pl);
        g.DrawString(name.c_str(), -1, s.f_small,
                     Gdiplus::RectF(p.X + sz(6.0f), p.Y + sz(6.0f), sz(kNodeW - 12.0f), sz(kNodeH - 20.0f)),
                     nullptr, s.c_white);
        const wchar_t* st_lbl = nv.state == NodeState::ACTIVE ? L"AKTYWNY"
                              : nv.state == NodeState::AVAILABLE ? L"DOST\u0118PNY" : L"ZABLOKOWANY";
        g.DrawString(st_lbl, -1, s.f_small,
                     Gdiplus::PointF(p.X + sz(6.0f), p.Y + sz(kNodeH - 18.0f)),
                     nv.state == NodeState::ACTIVE ? s.c_gold
                     : nv.state == NodeState::AVAILABLE ? s.c_green : s.c_muted);
    }

    // Legenda stanow + licznik dostepnych (mockup: "Ustroje dostepne: X z 14").
        // Mianownik: total minus biezacy (jesli w ogole jest wezlem drzewka).
        bool cur_in_tree = false;
        for (const auto& nd : data.nodes) if (nd.id == view.current_id) { cur_in_tree = true; break; }
        const int denom = view.total - (cur_in_tree ? 1 : 0);
        const std::wstring legend =
        L"AKTYWNY (zloty) \u2022 DOST\u0118PNY (zielony) \u2022 ZABLOKOWANY (szary)  |  Ustroje dost\u0119pne do przej\u015Bcia: "
        + std::to_wstring(view.available_count) + L" z " + std::to_wstring(denom > 0 ? denom : 0);
    g.DrawString(legend.c_str(), -1, s.f_small,
                 Gdiplus::PointF(x + 8.0f, y + h - 44.0f), s.c_muted);

    // Pasek dolny: obecny ustroj + legitymizacja (KPI jak w modalu kryzysowym).
    const std::wstring bar = L"Obecny ustroj: " + utf8_to_w(current_name_pl)
                           + L"  |  Legitymizacja: " + std::to_wstring(current_legitimacy);
    g.DrawString(bar.c_str(), -1, s.f_body,
                 Gdiplus::PointF(x + 8.0f, y + h - 24.0f), s.c_white);
}

// Hit-test w wspolrzednych prostokata renderowania (te same x,y,w,h co render).
// Zwraca indeks wezla w TreeView albo -1. Klik = wybor sciezki ustroju —
// obsluga po stronie UI (wzorzec ACT_REGIME_PATH, zero nowego przeplywu).
inline int hit_node(const TreeView& view, float x, float y, float w, float h,
                    float mx, float my) {
    const float scale = (std::min)(w / kCanvasW, (h - 60.0f) / kCanvasH);
    const float ox = x + (w - kCanvasW * scale) * 0.5f;
    const float oy = y + 26.0f;
    for (size_t i = 0; i < view.nodes.size(); ++i) {
        const NodeView& nv = view.nodes[i];
        if (!nv.def) continue;
        const float nx = ox + nv.x * scale;
        const float ny = oy + nv.y * scale;
        if (mx >= nx && mx <= nx + kNodeW * scale && my >= ny && my <= ny + kNodeH * scale)
            return static_cast<int>(i);
    }
    return -1;
}

} // namespace d4gse::regimetree
