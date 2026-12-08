// D4GSE — NationalProgramEngine: programy narodowe (PROG, fala B2).
// Etap 1 (KON): program = ustawa w pipeline parlamentu; po przeglosowaniu obiekt
// wieloletni (fazy, kamienie milowe, linia budzetowa co ture).
// Etap 2 (AMB, przyciety): ryzyka z danych — PRZEKROCZENIE / AFERA /
// WOTUM O FUNDING (wotum = ustawowe, wraca przez pipeline parlamentu).
// Rdzen reuzywa konwencje FocusEngine (d4gse_focus.hpp); dane w programs.json.
#pragma once

#include "d4gse_json.hpp"

#include <algorithm>
#include <cstdint>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

namespace d4gse::prog {

struct ProgramPhase {
    std::string name_pl;
    int turns = 12;
};

struct ProgramDef {
    std::string id;
    std::string name_pl;
    std::string desc_pl;
    int pc_cost = 4;              // koszt zgloszenia ustawy (spend PC przy propozycji)
    float budget_per_turn = 0.5f; // linia budzetowa: -n budzetu/ture (pkt budzetu)
    std::vector<ProgramPhase> phases;
    int risk_overrun_pct = 8;     // szansa losowa na PRZEKROCZENIE w fazie wykonawczej
    int risk_scandal_pct = 3;     // szansa losowa na AFERE (zatrzymuje postep)
    // M1 (MIN): delty neuronow gry przy kamieniu milowym / ukonczeniu programu
    // (dane w JSON; nazwy tylko z simulation.csv; max 2, |delta| <= 0.04).
    std::vector<std::pair<std::string, float>> neuron_deltas;
};

// Aktywny program — JEDEN zapis postepu (rozdzial z projektami regionalnymi:
// projekt regionalny = faza wykonawcza, program agreguje — plan v2 B2).
struct ActiveProgram {
    std::string def_id;
    int phase = 0;                 // 0..2
    int phase_turns_left = 0;      // do zamkniecia kamienia milowego fazy
    float budget_spent = 0.0f;     // sumaryczny koszt (widoczny w GOSPOD)
    bool overrun = false;          // chip PRZEKROCZENIE (gold)
    bool scandal = false;          // chip AFERA (red) — zatrzymuje postep do naprawy
    bool funding_vote = false;     // chip WOTUM O FUNDING (red) — brak srodkow do przeglosowania
    int scandal_cooldown = 0;
    bool completed = false;
};

class NationalProgramEngine {
public:
    std::vector<ProgramDef> defs;
    std::vector<ActiveProgram> active;
    std::vector<std::string> completed_ids;
    int limit_active = 3;

    static constexpr size_t kMaxActive = 3;      // limit z planu v2 B2 (review sensi)
    static constexpr size_t kMaxCompleted = 16;

    // M1/M2a (MIN): zdarzenia tego kroku (kasowane na poczatku step_turn);
    // parlament przepuszcza je przez bridges.queue_m1 / queue_m2a_scandal.
    std::vector<std::pair<std::string, float>> last_completion_deltas;
    bool last_scandal_fired = false;

    float risk_multiplier = 1.0f; // S9 (mosty SREDNI): mnoznik ryzyk faz z GDP/bezrobocia (0,75-1,5)

    bool data_ok() const { return loaded_ && !defs.empty(); }
    int active_count() const {
        return static_cast<int>(active.size());
    }

    const ProgramDef* find_def(const std::string& id) const {
        for (const auto& d : defs) if (d.id == id) return &d;
        return nullptr;
    }
    int def_index_of(const std::string& id) const {
        for (size_t i = 0; i < defs.size(); ++i) if (defs[i].id == id) return static_cast<int>(i);
        return -1;
    }
    const ActiveProgram* find_active(const std::string& id) const {
        for (const auto& p : active) if (p.def_id == id) return &p;
        return nullptr;
    }
    ActiveProgram* find_active(const std::string& id) {
        for (auto& p : active) if (p.def_id == id) return &p;
        return nullptr;
    }

