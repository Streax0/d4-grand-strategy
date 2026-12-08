#pragma once
// MIL-KON (A1, plan HOI4 v2 fala A): gotowosc obronna 0-100 jako pochodna
// polityki MilitarySpending gry (policies.csv, UNCANCELLABLE — tylko odczyt,
// zero nowego suwaka) + modyfikator modu z linii budzetowej Obrona
// (budget_alloc_pct[2], ta sama linia ktora czyta sync_budget_to_neurons P4H.1).
// Regula wlasnosci licznikow: efekty gry (Patriot/Terrorism/Wages) naleza do gry;
// mod liczy wylacznie gotowosc dla przyszlych interwencji MAP-GS (fala B).
// Inercja: EMA wg wzoru tlumienia ECO-1 (pull_from_game).
// Wagi/progi z data\d4gse\defence.ini (fallback: wbudowane stale).

#include <algorithm>
#include <cmath>
#include <fstream>
#include <string>

namespace d4gse::defence {

class DefenceEngine {
public:
    static DefenceEngine& instance() {
        static DefenceEngine engine;
        return engine;
    }

    struct Config {
        float policy_gain = 10.0f;    // gotowosc za 1 punkt suwaka MilitarySpending (0-10 -> 0-100)
        float budget_gain = 1.5f;     // modyfikator za 1% linii Obrona powyzej bazy 8%
        float ema_alpha = 0.25f;      // inercja gotowosci na ture
        int ready_threshold = 35;     // prog "gotowa do interwencji" (czyta fala B)
        int dominant_threshold = 65;  // strefa DOMINACJA (MAP-GS inspektor, bez rywali do fali B)
        int sphere_threshold = 35;    // strefa KULA WPLYWU
    };

    float readiness = 50.0f;        // 0-100, EMA co ture
    float last_slider = -1.0f;      // suwak MilitarySpending 0-10 (-1 = brak odczytu)
    float policy_component = 0.0f;  // komponent polityki 0-100
    float modifier_component = 0.0f; // modyfikator modu (+/-)
    bool policy_known = false;
    bool config_loaded = false;     // true gdy defence.ini wczytany

    const Config& config() const { return cfg_; }

    // Prosty parser key=value (sekcje i komentarze ignorowane); brak pliku = domyslne.
    bool load_config(const std::string& ini_path) {
        std::ifstream f(ini_path);
        if (!f) return false;
        std::string ln;
        bool any = false;
        while (std::getline(f, ln)) {
            if (!ln.empty() && ln.back() == '\r') ln.pop_back();
            if (ln.empty() || ln[0] == '#' || ln[0] == '[') continue;
            const size_t eq = ln.find('=');
            if (eq == std::string::npos) continue;
            const std::string k = ln.substr(0, eq);
            const float v = std::strtof(ln.substr(eq + 1).c_str(), nullptr);
            if (k == "policy_gain") { cfg_.policy_gain = v; any = true; }
            else if (k == "budget_gain") { cfg_.budget_gain = v; any = true; }
            else if (k == "ema_alpha") { cfg_.ema_alpha = std::clamp(v, 0.05f, 1.0f); any = true; }
            else if (k == "ready_threshold") { cfg_.ready_threshold = std::clamp(static_cast<int>(v), 0, 100); any = true; }
            else if (k == "dominant_threshold") { cfg_.dominant_threshold = std::clamp(static_cast<int>(v), 0, 100); any = true; }
            else if (k == "sphere_threshold") { cfg_.sphere_threshold = std::clamp(static_cast<int>(v), 0, 100); any = true; }
        }
        if (any) config_loaded = true;
        return any;
    }

    // Krok co ture z hooka tury (obok sync_budget_to_neurons).
    // mil_spending_slider: wartosc polityki gry 0-10, -1 gdy brak odczytu.
    // obrona_budget_pct: linia budzetowa Obrona modu (baseline 8%).
    void step_turn(float mil_spending_slider, float obrona_budget_pct) {
        if (mil_spending_slider >= 0.0f) {
            last_slider = std::clamp(mil_spending_slider, 0.0f, 10.0f);
            policy_component = std::clamp(last_slider * cfg_.policy_gain, 0.0f, 100.0f);
            policy_known = true;
        } else {
            last_slider = -1.0f;
            policy_component = 0.0f;
            policy_known = false;
        }
        modifier_component = std::clamp((obrona_budget_pct - 8.0f) * cfg_.budget_gain, -20.0f, 20.0f);
        const float target = std::clamp(policy_component + modifier_component, 0.0f, 100.0f);
        readiness += (target - readiness) * cfg_.ema_alpha;
        readiness = std::clamp(readiness, 0.0f, 100.0f);
    }

    int readiness_int() const { return static_cast<int>(std::lround(readiness)); }
    bool ready_for_intervention() const { return readiness_int() >= cfg_.ready_threshold; }

    // Strefa wplywu wg progu score (0 DOMINACJA / 1 KULA / 2 MARGINES).
    // Bez rywali WAI (fala B) — nazwa rywala pojawi sie z A2/AMB.
    int influence_zone(int score) const {
        if (score >= cfg_.dominant_threshold) return 0;
        if (score >= cfg_.sphere_threshold) return 1;
        return 2;
    }

private:
    DefenceEngine() = default;
    Config cfg_;
};

} // namespace d4gse::defence
