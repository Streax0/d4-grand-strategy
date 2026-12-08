// D4GSE — WarEngine: stan wojny data-driven (WOJ-1 KON, plan 2010 T2.2).
// Wypowiedzenie: AI (kryzys + relacje) lub gracz (ustawa przez pipeline parlamentu).
// Front = lista regionow kontrolowanych przez strony (bez grafu sasiedztwa —
// graf data v3 to AMB; KON wybiera region o najwyzszej wartosci strategicznej).
// Przejmowanie wylacznie przez istniejacy transfer_region_control (world.hpp).
// Kapitulacja/rozejm = fazy konca; zapis liniami "war|" (wzorzec append).
#pragma once

#include "d4gse_json.hpp"
#include "d4gse_world.hpp"
#include "d4gse_wai.hpp"
#include "d4gse_defence.hpp"

#include <algorithm>
#include <cstdint>
#include <map>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

namespace d4gse::war {

struct WarPair {
    std::string a;              // inicjator (moze byc gracz)
    std::string b;              // obrońca
    int start_turn = 0;
    std::string casus_id;       // typ kryzysu z crises.json albo "parliament_vote"
    std::string casus_region;   // region kryzysu (kontekst, informeuje UI)
    int last_resolve_turn = 0;
    int transfers_a = 0;        // zdobycze strony a (kontrola)
    int transfers_b = 0;
};

class WarEngine {
public:
    std::vector<WarPair> wars;      // aktywne wojny (gracz + obserwowane AI-AI)
    int war_support = 50;           // 0-100, licznik modu gracza (nie neuron gry)
    int last_war_end_turn = -1000;  // cooldown wojen AI
    std::vector<std::pair<std::string, float>> pending_neuron_deltas;

    // --- progi z war_rules.json (dane, nie logika) ---
    int casus_relations_threshold = -50;
    int resolve_every_turns = 4;
    int capitulation_region_pct = 60;
    int white_peace_max_turns = 12;
    int player_declare_pc_cost = 5;
    int white_peace_pc_cost = 3;
    int player_declare_readiness_req = 35;
    int ai_war_cooldown_turns = 24;
    float readiness_weight = 0.5f;
    float stability_weight = 0.3f;
    float treaty_weight = 0.2f;
    int war_support_win_step = 5;
    int war_support_loss_step = -6;
    int max_ai_ai_wars = 1;
    // W1: justyfikacja celu wojny (plan 1745, sensi H1). Stale w war_rules.json.
    int justify_pc_cost = 4;          // koszt bazowy (mnoznik M-IN1 przy probie)
    int justify_turns = 8;            // timer bazowy (mnoznik M-IN1)
    int justify_cooldown_turns = 12;  // cooldown per cel (biegnie tez po anulowaniu)
    int casus_validity_turns = 60;    // termin waznosci casusu "justified" (sensi H1)
    int regions_per_resolve = 1;      // W2: regiony na jedno rozstrzygniecie frontu (szkic, review opti)
    // W1 kappi: gwarancja niepodleglosci + dziennik wojny.
    int guarantee_pc_cost = 2;        // koszt PC gwarancji (M9: FR +0,03 raz na cel)
    int diary_cap = 40;               // max wpisow dziennika wojny (najnowsze u gory)
    std::string justify_moral_text;   // tekst ryzyka moralnego M8 (modal uzasadnienia)
    float last_democracy = 0.5f;      // odczyt Democracy z ostatniej akcji (UI: pasmo M-IN1)
    // Sensi H1 war. 1c: cap kumulatywny delt M8 per cel (epizody justify, dane).
    float justify_m8_max_per_target = 0.06f;
    // W1: wagi war score (peace_conference.json; brak pliku = defaulty draftu W2).
    float ws_per_occupied_region = 6.0f;
    float ws_stalemate_decay = 1.0f;
    float ws_max_score = 100.0f;

    bool data_ok() const { return loaded_; }

    // --- W1: justyfikacja celu wojny (HOI4-style; gracz, jedna naraz) ---
    struct JustifyState {
        std::string target;
        int start_turn = 0;
        int end_turn = 0;      // start_turn + timer (po mnozniku IN1)
        bool active = false;
    };
    // Zdarzenia dla parlamentu/overlay (most M8): "JUSTIFY_COMPLETED|<cel>".
    std::vector<std::string> justify_events;

    bool has_pending_justify() const { return justify_.active; }
    const JustifyState& justify_state() const { return justify_; }
    int justify_cooldown_left(const std::string& target, int turn) const {
        auto it = justify_cooldown_.find(target);
        if (it == justify_cooldown_.end() || it->second <= turn) return 0;
        return it->second - turn;
    }
    int casus_valid_left(const std::string& target, int turn) const {
        auto it = casus_valid_.find(target);
        if (it == casus_valid_.end() || it->second <= turn) return 0;
        return it->second - turn;
    }
    bool has_justified_casus(const std::string& target, int turn) const {
        return casus_valid_left(target, turn) > 0;
    }

