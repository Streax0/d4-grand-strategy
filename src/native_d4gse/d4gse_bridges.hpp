// D4GSE — IntegrationBridges: mosty integracyjne mod<->sym (MIN + SREDNI, plan 2040).
// MIN: 6 mostow OUT: FOCUS/PROG ukonczenie (M1), afera programu (M2a), KOA ruptura/
// formacja (M2b), gotowosc obronna (M3), kryzys regionalny (M4), infl_score (M5),
// okupacja (M6). Wszystkie delty w data\d4gse\integration.ini (fallback wbudowane,
// wzor defence.hpp). Cap kumulatywny per most dla M3/M5/M6 (fix sensi 2031).
// Drain: overlay zdejmuje kolejke i routuje przez turn_accumulator (opti 2052:
// mosty per-tura MUSZA przechodzic przez cap 0,10/neuron/ture).
// Nazwy neuronow wylacznie z simulation.csv (I1); MIN nie uzywa spoza-CSV.
// SREDNI (sekcja 2 planu): IN przez EMA + suppress I4 (IN ignoruje neuron przez
// sredni_suppress_turns tur po OUT-drain >0,05 na tym neuronie; stempel last_out_turn
// per neuron). S10: postawa zagraniczna z suwakow FOREIGNPOLICY (bez EMA, stan
// polityk; ImportTarrifs z nizsza waga wg sensi). S11: _winning_ (EMA) ->
// modyfikator S_rebel sali +/-5 p.p. (wysokie poparcie = dyscyplina, mniej buntow).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace d4gse::ibrg {

