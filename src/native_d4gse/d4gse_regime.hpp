#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace d4gse::regime {

enum class ElectionMode {
    ELECTIONS_FREE = 0,
    ELECTIONS_MANAGED = 1,
    ELECTIONS_ONE_PARTY = 2,
    ELECTIONS_SUSPENDED = 3,
};

enum class DecreeMode {
    DECREE_NONE = 0,
    DECREE_EMERGENCY = 1,
    DECREE_FULL = 2,
};

enum class EmergencyState {
    NONE = 0,
    STATE_OF_EMERGENCY = 1,
    MARTIAL_LAW = 2,
};

enum class CrisisStage {
    CALM = 0,
    WARNING = 1,
    CRISIS = 2,
    COUP_OR_REVOLUTION = 3,
};

// P3H.2: progi legitymizacji (>70 silna, 40-70 normalna, 20-40 slaba, <20 kryzys).
enum class LegitimacyLevel {
    LEGIT_CRISIS = 0,
    LEGIT_WEAK = 1,
    LEGIT_NORMAL = 2,
    LEGIT_STRONG = 3,
};

// P3H.2: wpis z ewidencji legitymizacji (explicite czynniki, najnowsze na przodzie).
struct LegitimacyEvent {
    int delta = 0;
    std::string kind;    // np. WYBORY_WYGRANE, WYBORY_PRZEGRANE, KRYZYS_KONSTYTUCYJNY, PRZEWROT
    std::string note_pl;
};

enum class InstitutionId {
    PARLIAMENT = 0,
    JUDICIARY = 1,
    MILITARY = 2,
    SECURITY = 3,
    MEDIA = 4,
    PRESIDENT = 5,
    REGIONS = 6,
    COUNT = 7,
};

struct InstitutionState {
    InstitutionId id = InstitutionId::PARLIAMENT;
    std::string key;
    std::string name_pl;
    int control = 25;     // 0..100 (independence = 100 - control)
    int loyalty = 65;     // 0..100
    int legitimacy = 70;  // 0..100

    int independence() const { return std::clamp(100 - control, 0, 100); }
};

struct RegimeDefinition {
    std::string id;
    std::string name_pl;
    std::string head_of_state;
    ElectionMode election_mode = ElectionMode::ELECTIONS_FREE;
    DecreeMode decree_mode = DecreeMode::DECREE_NONE;
    float const_threshold = 0.66f;
    bool allow_opp_bills = true;
    bool allows_party_ban = false;
    float pc_cost_mult = 1.0f;
    float whip_bonus = 0.0f;
    int max_pc_bonus = 0;
    int base_legitimacy = 75;
    int pc_per_turn_bonus = 0;
    float coalition_cost_mult = 1.0f;
    // B10: klucze z regimes.ini, wczesniej ignorowane przez loader.
    int president_power = 25;
    int regional_autonomy = 70;
    int lag_turns = 2;
    int budget_control = 80;
    int media_pluralism = 85;
    int court_review = 90;
    int emergency_cap = 2;
    // 11.5: modyfikatory ustroju (RegimeModifiers)
    float pc_per_turn = 0.0f;
    float legitimacy_drift = 0.0f;
    float election_threshold_pct = 0.0f;
    float media_bonus_pct = 0.0f;
    float court_strike_chance = 0.0f;
    int decree_limit = 0;
    float opposition_suppression = 0.0f;
};

enum class ActionCategory {
    REGIME = 0,
    INSTITUTIONS = 1,
    OPPOSITION = 2,
    ECONOMY = 3,
    SECURITY_LAW = 4,
    IDEOLOGY = 5,
};

struct RegimeModifiers {
    float pc_per_turn = 0.0f;
    float legitimacy_drift = 0.0f;
    float election_threshold_pct = 0.0f;
    float media_bonus_pct = 0.0f;
    float court_strike_chance = 0.0f;
    int decree_limit = 0;
    float opposition_suppression = 0.0f;
};

struct RegimeAction {
    std::string id;
    std::string title_pl;
    std::string desc_pl;
    std::string req_desc_pl;
    ActionCategory category = ActionCategory::INSTITUTIONS;
    InstitutionId target_inst = InstitutionId::JUDICIARY;
    int delta_control = 0;
    int delta_loyalty = 0;
    int delta_legit = 0;
    int pc_cost = 12;
    float required_threshold = 0.60f;
    std::string target_regime_id; // non-empty if this action transforms the regime
    std::string d4_policy_id;
    float d4_policy_targ = -1.0f;
};

struct TurnTelemetry {
    float approval = 0.52f;
    float gdp = 0.55f;
    float unemployment = 0.20f;
    float crime = 0.25f;
    float corruption = 0.20f;
    float jud_indep_policy = 0.80f;
    float press_free_policy = 0.85f;
    float mil_spending_policy = 0.50f;
    float sec_repression_policy = 0.20f;
    bool gov_collapsed = false;
    int failed_gov_bills = 0;
    int coalition_stability = 75;
    float patriot_happy = 0.50f;
    float union_happy = 0.50f;
    float cap_happy = 0.50f;
    float lib_happy = 0.50f;
};

struct RegimeSnapshot {
    std::string regime_id;
    int regime_legitimacy = 75;
    int regime_stability = 75;
    int coup_risk = 10;
    int revolution_risk = 10;
    EmergencyState emergency_state = EmergencyState::NONE;
    CrisisStage crisis_stage = CrisisStage::CALM;
    int crisis_cooldown_turns = 0;
    std::array<InstitutionState, 7> institutions;
};

struct ConstitutionDraft {
    std::string target_regime_id = "PARLIAMENTARY_DEMOCRACY";
    int rule_social = 0;            // 0: 0=Zwykla, 1=Bezwzgledna, 2=3/5, 3=2/3
    int rule_economic = 1;          // 1: domyslnie Bezwzgledna (>50%)
    int rule_security = 1;          // 2: domyslnie Bezwzgledna (>50%)
    int rule_constitution = 3;      // 3: domyslnie 2/3
    int decree_mode = 0;            // 4: 0=Brak, 1=Stan Wyjatkowy, 2=Pelne Dekrety
    int judiciary_mode = 0;         // 5: 0=Niezalezne, 1=Ograniczone, 2=Podporzadkowane
    int electoral_system = 0;       // 6: 0=D'Hondt, 1=Sainte-Lague, 2=JOW (FPTP)
    int term_length_turns = 16;     // 7: 12=3 lata, 16=4 lata, 20=5 lat, 0=Bezterminowa
    int electoral_threshold_pct = 5;// 8: 0, 3, 5, 8
    int veto_power = 1;             // 9: 0=Brak, 1=Zawieszajace (3/5), 2=Absolutne
    int debt_limit_mode = 1;        // 10: 0=Brak, 1=Limit 60% PKB, 2=Twarda regula 45% PKB
    int rpp_constitutional = 0;     // 11: 0=Niezalezna RPP, 1=Koordynowana, 2=Rzadowa
    int media_freedom_mode = 0;     // 12: 0=Wolne Media, 1=Rada Mediow, 2=Cenzura Panstwowa
    int local_autonomy_mode = 0;    // 13: 0=Silny Samorzad, 1=Mieszany, 2=Centralizacja
    int upper_chamber_mode = 1;     // 14: 0=Jednoizbowy, 1=Senat, 2=Rada Koronna/Panstwa
    int emergency_approval = 0;     // 15: 0=Zgoda Sejmu, 1=Dekret z kontrola, 2=Samowladny
    int party_ban_clause = 0;       // 16: 0=Chronione, 1=Orzeczenie TK, 2=Decyzja Rzadu
    int referendum_required = 0;    // 17: 0=Opcjonalne, 1=Obowiazkowe przy zmianie ustroju
    int default_bill_impl_turns = 2;// 18: 1..6 tur wdrozenia domyslnego ustawy
    int max_bills_per_turn = 0;     // 19: 0=Bez limitu, 3, 5, 8
    int quorum_pct = 50;
    int committee_role = 1;
    int president_selection = 1;
    int civic_initiative_threshold = 100000;
    int mp_immunity = 1;
    int court_review_pct = 90;
    int union_rights = 1;
    int ownership_model = 1;
    int legal_hierarchy = 1;
    int assembly_freedom = 2;
    int senate_veto_mode = 1;                  // 30: 0=Brak, 1=Zwykla, 2=Silny 3/5
    int constitutional_ratification_mode = 1;  // 31: 0=Szybka, 1=Pelna 5-etapowa
    int presidential_veto_default = 1;         // 32: 1=Domyslne weto aktywne, 0=Odwolane
    int debt_brake_pct = 60;                   // 33: 60 / 45 % PKB
    int central_bank_mandate = 0;              // 34: 0=Cel inflacyjny RPP, 1=Podwojny
    int media_pluralism_guard = 1;             // 35: 1=Ochrona prasy, 0=Rada Mediow
    int local_autonomy_level = 2;              // 36: 0=Centralizacja, 2=Silny samorzad
    int emergency_term_limit = 3;              // 37: 3 lub 6 tur
    int tribunal_term_years = 12;              // 38: 12 lub 16 tur
    int coalition_stability_clause = 0;        // 39: 0=Zwykle, 1=Konstruktywne wotum
    int referendum_quorum_hard = 50;           // 40: 30 / 40 / 50%
    int max_terms = 3;                         // 41: 2 / 3 / 0 (Bez limitu)
    int veto_threshold_mode = 0;               // 42: 0=3/5, 1=2/3
    int senate_budget_role = 1;                // 43: 0=Doradczy, 1=Poprawki, 2=Weto budzetu
    int const_amend_delay = 0;                 // 44: 0=Natychmiast, 1=Od nast. kadencji
    int supreme_court_size = 15;               // 45: 9 / 15 / 21
    int tribunal_size = 15;                    // 46: 9 / 15 / 21
    int head_dissolution_limit = 1;            // 47: 0=Zakaz, 1=Raz na kad., 2=Pelne
    int speech_protection = 1;                 // 48: 0=Ograniczona, 1=Standard, 2=Silna (I Popr.)
    int fiscal_audit_chamber = 1;              // 49: 0=Slaba NIK, 1=Niezalezna NIK
};

struct DoctrinalDirection {
    std::string id;
    std::string regime_id;
    std::string name_pl;
    std::string desc_pl;
    int pc_bonus = 0;
    float whip_delta = 0.0f;
    int leg_delta = 0;
    int sanc_delta = 0;
    int res_delta = 0;
};

struct ExecutiveConflictState {
    int head_vs_pm = 18;         // 0..100
    int head_vs_sejm = 20;       // 0..100
    int pm_vs_sejm = 15;         // 0..100
    bool cohabitation_active = false;
    int veto_streak = 0;
    std::string last_conflict_note = "Wspolpraca organow wladzy stabilna.";
};

enum class HeadOfStateKind {
    PRESIDENT = 0,
    MONARCH = 1,
    COLLEGIAL = 2,
    NONE = 3,
};

enum class HeadSelectionKind {
    DIRECT_ELECTION = 0,
    PARLIAMENT_VOTE = 1,
    HEREDITARY = 2,
    APPOINTED_COUNCIL = 3,
    COUP_OR_FORCE = 4,
};

// Faza 3/4: model ustrojowy steruje realnymi kompetencjami, nie tylko opisem.
enum class PresidentialModel {
    PARLIAMENTARY = 0,
    PRESIDENTIAL = 1,
    SEMI_PRESIDENTIAL = 2,
};

// PREZ-2: macierz kompetencji glowy panstwa. Status: 0=ZABLOKOWANE,
// 1=DOSTEPNE, 2=WARUNKOWE (wymaga zgody Sejmu/kontroli). Tabela liczy sie
// z profilu ustrojowego — UI renderuje, nigdy nie hardcoduje.
struct PresidentialPower {
    std::string id;
    std::string label_pl;
    std::string basis_pl;
    bool formal = true;          // false = wplyw nieformalny (nie zmienia praw)
    int status = 0;
    std::string status_reason;   // powod blokady/warunku — jedno zrodlo dla macierzy i DZIALANIA
};

struct RegimeProfile {
    std::string profile_id = "PARLIAMENTARY_REPUBLIC";
    std::string display_name_pl = "Republika Parlamentarna";
    HeadOfStateKind head_kind = HeadOfStateKind::PRESIDENT;
    HeadSelectionKind head_selection = HeadSelectionKind::PARLIAMENT_VOTE;
    std::string head_title_pl = "Prezydent (Reprezentacyjny)";
    std::string tab_label_pl = "PREZYDENT";
    std::string gov_title_pl = "Rada Ministrow";
    std::string gov_table_title_pl = "POSIEDZENIE RADY MINISTROW";
    bool has_pm = true;
    bool pm_depends_on_parliament = true;
    bool has_elections = true;
    bool has_presidential_campaign = false;
    bool has_legislative_initiative = false;
    bool has_veto = true;
    bool can_dissolve_parliament = false;
    bool can_declare_emergency = false;
    bool can_pardon = true;
    int executive_power = 25;
    int judicial_review_strength = 90;
    int term_length_turns = 16;
    std::string data_source = "regimes.ini";
    std::string confidence = "high";
    bool is_fallback = false;
};

class RegimeEngine {
public:
    std::map<std::string, RegimeDefinition> registry;
    std::string current_regime_id = "PARLIAMENTARY_DEMOCRACY";
    int rule_social = 0;       // 0=Zwykla, 1=Bezwzgledna, 2=3/5, 3=2/3
    int rule_economic = 1;
    int rule_security = 1;
    int rule_constitution = 3;
    // 7 twardych parametrow ustrojowych
    int electoral_threshold_pct = 5;
    int veto_power = 1;             // 0=Brak, 1=Zawieszajace 3/5, 2=Absolutne
    int judiciary_mode = 0;         // 0=Niezalezne, 1=Ograniczone, 2=Podporzadkowane
    int debt_limit_mode = 1;        // 0=Brak, 1=60% PKB, 2=45% PKB
    int media_freedom_mode = 0;     // 0=Wolne, 1=Rada Mediow, 2=Cenzura
    int term_length_turns = 16;     // 12/16/20/0
    int presidential_term_turns = 0; // PREZ-1: kadencja glowy; 0 = auto per profil (16, polprezydencka 12)
    int max_terms = 3;              // 0 = bez limitu; z artykulu konstytucji
    float veto_threshold = 0.60f;   // prog odrzucenia weta (3/5 lub 2/3)
    int referendum_threshold_pct = 30; // minimalna frekwencja waznosci referendum
    int court_review_pct = 90;      // sila kontroli sadowej (0..100)
    bool party_ban_allowed = false; // artykul o ochronie wielopartyjnosci
    int party_ban_clause = 0;       // 0=Chronione, 1=TK, 2=Rzad
    // Etap 5: uprawnienia nadane przez akcje ustrojowe
    bool president_dissolve_right = false;
    bool free_vote_next_bill = false;
    int upper_chamber_mode = 1;     // 0=Jednoizbowy, 1=Senat, 2=Rada Koronna
    int local_autonomy_mode = 0;    // 0=Samorzad, 1=Mieszany, 2=Centralizacja
    int emergency_approval = 0;     // 0=Sejm, 1=Kontrola, 2=Samowladny
    int referendum_required = 0;    // 0=Opcjonalne, 1=Obowiazkowe
    int senate_veto_mode = 1;       // 0=Brak, 1=Poprawki, 2=Silny 3/5
    int constitutional_ratification_mode = 1; // 1=Pelna 5-etapowa ratyfikacja
    int emergency_term_limit = 3;   // max tur stanu wyjatkowego
    int emergency_turns_active = 0; // licznik tur aktywnego stanu wyjatkowego
    int tribunal_term_years = 12;   // kadencja sedziow TK/SN
    bool coalition_stability_clause = false;
    int media_pluralism_guard = 1;  // A42/A43: 1=ochrona pluralizmu mediow
    int default_bill_impl_turns = 2;
    int max_bills_per_turn = 0;
    std::string head_of_state_party_id;
    std::string successor_title_pl = "Marszalek Sejmu (Wybory)";
    int presidential_election_turns_left = 12;
    int presidential_election_cooldown_turns_left = 0;
    int crown_neutrality = 78; // 0..100 neutralnosc i legitymacja sukcesji w monarchii
    std::string country_preset_source = "fallback";
    std::string country_preset_confidence = "fallback";

    ConstitutionDraft const_draft;
    int regime_legitimacy = 76;
    std::vector<LegitimacyEvent> legitimacy_events; // P3H.2: explicite czynniki, najnowsze na przodzie, cap 16
    int regime_stability = 75;
    int coup_risk = 8;
    int revolution_risk = 10;
    int institutional_resistance = 12; // 0..100
    int international_sanctions = 0;   // 0..100
    std::string active_resistance_event; // np. "Strajk Urzedow", "Blokada Sadow", "Bunt Garnizonu"
    ExecutiveConflictState exec_conflict;
    std::vector<DoctrinalDirection> doctrines;
    std::string active_doctrine_id;
    EmergencyState emergency_state = EmergencyState::NONE;
    CrisisStage crisis_stage = CrisisStage::CALM;
    int crisis_cooldown_turns = 0;
    bool crisis_is_coup = false;
    bool pending_crisis_modal = false;
    bool pending_interinstitutional_crisis_modal = false;
    int interinstitutional_crisis_cooldown = 0;
    bool pending_gameover_confirm = false;
    int purge_shock = 0;
    std::string prime_minister_name = "Premier (Rzad Parlamentarny)";
    std::string head_of_state_role = "Prezydent (Reprezentacyjny)";
    int pm_approval = 68;
    bool executive_veto_active = false;
    std::array<InstitutionState, 7> institutions;
    std::array<int, 5> region_loyalty = {65, 62, 58, 60, 64}; // Centrum, Polnoc, Poludnie, Wschod, Zachod
    int institutional_lag_turns = 0;                          // N3: lag po zmianie ustroju/konstytucji
    std::array<float, 3> voter_memory = {0.0f, 0.0f, 0.0f};   // N5: 3-decyzyjny bufor pamieci wyborcow
    int voter_memory_idx = 0;

    void record_voter_decision(float delta) {
        voter_memory[static_cast<size_t>(voter_memory_idx % 3)] = std::clamp(delta, -0.25f, 0.25f);
        voter_memory_idx = (voter_memory_idx + 1) % 3;
    }