    // Bramki startu justyfikacji (powody blokady — wzorzec hotfixu FOCUS).
    bool start_justify(const std::string& target, int turn, float cost_timer_mult,
                       int readiness, std::string& reason) {
        if (justify_.active) {
            reason = "Justyfikacja w toku do T+" + std::to_string(justify_.end_turn) +
                     " (cel: " + justify_.target + ")";
            return false;
        }
        if (justify_cooldown_left(target, turn) > 0) {
            reason = "Nastepna mozliwa na ten cel: T+" +
                     std::to_string(turn + justify_cooldown_left(target, turn));
            return false;
        }
        if (readiness < player_declare_readiness_req) {
            reason = "Wymaga gotowosci >= " + std::to_string(player_declare_readiness_req) +
                     " (jest " + std::to_string(readiness) + " — za nisko)";
            return false;
        }
        if (target.empty()) { reason = "Brak wybranego celu."; return false; }
        justify_.target = target;
        justify_.start_turn = turn;
        justify_.end_turn = turn + std::max(1, static_cast<int>(std::lround(
                                        static_cast<float>(justify_turns) * cost_timer_mult)));
        justify_.active = true;
        return true;
    }

    // Anulowanie: casusu nie ma; cooldown per cel biegnie dalej od kamienia
    // milowego timera (sensi H1 war. 1; UI pokazuje "Cooldown mimo anulowania").
    bool cancel_justify(std::string& reason) {
        if (!justify_.active) { reason = "Brak trwajacej justyfikacji."; return false; }
        const int cooldown_until = justify_.end_turn + justify_cooldown_turns;
        justify_cooldown_[justify_.target] = cooldown_until;
        reason = "Justyfikacja anulowana; cooldown mimo anulowania do T+" +
                 std::to_string(cooldown_until);
        justify_.active = false;
        justify_.target.clear();
        return true;
    }

    // Krok timera justyfikacji: ukonczenie -> casus justified + zdarzenie M8
    // (delta InternationalTrade odpala raz na UKONCZONA justyfikacje; sensi H1
    // war. 1c: tylko dopoki cap kumulatywny per cel nie jest wyczerpany).
    void step_justify(int turn) {
        if (!justify_.active || turn < justify_.end_turn) return;
        const std::string target = justify_.target;
        justify_.active = false;
        justify_.target.clear();
        casus_valid_[target] = turn + casus_validity_turns;   // termin waznosci casusu (sensi H1)
        justify_cooldown_[target] = turn + justify_cooldown_turns;
        if (m8_has_room(target)) {
            justify_events.push_back("JUSTIFY_COMPLETED|" + target);
            diary_add(turn, "", "Justyfikacja celu wojny zakonczona: " + target +
                      " (casus wazny do T+" + std::to_string(turn + casus_validity_turns) +
                      "; M8: InternationalTrade -0,02).", "IT -0.02");  // W1 kappi
        } else {
            // Cap moralny M8 dla tego celu wyczerpany: casus jest, delty brak.
            diary_add(turn, "", "Justyfikacja celu wojny zakonczona: " + target +
                      " (casus wazny do T+" + std::to_string(turn + casus_validity_turns) +
                      "; cap moralny M8 dla tego celu wyczerpany).", "");
        }
    }

    // Sensi H1 war. 1c: cap kumulatywny delt M8 per cel; ksiegowanie w parlament
    // po m8_complete (wielkosc delty z integration.ini, most zostaje u integru).
    bool m8_has_room(const std::string& target) const {
        auto it = m8_cum_.find(target);
        return it == m8_cum_.end() || it->second < justify_m8_max_per_target - 1e-4f;
    }
    void m8_add(const std::string& target, float delta) { m8_cum_[target] += std::fabs(delta); }

    // W1: war score dwustronny pary (0..ws_max_score na strone). Zdobycze =
    // transfery okupacji; dlugi impas zjada oba score'y (stalemate decay).
    struct WarScore { float a = 0.0f; float b = 0.0f; };
    WarScore war_score_pair(const WarPair& w, int turn) const {
        const float decay = static_cast<float>(std::max(0, turn - w.start_turn)) * ws_stalemate_decay;
        WarScore s;
        s.a = std::min(ws_max_score, std::max(0.0f, w.transfers_a * ws_per_occupied_region - decay));
        s.b = std::min(ws_max_score, std::max(0.0f, w.transfers_b * ws_per_occupied_region - decay));
        return s;
    }
    // Przewaga -1 (wygrywa b) .. +1 (wygrywa a) — bar dwustronny dziennika/frontu.
    static float war_score_advantage(const WarScore& s) {
        const float sum = s.a + s.b;
        return sum < 1e-4f ? 0.0f : std::clamp((s.a - s.b) / sum, -1.0f, 1.0f);
    }

