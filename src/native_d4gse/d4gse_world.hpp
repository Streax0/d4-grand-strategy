#pragma once
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "d4gse_json.hpp"

namespace d4gse::world {

enum class RegionProjectType {
    NONE = -1,
    RAIL_CORRIDOR = 0,
    POWER_GRID = 1,
    INDUSTRIAL_HUB = 2,
    TECH_PARK = 3,
    PORT_LOGISTICS = 4,
    LOCAL_BUDGET_GRANT = 5,
};

struct Region {
    std::string id;
    std::string name_pl;
    std::string core_country_id;
    std::string owner_country_id;
    std::string controller_country_id;
    bool is_occupied = false;
    // W2 (sensi H1 war. 4): region okupowany ZINTEGROWANY (compliance >= prog)
    // nie liczy sie do occupied_pop_m (most M6) ani do oporu okupacji.
    bool occupied_integrated = false;
    int senate_zone = 0; // 0=C, 1=N, 2=S, 3=E, 4=W

    float population_m = 5.0f;
    int base_output = 55;     // 0..100
    int current_output = 55;  // computed with infra/occupation/unrest
    int unrest = 8;           // 0..100
    // MAP-GS fala B: aktywny kryzys regionalny (typ = id z crises.json).
    // Puste pole + 0 tur = brak kryzysu; serializacja osobnymi liniami "crisis|".
    std::string crisis_type;
    int crisis_turns_left = 0;
    int autonomy = 15;        // 0..100
    int strategic_value = 5;  // 1..10

    int infra_roads = 55;
    int infra_rail = 50;
    int infra_power = 55;
    int infra_ports = 30;
    std::array<int, 4> resources = {35, 35, 35, 35}; // RareEarths, GasOil, Lithium, Semis

    int active_project = -1; // RegionProjectType
    int project_turns_left = 0;
    int local_budget = 100; // 0..100 local allocation points

    std::vector<std::pair<float, float>> poly;
    std::vector<std::vector<std::pair<float, float>>> poly_parts;
    float cx = 0.5f;
    float cy = 0.5f;

    int avg_infra() const {
        return (infra_roads + infra_rail + infra_power + infra_ports) / 4;
    }

    int citizen_support() const {
        return std::clamp(50 + (current_output - 50) / 2 + (autonomy - 30) / 3 - unrest / 2, 0, 100);
    }

    void compute_centroid() {
        if (poly.empty()) { cx = 0.5f; cy = 0.5f; return; }
        float sx = 0.0f, sy = 0.0f;
        for (const auto& pt : poly) { sx += pt.first; sy += pt.second; }
        cx = sx / static_cast<float>(poly.size());
        cy = sy / static_cast<float>(poly.size());
    }
};

// MAP-GS fala B (design 1245 sekcja 1.3): definicja kryzysu regionalnego
// z data\d4gse\crises.json. Dane, nie logika: wagi/progi do strojenia.
struct CrisisDef {
    std::string id;
    std::string label_pl;
    std::string desc_pl;
    int weight = 10;            // waga losowania typu
    int min_turns = 2;          // czas trwania w kwartalach
    int max_turns = 5;
    int readiness_req = 35;     // prog gotowosci dla przyszlej interwencji (fala C+)
    int unrest_on_resolve = 8;  // unrest po rozstrzygnieciu uplywem czasu
};

// EN-1 (B17): krawedz grafu sasiedztwa regionow (region_adjacency.json,
// generator offline tools/generate_region_adjacency.py). Nieskierowana;
// type land|sea czytany z danych; front_multiplier rowniez z danych
// (edge_types.sea.front_multiplier) — zero stalych liczbowych w kodzie.
struct RegionEdge {
    std::string a;           // id regionu (kanoniczne id z world_regions.json)
    std::string b;
    bool sea = false;        // land = false
    float gap_km = 0.0f;     // szczelina edge-to-edge (0 = wspolna granica)
    float front_multiplier = 1.0f; // waga frontu dla EN-2 (sea = 0.5 z danych)
};

// WOJ-1 KON (plan 2010 T2.2): MINIMALNY KONTRAKT UI — kotwica dla silnika
// wojny (vappi, ACT 230-234, d4gse_war.hpp). UI (kappi, ACT 225) czyta tylko
// ten struct: baner na mapie, fronty, status w inspektorze. Silnik wypelnia
// wars w stepie i czysci stan przy koncu wojny; save = linie "war|" (append).
struct WarState {
    std::string a;           // id kanoniczne strony A
    std::string b;           // id kanoniczne strony B
    int start_turn = 0;      // tura wypowiedzenia (tura=kwartal)
    std::string casus_id;    // id casus belli (crises.json / war_rules.json)
    uint8_t state = 0;       // 0 = aktywna; UI pomija != 0
};

// Wave 6.1: typy traktatow i zdarzenia cyklu zycia (wygasniecie/odnowienie).
enum class TreatyType : int {
    NONE = 0,
    TRADE = 1,
    NON_AGGRESSION = 2,
    ALLIANCE = 3,
    DEFENSIVE_PACT = 4,
};

struct TreatyEvent {
    enum class Kind { EXPIRED, RENEWED };
    Kind kind = Kind::EXPIRED;
    std::string country_id;
    std::string country_name;
    int type = 0;
};

// Wave 6.1: relacja dwustronna miedzy dwoma panstwami AI (macierz).
struct DiplomaticRelation {
    int relations = 0;            // -100..+100
    int influence_a_on_b = 0;     // 0..100
    int influence_b_on_a = 0;     // 0..100
    uint64_t last_interaction_turn = 0;
};

// Wave 6.4: odpowiedz AI na oferte traktatu (macierz decyzyjna z planu 6.7.3).
enum class AIResponse { REJECT = 0, COUNTER = 1, ACCEPT = 2 };

struct DiplomaticDecision {
    int turn = 0;
    std::string target_id;
    std::string action;   // poprawa/sankcje/sojusz/zerwanie/utrzymanie
    int score = 0;        // 0..100 z macierzy decyzyjnej
};

struct WorldCountry {
    std::string id;
    std::string name_pl;
    std::string iso3;
    std::string continent;
    uint8_t r = 96, g = 165, b = 250;
    float base_pop_m = 20.0f;
    float base_gdp_b = 400.0f;
    std::string base_regime = "PARLIAMENTARY_DEMOCRACY";
    int relations_with_player = 15; // -100..+100
    int influence_with_player = 0; // 0..100
    bool trade_agreement = false;
    bool non_aggression_pact = false;
    bool alliance = false;
    bool defensive_pact = false;
    bool sanctioned_by_player = false;
    int trade_turns_remaining = 0;
    int non_aggression_turns_remaining = 0;
    int alliance_turns_remaining = 0;
    int defensive_pact_turns_remaining = 0;
    int sanctions_turns_remaining = 0;
    // Wave 6.1: auto-odnawianie traktatu. 0=nie, 1=tak, 2=oczekuje na ocene AI.
    uint8_t trade_auto_renew = 0;
    uint8_t non_aggression_auto_renew = 0;
    uint8_t alliance_auto_renew = 0;
    uint8_t defensive_pact_auto_renew = 0;
    int negotiation_stage = 0; // 0=none, 1=counteroffer pending
    int negotiation_treaty = 0; // 1=trade, 2=non-aggression, 3=alliance, 4=defensive pact
    int negotiation_duration = 0;
    int negotiation_aid_cost = 0;
    bool campaign_available = true;
    // Wave 6.4: profil dyplomatyczny AI (Aggressive/Cooperative/Isolationist/Opportunist).
    std::string personality;
    int ai_last_decision_turn = 0;
    std::vector<DiplomaticDecision> decision_history;
    float local_aspect = 1.35f;
    std::vector<std::pair<float, float>> world_poly;
    std::vector<std::vector<std::pair<float, float>>> world_poly_parts;
    float cx = 0.5f;
    float cy = 0.5f;

    // MAP-DIP F-B: probki trendu relacji per kraj (ring 40). Buduje sie w
    // sesji; NIE jest serializowane — stary save dziala bez zmian.
    std::vector<int> relation_trend;

    // MAP-GS A4 (fala A): score wplywu gracza 0-100 i rozbicie na skladniki.
    // Liczone raz na ture w WorldEngine::step_influence_scores (nigdy przy
    // rysowaniu); -1 = jeszcze nie policzony w tej sesji. Tylko score trafia
    // do save'a (dopisek na koncu linii wcountry|); breakdown odtwarzany.
    int infl_score = -1;
    int infl_rel = 0;
    int infl_treaties = 0;
    int infl_aid = 0;
    int infl_orgs = 0;

    void record_relation_sample() {
        relation_trend.push_back(std::clamp(relations_with_player, -100, 100));
        if (relation_trend.size() > 40) relation_trend.erase(relation_trend.begin());
    }

    void compute_centroid() {
        if (world_poly.empty()) { cx = 0.5f; cy = 0.5f; return; }
        float sx = 0.0f, sy = 0.0f;
        for (const auto& pt : world_poly) { sx += pt.first; sy += pt.second; }
        cx = sx / static_cast<float>(world_poly.size());
        cy = sy / static_cast<float>(world_poly.size());
    }
};

struct RegionalEconomyDelta {
    float total_pop_m = 0.0f;
    float effective_output_avg = 55.0f;
    float avg_infra = 50.0f;
    std::array<int, 4> resource_avgs = {40, 40, 40, 40};
    float security_cost_pct = 0.0f;
    float unrest_avg = 0.0f;
    int owned_regions = 0;
    int occupied_regions = 0;
    // Przeglad sensi: opor okupacji mierzony ludnoscia, nie instytucjami —
    // srednia unrest okupowanych regionow wazona populacja (0..100).
    float occupied_resistance = 0.0f;
    float occupied_pop_m = 0.0f;
    std::array<float, 5> senate_zone_weights = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
};

// P4H.2: zakonczony projekt regionalny przekazany do natywnego zapisu w RAM gry.
struct RegionProjectEvent {
    int region_index = -1;
    std::string region_name;
    int project_type = -1; // RegionProjectType
};

// Plan 6.4.3: samodzielne pakiety pomocy z budzetu (przeglad sensi: wczesniej
// aid istnial tylko jako koszt kontroferty). Efekty co ture w advance_aid_packages.
enum class AidType { HUMANITARIAN = 0, ECONOMIC = 1, MILITARY = 2 };

struct AidPackage {
    AidType type = AidType::HUMANITARIAN;
    std::string donor;
    std::string recipient;
    float amount_b = 0.0f;   // mld, skala wartosci pakietu
    int duration_turns = 1;
    int turns_remaining = 0;
    std::string purpose;
};

class WorldEngine {
public:
    bool diplomacy_seeded = false;

    // Wave 6.4: dedykowany most neuronowy dyplomacji (zamiast courts.pending_neuron_effects).
    std::vector<std::pair<std::string, float>> pending_diplomacy_neuron_effects;

    std::vector<std::pair<std::string, float>> drain_diplomacy_neuron_effects() {
        std::vector<std::pair<std::string, float>> out;
        out.swap(pending_diplomacy_neuron_effects);
        return out;
    }

    // P4H.2: kolejka zakonczonych projektow regionalnych (odbiornik: natywny overlay).
    std::vector<RegionProjectEvent> pending_project_events;

    // Plan 6.4.3: aktywne pakiety pomocy (kopia na save w liniach "aid|").
    std::vector<AidPackage> aid_packages;

    // Plan 6.4.3: dobór typu pomocy z kontekstu relacji — sojusznik dostaje
    // wsparcie wojskowe, partner handlowy gospodarcze, reszta humanitarne.
    static AidType choose_aid_type(const WorldCountry& c) {
        if (c.alliance || c.defensive_pact) return AidType::MILITARY;
        if (c.trade_agreement) return AidType::ECONOMIC;
        return AidType::HUMANITARIAN;
    }

    static const char* aid_type_name(AidType t) {
        switch (t) {
            case AidType::ECONOMIC: return "gospodarczy";
            case AidType::MILITARY: return "wojskowy";
            default: return "humanitarny";
        }
    }

    // Skala pakietu: relacje i wplywy celu okreslaja wartosc (mld). Budzet placi
    // wlasny procent (wywolujacy: economy.apply_one_off_spend_pct).
    static float aid_amount_b(const WorldCountry& c, AidType t) {
        const float base = 2.0f + static_cast<float>(std::clamp(c.relations_with_player, 0, 100)) * 0.06f
                         + static_cast<float>(c.influence_with_player) * 0.02f;
        const float mult = t == AidType::MILITARY ? 1.4f : (t == AidType::ECONOMIC ? 1.2f : 1.0f);
        return std::clamp(base * mult, 1.0f, 20.0f);
    }

    // Jednorazowe obciazenie budzetu w pkt bilansu za pakiet (1.0 pkt ~ 1% PKB scale modu).
    static float aid_budget_cost_pct(AidType t) {
        switch (t) {
            case AidType::ECONOMIC: return 1.0f;
            case AidType::MILITARY: return 1.2f;
            default: return 0.6f;
        }
    }

    bool has_active_aid(const std::string& raw_id) const {
        const std::string id = canonical_country_id(raw_id);
        for (const auto& ap : aid_packages)
            if (ap.recipient == id && ap.turns_remaining > 0) return true;
        return false;
    }

    bool launch_aid_package(const std::string& raw_id, std::string& out_msg, AidType* out_type = nullptr) {
        const std::string id = canonical_country_id(raw_id);
        for (const auto& ap : aid_packages) {
            if (ap.recipient == id && ap.turns_remaining > 0) {
                out_msg = "Pakiet pomocy dla tego kraju juz jest w drodze.";
                return false;
            }
        }
        WorldCountry* target = find_country_state(id);
        if (!target) {
            out_msg = "Nieznany kraj.";
            return false;
        }
        AidPackage ap;
        ap.type = choose_aid_type(*target);
        if (out_type) *out_type = ap.type;
        ap.donor = active_country_id.empty() ? "gracz" : active_country_id;
        ap.recipient = id;
        ap.amount_b = aid_amount_b(*target, ap.type);
        ap.duration_turns = ap.type == AidType::HUMANITARIAN ? 3 : 4;
        ap.turns_remaining = ap.duration_turns;
        ap.purpose = std::string("pakiet ") + aid_type_name(ap.type);
        aid_packages.push_back(ap);
        out_msg = "Wyslano pakiet pomocy (" + std::string(aid_type_name(ap.type)) + ", " +
                  std::to_string(ap.amount_b).substr(0, 4) + " mld) do " + target->name_pl +
                  "; budzet -" + std::to_string(aid_budget_cost_pct(ap.type)).substr(0, 3) +
                  " pkt bilansu, relacje rosna co ture.";
        return true;
    }