class IntegrationBridges {
public:
    bool enabled = true;
    // M1
    float m1_delta_cap = 0.04f;
    // M2a
    float m2a_corruption = 0.02f;
    float m2a_winning = -0.02f;
    // M2b
    float m2b_democracy = -0.03f;
    float m2b_winning = -0.03f;
    float m2b_form_winning = 0.05f;
    int m2b_form_min_interval = 24;
    // M3
    float m3_stability = -0.01f;
    int m3_readiness_low = 30;
    int m3_readiness_high = 70;
    int m3_streak_turns = 4;
    float m3_cap = 0.06f;
    // M4
    float m4_trade = -0.02f;
    float m4_cap = 0.06f;
    // M5
    int m5_low = 30;
    int m5_high = 60;
    float m5_low_delta = -0.01f;
    float m5_high_delta = 0.01f;
    float m5_cap = 0.03f;
    // M6
    float m6_trade = -0.02f;
    float m6_gdp = -0.01f;
    float m6_pop_pct = 20.0f;
    int m6_every_turns = 4;
    float m6_cap = 0.06f;
    // SREDNI — wspolny suppress I4
    int sredni_suppress_turns = 2; // IN ignoruje neuron n tur po OUT-drain >0,05
    // S8: Democracy -> legitymizacja (EMA; podpiecie u wlasciciela ustroju)
    float s8_alpha = 0.50f;        // EMA Democracy
    float s8_target_base = 50.0f;  // legitymizacja przy Democracy 0,5
    float s8_gain = 40.0f;         // (ema-0,5)*gain -> cel 0-100
    float s8_max_step = 0.5f;      // max dryf legitymizacji na ture (bez przeskoku)
    // S8b (vappi): prescyc autorytet — napiecie Glowary-Sejm dryfuje +/-1 co
    // s8_auth_interval tur w strone celu z EMA Democracy (mandat demokratyczny
    // = mniej sporow; stateless modulo, bez pola save).
    int s8_auth_interval = 4;
    float s8_auth_base = 50.0f;
    float s8_auth_k = -40.0f;      // ema 1,0 -> cel 30; ema 0,0 -> cel 70
    int s8_auth_step = 1;
    // S9: GDP/bezrobocie -> mnoznik ryzyka FOCUS/PROG (EMA + clamp)
    float s9_alpha = 0.50f;
    float s9_gdp_k = 0.50f;        // (0,5-gdp)*k
    float s9_unemp_k = 0.50f;      // (bezrobocie-0,5)*k
    float s9_min = 0.75f;
    float s9_max = 1.5f;
    // S9b (vappi): dryf sektorow (economy.sectors_12) — gospodarka silna = +1,
    // slaba = -1, co s9_sect_every tur (stateless modulo).
    int s9_sect_every = 4;
    int s9_sect_good = 1;
    int s9_sect_bad = -1;
    float s9_sect_good_below = 0.90f; // mnoznik ryzyka < prog -> dryf w gore
    float s9_sect_bad_above = 1.25f;  // mnoznik > prog -> dryf w dol
    // S10: postawa zagraniczna z suwakow FOREIGNPOLICY (bez EMA, stan polityk).
    // Wejscie = "zaangażowanie" 0..1 (overlay odwraca BorderControls/ImportTarrifs:
    // otwarte granice/wolny handel = zaangażowanie). Wszystkie wagi dodatnie, zeby
    // skala -1..+1 byla osiagalna z obu stron (T-I6: zero zaangażowania -> -1).
    float s10_w_mil = 0.10f;       // MilitarySpending (zaangażowanie militarne)
    float s10_w_aid = 0.25f;       // ForeignAid
    float s10_w_diplo = 0.30f;     // DiplomaticService
    float s10_w_border = 0.10f;    // otwartosc granic (1 - BorderControls)
    float s10_w_tariff = 0.10f;    // wolny handel (1 - ImportTarrifs; nizsza waga wg sensi)
    float s10_w_service = 0.05f;   // NationalService
    float s10_cost_low = 1.25f;    // koszt traktatow/sankcji przy postawie -1
    float s10_cost_high = 0.80f;   // koszt przy postawie +1
    // S11: _winning_ (EMA) -> S_rebel sali
    float s11_alpha = 0.50f;
    float s11_max_pp = 5.0f;       // clamp modyfikatora w p.p.
    // M8 (W1): justyfikacja celu wojny -> InternationalTrade (sensi H1: raz na
    // UKONCZONA justyfikacje, cap kumulatywny per epizod, anulowanie konczy epizod).
    float m8_trade = -0.02f;
    float m8_cap = 0.06f;
    // M-IN1 (W1): trzy pasma Democracy dla kosztu/timera justyfikacji.
    float in1_high = 0.6f;         // Democracy >= in1_high -> in1_high_mult
    float in1_high_mult = 1.5f;
    float in1_low = 0.3f;          // Democracy <= in1_low -> in1_low_mult
    float in1_low_mult = 0.75f;

    bool config_loaded = false;
    std::vector<std::pair<std::string, float>> pending;