    void consume_justify_events(std::vector<std::string>& out) {
        auto ev = std::move(justify_events);
        justify_events.clear();
        out = std::move(ev);
    }

    // --- W1 kappi: dziennik wojny (modal z wiersza WOJNA; cap z danych) ---
    struct DiaryEntry {
        int turn = 0;
        std::string pair_key;   // min_id_max_id (filtr per wojna)
        std::string text;
        std::string delta;      // np. "FR -0.05, IT -0.04" (puste = brak delty)
    };
    // Klucz pary (kolejnosc alfabetyczna — ten sam dla obu stron).
    static std::string pair_key_of(const std::string& a, const std::string& b) {
        return a < b ? a + "_" + b : b + "_" + a;
    }
    void diary_add(int turn, const std::string& key, const std::string& text,
                   const std::string& delta) {
        diary_.insert(diary_.begin(), DiaryEntry{turn, key, text, delta});
        while (static_cast<int>(diary_.size()) > diary_cap) diary_.pop_back();
    }
    const std::vector<DiaryEntry>& diary() const { return diary_; }

    // --- W1 kappi: gwarancja niepodleglosci (M9: FR +0,03 raz na cel) ---
    bool is_guaranteed(const std::string& target) const {
        return std::find(guarantees_.begin(), guarantees_.end(), target) != guarantees_.end();
    }
    bool guarantee_country(const std::string& target, int turn,
                           const d4gse::world::WorldEngine& world, std::string& out_msg) {
        const std::string t = world.canonical_country_id(target);
        const std::string own = world.canonical_country_id(world.active_country_id);
        if (t == own) { out_msg = "Nie mozna gwarantowac wlasnego kraju."; return false; }
        if (is_guaranteed(t)) { out_msg = "Gwarancja niepodleglosci juz obowiazuje dla tego kraju."; return false; }
        if (any_war_involving(t)) { out_msg = "Nie mozna gwarantowac kraju w stanie wojny."; return false; }
        guarantees_.push_back(t);
        pending_neuron_deltas.emplace_back("ForeignRelations", +0.03f);  // M9, raz na cel
        const std::string key = pair_key_of(own, t);
        std::string dn = country_name(t, world);
        out_msg = "GWARANCJA: " + dn + " objeta gwarancja niepodleglosci (+0,03 ForeignRelations).";
        diary_add(turn, key, "Gwarancja niepodleglosci dla " + dn + " (M9: ForeignRelations +0,03).",
                  "FR +0.03");
        return true;
    }


    const WarPair* find_war_with(const std::string& cid) const {
        for (const auto& w : wars)
            if (w.a == cid || w.b == cid) return &w;
        return nullptr;
    }
    bool any_war_involving(const std::string& cid) const { return find_war_with(cid) != nullptr; }

    // Casus belli: kryzys casus_types w regionie kontrolowanym przez strone +
    // relacje <= prog. Zwraca id casusu (pusty = brak prawa wojny).
    std::string casus_belli_check(const std::string& target, const d4gse::world::WorldEngine& world,
                                  std::string& out_region) const {
        out_region.clear();
        if (world.countries.empty() || world.regions.empty()) return "";
        const std::string own = world.canonical_country_id(world.active_country_id);
        const std::string t = world.canonical_country_id(target);
        if (t == own) return "";
        if (world.get_relation(own, t) > casus_relations_threshold) return "";
        // Kryzys u TEGO gracza (region kontrolowany przez gracza) daje casus PRZECIWKO
        // sprawcy napiecia: liczymy kryzysy na regionach gracza przy granicy z targetem —
        // KON upraszcza: kryzys na DOWOLNYM regionie gracza + wrogie relacje.
        for (const auto& r : world.regions) {
            if (r.crisis_type.empty() || r.controller_country_id != own) continue;
            if (is_casus_type(r.crisis_type)) { out_region = r.id; return r.crisis_type; }
        }
        return "";
    }