    float voter_memory_momentum() const {
        return (voter_memory[0] + voter_memory[1] + voter_memory[2]) / 3.0f;
    }

    std::string manage_institution(int inst_idx, int op) {
        if (inst_idx < 0 || inst_idx >= 7) return "Nieprawidlowa instytucja.";
        auto& inst = institutions[static_cast<size_t>(inst_idx)];
        if (op == 0) {
            inst.loyalty = std::clamp(inst.loyalty + 12, 0, 100);
            inst.control = std::clamp(inst.control + 8, 0, 100);
            inst.legitimacy = std::clamp(inst.legitimacy - 4, 0, 100);
            return "Powolano nowego szefa: " + inst.name_pl + " (+12 Lojal., +8 Kontr.)";
        } else if (op == 1) {
            inst.legitimacy = std::clamp(inst.legitimacy + 12, 0, 100);
            inst.control = std::clamp(inst.control - 6, 0, 100);
            institutional_resistance = std::clamp(institutional_resistance - 8, 0, 100);
            return "Zreformowano instytucje: " + inst.name_pl + " (+12 Zauf., -8 Opor)";
        } else {
            inst.control = std::clamp(inst.control + 20, 0, 100);
            inst.loyalty = std::clamp(inst.loyalty - 14, 0, 100);
            inst.legitimacy = std::clamp(inst.legitimacy - 12, 0, 100);
            purge_shock = std::min(100, purge_shock + 10);
            return "Czystka kadrowa w: " + inst.name_pl + " (+20 Kontr., -14 Lojal.)";
        }
    }

    std::string manage_region(int reg_idx, int op) {
        if (reg_idx < 0 || reg_idx >= 5) return "Nieprawidlowy region.";
        static const char* rnames[5] = {"Centrum", "Polnoc", "Poludnie", "Wschod", "Zachod"};
        if (op == 0) {
            region_loyalty[static_cast<size_t>(reg_idx)] = std::clamp(region_loyalty[static_cast<size_t>(reg_idx)] + 10, 0, 100);
            return std::string("Dotacja dla regionu ") + rnames[reg_idx] + " (+10% lojalnosci).";
        } else if (op == 1) {
            region_loyalty[static_cast<size_t>(reg_idx)] = std::clamp(region_loyalty[static_cast<size_t>(reg_idx)] + 12, 0, 100);
            institutional_resistance = std::clamp(institutional_resistance - 4, 0, 100);
            return std::string("Rozszerzono autonomie regionu ") + rnames[reg_idx] + " (+12% lojalnosci).";
        } else {
            region_loyalty[static_cast<size_t>(reg_idx)] = std::clamp(region_loyalty[static_cast<size_t>(reg_idx)] - 10, 0, 100);
            regime_stability = std::clamp(regime_stability + 5, 0, 100);
            institutional_resistance = std::clamp(institutional_resistance + 6, 0, 100);
            return std::string("Lokalny stan wyjatkowy w regionie ") + rnames[reg_idx] + " (+5 Stab, -10% lojal.).";
        }
    }

    bool is_path_unlocked(const std::string& target_id, std::string& out_missing) const {
        out_missing.clear();
        if (target_id.empty() || target_id == current_regime_id) return true;
        if (target_id == "PARLIAMENTARY_DEMOCRACY" || target_id == "PARLIAMENTARY_REPUBLIC") {
            if (institutions[1].independence() < 45) { out_missing = "Niezaleznosc Sadow >= 45%"; return false; }
            if (regime_legitimacy < 40) { out_missing = "Legitymizacja >= 40"; return false; }
            return true;
        }
        if (target_id == "PRESIDENTIAL_DEMOCRACY" || target_id == "PRESIDENTIAL_REPUBLIC" || target_id == "SEMI_PRESIDENTIAL") {
            if (institutions[0].control < 45) { out_missing = "Kontrola Sejmu >= 45%"; return false; }
            if (regime_stability < 35) { out_missing = "Stabilnosc >= 35"; return false; }
            return true;
        }
        if (target_id == "CONSTITUTIONAL_MONARCHY" || target_id == "EXECUTIVE_MONARCHY") {
            if (regime_legitimacy < 45) { out_missing = "Legitymizacja >= 45"; return false; }
            if (institutions[5].control < 50) { out_missing = "Kontrola Glowy Panstwa >= 50%"; return false; }
            return true;
        }
        if (target_id == "AUTHORITARIAN_REPUBLIC" || target_id == "DICTATORSHIP" ||
            target_id == "ONE_PARTY_STATE" || target_id == "MILITARY_JUNTA") {
            if (institutions[2].control < 60) { out_missing = "Kontrola Sil Zbrojnych >= 60%"; return false; }
            if (institutions[1].control < 55) { out_missing = "Kontrola Sadow >= 55%"; return false; }
            if (regime_stability < 40) { out_missing = "Stabilnosc >= 40"; return false; }
            return true;
        }
        if (regime_stability < 40) { out_missing = "Stabilnosc >= 40"; return false; }
        // HIGH#2: znane id bez dedykowanej sciezki (HYBRID/SOCIALIST/COMMUNIST/FASCIST/
        // ABSOLUTE_MONARCHY/THEOCRATIC/TECHNOCRATIC/CORPORATIST) nie moga byc automatycznie
        // zielone — brak celu w available_actions to dead-end.
        out_missing = "Brak sciezki reformy do tego ustroju (" + target_id + ")";
        return false;
    }

    std::string transformation_summary() const {
        if (current_regime_id == "PARLIAMENTARY_DEMOCRACY" || current_regime_id == "CONSTITUTIONAL_MONARCHY")
            return "Sciezka ustroju: Prezydencjalizm (Kontr. Sejm >=50%) lub Autorytaryzm (Kontr. Armia/Sady >=70%, Stab >=45%)";
        if (current_regime_id == "PRESIDENTIAL_REPUBLIC" || current_regime_id == "SEMI_PRESIDENTIAL")
            return "Sciezka ustroju: Republika Parl. (Zauf. >=60%) lub Monarchia/Autorytaryzm (Kontr. >=75%)";
        return "Sciezka ustroju: Reformy demokratyczne (-Kontr., +Zauf. Sadow) lub Konsolidacja Wladzy (+Kontr. Aparatu)";
    }
    std::vector<RegimeAction> available_actions;

    RegimeEngine() {
        register_builtin_regimes();
        reset_institutions_for_regime(current_regime_id);
        build_default_actions();
        build_doctrines();
    }