    // Prosty parser key=value (sekcje i komentarze ignorowane; wzor defence.hpp).
    bool load_config(const std::string& ini_path) {
        std::ifstream f(ini_path);
        if (!f) return false;
        std::string ln;
        bool any = false;
        while (std::getline(f, ln)) {
            if (!ln.empty() && ln.back() == '\r') ln.pop_back();
            if (ln.empty() || ln[0] == '#' || ln[0] == '[' || ln[0] == ';') continue;
            const size_t eq = ln.find('=');
            if (eq == std::string::npos) continue;
            const std::string k = ln.substr(0, eq);
            const std::string rhs = ln.substr(eq + 1);
            const float v = std::strtof(rhs.c_str(), nullptr);
            if (k == "bridges_enabled") { enabled = static_cast<int>(v) != 0; any = true; }
            else if (k == "delta_cap") { m1_delta_cap = v; any = true; }
            else if (k == "m2a_corruption" || k == "corruption") { m2a_corruption = v; any = true; }
            else if (k == "m2a_winning" || k == "winning") { m2a_winning = v; any = true; }
            else if (k == "combined_cap") { m2a_cap_ = std::fabs(v); any = true; }
            else if (k == "m2b_democracy" || k == "democracy") { m2b_democracy = v; any = true; }
            else if (k == "m2b_winning") { m2b_winning = v; any = true; }
            else if (k == "form_winning") { m2b_form_winning = v; any = true; }
            else if (k == "form_min_interval") { m2b_form_min_interval = std::clamp(static_cast<int>(v), 1, 200); any = true; }
            else if (k == "m3_stability" || k == "stability") { m3_stability = v; any = true; }
            else if (k == "readiness_low") { m3_readiness_low = std::clamp(static_cast<int>(v), 0, 100); any = true; }
            else if (k == "readiness_high") { m3_readiness_high = std::clamp(static_cast<int>(v), 0, 100); any = true; }
            else if (k == "streak_turns") { m3_streak_turns = std::clamp(static_cast<int>(v), 1, 24); any = true; }
            else if (k == "m3_cap") { m3_cap = std::clamp(v, 0.01f, 1.0f); any = true; }
            else if (k == "m4_trade" || k == "trade") { m4_trade = v; any = true; }
            else if (k == "m4_cap") { m4_cap = std::clamp(v, 0.01f, 1.0f); any = true; }
            else if (k == "m5_low" || k == "low") { m5_low = std::clamp(static_cast<int>(v), 0, 100); any = true; }
            else if (k == "m5_high" || k == "high") { m5_high = std::clamp(static_cast<int>(v), 0, 100); any = true; }
            else if (k == "m5_low_delta" || k == "low_delta") { m5_low_delta = v; any = true; }
            else if (k == "m5_high_delta" || k == "high_delta") { m5_high_delta = v; any = true; }
            else if (k == "m5_cap") { m5_cap = std::clamp(v, 0.01f, 1.0f); any = true; }
            else if (k == "m6_gdp" || k == "gdp") { m6_gdp = v; any = true; }
            else if (k == "m6_trade") { m6_trade = v; any = true; }
            else if (k == "m6_pop_pct" || k == "pop_pct") { m6_pop_pct = std::clamp(v, 1.0f, 90.0f); any = true; }
            else if (k == "m6_every_turns" || k == "every_turns") { m6_every_turns = std::clamp(static_cast<int>(v), 1, 24); any = true; }
            else if (k == "m6_cap") { m6_cap = std::clamp(v, 0.01f, 1.0f); any = true; }
            else if (k == "sredni_suppress_turns" || k == "suppress_turns") { sredni_suppress_turns = std::clamp(static_cast<int>(v), 0, 8); any = true; }
            else if (k == "s8_alpha") { s8_alpha = std::clamp(v, 0.05f, 1.0f); any = true; }
            else if (k == "s8_target_base") { s8_target_base = std::clamp(v, 0.0f, 100.0f); any = true; }
            else if (k == "s8_gain") { s8_gain = std::clamp(v, 0.0f, 200.0f); any = true; }
            else if (k == "s8_max_step") { s8_max_step = std::clamp(v, 0.05f, 5.0f); any = true; }
            else if (k == "s8_auth_interval") { s8_auth_interval = std::clamp(static_cast<int>(v), 0, 24); any = true; }
            else if (k == "s8_auth_base") { s8_auth_base = std::clamp(v, 0.0f, 100.0f); any = true; }
            else if (k == "s8_auth_k") { s8_auth_k = std::clamp(v, -200.0f, 200.0f); any = true; }
            else if (k == "s8_auth_step") { s8_auth_step = std::clamp(static_cast<int>(v), 1, 10); any = true; }
            else if (k == "s9_alpha") { s9_alpha = std::clamp(v, 0.05f, 1.0f); any = true; }
            else if (k == "s9_gdp_k") { s9_gdp_k = std::clamp(v, 0.0f, 4.0f); any = true; }
            else if (k == "s9_unemp_k") { s9_unemp_k = std::clamp(v, 0.0f, 4.0f); any = true; }
            else if (k == "s9_min") { s9_min = std::clamp(v, 0.5f, 1.0f); any = true; }
            else if (k == "s9_max") { s9_max = std::clamp(v, 1.0f, 3.0f); any = true; }
            else if (k == "s9_sect_every") { s9_sect_every = std::clamp(static_cast<int>(v), 0, 24); any = true; }
            else if (k == "s9_sect_good") { s9_sect_good = std::clamp(static_cast<int>(v), -5, 5); any = true; }
            else if (k == "s9_sect_bad") { s9_sect_bad = std::clamp(static_cast<int>(v), -5, 5); any = true; }
            else if (k == "s9_sect_good_below") { s9_sect_good_below = std::clamp(v, 0.1f, 1.0f); any = true; }
            else if (k == "s9_sect_bad_above") { s9_sect_bad_above = std::clamp(v, 1.0f, 3.0f); any = true; }
            else if (k == "s10_w_mil") { s10_w_mil = std::clamp(v, -1.0f, 1.0f); any = true; }
            else if (k == "s10_w_aid") { s10_w_aid = std::clamp(v, -1.0f, 1.0f); any = true; }
            else if (k == "s10_w_diplo") { s10_w_diplo = std::clamp(v, -1.0f, 1.0f); any = true; }
            else if (k == "s10_w_border") { s10_w_border = std::clamp(v, -1.0f, 1.0f); any = true; }
            else if (k == "s10_w_tariff") { s10_w_tariff = std::clamp(v, -1.0f, 1.0f); any = true; }
            else if (k == "s10_w_service") { s10_w_service = std::clamp(v, -1.0f, 1.0f); any = true; }
            else if (k == "s10_cost_low") { s10_cost_low = std::clamp(v, 0.5f, 3.0f); any = true; }
            else if (k == "s10_cost_high") { s10_cost_high = std::clamp(v, 0.3f, 1.5f); any = true; }
            else if (k == "s11_alpha") { s11_alpha = std::clamp(v, 0.05f, 1.0f); any = true; }
            else if (k == "s11_max_pp") { s11_max_pp = std::clamp(v, 1.0f, 10.0f); any = true; }
            else if (k == "m8_trade") { m8_trade = v; any = true; }
            else if (k == "m8_cap") { m8_cap = std::clamp(v, 0.01f, 1.0f); any = true; }
            else if (k == "in1_high") { in1_high = std::clamp(v, 0.1f, 1.0f); any = true; }
            else if (k == "in1_high_mult") { in1_high_mult = std::clamp(v, 0.5f, 4.0f); any = true; }
            else if (k == "in1_low") { in1_low = std::clamp(v, 0.0f, 0.9f); any = true; }
            else if (k == "in1_low_mult") { in1_low_mult = std::clamp(v, 0.25f, 2.0f); any = true; }
        }
        if (any) config_loaded = true;
        return any;
    }

