// D4GSE — WAI-KON: DomesticEventEngine (zdarzenia wewnetrzne panstw, plan v2 A2).
// Dane (typy, wagi, delty, warunki personality) w data\d4gse\domestic_events.json;
// w C++ tylko interpreter (zasada opti 1234: dane zamiast kodu, parsowanie raz).
// Kraj "pelny" = kryterium z danych: top-N panstw po base_pop_m (domyslnie 12;
// lista panstw pelnych byla otwarta w szkicu — kryterium deterministyczne, w danych).
// Krok co ture w ISTNIEJACYM step_world_and_economy (bez nowych petli, opti 4.8);
// kanal komunikatow = diplo_log (istniejacy, cap 12) — limit spamu planu:
// 1 zdarzenie/kraj/cadence_turns (12) wymusza zadkosc wpisow.
#pragma once

#include "d4gse_json.hpp"
#include "d4gse_world.hpp"

#include <algorithm>
#include <cstdint>
#include <map>
#include <ostream>
#include <set>
#include <string>
#include <vector>

namespace d4gse::wai {

struct DomesticEventType {
    std::string id;
    std::string label_pl;
    int weight = 1;
    int rel_min = 0;   // delta relacji z graczem (kolor wg znaku w UI)
    int rel_max = 0;
    int d_stability = 0;   // metryki krajow pelnych (0-100)
    int d_popularity = 0;
    int d_reform = 0;
    std::vector<std::string> personalities; // puste = wszystkie (warunek z danych, Wave 6.4)
};

class DomesticEventEngine {
public:
    struct CountryState {
        int stability = 50;
        int popularity = 50;
        int reform_course = 50;
        int last_event_turn = -1000;
    };

    std::vector<DomesticEventType> types;
    std::map<std::string, CountryState> states;
    std::vector<std::string> full_ids; // cache kroku: id krajow pelnych
    int full_count = 12;
    int cadence_turns = 12; // limit planu: 1 zdarzenie/kraj/12 tur
    bool loaded = false;

    bool data_ok() const { return loaded_; }

    const CountryState* state_of(const std::string& country_id) const {
        const auto it = states.find(country_id);
        return it == states.end() ? nullptr : &it->second;
    }

    bool is_full_country(const std::string& country_id) const {
        return std::find(full_ids.begin(), full_ids.end(), country_id) != full_ids.end();
    }

    bool load_json(const std::string& path) {
        std::string txt;
        if (!jsonutil::read_file(path, txt)) return false;
        types.clear();
        full_count = std::clamp(static_cast<int>(jsonutil::extract_num(txt, "full_countries", 12)), 1, 64);
        cadence_turns = std::clamp(static_cast<int>(jsonutil::extract_num(txt, "cadence_turns", 12)), 2, 240);
        for (const auto& obj : jsonutil::extract_obj_arr(txt, "event_types")) {
            DomesticEventType t;
            t.id = jsonutil::extract_str(obj, "id");
            if (t.id.empty()) continue;
            t.label_pl = jsonutil::extract_str(obj, "label_pl", t.id);
            t.weight = std::max(1, static_cast<int>(jsonutil::extract_num(obj, "weight", 1)));
            t.rel_min = std::clamp(static_cast<int>(jsonutil::extract_num(obj, "rel_min", 0)), -20, 20);
            t.rel_max = std::clamp(static_cast<int>(jsonutil::extract_num(obj, "rel_max", 0)), -20, 20);
            if (t.rel_min > t.rel_max) std::swap(t.rel_min, t.rel_max);
            t.d_stability = std::clamp(static_cast<int>(jsonutil::extract_num(obj, "d_stability", 0)), -25, 25);
            t.d_popularity = std::clamp(static_cast<int>(jsonutil::extract_num(obj, "d_popularity", 0)), -25, 25);
            t.d_reform = std::clamp(static_cast<int>(jsonutil::extract_num(obj, "d_reform", 0)), -25, 25);
            t.personalities = jsonutil::extract_str_arr(obj, "personalities");
            types.push_back(std::move(t));
        }
        loaded_ = !types.empty();
        return loaded_;
    }