    // Wypowiedzenie wojny (AI lub gracz po ustawie). Zwraca false z powodem.
    bool declare_war(const std::string& initiator, const std::string& defender, int turn,
                     const std::string& casus_id, const std::string& casus_region,
                     d4gse::world::WorldEngine& world, std::string& out_msg) {
        const std::string a = world.canonical_country_id(initiator);
        const std::string b = world.canonical_country_id(defender);
        if (a == b) { out_msg = "Nie mozna wypowiedziec wojny samemu sobie."; return false; }
        if (any_war_involving(a) || any_war_involving(b)) {
            out_msg = "Jedna ze stron jest juz w stanie wojny.";
            return false;
        }
        WarPair w;
        w.a = a; w.b = b; w.start_turn = turn; w.last_resolve_turn = turn;
        w.casus_id = casus_id.empty() ? "parliament_vote" : casus_id;
        w.casus_region = casus_region;
        wars.push_back(std::move(w));
        // Casus "justified" zuzyty deklaracja (sensi H1: casus ma termin waznosci).
        casus_valid_.erase(defender);
        const std::string an = country_name(a, world), bn = country_name(b, world);
        out_msg = "WOJNA: " + an + " wypowiada wojne " + bn +
                  " (casus: " + w.casus_id + ").";
        log_.push_back(out_msg);
        trim_log();
        // W1 kappi: wpis do dziennika wojny + delty neuronow gracza w tekscie.
        {
            const std::string own = world.canonical_country_id(world.active_country_id);
            diary_add(turn, pair_key_of(a, b), out_msg,
                      (a == own || b == own) ? "FR -0.05, IT -0.04, Terror +0.03" : "");
        }
        const std::string own = world.canonical_country_id(world.active_country_id);
        if (a == own || b == own) {
            pending_neuron_deltas.emplace_back("ForeignRelations", -0.05f);
            pending_neuron_deltas.emplace_back("InternationalTrade", -0.04f);
            pending_neuron_deltas.emplace_back("_Terrorism", +0.03f);
        } else {
            world.modify_relation(a, b, -30, turn); // wojna psuje relacje AI-AI
        }
        return true;
    }

    // Bialy pokoj (auto po white_peace_max_turns lub oferta gracza).
    bool end_war_white_peace(WarPair& w, int turn, d4gse::world::WorldEngine& world,
                             std::string& out_msg) {
        const std::string an = country_name(w.a, world), bn = country_name(w.b, world);
        out_msg = "BIALY POKOJ: " + an + " i " + bn + " koncza wojne bez zmian granic (" +
                  std::to_string(turn - w.start_turn) + " tur).";
        log_.push_back(out_msg);
        trim_log();
        diary_add(turn, pair_key_of(w.a, w.b), out_msg, "");  // W1 kappi: dziennik
        erase_war(w);
        last_war_end_turn = turn;
        return true;
    }

    // Oferta bialego pokoju gracza (koszt PC po stronie caller; wymaga >= 4 tur wojny).
    bool offer_white_peace(const std::string& cid, int turn,
                           d4gse::world::WorldEngine& world, std::string& out_msg) {
        WarPair* w = find_war_mutable(cid);
        if (!w) { out_msg = "Brak wojny z tym krajem."; return false; }
        if (turn - w->start_turn < resolve_every_turns) {
            out_msg = "Za wczesnie na rozejm — wojna trwa mniej niz " +
                      std::to_string(resolve_every_turns) + " tur.";
            return false;
        }
        return end_war_white_peace(*w, turn, world, out_msg);
    }

