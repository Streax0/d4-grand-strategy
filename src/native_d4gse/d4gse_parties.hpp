#pragma once
// PARTIE 4+ (wariant C, etapy E2-E4) — czysta logika, testowalna bez gry.
// Stale pochodza wylacznie z data\d4gse\parties.json; progi THIRD_PARTY_* i
// PARTY_OPPORTUNISM_* czytane na zywo z pol SIM_PartyManager przez overlay
// (dekompilat: SIM_RandomNeuron.cpp FUN_00618050/FUN_00619650/FUN_00619350,
// SIM_LoadGame.cpp thresh_opp/thresh_high/thresh_low, GUI_VotingIntentions.cpp).
// Zasada opti (2026-12-06-1234): parsowanie raz przy load, runtime czyta struktury.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "d4gse_json.hpp"

namespace d4gse::parties {

// Limit SSO MSVC 2012 std::string gry (bufor inline 15 znakow + '\0').
constexpr size_t MAX_GUI_NAME = 15;
constexpr int MIN_PARTIES = 3;
constexpr int MAX_PARTIES_CAP = 12;

// B1 (review opti 2033): wskazniki wektora partii po grow. End MUSI wskazywac
// na nowy bufor (nb + count*4), nie na zwolniony stary — inaczej push trafia
// w freed pamiec, a end wychodzi poza nowa alokacje.
struct VecGrowResult { uint32_t vb; uint32_t ve; uint32_t vc; };
inline VecGrowResult grow_vector_ptrs(uint32_t nb, uint32_t count, uint32_t grow_elems) {
    VecGrowResult r;
    r.vb = nb;
    r.ve = nb + count * 4;
    r.vc = nb + grow_elems * 4;
    return r;
}

struct ExtraPartyDef {
    std::string name;              // max 15 znakow (SSO std::string gry)
    int32_t color_r = 0, color_g = 0, color_b = 0;
    int32_t type = 1;              // 1 = opozycja (pole SIM_Party +0x58)
};

struct PartiesConfig {
    bool enabled = false;
    int max_parties = MIN_PARTIES;
    std::vector<ExtraPartyDef> defs;
};

inline PartiesConfig parse_parties_json(const std::string& txt) {
    PartiesConfig cfg;
    cfg.enabled = jsonutil::extract_num(txt, "enabled", 0.0f) > 0.5f;
    cfg.max_parties = std::clamp(
        static_cast<int>(jsonutil::extract_num(txt, "max_parties", static_cast<float>(MIN_PARTIES))),
        MIN_PARTIES, MAX_PARTIES_CAP);
    for (const auto& obj : jsonutil::extract_obj_arr(txt, "parties")) {
        ExtraPartyDef def;
        def.name = jsonutil::extract_str(obj, "name");
        if (def.name.size() > MAX_GUI_NAME) def.name.resize(MAX_GUI_NAME);
        def.color_r = static_cast<int32_t>(jsonutil::extract_num(obj, "color_r", 128.0f));
        def.color_g = static_cast<int32_t>(jsonutil::extract_num(obj, "color_g", 128.0f));
        def.color_b = static_cast<int32_t>(jsonutil::extract_num(obj, "color_b", 128.0f));
        def.type = static_cast<int32_t>(jsonutil::extract_num(obj, "type", 1.0f));
        if (!def.name.empty()) cfg.defs.push_back(std::move(def));
    }
    return cfg;
}

// Jeden krok licznika oportunizmu — odtwarza natywny branch "count < 3"
// FUN_00619650: cel = (avg - center)*limit + center, ruch max |step|/ture.
inline float opportunism_step(float meter, float avg_happiness,
                              float center, float limit, float step) {
    if (step <= 0.0f) step = 0.01f; // partia ochronna: nieblokujacy krok domyslny
    const float target = (avg_happiness - center) * limit + center;
    float delta = target - meter;
    if (delta > step) delta = step;
    else if (delta < -step) delta = -step;
    return std::clamp(meter + delta, 0.0f, 1.0f);
}

// Spawn tylko dla count >= 3 (ponizej liczy natywny kod gry), z capem z danych
// i po przekroczeniu progu wysokiego odczytanego z SIM_PartyManager +0x20.
inline bool should_spawn(int party_count, int max_parties, float meter, float threshold_high) {
    return party_count >= MIN_PARTIES && party_count < max_parties && meter >= threshold_high;
}

// Indeks definicji dla partii o indeksie count (0-based definicje od 4. partii).
inline int def_index_for_count(int party_count) { return party_count - MIN_PARTIES; }

// E4: rekord linii "mpar|" (name|color_r|color_g|color_b|type|turn).
inline std::string spawn_record_line(const ExtraPartyDef& def, int turn) {
    return def.name + "|" + std::to_string(def.color_r) + "|" + std::to_string(def.color_g) +
           "|" + std::to_string(def.color_b) + "|" + std::to_string(def.type) + "|" +
           std::to_string(turn);
}

// Parsowanie rekordu mpar| (loader tolerancyjny: zly rekord -> false).
inline bool parse_spawn_record(const std::string& rec, ExtraPartyDef& out, int& turn) {
    // name|color_r|color_g|color_b|type|turn
    size_t p1 = rec.find('|');
    if (p1 == std::string::npos || p1 == 0 || p1 > MAX_GUI_NAME) return false;
    size_t p2 = rec.find('|', p1 + 1);
    size_t p3 = rec.find('|', p2 + 1);
    size_t p4 = rec.find('|', p3 + 1);
    size_t p5 = rec.find('|', p4 + 1);
    if (p2 == std::string::npos || p3 == std::string::npos ||
        p4 == std::string::npos || p5 == std::string::npos) return false;
    out.name = rec.substr(0, p1);
    out.color_r = std::atoi(rec.substr(p1 + 1, p2 - p1 - 1).c_str());
    out.color_g = std::atoi(rec.substr(p2 + 1, p3 - p2 - 1).c_str());
    out.color_b = std::atoi(rec.substr(p3 + 1, p4 - p3 - 1).c_str());
    out.type = std::atoi(rec.substr(p4 + 1, p5 - p4 - 1).c_str());
    turn = std::atoi(rec.substr(p5 + 1).c_str());
    return true;
}

} // namespace d4gse::parties
