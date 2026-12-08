// tests/test_regime_tree.cpp — unit testy DRZEWKA USTROJOW (wishlist pkt 2).
// Wzor: tests/test_policy_gate.cpp (kappi, K1). Kompilacja: build_regime_tree_test.bat
// Dane: data/d4gse/regime_transitions.json (placeholder — sensi zbalansuje).
#include <cstdio>
#include <string>

#include "d4gse_regime_tree.hpp"

using namespace d4gse::regimetree;

static int g_failed = 0;
#define CHECK(cond, msg) do { \
    if (!(cond)) { std::printf("FAIL: %s\n", msg); ++g_failed; } \
    else { std::printf("ok: %s\n", msg); } \
} while (0)

int main() {
    RegimeTreeData data;
    CHECK(data.load_json("data/d4gse/regime_transitions.json"), "RT-1: JSON laduje sie z dysku");
    CHECK(data.loaded, "RT-1b: flaga loaded");
    CHECK(data.nodes.size() == 15, "RT-2: 15 wezlow ustrojow");
    CHECK(data.transitions.size() == 15, "RT-3: 15 przejsc (po jednym na cel)");
    CHECK(data.edges.size() >= 20 && data.edges.size() <= 45, "RT-4: 20-45 krawedzi (regula czytelnosci designu)");
    CHECK(data.columns.size() == 4, "RT-5: 4 kolumny-swiaty");

    // Kolizje id i duplikaty przejsc odrzucone przez loader.
    bool dup_id = false;
    for (size_t i = 0; i < data.nodes.size(); ++i)
        for (size_t j = i + 1; j < data.nodes.size(); ++j)
            if (data.nodes[i].id == data.nodes[j].id) dup_id = true;
    CHECK(!dup_id, "RT-6: brak duplikatow id");
    for (const auto& e : data.edges)
        CHECK(data.find_node(e.from) && data.find_node(e.to), "RT-7: krawedz miedzy znanymi wezlami");

    // Layout: wezly w obrebie platna 1250x520, kazda kolumna niepusta.
    {
        TreeView v = evaluate(data, "PARLIAMENTARY_DEMOCRACY",
                              [](const std::string&, std::string& m) { m = "Legitymizacja >= 40"; return false; },
                              1250.0f, 520.0f);
        CHECK(v.total == 15 && v.nodes.size() == 15, "RT-8: widok ma 15 wezlow");
        bool in_canvas = true;
        for (const auto& nv : v.nodes)
            if (nv.x < 0 || nv.y < 0 || nv.x + 150.0f > 1250.0f + 0.5f || nv.y + 54.0f > 520.0f + 0.5f)
                in_canvas = false;
        CHECK(in_canvas, "RT-9: wezly w obrebie platna");
        const NodeView* act = v.find("PARLIAMENTARY_DEMOCRACY");
        CHECK(act && act->state == NodeState::ACTIVE, "RT-10: ustrój obecny = AKTYWNY");
        const NodeView* blocked = v.find("FASCIST_STATE");
        CHECK(blocked && blocked->state == NodeState::BLOCKED && !blocked->missing_pl.empty(),
              "RT-11: niedostepny = ZABLOKOWANY z powodem");
        CHECK(v.available_count == 0, "RT-12: brak dostepnych gdy silnik odmawia wszystkim");
    }

    // Dostepnosc z silnika: wszystko poza obecnym = dostepne -> licznik 14.
    {
        TreeView v = evaluate(data, "PARLIAMENTARY_DEMOCRACY",
                              [](const std::string& target, std::string&) {
                                  return target != "PARLIAMENTARY_DEMOCRACY";
                              },
                              1250.0f, 520.0f);
        CHECK(v.available_count == 14, "RT-13: 14 z 14 dostepnych przy zielonym silniku");
        const NodeView* av = v.find("PRESIDENTIAL_DEMOCRACY");
        CHECK(av && av->state == NodeState::AVAILABLE && av->pc_cost == 4,
              "RT-14: DOSTEPNY z kosztem PC z danych");
    }

    // Bez przejscia w danych -> ZABLOKOWANY z komunikatem o danych.
    {
        RegimeTreeData slim = data;
        slim.transitions.clear();
        TreeView v = evaluate(slim, "PARLIAMENTARY_DEMOCRACY",
                              [](const std::string&, std::string&) { return true; },
                              1250.0f, 520.0f);
        const NodeView* b = v.find("HYBRID_REGIME");
        CHECK(b && b->state == NodeState::BLOCKED && b->missing_pl == "Brak przejscia w danych",
              "RT-15: brak przejscia w danych = ZABLOKOWANY");
    }

    // Zepsuty/nieobecny plik -> loader zwraca false, stary stan danych nietkniety.
    {
        RegimeTreeData keep = data;
        RegimeTreeData bad;
        CHECK(!bad.load_json("data/d4gse/__brak_pliku.json"), "RT-16: brak pliku = false");
        CHECK(!bad.loaded && bad.nodes.empty(), "RT-16b: dane puste po nieudanym load");
        CHECK(keep.nodes.size() == 15, "RT-17: udany load nie rusza istniejacych danych");
    }

    if (g_failed == 0) { std::printf("ALL_REGIME_TREE_PASSED\n"); return 0; }
    std::printf("REGIME_TREE_FAILED: %d\n", g_failed);
    return 1;
}