    // Krok co ture (w step_world_and_economy obok WAI). player_readiness = gotowosc
    // DefenceEngine gracza (-1 = brak odczytu). Zwraca komunikaty do status_banner.
    std::vector<std::string> step_turn(int turn, d4gse::world::WorldEngine& world,
                                       const d4gse::wai::DomesticEventEngine* wai,
                                       float player_readiness) {
        std::vector<std::string> msgs;
        // Rozstrzygniecia frontow co resolve_every_turns.
        for (size_t i = wars.size(); i-- > 0;) {
            WarPair& w = wars[i];
            const int age = turn - w.start_turn;
            if (age >= white_peace_max_turns) {
                std::string m;
                end_war_white_peace(w, turn, world, m);
                msgs.push_back(m);
                continue;
            }
            if (turn - w.last_resolve_turn < resolve_every_turns) continue;
            w.last_resolve_turn = turn;
            const float sa = side_score(w.a, world, wai, player_readiness);
            const float sb = side_score(w.b, world, wai, player_readiness);
            const std::string own = world.canonical_country_id(world.active_country_id);
            const bool player_side_a = (w.a == own);
            const bool player_involved = player_side_a || (w.b == own);
            if (std::fabs(sa - sb) < 5.0f) {
                msgs.push_back("Front bez zmian: " + country_name(w.a, world) + " vs " +
                               country_name(w.b, world) + ".");
                if (player_involved) {
                    pending_neuron_deltas.emplace_back("Stability", -0.005f);
                    war_support = std::clamp(war_support - 1, 0, 100);
                }
                continue;
            }
            const bool a_wins = sa > sb;
            const std::string winner = a_wins ? w.a : w.b;
            const std::string loser = a_wins ? w.b : w.a;
            if (transfer_front_region(w, winner, loser, turn, world, msgs)) {
                if (a_wins) ++w.transfers_a; else ++w.transfers_b;
                if (player_involved) {
                    const bool player_won = (winner == own);
                    war_support = std::clamp(war_support + (player_won ? war_support_win_step
                                                                       : war_support_loss_step), 0, 100);
                    pending_neuron_deltas.emplace_back("Stability", player_won ? -0.008f : -0.02f);
                }
                // Kapitulacja: udzial okupowanych regionow rdzennych przegranego.
                if (capitulation_check(loser, winner, world)) {
                    const std::string ln = country_name(loser, world);
                    const std::string wn = country_name(winner, world);
                    std::string m = "KAPITULACJA: " + ln + " kapituluje przed " + wn +
                                    " — wojna zakonczona, okupowane regiony pozostaja.";
                    log_.push_back(m);
                    trim_log();
                    diary_add(turn, pair_key_of(w.a, w.b), m,
                              player_involved ? (winner == own ? "" : "FR -0.03") : "");  // W1 kappi
                    msgs.push_back(m);
                    erase_war(w);
                    last_war_end_turn = turn;
                    if (player_involved) {
                        const bool player_won = (winner == own);
                        war_support = std::clamp(war_support + (player_won ? 10 : -15), 0, 100);
                        pending_neuron_deltas.emplace_back("ForeignRelations", -0.03f);
                    }
                }
            }
        }
        // Zmeczenie wojenne gracza (war_support < 25 dociaga stabilnosc).
        const std::string own2 = world.canonical_country_id(world.active_country_id);
        if (war_support < 25 && any_war_involving(own2))
            pending_neuron_deltas.emplace_back("Stability", -0.01f);
        // AI wypowiada wojne (kryzys + relacje), z cooldownem; max 1 wojna AI-AI.
        try_ai_declarations(turn, world, wai, msgs);
        return msgs;
    }

    std::vector<std::pair<std::string, float>> drain_neuron_deltas() {
        auto out = std::move(pending_neuron_deltas);
        pending_neuron_deltas.clear();
        return out;
    }

    std::vector<std::string> recent_log() const { return log_; }

    // --- serializacja (append-only) ---
    void save(std::ostream& f) const {
        for (const auto& w : wars)
            f << "war|" << w.a << "|" << w.b << "|" << w.start_turn << "|" << w.casus_id << "|"
              << w.casus_region << "|" << w.last_resolve_turn << "|" << w.transfers_a << "|"
              << w.transfers_b << "\n";
        f << "warsup|" << war_support << "\n";
        f << "warcool|" << last_war_end_turn << "\n";
        // W1: stan justyfikacji (linie opcjonalne — stary save wczytuje sie bez zmian).
        if (justify_.active)
            f << "wjustify|" << justify_.target << "|" << justify_.start_turn << "|"
              << justify_.end_turn << "\n";
        for (const auto& [t, until] : justify_cooldown_)
            f << "wcoolj|" << t << "|" << until << "\n";
        for (const auto& [t, until] : casus_valid_)
            f << "wcasus|" << t << "|" << until << "\n";
        // W1 kappi: gwarancje + dziennik wojny (linie opcjonalne).
        for (const auto& t : guarantees_)
            f << "wguar|" << t << "\n";
        for (const auto& d : diary_)
            f << "wdiar|" << d.turn << "|" << d.pair_key << "|" << d.text << "|" << d.delta << "\n";
        // Sensi H1 war. 1c: skumulowane delty M8 per cel (linia opcjonalna).
        for (const auto& [t, c] : m8_cum_)
            if (c > 1e-4f) f << "wm8c|" << t << "|" << c << "\n";
    }