    // Co ture: relacje +2 od aktywnych pakietow, premia koncowa wg typu
    // (humanitarny +2, gospodarczy +4, wojskowy +6 — plan 6.4.3).
    std::vector<std::string> advance_aid_packages() {
        std::vector<std::string> events;
        for (auto& ap : aid_packages) {
            if (ap.turns_remaining <= 0) continue;
            int final_bonus = 0;
            switch (ap.type) {
                case AidType::ECONOMIC: final_bonus = 4; break;
                case AidType::MILITARY: final_bonus = 6; break;
                default: final_bonus = 2; break;
            }
            auto apply = [&](std::vector<WorldCountry>& list) {
                for (auto& c : list) {
                    if (c.id != ap.recipient) continue;
                    c.relations_with_player = std::clamp(c.relations_with_player + 2, -100, 100);
                    if (ap.turns_remaining == 1)
                        c.relations_with_player = std::clamp(c.relations_with_player + final_bonus, -100, 100);
                    c.record_relation_sample();
                }
            };
            apply(countries);
            apply(map_countries);
            --ap.turns_remaining;
            if (ap.turns_remaining == 0)
                events.push_back("Pakiet pomocy (" + ap.purpose + ") wypelnil sie dla " + ap.recipient +
                                 "; relacje +" + std::to_string(2 * ap.duration_turns + final_bonus) + " lacznie.");
        }
        aid_packages.erase(std::remove_if(aid_packages.begin(), aid_packages.end(),
                              [](const AidPackage& ap) { return ap.turns_remaining <= 0; }),
                           aid_packages.end());
        return events;
    }

    std::vector<RegionProjectEvent> drain_completed_project_events() {
        std::vector<RegionProjectEvent> out;
        out.swap(pending_project_events);
        return out;
    }

    // P4H.2: efekty neuronowe zakonczonego projektu (nazwy neuronow zweryfikowane w grze).
    static void project_completion_neuron_effects(int project_type,
                                                  std::vector<std::pair<std::string, float>>& out) {
        switch (static_cast<RegionProjectType>(project_type)) {
            case RegionProjectType::RAIL_CORRIDOR:
                out.push_back({"InternationalTrade", +0.010f});
                out.push_back({"GDP", +0.005f});
                break;
            case RegionProjectType::POWER_GRID:
                out.push_back({"GDP", +0.005f});
                out.push_back({"EnergyEfficiency", +0.010f});
                break;
            case RegionProjectType::INDUSTRIAL_HUB:
                out.push_back({"GDP", +0.008f});
                out.push_back({"Unemployment", -0.006f});
                break;
            case RegionProjectType::TECH_PARK:
                out.push_back({"GDP", +0.006f});
                out.push_back({"Technology", +0.010f});
                break;
            case RegionProjectType::PORT_LOGISTICS:
                out.push_back({"InternationalTrade", +0.008f});
                out.push_back({"GDP", +0.004f});
                break;
            default:
                break;
        }
    }

    // P5H.1: periodyczne efekty neuronowe agregatow mapy. Nazwy neuronow
    // zweryfikowane w data/simulation/simulation.csv — nie ma neuronow
    // "PublicOrder"/"Infrastructure", dlatego:
    //   produkcja regionalna -> GDP,
    //   niepokoje regionalne -> CrimeRate (+) i Stability (-),
    //   infrastruktura regionalna -> InternetSpeed (+, proxy infrastruktury).
    static void regional_turn_neuron_effects(const RegionalEconomyDelta& d,
                                             std::vector<std::pair<std::string, float>>& out) {
        if (d.owned_regions <= 0) return;
        const float out_delta = std::clamp((d.effective_output_avg - 55.0f) / 55.0f, -1.0f, 1.0f) * 0.0015f;
        if (std::fabs(out_delta) > 0.0001f) out.push_back({"GDP", out_delta});
        if (d.unrest_avg > 35.0f) {
            const float u = std::min(1.0f, (d.unrest_avg - 35.0f) / 65.0f);
            out.push_back({"CrimeRate", +0.004f * u});
            out.push_back({"Stability", -0.003f * u});
        }
        const float infra_delta = std::clamp((d.avg_infra - 50.0f) / 50.0f, -1.0f, 1.0f) * 0.002f;
        if (std::fabs(infra_delta) > 0.0001f) out.push_back({"InternetSpeed", infra_delta});
    }

    // Inicjalizacja dyplomacji z neuronu ForeignRelations z zycia gry
    void seed_diplomacy_from_foreign_relations(float fr_norm) {
        if (diplomacy_seeded) return;
        diplomacy_seeded = true;
        const int base = std::clamp(static_cast<int>(std::lround(-40 + fr_norm * 90.0f)), -40, 50);
        auto* list = map_countries.empty() ? &countries : &map_countries;
        for (auto& wc : *list) {
            if (wc.relations_with_player == 15)
                wc.relations_with_player = std::clamp(base + static_cast<int>(wc.id.size() % 7) - 3, -100, 100);
            wc.record_relation_sample();
        }
    }

public:
    std::string active_country_id = "poland";
    std::vector<WorldCountry> countries;
    std::vector<WorldCountry> map_countries;
    std::vector<Region> regions;
    // P3 (perf): indeks id->indeks regionu na czas deserializacji save'a.
    // Budowany leniwie w deserialize_line; uniewazniany przy przebudowie
    // struktury regions (clear / load_world_json).
    std::unordered_map<std::string, size_t> region_index_by_id;
    bool region_index_valid = false;
    std::string last_territorial_log;
    std::string last_crisis_log; // MAP-GS fala B: ostatnie zdarzenie kryzysowe (log MAPA)
    bool loaded_from_json = false;
    // MAP-GS fala B: definicje kryzysow regionalnych (crises.json, load raz).
    std::vector<CrisisDef> crisis_defs;
    bool crises_loaded = false;
    // WOJ-1 KON: aktywne wojny (kontrakt WarState; silnik wojny wypelnia).
    std::vector<WarState> wars;

    // Wave 6.2: log dzialan dyplomatycznych gracza (cap 12, najnowsze na przodzie)
    // i probek srednich relacji na ture (cap 40) dla zakladki DYPLOMACJA.
    struct DiploLogEntry {
        int turn = 0;
        std::string action_pl;
        std::string country_pl;
        int relation_delta = 0;
    };
    std::vector<DiploLogEntry> diplo_log;
    std::vector<int> relations_trend;
    // Wave 6.1: macierz relacji dwustronnych panstw AI (klucz = para posortowana).
    std::map<std::pair<std::string, std::string>, DiplomaticRelation> relation_matrix;
    int world_tick = 0; // P5H.3: licznik tur mapy (pacing ruchu oporu)

    void record_diplo_action(int turn, const std::string& action_pl,
                             const std::string& country_pl, int relation_delta) {
        diplo_log.insert(diplo_log.begin(), DiploLogEntry{turn, action_pl, country_pl, relation_delta});
        if (diplo_log.size() > 12) diplo_log.resize(12);
    }

    void record_relations_trend(int average_relations) {
        if (!relations_trend.empty() && relations_trend.back() == average_relations &&
            relations_trend.size() >= 2 && relations_trend[relations_trend.size() - 2] == average_relations &&
            relations_trend.size() >= 40)
            return; // plaska linia i pelny bufor: nie dokladaj kolejnej identycznej probki
        relations_trend.push_back(std::clamp(average_relations, -100, 100));
        if (relations_trend.size() > 40) relations_trend.erase(relations_trend.begin());
    }

    // MAP-GS A4 (fala A): score wplywu gracza per kraj — agregacja istniejacych
    // pol (relacje, traktaty, aktywne pakiety pomocy, wspolne organizacje).
    // Wagi: stalowe (plan v2 A4 — wagi niesprecyzowane; inspektor pokazuje
    // wartosci skladnikow, nie wzoru). Liczone RAZ na ture z hooka tury;
    // rysowanie czyta gotowe liczby (design MAP-GS pkt 0.4).
    // org_member_lists: listy czlonkow organizacji z OrgEngine; player_id:
    // kraj gracza (kanonizowany wewnatrz).
    static constexpr float kInflWRel = 0.40f;
    static constexpr float kInflWTreaty = 0.25f;
    static constexpr float kInflWAid = 0.15f;
    static constexpr float kInflWOrg = 0.20f;

    void step_influence_scores(const std::vector<std::vector<std::string>>& org_member_lists,
                               const std::string& player_id) {
        const std::string own = canonical_country_id(player_id);
        for (auto* list : {&map_countries, &countries}) {
            for (auto& wc : *list) {
                // Relacje -100..+100 -> 0..100.
                wc.infl_rel = (std::clamp(wc.relations_with_player, -100, 100) + 100) / 2;
                // Traktaty: T/N/S/O — wagi stale, suma ograniczona do 100.
                const int treaty_pts = (wc.trade_agreement ? 12 : 0) +
                                       (wc.non_aggression_pact ? 14 : 0) +
                                       (wc.alliance ? 24 : 0) +
                                       (wc.defensive_pact ? 28 : 0);
                wc.infl_treaties = std::min(100, treaty_pts);
                // Pomoc: aktywne pakiety do tego kraju (odbiorca po id kanonicznym).
                const std::string nid = canonical_country_id(wc.id);
                int aid_pkgs = 0;
                for (const auto& ap : aid_packages)
                    if (ap.turns_remaining > 0 && canonical_country_id(ap.recipient) == nid) ++aid_pkgs;
                wc.infl_aid = std::min(100, 30 * aid_pkgs);
                // Organizacje: wspolne czlonkostwa z krajem gracza.
                if (nid == own) {
                    wc.infl_orgs = 0;
                    wc.infl_rel = 100; // wlasny kraj: pelne relacje (wzor nie mial celu)
                    wc.infl_treaties = 100;
                    wc.infl_aid = 100;
                } else {
                    int shared = 0;
                    for (const auto& members : org_member_lists) {
                        const bool a = std::find(members.begin(), members.end(), nid) != members.end();
                        const bool b = std::find(members.begin(), members.end(), own) != members.end();
                        if (a && b) ++shared;
                    }
                    wc.infl_orgs = std::min(100, 25 * shared);
                }
                const float total = kInflWRel * wc.infl_rel + kInflWTreaty * wc.infl_treaties +
                                    kInflWAid * wc.infl_aid + kInflWOrg * wc.infl_orgs;
                wc.infl_score = std::clamp(static_cast<int>(std::lround(total)), 0, 100);
            }
        }
    }

    // MAP-GS fala B (design 1245 sekcja 1.3): kryzysy regionalne.
    // Konfiguracja z data\d4gse\crises.json wczytywana raz przy starcie sesji
    // (hook tury); runtime czyta struktury C++ — zero re-parse w petli tury.
    bool load_crises(const std::string& path) {
        crisis_defs.clear();
        std::string txt;
        if (!jsonutil::read_file(path, txt)) { crises_loaded = false; return false; }
        for (const auto& obj : jsonutil::extract_obj_arr(txt, "crises")) {
            CrisisDef d;
            d.id = jsonutil::extract_str(obj, "id");
            if (d.id.empty()) continue;
            d.label_pl = jsonutil::extract_str(obj, "label_pl", d.id);
            d.desc_pl = jsonutil::extract_str(obj, "desc_pl");
            d.weight = std::clamp(static_cast<int>(jsonutil::extract_num(obj, "weight", 10)), 1, 100);
            d.min_turns = std::clamp(static_cast<int>(jsonutil::extract_num(obj, "min_turns", 2)), 1, 24);
            d.max_turns = std::clamp(static_cast<int>(jsonutil::extract_num(obj, "max_turns", 5)), d.min_turns, 24);
            d.readiness_req = std::clamp(static_cast<int>(jsonutil::extract_num(obj, "readiness_req", 35)), 0, 100);
            d.unrest_on_resolve = std::clamp(static_cast<int>(jsonutil::extract_num(obj, "unrest_on_resolve", 8)), 0, 50);
            crisis_defs.push_back(std::move(d));
        }
        crises_loaded = !crisis_defs.empty();
        return crises_loaded;
    }

    const CrisisDef* find_crisis_def(const std::string& id) const {
        for (const auto& d : crisis_defs)
            if (d.id == id) return &d;
        return nullptr;
    }

    // EN-1 (B17): graf sasiedztwa regionow — region_adjacency.json wczytywany
    // raz na sesje (obok crises.json); runtime czyta indeks C++ (O(stopien)).
    // Graf jest nieskierowany: plik trzyma kazda krawedz raz (a<b), indeks
    // prowadzi w obie strony. Walidacja: para (a,b) musi istniec tylko raz;
    // brak pliku = dzialamy bez grafu (zachowanie jak przed EN-1).
    std::vector<RegionEdge> region_edges;
    std::map<std::string, std::vector<int>> region_edge_index;
    std::map<std::string, bool> adjacency_seen; // roboczy: dedup przy load
    bool adjacency_loaded = false;
    int adjacency_edge_count = 0;