    // --- kolejka (drain w overlayu -> turn_accumulator) ---
    void push(const std::string& neuron, float delta) {
        if (!enabled || neuron.empty() || std::fabs(delta) < 1e-5f) return;
        pending.emplace_back(neuron, delta);
    }
    std::vector<std::pair<std::string, float>> drain() {
        auto out = std::move(pending);
        pending.clear();
        return out;
    }

    // M1: FOCUS/PROG neuron_deltas z JSON (per wezel/def, cap per zdarzenie).
    void queue_m1(const std::vector<std::pair<std::string, float>>& deltas) {
        float used = 0.0f;
        for (const auto& [neuron, delta] : deltas) {
            const float d = std::clamp(delta, -m1_delta_cap + used, m1_delta_cap - used);
            if (std::fabs(d) < 1e-5f) continue;
            push(neuron, d);
            used += std::fabs(d);
            if (used >= m1_delta_cap - 1e-5f) break;
        }
    }

    // M2a: AFERA w programie narodowym (cap laczony 0.04 na zdarzenie).
    void queue_m2a_scandal() {
        push("Corruption", std::clamp(m2a_corruption, -m2a_cap_, m2a_cap_));
        push("_winning_", std::clamp(m2a_winning, -m2a_cap_, m2a_cap_));
    }