    // ln = tresc po prefiksie "war" / "warsup" / "warcool".
    bool load_line(const std::string& ln) {
        if (ln.rfind("sup|", 0) == 0) {
            war_support = std::clamp(std::atoi(ln.c_str() + 4), 0, 100);
            return true;
        }
        if (ln.rfind("cool|", 0) == 0) {
            last_war_end_turn = std::atoi(ln.c_str() + 5);
            return true;
        }
        // W1: stan justyfikacji (opcjonalne linie; brak w starym save = defaulty).
        if (ln.rfind("wjustify|", 0) == 0) {
            std::stringstream ss(ln.substr(9));
            std::string t, st, et;
            std::getline(ss, t, '|'); std::getline(ss, st, '|'); std::getline(ss, et, '|');
            if (!t.empty()) {
                justify_.target = t;
                justify_.start_turn = std::atoi(st.c_str());
                justify_.end_turn = std::atoi(et.c_str());
                justify_.active = true;
            }
            return true;
        }
        if (ln.rfind("wcoolj|", 0) == 0) {
            std::stringstream ss(ln.substr(7));
            std::string t, un;
            std::getline(ss, t, '|'); std::getline(ss, un, '|');
            if (!t.empty()) justify_cooldown_[t] = std::atoi(un.c_str());
            return true;
        }
        if (ln.rfind("wcasus|", 0) == 0) {
            std::stringstream ss(ln.substr(7));
            std::string t, un;
            std::getline(ss, t, '|'); std::getline(ss, un, '|');
            if (!t.empty()) casus_valid_[t] = std::atoi(un.c_str());
            return true;
        }
        // W1 kappi: gwarancje + dziennik wojny.
        if (ln.rfind("wguar|", 0) == 0) {
            const std::string t = ln.substr(6);
            if (!t.empty()) guarantees_.push_back(t);
            return true;
        }
        if (ln.rfind("wdiar|", 0) == 0) {
            std::stringstream ss(ln.substr(6));
            std::string t, k, x, dl;
            std::getline(ss, t, '|'); std::getline(ss, k, '|');
            std::getline(ss, x, '|'); std::getline(ss, dl, '|');
            if (!x.empty()) diary_.push_back(DiaryEntry{std::atoi(t.c_str()), k, x, dl});
            return true;
        }
        if (ln.rfind("wm8c|", 0) == 0) {
            std::stringstream ss(ln.substr(5));
            std::string t, c;
            std::getline(ss, t, '|'); std::getline(ss, c, '|');
            if (!t.empty()) m8_cum_[t] = std::max(0.0f, static_cast<float>(std::atof(c.c_str())));
            return true;
        }
        std::stringstream ss(ln);
        std::string a, b, st, cas, reg, lr, ta, tb;
        std::getline(ss, a, '|'); std::getline(ss, b, '|'); std::getline(ss, st, '|');
        std::getline(ss, cas, '|'); std::getline(ss, reg, '|'); std::getline(ss, lr, '|');
        std::getline(ss, ta, '|'); std::getline(ss, tb, '|');
        if (a.empty() || b.empty() || a == b) return false;
        WarPair w;
        w.a = a; w.b = b; w.start_turn = std::atoi(st.c_str());
        w.casus_id = cas; w.casus_region = reg;
        w.last_resolve_turn = std::atoi(lr.c_str());
        w.transfers_a = std::max(0, std::atoi(ta.c_str()));
        w.transfers_b = std::max(0, std::atoi(tb.c_str()));
        wars.push_back(std::move(w));
        return true;
    }

    bool load_rules_json(const std::string& path) {
        std::string txt;
        if (!jsonutil::read_file(path, txt)) return false;
        casus_relations_threshold = static_cast<int>(jsonutil::extract_num(txt, "casus_relations_threshold", -50.0));
        resolve_every_turns = std::clamp(static_cast<int>(jsonutil::extract_num(txt, "resolve_every_turns", 4.0)), 1, 24);
        capitulation_region_pct = std::clamp(static_cast<int>(jsonutil::extract_num(txt, "capitulation_region_pct", 60.0)), 20, 100);
        white_peace_max_turns = std::clamp(static_cast<int>(jsonutil::extract_num(txt, "white_peace_max_turns", 12.0)), 4, 120);
        player_declare_pc_cost = std::clamp(static_cast<int>(jsonutil::extract_num(txt, "player_declare_pc_cost", 5.0)), 0, 20);
        white_peace_pc_cost = std::clamp(static_cast<int>(jsonutil::extract_num(txt, "white_peace_pc_cost", 3.0)), 0, 20);
        player_declare_readiness_req = std::clamp(static_cast<int>(jsonutil::extract_num(txt, "player_declare_readiness_req", 35.0)), 0, 100);
        ai_war_cooldown_turns = std::clamp(static_cast<int>(jsonutil::extract_num(txt, "ai_war_cooldown_turns", 24.0)), 4, 200);
        readiness_weight = static_cast<float>(jsonutil::extract_num(txt, "readiness_weight", 0.5));
        stability_weight = static_cast<float>(jsonutil::extract_num(txt, "stability_weight", 0.3));
        treaty_weight = static_cast<float>(jsonutil::extract_num(txt, "treaty_weight", 0.2));
        war_support_win_step = static_cast<int>(jsonutil::extract_num(txt, "war_support_win_step", 5.0));
        war_support_loss_step = static_cast<int>(jsonutil::extract_num(txt, "war_support_loss_step", -6.0));
        max_ai_ai_wars = std::clamp(static_cast<int>(jsonutil::extract_num(txt, "max_ai_ai_wars", 1.0)), 0, 4);
        // W1: justyfikacja (wartosci robocze — finalne po review opti).
        justify_pc_cost = std::clamp(static_cast<int>(jsonutil::extract_num(txt, "justify_pc_cost", 4.0)), 0, 20);
        justify_turns = std::clamp(static_cast<int>(jsonutil::extract_num(txt, "justify_turns", 8.0)), 1, 60);
        justify_cooldown_turns = std::clamp(static_cast<int>(jsonutil::extract_num(txt, "justify_cooldown_turns", 12.0)), 0, 120);
        casus_validity_turns = std::clamp(static_cast<int>(jsonutil::extract_num(txt, "casus_validity_turns", 60.0)), 4, 400);
        regions_per_resolve = std::clamp(static_cast<int>(jsonutil::extract_num(txt, "regions_per_resolve", 1.0)), 1, 8);
        // W1 kappi: gwarancja niepodleglosci + dziennik wojny (stale w danych).
        guarantee_pc_cost = std::clamp(static_cast<int>(jsonutil::extract_num(txt, "guarantee_pc_cost", 2.0)), 0, 20);
        diary_cap = std::clamp(static_cast<int>(jsonutil::extract_num(txt, "diary_cap", 40.0)), 5, 200);
        justify_moral_text = jsonutil::extract_str(txt, "justify_moral_text", "");
        // Sensi H1 war. 1c: cap kumulatywny delt M8 per cel.
        justify_m8_max_per_target = std::clamp(static_cast<float>(jsonutil::extract_num(txt, "justify_m8_max_per_target", 0.06)), 0.01f, 0.5f);
        casus_types_.clear();
        for (const auto& t : jsonutil::extract_str_arr(txt, "casus_types"))
            if (!t.empty()) casus_types_.push_back(t);
        if (casus_types_.empty()) casus_types_ = {"border_incident", "insurgency"};
        loaded_ = true;
        return true;
    }