    bool load_region_adjacency(const std::string& path) {
        region_edges.clear();
        region_edge_index.clear();
        adjacency_loaded = false;
        adjacency_edge_count = 0;
        std::string txt;
        if (!jsonutil::read_file(path, txt)) return false;
        // front_multiplier dla morza z danych (edge_types.sea.front_multiplier)
        float sea_mult = 0.5f;
        {
            const std::string et = jsonutil::find_array_slice(txt, "edge_types");
            if (!et.empty()) {
                const size_t sea_pos = et.find("\"sea\"");
                if (sea_pos != std::string::npos)
                    sea_mult = jsonutil::extract_num(et.substr(sea_pos), "front_multiplier", 0.5f);
            }
        }
        for (const auto& obj : jsonutil::extract_obj_arr(txt, "edges")) {
            RegionEdge e;
            e.a = jsonutil::extract_str(obj, "a");
            e.b = jsonutil::extract_str(obj, "b");
            if (e.a.empty() || e.b.empty() || e.a == e.b) continue;
            e.sea = jsonutil::extract_str(obj, "t", "land") == "sea";
            e.gap_km = jsonutil::extract_num(obj, "gap_km", 0.0f);
            e.front_multiplier = e.sea ? sea_mult : 1.0f;
            const std::string key = e.a < e.b ? (e.a + "|" + e.b) : (e.b + "|" + e.a);
            if (adjacency_seen.count(key)) continue; // duplikat — pomin
            adjacency_seen.insert({key, true});
            const int idx = static_cast<int>(region_edges.size());
            region_edges.push_back(e);
            region_edge_index[e.a].push_back(idx);
            region_edge_index[e.b].push_back(idx);
        }
        adjacency_seen.clear();
        adjacency_edge_count = static_cast<int>(region_edges.size());
        adjacency_loaded = adjacency_edge_count > 0;
        return adjacency_loaded;
    }

    // Sasiadzi regionu (id krawedzi w region_edges; nieskierowane).
    const std::vector<int>* edges_of(const std::string& region_id) const {
        const auto it = region_edge_index.find(region_id);
        return it == region_edge_index.end() ? nullptr : &it->second;
    }

    // Czy region ma jakakolwiek krawedz (gate G-EN1: 2365/2365).
    bool region_connected(const std::string& region_id) const {
        return region_edge_index.count(region_id) != 0;
    }

    // Krawedz miedzy dwoma regionami (kolejnosc dowolna) lub nullptr.
    const RegionEdge* edge_between(const std::string& ra, const std::string& rb) const {
        const auto* v = edges_of(ra);
        if (!v) return nullptr;
        for (const int idx : *v) {
            const auto& e = region_edges[static_cast<size_t>(idx)];
            if (e.a == rb || e.b == rb) return &e;
        }
        return nullptr;
    }

    // WOJ-1 KON: wojna miedzy dwoma krajami (kolejnosc stron dowolna).
    const WarState* find_war(const std::string& raw_a, const std::string& raw_b) const {
        const std::string a = canonical_country_id(raw_a);
        const std::string b = canonical_country_id(raw_b);
        for (const auto& w : wars) {
            if (w.state != 0) continue;
            if ((w.a == a && w.b == b) || (w.a == b && w.b == a)) return &w;
        }
        return nullptr;
    }

    // Krok co ture (hook tury, obok step_influence_scores): tick aktywnych
    // kryzysow; max 1 aktywny globalnie; nowy spawn z prawdopodobienstwem 35%
    // na ture, region wazon unrest + 4x strategic_value, typ waga z danych.
    void step_regional_crises() {
        if (crisis_defs.empty() || regions.empty()) return;
        bool any_active = false;
        for (auto& r : regions) {
            if (r.crisis_type.empty() || r.crisis_turns_left <= 0) continue;
            any_active = true;
            if (--r.crisis_turns_left > 0) continue;
            const CrisisDef* cd = find_crisis_def(r.crisis_type);
            r.unrest = std::clamp(r.unrest + (cd ? cd->unrest_on_resolve : 8), 0, 100);
            last_crisis_log = "Kryzys rozstrzygniety: " + r.name_pl + " [" + r.crisis_type + "]";
            r.crisis_type.clear();
            r.crisis_turns_left = 0;
        }
        if (any_active) return;
        static std::mt19937 rng{std::random_device{}()};
        std::uniform_real_distribution<float> uni(0.0f, 1.0f);
        if (uni(rng) >= 0.35f) return;
        // Kandydaci: regiony kontrolowane przez kraj gracza.
        std::vector<size_t> pool;
        std::vector<int> weights;
        int region_total = 0;
        for (size_t i = 0; i < regions.size(); ++i) {
            const auto& r = regions[i];
            if (canonical_country_id(r.controller_country_id) != active_country_id) continue;
            const int w = std::max(1, r.unrest + r.strategic_value * 4);
            pool.push_back(i);
            weights.push_back(w);
            region_total += w;
        }
        if (pool.empty()) return;
        int pick = std::uniform_int_distribution<int>(1, region_total)(rng);
        size_t region_idx = pool.back();
        for (size_t k = 0; k < pool.size(); ++k) {
            pick -= weights[k];
            if (pick <= 0) { region_idx = pool[k]; break; }
        }
        int type_total = 0;
        for (const auto& d : crisis_defs) type_total += d.weight;
        int tpick = std::uniform_int_distribution<int>(1, type_total)(rng);
        const CrisisDef* chosen = &crisis_defs.back();
        for (const auto& d : crisis_defs) {
            tpick -= d.weight;
            if (tpick <= 0) { chosen = &d; break; }
        }
        Region& r = regions[region_idx];
        r.crisis_type = chosen->id;
        r.crisis_turns_left = std::uniform_int_distribution<int>(
            std::min(chosen->min_turns, chosen->max_turns),
            std::max(chosen->min_turns, chosen->max_turns))(rng);
        last_crisis_log = "Nowy kryzys: " + r.name_pl + " [" + chosen->label_pl + "]";
    }

    // MAP-GS fala B: klasyfikacja kontrolera regionu dla soczewki KONTROLA TER.
    // 0 = wlasny kraj (zielony), 1 = sojusznik (cyjan),
    // 2 = rywal/wrog (czerwony), 3 = neutralny (szary).
    int controller_bucket(const std::string& controller_id) const {
        const std::string cid = canonical_country_id(controller_id);
        if (cid.empty()) return 3;
        if (cid == active_country_id) return 0;
        const WorldCountry* wc = nullptr;
        for (const auto& c : map_countries)
            if (canonical_country_id(c.id) == cid) { wc = &c; break; }
        if (!wc)
            for (const auto& c : countries)
                if (canonical_country_id(c.id) == cid) { wc = &c; break; }
        if (!wc) return 3;
        if (wc->alliance || wc->defensive_pact) return 1;
        if (wc->relations_with_player < -50 || wc->sanctioned_by_player) return 2;
        return 3;
    }

    int average_relations() const {
        // Ta sama regula wyboru listy co silnik (advance_diplomacy_ai).
        const auto& list = map_countries.empty() ? countries : map_countries;
        if (list.empty()) return 0;
        long long sum = 0;
        for (const auto& country : list) sum += country.relations_with_player;
        return static_cast<int>(sum / static_cast<long long>(list.size()));
    }

    const std::vector<WorldCountry>& active_country_list() const {
        return map_countries.empty() ? countries : map_countries;
    }

    WorldCountry* find_country_state(const std::string& raw_id) {
        const std::string id = canonical_country_id(raw_id);
        for (auto& country : map_countries) if (country.id == id) return &country;
        for (auto& country : countries) if (country.id == id) return &country;
        return nullptr;
    }

    const WorldCountry* find_country_state(const std::string& raw_id) const {
        const std::string id = canonical_country_id(raw_id);
        for (const auto& country : map_countries) if (country.id == id) return &country;
        for (const auto& country : countries) if (country.id == id) return &country;
        return nullptr;
    }

    bool set_diplomacy_state(const std::string& raw_id, int relations, int influence,
                             bool trade, bool non_aggression, bool allied,
                             int trade_turns = 0, int non_aggression_turns = 0,
                             int alliance_turns = 0, bool sanctioned = false, int sanctions_turns = 0,
                             bool defensive = false, int defensive_turns = 0) {
        const std::string id = canonical_country_id(raw_id);
        bool found = false;
        auto update = [&](std::vector<WorldCountry>& list) {
            for (auto& country : list) {
                if (country.id != id) continue;
                country.relations_with_player = std::clamp(relations, -100, 100);
                country.influence_with_player = std::clamp(influence, 0, 100);
                country.trade_agreement = trade;
                country.non_aggression_pact = non_aggression;
                country.alliance = allied;
                country.defensive_pact = defensive;
                country.sanctioned_by_player = sanctioned;
                country.trade_turns_remaining = std::max(0, trade_turns);
                country.non_aggression_turns_remaining = std::max(0, non_aggression_turns);
                country.alliance_turns_remaining = std::max(0, alliance_turns);
                country.defensive_pact_turns_remaining = std::max(0, defensive_turns);
                country.sanctions_turns_remaining = std::max(0, sanctions_turns);
                if (!trade) country.trade_auto_renew = 0;
                if (!non_aggression) country.non_aggression_auto_renew = 0;
                if (!allied) country.alliance_auto_renew = 0;
                if (!defensive) country.defensive_pact_auto_renew = 0;
                country.record_relation_sample();
                found = true;
            }
        };
        update(countries);
        update(map_countries);
        return found;
    }

    bool set_diplomatic_negotiation(const std::string& raw_id, int stage, int treaty,
                                    int duration, int aid_cost) {
        const std::string id = canonical_country_id(raw_id);
        bool found = false;
        auto update = [&](std::vector<WorldCountry>& list) {
            for (auto& country : list) {
                if (country.id != id) continue;
                country.negotiation_stage = std::clamp(stage, 0, 2);
                country.negotiation_treaty = std::clamp(treaty, 0, 4);
                country.negotiation_duration = std::max(0, duration);
                country.negotiation_aid_cost = std::clamp(aid_cost, 0, 20);
                found = true;
            }
        };
        update(countries);
        update(map_countries);
        return found;
    }

    // Wave 6.1: parametry traktatow (koszty PC i progi relacji z planu fazy 6).
    static int treaty_base_duration(int type) {
        return type == static_cast<int>(TreatyType::TRADE) ? 8 :
               (type == static_cast<int>(TreatyType::NON_AGGRESSION) ? 6 :
               (type == static_cast<int>(TreatyType::ALLIANCE) ? 8 : 6));
    }

    static int treaty_pc_cost(int type) {
        return type == static_cast<int>(TreatyType::TRADE) ? 4 :
               (type == static_cast<int>(TreatyType::NON_AGGRESSION) ? 5 :
               (type == static_cast<int>(TreatyType::ALLIANCE) ? 8 : 4));
    }

    static int treaty_relation_requirement(int type) {
        return type == static_cast<int>(TreatyType::TRADE) ? 25 :
               (type == static_cast<int>(TreatyType::NON_AGGRESSION) ? 45 :
               (type == static_cast<int>(TreatyType::ALLIANCE) ? 70 : 55));
    }

    static const char* treaty_name_pl(int type) {
        switch (type) {
            case static_cast<int>(TreatyType::TRADE): return "umowa handlowa";
            case static_cast<int>(TreatyType::NON_AGGRESSION): return "pakt o nieagresji";
            case static_cast<int>(TreatyType::ALLIANCE): return "sojusz";
            case static_cast<int>(TreatyType::DEFENSIVE_PACT): return "pakt obronny";
            default: return "traktat";
        }
    }

    // Wave 6.4: efekty dzialan dyplomatycznych (dla UI DOMESTIC IMPACT).
    struct DiplomaticActionEffect {
        int relation_delta = 0;
        int influence_delta = 0;
        int pc_cost = 0;
        int treaty_tier = 0; // 0=none, 1=trade, 2=non-aggression, 3=alliance, 4=defensive
        bool breaks_trade = false;
    };
    static DiplomaticActionEffect get_diplomatic_action_effect(int action) {
        switch (action) {
            case 0: return {12, 10, 2, 0, false}; // RELACJE
            case 1: return {5, 8, 4, 1, false};   // HANDEL
            case 2: return {7, 5, 5, 2, false};   // NIEAGRESJA
            case 3: return {5, 5, 8, 3, false};   // SOJUSZ
            case 4: return {-15, -5, 35, 0, true}; // SANKCJE
            case 5: return {0, 0, 2, 0, false};   // ROKOWANIA
            case 8: return {8, 5, 2, 0, false};   // POMOC
            case 9: return {-8, 0, 1, 0, false};  // POTEPIENIE
            case 10: return {5, 0, 1, 0, false};  // POCHWALA
            case 11: return {4, 3, 4, 4, false};  // PAKT OBRONNY
            default: return {0, 0, 0, 0, false};
        }
    }

    static bool treaty_active(const WorldCountry& c, int type) {
        switch (type) {
            case 1: return c.trade_agreement;
            case 2: return c.non_aggression_pact;
            case 3: return c.alliance;
            case 4: return c.defensive_pact;
            default: return false;
        }
    }

    static int treaty_turns(const WorldCountry& c, int type) {
        switch (type) {
            case 1: return c.trade_turns_remaining;
            case 2: return c.non_aggression_turns_remaining;
            case 3: return c.alliance_turns_remaining;
            case 4: return c.defensive_pact_turns_remaining;
            default: return 0;
        }
    }

    // Wspolna walidacja akcji dyplomatycznych dla UI i silnika (koniec rozjazdu).
    static bool can_perform_action(const WorldCountry& c, int action) {
        switch (action) {
            case 0: return (c.relations_with_player < 100 || c.influence_with_player < 100);
            case 1: return c.negotiation_stage == 0 && !c.trade_agreement && c.relations_with_player >= 25;
            case 2: return c.negotiation_stage == 0 && !c.non_aggression_pact && c.trade_agreement &&
                           c.relations_with_player >= 45;
            case 3: return c.negotiation_stage == 0 && !c.alliance && c.trade_agreement &&
                           c.non_aggression_pact && c.relations_with_player >= 70 &&
                           c.influence_with_player >= 40;
            case 4: return !c.sanctioned_by_player && !c.alliance && c.influence_with_player >= 35;
            case 5: return c.negotiation_stage == 0;
            case 6: return c.negotiation_stage == 1;
            case 7: return c.negotiation_stage == 1;
            case 8: return !c.sanctioned_by_player;
            case 9: return true;
            case 10: return true;
            case 11: return c.negotiation_stage == 0 && !c.defensive_pact && c.non_aggression_pact &&
                            c.relations_with_player >= 55 && !c.sanctioned_by_player;
            default: return false;
        }
    }