    // M2b: ruptura paktu koalicyjnego.
    void queue_m2b_rupture() {
        push("Democracy", m2b_democracy);
        push("_winning_", m2b_winning);
    }

    // M2b: udana formacja — raz na cykl (min odstep tur).
    void queue_m2b_formation(int turn) {
        if (turn - last_form_turn_ < m2b_form_min_interval) return;
        last_form_turn_ = turn;
        push("_winning_", m2b_form_winning);
    }

    // M3: gotowosc obronna <30 (po n turach) / >70. Cap kumulatywny per epizod;
    // zmiana kierunku (low<->high) = nowy epizod (reset akumulatora).
    void step_m3(float readiness) {
        if (readiness < static_cast<float>(m3_readiness_low)) {
            if (m3_state_ != -1) { m3_state_ = -1; m3_acc_ = 0.0f; }
            if (++m3_streak_ >= m3_streak_turns && std::fabs(m3_acc_) < m3_cap - 1e-5f) {
                const float room = m3_cap - std::fabs(m3_acc_);
                const float d = std::clamp(m3_stability, -room, room);
                m3_acc_ += std::fabs(d);
                push("Stability", d);
            }
        } else if (readiness > static_cast<float>(m3_readiness_high)) {
            if (m3_state_ != 1) { m3_state_ = 1; m3_acc_ = 0.0f; }
            if (std::fabs(m3_acc_) < m3_cap - 1e-5f) {
                const float room = m3_cap - std::fabs(m3_acc_);
                const float d = std::clamp(-m3_stability, -room, room);
                m3_acc_ += std::fabs(d);
                push("Stability", d);
            }
        } else {
            m3_streak_ = 0;      // w normie: streak od zera
            m3_state_ = 0;
            m3_acc_ = 0.0f;      // epizod zakonczony -> cap kumulatywny reset
        }
    }

    // M4: aktywny kryzys regionalny (cokolwiek na regionach gracza).
    void step_m4(bool crisis_active) {
        if (crisis_active) {
            if (std::fabs(m4_acc_) < m4_cap - 1e-5f) {
                const float room = m4_cap - std::fabs(m4_acc_);
                const float d = std::clamp(m4_trade, -room, room);
                m4_acc_ += std::fabs(d);
                push("InternationalTrade", d);
            }
        } else {
            m4_acc_ = 0.0f;
        }
    }

    // M5: sredni infl_score ekstremalny. Cap kumulatywny per epizod;
    // zmiana kierunku (low<->high) = nowy epizod (reset akumulatora).
    void step_m5(float avg_infl_score) {
        if (avg_infl_score > static_cast<float>(m5_high)) {
            if (m5_state_ != 1) { m5_state_ = 1; m5_acc_ = 0.0f; }
            if (std::fabs(m5_acc_) < m5_cap - 1e-5f) {
                const float room = m5_cap - std::fabs(m5_acc_);
                const float d = std::clamp(m5_high_delta, -room, room);
                m5_acc_ += std::fabs(d);
                push("ForeignRelations", d);
            }
        } else if (avg_infl_score >= 0.0f && avg_infl_score < static_cast<float>(m5_low)) {
            if (m5_state_ != -1) { m5_state_ = -1; m5_acc_ = 0.0f; }
            if (std::fabs(m5_acc_) < m5_cap - 1e-5f) {
                const float room = m5_cap - std::fabs(m5_acc_);
                const float d = std::clamp(m5_low_delta, -room, room);
                m5_acc_ += std::fabs(d);
                push("ForeignRelations", d);
            }
        } else {
            m5_state_ = 0;
            m5_acc_ = 0.0f;
        }
    }