    // W1: wagi war score z peace_conference.json (draft W2; brak pliku = defaulty).
    bool load_peace_weights_json(const std::string& path) {
        std::string txt;
        if (!jsonutil::read_file(path, txt)) return false;
        ws_per_occupied_region = std::clamp(static_cast<float>(jsonutil::extract_num(txt, "per_occupied_region", 6.0)), 0.0f, 50.0f);
        ws_stalemate_decay = std::clamp(static_cast<float>(jsonutil::extract_num(txt, "per_turn_stalemate_decay", 1.0)), 0.0f, 10.0f);
        ws_max_score = std::clamp(static_cast<float>(jsonutil::extract_num(txt, "max_score", 100.0)), 10.0f, 1000.0f);
        return true;
    }

private:
    std::vector<std::string> casus_types_ = {"border_incident", "insurgency"};
    std::vector<std::string> log_;
    std::vector<std::string> guarantees_;   // W1 kappi: cele objete gwarancja
    std::vector<DiaryEntry> diary_;         // W1 kappi: dziennik wojny (najnowsze u gory)
    bool loaded_ = false;

    // W1: stan justyfikacji i mapy per cel (wygasanie w turach).
    JustifyState justify_;
    std::map<std::string, int> justify_cooldown_;
    std::map<std::string, int> casus_valid_;
    std::map<std::string, float> m8_cum_;  // sensi H1 war. 1c: zsumowane |deltas| M8 per cel

    bool is_casus_type(const std::string& t) const {
        return std::find(casus_types_.begin(), casus_types_.end(), t) != casus_types_.end();
    }

    static std::string country_name(const std::string& id, const d4gse::world::WorldEngine& world) {
        for (const auto& c : world.countries)
            if (world.canonical_country_id(c.id) == id) return c.name_pl;
        return id;
    }

    WarPair* find_war_mutable(const std::string& cid) {
        for (auto& w : wars) if (w.a == cid || w.b == cid) return &w;
        return nullptr;
    }

    void erase_war(const WarPair& w) {
        for (size_t i = 0; i < wars.size(); ++i)
            if (&wars[i] == &w) { wars.erase(wars.begin() + static_cast<long>(i)); return; }
    }

    void trim_log() { while (log_.size() > 12) log_.erase(log_.begin()); }