    // Krok co ture. world = istniejacy WorldEngine (relacje + diplo_log).
    // Zwraca liczbe wygenerowanych zdarzen (bez status_banner — rutyna, nie alert).
    int step_turn(int turn, d4gse::world::WorldEngine& world) {
        if (!loaded_ || world.countries.empty()) return 0;

        // Kryterium krajow pelnych: top-N po base_pop_m (deterministyczne).
        full_ids.clear();
        {
            std::vector<const d4gse::world::WorldCountry*> sorted;
            for (const auto& c : world.countries) sorted.push_back(&c);
            std::partial_sort(sorted.begin(),
                              sorted.begin() + std::min<size_t>(full_count, sorted.size()),
                              sorted.end(),
                              [](const auto* a, const auto* b) {
                                  if (a->base_pop_m != b->base_pop_m) return a->base_pop_m > b->base_pop_m;
                                  return a->id < b->id;
                              });
            for (size_t i = 0; i < sorted.size() && static_cast<int>(full_ids.size()) < full_count; ++i)
                full_ids.push_back(sorted[i]->id);
        }

        int fired = 0;
        for (const auto& cid : full_ids) {
            // Guard sensi (predeploy 1354): kraj gracza nie generuje zdarzen
            // wewnetrznych — silnik nie losuje np. "Zmiany rzadu" we wlasnym kraju.
            if (cid == d4gse::world::WorldEngine::canonical_country_id(world.active_country_id))
                continue;
            d4gse::world::WorldCountry* c = world.find_country_state(cid);
            if (!c) continue;
            auto& st = states[cid];
            // Limit spamu planu: dokladnie 1 zdarzenie na kraj co cadence_turns;
            // offset z hash id rozprasza kraje w czasie (deterministyczne).
            if (turn - st.last_event_turn < cadence_turns) continue;
            if ((turn + static_cast<int>(d4gse::world::WorldEngine::stable_hash(cid) % 97u)) % cadence_turns != 0) continue;

            // Wybor typu: wazony, warunek personality z danych (degradacja: pusty typ = brak zdarzenia).
            const DomesticEventType* chosen = pick_type(cid, turn, c->personality);
            if (!chosen) continue;

            int delta = chosen->rel_min;
            if (chosen->rel_max > chosen->rel_min)
                delta = chosen->rel_min + static_cast<int>(
                            d4gse::world::WorldEngine::stable_hash(cid + "#" + std::to_string(turn)) %
                            static_cast<uint32_t>(chosen->rel_max - chosen->rel_min + 1));
            c->relations_with_player = std::clamp(c->relations_with_player + delta, -100, 100);
            st.stability = std::clamp(st.stability + chosen->d_stability, 0, 100);
            st.popularity = std::clamp(st.popularity + chosen->d_popularity, 0, 100);
            st.reform_course = std::clamp(st.reform_course + chosen->d_reform, 0, 100);
            st.last_event_turn = turn;
            world.record_diplo_action(turn, chosen->label_pl, c->name_pl, delta);
            ++fired;
        }
        return fired;
    }

    // --- serializacja (append-only; metryki + tura ostatniego zdarzenia) ---
    void save(std::ostream& f) const {
        for (const auto& [id, st] : states)
            f << "wai|" << id << "|" << st.stability << "|" << st.popularity << "|"
              << st.reform_course << "|" << st.last_event_turn << "\n";
    }

    // ln = tresc po prefiksie "wai|". Zwraca true, gdy linia obsluzona.
    bool load_line(const std::string& ln) {
        std::stringstream ss(ln);
        std::string id, s1, s2, s3, s4;
        std::getline(ss, id, '|');
        std::getline(ss, s1, '|');
        std::getline(ss, s2, '|');
        std::getline(ss, s3, '|');
        std::getline(ss, s4, '|');
        if (id.empty() || id.size() > 64) return false;
        CountryState st;
        st.stability = std::clamp(std::atoi(s1.c_str()), 0, 100);
        st.popularity = std::clamp(std::atoi(s2.c_str()), 0, 100);
        st.reform_course = std::clamp(std::atoi(s3.c_str()), 0, 100);
        st.last_event_turn = std::clamp(std::atoi(s4.c_str()), -1000, 1000000);
        states[id] = st;
        return true;
    }

private:
    bool loaded_ = false;

    const DomesticEventType* pick_type(const std::string& cid, int turn, const std::string& personality) const {
        int total = 0;
        for (const auto& t : types) {
            if (!t.personalities.empty() &&
                std::find(t.personalities.begin(), t.personalities.end(), personality) == t.personalities.end())
                continue;
            total += t.weight;
        }
        if (total <= 0) return nullptr;
        uint32_t roll = d4gse::world::WorldEngine::stable_hash(cid + "@" + std::to_string(turn)) % static_cast<uint32_t>(total);
        for (const auto& t : types) {
            if (!t.personalities.empty() &&
                std::find(t.personalities.begin(), t.personalities.end(), personality) == t.personalities.end())
                continue;
            if (roll < static_cast<uint32_t>(t.weight)) return &t;
            roll -= static_cast<uint32_t>(t.weight);
        }
        return nullptr;
    }
};

} // namespace d4gse::wai