    // Wave 6.4: osobowosci z planu 6.7.4 i deterministyczne przypisanie
    // (bias: ustrój + rozmiar panstwa, bez losowosci w zapisie).
    static const char* personality_pl(const std::string& personality) {
        if (personality == "aggressive") return "agresywny";
        if (personality == "cooperative") return "kooperacyjny";
        if (personality == "isolationist") return "izolacjonista";
        if (personality == "opportunist") return "oportunista";
        return "nieustalony";
    }

    static uint32_t stable_hash(const std::string& s) {
        uint32_t h = 2166136261u;
        for (char c : s) { h ^= static_cast<uint8_t>(c); h *= 16777619u; }
        return h;
    }

    bool set_personality(const std::string& raw_id, const std::string& personality) {
        if (personality != "aggressive" && personality != "cooperative" &&
            personality != "isolationist" && personality != "opportunist") return false;
        const std::string id = canonical_country_id(raw_id);
        bool found = false;
        auto update = [&](std::vector<WorldCountry>& list) {
            for (auto& country : list) {
                if (country.id != id) continue;
                country.personality = personality;
                found = true;
            }
        };
        update(countries);
        update(map_countries);
        return found;
    }

    void assign_personalities() {
        for (auto& country : active_country_list_mutable()) {
            if (!country.personality.empty()) continue;
            const bool democracy = country.base_regime.find("DEMOCRACY") != std::string::npos;
            const bool small_power = country.base_pop_m < 20.0f || country.base_gdp_b < 300.0f;
            const uint32_t roll = stable_hash(country.id) % 100u;
            if (democracy && roll < 50u) country.personality = "cooperative";
            else if (!democracy && roll < 50u) country.personality = "aggressive";
            else if (small_power && roll < 80u) country.personality = "isolationist";
            else country.personality = "opportunist";
        }
    }

    std::vector<WorldCountry>& active_country_list_mutable() {
        return map_countries.empty() ? countries : map_countries;
    }

    void record_ai_decision(WorldCountry& country, int turn, const std::string& target,
                            const std::string& action, int score) {
        country.decision_history.insert(country.decision_history.begin(),
            DiplomaticDecision{turn, target, action, std::clamp(score, 0, 100)});
        if (country.decision_history.size() > 8) country.decision_history.resize(8);
        country.ai_last_decision_turn = turn;
    }

    // Macierz decyzyjna (plan 6.7.3): relacje, wplywy, sojusze, wiezi gospodarcze,
    // sila gracza i osobowosc. Zwraca decyzje + koszt kontroferty i wynik 0..100.
    AIResponse evaluate_treaty_offer(const WorldCountry& c, int type,
                                     float player_gdp_b, int* out_aid_pc,
                                     int* out_score) const {
        const int req = treaty_relation_requirement(type);
        int score = 50;
        score += std::clamp((c.relations_with_player - req) / 2, -30, 30);
        score += std::clamp((c.influence_with_player - 40) / 3, -20, 20);
        score += c.alliance ? 8 : (c.trade_agreement ? 4 : 0);
        if (c.non_aggression_pact) score += 3;
        if (c.sanctioned_by_player) score -= 35;
        // Izolacja: brak partnerow w macierzy zwieksza sklonnosc do ukladu.
        int partner_sum = 0, partner_count = 0;
        for (const auto& kv : relation_matrix) {
            if (kv.first.first != c.id && kv.first.second != c.id) continue;
            partner_sum += kv.second.relations;
            ++partner_count;
        }
        if (partner_count > 0) {
            const int avg_partner = partner_sum / partner_count;
            if (avg_partner < 0) score += 5;
            else if (avg_partner > 40) score -= 5;
        }
        const float strength = player_gdp_b / std::max(1.0f, c.base_gdp_b);
        score += std::clamp(static_cast<int>((strength - 1.0f) * 10.0f), -10, 12);
        if (c.personality == "aggressive") score -= 12;
        else if (c.personality == "cooperative") score += 14;
        else if (c.personality == "isolationist") score -= 14;
        else if (c.personality == "opportunist") score += (strength >= 1.0f ? 10 : -10);
        if (type == static_cast<int>(TreatyType::ALLIANCE)) score -= 8;
        else if (type == static_cast<int>(TreatyType::DEFENSIVE_PACT)) score -= 2;
        else if (type == static_cast<int>(TreatyType::TRADE)) score += 4;
        score = std::clamp(score, 0, 100);
        if (out_score) *out_score = score;
        if (out_aid_pc) *out_aid_pc = std::clamp(2 + (58 - score) / 5, 2, 8);
        if (score >= 58) return AIResponse::ACCEPT;
        if (score >= 30) return AIResponse::COUNTER;
        return AIResponse::REJECT;
    }

    int ai_hostility_level() const {
        int hostile = 0;
        for (const auto& c : active_country_list())
            if (c.relations_with_player <= -50) ++hostile;
        return hostile;
    }

    bool set_treaty_auto_renew(const std::string& raw_id, int type, uint8_t mode) {
        const std::string id = canonical_country_id(raw_id);
        bool found = false;
        const uint8_t m = mode > 2 ? 2 : mode;
        auto update = [&](std::vector<WorldCountry>& list) {
            for (auto& country : list) {
                if (country.id != id) continue;
                switch (type) {
                    case 1: country.trade_auto_renew = m; break;
                    case 2: country.non_aggression_auto_renew = m; break;
                    case 3: country.alliance_auto_renew = m; break;
                    case 4: country.defensive_pact_auto_renew = m; break;
                    default: return;
                }
                found = true;
            }
        };
        update(countries);
        update(map_countries);
        return found;
    }

    static bool treaty_renewal_allowed(const WorldCountry& c, int type) {
        if (c.sanctioned_by_player) return false;
        switch (type) {
            case 1: return c.relations_with_player >= 15;
            case 2: return c.relations_with_player >= 35;
            case 3: return c.relations_with_player >= 60;
            case 4: return c.relations_with_player >= 40;
            default: return false;
        }
    }

    std::vector<TreatyEvent> advance_treaties_and_alliances() {
        std::vector<TreatyEvent> events;
        auto advance = [&](std::vector<WorldCountry>& list, bool record) {
            for (auto& country : list) {
                auto tick = [&](bool& active, int& turns, uint8_t& auto_renew, int type) {
                    if (!active || turns <= 0) return;
                    --turns;
                    if (turns != 0) return;
                    const bool renew = (auto_renew == 1) ||
                        (auto_renew == 2 && treaty_renewal_allowed(country, type));
                    if (renew) {
                        turns = treaty_base_duration(type);
                        auto_renew = 1;
                        if (record) events.push_back({TreatyEvent::Kind::RENEWED, country.id,
                                                      country.name_pl, type});
                    } else {
                        active = false;
                        auto_renew = 0;
                        if (record) events.push_back({TreatyEvent::Kind::EXPIRED, country.id,
                                                      country.name_pl, type});
                    }
                };
                tick(country.trade_agreement, country.trade_turns_remaining, country.trade_auto_renew, 1);
                tick(country.non_aggression_pact, country.non_aggression_turns_remaining,
                     country.non_aggression_auto_renew, 2);
                tick(country.alliance, country.alliance_turns_remaining, country.alliance_auto_renew, 3);
                tick(country.defensive_pact, country.defensive_pact_turns_remaining,
                     country.defensive_pact_auto_renew, 4);
                if (country.sanctions_turns_remaining > 0) {
                    --country.sanctions_turns_remaining;
                    if (country.sanctions_turns_remaining == 0) country.sanctioned_by_player = false;
                }
            }
        };
        advance(countries, map_countries.empty());
        advance(map_countries, !map_countries.empty());
        return events;
    }

    // Zgodnosc wsteczna: dotychczasowy kontrakt na komunikaty tekstowe.
    std::vector<std::string> advance_treaties() {
        std::vector<std::string> messages;
        for (const auto& ev : advance_treaties_and_alliances()) {
            if (ev.kind == TreatyEvent::Kind::EXPIRED)
                messages.push_back(ev.country_name + ": wygasl " + treaty_name_pl(ev.type));
            else
                messages.push_back(ev.country_name + ": odnowiono " + treaty_name_pl(ev.type));
        }
        return messages;
    }

    // Wave 6.1: relacje dwustronne miedzy panstwami AI.
    static std::pair<std::string, std::string> relation_key(const std::string& a,
                                                            const std::string& b) {
        std::string ca = canonical_country_id(a);
        std::string cb = canonical_country_id(b);
        if (cb < ca) std::swap(ca, cb);
        return {ca, cb};
    }

    int default_relation_between(const std::string& a, const std::string& b) const {
        const WorldCountry* ca = find_country_state(a);
        const WorldCountry* cb = find_country_state(b);
        int value = 0;
        if (ca && cb) {
            if (!ca->continent.empty() && ca->continent == cb->continent) value += 12;
            const bool dem_a = ca->base_regime.find("DEMOCRACY") != std::string::npos;
            const bool dem_b = cb->base_regime.find("DEMOCRACY") != std::string::npos;
            value += (dem_a == dem_b) ? 10 : -8;
        }
        // Deterministiczna asymetria per para (bez losowosci w zapisie).
        value += static_cast<int>((a.size() * 7 + b.size() * 3) % 11) - 5;
        return std::clamp(value, -100, 100);
    }

    int get_relation(const std::string& a, const std::string& b) const {
        const std::string ca = canonical_country_id(a);
        const std::string cb = canonical_country_id(b);
        if (ca == cb) return 100;
        const std::string own = canonical_country_id(active_country_id);
        if (ca == own || cb == own) {
            const auto* state = find_country_state(ca == own ? cb : ca);
            return state ? state->relations_with_player : 0;
        }
        auto it = relation_matrix.find(relation_key(ca, cb));
        if (it != relation_matrix.end()) return it->second.relations;
        return default_relation_between(ca, cb);
    }

    void modify_relation(const std::string& a, const std::string& b, int delta, int turn = -1) {
        if (delta == 0) return;
        const std::string ca = canonical_country_id(a);
        const std::string cb = canonical_country_id(b);
        if (ca == cb) return;
        const std::string own = canonical_country_id(active_country_id);
        if (ca == own || cb == own) {
            const std::string other = (ca == own) ? cb : ca;
            auto* state = find_country_state(other);
            if (state) {
                state->relations_with_player =
                    std::clamp(state->relations_with_player + delta, -100, 100);
                state->record_relation_sample();
            }
            return;
        }
        auto key = relation_key(ca, cb);
        auto& rel = relation_matrix[key];
        if (rel.last_interaction_turn == 0 && rel.relations == 0)
            rel.relations = default_relation_between(ca, cb);
        rel.relations = std::clamp(rel.relations + delta, -100, 100);
        rel.last_interaction_turn = turn >= 0 ? static_cast<uint64_t>(turn) : 0;
    }

    void seed_relation_matrix() {
        relation_matrix.clear();
        const auto& list = active_country_list();
        const std::string own = canonical_country_id(active_country_id);
        for (size_t i = 0; i < list.size(); ++i) {
            for (size_t j = i + 1; j < list.size(); ++j) {
                const std::string a = canonical_country_id(list[i].id);
                const std::string b = canonical_country_id(list[j].id);
                if (a.empty() || b.empty() || a == b) continue;
                if (a == own || b == own) continue;
                DiplomaticRelation rel;
                rel.relations = default_relation_between(a, b);
                relation_matrix[relation_key(a, b)] = rel;
            }
        }
    }

    // Co 3 tury dryf relacji AI-AI: wspolny kontynent i ustrój zblizaja, rozne oddalaja.
    void advance_relation_matrix(int turn) {
        if (turn <= 0 || turn % 3 != 0 || relation_matrix.empty()) return;
        // P2 (perf): mapa id->ptr budowana raz na wywolanie zamiast
        // find_country_state (alokacja + skan liniowy) x2 na wpis matrycy.
        std::unordered_map<std::string, const WorldCountry*> by_id;
        by_id.reserve(countries.size() + map_countries.size());
        for (const auto& country : countries) by_id.emplace(canonical_country_id(country.id), &country);
        for (const auto& country : map_countries) by_id[canonical_country_id(country.id)] = &country;
        const auto lookup = [&by_id](const std::string& key) -> const WorldCountry* {
            const auto it = by_id.find(canonical_country_id(key));
            return it == by_id.end() ? nullptr : it->second;
        };
        for (auto& kv : relation_matrix) {
            const WorldCountry* a = lookup(kv.first.first);
            const WorldCountry* b = lookup(kv.first.second);
            if (!a || !b) continue;
            int delta = 0;
            if (!a->continent.empty() && a->continent == b->continent) delta += 1;
            const bool dem_a = a->base_regime.find("DEMOCRACY") != std::string::npos;
            const bool dem_b = b->base_regime.find("DEMOCRACY") != std::string::npos;
            delta += (dem_a == dem_b) ? 1 : -1;
            // Sankcje gracza przeciw jednemu z partnerow psuja relacje z jego sasiadami.
            if ((a->sanctioned_by_player || b->sanctioned_by_player) && delta > 0) delta = 0;
            kv.second.relations = std::clamp(kv.second.relations + delta, -100, 100);
        }
    }