    // Punkty sily strony: gotowosc x stabilnosc (wagi z danych). Traktaty typow
    // 3/4 wchodza w AMB; KON liczy gotowosc x stabilnosc (degradacja planu T2.2).
    float side_score(const std::string& cid,
                     const d4gse::world::WorldEngine& world,
                     const d4gse::wai::DomesticEventEngine* wai, float player_readiness) const {
        const std::string own = world.canonical_country_id(world.active_country_id);
        const bool is_player = (cid == own);
        float readiness = 45.0f;
        if (is_player) {
            readiness = player_readiness >= 0.0f ? player_readiness : 50.0f;
        } else if (wai) {
            auto it = wai->states.find(cid);
            const int stab = (it != wai->states.end()) ? it->second.stability : 50;
            readiness = 40.0f + (stab - 50) * 0.4f;
        }
        float stability = 50.0f;
        if (wai) {
            auto it = wai->states.find(cid);
            if (it != wai->states.end()) stability = static_cast<float>(it->second.stability);
        }
        return readiness_weight * readiness + stability_weight * stability;
    }

    // Transfer 1 regionu frontu: najlepszy region kontrolowany przez przegranego
    // (rdzenny, najwyzsza wartosc strategiczna) -> okupacja przez zwyciezce.
    bool transfer_front_region(WarPair& w, const std::string& winner, const std::string& loser,
                               int turn, d4gse::world::WorldEngine& world,
                               std::vector<std::string>& msgs) {
        const std::string* best = nullptr;
        int best_val = -1;
        for (const auto& r : world.regions) {
            if (r.controller_country_id != loser) continue;
            if (r.core_country_id != loser) continue;      // rdzenne regiony przegranego
            if (r.is_occupied) continue;                   // juz zdobyczne
            const int val = r.strategic_value * 10 + r.base_output / 10;
            if (val > best_val) { best_val = val; best = &r.id; }
        }
        if (!best) return false; // przegranym nie ma czego zajac -> brak transferu
        std::string region_id = *best;
        std::string region_name = region_id, tmsg;
        for (const auto& r : world.regions) {
            if (r.id != region_id) continue;
            region_name = r.name_pl;
            // Okupacja: owner bez zmian (wzorzec transferu), kontroler = zwyciezca.
            world.transfer_region_control(r.id, r.owner_country_id, winner, true, tmsg);
            break;
        }
        std::string m = "FRONT: " + country_name(winner, world) + " przejmuje kontrole nad " +
                        region_name + " (wojna z " + country_name(loser, world) + ").";
        log_.push_back(m);
        trim_log();
        diary_add(turn, pair_key_of(w.a, w.b), m, "");  // W1 kappi: dziennik
        msgs.push_back(m);
        return true;
    }

    bool capitulation_check(const std::string& loser, const std::string& winner,
                            const d4gse::world::WorldEngine& world) const {
        int core_total = 0, occupied = 0;
        for (const auto& r : world.regions) {
            if (r.core_country_id != loser) continue;
            ++core_total;
            if (r.controller_country_id == winner) ++occupied;
        }
        if (core_total <= 0) return false;
        return occupied * 100 >= capitulation_region_pct * core_total;
    }

    void try_ai_declarations(int turn, d4gse::world::WorldEngine& world,
                             const d4gse::wai::DomesticEventEngine* wai,
                             std::vector<std::string>& msgs) {
        if (turn - last_war_end_turn < ai_war_cooldown_turns) return;
        if (wars.size() >= static_cast<size_t>(1 + max_ai_ai_wars)) return;
        const std::string own = world.canonical_country_id(world.active_country_id);
        // 1) AI -> gracz: kryzys casus na regionie gracza + relacje <= prog.
        for (const auto& c : world.countries) {
            const std::string cid = world.canonical_country_id(c.id);
            if (cid == own || any_war_involving(cid)) continue;
            if (c.non_aggression_pact) continue; // pakt o nazwie: brak wypowiedzenia
            if (world.get_relation(own, cid) > casus_relations_threshold) continue;
            std::string region;
            const std::string cas = casus_belli_check(cid, world, region);
            if (cas.empty()) continue;
            std::string m;
            if (declare_war(cid, own, turn, cas, region, world, m)) msgs.push_back(m);
            return; // max 1 wypowiedzenie na ture
        }
        // 2) AI-AI (obserwowane; degradacja bez traktatow): relacje z macierzy.
        int ai_ai = 0;
        for (const auto& w : wars) if (w.a != own && w.b != own) ++ai_ai;
        if (ai_ai >= max_ai_ai_wars || world.countries.size() < 2) return;
        for (size_t i = 0; i < world.countries.size(); ++i) {
            const std::string a = world.canonical_country_id(world.countries[i].id);
            if (a == own || any_war_involving(a)) continue;
            for (size_t j = i + 1; j < world.countries.size(); ++j) {
                const std::string b = world.canonical_country_id(world.countries[j].id);
                if (b == own || any_war_involving(b)) continue;
                if (world.get_relation(a, b) > casus_relations_threshold) continue;
                std::string m;
                if (declare_war(a, b, turn, "border_incident", "", world, m)) msgs.push_back(m);
                return;
            }
        }
    }
};

} // namespace d4gse::war