    static std::string trim(const std::string& s) {
        size_t b = 0;
        while (b < s.size() && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r' || s[b] == '\n')) ++b;
        size_t e = s.size();
        while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r' || s[e - 1] == '\n')) --e;
        return s.substr(b, e - b);
    }

    static ElectionMode parse_election_mode(const std::string& v) {
        if (v == "ELECTIONS_MANAGED") return ElectionMode::ELECTIONS_MANAGED;
        if (v == "ELECTIONS_ONE_PARTY") return ElectionMode::ELECTIONS_ONE_PARTY;
        if (v == "ELECTIONS_SUSPENDED") return ElectionMode::ELECTIONS_SUSPENDED;
        return ElectionMode::ELECTIONS_FREE;
    }

    static DecreeMode parse_decree_mode(const std::string& v) {
        if (v == "DECREE_FULL") return DecreeMode::DECREE_FULL;
        if (v == "DECREE_EMERGENCY") return DecreeMode::DECREE_EMERGENCY;
        return DecreeMode::DECREE_NONE;
    }

    void register_builtin_regimes() {
        registry.clear();
        auto add = [&](const std::string& id, const std::string& n, const std::string& hos,
                       ElectionMode em, DecreeMode dm, float thr, bool opp, bool ban,
                       float pcm, float wb, int mpcb, int bl, int pctb, float ccm) {
            registry[id] = {id, n, hos, em, dm, thr, opp, ban, pcm, wb, mpcb, bl, pctb, ccm};
        };
        add("PARLIAMENTARY_DEMOCRACY", "Demokracja Parlamentarna", "Prezydent (Reprezentacyjny) / Premier",
            ElectionMode::ELECTIONS_FREE, DecreeMode::DECREE_NONE, 0.66f, true, false, 1.00f, 0.00f, 0, 78, 0, 1.00f);
        add("PRESIDENTIAL_DEMOCRACY", "Demokracja Prezydencka", "Prezydent (Silna Wladza Wykonawcza)",
            ElectionMode::ELECTIONS_FREE, DecreeMode::DECREE_EMERGENCY, 0.66f, true, false, 0.95f, 0.05f, 2, 76, 1, 0.95f);
        add("CONSTITUTIONAL_MONARCHY", "Monarchia Konstytucyjna", "Monarcha + Premier",
            ElectionMode::ELECTIONS_FREE, DecreeMode::DECREE_EMERGENCY, 0.66f, true, false, 0.90f, 0.05f, 2, 82, 1, 0.90f);
        add("HYBRID_REGIME", "System Hybrydowy", "Prezydent (Dominujacy)",
            ElectionMode::ELECTIONS_MANAGED, DecreeMode::DECREE_EMERGENCY, 0.60f, true, true, 0.85f, 0.12f, 5, 60, 1, 0.85f);
        add("AUTHORITARIAN_REPUBLIC", "Republika Autorytarna", "Prezydent / Przewodniczacy Rady",
            ElectionMode::ELECTIONS_MANAGED, DecreeMode::DECREE_FULL, 0.50f, false, true, 0.75f, 0.18f, 8, 48, 2, 0.75f);
        add("ONE_PARTY_STATE", "System Jednopartyjny", "Pierwszy Sekretarz / Przewodniczacy",
            ElectionMode::ELECTIONS_ONE_PARTY, DecreeMode::DECREE_FULL, 0.50f, false, true, 0.70f, 0.22f, 10, 50, 2, 0.70f);
        add("SOCIALIST_STATE", "Panstwo Socjalistyczne", "Rada Panstwa / Premier Ludowy",
            ElectionMode::ELECTIONS_ONE_PARTY, DecreeMode::DECREE_FULL, 0.60f, false, true, 0.80f, 0.16f, 8, 54, 1, 0.80f);
        add("COMMUNIST_STATE", "Komunizm (Marksistowsko-Leninowski)", "Biuro Polityczne / I Sekretarz",
            ElectionMode::ELECTIONS_ONE_PARTY, DecreeMode::DECREE_FULL, 0.00f, false, true, 0.65f, 0.28f, 14, 45, 3, 0.60f);
        add("FASCIST_STATE", "Faszyzm / Nacjonalizm Totalitarny", "Wodz / Rada Korporacyjna",
            ElectionMode::ELECTIONS_ONE_PARTY, DecreeMode::DECREE_FULL, 0.00f, false, true, 0.60f, 0.28f, 15, 42, 3, 0.60f);
        add("MILITARY_JUNTA", "Junta Wojskowa", "Rada Ocalenia Narodowego",
            ElectionMode::ELECTIONS_SUSPENDED, DecreeMode::DECREE_FULL, 0.00f, false, true, 0.60f, 0.30f, 12, 36, 3, 0.60f);
        add("ABSOLUTE_MONARCHY", "Monarchia Absolutna", "Monarcha Absolutny",
            ElectionMode::ELECTIONS_SUSPENDED, DecreeMode::DECREE_FULL, 0.00f, false, true, 0.60f, 0.24f, 12, 56, 2, 0.65f);
        add("DICTATORSHIP", "Dyktatura Cywilna", "Dyktator / Prezydent Dozywotni",
            ElectionMode::ELECTIONS_SUSPENDED, DecreeMode::DECREE_FULL, 0.00f, false, true, 0.55f, 0.30f, 15, 38, 3, 0.55f);
        // 11.4: trzy nowe ustroje (pelne 7 kluczy nadaje regimes.ini, tu bezpieczne domyslne)
        add("TECHNOCRATIC_STATE", "Panstwo Technokratyczne", "Rada Ekspertow / Premier Technokratyczny",
            ElectionMode::ELECTIONS_FREE, DecreeMode::DECREE_EMERGENCY, 0.60f, true, false, 0.90f, 0.05f, 2, 62, 1, 0.90f);
        add("THEOCRATIC_STATE", "Panstwo Teokratyczne", "Najwyzszy Kaplan / Rada Religijna",
            ElectionMode::ELECTIONS_MANAGED, DecreeMode::DECREE_FULL, 0.60f, true, true, 0.80f, 0.15f, 6, 58, 2, 0.80f);
        add("CORPORATIST_STATE", "Panstwo Korporacyjne", "Kanclerz / Izba Korporacji",
            ElectionMode::ELECTIONS_MANAGED, DecreeMode::DECREE_EMERGENCY, 0.60f, true, true, 0.85f, 0.10f, 4, 60, 1, 0.85f);
    }

    bool load_regimes_ini(const std::string& path) {
        std::ifstream f(path);
        if (!f) return false;
        std::string line, cur_sec;
        RegimeDefinition cur;
        auto flush = [&]() {
            if (!cur_sec.empty() && !cur.id.empty())
                registry[cur.id] = cur;
        };
        while (std::getline(f, line)) {
            std::string t = trim(line);
            if (t.empty() || t[0] == '#' || t[0] == ';') continue;
            if (t.front() == '[' && t.back() == ']') {
                flush();
                cur_sec = trim(t.substr(1, t.size() - 2));
                cur = RegimeDefinition{};
                cur.id = cur_sec;
                continue;
            }
            size_t eq = t.find('=');
            if (eq == std::string::npos || cur_sec.empty()) continue;
            std::string k = trim(t.substr(0, eq));
            std::string v = trim(t.substr(eq + 1));
            if (k == "name_pl") cur.name_pl = v;
            else if (k == "head_of_state") cur.head_of_state = v;
            else if (k == "election_mode") cur.election_mode = parse_election_mode(v);
            else if (k == "decree_mode") cur.decree_mode = parse_decree_mode(v);
            else if (k == "const_threshold") cur.const_threshold = std::clamp(std::strtof(v.c_str(), nullptr), 0.0f, 1.0f);
            else if (k == "allow_opp_bills") cur.allow_opp_bills = (std::atoi(v.c_str()) != 0);
            else if (k == "allows_party_ban") cur.allows_party_ban = (std::atoi(v.c_str()) != 0);
            else if (k == "pc_cost_mult") cur.pc_cost_mult = std::clamp(std::strtof(v.c_str(), nullptr), 0.3f, 2.0f);
            else if (k == "whip_bonus") cur.whip_bonus = std::clamp(std::strtof(v.c_str(), nullptr), 0.0f, 0.5f);
            else if (k == "max_pc_bonus") cur.max_pc_bonus = std::clamp(std::atoi(v.c_str()), 0, 30);
            else if (k == "base_legitimacy") cur.base_legitimacy = std::clamp(std::atoi(v.c_str()), 10, 100);
            else if (k == "president_power") cur.president_power = std::clamp(std::atoi(v.c_str()), 0, 100);
            else if (k == "regional_autonomy") cur.regional_autonomy = std::clamp(std::atoi(v.c_str()), 0, 100);
            else if (k == "lag_turns") cur.lag_turns = std::clamp(std::atoi(v.c_str()), 0, 8);
            else if (k == "budget_control") cur.budget_control = std::clamp(std::atoi(v.c_str()), 0, 100);
            else if (k == "media_pluralism") cur.media_pluralism = std::clamp(std::atoi(v.c_str()), 0, 100);
            else if (k == "court_review") cur.court_review = std::clamp(std::atoi(v.c_str()), 0, 100);
            else if (k == "emergency_cap") cur.emergency_cap = std::clamp(std::atoi(v.c_str()), 0, 12);
            else if (k == "pc_per_turn") cur.pc_per_turn = std::strtof(v.c_str(), nullptr);
            else if (k == "legitimacy_drift") cur.legitimacy_drift = std::strtof(v.c_str(), nullptr);
            else if (k == "election_threshold_pct") cur.election_threshold_pct = std::strtof(v.c_str(), nullptr);
            else if (k == "media_bonus_pct") cur.media_bonus_pct = std::strtof(v.c_str(), nullptr);
            else if (k == "court_strike_chance") cur.court_strike_chance = std::strtof(v.c_str(), nullptr);
            else if (k == "decree_limit") cur.decree_limit = std::clamp(std::atoi(v.c_str()), 0, 24);
            else if (k == "opposition_suppression") cur.opposition_suppression = std::strtof(v.c_str(), nullptr);
        }
        flush();
        return !registry.empty();
    }

    const RegimeDefinition& current_def() const {
        auto it = registry.find(current_regime_id);
        if (it != registry.end()) return it->second;
        return registry.at("PARLIAMENTARY_DEMOCRACY");
    }

    // Kompromis sensi (c): election_threshold_pct z regimes.ini jest MINIMUM ustroju
    // (TECHNOCRATIC 4, THEOCRATIC 8, CORPORATIST 6; 0 = pelna swoboda gracza).
    int min_electoral_threshold_pct() const {
        return std::clamp(static_cast<int>(std::lround(current_def().election_threshold_pct)), 0, 10);
    }
    int min_electoral_threshold_pct_for(const std::string& regime_id) const {
        auto it = registry.find(regime_id);
        if (it == registry.end()) return min_electoral_threshold_pct();
        return std::clamp(static_cast<int>(std::lround(it->second.election_threshold_pct)), 0, 10);
    }

    RegimeModifiers current_modifiers() const {
        const auto& d = current_def();
        RegimeModifiers m;
        m.pc_per_turn = d.pc_per_turn;
        m.legitimacy_drift = d.legitimacy_drift;
        m.election_threshold_pct = d.election_threshold_pct;
        m.media_bonus_pct = d.media_bonus_pct;
        m.court_strike_chance = d.court_strike_chance;
        m.decree_limit = d.decree_limit;
        m.opposition_suppression = d.opposition_suppression;
        return m;
    }

    PresidentialModel presidential_model() const {
        const auto p = active_profile();
        if (p.head_kind == HeadOfStateKind::MONARCH || p.head_kind == HeadOfStateKind::COLLEGIAL) {
            return PresidentialModel::PARLIAMENTARY;
        }
        if (p.head_kind != HeadOfStateKind::PRESIDENT) {
            return PresidentialModel::PARLIAMENTARY;
        }
        if (p.executive_power >= 65 && !p.pm_depends_on_parliament) {
            return PresidentialModel::PRESIDENTIAL;
        }
        if (p.executive_power >= 55 || (p.executive_power >= 40 && p.has_legislative_initiative &&
                                        p.can_declare_emergency)) {
            return PresidentialModel::SEMI_PRESIDENTIAL;
        }
        return PresidentialModel::PARLIAMENTARY;
    }

    const char* presidential_model_name_pl() const {
        switch (presidential_model()) {
            case PresidentialModel::PRESIDENTIAL: return "Republika prezydencka";
            case PresidentialModel::SEMI_PRESIDENTIAL: return "Republika polprezydencka";
            default: return "Republika parlamentarna";
        }
    }

    RegimeProfile active_profile(int president_selection_override = -1) const {
        const auto& def = current_def();
        RegimeProfile p;
        p.judicial_review_strength = std::clamp(court_review_pct, 0, 100);
        p.term_length_turns = term_length_turns;
        p.data_source = country_preset_source.empty() ? "regimes.ini" : country_preset_source;
        p.confidence = country_preset_confidence.empty() ? "medium" : country_preset_confidence;
        p.executive_power = std::clamp(def.president_power, 0, 100);

        const std::string& rid = current_regime_id;
        if (rid == "PARLIAMENTARY_DEMOCRACY" || rid == "PARLIAMENTARY_REPUBLIC") {
            p.profile_id = "PARLIAMENTARY_REPUBLIC";
            p.display_name_pl = "Republika Parlamentarna";
            p.head_kind = HeadOfStateKind::PRESIDENT;
            p.head_selection = (president_selection_override == 0) ? HeadSelectionKind::DIRECT_ELECTION : HeadSelectionKind::PARLIAMENT_VOTE;
            p.head_title_pl = "Prezydent (Reprezentacyjny)";
            p.tab_label_pl = "PREZYDENT";
            p.has_pm = true;
            p.pm_depends_on_parliament = true;
            p.has_elections = true;
            p.has_presidential_campaign = (p.head_selection == HeadSelectionKind::DIRECT_ELECTION);
            p.has_legislative_initiative = false;
            p.has_veto = (veto_power > 0);
            p.can_dissolve_parliament = president_dissolve_right;
            p.can_declare_emergency = (emergency_approval > 0);
            p.can_pardon = true;
            p.executive_power = std::max(15, std::min(40, def.president_power));
        } else if (rid == "SEMI_PRESIDENTIAL_REPUBLIC" || rid == "HYBRID_REGIME") {
            p.profile_id = (rid == "HYBRID_REGIME") ? "HYBRID_REGIME" : "SEMI_PRESIDENTIAL_REPUBLIC";
            p.display_name_pl = (rid == "HYBRID_REGIME") ? "System Hybrydowy" : "Republika Polprezydencka";
            p.head_kind = HeadOfStateKind::PRESIDENT;
            p.head_selection = HeadSelectionKind::DIRECT_ELECTION;
            p.head_title_pl = (rid == "HYBRID_REGIME") ? "Prezydent (Dominujacy)" : "Prezydent (Polprezydencki)";
            p.tab_label_pl = "PREZYDENT";
            p.has_pm = true;
            p.pm_depends_on_parliament = true;
            p.has_elections = true;
            p.has_presidential_campaign = true;
            p.has_legislative_initiative = true;
            p.has_veto = (veto_power > 0);
            p.can_dissolve_parliament = true;
            p.can_declare_emergency = (emergency_approval > 0 || def.decree_mode != DecreeMode::DECREE_NONE);
            p.can_pardon = true;
            p.executive_power = std::max(55, def.president_power);
        } else if (rid == "PRESIDENTIAL_DEMOCRACY" || rid == "PRESIDENTIAL_REPUBLIC") {
            p.profile_id = "PRESIDENTIAL_REPUBLIC";
            p.display_name_pl = "Republika Prezydencka";
            p.head_kind = HeadOfStateKind::PRESIDENT;
            p.head_selection = HeadSelectionKind::DIRECT_ELECTION;
            p.head_title_pl = "Prezydent (Silna Wladza Wykonawcza)";
            p.tab_label_pl = "PREZYDENT";
            p.gov_title_pl = "Gabinet Prezydencki";
            p.gov_table_title_pl = "POSIEDZENIE GABINETU PREZYDENTA";
            p.has_pm = false;
            p.pm_depends_on_parliament = false;
            p.has_elections = true;
            p.has_presidential_campaign = true;
            p.has_legislative_initiative = true;
            p.has_veto = true;
            p.can_dissolve_parliament = president_dissolve_right;
            p.can_declare_emergency = true;
            p.can_pardon = true;
            p.executive_power = std::max(70, def.president_power);
        } else if (rid == "CONSTITUTIONAL_MONARCHY" || rid == "PARLIAMENTARY_MONARCHY") {
            p.profile_id = "PARLIAMENTARY_MONARCHY";
            p.display_name_pl = "Monarchia Konstytucyjna";
            p.head_kind = HeadOfStateKind::MONARCH;
            p.head_selection = HeadSelectionKind::HEREDITARY;
            p.head_title_pl = "Monarcha Konstytucyjny";
            p.tab_label_pl = "MONARCHA";
            p.gov_title_pl = "Rada Koronna JKM";
            p.gov_table_title_pl = "POSIEDZENIE RADY KORONNEJ";
            p.has_pm = true;
            p.pm_depends_on_parliament = true;
            p.has_elections = true;
            p.has_presidential_campaign = false;
            p.has_legislative_initiative = false;
            p.has_veto = (veto_power > 0);
            p.can_dissolve_parliament = president_dissolve_right;
            p.can_declare_emergency = (emergency_approval > 0);
            p.can_pardon = true;
            p.executive_power = std::min(40, std::max(15, def.president_power));
        } else if (rid == "ABSOLUTE_MONARCHY") {
            p.profile_id = "EXECUTIVE_MONARCHY";
            p.display_name_pl = "Monarchia Absolutna";
            p.head_kind = HeadOfStateKind::MONARCH;
            p.head_selection = HeadSelectionKind::HEREDITARY;
            p.head_title_pl = "Monarcha Absolutny";
            p.tab_label_pl = "MONARCHA";
            p.gov_title_pl = "Tajna Rada Koronna";
            p.gov_table_title_pl = "POSIEDZENIE TAJNEJ RADY KORONNEJ";
            p.has_pm = true;
            p.pm_depends_on_parliament = false;
            p.has_elections = false;
            p.has_presidential_campaign = false;
            p.has_legislative_initiative = true;
            p.has_veto = true;
            p.can_dissolve_parliament = true;
            p.can_declare_emergency = true;
            p.can_pardon = true;
            p.executive_power = 95;
        } else if (rid == "MILITARY_JUNTA" || rid == "ONE_PARTY_STATE" || rid == "SOCIALIST_STATE" ||
                   rid == "COMMUNIST_STATE" || rid == "TECHNOCRATIC_STATE") {
            p.profile_id = "COLLEGIAL_REGIME";
            p.display_name_pl = def.name_pl;
            p.head_kind = HeadOfStateKind::COLLEGIAL;
            p.head_selection = (rid == "MILITARY_JUNTA") ? HeadSelectionKind::COUP_OR_FORCE : HeadSelectionKind::APPOINTED_COUNCIL;
            p.head_title_pl = def.head_of_state;
            p.tab_label_pl = (rid == "MILITARY_JUNTA") ? "RADA" : (rid == "COMMUNIST_STATE" ? "BIURO POL." : "PRZYWODCA");
            p.gov_title_pl = (rid == "MILITARY_JUNTA") ? "Rada Ocalenia Narodowego"
                           : (rid == "COMMUNIST_STATE" ? "Rada Naczelna / Biuro Polityczne"
                           : (rid == "SOCIALIST_STATE" ? "Rada Panstwa i Rzad Ludowy"
                           : (rid == "TECHNOCRATIC_STATE" ? "Dyrektoriat Ekspertow" : "Rada Naczelna Partii")));
            p.gov_table_title_pl = (rid == "MILITARY_JUNTA") ? "NARADA SZTABU RADY OCALENIA"
                                 : (rid == "COMMUNIST_STATE" ? "POSIEDZENIE BIURA POLITYCZNEGO KC"
                                 : "POSIEDZENIE RADY NACZELNEJ");
            p.has_pm = true;
            p.pm_depends_on_parliament = (rid == "TECHNOCRATIC_STATE");
            p.has_elections = (def.election_mode != ElectionMode::ELECTIONS_SUSPENDED);
            p.has_presidential_campaign = false;
            p.has_legislative_initiative = true;
            p.has_veto = (veto_power > 0);
            p.can_dissolve_parliament = (def.decree_mode == DecreeMode::DECREE_FULL);
            p.can_declare_emergency = true;
            p.can_pardon = true;
            p.executive_power = std::max(65, def.president_power);
        } else if (rid == "DICTATORSHIP" || rid == "FASCIST_STATE" || rid == "AUTHORITARIAN_REPUBLIC" ||
                   rid == "THEOCRATIC_STATE" || rid == "CORPORATIST_STATE") {
            p.profile_id = rid;
            p.display_name_pl = def.name_pl;
            p.head_kind = HeadOfStateKind::PRESIDENT;
            p.head_selection = (def.election_mode == ElectionMode::ELECTIONS_SUSPENDED)
                                   ? HeadSelectionKind::COUP_OR_FORCE
                                   : HeadSelectionKind::APPOINTED_COUNCIL;
            p.head_title_pl = def.head_of_state;
            p.tab_label_pl = (rid == "DICTATORSHIP" || rid == "FASCIST_STATE") ? "DYKTATOR"
                           : (rid == "CORPORATIST_STATE" ? "KANCLERZ"
                           : (rid == "THEOCRATIC_STATE" ? "ZWIERZCHNIK" : "PREZYDENT"));
            p.gov_title_pl = (rid == "FASCIST_STATE") ? "Dyrektoriat Narodowy i Rada Korp."
                           : (rid == "THEOCRATIC_STATE" ? "Najwyzsza Rada Duchowna"
                           : (rid == "CORPORATIST_STATE" ? "Izba Korporacyjna"
                           : (rid == "DICTATORSHIP" ? "Rada Wykonawcza Wodza" : "Gabinet Wykonawczy")));
            p.gov_table_title_pl = (rid == "FASCIST_STATE") ? "POSIEDZENIE DYREKTORIATU NARODOWEGO"
                                 : (rid == "THEOCRATIC_STATE" ? "POSIEDZENIE RADY DUCHOWNEJ"
                                 : "POSIEDZENIE RADY WYKONAWCZEJ");
            p.has_pm = (rid != "DICTATORSHIP" && rid != "FASCIST_STATE");
            p.pm_depends_on_parliament = false;
            p.has_elections = (def.election_mode != ElectionMode::ELECTIONS_SUSPENDED);
            p.has_presidential_campaign = (rid == "AUTHORITARIAN_REPUBLIC");
            p.has_legislative_initiative = true;
            p.has_veto = true;
            p.can_dissolve_parliament = true;
            p.can_declare_emergency = true;
            p.can_pardon = true;
            p.executive_power = std::max(75, def.president_power);
        } else {
            p.profile_id = "FALLBACK_DEFAULT";
            p.display_name_pl = "Ustroj Domyslny (Fallback)";
            p.confidence = "fallback";
            p.is_fallback = true;
        }

        if (president_selection_override == 0 && p.head_kind == HeadOfStateKind::PRESIDENT && p.has_elections) {
            p.head_selection = HeadSelectionKind::DIRECT_ELECTION;
            p.has_presidential_campaign = true;
        } else if (president_selection_override == 1 && p.head_kind == HeadOfStateKind::PRESIDENT) {
            p.head_selection = HeadSelectionKind::PARLIAMENT_VOTE;
            p.has_presidential_campaign = false;
        } else if (president_selection_override == 2 && p.head_kind == HeadOfStateKind::PRESIDENT) {
            p.head_selection = HeadSelectionKind::APPOINTED_COUNCIL;
            p.has_presidential_campaign = false;
        }
        return p;
    }

    // PREZ-2: wspolny walidator statusu kompetencji — macierz i przyciski
    // DZIALANIA czytaja to samo zrodlo powodow (zero drugiego wordingu).
    int power_status(const std::string& power_id, std::string* reason_out) const {
        const RegimeProfile prof = active_profile();
        const auto& def = current_def();
        const auto decree = def.decree_mode;
        const auto model = presidential_model();
        int st = 0;
        std::string why;
        if (power_id == "veto_suspensive") {
            if (veto_power == 1) { st = 2; why = "Wymaga 3/5 Sejmu (zawieszajace)"; }
            else { why = "Brak prawa weta zawieszajacego"; }
        } else if (power_id == "veto_absolute") {
            if (veto_power == 2) { st = 1; }
            else if (veto_power == 1) { why = "Ustroj daje tylko weto zawieszajace"; }
            else { why = "Brak prawa weta"; }
        } else if (power_id == "legislative_initiative") {
            if (prof.has_legislative_initiative) { st = 1; }
            else { why = "Ustroj nie daje inicjatywy ustawodawczej"; }
        } else if (power_id == "dissolve_parliament") {
            if (prof.can_dissolve_parliament) { st = 2; why = "Warunki ustrojowe (kolizja z Sejmem)"; }
            else { why = "Konstytucja nie daje tego prawa"; }
        } else if (power_id == "emergency_state") {
            if (prof.can_declare_emergency) {
                if (emergency_approval >= 2) { st = 1; }
                else { st = 2; why = emergency_approval == 0 ? "Wymaga uchwaly Sejmu" : "Dekret z kontrola Sejmu"; }
            } else { why = "Wymaga uchwaly Sejmu"; }
        } else if (power_id == "pardon") {
            if (prof.can_pardon) { st = 1; }
            else { why = "Brak tej kompetencji"; }
        } else if (power_id == "decrees") {
            if (decree == DecreeMode::DECREE_FULL) { st = 1; }
            else if (decree == DecreeMode::DECREE_EMERGENCY) { st = 2; why = "Tylko w stanie kryzysowym"; }
            else { why = "Ustroj nie przewiduje dekretow"; }
        } else if (power_id == "cabinet_appointments") {
            if (model == PresidentialModel::PRESIDENTIAL) { st = 1; }
            else if (model == PresidentialModel::SEMI_PRESIDENTIAL) { st = 2; why = "Wspolnie z premierem"; }
            else { why = "Formalnie przez Sejm"; }
        } else if (power_id == "pm_impeachment") {
            if (prof.has_pm && prof.pm_depends_on_parliament) { st = 2; why = "Wniosek o wotum nieufności — Sejm"; }
            else if (prof.has_pm) { st = 2; why = "Odwołanie na wniosek premiera/zwolennikow"; }
            else { why = "Brak parlamentarnego rzadu"; }
        } else if (power_id == "constitutional_tribunal") {
            if (court_review_pct >= 40) { st = 2; why = "Orzeczenie Trybunalu Konstytucyjnego"; }
            else { why = "Brak wplywu na sadownictwo"; }
        } else if (power_id == "rbn") {
            if (prof.can_declare_emergency || decree != DecreeMode::DECREE_NONE) { st = 2; why = "Zwolanie przy zagrozeniu (3 PC)"; }
            else { why = "Brak podstawy ustrojowej"; }
        } else if (power_id == "ceremonies") {
            st = 1; // nieformalny wplyw: mediacja/oredzia — efekt przez relacje
        }
        if (reason_out) *reason_out = why;
        return st;
    }

    // PREZ-2: pelna macierz per profil — wiersze w kolejnosci designu.
    std::vector<PresidentialPower> presidential_power_matrix() const {
        static const char* ids[] = {
            "veto_suspensive", "veto_absolute", "legislative_initiative",
            "dissolve_parliament", "emergency_state", "pardon", "decrees",
            "cabinet_appointments", "pm_impeachment", "constitutional_tribunal",
            "rbn", "ceremonies"
        };
        static const char* labels[] = {
            "Weto zawieszajace", "Weto bezwzgledne", "Inicjatywa ustawodawcza",
            "Rozwiazanie parlamentu", "Stan wyjatkowy", "Prawo laski", "Dekrety",
            "Nominacje gabinetu", "Impeachment premiera", "Wniosek do TK",
            "Rada Bezpieczenstwa Nar.", "Obrzedy i mediacja"
        };
        static const char* bases[] = {
            "Rewizja ustawy — 3/5 Sejmu", "Odrzucenie ustawy bez rewizji",
            "Konstytucja i limit zgloszen", "Konstytucja, warunki ustrojowe",
            "Uchwala/kontrola Sejmu", "Indywidualna decyzja glowy",
            "Pelne / ograniczone / brak", "Model ustrojowy powolywania",
            "Wotum nieufnosci dla premiera", "Kontrola normy prawnej",
            "Posiedzenie przy zagrozeniu", "Wplyw nieformalny (relacje)"
        };
        std::vector<PresidentialPower> rows;
        rows.reserve(12);
        for (int i = 0; i < 12; ++i) {
            PresidentialPower pw;
            pw.id = ids[i];
            pw.label_pl = labels[i];
            pw.basis_pl = bases[i];
            pw.formal = (pw.id != "ceremonies");
            pw.status = power_status(pw.id, &pw.status_reason);
            rows.push_back(std::move(pw));
        }
        return rows;
    }

    void reset_institutions_for_regime(const std::string& rid) {
        current_regime_id = registry.count(rid) ? rid : "PARLIAMENTARY_DEMOCRACY";
        const auto& def = current_def();
        regime_legitimacy = def.base_legitimacy;
        int base_ctrl = (def.election_mode == ElectionMode::ELECTIONS_FREE) ? 25
                      : (def.election_mode == ElectionMode::ELECTIONS_MANAGED ? 58 : 82);
        institutions[0] = {InstitutionId::PARLIAMENT, "PARLIAMENT", "Parlament (Sejm)", base_ctrl, 65, def.base_legitimacy};
        institutions[1] = {InstitutionId::JUDICIARY,  "JUDICIARY",  "Sadownictwo i TK", std::max(10, base_ctrl - 10), 62, def.base_legitimacy + 4};
        institutions[2] = {InstitutionId::MILITARY,   "MILITARY",   "Sily Zbrojne",     std::min(90, base_ctrl + 15), 72, 74};
        institutions[3] = {InstitutionId::SECURITY,   "SECURITY",   "Sluzby i Policja", std::min(92, base_ctrl + 20), 70, 62};
        institutions[4] = {InstitutionId::MEDIA,      "MEDIA",      "Media Publiczne",  base_ctrl, 64, 58};
        institutions[5] = {InstitutionId::PRESIDENT,  "PRESIDENT",  "Glowa Panstwa",    std::min(90, base_ctrl + 10), 68, def.base_legitimacy};
        institutions[6] = {InstitutionId::REGIONS,    "REGIONS",    "Regiony i Samorzad", std::max(15, base_ctrl - 5), 64, 70};
        region_loyalty = {65, 62, 58, 60, 64};
        institutional_lag_turns = 0;
        voter_memory = {0.0f, 0.0f, 0.0f};
        voter_memory_idx = 0;
        for (auto& inst : institutions) {
            inst.control = std::clamp(inst.control, 0, 100);
            inst.loyalty = std::clamp(inst.loyalty, 0, 100);
            inst.legitimacy = std::clamp(inst.legitimacy, 0, 100);
        }
    }

    void sync_executive_roles() {
        const auto& def = current_def();
        head_of_state_role = def.head_of_state;
        if (current_regime_id == "CONSTITUTIONAL_MONARCHY" || current_regime_id == "ABSOLUTE_MONARCHY") {
            successor_title_pl = "Nastepca Tronu (Ksiaze)";
        } else if (current_regime_id == "ONE_PARTY_STATE" || current_regime_id == "COMMUNIST_STATE" || current_regime_id == "SOCIALIST_STATE") {
            successor_title_pl = "Sekretarz KC / Biuro Polit.";
        } else if (current_regime_id == "FASCIST_STATE") {
            successor_title_pl = "Zastepca Wodza (Fuhrer)";
        } else if (current_regime_id == "MILITARY_JUNTA") {
            successor_title_pl = "Szef Sztabu Generalnego";
        } else if (current_regime_id == "DICTATORSHIP") {
            successor_title_pl = "Wyznaczony Nastepca";
        } else if (current_regime_id == "PRESIDENTIAL_DEMOCRACY") {
            successor_title_pl = "Wiceprezydent (Wybory)";
        } else {
            successor_title_pl = "Marszalek Sejmu (Wybory)";
        }
        if (def.election_mode == ElectionMode::ELECTIONS_SUSPENDED) {
            presidential_election_turns_left = 0;
        } else if (presidential_election_turns_left <= 0) {
            // Powrot do ustroju z wyborami (demokratyzacja itp.) musi ponownie
            // uzbroic licznik - inaczej wybory glowy panstwa juz nigdy nie nastapia.
            presidential_election_turns_left =
                std::clamp(term_length_turns > 0 ? term_length_turns : 16, 4, 24);
        }
        if (veto_power == 0)
            executive_veto_active = false;
        else
            executive_veto_active = true; // Domyslne prawo weta aktywne zawsze, dopoki nie zostanie odwolane (veto_power == 0)
        if (current_regime_id == "PARLIAMENTARY_DEMOCRACY")
            prime_minister_name = "Premier (Zaufanie Sejmu)";
        else if (current_regime_id == "CONSTITUTIONAL_MONARCHY")
            prime_minister_name = "Premier Jej/Jego Krolewskiej Mosci";
        else if (current_regime_id == "ABSOLUTE_MONARCHY")
            prime_minister_name = "Kanclerz Koronny (Zalezny od Monarchy)";
        else if (current_regime_id == "PRESIDENTIAL_DEMOCRACY")
            prime_minister_name = "Prezydent / Szef Gabinetu";
        else if (current_regime_id == "COMMUNIST_STATE" || current_regime_id == "SOCIALIST_STATE")
            prime_minister_name = "Przewodniczacy Rady Ministrow";
        else if (current_regime_id == "FASCIST_STATE")
            prime_minister_name = "Wodz i Kanclerz Rzeszy/Panstwa";
        else if (current_regime_id == "MILITARY_JUNTA")
            prime_minister_name = "Szef Sztabu / Przewodniczacy Junty";
        else
            prime_minister_name = "Premier Wykonawczy";
    }

    static bool is_monarchy_id(const std::string& rid) {
        return rid == "CONSTITUTIONAL_MONARCHY" || rid == "PARLIAMENTARY_MONARCHY" ||
               rid == "ABSOLUTE_MONARCHY" || rid == "EXECUTIVE_MONARCHY";
    }

    // Pola pochodne ustroju (izba wyzsza Korony, neutralnosc Korony) sa wazne
    // tylko przy monarchii — przy zmianie ustroju wracaja do domyslnych.
    void normalize_regime_derived_fields() {
        const bool monarchy = is_monarchy_id(current_regime_id);
        if (!monarchy) {
            if (upper_chamber_mode == 2) upper_chamber_mode = 1; // Rada Koronna -> Senat
            if (crown_neutrality != 78) crown_neutrality = 78;
        }
    }

    void init_for_country(const std::string& /*country*/, const std::string& preset_regime = "", bool has_upper = true) {
        std::string rid = "PARLIAMENTARY_DEMOCRACY";
        if (preset_regime == "PRESIDENTIAL_REPUBLIC" || preset_regime == "PRESIDENTIAL_DEMOCRACY")
            rid = "PRESIDENTIAL_DEMOCRACY";
        else if (preset_regime == "SEMI_PRESIDENTIAL_REPUBLIC" || preset_regime == "HYBRID_REGIME")
            rid = "HYBRID_REGIME";
        else if (preset_regime == "PARLIAMENTARY_MONARCHY" || preset_regime == "CONSTITUTIONAL_MONARCHY")
            rid = "CONSTITUTIONAL_MONARCHY";
        else if (!preset_regime.empty() && registry.count(preset_regime))
            rid = preset_regime;

        emergency_state = EmergencyState::NONE;
        emergency_turns_active = 0;
        crisis_stage = CrisisStage::CALM;
        crisis_cooldown_turns = 0;
        pending_crisis_modal = false;
        pending_interinstitutional_crisis_modal = false;
        interinstitutional_crisis_cooldown = 0;
        pending_gameover_confirm = false;
        purge_shock = 0;
        pm_approval = 68;
        head_of_state_party_id.clear();
        presidential_election_turns_left = 12;
        presidential_election_cooldown_turns_left = 0;
        rule_social = 0;
        rule_economic = 1;
        rule_security = 1;
        rule_constitution = 3;
        electoral_threshold_pct = 5;
        veto_power = 1;
        judiciary_mode = 0;
        debt_limit_mode = 1;
        media_freedom_mode = 0;
        term_length_turns = 16;
        party_ban_clause = 0;
        upper_chamber_mode = 1;
        senate_veto_mode = 1;
        (void)has_upper;
        local_autonomy_mode = 0;
        emergency_approval = 0;
        referendum_required = 0;
        institutional_resistance = 10;
        international_sanctions = 0;
        exec_conflict = ExecutiveConflictState{};
        active_doctrine_id = (rid == "PRESIDENTIAL_DEMOCRACY") ? "DOC_PRES_BALANS"
                           : (rid == "CONSTITUTIONAL_MONARCHY" ? "DOC_CMON_WEST"
                           : (rid == "HYBRID_REGIME" ? "DOC_HYB_TECH" : "DOC_PDEM_CENTRUM"));
        const_draft = ConstitutionDraft{};
        const_draft.target_regime_id = rid;
        const_draft.upper_chamber_mode = upper_chamber_mode;
        const_draft.senate_veto_mode = senate_veto_mode;
        reset_institutions_for_regime(rid);
        sync_executive_roles();
    }

    void build_doctrines() {
        doctrines = {
            // 1. PARLIAMENTARY_DEMOCRACY
            {"DOC_PDEM_CENTRUM", "PARLIAMENTARY_DEMOCRACY", "Konsensus Konstytucyjny", "+4 legitymizacji, stabilny dialog z Sejmem.", 0, 0.02f, +4, -4, -5},
            {"DOC_PDEM_KANCL",   "PARLIAMENTARY_DEMOCRACY", "Model Kanclerski", "+1 PC/ture, +4% dyscypliny klubowej.", 1, 0.04f, +1, 0, +2},
            // 2. PRESIDENTIAL_DEMOCRACY
            {"DOC_PRES_BALANS",  "PRESIDENTIAL_DEMOCRACY",  "Rownowaga Wladz", "+4 legitymizacji, -6 konfliktu z Sejmem.", 0, 0.02f, +4, -3, -4},
            {"DOC_PRES_EXEC",    "PRESIDENTIAL_DEMOCRACY",  "Silna Egzekutywa", "+2 PC/ture, +6% dyscypliny, +4 oporu instytucji.", 2, 0.06f, -2, +2, +4},
            // 3. CONSTITUTIONAL_MONARCHY
            {"DOC_CMON_WEST",    "CONSTITUTIONAL_MONARCHY", "Model Westminsterski", "+5 legitymizacji, -5 oporu instytucji.", 0, 0.03f, +5, -4, -5},
            {"DOC_CMON_ARBITER", "CONSTITUTIONAL_MONARCHY", "Korona jako Arbiter", "+1 PC/ture, +4% dyscypliny, stabilny gabinet.", 1, 0.04f, +2, 0, 0},
            // 4. HYBRID_REGIME
            {"DOC_HYB_MANAGED",  "HYBRID_REGIME",           "Demokracja Sterowana", "+1 PC/ture, +6% dyscypliny, +4 sankcji.", 1, 0.06f, -2, +4, +4},
            {"DOC_HYB_TECH",     "HYBRID_REGIME",           "Technokracja Panstwowa", "+3 legitymizacji, -4 oporu instytucji.", 0, 0.03f, +3, -2, -4},
            // 5. AUTHORITARIAN_REPUBLIC
            {"DOC_AUT_SECURITY", "AUTHORITARIAN_REPUBLIC",  "Doktryna Bezpieczenstwa", "+2 PC/ture, +8% dyscypliny, +6 sankcji.", 2, 0.08f, -4, +6, +6},
            {"DOC_AUT_MOD",      "AUTHORITARIAN_REPUBLIC",  "Autorytaryzm Modernizacyjny", "+2 legitymizacji, -4 sankcji.", 1, 0.04f, +2, -4, 0},
            // 6. ONE_PARTY_STATE
            {"DOC_ONEP_VANG",    "ONE_PARTY_STATE",         "Awangarda Panstwowa", "+2 PC/ture, +10% dyscypliny.", 2, 0.10f, -3, +5, +5},
            {"DOC_ONEP_FRONT",   "ONE_PARTY_STATE",         "Front Jednosci Narodu", "+4 legitymizacji, -4 oporu instytucji.", 1, 0.05f, +4, -2, -4},
            // 7. SOCIALIST_STATE
            {"DOC_SOC_DEM",      "SOCIALIST_STATE",         "Socjalizm Demokratyczny", "+4 legitymizacji, -4 sankcji.", 1, 0.03f, +4, -4, -3},
            {"DOC_SOC_PLAN",     "SOCIALIST_STATE",         "Gospodarka Planowa", "+2 PC/ture, +6% dyscypliny.", 2, 0.06f, 0, +3, +3},
            // 8. COMMUNIST_STATE
            {"DOC_COM_ORTH",     "COMMUNIST_STATE",         "Ortodoxja Biura Polit.", "+3 PC/ture, +12% dyscypliny, +8 sankcji.", 3, 0.12f, -5, +8, +8},
            {"DOC_COM_REFORM",   "COMMUNIST_STATE",         "Socjalizm Rynkowy", "+1 PC/ture, +3 legitymizacji, -6 sankcji.", 1, 0.05f, +3, -6, -3},
            // 9. FASCIST_STATE
            {"DOC_FAS_CORP",     "FASCIST_STATE",           "Korporacjonizm Panstwowy", "+2 PC/ture, +8% dyscypliny, +6 sankcji.", 2, 0.08f, -3, +6, +4},
            {"DOC_FAS_TOTAL",    "FASCIST_STATE",           "Mobilizacja Totalna", "+3 PC/ture, +14% dyscypliny, +12 sankcji.", 3, 0.14f, -8, +12, +10},
            // 10. MILITARY_JUNTA
            {"DOC_JUN_ORDER",    "MILITARY_JUNTA",          "Stan Ocalenia Narodowego", "+2 PC/ture, +10% dyscypliny.", 2, 0.10f, -4, +6, +5},
            {"DOC_JUN_TRANS",    "MILITARY_JUNTA",          "Rada Przejsciowa", "+4 legitymizacji, -6 sankcji, -4 oporu.", 1, 0.04f, +4, -6, -4},
            // 11. ABSOLUTE_MONARCHY
            {"DOC_AMON_DIVINE",  "ABSOLUTE_MONARCHY",       "Suwerenność Korony", "+2 PC/ture, +8% dyscypliny.", 2, 0.08f, +2, +4, +4},
            {"DOC_AMON_ENLIGHT", "ABSOLUTE_MONARCHY",       "Absolutyzm Oswiecony", "+5 legitymizacji, -5 sankcji.", 1, 0.04f, +5, -5, -4},
            // 12. DICTATORSHIP
            {"DOC_DICT_PRAG",    "DICTATORSHIP",            "Pragmatyzm Technokratyczny", "+1 PC/ture, +4 legitymizacji, -5 sankcji.", 1, 0.05f, +4, -5, -3},
            {"DOC_DICT_IRON",    "DICTATORSHIP",            "Zelazna Reka", "+3 PC/ture, +12% dyscypliny, +10 sankcji.", 3, 0.12f, -6, +10, +8},
        };
    }

    std::vector<const DoctrinalDirection*> doctrines_for_current_regime() const {
        std::vector<const DoctrinalDirection*> out;
        for (const auto& d : doctrines) {
            if (d.regime_id == current_regime_id) out.push_back(&d);
        }
        return out;
    }

    bool activate_doctrine(const std::string& doc_id) {
        for (const auto& d : doctrines) {
            if (d.id == doc_id && d.regime_id == current_regime_id) {
                active_doctrine_id = d.id;
                regime_legitimacy = std::clamp(regime_legitimacy + d.leg_delta, 0, 100);
                institutional_resistance = std::clamp(institutional_resistance + d.res_delta, 0, 100);
                international_sanctions = std::clamp(international_sanctions + d.sanc_delta, 0, 100);
                return true;
            }
        }
        return false;
    }

    const DoctrinalDirection* current_doctrine() const {
        for (const auto& d : doctrines) {
            if (d.id == active_doctrine_id && d.regime_id == current_regime_id) return &d;
        }
        for (const auto& d : doctrines) {
            if (d.regime_id == current_regime_id) return &d;
        }
        return nullptr;
    }

    void build_default_actions() {
        available_actions = {
            // 0: REGIME (ustroje i sciezki przejscia) — obnizone koszty PC (~50%)
            {"TO_PRESID",  "Ustroj: Demokracja Prezydencka",  "Silny Prezydent z prawem weta i rzad gabinetowy.", "Wymaga: Weto Prezydenckie lub Kontrola Sejmu >= 35%.", ActionCategory::REGIME, InstitutionId::PARLIAMENT, +10, 0, -4, 8, 0.55f, "PRESIDENTIAL_DEMOCRACY", "PresidentialVetoPowers", 0.75f},
            {"TO_CMON",    "Ustroj: Monarchia Konstytucyjna", "Krol jako Glowa Panstwa + Premier i wolne wybory.", "Wymaga: Przywrocenie Korony lub Kontrola Sejmu >= 45%.", ActionCategory::REGIME, InstitutionId::PARLIAMENT, +8, +4, +4, 9, 0.55f, "CONSTITUTIONAL_MONARCHY", "RoyalCrownRestoration", 0.80f},
            {"TO_MONARCH", "Ustroj: Monarchia Absolutna",     "Pelna wladza Krola i zawieszenie wyborow.",        "Wymaga: Korona + Rada Koronna oraz Sady >= 55%.", ActionCategory::REGIME, InstitutionId::PARLIAMENT, +30, +5, -18, 14, 0.66f, "ABSOLUTE_MONARCHY", "RoyalAbsolutePrerogative", 1.0f},
            {"TO_HYBRID",  "Ustroj: System Hybrydowy",        "Szerokie dekrety, kontrolowane wybory (-14 leg.).", "Wymaga: Weto Prez. / Dekrety lub Sady/Media >= 45%.", ActionCategory::REGIME, InstitutionId::PARLIAMENT, +18, -5, -14, 10, 0.60f, "HYBRID_REGIME", "EmergencyDecreePowers", 0.75f},
            {"TO_AUTOCR",  "Ustroj: Republika Autorytarna",   "Pelne dekrety, ograniczenie opozycji.",            "Wymaga: Pelnomocnictwa (EnablingAct) lub Sluzby >= 55%.", ActionCategory::REGIME, InstitutionId::PARLIAMENT, +24, -8, -18, 12, 0.60f, "AUTHORITARIAN_REPUBLIC", "EnablingActEmergency", 0.85f},
            {"TO_ONEP",    "Ustroj: System Jednopartyjny",    "Monopol partii panstwowej w Sejmie i mediach.",    "Wymaga: Partia Awangardowa lub Ban Opozycji.", ActionCategory::REGIME, InstitutionId::PARLIAMENT, +28, -8, -18, 13, 0.60f, "ONE_PARTY_STATE", "OnePartyVanguardRule", 0.85f},
            {"TO_SOC",     "Ustroj: Panstwo Socjalistyczne",  "Socjalistyczna gospodarka i dominacja partii pracy.","Wymaga: Planowanie / 5-Latka / Siec Socjalna.", ActionCategory::REGIME, InstitutionId::PARLIAMENT, +18, +2, -10, 11, 0.60f, "SOCIALIST_STATE", "CentralEconomicPlanning", 0.80f},
            {"TO_COMMUN",  "Ustroj: Komunizm (M-L)",          "Biuro Polityczne, Gosplan i pelna nacjonalizacja.", "Wymaga: Planowanie/Nacjonalizacja + Sejm/Sluzby >= 60%.", ActionCategory::REGIME, InstitutionId::PARLIAMENT, +32, -10, -20, 14, 0.66f, "COMMUNIST_STATE", "PolitburoStateControl", 1.0f},
            {"TO_FASCIST", "Ustroj: Faszyzm / Totalitaryzm",  "Wodzostwo, bojowki i korporacjonizm panstwowy.",   "Wymaga: Sluzby/Media >= 60% lub Wodzostwo/Bojowki.", ActionCategory::REGIME, InstitutionId::PARLIAMENT, +34, -10, -22, 14, 0.66f, "FASCIST_STATE", "TotalLeaderSupremacy", 1.0f},
            {"TO_JUNTA",   "Ustroj: Junta Wojskowa",          "Rada Ocalenia Narodowego zawiesza wybory.",        "Wymaga: Sady Wojskowe lub Lojalnosc Armii >= 50%.", ActionCategory::REGIME, InstitutionId::MILITARY,   +30, +10, -24, 13, 0.66f, "MILITARY_JUNTA", "MilitaryJuntaCouncil", 1.0f},
            {"TO_DEMOC",   "Ustroj: Demokratyzacja Panstwa",  "Wolne wybory, legalizacja partii i sady niezalezne.","Wymaga: Brak (legalizuje wszystkie partie!).", ActionCategory::REGIME, InstitutionId::PARLIAMENT, -25, +10, +22, 8, 0.50f, "PARLIAMENTARY_DEMOCRACY", "DemocraticRestorationAct", 0.90f},
            {"TOTAL_POWER","Ustawa o Wladzy Calkowitej",      "Ogranicza rzady ludzi — pelna wladza egzekutywy.",   "Wymaga: Kontrola Sejmu/Sluzb >= 45% (+sankcje!).", ActionCategory::REGIME, InstitutionId::PARLIAMENT, +35, -6, -24, 8, 0.55f, "DICTATORSHIP", "EnablingActEmergency", 1.0f},

            // 1: INSTITUTIONS (rzad, premier, sady, sluzby, armia, prezydent, regiony)
            {"PM_CAB",     "Rzad Premierowski i Gabinet",     "Wzmacnia role Premiera i stabilnosc Rady Ministrow.", "Wymaga: Demokracja Parlamentarna lub Monarchia Konst.", ActionCategory::INSTITUTIONS, InstitutionId::PARLIAMENT, -6, +8, +8, 5, 0.50f, "", "PrimeMinisterialCabinet", 0.85f},
            {"REVOKE_VETO","Usun Prawo Weta Prezydenta",      "Znosi domyslne prawo weta Glowy Panstwa (4/5 Sejmu).", "Wymaga: Kontrola Sejmu >= 55% lub reforma w Sejmie.", ActionCategory::INSTITUTIONS, InstitutionId::PARLIAMENT, -14, +4, +6, 9, 0.80f, "", "PresidentialVetoPowers", -1.0f},
            {"PRES_COHAB", "Pakt Kohabitacyjny z Prezydentem","Redukuje tarcia GP-PM i wzmacnia stabilnosc.",     "Wymaga: Brak (-15 konfliktu GP-PM, +5 legitymizacji).", ActionCategory::INSTITUTIONS, InstitutionId::PRESIDENT, -8, +10, +6, 5, 0.50f, "", "ParliamentaryImmunityAndAudit", 0.80f},
            {"REG_DEVOL",  "Decentralizacja i Samorzady",     "Wzmacnia Regiony i zaufanie lokalne (+12 lojaln.).", "Wymaga: Brak (+Demokracja, -opor instytucji).", ActionCategory::INSTITUTIONS, InstitutionId::REGIONS, -12, +10, +8, 5, 0.50f, "", "DecentralizedSelfGovernment", 0.85f},
            {"JUD_REV",    "Kontrola Konstytucyjnosci Ustaw", "Sady aktywnie blokuja niekonstytucyjne ustawy.",    "Wymaga: Niezaleznosc Sadow >= 50%.", ActionCategory::INSTITUTIONS, InstitutionId::JUDICIARY, -16, +4, +14, 6, 0.50f, "", "JudicialReviewAndCourts", 0.90f},
            {"JUD_CAP",    "Przejecie Trybunalu Konst.",      "Usuwa blokady sadowe (ConstitutionalTribunalCapture).", "Wymaga: Kontrola Sejmu >= 45%.", ActionCategory::INSTITUTIONS, InstitutionId::JUDICIARY, +26, -10, -14, 8, 0.60f, "", "ConstitutionalTribunalCapture", 0.90f},
            {"JUD_INDEP",  "Odbudowa Niezaleznosci Sadow",    "Przywraca niezaleznosc sadom i podnosi legitymizacje.", "Wymaga: Brak (wzmacnia kontrole praworzadnosci).", ActionCategory::INSTITUTIONS, InstitutionId::JUDICIARY, -20, +6, +14, 5, 0.50f, "", "JudicialIndependenceProtections", 0.85f},
            {"SEC_POL",    "Tajna Policja Polityczna",        "Aktywuje SecretPoliceApparatus (+kontrola, -Dem.).",   "Wymaga: Kontrola Sluzb >= 40% lub Stan Wyjatkowy.", ActionCategory::INSTITUTIONS, InstitutionId::SECURITY,  +24, +12, -16, 9, 0.60f, "", "SecretPoliceApparatus", 0.85f},
            {"MIL_TRIB",   "Sady Wojskowe (Krok do Junty)",   "Podporzadkowuje sprawy cywilne sadom wojskowym.",    "Wymaga: Lojalnosc Armii >= 50% (odblokowuje Junte).", ActionCategory::INSTITUTIONS, InstitutionId::MILITARY,  +20, +8, -16, 9, 0.60f, "", "MilitaryTribunals", 0.85f},
            {"MIL_PURGE",  "Czystka w Dowodztwie Armii",      "Wymienia generalow (+kontrola, szok lojalnosci!).",    "Wymaga: Brak (uwaga na tymczasowy spadek lojalnosci).", ActionCategory::INSTITUTIONS, InstitutionId::MILITARY,  +18, -18, -8, 8, 0.50f, "", "", -1.0f},

            // 2: OPPOSITION & ELECTIONS (opozycja, monarchia, media, pelnomocnictwa)
            {"ROY_CROWN",  "Przywrocenie Korony (Krok 1)",    "Statut Krolewski — tworzy instytucje Monarchy.",      "Wymaga: Brak (otwiera Monarchie Konstytucyjna).", ActionCategory::OPPOSITION, InstitutionId::PARLIAMENT, +10, +4, +2, 8, 0.55f, "", "RoyalCrownRestoration", 0.85f},
            {"ROY_LORDS",  "Rada Koronna i Izba Wyzsza (K2)", "Tworzy Rade Koronna blokujaca nizsza izbe.",         "Wymaga: Przywrocenie Korony (otwiera Absolutyzm).", ActionCategory::OPPOSITION, InstitutionId::PARLIAMENT, +16, +4, -6, 9, 0.60f, "", "RoyalCouncilAndLords", 0.85f},
            {"ENAB_ACT",   "Ustawa o Pelnomocnictwach",       "Przekazuje wladze ustawodawcza rzadowi (EnablingAct).", "Wymaga: Kontrola Sluzb/Sejmu >= 50%.", ActionCategory::OPPOSITION, InstitutionId::PARLIAMENT, +26, -6, -18, 10, 0.60f, "", "EnablingActEmergency", 0.90f},
            {"OPP_BAN_POL","Ustawa: Delegalizacja Opozycji",  "Aktywuje OppositionPartyBan i umozliwia bany partii.", "Wymaga: Ustroj autorytarny lub Pelnomocnictwa.", ActionCategory::OPPOSITION, InstitutionId::PARLIAMENT, +26, -8, -22, 10, 0.60f, "", "OppositionPartyBan", 0.85f},
            {"MEDIA_PROP", "Ministerstwo Propagandy",         "Aktywuje StatePropagandaMinistry (+Patriot, -Dem.).",  "Wymaga: Kontrola Mediow >= 35%.", ActionCategory::OPPOSITION, InstitutionId::MEDIA,      +24, +10, -12, 7, 0.50f, "", "StatePropagandaMinistry", 0.85f},
            {"MEDIA_FREE", "Uwolnienie Mediow i Prasy",       "Aktywuje FreePressGuarantee i znosi cenzure.",         "Wymaga: Kontrola Mediow <= 60%.", ActionCategory::OPPOSITION, InstitutionId::MEDIA,      -22,  0, +14, 5, 0.50f, "", "FreePressGuarantee", 0.90f},
            {"REF_CONST",  "Referendum Konstytucyjne",        "Plebiscyt legitymizujacy zmiane ustroju panstwa.",    "Wymaga: Wiekszosc parlamentarna (+10 legitymizacji).", ActionCategory::OPPOSITION, InstitutionId::PARLIAMENT, -4, +6, +12, 6, 0.50f, "", "ConstitutionalReferendum", 0.85f},
            {"COAL_CHART", "Karta Stabilnosci Koalicji",      "Instytucjonalizuje pakt koalicyjny i wspolprace.",    "Wymaga: Brak (+zaufanie partnerow, -tarcie).", ActionCategory::OPPOSITION, InstitutionId::PARLIAMENT, -6, +8, +6, 4, 0.50f, "", "CoalitionAgreementFramework", 0.85f},
            {"SANC_REL",   "Pakt Praworzadnosci i Sankcji",   "Znosi czesc sankcji miedzynarodowych (-18 sankcji).",   "Wymaga: Niezaleznosc Sadow >= 40% (+Handel).", ActionCategory::OPPOSITION, InstitutionId::JUDICIARY, -12, +6, +12, 6, 0.50f, "", "InternationalArbitrationTribunal", 0.85f},

            // 3: IDEOLOGY & ECONOMY (komunizm, faszyzm, liberalizm, socjaldemokracja)
            {"COM_PLAN",   "Centralne Planowanie (Gosplan)",  "Krok 1 do Komunizmu: centralne sterowanie gospodarka.","Wymaga: Brak (otwiera droge socjalistyczno-komunist.).", ActionCategory::IDEOLOGY, InstitutionId::PARLIAMENT, +14, +6, -6, 8, 0.50f, "", "CentralEconomicPlanning", 0.85f},
            {"COM_5YR",    "Plan Piecioletni (Inwestycje)",   "Krok 2 do Komunizmu: kwoty produkcji przemyslowej.", "Wymaga: Centralne Planowanie lub lewicowa wiekszosc.", ActionCategory::IDEOLOGY, InstitutionId::PARLIAMENT, +12, +6, -4, 8, 0.50f, "", "FiveYearEconomicPlan", 0.85f},
            {"COM_NAT",    "Calkowita Nacjonalizacja",        "Przejecie calego przemyslu i bankow przez panstwo.",  "Wymaga: Centralne Planowanie lub Sejm >= 50%.", ActionCategory::IDEOLOGY, InstitutionId::PARLIAMENT, +16, +4, -8, 9, 0.50f, "", "TotalIndustryNationalization", 0.90f},
            {"COM_POLIT",  "Kontrola Biura Politycznego",     "Krok 3 do Komunizmu: komisarze partii w ministerstwach.", "Wymaga: Partia Awangardowa lub Sejm >= 60%.", ActionCategory::IDEOLOGY, InstitutionId::PARLIAMENT, +24, +8, -14, 10, 0.60f, "", "PolitburoStateControl", 0.90f},
            {"FAS_GUARD",  "Panstwowe Bojowki / Gwardia",     "Krok 1 do Faszyzmu: zmilitaryzowana gwardia partii.", "Wymaga: Kontrola Sluzb >= 45%.", ActionCategory::IDEOLOGY, InstitutionId::SECURITY,   +20, +12, -16, 9, 0.60f, "", "ParamilitaryStateGuard", 0.85f},
            {"FAS_CORP",   "Korporacjonizm i Karta Pracy",    "Krok 2 do Faszyzmu: panstwowe syndykaty zamiast zwiazkow.", "Wymaga: Kontrola Sluzb/Sejmu >= 45%.", ActionCategory::IDEOLOGY, InstitutionId::PARLIAMENT, +14, +6, -8, 8, 0.50f, "", "CorporatistLaborCharter", 0.85f},
            {"FAS_PURITY", "Prawa Czystosci Narodowej",       "Radykalne ustawy nacjonalistyczne (+Napiecia).",      "Wymaga: Sluzby >= 55% lub Gwardia Panstwowa.", ActionCategory::IDEOLOGY, InstitutionId::SECURITY,   +18, +8, -16, 9, 0.60f, "", "UltranationalistPurityLaws", 0.85f},
            {"LIB_DEREG",  "Deregulacja Wolnorynkowa",        "Nurt Liberalny: prywatyzacja i redukcja barier.",     "Wymaga: Brak (wzmacnia wzrost PKB i kapitalizm).", ActionCategory::IDEOLOGY, InstitutionId::PARLIAMENT, -8, 0, +6, 6, 0.50f, "", "FreeMarketDeregulation", 0.85f},
            {"SOC_NET",    "Siec Zabezpieczenia Spolecznego", "Nurt Socjaldemokratyczny: szerokie wsparcie spoleczne.", "Wymaga: Brak (zmniejsza ubostwo i nierownosci).", ActionCategory::IDEOLOGY, InstitutionId::PARLIAMENT, -4, +4, +8, 6, 0.50f, "", "SocialWelfareSafetyNet", 0.85f},
            {"SOC_CUT",    "Zniesienie Sieci Socjalnej",      "Ustawia transfery z tej polityki na zero.",             "Wymaga: Aktywna Siec Zabezpieczenia Spolecznego.", ActionCategory::IDEOLOGY, InstitutionId::PARLIAMENT, +4, -4, -6, 6, 0.50f, "", "SocialWelfareSafetyNet", 0.0f},

            // Dodatkowe akcje w 6 kategoriach
            {"TO_DICT",    "Ustroj: Dyktatura Cywilna",       "Pelna wladza dekretowa i zawieszenie wyborow.",     "Wymaga: Pelnomocnictwa lub Sluzby >= 65% / Armia >= 50%.", ActionCategory::REGIME, InstitutionId::SECURITY, +32, -8, -22, 13, 0.66f, "DICTATORSHIP", "EnablingActEmergency", 1.0f},
            {"PARL_SUP",   "Zasada Nadrzednosci Sejmu",       "Rzad odpowiada wylacznie przed Sejmem.",            "Wymaga: Niezaleznosc Sadow >= 45%.", ActionCategory::INSTITUTIONS, InstitutionId::PARLIAMENT, -10, +6, +10, 6, 0.50f, "", "ParliamentarySupremacyAct", 0.85f},
            {"PARL_AUDIT", "Immunitet i Kontrola Sejmu",      "Wzmacnia niezaleznosc poslow i audyt budzetowy.",   "Wymaga: Brak (-korupcja, +legitymizacja).", ActionCategory::INSTITUTIONS, InstitutionId::PARLIAMENT, -12, +6, +10, 6, 0.50f, "", "ParliamentaryImmunityAndAudit", 0.85f},
            {"DEC_POW",    "Ustawa o Rzadach Dekretowych",    "Pozwala na wydawanie dekretow w RAM gry.",          "Wymaga: Sejm lub Sluzby >= 45%.", ActionCategory::INSTITUTIONS, InstitutionId::PARLIAMENT, +20, -6, -14, 9, 0.60f, "", "EmergencyDecreePowers", 0.85f},
            {"MIL_JUNTA_C","Rada Ocalenia Narodowego",        "Tworzy naczelny organ wojskowy w panstwie.",        "Wymaga: Lojalnosc Armii >= 50% (odblokowuje Junte).", ActionCategory::INSTITUTIONS, InstitutionId::MILITARY, +24, +10, -18, 10, 0.60f, "", "MilitaryJuntaCouncil", 0.85f},
            {"MIL_BUDG",   "Zwiekszenie Budzetu Armii",       "Podnosi wydatki obronne i lojalnosc generalow.",    "Wymaga: Brak (+lojalnosc Armii, -ryzyko zamachu).", ActionCategory::INSTITUTIONS, InstitutionId::MILITARY, +4, +14, +2, 6, 0.50f, "", "MilitaryReadinessReserve", 0.85f},
            {"ROY_ABS",    "Prerogatywa Absolutna Krola",     "Przekazuje pelnie wladzy ustawodawczej Monarsze.",  "Wymaga: Korona + Rada Koronna + Sady >= 55%.", ActionCategory::OPPOSITION, InstitutionId::PARLIAMENT, +26, +6, -16, 11, 0.66f, "", "RoyalAbsolutePrerogative", 0.90f},
            {"CULT_PERS",  "Kult Jednostki / Wodza",          "Wprowadza CultOfPersonality w mediach i szkolach.", "Wymaga: Kontrola Mediow >= 45%.", ActionCategory::OPPOSITION, InstitutionId::MEDIA, +16, +8, -10, 7, 0.50f, "", "CultOfPersonality", 0.80f},
            {"PARTY_FUND", "Gwarancje Wielopartyjnosci",      "Publiczne subwencje dla wszystkich partii Sejmu.",   "Wymaga: Brak (+Demokracja, +Legitymizacja).", ActionCategory::OPPOSITION, InstitutionId::PARLIAMENT, -14, +6, +12, 5, 0.50f, "", "PluralisticPartyFunding", 0.85f},
            {"MEDIA_CNC",  "Krajowa Rada Mediow",             "Rada regulujaca koncesje i tresci nadawcow.",       "Wymaga: Brak (+kontrola Mediow).", ActionCategory::OPPOSITION, InstitutionId::MEDIA, +16, +6, -8, 6, 0.50f, "", "NationalMediaCouncil", 0.80f},
            {"ORD_DHONDT", "Ordynacja: D'Hondt (Prog 5%)",    "Przeliczanie mandatow D'Hondtem z progiem 5%.",     "Wymaga: Brak (lekka premia dla duzych partii).", ActionCategory::OPPOSITION, InstitutionId::PARLIAMENT, +4, 0, +4, 5, 0.50f, "", "", -1.0f},
            {"ORD_SAINTE", "Ordynacja: Sainte-Lague",         "Bardziej proporcjonalny podzial mandatow w Sejmie.", "Wymaga: Brak (wieksza reprezentacja mniejszych partii).", ActionCategory::OPPOSITION, InstitutionId::PARLIAMENT, -6, 0, +6, 5, 0.50f, "", "", -1.0f},
            {"ORD_FPTP",   "Ordynacja: JOW (FPTP)",           "Jednomandatowe okregi faworyzujace lidera.",        "Wymaga: Brak (silna premia mandatowa dla 1. partii).", ActionCategory::OPPOSITION, InstitutionId::PARLIAMENT, +10, 0, -4, 6, 0.55f, "", "", -1.0f},

            // 3: ECONOMY (Gospodarka Strategiczna i Finanse)
            {"ECO_BANK",   "Krajowy Bank Rozwoju",            "Tanie kredyty na przemysl, energie i technologie.", "Wymaga: Brak (+PKB, -bezrobocie).", ActionCategory::ECONOMY, InstitutionId::PARLIAMENT, +4, +2, +4, 6, 0.50f, "", "NationalDevelopmentBank", 0.85f},
            {"ECO_CAP",    "Kontrola Przeplywu Kapitalu",     "Ogranicza wyprowadzanie kapitalu za granice.",      "Wymaga: Brak (+stabilnosc, -Kapitalisci).", ActionCategory::ECONOMY, InstitutionId::PARLIAMENT, +8, +4, -4, 7, 0.50f, "", "CapitalControlsAct", 0.80f},
            {"ECO_WIND",   "Podatek od Nadmiarowych Zyskow",  "Dodatkowe opodatkowanie monopoli i bankow.",       "Wymaga: Brak (+przychody, -Kapitalisci).", ActionCategory::ECONOMY, InstitutionId::PARLIAMENT, +2, +2, +4, 6, 0.50f, "", "WindfallProfitTax", 0.80f},
            {"ECO_SEZ",    "Specjalne Strefy Ekonomiczne",    "Ulgi podatkowe przyciagajace inwestycje i fabryki.","Wymaga: Brak (+PKB, -bezrobocie).", ActionCategory::ECONOMY, InstitutionId::PARLIAMENT, -4, +2, +4, 6, 0.50f, "", "SpecialEconomicZones", 0.85f},
            {"ECO_ANTIM",  "Komisja Antymonopolowa",          "Rozbija kartele cenowe i ogranicza oligarchow.",    "Wymaga: Brak (-korupcja, +PKB).", ActionCategory::ECONOMY, InstitutionId::JUDICIARY, -6, +4, +8, 6, 0.50f, "", "AntiMonopolyCommission", 0.85f},
            {"ECO_SWF",    "Panstwowy Fundusz Majatkowy",     "Dlugoterminowa rezerwa strategiczna panstwa.",     "Wymaga: Brak (+stabilnosc, +rezerwy).", ActionCategory::ECONOMY, InstitutionId::PARLIAMENT, +4, +4, +6, 7, 0.50f, "", "StateSovereignWealthFund", 0.85f},
            {"ECO_AUT",    "Doktryna Autarkii Gospodarczej",  "Samowystarczalnosc i wysokie cla ochronne.",      "Wymaga: Brak (-handel, +Patriot).", ActionCategory::ECONOMY, InstitutionId::PARLIAMENT, +10, +4, -6, 7, 0.50f, "", "AutarkyEconomicDoctrine", 0.85f},
            {"ECO_PRIV",   "Prywatyzacja Uslug Publicznych",  "Przekazanie kolei i uslug operatorom prywatnym.",   "Wymaga: Brak (+PKB, -Socjalisci).", ActionCategory::ECONOMY, InstitutionId::PARLIAMENT, -8, -2, -4, 6, 0.50f, "", "PublicServicesPrivatization", 0.80f},
            {"ECO_CBDC",   "Cyfrowa Waluta Banku Centr. CBDC","Programowalna waluta panstwowa (-korupcja).",     "Wymaga: Brak (+kontrola fiskalna, -Liberalowie).", ActionCategory::ECONOMY, InstitutionId::PARLIAMENT, +10, +4, -6, 7, 0.50f, "", "DigitalCurrencyCBDC", 0.80f},
            {"ECO_EXP",    "Agencja Kredytow Eksportowych",   "Gwarancje panstwowe dla eksportu przemyslowego.",  "Wymaga: Brak (+PKB, +handel).", ActionCategory::ECONOMY, InstitutionId::PARLIAMENT, 0, +2, +4, 6, 0.50f, "", "IndustrialExportCredits", 0.85f},
            {"ECO_FOOD",   "Strategiczne Rezerwy Zywnosci",   "Panstwowe zapasy zboza i bezpieczenstwo cen.",    "Wymaga: Brak (+stabilnosc, -ceny zywnosci).", ActionCategory::ECONOMY, InstitutionId::PARLIAMENT, +4, +4, +6, 6, 0.50f, "", "StrategicFoodReserves", 0.85f},

            // 4: SECURITY_LAW (Panstwo, Antykorupcja i Bezpieczenstwo)
            {"SEC_CBA",    "Centralne Biuro Antykorupcyjne",  "Audyt przetargow, ministrow i spolek skarbu.",     "Wymaga: Brak (-30% korupcji, +legitymizacja).", ActionCategory::SECURITY_LAW, InstitutionId::SECURITY, +6, +6, +10, 6, 0.50f, "", "AntiCorruptionBureau", 0.85f},
            {"SEC_WHIST",  "Ustawa o Ochronie Sygnalistow",    "Chroni dziennikarzy i urzednikow zglaszajacych afery.","Wymaga: Brak (-korupcja, +Demokracja).", ActionCategory::SECURITY_LAW, InstitutionId::JUDICIARY, -8, +4, +10, 5, 0.50f, "", "WhistleblowerProtection", 0.85f},
            {"SEC_SURV",   "Cyfrowa Inwigilacja Obywateli",   "Masowy monitoring telekomunikacji i biometrii.",    "Wymaga: Kontrola Sluzb >= 40%.", ActionCategory::SECURITY_LAW, InstitutionId::SECURITY, +22, +10, -16, 8, 0.60f, "", "DigitalMassSurveillance", 0.85f},
            {"SEC_CONSC",  "Powszechny Pobor Wojskowy",       "Obowiazkowa sluzba wojskowa i rezerwy.",          "Wymaga: Brak (+lojalnosc Armii, -Liberalowie).", ActionCategory::SECURITY_LAW, InstitutionId::MILITARY, +10, +10, -6, 7, 0.50f, "", "UniversalConscription", 0.85f},
            {"SEC_CIVIL",  "Krajowa Siec Obrony Cywilnej",    "Schrony, logistyka kryzysowa i rezerwy.",         "Wymaga: Brak (+stabilnosc, +bezpieczenstwo).", ActionCategory::SECURITY_LAW, InstitutionId::MILITARY, +4, +6, +6, 6, 0.50f, "", "CivilDefenseNetwork", 0.85f},
            {"SEC_BORD",   "Scisla Kontrola Granic",          "Wzmacnia kontrole graniczna i bezpieczenstwo.",     "Wymaga: Brak (-imigracja, +Patriot).", ActionCategory::SECURITY_LAW, InstitutionId::SECURITY, +8, +6, 0, 6, 0.50f, "", "BorderControls", 0.85f},
            {"SEC_POL_MAX","Zwiekszenie Kontroli Policji",    "Podnosi aktywna polityke Tajnej Policji do maksimum.", "Wymaga: Aktywna Tajna Policja Polityczna.", ActionCategory::SECURITY_LAW, InstitutionId::SECURITY, +8, +4, -8, 5, 0.50f, "", "SecretPoliceApparatus", 1.0f},
            {"SEC_CYBER",  "Dowodztwo Cyberobrony",           "Ochrona sieci energetycznych, bankow i rzadu.",     "Wymaga: Brak (+stabilnosc, +technologia).", ActionCategory::SECURITY_LAW, InstitutionId::MILITARY, +6, +8, +6, 6, 0.50f, "", "CyberDefenseCommand", 0.85f},

            // 5: IDEOLOGY (dodatkowe spoleczno-ideologiczne)
            {"COM_COLL",   "Kolektywizacja Rolnictwa",        "Panstwowe gospodarstwa rolne i kontyngenty.",       "Wymaga: Planowanie lub sciezka socjalistyczna.", ActionCategory::IDEOLOGY, InstitutionId::PARLIAMENT, +12, +4, -8, 7, 0.50f, "", "CollectivizedAgriculture", 0.80f},
            {"COM_WORK",   "Rady Robotnicze w Zakladach",     "Samorzad pracowniczy w fabrykach.",                 "Wymaga: Brak (+Zwiazki Zawodowe).", ActionCategory::IDEOLOGY, InstitutionId::PARLIAMENT, +8, +6, +4, 6, 0.50f, "", "WorkersCouncilsControl", 0.80f},
            {"COM_LAND",   "Reforma Rolna i Wywlaszczenie",   "Podzial wielkich majatkow na rzecz panstwa/rolnikow.","Wymaga: Brak (+Socjalisci, -Kapitalisci).", ActionCategory::IDEOLOGY, InstitutionId::PARLIAMENT, +10, +4, -6, 7, 0.50f, "", "LandExpropriationReform", 0.85f},
            {"FAS_YOUTH",  "Zmilitaryzowana Mlodziezowka",    "Narodowe korpusy mlodziezowe w szkolach.",          "Wymaga: Kontrola Sluzb/Mediow >= 40%.", ActionCategory::IDEOLOGY, InstitutionId::SECURITY, +14, +10, -8, 7, 0.50f, "", "MilitarizedYouthCorps", 0.85f},
            {"ID_LABOR",   "Przymus Pracy / Sluzba Pracy",    "Obowiazkowe brygady robot publicznych i obronnych.","Wymaga: Ustroj autorytarny lub Pelnomocnictwa.", ActionCategory::IDEOLOGY, InstitutionId::SECURITY, +16, +8, -14, 8, 0.60f, "", "MandatoryLaborService", 0.85f},
            {"ID_UBI",     "Bezwarunkowy Dochod Podstawowy",  "Powszechna dywidenda obywatelska (-ubostwo).",      "Wymaga: Brak (wysoki koszt budzetowy).", ActionCategory::IDEOLOGY, InstitutionId::PARLIAMENT, -4, +4, +8, 8, 0.50f, "", "UniversalBasicIncomeMod", 0.80f},
            {"ID_FAM",     "Karta Tradycyjnej Rodziny",       "Silne wsparcie prorodzinne i ochrona tradycji.",    "Wymaga: Brak (+Konserwatysci, +Religijni).", ActionCategory::IDEOLOGY, InstitutionId::PARLIAMENT, +2, +4, +4, 6, 0.50f, "", "TraditionalFamilyCharter", 0.85f},
            {"ID_PARTB",   "Powszechny Budzet Obywatelski",   "Obywatele bezposrednio decyduja o czesci inwestycji.","Wymaga: Brak (+Demokracja, -korupcja).", ActionCategory::IDEOLOGY, InstitutionId::PARLIAMENT, -10, +4, +12, 12, 0.50f, "", "CitizensParticipatoryBudget", 0.85f},
            {"DEM_DECENT", "Silny Samorzad Terytorialny",     "Przekazanie kompetencji i budzetow samorzadom.",    "Wymaga: Brak (+Demokracja, +Stabilnosc).", ActionCategory::IDEOLOGY, InstitutionId::PARLIAMENT, -12, +4, +10, 12, 0.50f, "", "DecentralizedSelfGovernment", 0.85f},

            // 11.3: 16 nowych akcji ustrojowych (kazda przez check_action_prerequisites)
            {"REF_CITIZEN",   "Inicjatywa Obywatelska",         "Referendum obywatelskie po zebraniu 100 tys. podpisow.", "Wymaga: Wolne wybory.", ActionCategory::OPPOSITION, InstitutionId::PARLIAMENT, +3, 0, +4, 8, 0.50f, "", "", -1.0f},
            {"REF_IMPEACH",   "Referendum Impeachment",         "Proba usuniecia Glowy Panstwa w glosowaniu ludu.",      "Wymaga: Konflikt GP-Sejm >= 60%.", ActionCategory::OPPOSITION, InstitutionId::PRESIDENT, -10, -5, -12, 12, 0.55f, "", "", -1.0f},
            {"CONST_AMEND",   "Poprawka Konstytucji",           "Procedura 2/3 Sejmu i podpis Glowy Panstwa.",          "Wymaga: Brak.", ActionCategory::REGIME, InstitutionId::PARLIAMENT, +2, +2, +3, 10, 0.66f, "", "", -1.0f},
            {"CONST_ENTRENCH","Klauzula Wieczysta",             "Artykul nieusuwalny bez 4/5 Sejmu i referendum.",       "Wymaga: Prog konstytucyjny 2/3.", ActionCategory::REGIME, InstitutionId::PARLIAMENT, +4, +3, +6, 14, 0.66f, "", "", -1.0f},
            {"COURT_PACK",    "Pakowanie Sadu",                 "Zwieksza kontrole nad Trybunalem Konstytucyjnym.",      "Wymaga: Kontrola Sejmu >= 40%.", ActionCategory::INSTITUTIONS, InstitutionId::JUDICIARY, +18, +10, -8, 9, 0.55f, "", "ConstitutionalTribunalCapture", 0.85f},
            {"JUD_RECUSE",    "Rekuza Sedziowska",              "Sedzia wycofuje sie z upolitycznionej sprawy.",         "Wymaga: Brak.", ActionCategory::INSTITUTIONS, InstitutionId::JUDICIARY, -4, +6, +3, 5, 0.50f, "", "JudicialIndependenceProtections", 0.80f},
            {"PRES_DECREE",   "Dekrety Prezydenckie",           "Tryb dekretowy Glowy Panstwa w stanie wyjatkowym.",     "Wymaga: Stan wyjatkowy.", ActionCategory::INSTITUTIONS, InstitutionId::PRESIDENT, +10, +4, -6, 8, 0.55f, "", "EmergencyDecreePowers", 0.85f},
            {"PRES_DISSOLVE", "Prawo Rozwiazania Sejmu",        "Glowa Panstwa moze raz na kadencje rozwiazac izbe.",    "Wymaga: Weto absolutne.", ActionCategory::INSTITUTIONS, InstitutionId::PRESIDENT, +6, 0, -10, 10, 0.60f, "", "", -1.0f},
            {"CAB_RESHUF",    "Rekonstrukcja Rzadu",            "Wymiana gabinetu bez upadku calego rzadu.",             "Wymaga: Premier z wlasnej partii.", ActionCategory::INSTITUTIONS, InstitutionId::PARLIAMENT, +2, +4, +4, 4, 0.50f, "", "", -1.0f},
            {"VOTE_CONF",     "Wotum Zaufania",                 "Rzad wiaze losy z konkretna ustawa.",                   "Wymaga: Brak.", ActionCategory::INSTITUTIONS, InstitutionId::PARLIAMENT, +3, +3, +4, 5, 0.50f, "", "", -1.0f},
            {"VOTE_FREE",     "Glosowanie Wolne",               "Ustawa bez dyscypliny partyjnej (glos sumienia).",      "Wymaga: Prog konstytucyjny 2/3.", ActionCategory::INSTITUTIONS, InstitutionId::PARLIAMENT, -6, -10, +2, 6, 0.66f, "", "", -1.0f},
            {"VOTE_REMOTE",   "Glosowanie Zdalne",              "Kworum 33% zamiast 50% dzieki nowoczesnym mediom.",     "Wymaga: Media publiczne bez pelnej cenzury.", ActionCategory::INSTITUTIONS, InstitutionId::PARLIAMENT, +4, +2, -3, 7, 0.50f, "", "", -1.0f},
            {"PARTY_FUSE",    "Fuzja Partii",                   "Laczy dwie partie i sumuje ich mandaty.",               "Wymaga: Relacja partnera >= 60.", ActionCategory::OPPOSITION, InstitutionId::PARLIAMENT, +2, +5, +2, 12, 0.55f, "", "", -1.0f},
            {"ELEC_THRESH",   "Prog Wyborczy",                  "Zmienia prog wyborczy (3% / 5% / 8%).",                 "Wymaga: Brak.", ActionCategory::OPPOSITION, InstitutionId::PARLIAMENT, 0, +2, +3, 6, 0.50f, "", "", -1.0f},
            {"SEC_TRIBUNAL",  "Trybunal Stanu",                 "Sadzi ministrow i zdejmuje immunitety.",                "Wymaga: Niezaleznosc sadu >= 50%.", ActionCategory::SECURITY_LAW, InstitutionId::JUDICIARY, +4, +2, +5, 11, 0.55f, "", "AntiCorruptionBureau", 0.85f},
            {"MEDIA_EMERG",   "Media Nadzwyczajne",             "Kontrola mediow na czas stanu wyjatkowego.",            "Wymaga: Stan wyjatkowy.", ActionCategory::SECURITY_LAW, InstitutionId::MEDIA, +15, +2, -8, 7, 0.55f, "", "StatePropagandaMinistry", 0.85f},
        };
    }

    bool check_regime_prerequisites(const std::string& target_regime_id,
                                    const std::vector<std::string>& active_policies,
                                    std::string& out_reason) const {
        if (target_regime_id.empty()) return true;
        auto has_pol = [&](const std::string& p) {
            for (const auto& ap : active_policies) if (ap == p) return true;
            return false;
        };
        if (target_regime_id == "PRESIDENTIAL_DEMOCRACY") {
            if (executive_veto_active || institutions[0].control >= 35 || has_pol("PresidentialVetoPowers"))
                return true;
            out_reason = "Demokracja Prezydencka wymaga: Weto Prezydenckie lub Kontrola Sejmu >= 35%.";
            return false;
        }
        if (target_regime_id == "CONSTITUTIONAL_MONARCHY") {
            if (institutions[0].control >= 45 || has_pol("RoyalCrownRestoration") || has_pol("ConstitutionalReferendum"))
                return true;
            out_reason = "Monarchia Konstytucyjna wymaga: Przywrocenie Korony, Referendum lub Sejm >= 45%.";
            return false;
        }
        if (target_regime_id == "ABSOLUTE_MONARCHY") {
            if (((has_pol("RoyalCrownRestoration") && has_pol("RoyalCouncilAndLords")) || has_pol("RoyalAbsolutePrerogative"))
                && institutions[1].control >= 55)
                return true;
            out_reason = "Monarchia Absolutna wymaga: Korona + Rada Koronna (lub Prerogatywa) oraz Kontrola Sadow >= 55%.";
            return false;
        }
        if (target_regime_id == "HYBRID_REGIME") {
            if (institutions[1].control >= 45 || institutions[4].control >= 45 ||
                has_pol("PresidentialVetoPowers") || has_pol("EmergencyDecreePowers"))
                return true;
            out_reason = "System Hybrydowy wymaga: Weto/Dekrety lub Kontrola Sadow/Mediow >= 45%.";
            return false;
        }
        if (target_regime_id == "AUTHORITARIAN_REPUBLIC") {
            if (institutions[3].control >= 55 || institutions[0].control >= 55 ||
                has_pol("EnablingActEmergency") || has_pol("EmergencyDecreePowers"))
                return true;
            out_reason = "Republika Autorytarna wymaga: Pelnomocnictwa (EnablingAct) lub Kontrola Sluzb/Sejmu >= 55%.";
            return false;
        }
        if (target_regime_id == "ONE_PARTY_STATE") {
            if (institutions[0].control >= 60 || has_pol("OnePartyVanguardRule") || has_pol("OppositionPartyBan"))
                return true;
            out_reason = "System Jednopartyjny wymaga: Partia Awangardowa, Ban Opozycji lub Sejm >= 60%.";
            return false;
        }
        if (target_regime_id == "SOCIALIST_STATE") {
            if (has_pol("CentralEconomicPlanning") || has_pol("FiveYearEconomicPlan") || has_pol("SocialWelfareSafetyNet"))
                return true;
            out_reason = "Panstwo Socjalistyczne wymaga: Centralne Planowanie, Plan 5-letni lub Siec Socjalna.";
            return false;
        }
        if (target_regime_id == "FASCIST_STATE") {
            if (institutions[3].control >= 60 || institutions[4].control >= 60 ||
                has_pol("TotalLeaderSupremacy") || has_pol("ParamilitaryStateGuard") ||
                has_pol("UltranationalistPurityLaws") || has_pol("EnablingActEmergency"))
                return true;
            out_reason = "Faszyzm wymaga: Kontrola Sluzb/Mediow >= 60% LUB Bojowki/Wodzostwo/Pelnomocnictwa.";
            return false;
        }
        if (target_regime_id == "COMMUNIST_STATE") {
            if (institutions[0].control >= 60 || institutions[3].control >= 60 ||
                has_pol("CentralEconomicPlanning") || has_pol("OnePartyVanguardRule") ||
                has_pol("TotalIndustryNationalization") || has_pol("PolitburoStateControl") ||
                has_pol("FiveYearEconomicPlan"))
                return true;
            out_reason = "Komunizm wymaga: Sejm/Sluzby >= 60% LUB Planowanie/Nacjonalizacja/Biuro Polityczne.";
            return false;
        }
        if (target_regime_id == "MILITARY_JUNTA" || target_regime_id == "DICTATORSHIP") {
            if (institutions[2].loyalty >= 50 || institutions[3].control >= 65 ||
                has_pol("MilitaryTribunals") || has_pol("MilitaryJuntaCouncil") || has_pol("EnablingActEmergency"))
                return true;
            out_reason = "Dyktatura/Junta wymaga: Sady Wojskowe/Pelnomocnictwa, Lojalnosc Armii >= 50% lub Sluzby >= 65%.";
            return false;
        }
        // HIGH#2: id bez dedykowanego brancha (m.in. TECHNOCRATIC/THEOCRATIC/CORPORATIST)
        // nie moga przechodzic automatycznie — brak celu w available_actions to dead-end.
        out_reason = "Brak zdefiniowanych wymogow reformy dla ustroju " + target_regime_id + ".";
        return false;
    }

    bool is_constitution_path_unlocked(const std::string& target_regime_id,
                                       const std::vector<std::string>& active_policies,
                                       std::string& out_missing) const {
        if (!is_path_unlocked(target_regime_id, out_missing)) return false;
        return check_regime_prerequisites(target_regime_id, active_policies, out_missing);
    }

    // 11.3: kazda akcja (nie tylko zmiana ustroju) ma realne wymagania.
    bool check_action_prerequisites(const std::string& action_id,
                                    const std::vector<std::string>& active_policies,
                                    std::string& out_reason) const {
        auto has_pol = [&](const char* p) {
            for (const auto& ap : active_policies) if (ap == p) return true;
            return false;
        };
        if (action_id == "REF_CITIZEN") {
            if (current_def().election_mode == ElectionMode::ELECTIONS_FREE) return true;
            out_reason = "Inicjatywa obywatelska wymaga wolnych wyborow.";
            return false;
        }
        if (action_id == "REF_IMPEACH") {
            if (exec_conflict.head_vs_sejm >= 60) return true;
            out_reason = "Impeachment wymaga konfliktu Glowa Panstwa - Sejm >= 60%.";
            return false;
        }
        if (action_id == "CONST_ENTRENCH") {
            if (rule_constitution >= 2) return true;
            out_reason = "Klauzula wieczysta wymaga progu konstytucyjnego 2/3.";
            return false;
        }
        if (action_id == "COURT_PACK") {
            if (institutions[0].control >= 40) return true;
            out_reason = "Pakowanie sadu wymaga kontroli Sejmu >= 40%.";
            return false;
        }
        if (action_id == "PRES_DECREE" || action_id == "MEDIA_EMERG") {
            if (emergency_state != EmergencyState::NONE || crisis_stage >= CrisisStage::CRISIS) return true;
            out_reason = "Akcja wymaga stanu wyjatkowego lub kryzysu.";
            return false;
        }
        if (action_id == "PRES_DISSOLVE") {
            if (veto_power == 2) return true;
            out_reason = "Prawo rozwiazania Sejmu wymaga weta absolutnego.";
            return false;
        }
        if (action_id == "VOTE_FREE") {
            if (rule_constitution >= 3) return true;
            out_reason = "Glosowanie wolne wymaga progu 2/3.";
            return false;
        }
        if (action_id == "VOTE_REMOTE") {
            if (institutions[4].control <= 60 || has_pol("FreePressGuarantee")) return true;
            out_reason = "Glosowanie zdalne wymaga mediow bez pelnej cenzury.";
            return false;
        }
        if (action_id == "SEC_TRIBUNAL") {
            if (institutions[1].independence() >= 50) return true;
            out_reason = "Trybunal Stanu wymaga niezaleznosci sadu >= 50%.";
            return false;
        }
        if (action_id == "SOC_CUT") {
            if (has_pol("SocialWelfareSafetyNet")) return true;
            out_reason = "Ciecia swiadczen wymagaja aktywnej Sieci Zabezpieczenia Spolecznego.";
            return false;
        }
        if (action_id == "SEC_POL_MAX") {
            if (has_pol("SecretPoliceApparatus")) return true;
            out_reason = "Maksymalna kontrola policji wymaga aktywnej Tajnej Policji Politycznej.";
            return false;
        }
        return true;
    }

    // P3H.2: explicite czynniki legitymizacji (wybory, kryzysy, przewrot, reformy).
    void apply_legitimacy_delta(int delta, const std::string& kind, const std::string& note_pl) {
        if (delta == 0) return;
        regime_legitimacy = std::clamp(regime_legitimacy + delta, 0, 100);
        LegitimacyEvent ev;
        ev.delta = delta;
        ev.kind = kind;
        ev.note_pl = note_pl;
        legitimacy_events.insert(legitimacy_events.begin(), std::move(ev));
        if (legitimacy_events.size() > 16) legitimacy_events.resize(16);
    }

    LegitimacyLevel legitimacy_level() const {
        if (regime_legitimacy > 70) return LegitimacyLevel::LEGIT_STRONG;
        if (regime_legitimacy >= 40) return LegitimacyLevel::LEGIT_NORMAL;
        if (regime_legitimacy >= 20) return LegitimacyLevel::LEGIT_WEAK;
        return LegitimacyLevel::LEGIT_CRISIS;
    }

    RegimeSnapshot capture_snapshot() const {
        return {current_regime_id, regime_legitimacy, regime_stability, coup_risk, revolution_risk,
                emergency_state, crisis_stage, crisis_cooldown_turns, institutions};
    }

    void restore_snapshot(const RegimeSnapshot& snap) {
        current_regime_id = registry.count(snap.regime_id) ? snap.regime_id : "PARLIAMENTARY_DEMOCRACY";
        regime_legitimacy = std::clamp(snap.regime_legitimacy, 0, 100);
        regime_stability = std::clamp(snap.regime_stability, 0, 100);
        coup_risk = std::clamp(snap.coup_risk, 0, 100);
        revolution_risk = std::clamp(snap.revolution_risk, 0, 100);
        emergency_state = snap.emergency_state;
        crisis_stage = snap.crisis_stage;
        crisis_cooldown_turns = std::max(0, snap.crisis_cooldown_turns);
        institutions = snap.institutions;
    }

    // Explicit per-turn equations for 5x3 institutions and coup/revolution hysteresis
    void step_turn(const TurnTelemetry& tel) {
        float drift = current_def().legitimacy_drift;
        if (drift != 0.0f)
            regime_legitimacy = std::clamp(regime_legitimacy + static_cast<int>(std::lround(drift)), 0, 100);
        const float appr = tel.approval * 100.0f;
        const float rep = tel.sec_repression_policy * 100.0f;
        const float pol_ctrl[5] = {
            (current_def().election_mode == ElectionMode::ELECTIONS_SUSPENDED) ? 88.0f : 35.0f,
            (1.0f - tel.jud_indep_policy) * 100.0f,
            40.0f + tel.mil_spending_policy * 30.0f,
            35.0f + rep * 0.65f,
            (1.0f - tel.press_free_policy) * 100.0f,
        };
        const float fund[5] = {55.0f, 55.0f, tel.mil_spending_policy * 100.0f, 50.0f + rep * 0.4f, 50.0f};

        for (size_t i = 0; i < 5; ++i) {
            auto& inst = institutions[i];
            float dc = 0.12f * (pol_ctrl[i] - static_cast<float>(inst.control));
            float dl = 0.14f * (appr - 50.0f) + 0.12f * (fund[i] - 50.0f) - (i == 2 ? purge_shock * 0.25f : 0.0f);
            float dg = 0.16f * (appr - 50.0f) - 0.10f * (rep * 0.35f) - 0.12f * std::max(0, inst.control - 65);
            inst.control = std::clamp(static_cast<int>(std::lround(inst.control + dc)), 0, 100);
            inst.loyalty = std::clamp(static_cast<int>(std::lround(inst.loyalty + dl)), 0, 100);
            inst.legitimacy = std::clamp(static_cast<int>(std::lround(inst.legitimacy + dg)), 0, 100);
        }
        purge_shock = std::max(0, purge_shock - 5);
        if (emergency_state != EmergencyState::NONE) {
            emergency_turns_active++;
            if (emergency_turns_active >= std::max(1, emergency_term_limit)) {
                emergency_state = EmergencyState::NONE;
                emergency_turns_active = 0;
            }
        } else {
            emergency_turns_active = 0;
        }

        int avg_legit = 0;
        for (int i = 0; i < 5; ++i) avg_legit += institutions[i].legitimacy; // the 5 institutions evolved above
        avg_legit /= 5;
        int emer_pen = (emergency_state == EmergencyState::MARTIAL_LAW) ? 14 : (emergency_state == EmergencyState::STATE_OF_EMERGENCY ? 7 : 0);
        regime_legitimacy = std::clamp((regime_legitimacy * 2 + avg_legit + current_def().base_legitimacy) / 4 - emer_pen, 0, 100);
        regime_stability = std::clamp((tel.coalition_stability * 2 + regime_legitimacy) / 3 - (tel.gov_collapsed ? 22 : 0), 0, 100);

        float cr = 0.45f * (100 - institutions[2].loyalty)
                 + (tel.gov_collapsed ? 18.0f : 0.0f)
                 + 12.0f * (1.0f - tel.mil_spending_policy)
                 + 15.0f * tel.corruption
                 + std::min(12.0f, tel.failed_gov_bills * 2.5f)
                 + std::max(0.0f, (0.45f - tel.patriot_happy) * 28.0f)
                 + std::max(0.0f, (0.40f - tel.cap_happy) * 18.0f)
                 - 0.15f * institutions[3].loyalty;
        float rr = 0.45f * (100 - regime_legitimacy)
                 + 20.0f * tel.unemployment
                 + 15.0f * (1.0f - tel.gdp)
                 + 12.0f * tel.sec_repression_policy
                 + std::max(0.0f, (0.45f - tel.union_happy) * 24.0f)
                 + std::max(0.0f, (0.45f - tel.lib_happy) * 24.0f)
                 - 0.15f * institutions[3].control;

        coup_risk = std::clamp(static_cast<int>(std::lround(cr)), 0, 100);
        revolution_risk = std::clamp(static_cast<int>(std::lround(rr)), 0, 100);

        // P3H.2: progi legitymizacji modyfikuja stabilnosc i ryzyko przewrotu.
        switch (legitimacy_level()) {
            case LegitimacyLevel::LEGIT_STRONG:
                regime_stability = std::clamp(regime_stability + 3, 0, 100);
                break;
            case LegitimacyLevel::LEGIT_WEAK:
                regime_stability = std::clamp(regime_stability - 4, 0, 100);
                break;
            case LegitimacyLevel::LEGIT_CRISIS:
                regime_stability = std::clamp(regime_stability - 8, 0, 100);
                coup_risk = std::clamp(coup_risk + 12, 0, 100);
                break;
            default:
                break;
        }

        // Phase 3: Opor instytucji (0..100), Sankcje miedzynarodowe (0..100), Konflikty Wladz
        int target_res = (institutions[1].independence() / 3)
                       + (institutions[0].independence() / 4)
                       + purge_shock / 2
                       + (emergency_state != EmergencyState::NONE ? 14 : 0)
                       + (media_freedom_mode == 2 ? 12 : 0)
                       + (judiciary_mode == 2 ? 15 : 0);
        if (const auto* doc = current_doctrine()) target_res += doc->res_delta;
        institutional_resistance = std::clamp((institutional_resistance * 2 + target_res) / 3, 0, 100);

        const auto& rdef = current_def();
        int target_sanc = 0;
        if (rdef.election_mode == ElectionMode::ELECTIONS_SUSPENDED) target_sanc += 48;
        else if (rdef.election_mode == ElectionMode::ELECTIONS_ONE_PARTY) target_sanc += 34;
        else if (rdef.election_mode == ElectionMode::ELECTIONS_MANAGED) target_sanc += 16;
        if (emergency_state == EmergencyState::MARTIAL_LAW) target_sanc += 22;
        else if (emergency_state == EmergencyState::STATE_OF_EMERGENCY) target_sanc += 10;
        if (media_freedom_mode == 2) target_sanc += 12;
        if (judiciary_mode == 2) target_sanc += 10;
        if (const auto* doc = current_doctrine()) target_sanc += doc->sanc_delta;
        international_sanctions = std::clamp((international_sanctions * 2 + target_sanc) / 3, 0, 100);

        // Konflikty Glowy Panstwa z Premierem i Sejmem
        int sejm_ctrl = institutions[0].control;
        int jud_ind = institutions[1].independence();
        if (head_of_state_party_id.empty())
            exec_conflict.cohabitation_active = (executive_veto_active && pm_approval < 50 && sejm_ctrl < 45);
        int h_pm = 14 + (100 - pm_approval) / 2 + (exec_conflict.cohabitation_active ? 22 : 0) + (veto_power == 2 ? 10 : 0);
        int h_sejm = 15 + (100 - sejm_ctrl) / 3 + (exec_conflict.veto_streak * 8) + (executive_veto_active ? 10 : 0);
        int pm_sejm = 12 + (100 - tel.coalition_stability) / 2 + std::min(25, tel.failed_gov_bills * 5);
        exec_conflict.head_vs_pm = std::clamp((exec_conflict.head_vs_pm + h_pm) / 2, 0, 100);
        exec_conflict.head_vs_sejm = std::clamp((exec_conflict.head_vs_sejm + h_sejm) / 2, 0, 100);
        exec_conflict.pm_vs_sejm = std::clamp((exec_conflict.pm_vs_sejm + pm_sejm) / 2, 0, 100);
        if (exec_conflict.cohabitation_active)
            exec_conflict.last_conflict_note = "Kohabitacja: napiecie miedzy Glowa Panstwa a Premierem!";
        else if (exec_conflict.head_vs_sejm >= 65)
            exec_conflict.last_conflict_note = "Ostry spor Glowy Panstwa z wiekszoscia sejmowa!";
        else if (exec_conflict.pm_vs_sejm >= 60)
            exec_conflict.last_conflict_note = "Kryzys zaufania miedzy Premierem a klubami Sejmu!";
        else
            exec_conflict.last_conflict_note = "Relacje Glowa Panstwa - Premier - Sejm stabilne.";
        if (jud_ind > 65 && exec_conflict.head_vs_sejm > 55)
            institutional_resistance = std::clamp(institutional_resistance + 4, 0, 100);
        const int peak_exec_conflict = std::max({
            exec_conflict.head_vs_pm, exec_conflict.head_vs_sejm, exec_conflict.pm_vs_sejm
        });
        if (interinstitutional_crisis_cooldown > 0) {
            --interinstitutional_crisis_cooldown;
        } else if (!pending_interinstitutional_crisis_modal && peak_exec_conflict >= 70) {
            pending_interinstitutional_crisis_modal = true;
        }

        // Opór instytucjonalny -> konkretne zdarzenia sabotażu / strajków przy niskiej lojalności
        if (institutions[1].loyalty < 30 && institutional_resistance >= 50)
            active_resistance_event = "Blokada Sadow: orzeczenia opozniaja dekrety!";
        else if (institutions[3].loyalty < 32 && institutional_resistance >= 55)
            active_resistance_event = "Niesubordynacja Sluzb/Armii: spadek stabilnosci!";
        else if (institutions[2].loyalty < 35 && institutional_resistance >= 45)
            active_resistance_event = "Strajk Urzednikow i Administracji: wolniejsza legislacja!";
        else if (institutional_resistance >= 65)
            active_resistance_event = "Opor Aparatu Panstwa (" + std::to_string(institutional_resistance) + "%)!";
        else
            active_resistance_event.clear();

        if (crisis_cooldown_turns > 0) {
            crisis_cooldown_turns--;
            return;
        }
        int peak = std::max(coup_risk, revolution_risk);
        crisis_is_coup = (coup_risk >= revolution_risk);

        // Hysteresis thresholds: enter 45/70/88, exit 38/62/80
        if (crisis_stage == CrisisStage::CALM) {
            if (peak >= 45) crisis_stage = CrisisStage::WARNING;
        } else if (crisis_stage == CrisisStage::WARNING) {
            if (peak <= 38) crisis_stage = CrisisStage::CALM;
            else if (peak >= 70) {
                crisis_stage = CrisisStage::CRISIS;
                pending_crisis_modal = true;
                // P3H.2: kryzys konstytucyjny obniza legitymizacje.
                apply_legitimacy_delta(-25, "KRYZYS_KONSTYTUCYJNY", "Kryzys konstytucyjny (-25 legitymizacji).");
            }
        } else if (crisis_stage == CrisisStage::CRISIS) {
            if (peak <= 62) crisis_stage = CrisisStage::WARNING;
            else if (peak >= 88) {
                crisis_stage = CrisisStage::COUP_OR_REVOLUTION;
                pending_crisis_modal = true;
                // P3H.2: udany przewrot zabiera duzo legitymizacji.
                if (crisis_is_coup)
                    apply_legitimacy_delta(-50, "PRZEWROT", "Udany przewrot (-50 legitymizacji).");
            }
        }
    }

    bool judiciary_blocks_bill(float bill_threshold) const {
        return institutions[1].independence() > 55 && bill_threshold < 0.65f;
    }

    bool judiciary_blocks_regular_bill(const std::string& policy_id, float pass_ratio,
                                       const std::vector<std::string>& active_policies,
                                       std::string& out_reason) const {
        // Jesli Trybunal zostal przejety lub niezaleznosc sadow <= 50%, sady nie blokuja ustaw
        for (const auto& ap : active_policies) {
            if (ap == "ConstitutionalTribunalCapture") return false;
        }
        int indep = institutions[1].independence();
        // B10 + etap 4: klucz court_review z regimes.ini jest w koncu konsumowany.
        int review = std::clamp(court_review_pct, 0, 100);
        if (review <= 30) return false;
        bool review_active = false;
        for (const auto& ap : active_policies) {
            if (ap == "JudicialReviewAndCourts") { review_active = true; break; }
        }
        int req_indep = review_active ? 45 : 55;
        if (review >= 80) req_indep -= 5;   // silny TK reaguje juz przy 50% niezawislosci
        if (indep <= req_indep) return false;
        // Sila kontroli podnosi prog obalenia wyroku w Sejmie (90 -> 0.69, 40 -> 0.64)
        float override_threshold = 0.60f + static_cast<float>(review) * 0.001f;
        if (pass_ratio >= override_threshold) return false;

        static const char* kConstSensitive[] = {
            "SecretPoliceApparatus", "OppositionPartyBan", "StatePropagandaMinistry",
            "UltranationalistPurityLaws", "EnablingActEmergency", "TotalLeaderSupremacy",
            "MilitaryTribunals", "MilitaryJuntaCouncil", "RoyalAbsolutePrerogative",
            "PolitburoStateControl", "ParamilitaryStateGuard", "OnePartyVanguardRule"
        };
        // 11.5: court_strike_chance - losowe uchyline ustawy niezgodnej z duchem konstytucji.
        float strike_chance = std::clamp(current_def().court_strike_chance, 0.0f, 1.0f);
        if (strike_chance > 0.0f) {
            uint32_t h = 2166136261u;
            for (unsigned char c : policy_id) { h ^= c; h *= 16777619u; }
            if ((h % 1000u) < static_cast<uint32_t>(strike_chance * 1000.0f)) {
                out_reason = "TRYBUNAL KONSTYTUCYJNY UCHYLIL USTAWE (" + policy_id +
                             ") - niezgodna z artykulami konstytucji (kontrole sadow: " +
                             std::to_string(review) + "%).";
                return true;
            }
        }
        for (const char* sp : kConstSensitive) {
            if (policy_id == sp) {
                out_reason = "TRYBUNAL KONSTYTUCYJNY UCHYLIL USTAWE (" + policy_id +
                             ") — narusza prawa konstytucyjne przy niezaleznosci sadow " +
                             std::to_string(indep) + "% (< 66% w Sejmie)!";
                return true;
            }
        }
        return false;
    }

    float media_election_bonus() const {
        // Wysoka kontrola mediow daje lekki bonus do poparcia wyborczego (max +0.05)
        float base = std::clamp((institutions[4].control - 40) * 0.0008f, -0.02f, 0.05f);
        float max_cap = media_pluralism_guard ? 0.03f : 0.10f;
        return std::clamp(base + current_def().media_bonus_pct * 0.01f, -0.05f, max_cap);
    }

    float institution_pc_cost_mult() const {
        float m = current_def().pc_cost_mult;
        // W demokracji wysoka kontrola sluzb bezpieczenstwa wywoluje opor i zwieksza koszt PC o 20%
        if (current_def().election_mode == ElectionMode::ELECTIONS_FREE && institutions[3].control > 60)
            m *= 1.20f;
        // Niezalezne sady > 65% delikatnie podnosza koszt reform ustrojowych
        if (institutions[1].independence() > 65)
            m *= 1.08f;
        // Opor instytucji > 50% podnosi koszty PC
        if (institutional_resistance > 50)
            m *= (1.0f + (institutional_resistance - 50) * 0.005f);
        return std::clamp(m, 0.45f, 1.65f);
    }

    float effective_coalition_cost_mult() const {
        float m = current_def().coalition_cost_mult;
        // Kontrola Sejmu obniza koszt zawierania koalicji
        if (institutions[0].control >= 50)
            m *= 0.85f;
        return std::clamp(m, 0.40f, 1.30f);
    }

    std::vector<std::string> serialize_lines() const {
        std::vector<std::string> out;
        out.push_back("regime|" + current_regime_id + "|" + std::to_string(regime_legitimacy) + "|" +
                      std::to_string(regime_stability) + "|" + std::to_string(coup_risk) + "|" +
                      std::to_string(revolution_risk) + "|" + std::to_string(static_cast<int>(emergency_state)) + "|" +
                      std::to_string(static_cast<int>(crisis_stage)) + "|" + std::to_string(crisis_cooldown_turns) + "|" +
                      std::to_string(std::clamp(emergency_turns_active, 0, 24)));
        for (const auto& inst : institutions) {
            out.push_back("inst|" + std::to_string(static_cast<int>(inst.id)) + "|" +
                          std::to_string(inst.control) + "|" + std::to_string(inst.loyalty) + "|" +
                          std::to_string(inst.legitimacy));
        }
        out.push_back("crules|" + std::to_string(rule_social) + "|" + std::to_string(rule_economic) + "|" +
                      std::to_string(rule_security) + "|" + std::to_string(rule_constitution) + "|" +
                      std::to_string(pm_approval) + "|" + std::to_string(electoral_threshold_pct) + "|" +
                      std::to_string(veto_power) + "|" + std::to_string(judiciary_mode) + "|" +
                      std::to_string(debt_limit_mode) + "|" + std::to_string(media_freedom_mode) + "|" +
                      std::to_string(term_length_turns) + "|" + std::to_string(party_ban_clause) + "|" +
                      std::to_string(upper_chamber_mode) + "|" + std::to_string(local_autonomy_mode) + "|" +
                      std::to_string(emergency_approval) + "|" + std::to_string(referendum_required));
        out.push_back("regp3|" + std::to_string(institutional_resistance) + "|" + std::to_string(international_sanctions) + "|" +
                      active_doctrine_id + "|" + std::to_string(exec_conflict.head_vs_pm) + "|" +
                      std::to_string(exec_conflict.head_vs_sejm) + "|" + std::to_string(exec_conflict.pm_vs_sejm) + "|" +
                      std::to_string(exec_conflict.cohabitation_active ? 1 : 0) + "|" + std::to_string(exec_conflict.veto_streak) + "|" +
                      std::to_string(institutional_lag_turns) + "|" +
                      std::to_string(region_loyalty[0]) + "," + std::to_string(region_loyalty[1]) + "," +
                      std::to_string(region_loyalty[2]) + "," + std::to_string(region_loyalty[3]) + "," +
                      std::to_string(region_loyalty[4]));
        out.push_back("instcrisis|" + std::to_string(pending_interinstitutional_crisis_modal ? 1 : 0) + "|" +
                      std::to_string(std::clamp(interinstitutional_crisis_cooldown, 0, 1000)) + "|" +
                      std::to_string(pending_crisis_modal ? 1 : 0));
        out.push_back("president|" + head_of_state_party_id + "|" +
                      std::to_string(std::clamp(presidential_election_turns_left, 0, 1000)) + "|" +
                      std::to_string(std::clamp(presidential_election_cooldown_turns_left, 0, 1000)) + "|" +
                      std::to_string(std::clamp(crown_neutrality, 0, 100)));
        return out;
    }

    bool deserialize_line(const std::string& ln) {
        if (ln.rfind("instcrisis|", 0) == 0) {
            std::stringstream ss(ln);
            std::string tag, pending, cooldown, crisis_modal;
            std::getline(ss, tag, '|'); std::getline(ss, pending, '|'); std::getline(ss, cooldown, '|');
            pending_interinstitutional_crisis_modal = !pending.empty() && std::atoi(pending.c_str()) != 0;
            if (!cooldown.empty())
                interinstitutional_crisis_cooldown = std::clamp(std::atoi(cooldown.c_str()), 0, 1000);
            if (!crisis_modal.empty())
                pending_crisis_modal = std::atoi(crisis_modal.c_str()) != 0; // pole opcjonalne
            return true;
        }
        if (ln.rfind("president|", 0) == 0) {
            std::stringstream ss(ln);
            std::string tag, party_id, turns, cooldown, neutral_s;
            std::getline(ss, tag, '|'); std::getline(ss, party_id, '|');
            std::getline(ss, turns, '|'); std::getline(ss, cooldown, '|');
            std::getline(ss, neutral_s, '|');
            head_of_state_party_id = party_id;
            if (!turns.empty()) presidential_election_turns_left = std::clamp(std::atoi(turns.c_str()), 0, 1000);
            if (!cooldown.empty()) presidential_election_cooldown_turns_left = std::clamp(std::atoi(cooldown.c_str()), 0, 1000);
            if (!neutral_s.empty()) crown_neutrality = std::clamp(std::atoi(neutral_s.c_str()), 0, 100);
            return true;
        }
        if (ln.rfind("regime|", 0) == 0) {
            std::stringstream ss(ln);
            std::string tag, rid, leg, stab, cr, rr, em, cs, cd, eta;
            std::getline(ss, tag, '|');
            std::getline(ss, rid, '|');
            std::getline(ss, leg, '|');
            std::getline(ss, stab, '|');
            std::getline(ss, cr, '|');
            std::getline(ss, rr, '|');
            std::getline(ss, em, '|');
            std::getline(ss, cs, '|');
            std::getline(ss, cd, '|');
            std::getline(ss, eta, '|'); // pole opcjonalne: starsze zapisy koncza sie wczesniej
            if (registry.count(rid)) current_regime_id = rid;
            if (!leg.empty()) regime_legitimacy = std::clamp(std::atoi(leg.c_str()), 0, 100);
            if (!stab.empty()) regime_stability = std::clamp(std::atoi(stab.c_str()), 0, 100);
            if (!cr.empty()) coup_risk = std::clamp(std::atoi(cr.c_str()), 0, 100);
            if (!rr.empty()) revolution_risk = std::clamp(std::atoi(rr.c_str()), 0, 100);
            if (!em.empty()) emergency_state = static_cast<EmergencyState>(std::clamp(std::atoi(em.c_str()), 0, 2));
            if (!cs.empty()) crisis_stage = static_cast<CrisisStage>(std::clamp(std::atoi(cs.c_str()), 0, 3));
            if (!cd.empty()) crisis_cooldown_turns = std::max(0, std::atoi(cd.c_str()));
            if (!eta.empty()) emergency_turns_active = std::clamp(std::atoi(eta.c_str()), 0, 24);
            return true;
        }
        if (ln.rfind("inst|", 0) == 0) {
            std::stringstream ss(ln);
            std::string tag, idx_s, c_s, l_s, g_s;
            std::getline(ss, tag, '|');
            std::getline(ss, idx_s, '|');
            std::getline(ss, c_s, '|');
            std::getline(ss, l_s, '|');
            std::getline(ss, g_s, '|');
            int idx = std::atoi(idx_s.c_str());
            if (idx >= 0 && idx < 7) {
                if (!c_s.empty()) institutions[idx].control = std::clamp(std::atoi(c_s.c_str()), 0, 100);
                if (!l_s.empty()) institutions[idx].loyalty = std::clamp(std::atoi(l_s.c_str()), 0, 100);
                if (!g_s.empty()) institutions[idx].legitimacy = std::clamp(std::atoi(g_s.c_str()), 0, 100);
            }
            return true;
        }
        if (ln.rfind("crules|", 0) == 0) {
            std::stringstream ss(ln);
            std::string tag, rs, re, rsec, rc, pma, eth, vp, jm, dlm, mfm, tlt, pbc, ucm, lam, ea, rr_req;
            std::getline(ss, tag, '|'); std::getline(ss, rs, '|'); std::getline(ss, re, '|');
            std::getline(ss, rsec, '|'); std::getline(ss, rc, '|'); std::getline(ss, pma, '|');
            std::getline(ss, eth, '|'); std::getline(ss, vp, '|'); std::getline(ss, jm, '|');
            std::getline(ss, dlm, '|'); std::getline(ss, mfm, '|'); std::getline(ss, tlt, '|');
            std::getline(ss, pbc, '|'); std::getline(ss, ucm, '|'); std::getline(ss, lam, '|');
            std::getline(ss, ea, '|'); std::getline(ss, rr_req, '|');
            if (!rs.empty()) rule_social = std::clamp(std::atoi(rs.c_str()), 0, 3);
            if (!re.empty()) rule_economic = std::clamp(std::atoi(re.c_str()), 0, 3);
            if (!rsec.empty()) rule_security = std::clamp(std::atoi(rsec.c_str()), 0, 3);
            if (!rc.empty()) rule_constitution = std::clamp(std::atoi(rc.c_str()), 0, 3);
            if (!pma.empty()) pm_approval = std::clamp(std::atoi(pma.c_str()), 10, 100);
            if (!eth.empty()) electoral_threshold_pct = std::clamp(std::atoi(eth.c_str()), 0, 10);
            if (!vp.empty()) veto_power = std::clamp(std::atoi(vp.c_str()), 0, 2);
            if (!jm.empty()) judiciary_mode = std::clamp(std::atoi(jm.c_str()), 0, 2);
            if (!dlm.empty()) debt_limit_mode = std::clamp(std::atoi(dlm.c_str()), 0, 2);
            if (!mfm.empty()) media_freedom_mode = std::clamp(std::atoi(mfm.c_str()), 0, 2);
            if (!tlt.empty()) term_length_turns = std::clamp(std::atoi(tlt.c_str()), 0, 24);
            if (!pbc.empty()) party_ban_clause = std::clamp(std::atoi(pbc.c_str()), 0, 2);
            if (!ucm.empty()) upper_chamber_mode = std::clamp(std::atoi(ucm.c_str()), 0, 2);
            if (!lam.empty()) local_autonomy_mode = std::clamp(std::atoi(lam.c_str()), 0, 2);
            if (!ea.empty()) emergency_approval = std::clamp(std::atoi(ea.c_str()), 0, 2);
            if (!rr_req.empty()) referendum_required = std::clamp(std::atoi(rr_req.c_str()), 0, 1);
            sync_executive_roles();
            return true;
        }
        if (ln.rfind("regp3|", 0) == 0) {
            std::stringstream ss(ln);
            std::string tag, ir, is, doc, hpm, hsej, psej, coh, vst, lag_s, reg_s;
            std::getline(ss, tag, '|'); std::getline(ss, ir, '|'); std::getline(ss, is, '|');
            std::getline(ss, doc, '|'); std::getline(ss, hpm, '|'); std::getline(ss, hsej, '|');
            std::getline(ss, psej, '|'); std::getline(ss, coh, '|'); std::getline(ss, vst, '|');
            std::getline(ss, lag_s, '|'); std::getline(ss, reg_s, '|');
            if (!ir.empty()) institutional_resistance = std::clamp(std::atoi(ir.c_str()), 0, 100);
            if (!is.empty()) international_sanctions = std::clamp(std::atoi(is.c_str()), 0, 100);
            if (!doc.empty()) active_doctrine_id = doc;
            if (!hpm.empty()) exec_conflict.head_vs_pm = std::clamp(std::atoi(hpm.c_str()), 0, 100);
            if (!hsej.empty()) exec_conflict.head_vs_sejm = std::clamp(std::atoi(hsej.c_str()), 0, 100);
            if (!psej.empty()) exec_conflict.pm_vs_sejm = std::clamp(std::atoi(psej.c_str()), 0, 100);
            if (!coh.empty()) exec_conflict.cohabitation_active = (std::atoi(coh.c_str()) != 0);
            if (!vst.empty()) exec_conflict.veto_streak = std::max(0, std::atoi(vst.c_str()));
            if (!lag_s.empty()) institutional_lag_turns = std::clamp(std::atoi(lag_s.c_str()), 0, 12);
            if (!reg_s.empty()) {
                std::stringstream rss(reg_s);
                std::string tok;
                for (size_t ri = 0; ri < 5 && std::getline(rss, tok, ','); ++ri) {
                    if (!tok.empty()) region_loyalty[ri] = std::clamp(std::atoi(tok.c_str()), 0, 100);
                }
            }
            return true;
        }
        return false;
    }
};

} // namespace d4gse::regime