    // Wave 6.4: skutki domowe polityki zagranicznej (plan 6.8) na zweryfikowane
    // neurony gry: poparcie przez _winning_ (uzywany juz przez overlay), gospodarke
    // przez Inflation/Unemployment/InternationalTrade, stabilnosc przez Stability.
    void domestic_feedback_effects(std::vector<std::pair<std::string, float>>& out) const {
        const auto& list = active_country_list();
        int alliances = 0, defensive = 0, sanctions = 0;
        for (const auto& c : list) {
            if (c.alliance) ++alliances;
            if (c.defensive_pact) ++defensive;
            if (c.sanctioned_by_player) ++sanctions;
        }
        const int avg = average_relations();
        if (avg >= 55) out.push_back({"ForeignRelations", +0.004f});
        else if (avg <= -35) out.push_back({"ForeignRelations", -0.004f});
        const int security_ties = std::min(3, alliances + defensive);
        if (security_ties > 0) {
            out.push_back({"InternationalTrade", +0.002f * security_ties});
            out.push_back({"Stability", +0.001f * security_ties});
            out.push_back({"_winning_", +0.001f * security_ties});
        }
        if (sanctions > 0) {
            out.push_back({"InternationalTrade", -0.003f * std::min(3, sanctions)});
            out.push_back({"Inflation", +0.001f * std::min(3, sanctions)});
        }
        // Wrogie panstwa bez sankcji = koszt handlowy i rynkowy (sankcje de facto).
        const int hostile = std::min(3, ai_hostility_level());
        if (hostile > 0) {
            out.push_back({"InternationalTrade", -0.002f * hostile});
            out.push_back({"Unemployment", +0.001f * hostile});
            out.push_back({"Inflation", +0.0008f * hostile});
        }
        if (avg <= -50) out.push_back({"_winning_", -0.002f});
        else if (avg >= 70) out.push_back({"_winning_", +0.002f});
    }

    std::vector<std::string> advance_diplomacy_ai(int turn, float foreign_relations_norm = -1.0f,
                                                  float gdp_norm = -1.0f) {
        std::vector<std::string> reactions;
        if (turn <= 0 || turn % 3 != 0) return reactions;
        auto& states = map_countries.empty() ? countries : map_countries;
        const std::string own_id = canonical_country_id(active_country_id);
        // Globalny dryf z neuronu ForeignRelations (zywe dane gry).
        int global_drift = 0;
        if (foreign_relations_norm >= 0.0f) {
            if (foreign_relations_norm >= 0.60f) global_drift = 1;
            else if (foreign_relations_norm <= 0.35f) global_drift = -1;
        }
        // Sila gospodarcza to dzwignia w handlu (PKB z gry).
        const bool strong_economy = gdp_norm >= 0.55f;
        const auto* own_state = find_country_state(active_country_id);
        const float player_gdp_b = own_state ? own_state->base_gdp_b : 500.0f;
        for (auto& country : states) {
            if (canonical_country_id(country.id) == own_id) continue;
            const std::string& persona = country.personality;
            const bool player_stronger = player_gdp_b >= country.base_gdp_b * 1.2f;
            const bool friendly_persona = (persona == "cooperative") ||
                (persona == "opportunist" && player_stronger);
            const bool hostile_persona = (persona == "aggressive") ||
                (persona == "opportunist" && !player_stronger);
            if (country.sanctioned_by_player) {
                country.relations_with_player = std::max(-100, country.relations_with_player - 3);
                country.influence_with_player = std::max(0, country.influence_with_player - 2);
                if (country.relations_with_player <= -45 &&
                    (country.alliance || country.non_aggression_pact || country.defensive_pact)) {
                    country.alliance = false;
                    country.non_aggression_pact = false;
                    country.defensive_pact = false;
                    country.alliance_turns_remaining = 0;
                    country.non_aggression_turns_remaining = 0;
                    country.defensive_pact_turns_remaining = 0;
                    reactions.push_back(country.name_pl + " zerwalo pakty po sankcjach i spadku relacji.");
                }
            } else {
                // Modyfikatory traktatow co ture (plan 6.2.2).
                if (country.alliance) {
                    country.relations_with_player += 2;
                    country.influence_with_player += 1;
                } else if (country.defensive_pact) {
                    country.relations_with_player += 2;
                } else if (country.non_aggression_pact) {
                    country.relations_with_player += 1;
                } else if (country.trade_agreement) {
                    country.relations_with_player += 1;
                }
                if (global_drift != 0) country.relations_with_player += global_drift;
                if (strong_economy && country.trade_agreement && turn % 6 == 0)
                    country.relations_with_player += 1;
                country.relations_with_player = std::clamp(country.relations_with_player, -100, 100);
                country.influence_with_player = std::clamp(country.influence_with_player, 0, 100);
                if (!country.trade_agreement && turn % 6 == 0 &&
                    country.relations_with_player >= 75 && country.influence_with_player >= 60) {
                    country.trade_agreement = true;
                    country.trade_turns_remaining = 6;
                    country.trade_auto_renew = 2;
                    country.relations_with_player = std::min(100, country.relations_with_player + 1);
                    record_ai_decision(country, turn, own_id, "oferta handlowa", 70);
                    reactions.push_back("Wznowiono wspolprace handlowa z " + country.name_pl + ".");
                } else if (persona != "isolationist" &&
                           country.negotiation_stage == 0 && country.trade_agreement &&
                           !country.non_aggression_pact && turn % 6 == 0 &&
                           country.relations_with_player >= 60) {
                    country.non_aggression_pact = true;
                    country.non_aggression_turns_remaining = treaty_base_duration(2);
                    country.non_aggression_auto_renew = 2;
                    record_ai_decision(country, turn, own_id, "pakt o nieagresji", 62);
                    reactions.push_back(country.name_pl + " proponuje pakt o nieagresji.");
                } else if (!country.alliance && country.negotiation_stage == 0 && turn % 9 == 0 &&
                           country.relations_with_player >= 75 &&
                           friendly_persona) {
                    country.negotiation_stage = 1;
                    country.negotiation_treaty = 3;
                    country.negotiation_duration = treaty_base_duration(3);
                    country.negotiation_aid_cost = 0;
                    record_ai_decision(country, turn, own_id, "oferta sojuszu", 78);
                    reactions.push_back(country.name_pl + " proponuje sojusz.");
                } else if (hostile_persona && turn % 6 == 0 &&
                           country.relations_with_player > -85) {
                    country.relations_with_player = std::max(-100, country.relations_with_player - 2);
                    record_ai_decision(country, turn, own_id, "potepienie", 20);
                    if (turn % 12 == 0)
                        reactions.push_back(country.name_pl + " potepia twoja polityke zagraniczna.");
                }
            }
            country.record_relation_sample();
        }
        advance_relation_matrix(turn);
        return reactions;
    }

    static std::string diplomacy_ai_stance(const WorldCountry& country) {
        if (country.sanctioned_by_player || country.relations_with_player <= -50) return "wrogi";
        if (country.alliance) return "sojuszniczy";
        if (country.trade_agreement || country.non_aggression_pact) return "partnerski";
        if (country.relations_with_player >= 60) return "przyjazny";
        if (country.relations_with_player <= -20) return "chlodny";
        return "ostrozny";
    }

    static std::string canonical_country_id(const std::string& raw_src) {
        // P1 (perf): const& zamiast std::string przez wartosc — kopia robocza
        // powstaje tylko gdy id zawiera wielkie litery (w petlach per-tura i
        // per-redraw id sa juz znormalizowane, wiec tolower jest pomijany).
        bool has_upper = false;
        for (char ch : raw_src) {
            if (ch >= 'A' && ch <= 'Z') { has_upper = true; break; }
        }
        std::string lowered;
        if (has_upper) {
            lowered = raw_src;
            for (char& ch : lowered) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        }
        const std::string& raw = has_upper ? lowered : raw_src;
        if (raw == "polska") return "poland";
        if (raw == "chiny") return "china";
        if (raw == "niemcy") return "germany";
        if (raw == "united_kingdom" || raw == "britain" || raw == "great_britain") return "uk";
        if (raw == "united_states" || raw == "stany_zjednoczone") return "usa";
        if (raw == "francja") return "france";
        if (raw == "wlochy") return "italy";
        if (raw == "hiszpania") return "spain";
        if (raw == "japonia") return "japan";
        if (raw == "korea" || raw == "south_korea") return "southkorea";
        if (raw == "kanada") return "canada";
        if (raw == "czechia" || raw == "czech_republic") return "czechy";
        if (raw == "sweden") return "szwecja";
        if (raw == "norway") return "norwegia";
        if (raw == "finland") return "finlandia";
        if (raw == "ukraine") return "ukraina";
        if (raw == "turkey") return "turcja";
        if (raw == "egypt") return "egipt";
        if (raw == "south_africa") return "rpa";
        if (raw == "india") return "indie";
        if (raw == "indonesia") return "indonezja";
        if (raw == "mexico") return "meksyk";
        if (raw == "brazil") return "brazylia";
        if (raw == "argentina") return "argentyna";
        if (raw == "slowacja" || raw == "slovak_republic") return "slovakia";
        if (raw == "hungary") return "wegry";
        if (raw == "romania") return "rumunia";
        if (raw == "croatia") return "chorwacja";
        if (raw == "lithuania") return "litwa";
        if (raw == "latvia") return "lotwa";
        if (raw == "ireland") return "irlandia";
        if (raw == "israel") return "izrael";
        if (raw == "denmark") return "dania";
        if (raw == "netherlands") return "holandia";
        if (raw == "belgium") return "belgia";
        if (raw == "switzerland") return "szwajcaria";
        if (raw == "portugal") return "portugalia";
        if (raw == "greece") return "grecja";
        if (raw == "bulgaria") return "bulgaria";
        if (raw == "serbia") return "serbia";
        if (raw == "estonia") return "estonia";
        return raw.empty() ? "poland" : raw;
    }

    static const char* project_name_pl(RegionProjectType pt) {
        switch (pt) {
            case RegionProjectType::RAIL_CORRIDOR: return "Magistrala Kolejowa";
            case RegionProjectType::POWER_GRID: return "Siec Energetyczna";
            case RegionProjectType::INDUSTRIAL_HUB: return "Strefa Przemyslowa";
            case RegionProjectType::TECH_PARK: return "Park Technologiczny";
            case RegionProjectType::PORT_LOGISTICS: return "Logistyka i Drogi";
            case RegionProjectType::LOCAL_BUDGET_GRANT: return "Dotacja lokalna";
            default: return "Brak";
        }
    }

    static int project_pc_cost(RegionProjectType pt) {
        switch (pt) {
            case RegionProjectType::RAIL_CORRIDOR: return 4;
            case RegionProjectType::POWER_GRID: return 4;
            case RegionProjectType::INDUSTRIAL_HUB: return 5;
            case RegionProjectType::TECH_PARK: return 5;
            case RegionProjectType::PORT_LOGISTICS: return 3;
            case RegionProjectType::LOCAL_BUDGET_GRANT: return 1;
            default: return 4;
        }
    }

    static int project_budget_cost(RegionProjectType pt) {
        switch (pt) {
            case RegionProjectType::RAIL_CORRIDOR: return 30;
            case RegionProjectType::POWER_GRID: return 35;
            case RegionProjectType::INDUSTRIAL_HUB: return 45;
            case RegionProjectType::TECH_PARK: return 45;
            case RegionProjectType::PORT_LOGISTICS: return 25;
            default: return 0;
        }
    }

    static int project_turns(RegionProjectType pt) {
        switch (pt) {
            case RegionProjectType::INDUSTRIAL_HUB:
            case RegionProjectType::TECH_PARK: return 3;
            default: return 2;
        }
    }

    static bool point_in_poly(float x, float y, const std::vector<std::pair<float, float>>& poly) {
        if (poly.size() < 3) return false;
        bool inside = false;
        for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
            float xi = poly[i].first, yi = poly[i].second;
            float xj = poly[j].first, yj = poly[j].second;
            bool intersect = ((yi > y) != (yj > y)) &&
                (x < (xj - xi) * (y - yi) / ((yj - yi) != 0.0f ? (yj - yi) : 1e-6f) + xi);
            if (intersect) inside = !inside;
        }
        return inside;
    }

    void init_for_country(const std::string& raw_country, const std::string& json_path = "") {
        active_country_id = canonical_country_id(raw_country);
        countries.clear();
        map_countries.clear();
        regions.clear();
        region_index_valid = false; // P3: struktura regions zmieniona
        pending_project_events.clear();
        last_territorial_log.clear();
        last_crisis_log.clear();
        wars.clear();
        loaded_from_json = false;
        if (!json_path.empty()) {
            loaded_from_json = load_world_json(json_path);
        }
        if (countries.empty()) seed_default_countries();
        ensure_country_regions(active_country_id);
        recompute_national_aggregates(active_country_id);
        seed_relation_matrix();
        assign_personalities();
    }