    // M6: okupacja > n% ludnosci, efekt co n tur. Cap kumulatywny per epizod.
    void step_m6(int turn, float occupied_pop_m, float total_pop_m) {
        const float share = total_pop_m > 0.5f ? occupied_pop_m / total_pop_m * 100.0f : 0.0f;
        if (share > m6_pop_pct) {
            m6_active_ = true;
            if (turn - m6_last_turn_ >= m6_every_turns && std::fabs(m6_acc_) < m6_cap - 1e-5f) {
                m6_last_turn_ = turn;
                const float room = m6_cap - std::fabs(m6_acc_);
                const float dt = std::clamp(m6_trade, -room, room);
                const float dg = std::clamp(m6_gdp, -(room - std::fabs(dt)), room - std::fabs(dt));
                m6_acc_ += std::fabs(dt) + std::fabs(dg);
                push("InternationalTrade", dt);
                push("GDP", dg);
            }
        } else {
            if (m6_active_) { m6_active_ = false; m6_acc_ = 0.0f; m6_last_turn_ = -1000; }
        }
    }

    // --- SREDNI: wspolny suppress I4 (stempel OUT per neuron) ---
    // OUT-drain >0,05 na neuronie -> IN ignoruje ten neuron przez sredni_suppress_turns tur.
    void mark_out(const std::string& neuron, float delta, int turn) {
        if (std::fabs(delta) > 0.05f) last_out_turn_[neuron] = turn;
    }
    bool in_suppressed(const std::string& neuron, int turn) const {
        auto it = last_out_turn_.find(neuron);
        if (it == last_out_turn_.end()) return false;
        return turn - it->second < sredni_suppress_turns;
    }

    // S8: EMA Democracy (suppress-aware); cel legitymizacji + dryf max s8_max_step/ture.
    void update_s8_ema(int turn, float democracy) {
        if (!enabled) return; // T-I8: baseline — mosty wylaczone, EMA nie zyje
        if (in_suppressed("Democracy", turn)) return;
        if (!s8_init_) { s8_ema_ = democracy; s8_init_ = true; return; }
        s8_ema_ += s8_alpha * (democracy - s8_ema_);
    }
    float s8_legitimacy_target() const {
        if (!s8_init_) return -1.0f;
        return std::clamp(s8_target_base + (s8_ema_ - 0.5f) * s8_gain, 0.0f, 100.0f);
    }
    // Dryf legitymizacji do celu — nigdy nie przeskakuje (T-I5).
    float s8_drift(float current_legitimacy) const {
        const float t = s8_legitimacy_target();
        if (t < 0.0f) return current_legitimacy;
        return current_legitimacy + std::clamp(t - current_legitimacy, -s8_max_step, s8_max_step);
    }
    // S8b: cel napiecia Glowary-Sejm z EMA Democracy (mandat demokratyczny = mniej sporow).
    float s8_auth_target() const {
        if (!s8_init_) return -1.0f;
        return std::clamp(s8_auth_base + (s8_ema_ - 0.5f) * s8_auth_k, 5.0f, 95.0f);
    }
    // Krok dryfu autorytetu: -1/0/+1 w strone celu (stateless, bez pola save).
    int s8_auth_step_toward(float head_vs_sejm) const {
        const float t = s8_auth_target();
        if (t < 0.0f) return 0;
        if (head_vs_sejm > t) return -s8_auth_step;
        if (head_vs_sejm < t) return s8_auth_step;
        return 0;
    }

    // S9: mnoznik ryzyka FOCUS/PROG z GDP/bezrobocia (EMA + clamp 0,75-1,5).
    float s9_risk_mult(int turn, float gdp_norm, float unemployment_norm) {
        if (!enabled) return s9_init_ ? s9_ema_ : 1.0f; // T-I8: baseline
        if (in_suppressed("GDP", turn)) return s9_init_ ? s9_ema_ : 1.0f;
        float raw = 1.0f + (0.5f - gdp_norm) * s9_gdp_k + (unemployment_norm - 0.5f) * s9_unemp_k;
        raw = std::clamp(raw, s9_min, s9_max);
        if (!s9_init_) { s9_ema_ = raw; s9_init_ = true; return s9_ema_; }
        s9_ema_ += s9_alpha * (raw - s9_ema_);
        return s9_ema_;
    }
    // S9b: dryf sektorow z mnoznika ryzyka (silna gospodarka = +1, slaba = -1).
    int s9_sector_drift(float risk_mult) const {
        if (risk_mult < s9_sect_good_below) return s9_sect_good;
        if (risk_mult > s9_sect_bad_above) return s9_sect_bad;
        return 0;
    }