    // Start po przeglosowaniu ustawy; zwraca false z powodem (limit 3 / duplikat).
    bool start(const std::string& def_id, std::string& reason) {
        const ProgramDef* d = find_def(def_id);
        if (!d) { reason = "Nieznany program narodowy: " + def_id; return false; }
        if (find_active(def_id) ||
            std::find(completed_ids.begin(), completed_ids.end(), def_id) != completed_ids.end()) {
            reason = "Program juz istnieje: " + d->name_pl;
            return false;
        }
        if (active.size() >= kMaxActive) {
            reason = "Limit 3 aktywnych programow narodowych.";
            return false;
        }
        ActiveProgram p;
        p.def_id = def_id;
        p.phase = 0;
        p.phase_turns_left = d->phases.empty() ? 12 : d->phases[0].turns;
        active.push_back(std::move(p));
        return true;
    }

    // Krok co ture (istniejacy punkt step). Zwraca komunikaty; ustawia funding_vote
    // gdy ryzyko wymaga wotum o przywrocenie finansowania (chip + auto-ustawa parlamentu).
    std::vector<std::string> step_turn(uint32_t seed) {
        std::vector<std::string> msgs;
        last_completion_deltas.clear();
        last_scandal_fired = false;
        for (size_t i = active.size(); i-- > 0;) {
            auto& p = active[i];
            const ProgramDef* d = find_def(p.def_id);
            if (!d) { active.erase(active.begin() + static_cast<long>(i)); continue; }
            p.budget_spent += d->budget_per_turn;
            if (p.scandal_cooldown > 0) { p.scandal_cooldown--; continue; }
            if (p.scandal) continue;            // AFERA zatrzymuje postep do naprawy (wotum/wydarzenie)
            if (p.funding_vote) continue;       // brak finansowania az do przeglosowania wotum
            // Ryzyka faz wykonawczych (faza 1 = budowa/wdrozenie) — etap 2 przyciety: bez alokacji regionalnej.
            // S9 (mosty SREDNI): mnoznik ryzyka z GDP/bezrobocia (EMA w bridges).
            if (p.phase == 1) {
                const float rmult = std::clamp(risk_multiplier, 0.5f, 2.0f);
                const uint32_t roll = (seed * 2654435761u + static_cast<uint32_t>(i) * 40503u) % 100u;
                if (!p.overrun && static_cast<float>(roll) < static_cast<float>(d->risk_overrun_pct) * rmult) {                    p.overrun = true;
                    p.phase_turns_left += 3; // przekroczenie: kamien milowy przesuwa sie
                    msgs.push_back("PRZEKROCZENIE budzetu w programie \"" + d->name_pl +
                                   "\" — kamien milowy przesuwa sie o 3 tury.");
                } else if (!p.scandal && (roll / 2u) < static_cast<uint32_t>(static_cast<float>(d->risk_scandal_pct) * rmult) &&
                           p.scandal_cooldown == 0) {
                    p.scandal = true;
                    p.scandal_cooldown = 4;
                    last_scandal_fired = true; // M2a (MIN): most aferowy w parlamencie
                    msgs.push_back("AFERA w programie \"" + d->name_pl +
                                   "\" — postep wstrzymany do wyjasnienia (4 tury).");
                }
            }
            if (--p.phase_turns_left > 0) continue;
            // Kamien milowy fazy zamkniety.
            // M1 (MIN): delty neuronow z danych przy kazdym kamieniu milowym
            // (zamkniecie ostatniej fazy = tez kamien; cap 0.04/krok w queue_m1).
            for (const auto& [neuron, delta] : d->neuron_deltas)
                last_completion_deltas.emplace_back(neuron, delta);
            if (p.phase + 1 < static_cast<int>(d->phases.size())) {
                ++p.phase;
                p.phase_turns_left = d->phases[static_cast<size_t>(p.phase)].turns;
                msgs.push_back("Kamien milowy programu \"" + d->name_pl + "\": faza " +
                               std::to_string(p.phase + 1) + "/3 (" + d->phases[static_cast<size_t>(p.phase)].name_pl + ").");
            } else {
                p.completed = true;
                msgs.push_back("PROGRAM NARODOWY UKONCZONY: " + d->name_pl + ".");
                if (completed_ids.size() < kMaxCompleted) completed_ids.push_back(p.def_id);
                active.erase(active.begin() + static_cast<long>(i));
            }
        }
        return msgs;
    }

    // Wygrane wotum o funding: przywraca finansowanie, kasuje chip.
    void restore_funding(const std::string& def_id, std::string& out_msg) {
        if (ActiveProgram* p = find_active(def_id)) {
            p->funding_vote = false;
            const ProgramDef* d = find_def(def_id);
            out_msg = "Wotum o funding przyjete: wznowiono program \"" +
                      (d ? d->name_pl : def_id) + "\".";
        }
    }