    bool load_world_json(const std::string& path) {
        region_index_valid = false; // P3: struktura regions zmieniona
        std::ifstream f(path);
        if (!f) return false;
        std::string txt((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        if (txt.empty()) return false;

        auto extract_str = [](const std::string& obj, const std::string& key, const std::string& def = "") -> std::string {
            std::string pat = "\"" + key + "\"";
            size_t p = obj.find(pat);
            if (p == std::string::npos) return def;
            p = obj.find(':', p + pat.size());
            if (p == std::string::npos) return def;
            size_t q1 = obj.find('"', p + 1);
            if (q1 == std::string::npos) return def;
            size_t q2 = obj.find('"', q1 + 1);
            if (q2 == std::string::npos) return def;
            return obj.substr(q1 + 1, q2 - q1 - 1);
        };
        auto extract_num = [](const std::string& obj, const std::string& key, float def = 0.0f) -> float {
            std::string pat = "\"" + key + "\"";
            size_t p = obj.find(pat);
            if (p == std::string::npos) return def;
            p = obj.find(':', p + pat.size());
            if (p == std::string::npos) return def;
            while (p + 1 < obj.size() && (obj[p + 1] == ' ' || obj[p + 1] == '\t')) ++p;
            return static_cast<float>(std::atof(obj.c_str() + p + 1));
        };
        auto extract_int_arr = [](const std::string& obj, const std::string& key) -> std::vector<int> {
            std::vector<int> out;
            std::string pat = "\"" + key + "\"";
            size_t p = obj.find(pat);
            if (p == std::string::npos) return out;
            size_t b1 = obj.find('[', p + pat.size());
            size_t b2 = obj.find(']', b1);
            if (b1 == std::string::npos || b2 == std::string::npos) return out;
            std::stringstream ss(obj.substr(b1 + 1, b2 - b1 - 1));
            std::string tok;
            while (std::getline(ss, tok, ',')) out.push_back(std::atoi(tok.c_str()));
            return out;
        };
        auto extract_poly = [](const std::string& obj, const std::string& key) -> std::vector<std::pair<float, float>> {
            std::vector<std::pair<float, float>> poly;
            std::string pat = "\"" + key + "\"";
            size_t p = obj.find(pat);
            if (p == std::string::npos) return poly;
            size_t b1 = obj.find('[', p + pat.size());
            if (b1 == std::string::npos) return poly;
            int depth = 0;
            size_t b2 = b1;
            for (; b2 < obj.size(); ++b2) {
                if (obj[b2] == '[') depth++;
                else if (obj[b2] == ']') { depth--; if (depth == 0) break; }
            }
            if (depth != 0) return poly;
            std::string arr = obj.substr(b1 + 1, b2 - b1 - 1);
            size_t pos = 0;
            while ((pos = arr.find('[', pos)) != std::string::npos) {
                size_t endp = arr.find(']', pos);
                if (endp == std::string::npos) break;
                std::string pair_s = arr.substr(pos + 1, endp - pos - 1);
                size_t comma = pair_s.find(',');
                if (comma != std::string::npos) {
                    float x = static_cast<float>(std::atof(pair_s.substr(0, comma).c_str()));
                    float y = static_cast<float>(std::atof(pair_s.substr(comma + 1).c_str()));
                    poly.emplace_back(std::clamp(x, 0.0f, 1.0f), std::clamp(y, 0.0f, 1.0f));
                }
                pos = endp + 1;
            }
            return poly;
        };
        auto extract_polys = [](const std::string& obj, const std::string& key) {
            std::vector<std::vector<std::pair<float, float>>> polygons;
            const std::string pat = "\"" + key + "\"";
            size_t pos = obj.find(pat);
            if (pos == std::string::npos) return polygons;
            const size_t start = obj.find('[', pos + pat.size());
            if (start == std::string::npos) return polygons;
            int depth = 0;
            std::vector<std::pair<float, float>> current;
            for (size_t i = start; i < obj.size(); ++i) {
                if (obj[i] == '[') {
                    ++depth;
                    if (depth == 2) current.clear();
                    else if (depth == 3) {
                        const size_t end = obj.find(']', i + 1);
                        if (end == std::string::npos) return std::vector<std::vector<std::pair<float, float>>>{};
                        const std::string pair = obj.substr(i + 1, end - i - 1);
                        const size_t comma = pair.find(',');
                        if (comma != std::string::npos) {
                            const float x = static_cast<float>(std::atof(pair.substr(0, comma).c_str()));
                            const float y = static_cast<float>(std::atof(pair.substr(comma + 1).c_str()));
                            current.emplace_back(std::clamp(x, 0.0f, 1.0f), std::clamp(y, 0.0f, 1.0f));
                        }
                    }
                } else if (obj[i] == ']') {
                    if (depth == 2 && current.size() >= 3)
                        polygons.push_back(current);
                    --depth;
                    if (depth == 0) break;
                }
            }
            return polygons;
        };
        auto split_objects = [](const std::string& arr_txt) -> std::vector<std::string> {
            std::vector<std::string> objs;
            int depth = 0;
            size_t start = std::string::npos;
            for (size_t i = 0; i < arr_txt.size(); ++i) {
                if (arr_txt[i] == '{') {
                    if (depth == 0) start = i;
                    depth++;
                } else if (arr_txt[i] == '}') {
                    depth--;
                    if (depth == 0 && start != std::string::npos) {
                        objs.push_back(arr_txt.substr(start, i - start + 1));
                        start = std::string::npos;
                    }
                }
            }
            return objs;
        };
        auto find_array_slice = [&](const std::string& key) -> std::string {
            std::string pat = "\"" + key + "\"";
            size_t p = txt.find(pat);
            if (p == std::string::npos) return "";
            size_t b1 = txt.find('[', p + pat.size());
            if (b1 == std::string::npos) return "";
            int depth = 0;
            for (size_t i = b1; i < txt.size(); ++i) {
                if (txt[i] == '[') depth++;
                else if (txt[i] == ']') {
                    depth--;
                    if (depth == 0) return txt.substr(b1, i - b1 + 1);
                }
            }
            return "";
        };

        auto parse_country = [&](const std::string& obj) {
            WorldCountry c;
            c.id = canonical_country_id(extract_str(obj, "id"));
            c.name_pl = extract_str(obj, "name_pl", c.id);
            c.iso3 = extract_str(obj, "iso3", "UNK");
            c.continent = extract_str(obj, "continent", "EU");
            c.base_pop_m = std::max(0.1f, extract_num(obj, "base_pop_m", 20.0f));
            c.base_gdp_b = std::max(1.0f, extract_num(obj, "base_gdp_b", 400.0f));
            c.base_regime = extract_str(obj, "base_regime", "PARLIAMENTARY_DEMOCRACY");
            c.local_aspect = std::clamp(extract_num(obj, "local_aspect", 1.35f), 0.1f, 10.0f);
            const auto playable_pos = obj.find("\"campaign_available\"");
            if (playable_pos != std::string::npos) {
                const auto colon = obj.find(':', playable_pos);
                c.campaign_available = colon != std::string::npos &&
                    obj.find("true", colon + 1) < obj.find_first_of(",}", colon + 1);
            }
            auto col = extract_int_arr(obj, "color_rgb");
            if (col.size() >= 3) {
                c.r = static_cast<uint8_t>(std::clamp(col[0], 0, 255));
                c.g = static_cast<uint8_t>(std::clamp(col[1], 0, 255));
                c.b = static_cast<uint8_t>(std::clamp(col[2], 0, 255));
            }
            c.world_poly_parts = extract_polys(obj, "world_polys");
            if (c.world_poly_parts.empty()) {
                auto legacy = extract_poly(obj, "world_poly");
                if (legacy.size() >= 3) c.world_poly_parts.push_back(std::move(legacy));
            }
            if (!c.world_poly_parts.empty()) c.world_poly = c.world_poly_parts.front();
            c.compute_centroid();
            c.relations_with_player = (c.id == active_country_id) ? 100 : 15;
            return c;
        };

        for (const auto& obj : split_objects(find_array_slice("countries"))) {
            WorldCountry c = parse_country(obj);
            if (!c.id.empty() && c.world_poly.size() >= 3) countries.push_back(std::move(c));
        }

        for (const auto& obj : split_objects(find_array_slice("map_countries"))) {
            WorldCountry c = parse_country(obj);
            if (!c.id.empty() && !c.world_poly_parts.empty()) map_countries.push_back(std::move(c));
        }

        for (const auto& obj : split_objects(find_array_slice("regions"))) {
            Region r;
            r.id = extract_str(obj, "id");
            r.name_pl = extract_str(obj, "name_pl", r.id);
            r.core_country_id = canonical_country_id(extract_str(obj, "country_id"));
            r.owner_country_id = r.core_country_id;
            r.controller_country_id = r.core_country_id;
            r.population_m = std::max(0.001f, extract_num(obj, "population_m", 5.0f));
            r.base_output = std::clamp(static_cast<int>(extract_num(obj, "output_index", 55.0f)), 5, 100);
            r.current_output = r.base_output;
            r.strategic_value = std::clamp(static_cast<int>(extract_num(obj, "strategic_value", 5.0f)), 1, 10);
            r.senate_zone = std::clamp(static_cast<int>(extract_num(obj, "senate_zone", 0.0f)), 0, 4);
            auto inf = extract_int_arr(obj, "infra");
            if (inf.size() >= 4) {
                r.infra_roads = std::clamp(inf[0], 5, 100);
                r.infra_rail = std::clamp(inf[1], 5, 100);
                r.infra_power = std::clamp(inf[2], 5, 100);
                r.infra_ports = std::clamp(inf[3], 5, 100);
            }
            auto res = extract_int_arr(obj, "resources");
            if (res.size() >= 4) {
                for (int k = 0; k < 4; ++k) r.resources[k] = std::clamp(res[k], 0, 100);
            }
            r.poly_parts = extract_polys(obj, "local_polys");
            if (r.poly_parts.empty()) {
                auto legacy = extract_poly(obj, "local_poly");
                if (legacy.size() >= 3) r.poly_parts.push_back(std::move(legacy));
            }
            if (!r.poly_parts.empty()) r.poly = r.poly_parts.front();
            r.compute_centroid();
            if (!r.id.empty() && r.poly.size() >= 3) regions.push_back(std::move(r));
        }
        if (map_countries.empty()) map_countries = countries;
        return !countries.empty() && !regions.empty();
    }

    void ensure_country_regions(const std::string& cid) {
        const std::string c = canonical_country_id(cid);
        for (const auto& r : regions) {
            if (r.core_country_id == c || r.controller_country_id == c) return;
        }
        // Procedural 5-region fallback matching Senate JOW zones (C/N/S/E/W)
        static const char* kSuffix[5] = {"_C", "_N", "_S", "_E", "_W"};
        static const char* kNames[5] = {"Region Centralny", "Region Polnocny", "Region Poludniowy", "Region Wschodni", "Region Zachodni"};
        static const std::pair<float, float> kPolys[5][4] = {
            {{0.35f, 0.35f}, {0.65f, 0.35f}, {0.65f, 0.65f}, {0.35f, 0.65f}},
            {{0.20f, 0.12f}, {0.80f, 0.12f}, {0.65f, 0.35f}, {0.35f, 0.35f}},
            {{0.35f, 0.65f}, {0.65f, 0.65f}, {0.80f, 0.88f}, {0.20f, 0.88f}},
            {{0.65f, 0.35f}, {0.88f, 0.22f}, {0.88f, 0.78f}, {0.65f, 0.65f}},
            {{0.12f, 0.22f}, {0.35f, 0.35f}, {0.35f, 0.65f}, {0.12f, 0.78f}},
        };
        std::string prefix = c;
        for (char& ch : prefix) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        for (int z = 0; z < 5; ++z) {
            Region r;
            r.id = prefix + kSuffix[z];
            r.name_pl = kNames[z];
            r.core_country_id = c;
            r.owner_country_id = c;
            r.controller_country_id = c;
            r.senate_zone = z;
            r.population_m = (z == 0) ? 9.5f : 5.5f;
            r.base_output = (z == 0) ? 68 : 54;
            r.current_output = r.base_output;
            r.strategic_value = (z == 0) ? 9 : 6;
            r.infra_roads = 58; r.infra_rail = 54; r.infra_power = 58; r.infra_ports = (z == 1 || z == 2) ? 62 : 28;
            r.resources = {40, 42, 38, 44};
            for (int k = 0; k < 4; ++k) r.poly.push_back(kPolys[z][k]);
            r.compute_centroid();
            regions.push_back(std::move(r));
        }
    }

    std::vector<int> country_region_indices(const std::string& cid) const {
        const std::string c = canonical_country_id(cid);
        std::vector<int> out;
        for (int i = 0; i < static_cast<int>(regions.size()); ++i) {
            if (regions[static_cast<size_t>(i)].controller_country_id == c ||
                regions[static_cast<size_t>(i)].owner_country_id == c) {
                out.push_back(i);
            }
        }
        return out;
    }

    RegionalEconomyDelta recompute_national_aggregates(const std::string& cid) {
        const std::string c = canonical_country_id(cid);
        RegionalEconomyDelta d;
        float sum_out = 0.0f, sum_inf = 0.0f, sum_unrest = 0.0f, sum_occ_resist = 0.0f;
        std::array<float, 4> sum_res = {0.0f, 0.0f, 0.0f, 0.0f};
        std::array<float, 5> zone_out = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
        std::array<int, 5> zone_cnt = {0, 0, 0, 0, 0};
        int cnt = 0;
        for (auto& r : regions) {
            if (r.controller_country_id != c) continue;
            float occ_mult = r.is_occupied ? 0.65f : 1.0f;
            float unrest_pen = (r.unrest > 20) ? std::max(0.50f, 1.0f - (r.unrest - 20) * 0.005f) : 1.0f;
            float infra_mult = 0.80f + 0.40f * (static_cast<float>(r.avg_infra()) / 100.0f);
            r.current_output = std::clamp(static_cast<int>(std::lround(r.base_output * occ_mult * unrest_pen * infra_mult)), 5, 100);

            d.total_pop_m += r.population_m;
            sum_out += static_cast<float>(r.current_output);
            sum_inf += static_cast<float>(r.avg_infra());
            sum_unrest += static_cast<float>(r.unrest);
            for (int k = 0; k < 4; ++k) sum_res[k] += static_cast<float>(r.resources[k]) * occ_mult;
            if (r.is_occupied && !r.occupied_integrated) {
                // Przeglad sensi: koszt okupacji skaluje sie ludnoscia regionu
                // (wczesniej kazdy region kosztowal tyle samo niezaleznie od ludnosci).
                // Sensi H1 war. 4: zintegrowane regiony nie zasilaja M6/oporu.
                const float pop_factor = std::clamp(r.population_m / 5.0f, 0.5f, 3.0f);
                d.occupied_regions++;
                d.occupied_pop_m += r.population_m;
                sum_occ_resist += static_cast<float>(r.unrest) * r.population_m;
                d.security_cost_pct += (0.45f + (r.unrest * 0.01f)) * pop_factor;
            } else {
                d.owned_regions++;
                if (r.unrest >= 35) d.security_cost_pct += (r.unrest - 30) * 0.006f;
            }
            int z = std::clamp(r.senate_zone, 0, 4);
            zone_out[z] += static_cast<float>(r.current_output);
            zone_cnt[z]++;
            cnt++;
        }
        if (cnt > 0) {
            d.effective_output_avg = sum_out / static_cast<float>(cnt);
            d.avg_infra = sum_inf / static_cast<float>(cnt);
            d.unrest_avg = sum_unrest / static_cast<float>(cnt);
            if (d.occupied_pop_m > 0.0f)
                d.occupied_resistance = std::clamp(sum_occ_resist / d.occupied_pop_m, 0.0f, 100.0f);
            for (int k = 0; k < 4; ++k) d.resource_avgs[k] = std::clamp(static_cast<int>(std::lround(sum_res[k] / static_cast<float>(cnt))), 0, 100);
            for (int z = 0; z < 5; ++z) {
                if (zone_cnt[z] > 0)
                    d.senate_zone_weights[z] = std::clamp((zone_out[z] / static_cast<float>(zone_cnt[z])) / 60.0f, 0.6f, 1.5f);
            }
        }
        return d;
    }

    bool start_regional_project(int region_idx, RegionProjectType pt, int& out_pc_cost, std::string& out_msg) {
        if (region_idx < 0 || region_idx >= static_cast<int>(regions.size())) {
            out_msg = "Nieprawidlowy region.";
            return false;
        }
        auto& r = regions[static_cast<size_t>(region_idx)];
        if (r.active_project >= 0 && r.project_turns_left > 0) {
            out_msg = "Region " + r.name_pl + " realizuje juz projekt (" + std::to_string(r.project_turns_left) + " t.).";
            return false;
        }
        const int budget_cost = project_budget_cost(pt);
        if (budget_cost <= 0 || r.local_budget < budget_cost) {
            out_msg = "Za malo budzetu lokalnego w regionie " + r.name_pl + " (wymaga " +
                      std::to_string(budget_cost) + " pkt.).";
            return false;
        }
        out_pc_cost = project_pc_cost(pt);
        r.local_budget -= budget_cost;
        r.active_project = static_cast<int>(pt);
        r.project_turns_left = project_turns(pt);
        out_msg = "Rozpoczeto: " + std::string(project_name_pl(pt)) + " w " + r.name_pl +
                  " (-" + std::to_string(out_pc_cost) + " PC, -" + std::to_string(budget_cost) +
                  " pkt. budzetu, " + std::to_string(r.project_turns_left) + " t.).";
        return true;
    }

    bool grant_regional_budget(int region_idx, std::string& out_msg) {
        if (region_idx < 0 || region_idx >= static_cast<int>(regions.size())) {
            out_msg = "Nieprawidlowy region.";
            return false;
        }
        auto& r = regions[static_cast<size_t>(region_idx)];
        const int grant = std::min(35, 100 - r.local_budget);
        if (grant <= 0) {
            out_msg = "Budzet lokalny regionu " + r.name_pl + " jest juz pelny.";
            return false;
        }
        r.local_budget += grant;
        r.unrest = std::max(0, r.unrest - 3);
        out_msg = "Przekazano " + std::to_string(grant) + " pkt. budzetu lokalnego do " +
                  r.name_pl + "; niepokoje spadly o 3.";
        return true;
    }

    bool pacify_or_autonomy(int region_idx, bool grant_autonomy, std::string& out_msg) {
        if (region_idx < 0 || region_idx >= static_cast<int>(regions.size())) return false;
        auto& r = regions[static_cast<size_t>(region_idx)];
        if (grant_autonomy) {
            r.autonomy = std::min(100, r.autonomy + 25);
            r.unrest = std::max(0, r.unrest - 18);
            out_msg = "Przyznano autonomie regionowi " + r.name_pl + " (-18 niepokojow, autonomia " + std::to_string(r.autonomy) + "%).";
        } else {
            r.unrest = std::max(0, r.unrest - 22);
            r.autonomy = std::max(0, r.autonomy - 8);
            out_msg = "Wzmocniono bezpieczenstwo w " + r.name_pl + " (-22 niepokojow).";
        }
        recompute_national_aggregates(active_country_id);
        return true;
    }

    bool transfer_region_control(const std::string& region_id, const std::string& new_owner,
                                 const std::string& new_controller, bool as_occupation, std::string& out_msg) {
        for (auto& r : regions) {
            if (r.id != region_id) continue;
            r.owner_country_id = canonical_country_id(new_owner);
            r.controller_country_id = canonical_country_id(new_controller);
            r.is_occupied = as_occupation || (r.owner_country_id != r.core_country_id);
            if (r.is_occupied) r.unrest = std::min(100, r.unrest + 35);
            else r.unrest = std::max(0, r.unrest - 12);
            last_territorial_log = "Zmiana kontroli: " + r.name_pl + " -> " + r.controller_country_id +
                                   (r.is_occupied ? " [OKUPACJA]" : " [INTEGRACJA]");
            out_msg = last_territorial_log;
            recompute_national_aggregates(active_country_id);
            return true;
        }
        out_msg = "Nie znaleziono regionu: " + region_id;
        return false;
    }

    RegionalEconomyDelta step_turn(const std::string& cid) {
        const std::string c = canonical_country_id(cid);
        ++world_tick; // P5H.3
        for (auto& r : regions) {
            if (r.controller_country_id != c) continue;
            if (r.owner_country_id == c) r.local_budget = std::min(100, r.local_budget + 8);
            if (r.active_project >= 0 && r.project_turns_left > 0) {
                r.project_turns_left--;
                if (r.project_turns_left == 0) {
                    auto pt = static_cast<RegionProjectType>(r.active_project);
                    RegionProjectEvent ev;
                    ev.region_index = static_cast<int>(&r - regions.data());
                    ev.region_name = r.name_pl;
                    ev.project_type = r.active_project;
                    pending_project_events.push_back(std::move(ev));
                    if (pt == RegionProjectType::RAIL_CORRIDOR) {
                        r.infra_rail = std::min(100, r.infra_rail + 14);
                        r.base_output = std::min(100, r.base_output + 4);
                    } else if (pt == RegionProjectType::POWER_GRID) {
                        r.infra_power = std::min(100, r.infra_power + 16);
                        r.resources[1] = std::min(100, r.resources[1] + 6);
                    } else if (pt == RegionProjectType::INDUSTRIAL_HUB) {
                        r.base_output = std::min(100, r.base_output + 9);
                        r.resources[0] = std::min(100, r.resources[0] + 6);
                        r.resources[2] = std::min(100, r.resources[2] + 6);
                    } else if (pt == RegionProjectType::TECH_PARK) {
                        r.base_output = std::min(100, r.base_output + 8);
                        r.resources[3] = std::min(100, r.resources[3] + 12);
                    } else if (pt == RegionProjectType::PORT_LOGISTICS) {
                        r.infra_ports = std::min(100, r.infra_ports + 14);
                        r.infra_roads = std::min(100, r.infra_roads + 10);
                    }
                    r.unrest = std::max(0, r.unrest - 4);
                    r.local_budget = std::min(100, r.local_budget + 8);
                    r.active_project = -1;
                }
            }
            if (r.is_occupied) {
                // Przeglad sensi: opor ludnosci, nie instytucji — gesta ludnosc
                // regionu wiecej niepokoju pod okupacja (do +2/ture przy 24M+).
                const int pop_pressure = std::clamp(static_cast<int>(r.population_m / 12.0f), 0, 2);
                r.unrest = std::clamp(r.unrest + (r.autonomy >= 50 ? 1 : 3) + pop_pressure, 0, 100);
                // P5H.3: mechanika ruchu oporu — narastajacy niepokoj okupowanego
                // regionu degraduje infrastrukture i baze produkcyjna.
                if (r.unrest >= 55 && (world_tick % 3 == 0)) {
                    if (r.infra_roads > 10) r.infra_roads -= 2;
                    if (r.infra_rail > 10) r.infra_rail -= 1;
                }
                if (r.unrest >= 75 && (world_tick % 6 == 0))
                    r.base_output = std::max(5, r.base_output - 1);
            } else if (r.local_budget < 25) {
                // P5H.1: glod budzetowy — zaniedbana alokacja regionalna zasila niepokoje.
                r.unrest = std::clamp(r.unrest + 1, 0, 100);
            } else if (r.unrest > 6) {
                r.unrest = std::max(6, r.unrest - 2);
            }
        }
        return recompute_national_aggregates(c);
    }

    std::vector<std::string> serialize_lines() const {
        std::vector<std::string> lines;
        lines.push_back("worldmeta|" + active_country_id);
        for (const auto& r : regions) {
            std::ostringstream ss;
            ss << "reg|" << r.id << "|" << r.owner_country_id << "|" << r.controller_country_id
               << "|" << (r.is_occupied ? 1 : 0) << "|" << r.base_output << "|" << r.unrest
               << "|" << r.autonomy << "|" << r.infra_roads << "|" << r.infra_rail
               << "|" << r.infra_power << "|" << r.infra_ports
               << "|" << r.resources[0] << "|" << r.resources[1] << "|" << r.resources[2] << "|" << r.resources[3]
               << "|" << r.active_project << "|" << r.project_turns_left << "|" << r.local_budget;
            lines.push_back(ss.str());
            // MAP-GS fala B: kryzys regionalny jako osobna linia (dopisek na
            // koncu — stary save wczytuje sie bez zmian, nowe pola opcjonalne).
            if (!r.crisis_type.empty() && r.crisis_turns_left > 0)
                lines.push_back("crisis|" + r.id + "|" + r.crisis_type + "|" +
                                std::to_string(r.crisis_turns_left));
            // W2 (sensi H1 war. 4): integracja okupacji jako osobna linia
            // (dopisek na koncu — stary save wczytuje sie bez zmian).
            if (r.is_occupied && r.occupied_integrated)
                lines.push_back("regint|" + r.id + "|1");
        }
        // WOJ-1 KON: stan wojen (wzorzec append — stare save'y bez zmian).
        for (const auto& w : wars)
            lines.push_back("war|" + w.a + "|" + w.b + "|" + std::to_string(w.start_turn) +
                            "|" + w.casus_id + "|" + std::to_string(w.state));
        const auto& persisted_countries = map_countries.empty() ? countries : map_countries;
        for (const auto& wc : persisted_countries) {
            lines.push_back("wcountry|" + wc.id + "|" + std::to_string(wc.relations_with_player) +
                "|" + std::to_string(wc.influence_with_player) +
                "|" + std::to_string(wc.trade_agreement ? 1 : 0) +
                "|" + std::to_string(wc.non_aggression_pact ? 1 : 0) +
                "|" + std::to_string(wc.alliance ? 1 : 0) +
                "|" + std::to_string(wc.trade_turns_remaining) +
                "|" + std::to_string(wc.non_aggression_turns_remaining) +
                "|" + std::to_string(wc.alliance_turns_remaining) +
                "|" + std::to_string(wc.sanctioned_by_player ? 1 : 0) +
                "|" + std::to_string(wc.sanctions_turns_remaining) +
                "|" + std::to_string(wc.negotiation_stage) +
                "|" + std::to_string(wc.negotiation_treaty) +
                "|" + std::to_string(wc.negotiation_duration) +
                "|" + std::to_string(wc.negotiation_aid_cost) +
                "|" + std::to_string(wc.defensive_pact ? 1 : 0) +
                "|" + std::to_string(wc.defensive_pact_turns_remaining) +
                "|" + std::to_string(wc.trade_auto_renew) +
                "|" + std::to_string(wc.non_aggression_auto_renew) +
                "|" + std::to_string(wc.alliance_auto_renew) +
                "|" + std::to_string(wc.defensive_pact_auto_renew) +
                "|" + wc.personality +
                "|" + std::to_string(wc.ai_last_decision_turn) +
                // MAP-GS A4: score wplywu na koncu linii (stare save'y bez
                // tego pola laduja z infl_score=-1 i licza sie od nowa).
                "|" + std::to_string(wc.infl_score));
            for (const auto& dec : wc.decision_history)
                lines.push_back("dhist|" + wc.id + "|" + std::to_string(dec.turn) + "|" +
                                dec.target_id + "|" + dec.action + "|" + std::to_string(dec.score));
        }
        for (const auto& kv : relation_matrix) {
            const auto& rel = kv.second;
            lines.push_back("rel|" + kv.first.first + "|" + kv.first.second + "|" +
                            std::to_string(rel.relations) + "|" +
                            std::to_string(rel.influence_a_on_b) + "|" +
                            std::to_string(rel.influence_b_on_a) + "|" +
                            std::to_string(rel.last_interaction_turn));
        }
        for (const auto& entry : diplo_log)
            lines.push_back("dlog|" + std::to_string(entry.turn) + "|" + entry.action_pl +
                            "|" + entry.country_pl + "|" + std::to_string(entry.relation_delta));
        if (!relations_trend.empty()) {
            std::string trend = "rtrend|";
            for (size_t i = 0; i < relations_trend.size(); ++i)
                trend += (i ? "," : "") + std::to_string(relations_trend[i]);
            lines.push_back(trend);
        }
        for (const auto& ap : aid_packages)
            lines.push_back("aid|" + std::to_string(static_cast<int>(ap.type)) + "|" + ap.donor + "|" +
                            ap.recipient + "|" + std::to_string(ap.amount_b) + "|" +
                            std::to_string(ap.duration_turns) + "|" + std::to_string(ap.turns_remaining) + "|" +
                            ap.purpose);
        return lines;
    }

    void deserialize_line(const std::string& ln) {
        // P3 (perf): mapa id->indeks budowana raz na seria linii save'a
        // zamiast liniowego skanu regions (do ~2,4k) na kazda linie reg|.
        if (!region_index_valid) {
            region_index_by_id.clear();
            region_index_by_id.reserve(regions.size());
            for (size_t i = 0; i < regions.size(); ++i)
                if (!regions[i].id.empty()) region_index_by_id.emplace(regions[i].id, i);
            region_index_valid = true;
        }
        std::stringstream ss(ln);
        std::string tag;
        std::getline(ss, tag, '|');
        if (tag == "reg") {
            std::string id, own, ctrl, occ, bout, unr, aut, ir, il, ip, ipo, r0, r1, r2, r3, ap, pt, budget;
            std::getline(ss, id, '|'); std::getline(ss, own, '|'); std::getline(ss, ctrl, '|');
            std::getline(ss, occ, '|'); std::getline(ss, bout, '|'); std::getline(ss, unr, '|');
            std::getline(ss, aut, '|'); std::getline(ss, ir, '|'); std::getline(ss, il, '|');
            std::getline(ss, ip, '|'); std::getline(ss, ipo, '|');
            std::getline(ss, r0, '|'); std::getline(ss, r1, '|'); std::getline(ss, r2, '|'); std::getline(ss, r3, '|');
            std::getline(ss, ap, '|'); std::getline(ss, pt, '|'); std::getline(ss, budget, '|');
            const auto ridx = region_index_by_id.find(id);
            if (ridx != region_index_by_id.end()) {
                Region& r = regions[ridx->second];
                if (!own.empty()) r.owner_country_id = own;
                if (!ctrl.empty()) r.controller_country_id = ctrl;
                r.is_occupied = (!occ.empty() && std::atoi(occ.c_str()) != 0);
                if (!bout.empty()) r.base_output = std::clamp(std::atoi(bout.c_str()), 5, 100);
                if (!unr.empty()) r.unrest = std::clamp(std::atoi(unr.c_str()), 0, 100);
                if (!aut.empty()) r.autonomy = std::clamp(std::atoi(aut.c_str()), 0, 100);
                if (!ir.empty()) r.infra_roads = std::clamp(std::atoi(ir.c_str()), 5, 100);
                if (!il.empty()) r.infra_rail = std::clamp(std::atoi(il.c_str()), 5, 100);
                if (!ip.empty()) r.infra_power = std::clamp(std::atoi(ip.c_str()), 5, 100);
                if (!ipo.empty()) r.infra_ports = std::clamp(std::atoi(ipo.c_str()), 5, 100);
                if (!r0.empty()) r.resources[0] = std::clamp(std::atoi(r0.c_str()), 0, 100);
                if (!r1.empty()) r.resources[1] = std::clamp(std::atoi(r1.c_str()), 0, 100);
                if (!r2.empty()) r.resources[2] = std::clamp(std::atoi(r2.c_str()), 0, 100);
                if (!r3.empty()) r.resources[3] = std::clamp(std::atoi(r3.c_str()), 0, 100);
                if (!ap.empty()) r.active_project = std::atoi(ap.c_str());
                if (!pt.empty()) r.project_turns_left = std::max(0, std::atoi(pt.c_str()));
                if (!budget.empty()) r.local_budget = std::clamp(std::atoi(budget.c_str()), 0, 100);
            }
        } else if (tag == "crisis") {
            // MAP-GS fala B: kryzys regionalny (opcjonalna linia; stare save'i jej nie maja).
            std::string cid, ctype, cturns;
            std::getline(ss, cid, '|'); std::getline(ss, ctype, '|'); std::getline(ss, cturns, '|');
            if (!ctype.empty()) {
                const auto ridx = region_index_by_id.find(cid);
                if (ridx != region_index_by_id.end()) {
                    Region& r = regions[ridx->second];
                    r.crisis_type = ctype;
                    r.crisis_turns_left = std::max(0, std::atoi(cturns.c_str()));
                }
            }
        } else if (tag == "regint") {
            // W2 (sensi H1 war. 4): integracja okupacji (opcjonalna linia;
            // stare save'i jej nie maja = domyslnie nie zintegrowany).
            std::string cid, cval;
            std::getline(ss, cid, '|'); std::getline(ss, cval, '|');
            const auto ridx = region_index_by_id.find(cid);
            if (ridx != region_index_by_id.end()) {
                Region& r = regions[ridx->second];
                r.occupied_integrated = !cval.empty() && std::atoi(cval.c_str()) != 0;
            }
        } else if (tag == "war") {
            // WOJ-1 KON: wojna (opcjonalna linia; stare save'i jej nie maja).
            std::string wa, wb, wturn, wcasus, wstate;
            std::getline(ss, wa, '|'); std::getline(ss, wb, '|'); std::getline(ss, wturn, '|');
            std::getline(ss, wcasus, '|'); std::getline(ss, wstate, '|');
            if (!wa.empty() && !wb.empty()) {
                WarState w;
                w.a = canonical_country_id(wa);
                w.b = canonical_country_id(wb);
                w.start_turn = std::max(0, std::atoi(wturn.c_str()));
                w.casus_id = wcasus;
                w.state = static_cast<uint8_t>(std::clamp(std::atoi(wstate.c_str()), 0, 255));
                wars.push_back(std::move(w));
            }
        } else if (tag == "wcountry") {
            std::string id, rel, influence, trade, non_aggression, allied;
            std::string trade_turns, non_aggression_turns, alliance_turns, sanctioned, sanctions_turns;
            std::string negotiation_stage, negotiation_treaty, negotiation_duration, negotiation_aid_cost;
            std::string defensive, defensive_turns, trade_renew, na_renew, al_renew, dp_renew;
            std::string personality_s, last_decision_s;
            std::getline(ss, id, '|'); std::getline(ss, rel, '|');
            std::getline(ss, influence, '|'); std::getline(ss, trade, '|');
            std::getline(ss, non_aggression, '|'); std::getline(ss, allied, '|');
            std::getline(ss, trade_turns, '|'); std::getline(ss, non_aggression_turns, '|');
            std::getline(ss, alliance_turns, '|'); std::getline(ss, sanctioned, '|');
            std::getline(ss, sanctions_turns, '|');
            std::getline(ss, negotiation_stage, '|'); std::getline(ss, negotiation_treaty, '|');
            std::getline(ss, negotiation_duration, '|'); std::getline(ss, negotiation_aid_cost, '|');
            std::getline(ss, defensive, '|'); std::getline(ss, defensive_turns, '|');
            std::getline(ss, trade_renew, '|'); std::getline(ss, na_renew, '|');
            std::getline(ss, al_renew, '|'); std::getline(ss, dp_renew, '|');
            std::getline(ss, personality_s, '|'); std::getline(ss, last_decision_s, '|');
            std::string infl_s;
            std::getline(ss, infl_s, '|'); // MAP-GS A4: opcjonalny score wplywu
            auto restore = [&](std::vector<WorldCountry>& list) {
                for (auto& wc : list) {
                    if (wc.id != canonical_country_id(id)) continue;
                    if (!rel.empty()) wc.relations_with_player = std::clamp(std::atoi(rel.c_str()), -100, 100);
                    if (!influence.empty()) wc.influence_with_player = std::clamp(std::atoi(influence.c_str()), 0, 100);
                    if (!trade.empty()) wc.trade_agreement = std::atoi(trade.c_str()) != 0;
                    if (!non_aggression.empty()) wc.non_aggression_pact = std::atoi(non_aggression.c_str()) != 0;
                    if (!allied.empty()) wc.alliance = std::atoi(allied.c_str()) != 0;
                    if (!trade_turns.empty()) wc.trade_turns_remaining = std::clamp(std::atoi(trade_turns.c_str()), 0, 1000);
                    if (!non_aggression_turns.empty()) wc.non_aggression_turns_remaining = std::clamp(std::atoi(non_aggression_turns.c_str()), 0, 1000);
                    if (!alliance_turns.empty()) wc.alliance_turns_remaining = std::clamp(std::atoi(alliance_turns.c_str()), 0, 1000);
                    if (!sanctioned.empty()) wc.sanctioned_by_player = std::atoi(sanctioned.c_str()) != 0;
                    if (!sanctions_turns.empty()) wc.sanctions_turns_remaining = std::clamp(std::atoi(sanctions_turns.c_str()), 0, 1000);
                    if (!negotiation_stage.empty()) wc.negotiation_stage = std::clamp(std::atoi(negotiation_stage.c_str()), 0, 2);
                    if (!negotiation_treaty.empty()) wc.negotiation_treaty = std::clamp(std::atoi(negotiation_treaty.c_str()), 0, 4);
                    if (!negotiation_duration.empty()) wc.negotiation_duration = std::clamp(std::atoi(negotiation_duration.c_str()), 0, 1000);
                    if (!negotiation_aid_cost.empty()) wc.negotiation_aid_cost = std::clamp(std::atoi(negotiation_aid_cost.c_str()), 0, 20);
                    if (!defensive.empty()) wc.defensive_pact = std::atoi(defensive.c_str()) != 0;
                    if (!defensive_turns.empty()) wc.defensive_pact_turns_remaining = std::clamp(std::atoi(defensive_turns.c_str()), 0, 1000);
                    if (!trade_renew.empty()) wc.trade_auto_renew = static_cast<uint8_t>(std::clamp(std::atoi(trade_renew.c_str()), 0, 2));
                    if (!na_renew.empty()) wc.non_aggression_auto_renew = static_cast<uint8_t>(std::clamp(std::atoi(na_renew.c_str()), 0, 2));
                    if (!al_renew.empty()) wc.alliance_auto_renew = static_cast<uint8_t>(std::clamp(std::atoi(al_renew.c_str()), 0, 2));
                    if (!dp_renew.empty()) wc.defensive_pact_auto_renew = static_cast<uint8_t>(std::clamp(std::atoi(dp_renew.c_str()), 0, 2));
                    if (!personality_s.empty()) wc.personality = personality_s;
                    if (!last_decision_s.empty()) wc.ai_last_decision_turn = std::max(0, std::atoi(last_decision_s.c_str()));
                    if (!infl_s.empty()) wc.infl_score = std::clamp(std::atoi(infl_s.c_str()), -1, 100);
                }
            };
            restore(countries);
            restore(map_countries);
        } else if (tag == "dlog") {
            std::string turn_s, action_pl, country_pl, delta_s;
            std::getline(ss, turn_s, '|'); std::getline(ss, action_pl, '|');
            std::getline(ss, country_pl, '|'); std::getline(ss, delta_s, '|');
            if (!action_pl.empty() && !country_pl.empty()) {
                diplo_log.push_back(DiploLogEntry{std::atoi(turn_s.c_str()), action_pl,
                                                  country_pl, std::atoi(delta_s.c_str())});
                if (diplo_log.size() > 12) diplo_log.resize(12);
            }
        } else if (tag == "rtrend") {
            std::string value;
            while (std::getline(ss, value, ',') && relations_trend.size() < 40)
                relations_trend.push_back(std::clamp(std::atoi(value.c_str()), -100, 100));
        } else if (tag == "dhist") {
            std::string cid, turn_s, target, action, score_s;
            std::getline(ss, cid, '|'); std::getline(ss, turn_s, '|'); std::getline(ss, target, '|');
            std::getline(ss, action, '|'); std::getline(ss, score_s, '|');
            if (!cid.empty() && !action.empty()) {
                for (auto& list : {&countries, &map_countries}) {
                    for (auto& wc : *list) {
                        if (wc.id != canonical_country_id(cid)) continue;
                        wc.decision_history.push_back(DiplomaticDecision{
                            std::atoi(turn_s.c_str()), target, action,
                            std::clamp(std::atoi(score_s.c_str()), 0, 100)});
                        if (wc.decision_history.size() > 8) wc.decision_history.resize(8);
                    }
                }
            }
        } else if (tag == "rel") {
            std::string a, b, rel_s, inf_ab, inf_ba, last_turn;
            std::getline(ss, a, '|'); std::getline(ss, b, '|'); std::getline(ss, rel_s, '|');
            std::getline(ss, inf_ab, '|'); std::getline(ss, inf_ba, '|'); std::getline(ss, last_turn, '|');
            if (!a.empty() && !b.empty()) {
                DiplomaticRelation rel;
                rel.relations = std::clamp(std::atoi(rel_s.c_str()), -100, 100);
                rel.influence_a_on_b = std::clamp(std::atoi(inf_ab.c_str()), 0, 100);
                rel.influence_b_on_a = std::clamp(std::atoi(inf_ba.c_str()), 0, 100);
                rel.last_interaction_turn = static_cast<uint64_t>(std::max(0, std::atoi(last_turn.c_str())));
                relation_matrix[relation_key(a, b)] = rel;
            }
        } else if (tag == "aid") {
            // Plan 6.4.3: odtworzenie aktywnych pakietow pomocy (linie opcjonalne —
            // starsze save'y bez nich laduja z pusta lista).
            std::string type_s, donor, recipient, amount_s, dur_s, rem_s, purpose;
            std::getline(ss, type_s, '|'); std::getline(ss, donor, '|'); std::getline(ss, recipient, '|');
            std::getline(ss, amount_s, '|'); std::getline(ss, dur_s, '|'); std::getline(ss, rem_s, '|');
            std::getline(ss, purpose, '|');
            if (!recipient.empty() && !type_s.empty()) {
                AidPackage ap;
                const int t = std::clamp(std::atoi(type_s.c_str()), 0, 2);
                ap.type = static_cast<AidType>(t);
                ap.donor = donor.empty() ? "gracz" : donor;
                ap.recipient = recipient;
                ap.amount_b = amount_s.empty() ? 5.0f : std::clamp(static_cast<float>(std::atof(amount_s.c_str())), 0.0f, 500.0f);
                ap.duration_turns = dur_s.empty() ? 4 : std::max(1, std::atoi(dur_s.c_str()));
                ap.turns_remaining = rem_s.empty() ? ap.duration_turns
                                                   : std::clamp(std::atoi(rem_s.c_str()), 0, ap.duration_turns);
                ap.purpose = purpose.empty() ? "pakiet pomocy" : purpose;
                if (ap.turns_remaining > 0) aid_packages.push_back(std::move(ap));
            }
        }
    }

private:
    void seed_default_countries() {
        WorldCountry pl;
        pl.id = "poland"; pl.name_pl = "Polska"; pl.iso3 = "POL"; pl.continent = "EU";
        pl.r = 225; pl.g = 29; pl.b = 72; pl.base_pop_m = 37.6f; pl.base_gdp_b = 811.0f;
        pl.world_poly = {{0.45f, 0.28f}, {0.58f, 0.28f}, {0.58f, 0.42f}, {0.45f, 0.42f}};
        pl.compute_centroid();
        countries.push_back(std::move(pl));
    }
};

} // namespace d4gse::world