    // S10: postawa zagraniczna -1 (izolacja)..+1 (kooperacja) z suwakow 0..1.
    // stance = clamp(-1 + 2*sum(w_i*s_i)/sum|w_i|); zero zaangażowania -> -1 (T-I6).
    void set_s10_sliders(float mil, float aid, float diplo, float border_open, float tariff_open, float service) {
        const float s[6] = {std::clamp(mil, 0.0f, 1.0f), std::clamp(aid, 0.0f, 1.0f),
                            std::clamp(diplo, 0.0f, 1.0f), std::clamp(border_open, 0.0f, 1.0f),
                            std::clamp(tariff_open, 0.0f, 1.0f), std::clamp(service, 0.0f, 1.0f)};
        const float w[6] = {s10_w_mil, s10_w_aid, s10_w_diplo, s10_w_border, s10_w_tariff, s10_w_service};
        float acc = 0.0f, wsum = 0.0f;
        for (int i = 0; i < 6; ++i) { acc += w[i] * s[i]; wsum += std::fabs(w[i]); }
        s10_stance_ = wsum > 1e-4f ? std::clamp(-1.0f + 2.0f * acc / wsum, -1.0f, 1.0f) : -1.0f;
        s10_known_ = true;
    }
    float s10_stance() const { return s10_stance_; }
    // Modyfikator kosztu traktatow/sankcji: postawa -1 -> s10_cost_low, +1 -> s10_cost_high
    // (kawalkowo liniowo przez 0 -> 1,0; bez EMA — stan polityk).
    float s10_cost_mult() const {
        if (!enabled || !s10_known_) return 1.0f;
        if (s10_stance_ <= 0.0f) return 1.0f + (-s10_stance_) * (s10_cost_low - 1.0f);
        return 1.0f - s10_stance_ * (1.0f - s10_cost_high);
    }

    // S11: EMA _winning_ (suppress-aware) -> modyfikator S_rebel sali +/-s11_max_pp.
    // Wysokie poparcie = dyscyplina (ujemny wklad do S_rebel), niskie = wiecej buntow.
    void update_s11_ema(int turn, float winning) {
        if (!enabled) return; // T-I8: baseline
        if (in_suppressed("_winning_", turn)) return;
        if (!s11_init_) { s11_ema_ = winning; s11_init_ = true; return; }
        s11_ema_ += s11_alpha * (winning - s11_ema_);
    }
    float s11_rebel_mod_pp() const {
        if (!s11_init_) return 0.0f;
        return std::clamp((s11_ema_ - 0.5f) * 2.0f * s11_max_pp, -s11_max_pp, s11_max_pp);
    }

    // M8: epizod justyfikacji (sensi H1). Start = nowy epizod (reset capu);
    // delta TYLKO na ukonczona justyfikacje (m8_complete); anulowanie konczy
    // epizod bez delty. Cap kumulatywny per epizod (lekcja M3 z review 2031).
    void m8_episode_start() { m8_active_ = true; m8_acc_ = 0.0f; }
    void m8_episode_cancel() { m8_active_ = false; m8_acc_ = 0.0f; }
    void m8_complete() {
        if (!m8_active_ || std::fabs(m8_acc_) >= m8_cap - 1e-5f) return;
        const float room = m8_cap - std::fabs(m8_acc_);
        const float d = std::clamp(m8_trade, -room, room);
        m8_acc_ += std::fabs(d);
        push("InternationalTrade", d);
    }
    bool m8_episode_active() const { return m8_active_; }