    // --- serializacja (append-only, tolerancja pustych pol) ---
    void save(std::ostream& f) const {
        // Prefiks "nprog|" — "prog|" jest juz zajety przez programme_targets.
        for (const auto& p : active) {
            f << "nprog|act|" << p.def_id << "|" << p.phase << "|" << p.phase_turns_left << "|"
              << static_cast<int>(p.budget_spent * 10.0f) << "|"
              << (p.overrun ? 1 : 0) << "|" << (p.scandal ? 1 : 0) << "|"
              << (p.funding_vote ? 1 : 0) << "|" << p.scandal_cooldown << "\n";
        }
        for (const auto& id : completed_ids) f << "nprog|done|" << id << "\n";
    }

    // ln = tresc po prefiksie "nprog|". Zwraca true, gdy linia obsluzona.
    bool load_line(const std::string& ln) {
        std::stringstream ss(ln);
        std::string tag, id, a, b, c, e, g, h, k;
        std::getline(ss, tag, '|');
        std::getline(ss, id, '|');
        if (tag == "done") {
            if (id.empty()) return false;
            if (completed_ids.size() < kMaxCompleted) completed_ids.push_back(id);
            return true;
        }
        if (tag != "act") return false;
        std::getline(ss, a, '|'); std::getline(ss, b, '|'); std::getline(ss, c, '|');
        std::getline(ss, e, '|'); std::getline(ss, g, '|'); std::getline(ss, h, '|');
        std::getline(ss, k, '|');
        if (id.empty() || !find_def(id)) return true; // dane nie znaja definicji — ignoruj
        ActiveProgram p;
        p.def_id = id;
        p.phase = std::clamp(std::atoi(a.c_str()), 0, 2);
        p.phase_turns_left = std::clamp(std::atoi(b.c_str()), 1, 240);
        p.budget_spent = static_cast<float>(std::atoi(c.c_str())) / 10.0f;
        p.overrun = std::atoi(e.c_str()) != 0;
        p.scandal = std::atoi(g.c_str()) != 0;
        p.funding_vote = std::atoi(h.c_str()) != 0;
        p.scandal_cooldown = std::clamp(std::atoi(k.c_str()), 0, 48);
        if (active.size() < kMaxActive) active.push_back(std::move(p));
        return true;
    }

    // --- wczytanie definicji z danych (RAZ przy init) ---
    bool load_defs_json(const std::string& path) {
        std::string txt;
        if (!jsonutil::read_file(path, txt)) return false;
        defs.clear();
        for (const auto& obj : jsonutil::extract_obj_arr(txt, "programs")) {
            ProgramDef d;
            d.id = jsonutil::extract_str(obj, "id");
            if (d.id.empty()) continue;
            d.name_pl = jsonutil::extract_str(obj, "name_pl", d.id);
            d.desc_pl = jsonutil::extract_str(obj, "desc_pl");
            d.pc_cost = std::clamp(static_cast<int>(jsonutil::extract_num(obj, "pc_cost", 4)), 0, 20);
            d.budget_per_turn = static_cast<float>(jsonutil::extract_num(obj, "budget_per_turn", 0.5));
            d.risk_overrun_pct = std::clamp(static_cast<int>(jsonutil::extract_num(obj, "risk_overrun_pct", 8)), 0, 60);
            d.risk_scandal_pct = std::clamp(static_cast<int>(jsonutil::extract_num(obj, "risk_scandal_pct", 3)), 0, 40);
            for (const auto& pobj : jsonutil::extract_obj_arr(obj, "phases")) {
                ProgramPhase ph;
                ph.name_pl = jsonutil::extract_str(pobj, "name_pl");
                ph.turns = std::clamp(static_cast<int>(jsonutil::extract_num(pobj, "turns", 12)), 1, 120);
                d.phases.push_back(std::move(ph));
            }
            if (d.phases.empty()) d.phases.push_back({"Realizacja", 12});
            d.neuron_deltas = jsonutil::extract_neuron_deltas(obj, "neuron_deltas"); // M1 (MIN)
            defs.push_back(std::move(d));
        }
        limit_active = std::clamp(static_cast<int>(jsonutil::extract_num(txt, "limit_active", 3)), 1, 3);
        loaded_ = !defs.empty();
        return loaded_;
    }

private:
    bool loaded_ = false;
};

} // namespace d4gse::prog