    // M-IN1: mnoznik kosztu/timera justyfikacji wg pasma Democracy (odczyt
    // punktowy przy probie justify, bez EMA — sensi: brak petli).
    float in1_mult(float democracy) const {
        if (democracy >= in1_high) return in1_high_mult;
        if (democracy <= in1_low) return in1_low_mult;
        return 1.0f;
    }

    // --- serializacja: ibrg| per most (max 1 linia na most; loader tolerancyjny) ---
    void save(std::ostream& f) const {
        f << "ibrg|m3|" << m3_acc_ << "|" << m3_streak_ << "\n";
        f << "ibrg|m4|" << m4_acc_ << "\n";
        f << "ibrg|m5|" << m5_acc_ << "\n";
        f << "ibrg|m6|" << m6_acc_ << "|" << m6_active_ << "|" << m6_last_turn_ << "\n";
        f << "ibrg|m2b|" << last_form_turn_ << "\n";
        // SREDNI: pola EMA mostow IN (plan I5; S7 odroczony do T8 profiles).
        f << "ibrg|s8|" << s8_ema_ << "|" << (s8_init_ ? 1 : 0) << "\n";
        f << "ibrg|s9|" << s9_ema_ << "|" << (s9_init_ ? 1 : 0) << "\n";
        f << "ibrg|s11|" << s11_ema_ << "|" << (s11_init_ ? 1 : 0) << "\n";
    }

    // ln = tresc po prefiksie "ibrg|".
    void load_line(const std::string& ln) {
        std::string tag, a, b, c;
        std::stringstream ss(ln);
        std::getline(ss, tag, '|');
        std::getline(ss, a, '|');
        std::getline(ss, b, '|');
        std::getline(ss, c, '|');
        if (tag == "m3") { m3_acc_ = std::atof(a.c_str()); m3_streak_ = std::clamp(std::atoi(b.c_str()), 0, 48); }
        else if (tag == "m4") { m4_acc_ = std::atof(a.c_str()); }
        else if (tag == "m5") { m5_acc_ = std::atof(a.c_str()); }
        else if (tag == "m6") { m6_acc_ = std::atof(a.c_str()); m6_active_ = std::atoi(b.c_str()) != 0; m6_last_turn_ = std::atoi(c.c_str()); }
        else if (tag == "m2b") { last_form_turn_ = std::atoi(a.c_str()); }
        else if (tag == "s8") { s8_ema_ = std::atof(a.c_str()); s8_init_ = std::atoi(b.c_str()) != 0; }
        else if (tag == "s9") { s9_ema_ = std::atof(a.c_str()); s9_init_ = std::atoi(b.c_str()) != 0; }
        else if (tag == "s11") { s11_ema_ = std::atof(a.c_str()); s11_init_ = std::atoi(b.c_str()) != 0; }
    }

private:
    float m2a_cap_ = 0.04f;
    float m3_acc_ = 0.0f;   // |stab| zuzyte w epizodzie M3
    int m3_streak_ = 0;
    int m3_state_ = 0;      // -1 low / 0 norma / 1 high (reset przy zmianie epizodu)
    float m4_acc_ = 0.0f;
    float m5_acc_ = 0.0f;
    int m5_state_ = 0;      // -1 low / 0 norma / 1 high
    float m6_acc_ = 0.0f;
    bool m6_active_ = false;
    int m6_last_turn_ = -1000;
    int last_form_turn_ = -1000;
    // SREDNI: stan mostow IN (EMA + suppress I4) i S10 (stan polityk).
    std::map<std::string, int> last_out_turn_;
    float s8_ema_ = 0.0f;  bool s8_init_ = false;
    float s9_ema_ = 1.0f;  bool s9_init_ = false;
    float s11_ema_ = 0.5f; bool s11_init_ = false;
    float s10_stance_ = -1.0f;
    bool s10_known_ = false;
    bool m8_active_ = false;
    float m8_acc_ = 0.0f;
};

} // namespace d4gse::ibrg
