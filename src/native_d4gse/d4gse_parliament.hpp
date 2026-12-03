#pragma once
#include "d4gse_economy.hpp"
#include "d4gse_engine.hpp"
#include "d4gse_regime.hpp"
#include "d4gse_constitution.hpp"
#include "d4gse_courts.hpp"
#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace d4gse::parl {

enum class PartyStatus { GOV_LEAD = 0, COALITION = 1, OPPOSITION = 2, CROSSBENCH = 3, BANNED = 4 };
enum class WhipLevel { ONE_LINE = 1, TWO_LINE = 2, THREE_LINE = 3 };
enum class MajorityRule { SIMPLE = 0, ABS_MAJORITY = 1, TWO_THIRDS = 2, THREE_FIFTHS = 3 };
enum class ElectoralSystem { DHONDT = 0, SAINTE_LAGUE = 1, FPTP = 2 };
enum class VoteChoice { FOR = 0, AGAINST = 1, ABSTAIN = 2 };
enum class BillType {
    NEW_POLICY = 0,
    AMEND_POLICY = 1,
    REPEAL_POLICY = 2,
    CONFIDENCE = 3,
    NO_CONFIDENCE = 4,
    CONSTITUTIONAL_REFORM = 5,
    NEW_CONSTITUTION = 6,
    BUDGET_BILL = 7,
    STRATEGIC_PROJECT = 8,
    SNAP_ELECTION = 9,
    MINISTER_NO_CONFIDENCE = 10,
    CONSTRUCTIVE_NO_CONFIDENCE = 11,
    IMPEACH_PRESIDENT = 12,
    IMPEACH_PM = 13
};
enum class BillStage {
    DRAFT = 0,
    NEGOTIATION = 1,
    SCHEDULED = 2,
    VOTING = 3,
    COMMITTEE = 4,
    READING2 = 5,
    UPPER_HOUSE = 6
};
enum class ConcessionType { POLICY = 0, SPENDING = 1, MINISTER = 2, WHIP_RELIEF = 3 };

struct PolicyMeta {
    std::string id;
    std::string guiname;
    std::string department = "ECONOMY";
    int base_impl_turns = 1;
    int intro_pc = 12;
    int cancel_pc = 8;
    std::array<float, 6> ideology{}; // [Socialism, Liberalism, Env, Nationalism, FiscalCons, LawOrder]
};

struct Faction {
    std::string faction_id;
    std::string party_id;
    std::string name;
    std::array<float, 6> ideology{};
    float rebellion_propensity = 0.25f;
    int member_count = 0;
};

struct Party {
    std::string id;
    std::string name;
    uintptr_t sim_ptr = 0;
    int seats = 0;
    int r = 128, g = 128, b = 128;
    PartyStatus status = PartyStatus::OPPOSITION;
    WhipLevel whip = WhipLevel::TWO_LINE;
    float whip_authority = 0.78f;
    std::string ideology_label;
    std::array<float, 6> ideology{}; // [-1, 1]
    int voter_sample = 0;
    int relationship = 50; // 0..100
    int32_t last_election_votes = 0;
    bool is_satellite = false;
    std::vector<Faction> factions;
};

struct MP {
    int index = 0;
    std::string name;
    std::string constituency;
    std::string party_id;
    std::string faction_id;
    std::string faction;
    std::array<float, 6> ideology{};
    float spectrum_score = 0.0f; // Left (-) to Right (+) for Hemicycle seating
    float loyalty = 0.70f;
    bool is_minister = false;
    std::string portfolio;
    bool whip_relieved = false;
    // Last roll-call outcome
    VoteChoice last_vote = VoteChoice::ABSTAIN;
    bool last_rebel = false;
    bool last_resigned = false;
    float last_utility = 0.0f;
    std::string last_reason;
};

struct Bill {
    std::string bill_id;
    std::string policy_id;
    std::string title;
    std::string department = "ECONOMY";
    BillType type = BillType::NEW_POLICY;
    uintptr_t sim_ptr = 0;
    float current_slider = 0.0f;
    float target_slider = 0.5f;
    float old_imp = 0.0f;
    int original_impl_turns = 1;
    int pc_spent = 0;
    int proposed_turn = 0;
    bool staged_draft = false;
    int amendments_applied = 0;
    bool opp_amendment_bonus = false;
    int gov_pressure_on_pres = 0; // -1 = nacisk na weto, 0 = brak, +1 = nacisk na podpis
    std::string amendment_note;
    std::string proposer_party_id;
    std::string proposer_name;
    bool is_opposition_bill = false;
    VoteChoice gov_stance = VoteChoice::FOR;
    std::string regime_action_id;
    bool fast_track = false;
    bool is_veto_override = false;
    bool touches_presidential_office = false; // zmiana urzedu Prezydenta: wymaga 4/5 Sejmu, bez weta
    bool secret_ballot = false;
    bool free_vote = false;         // 11.3: glosowanie wolne (bez dyscypliny)
    BillStage stage = BillStage::NEGOTIATION;
    bool urgent_mode = false;
    int committee_id = 0;
    bool filibustered = false;
    int target_minister_slot = -1;
    std::string constructive_party_id;
    std::array<float, 6> ideology{};
};

struct PendingJudicialBlock {
    bool active = false;
    std::string bill_title;
    std::string policy_id;
    BillType bill_type = BillType::NEW_POLICY;
    uintptr_t sim_ptr = 0;
    float target_slider = 0.5f;
    int orig_impl_turns = 1;
    int pc_spent = 0;
    std::string reason;
};

struct PendingExecutiveVeto {
    bool active = false;
    Bill bill;
    std::string summary;
};

struct CabinetSlot {
    std::string key;
    std::string title_pl;
    std::string party_id;
    std::string party_name;
    int mp_index = -1;
    std::string minister_name;
    int competence = 0;
    bool scandal_active = false;
};

struct ElectionPledge {
    std::string id;
    std::string title_pl;
    std::string policy_id;
    bool fulfilled = false;
};

struct PressureGroupStance {
    std::string name;
    int stance = 0; // -1 przeciw, 0 neutralnie, +1 za
};

struct Concession {
    std::string target_party_id;
    std::string target_faction_id;
    std::string target_name;
    ConcessionType type = ConcessionType::POLICY;
    int cost_pc = 12;
    float value = 0.75f;
    std::string description;
};

struct DealSuggestion {
    int party_idx = 0;
    std::string party_id;
    std::string party_name;
    std::string faction_id;
    ConcessionType type = ConcessionType::POLICY;
    int cost_pc = 12;
    int expected_gain = 0;
    std::string label;
};

struct PartyVoteTally {
    std::string party_id;
    std::string party_name;
    int r = 128, g = 128, b = 128;
    int for_votes = 0;
    int against_votes = 0;
    int abstain_votes = 0;
    int rebels = 0;
};

struct DivisionResult {
    bool valid = false;
    std::string bill_id;
    std::string title;
    BillType type = BillType::NEW_POLICY;
    MajorityRule rule = MajorityRule::SIMPLE;
    bool quorum_met = true;
    bool passed = false;
    bool gov_collapsed = false;
    int for_votes = 0;
    int against_votes = 0;
    int abstain_votes = 0;
    int absent_count = 0;
    int total_seats = 0;
    int rebels = 0;
    int turn = 0;
    bool blocked_by_constitution = false;
    bool blocked_by_judiciary = false;
    bool blocked_by_veto_risk = false;
    bool blocked_by_family = false;
    std::string block_reason;
    std::string family_unlock_path;
    std::vector<PartyVoteTally> party_tallies;
    std::vector<std::string> resigned_ministers;
    std::string summary;
    std::string policy_id;
    float previous_slider = 0.0f;
    float target_slider = 0.0f;
};

struct CoalitionPact {
    bool active = false;
    std::string partner_party_id;
    std::string partner_name;
    int turns_remaining = 8;
    int review_countdown = 4; // N2: przeglad koalicji co 4 tury
    int bonus_loyalty = 12;
    bool block_resignations = true;
    std::string policy_commitment_id;
    int partner_satisfaction = 72; // 0..100 (G4)
    int fulfilled_promises = 0;
    int joint_votes_ok = 0;
    int joint_votes_total = 0;
    std::string hard_demand = "Utrzymanie teki koalicyjnej";
    std::string swappable_demands[2] = {"Pakiet socjalno-budzetowy", "Umiarkowana dyscyplina klubowa"};
    int swap_variants[2] = {0, 0};
    std::string last_kpi_note = "Oczekuje na pierwszy przeglad co 4 tury.";
};

struct PresidentialCandidate {
    std::string name;
    std::string party_id;
    std::string party_name;
    float poll_pct = 25.0f;
    float campaign_boost = 0.0f;
    bool is_incumbent = false;
};

struct SenateSeatShare {
    std::string party_id;
    std::string party_name;
    int seats = 0;
    uint8_t r = 120, g = 140, b = 180;
};

struct MediaOutlet {
    std::string name_pl;
    int reach_pct = 25;
    float bias = 0.0f; // -1=opozycja, 0=neutralne, +1=rzad
    bool state_owned = false;
};

struct ParliamentaryInquiry {
    std::string id;
    std::string title_pl;
    std::string target_portfolio;
    int turns_left = 3;
    int corruption_evidence = 20;
    bool active = false;
    bool concluded = false;
};

struct CustomEventDef {
    std::string id;
    std::string title_pl;
    int cooldown_turns = 5;
    int last_fired_turn = -100;
    std::string trigger_expr;
    int effect_legitimacy = 0;
    int effect_friction = 0;
    int effect_resistance = 0;
    int effect_revolution = 0;
    float effect_fx = 0.0f;
    int effect_rating = 0;
    float effect_inflation = 0.0f;
    float effect_rate = 0.0f;
};

struct ActiveEventModal {
    bool active = false;
    std::string id;
    std::string title_pl;
    std::string trigger_expr;
    std::string effects_summary;
    int turn = 0;
};

struct FiredEventRecord {
    int turn = 0;
    std::string id;
    std::string title_pl;
    std::string effects_summary;
};

struct PresidentialElectionRecord {
    int turn = 0;
    std::string party_id;
    int support_permille = 0;
    int selection_method = 1;
    bool cohabitation = false;
};

struct PolicyFamilyInfo {
    std::string family_id;
    std::string name_pl;
    int committee_id = 0;
    std::string prereq_id;
    std::string opposite_id;
};

struct TermStats {
    int term_number = 1;
    int bills_passed = 0;
    int bills_rejected = 0;
    int rebels_total = 0;
    int decrees_issued = 0;
    int minister_resignations = 0;
    std::string regime_name_pl = "Demokracja Parlamentarna";
};

struct StabilityReport {
    int score = 70;
    int majority_margin = 0;
    std::string label = "Stabilny";
    std::vector<std::string> risks;
};

enum class RescueState {
    IDLE = 0,
    NEGOTIATING = 1,
    RESOLVED_WIN = 2,
    RESOLVED_LOSS = 3,
};

enum class ElectionFlowState {
    IDLE = 0,
    PENDING_FINALISE = 1,
    AWAITING_CAMPAIGN_TICK = 2,
    FORMING_GOVERNMENT = 3,
    RESOLVED = 4,
};

enum class ConstRatificationStage {
    NONE = 0,
    SEJM_FIRST = 1,
    SENATE_AMENDMENTS = 2,
    SEJM_SECOND = 3,
    REFERENDUM = 4,
    HEAD_SIGNATURE = 5,
};

enum class GovernmentStatus {
    SINGLE_PARTY_MAJORITY = 0,
    MAJORITY_COALITION = 1,
    MINORITY_GOV = 2,
    CARETAKER = 3,
    OPPOSITION_MODE = 4,
    GAME_OVER = 5,
};

struct RescueCoalitionOffer {
    std::vector<int> partner_indices;
    std::string label;
    int combined_seats = 0;
    int pc_cost = 15;
    int success_pct = 65;
    int start_stability_penalty = 18;
    float ideology_dist = 0.0f;
    bool attempted = false;
    bool failed = false;
};

struct PolicyTrack {
    std::string name;
    uintptr_t ptr = 0;
    int32_t original_impl_turns = 1;
    uint8_t committed_active = 0;
    float committed_val = 0.0f;
    float committed_targ = 0.0f;
    float committed_imp = 0.0f;
    bool pending_sejm = false;
};

struct CoalitionDemand {
    bool active = false;
    std::string party_id;
    std::string party_name;
    std::string policy_id;
    std::string policy_title_pl;
    uintptr_t policy_ptr = 0;
    float target_slider = 0.65f;
    bool is_repeal = false;
    int turns_remaining = 3;
};

class ParliamentEngine {
public:
    std::recursive_mutex mtx;
    std::string country = "Polska";
    ElectoralSystem electoral_system = ElectoralSystem::DHONDT;
    int turn = 0;
    int last_turns_since_election = -1;
    int last_pc_tick_turn = -1;   // 11.5: pc_per_turn wyplacany raz na ture
    int inquiries_this_term = 0;  // 11.6: limit 2 komisji na kadencje
    bool seat_reroll_used = false;// 11.6: darmowy reroll usuniety
    long long citizen_signatures = 0;      // 11.7: inicjatywa obywatelska (100k)
    bool citizen_initiative_ready = false; // 11.7
    int lobby_pressure = 0;                // 11.7: lobby i korupcja
    int total_seats = 460;
    int vacant_seats = 0;
    bool initialized = false;
    bool gov_collapsed = false;
    uint32_t campaign_seed = 0;
    int recent_resignations = 0;
    int recent_rebels = 0;
    int failed_gov_bills = 0;
    int terms_served = 0;
    int pm_appointment_cooldown_turns_left = 0;
    bool court_ordered_election_pending = false;
    int coalition_friction = 0;
    int last_election_outcome = 0;
    float last_player_vote_pct = 0.0f;
    RescueState rescue_state = RescueState::IDLE;
    ElectionFlowState election_flow = ElectionFlowState::IDLE;
    GovernmentStatus gov_status = GovernmentStatus::SINGLE_PARTY_MAJORITY;
    int caretaker_turns_left = 0;
    int opposition_turns_served = 0;
    int legislative_slots_used = 0;
    int max_legislative_slots = 3;
    uint64_t election_flow_entered_ms = 0;
    int election_flow_entered_turn = -1;
    bool election_was_loss = false;
    bool forming_has_majority = false;
    int quorum_pct = 50;
    int committee_role = 1;
    int president_selection = 1;
    int civic_initiative_threshold = 100000;
    int mp_immunity = 1;
    int union_rights = 1;
    int ownership_model = 1;
    int legal_hierarchy = 1;
    int assembly_freedom = 2;
    int opposition_boycott_turns_left = 0;
    int opposition_boycott_cooldown = 0;
    int rescue_attempts_left = 2;
    uintptr_t rescue_partner_ptr = 0;
    std::vector<RescueCoalitionOffer> rescue_offers;

    MajorityRule selected_rule = MajorityRule::SIMPLE;
    std::vector<Party> parties;
    std::vector<SenateSeatShare> senate_parties;
    int senate_total_seats = 100;
    std::string sejm_marshal_party_id;
    std::string senate_marshal_party_id;
    std::vector<std::string> pending_interpellations;
    std::string head_of_state_name;
    int active_senate_committee = 0; // 0=Budzetowa, 1=Konstytucyjna, 2=Spraw Zagr.
    int senate_marshal_confidence = 72;
    int budget_shutdown_turns = 0;
    bool presidential_runoff_pending = false;
    std::vector<MP> mps;
    std::vector<Bill> bills;
    std::vector<DivisionResult> history;
    DivisionResult last_result;
    std::vector<Concession> active_concessions;
    std::map<std::string, PolicyMeta> meta_db;
    std::map<std::string, PolicyTrack> tracked;
    d4gse::regime::RegimeEngine regime;
    d4gse::constitution::ConstitutionEngine constitution;
    d4gse::courts::CourtEngine courts;
    d4gse::econ::EconomyEngine economy;
    std::string player_party_id;
    uintptr_t player_party_ptr = 0;
    CoalitionDemand active_demand;
    PendingJudicialBlock pending_judicial_block;
    PendingExecutiveVeto pending_exec_veto;
    std::vector<CabinetSlot> cabinet;
    std::vector<CabinetSlot> shadow_cabinet;
    std::vector<CustomEventDef> custom_events;
    std::vector<PolicyFamilyInfo> policy_families;
    ActiveEventModal pending_event_modal;
    std::vector<FiredEventRecord> event_history;
    std::vector<PresidentialElectionRecord> presidential_election_history;
    std::vector<PresidentialCandidate> presidential_candidates;
    int presidential_campaign_cooldown = 0;
    int head_initiative_cooldown = 0;
    int pardon_cooldown = 0;
    bool president_immunity_lifted = false;
    bool protest_active = false;
    int protest_turns = 0;
    int protest_intensity = 0;
    std::string protest_reason;
    int stabilization_pact_turns = 0;
    std::string last_head_request_reason;
    ConstRatificationStage const_ratification_stage = ConstRatificationStage::NONE;
    bool const_ratification_touches_pres = false;
    int election_campaign_stage = 0;      // 0=brak, 1=Etap 1 (Debata), 2=Etap 2 (Finisz)
    float election_campaign_momentum = 0.0f; // -0.10..+0.15
    std::vector<MediaOutlet> media_outlets;
    int last_custom_event_turn = -10;
    std::vector<ElectionPledge> pledges;
    std::vector<std::string> banned_party_ids;
    std::vector<uintptr_t> banned_party_ptrs;
    CoalitionPact coalition_pact;
    std::vector<ParliamentaryInquiry> inquiries;
    TermStats current_term_stats;
    std::vector<TermStats> past_terms;
    bool prev_opp_ban_policy_active = false;

    std::string status_banner;

    static std::string to_lower_ascii(std::string s) {
        for (char& c : s)
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        return s;
    }

    static std::string normalize_id(std::string s) {
        std::string out;
        for (char c : s) {
            unsigned char uc = static_cast<unsigned char>(c);
            if (std::isalnum(uc)) out.push_back(static_cast<char>(std::tolower(uc)));
            else if (!out.empty() && out.back() != '_') out.push_back('_');
        }
        while (!out.empty() && out.back() == '_') out.pop_back();
        return out;
    }

    std::pair<std::string, std::string> read_paths_ini() const {
        std::string game_dir, mod_dir;
        wchar_t dll_path[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, dll_path, MAX_PATH);
        std::wstring ws(dll_path);
        size_t sl = ws.find_last_of(L"\\/");
        if (sl != std::wstring::npos) {
            std::wstring ini = ws.substr(0, sl + 1) + L"d4gse_paths.ini";
            auto read_key = [&](const wchar_t* key) {
                wchar_t buf[MAX_PATH] = {};
                GetPrivateProfileStringW(L"D4GSE", key, L"", buf, MAX_PATH, ini.c_str());
                if (!buf[0]) return std::string{};
                int len = WideCharToMultiByte(CP_UTF8, 0, buf, -1, nullptr, 0, nullptr, nullptr);
                std::string res(len > 0 ? len - 1 : 0, '\0');
                WideCharToMultiByte(CP_UTF8, 0, buf, -1, res.data(), len, nullptr, nullptr);
                return res;
            };
            game_dir = read_key(L"GameDir");
            mod_dir = read_key(L"ModDir");
        }
        if (game_dir.empty()) {
            char exe_p[MAX_PATH] = {};
            GetModuleFileNameA(nullptr, exe_p, MAX_PATH);
            std::string gs(exe_p);
            size_t p = gs.find_last_of("\\/");
            if (p != std::string::npos) game_dir = gs.substr(0, p);
        }
        return {game_dir, mod_dir};
    }

    void load_policy_metadata() {
        if (!meta_db.empty()) return;
        auto [game_dir, mod_dir] = read_paths_ini();

        auto parse_policies_csv = [&](const std::string& path) {
            std::ifstream f(path, std::ios::binary);
            if (!f) return;
            std::string line;
            while (std::getline(f, line)) {
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (line.empty() || line[0] != '#') continue;
                std::vector<std::string> cols;
                std::string cur;
                bool in_q = false;
                for (char ch : line) {
                    if (ch == '"') in_q = !in_q;
                    else if (ch == ',' && !in_q) { cols.push_back(cur); cur.clear(); }
                    else cur.push_back(ch);
                }
                cols.push_back(cur);
                if (cols.size() < 16 || cols[1].empty()) continue;
                PolicyMeta m;
                m.id = cols[1];
                m.intro_pc = std::max(0, std::atoi(cols[5].c_str()));
                m.cancel_pc = std::max(0, std::atoi(cols[6].c_str()));
                m.department = cols[9].empty() ? "ECONOMY" : cols[9];
                m.base_impl_turns = std::max(1, std::atoi(cols[15].c_str()));
                m.ideology = infer_policy_ideology(m.id, m.department, line);
                auto it = meta_db.find(m.id);
                if (it != meta_db.end())
                    m.guiname = it->second.guiname;
                meta_db[m.id] = std::move(m);
            }
        };

        auto parse_translations = [&](const std::string& path, bool only_if_missing) {
            std::ifstream f(path, std::ios::binary);
            if (!f) return;
            std::string line;
            while (std::getline(f, line)) {
                if (!line.empty() && line.back() == '\r') line.pop_back();
                size_t c1 = line.find(',');
                if (c1 == std::string::npos) continue;
                size_t c2 = line.find(',', c1 + 1);
                std::string token = line.substr(0, c1);
                std::string title = (c2 == std::string::npos) ? line.substr(c1 + 1) : line.substr(c1 + 1, c2 - c1 - 1);
                if (!title.empty() && title.front() == '"' && title.back() == '"')
                    title = title.substr(1, title.size() - 2);
                if (token.empty() || title.empty() || token == "name") continue;
                auto& entry = meta_db[token];
                entry.id = token;
                if (!only_if_missing || entry.guiname.empty())
                    entry.guiname = title;
            }
        };

        if (!game_dir.empty()) {
            parse_policies_csv(game_dir + "\\data\\simulation\\policies.csv");
            parse_translations(game_dir + "\\translations\\English\\policies.csv", true);
            parse_translations(game_dir + "\\translations\\Polish\\policies.csv", false);
        }
        if (!mod_dir.empty()) {
            parse_policies_csv(mod_dir + "\\data\\simulation\\policies.csv");
            parse_translations(mod_dir + "\\translations\\English\\policies.csv", true);
        }
    }

    ElectoralSystem detect_electoral_system(const std::string& mission) const {
        auto [game_dir, mod_dir] = read_paths_ini();
        std::string norm = normalize_id(mission);
        auto scan_mission = [&](const std::string& base) -> std::string {
            if (base.empty() || norm.empty()) return {};
            std::string path = base + "\\data\\missions\\" + norm + "\\" + norm + ".txt";
            std::ifstream f(path, std::ios::binary);
            if (!f) return {};
            std::string ln;
            while (std::getline(f, ln)) {
                std::string low = to_lower_ascii(ln);
                if (low.find("votingsystem") != std::string::npos)
                    return low;
            }
            return {};
        };
        std::string vs = scan_mission(mod_dir);
        if (vs.empty()) vs = scan_mission(game_dir);
        if (vs.find("fptp") != std::string::npos || vs.find("plural") != std::string::npos)
            return ElectoralSystem::FPTP;
        if (vs.find("sainte") != std::string::npos || vs.find("lague") != std::string::npos)
            return ElectoralSystem::SAINTE_LAGUE;
        if (vs.find("pr") != std::string::npos)
            return ElectoralSystem::DHONDT;
        if (norm == "uk" || norm.find("united_kingdom") != std::string::npos ||
            norm == "usa" || norm.find("united_states") != std::string::npos ||
            norm.find("canada") != std::string::npos || norm.find("france") != std::string::npos)
            return ElectoralSystem::FPTP;
        if (norm.find("germany") != std::string::npos)
            return ElectoralSystem::SAINTE_LAGUE;
        return ElectoralSystem::DHONDT;
    }

    static std::array<float, 6> infer_policy_ideology(const std::string& name, const std::string& dept, const std::string& effects) {
        std::array<float, 6> v = {0, 0, 0, 0, 0, 0};
        std::string low = to_lower_ascii(name + " " + effects + " " + dept);
        if (dept == "TAX" || low.find("tax") != std::string::npos) { v[0] += 0.55f; v[4] += 0.25f; }
        if (dept == "WELFARE" || low.find("welfare") != std::string::npos || low.find("pension") != std::string::npos ||
            low.find("health") != std::string::npos || low.find("education") != std::string::npos ||
            low.find("subsidy") != std::string::npos || low.find("public") != std::string::npos) {
            v[0] += 0.65f; v[4] -= 0.55f;
        }
        if (low.find("carbon") != std::string::npos || low.find("green") != std::string::npos ||
            low.find("climate") != std::string::npos || low.find("clean") != std::string::npos ||
            low.find("recycle") != std::string::npos || low.find("bus") != std::string::npos ||
            low.find("bicycle") != std::string::npos) {
            v[2] += 0.85f;
        }
        if (dept == "LAWANDORDER" || low.find("police") != std::string::npos || low.find("prison") != std::string::npos ||
            low.find("cctv") != std::string::npos || low.find("curfew") != std::string::npos) {
            v[5] += 0.75f; v[1] -= 0.45f;
        }
        if (low.find("border") != std::string::npos || low.find("military") != std::string::npos ||
            low.find("defense") != std::string::npos || low.find("patriot") != std::string::npos ||
            low.find("tariff") != std::string::npos || dept == "FOREIGNPOLICY") {
            v[3] += 0.65f; v[1] -= 0.20f;
        }
        if (low.find("abortion") != std::string::npos || low.find("gay") != std::string::npos ||
            low.find("divorce") != std::string::npos || low.find("narcotic") != std::string::npos ||
            low.find("free") != std::string::npos || low.find("privacy") != std::string::npos) {
            v[1] += 0.70f;
        }
        if (low.find("corporation") != std::string::npos || low.find("capitalgains") != std::string::npos ||
            low.find("wealth") != std::string::npos || low.find("socialist") != std::string::npos) {
            v[0] += 0.60f;
        }
        if (low.find("privat") != std::string::npos || low.find("deregul") != std::string::npos ||
            low.find("business") != std::string::npos || low.find("capitalist") != std::string::npos) {
            v[0] -= 0.60f; v[4] += 0.45f;
        }
        float mag = 0.0f;
        for (float x : v) mag += x * x;
        if (mag < 0.05f) {
            v = {0.25f, 0.10f, 0.0f, 0.0f, -0.20f, 0.15f};
        } else {
            mag = std::sqrt(mag);
            for (float& x : v) x = std::clamp(x / mag, -1.0f, 1.0f);
        }
        return v;
    }

    int seats_for_country(const std::string& mission) const {
        std::string m = normalize_id(mission);
        auto [game_dir, mod_dir] = read_paths_ini();
        std::vector<std::string> preset_paths;
        if (!mod_dir.empty()) preset_paths.push_back(mod_dir + "\\data\\d4gse\\country_presets.json");
        if (!game_dir.empty()) preset_paths.push_back(game_dir + "\\data\\d4gse\\country_presets.json");
        for (const auto& path : preset_paths) {
            std::ifstream f(path, std::ios::binary);
            if (!f) continue;
            std::string json((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            const std::string key = "\"" + m + "\"";
            const size_t key_pos = json.find(key);
            if (key_pos == std::string::npos) continue;
            const size_t object_end = json.find('}', key_pos);
            if (object_end == std::string::npos) continue;
            const size_t seats_pos = json.find("\"seats\"", key_pos);
            if (seats_pos == std::string::npos || seats_pos > object_end) continue;
            const size_t colon = json.find(':', seats_pos + 7);
            if (colon == std::string::npos || colon > object_end) continue;
            const char* number = json.c_str() + colon + 1;
            while (*number == ' ' || *number == '\t') ++number;
            char* end = nullptr;
            long seats = std::strtol(number, &end, 10);
            if (end != number && seats >= 100 && seats <= 1000) return static_cast<int>(seats);
        }
        if (m.find("poland") != std::string::npos || m.find("polska") != std::string::npos) return 460;
        if (m == "uk" || m.find("united_kingdom") != std::string::npos || m.find("britain") != std::string::npos) return 650;
        if (m.find("germany") != std::string::npos || m.find("niemcy") != std::string::npos) return 630;
        if (m == "usa" || m.find("united_states") != std::string::npos) return 435;
        if (m.find("france") != std::string::npos) return 577;
        if (m.find("italy") != std::string::npos) return 400;
        if (m.find("spain") != std::string::npos) return 350;
        if (m.find("japan") != std::string::npos) return 465;
        if (m.find("korea") != std::string::npos) return 300;
        if (m.find("canada") != std::string::npos) return 343;
        if (m.find("australia") != std::string::npos) return 150;
        return 460;
    }

    int senate_size_for_country(const std::string& mission) const {
        std::string m = normalize_id(mission);
        auto [game_dir, mod_dir] = read_paths_ini();
        std::vector<std::string> preset_paths;
        if (!mod_dir.empty()) preset_paths.push_back(mod_dir + "\\data\\d4gse\\country_presets.json");
        if (!game_dir.empty()) preset_paths.push_back(game_dir + "\\data\\d4gse\\country_presets.json");
        for (const auto& path : preset_paths) {
            std::ifstream f(path, std::ios::binary);
            if (!f) continue;
            std::string json((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            const std::string key = "\"" + m + "\"";
            const size_t key_pos = json.find(key);
            if (key_pos == std::string::npos) continue;
            const size_t object_end = json.find('}', key_pos);
            if (object_end == std::string::npos) continue;
            const size_t s_pos = json.find("\"senate_size\"", key_pos);
            if (s_pos == std::string::npos || s_pos > object_end) continue;
            const size_t colon = json.find(':', s_pos + 13);
            if (colon == std::string::npos || colon > object_end) continue;
            const char* number = json.c_str() + colon + 1;
            while (*number == ' ' || *number == '\t') ++number;
            char* end = nullptr;
            long sz = std::strtol(number, &end, 10);
            if (end != number && sz >= 20 && sz <= 1000) return static_cast<int>(sz);
        }
        if (m == "uk" || m.find("united_kingdom") != std::string::npos || m.find("britain") != std::string::npos) return 800;
        if (m.find("germany") != std::string::npos || m.find("niemcy") != std::string::npos) return 69;
        if (m.find("france") != std::string::npos) return 348;
        return 100;
    }

    void load_country_preset(const std::string& mission, std::string& out_regime, bool& out_upper,
                             std::string& out_src, std::string& out_conf) const {
        out_regime = "PARLIAMENTARY_DEMOCRACY";
        out_upper = true; // Senat domyslnie dostepny dla kazdego kraju
        out_src = "fallback";
        out_conf = "fallback";
        std::string m = normalize_id(mission);
        auto [game_dir, mod_dir] = read_paths_ini();
        std::vector<std::string> preset_paths;
        if (!mod_dir.empty()) preset_paths.push_back(mod_dir + "\\data\\d4gse\\country_presets.json");
        if (!game_dir.empty()) preset_paths.push_back(game_dir + "\\data\\d4gse\\country_presets.json");
        for (const auto& path : preset_paths) {
            std::ifstream f(path, std::ios::binary);
            if (!f) continue;
            std::string json((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            const std::string key = "\"" + m + "\"";
            const size_t key_pos = json.find(key);
            if (key_pos == std::string::npos) continue;
            const size_t object_end = json.find('}', key_pos);
            if (object_end == std::string::npos) continue;
            out_src = "country_presets.json";
            out_conf = "high";
            const size_t uh_pos = json.find("\"has_upper_house\"", key_pos);
            if (uh_pos != std::string::npos && uh_pos < object_end) {
                const size_t t_pos = json.find("true", uh_pos);
                out_upper = (t_pos != std::string::npos && t_pos < object_end);
            }
            const size_t reg_pos = json.find("\"regime\"", key_pos);
            if (reg_pos != std::string::npos && reg_pos < object_end) {
                const size_t q1 = json.find('"', json.find(':', reg_pos + 8) + 1);
                const size_t q2 = (q1 != std::string::npos) ? json.find('"', q1 + 1) : std::string::npos;
                if (q1 != std::string::npos && q2 != std::string::npos && q2 < object_end)
                    out_regime = json.substr(q1 + 1, q2 - q1 - 1);
            }
            return;
        }
    }

    std::string state_file_path() const {
        char tmp[MAX_PATH] = {};
        if (!GetTempPathA(MAX_PATH, tmp)) return {};
        std::string dir = std::string(tmp) + "D4GSE";
        CreateDirectoryA(dir.c_str(), nullptr);
        std::string cname = normalize_id(country);
        if (cname.empty()) cname = "campaign";
        return dir + "\\sejm_" + cname + ".state";
    }

    uint64_t party_vote_signature() const {
        uint64_t h = 1469598103934665603ull;
        auto add = [&](const std::string& value) {
            for (unsigned char c : value) { h ^= c; h *= 1099511628211ull; }
            h ^= 0xff; h *= 1099511628211ull;
        };
        add(normalize_id(country));
        for (const auto& p : parties) {
            add(p.id);
            add(std::to_string(std::max(0, p.last_election_votes)));
        }
        return h;
    }

    void save_state() const {
        std::string path = state_file_path();
        if (path.empty()) return;
        const std::string tmp_path = path + ".tmp";
        std::ofstream f(tmp_path, std::ios::trunc);
        if (!f) return;
        f << "schema=7\n";
        f << "campaign_key=" << normalize_id(country) << "_" << campaign_seed << "\n";
        f << "vote_sig=" << party_vote_signature() << "\n";
        f << "turn=" << turn << "\n";
        f << "seed=" << campaign_seed << "\n";
        f << "gov_status=" << static_cast<int>(gov_status) << "\n";
        f << "caretaker_turns=" << caretaker_turns_left << "\n";
        f << "opp_turns=" << opposition_turns_served << "\n";
        f << "slots_used=" << legislative_slots_used << "\n";
        f << "collapsed=" << (gov_collapsed ? 1 : 0) << "\n";
        f << "rule=" << static_cast<int>(selected_rule) << "\n";
        f << "failed_gov=" << failed_gov_bills << "\n";
        f << "terms=" << terms_served << "\n";
        f << "pm_cooldown=" << std::clamp(pm_appointment_cooldown_turns_left, 0, 1000) << "\n";
        f << "cfric=" << coalition_friction << "\n";
        f << "player_pid=" << player_party_id << "\n";
        f << "esys=" << static_cast<int>(electoral_system) << "\n";
        f << "vacant=" << vacant_seats << "\n";
        f << "pact|" << (coalition_pact.active ? 1 : 0) << "|" << coalition_pact.partner_party_id << "|"
          << coalition_pact.partner_name << "|" << coalition_pact.turns_remaining << "|"
          << coalition_pact.bonus_loyalty << "|" << (coalition_pact.block_resignations ? 1 : 0) << "|"
          << coalition_pact.review_countdown << "|" << coalition_pact.partner_satisfaction << "|"
          << coalition_pact.fulfilled_promises << "|" << coalition_pact.joint_votes_ok << "|"
          << coalition_pact.joint_votes_total << "|" << coalition_pact.swap_variants[0] << "|"
          << coalition_pact.swap_variants[1] << "|" << coalition_pact.hard_demand << "|"
          << coalition_pact.swappable_demands[0] << "|" << coalition_pact.swappable_demands[1] << "|"
          << coalition_pact.last_kpi_note << "\n";
        f << "headmeta|" << presidential_campaign_cooldown << "|" << head_initiative_cooldown << "|"
          << pardon_cooldown << "|" << last_head_request_reason << "\n";
        f << "crat|" << static_cast<int>(const_ratification_stage) << "|"
          << (const_ratification_touches_pres ? 1 : 0) << "\n";
        f << "camp|" << election_campaign_stage << "|" << election_campaign_momentum << "\n";
        for (const auto& pc : presidential_candidates) {
            f << "prescand|" << pc.name << "|" << pc.party_id << "|" << pc.party_name << "|"
              << pc.poll_pct << "|" << pc.campaign_boost << "|" << (pc.is_incumbent ? 1 : 0) << "\n";
        }
        for (const auto& sp : senate_parties) {
            f << "senate|" << sp.party_id << "|" << sp.party_name << "|" << sp.seats << "|"
              << static_cast<int>(sp.r) << "|" << static_cast<int>(sp.g) << "|" << static_cast<int>(sp.b) << "\n";
        }
        for (const auto& result : presidential_election_history) {
            f << "presresult|" << result.turn << "|" << result.party_id << "|"
              << std::clamp(result.support_permille, 0, 1000) << "|"
              << std::clamp(result.selection_method, 0, 2) << "|" << (result.cohabitation ? 1 : 0) << "\n";
        }
        f << "tstats|" << current_term_stats.term_number << "|" << current_term_stats.bills_passed << "|"
          << current_term_stats.bills_rejected << "|" << current_term_stats.rebels_total << "|"
          << current_term_stats.decrees_issued << "|" << current_term_stats.minister_resignations << "|"
          << current_term_stats.regime_name_pl << "\n";
        for (const auto& pt : past_terms) {
            f << "pterm|" << pt.term_number << "|" << pt.bills_passed << "|"
              << pt.bills_rejected << "|" << pt.rebels_total << "|"
              << pt.decrees_issued << "|" << pt.minister_resignations << "|"
              << pt.regime_name_pl << "\n";
        }
        for (const auto& inq : inquiries) {
            f << "inq|" << inq.id << "|" << inq.title_pl << "|" << inq.target_portfolio << "|"
              << inq.turns_left << "|" << inq.corruption_evidence << "|"
              << (inq.active ? 1 : 0) << "|" << (inq.concluded ? 1 : 0) << "\n";
        }
        for (const auto& bid : banned_party_ids)
            f << "banned|" << bid << "\n";
        for (const auto& sl : cabinet)
            f << "cab|" << sl.key << "|" << sl.party_id << "|" << sl.party_name << "|" << (sl.scandal_active ? 1 : 0)
              << "|" << sl.mp_index << "|" << sl.minister_name << "|" << std::clamp(sl.competence, 0, 100) << "\n";
        for (const auto& el : economy.serialize_lines())
            f << el << "\n";
        for (const auto& p : parties) {
            f << "party|" << p.id << "|" << p.seats << "|" << static_cast<int>(p.status)
              << "|" << static_cast<int>(p.whip) << "|" << p.relationship << "|" << p.whip_authority
              << "|" << (p.is_satellite ? 1 : 0) << "\n";
        }
        for (const auto& b : bills) {
            f << "bill|" << b.policy_id << "|" << static_cast<int>(b.type) << "|" << b.current_slider
              << "|" << b.target_slider << "|" << b.original_impl_turns << "|" << b.pc_spent
              << "|" << (b.staged_draft ? 1 : 0) << "|" << b.proposed_turn
              << "|" << b.amendments_applied << "|" << (b.is_opposition_bill ? 1 : 0)
              << "|" << static_cast<int>(b.gov_stance) << "|" << b.proposer_party_id
              << "|" << b.regime_action_id << "|" << static_cast<int>(b.stage)
              << "|" << (b.urgent_mode ? 1 : 0) << "|" << b.committee_id
              << "|" << (b.filibustered ? 1 : 0)
              << "|" << (b.touches_presidential_office ? 1 : 0)
              << "|" << (b.opp_amendment_bonus ? 1 : 0)
              << "|" << b.gov_pressure_on_pres << "\n";
        }
        for (const auto& rl : regime.serialize_lines()) {
            f << rl << "\n";
        }
        for (const auto& h : history) {
            std::string safe_title = h.title;
            std::string safe_sum = h.summary;
            for (char& c : safe_title) if (c == '|') c = '/';
            for (char& c : safe_sum) if (c == '|') c = '/';
            f << "hist|" << h.turn << "|" << static_cast<int>(h.type) << "|" << static_cast<int>(h.rule)
              << "|" << (h.passed ? 1 : 0) << "|" << h.for_votes << "|" << h.against_votes
              << "|" << h.abstain_votes << "|" << h.rebels << "|" << safe_title << "|" << safe_sum
              << "|" << h.policy_id << "|" << h.previous_slider << "|" << h.target_slider << "\n";
        }
        for (const auto& kv : tracked) {
            const auto& tr = kv.second;
            if (!tr.pending_sejm && tr.committed_active == 0) continue;
            f << "track|" << tr.name << "|" << tr.original_impl_turns << "|" << static_cast<int>(tr.committed_active)
              << "|" << tr.committed_val << "|" << tr.committed_targ << "|" << tr.committed_imp
              << "|" << (tr.pending_sejm ? 1 : 0) << "\n";
        }
        for (const auto& mp : mps) {
            f << "mp|" << mp.index << "|" << mp.party_id << "|" << std::clamp(int(mp.loyalty * 100.0f), 0, 100)
              << "|" << (mp.is_minister ? 1 : 0) << "|" << (mp.last_rebel ? 1 : 0) << "|" << mp.portfolio << "\n";
        }
        f << "rescue|" << static_cast<int>(rescue_state) << "|" << rescue_attempts_left << "\n";
        for (const auto& off : rescue_offers) {
            f << "resoffer|" << off.pc_cost << "|" << off.success_pct << "|" << off.start_stability_penalty
              << "|" << (off.attempted ? 1 : 0) << "|" << (off.failed ? 1 : 0) << "|" << off.ideology_dist
              << "|" << off.label << "\n";
        }
        f << "forming|" << (forming_has_majority ? 1 : 0) << "\n";
        f << "eflow|" << static_cast<int>(election_flow) << "|" << election_flow_entered_turn << "\n";
        f << "veto|" << (pending_exec_veto.active ? 1 : 0) << "|" << pending_exec_veto.bill.policy_id << "\n";
        f << "quorum|" << quorum_pct << "\n";
        f << "boycott|" << opposition_boycott_turns_left << "|" << opposition_boycott_cooldown << "\n";
        f << "v8ext|" << budget_shutdown_turns << "|" << (presidential_runoff_pending ? 1 : 0) << "|"
          << senate_marshal_confidence << "|" << active_senate_committee << "\n";
        std::string safe_pr = protest_reason;
        for (char& ch : safe_pr) if (ch == '|' || ch == '\n' || ch == '\r') ch = ' ';
        f << "v9ext|" << (president_immunity_lifted ? 1 : 0) << "|" << (protest_active ? 1 : 0) << "|"
          << protest_turns << "|" << protest_intensity << "|" << safe_pr << "|" << stabilization_pact_turns << "\n";
        f << "v10ext|" << static_cast<int>(const_ratification_stage) << "|"
          << (const_ratification_touches_pres ? 1 : 0) << "|" << last_custom_event_turn << "\n";
        for (const auto& cl : constitution.serialize_lines())
            f << cl << "\n";
        for (const auto& cl : courts.serialize_lines())
            f << cl << "\n";
        f.flush();
        if (!f) {
            f.close();
            return;
        }
        f.close();
        if (!MoveFileExA(tmp_path.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            return;
        export_json_snapshot();
    }

    void export_json_snapshot() const {
        char tmp[MAX_PATH] = {};
        if (!GetTempPathA(MAX_PATH, tmp)) return;
        std::string dir = std::string(tmp) + "D4GSE";
        CreateDirectoryA(dir.c_str(), nullptr);
        std::string tmp_path = dir + "\\d4gse_state_snapshot.json.tmp";
        std::string dst_path = dir + "\\d4gse_state_snapshot.json";
        std::ofstream f(tmp_path, std::ios::trunc);
        if (!f) return;
        auto esc = [](const std::string& s) {
            std::string out;
            for (char c : s) {
                if (c == '"') out += "\\\"";
                else if (c == '\\') out += "\\\\";
                else if (c == '\n' || c == '\r') out += ' ';
                else out += c;
            }
            return out;
        };
        f << "{\n";
        f << "  \"schema\": 7,\n";
        f << "  \"country\": \"" << esc(country) << "\",\n";
        f << "  \"turn\": " << turn << ",\n";
        f << "  \"campaign_seed\": " << campaign_seed << ",\n";
        f << "  \"total_seats\": " << total_seats << ",\n";
        f << "  \"vacant_seats\": " << vacant_seats << ",\n";
        f << "  \"gov_seats\": " << government_seats() << ",\n";
        f << "  \"gov_status\": " << static_cast<int>(gov_status) << ",\n";
        f << "  \"election_flow\": " << static_cast<int>(election_flow) << ",\n";
        f << "  \"legislative_slots_used\": " << legislative_slots_used << ",\n";
        f << "  \"max_legislative_slots\": " << max_legislative_slots << ",\n";
        f << "  \"regime_id\": \"" << esc(regime.current_regime_id) << "\",\n";
        f << "  \"regime_stability\": " << regime.regime_stability << ",\n";
        f << "  \"parties\": [";
        for (size_t i = 0; i < parties.size(); ++i) {
            if (i > 0) f << ",";
            f << "{\"id\":\"" << esc(parties[i].id) << "\",\"name\":\"" << esc(parties[i].name)
              << "\",\"seats\":" << parties[i].seats << ",\"status\":" << static_cast<int>(parties[i].status)
              << ",\"whip\":" << static_cast<int>(parties[i].whip) << ",\"rel\":" << parties[i].relationship << "}";
        }
        f << "],\n";
        f << "  \"bills\": [";
        for (size_t i = 0; i < bills.size(); ++i) {
            if (i > 0) f << ",";
            f << "{\"id\":\"" << esc(bills[i].policy_id) << "\",\"title\":\"" << esc(bills[i].title)
              << "\",\"stage\":" << static_cast<int>(bills[i].stage) << ",\"urgent\":" << (bills[i].urgent_mode ? "true" : "false") << "}";
        }
        f << "]\n";
        f << "}\n";
        f.close();
        MoveFileExA(tmp_path.c_str(), dst_path.c_str(), MOVEFILE_REPLACE_EXISTING);
    }

    bool try_restore_saved_state(int cur_turn, const std::vector<d4gse::engine::LivePolicy>* live_policies = nullptr) {
        std::string path = state_file_path();
        if (path.empty()) return false;
        std::ifstream f(path);
        if (!f) return false;
        int saved_schema = 2;
        std::string saved_campaign_key;
        uint64_t saved_vote_sig = 0;
        int saved_turn = -1;
        uint32_t saved_seed = 0;
        std::vector<PresidentialElectionRecord> saved_presidential_history;
        std::string saved_president_line;
        bool saved_collapsed = false;
        int saved_rule = 0;
        int saved_failed_gov = 0;
        int saved_terms = 0;
        int saved_pm_cooldown = 0;
        int saved_cfric = 0;
        std::vector<MP> saved_mps;
        RescueState saved_rescue_state = RescueState::IDLE;
        int saved_rescue_attempts = 2;
        std::vector<RescueCoalitionOffer> saved_rescue_offers;
        bool saved_forming = false;
        ElectionFlowState saved_eflow = ElectionFlowState::IDLE;
        int saved_eflow_turn = -1;
        bool saved_veto_active = false;
        std::string saved_veto_policy;
        int saved_quorum = 50;
        int saved_vacant = 0;
        int saved_gov_status = -1;
        int saved_caretaker = 0;
        int saved_opp_turns = 0;
        struct PInfo { int seats; int status; int whip; int rel; float whip_auth; bool is_satellite; };
        std::map<std::string, PInfo> saved_p;
        bool saved_pres_imm_lifted = false;
        bool saved_protest_act = false;
        int saved_protest_turns = 0;
        int saved_protest_int = 0;
        std::string saved_protest_reason;
        int saved_stab_pact = 0;
        int saved_boycott_left = 0;
        int saved_boycott_cd = 0;
        int saved_budget_shut = 0;
        bool saved_runoff = false;
        int saved_sconf = senate_marshal_confidence;
        int saved_scomm = active_senate_committee;
        int saved_const_rat_stage = 0;
        bool saved_const_rat_pres = false;
        int saved_last_ev_turn = -10;
        std::vector<Bill> saved_bills;
        std::vector<PolicyTrack> saved_tracks;
        std::vector<DivisionResult> saved_hist;
        std::vector<SenateSeatShare> saved_senate;
        std::string ln;
        courts.clear();
        while (std::getline(f, ln)) {
            if (!ln.empty() && ln.back() == '\r') ln.pop_back();
            if (ln.rfind("schema=", 0) == 0) saved_schema = std::atoi(ln.c_str() + 7);
            else if (ln.rfind("campaign_key=", 0) == 0) saved_campaign_key = ln.substr(13);
            else if (ln.rfind("vote_sig=", 0) == 0) saved_vote_sig = std::strtoull(ln.c_str() + 9, nullptr, 10);
            else if (ln.rfind("turn=", 0) == 0) saved_turn = std::atoi(ln.c_str() + 5);
            else if (ln.rfind("seed=", 0) == 0) saved_seed = static_cast<uint32_t>(std::strtoul(ln.c_str() + 5, nullptr, 10));
            else if (ln.rfind("gov_status=", 0) == 0) saved_gov_status = std::atoi(ln.c_str() + 11);
            else if (ln.rfind("caretaker_turns=", 0) == 0) saved_caretaker = std::atoi(ln.c_str() + 16);
            else if (ln.rfind("opp_turns=", 0) == 0) saved_opp_turns = std::atoi(ln.c_str() + 10);
            else if (ln.rfind("slots_used=", 0) == 0) legislative_slots_used = std::clamp(std::atoi(ln.c_str() + 11), 0, 10);
            else if (ln.rfind("collapsed=", 0) == 0) saved_collapsed = (std::atoi(ln.c_str() + 10) != 0);
            else if (ln.rfind("rule=", 0) == 0) saved_rule = std::atoi(ln.c_str() + 5);
            else if (ln.rfind("failed_gov=", 0) == 0) saved_failed_gov = std::atoi(ln.c_str() + 11);
            else if (ln.rfind("terms=", 0) == 0) saved_terms = std::atoi(ln.c_str() + 6);
            else if (ln.rfind("pm_cooldown=", 0) == 0) saved_pm_cooldown = std::clamp(std::atoi(ln.c_str() + 12), 0, 1000);
            else if (ln.rfind("cfric=", 0) == 0) saved_cfric = std::atoi(ln.c_str() + 6);
            else if (ln.rfind("party|", 0) == 0) {
                std::stringstream ss(ln);
                std::string tag, pid, a, b, c, d, e, sat;
                std::getline(ss, tag, '|');
                std::getline(ss, pid, '|');
                std::getline(ss, a, '|');
                std::getline(ss, b, '|');
                std::getline(ss, c, '|');
                std::getline(ss, d, '|');
                std::getline(ss, e, '|');
                std::getline(ss, sat, '|');
                int rel = d.empty() ? 50 : std::clamp(std::atoi(d.c_str()), 0, 100);
                float wa = e.empty() ? 0.78f : std::clamp(static_cast<float>(std::atof(e.c_str())), 0.25f, 1.0f);
                bool is_sat = (!sat.empty() && std::atoi(sat.c_str()) != 0);
                if (!pid.empty()) saved_p[pid] = {std::atoi(a.c_str()), std::atoi(b.c_str()), std::atoi(c.c_str()), rel, wa, is_sat};
            } else if (ln.rfind("vacant=", 0) == 0) {
                saved_vacant = std::max(0, std::atoi(ln.c_str() + 7));
            } else if (ln.rfind("pact|", 0) == 0) {
                std::stringstream ss(ln);
                std::string tag, act, pid, pname, tr, bl, br, rc, psat, fprom, jvok, jvtot, sv0, sv1, hd, sd0, sd1, kpin;
                std::getline(ss, tag, '|'); std::getline(ss, act, '|'); std::getline(ss, pid, '|');
                std::getline(ss, pname, '|'); std::getline(ss, tr, '|'); std::getline(ss, bl, '|');
                std::getline(ss, br, '|'); std::getline(ss, rc, '|');
                std::getline(ss, psat, '|'); std::getline(ss, fprom, '|'); std::getline(ss, jvok, '|');
                std::getline(ss, jvtot, '|'); std::getline(ss, sv0, '|'); std::getline(ss, sv1, '|');
                std::getline(ss, hd, '|'); std::getline(ss, sd0, '|'); std::getline(ss, sd1, '|');
                std::getline(ss, kpin, '|');
                coalition_pact.active = (std::atoi(act.c_str()) != 0);
                coalition_pact.partner_party_id = pid;
                coalition_pact.partner_name = pname;
                coalition_pact.turns_remaining = std::max(0, std::atoi(tr.c_str()));
                coalition_pact.bonus_loyalty = std::atoi(bl.c_str());
                coalition_pact.block_resignations = (std::atoi(br.c_str()) != 0);
                coalition_pact.review_countdown = rc.empty() ? 4 : std::clamp(std::atoi(rc.c_str()), 1, 4);
                if (!psat.empty()) coalition_pact.partner_satisfaction = std::clamp(std::atoi(psat.c_str()), 0, 100);
                if (!fprom.empty()) coalition_pact.fulfilled_promises = std::max(0, std::atoi(fprom.c_str()));
                if (!jvok.empty()) coalition_pact.joint_votes_ok = std::max(0, std::atoi(jvok.c_str()));
                if (!jvtot.empty()) coalition_pact.joint_votes_total = std::max(0, std::atoi(jvtot.c_str()));
                if (!sv0.empty()) coalition_pact.swap_variants[0] = std::clamp(std::atoi(sv0.c_str()), 0, 2);
                if (!sv1.empty()) coalition_pact.swap_variants[1] = std::clamp(std::atoi(sv1.c_str()), 0, 2);
                if (!hd.empty()) coalition_pact.hard_demand = hd;
                if (!sd0.empty()) coalition_pact.swappable_demands[0] = sd0;
                if (!sd1.empty()) coalition_pact.swappable_demands[1] = sd1;
                if (!kpin.empty()) coalition_pact.last_kpi_note = kpin;
            } else if (ln.rfind("crat|", 0) == 0) {
                std::stringstream ss(ln);
                std::string tag, st, tp;
                std::getline(ss, tag, '|'); std::getline(ss, st, '|'); std::getline(ss, tp, '|');
                const_ratification_stage = static_cast<ConstRatificationStage>(std::clamp(std::atoi(st.c_str()), 0, 5));
                const_ratification_touches_pres = (std::atoi(tp.c_str()) != 0);
            } else if (ln.rfind("camp|", 0) == 0) {
                std::stringstream ss(ln);
                std::string tag, cs, cm;
                std::getline(ss, tag, '|'); std::getline(ss, cs, '|'); std::getline(ss, cm, '|');
                election_campaign_stage = std::clamp(std::atoi(cs.c_str()), 0, 2);
                election_campaign_momentum = std::clamp(std::strtof(cm.c_str(), nullptr), -0.15f, 0.20f);
            } else if (ln.rfind("headmeta|", 0) == 0) {
                std::stringstream ss(ln);
                std::string tag, pcc, hic, pc, rsn;
                std::getline(ss, tag, '|'); std::getline(ss, pcc, '|'); std::getline(ss, hic, '|');
                std::getline(ss, pc, '|'); std::getline(ss, rsn, '|');
                presidential_campaign_cooldown = std::clamp(std::atoi(pcc.c_str()), 0, 24);
                head_initiative_cooldown = std::clamp(std::atoi(hic.c_str()), 0, 24);
                pardon_cooldown = std::clamp(std::atoi(pc.c_str()), 0, 24);
                last_head_request_reason = rsn;
            } else if (ln.rfind("prescand|", 0) == 0) {
                std::stringstream ss(ln);
                std::string tag, nm, pid, pnm, pl, cb, inc;
                std::getline(ss, tag, '|'); std::getline(ss, nm, '|'); std::getline(ss, pid, '|');
                std::getline(ss, pnm, '|'); std::getline(ss, pl, '|'); std::getline(ss, cb, '|');
                std::getline(ss, inc, '|');
                if (!nm.empty() && presidential_candidates.size() < 6) {
                    PresidentialCandidate c;
                    c.name = nm; c.party_id = pid; c.party_name = pnm;
                    c.poll_pct = std::clamp(std::strtof(pl.c_str(), nullptr), 0.0f, 100.0f);
                    c.campaign_boost = std::clamp(std::strtof(cb.c_str(), nullptr), -20.0f, 30.0f);
                    c.is_incumbent = (std::atoi(inc.c_str()) != 0);
                    presidential_candidates.push_back(std::move(c));
                }
            } else if (ln.rfind("senate|", 0) == 0) {
                std::stringstream ss(ln);
                std::string tag, pid, pnm, st_s, rs, gs, bs;
                std::getline(ss, tag, '|'); std::getline(ss, pid, '|'); std::getline(ss, pnm, '|');
                std::getline(ss, st_s, '|'); std::getline(ss, rs, '|'); std::getline(ss, gs, '|');
                std::getline(ss, bs, '|');
                if (!pid.empty() && saved_senate.size() < 16) {
                    SenateSeatShare sp;
                    sp.party_id = pid; sp.party_name = pnm;
                    sp.seats = std::clamp(std::atoi(st_s.c_str()), 0, 100);
                    sp.r = static_cast<uint8_t>(std::clamp(std::atoi(rs.c_str()), 0, 255));
                    sp.g = static_cast<uint8_t>(std::clamp(std::atoi(gs.c_str()), 0, 255));
                    sp.b = static_cast<uint8_t>(std::clamp(std::atoi(bs.c_str()), 0, 255));
                    saved_senate.push_back(std::move(sp));
                }
            } else if (ln.rfind("presresult|", 0) == 0) {
                std::stringstream ss(ln);
                std::string tag, tn, pid, support, method, coh;
                std::getline(ss, tag, '|'); std::getline(ss, tn, '|'); std::getline(ss, pid, '|');
                std::getline(ss, support, '|'); std::getline(ss, method, '|'); std::getline(ss, coh, '|');
                if (!pid.empty()) {
                    saved_presidential_history.push_back({std::atoi(tn.c_str()), pid,
                        std::clamp(std::atoi(support.c_str()), 0, 1000),
                        std::clamp(std::atoi(method.c_str()), 0, 2), std::atoi(coh.c_str()) != 0});
                    if (saved_presidential_history.size() > 10)
                        saved_presidential_history.erase(saved_presidential_history.begin());
                }
            } else if (ln.rfind("tstats|", 0) == 0) {
                std::stringstream ss(ln);
                std::string tag, tn, bp, br, rt, di, mr, rn;
                std::getline(ss, tag, '|'); std::getline(ss, tn, '|'); std::getline(ss, bp, '|');
                std::getline(ss, br, '|'); std::getline(ss, rt, '|'); std::getline(ss, di, '|');
                std::getline(ss, mr, '|'); std::getline(ss, rn, '|');
                current_term_stats = {std::atoi(tn.c_str()), std::atoi(bp.c_str()), std::atoi(br.c_str()),
                                      std::atoi(rt.c_str()), std::atoi(di.c_str()), std::atoi(mr.c_str()), rn};
            } else if (ln.rfind("pterm|", 0) == 0) {
                std::stringstream ss(ln);
                std::string tag, tn, bp, br, rt, di, mr, rn;
                std::getline(ss, tag, '|'); std::getline(ss, tn, '|'); std::getline(ss, bp, '|');
                std::getline(ss, br, '|'); std::getline(ss, rt, '|'); std::getline(ss, di, '|');
                std::getline(ss, mr, '|'); std::getline(ss, rn, '|');
                past_terms.push_back({std::atoi(tn.c_str()), std::atoi(bp.c_str()), std::atoi(br.c_str()),
                                      std::atoi(rt.c_str()), std::atoi(di.c_str()), std::atoi(mr.c_str()), rn});
            } else if (ln.rfind("inq|", 0) == 0) {
                std::stringstream ss(ln);
                std::string tag, iid, ttl, port, tl, ev, act, conc;
                std::getline(ss, tag, '|'); std::getline(ss, iid, '|'); std::getline(ss, ttl, '|');
                std::getline(ss, port, '|'); std::getline(ss, tl, '|'); std::getline(ss, ev, '|');
                std::getline(ss, act, '|'); std::getline(ss, conc, '|');
                inquiries.push_back({iid, ttl, port, std::atoi(tl.c_str()), std::atoi(ev.c_str()),
                                     std::atoi(act.c_str()) != 0, std::atoi(conc.c_str()) != 0});
            } else if (ln.rfind("bill|", 0) == 0) {
                std::stringstream ss(ln);
                std::string tag, pid, btype, cur_s, targ_s, orig_i, pc_s, staged_s, prop_t, amend_s, opp_s, stance_s, prop_id, reg_id;
                std::string stg_s, urg_s, com_s, fil_s, tpo_s, oab_s, gpp_s;
                std::getline(ss, tag, '|');
                std::getline(ss, pid, '|');
                std::getline(ss, btype, '|');
                std::getline(ss, cur_s, '|');
                std::getline(ss, targ_s, '|');
                std::getline(ss, orig_i, '|');
                std::getline(ss, pc_s, '|');
                std::getline(ss, staged_s, '|');
                std::getline(ss, prop_t, '|');
                std::getline(ss, amend_s, '|');
                std::getline(ss, opp_s, '|');
                std::getline(ss, stance_s, '|');
                std::getline(ss, prop_id, '|');
                std::getline(ss, reg_id, '|');
                std::getline(ss, stg_s, '|');
                std::getline(ss, urg_s, '|');
                std::getline(ss, com_s, '|');
                std::getline(ss, fil_s, '|');
                std::getline(ss, tpo_s, '|');
                std::getline(ss, oab_s, '|');
                std::getline(ss, gpp_s, '|');
                if (!pid.empty()) {
                    Bill b;
                    b.touches_presidential_office = (!tpo_s.empty() && std::atoi(tpo_s.c_str()) != 0);
                    b.opp_amendment_bonus = (!oab_s.empty() && std::atoi(oab_s.c_str()) != 0);
                    b.gov_pressure_on_pres = gpp_s.empty() ? 0 : std::clamp(std::atoi(gpp_s.c_str()), -1, 1);
                    b.policy_id = pid;
                    b.type = static_cast<BillType>(std::clamp(std::atoi(btype.c_str()), 0, 13));
                    b.current_slider = std::strtof(cur_s.c_str(), nullptr);
                    b.target_slider = std::strtof(targ_s.c_str(), nullptr);
                    b.original_impl_turns = std::max(1, std::atoi(orig_i.c_str()));
                    b.pc_spent = std::max(0, std::atoi(pc_s.c_str()));
                    b.staged_draft = (std::atoi(staged_s.c_str()) != 0);
                    b.proposed_turn = prop_t.empty() ? saved_turn : std::atoi(prop_t.c_str());
                    b.amendments_applied = amend_s.empty() ? 0 : std::atoi(amend_s.c_str());
                    b.is_opposition_bill = (!opp_s.empty() && std::atoi(opp_s.c_str()) != 0);
                    if (!stance_s.empty())
                        b.gov_stance = static_cast<VoteChoice>(std::clamp(std::atoi(stance_s.c_str()), 0, 2));
                    b.proposer_party_id = prop_id;
                    b.regime_action_id = reg_id;
                    b.stage = stg_s.empty()
                        ? (b.staged_draft ? BillStage::DRAFT : BillStage::NEGOTIATION)
                        : static_cast<BillStage>(std::clamp(std::atoi(stg_s.c_str()), 0, 6));
                    b.urgent_mode = (!urg_s.empty() && std::atoi(urg_s.c_str()) != 0);
                    b.committee_id = com_s.empty() ? 0 : std::clamp(std::atoi(com_s.c_str()), 0, 4);
                    b.filibustered = (!fil_s.empty() && std::atoi(fil_s.c_str()) != 0);
                    b.bill_id = pid + "-" + std::to_string(b.proposed_turn + 1);
                    auto it_m = meta_db.find(pid);
                    if (it_m != meta_db.end()) {
                        b.department = it_m->second.department;
                        b.ideology = it_m->second.ideology;
                    } else {
                        b.ideology = infer_policy_ideology(pid, "ECONOMY", "");
                    }
                    if (b.type == BillType::REPEAL_POLICY) {
                        for (float& x : b.ideology) x = -x;
                        b.title = "Wycofanie: " + policy_title(pid);
                    } else if (b.type == BillType::AMEND_POLICY) {
                        if (b.target_slider < b.current_slider)
                            for (float& x : b.ideology) x = -x;
                        b.title = "Zmiana: " + policy_title(pid) + " (" +
                                  std::to_string(static_cast<int>(b.current_slider * 100.0f)) + "% -> " +
                                  std::to_string(static_cast<int>(b.target_slider * 100.0f)) + "%)";
                    } else {
                        b.title = "Nowa ustawa: " + policy_title(pid);
                    }
                    saved_bills.push_back(std::move(b));
                }
            } else if (ln.rfind("president|", 0) == 0) {
                saved_president_line = ln;
            } else if (regime.deserialize_line(ln) || economy.deserialize_line(ln)) {
                continue;
            } else if (ln.rfind("player_pid=", 0) == 0) {
                player_party_id = ln.substr(11);
            } else if (ln.rfind("esys=", 0) == 0) {
                electoral_system = static_cast<ElectoralSystem>(std::clamp(std::atoi(ln.substr(5).c_str()), 0, 2));
            } else if (ln.rfind("banned|", 0) == 0) {
                std::string bid = ln.substr(7);
                if (!bid.empty() && std::find(banned_party_ids.begin(), banned_party_ids.end(), bid) == banned_party_ids.end())
                    banned_party_ids.push_back(bid);
            } else if (ln.rfind("cab|", 0) == 0) {
                std::stringstream ss(ln);
                std::string tag, k, pid, pname, sc, mpidx, mname, competence;
                std::getline(ss, tag, '|'); std::getline(ss, k, '|'); std::getline(ss, pid, '|');
                std::getline(ss, pname, '|'); std::getline(ss, sc, '|'); std::getline(ss, mpidx, '|');
                std::getline(ss, mname, '|'); std::getline(ss, competence, '|');
                for (auto& sl : cabinet) {
                    if (sl.key == k && !pid.empty()) {
                        sl.party_id = pid; sl.party_name = pname; sl.scandal_active = (std::atoi(sc.c_str()) != 0);
                        if (!mpidx.empty()) sl.mp_index = std::atoi(mpidx.c_str());
                        if (!mname.empty()) sl.minister_name = mname;
                        if (!competence.empty()) sl.competence = std::clamp(std::atoi(competence.c_str()), 0, 100);
                    }
                }
            } else if (ln.rfind("hist|", 0) == 0) {
                std::stringstream ss(ln);
                std::string tag, ht, htype, hrule, hpass, hf, ha, hab, hreb, htitle, hsum, hpid, hprev, htarg;
                std::getline(ss, tag, '|'); std::getline(ss, ht, '|'); std::getline(ss, htype, '|');
                std::getline(ss, hrule, '|'); std::getline(ss, hpass, '|'); std::getline(ss, hf, '|');
                std::getline(ss, ha, '|'); std::getline(ss, hab, '|'); std::getline(ss, hreb, '|');
                std::getline(ss, htitle, '|'); std::getline(ss, hsum, '|');
                std::getline(ss, hpid, '|'); std::getline(ss, hprev, '|'); std::getline(ss, htarg, '|');
                if (!htitle.empty()) {
                    DivisionResult dr;
                    dr.valid = true;
                    dr.turn = std::atoi(ht.c_str());
                    dr.type = static_cast<BillType>(std::clamp(std::atoi(htype.c_str()), 0, 4));
                    dr.rule = static_cast<MajorityRule>(std::clamp(std::atoi(hrule.c_str()), 0, 3));
                    dr.passed = (std::atoi(hpass.c_str()) != 0);
                    dr.for_votes = std::atoi(hf.c_str());
                    dr.against_votes = std::atoi(ha.c_str());
                    dr.abstain_votes = std::atoi(hab.c_str());
                    dr.rebels = std::atoi(hreb.c_str());
                    dr.title = htitle;
                    dr.summary = hsum;
                    dr.policy_id = hpid;
                    if (!hprev.empty()) dr.previous_slider = std::clamp(std::strtof(hprev.c_str(), nullptr), 0.0f, 1.0f);
                    if (!htarg.empty()) dr.target_slider = std::clamp(std::strtof(htarg.c_str(), nullptr), 0.0f, 1.0f);
                    saved_hist.push_back(std::move(dr));
                }
            } else if (ln.rfind("track|", 0) == 0) {
                std::stringstream ss(ln);
                std::string tag, pid, orig_i, c_act, c_val, c_targ, c_imp, pend;
                std::getline(ss, tag, '|');
                std::getline(ss, pid, '|');
                std::getline(ss, orig_i, '|');
                std::getline(ss, c_act, '|');
                std::getline(ss, c_val, '|');
                std::getline(ss, c_targ, '|');
                std::getline(ss, c_imp, '|');
                std::getline(ss, pend, '|');
                if (!pid.empty()) {
                    PolicyTrack tr;
                    tr.name = pid;
                    tr.original_impl_turns = std::max(1, std::atoi(orig_i.c_str()));
                    tr.committed_active = static_cast<uint8_t>(std::atoi(c_act.c_str()) != 0 ? 1 : 0);
                    tr.committed_val = std::strtof(c_val.c_str(), nullptr);
                    tr.committed_targ = std::strtof(c_targ.c_str(), nullptr);
                    tr.committed_imp = std::strtof(c_imp.c_str(), nullptr);
                    tr.pending_sejm = (std::atoi(pend.c_str()) != 0);
                    saved_tracks.push_back(std::move(tr));
                }
            } else if (ln.rfind("mp|", 0) == 0) {
                std::stringstream ss(ln);
                std::string tag, idx, pid, loy, min_, reb, port;
                std::getline(ss, tag, '|'); std::getline(ss, idx, '|'); std::getline(ss, pid, '|');
                std::getline(ss, loy, '|'); std::getline(ss, min_, '|'); std::getline(ss, reb, '|');
                std::getline(ss, port, '|');
                MP mp;
                mp.index = std::atoi(idx.c_str());
                mp.party_id = pid;
                mp.loyalty = std::clamp(std::atoi(loy.c_str()), 0, 100) / 100.0f;
                mp.is_minister = (std::atoi(min_.c_str()) != 0);
                mp.last_rebel = (std::atoi(reb.c_str()) != 0);
                mp.portfolio = port;
                saved_mps.push_back(std::move(mp));
            } else if (ln.rfind("rescue|", 0) == 0) {
                std::stringstream ss(ln);
                std::string tag, st, att;
                std::getline(ss, tag, '|'); std::getline(ss, st, '|'); std::getline(ss, att, '|');
                saved_rescue_state = static_cast<RescueState>(std::clamp(std::atoi(st.c_str()), 0, 2));
                saved_rescue_attempts = std::max(0, std::atoi(att.c_str()));
            } else if (ln.rfind("resoffer|", 0) == 0) {
                std::stringstream ss(ln);
                std::string tag, pc, succ, stab, att, fail, ideo, lbl;
                std::getline(ss, tag, '|'); std::getline(ss, pc, '|'); std::getline(ss, succ, '|');
                std::getline(ss, stab, '|'); std::getline(ss, att, '|'); std::getline(ss, fail, '|');
                std::getline(ss, ideo, '|'); std::getline(ss, lbl, '|');
                RescueCoalitionOffer off;
                off.pc_cost = std::max(0, std::atoi(pc.c_str()));
                off.success_pct = std::clamp(std::atoi(succ.c_str()), 0, 100);
                off.start_stability_penalty = std::clamp(std::atoi(stab.c_str()), 0, 100);
                off.attempted = (std::atoi(att.c_str()) != 0);
                off.failed = (std::atoi(fail.c_str()) != 0);
                off.ideology_dist = std::strtof(ideo.c_str(), nullptr);
                off.label = lbl;
                saved_rescue_offers.push_back(std::move(off));
            } else if (ln.rfind("forming|", 0) == 0) {
                saved_forming = (std::atoi(ln.substr(8).c_str()) != 0);
            } else if (ln.rfind("eflow|", 0) == 0) {
                std::stringstream ss(ln);
                std::string tag, st, ent;
                std::getline(ss, tag, '|'); std::getline(ss, st, '|'); std::getline(ss, ent, '|');
                saved_eflow = static_cast<ElectionFlowState>(std::clamp(std::atoi(st.c_str()), 0, 4));
                saved_eflow_turn = std::atoi(ent.c_str());
            } else if (ln.rfind("veto|", 0) == 0) {
                std::stringstream ss(ln);
                std::string tag, act, pid;
                std::getline(ss, tag, '|'); std::getline(ss, act, '|'); std::getline(ss, pid, '|');
                saved_veto_active = (std::atoi(act.c_str()) != 0);
                saved_veto_policy = pid;
            } else if (ln.rfind("quorum|", 0) == 0) {
                saved_quorum = std::clamp(std::atoi(ln.substr(7).c_str()), 33, 100);
            } else if (ln.rfind("boycott|", 0) == 0) {
                std::stringstream ss(ln);
                std::string tag, left, cooldown;
                std::getline(ss, tag, '|'); std::getline(ss, left, '|'); std::getline(ss, cooldown, '|');
                saved_boycott_left = std::clamp(std::atoi(left.c_str()), 0, 2);
                saved_boycott_cd = std::clamp(std::atoi(cooldown.c_str()), 0, 5);
            } else if (ln.rfind("v8ext|", 0) == 0) {
                std::stringstream ss(ln);
                std::string tag, shut, runoff, sconf, scomm;
                std::getline(ss, tag, '|'); std::getline(ss, shut, '|');
                std::getline(ss, runoff, '|'); std::getline(ss, sconf, '|'); std::getline(ss, scomm, '|');
                saved_budget_shut = std::max(0, std::atoi(shut.c_str()));
                saved_runoff = (std::atoi(runoff.c_str()) != 0);
                if (!sconf.empty()) saved_sconf = std::clamp(std::atoi(sconf.c_str()), 0, 100);
                if (!scomm.empty()) saved_scomm = std::clamp(std::atoi(scomm.c_str()), 0, 4);
            } else if (ln.rfind("v9ext|", 0) == 0) {
                std::stringstream ss(ln);
                std::string tag, imm, pact, pturns, pint, preason, spact;
                std::getline(ss, tag, '|'); std::getline(ss, imm, '|'); std::getline(ss, pact, '|');
                std::getline(ss, pturns, '|'); std::getline(ss, pint, '|'); std::getline(ss, preason, '|');
                std::getline(ss, spact, '|');
                saved_pres_imm_lifted = (!imm.empty() && std::atoi(imm.c_str()) != 0);
                saved_protest_act = (!pact.empty() && std::atoi(pact.c_str()) != 0);
                saved_protest_turns = std::max(0, std::atoi(pturns.c_str()));
                saved_protest_int = std::clamp(std::atoi(pint.c_str()), 0, 100);
                saved_protest_reason = preason;
                if (!spact.empty()) saved_stab_pact = std::max(0, std::atoi(spact.c_str()));
            } else if (ln.rfind("v10ext|", 0) == 0) {
                std::stringstream ss(ln);
                std::string tag, rstage, rpres, lev;
                std::getline(ss, tag, '|'); std::getline(ss, rstage, '|');
                std::getline(ss, rpres, '|'); std::getline(ss, lev, '|');
                if (!rstage.empty()) saved_const_rat_stage = std::clamp(std::atoi(rstage.c_str()), 0, 5);
                if (!rpres.empty()) saved_const_rat_pres = (std::atoi(rpres.c_str()) != 0);
                if (!lev.empty()) saved_last_ev_turn = std::atoi(lev.c_str());
            } else if (ln.rfind("ca|", 0) == 0 || ln.rfind("rat|", 0) == 0 || ln.rfind("cv|", 0) == 0) {
                constitution.deserialize_line(ln);
            } else if (ln.rfind("judge|", 0) == 0 || ln.rfind("case|", 0) == 0 ||
                       ln.rfind("vhist|", 0) == 0 || ln.rfind("courtseeded|", 0) == 0) {
                courts.deserialize_line(ln);
            }
        }
        // Only restore if continuing a matching save (avoid restoring late-game state onto a fresh turn-0 campaign)
        const std::string expected_key_prefix = normalize_id(country) + "_";
        if (saved_schema != 7 || saved_vote_sig == 0 || saved_vote_sig != party_vote_signature() ||
            saved_campaign_key.rfind(expected_key_prefix, 0) != 0)
            return false;
        if (saved_turn < 0 || cur_turn <= 0 || saved_turn > cur_turn ||
            (cur_turn - saved_turn) > 4 || saved_p.empty())
            return false;
        campaign_seed = saved_seed;
        if (!saved_president_line.empty()) regime.deserialize_line(saved_president_line);
        presidential_election_history = std::move(saved_presidential_history);
        gov_collapsed = saved_collapsed;
        failed_gov_bills = saved_failed_gov;
        terms_served = saved_terms;
        pm_appointment_cooldown_turns_left = saved_pm_cooldown;
        coalition_friction = saved_cfric;
        selected_rule = static_cast<MajorityRule>(std::clamp(saved_rule, 0, 3));
        caretaker_turns_left = std::max(0, saved_caretaker);
        opposition_turns_served = std::max(0, saved_opp_turns);
        bool any_applied = false;
        for (auto& p : parties) {
            auto it = saved_p.find(p.id);
            if (it != saved_p.end()) {
                p.seats = it->second.seats;
                p.status = static_cast<PartyStatus>(std::clamp(it->second.status, 0, 4));
                if (std::find(banned_party_ids.begin(), banned_party_ids.end(), p.id) != banned_party_ids.end()) {
                    p.status = PartyStatus::BANNED;
                    p.seats = 0;
                    if (p.sim_ptr != 0 && std::find(banned_party_ptrs.begin(), banned_party_ptrs.end(), p.sim_ptr) == banned_party_ptrs.end())
                        banned_party_ptrs.push_back(p.sim_ptr);
                }
                p.whip = static_cast<WhipLevel>(std::clamp(it->second.whip, 1, 3));
                p.relationship = it->second.rel;
                p.whip_authority = it->second.whip_auth;
                p.is_satellite = it->second.is_satellite;
                any_applied = true;
            }
        }
        president_immunity_lifted = saved_pres_imm_lifted;
        protest_active = saved_protest_act;
        protest_turns = saved_protest_turns;
        protest_intensity = saved_protest_int;
        protest_reason = saved_protest_reason;
        stabilization_pact_turns = saved_stab_pact;
        opposition_boycott_turns_left = saved_boycott_left;
        opposition_boycott_cooldown = saved_boycott_cd;
        budget_shutdown_turns = saved_budget_shut;
        presidential_runoff_pending = saved_runoff;
        senate_marshal_confidence = saved_sconf;
        active_senate_committee = saved_scomm;
        const_ratification_stage = static_cast<ConstRatificationStage>(saved_const_rat_stage);
        const_ratification_touches_pres = saved_const_rat_pres;
        last_custom_event_turn = saved_last_ev_turn;
        if (any_applied) {
            vacant_seats = saved_vacant;
            int sum = 0;
            for (const auto& p : parties) sum += p.seats;
            if (sum + vacant_seats > 0) total_seats = sum + vacant_seats;
            if (saved_gov_status >= 0 && saved_gov_status <= 5) {
                gov_status = static_cast<GovernmentStatus>(saved_gov_status);
            } else {
                // Migrate schema 2/3 -> 4
                bool has_coal = false;
                for (const auto& p : parties) {
                    if (p.status == PartyStatus::COALITION) { has_coal = true; break; }
                }
                if (has_coal) gov_status = GovernmentStatus::MAJORITY_COALITION;
                else if (government_seats() > total_seats / 2) gov_status = GovernmentStatus::SINGLE_PARTY_MAJORITY;
                else gov_status = GovernmentStatus::MINORITY_GOV;
            }
            rebuild_mps();

            // Restore saved MP data (loyalty, minister, rebel, portfolio)
            for (const auto& sm : saved_mps) {
                if (sm.index >= 0 && sm.index < static_cast<int>(mps.size())) {
                    mps[sm.index].party_id = sm.party_id;
                    mps[sm.index].loyalty = sm.loyalty;
                    mps[sm.index].is_minister = sm.is_minister;
                    mps[sm.index].last_rebel = sm.last_rebel;
                    mps[sm.index].portfolio = sm.portfolio;
                }
            }
            rescue_state = saved_rescue_state;
            rescue_attempts_left = saved_rescue_attempts;
            rescue_offers = std::move(saved_rescue_offers);
            forming_has_majority = saved_forming;
            election_flow = saved_eflow;
            election_flow_entered_turn = saved_eflow_turn;
            pending_exec_veto.active = saved_veto_active;
            pending_exec_veto.bill.policy_id = saved_veto_policy;
            quorum_pct = saved_quorum;
            if (regime.upper_chamber_mode == 0) regime.upper_chamber_mode = 1;
            if (regime.senate_veto_mode == 0) regime.senate_veto_mode = 1;
            apply_constitution_articles(false);
            if (!saved_senate.empty()) {
                int s_sum = 0;
                for (const auto& s : saved_senate) s_sum += s.seats;
                if (s_sum >= 90 && s_sum <= 105) {
                    senate_parties = std::move(saved_senate);
                }
            }
            if (courts.judges.empty()) courts.seed(saved_turn, saved_seed || campaign_seed);

            std::map<std::string, uintptr_t> live_ptrs;
            if (live_policies) {
                for (const auto& lp : *live_policies)
                    live_ptrs[lp.name] = lp.ptr;
            }
            bills.clear();
            bool has_const_bill = false;
            for (auto& b : saved_bills) {
                if (b.type == BillType::NEW_CONSTITUTION) has_const_bill = true;
                auto it = live_ptrs.find(b.policy_id);
                if (it != live_ptrs.end()) b.sim_ptr = it->second;
                bills.push_back(std::move(b));
            }
            if (!has_const_bill &&
                (const_ratification_stage == ConstRatificationStage::SEJM_FIRST ||
                 const_ratification_stage == ConstRatificationStage::SEJM_SECOND)) {
                const_ratification_stage = ConstRatificationStage::NONE;
            }
            for (auto& tr : saved_tracks) {
                auto it = live_ptrs.find(tr.name);
                if (it != live_ptrs.end()) tr.ptr = it->second;
                tracked[tr.name] = tr;
            }
            if (!saved_hist.empty()) {
                history = std::move(saved_hist);
                last_result = history.front();
            }
        }
        return any_applied;
    }

    void init_or_sync_from_game(d4gse::engine::GameBridge& bridge, bool force_reroll_seats = false) {
        load_policy_metadata();
        if (!bridge.is_in_campaign())
            return;
        int cur_turn = bridge.get_turn();
        int cur_election_turns = bridge.get_turns_since_election();
        std::string mname = bridge.get_mission_name();
        if (!mname.empty())
            country = mname;

        bool new_campaign = (!initialized) || (cur_turn == 0 && turn > 1);
        bool election_happened = (last_turns_since_election > 1 && cur_election_turns == 0 && initialized);
        turn = cur_turn;
        last_turns_since_election = cur_election_turns;
        if (turn != last_pc_tick_turn) {
            last_pc_tick_turn = turn;
            float pc_bonus = regime.current_modifiers().pc_per_turn;
            if (pc_bonus != 0.0f)
                bridge.set_pc(bridge.get_pc() + pc_bonus);
        }

        if (new_campaign || force_reroll_seats || election_happened) {
            electoral_system = detect_electoral_system(country);
            auto live_parties = bridge.read_parties_and_voters();
            if (!live_parties.empty()) {
                if (new_campaign) {
                    gov_collapsed = false;
                    bills.clear();
                    history.clear();
                    last_result = {};
                    active_concessions.clear();
                    tracked.clear();
                    recent_resignations = 0;
                    recent_rebels = 0;
                    failed_gov_bills = 0;
                    terms_served = 0;
                    coalition_friction = 0;
                    last_election_outcome = 0;
                    last_player_vote_pct = 0.0f;
                    presidential_election_history.clear();
                    rescue_state = RescueState::IDLE;
                    rescue_offers.clear();
                    rescue_partner_ptr = 0;
                    auto paths = read_paths_ini();
                    {
                        std::string reg_p = (!paths.second.empty() ? paths.second : paths.first) + "\\data\\regimes\\regimes.ini";
                        std::ifstream rf_chk(reg_p);
                        if (!rf_chk && !paths.first.empty())
                            reg_p = paths.first + "\\data\\regimes\\regimes.ini";
                        regime.load_regimes_ini(reg_p);
                    }
                    load_d4gse_phase1_data();
                    std::string p_reg, p_src, p_conf;
                    bool p_upper = false;
                    load_country_preset(country, p_reg, p_upper, p_src, p_conf);
                    regime.country_preset_source = p_src;
                    regime.country_preset_confidence = p_conf;
                    regime.init_for_country(country, p_reg, p_upper);
                    apply_constitution_articles(false);
                    economy.reset();
                    player_party_id.clear();
                    player_party_ptr = 0;
                    banned_party_ids.clear();
                    banned_party_ptrs.clear();
                    vacant_seats = 0;
                    coalition_pact = CoalitionPact{};
                    inquiries.clear();
                    past_terms.clear();
                    current_term_stats = TermStats{};
                    prev_opp_ban_policy_active = false;
                    pending_judicial_block = {};
                    pending_exec_veto = {};
                    inquiries_this_term = 0;
                    seat_reroll_used = false;
                    citizen_signatures = 0;
                    citizen_initiative_ready = false;
                    opposition_boycott_turns_left = 0;
                    opposition_boycott_cooldown = 0;
                    lobby_pressure = 0;
                    regime.president_dissolve_right = false;
                    regime.free_vote_next_bill = false;
                    protest_active = false;
                    protest_turns = 0;
                    protest_intensity = 0;
                    protest_reason.clear();
                    president_immunity_lifted = false;
                    pending_interpellations.clear();
                    stabilization_pact_turns = 0;
                    presidential_campaign_cooldown = 0;
                    head_initiative_cooldown = 0;
                    pardon_cooldown = 0;
                    pm_appointment_cooldown_turns_left = 0;
                    election_campaign_stage = 0;
                    election_campaign_momentum = 0.0f;
                    const_ratification_stage = ConstRatificationStage::NONE;
                    const_ratification_touches_pres = false;
                    last_custom_event_turn = -10;
                    event_history.clear();
                    pledges.clear();
                    pending_event_modal = ActiveEventModal{};
                    active_demand = CoalitionDemand{};
                    last_head_request_reason.clear();
                    status_banner.clear();
                    presidential_candidates.clear();
                    senate_marshal_confidence = 72;
                    active_senate_committee = 0;
                    courts.clear();
                    courts.seed(cur_turn, campaign_seed);
                }
                bool will_try_restore = (new_campaign && !force_reroll_seats && cur_turn > 0);
                d4gse::engine::ElectionOutcomeInfo e_info;
                if (election_happened) {
                    current_term_stats.regime_name_pl = regime.current_def().name_pl;
                    past_terms.push_back(current_term_stats);
                    terms_served++;
                    current_term_stats = TermStats{};
                    current_term_stats.term_number = terms_served + 1;
                    current_term_stats.regime_name_pl = regime.current_def().name_pl;
                    vacant_seats = 0;
                    gov_collapsed = false;
                    failed_gov_bills = 0;
                    coalition_friction = 0;
                    e_info = bridge.read_election_outcome();
                    rescue_state = RescueState::IDLE;
                    rescue_offers.clear();
                    rescue_partner_ptr = 0;
                    // Nie resetujemy ustroju po wyborach — wypracowany ustroj, instytucje i premier pozostaja!
                    inquiries_this_term = 0;
                    seat_reroll_used = false;
                    citizen_initiative_ready = false;
                    opposition_boycott_turns_left = 0;
                    opposition_boycott_cooldown = 0;
                    // 11.7: limit kadencji blokuje start kolejnej kadencji.
                    if (max_terms_reached()) {
                        gov_status = GovernmentStatus::GAME_OVER;
                        status_banner = "LIMIT KADENCJI (" + std::to_string(regime.max_terms) +
                                        "): konstytucja nie pozwala rozpoczac kolejnej kadencji. Koniec gry.";
                    }
                    // SN bada z urzedu wybory kierowane; sama kontrola mediow
                    // nie jest dowodem naruszenia konkretnego glosowania.
                    bool managed_election =
                        regime.current_def().election_mode == d4gse::regime::ElectionMode::ELECTIONS_MANAGED;
                    if (!courts.has_open_case(d4gse::courts::CourtType::SUPREME_COURT,
                                              d4gse::courts::CaseType::ELECTION_VALIDITY) &&
                        managed_election) {
                        courts.open_case(d4gse::courts::CourtType::SUPREME_COURT,
                                         d4gse::courts::CaseType::ELECTION_VALIDITY, cur_turn, -1, -1,
                                         "Wybory parlamentarne t" + std::to_string(cur_turn),
                                         70.0f);
                    }
                }
                bool do_reroll = force_reroll_seats || (new_campaign && !election_happened);
                build_chamber_from_parties(live_parties, cur_turn, do_reroll, !will_try_restore, election_happened, election_happened ? &e_info : nullptr,
                                           new_campaign && !election_happened);
                if (new_campaign || election_happened) {
                    init_cabinet_and_pledges();
                    pm_appointment_cooldown_turns_left = 0;
                }
                if (will_try_restore) {
                    auto live_pols = bridge.read_all_policies();
                    try_restore_saved_state(cur_turn, &live_pols);
                    save_state();
                }
                initialized = true;
            }
        }
        if (courts.judges.empty()) courts.seed(cur_turn, campaign_seed);
    }

    void build_chamber_from_parties(const std::vector<d4gse::engine::LiveParty>& raw_live_parties,
                                    int cur_turn, bool reroll,
                                    bool auto_save = true, bool from_election = false,
                                    const d4gse::engine::ElectionOutcomeInfo* election_info = nullptr,
                                    bool ensure_starting_coalition = false) {
        std::vector<d4gse::engine::LiveParty> live_parties = raw_live_parties;
        bool has_real_d4_ptrs = false;
        for (const auto& lp : raw_live_parties) {
            if (lp.ptr >= 0x10000) { has_real_d4_ptrs = true; break; }
        }
        if (has_real_d4_ptrs && live_parties.size() >= 2 && live_parties.size() < 5) {
            struct ExtraPartyDef {
                const char* name;
                float avg_social;
                float avg_liberal;
                float avg_income;
                int r, g, b;
                float share_of_total;
            };
            static const ExtraPartyDef extra_defs[] = {
                {"Zieloni Ekologiczni",     -0.65f,  0.55f, -0.25f,  46, 175,  96, 0.085f},
                {"Ruch Narodowy",            0.78f, -0.35f,  0.15f, 185,  62,  54, 0.095f},
                {"Unia Wolnosci i Rynku",   -0.25f,  0.75f,  0.65f, 236, 168,  38, 0.080f},
                {"Lewica Socjalna",         -0.55f, -0.50f, -0.65f, 204,  52, 108, 0.090f},
            };
            int32_t sum_members = 0;
            int32_t sum_votes = 0;
            int largest_opp_idx = -1;
            int32_t largest_opp_val = -1;
            for (size_t li = 0; li < live_parties.size(); ++li) {
                const auto& lp = live_parties[li];
                sum_members += std::max(0, lp.members);
                sum_votes += std::max(0, lp.election_votes);
                if (lp.status != 0) {
                    int32_t val = lp.election_votes > 0 ? lp.election_votes : lp.members;
                    if (val > largest_opp_val) {
                        largest_opp_val = val;
                        largest_opp_idx = static_cast<int>(li);
                    }
                }
            }
            const int32_t base_members = std::max(100, sum_members);
            const int32_t base_votes = std::max(0, sum_votes);
            for (const auto& ed : extra_defs) {
                if (live_parties.size() >= 5) break;
                bool clash = false;
                for (const auto& existing : live_parties) {
                    std::string eid = normalize_id(existing.guiname);
                    std::string did = normalize_id(ed.name);
                    if (eid == did) { clash = true; break; }
                    if (existing.voter_sample >= 15) {
                        float d = std::fabs(existing.avg_social - ed.avg_social) +
                                  std::fabs(existing.avg_liberal - ed.avg_liberal);
                        if (d < 0.45f) { clash = true; break; }
                    }
                }
                if (clash) continue;
                int32_t add_m = std::max(10, static_cast<int32_t>(std::lround(base_members * ed.share_of_total)));
                int32_t add_v = (base_votes > 0)
                    ? std::max(5, static_cast<int32_t>(std::lround(base_votes * ed.share_of_total)))
                    : add_m;
                if (largest_opp_idx >= 0) {
                    auto& donor = live_parties[static_cast<size_t>(largest_opp_idx)];
                    if (donor.members > add_m + 10) donor.members -= add_m;
                    if (donor.election_votes > add_v + 10) donor.election_votes -= add_v;
                }
                d4gse::engine::LiveParty ep;
                ep.ptr = 0;
                ep.guiname = ed.name;
                ep.status = 2; // Opposition
                ep.members = add_m;
                ep.election_votes = add_v;
                ep.type = 2;
                ep.r = ed.r;
                ep.g = ed.g;
                ep.b = ed.b;
                ep.avg_social = ed.avg_social;
                ep.avg_liberal = ed.avg_liberal;
                ep.avg_income = ed.avg_income;
                ep.voter_sample = 60;
                live_parties.push_back(std::move(ep));
            }
        }
        total_seats = seats_for_country(country);
        if (campaign_seed == 0 || reroll) {
            uint32_t s = 2166136261u;
            auto fnv = [&](const std::string& str) {
                for (unsigned char ch : str) { s ^= ch; s *= 16777619u; }
            };
            fnv(country);
            for (const auto& lp : live_parties) fnv(lp.guiname);
            s ^= static_cast<uint32_t>(cur_turn * 2654435761u);
            // Same country, turn, and party roster must produce the same chamber.
            // Wall-clock entropy made campaigns and bug reports impossible to reproduce.
            campaign_seed = s ? s : 0x5EED460u;
        }
        auto next_rand = [&]() -> float {
            campaign_seed ^= campaign_seed << 13;
            campaign_seed ^= campaign_seed >> 17;
            campaign_seed ^= campaign_seed << 5;
            return static_cast<float>(campaign_seed & 0xFFFF) / 65535.0f;
        };

        std::vector<std::string> prev_coal_ids;
        for (const auto& op : parties) {
            if (op.status == PartyStatus::COALITION) prev_coal_ids.push_back(op.id);
        }

        std::vector<double> raw_weights(live_parties.size(), 1.0);
        int gov_idx = -1;
        if (!player_party_id.empty()) {
            for (size_t i = 0; i < live_parties.size(); ++i) {
                if (normalize_id(live_parties[i].guiname) == player_party_id ||
                    (player_party_ptr != 0 && live_parties[i].ptr == player_party_ptr)) {
                    gov_idx = static_cast<int>(i);
                    break;
                }
            }
        }
        if (gov_idx < 0) {
            gov_idx = 0;
            for (size_t i = 0; i < live_parties.size(); ++i) {
                if (live_parties[i].status == 0) { gov_idx = static_cast<int>(i); break; }
            }
            if (!live_parties.empty() && player_party_id.empty()) {
                player_party_id = normalize_id(live_parties[gov_idx].guiname);
                player_party_ptr = live_parties[gov_idx].ptr;
            }
        }
        auto is_lp_banned = [&](const d4gse::engine::LiveParty& lp) {
            std::string pid = normalize_id(lp.guiname);
            if (std::find(banned_party_ids.begin(), banned_party_ids.end(), pid) != banned_party_ids.end()) return true;
            if (lp.ptr != 0 && std::find(banned_party_ptrs.begin(), banned_party_ptrs.end(), lp.ptr) != banned_party_ptrs.end()) return true;
            return false;
        };
        if (from_election) {
            // P1.4: Zbierz glosy partii rozlamowych (sim_ptr == 0) przed przeliczeniem mandatow
            double split_votes_bonus = 0.0;
            for (const auto& op : parties) {
                if (op.sim_ptr == 0 && op.last_election_votes > 0)
                    split_votes_bonus += static_cast<double>(op.last_election_votes);
            }
            double old_sum = 0.0;
            for (size_t i = 0; i < live_parties.size(); ++i) {
                if (static_cast<int>(i) != gov_idx && is_lp_banned(live_parties[i])) {
                    raw_weights[i] = 0.0;
                    continue;
                }
                int32_t v = live_parties[i].election_votes > 0 ? live_parties[i].election_votes : live_parties[i].members;
                raw_weights[i] = std::max(0.0, static_cast<double>(v));
                old_sum += raw_weights[i];
            }
            if (split_votes_bonus > 0.0 && !raw_weights.empty()) {
                size_t tgt = static_cast<size_t>(std::max(0, gov_idx));
                raw_weights[tgt] += split_votes_bonus * 0.25;
                old_sum += split_votes_bonus * 0.25;
            }
            // P1.1: Kampania wyborcza (election_campaign_momentum) realnie wplywa na wynik z renormalizacja
            if (std::fabs(election_campaign_momentum) > 1e-4f && old_sum > 0.0) {
                float mult = 1.0f + std::clamp(election_campaign_momentum, -0.15f, 0.20f);
                size_t p_idx = static_cast<size_t>(std::max(0, gov_idx));
                raw_weights[p_idx] *= static_cast<double>(mult);
                double new_sum = 0.0;
                for (double w : raw_weights) new_sum += w;
                if (new_sum > 0.0) {
                    for (double& w : raw_weights) w = w * (old_sum / new_sum);
                }
            }
        } else {
            for (size_t i = 0; i < live_parties.size(); ++i) {
                if (static_cast<int>(i) != gov_idx && is_lp_banned(live_parties[i])) {
                    raw_weights[i] = 0.0;
                    continue;
                }
                double base = live_parties[i].members > 0 ? static_cast<double>(live_parties[i].members) : 180.0;
                raw_weights[i] = reroll ? std::max(40.0, base * (0.78 + 0.44 * next_rand())) : std::max(10.0, base);
            }
        }

        double total_w = 0.0;
        for (double w : raw_weights) total_w += w;
        if (total_w <= 0.0) {
            total_w = static_cast<double>(std::max<size_t>(1, live_parties.size()));
            for (double& w : raw_weights) w = 1.0;
        }

        // Prog wyborczy wg Konstytucji (domyslnie 5%) w systemach proporcjonalnych (D'Hondt / Sainte-Lague)
        double thr = std::clamp(regime.electoral_threshold_pct, 0, 10) / 100.0;
        std::vector<double> eligible_weights = raw_weights;
        if (electoral_system != ElectoralSystem::FPTP && live_parties.size() > 1 && thr > 0.0) {
            bool any_above = false;
            for (size_t i = 0; i < live_parties.size(); ++i) {
                if ((raw_weights[i] / total_w) >= thr) { any_above = true; break; }
            }
            if (any_above) {
                for (size_t i = 0; i < live_parties.size(); ++i) {
                    if ((raw_weights[i] / total_w) < thr) eligible_weights[i] = 0.0;
                }
            }
        }

        // Allocate seats via configured ElectoralSystem
        std::vector<int> alloc(live_parties.size(), 0);
        if (electoral_system == ElectoralSystem::FPTP) {
            static const float kSejmRegIdeo[5][2] = {
                {+0.25f, +0.30f}, {+0.15f, +0.10f}, {-0.25f, -0.20f}, {-0.35f, -0.30f}, {+0.20f, +0.15f}
            };
            const int base_reg = total_seats / 5;
            const int extra_reg = total_seats % 5;
            for (int reg_i = 0; reg_i < 5; ++reg_i) {
                const float reg_loy = static_cast<float>(regime.region_loyalty[static_cast<size_t>(reg_i)]) / 100.0f;
                const int reg_seats = base_reg + (reg_i < extra_reg ? 1 : 0);
                std::vector<double> rw(live_parties.size(), 0.0);
                double wsum = 0.0;
                for (size_t i = 0; i < live_parties.size(); ++i) {
                    if (raw_weights[i] <= 0.0) continue;
                    double share = raw_weights[i] / total_w;
                    float ideo_x = std::clamp(live_parties[i].avg_social, -1.0f, 1.0f);
                    float ideo_y = std::clamp(live_parties[i].avg_liberal, -1.0f, 1.0f);
                    double fit = 1.0 + 0.25 * (ideo_x * kSejmRegIdeo[reg_i][0] + ideo_y * kSejmRegIdeo[reg_i][1]);
                    double gov_m = (live_parties[i].status == 0 || live_parties[i].status == 1)
                                 ? (0.85 + 0.30 * reg_loy) : (1.10 - 0.20 * reg_loy);
                    rw[i] = std::pow(share, 1.22) * std::clamp(fit, 0.70, 1.40) * gov_m;
                    wsum += rw[i];
                }
                int reg_ass = 0;
                std::vector<double> rem(live_parties.size(), 0.0);
                for (size_t i = 0; i < live_parties.size(); ++i) {
                    double exact = (wsum > 0.0) ? (rw[i] / wsum) * reg_seats : 0.0;
                    int whole = static_cast<int>(std::floor(exact));
                    alloc[i] += whole;
                    reg_ass += whole;
                    rem[i] = exact - whole;
                }
                while (reg_ass < reg_seats) {
                    size_t bi = 0;
                    for (size_t i = 1; i < live_parties.size(); ++i) if (rem[i] > rem[bi]) bi = i;
                    alloc[bi]++;
                    rem[bi] = -1.0;
                    reg_ass++;
                }
            }
        } else {
            // D'Hondt (divisor = s + 1) or Sainte-Lague (divisor = 2*s + 1) with 5% threshold
            for (int s = 0; s < total_seats; ++s) {
                size_t best = 0;
                double best_q = -1.0;
                for (size_t i = 0; i < live_parties.size(); ++i) {
                    if (eligible_weights[i] <= 0.0) continue;
                    double div = (electoral_system == ElectoralSystem::SAINTE_LAGUE)
                        ? static_cast<double>(2 * alloc[i] + 1)
                        : static_cast<double>(alloc[i] + 1);
                    double q = eligible_weights[i] / div;
                    if (q > best_q) { best_q = q; best = i; }
                }
                alloc[best]++;
            }
        }

        const std::array<std::array<float, 6>, 5> opp_archetypes = {{
            {-0.65f, -0.35f, -0.30f,  0.60f,  0.65f,  0.70f},
            { 0.75f,  0.60f,  0.65f, -0.45f, -0.55f, -0.35f},
            {-0.50f,  0.70f,  0.20f, -0.25f,  0.50f, -0.20f},
            { 0.35f, -0.50f, -0.15f,  0.75f, -0.20f,  0.65f},
            { 0.20f,  0.30f,  0.80f, -0.30f, -0.15f, -0.10f},
        }};

        parties.clear();
        for (size_t i = 0; i < live_parties.size(); ++i) {
            const auto& lp = live_parties[i];
            Party p;
            p.id = normalize_id(lp.guiname);
            if (p.id.empty()) p.id = "party_" + std::to_string(i);
            p.name = lp.guiname;
            p.sim_ptr = lp.ptr;
            bool banned_now = (static_cast<int>(i) != gov_idx && is_lp_banned(lp));
            p.seats = banned_now ? 0 : alloc[i];
            p.r = std::clamp(lp.r, 30, 245);
            p.g = std::clamp(lp.g, 30, 245);
            p.b = std::clamp(lp.b, 30, 245);
            if (banned_now) {
                p.status = PartyStatus::BANNED;
            } else if (static_cast<int>(i) == gov_idx) {
                p.status = PartyStatus::GOV_LEAD;
            } else if (std::find(prev_coal_ids.begin(), prev_coal_ids.end(), p.id) != prev_coal_ids.end() && p.seats > 0) {
                p.status = PartyStatus::COALITION;
            } else {
                p.status = PartyStatus::OPPOSITION;
            }
            p.whip = WhipLevel::TWO_LINE;
            p.whip_authority = (p.status == PartyStatus::GOV_LEAD) ? 0.80f : 0.72f;
            p.voter_sample = lp.voter_sample;
            p.last_election_votes = lp.election_votes > 0 ? lp.election_votes : lp.members;
            p.relationship = (p.status == PartyStatus::GOV_LEAD) ? 95 : 50;

            if (lp.voter_sample >= 20) {
                p.ideology = {
                    std::clamp(lp.avg_social, -1.0f, 1.0f),
                    std::clamp(lp.avg_liberal, -1.0f, 1.0f),
                    std::clamp((lp.avg_liberal - lp.avg_income) * 0.45f, -1.0f, 1.0f),
                    std::clamp(-lp.avg_liberal * 0.65f, -1.0f, 1.0f),
                    std::clamp(-lp.avg_social * 0.60f + lp.avg_income * 0.35f, -1.0f, 1.0f),
                    std::clamp(-lp.avg_liberal * 0.60f + 0.1f, -1.0f, 1.0f),
                };
            } else {
                p.ideology = opp_archetypes[i % opp_archetypes.size()];
            }
            parties.push_back(std::move(p));
        }

        auto vec_dist = [](const std::array<float, 6>& a, const std::array<float, 6>& b) {
            float s = 0.0f;
            for (int k = 0; k < 6; ++k) { float d = a[k] - b[k]; s += d * d; }
            return std::sqrt(s / 24.0f);
        };
        // Keep the player's starting party in government without fabricating votes or seats.
        // If it lacks a majority, invite the closest viable parties until a majority is reached.
        if (ensure_starting_coalition && gov_idx >= 0 && gov_idx < static_cast<int>(parties.size())) {
            int governing_seats = parties[static_cast<size_t>(gov_idx)].seats;
            std::vector<size_t> partners;
            for (size_t i = 0; i < parties.size(); ++i) {
                if (static_cast<int>(i) == gov_idx || parties[i].status == PartyStatus::BANNED || parties[i].seats <= 0)
                    continue;
                partners.push_back(i);
            }
            std::sort(partners.begin(), partners.end(), [&](size_t a, size_t b) {
                const float da = vec_dist(parties[a].ideology, parties[static_cast<size_t>(gov_idx)].ideology);
                const float db = vec_dist(parties[b].ideology, parties[static_cast<size_t>(gov_idx)].ideology);
                return da == db ? parties[a].id < parties[b].id : da < db;
            });
            for (size_t i : partners) {
                if (governing_seats * 2 > total_seats) break;
                parties[i].status = PartyStatus::COALITION;
                parties[i].relationship = 65;
                governing_seats += parties[i].seats;
            }
        }
        for (size_t i = 0; i < parties.size(); ++i) {
            if (static_cast<int>(i) == gov_idx) continue;
            bool too_similar = vec_dist(parties[i].ideology, parties[gov_idx].ideology) < 0.28f;
            for (size_t j = 0; j < i && !too_similar; ++j)
                if (vec_dist(parties[i].ideology, parties[j].ideology) < 0.22f)
                    too_similar = true;

            if (too_similar) {
                const auto& arch = opp_archetypes[(i + (gov_idx == 0 ? 0 : 1)) % opp_archetypes.size()];
                for (int k = 0; k < 6; ++k) {
                    float opp = -parties[gov_idx].ideology[k];
                    parties[i].ideology[k] = std::clamp(0.45f * opp + 0.55f * arch[k], -0.95f, 0.95f);
                }
            }
        }
        for (auto& p : parties) {
            p.ideology_label = describe_ideology(p.ideology);
            build_factions_for_party(p);
        }

        if (from_election) {
            vacant_seats = 0;
            last_player_vote_pct = static_cast<float>((raw_weights[gov_idx] / total_w) * 100.0);
            std::string coal_names;
            if (election_info) {
                last_election_outcome = election_info->outcome;
                if (election_info->outcome == 2 && election_info->coalition_partner_ptr != 0) {
                    for (auto& p : parties) {
                        if (p.sim_ptr == election_info->coalition_partner_ptr && p.status != PartyStatus::GOV_LEAD) {
                            p.status = PartyStatus::COALITION;
                            coal_names = p.name;
                            coalition_friction = std::max(coalition_friction, 8);
                        }
                    }
                }
            }
            rebuild_mps();
            if (auto_save) save_state();
            char buf[64];
            if (last_player_vote_pct > 0.0f && last_player_vote_pct < 0.05f)
                std::snprintf(buf, sizeof(buf), "<0.1%%");
            else
                std::snprintf(buf, sizeof(buf), "%.1f%%", last_player_vote_pct);
            const int player_seats = (gov_idx >= 0 && gov_idx < static_cast<int>(parties.size()))
                ? parties[static_cast<size_t>(gov_idx)].seats : 0;
            status_banner = std::string("Wynik partii gracza: ") + buf + " poparcia, " +
                std::to_string(player_seats) + "/" + std::to_string(total_seats) + " mandatow";
            if (election_info && election_info->player_votes > 0)
                status_banner += " (" + std::to_string(election_info->player_votes) + " glosow)";
            if (government_seats() != player_seats)
                status_banner += "; caly rzad: " + std::to_string(government_seats()) + "/" +
                    std::to_string(total_seats) + " mandatow";
            if (!coal_names.empty())
                status_banner += " | Koalicja: " + coal_names;
        } else {
            rebuild_mps();
            if (auto_save) save_state();
            status_banner = "Wylosowano sklad Sejmu (" + std::to_string(total_seats) + " mandatow). Rzad: " +
                std::to_string(government_seats()) + "/" + std::to_string(total_seats) + ".";
        }
    }

    static void build_factions_for_party(Party& p) {
        p.factions.clear();
        Faction f1, f2, f3, f4;
        f1.faction_id = p.id + "_core";
        f1.party_id = p.id;
        f1.name = "Trzon Pragmatyczny";
        f1.ideology = p.ideology;
        f1.ideology[4] = std::clamp(p.ideology[4] + 0.12f, -1.0f, 1.0f);
        f1.rebellion_propensity = 0.16f;

        f2.faction_id = p.id + "_soc";
        f2.party_id = p.id;
        f2.name = "Skrzydlo Socjalne";
        f2.ideology = p.ideology;
        f2.ideology[0] = std::clamp(p.ideology[0] + 0.34f, -1.0f, 1.0f);
        f2.ideology[4] = std::clamp(p.ideology[4] - 0.24f, -1.0f, 1.0f);
        f2.rebellion_propensity = 0.38f;

        f3.faction_id = p.id + "_mkt";
        f3.party_id = p.id;
        f3.name = "Skrzydlo Rynkowo-Liberalne";
        f3.ideology = p.ideology;
        f3.ideology[0] = std::clamp(p.ideology[0] - 0.32f, -1.0f, 1.0f);
        f3.ideology[1] = std::clamp(p.ideology[1] + 0.30f, -1.0f, 1.0f);
        f3.ideology[4] = std::clamp(p.ideology[4] + 0.28f, -1.0f, 1.0f);
        f3.rebellion_propensity = 0.38f;

        f4.faction_id = p.id + "_rad";
        f4.party_id = p.id;
        f4.name = (p.ideology[2] >= p.ideology[3]) ? "Skrzydlo Zielono-Progresywne" : "Skrzydlo Ideowo-Narodowe";
        f4.ideology = p.ideology;
        if (p.ideology[2] >= p.ideology[3]) {
            f4.ideology[2] = std::clamp(p.ideology[2] + 0.40f, -1.0f, 1.0f);
            f4.ideology[1] = std::clamp(p.ideology[1] + 0.22f, -1.0f, 1.0f);
        } else {
            f4.ideology[3] = std::clamp(p.ideology[3] + 0.40f, -1.0f, 1.0f);
            f4.ideology[5] = std::clamp(p.ideology[5] + 0.30f, -1.0f, 1.0f);
        }
        f4.rebellion_propensity = 0.50f;

        p.factions.push_back(std::move(f1));
        p.factions.push_back(std::move(f2));
        p.factions.push_back(std::move(f3));
        p.factions.push_back(std::move(f4));
    }

    static std::string describe_ideology(const std::array<float, 6>& v) {
        std::string econ = v[0] >= 0.22f ? "Socjalna" : (v[0] <= -0.22f ? "Wolnorynkowa" : "Centrowa");
        std::string soc = v[1] >= 0.22f ? "Liberalna" : (v[1] <= -0.22f ? "Konserwatywna" : "Umiarkowana");
        std::string extra = v[2] >= 0.45f ? " / Zielona" : (v[3] >= 0.45f ? " / Narodowa" : "");
        return econ + " - " + soc + extra;
    }

    void rebuild_mps() {
        mps.clear();
        static const char* first_names[] = {
            "Jan", "Anna", "Piotr", "Katarzyna", "Tomasz", "Malgorzata", "Michal", "Agnieszka",
            "Krzysztof", "Ewa", "Marek", "Magdalena", "Andrzej", "Barbara", "Pawel", "Zofia",
            "Lukasz", "Natalia", "Grzegorz", "Aleksandra", "Wojciech", "Joanna", "Robert", "Marta"
        };
        static const char* last_names[] = {
            "Kowalski", "Nowak", "Wisniewski", "Wojcik", "Kowalczyk", "Kaminski", "Lewandowski", "Zielinski",
            "Szymanski", "Wozniak", "Dabrowski", "Kozlowski", "Jankowski", "Mazur", "Kwiatkowski", "Krawczyk",
            "Kaczmarek", "Piotrowski", "Grabowski", "Zajac", "Pawlowski", "Michalski", "Krol", "Wieczorek"
        };
        static const char* portfolios[] = {
            "Premier", "Minister Finansow (TAX)", "Minister Gospodarki",
            "Minister Spoleczny", "Minister Spraw Zagranicznych",
            "Minister Transportu", "Minister Spraw Wewnetrznych", "Minister Uslug Publicznych"
        };

        int idx = 0;
        int ministers_left = 8; // premier + siedem resortow
        for (auto& party : parties) {
            if (party.factions.size() < 4) build_factions_for_party(party);
            for (auto& f : party.factions) f.member_count = 0;
            if (party.status == PartyStatus::BANNED) {
                party.seats = 0;
                continue;
            }
            for (int s = 0; s < party.seats; ++s) {
                MP mp;
                mp.index = idx;
                mp.party_id = party.id;
                static const char* regions[] = {
                    "Centrum", "Polnoc", "Poludnie", "Wschod", "Zachod", "Metropolia", "Przemyslowy", "Nadmorski"
                };
                mp.constituency = std::string("Okreg ") + std::to_string((idx % 41) + 1) + " (" + regions[(idx * 3) % 8] + ")";
                mp.name = std::string(first_names[(idx * 7 + party.id.size()) % 24]) + " " +
                          last_names[(idx * 11 + s * 3) % 24];
                int slot = s % 5;
                size_t f_idx = (slot <= 1) ? 0 : static_cast<size_t>(slot - 1);
                const Faction& fac = party.factions[f_idx];
                mp.faction_id = fac.faction_id;
                mp.faction = fac.name;
                party.factions[f_idx].member_count++;
                bool wing_b = (f_idx != 0);
                for (int k = 0; k < 6; ++k) {
                    float jitter = wing_b ? (((s + k) % 2 == 0) ? 0.14f : -0.12f) : ((s % 5 - 2) * 0.04f);
                    mp.ideology[k] = std::clamp(fac.ideology[k] + jitter, -1.0f, 1.0f);
                }
                mp.spectrum_score = -mp.ideology[0] - 0.5f * mp.ideology[1] + mp.ideology[4] + 0.5f * mp.ideology[3];
                mp.loyalty = std::clamp(0.55f + ((idx * 17) % 40) * 0.01f - (wing_b ? 0.12f : 0.0f), 0.30f, 0.96f);
                if ((party.status == PartyStatus::GOV_LEAD || party.status == PartyStatus::COALITION) &&
                    s < 8 && ministers_left > 0) {
                    mp.is_minister = true;
            mp.portfolio = portfolios[8 - ministers_left];
                    ministers_left--;
                }
                mps.push_back(std::move(mp));
                idx++;
            }
        }
        // Sort left-to-right across the chamber hemicycle (Socialists on Left -> Conservatives/Nationalists on Right)
        std::stable_sort(mps.begin(), mps.end(), [](const MP& a, const MP& b) {
            return a.spectrum_score < b.spectrum_score;
        });
        for (int i = 0; i < static_cast<int>(mps.size()); ++i)
            mps[i].index = i;
        courts.tk_seats_limit = std::clamp(regime.const_draft.tribunal_size, 5, 21);
        courts.sn_seats_limit = std::clamp(regime.const_draft.supreme_court_size, 5, 21);
        rebuild_senate_from_parties();
        ensure_head_of_state_assigned();
    }

    void ensure_head_of_state_assigned() {
        if (regime.head_of_state_party_id.empty() && !parties.empty()) {
            const Party* pick = nullptr;
            for (const auto& p : parties) {
                if (p.status == PartyStatus::GOV_LEAD && p.seats > 0) { pick = &p; break; }
            }
            if (!pick) pick = &parties[0];
            regime.head_of_state_party_id = pick->id;
        }
        if (head_of_state_name.empty()) {
            static const char* pres_names[8] = {
                "Marek Kowalski", "Anna Zielinska", "Piotr Nowak", "Katarzyna Wisniewska",
                "Tomasz Kaminski", "Ewa Lewandowska", "Jan Dabrowski", "Zofia Kozlowska"
            };
            static const char* royal_names[4] = {
                "Zygmunt IV", "Katarzyna II", "Fryderyk III", "Jan Kazimierz V"
            };
            uint32_t h = campaign_seed ^ 0x9E3779B9u;
            for (unsigned char c : country) { h ^= c; h *= 16777619u; }
            const bool mon = (regime.current_regime_id == "CONSTITUTIONAL_MONARCHY" ||
                              regime.current_regime_id == "ABSOLUTE_MONARCHY");
            head_of_state_name = mon ? std::string(royal_names[h % 4u]) : std::string(pres_names[h % 8u]);
        }
    }

    void rebuild_senate_from_parties() {
        senate_parties.clear();
        if (parties.empty()) return;
        std::vector<const Party*> elig;
        for (const auto& p : parties) {
            if (p.status != PartyStatus::BANNED && p.seats > 0) elig.push_back(&p);
        }
        if (elig.empty()) return;
        std::sort(elig.begin(), elig.end(), [](const Party* a, const Party* b) { return a->seats > b->seats; });

        std::map<std::string, int> alloc;
        for (const auto* p : elig) alloc[p->id] = 0;

        // Senatorowie z 5 regionow (JOW/FPTP) wg rozmiaru izby wyzszej z presetu kraju
        senate_total_seats = senate_size_for_country(country);
        const bool royal_council = (regime.upper_chamber_mode == 2);
        const int total_reg_seats = royal_council ? (senate_total_seats * 70 / 100) : senate_total_seats;
        const int base_per_reg = total_reg_seats / 5;
        const int extra_reg = total_reg_seats % 5;
        // Kazdy z 5 regionow ma wlasny profil (Centrum/Metropolia, Polnoc, Poludnie, Wschod, Zachod)
        static const float kRegIdeo[5][2] = {
            {+0.25f, +0.30f}, // C: bardziej liberalny/uslugowy
            {+0.15f, +0.10f}, // N: centrowy/morski
            {-0.25f, -0.20f}, // S: bardziej konserwatywny/przemyslowy
            {-0.35f, -0.30f}, // E: tradycyjny/rolniczy
            {+0.20f, +0.15f}  // W: pro-rynkowy/zachodni
        };
        int max_sejm = 1;
        for (const auto* p : elig) max_sejm += p->seats;
        for (int reg_i = 0; reg_i < 5; ++reg_i) {
            const float reg_loy = static_cast<float>(regime.region_loyalty[static_cast<size_t>(reg_i)]) / 100.0f;
            const int reg_seats = base_per_reg + (reg_i < extra_reg ? 1 : 0);
            std::vector<float> reg_w(elig.size(), 0.0f);
            float w_sum = 0.0f;
            for (size_t pi = 0; pi < elig.size(); ++pi) {
                const Party* p = elig[pi];
                float base_share = static_cast<float>(p->seats) / static_cast<float>(max_sejm);
                float ideo_fit = 1.0f + 0.28f * (p->ideology[0] * kRegIdeo[reg_i][0] + p->ideology[1] * kRegIdeo[reg_i][1]);
                float gov_mod = (p->status == PartyStatus::GOV_LEAD || p->status == PartyStatus::COALITION)
                              ? (0.82f + 0.36f * reg_loy) : (1.12f - 0.24f * reg_loy);
                // Lekka premia JOW (wykladnik 1.22 zamiast liniowego winner-take-all)
                float w = std::pow(std::max(0.01f, base_share), 1.22f) * std::clamp(ideo_fit, 0.65f, 1.45f) * gov_mod;
                reg_w[pi] = w;
                w_sum += w;
            }
            // Najwieksza reszta w regionie (proporcjonalny podzial JOW z premia zwyciezcy)
            int assigned = 0;
            std::vector<float> rem(elig.size(), 0.0f);
            for (size_t pi = 0; pi < elig.size(); ++pi) {
                float exact = (w_sum > 0.0f) ? (reg_w[pi] / w_sum) * static_cast<float>(reg_seats) : 0.0f;
                int whole = static_cast<int>(std::floor(exact));
                alloc[elig[pi]->id] += whole;
                assigned += whole;
                rem[pi] = exact - static_cast<float>(whole);
            }
            while (assigned < reg_seats) {
                size_t best_pi = 0;
                for (size_t pi = 1; pi < elig.size(); ++pi) {
                    if (rem[pi] > rem[best_pi]) best_pi = pi;
                }
                alloc[elig[best_pi]->id] += 1;
                rem[best_pi] = -1.0f;
                ++assigned;
            }
        }
        if (royal_council) {
            std::string app_id = !regime.head_of_state_party_id.empty() ? regime.head_of_state_party_id : elig[0]->id;
            if (!alloc.count(app_id)) app_id = elig[0]->id;
            alloc[app_id] += (senate_total_seats - total_reg_seats);
        }
        for (const auto* p : elig) {
            senate_parties.push_back({p->id, p->name, alloc[p->id],
                static_cast<uint8_t>(std::clamp(p->r, 0, 255)),
                static_cast<uint8_t>(std::clamp(p->g, 0, 255)),
                static_cast<uint8_t>(std::clamp(p->b, 0, 255))});
        }
    }

    int senate_gov_seats() const {
        int s = 0;
        for (const auto& sp : senate_parties) {
            for (const auto& p : parties) {
                if (p.id == sp.party_id && (p.status == PartyStatus::GOV_LEAD || p.status == PartyStatus::COALITION)) {
                    s += sp.seats;
                    break;
                }
            }
        }
        return s;
    }

    std::pair<int, int> senate_for_bill(const Bill& b) const {
        int sfor = 0, sagainst = 0;
        for (const auto& sp : senate_parties) {
            const Party* p = nullptr;
            for (const auto& cand : parties) if (cand.id == sp.party_id) { p = &cand; break; }
            if (!p || sp.seats <= 0) continue;
            float align = dot_align(p->ideology, b.ideology);
            bool is_gov = (p->status == PartyStatus::GOV_LEAD || p->status == PartyStatus::COALITION);
            if (is_gov) {
                if (b.gov_stance == VoteChoice::AGAINST) sagainst += sp.seats;
                else if (b.gov_stance == VoteChoice::ABSTAIN) {
                    if (align >= 0.15f) sfor += sp.seats;
                    else if (align <= -0.15f) sagainst += sp.seats;
                } else {
                    sfor += sp.seats;
                }
            } else {
                if (align >= 0.12f) sfor += sp.seats;
                else if (align <= -0.05f || b.type == BillType::BUDGET_BILL) sagainst += sp.seats;
            }
        }
        int bonus_for = 0, reduce_against = 0;
        if (b.gov_stance == VoteChoice::FOR && senate_marshal_confidence >= 70) {
            bonus_for += 3;
            reduce_against += 2;
        }
        const bool comm_match =
            (active_senate_committee == 0 && (b.type == BillType::BUDGET_BILL || b.type == BillType::STRATEGIC_PROJECT)) ||
            (active_senate_committee == 1 && (b.type == BillType::CONSTITUTIONAL_REFORM || b.type == BillType::NEW_CONSTITUTION || b.touches_presidential_office)) ||
            (active_senate_committee == 2 && (b.ideology[5] > 0.20f || b.ideology[4] > 0.20f));
        if (comm_match) {
            bonus_for += 4;
            reduce_against += 3;
        }
        sfor = std::min(senate_total_seats, sfor + bonus_for);
        sagainst = std::max(0, std::min(senate_total_seats - sfor, sagainst - reduce_against));
        return {sfor, sagainst};
    }

    bool senate_amend_bill(int bill_idx, d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (bill_idx < 0 || bill_idx >= static_cast<int>(bills.size())) return false;
        auto& b = bills[static_cast<size_t>(bill_idx)];
        if (b.stage != BillStage::UPPER_HOUSE) {
            out_msg = "Poprawka Senatu dotyczy tylko ustaw czekajacych w Senacie.";
            return false;
        }
        if (bridge.get_pc() < 1.0f) {
            out_msg = "Poprawka w Senacie wymaga 1 PC.";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(1.0f);
        b.amendments_applied++;
        b.opp_amendment_bonus = true;
        b.target_slider = std::clamp(b.target_slider - 0.12f, 0.05f, 1.0f);
        for (float& x : b.ideology) x *= 0.80f;
        b.amendment_note = "Poprawka Senatu (-12%)";
        b.title += " [Popr. Senatu]";
        out_msg = "Senat wprowadzil poprawke kompromisowa (-1 PC, cel " +
                  std::to_string(static_cast<int>(b.target_slider * 100.0f)) + "% -> wieksza szansa w Sejmie).";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool senate_vote_bill(int bill_idx, bool force_reject, std::string& out_msg, bool& out_passed_senate) {
        out_passed_senate = false;
        if (bill_idx < 0 || bill_idx >= static_cast<int>(bills.size())) return false;
        auto& b = bills[static_cast<size_t>(bill_idx)];
        if (b.stage != BillStage::UPPER_HOUSE) {
            out_msg = "Ta ustawa nie znajduje sie w Senacie.";
            return false;
        }
        auto [sfor, sagainst] = senate_for_bill(b);
        if (b.amendments_applied > 0) {
            sfor = std::min(senate_total_seats, sfor + 10);
            sagainst = std::max(0, senate_total_seats - sfor);
        }
        out_passed_senate = !force_reject && (sfor > sagainst);
        if (out_passed_senate) {
            out_msg = "SENAT PRZYJAL USTAWE (" + std::to_string(sfor) + " ZA / " + std::to_string(sagainst) + " PRZECIW)!";
            status_banner = out_msg;
            return true;
        }
        b.stage = BillStage::VOTING;
        b.is_veto_override = true;
        b.title += (regime.senate_veto_mode == 2) ? " [Weto Senatu 3/5]" : " [Weto Senatu]";
        out_msg = "SENAT ODRZUCIL USTAWE (" + std::to_string(sfor) + ":" + std::to_string(sagainst) +
                  ")! Wraca do Sejmu (prog " + std::string(regime.senate_veto_mode == 2 ? "3/5" : "zwykla") + ").";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool step_ai_government_turn(const std::vector<d4gse::engine::LivePolicy>& live_policies,
                                 std::string& out_ai_policy_id, uintptr_t& out_ai_ptr, float& out_ai_targ) {
        out_ai_policy_id.clear();
        out_ai_ptr = 0;
        out_ai_targ = 0.0f;
        const bool ai_rules = (gov_status == GovernmentStatus::OPPOSITION_MODE || gov_status == GovernmentStatus::CARETAKER);
        if (!ai_rules || live_policies.empty() || bills.size() >= 10)
            return false;
        if (economy.budget_turns_left == 0 && !economy.budget_bill_pending) {
            Bill bb;
            bb.bill_id = "AIBUD-" + std::to_string(turn);
            bb.policy_id = "AnnualBudget";
            bb.title = "[Rzad AI] Ustawa Budzetowa";
            bb.department = "ECONOMY";
            bb.type = BillType::BUDGET_BILL;
            bb.proposed_turn = turn;
            bb.stage = BillStage::VOTING;
            bills.push_back(std::move(bb));
            economy.budget_bill_pending = true;
            status_banner = "Rzad AI zglosil projekt Ustawy Budzetowej!";
            return true;
        }
        const Party* ai_pm = nullptr;
        for (const auto& p : parties) {
            if (p.id != player_party_id && p.status != PartyStatus::BANNED && p.seats > 0) {
                if (!ai_pm || p.seats > ai_pm->seats) ai_pm = &p;
            }
        }
        if (!ai_pm) return false;
        // W Trybie Opozycji rzad AI sklada wiecej projektow (do 4-5 w obiegu / 2 na ture)
        int ai_queued = 0;
        for (const auto& b : bills) {
            if (b.bill_id.rfind("AIGOV-", 0) == 0) ai_queued++;
        }
        const int max_to_add = (gov_status == GovernmentStatus::OPPOSITION_MODE)
            ? std::max(0, std::min(2, 5 - ai_queued))
            : (((turn % 2) == 0 && ai_queued < 2) ? 1 : 0);
        if (max_to_add <= 0) return false;

        int added_cnt = 0;
        for (int pass = 0; pass < max_to_add && bills.size() < 12; ++pass) {
            const d4gse::engine::LivePolicy* best_lp = nullptr;
            float best_al = -999.0f;
            for (const auto& lp : live_policies) {
                if (lp.active != 0 || lp.ptr == 0) continue;
                if (is_cheat_policy(lp.name)) continue;
                bool dup = false;
                for (const auto& b : bills) if (b.policy_id == lp.name) { dup = true; break; }
                if (dup) continue;
                auto it_m = meta_db.find(lp.name);
                auto ideo = (it_m != meta_db.end()) ? it_m->second.ideology : infer_policy_ideology(lp.name, "ECONOMY", "");
                float al = dot_align(ai_pm->ideology, ideo);
                if (al > best_al) { best_al = al; best_lp = &lp; }
            }
            if (!best_lp) break;
            Bill gb;
            gb.bill_id = "AIGOV-" + best_lp->name + "-" + std::to_string(turn) + "-" + std::to_string(pass);
            gb.policy_id = best_lp->name;
            gb.title = "[Rzad AI: " + ai_pm->name + "] " + policy_title(best_lp->name);
            gb.department = meta_db.count(best_lp->name) ? meta_db[best_lp->name].department : "ECONOMY";
            gb.type = BillType::NEW_POLICY;
            gb.sim_ptr = best_lp->ptr;
            gb.current_slider = 0.0f;
            gb.target_slider = 0.60f;
            gb.original_impl_turns = std::max(1, best_lp->impl_turns);
            gb.proposed_turn = turn;
            gb.staged_draft = false;
            gb.stage = BillStage::VOTING;
            gb.proposer_party_id = ai_pm->id;
            gb.ideology = meta_db.count(best_lp->name) ? meta_db[best_lp->name].ideology : infer_policy_ideology(best_lp->name, gb.department, "");
            bills.push_back(gb);
            if (added_cnt == 0) {
                out_ai_policy_id = best_lp->name;
                out_ai_ptr = best_lp->ptr;
                out_ai_targ = 0.60f;
            }
            added_cnt++;
            status_banner = "TRYB OPOZYCJI: Rzad AI (" + ai_pm->name + ") zglosil projekt: " + policy_title(best_lp->name);
        }
        return added_cnt > 0;
    }

    std::string leader_of_opposition_label() const {
        if (gov_status == GovernmentStatus::OPPOSITION_MODE)
            return "Lider Opozycji: TY (" + player_party_id + ")";
        const Party* best_opp = nullptr;
        for (const auto& p : parties) {
            if (p.status == PartyStatus::OPPOSITION && p.seats > 0) {
                if (!best_opp || p.seats > best_opp->seats) best_opp = &p;
            }
        }
        if (!best_opp) return "Lider Opozycji: brak (monopol)";
        return "Lider Opozycji: " + best_opp->name + " (" + std::to_string(best_opp->seats) + " mand.)";
    }

    std::string opposition_stance_summary() const {
        if (gov_status == GovernmentStatus::OPPOSITION_MODE)
            return "Tryb Opozycji: zbieraj PC i kontruj projekty rzadu AI.";
        if (protest_active)
            return "Opozycja wspiera protesty uliczne i zada dialogu!";
        if (gov_status == GovernmentStatus::MINORITY_GOV || government_seats() * 2 <= total_seats)
            return "Opozycja zada koalicji albo wotum nieufnosci (rzad mniejszosciowy).";
        if (!bills.empty())
            return "Opozycja szykuje poprawki do ustawy: " + bills[0].title;
        return "Opozycja monitoruje prace rzadu i Sejmu.";
    }

    bool step_ai_opposition_senate() {
        bool acted = false;
        const int opp_sen = senate_total_seats - senate_gov_seats();
        if (regime.upper_chamber_mode > 0 && regime.senate_veto_mode > 0 && opp_sen >= 40) {
            for (auto& b : bills) {
                if (b.stage == BillStage::UPPER_HOUSE && !b.is_opposition_bill && b.amendments_applied == 0) {
                    b.amendments_applied++;
                    b.opp_amendment_bonus = true;
                    b.target_slider = std::clamp(b.target_slider - 0.12f, 0.05f, 1.0f);
                    for (float& x : b.ideology) x *= 0.80f;
                    b.amendment_note = "Popr. Opoz. Senat (-12%)";
                    b.title += " [Popr. Opoz. w Senacie]";
                    status_banner = "OPOZYCJA W SENACIE (" + std::to_string(opp_sen) + " sen.): realna poprawka (-12% celu) do " + b.policy_id + "!";
                    acted = true;
                    break;
                }
            }
        }
        if (regime.current_def().allow_opp_bills && gov_status != GovernmentStatus::OPPOSITION_MODE &&
            gov_status != GovernmentStatus::CARETAKER && opposition_seats_total() > 0 &&
            stabilization_pact_turns <= 0) {
            const bool minority_or_weak = (gov_status == GovernmentStatus::MINORITY_GOV) ||
                                          (government_seats() * 2 <= total_seats) ||
                                          (regime.pm_approval < 32);
            bool has_nc = false;
            for (const auto& b : bills) {
                if (b.type == BillType::NO_CONFIDENCE || b.type == BillType::CONSTRUCTIVE_NO_CONFIDENCE) {
                    has_nc = true;
                    break;
                }
            }
            if (minority_or_weak && !has_nc &&
                (regime.pm_approval < 46 || coalition_friction >= 35 || (gov_status == GovernmentStatus::MINORITY_GOV && (turn % 2 == 0)))) {
                Bill nc;
                nc.bill_id = "OPPNC-" + std::to_string(turn);
                nc.title = "[Wniosek Opozycji] Wotum Nieufnosci wobec Rzadu";
                nc.department = "CONSTITUTION";
                nc.type = BillType::NO_CONFIDENCE;
                nc.proposed_turn = turn;
                nc.staged_draft = false;
                nc.is_opposition_bill = true;
                nc.stage = BillStage::VOTING;
                nc.ideology = {-0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
                bills.push_back(std::move(nc));
                coalition_friction = std::min(100, coalition_friction + 3);
                status_banner = leader_of_opposition_label() + " zlozyl wniosek o ODWOLANIE RZADU (wotum nieufnosci)!";
                acted = true;
            }
        }
        if (pending_interpellations.size() < 3 && opposition_seats_total() > 0) {
            static const char* topics[4] = {
                "Interpelacja: Koszty energii i inflacja",
                "Interpelacja: Stan sluzby zdrowia i kolejek",
                "Interpelacja: Bezpieczenstwo granic i obronnosc",
                "Interpelacja: Finansowanie samorzadow i regionow"
            };
            pending_interpellations.push_back(topics[(turn + pending_interpellations.size()) % 4]);
        }
        return acted;
    }

    std::string sejm_marshal_label() const {
        std::string id = sejm_marshal_party_id.empty() ? player_party_id : sejm_marshal_party_id;
        for (const auto& p : parties) if (p.id == id) return "Marszalek Sejmu: " + p.name;
        return "Marszalek Sejmu: " + (id.empty() ? std::string("Rzadzacy") : id);
    }

    std::string senate_marshal_label() const {
        if (!senate_marshal_party_id.empty()) {
            for (const auto& p : parties) if (p.id == senate_marshal_party_id) return "Marszalek Senatu: " + p.name;
        }
        if (!senate_parties.empty()) return "Marszalek Senatu: " + senate_parties[0].party_name;
        return "Marszalek Senatu: Brak";
    }

    void appoint_marshal(bool for_senate, size_t party_idx) {
        if (party_idx >= parties.size()) return;
        if (for_senate) {
            senate_marshal_party_id = parties[party_idx].id;
            senate_marshal_confidence = 75;
        } else {
            sejm_marshal_party_id = parties[party_idx].id;
        }
        status_banner = std::string(for_senate ? "Powolano Marszalka Senatu: " : "Powolano Marszalka Sejmu: ") + parties[party_idx].name;
    }

    const char* senate_committee_name() const {
        static const char* names[3] = {"Komisja Budzetu i Finansow", "Komisja Konstytucyjna", "Komisja Spraw Zagranicznych"};
        return names[std::clamp(active_senate_committee, 0, 2)];
    }

    void cycle_senate_committee() {
        active_senate_committee = (active_senate_committee + 1) % 3;
        status_banner = std::string("Aktywna komisja Senatu: ") + senate_committee_name();
    }

    void cycle_senate_marshal_party() {
        if (parties.empty()) return;
        size_t cur = 0;
        for (size_t i = 0; i < parties.size(); ++i) {
            if (parties[i].id == senate_marshal_party_id) { cur = i; break; }
        }
        size_t nxt = (cur + 1) % parties.size();
        senate_marshal_party_id = parties[nxt].id;
        senate_marshal_confidence = 75;
        status_banner = "Marszalek Senatu z klubu: " + parties[nxt].name;
        save_state();
    }

    bool vote_senate_marshal_confidence(bool support) {
        if (support) {
            senate_marshal_confidence = std::min(100, senate_marshal_confidence + 8);
            status_banner = "Senat udziela wotum zaufania Marszalkowi (" + std::to_string(senate_marshal_confidence) + "%).";
        } else {
            senate_marshal_confidence = std::max(10, senate_marshal_confidence - 15);
            if (senate_marshal_confidence < 40 && !senate_parties.empty()) {
                senate_marshal_party_id = senate_parties[0].party_id;
                senate_marshal_confidence = 65;
                status_banner = "Wotum nieufnosci wobec Marszalka Senatu! Nowy Marszalek: " + senate_parties[0].party_name;
            } else {
                status_banner = "Krytyka Marszalka Senatu (zaufanie: " + std::to_string(senate_marshal_confidence) + "%).";
            }
        }
        return true;
    }

    bool joint_committee_bill(size_t bill_idx) {
        if (bill_idx >= bills.size()) return false;
        auto& b = bills[bill_idx];
        if (b.stage != BillStage::UPPER_HOUSE && !b.is_veto_override) return false;
        b.stage = BillStage::VOTING;
        b.is_veto_override = false;
        b.amendments_applied++;
        b.target_slider = std::clamp((b.current_slider + b.target_slider) * 0.5f, 0.1f, 0.95f);
        b.title += " [Komisja Wspolna]";
        status_banner = "KOMISJA WSPOLNA SEJMU I SENATU: wypracowano kompromis dla " + b.policy_id + "!";
        return true;
    }

    bool run_media_action(int outlet_idx, int kind) {
        ensure_media_outlets();
        if (outlet_idx < 0 || outlet_idx >= static_cast<int>(media_outlets.size())) return false;
        auto& mo = media_outlets[static_cast<size_t>(outlet_idx)];
        if (kind == 0) {
            mo.reach_pct = std::min(55, mo.reach_pct + 3);
            election_campaign_momentum = std::clamp(election_campaign_momentum + 0.02f, -0.15f, 0.20f);
            status_banner = "MEDIA (" + mo.name_pl + "): Kampania reklamowa (+3% zasiegu, +2% momentum)!";
        } else if (kind == 1) {
            mo.bias = std::clamp(mo.bias + 0.12f, -1.0f, 1.0f);
            regime.regime_legitimacy = std::max(0, regime.regime_legitimacy - 2);
            status_banner = "MEDIA (" + mo.name_pl + "): Presja redakcyjna (przychylnosc wzrosla, -2 leg.).";
        } else {
            election_campaign_momentum = std::clamp(election_campaign_momentum + 0.03f, -0.15f, 0.20f);
            coalition_friction = std::min(100, coalition_friction + 2);
            status_banner = "MEDIA (" + mo.name_pl + "): Kontrolowany przeciek (+3% momentum, +2 tarcia).";
        }
        return true;
    }

    bool appeal_court_case_ui(int case_idx) {
        std::string msg;
        bool ok = courts.appeal_case(case_idx, turn, msg);
        status_banner = msg;
        if (ok) save_state();
        return ok;
    }

    bool submit_court_evidence_ui(int case_idx) {
        std::string msg;
        bool ok = courts.submit_evidence(case_idx, msg);
        status_banner = msg;
        if (ok) save_state();
        return ok;
    }

    bool stage_coalition_commitment_bill() {
        if (!coalition_pact.active) return false;
        if (coalition_pact.policy_commitment_id == "__CABINET_MINISTER__") {
            for (auto& sl : cabinet) {
                if (sl.party_id == "WAKAT" || sl.party_id.empty()) {
                    sl.party_id = coalition_pact.partner_party_id;
                    sl.party_name = coalition_pact.partner_name;
                    sl.minister_name = "Minister " + coalition_pact.partner_name.substr(0, 12);
                    sl.competence = 70;
                    coalition_pact.partner_satisfaction = std::min(100, coalition_pact.partner_satisfaction + 10);
                    coalition_pact.fulfilled_promises++;
                    status_banner = "Spelniono warunek koalicji: przyznano teke partii " + coalition_pact.partner_name + " (+10 satysfakcji)!";
                    save_state();
                    return true;
                }
            }
            // Brak wakatu w gabinecie: zglos ustawe programowa partnera jako alternatywe
        }
        Bill b;
        b.bill_id = "COAL-PROM-" + std::to_string(turn);
        b.policy_id = coalition_pact.policy_commitment_id.empty() ? "PublicServices" : coalition_pact.policy_commitment_id;
        b.title = "[Warunek Koalicji] " + policy_title(b.policy_id);
        b.department = "ECONOMY";
        b.type = BillType::AMEND_POLICY;
        b.proposed_turn = turn;
        b.stage = BillStage::VOTING;
        b.proposer_party_id = coalition_pact.partner_party_id;
        bills.push_back(std::move(b));
        coalition_pact.partner_satisfaction = std::min(100, coalition_pact.partner_satisfaction + 6);
        status_banner = "Zgloszono ustawe z warunku koalicyjnego do Sejmu (+6 satysfakcji)!";
        save_state();
        return true;
    }

    bool diplomatic_sanctions_mission(d4gse::engine::GameBridge* bridge, std::string& out_msg) {
        if (regime.international_sanctions <= 0) {
            out_msg = "Brak aktywnych sankcji miedzynarodowych do zniesienia.";
            status_banner = out_msg;
            return false;
        }
        if (regime.judiciary_mode != 0 && regime.media_freedom_mode != 0) {
            out_msg = "Misja dyplomatyczna wymaga niezawislych sadow (judiciary_mode=0) lub wolnych mediow (media_freedom_mode=0).";
            status_banner = out_msg;
            return false;
        }
        if (bridge && bridge->get_pc() < 4.0f) {
            out_msg = "Misja dyplomatyczna wymaga 4 PC.";
            status_banner = out_msg;
            return false;
        }
        if (bridge) bridge->spend_pc(4.0f);
        regime.international_sanctions = std::max(0, regime.international_sanctions - 12);
        regime.regime_legitimacy = std::min(100, regime.regime_legitimacy + 2);
        courts.pending_neuron_effects.push_back({"ForeignRelations", +0.03f});
        courts.pending_neuron_effects.push_back({"InternationalTrade", +0.02f});
        out_msg = "Misja dyplomatyczna (-4 PC): sankcje -12% (obecnie " + std::to_string(regime.international_sanctions) +
                  "%), +ForeignRelations i +Handel w D4!";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool intervene_currency_fx(d4gse::engine::GameBridge* bridge, std::string& out_msg) {
        if (economy.fx_reserves_mld < 10.0f) {
            out_msg = "Za niskie rezerwy walutowe (<10 mld) na interwencje NBP.";
            status_banner = out_msg;
            return false;
        }
        if (bridge && bridge->get_pc() < 3.0f) {
            out_msg = "Interwencja walutowa wymaga 3 PC.";
            status_banner = out_msg;
            return false;
        }
        if (bridge) bridge->spend_pc(3.0f);
        economy.fx_reserves_mld = std::max(0.0f, economy.fx_reserves_mld - 5.0f);
        courts.pending_neuron_effects.push_back({"Inflation", -0.025f});
        if (economy.active_econ_crisis == d4gse::econ::EconCrisisId::CURRENCY_CRASH) {
            economy.active_econ_crisis = d4gse::econ::EconCrisisId::NONE;
            economy.econ_crisis_turns = 0;
        }
        out_msg = "Interwencja walutowa (-3 PC, -5 mld FX): -Inflacja w D4 i stabilizacja kursu!";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool send_policy_to_tribunal_ui(const std::string& pid) {
        if (pid.empty()) return false;
        std::string art = "Art. 15 i Art. 26 Konstytucji (kontrola norm)";
        std::string low = pid;
        for (auto& ch : low) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        if (low.find("tax") != std::string::npos || low.find("debt") != std::string::npos || low.find("budget") != std::string::npos)
            art = "Art. 216 Konstytucji (finanse publiczne i limit dlugu)";
        else if (low.find("media") != std::string::npos || low.find("press") != std::string::npos || low.find("censor") != std::string::npos)
            art = "Art. 14 i Art. 54 Konstytucji (wolnosc mediow i prasy)";
        else if (low.find("police") != std::string::npos || low.find("court") != std::string::npos || low.find("judic") != std::string::npos)
            art = "Art. 45 i Art. 173 Konstytucji (niezawislosc sadow i prawa obywatelskie)";
        else if (low.find("health") != std::string::npos || low.find("pension") != std::string::npos || low.find("edu") != std::string::npos)
            art = "Art. 67-70 Konstytucji (zabezpieczenie spoleczne i edukacja)";
        courts.open_case(d4gse::courts::CourtType::CONSTITUTIONAL_TRIBUNAL,
            d4gse::courts::CaseType::CONSTITUTIONAL_REVIEW, turn, -1, -1,
            "Kontrola ustawy: " + policy_title(pid), 68.0f, "Wniosek do TK", art);
        courts.docket.back().policy_id = pid;
        status_banner = "Zaskarzono ustawe '" + policy_title(pid) + "' do TK (" + art + ")!";
        save_state();
        return true;
    }

    bool open_state_tribunal_trial_ui(int slot_idx) {
        std::string subj = "Odpowiedzialnosc konstytucyjna Glowy Panstwa";
        int mslot = -1;
        float ev = 62.0f;
        if (slot_idx >= 0 && slot_idx < static_cast<int>(cabinet.size())) {
            const auto& sl = cabinet[static_cast<size_t>(slot_idx)];
            subj = "Trybunal Stanu: " + sl.title_pl + " (" + sl.minister_name + ")";
            mslot = slot_idx;
            ev = sl.scandal_active ? 84.0f : 56.0f;
        }
        courts.open_case(d4gse::courts::CourtType::STATE_TRIBUNAL,
            d4gse::courts::CaseType::MINISTER_TRIAL, turn, -1, mslot, subj, ev,
            "Wniosek Sejmu do TS", "Art. 25 Konstytucji (Trybunal Stanu)");
        status_banner = "Skierowano wniosek do Trybunalu Stanu: " + subj;
        save_state();
        return true;
    }

    bool propose_senate_initiative() {
        if (regime.upper_chamber_mode <= 0 || regime.senate_veto_mode <= 0) return false;
        struct SenInitCand { const char* pid; const char* title; const char* dept; std::array<float, 6> ideo; };
        static const SenInitCand kComm0[4] = {
            {"CitizensParticipatoryBudget", "[Senat: Budzet] Ustawa o Budzecie Obywatelskim", "PUBLICSERVICES", {0.20f, 0.30f, 0.10f, 0.0f, -0.10f, 0.10f}},
            {"SmallBusinessGrants", "[Senat: Budzet] Dotacje dla Malych Firm", "ECONOMY", {-0.25f, 0.35f, 0.0f, 0.10f, 0.30f, 0.0f}},
            {"CleanEnergySubsidies", "[Senat: Budzet] Zielona Transformacja Energetyczna", "ECONOMY", {0.10f, 0.20f, 0.70f, -0.10f, -0.10f, 0.0f}},
            {"PublicTransportSubsidies", "[Senat: Budzet] Rozwoj Kolei i Transportu", "TRANSPORT", {0.25f, 0.10f, 0.45f, 0.0f, -0.15f, 0.05f}}
        };
        static const SenInitCand kComm1[4] = {
            {"FreePressGuarantee", "[Senat: Konst.] Gwarancja Wolnosci Mediow", "PUBLICSERVICES", {0.0f, 0.65f, 0.0f, -0.25f, 0.0f, -0.20f}},
            {"AntiMonopolyCommission", "[Senat: Konst.] Komisja Antymonopolowa", "ECONOMY", {0.20f, 0.20f, 0.0f, 0.0f, 0.15f, 0.25f}},
            {"DigitalPublicAdministration", "[Senat: Konst.] Cyfryzacja Administracji", "PUBLICSERVICES", {0.0f, 0.35f, 0.10f, 0.0f, 0.20f, 0.10f}},
            {"ParliamentaryInquiryTribunal", "[Senat: Konst.] Trybunal Kontroli Parlamentarnej", "LAWANDORDER", {0.05f, 0.45f, 0.0f, -0.10f, 0.10f, 0.30f}}
        };
        static const SenInitCand kComm2[4] = {
            {"ForeignAid", "[Senat: Zagr.] Pomoc Rozwojowa i Dyplomacja", "FOREIGNPOLICY", {0.20f, 0.40f, 0.20f, -0.45f, -0.10f, 0.0f}},
            {"CyberSecurity", "[Senat: Zagr.] Tarcza Cyberbezpieczenstwa", "LAWANDORDER", {0.0f, -0.05f, 0.0f, 0.30f, 0.10f, 0.65f}},
            {"BorderControls", "[Senat: Zagr.] Wzmocnienie Kontroli Granic", "FOREIGNPOLICY", {0.0f, -0.35f, 0.0f, 0.60f, 0.05f, 0.55f}},
            {"BusinessStartupCampaign", "[Senat: Zagr.] Promocja Eksportu i Startupow", "ECONOMY", {-0.20f, 0.40f, 0.0f, 0.10f, 0.35f, 0.0f}}
        };
        const SenInitCand* pool = (active_senate_committee == 1) ? kComm1 : ((active_senate_committee == 2) ? kComm2 : kComm0);
        const SenInitCand* chosen = nullptr;
        for (int i = 0; i < 4; ++i) {
            bool busy = false;
            for (const auto& other : bills) if (other.policy_id == pool[i].pid) { busy = true; break; }
            auto it_tr = tracked.find(pool[i].pid);
            bool already_active = (it_tr != tracked.end() && it_tr->second.committed_active != 0);
            std::string fam_blk, fam_path;
            bool fam_ok = check_policy_family_dependencies(pool[i].pid, pool[i].dept, fam_blk, fam_path);
            if (!busy && !already_active && fam_ok) { chosen = &pool[i]; break; }
        }
        if (!chosen) {
            status_banner = "Inicjatywa Senatu (" + std::string(senate_committee_name()) + "): wszystkie projekty tej komisji sa juz aktywne lub w obradach.";
            return false;
        }
        Bill b;
        b.bill_id = "sen_init_" + std::to_string(turn) + "_" + std::to_string(bills.size() + 1);
        b.policy_id = chosen->pid;
        b.title = chosen->title;
        b.department = chosen->dept;
        b.type = BillType::NEW_POLICY;
        auto it_tr = tracked.find(b.policy_id);
        if (it_tr != tracked.end()) b.sim_ptr = it_tr->second.ptr;
        b.target_slider = 0.72f;
        b.current_slider = 0.0f;
        b.original_impl_turns = std::max(1, policy_base_impl(b.policy_id, 2));
        b.ideology = chosen->ideo;
        b.proposed_turn = turn;
        b.stage = BillStage::VOTING;
        b.proposer_party_id = senate_marshal_party_id.empty() ? player_party_id : senate_marshal_party_id;
        b.proposer_name = std::string("Senat (") + senate_committee_name() + ")";
        bills.push_back(std::move(b));
        senate_marshal_confidence = std::min(100, senate_marshal_confidence + 3);
        status_banner = std::string("INICJATYWA SENATU (") + senate_committee_name() + "): Zgloszono " + chosen->title + "!";
        save_state();
        return true;
    }

    bool break_filibuster(size_t bill_idx) {
        if (bill_idx >= bills.size()) return false;
        bills[bill_idx].filibustered = false;
        if (bills[bill_idx].stage == BillStage::COMMITTEE || bills[bill_idx].stage == BillStage::SCHEDULED)
            bills[bill_idx].stage = BillStage::VOTING;
        status_banner = "MARSZALEK SEJMU: Przerwano blokade (filibuster) -> ustawa skierowana do glosowania!";
        return true;
    }

    bool answer_interpellation(size_t idx, bool accept) {
        if (idx >= pending_interpellations.size()) return false;
        std::string topic = pending_interpellations[idx];
        pending_interpellations.erase(pending_interpellations.begin() + static_cast<ptrdiff_t>(idx));
        if (accept) {
            regime.pm_approval = std::min(100, regime.pm_approval + 3);
            regime.regime_legitimacy = std::min(100, regime.regime_legitimacy + 2);
            status_banner = "ODPOWIEDZ NA INTERPELACJE (" + topic + "): +3% Zaufania PM!";
        } else {
            regime.regime_legitimacy = std::max(5, regime.regime_legitimacy - 2);
            status_banner = "ODRZUCENIE INTERPELACJI (" + topic + "): -2 Legitymizacji.";
        }
        return true;
    }

    std::array<int, 5> senate_region_gov_seats() const {
        std::array<int, 5> out{};
        int total_gov = senate_gov_seats();
        int sum_loy = 0;
        for (int r = 0; r < 5; ++r) sum_loy += std::max(10, regime.region_loyalty[r]);
        int rem = total_gov;
        for (int r = 0; r < 5; ++r) {
            int s = (r == 4) ? rem : std::clamp((total_gov * std::max(10, regime.region_loyalty[r])) / std::max(1, sum_loy), 0, 20);
            s = std::clamp(s, 0, 20);
            out[r] = s;
            rem = std::max(0, rem - s);
        }
        return out;
    }

    bool concede_to_faction(size_t party_idx, size_t faction_idx) {
        if (party_idx >= parties.size()) return false;
        auto& p = parties[party_idx];
        if (faction_idx >= p.factions.size()) return false;
        p.factions[faction_idx].rebellion_propensity = std::max(0.02f, p.factions[faction_idx].rebellion_propensity - 0.10f);
        p.relationship = std::min(100, p.relationship + 5);
        status_banner = "USTEPSTWO DLA FRAKCJI (" + p.factions[faction_idx].name + "): nizsze ryzyko buntu!";
        return true;
    }

    bool discipline_party_mps(size_t party_idx, int op) {
        if (party_idx >= parties.size()) return false;
        auto& p = parties[party_idx];
        if (op == 0) {
            for (auto& f : p.factions) f.rebellion_propensity = std::max(0.02f, f.rebellion_propensity - 0.08f);
            p.whip_authority = std::min(1.0f, p.whip_authority + 0.05f);
            p.relationship = std::max(0, p.relationship - 4);
            status_banner = "KARA DYSCYPLINARNA (" + p.name + "): zawieszono buntownikow (+5% bata).";
        } else {
            for (auto& f : p.factions) f.rebellion_propensity = std::max(0.02f, f.rebellion_propensity - 0.06f);
            p.whip_authority = std::min(1.0f, p.whip_authority + 0.04f);
            p.relationship = std::min(100, p.relationship + 6);
            status_banner = "PREMIA LOJALNOSCIOWA (" + p.name + "): awanse do komisji (+6 relacji).";
        }
        return true;
    }

    int government_seats() const {
        int sum = 0;
        for (const auto& p : parties)
            if (p.status == PartyStatus::GOV_LEAD || p.status == PartyStatus::COALITION)
                sum += p.seats;
        return sum;
    }

    int opposition_seats() const {
        return std::max(0, total_seats - government_seats());
    }

    size_t pending_count() const {
        size_t n = 0;
        for (const auto& b : bills)
            if (!b.staged_draft) n++;
        return n;
    }

    std::string policy_title(const std::string& pid) const {
        auto it = meta_db.find(pid);
        if (it != meta_db.end() && !it->second.guiname.empty())
            return it->second.guiname;
        return pid;
    }

    int policy_base_impl(const std::string& pid, int fallback = 2) const {
        auto it = meta_db.find(pid);
        if (it != meta_db.end() && it->second.base_impl_turns > 0)
            return it->second.base_impl_turns;
        return std::max(1, fallback);
    }

    int policy_cancel_pc(const std::string& pid) const {
        auto it = meta_db.find(pid);
        if (it != meta_db.end()) return it->second.cancel_pc;
        return 8;
    }

    StabilityReport evaluate_stability() const {
        StabilityReport sr;
        int gov = government_seats();
        int tot = std::max(1, total_seats);
        int req = tot / 2 + 1;
        sr.majority_margin = gov - req;
        float base = 65.0f + std::clamp(sr.majority_margin * 0.65f, -35.0f, 25.0f);
        if (sr.majority_margin < 0) {
            base -= 18.0f;
            sr.risks.push_back("Rzad mniejszosciowy (" + std::to_string(gov) + "/" + std::to_string(req) + " potrzebnych)");
        } else if (sr.majority_margin <= 10) {
            sr.risks.push_back("Krucha wiekszosc (zapas tylko " + std::to_string(sr.majority_margin) + " gl.)");
        }
        int coal_cnt = 0;
        for (const auto& p : parties) if (p.status == PartyStatus::COALITION) coal_cnt++;
        if (coal_cnt >= 2) {
            base -= 5.0f * (coal_cnt - 1);
            sr.risks.push_back("Wielo-partyjna koalicja (" + std::to_string(coal_cnt + 1) + " ugrupowan)");
        }
        if (recent_resignations > 0) {
            base -= recent_resignations * 7.0f;
            sr.risks.push_back("Ostatnie dymisje ministrow (" + std::to_string(recent_resignations) + ")");
        }
        if (recent_rebels > 15) {
            base -= 8.0f;
            sr.risks.push_back("Silny bunt w klubach rzadzacych");
        }
        if (failed_gov_bills > 0) {
            base -= std::min(18.0f, failed_gov_bills * 5.0f);
            sr.risks.push_back("Odrzucone projekty rzadowe (" + std::to_string(failed_gov_bills) + ")");
        }
        if (coalition_friction > 0) {
            base -= std::min(30.0f, static_cast<float>(coalition_friction));
            sr.risks.push_back("Tarcia koalicyjne (-" + std::to_string(coalition_friction) + " stab.)");
        }
        if (gov_collapsed) {
            base = 0.0f;
            sr.risks.clear();
            sr.risks.push_back("RZAD UPADL - oczekiwanie na przyspieszone wybory");
        }
        sr.score = std::clamp(static_cast<int>(std::lround(base)), 0, 100);
        if (gov_collapsed) sr.label = "Upadek Rzadu";
        else if (sr.score >= 75) sr.label = "Stabilny";
        else if (sr.score >= 50) sr.label = "Umiarkowanie stabilny";
        else if (sr.score >= 30) sr.label = "Zagrozenie rozlamem";
        else sr.label = "Kryzys rzadowy";
        return sr;
    }

    void stage_or_queue_bill(const d4gse::engine::LivePolicy& lp, BillType type, float old_val, float new_targ, int pc_spent, bool promote_now) {
        auto it_tr = tracked.find(lp.name);
        int orig_impl = (it_tr != tracked.end()) ? it_tr->second.original_impl_turns : policy_base_impl(lp.name, lp.impl_turns);
        if (orig_impl <= 0) orig_impl = 1;

        for (auto& b : bills) {
            if (b.policy_id == lp.name) {
                b.target_slider = new_targ;
                b.pc_spent += pc_spent;
                b.type = type;
                b.sim_ptr = lp.ptr;
                b.staged_draft = !promote_now;
                b.stage = promote_now ? BillStage::VOTING : BillStage::DRAFT;
                if (type == BillType::AMEND_POLICY) {
                    b.title = "Zmiana: " + policy_title(lp.name) + " (" +
                              std::to_string(static_cast<int>(b.current_slider * 100.0f)) + "% -> " +
                              std::to_string(static_cast<int>(new_targ * 100.0f)) + "%)";
                }
                return;
            }
        }
        Bill b;
        b.bill_id = lp.name + "-" + std::to_string(turn + 1);
        b.policy_id = lp.name;
        b.sim_ptr = lp.ptr;
        b.type = type;
        b.current_slider = old_val;
        b.target_slider = new_targ;
        b.old_imp = lp.imp;
        b.original_impl_turns = orig_impl;
        b.pc_spent = pc_spent;
        b.proposed_turn = turn;
        b.staged_draft = !promote_now;
        b.stage = promote_now ? BillStage::VOTING : BillStage::DRAFT;
        auto it_m = meta_db.find(lp.name);
        if (it_m != meta_db.end()) {
            b.department = it_m->second.department;
            b.ideology = it_m->second.ideology;
        } else {
            b.ideology = infer_policy_ideology(lp.name, "ECONOMY", "");
        }
        if (type == BillType::REPEAL_POLICY) {
            for (float& x : b.ideology) x = -x;
            b.title = "Wycofanie: " + policy_title(lp.name);
        } else if (type == BillType::AMEND_POLICY) {
            if (new_targ < old_val)
                for (float& x : b.ideology) x = -x;
            b.title = "Zmiana: " + policy_title(lp.name) + " (" +
                      std::to_string(static_cast<int>(old_val * 100.0f)) + "% -> " +
                      std::to_string(static_cast<int>(new_targ * 100.0f)) + "%)";
        } else {
            b.title = "Nowa ustawa: " + policy_title(lp.name);
        }
        bills.push_back(std::move(b));
    }

    static float dot_align(const std::array<float, 6>& mp, const std::array<float, 6>& bill) {
        float num = 0.0f, den = 0.0f;
        for (int k = 0; k < 6; ++k) {
            num += mp[k] * bill[k];
            den += std::fabs(bill[k]);
        }
        return den > 1e-4f ? std::clamp(num / den, -1.0f, 1.0f) : 0.0f;
    }

    VoteChoice party_line_for_bill(const Party& party, const Bill& bill) const {
        if (bill.type == BillType::NO_CONFIDENCE) {
            return (party.status == PartyStatus::GOV_LEAD || party.status == PartyStatus::COALITION)
                ? VoteChoice::AGAINST : VoteChoice::FOR;
        }
        if (bill.type == BillType::CONFIDENCE) {
            return (party.status == PartyStatus::GOV_LEAD || party.status == PartyStatus::COALITION)
                ? VoteChoice::FOR : VoteChoice::AGAINST;
        }
        float align = dot_align(party.ideology, bill.ideology);
        for (const auto& c : active_concessions) {
            if (c.target_party_id == party.id && c.target_faction_id.empty()) {
                align += (c.type == ConcessionType::POLICY ? 0.42f : 0.30f) * c.value;
            }
        }
        if (party.is_satellite)
            return bill.gov_stance;
        if (party.status == PartyStatus::GOV_LEAD) {
            return bill.gov_stance;
        }
        if (bill.is_opposition_bill && !bill.proposer_party_id.empty() && party.id == bill.proposer_party_id) {
            return VoteChoice::FOR;
        }
        if (party.status == PartyStatus::COALITION) return (align >= -0.42f) ? VoteChoice::FOR : VoteChoice::AGAINST;
        return (align > 0.34f) ? VoteChoice::FOR : VoteChoice::AGAINST;
    }

    struct VetoRiskEstimate {
        int prob_pct = 0;
        std::string reason;
    };

    VetoRiskEstimate estimate_veto_risk(const Bill& bill) const {
        VetoRiskEstimate out;
        if (!regime.executive_veto_active || regime.veto_power == 0) {
            out.prob_pct = 0;
            out.reason = "Weto prezydenckie zniesione.";
            return out;
        }
        if (bill.is_veto_override || bill.touches_presidential_office ||
            bill.type == BillType::NO_CONFIDENCE || bill.type == BillType::CONFIDENCE ||
            bill.type == BillType::CONSTRUCTIVE_NO_CONFIDENCE || bill.type == BillType::SNAP_ELECTION ||
            bill.type == BillType::IMPEACH_PRESIDENT || bill.type == BillType::IMPEACH_PM ||
            bill.type == BillType::NEW_CONSTITUTION ||
            (bill.type == BillType::CONSTITUTIONAL_REFORM && bill.regime_action_id == "REVOKE_PRES_VETO")) {
            out.prob_pct = 0;
            out.reason = "Akt wylaczony z weta Glowy Panstwa.";
            return out;
        }
        if (!regime.head_of_state_party_id.empty() &&
            (bill.proposer_party_id == regime.head_of_state_party_id ||
             bill.bill_id.rfind("PRES-INIT-", 0) == 0)) {
            out.prob_pct = 0;
            out.reason = "Inicjatywa wlasna Glowy Panstwa — brak weta.";
            return out;
        }
        int score = 0;
        std::vector<std::string> reasons;
        const Party* head_p = nullptr;
        for (const auto& p : parties) {
            if (!regime.head_of_state_party_id.empty() && p.id == regime.head_of_state_party_id) {
                head_p = &p;
                break;
            }
        }
        if (head_p) {
            float align = dot_align(head_p->ideology, bill.ideology);
            static const char* kAxisNames[6] = {
                "program gospodarczy", "polityka spoleczno-socjalna", "linia swiatopogladowa",
                "klimat i energia", "doktryna bezpieczenstwa", "polityka zagraniczna"
            };
            int best_axis = -1;
            float worst_prod = -0.18f;
            for (int k = 0; k < 6; ++k) {
                float prod = head_p->ideology[static_cast<size_t>(k)] * bill.ideology[static_cast<size_t>(k)];
                if (prod < worst_prod) {
                    worst_prod = prod;
                    best_axis = k;
                }
            }
            if (align < -0.12f || best_axis >= 0) {
                int add = std::clamp(static_cast<int>(std::lround(std::max(0.12f, -align) * 45.0f)), 10, 45);
                score += add;
                std::string ax_txt = (best_axis >= 0) ? kAxisNames[best_axis] : "ogolna linia programowa";
                reasons.push_back("program partii " + head_p->name + " (" + ax_txt + ", +" + std::to_string(add) + "%)");
            } else if (align > 0.25f && !regime.exec_conflict.cohabitation_active) {
                score -= 14;
                reasons.push_back("zgodnosc z programem " + head_p->name + " (-14%)");
            }
        }
        if (regime.exec_conflict.cohabitation_active && !bill.is_opposition_bill) {
            score += 32;
            reasons.push_back("kohabitacja (+32%)");
        }
        if (regime.exec_conflict.head_vs_sejm >= 25) {
            int add = std::max(1, regime.exec_conflict.head_vs_sejm / 3);
            score += add;
            reasons.push_back("napiecie GP-Sejm (+" + std::to_string(add) + "%)");
        }
        if (bill.is_opposition_bill && !regime.exec_conflict.cohabitation_active) {
            score += 34;
            reasons.push_back("projekt opozycji (+34%)");
        }
        if (bill.type == BillType::BUDGET_BILL && !economy.last_budget_passed) {
            score += 20;
            reasons.push_back("niestabilny budzet (+20%)");
        } else if (bill.type == BillType::CONSTITUTIONAL_REFORM) {
            score += 15;
            reasons.push_back("reforma ustrojowa (+15%)");
        }
        if (regime.veto_power == 2) {
            score += 10;
            reasons.push_back("silne weto (+10%)");
        }
        // Ulepszone AI Prezydenta: kalkulacja arytmetyki Sejmu, poparcia i kryzysow
        const float v_thr = (regime.const_draft.veto_threshold_mode == 1) ? 0.667f : 0.60f;
        const int override_req = static_cast<int>(std::ceil(static_cast<float>(total_seats) * v_thr));
        const bool sejm_can_override = (government_seats() >= override_req);
        const float head_align = head_p ? dot_align(head_p->ideology, bill.ideology) : 0.0f;
        if (sejm_can_override && head_align > -0.25f && regime.exec_conflict.head_vs_sejm < 60) {
            score -= 22;
            reasons.push_back("Sejm ma 3/5 do odrzucenia (-22%)");
        }
        bool has_scandal = false;
        for (const auto& sl : cabinet) if (sl.scandal_active) { has_scandal = true; break; }
        if (has_scandal || regime.revolution_risk >= 60 || economy.active_econ_crisis != d4gse::econ::EconCrisisId::NONE) {
            if (bill.type == BillType::NEW_POLICY || bill.type == BillType::STRATEGIC_PROJECT) {
                score += 18;
                reasons.push_back("kryzys/skandal (+18%)");
            }
        }
        if (!regime.exec_conflict.cohabitation_active && regime.exec_conflict.head_vs_sejm < 50 &&
            regime.pm_approval >= 68 && head_align >= 0.0f) {
            score -= 12;
            reasons.push_back("wysokie poparcie spoleczne (-12%)");
        }
        if (bill.gov_pressure_on_pres < 0) {
            score += 30;
            reasons.push_back("presja rzadu: ZAWETUJ (+30%)");
        } else if (bill.gov_pressure_on_pres > 0) {
            score -= 30;
            reasons.push_back("presja rzadu: PODPISZ (-30%)");
        }
        if (protest_active && protest_intensity >= 45) {
            score += 14;
            reasons.push_back("protesty uliczne (+14%)");
        }
        const bool comm_match =
            (active_senate_committee == 0 && (bill.type == BillType::BUDGET_BILL || bill.type == BillType::STRATEGIC_PROJECT)) ||
            (active_senate_committee == 1 && (bill.type == BillType::CONSTITUTIONAL_REFORM || bill.touches_presidential_office)) ||
            (active_senate_committee == 2 && (bill.ideology[5] > 0.25f || bill.ideology[4] > 0.25f));
        if (comm_match) {
            score -= 10;
            reasons.push_back("opinia Komisji Senatu (-10%)");
        }
        if (stabilization_pact_turns > 0 && !bill.is_opposition_bill) {
            score -= 8;
            reasons.push_back("pakt stabilizacyjny (-8%)");
        }
        out.prob_pct = std::clamp(score, 0, 96);
        if (reasons.empty()) {
            out.reason = "Relacje z Glowa Panstwa zgodne (niskie ryzyko).";
        } else {
            for (size_t i = 0; i < reasons.size(); ++i) {
                if (i > 0) out.reason += ", ";
                out.reason += reasons[i];
            }
        }
        return out;
    }

    std::string build_veto_summary(const Bill& bill, const VetoRiskEstimate& vr, bool player_head) {
        std::string head_label = !head_of_state_name.empty() ? head_of_state_name : "Glowa Panstwa";
        for (const auto& p : parties) {
            if (!regime.head_of_state_party_id.empty() && p.id == regime.head_of_state_party_id) {
                head_label += " (" + p.name + ")";
                break;
            }
        }
        std::string s = player_head
            ? (head_label + " decyduje (ryzyko weta " + std::to_string(vr.prob_pct) + "%): " + vr.reason)
            : ("WETO AI " + head_label + " (" + std::to_string(vr.prob_pct) + "%): " + vr.reason);
        if (!player_head && regime.veto_power != 2) {
            Bill ov_prev = bill;
            ov_prev.is_veto_override = true;
            ov_prev.gov_stance = ov_prev.is_opposition_bill ? VoteChoice::AGAINST : VoteChoice::FOR;
            MajorityRule r = (regime.veto_threshold >= 0.66f) ? MajorityRule::TWO_THIRDS : MajorityRule::THREE_FIFTHS;
            auto pr = execute_vote(ov_prev, r, true);
            s += " | Prognoza Sejmu: " + std::to_string(pr.for_votes) + " ZA / " + std::to_string(pr.against_votes) + " PRZECIW";
        }
        return s;
    }

    DivisionResult execute_vote(const Bill& bill, MajorityRule rule, bool dry_run = false) {
        DivisionResult res;
        res.valid = true;
        res.bill_id = bill.bill_id;
        res.title = bill.title;
        res.type = bill.type;
        res.policy_id = bill.policy_id;
        res.previous_slider = bill.current_slider;
        res.target_slider = bill.target_slider;
        res.rule = rule;
        res.total_seats = total_seats;
        res.turn = turn;

        std::map<std::string, const Party*> pmap;
        std::map<std::string, const Faction*> fmap;
        std::map<std::string, size_t> tally_idx;
        for (const auto& p : parties) {
            pmap[p.id] = &p;
            tally_idx[p.id] = res.party_tallies.size();
            res.party_tallies.push_back({p.id, p.name, p.r, p.g, p.b, 0, 0, 0, 0});
            for (const auto& f : p.factions)
                fmap[f.faction_id] = &f;
        }

        const bool is_confidence_vote = (bill.type == BillType::NO_CONFIDENCE || bill.type == BillType::CONFIDENCE ||
                                         bill.type == BillType::CONSTRUCTIVE_NO_CONFIDENCE);
        const bool is_gov_bill = (!bill.is_opposition_bill && bill.type != BillType::NO_CONFIDENCE &&
                                  bill.type != BillType::CONSTRUCTIVE_NO_CONFIDENCE &&
                                  bill.type != BillType::MINISTER_NO_CONFIDENCE);

        for (auto& mp : mps) {
            auto it = pmap.find(mp.party_id);
            if (it == pmap.end()) continue;
            const Party& party = *it->second;
            if (party.status == PartyStatus::BANNED) continue;
            VoteChoice pline = party_line_for_bill(party, bill);
            float pdir = (pline == VoteChoice::FOR) ? 1.0f : (pline == VoteChoice::AGAINST ? -1.0f : 0.0f);

            float align = dot_align(mp.ideology, bill.ideology);
            if (bill.type == BillType::NO_CONFIDENCE || bill.type == BillType::CONSTRUCTIVE_NO_CONFIDENCE)
                align = (party.status == PartyStatus::GOV_LEAD || party.status == PartyStatus::COALITION) ? -0.65f : 0.65f;
            else if (bill.type == BillType::CONFIDENCE)
                align = (party.status == PartyStatus::GOV_LEAD || party.status == PartyStatus::COALITION) ? 0.65f : -0.65f;
            else if (bill.type == BillType::MINISTER_NO_CONFIDENCE)
                align = (party.status == PartyStatus::GOV_LEAD) ? -0.55f : 0.50f;
            else if (bill.type == BillType::SNAP_ELECTION)
                align = (party.status == PartyStatus::GOV_LEAD) ? 0.45f : 0.55f;

            // Constitutional labour and ownership rules shape only the relevant policy votes.
            if (bill.department == "WELFARE" || bill.department == "PUBLICSERVICES")
                align += static_cast<float>(union_rights - 1) * 0.08f * bill.ideology[0];
            if (bill.department == "ECONOMY" || bill.department == "TAX")
                align += static_cast<float>(ownership_model - 1) * 0.08f * bill.ideology[0];
            if (bill.opp_amendment_bonus && !bill.is_opposition_bill)
                align += (party.status == PartyStatus::OPPOSITION) ? 0.38f : 0.14f;

            // Phase 2 Whip weights (glosowanie tajne znosi bat klubowy!)
            bool relieved = mp.whip_relieved || (party.whip == WhipLevel::ONE_LINE) || bill.secret_ballot ||
                            bill.free_vote || regime.free_vote_next_bill;
            float w_ideo = relieved ? 0.85f : 0.40f;
            float w_whip = relieved ? 0.00f : 0.35f;
            float w_gov  = relieved ? 0.00f : 0.15f;
            float w_fac  = relieved ? 0.15f : 0.10f;

            float whip_mult = (party.whip == WhipLevel::THREE_LINE) ? 1.0f : (party.whip == WhipLevel::TWO_LINE ? 0.55f : 0.0f);
            float reg_whip_bonus = (party.status == PartyStatus::GOV_LEAD || party.status == PartyStatus::COALITION)
                                   ? regime.current_def().whip_bonus : 0.0f;
            if (const auto* doc = regime.current_doctrine()) {
                if (party.status == PartyStatus::GOV_LEAD || party.status == PartyStatus::COALITION)
                    reg_whip_bonus += doc->whip_delta;
            }
            float eff_whip = relieved ? 0.0f : std::clamp(whip_mult * party.whip_authority + (mp.is_minister ? 0.25f : 0.0f) + reg_whip_bonus + (mp_immunity == 0 ? 0.08f : 0.0f), 0.0f, 1.0f);

            // Faction conflict pressure F_conflict & dampeners from active concessions
            float fac_align = 0.0f;
            float f_prop = 0.25f;
            auto fit = fmap.find(mp.faction_id);
            if (fit != fmap.end()) {
                fac_align = dot_align(fit->second->ideology, bill.ideology);
                f_prop = fit->second->rebellion_propensity;
            }
            float f_conflict = ((fac_align * pdir) < 0.0f) ? (std::fabs(fac_align) * f_prop) : 0.0f;

            float conc_util = 0.0f;
            float mp_loyal = mp.loyalty;
            for (const auto& c : active_concessions) {
                bool match = (c.target_party_id == party.id) &&
                             (c.target_faction_id.empty() || c.target_faction_id == mp.faction_id);
                if (!match) continue;
                if (c.type == ConcessionType::WHIP_RELIEF) {
                    relieved = true;
                    eff_whip = 0.0f;
                } else {
                    float boost = (c.type == ConcessionType::POLICY ? 0.35f : (c.type == ConcessionType::MINISTER ? 0.30f : 0.25f)) * c.value;
                    conc_util += boost * (pline == VoteChoice::AGAINST ? 1.0f : 1.0f); // brings reluctant voters toward FOR
                    f_conflict = std::max(0.0f, f_conflict - 0.70f * c.value);
                    mp_loyal = std::min(1.0f, mp_loyal + 0.30f * c.value);
                }
            }

            float g_align = 0.0f;
            if (bill.is_opposition_bill) {
                if (party.status == PartyStatus::GOV_LEAD || party.is_satellite) g_align = pdir * 0.85f;
                else if (party.status == PartyStatus::COALITION) g_align = pdir * 0.45f;
                else g_align = pdir * 0.35f;
            } else if (party.status == PartyStatus::GOV_LEAD || party.status == PartyStatus::COALITION) {
                g_align = (bill.type == BillType::NO_CONFIDENCE) ? -1.5f : (bill.type == BillType::CONFIDENCE ? 1.5f : 0.85f);
            } else {
                g_align = (bill.type == BillType::NO_CONFIDENCE) ? 1.15f : (bill.type == BillType::CONFIDENCE ? -1.15f : -0.30f);
            }

            float loyal_damp = (mp_loyal - 0.5f) * 0.22f * pdir;
            float ft_bonus = (bill.fast_track && (party.status == PartyStatus::GOV_LEAD || party.status == PartyStatus::COALITION)) ? (0.35f * pdir) : 0.0f;
            float pact_bonus = 0.0f;
            if (coalition_pact.active && party.id == coalition_pact.partner_party_id && !is_confidence_vote) {
                if (coalition_pact.partner_satisfaction >= 65) pact_bonus = 0.18f * pdir;
                else if (coalition_pact.partner_satisfaction < 40) pact_bonus = -0.25f * pdir;
            }
            float reg_loy_pen = 0.0f;
            if (!mp.constituency.empty() && (bill.department == "TAX" || bill.type == BillType::BUDGET_BILL)) {
                size_t reg_idx = std::hash<std::string>{}(mp.constituency) % 5u;
                if (regime.region_loyalty[reg_idx] < 40) reg_loy_pen = -0.12f;
            }
            float min_comp_mod = 0.0f;
            if ((party.status == PartyStatus::GOV_LEAD || party.status == PartyStatus::COALITION) && !cabinet.empty()) {
                for (const auto& sl : cabinet) {
                    bool dept_hit = (bill.department == "ECONOMY" && sl.key == "economy") ||
                                    (bill.department == "TAX" && sl.key == "economy") ||
                                    (bill.department == "WELFARE" && (sl.key == "welfare" || sl.key == "health")) ||
                                    (bill.department == "PUBLICSERVICES" && (sl.key == "health" || sl.key == "education")) ||
                                    (bill.department == "LAWANDORDER" && sl.key == "law") ||
                                    (bill.department == "FOREIGNPOLICY" && sl.key == "foreign");
                    if (!dept_hit) continue;
                    if (sl.scandal_active || sl.party_id == "WAKAT" || sl.party_id.empty()) min_comp_mod = -0.14f * pdir;
                    else if (sl.competence >= 70) min_comp_mod = +0.10f * pdir;
                    break;
                }
            }
            float rec_pen = (economy.cycle == d4gse::econ::BusinessCycle::RECESSION &&
                             bill.target_slider > 0.65f &&
                             (bill.department == "ECONOMY" || bill.department == "WELFARE") &&
                             mp.ideology[4] > 0.0f) ? -0.14f : 0.0f;
            float u = (pline == VoteChoice::ABSTAIN)
                ? (0.25f * align)
                : (w_ideo * align + w_whip * eff_whip * pdir + w_gov * g_align - w_fac * f_conflict * pdir + loyal_damp + conc_util + ft_bonus + pact_bonus + reg_loy_pen + min_comp_mod + rec_pen);

            // Obecnosc 94-98% bazowo; ministrowie i kluby z silna dyscyplina czesciej stawiaja sie.
            uint32_t ah = static_cast<uint32_t>(mp.index * 2654435761u ^ (turn * 2246822519u) ^ campaign_seed);
            int absent_chance = 2 + static_cast<int>(ah % 5u); // 2..6%
            if (mp.is_minister) absent_chance = std::max(1, absent_chance - 2);
            if (party.whip == WhipLevel::THREE_LINE) absent_chance = std::max(1, absent_chance - 1);
            if (is_confidence_vote) absent_chance = std::max(1, absent_chance - 1);
            const bool bill_boycott = !is_confidence_vote && party.status == PartyStatus::OPPOSITION &&
                                      !party.is_satellite &&
                                      (bill.type == BillType::CONSTITUTIONAL_REFORM || bill.type == BillType::NEW_CONSTITUTION ||
                                       bill.type == BillType::IMPEACH_PRESIDENT || bill.policy_id == "OppositionPartyBan" ||
                                       bill.policy_id == "StateMediaMonopoly") &&
                                      (dot_align(party.ideology, bill.ideology) < -0.50f && party.relationship < 40);
            const bool boycott_absence = bill_boycott ||
                                         (!is_confidence_vote && party.status == PartyStatus::OPPOSITION &&
                                          opposition_boycott_turns_left > 0);
            bool abs_attendance = boycott_absence || ((ah >> 8) % 100u) < static_cast<uint32_t>(absent_chance);
            VoteChoice choice = VoteChoice::ABSTAIN;
            if (!abs_attendance) {
                if (u > 0.05f) choice = VoteChoice::FOR;
                else if (u < -0.05f) choice = VoteChoice::AGAINST;
                else if (pline != VoteChoice::ABSTAIN) choice = pline;
            }

            // 11.5: opposition_suppression - represje ustroju zamieniaja glosy opozycji we wstrzymanie.
            if (!is_confidence_vote && !abs_attendance && party.status == PartyStatus::OPPOSITION &&
                choice == VoteChoice::AGAINST) {
                float supp = regime.current_def().opposition_suppression;
                if (supp > 0.0f && ((ah >> 16) % 100u) < static_cast<uint32_t>(supp * 100.0f)) {
                    choice = VoteChoice::ABSTAIN;
                }
            }

            // Rzadki bunt sumienia mimo dyscypliny partyjnej (~4% poslow w silnym konflikcie ideologicznym)
            if (!party.is_satellite && !is_confidence_vote && !relieved && !abs_attendance && choice == pline &&
                (f_conflict > 0.30f || mp_loyal < 0.58f)) {
                uint32_t h = static_cast<uint32_t>(mp.index * 2654435761u ^ (turn * 2246822519u));
                for (unsigned char ch : bill.policy_id) { h ^= ch; h *= 16777619u; }
                if ((h % 23u) == 0u) {
                    choice = (pline == VoteChoice::FOR) ? VoteChoice::AGAINST : VoteChoice::FOR;
                }
            }

            // Rebellion calculus: S_rebel = 0.60*Divergence + 0.40*F_pressure - Resistance_loyalty
            float divergence = std::max(0.0f, -(align * pdir));
            float res_loy = 0.5f * mp_loyal + 0.5f * eff_whip + (is_confidence_vote ? 0.30f : 0.0f);
            float s_rebel = 0.60f * divergence + 0.40f * f_conflict - res_loy;
            bool rebel = !relieved && (choice != pline) && (choice != VoteChoice::ABSTAIN) && (s_rebel > 0.05f);

            if (abs_attendance) {
                res.absent_count++;
                if (!dry_run) {
                    mp.last_vote = VoteChoice::ABSTAIN;
                    mp.last_reason = "Nieobecny (frekwencja)";
                    mp.last_rebel = false;
                }
                continue;
            }
            auto& pt = res.party_tallies[tally_idx[party.id]];
            if (choice == VoteChoice::FOR) { res.for_votes++; pt.for_votes++; }
            else if (choice == VoteChoice::AGAINST) { res.against_votes++; pt.against_votes++; }
            else { res.abstain_votes++; pt.abstain_votes++; }
            if (rebel) { res.rebels++; pt.rebels++; }

            if (!dry_run) {
                mp.last_vote = choice;
                mp.last_rebel = rebel;
                mp.last_resigned = false;
                mp.last_utility = u;
                if (abs_attendance)
                    mp.last_reason = "Nieobecny / Wstrzymanie (frekwencja)";
                else if (choice == VoteChoice::ABSTAIN)
                    mp.last_reason = "Wstrzymanie (konflikt sumienia i frakcji)";
                else if (relieved)
                    mp.last_reason = "Glosowanie sumienia (1-liniowa / zwolnienie)";
                else if (rebel)
                    mp.last_reason = "BUNT frakcji (" + mp.faction + ") przeciwko linii partii!";
                else if (conc_util > 0.05f)
                    mp.last_reason = "Poparcie po ustepstwach koalicyjnych";
                else if (party.whip == WhipLevel::THREE_LINE)
                    mp.last_reason = "Dyscyplina 3-liniowa klubu";
                else
                    mp.last_reason = "Zgodnie z linia klubu i frakcji";

                // Collective Cabinet Responsibility: Minister voting AGAINST Gov bill is forced to resign!
                if (mp.is_minister && is_gov_bill && !is_confidence_vote && !relieved &&
                    (party.status == PartyStatus::GOV_LEAD || party.status == PartyStatus::COALITION) &&
                    choice == VoteChoice::AGAINST) {
                    std::string old_p = mp.portfolio;
                    mp.is_minister = false;
                    mp.portfolio.clear();
                    mp.last_resigned = true;
                    mp.last_reason = "DYMISJA MINISTRA (" + old_p + ") za glos PRZECIW!";
                    res.resigned_ministers.push_back(mp.name + " (" + old_p + ")");
                }
            }
        }

        int total_cast = res.for_votes + res.against_votes + res.abstain_votes;
        res.quorum_met = (total_cast * 100) >= (quorum_pct * std::max(1, total_seats));

        bool majority_passed = false;
        const int cast_votes = res.for_votes + res.against_votes;
        if (bill.touches_presidential_office)
            majority_passed = (res.for_votes * 5) >= (cast_votes * 4) && res.for_votes > 0;
        else if (rule == MajorityRule::SIMPLE)
            majority_passed = res.for_votes > res.against_votes;
        else if (rule == MajorityRule::ABS_MAJORITY)
            majority_passed = res.for_votes > (total_seats / 2);
        else if (rule == MajorityRule::TWO_THIRDS)
            majority_passed = (res.for_votes * 3) >= (cast_votes * 2) && res.for_votes > 0;
        else
            majority_passed = (res.for_votes * 5) >= (cast_votes * 3) && res.for_votes > 0;

        res.passed = res.quorum_met && majority_passed;
        if (!dry_run && regime.free_vote_next_bill && !is_confidence_vote)
            regime.free_vote_next_bill = false;

        // B3: Kontrola limitow konstytucyjnych (rowniez w dry_run = true!)
        const auto active_pol_ids = collect_active_policy_ids();
        bool has_debt_brake_pol = (std::find(active_pol_ids.begin(), active_pol_ids.end(), "SovereignDebtAmortizationScheme") != active_pol_ids.end());
        std::string const_block_reason;
        if (!is_confidence_vote && bill.type != BillType::NEW_CONSTITUTION && bill.type != BillType::SNAP_ELECTION) {
            // Kotwica dlugu dotyczy ustaw, ktore zwiekszaja wydatki. Nie blokuje
            // zwyklych polityk, wycofan i nowelizacji obnizajacych wydatki.
            const bool raises_spending =
                (bill.type == BillType::BUDGET_BILL) ||
                ((bill.type == BillType::NEW_POLICY || bill.type == BillType::AMEND_POLICY) &&
                 (bill.department == "ECONOMY" || bill.department == "WELFARE") &&
                 bill.target_slider > 0.85f &&
                 (bill.type != BillType::AMEND_POLICY || bill.target_slider > bill.current_slider + 0.05f));
            if ((regime.debt_limit_mode > 0 || has_debt_brake_pol) && raises_spending) {
                const float max_debt = (regime.debt_limit_mode == 2) ? 0.45f : 0.60f;
                const bool over_limit = economy.d4_debt > (max_debt + 0.005f);
                const bool deficit_brake = has_debt_brake_pol && economy.d4_debt > 0.45f &&
                                           economy.budget_balance_pct < -3.0f;
                if (over_limit || deficit_brake) {
                    res.blocked_by_constitution = true;
                    const int debt_pct = static_cast<int>(std::lround(economy.d4_debt * 100.0f));
                    if (over_limit) {
                        const_block_reason = "BLOKADA KONSTYTUCYJNA: Dlug " + std::to_string(debt_pct) +
                            "% PKB przekracza limit " + std::to_string(static_cast<int>(std::lround(max_debt * 100.0f))) +
                            "% PKB. Ustawa zwieksza wydatki.";
                    } else {
                        const_block_reason = "BLOKADA KOTWICY DLUGU: deficyt < -3% PKB przy dlugu " +
                            std::to_string(debt_pct) + "% PKB. Ustawa zwieksza wydatki.";
                    }
                }
            }
            if (!res.blocked_by_constitution &&
                (bill.policy_id == "StateMediaMonopoly" || bill.policy_id == "PressCensorship") &&
                bill.type != BillType::REPEAL_POLICY && regime.media_pluralism_guard == 1) {
                res.blocked_by_constitution = true;
                const_block_reason = "BLOKADA KONSTYTUCYJNA (Art. 42): Konstytucja chroni pluralizm mediow!";
            }
            if (!res.blocked_by_constitution && bill.policy_id == "OppositionPartyBan" &&
                bill.type != BillType::REPEAL_POLICY &&
                regime.party_ban_clause == 0 && !regime.party_ban_allowed &&
                !regime.current_def().allows_party_ban) {
                res.blocked_by_constitution = true;
                const_block_reason = "BLOKADA KONSTYTUCYJNA: Konstytucja chroni wielopartyjnosc przed banem opozycji!";
            }
        }
        if (bill.type == BillType::NO_CONFIDENCE && regime.coalition_stability_clause) {
            res.blocked_by_constitution = true;
            const_block_reason = "BLOKADA KONSTYTUCYJNA (Art. 49): Wymagane Konstruktywne Wotum Nieufnosci!";
        }
        if (!res.blocked_by_constitution && res.passed && regime.senate_veto_mode == 2 &&
            !is_confidence_vote && bill.type != BillType::NEW_CONSTITUTION &&
            bill.type != BillType::SNAP_ELECTION && !bill.is_veto_override && !bill.touches_presidential_office) {
            const int opp_seats = std::max(0, total_seats - government_seats());
            if ((opp_seats * 2) > total_seats &&
                (res.for_votes * 5) < ((res.for_votes + res.against_votes) * 3)) {
                res.blocked_by_constitution = true;
                const_block_reason = "SENAT ZABLOKOWAL USTAWE (Art. 33: Silny Senat wymaga 3/5 w Sejmie)!";
            }
        }
        if (res.blocked_by_constitution) {
            res.passed = false;
            res.block_reason = const_block_reason;
        }

        // B3b: Kontrola zaleznosci rodzin polityk (prereqs / opposites z policy_families.csv)
        if (!is_confidence_vote && (bill.type == BillType::NEW_POLICY || bill.type == BillType::AMEND_POLICY) && !bill.policy_id.empty()) {
            std::string fam_reason, fam_unlock;
            if (!check_policy_family_dependencies(bill.policy_id, bill.department, fam_reason, fam_unlock)) {
                res.blocked_by_family = true;
                res.passed = false;
                res.family_unlock_path = fam_unlock;
                if (res.block_reason.empty())
                    res.block_reason = fam_reason + (fam_unlock.empty() ? "" : (" | " + fam_unlock));
            }
        }

        // B3: Kontrola TK (rowniez w dry_run = true!)
        std::string jud_block_reason;
        if (res.passed && !is_confidence_vote) {
            float pass_ratio = static_cast<float>(res.for_votes) / std::max(1, res.for_votes + res.against_votes);
            if (regime.judiciary_blocks_regular_bill(bill.policy_id, pass_ratio, active_pol_ids, jud_block_reason)) {
                res.blocked_by_judiciary = true;
                res.passed = false;
                if (res.block_reason.empty()) res.block_reason = jud_block_reason;
                if (!dry_run) {
                    pending_judicial_block.active = true;
                    pending_judicial_block.bill_title = bill.title;
                    pending_judicial_block.policy_id = bill.policy_id;
                    pending_judicial_block.bill_type = bill.type;
                    pending_judicial_block.sim_ptr = bill.sim_ptr;
                    pending_judicial_block.target_slider = bill.target_slider;
                    pending_judicial_block.orig_impl_turns = std::max(1, bill.original_impl_turns);
                    pending_judicial_block.pc_spent = bill.pc_spent;
                    pending_judicial_block.reason = jud_block_reason;
                }
            }
        }

        // B3: Ryzyko weta Glowy Panstwa z uzasadnieniem i wyliczonym %
        // Zmiany dotyczace urzedu Prezydenta (4/5 Sejmu) oraz odwolanie weta nie podlegaja wetu!
        if (res.passed && !is_confidence_vote && !bill.is_veto_override && !bill.touches_presidential_office &&
            bill.type != BillType::NEW_CONSTITUTION && regime.executive_veto_active &&
            !(bill.type == BillType::CONSTITUTIONAL_REFORM && bill.regime_action_id == "REVOKE_PRES_VETO")) {
            auto vr = estimate_veto_risk(bill);
            if (vr.prob_pct >= 20) {
                res.blocked_by_veto_risk = true;
                if (res.block_reason.empty())
                    res.block_reason = "OSTRZEZENIE WETO (" + std::to_string(vr.prob_pct) + "%): " + vr.reason;
                if (!dry_run) {
                    const bool player_head = !player_party_id.empty() && regime.head_of_state_party_id == player_party_id;
                    uint32_t h = 2166136261u ^ campaign_seed ^ static_cast<uint32_t>(turn * 16777619u);
                    for (unsigned char ch : bill.policy_id) { h ^= ch; h *= 16777619u; }
                    const int roll = static_cast<int>(h % 100u);
                    if (player_head || roll < vr.prob_pct) {
                        // Jesli to reforma ustrojowa/prawna i sadownictwo jest niezalezne, Prezydent AI moze odeslac do TK zamiast zwykłego weta
                        const bool prefer_tk = !player_head && (regime.judiciary_mode == 0) &&
                            (bill.type == BillType::CONSTITUTIONAL_REFORM ||
                             (bill.department == "LAWANDORDER" && regime.revolution_risk >= 50)) &&
                            (roll % 2 == 0);
                        if (prefer_tk) {
                            courts.open_case(
                                d4gse::courts::CourtType::CONSTITUTIONAL_TRIBUNAL,
                                d4gse::courts::CaseType::CONSTITUTIONAL_REVIEW,
                                turn, static_cast<int>(bill.type), -1,
                                "Wniosek Prezydenta do TK: " + bill.title, 78.0f);
                            pending_judicial_block.active = true;
                            pending_judicial_block.bill_title = bill.title;
                            pending_judicial_block.policy_id = bill.policy_id;
                            pending_judicial_block.bill_type = bill.type;
                            pending_judicial_block.sim_ptr = bill.sim_ptr;
                            pending_judicial_block.target_slider = bill.target_slider;
                            pending_judicial_block.orig_impl_turns = std::max(1, bill.original_impl_turns);
                            pending_judicial_block.pc_spent = bill.pc_spent;
                            pending_judicial_block.reason = "Prezydent skierowal ustawe do Trybunalu Konstytucyjnego.";
                            status_banner = pending_judicial_block.reason;
                        } else {
                            pending_exec_veto.active = true;
                            pending_exec_veto.bill = bill;
                            pending_exec_veto.summary = build_veto_summary(bill, vr, player_head);
                        }
                    }
                }
            }
        }

        if (bill.type == BillType::NO_CONFIDENCE || bill.type == BillType::SNAP_ELECTION)
            res.gov_collapsed = res.passed;
        else if (bill.type == BillType::CONFIDENCE)
            res.gov_collapsed = !res.passed;
        if (!dry_run && bill.type == BillType::NO_CONFIDENCE && res.passed &&
            gov_status == GovernmentStatus::OPPOSITION_MODE) {
            status_banner = "OBALILES RZAD AI! Przedterminowe wybory — szansa na powrot do wladzy!";
        }
        if (!dry_run && bill.is_veto_override) {
            if (res.passed) {
                regime.regime_legitimacy = std::min(100, regime.regime_legitimacy + 4);
                regime.pm_approval = std::min(100, regime.pm_approval + 5);
                courts.pending_neuron_effects.push_back({"Democracy", +0.02f});
            } else {
                regime.pm_approval = std::max(5, regime.pm_approval - 4);
                regime.exec_conflict.head_vs_sejm = std::min(100, regime.exec_conflict.head_vs_sejm + 5);
            }
        }
        else if (!dry_run && bill.type == BillType::MINISTER_NO_CONFIDENCE && res.passed) {
            if (bill.target_minister_slot >= 0 && bill.target_minister_slot < static_cast<int>(cabinet.size())) {
                auto& sl = cabinet[bill.target_minister_slot];
                res.resigned_ministers.push_back(sl.title_pl + " (" + sl.party_name + ")");
                vacate_cabinet_slot(sl);
                current_term_stats.minister_resignations++;
            }
        } else if (!dry_run && bill.type == BillType::CONSTRUCTIVE_NO_CONFIDENCE && res.passed) {
            if (!bill.constructive_party_id.empty()) {
                for (auto& p : parties) {
                    if (p.id == bill.constructive_party_id && p.status != PartyStatus::BANNED) {
                        p.status = PartyStatus::GOV_LEAD;
                        player_party_id = p.id;
                        player_party_ptr = p.sim_ptr;
                    } else if (p.status == PartyStatus::GOV_LEAD) {
                        p.status = PartyStatus::OPPOSITION;
                    }
                }
                gov_collapsed = false;
                init_cabinet_and_pledges();
                status_banner = "KONSTRUKTYWNE WOTUM NIEUFNOSCI PRZYJETE! Nowy rzad bez rozwiazania Sejmu.";
            }
        } else if (!dry_run && bill.type == BillType::CONSTITUTIONAL_REFORM && res.passed &&
                   bill.regime_action_id == "REVOKE_PRES_VETO") {
            regime.veto_power = 0;
            regime.executive_veto_active = false;
            regime.const_draft.presidential_veto_default = 0;
            constitution.set_effect_value("presidential_veto_default", 0.0f);
            status_banner = "UCHWALONO 4/5 SEJMU: Odwolano domyslne prawo weta Prezydenta (bez prawa weta)!";
        } else if (!dry_run && bill.type == BillType::NEW_CONSTITUTION) {
            if (res.passed) {
                const bool has_senate = (regime.upper_chamber_mode > 0);
                if (!has_senate || const_ratification_stage == ConstRatificationStage::SEJM_SECOND) {
                    const_ratification_stage = ConstRatificationStage::REFERENDUM;
                    status_banner = has_senate
                        ? "KONSTYTUCJA (Etap 3/5): Sejm przyjal poprawki Senatu -> wymagane REFERENDUM!"
                        : "KONSTYTUCJA (Kraj jednoizbowy): Sejm uchwalil projekt -> wymagane REFERENDUM!";
                } else {
                    const_ratification_stage = ConstRatificationStage::SENATE_AMENDMENTS;
                    status_banner = "KONSTYTUCJA (Etap 1/5): Sejm uchwalil projekt -> przekazano do OPINII/POPRAWEK SENATU!";
                }
            } else {
                const_ratification_stage = ConstRatificationStage::NONE;
                const_ratification_touches_pres = false;
                status_banner = "NOWA KONSTYTUCJA ODRZUCONA W SEJMIE — procedura zresetowana (mozesz zglosic nowy projekt).";
            }
        } else if (!dry_run && bill.type == BillType::BUDGET_BILL) {
            economy.budget_turns_left = 4;
            economy.budget_bill_pending = false;
            economy.last_budget_passed = res.passed ? 1 : 0;
            if (!res.passed) {
                budget_shutdown_turns++;
                regime.pm_approval = std::max(10, regime.pm_approval - 15);
                coalition_friction += 2;
                if (budget_shutdown_turns >= 2) {
                    for (auto& v : economy.budget_alloc_pct) v *= 0.50f;
                    float sum_b = 0.0f;
                    for (float v : economy.budget_alloc_pct) sum_b += v;
                    if (sum_b > 1e-3f) for (auto& v : economy.budget_alloc_pct) v = v * 100.0f / sum_b;
                    status_banner = "SHUTDOWN (2 tury bez budżetu): wprowadzono budżet tymczasowy 50% (-0.02 PKB)!";
                }
            } else {
                budget_shutdown_turns = 0;
                regime.pm_approval = std::min(100, regime.pm_approval + 6);
            }
        } else if (!dry_run && bill.type == BillType::STRATEGIC_PROJECT && res.passed) {
            for (auto& pr : economy.projects) {
                if (pr.id == bill.regime_action_id) {
                    pr.approved_by_sejm = true;
                    pr.active = true;
                    pr.phase = 2; // Faza budowy (time-out)
                    break;
                }
            }
        } else if (!dry_run && bill.type == BillType::IMPEACH_PRESIDENT && res.passed) {
            president_immunity_lifted = true;
            regime.exec_conflict.head_vs_sejm = std::min(100, regime.exec_conflict.head_vs_sejm + 25);
            regime.regime_legitimacy = std::max(0, regime.regime_legitimacy - 4);
            status_banner = "IMPEACHMENT PREZYDENTA (4/5)! Immunitet zniesiony — mozesz skierowac GP do Trybunalu Stanu!";
        } else if (!dry_run && bill.type == BillType::IMPEACH_PM && res.passed) {
            regime.prime_minister_name = "WAKAT (Impeachment Premiera)";
            regime.pm_approval = 18;
            regime.regime_legitimacy = std::max(0, regime.regime_legitimacy - 12);
            coalition_friction = std::min(100, coalition_friction + 18);
            int turned = 0;
            for (auto& p : parties) {
                if (p.id != player_party_id && p.status != PartyStatus::BANNED && p.seats > 0) {
                    p.relationship = std::max(5, p.relationship - 15);
                    if (p.status == PartyStatus::COALITION && p.relationship < 30) {
                        p.status = PartyStatus::OPPOSITION;
                    }
                    turned++;
                    if (turned >= 3) break;
                }
            }
            status_banner = "IMPEACHMENT PREMIERA (3/5)! Musisz wybrac nowego Premiera (-12 legitymacji, partie sie odwracaja).";
        }
        // Protesty spoleczne z sensem po kontrowersyjnych ustawach lub zmianie ustroju
        if (!dry_run && res.passed && !protest_active) {
            const bool rep_pol = (bill.policy_id == "OppositionPartyBan" || bill.policy_id == "StateMediaMonopoly" ||
                                  bill.policy_id == "SecretPoliceApparatus" || bill.policy_id == "PressCensorship");
            const bool sys_chg = (bill.type == BillType::CONSTITUTIONAL_REFORM || bill.type == BillType::NEW_CONSTITUTION) &&
                                 (regime.regime_legitimacy < 72 || assembly_freedom > 0);
            const bool soc_cut = (bill.type == BillType::REPEAL_POLICY &&
                                  (bill.department == "WELFARE" || bill.department == "PUBLICSERVICES") &&
                                  economy.d4_unemployment > 0.25f);
            if (rep_pol || sys_chg || soc_cut) {
                protest_active = true;
                protest_turns = 3;
                protest_intensity = rep_pol ? 75 : (sys_chg ? 60 : 50);
                protest_reason = rep_pol ? ("Protest przeciw ustawie represyjnej: " + bill.title)
                    : (sys_chg ? ("Protesty uliczne przeciw zmianie ustroju: " + bill.title)
                               : ("Protesty socjalne przeciw cieciom: " + bill.title));
                status_banner = "PROTESTY SPOLECZNE: " + protest_reason;
            }
        }

        if (res.blocked_by_constitution) {
            res.summary = "BLOKADA KONSTYTUCYJNA";
            if (!dry_run) status_banner = const_block_reason;
        } else if (!jud_block_reason.empty()) {
            res.summary = "UCHYLONA PRZEZ TRYBUNAL (" + std::to_string(res.for_votes) + " ZA / " +
                          std::to_string(res.against_votes) + " PRZECIW)";
            if (!dry_run) status_banner = jud_block_reason;
        } else {
            res.summary = std::string(res.passed ? "PRZYJETA" : (res.quorum_met ? "ODRZUCONA" : "BRAK KWORUM")) +
                "  (" + std::to_string(res.for_votes) + " ZA / " +
                std::to_string(res.against_votes) + " PRZECIW / " +
                std::to_string(res.abstain_votes) + " WSTRZ.)";
        }
        if (!res.resigned_ministers.empty())
            res.summary += " | Dymisje: " + std::to_string(res.resigned_ministers.size());
        if (res.gov_collapsed)
            res.summary += " | UPADEK RZADU!";

        if (!dry_run) {
            if (res.gov_collapsed) gov_collapsed = true;
            if (!is_confidence_vote) {
                if (bill.is_opposition_bill) {
                    if (res.passed && bill.gov_stance == VoteChoice::FOR) {
                        for (auto& p : parties) {
                            if (p.id == bill.proposer_party_id)
                                p.relationship = std::min(100, p.relationship + 8);
                        }
                    }
                } else {
                    if (!res.passed) failed_gov_bills++;
                    else {
                        if (failed_gov_bills > 0) failed_gov_bills--;
                        if (bill.type == BillType::CONSTITUTIONAL_REFORM && !bill.regime_action_id.empty()) {
                            apply_regime_action_effects(bill.regime_action_id, false);
                        }
                        // Coalition partner friction if bill contradicts partner's ideology
                        for (auto& p : parties) {
                            if (p.status != PartyStatus::COALITION) continue;
                            float match = dot_align(p.ideology, bill.ideology);
                            if (match < -0.25f) {
                                coalition_friction = std::min(35, coalition_friction + 6);
                                p.relationship = std::max(0, p.relationship - 8);
                            }
                        }
                        if (evaluate_stability().score < 20) {
                            for (auto& p : parties) {
                                if (p.status == PartyStatus::COALITION) {
                                    p.status = PartyStatus::OPPOSITION;
                                    for (auto& sl : cabinet) {
                                        if (sl.party_id == p.id) {
                                            vacate_cabinet_slot(sl);
                                            current_term_stats.minister_resignations++;
                                        }
                                    }
                                    if (coalition_pact.active && coalition_pact.partner_party_id == p.id)
                                        coalition_pact.active = false;
                                    gov_collapsed = true;
                                    status_banner = "KRYZYS KOALICYJNY! Partner " + p.name + " zerwal koalicje!";
                                }
                            }
                        }
                    }
                }
            }
            recent_rebels = res.rebels;
            recent_resignations = static_cast<int>(res.resigned_ministers.size());
            if (res.passed) current_term_stats.bills_passed++;
            else current_term_stats.bills_rejected++;
            // Kontrola TK nie tworzy juz automatycznej, pozbawionej wnioskodawcy
            // sprawy na podstawie skrotu ID ustawy. Sprawe otwiera konkretna
            // skarga/wniosek albo jawny mechanizm kontroli z podstawa prawna.
            current_term_stats.rebels_total += res.rebels;
            current_term_stats.minister_resignations += recent_resignations;

            // Phase 2 Dynamiczny Whip: 3-liniowa zuzywa autorytet bata, 1-liniowa regeneruje
            for (auto& p : parties) {
                if (p.status == PartyStatus::BANNED) continue;
                if (p.whip == WhipLevel::THREE_LINE && !bill.secret_ballot)
                    p.whip_authority = std::max(0.25f, p.whip_authority - 0.06f);
                else if (p.whip == WhipLevel::ONE_LINE || bill.secret_ballot)
                    p.whip_authority = std::min(1.00f, p.whip_authority + 0.03f);
                else
                    p.whip_authority = std::min(1.00f, p.whip_authority + 0.01f);
            }

            for (auto& m : mps) {
                if (m.last_rebel)
                    m.loyalty = std::max(0.20f, m.loyalty - 0.04f);
            }
            last_result = res;
            history.insert(history.begin(), res);
            if (history.size() > 30) history.resize(30);
            active_concessions.clear();
            for (auto& m : mps) m.whip_relieved = false;
            save_state();
        }
        return res;
    }

    std::vector<DealSuggestion> suggest_deals_for_bill(const Bill& bill) {
        std::vector<DealSuggestion> out;
        auto rule = required_rule_for_bill(bill);
        auto base = execute_vote(bill, rule, true);
        const std::array<std::pair<ConcessionType, int>, 3> types = {{
            {ConcessionType::POLICY, 4},
            {ConcessionType::SPENDING, 6},
            {ConcessionType::MINISTER, 8},
        }};
        for (size_t i = 0; i < parties.size(); ++i) {
            const auto& p = parties[i];
            if (p.seats < 5) continue;
            for (const auto& [ct, cost] : types) {
                active_concessions.push_back({p.id, "", p.name, ct, cost, 0.85f, ""});
                auto sim = execute_vote(bill, rule, true);
                active_concessions.pop_back();
                int gain = sim.for_votes - base.for_votes;
                if (gain > 0) {
                    const char* nm = (ct == ConcessionType::POLICY) ? "Poprawka"
                        : (ct == ConcessionType::SPENDING) ? "Budzet" : "Teka";
                    DealSuggestion ds;
                    ds.party_idx = static_cast<int>(i);
                    ds.party_id = p.id;
                    ds.party_name = p.name;
                    ds.type = ct;
                    ds.cost_pc = cost;
                    ds.expected_gain = gain;
                    ds.label = std::string(nm) + " " + p.name.substr(0, 12) + " (+" + std::to_string(gain) + ", -" + std::to_string(cost) + "PC)";
                    out.push_back(std::move(ds));
                }
            }
        }
        std::sort(out.begin(), out.end(), [](const DealSuggestion& a, const DealSuggestion& b) {
            return (a.expected_gain * 100 - a.cost_pc) > (b.expected_gain * 100 - b.cost_pc);
        });
        if (out.size() > 3) out.resize(3);
        return out;
    }

    bool apply_bill_amendment(int ready_idx, int kind, d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (ready_idx < 0 || ready_idx >= static_cast<int>(bills.size())) return false;
        Bill& b = bills[ready_idx];
        if (b.amendments_applied >= 3) {
            out_msg = "Projekt osiagnal juz limit poprawek (maks. 3).";
            status_banner = out_msg;
            return false;
        }
        constexpr float AMEND_COST = 2.0f;
        if (bridge.get_pc() < AMEND_COST) {
            out_msg = "Za malo Kapitalu Politycznego na poprawke (potrzeba 2 PC).";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(AMEND_COST);
        b.pc_spent += 2;
        b.amendments_applied++;
        if (kind == 0) {
            // Obnizenie -10%: mniejsza skala, -1 tura wdrozenia, wsparcie fiskalne/rynkowe
            b.ideology[0] = std::clamp(b.ideology[0] - 0.25f, -1.0f, 1.0f);
            b.ideology[4] = std::clamp(b.ideology[4] + 0.25f, -1.0f, 1.0f);
            if (b.type != BillType::REPEAL_POLICY)
                b.target_slider = std::clamp(b.target_slider - 0.10f, 0.05f, 1.0f);
            b.original_impl_turns = std::max(1, b.original_impl_turns - 1);
            b.amendment_note = "Obnizenie -10% (-1t)";
        } else if (kind == 1) {
            // Obnizenie -5%: lagodna korekta w dol
            b.ideology[0] = std::clamp(b.ideology[0] - 0.12f, -1.0f, 1.0f);
            b.ideology[4] = std::clamp(b.ideology[4] + 0.14f, -1.0f, 1.0f);
            if (b.type != BillType::REPEAL_POLICY)
                b.target_slider = std::clamp(b.target_slider - 0.05f, 0.05f, 1.0f);
            b.amendment_note = "Obnizenie -5%";
        } else if (kind == 2) {
            // Kompromis: zbliza suwak do 50% i lagodzi skrajnosc ideologiczna o 30%
            for (float& x : b.ideology) x *= 0.70f;
            if (b.type != BillType::REPEAL_POLICY)
                b.target_slider = std::clamp(b.target_slider * 0.75f + 0.50f * 0.25f, 0.05f, 1.0f);
            b.opp_amendment_bonus = true;
            b.amendment_note = "Kompromis (50%, +szansa)";
        } else if (kind == 3) {
            // Podwyzszenie +5%: lekka rozbudowa zakresu
            b.ideology[0] = std::clamp(b.ideology[0] + 0.14f, -1.0f, 1.0f);
            b.ideology[2] = std::clamp(b.ideology[2] + 0.08f, -1.0f, 1.0f);
            b.ideology[4] = std::clamp(b.ideology[4] - 0.06f, -1.0f, 1.0f);
            if (b.type != BillType::REPEAL_POLICY)
                b.target_slider = std::clamp(b.target_slider + 0.05f, 0.05f, 1.0f);
            b.amendment_note = "Podwyzszenie +5%";
        } else {
            // Podwyzszenie +10%: silniejsze wsparcie socjalne/ekologiczne, +1 tura wdrozenia
            b.ideology[0] = std::clamp(b.ideology[0] + 0.28f, -1.0f, 1.0f);
            b.ideology[2] = std::clamp(b.ideology[2] + 0.16f, -1.0f, 1.0f);
            b.ideology[4] = std::clamp(b.ideology[4] - 0.12f, -1.0f, 1.0f);
            if (b.type != BillType::REPEAL_POLICY)
                b.target_slider = std::clamp(b.target_slider + 0.10f, 0.05f, 1.0f);
            b.original_impl_turns = std::min(8, b.original_impl_turns + 1);
            b.amendment_note = "Podwyzszenie +10% (+1t)";
        }
        if (b.type == BillType::AMEND_POLICY && !b.policy_id.empty()) {
            b.title = "Zmiana: " + policy_title(b.policy_id) + " (" +
                      std::to_string(static_cast<int>(std::lround(b.current_slider * 100.0f))) + "% -> " +
                      std::to_string(static_cast<int>(std::lround(b.target_slider * 100.0f))) + "%)";
        }
        save_state();
        out_msg = "Przyjeto poprawke (" + b.amendment_note + ") do ustawy: " + policy_title(b.policy_id) + " (-5 PC).";
        status_banner = out_msg;
        return true;
    }

    bool sanction_rebels(int party_idx, d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (party_idx < 0 || party_idx >= static_cast<int>(parties.size())) return false;
        Party& p = parties[party_idx];
        if (p.status != PartyStatus::GOV_LEAD && p.status != PartyStatus::COALITION) {
            out_msg = "Sankcje mozna nalozyc tylko na partie koalicji rzadzacej.";
            status_banner = out_msg;
            return false;
        }
        constexpr float SANCTION_COST = 6.0f;
        int candidates = 0;
        for (const auto& m : mps)
            if (m.party_id == p.id && m.last_rebel) candidates++;
        if (candidates == 0) {
            out_msg = "Brak buntownikow w partii " + p.name + " - sankcje nie maja celu (0 PC).";
            status_banner = out_msg;
            return false;
        }
        if (bridge.get_pc() < SANCTION_COST) {
            out_msg = "Za malo Kapitalu Politycznego na sankcje (potrzeba 6 PC).";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(SANCTION_COST);
        int affected = 0;
        for (auto& m : mps) {
            if (m.party_id == p.id && m.last_rebel) {
                m.loyalty = std::min(0.95f, m.loyalty + 0.16f);
                m.last_rebel = false;
                affected++;
            }
        }
        p.whip_authority = std::min(0.95f, p.whip_authority + 0.06f);
        recent_rebels = std::max(0, recent_rebels - affected);
        save_state();
        out_msg = "Nalozeno sankcje dyscyplinarne w partii " + p.name + " (ukarano " + std::to_string(affected) + " buntownikow, -6 PC).";
        status_banner = out_msg;
        return true;
    }

    bool apply_concession(int party_idx, ConcessionType ctype, d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (party_idx < 0 || party_idx >= static_cast<int>(parties.size())) return false;
        const int costs[4] = {12, 15, 18, 10};
        int cost = costs[static_cast<int>(ctype) % 4];
        if (bridge.get_pc() < static_cast<float>(cost)) {
            out_msg = "Za malo Kapitalu Politycznego (potrzeba " + std::to_string(cost) + " PC).";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(static_cast<float>(cost));
        auto& p = parties[party_idx];
        active_concessions.push_back({p.id, "", p.name, ctype, cost, 0.85f, "Ustepstwo"});
        if (ctype == ConcessionType::MINISTER) {
            for (auto& m : mps) {
                if (m.party_id == p.id && !m.is_minister) {
                    m.is_minister = true;
                    m.portfolio = "Minister ds. Parlamentarnych (" + p.name.substr(0, 12) + ")";
                    m.loyalty = std::min(0.95f, m.loyalty + 0.18f);
                    break;
                }
            }
            out_msg = "Mianowano posla partii " + p.name + " ministrem (-" + std::to_string(cost) + " PC)!";
        } else if (ctype == ConcessionType::WHIP_RELIEF) {
            for (auto& m : mps) if (m.party_id == p.id) m.whip_relieved = true;
            out_msg = "Zwolniono klub " + p.name + " z dyscypliny (-" + std::to_string(cost) + " PC).";
        } else {
            out_msg = "Przyznano ustepstwo dla " + p.name + " (-" + std::to_string(cost) + " PC)!";
        }
        status_banner = out_msg;
        return true;
    }

    bool form_or_break_coalition(size_t party_idx, d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (party_idx >= parties.size()) return false;
        Party& p = parties[party_idx];
        if (p.status == PartyStatus::GOV_LEAD) {
            out_msg = "Nie mozna zmienic statusu wlasnej partii rzadzacej.";
            return false;
        }
        if (p.status == PartyStatus::COALITION) {
            p.status = PartyStatus::OPPOSITION;
            int block_res = 0;
            for (auto& sl : cabinet) {
                if (sl.party_id == p.id) {
                    vacate_cabinet_slot(sl);
                    block_res++;
                    current_term_stats.minister_resignations++;
                }
            }
            if (coalition_pact.active && coalition_pact.partner_party_id == p.id) {
                coalition_pact.active = false;
            }
            bridge.refresh_top_strip();
            save_state();
            out_msg = "Zerwano koalicje z partia " + p.name + " (dymisje blokowe ministrow: " + std::to_string(block_res) + ").";
            status_banner = out_msg;
            return true;
        }
        int cost = std::clamp(8 + p.seats / 12, 10, 22);
        float pc = bridge.get_pc();
        if (pc < static_cast<float>(cost)) {
            out_msg = "Za malo Kapitalu Politycznego (potrzeba " + std::to_string(cost) + " PC).";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(static_cast<float>(cost));
        p.status = PartyStatus::COALITION;
        p.whip = WhipLevel::TWO_LINE;
        init_coalition_pact_for_partner(p);
        save_state();
        out_msg = "Zawarto koalicje z " + p.name + " (-" + std::to_string(cost) + " PC w grze) i otwarto Stol Koalicyjny!";
        status_banner = out_msg;
        return true;
    }

    void init_coalition_pact_for_partner(const Party& p) {
        coalition_pact.active = true;
        coalition_pact.partner_party_id = p.id;
        coalition_pact.partner_name = p.name;
        coalition_pact.turns_remaining = 12;
        coalition_pact.review_countdown = 4;
        coalition_pact.partner_satisfaction = std::clamp(58 + p.relationship / 4, 45, 85);
        coalition_pact.joint_votes_ok = 0;
        coalition_pact.joint_votes_total = 0;
        bool has_min = false;
        for (const auto& sl : cabinet) {
            if (sl.party_id == p.id) { has_min = true; break; }
        }
        if (!has_min) {
            coalition_pact.policy_commitment_id = "__CABINET_MINISTER__";
            coalition_pact.hard_demand = "Teka w Rzadzie dla " + p.name;
        } else {
            coalition_pact.policy_commitment_id = "PublicServices";
            coalition_pact.hard_demand = "Wspolny priorytet programowy (" + p.name + ")";
        }
        coalition_pact.swappable_demands[0] = "Pakiet socjalno-budzetowy (+Edukacja/Zdrowie)";
        coalition_pact.swappable_demands[1] = "Umiarkowana dyscyplina klubowa (2-line)";
        coalition_pact.swap_variants[0] = 0;
        coalition_pact.swap_variants[1] = 0;
        coalition_pact.last_kpi_note = "Pakt aktywny: masz 4 tury na spelnienie twardego warunku.";
    }

    float get_election_happiness_penalty() const {
        float incumbency = std::min(0.14f, static_cast<float>(terms_served) * 0.035f);
        float bill_pen = std::min(0.09f, static_cast<float>(failed_gov_bills) * 0.015f);
        int stab = initialized ? evaluate_stability().score : 75;
        float stab_pen = (stab < 50) ? std::min(0.06f, static_cast<float>(50 - stab) * 0.0015f) : 0.0f;
        float collapse_pen = gov_collapsed ? 0.08f : 0.0f;
        float media_mod = initialized ? regime.media_election_bonus() : 0.0f;
        return std::clamp(incumbency + bill_pen + stab_pen + collapse_pen - media_mod, 0.0f, 0.30f);
    }

    bool prepare_rescue_coalition(const std::vector<d4gse::engine::LiveParty>& live_parties,
                                  const d4gse::engine::ElectionOutcomeInfo& outcome,
                                  int cur_turn) {
        if (live_parties.size() < 2)
            return false;
        build_chamber_from_parties(live_parties, cur_turn, false, false, true, &outcome);
        int gov_idx = -1;
        for (size_t i = 0; i < parties.size(); ++i) {
            if (parties[i].status == PartyStatus::GOV_LEAD) { gov_idx = static_cast<int>(i); break; }
        }
        if (gov_idx < 0) return false;
        const int gov_seats = parties[gov_idx].seats;
        const int req = total_seats / 2 + 1;
        auto vec_dist = [](const std::array<float, 6>& a, const std::array<float, 6>& b) {
            float s = 0.0f;
            for (int k = 0; k < 6; ++k) { float d = a[k] - b[k]; s += d * d; }
            return std::sqrt(s / 24.0f);
        };

        rescue_offers.clear();
        for (size_t i = 0; i < parties.size(); ++i) {
            if (static_cast<int>(i) == gov_idx || parties[i].seats <= 0) continue;
            if (gov_seats + parties[i].seats >= req) {
                RescueCoalitionOffer off;
                off.partner_indices = {static_cast<int>(i)};
                off.label = parties[i].name;
                off.combined_seats = gov_seats + parties[i].seats;
                off.ideology_dist = vec_dist(parties[gov_idx].ideology, parties[i].ideology);
                off.pc_cost = std::clamp(10 + static_cast<int>(off.ideology_dist * 14.0f), 10, 22);
                int rel_bonus = (parties[i].relationship - 50) / 2;
                int raw_pct = 74 - static_cast<int>(off.ideology_dist * 34.0f) + rel_bonus;
                off.success_pct = std::clamp(raw_pct, 25, 92);
                off.start_stability_penalty = std::clamp(14 + static_cast<int>(off.ideology_dist * 16.0f), 12, 28);
                rescue_offers.push_back(std::move(off));
            }
        }
        if (rescue_offers.size() < 2) {
            for (size_t i = 0; i < parties.size(); ++i) {
                if (static_cast<int>(i) == gov_idx || parties[i].seats <= 0) continue;
                for (size_t j = i + 1; j < parties.size(); ++j) {
                    if (static_cast<int>(j) == gov_idx || parties[j].seats <= 0) continue;
                    int comb = gov_seats + parties[i].seats + parties[j].seats;
                    if (comb >= req) {
                        RescueCoalitionOffer off;
                        off.partner_indices = {static_cast<int>(i), static_cast<int>(j)};
                        off.label = parties[i].name + " + " + parties[j].name;
                        off.combined_seats = comb;
                        float d1 = vec_dist(parties[gov_idx].ideology, parties[i].ideology);
                        float d2 = vec_dist(parties[gov_idx].ideology, parties[j].ideology);
                        off.ideology_dist = (d1 + d2) * 0.5f;
                        off.pc_cost = std::clamp(15 + static_cast<int>(off.ideology_dist * 14.0f), 14, 28);
                        int rel_avg = (parties[i].relationship + parties[j].relationship) / 2;
                        int raw_pct = 62 - static_cast<int>(off.ideology_dist * 36.0f) + (rel_avg - 50) / 2;
                        off.success_pct = std::clamp(raw_pct, 20, 85);
                        off.start_stability_penalty = std::clamp(18 + static_cast<int>(off.ideology_dist * 16.0f), 15, 32);
                        rescue_offers.push_back(std::move(off));
                    }
                }
            }
        }
        if (rescue_offers.empty()) {
            status_banner = "Przegrane wybory — brak mozliwej koalicji powyzej " + std::to_string(req) + " mandatow.";
            return false;
        }
        std::sort(rescue_offers.begin(), rescue_offers.end(), [](const RescueCoalitionOffer& a, const RescueCoalitionOffer& b) {
            return a.success_pct > b.success_pct;
        });
        rescue_state = RescueState::NEGOTIATING;
        election_flow = ElectionFlowState::FORMING_GOVERNMENT;
        rescue_attempts_left = 2;
        rescue_partner_ptr = 0;
        status_banner = "Przegrane wybory! Mozliwa ratunkowa koalicja — wybierz partnera.";
        return true;
    }

    bool prepare_forming_government(const std::vector<d4gse::engine::LiveParty>& live_parties,
                                    const d4gse::engine::ElectionOutcomeInfo& outcome,
                                    int cur_turn, uint64_t now_ms = 0) {
        if (live_parties.empty())
            return false;
        build_chamber_from_parties(live_parties, cur_turn, false, false, true, &outcome);
        election_was_loss = (outcome.outcome == 3);
        const int gov_seats = government_seats();
        const int req = total_seats / 2 + 1;
        forming_has_majority = (gov_seats >= req);

        // Build coalition offers even on win without majority or loss
        int gov_idx = -1;
        for (size_t i = 0; i < parties.size(); ++i) {
            if (parties[i].status == PartyStatus::GOV_LEAD) { gov_idx = static_cast<int>(i); break; }
        }
        rescue_offers.clear();
        if (gov_idx >= 0) {
            auto vec_dist = [](const std::array<float, 6>& a, const std::array<float, 6>& b) {
                float s = 0.0f;
                for (int k = 0; k < 6; ++k) { float d = a[k] - b[k]; s += d * d; }
                return std::sqrt(s / 24.0f);
            };
            for (size_t i = 0; i < parties.size(); ++i) {
                if (static_cast<int>(i) == gov_idx || parties[i].seats <= 0) continue;
                if (parties[gov_idx].seats + parties[i].seats >= req) {
                    RescueCoalitionOffer off;
                    off.partner_indices = {static_cast<int>(i)};
                    off.label = parties[i].name;
                    off.combined_seats = parties[gov_idx].seats + parties[i].seats;
                    off.ideology_dist = vec_dist(parties[gov_idx].ideology, parties[i].ideology);
                    off.pc_cost = std::clamp(8 + static_cast<int>(off.ideology_dist * 14.0f), 8, 22);
                    int rel_bonus = (parties[i].relationship - 50) / 2;
                    int raw_pct = (election_was_loss ? 74 : 82) - static_cast<int>(off.ideology_dist * 34.0f) + rel_bonus;
                    off.success_pct = std::clamp(raw_pct, 25, 95);
                    off.start_stability_penalty = std::clamp(12 + static_cast<int>(off.ideology_dist * 16.0f), 10, 28);
                    rescue_offers.push_back(std::move(off));
                }
            }
            if (rescue_offers.size() < 2) {
                for (size_t i = 0; i < parties.size(); ++i) {
                    if (static_cast<int>(i) == gov_idx || parties[i].seats <= 0) continue;
                    for (size_t j = i + 1; j < parties.size(); ++j) {
                        if (static_cast<int>(j) == gov_idx || parties[j].seats <= 0) continue;
                        int comb = parties[gov_idx].seats + parties[i].seats + parties[j].seats;
                        if (comb >= req) {
                            RescueCoalitionOffer off;
                            off.partner_indices = {static_cast<int>(i), static_cast<int>(j)};
                            off.label = parties[i].name + " + " + parties[j].name;
                            off.combined_seats = comb;
                            float d1 = vec_dist(parties[gov_idx].ideology, parties[i].ideology);
                            float d2 = vec_dist(parties[gov_idx].ideology, parties[j].ideology);
                            off.ideology_dist = (d1 + d2) * 0.5f;
                            off.pc_cost = std::clamp(14 + static_cast<int>(off.ideology_dist * 14.0f), 12, 28);
                            int rel_avg = (parties[i].relationship + parties[j].relationship) / 2;
                            int raw_pct = (election_was_loss ? 62 : 70) - static_cast<int>(off.ideology_dist * 36.0f) + (rel_avg - 50) / 2;
                            off.success_pct = std::clamp(raw_pct, 20, 88);
                            off.start_stability_penalty = std::clamp(16 + static_cast<int>(off.ideology_dist * 16.0f), 14, 32);
                            rescue_offers.push_back(std::move(off));
                        }
                    }
                }
            }
            std::sort(rescue_offers.begin(), rescue_offers.end(), [](const RescueCoalitionOffer& a, const RescueCoalitionOffer& b) {
                return a.success_pct > b.success_pct;
            });
        }

        rescue_state = RescueState::NEGOTIATING;
        election_flow = ElectionFlowState::FORMING_GOVERNMENT;
        election_flow_entered_ms = now_ms;
        election_flow_entered_turn = cur_turn;
        rescue_attempts_left = 2;
        rescue_partner_ptr = 0;
        if (forming_has_majority) {
            status_banner = "Wybory zakonczone! Masz wiekszosc — sformuj rzad lub dobierz koalicjanta.";
        } else if (election_was_loss) {
            status_banner = "Przegrane wybory! Wybierz koalicje, rzad mniejszosciowy, tymczasowy, opozycje lub rezygnacje.";
        } else {
            status_banner = "Brak samodzielnej wiekszosci! Sformuj koalicje, rzad mniejszosciowy lub tymczasowy.";
        }
        return true;
    }

    bool form_single_party_majority() {
        if (!forming_has_majority) return false;
        gov_status = GovernmentStatus::SINGLE_PARTY_MAJORITY;
        caretaker_turns_left = 0;
        gov_collapsed = false;
        failed_gov_bills = 0;
        rescue_state = RescueState::RESOLVED_WIN;
        election_flow = ElectionFlowState::RESOLVED;
        status_banner = "Utworzono samodzielny rzad wiekszosciowy.";
        return true;
    }

    bool form_minority_government() {
        gov_status = GovernmentStatus::MINORITY_GOV;
        caretaker_turns_left = 0;
        gov_collapsed = false;
        failed_gov_bills = 0;
        coalition_friction = std::min(100, coalition_friction + 15);
        rescue_state = RescueState::RESOLVED_WIN;
        election_flow = ElectionFlowState::RESOLVED;
        status_banner = "Utworzono rzad mniejszosciowy (kara stabilnosci +15).";
        return true;
    }

    bool form_caretaker_government() {
        gov_status = GovernmentStatus::CARETAKER;
        caretaker_turns_left = 1;
        gov_collapsed = false;
        rescue_state = RescueState::RESOLVED_WIN;
        election_flow = ElectionFlowState::RESOLVED;
        status_banner = "Powolano rzad tymczasowy (1 tura na rozmowy koalicyjne).";
        return true;
    }

    bool enter_opposition_mode() {
        gov_status = GovernmentStatus::OPPOSITION_MODE;
        caretaker_turns_left = 0;
        opposition_turns_served = 0;
        gov_collapsed = false;
        rescue_state = RescueState::RESOLVED_WIN;
        election_flow = ElectionFlowState::RESOLVED;
        status_banner = "Przejscie do Trybu Opozycji — gra trwa dalej z law opozycji.";
        return true;
    }

    bool check_election_flow_watchdog(uint64_t now_ms, int cur_turn, bool in_campaign) {
        // Formowanie rzadu jest swiadomym modalem. Nie wolno go ubic, gdy gra
        // chwilowo nie raportuje kampanii (ekran wynikow ma inny tryb GUI).
        if (election_flow == ElectionFlowState::FORMING_GOVERNMENT) {
            const bool time_expired = (now_ms > election_flow_entered_ms &&
                                       (now_ms - election_flow_entered_ms) > 300000ULL);
            const bool turn_expired = (election_flow_entered_turn >= 0 &&
                                       cur_turn > election_flow_entered_turn + 2);
            if (time_expired || turn_expired) {
                // Bezpiecznik: gracz nie moze zostac z zablokowanym ekranem wyborow.
                form_minority_government();
                status_banner = "Watchdog wyborczy: wymuszono rzad mniejszosciowy, aby odblokowac ekran.";
                return true;
            }
            return false;
        }
        if (!in_campaign && election_flow != ElectionFlowState::IDLE) {
            election_flow = ElectionFlowState::IDLE;
            rescue_state = RescueState::IDLE;
            rescue_partner_ptr = 0;
            return true;
        }
        if (election_flow == ElectionFlowState::PENDING_FINALISE ||
            election_flow == ElectionFlowState::AWAITING_CAMPAIGN_TICK) {
            bool time_expired = (now_ms > election_flow_entered_ms && (now_ms - election_flow_entered_ms) > 2000ULL);
            bool turn_expired = (election_flow_entered_turn >= 0 && cur_turn > election_flow_entered_turn + 1);
            if (time_expired || turn_expired) {
                election_flow = ElectionFlowState::IDLE;
                rescue_state = RescueState::IDLE;
                rescue_partner_ptr = 0;
                status_banner = "Watchdog wyborczy przywrocil stan IDLE po przekroczeniu limitu czasu.";
                return true;
            }
        }
        return false;
    }

    bool schedule_bill_for_next_turn(int bill_idx, std::string& out_msg) {
        if (bill_idx < 0 || bill_idx >= static_cast<int>(bills.size())) {
            out_msg = "Nieprawidlowy indeks ustawy.";
            return false;
        }
        Bill& b = bills[bill_idx];
        if (b.stage == BillStage::SCHEDULED || b.stage == BillStage::VOTING ||
            b.stage == BillStage::COMMITTEE || b.stage == BillStage::READING2 ||
            b.stage == BillStage::UPPER_HOUSE) {
            out_msg = "Projekt jest juz wpisany do porzadku glosowania.";
            return false;
        }
        if (gov_status == GovernmentStatus::CARETAKER &&
            (b.type == BillType::CONSTITUTIONAL_REFORM || b.type == BillType::NEW_CONSTITUTION)) {
            out_msg = "Rzad tymczasowy (CARETAKER) nie moze procedowac zmian konstytucyjnych.";
            return false;
        }
        if ((b.type == BillType::NEW_POLICY || b.type == BillType::AMEND_POLICY) && !b.policy_id.empty()) {
            std::string fam_reason, fam_unlock;
            if (!check_policy_family_dependencies(b.policy_id, b.department, fam_reason, fam_unlock)) {
                out_msg = fam_reason + " | " + fam_unlock;
                status_banner = out_msg;
                return false;
            }
        }
        b.staged_draft = false;
        b.filibustered = false;
        const bool committee_review = requires_committee_review(b) &&
            (std::fabs(b.ideology[0]) + std::fabs(b.ideology[1])) > 0.80f && !b.urgent_mode;
        b.stage = committee_review ? BillStage::COMMITTEE : BillStage::SCHEDULED;
        out_msg = committee_review
            ? std::string("Projekt skierowano do komisji; glosowanie odbedzie sie po przegladzie: ") + b.title
            : std::string("Skierowano do glosowania w nastepnej turze: ") + b.title;
        status_banner = out_msg;
        return true;
    }

    bool mark_bill_urgent(int bill_idx, d4gse::engine::GameBridge* bridge, std::string& out_msg) {
        if (bill_idx < 0 || bill_idx >= static_cast<int>(bills.size())) {
            out_msg = "Nieprawidlowy indeks ustawy.";
            return false;
        }
        Bill& b = bills[bill_idx];
        if (gov_status == GovernmentStatus::CARETAKER &&
            (b.type == BillType::CONSTITUTIONAL_REFORM || b.type == BillType::NEW_CONSTITUTION)) {
            out_msg = "Rzad tymczasowy (CARETAKER) nie moze uzyc trybu pilnego dla zmian ustroju.";
            return false;
        }
        const float extra_pc = 3.0f;
        if (bridge && bridge->exe_base != 0) {
            if (bridge->get_pc() < extra_pc) {
                out_msg = "Za malo Kapitalu Politycznego na tryb pilny (wymagane 3 PC).";
                return false;
            }
            bridge->spend_pc(extra_pc);
        }
        b.staged_draft = false;
        b.urgent_mode = true;
        b.filibustered = false;
        b.stage = BillStage::VOTING;
        coalition_friction = std::min(100, coalition_friction + 3);
        for (auto& p : parties) {
            if (p.status == PartyStatus::COALITION || p.status == PartyStatus::OPPOSITION)
                p.relationship = std::max(0, p.relationship - 1);
        }
        out_msg = "TRYB PILNY (-3 PC): projekt gotowy do natychmiastowego glosowania!";
        status_banner = out_msg;
        return true;
    }

    int promote_scheduled_bills_for_voting() {
        int promoted = 0;
        for (auto& b : bills) {
            if (b.staged_draft) {
                b.staged_draft = false;
                if (b.stage == BillStage::DRAFT)
                    b.stage = BillStage::NEGOTIATION;
            } else if (b.stage == BillStage::SCHEDULED || b.stage == BillStage::COMMITTEE ||
                       b.stage == BillStage::READING2) {
                // UPPER_HOUSE celowo NIE jest promowane: ustawa musi poczekac
                // w Senacie na glosowanie senatorow, a nie wracac do Sejmu.
                b.stage = BillStage::VOTING;
                promoted++;
            }
        }
        legislative_slots_used = 0;
        if (gov_status == GovernmentStatus::CARETAKER && caretaker_turns_left > 0) {
            caretaker_turns_left--;
            if (caretaker_turns_left == 0) {
                gov_status = GovernmentStatus::MINORITY_GOV;
                status_banner = "Koniec mandatu rzadu tymczasowego — przejscie w rzad mniejszosciowy.";
            }
        }
        if (gov_status == GovernmentStatus::OPPOSITION_MODE) {
            opposition_turns_served++;
        }
        return promoted;
    }

    bool attempt_rescue_coalition(size_t offer_idx, d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (rescue_state != RescueState::NEGOTIATING || offer_idx >= rescue_offers.size())
            return false;
        RescueCoalitionOffer& off = rescue_offers[offer_idx];
        if (off.attempted || rescue_attempts_left <= 0) {
            out_msg = "Ta oferta zostala juz sprawdzona lub wyczerpano limit prob.";
            return false;
        }
        float cur_pc = bridge.get_pc();
        float scaled_cost = std::max(4.0f, static_cast<float>(off.pc_cost) * regime.effective_coalition_cost_mult());
        float actual_cost = std::min(scaled_cost, cur_pc);
        if (cur_pc < 4.0f && off.pc_cost > 4) {
            out_msg = "Za malo Kapitalu Politycznego na rozmowy koalicyjne (min. 4 PC).";
            return false;
        }
        if (actual_cost > 0.0f)
            bridge.spend_pc(actual_cost);
        off.attempted = true;

        campaign_seed ^= campaign_seed << 13;
        campaign_seed ^= campaign_seed >> 17;
        campaign_seed ^= campaign_seed << 5;
        int roll = static_cast<int>(campaign_seed % 100u);

        if (roll < off.success_pct) {
            for (auto& p : parties) {
                if (p.status == PartyStatus::COALITION) p.status = PartyStatus::OPPOSITION;
            }
            for (int idx : off.partner_indices) {
                if (idx >= 0 && idx < static_cast<int>(parties.size())) {
                    parties[idx].status = PartyStatus::COALITION;
                    parties[idx].whip = WhipLevel::TWO_LINE;
                    for (auto& m : mps) {
                        if (m.party_id == parties[idx].id) {
                            m.is_minister = true;
                            m.portfolio = "Minister Koalicyjny (" + parties[idx].name.substr(0, 12) + ")";
                            break;
                        }
                    }
                    active_concessions.push_back({parties[idx].id, "", parties[idx].name, ConcessionType::MINISTER, off.pc_cost, 0.85f, "Koncesja koalicyjna"});
                }
            }
            if (!off.partner_indices.empty()) {
                int p0 = off.partner_indices[0];
                if (p0 >= 0 && p0 < static_cast<int>(parties.size())) {
                    rescue_partner_ptr = parties[p0].sim_ptr;
                    init_coalition_pact_for_partner(parties[p0]);
                }
            }
            gov_collapsed = false;
            failed_gov_bills = 0;
            coalition_friction = off.start_stability_penalty;
            gov_status = GovernmentStatus::MAJORITY_COALITION;
            caretaker_turns_left = 0;
            rescue_state = RescueState::RESOLVED_WIN;
            election_flow = ElectionFlowState::RESOLVED;
            out_msg = "SUKCES! Zawarto koalicje: " + off.label + " (" + std::to_string(off.combined_seats) + "/" + std::to_string(total_seats) + " mandatow).";
            status_banner = out_msg;
            save_state();
            return true;
        }

        off.failed = true;
        rescue_attempts_left--;
        for (int idx : off.partner_indices) {
            if (idx >= 0 && idx < static_cast<int>(parties.size()))
                parties[idx].relationship = std::max(0, parties[idx].relationship - 15);
        }
        if (rescue_attempts_left <= 0) {
            rescue_state = RescueState::RESOLVED_LOSS;
            out_msg = "Negocjacje z " + off.label + " zerwane! Brak dalszych prob — koniec kadencji.";
        } else {
            out_msg = "Odmowa ze strony " + off.label + " (rzut " + std::to_string(roll) + " >= " + std::to_string(off.success_pct) + "%). Pozostala 1 proba.";
        }
        status_banner = out_msg;
        return false;
    }

    void surrender_rescue_coalition() {
        gov_status = GovernmentStatus::GAME_OVER;
        rescue_state = RescueState::RESOLVED_LOSS;
        election_flow = ElectionFlowState::RESOLVED;
        status_banner = "Poddano negocjacje koalicyjne. Koniec kadencji.";
    }

    // --- Phase 3: Regime Reforms, Decrees, Opposition Bills & Crisis Resolution ---

    bool apply_regime_action_effects(const std::string& action_id, bool by_decree) {
        const d4gse::regime::RegimeAction* act = nullptr;
        for (const auto& a : regime.available_actions) {
            if (a.id == action_id) { act = &a; break; }
        }
        if (!act) return false;
        auto snap = regime.capture_snapshot();
        size_t idx = static_cast<size_t>(act->target_inst);
        if (idx >= 7) {
            regime.restore_snapshot(snap);
            return false;
        }
        auto& inst = regime.institutions[idx];
        inst.control = std::clamp(inst.control + act->delta_control, 0, 100);
        inst.loyalty = std::clamp(inst.loyalty + act->delta_loyalty, 0, 100);
        inst.legitimacy = std::clamp(inst.legitimacy + act->delta_legit, 0, 100);
        if (act->id == "MIL_PURGE")
            regime.purge_shock = std::min(60, regime.purge_shock + 28);
        if (act->id == "ORD_DHONDT") electoral_system = ElectoralSystem::DHONDT;
        else if (act->id == "ORD_SAINTE") electoral_system = ElectoralSystem::SAINTE_LAGUE;
        else if (act->id == "ORD_FPTP") electoral_system = ElectoralSystem::FPTP;

        // Etap 5: efekty specjalne 16 akcji ustrojowych.
        if (act->id == "CONST_AMEND") {
            std::string target;
            for (const char* cand : {"A02", "A03", "A01"}) {
                int ci = constitution.index_of(cand);
                if (ci >= 0 && !constitution.is_enacted_index(ci)) { target = cand; break; }
            }
            if (!target.empty()) {
                bool head_ok = regime.exec_conflict.head_vs_sejm < 70;
                int st = constitution.propose_amendment(target, 67, head_ok, turn);
                apply_constitution_articles(true);
                status_banner = (st == 1) ? "POPRAWKA KONSTYTUCJI PRZYJETA (2/3 + podpis GP): " + target
                              : (st == 3) ? "POPRAWKA CZEKA NA PODPIS GLOWY PANSTWA: " + target
                              : "POPRAWKA SKIEROWANA DO REFERENDUM: " + target;
            }
        } else if (act->id == "CONST_ENTRENCH") {
            constitution.entrench_effect("quorum_pct");
            status_banner = "KLAUZULA WIECZYSTA: artykul o kworum wymaga teraz 4/5 Sejmu i referendum.";
        } else if (act->id == "VOTE_REMOTE") {
            int qi = constitution.index_for_effect_value("quorum_pct", 33.0f);
            if (qi >= 0) constitution.enacted["quorum_pct"] = qi;
            apply_constitution_articles(true);
            status_banner = "GLOSOWANIE ZDALNE: kworum obnizone do 33%.";
        } else if (act->id == "ELEC_THRESH") {
            int t = regime.electoral_threshold_pct;
            regime.electoral_threshold_pct = (t <= 3) ? 5 : (t <= 5 ? 8 : 3);
            status_banner = "PROG WYBORCZY zmieniony na " + std::to_string(regime.electoral_threshold_pct) + "%.";
        } else if (act->id == "REF_CITIZEN") {
            // 11.7: inicjatywa obywatelska - akcja przyspiesza zbior 100k podpisow.
            citizen_signatures = std::max(citizen_signatures, 90000LL);
            status_banner = "INICJATYWA OBYWATELSKA: zebrano 90 000 podpisow - brakuje 10 000 do projektu w Sejmie.";
        } else if (act->id == "PRES_DECREE") {
            auto itd = regime.registry.find(regime.current_regime_id);
            if (itd != regime.registry.end())
                itd->second.decree_mode = d4gse::regime::DecreeMode::DECREE_FULL;
            status_banner = "DEKRETY PREZYDENCKIE: tryb pelny aktywny w stanie wyjatkowym.";
        } else if (act->id == "PRES_DISSOLVE") {
            regime.president_dissolve_right = true;
            status_banner = "PRAWO ROZWIAZANIA SEJMU: Glowa Panstwa moze raz na kadencje rozwiazac izbe.";
        } else if (act->id == "VOTE_FREE") {
            regime.free_vote_next_bill = true;
            status_banner = "GLOSOWANIE WOLNE: nastepna ustawa bez dyscypliny partyjnej.";
        } else if (act->id == "CAB_RESHUF") {
            coalition_friction = std::max(0, coalition_friction - 8);
            regime.regime_stability = std::min(100, regime.regime_stability + 6);
            status_banner = "REKONSTRUKCJA RZADU: gabinet odswiezony (+6 stabilnosci).";
        } else if (act->id == "PARTY_FUSE") {
            for (auto& p : parties)
                if (p.status != PartyStatus::BANNED)
                    p.relationship = std::min(100, p.relationship + 4);
            status_banner = "FUZJA PARTII: relacje klubow poprawione (+4).";
        }
        if (by_decree) {
            regime.regime_legitimacy = std::clamp(regime.regime_legitimacy - 16, 0, 100);
            regime.institutions[1].loyalty = std::clamp(regime.institutions[1].loyalty - 10, 0, 100);
        }
        if (!act->target_regime_id.empty()) {
            if (!regime.registry.count(act->target_regime_id)) {
                regime.restore_snapshot(snap);
                return false;
            }
            regime.current_regime_id = act->target_regime_id;
            regime.sync_executive_roles();
            if (act->target_regime_id == "PARLIAMENTARY_DEMOCRACY") {
                regime.emergency_state = d4gse::regime::EmergencyState::NONE;
                for (auto& p : parties) {
                    if (p.status == PartyStatus::BANNED)
                        p.status = PartyStatus::OPPOSITION;
                }
                banned_party_ptrs.clear();
            }
        }
        return true;
    }

    std::vector<std::string> collect_active_policy_ids() const {
        std::vector<std::string> ids;
        ids.reserve(tracked.size());
        for (const auto& kv : tracked) {
            if (kv.second.committed_active != 0)
                ids.push_back(kv.first);
        }
        return ids;
    }

    bool stage_regime_reform_bill(size_t action_idx, d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (action_idx >= regime.available_actions.size()) return false;
        const auto& act = regime.available_actions[action_idx];
        if (!act.target_regime_id.empty()) {
            std::string prereq_err;
            if (!regime.check_regime_prerequisites(act.target_regime_id, collect_active_policy_ids(), prereq_err)) {
                out_msg = prereq_err;
                status_banner = out_msg;
                return false;
            }
        }
        int cost = std::max(4, static_cast<int>(std::lround(act.pc_cost * regime.current_def().pc_cost_mult)));
        if (bridge.get_pc() < static_cast<float>(cost)) {
            out_msg = "Za malo Kapitalu Politycznego (potrzeba " + std::to_string(cost) + " PC).";
            status_banner = out_msg;
            return false;
        }
        for (const auto& b : bills) {
            if (b.regime_action_id == act.id) {
                out_msg = "Ta reforma ustrojowa czeka juz w kolejce Sejmu.";
                status_banner = out_msg;
                return false;
            }
        }
        bridge.spend_pc(static_cast<float>(cost));
        Bill b;
        b.bill_id = "REG-" + act.id + "-" + std::to_string(turn);
        b.policy_id = act.d4_policy_id.empty() ? act.id : act.d4_policy_id;
        b.title = act.title_pl;
        b.department = "CONSTITUTION";
        b.type = BillType::CONSTITUTIONAL_REFORM;
        b.target_slider = (act.d4_policy_targ >= 0.0f) ? act.d4_policy_targ : 0.5f;
        b.pc_spent = cost;
        b.proposed_turn = turn;
        b.staged_draft = false;
        b.regime_action_id = act.id;
        b.ideology = {
            act.delta_control > 0 ? -0.35f : 0.35f,
            act.delta_control > 0 ? -0.65f : 0.65f,
            0.0f,
            act.delta_control > 0 ? 0.30f : -0.20f,
            0.0f,
            act.delta_control > 0 ? 0.60f : -0.45f
        };
        bills.push_back(std::move(b));
        float thr = std::max(act.required_threshold, regime.current_def().const_threshold);
        if (thr >= 0.65f) selected_rule = MajorityRule::TWO_THIRDS;
        else if (thr >= 0.58f) selected_rule = MajorityRule::THREE_FIFTHS;
        else selected_rule = MajorityRule::ABS_MAJORITY;
        save_state();
        out_msg = "Zgloszono reforme ustrojowa do Sejmu: " + act.title_pl + " (-" + std::to_string(cost) + " PC).";
        status_banner = out_msg;
        return true;
    }

    bool enact_regime_decree(size_t action_idx, d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (action_idx >= regime.available_actions.size()) return false;
        const auto& act = regime.available_actions[action_idx];
        if (!act.target_regime_id.empty()) {
            std::string prereq_err;
            if (!regime.check_regime_prerequisites(act.target_regime_id, collect_active_policy_ids(), prereq_err)) {
                out_msg = prereq_err;
                status_banner = out_msg;
                return false;
            }
        }
        {
            std::string prereq_err;
            if (!regime.check_action_prerequisites(act.id, collect_active_policy_ids(), prereq_err)) {
                out_msg = prereq_err;
                status_banner = out_msg;
                return false;
            }
        }
        const auto& def = regime.current_def();
        if (def.decree_mode == d4gse::regime::DecreeMode::DECREE_NONE) {
            out_msg = "Obecny ustroj (" + def.name_pl + ") nie pozwala na dekrety ustrojowe.";
            status_banner = out_msg;
            return false;
        }
        if (def.decree_mode == d4gse::regime::DecreeMode::DECREE_EMERGENCY &&
            regime.emergency_state == d4gse::regime::EmergencyState::NONE &&
            regime.crisis_stage < d4gse::regime::CrisisStage::CRISIS) {
            out_msg = "Dekret w tym ustroju wymaga stanu wyjatkowego lub kryzysu.";
            status_banner = out_msg;
            return false;
        }
        int def_decree_limit = def.decree_limit;
        if (def_decree_limit > 0 && current_term_stats.decrees_issued >= def_decree_limit) {
            out_msg = "Limit dekretow na kadencje (" + std::to_string(def_decree_limit) + ") wyczerpany.";
            status_banner = out_msg;
            return false;
        }
        if (regime.judiciary_blocks_bill(0.40f)) {
            out_msg = "TRYBUNAL KONSTYTUCYJNY ZABLOKOWAL DEKRET! (Niezaleznosc sadow: " +
                std::to_string(regime.institutions[1].independence()) + "%)";
            status_banner = out_msg;
            return false;
        }
        int cost = std::max(5, act.pc_cost + 4);
        if (bridge.get_pc() < static_cast<float>(cost)) {
            out_msg = "Za malo PC na dekret (potrzeba " + std::to_string(cost) + " PC).";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(static_cast<float>(cost));
        apply_regime_action_effects(act.id, true);
        current_term_stats.decrees_issued++;
        save_state();
        out_msg = "WYDANO DEKRET: " + act.title_pl + " (-" + std::to_string(cost) + " PC, -16 legitymizacji)!";
        status_banner = out_msg;
        return true;
    }

    static bool is_cheat_policy(const std::string& id) {
        return id.find("cheat") != std::string::npos;
    }

    bool maybe_generate_opposition_bill(const std::vector<d4gse::engine::LivePolicy>& live_policies) {
        if (!regime.current_def().allow_opp_bills || parties.size() < 2 || live_policies.empty())
            return false;
        if (bills.size() >= 6)
            return false;

        std::vector<int> opp_idx;
        for (size_t i = 0; i < parties.size(); ++i) {
            if (parties[i].status == PartyStatus::OPPOSITION && parties[i].seats > 0)
                opp_idx.push_back(static_cast<int>(i));
        }
        if (opp_idx.empty()) return false;

        int added = 0;
        int want_count = (bills.size() <= 3 && opp_idx.size() >= 2) ? 2 : 1;
        for (int attempt = 0; attempt < want_count && bills.size() < 6; ++attempt) {
            campaign_seed ^= campaign_seed << 13;
            campaign_seed ^= campaign_seed >> 17;
            campaign_seed ^= campaign_seed << 5;
            const Party& prop = parties[opp_idx[(campaign_seed + attempt) % opp_idx.size()]];

            struct OppCand {
                const d4gse::engine::LivePolicy* lp = nullptr;
                float score = -999.0f;
                bool repeal = false;
            };
            std::vector<OppCand> cands;
            for (const auto& lp : live_policies) {
                if (is_cheat_policy(lp.name)) continue;
                bool already = false;
                for (const auto& b : bills) if (b.policy_id == lp.name) { already = true; break; }
                if (already) continue;
                auto it_m = meta_db.find(lp.name);
                auto ideo = (it_m != meta_db.end()) ? it_m->second.ideology : infer_policy_ideology(lp.name, "ECONOMY", "");
                std::string dept = (it_m != meta_db.end()) ? it_m->second.department : "ECONOMY";
                float macro_urgency = 0.0f;
                if (economy.d4_unemployment > 0.35f && (dept == "ECONOMY" || dept == "WELFARE")) macro_urgency += 0.35f;
                if (economy.d4_inflation > 0.35f && (dept == "TAX" || dept == "ECONOMY")) macro_urgency += 0.30f;
                if (economy.d4_debt > 0.65f && (dept == "TAX" || dept == "PUBLICSERVICES")) macro_urgency += 0.30f;
                float al = dot_align(prop.ideology, ideo) + macro_urgency;
                if (lp.active == 0) {
                    cands.push_back({&lp, al, false});
                } else if (lp.active != 0 && lp.val > 0.25f) {
                    cands.push_back({&lp, -al, true});
                }
            }
            if (cands.empty()) continue;
            std::sort(cands.begin(), cands.end(), [](const OppCand& a, const OppCand& b) { return a.score > b.score; });
            size_t pool_n = std::min<size_t>(8, cands.size());
            campaign_seed ^= campaign_seed << 13;
            campaign_seed ^= campaign_seed >> 17;
            campaign_seed ^= campaign_seed << 5;
            const OppCand& chosen = cands[campaign_seed % pool_n];
            const d4gse::engine::LivePolicy* best_lp = chosen.lp;
            bool want_repeal = chosen.repeal;

            auto it_m = meta_db.find(best_lp->name);
            Bill b;
            b.bill_id = "OPP-" + prop.id + "-" + best_lp->name + "-" + std::to_string(turn) + "-" + std::to_string(attempt);
            b.policy_id = best_lp->name;
            b.type = want_repeal ? BillType::AMEND_POLICY : BillType::NEW_POLICY;
            b.title = std::string(want_repeal ? "[Opozycja] Obnizenie: " : "[Opozycja] Projekt: ") + policy_title(best_lp->name);
            b.department = (it_m != meta_db.end()) ? it_m->second.department : "ECONOMY";
            b.sim_ptr = best_lp->ptr;
            b.current_slider = best_lp->val;
            b.target_slider = want_repeal ? std::max(0.10f, best_lp->val - 0.25f) : 0.60f;
            b.original_impl_turns = policy_base_impl(best_lp->name, best_lp->impl_turns);
            b.proposed_turn = turn;
            b.staged_draft = false;
            b.is_opposition_bill = true;
            b.proposer_party_id = prop.id;
            b.proposer_name = prop.name;
            b.gov_stance = VoteChoice::AGAINST;
            b.ideology = (it_m != meta_db.end()) ? it_m->second.ideology : infer_policy_ideology(best_lp->name, b.department, "");
            if (want_repeal)
                for (float& x : b.ideology) x = -x;
            bills.push_back(std::move(b));
            added++;
            status_banner = "Opozycja (" + prop.name + ") zlozyla projekt ustawy w Sejmie! Wybierz stanowisko.";
        }
        if (added > 0) save_state();
        return added > 0;
    }

    bool block_opposition_bill(size_t ready_idx, std::string& out_msg) {
        if (ready_idx >= bills.size()) return false;
        int target_idx = static_cast<int>(ready_idx);
        if (!bills[target_idx].is_opposition_bill) return false;
        std::string prop_id = bills[target_idx].proposer_party_id;
        std::string title = bills[target_idx].title;
        bills.erase(bills.begin() + target_idx);
        regime.regime_legitimacy = std::clamp(regime.regime_legitimacy - 6, 0, 100);
        for (auto& p : parties) {
            if (p.id == prop_id) p.relationship = std::max(0, p.relationship - 12);
        }
        save_state();
        out_msg = "Zablokowano projekt opozycji (" + title + ") w zamrazarce (-6 legitymizacji).";
        status_banner = out_msg;
        return true;
    }

    // choice: 0=Concessions/Democratize, 1=Emergency/Pacify, 2=Army Purge, 3=Confirm Game Over
    bool resolve_regime_crisis(int choice, d4gse::engine::GameBridge& bridge, std::string& out_msg, bool& out_trigger_gameover) {
        out_trigger_gameover = false;
        auto snap = regime.capture_snapshot();
        save_state(); // auto-save before any irreversible crisis action

        if (choice == 0) {
            regime.emergency_state = d4gse::regime::EmergencyState::NONE;
            regime.coup_risk = std::max(10, regime.coup_risk - 25);
            regime.revolution_risk = std::max(10, regime.revolution_risk - 30);
            regime.regime_legitimacy = std::min(100, regime.regime_legitimacy + 12);
            regime.crisis_stage = d4gse::regime::CrisisStage::CALM;
            regime.crisis_cooldown_turns = 6;
            regime.pending_crisis_modal = false;
            regime.pending_gameover_confirm = false;
            out_msg = "Kryzys zalagodzony ustepstwami! Spadek napiecia (cooldown 6 tur).";
            status_banner = out_msg;
            save_state();
            return true;
        }

        if (choice == 1) {
            regime.emergency_state = d4gse::regime::EmergencyState::MARTIAL_LAW;
            int loyal_power = (regime.institutions[2].loyalty + regime.institutions[3].loyalty) / 2;
            campaign_seed ^= campaign_seed << 13;
            campaign_seed ^= campaign_seed >> 17;
            campaign_seed ^= campaign_seed << 5;
            int roll = static_cast<int>(campaign_seed % 100u);
            if (roll < loyal_power) {
                regime.revolution_risk = std::max(15, regime.revolution_risk - 35);
                regime.coup_risk = std::max(15, regime.coup_risk - 15);
                regime.regime_legitimacy = std::max(10, regime.regime_legitimacy - 12);
                regime.crisis_stage = d4gse::regime::CrisisStage::WARNING;
                regime.crisis_cooldown_turns = 6;
                regime.pending_crisis_modal = false;
                out_msg = "Stan wojenny utrzymal porzadek! (-12 legitymizacji, stabilizacja na 6 tur).";
            } else {
                regime.crisis_stage = d4gse::regime::CrisisStage::COUP_OR_REVOLUTION;
                regime.current_regime_id = regime.crisis_is_coup ? "DICTATORSHIP" : "AUTHORITARIAN_REPUBLIC";
                regime.reset_institutions_for_regime(regime.current_regime_id);
                regime.pending_gameover_confirm = true;
                out_msg = "PACYFIKACJA NIEUDANA! Przewrot w panstwie — nowy ustroj: " + regime.current_def().name_pl + ".";
            }
            status_banner = out_msg;
            save_state();
            return true;
        }

        if (choice == 2) {
            regime.institutions[2].control = std::min(100, regime.institutions[2].control + 20);
            regime.institutions[2].loyalty = std::min(100, regime.institutions[2].loyalty + 18);
            regime.purge_shock += 20;
            regime.coup_risk = std::max(10, regime.coup_risk - 20);
            regime.crisis_stage = d4gse::regime::CrisisStage::WARNING;
            regime.crisis_cooldown_turns = 6;
            regime.pending_crisis_modal = false;
            out_msg = "Przeprowadzono czystke w dowodztwie i sluzbach (+kontrola armii).";
            status_banner = out_msg;
            save_state();
            return true;
        }

        if (choice == 3) {
            if (!regime.pending_gameover_confirm) {
                regime.pending_gameover_confirm = true;
                out_msg = "Potwierdz zakonczenie gry (kliknij ponownie, aby zakonczyc kampanie) lub kontynuuj w nowym ustroju.";
                status_banner = out_msg;
                return false;
            }
            regime.pending_crisis_modal = false;
            regime.pending_gameover_confirm = false;
            out_trigger_gameover = true;
            out_msg = "Rzad obalony. Zakonczono kampanie.";
            return true;
        }

        regime.restore_snapshot(snap);
        return false;
    }

    bool ban_or_unban_party(size_t party_idx, d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (party_idx >= parties.size()) return false;
        Party& p = parties[party_idx];
        if (p.status == PartyStatus::GOV_LEAD) {
            out_msg = "Nie mozna zdelegalizowac wlasnej partii rzadzacej.";
            status_banner = out_msg;
            return false;
        }
        if (p.status == PartyStatus::BANNED) {
            p.status = PartyStatus::OPPOSITION;
            banned_party_ids.erase(
                std::remove(banned_party_ids.begin(), banned_party_ids.end(), p.id),
                banned_party_ids.end());
            if (p.sim_ptr != 0) {
                banned_party_ptrs.erase(
                    std::remove(banned_party_ptrs.begin(), banned_party_ptrs.end(), p.sim_ptr),
                    banned_party_ptrs.end());
            }
            regime.regime_legitimacy = std::min(100, regime.regime_legitimacy + 6);
            regime.revolution_risk = std::max(0, regime.revolution_risk - 8);
            out_msg = "Zalegalizowano partie " + p.name + " (+6 legitymizacji).";
            status_banner = out_msg;
            save_state();
            return true;
        }
        if (!regime.current_def().allows_party_ban) {
            out_msg = "Obecny ustroj (" + regime.current_def().name_pl + ") nie pozwala na delegalizacje partii.";
            status_banner = out_msg;
            return false;
        }
        const int cost = 14;
        if (bridge.get_pc() < static_cast<float>(cost)) {
            out_msg = "Za malo Kapitalu Politycznego na delegalizacje partii (potrzeba 14 PC).";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(static_cast<float>(cost));
        p.status = PartyStatus::BANNED;
        vacant_seats += p.seats;
        p.seats = 0;
        if (std::find(banned_party_ids.begin(), banned_party_ids.end(), p.id) == banned_party_ids.end())
            banned_party_ids.push_back(p.id);
        if (p.sim_ptr != 0 &&
            std::find(banned_party_ptrs.begin(), banned_party_ptrs.end(), p.sim_ptr) == banned_party_ptrs.end()) {
            banned_party_ptrs.push_back(p.sim_ptr);
        }
        regime.regime_legitimacy = std::max(0, regime.regime_legitimacy - 15);
        regime.revolution_risk = std::min(100, regime.revolution_risk + 14);
        rebuild_mps();

        // B2: Automatyczny wniosek o przedterminowe wybory po delegalizacji partii
        bool has_snap = false;
        for (const auto& b : bills) {
            if (b.type == BillType::SNAP_ELECTION) { has_snap = true; break; }
        }
        if (!has_snap) {
            Bill snap;
            snap.bill_id = "SNAP-" + std::to_string(turn) + "-" + p.id;
            snap.policy_id = "";
            snap.title = "Przedterminowe Wybory (po delegalizacji " + p.name + ")";
            snap.department = "LAWANDORDER";
            snap.type = BillType::SNAP_ELECTION;
            snap.proposed_turn = turn;
            snap.staged_draft = false;
            snap.ideology = {0.0f, 0.2f, 0.0f, 0.0f, 0.0f, 0.0f};
            bills.push_back(std::move(snap));
        }

        bridge.refresh_top_strip();
        save_state();
        out_msg = "ZDELEGALIZOWANO partie " + p.name + "! (Wakaty: " + std::to_string(vacant_seats) + ", wniosek o wybory w Sejmie)";
        status_banner = out_msg;
        return true;
    }

    // B1: Dwukierunkowa synchronizacja banow (OppositionPartyBan / ELECTIONS_ONE_PARTY)
    void sync_bans_from_policies(const std::vector<d4gse::engine::LivePolicy>& live_pols) {
        bool opp_ban_active = false;
        for (const auto& lp : live_pols) {
            if (lp.name == "OppositionPartyBan" && lp.active != 0 && lp.val > 0.1f) {
                opp_ban_active = true;
                break;
            }
        }
        bool one_party = (regime.current_def().election_mode == d4gse::regime::ElectionMode::ELECTIONS_ONE_PARTY);
        bool changed = false;

        if (opp_ban_active || one_party) {
            for (auto& p : parties) {
                if (p.status == PartyStatus::GOV_LEAD) continue;
                if (one_party || p.status == PartyStatus::OPPOSITION) {
                    if (p.status != PartyStatus::BANNED) {
                        p.status = PartyStatus::BANNED;
                        vacant_seats += p.seats;
                        p.seats = 0;
                        changed = true;
                    }
                    if (std::find(banned_party_ids.begin(), banned_party_ids.end(), p.id) == banned_party_ids.end())
                        banned_party_ids.push_back(p.id);
                    if (p.sim_ptr != 0 && std::find(banned_party_ptrs.begin(), banned_party_ptrs.end(), p.sim_ptr) == banned_party_ptrs.end())
                        banned_party_ptrs.push_back(p.sim_ptr);
                }
            }
        } else if (prev_opp_ban_policy_active && !opp_ban_active && !one_party) {
            // Wycofano OppositionPartyBan w D4 -> znosimy bany
            for (auto& p : parties) {
                if (p.status == PartyStatus::BANNED) {
                    p.status = PartyStatus::OPPOSITION;
                    changed = true;
                }
            }
            banned_party_ids.clear();
            banned_party_ptrs.clear();
        }
        prev_opp_ban_policy_active = opp_ban_active;
        if (changed) {
            rebuild_mps();
            save_state();
        }
    }

    // Phase 2: Pakt Koalicyjny, Pakt z Frakcja, Wotum Ministra, Konstruktywne Wotum, Komisje Sledcze
    bool sign_coalition_pact(size_t party_idx, d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (party_idx >= parties.size()) return false;
        Party& p = parties[party_idx];
        if (p.status != PartyStatus::COALITION) {
            out_msg = "Pakt koalicyjny mozna podpisac tylko z partia bedaca w koalicji.";
            status_banner = out_msg;
            return false;
        }
        const int cost = 3;
        if (bridge.get_pc() < static_cast<float>(cost)) {
            out_msg = "Za malo PC na Pakt Koalicyjny (potrzeba 3 PC).";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(static_cast<float>(cost));
        coalition_pact.active = true;
        coalition_pact.partner_party_id = p.id;
        coalition_pact.partner_name = p.name;
        coalition_pact.turns_remaining = 8;
        coalition_pact.bonus_loyalty = 12;
        coalition_pact.block_resignations = true;
        p.relationship = std::min(100, p.relationship + 15);
        coalition_friction = std::max(0, coalition_friction - 10);
        for (auto& mp : mps) {
            if (mp.party_id == p.id) mp.loyalty = std::min(1.0f, mp.loyalty + 0.12f);
        }
        save_state();
        out_msg = "Podpisano Pakt Koalicyjny z " + p.name + " (8 tur, +15 relacji, gwarancja ministrow)!";
        status_banner = out_msg;
        return true;
    }

    bool form_faction_pact(size_t party_idx, const std::string& faction_id, d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (party_idx >= parties.size()) return false;
        Party& p = parties[party_idx];
        const int cost = 2;
        if (bridge.get_pc() < static_cast<float>(cost)) {
            out_msg = "Za malo PC na Pakt z Frakcja (potrzeba 2 PC).";
            status_banner = out_msg;
            return false;
        }
        // 11.6: bez wskazania frakcji wybieramy te, ktora najbardziej potrzebuje paktu
        // (najwyzsza sklonnosc do buntu), zamiast zawsze pierwszej z listy.
        const Faction* chosen = nullptr;
        if (faction_id.empty()) {
            float worst = -1.0f;
            for (const auto& f : p.factions) {
                if (f.rebellion_propensity > worst) {
                    worst = f.rebellion_propensity;
                    chosen = &f;
                }
            }
        }
        for (const auto& f : p.factions) {
            if (!faction_id.empty() && f.faction_id != faction_id) continue;
            if (faction_id.empty() && chosen != &f) continue;
            {
                bridge.spend_pc(static_cast<float>(cost));
                auto& mf = const_cast<Faction&>(f);
                mf.rebellion_propensity = std::max(0.05f, mf.rebellion_propensity - 0.12f);
                for (auto& mp : mps) {
                    if (mp.party_id == p.id && mp.faction_id == mf.faction_id)
                        mp.loyalty = std::min(1.0f, mp.loyalty + 0.14f);
                }
                p.whip_authority = std::min(1.0f, p.whip_authority + 0.06f);
                save_state();
                out_msg = "Pakt z frakcja " + mf.name + " (" + p.name + "): -12% buntu, +14% lojalnosci!";
                status_banner = out_msg;
                return true;
            }
        }
        return false;
    }

    bool stage_minister_no_confidence(int slot_idx, std::string& out_msg) {
        if (slot_idx < 0 || slot_idx >= static_cast<int>(cabinet.size())) return false;
        const auto& sl = cabinet[slot_idx];
        if (sl.party_id == "WAKAT" || sl.party_id.empty()) {
            out_msg = "Teka " + sl.title_pl + " jest juz wakatujaca.";
            status_banner = out_msg;
            return false;
        }
        Bill b;
        b.bill_id = "MINNC-" + std::to_string(turn) + "-" + sl.key;
        b.policy_id = "";
        b.title = "Wotum nieufnosci wobec ministra: " + sl.title_pl;
        b.department = "LAWANDORDER";
        b.type = BillType::MINISTER_NO_CONFIDENCE;
        b.target_minister_slot = slot_idx;
        b.is_opposition_bill = true;
        b.proposed_turn = turn;
        b.staged_draft = false;
        b.ideology = {0.0f, 0.1f, 0.0f, 0.0f, 0.0f, 0.0f};
        bills.push_back(std::move(b));
        save_state();
        out_msg = "Zgloszono wotum nieufnosci wobec ministra: " + sl.title_pl;
        status_banner = out_msg;
        return true;
    }

    bool stage_constructive_no_confidence(size_t candidate_party_idx, std::string& out_msg) {
        if (candidate_party_idx >= parties.size()) return false;
        const auto& cand = parties[candidate_party_idx];
        if (cand.status == PartyStatus::GOV_LEAD || cand.status == PartyStatus::BANNED || cand.seats <= 0) {
            out_msg = "Wybierz aktywna partie opozycyjna/koalicyjna jako kandydata na nowego premiera.";
            status_banner = out_msg;
            return false;
        }
        Bill b;
        b.bill_id = "CONNC-" + std::to_string(turn) + "-" + cand.id;
        b.policy_id = "";
        b.title = "Konstruktywne Wotum Nieufnosci (Premier: " + cand.name + ")";
        b.department = "LAWANDORDER";
        b.type = BillType::CONSTRUCTIVE_NO_CONFIDENCE;
        b.constructive_party_id = cand.id;
        b.is_opposition_bill = true;
        b.proposed_turn = turn;
        b.staged_draft = false;
        b.ideology = cand.ideology;
        bills.push_back(std::move(b));
        save_state();
        out_msg = "Zgloszono Konstruktywne Wotum Nieufnosci (kandydat: " + cand.name + ").";
        status_banner = out_msg;
        return true;
    }

    // --- Sekcja 12: karta SADY I TK ---

    bool send_bill_to_tribunal(d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (regime.court_review_pct <= 0) {
            out_msg = "Konstytucja wylaczyla kontrole konstytucyjnosci; TK nie moze przyjac tej sprawy.";
            status_banner = out_msg;
            return false;
        }
        const int cost = 3;
        if (bridge.get_pc() < static_cast<float>(cost)) {
            out_msg = "Za malo PC na skierowanie do TK (potrzeba 3 PC).";
            status_banner = out_msg;
            return false;
        }
        auto review_result = std::find_if(history.begin(), history.end(), [](const DivisionResult& result) {
            return result.passed && !result.policy_id.empty() &&
                (result.type == BillType::NEW_POLICY || result.type == BillType::AMEND_POLICY || result.type == BillType::REPEAL_POLICY);
        });
        if (review_result == history.end()) {
            out_msg = "Brak uchwalonej i mozliwej do zidentyfikowania ustawy w historii do kontroli TK.";
            status_banner = out_msg;
            return false;
        }
        const std::string title = review_result->title;
        if (courts.has_open_case(d4gse::courts::CourtType::CONSTITUTIONAL_TRIBUNAL,
                                 d4gse::courts::CaseType::CONSTITUTIONAL_REVIEW)) {
            out_msg = "TK juz rozpatruje sprawe konstytucyjna - poczekaj na wyrok.";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(static_cast<float>(cost));
        auto& review_case = courts.open_case(d4gse::courts::CourtType::CONSTITUTIONAL_TRIBUNAL,
                         d4gse::courts::CaseType::CONSTITUTIONAL_REVIEW, turn, -1, -1, title,
                         static_cast<float>(regime.court_review_pct));
        review_case.policy_id = review_result->policy_id;
        review_case.policy_bill_type = static_cast<int>(review_result->type);
        review_case.previous_slider = review_result->previous_slider;
        review_case.target_slider = review_result->target_slider;
        out_msg = "Skierowano do TK: " + title + " (-3 PC). Wyrok za 1 ture.";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool appoint_judge_action(int court_idx, d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        return appoint_judge_typed(court_idx, regime.institutions[1].control < 60, bridge, out_msg);
    }

    bool appoint_judge_typed(int court_idx, bool independent, d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        const int cost = 5;
        if (court_idx < 0 || court_idx > 2) return false;
        const auto court_type = static_cast<d4gse::courts::CourtType>(court_idx);
        if (courts.vacancies(court_type) <= 0) {
            out_msg = "Brak wakatow w " + std::string(d4gse::courts::CourtEngine::court_name(court_type)) + ". Kadencja sedziego musi sie skonczyc przed kolejna nominacja.";
            status_banner = out_msg;
            return false;
        }
        if (bridge.get_pc() < static_cast<float>(cost)) {
            out_msg = "Za malo PC na powolanie sedziego (potrzeba 5 PC).";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(static_cast<float>(cost));
        uint32_t roll = static_cast<uint32_t>(turn * 2654435761u) ^ static_cast<uint32_t>(campaign_seed);
        if (!courts.appoint_judge(static_cast<size_t>(court_idx), independent, turn, roll)) {
            bridge.spend_pc(-static_cast<float>(cost));
            out_msg = "Nominacja nie powiodla sie: sklad sadu osiagnal konstytucyjny limit miejsc.";
            status_banner = out_msg;
            return false;
        }
        out_msg = std::string("Powolano sedziego (") + (independent ? "niezalezny" : "partyjny") +
                  ") do " + d4gse::courts::CourtEngine::court_name(static_cast<d4gse::courts::CourtType>(court_idx)) +
                  " (-5 PC).";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool tribunal_try_minister(int slot_idx, d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (slot_idx < 0 || slot_idx >= static_cast<int>(cabinet.size())) return false;
        auto& sl = cabinet[static_cast<size_t>(slot_idx)];
        if (!sl.scandal_active) {
            out_msg = "Trybunal Stanu wymaga aktywnego skandalu ministra.";
            status_banner = out_msg;
            return false;
        }
        if (mp_immunity >= 2) {
            out_msg = "Konstytucja nadaje immunitet bezwzgledny; Trybunal nie moze wszczac procesu.";
            status_banner = out_msg;
            return false;
        }
        if (mp_immunity == 1) {
            bool lift_pending = false;
            bool lift_granted = false;
            bool lift_denied = false;
            for (const auto& c : courts.docket) {
                if (c.type != d4gse::courts::CaseType::IMMUNITY_LIFT || c.minister_slot != slot_idx) continue;
                if (c.status == d4gse::courts::CaseStatus::OPEN || c.status == d4gse::courts::CaseStatus::IN_PROGRESS)
                    lift_pending = true;
                else if (c.status == d4gse::courts::CaseStatus::VERDICT_STRUCK)
                    lift_granted = true;
                else if (c.status == d4gse::courts::CaseStatus::VERDICT_UPHELD)
                    lift_denied = true;
            }
            if (!lift_granted) {
                if (lift_denied) {
                    out_msg = "Sad Najwyzszy odmowil uchylenia immunitetu; ten wniosek jest prawomocnie zakonczony.";
                    status_banner = out_msg;
                    return false;
                }
                if (lift_pending) {
                    out_msg = "Sad Najwyzszy rozpatruje wniosek o uchylenie immunitetu.";
                    status_banner = out_msg;
                    return false;
                }
                const int lift_cost = 3;
                if (bridge.get_pc() < static_cast<float>(lift_cost)) {
                    out_msg = "Wniosek o uchylenie immunitetu kosztuje 3 PC.";
                    status_banner = out_msg;
                    return false;
                }
                bridge.spend_pc(static_cast<float>(lift_cost));
                courts.open_case(d4gse::courts::CourtType::SUPREME_COURT,
                                 d4gse::courts::CaseType::IMMUNITY_LIFT, turn, -1, slot_idx,
                                 sl.title_pl + " (" + sl.party_name + ")", 65.0f);
                out_msg = "Sad Najwyzszy rozpatruje uchylenie immunitetu (-3 PC); proces mozna wniesc po wyroku.";
                status_banner = out_msg;
                save_state();
                return true;
            }
        }
        if (courts.has_open_case(d4gse::courts::CourtType::STATE_TRIBUNAL,
                                 d4gse::courts::CaseType::MINISTER_TRIAL)) {
            out_msg = "Trybunal Stanu juz prowadzi sprawe ministra.";
            status_banner = out_msg;
            return false;
        }
        const int cost = 6;
        if (bridge.get_pc() < static_cast<float>(cost)) {
            out_msg = "Za malo PC na wniosek do Trybunalu Stanu (potrzeba 6 PC).";
            status_banner = out_msg;
            return false;
        }
        // Wotum Sejmu: wymagana wiekszosc rzadowa (inaczej wniosek przepada).
        if (government_seats() * 2 <= total_seats) {
            out_msg = "Sejm odrzucil wniosek do Trybunalu Stanu (brak wiekszosci rzadowej).";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(static_cast<float>(cost));
        courts.open_case(d4gse::courts::CourtType::STATE_TRIBUNAL,
                         d4gse::courts::CaseType::MINISTER_TRIAL, turn, -1, slot_idx,
                         sl.title_pl + " (" + sl.party_name + ")", 55.0f);
        out_msg = "Trybunal Stanu przyjal sprawe ministra " + sl.title_pl + " (-6 PC).";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool ignore_court_verdict(d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        int idx = courts.first_unresolved_struck();
        if (idx < 0) {
            out_msg = "Brak wyrokow TK do zignorowania.";
            status_banner = out_msg;
            return false;
        }
        const int cost = legal_hierarchy >= 2 ? 18 : (legal_hierarchy == 0 ? 8 : 12);
        if (bridge.get_pc() < static_cast<float>(cost)) {
            out_msg = "Ignorowanie wyroku TK kosztuje 12 PC (masz za malo).";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(static_cast<float>(cost));
        courts.mark_ignored(idx);
        regime.regime_legitimacy = std::max(0, regime.regime_legitimacy - (legal_hierarchy >= 2 ? 28 : (legal_hierarchy == 0 ? 12 : 20)));
        regime.institutional_resistance = std::min(100, regime.institutional_resistance + (legal_hierarchy >= 2 ? 12 : 8));
        regime.international_sanctions = std::min(100, regime.international_sanctions + 10);
        courts.pending_neuron_effects.push_back({"Democracy", -0.15f});
        courts.pending_neuron_effects.push_back({"Corruption", +0.05f});
        courts.pending_neuron_effects.push_back({"ForeignRelations", -0.04f});
        out_msg = "ZIGNOROWANO WYROK TK (-12 PC, -20 legitymizacji, +10 sankcji, -Demokracja).";
        status_banner = out_msg;
        save_state();
        return true;
    }

    void step_courts() {
        int closed_before = 0;
        for (const auto& c : courts.docket)
            if (c.status == d4gse::courts::CaseStatus::VERDICT_STRUCK ||
                c.status == d4gse::courts::CaseStatus::VERDICT_UPHELD) ++closed_before;
        courts.step(turn);
        courts.apply_lawfulness_effects();
        // Auto-skarga opozycji do TK na ustawy naruszajace media/sady/dlug (tylko po faktycznych ustawach od tury 2)
        if (turn >= 2 && !courts.has_open_case(d4gse::courts::CourtType::CONSTITUTIONAL_TRIBUNAL, d4gse::courts::CaseType::CONSTITUTIONAL_REVIEW)) {
            int opp_seats = 0;
            for (const auto& p : parties) if (p.status == PartyStatus::OPPOSITION) opp_seats += p.seats;
            if (opp_seats * 5 >= std::max(1, total_seats) * 2 && !history.empty()) {
                const auto& last_h = history.front();
                if (last_h.passed && !last_h.policy_id.empty() &&
                    (last_h.policy_id.find("Media") != std::string::npos ||
                     last_h.policy_id.find("Police") != std::string::npos ||
                     last_h.policy_id.find("Court") != std::string::npos)) {
                    courts.open_case(d4gse::courts::CourtType::CONSTITUTIONAL_TRIBUNAL,
                        d4gse::courts::CaseType::CONSTITUTIONAL_REVIEW, turn, -1, -1,
                        "Skarga Opozycji: " + last_h.title, 62.0f, "Kluby Opozycji",
                        "Art. 14 i Art. 45 Konstytucji (prawa obywatelskie)");
                    courts.docket.back().policy_id = last_h.policy_id;
                }
            }
        }
        int closed_after = 0;
        for (const auto& c : courts.docket)
            if (c.status == d4gse::courts::CaseStatus::VERDICT_STRUCK ||
                c.status == d4gse::courts::CaseStatus::VERDICT_UPHELD) ++closed_after;
        if (closed_after > closed_before) {
            // Reakcje na swieze wyroki.
            for (const auto& c : courts.docket) {
                if (c.turn_closed != turn) continue;
                if (c.type == d4gse::courts::CaseType::MINISTER_TRIAL &&
                    c.status == d4gse::courts::CaseStatus::VERDICT_STRUCK) {
                    if (c.minister_slot >= 0 && c.minister_slot < static_cast<int>(cabinet.size())) {
                        auto& sl = cabinet[static_cast<size_t>(c.minister_slot)];
                        vacate_cabinet_slot(sl);
                        current_term_stats.minister_resignations++;
                        regime.regime_legitimacy = std::min(100, regime.regime_legitimacy + 6);
                        status_banner = "WYROK TRYBUNALU STANU: minister skazany i zdymisjonowany (+6 legitymizacji).";
                    }
                } else if (c.type == d4gse::courts::CaseType::MINISTER_TRIAL &&
                           c.status == d4gse::courts::CaseStatus::VERDICT_UPHELD) {
                    regime.regime_legitimacy = std::max(0, regime.regime_legitimacy - 4);
                    status_banner = "WYROK TRYBUNALU STANU: minister uniewinniony (-4 legitymizacji).";
                } else if (c.type == d4gse::courts::CaseType::CONSTITUTIONAL_REVIEW &&
                           c.status == d4gse::courts::CaseStatus::VERDICT_STRUCK) {
                    regime.pm_approval = std::max(5, regime.pm_approval - 4);
                    regime.institutional_resistance = std::min(100, regime.institutional_resistance + 5);
                    if (c.policy_id.empty()) {
                        regime.judiciary_mode = 0; // TK przywraca konstytucyjny standard niezawislosci
                        courts.pending_neuron_effects.push_back({"Democracy", +0.02f});
                    }
                    status_banner = "WYROK TK (UCHYLENIE): " + c.subject + " -> realny skutek w D4 (-4 zaufania PM)!";
                } else if (c.type == d4gse::courts::CaseType::ELECTION_VALIDITY &&
                           c.status == d4gse::courts::CaseStatus::VERDICT_STRUCK) {
                    regime.regime_legitimacy = std::max(0, regime.regime_legitimacy - 20);
                    if (regime.current_def().election_mode != d4gse::regime::ElectionMode::ELECTIONS_SUSPENDED)
                        court_ordered_election_pending = true;
                    status_banner = "SAD NAJWYZSZY UNIEWAZNIL WYBORY! Kryzys legitymizacji (-20); zarzadzono ponowne wybory.";
                } else if (c.type == d4gse::courts::CaseType::CONSTITUTIONAL_REVIEW &&
                           c.status == d4gse::courts::CaseStatus::VERDICT_STRUCK) {
                    regime.pm_approval = std::max(5, regime.pm_approval - 4);
                    regime.institutional_resistance = std::min(100, regime.institutional_resistance + 5);
                    if (c.policy_id.empty()) {
                        regime.judiciary_mode = 0; // TK przywraca konstytucyjny standard niezawislosci
                        courts.pending_neuron_effects.push_back({"Democracy", +0.02f});
                    }
                    status_banner = "WYROK TK (UCHYLENIE): " + c.subject + " -> realny skutek w D4 (-4 zaufania PM)!";
                } else if (c.type == d4gse::courts::CaseType::ELECTION_VALIDITY &&
                           c.status == d4gse::courts::CaseStatus::VERDICT_UPHELD) {
                    regime.regime_legitimacy = std::min(100, regime.regime_legitimacy + 5);
                } else if (c.type == d4gse::courts::CaseType::COMPETENCE_DISPUTE) {
                    if (c.verdict == 2) {
                        regime.exec_conflict.head_vs_pm = std::max(5, regime.exec_conflict.head_vs_pm - 20);
                        regime.exec_conflict.head_vs_sejm = std::max(5, regime.exec_conflict.head_vs_sejm - 14);
                        regime.regime_legitimacy = std::min(100, regime.regime_legitimacy + 3);
                        regime.pm_approval = std::max(10, regime.pm_approval - 3);
                        status_banner = "SAD NAJWYZSZY PRZYZNAL RACJE GLOWIE PANSTWA: rozstrzygniecie kompetencji zapisano i obnizono konflikt.";
                    } else {
                        regime.exec_conflict.head_vs_pm = std::max(5, regime.exec_conflict.head_vs_pm - 10);
                        regime.exec_conflict.head_vs_sejm = std::max(5, regime.exec_conflict.head_vs_sejm - 6);
                        regime.regime_legitimacy = std::min(100, regime.regime_legitimacy + 3);
                        regime.pm_approval = std::min(100, regime.pm_approval + 3);
                        status_banner = "SAD NAJWYZSZY PRZYZNAL RACJE RZADOWI: granice kompetencji zostaly potwierdzone.";
                    }
                }
            }
        }
    }

    bool consume_court_ordered_election() {
        const bool pending = court_ordered_election_pending;
        court_ordered_election_pending = false;
        return pending;
    }

    bool start_inquiry(int slot_idx, d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (slot_idx < 0 || slot_idx >= static_cast<int>(cabinet.size())) return false;
        if (inquiries_this_term >= 2) {
            out_msg = "Limit 2 komisji sledczych na kadencje wyczerpany (11.6).";
            status_banner = out_msg;
            return false;
        }
        const auto& sl = cabinet[slot_idx];
        for (const auto& iq : inquiries) {
            if (iq.active && iq.target_portfolio == sl.key) {
                out_msg = "Komisja sledcza ds. " + sl.title_pl + " juz pracuje.";
                status_banner = out_msg;
                return false;
            }
        }
        const int cost = 8;
        if (bridge.get_pc() < static_cast<float>(cost)) {
            out_msg = "Za malo PC na powolanie Komisji Sledczej (potrzeba 8 PC).";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(static_cast<float>(cost));
        ParliamentaryInquiry inq;
        inq.id = "INQ-" + std::to_string(turn) + "-" + sl.key;
        inq.title_pl = "Komisja Sledcza: " + sl.title_pl;
        inq.target_portfolio = sl.key;
        inq.turns_left = 3;
        inq.corruption_evidence = 25 + (sl.scandal_active ? 35 : 0);
        inq.active = true;
        inq.concluded = false;
        inquiries.push_back(std::move(inq));
        inquiries_this_term++;
        save_state();
        out_msg = "Powolano " + inquiries.back().title_pl + " (3 tury przesluchan).";
        status_banner = out_msg;
        return true;
    }

    static const char* committee_name(int id) {
        switch (std::clamp(id, 0, 4)) {
            case 0: return "Komisja Budzetowa";
            case 1: return "Komisja Gospodarcza";
            case 2: return "Komisja Prawna i Ustrojowa";
            case 3: return "Komisja Spoleczna";
            default: return "Komisja Bezpieczenstwa";
        }
    }

    int opposition_seats_total() const {
        int opp = 0;
        for (const auto& p : parties) {
            if (p.status == PartyStatus::OPPOSITION) opp += p.seats;
        }
        return opp;
    }

    bool requires_committee_review(const Bill& b) const {
        if (committee_role <= 0 || b.is_opposition_bill || b.type == BillType::SNAP_ELECTION)
            return false;
        if (total_seats <= 0) return false;
        return committee_role >= 2 || opposition_seats_total() * 4 >= total_seats;
    }

    void step_opposition_boycott() {
        if (opposition_boycott_turns_left > 0) {
            --opposition_boycott_turns_left;
            if (opposition_boycott_turns_left == 0) opposition_boycott_cooldown = 5;
            save_state();
            return;
        }
        if (opposition_boycott_cooldown > 0) {
            --opposition_boycott_cooldown;
            return;
        }
        const bool minority_government = total_seats > 0 && government_seats() * 2 <= total_seats;
        const bool meaningful_opposition = total_seats > 0 && opposition_seats_total() * 4 >= total_seats;
        if (!minority_government || !meaningful_opposition || regime.regime_legitimacy > 45)
            return;
        uint32_t h = 2166136261u ^ campaign_seed ^ static_cast<uint32_t>(turn * 2654435761u);
        h ^= static_cast<uint32_t>(opposition_seats_total() * 2246822519u);
        h *= 16777619u;
        if (h % 100u >= 15u) return;
        opposition_boycott_turns_left = 1 + static_cast<int>((h >> 8) % 2u);
        status_banner = "OPOZYCJA BOJKOTUJE POSIEDZENIA przez " +
            std::to_string(opposition_boycott_turns_left) + " tury (limit 2; przerwa 5 tur).";
        save_state();
    }

    void load_d4gse_phase1_data() {
        auto paths = read_paths_ini();
        auto resolve_data_file = [&](const std::string& rel) -> std::string {
            if (!paths.second.empty()) {
                std::string p = paths.second + "\\" + rel;
                if (std::ifstream(p).good()) return p;
            }
            if (!paths.first.empty()) {
                std::string p = paths.first + "\\" + rel;
                if (std::ifstream(p).good()) return p;
            }
            return rel;
        };
        std::string ev_path = resolve_data_file("data\\d4gse\\events.ini");
        std::ifstream ef(ev_path);
        if (ef) {
            custom_events.clear();
            CustomEventDef cur;
            bool in_ev = false;
            std::string ln;
            while (std::getline(ef, ln)) {
                if (!ln.empty() && ln.back() == '\r') ln.pop_back();
                if (ln.empty() || ln[0] == '#') continue;
                if (ln[0] == '[') {
                    if (in_ev && !cur.id.empty()) custom_events.push_back(cur);
                    cur = CustomEventDef{};
                    in_ev = (ln.rfind("[event_", 0) == 0);
                    continue;
                }
                if (!in_ev) continue;
                size_t eq = ln.find('=');
                if (eq == std::string::npos) continue;
                std::string k = ln.substr(0, eq), v = ln.substr(eq + 1);
                if (k == "id") cur.id = v;
                else if (k == "title_pl") cur.title_pl = v;
                else if (k == "cooldown_turns") cur.cooldown_turns = std::max(1, std::atoi(v.c_str()));
                else if (k == "trigger") cur.trigger_expr = v;
                else if (k == "effect_legitimacy") cur.effect_legitimacy = std::atoi(v.c_str());
                else if (k == "effect_friction") cur.effect_friction = std::atoi(v.c_str());
                else if (k == "effect_resistance") cur.effect_resistance = std::atoi(v.c_str());
                else if (k == "effect_revolution") cur.effect_revolution = std::atoi(v.c_str());
                else if (k == "effect_fx") cur.effect_fx = std::strtof(v.c_str(), nullptr);
                else if (k == "effect_rating") cur.effect_rating = std::atoi(v.c_str());
                else if (k == "effect_inflation") cur.effect_inflation = std::strtof(v.c_str(), nullptr);
                else if (k == "effect_rate") cur.effect_rate = std::strtof(v.c_str(), nullptr);
            }
            if (in_ev && !cur.id.empty()) custom_events.push_back(cur);
        }
        std::string fam_path = resolve_data_file("data\\d4gse\\policy_families.csv");
        std::ifstream ff(fam_path);
        if (ff) {
            policy_families.clear();
            std::string ln;
            std::getline(ff, ln); // header
            while (std::getline(ff, ln)) {
                if (!ln.empty() && ln.back() == '\r') ln.pop_back();
                if (ln.empty()) continue;
                std::stringstream ss(ln);
                PolicyFamilyInfo pf;
                std::string cid;
                std::getline(ss, pf.family_id, ',');
                std::getline(ss, pf.name_pl, ',');
                std::getline(ss, cid, ',');
                std::getline(ss, pf.prereq_id, ',');
                std::getline(ss, pf.opposite_id, ',');
                pf.committee_id = std::clamp(std::atoi(cid.c_str()), 0, 4);
                if (!pf.family_id.empty()) policy_families.push_back(std::move(pf));
            }
        }
        std::string const_path = resolve_data_file("data\\d4gse\\constitution_articles.csv");
        if (!constitution.load_csv(const_path))
            constitution.seed_builtin();
    }

    std::string family_id_for_policy(const std::string& policy_id, const std::string& dept) const {
        std::string lo = to_lower_ascii(policy_id);
        if (lo.find("media") != std::string::npos || lo.find("propaganda") != std::string::npos ||
            lo.find("censor") != std::string::npos || lo.find("press") != std::string::npos)
            return "media_propaganda";
        if (lo.find("rareearth") != std::string::npos || lo.find("rawmaterial") != std::string::npos ||
            lo.find("lithium") != std::string::npos || lo.find("resource") != std::string::npos)
            return "strategic_resources";
        if (lo.find("rpp") != std::string::npos || lo.find("centralbank") != std::string::npos ||
            lo.find("interest") != std::string::npos)
            return "monetary_rpp";
        if (lo.find("judic") != std::string::npos || lo.find("court") != std::string::npos ||
            lo.find("tribunal") != std::string::npos)
            return "justice_rule_of_law";
        if (dept == "ECONOMY") return "fiscal_tax";
        if (dept == "WELFARE") return "welfare_social";
        if (dept == "PUBLICSERVICES") return "healthcare";
        if (dept == "LAWANDORDER") return "defense_security";
        return "";
    }

    bool check_policy_family_dependencies(const std::string& policy_id, const std::string& dept,
                                          std::string& out_reason, std::string& out_unlock_path) const {
        if (policy_families.empty() || policy_id.empty()) return true;
        std::string fid = family_id_for_policy(policy_id, dept);
        if (fid.empty()) return true;
        for (const auto& pf : policy_families) {
            if (pf.family_id != fid) continue;
            if (!pf.prereq_id.empty() && pf.prereq_id != policy_id) {
                auto it_pr = tracked.find(pf.prereq_id);
                if (it_pr == tracked.end() || it_pr->second.committed_active == 0) {
                    std::string pr_title = policy_title(pf.prereq_id);
                    out_reason = "BLOKADA RODZINY (" + pf.name_pl + "): Wymaga aktywnej ustawy '" + pr_title + "'.";
                    out_unlock_path = "Sciezka odblokowania: 1) Wdroz '" + pr_title + "' -> 2) Przeglosuj '" + policy_title(policy_id) + "'.";
                    return false;
                }
            }
            if (!pf.opposite_id.empty() && pf.opposite_id != policy_id) {
                auto it_op = tracked.find(pf.opposite_id);
                if (it_op != tracked.end() && it_op->second.committed_active != 0) {
                    std::string op_title = policy_title(pf.opposite_id);
                    out_reason = "KONFLIKT RODZINY (" + pf.name_pl + "): Wyklucza sie z aktywna ustawa '" + op_title + "'.";
                    out_unlock_path = "Sciezka odblokowania: 1) Wycofaj (Cancel) '" + op_title + "' -> 2) Przeglosuj '" + policy_title(policy_id) + "'.";
                    return false;
                }
            }
        }
        return true;
    }

    void step_custom_events_and_drift(float corruption = 0.20f) {
        // 1. Small, party-specific ideological drift & split risk warning.
        for (auto& p : parties) {
            if (p.status == PartyStatus::BANNED || p.seats <= 0) continue;
            uint32_t drift_hash = 2166136261u ^ campaign_seed ^ static_cast<uint32_t>(turn * 2654435761u);
            for (unsigned char ch : p.id) {
                drift_hash ^= ch;
                drift_hash *= 16777619u;
            }
            for (size_t axis = 0; axis < p.ideology.size(); ++axis) {
                uint32_t axis_hash = drift_hash ^ static_cast<uint32_t>((axis + 1) * 2246822519u);
                axis_hash ^= axis_hash >> 16;
                axis_hash *= 0x7feb352du;
                axis_hash ^= axis_hash >> 15;
                const float drift = (axis_hash & 1u) ? 0.005f : -0.005f;
                p.ideology[axis] = std::clamp(p.ideology[axis] + drift, -1.0f, 1.0f);
            }
            if (p.relationship < 25 && p.seats > 30) {
                coalition_friction = std::min(100, coalition_friction + 2);
            }
        }
        // 2. Shadow cabinet Question Time (every 3 turns)
        if (!shadow_cabinet.empty() && turn > 0 && (turn % 3 == 0) && regime.pm_approval < 55) {
            regime.regime_legitimacy = std::max(0, regime.regime_legitimacy - 1);
        }
        // 3. Custom events (max 1 per turn)
        if (last_custom_event_turn == turn || custom_events.empty()) return;
        for (auto& ev : custom_events) {
            if (turn - ev.last_fired_turn < ev.cooldown_turns) continue;
            bool trig = false;
            if (ev.trigger_expr == "coalition_friction>35" && coalition_friction > 35) trig = true;
            else if (ev.trigger_expr == "judiciary_independence>60" && regime.institutions[1].independence() > 60) trig = true;
            else if (ev.trigger_expr == "opp_seats_pct>=25" && total_seats > 0 && opposition_seats_total() * 4 >= total_seats) trig = true;
            else if (ev.trigger_expr == "debt>0.60" && economy.d4_debt > 0.60f) trig = true;
            else if (ev.trigger_expr == "trade_balance>2.0" && economy.trade_balance_pct > 2.0f) trig = true;
            else if (ev.trigger_expr == "regions_control>65" && regime.institutions[6].control > 65) trig = true;
            else if (ev.trigger_expr == "pm_approval<45" && regime.pm_approval < 45) trig = true;
            else if (ev.trigger_expr == "sector_energy<40" && economy.sectors_12[1] < 40) trig = true;
            else if (ev.trigger_expr == "inflation>0.35" && economy.d4_inflation > 0.35f) trig = true;
            else if (ev.trigger_expr == "corruption>0.35" && corruption > 0.35f) trig = true;
            else if (ev.trigger_expr == "sanctions>40" && regime.international_sanctions > 40) trig = true;
            else if (ev.trigger_expr == "legitimacy<50" && regime.regime_legitimacy < 50) trig = true;
            if (trig) {
                ev.last_fired_turn = turn;
                last_custom_event_turn = turn;
                regime.regime_legitimacy = std::clamp(regime.regime_legitimacy + ev.effect_legitimacy, 0, 100);
                coalition_friction = std::clamp(coalition_friction + ev.effect_friction, 0, 100);
                regime.institutional_resistance = std::clamp(regime.institutional_resistance + ev.effect_resistance, 0, 100);
                regime.revolution_risk = std::clamp(regime.revolution_risk + ev.effect_revolution, 0, 100);
                economy.fx_reserves_mld = std::max(8.0f, economy.fx_reserves_mld + ev.effect_fx);
                if (ev.effect_rating != 0)
                    economy.credit_rating = std::clamp(economy.credit_rating - ev.effect_rating, 0, 6);
                if (std::fabs(ev.effect_inflation) > 1e-4f)
                    economy.d4_inflation = std::clamp(economy.d4_inflation + ev.effect_inflation, 0.0f, 1.0f);
                if (std::fabs(ev.effect_rate) > 1e-4f)
                    economy.interest_rate_pct = std::clamp(economy.interest_rate_pct + ev.effect_rate, 0.5f, 18.0f);

                std::string eff_s;
                auto add_eff = [&](const std::string& label) {
                    if (!eff_s.empty()) eff_s += " | ";
                    eff_s += label;
                };
                if (ev.effect_legitimacy != 0) add_eff("Legitymizacja " + std::string(ev.effect_legitimacy > 0 ? "+" : "") + std::to_string(ev.effect_legitimacy));
                if (ev.effect_friction != 0) add_eff("Tarcie " + std::string(ev.effect_friction > 0 ? "+" : "") + std::to_string(ev.effect_friction));
                if (ev.effect_resistance != 0) add_eff("Opor inst. " + std::string(ev.effect_resistance > 0 ? "+" : "") + std::to_string(ev.effect_resistance));
                if (ev.effect_revolution != 0) add_eff("Rewolucja " + std::string(ev.effect_revolution > 0 ? "+" : "") + std::to_string(ev.effect_revolution));
                if (std::fabs(ev.effect_fx) > 0.05f) add_eff("Rezerwy FX " + std::string(ev.effect_fx > 0 ? "+" : "") + std::to_string(static_cast<int>(ev.effect_fx)) + " mld");
                if (ev.effect_rating > 0) add_eff("Poprawa ratingu o " + std::to_string(ev.effect_rating) + " szczebel");
                else if (ev.effect_rating < 0) add_eff("Pogorszenie ratingu o " + std::to_string(-ev.effect_rating) + " szczebel");
                if (std::fabs(ev.effect_inflation) > 1e-4f) add_eff("Inflacja " + std::string(ev.effect_inflation > 0 ? "+" : "") + std::to_string(static_cast<int>(std::lround(ev.effect_inflation * 100.0f))) + "%");
                if (std::fabs(ev.effect_rate) > 0.05f) add_eff("Stopy RPP +" + std::to_string(ev.effect_rate).substr(0, 4) + "%");
                if (eff_s.empty()) eff_s = "Skutki polityczne zarejestrowane w Sejmie.";

                pending_event_modal = {true, ev.id, ev.title_pl, ev.trigger_expr, eff_s, turn};
                event_history.insert(event_history.begin(), {turn, ev.id, ev.title_pl, eff_s});
                if (event_history.size() > 30) event_history.pop_back();
                status_banner = "WYDARZENIE: " + ev.title_pl;
                break;
            }
        }
    }

    // 11.7: inicjatywa obywatelska - 100k podpisow omija kolejke rzadowa.
    bool step_citizen_initiative(const std::vector<d4gse::engine::LivePolicy>& live_policies) {
        if (civic_initiative_threshold <= 0) return false;
        citizen_signatures += 6000 + static_cast<long long>(regime.regime_legitimacy) * 40;
        if (citizen_signatures < civic_initiative_threshold || citizen_initiative_ready) return false;
        if (maybe_generate_opposition_bill(live_policies)) {
            citizen_initiative_ready = true;
            status_banner = "INICJATYWA OBYWATELSKA: 100 000 podpisow! Projekt trafil do Sejmu poza kolejka rzadowa.";
            return true;
        }
        return false;
    }

    void ensure_media_outlets() {
        if (media_outlets.empty()) {
            media_outlets = {
                {"Telewizja Publiczna", 32, +0.25f, true},
                {"Dziennik Niezalezny", 26, -0.20f, false},
                {"Portal Obywatelski", 22, -0.10f, false},
                {"Sieci Spolecznosciowe", 20, 0.0f, false}
            };
        }
        const int ctrl = regime.institutions[4].control;
        media_outlets[0].bias = std::clamp((ctrl - 40) / 60.0f, -0.2f, 1.0f);
        media_outlets[0].reach_pct = std::clamp(22 + ctrl / 5, 15, 48);
        const int rem = std::max(10, 100 - media_outlets[0].reach_pct);
        media_outlets[1].reach_pct = rem * 38 / 100;
        media_outlets[2].reach_pct = rem * 32 / 100;
        media_outlets[3].reach_pct = std::max(5, rem - media_outlets[1].reach_pct - media_outlets[2].reach_pct);
    }

    bool run_campaign_action(int kind, d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (kind == 2) {
            if (bridge.get_pc() < 4.0f) {
                out_msg = "Propaganda Medialna wymaga 4 PC.";
                status_banner = out_msg;
                return false;
            }
            bridge.spend_pc(4.0f);
            ensure_media_outlets();
            const bool free_media = (regime.media_freedom_mode == 0);
            const float win_boost = free_media ? 0.045f : 0.085f;
            bridge.apply_neuron_delta("_winning_", win_boost);
            election_campaign_momentum = std::clamp(election_campaign_momentum + 0.05f, -0.15f, 0.25f);
            if (free_media) {
                coalition_friction = std::min(100, coalition_friction + 6);
                regime.regime_legitimacy = std::max(0, regime.regime_legitimacy - 2);
            }
            out_msg = "Propaganda Medialna (-4 PC): +" + std::to_string(static_cast<int>(win_boost * 100.0f)) +
                      "% poparcia w D4" + (free_media ? " (wolne media: -2 legitymacji)" : " (media kontrolowane: pelna moc)");
            status_banner = out_msg;
            save_state();
            return true;
        }
        if (kind == 3) {
            if (bridge.get_pc() < 5.0f || economy.fx_reserves_mld < 3.0f) {
                out_msg = "Triki Wyborcze wymagaja 5 PC i 3 mld FX.";
                status_banner = out_msg;
                return false;
            }
            bridge.spend_pc(5.0f);
            economy.fx_reserves_mld = std::max(0.0f, economy.fx_reserves_mld - 3.0f);
            bridge.apply_neuron_delta("_winning_", 0.14f);
            election_campaign_momentum = std::clamp(election_campaign_momentum + 0.09f, -0.15f, 0.28f);
            regime.revolution_risk = std::min(100, regime.revolution_risk + 12);
            regime.international_sanctions = std::min(100, regime.international_sanctions + 10);
            regime.regime_legitimacy = std::max(0, regime.regime_legitimacy - 5);
            if (!cabinet.empty() && regime.media_freedom_mode == 0)
                cabinet[static_cast<size_t>(turn) % cabinet.size()].scandal_active = true;
            courts.pending_neuron_effects.push_back({"Democracy", -0.025f});
            out_msg = "Triki Wyborcze (-5 PC, -3 mld FX): +14% poparcia D4! (+12 rew., +10 sankcji)";
            status_banner = out_msg;
            save_state();
            return true;
        }
        if (bridge.get_pc() < 2.0f) {
            out_msg = "Akcja kampanii wyborczej wymaga 2 PC.";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(2.0f);
        ensure_media_outlets();
        if (election_campaign_stage == 0) election_campaign_stage = 1;
        else if (election_campaign_stage == 1) election_campaign_stage = 2;
        const float media_mult = 1.0f + (regime.media_pluralism_guard ? 0.0f : 0.15f);
        const float delta = (kind == 0 ? 0.035f : 0.045f) * media_mult;
        election_campaign_momentum = std::clamp(election_campaign_momentum + delta, -0.15f, 0.25f);
        courts.pending_neuron_effects.push_back({"Democracy", +0.01f});
        out_msg = (kind == 0 ? "Debata Telewizyjna" : "Wiec Wyborczy") +
                  std::string(" (-2 PC, Etap ") + std::to_string(election_campaign_stage) +
                  "/2): impet kampanii +" + std::to_string(static_cast<int>(election_campaign_momentum * 100.0f)) + "%!";
        status_banner = out_msg;
        save_state();
        return true;
    }

    // 11.7: rozlam partii przy relacji < 20 i 30+ mandatach + mapper glosow.
    bool maybe_party_split() {
        ensure_media_outlets();
        for (size_t i = 0; i < parties.size(); ++i) {
            Party& p = parties[i];
            if (p.status == PartyStatus::BANNED || p.seats < 30) continue;
            if (p.relationship >= 20) continue;
            if (p.id == player_party_id) continue;
            uint32_t h = 2166136261u ^ static_cast<uint32_t>(static_cast<int>(i) * 2654435761u) ^
                         static_cast<uint32_t>(turn);
            if ((h % 100u) >= 25u) continue;
            Party np;
            np.id = p.id + "_SPLIT" + std::to_string(turn);
            np.name = p.name + " (Rozlam)";
            np.sim_ptr = 0; // bezpieczny rozlam bez dereferencji w RAM D4
            np.seats = p.seats / 2;
            p.seats -= np.seats;
            int split_votes = p.last_election_votes / 2;
            p.last_election_votes -= split_votes;
            np.last_election_votes = split_votes;
            np.status = PartyStatus::OPPOSITION;
            np.relationship = 55;
            np.ideology = p.ideology;
            np.ideology[0] = std::clamp(np.ideology[0] + 0.15f, -1.0f, 1.0f);
            np.r = static_cast<int>((p.r + 90) % 256);
            np.g = static_cast<int>((p.g + 60) % 256);
            np.b = static_cast<int>((p.b + 120) % 256);
            parties.push_back(std::move(np));
            rebuild_mps();
            status_banner = "ROZLAM PARTII: z " + p.name + " odchodzi nowa frakcja (" +
                            std::to_string(parties.back().seats) + " mandatow).";
            save_state();
            return true;
        }
        return false;
    }

    // 11.7: lobby i korupcja - korporacje kupuja glosy, ryzyko skandalu.
    void step_lobbying() {
        lobby_pressure = std::clamp(lobby_pressure + 1, 0, 100);
        if (turn % 5 != 0) return;
        uint32_t h = 2166136261u ^ static_cast<uint32_t>(turn * 2654435761u);
        if ((h % 100u) < 20u && parties.size() > 1) {
            int idx = static_cast<int>(h % parties.size());
            parties[static_cast<size_t>(idx)].relationship =
                std::max(0, parties[static_cast<size_t>(idx)].relationship - 6);
            coalition_friction = std::min(100, coalition_friction + 3);
            courts.pending_neuron_effects.push_back({"Corruption", +0.01f});
            status_banner = "SKANDAL LOBBINGOWY: korporacje kupowaly glosy w partii " +
                            parties[static_cast<size_t>(idx)].name + " (+korupcja, +tarcia).";
            lobby_pressure = std::max(0, lobby_pressure - 30);
        }
    }

    void step_inquiries_and_pacts(float corruption = 0.20f) {
        step_custom_events_and_drift(corruption);
        if (pm_appointment_cooldown_turns_left > 0) pm_appointment_cooldown_turns_left--;
        if (regime.institutional_lag_turns > 0)
            regime.institutional_lag_turns--;
        if (presidential_campaign_cooldown > 0) presidential_campaign_cooldown--;
        if (head_initiative_cooldown > 0) head_initiative_cooldown--;
        if (pardon_cooldown > 0) pardon_cooldown--;
        if (regime.presidential_election_cooldown_turns_left > 0)
            regime.presidential_election_cooldown_turns_left--;
        const auto prof = regime.active_profile(president_selection);
        if (prof.has_presidential_campaign && regime.presidential_election_turns_left <= 3) {
            ensure_presidential_candidates();
        }
        if (prof.has_elections && prof.head_kind != d4gse::regime::HeadOfStateKind::MONARCH &&
            regime.presidential_election_turns_left > 0) {
            regime.presidential_election_turns_left--;
            if (regime.presidential_election_turns_left == 0) {
                std::string pmsg;
                run_presidential_election(nullptr, pmsg);
            }
        }
        if (coalition_pact.active) {
            coalition_pact.turns_remaining--;
            coalition_pact.review_countdown--;
            coalition_pact.joint_votes_total++;
            if (coalition_friction < 35) coalition_pact.joint_votes_ok++;
            if (coalition_pact.review_countdown <= 0) {
                coalition_pact.review_countdown = 4; // G4: przeglad KPI co 4 tury
                bool hard_ok = true;
                if (coalition_pact.policy_commitment_id == "__CABINET_MINISTER__") {
                    hard_ok = false;
                    for (const auto& sl : cabinet) {
                        if (sl.party_id == coalition_pact.partner_party_id) { hard_ok = true; break; }
                    }
                }
                if (hard_ok) {
                    coalition_pact.partner_satisfaction = std::min(100, coalition_pact.partner_satisfaction + 6);
                    coalition_pact.fulfilled_promises++;
                } else {
                    coalition_pact.partner_satisfaction = std::max(0, coalition_pact.partner_satisfaction - 12);
                }
                int partner_rel = 50;
                const Party* partner_ptr = nullptr;
                for (const auto& p : parties) {
                    if (p.id == coalition_pact.partner_party_id) { partner_rel = p.relationship; partner_ptr = &p; break; }
                }
                const int vote_ratio = coalition_pact.joint_votes_total > 0
                    ? (coalition_pact.joint_votes_ok * 100 / coalition_pact.joint_votes_total) : 75;
                if (partner_rel < 42 || coalition_friction > 45 || coalition_pact.partner_satisfaction < 45) {
                    coalition_friction = std::min(100, coalition_friction + 6);
                    coalition_pact.partner_satisfaction = std::max(0, coalition_pact.partner_satisfaction - 8);
                    coalition_pact.last_kpi_note = "KPI 4T: Spadek zaufania (" + std::to_string(vote_ratio) + "% wspolnych glosowan, +6 tarcia).";
                    status_banner = "PRZEGLAD KOALICJI (4T): Niskie zaufanie partnera " + coalition_pact.partner_name + " (+6 tarcia)!";
                } else if (vote_ratio >= 70 && coalition_pact.partner_satisfaction >= 60) {
                    coalition_pact.partner_satisfaction = std::min(100, coalition_pact.partner_satisfaction + 4);
                    coalition_pact.last_kpi_note = "KPI 4T: Stabilna wspolpraca (" + std::to_string(vote_ratio) + "% glosowan, +4 satysfakcji).";
                    regime.regime_legitimacy = std::min(100, regime.regime_legitimacy + 1);
                } else {
                    coalition_pact.last_kpi_note = "KPI 4T: Brak zmian (stabilne " + std::to_string(vote_ratio) + "% wspolnych glosowan).";
                }
                // Partner koalicyjny zglasza projekt co 4 tury
                if (partner_ptr && bills.size() < 10 && !tracked.empty()) {
                    Bill pb;
                    pb.bill_id = "COAL-" + partner_ptr->id + "-" + std::to_string(turn);
                    pb.policy_id = tracked.begin()->first;
                    pb.title = "[Partner: " + partner_ptr->name + "] Inicjatywa Koalicyjna";
                    pb.department = "ECONOMY";
                    pb.type = BillType::AMEND_POLICY;
                    pb.proposed_turn = turn;
                    pb.stage = BillStage::VOTING;
                    pb.proposer_party_id = partner_ptr->id;
                    pb.ideology = partner_ptr->ideology;
                    bills.push_back(std::move(pb));
                }
                // Spadek satysfakcji < 25% -> zerwanie koalicji i dymisje ministrow
                if (coalition_pact.partner_satisfaction < 25) {
                    for (auto& p : parties) {
                        if (p.id == coalition_pact.partner_party_id) {
                            p.status = PartyStatus::OPPOSITION;
                            break;
                        }
                    }
                    for (auto& sl : cabinet) {
                        if (sl.party_id == coalition_pact.partner_party_id) {
                            vacate_cabinet_slot(sl);
                            current_term_stats.minister_resignations++;
                        }
                    }
                    status_banner = "KRYZYS KOALICYJNY: " + coalition_pact.partner_name + " zerwal koalicje (satysfakcja < 25%)!";
                    coalition_pact.active = false;
                }
            }
            if (coalition_pact.turns_remaining <= 0) {
                coalition_pact.active = false;
                status_banner = "Wygasl Pakt Koalicyjny z " + coalition_pact.partner_name + ".";
            }
        }
        for (auto& iq : inquiries) {
            if (!iq.active || iq.concluded) continue;
            iq.turns_left--;
            iq.corruption_evidence = std::clamp(iq.corruption_evidence + 15, 0, 100);
            if (iq.turns_left <= 0) {
                iq.active = false;
                iq.concluded = true;
                if (iq.corruption_evidence >= 60) {
                    for (int si = 0; si < static_cast<int>(cabinet.size()); ++si) {
                        auto& sl = cabinet[static_cast<size_t>(si)];
                        if (sl.key == iq.target_portfolio) {
                            sl.scandal_active = true;
                            if (iq.corruption_evidence >= 70) {
                                courts.open_case(d4gse::courts::CourtType::STATE_TRIBUNAL,
                                    d4gse::courts::CaseType::MINISTER_TRIAL, turn, -1, si,
                                    "Wniosek Komisji Sledczej: " + sl.title_pl,
                                    static_cast<float>(iq.corruption_evidence),
                                    "Komisja Sledcza Sejmu", "Art. 25 Konstytucji (Trybunal Stanu)");
                                status_banner = "RAPORT KOMISJI (" + sl.title_pl + "): dowody >=70% -> skierowano do Trybunalu Stanu!";
                            } else {
                                status_banner = "RAPORT KOMISJI (" + sl.title_pl + "): Wykryto nieprawidlowosci! Wakat lub wotum!";
                            }
                            break;
                        }
                    }
                } else if (iq.corruption_evidence < 40) {
                    for (auto& sl : cabinet) {
                        if (sl.key == iq.target_portfolio && sl.scandal_active) {
                            sl.scandal_active = false;
                            status_banner = "RAPORT KOMISJI (" + sl.title_pl + "): oczyszczono ministra z zarzutow.";
                            break;
                        }
                    }
                } else {
                    regime.regime_legitimacy = std::min(100, regime.regime_legitimacy + 3);
                    status_banner = "RAPORT KOMISJI (" + iq.target_portfolio + "): Oczyszczono resort (+3 legitymizacji).";
                }
            }
        }
        step_courts();
    }

    bool maybe_generate_coalition_demand(const std::vector<d4gse::engine::LivePolicy>& live_policies) {
        if (active_demand.active) {
            active_demand.turns_remaining--;
            if (active_demand.turns_remaining <= 0) {
                for (auto& p : parties) {
                    if (p.id == active_demand.party_id && p.status == PartyStatus::COALITION) {
                        p.status = PartyStatus::OPPOSITION;
                        for (auto& sl : cabinet) {
                            if (sl.party_id == p.id) {
                                vacate_cabinet_slot(sl);
                                current_term_stats.minister_resignations++;
                            }
                        }
                        if (coalition_pact.active && coalition_pact.partner_party_id == p.id)
                            coalition_pact.active = false;
                        break;
                    }
                }
                status_banner = "ULTIMATUM KOALICYJNE WYGASLO! " + active_demand.party_name + " opuscila koalicje!";
                active_demand = CoalitionDemand{};
                save_state();
            }
            return false;
        }
        if (live_policies.empty() || (turn % 4) != 2) return false;
        std::vector<int> coal_idx;
        for (size_t i = 0; i < parties.size(); ++i) {
            if (parties[i].status == PartyStatus::COALITION && parties[i].seats > 0)
                coal_idx.push_back(static_cast<int>(i));
        }
        if (coal_idx.empty()) return false;
        campaign_seed ^= campaign_seed << 13;
        campaign_seed ^= campaign_seed >> 17;
        campaign_seed ^= campaign_seed << 5;
        const Party& partner = parties[coal_idx[campaign_seed % coal_idx.size()]];

        const d4gse::engine::LivePolicy* best_lp = nullptr;
        float best_score = -999.0f;
        bool want_repeal = false;
        for (const auto& lp : live_policies) {
            auto it_m = meta_db.find(lp.name);
            auto ideo = (it_m != meta_db.end()) ? it_m->second.ideology : infer_policy_ideology(lp.name, "ECONOMY", "");
            float al = dot_align(partner.ideology, ideo);
            if (lp.active == 0 && al > best_score) {
                best_score = al;
                best_lp = &lp;
                want_repeal = false;
            } else if (lp.active != 0 && -al > best_score && lp.val > 0.30f) {
                best_score = -al;
                best_lp = &lp;
                want_repeal = true;
            }
        }
        if (!best_lp) return false;

        active_demand.active = true;
        active_demand.party_id = partner.id;
        active_demand.party_name = partner.name;
        active_demand.policy_id = best_lp->name;
        active_demand.policy_title_pl = policy_title(best_lp->name);
        active_demand.policy_ptr = best_lp->ptr;
        active_demand.is_repeal = want_repeal;
        active_demand.target_slider = want_repeal ? std::max(0.10f, best_lp->val - 0.30f) : 0.65f;
        active_demand.turns_remaining = 3;
        status_banner = "ULTIMATUM KOALICYJNE: " + partner.name + " zada: " + active_demand.policy_title_pl + "!";
        save_state();
        return true;
    }

    bool resolve_coalition_demand(bool accept, d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (!active_demand.active) {
            out_msg = "Brak aktywnego ultimatum koalicyjnego.";
            return false;
        }
        if (accept) {
            if (active_demand.policy_ptr != 0) {
                bridge.write_policy_targ(active_demand.policy_ptr, active_demand.target_slider);
                bridge.write_policy_val(active_demand.policy_ptr, active_demand.target_slider);
                bridge.write_policy_imp(active_demand.policy_ptr, 1.0f);
            }
            for (auto& p : parties) {
                if (p.id == active_demand.party_id) {
                    p.whip_authority = std::min(1.0f, p.whip_authority + 0.08f);
                    break;
                }
            }
            out_msg = "Spelniono zadanie koalicjanta (" + active_demand.party_name + "): " + active_demand.policy_title_pl + ".";
            active_demand = CoalitionDemand{};
            status_banner = out_msg;
            bridge.refresh_top_strip();
            save_state();
            return true;
        }
        for (auto& p : parties) {
            if (p.id == active_demand.party_id && p.status == PartyStatus::COALITION) {
                p.status = PartyStatus::OPPOSITION;
                for (auto& sl : cabinet) {
                    if (sl.party_id == p.id) {
                        vacate_cabinet_slot(sl);
                        current_term_stats.minister_resignations++;
                    }
                }
                if (coalition_pact.active && coalition_pact.partner_party_id == p.id)
                    coalition_pact.active = false;
                break;
            }
        }
        coalition_friction += 2;
        out_msg = "Odrzucono ultimatum! " + active_demand.party_name + " opuscila koalicje.";
        active_demand = CoalitionDemand{};
        status_banner = out_msg;
        bridge.refresh_top_strip();
        save_state();
        return true;
    }

    bool appoint_prime_minister(size_t party_idx, d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (party_idx >= parties.size()) return false;
        const Party& p = parties[party_idx];
        if (p.status != PartyStatus::GOV_LEAD && p.status != PartyStatus::COALITION) {
            out_msg = "Premiera mozna powolac tylko z partii rzadzacej lub koalicyjnej.";
            status_banner = out_msg;
            return false;
        }
        if (pm_appointment_cooldown_turns_left > 0) {
            out_msg = "Rekonstrukcja rzadu jest zablokowana jeszcze przez " +
                std::to_string(pm_appointment_cooldown_turns_left) + " tur.";
            status_banner = out_msg;
            return false;
        }
        const std::string new_pm_name = "Premier (" + p.name + ")";
        if (regime.prime_minister_name == new_pm_name) {
            out_msg = "Ta partia juz wskazuje obecnego Premiera; wybierz innego koalicjanta przy rekonstrukcji.";
            status_banner = out_msg;
            return false;
        }
        const int cost = 2;
        if (bridge.get_pc() < static_cast<float>(cost)) {
            out_msg = "Za malo PC na rekonstrukcje rzadu i powolanie Premiera (2 PC).";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(static_cast<float>(cost));
        regime.prime_minister_name = new_pm_name;
        pm_appointment_cooldown_turns_left = 4;
        regime.pm_approval = std::min(100, regime.pm_approval + 10);
        coalition_friction = std::max(0, coalition_friction - 1);
        out_msg = "Powolano nowego Premiera z ramienia: " + p.name + " (-2 PC, +10 zaufania rzadu).";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool toggle_emergency_state(d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (regime.emergency_state == d4gse::regime::EmergencyState::NONE) {
            const int cost = 10;
            if (bridge.get_pc() < static_cast<float>(cost)) {
                out_msg = "Za malo PC na wprowadzenie Stanu Wyjatkowego (10 PC).";
                status_banner = out_msg;
                return false;
            }
            bridge.spend_pc(static_cast<float>(cost));
            regime.emergency_state = d4gse::regime::EmergencyState::STATE_OF_EMERGENCY;
            regime.regime_legitimacy = std::max(0, regime.regime_legitimacy - 10);
            regime.institutions[3].control = std::min(100, regime.institutions[3].control + 12);
            out_msg = "WPROWADZONO STAN WYJATKOWY (-10 PC, -10 legitymizacji, +12 kontroli sluzb).";
        } else {
            regime.emergency_state = d4gse::regime::EmergencyState::NONE;
            regime.regime_legitimacy = std::min(100, regime.regime_legitimacy + 6);
            out_msg = "Zniesiono Stan Wyjatkowy (+6 legitymizacji).";
        }
        status_banner = out_msg;
        save_state();
        return true;
    }

    void init_cabinet_and_pledges() {
        std::string gov_id = "gov", gov_name = "Partia Rzadzaca";
        for (const auto& p : parties) {
            if (p.status == PartyStatus::GOV_LEAD) { gov_id = p.id; gov_name = p.name; break; }
        }
        cabinet = {
            {"TAX", "Finanse i podatki", gov_id, gov_name, -1, "", 0, false},
            {"ECONOMY", "Gospodarka", gov_id, gov_name, -1, "", 0, false},
            {"WELFARE", "Opieka i swiadczenia", gov_id, gov_name, -1, "", 0, false},
            {"FOREIGNPOLICY", "Polityka zagraniczna", gov_id, gov_name, -1, "", 0, false},
            {"TRANSPORT", "Transport", gov_id, gov_name, -1, "", 0, false},
            {"LAWANDORDER", "Prawo i porzadek", gov_id, gov_name, -1, "", 0, false},
            {"PUBLICSERVICES", "Uslugi publiczne", gov_id, gov_name, -1, "", 0, false},
        };
        std::vector<int> appointed;
        for (auto& slot : cabinet) {
            auto candidate = std::find_if(mps.begin(), mps.end(), [&](const MP& mp) {
                return mp.is_minister && mp.party_id == slot.party_id &&
                    std::find(appointed.begin(), appointed.end(), mp.index) == appointed.end();
            });
            if (candidate == mps.end()) {
                candidate = std::find_if(mps.begin(), mps.end(), [&](const MP& mp) {
                    return mp.is_minister &&
                        std::any_of(parties.begin(), parties.end(), [&](const Party& p) {
                            return p.id == mp.party_id && (p.status == PartyStatus::GOV_LEAD || p.status == PartyStatus::COALITION);
                        }) && std::find(appointed.begin(), appointed.end(), mp.index) == appointed.end();
                });
            }
            if (candidate == mps.end()) continue;
            slot.mp_index = candidate->index;
            slot.minister_name = candidate->name;
            slot.party_id = candidate->party_id;
            for (const auto& p : parties) if (p.id == slot.party_id) { slot.party_name = p.name; break; }
            candidate->portfolio = slot.key;
            uint32_t h = campaign_seed ^ (static_cast<uint32_t>(candidate->index + 1) * 2654435761u);
            slot.competence = 40 + static_cast<int>(h % 61u);
            appointed.push_back(candidate->index);
        }
        std::string opp_id = "opp", opp_name = "Glowna Opozycja";
        int best_opp_seats = -1;
        for (const auto& p : parties) {
            if (p.status == PartyStatus::OPPOSITION && p.seats > best_opp_seats) {
                best_opp_seats = p.seats; opp_id = p.id; opp_name = p.name;
            }
        }
        shadow_cabinet = {
            {"TAX", "Cien: Finanse i podatki", opp_id, opp_name, -1, "", 0, false},
            {"ECONOMY", "Cien: Gospodarka", opp_id, opp_name, -1, "", 0, false},
            {"WELFARE", "Cien: Opieka", opp_id, opp_name, -1, "", 0, false},
            {"FOREIGNPOLICY", "Cien: Dyplomacja", opp_id, opp_name, -1, "", 0, false},
            {"TRANSPORT", "Cien: Transport", opp_id, opp_name, -1, "", 0, false},
            {"LAWANDORDER", "Cien: Prawo i porzadek", opp_id, opp_name, -1, "", 0, false},
            {"PUBLICSERVICES", "Cien: Uslugi publiczne", opp_id, opp_name, -1, "", 0, false},
        };
        pledges = {
            {"P1", "Uchwalic reforme ustrojowa lub gospodarcza", "NationalDevelopmentBank", false},
            {"P2", "Utrzymac niezaleznosc lub kontrole instytucji", "AntiCorruptionBureau", false},
            {"P3", "Zrealizowac sztandarowy projekt spoleczny", "SocialWelfareSafetyNet", false},
        };
    }

    bool resolve_judicial_block(bool ignore_court, d4gse::engine::GameBridge& bridge, std::string& out_msg, bool& out_apply_ram) {
        out_apply_ram = false;
        if (!pending_judicial_block.active) return false;
        if (!ignore_court) {
            int refund = std::max(0, pending_judicial_block.pc_spent / 2);
            if (refund > 0) bridge.spend_pc(static_cast<float>(-refund));
            regime.regime_legitimacy = std::min(100, regime.regime_legitimacy + 4);
            out_msg = "Uszanowano wyrok TK: ustawa wycofana (zwrot " + std::to_string(refund) + " PC, +4 legitymizacji).";
            pending_judicial_block.active = false;
            status_banner = out_msg;
            save_state();
            return true;
        }
        const int cost = 12;
        if (bridge.get_pc() < static_cast<float>(cost)) {
            out_msg = "Za malo PC na zignorowanie wyroku Trybunalu (potrzeba 12 PC).";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(static_cast<float>(cost));
        regime.regime_legitimacy = std::max(0, regime.regime_legitimacy - 20);
        regime.revolution_risk = std::min(100, regime.revolution_risk + 16);
        regime.institutions[1].legitimacy = std::max(0, regime.institutions[1].legitimacy - 15);
        out_apply_ram = true;
        out_msg = "ZIGNOROWANO WYROK TK! Ustawa wdrozone silowo (-12 PC, -20 legitymizacji, +16 ryzyka rewolucji)!";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool resolve_exec_veto(bool veto, d4gse::engine::GameBridge& bridge, std::string& out_msg, bool& out_apply_ram) {
        out_apply_ram = false;
        if (!pending_exec_veto.active) return false;
        if (!veto) {
            out_apply_ram = true;
            out_msg = "Glowa Panstwa podpisala ustawe: " + pending_exec_veto.bill.title + ".";
            status_banner = out_msg;
            save_state();
            return true;
        }
        const bool player_head = !player_party_id.empty() && regime.head_of_state_party_id == player_party_id;
        const int cost = player_head ? 6 : 0;
        if (cost > 0 && bridge.get_pc() < static_cast<float>(cost)) {
            out_msg = "Za malo PC na weto Glowy Panstwa (6 PC).";
            status_banner = out_msg;
            return false;
        }
        if (cost > 0) bridge.spend_pc(static_cast<float>(cost));
        regime.regime_legitimacy = std::max(0, regime.regime_legitimacy - 4);
        regime.exec_conflict.veto_streak++;
        Bill ov = pending_exec_veto.bill;
        ov.bill_id = "VETO-OVR-" + std::to_string(turn);
        ov.is_veto_override = true;
        ov.gov_stance = ov.is_opposition_bill ? VoteChoice::AGAINST : VoteChoice::FOR;
        const std::string veto_why = pending_exec_veto.summary;
        pending_exec_veto.active = false;
        if (regime.veto_power == 2) {
            out_msg = "WETO ABSOLUTNE! " + veto_why;
        } else {
            MajorityRule override_rule = (regime.veto_threshold >= 0.66f) ? MajorityRule::TWO_THIRDS
                                                                         : MajorityRule::THREE_FIFTHS;
            const char* rule_txt = (override_rule == MajorityRule::TWO_THIRDS) ? "2/3" : "3/5";
            ov.title = std::string("[Odrzucenie Weta ") + rule_txt + "] " + ov.title;
            ov.stage = BillStage::VOTING;
            ov.proposed_turn = turn;
            bills.push_back(std::move(ov));
            out_msg = "WETO PRZEKAZANE DO SEJMU (" + std::string(rule_txt) + "): zaglosuj w zakladce USTAWY. " + veto_why;
        }
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool assign_cabinet_minister(size_t slot_idx, size_t party_idx, d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (slot_idx >= cabinet.size() || party_idx >= parties.size()) return false;
        Party& p = parties[party_idx];
        if (p.status != PartyStatus::GOV_LEAD && p.status != PartyStatus::COALITION) {
            out_msg = "Resort mozna przydzielic tylko partii rzadzacej lub koalicyjnej.";
            status_banner = out_msg;
            return false;
        }
        if (cabinet[slot_idx].party_id == p.id && cabinet[slot_idx].mp_index >= 0) {
            out_msg = "Ten resort juz reprezentuje ta partia; wybierz innego koalicjanta albo zwolnij miejsce.";
            status_banner = out_msg;
            return false;
        }
        auto candidate = std::find_if(mps.begin(), mps.end(), [&](const MP& mp) {
            if (mp.party_id != p.id) return false;
            return std::none_of(cabinet.begin(), cabinet.end(), [&](const CabinetSlot& other) {
                return &other != &cabinet[slot_idx] && other.mp_index == mp.index;
            });
        });
        if (candidate == mps.end()) {
            out_msg = "Brak dostepnego posla tej partii do nominacji na ten resort.";
            status_banner = out_msg;
            return false;
        }
        if (bridge.get_pc() < 2.0f) {
            out_msg = "Nominacja ministra kosztuje 2 PC.";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(2.0f);
        CabinetSlot& slot = cabinet[slot_idx];
        for (auto& mp : mps) {
            bool assigned_elsewhere = std::any_of(cabinet.begin(), cabinet.end(), [&](const CabinetSlot& other) {
                return &other != &slot && other.mp_index == mp.index;
            });
            if (mp.index == slot.mp_index && !assigned_elsewhere) { mp.is_minister = false; mp.portfolio.clear(); }
        }
        candidate->is_minister = true;
        candidate->portfolio = slot.key;
        slot.party_id = p.id;
        slot.party_name = p.name;
        slot.mp_index = candidate->index;
        slot.minister_name = candidate->name;
        uint32_t h = campaign_seed ^ (static_cast<uint32_t>(candidate->index + 1) * 2654435761u);
        slot.competence = 40 + static_cast<int>(h % 61u);
        slot.scandal_active = false;
        if (p.status == PartyStatus::COALITION) {
            p.relationship = std::min(100, p.relationship + 12);
            p.whip_authority = std::min(1.0f, p.whip_authority + 0.05f);
            coalition_friction = std::max(0, coalition_friction - 1);
        }
        regime.pm_approval = std::min(100, regime.pm_approval + 5);
        out_msg = "Powołano " + slot.minister_name + " (" + p.name + ") na stanowisko: " + slot.title_pl + " (-2 PC).";
        status_banner = out_msg;
        bridge.refresh_top_strip();
        save_state();
        return true;
    }

    bool remove_cabinet_minister(size_t slot_idx, std::string& out_msg) {
        if (slot_idx >= cabinet.size()) return false;
        CabinetSlot& slot = cabinet[slot_idx];
        vacate_cabinet_slot(slot);
        coalition_friction = std::min(100, coalition_friction + 3);
        out_msg = "Odwołano ministra: " + slot.title_pl + " (Wakat).";
        status_banner = out_msg;
        save_state();
        return true;
    }

    void vacate_cabinet_slot(CabinetSlot& slot) {
        const int former_mp = slot.mp_index;
        const bool still_assigned = former_mp >= 0 && std::any_of(cabinet.begin(), cabinet.end(), [&](const CabinetSlot& other) {
            return &other != &slot && other.mp_index == former_mp;
        });
        if (former_mp >= 0 && !still_assigned)
            for (auto& mp : mps) if (mp.index == former_mp) { mp.is_minister = false; mp.portfolio.clear(); }
        slot.party_id = "WAKAT";
        slot.party_name = "Wakat";
        slot.mp_index = -1;
        slot.minister_name.clear();
        slot.competence = 0;
        slot.scandal_active = false;
    }

    bool add_cabinet_portfolio(std::string& out_msg) {
        out_msg = "Rzad ma staly sklad odpowiadajacy siedmiu obszarom Democracy 4; nie mozna dodac fikcyjnego resortu.";
        status_banner = out_msg;
        return false;
    }

    bool boost_cabinet_loyalty(d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        const float cost = 1.0f;
        if (bridge.get_pc() < cost) {
            out_msg = "Potrzeba 1 PC na narade gabinetu.";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(cost);
        // A cabinet meeting affects ministers, not every MP merely because they belong to the player's party.
        for (auto& mp : mps) {
            if (mp.is_minister) mp.loyalty = std::min(1.0f, mp.loyalty + 0.15f);
        }
        coalition_friction = std::max(0, coalition_friction - 5);
        regime.pm_approval = std::min(100, regime.pm_approval + 6);
        out_msg = "Narada Rzadu (-1 PC): +15% lojalnosci ministrow i poslow, -5 tarcia!";
        status_banner = out_msg;
        save_state();
        return true;
    }

    void ensure_presidential_candidates() {
        if (!presidential_candidates.empty() || parties.empty()) return;
        static const char* cand_names[] = {
            "Marek Kowalski", "Anna Nowakowska", "Piotr Zielinski", "Katarzyna Wisniewska",
            "Tomasz Kaminski", "Ewa Lewandowska"
        };
        int64_t total_votes = 0;
        for (const auto& p : parties) total_votes += std::max(0, p.last_election_votes);
        std::vector<const Party*> ranked;
        for (const auto& p : parties) {
            if (p.status != PartyStatus::BANNED && p.seats > 0) ranked.push_back(&p);
        }
        std::sort(ranked.begin(), ranked.end(), [](const Party* a, const Party* b) {
            return a->seats > b->seats;
        });
        float sum_poll = 0.0f;
        const size_t n = std::min<size_t>(4, ranked.size());
        for (size_t i = 0; i < n; ++i) {
            const Party* p = ranked[i];
            PresidentialCandidate c;
            uint32_t h = 2166136261u ^ campaign_seed;
            for (unsigned char ch : p->id) { h ^= ch; h *= 16777619u; }
            c.name = cand_names[(h + i) % 6];
            c.party_id = p->id;
            c.party_name = p->name;
            c.is_incumbent = (p->id == regime.head_of_state_party_id);
            float base = (total_votes > 0)
                ? (static_cast<float>(std::max(0, p->last_election_votes)) * 100.0f / static_cast<float>(total_votes))
                : (static_cast<float>(p->seats) * 100.0f / static_cast<float>(std::max(1, total_seats)));
            c.poll_pct = std::clamp(base + (c.is_incumbent ? 4.5f : 0.0f), 4.0f, 65.0f);
            sum_poll += c.poll_pct;
            presidential_candidates.push_back(std::move(c));
        }
        if (sum_poll > 0.0f) {
            for (auto& c : presidential_candidates) c.poll_pct = c.poll_pct * 100.0f / sum_poll;
        }
    }

    bool campaign_for_president(d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        const auto prof = regime.active_profile(president_selection);
        if (!prof.has_presidential_campaign) {
            out_msg = "Ten ustroj nie prowadzi powszechnej kampanii prezydenckiej.";
            status_banner = out_msg;
            return false;
        }
        if (presidential_campaign_cooldown > 0) {
            out_msg = "Kampania prezydencka dostepna za " + std::to_string(presidential_campaign_cooldown) + " tur.";
            status_banner = out_msg;
            return false;
        }
        if (bridge.get_pc() < 2.0f) {
            out_msg = "Za malo PC na kampanie prezydencka (2 PC).";
            status_banner = out_msg;
            return false;
        }
        ensure_presidential_candidates();
        int target_idx = -1;
        for (size_t i = 0; i < presidential_candidates.size(); ++i) {
            if (presidential_candidates[i].party_id == player_party_id) { target_idx = static_cast<int>(i); break; }
        }
        if (target_idx < 0 && !presidential_candidates.empty()) target_idx = 0;
        if (target_idx < 0) return false;
        bridge.spend_pc(2.0f);
        presidential_campaign_cooldown = 2;
        presidential_candidates[static_cast<size_t>(target_idx)].campaign_boost += 4.5f;
        presidential_candidates[static_cast<size_t>(target_idx)].poll_pct += 4.5f;
        float sum = 0.0f;
        for (const auto& c : presidential_candidates) sum += std::max(0.5f, c.poll_pct);
        for (auto& c : presidential_candidates) c.poll_pct = std::max(0.5f, c.poll_pct) * 100.0f / sum;
        out_msg = "Kampania kandydata " + presidential_candidates[static_cast<size_t>(target_idx)].name +
                  " (-2 PC): aktualny sondaz " +
                  std::to_string(static_cast<int>(presidential_candidates[static_cast<size_t>(target_idx)].poll_pct)) + "%.";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool head_legislative_initiative(d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        return head_legislative_initiative_for("", bridge, out_msg);
    }

    bool head_legislative_initiative_for(const std::string& preferred_pid, d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        const auto prof = regime.active_profile(president_selection);
        if (!prof.has_legislative_initiative) {
            out_msg = "Glowa Panstwa w tym profilu ustrojowym nie posiada inicjatywy ustawodawczej.";
            status_banner = out_msg;
            return false;
        }
        if (head_initiative_cooldown > 0) {
            out_msg = "Inicjatywa ustawodawcza urzedu dostepna za " + std::to_string(head_initiative_cooldown) + " tur.";
            status_banner = out_msg;
            return false;
        }
        if (bridge.get_pc() < 3.0f) {
            out_msg = "Za malo PC na projekt ustawodawczy Glowy Panstwa (3 PC).";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(3.0f);
        head_initiative_cooldown = 3;
        const Party* head_p = nullptr;
        for (const auto& p : parties) {
            if (!regime.head_of_state_party_id.empty() && p.id == regime.head_of_state_party_id) { head_p = &p; break; }
        }
        std::string chosen_pid = "PublicServices";
        uintptr_t chosen_ptr = 0;
        float cur_val = 0.0f;
        bool is_active_pol = false;
        int impl_t = 2;
        std::array<float, 6> chosen_ideo = {0.10f, 0.0f, 0.10f, 0.05f, 0.0f, 0.15f};
        std::string chosen_dept = "LAWANDORDER";

        const auto live_pols = bridge.read_all_policies();
        float best_al = -999.0f;
        for (const auto& lp : live_pols) {
            if (lp.ptr == 0 || is_cheat_policy(lp.name)) continue;
            if (!preferred_pid.empty() && lp.name != preferred_pid) continue;
            bool dup = false;
            for (const auto& eb : bills) if (eb.policy_id == lp.name) { dup = true; break; }
            if (dup && preferred_pid.empty()) continue;
            auto it_m = meta_db.find(lp.name);
            auto ideo = (it_m != meta_db.end()) ? it_m->second.ideology : infer_policy_ideology(lp.name, "LAWANDORDER", "");
            float al = head_p ? dot_align(head_p->ideology, ideo) : 0.1f;
            if (lp.active == 0) al += 0.25f;
            if (al > best_al) {
                best_al = al;
                chosen_pid = lp.name;
                chosen_ptr = lp.ptr;
                cur_val = lp.val;
                is_active_pol = (lp.active != 0);
                impl_t = std::max(1, lp.impl_turns);
                chosen_ideo = ideo;
                if (it_m != meta_db.end() && !it_m->second.department.empty()) chosen_dept = it_m->second.department;
            }
        }
        if (chosen_ptr == 0 && !preferred_pid.empty()) {
            chosen_pid = preferred_pid;
            if (tracked.count(preferred_pid)) chosen_ptr = tracked.at(preferred_pid).ptr;
        } else if (chosen_ptr == 0 && !tracked.empty()) {
            chosen_pid = tracked.begin()->first;
            chosen_ptr = tracked.begin()->second.ptr;
        }
        Bill b;
        b.bill_id = "PRES-INIT-" + std::to_string(turn);
        b.policy_id = chosen_pid;
        b.title = "[" + prof.tab_label_pl + "] " + policy_title(chosen_pid);
        b.department = chosen_dept;
        b.type = is_active_pol ? BillType::AMEND_POLICY : BillType::NEW_POLICY;
        b.sim_ptr = chosen_ptr;
        b.current_slider = cur_val;
        b.target_slider = is_active_pol ? std::clamp(cur_val + 0.15f, 0.15f, 0.90f) : 0.65f;
        b.original_impl_turns = impl_t;
        b.pc_spent = 3;
        b.proposed_turn = turn;
        b.staged_draft = false;
        b.stage = BillStage::VOTING;
        b.proposer_party_id = regime.head_of_state_party_id;
        b.is_opposition_bill = (!player_party_id.empty() && !regime.head_of_state_party_id.empty() &&
                                regime.head_of_state_party_id != player_party_id &&
                                regime.exec_conflict.cohabitation_active);
        b.ideology = chosen_ideo;
        bills.push_back(std::move(b));
        out_msg = "Urząd (" + prof.head_title_pl + ") wniosl do Sejmu projekt: " + policy_title(chosen_pid) + " (-3 PC)!";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool head_pardon_action(d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        const auto prof = regime.active_profile(president_selection);
        if (!prof.can_pardon) {
            out_msg = "Prawo laski nie przysluguje w tym ustroju.";
            status_banner = out_msg;
            return false;
        }
        if (pardon_cooldown > 0) {
            out_msg = "Prawo laski dostepne ponownie za " + std::to_string(pardon_cooldown) + " tur.";
            status_banner = out_msg;
            return false;
        }
        if (bridge.get_pc() < 3.0f) {
            out_msg = "Za malo PC na akt laski (3 PC).";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(3.0f);
        pardon_cooldown = 4;
        bool pardoned_ts = false;
        for (auto& c : courts.docket) {
            if (c.type == d4gse::courts::CaseType::MINISTER_TRIAL &&
                c.status == d4gse::courts::CaseStatus::VERDICT_STRUCK && !c.ignored) {
                c.ignored = true;
                pardoned_ts = true;
                break;
            }
        }
        regime.revolution_risk = std::max(0, regime.revolution_risk - 5);
        regime.exec_conflict.head_vs_sejm = std::min(100, regime.exec_conflict.head_vs_sejm + (pardoned_ts ? 10 : 4));
        regime.regime_legitimacy = pardoned_ts
            ? std::max(0, regime.regime_legitimacy - 12)
            : std::min(100, regime.regime_legitimacy + 1);
        courts.pending_neuron_effects.push_back({"Stability", pardoned_ts ? -0.02f : +0.015f});
        courts.pending_neuron_effects.push_back({"Democracy", pardoned_ts ? -0.04f : 0.0f});
        courts.pending_neuron_effects.push_back({"CrimeRate", -0.01f});
        out_msg = pardoned_ts
            ? "ULASKAWIENIE SKAZANEGO PRZEZ TS (-3 PC, -12 legitymizacji, -4% Demokracji)."
            : "Akt laski (-3 PC): -5% ryzyka protestow, +4 tarcia z Sejmem, +Stabilnosc.";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool swap_coalition_demand(int slot_idx, d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (!coalition_pact.active) {
            out_msg = "Brak aktywnego paktu koalicyjnego do renegocjacji.";
            status_banner = out_msg;
            return false;
        }
        if (slot_idx < 0 || slot_idx > 1) return false;
        if (bridge.get_pc() < 1.0f) {
            out_msg = "Zamiana zadania w stole koalicyjnym wymaga 1 PC.";
            status_banner = out_msg;
            return false;
        }
        static const char* kSlot0Variants[3] = {
            "Pakiet socjalno-budzetowy (+Edukacja/Zdrowie)",
            "Ulga podatkowa dla MŚP (+Gospodarka)",
            "Inwestycje infrastrukturalne (+Infrastruktura)"
        };
        static const char* kSlot1Variants[3] = {
            "Umiarkowana dyscyplina klubowa (2-line)",
            "Wspolne glosowanie w komisjach",
            "Priorytet dla ustaw partnera"
        };
        bridge.spend_pc(1.0f);
        coalition_pact.swap_variants[slot_idx] = (coalition_pact.swap_variants[slot_idx] + 1) % 3;
        const int v = coalition_pact.swap_variants[slot_idx];
        coalition_pact.swappable_demands[slot_idx] = (slot_idx == 0) ? kSlot0Variants[v] : kSlot1Variants[v];
        if (slot_idx == 0) {
            int cat = (v == 0) ? 1 : (v == 1 ? 6 : 4);
            economy.adjust_budget_category(cat, +1.5f);
        } else {
            for (auto& p : parties) {
                if (p.id == coalition_pact.partner_party_id) {
                    p.whip = (v == 0) ? WhipLevel::TWO_LINE : WhipLevel::ONE_LINE;
                    p.relationship = std::min(100, p.relationship + 3);
                    break;
                }
            }
        }
        coalition_pact.partner_satisfaction = std::clamp(coalition_pact.partner_satisfaction + 5, 0, 100);
        coalition_friction = std::max(0, coalition_friction - 3);
        out_msg = "Zamieniono warunek #" + std::to_string(slot_idx + 1) + ": " +
                  coalition_pact.swappable_demands[slot_idx] + " (+5 satysfakcji, -3 tarcia, -1 PC).";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool run_presidential_election(d4gse::engine::GameBridge* bridge, std::string& out_msg) {
        if (parties.empty()) return false;
        president_selection = std::clamp(constitution.int_value_of("president_selection", president_selection), 0, 2);
        const auto prof = regime.active_profile(president_selection);
        if (prof.head_kind == d4gse::regime::HeadOfStateKind::MONARCH) {
            if (bridge && bridge->get_pc() < 2.0f) {
                out_msg = "Odnowienie aktu sukcesji wymaga 2 PC.";
                status_banner = out_msg;
                return false;
            }
            if (bridge) bridge->spend_pc(2.0f);
            regime.crown_neutrality = std::min(100, regime.crown_neutrality + 6);
            regime.regime_legitimacy = std::min(100, regime.regime_legitimacy + 4);
            regime.exec_conflict.head_vs_sejm = std::max(0, regime.exec_conflict.head_vs_sejm - 8);
            courts.pending_neuron_effects.push_back({"Stability", +0.02f});
            out_msg = "Odnowienie Aktu Sukcesji (-2 PC): +6 neutralnosci Korony, +4 legitymizacji, +Stabilnosc.";
            status_banner = out_msg;
            save_state();
            return true;
        }
        if (bridge) {
            if (!prof.has_elections) {
                if (bridge->get_pc() < 2.0f) {
                    out_msg = "Zatwierdzenie mandatu urzedu wymaga 2 PC.";
                    status_banner = out_msg;
                    return false;
                }
                bridge->spend_pc(2.0f);
                regime.institutions[5].loyalty = std::min(100, regime.institutions[5].loyalty + 10);
                regime.regime_stability = std::min(100, regime.regime_stability + 4);
                regime.revolution_risk = std::max(0, regime.revolution_risk - 4);
                courts.pending_neuron_effects.push_back({"Stability", +0.02f});
                out_msg = "Zatwierdzono mandat " + prof.head_title_pl + " (-2 PC): +10 lojalnosci, +4 stabilnosci.";
                status_banner = out_msg;
                save_state();
                return true;
            }
            if (bridge->get_pc() < 2.0f) {
                out_msg = "Za malo PC na rozpisanie wyborow prezydenckich (2 PC).";
                status_banner = out_msg;
                return false;
            }
        }
        int best_idx = -1;
        int best_score = -1;
        int64_t total_votes = 0;
        for (const auto& p : parties) total_votes += std::max(0, p.last_election_votes);
        std::string winner_cand_name;
        if (president_selection == 0) {
            ensure_presidential_candidates();
            std::sort(presidential_candidates.begin(), presidential_candidates.end(),
                      [](const PresidentialCandidate& a, const PresidentialCandidate& b) { return a.poll_pct > b.poll_pct; });
            if (!presidential_runoff_pending && presidential_candidates.size() >= 2 &&
                presidential_candidates[0].poll_pct <= 50.0f) {
                if (bridge) bridge->spend_pc(2.0f);
                presidential_candidates.resize(2);
                float rsum = presidential_candidates[0].poll_pct + presidential_candidates[1].poll_pct;
                if (rsum > 0.0f) {
                    presidential_candidates[0].poll_pct = presidential_candidates[0].poll_pct * 100.0f / rsum;
                    presidential_candidates[1].poll_pct = presidential_candidates[1].poll_pct * 100.0f / rsum;
                }
                presidential_runoff_pending = true;
                regime.presidential_election_turns_left = 1;
                out_msg = "I TURA WYBOROW: brak >50% -> II TURA za 1 ture: " +
                          presidential_candidates[0].name + " vs " + presidential_candidates[1].name + "!";
                status_banner = out_msg;
                save_state();
                return true;
            }
            presidential_runoff_pending = false;
            float top_poll = -1.0f;
            std::string top_pid;
            for (const auto& c : presidential_candidates) {
                if (c.poll_pct > top_poll) {
                    top_poll = c.poll_pct;
                    top_pid = c.party_id;
                    winner_cand_name = c.name;
                }
            }
            for (size_t i = 0; i < parties.size(); ++i) {
                if (parties[i].id == top_pid) { best_idx = static_cast<int>(i); best_score = static_cast<int>(top_poll * 10.0f); break; }
            }
        }
        if (best_idx < 0) {
            for (size_t i = 0; i < parties.size(); ++i) {
                if (parties[i].status == PartyStatus::BANNED || parties[i].seats <= 0) continue;
                if (president_selection == 2 && parties[i].status != PartyStatus::GOV_LEAD) continue;
                int sc = (president_selection == 0 && total_votes > 0)
                    ? static_cast<int>((static_cast<int64_t>(std::max(0, parties[i].last_election_votes)) * 1000) / total_votes)
                    : parties[i].seats * 1000 / std::max(1, total_seats);
                if (sc > best_score || (sc == best_score && best_idx >= 0 && parties[i].id < parties[static_cast<size_t>(best_idx)].id)) {
                    best_score = sc;
                    best_idx = static_cast<int>(i);
                }
            }
        }
        if (best_idx < 0) {
            out_msg = "Brak uprawnionego kandydata lub partii do wyboru glowy panstwa.";
            status_banner = out_msg;
            return false;
        }
        if (bridge) bridge->spend_pc(2.0f);
        regime.head_of_state_party_id = parties[best_idx].id;
        if (!winner_cand_name.empty()) head_of_state_name = winner_cand_name;
        else { head_of_state_name.clear(); ensure_head_of_state_assigned(); }
        bool cohab = (parties[best_idx].status != PartyStatus::GOV_LEAD && parties[best_idx].status != PartyStatus::COALITION);
        regime.exec_conflict.cohabitation_active = cohab;
        regime.exec_conflict.head_vs_pm = cohab ? 58 : 14;
        regime.exec_conflict.head_vs_sejm = cohab ? 52 : 16;
        regime.presidential_election_turns_left =
            std::clamp(regime.term_length_turns > 0 ? regime.term_length_turns : 16, 4, 24);
        regime.presidential_election_cooldown_turns_left = 8;
        const int permille = (president_selection == 0 && best_score > 0) ? std::clamp(best_score, 0, 1000)
            : static_cast<int>(std::clamp<int64_t>(parties[best_idx].seats * 1000LL / std::max(1, total_seats), 0, 1000));
        presidential_election_history.push_back({turn, parties[best_idx].id, permille, president_selection, cohab});
        if (presidential_election_history.size() > 10)
            presidential_election_history.erase(presidential_election_history.begin());
        presidential_candidates.clear();
        const char* method = president_selection == 0 ? "glosowanie powszechne (kampania)"
            : (president_selection == 1 ? "wybor przez Sejm" : "nominacja ustrojowa");
        out_msg = "WYBOR GLOWY PANSTWA [" + std::string(method) + "]: " +
                  (winner_cand_name.empty() ? parties[best_idx].name : (winner_cand_name + " (" + parties[best_idx].name + ")")) +
                  (cohab ? " (KOHABITACJA!)" : " (Zgoda z rzadem!)");
        status_banner = out_msg;
        save_state();
        return true;
    }

    void maybe_generate_government_and_opp_initiatives(const std::vector<d4gse::engine::LivePolicy>& live_policies) {
        if (live_policies.empty() || bills.size() >= 10) return;
        // 1. Rzad ma wlasne pomysly ustaw (co 2 tury z aktywnego resortu)
        if ((turn % 2 == 0) && !cabinet.empty()) {
            const auto& sl = cabinet[static_cast<size_t>(turn) % cabinet.size()];
            if (sl.party_id != "WAKAT" && sl.mp_index >= 0 && !sl.scandal_active) {
                for (const auto& lp : live_policies) {
                    if (lp.active != 0 || lp.ptr == 0) continue;
                    if (is_cheat_policy(lp.name)) continue;
                    auto meta_it = meta_db.find(lp.name);
                    const std::string policy_department = meta_it != meta_db.end() ? meta_it->second.department : "ECONOMY";
                    if (policy_department != sl.key) continue;
                    bool already = false;
                    for (const auto& b : bills) if (b.policy_id == lp.name) { already = true; break; }
                    if (already) continue;
                    Bill gb;
                    gb.bill_id = "GOV-" + lp.name + "-" + std::to_string(turn);
                    gb.policy_id = lp.name;
                    gb.title = "Inicjatywa Rzadu (" + sl.title_pl.substr(0, 14) + "): " + policy_title(lp.name);
                    gb.department = meta_db.count(lp.name) ? meta_db[lp.name].department : "ECONOMY";
                    gb.type = BillType::NEW_POLICY;
                    gb.sim_ptr = lp.ptr;
                    gb.current_slider = 0.0f;
                    gb.target_slider = std::clamp(0.45f + static_cast<float>(sl.competence) / 1000.0f, 0.48f, 0.56f);
                    gb.original_impl_turns = std::max(1, regime.default_bill_impl_turns + (60 - sl.competence) / 30);
                    gb.proposed_turn = turn;
                    gb.staged_draft = false;
                    gb.stage = BillStage::NEGOTIATION;
                    gb.proposer_party_id = sl.party_id;
                    gb.proposer_name = sl.title_pl;
                    gb.ideology = infer_policy_ideology(lp.name, gb.department, "");
                    bills.push_back(std::move(gb));
                    break;
                }
            }
        }
        // 2. Okazjonalna (~33% szans) poprawka opozycji w Sejmie zmieniajaca suwak i zwiekszajaca szanse przejscia
        for (auto& b : bills) {
            const uint32_t h = static_cast<uint32_t>(turn * 131u + b.proposed_turn * 17u + b.policy_id.size() * 7u);
            if (!b.is_opposition_bill && b.amendments_applied == 0 &&
                (b.stage == BillStage::NEGOTIATION || b.stage == BillStage::VOTING) && (h % 3u == 0u)) {
                b.target_slider = std::clamp(b.target_slider - 0.12f, 0.08f, 0.95f);
                for (float& x : b.ideology) x *= 0.75f;
                b.opp_amendment_bonus = true;
                b.amendment_note = "Popr. Opozycji (-12%, +szansa)";
                b.amendments_applied++;
                for (auto& p : parties) {
                    if (p.status == PartyStatus::OPPOSITION) p.relationship = std::min(100, p.relationship + 4);
                }
                status_banner = "Opozycja w Sejmie zglosila realna poprawke (-12% celu, +szansa): " + b.title;
                break;
            }
        }
        // 3. Inicjatywy wlasne Prezydenta AI (co 3 tury, szczegolnie w kohabitacji lub gdy ma inicjatywe)
        if ((turn % 3 == 2) && bills.size() < 10 &&
            (player_party_id.empty() || regime.head_of_state_party_id != player_party_id)) {
            const Party* head_p = nullptr;
            for (const auto& p : parties) {
                if (!regime.head_of_state_party_id.empty() && p.id == regime.head_of_state_party_id) {
                    head_p = &p;
                    break;
                }
            }
            const d4gse::engine::LivePolicy* best_pres_lp = nullptr;
            float best_al = -999.0f;
            for (const auto& lp : live_policies) {
                if (lp.active != 0 || lp.ptr == 0 || is_cheat_policy(lp.name)) continue;
                bool dup = false;
                for (const auto& b : bills) if (b.policy_id == lp.name) { dup = true; break; }
                if (dup) continue;
                auto ideo = meta_db.count(lp.name) ? meta_db[lp.name].ideology : infer_policy_ideology(lp.name, "ECONOMY", "");
                float al = head_p ? dot_align(head_p->ideology, ideo) : 0.1f;
                if (al > best_al) { best_al = al; best_pres_lp = &lp; }
            }
            if (best_pres_lp) {
                Bill pb;
                pb.bill_id = "PRES-INIT-" + best_pres_lp->name + "-" + std::to_string(turn);
                pb.policy_id = best_pres_lp->name;
                pb.title = "[Inicjatywa Prezydenta] " + policy_title(best_pres_lp->name);
                pb.department = meta_db.count(best_pres_lp->name) ? meta_db[best_pres_lp->name].department : "ECONOMY";
                pb.type = BillType::NEW_POLICY;
                pb.sim_ptr = best_pres_lp->ptr;
                pb.current_slider = 0.0f;
                pb.target_slider = 0.55f;
                pb.original_impl_turns = std::max(1, best_pres_lp->impl_turns);
                pb.proposed_turn = turn;
                pb.staged_draft = false;
                pb.stage = BillStage::NEGOTIATION;
                pb.proposer_party_id = head_p ? head_p->id : regime.head_of_state_party_id;
                pb.proposer_name = "Prezydent";
                pb.ideology = meta_db.count(best_pres_lp->name) ? meta_db[best_pres_lp->name].ideology : infer_policy_ideology(best_pres_lp->name, pb.department, "");
                bills.push_back(std::move(pb));
                status_banner = "Prezydent AI zglosil inicjatywe ustawodawcza: " + policy_title(best_pres_lp->name);
            }
        }
    }

    bool fast_track_bill(size_t ready_idx, d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (ready_idx < bills.size()) {
            auto& b = bills[ready_idx];
                if (b.fast_track) { out_msg = "Ustawa ma juz tryb pilny."; return false; }
                const int cost = 3;
                if (bridge.get_pc() < static_cast<float>(cost)) {
                    out_msg = "Za malo PC na Tryb Pilny (3 PC).";
                    status_banner = out_msg;
                    return false;
                }
                bridge.spend_pc(static_cast<float>(cost));
                b.fast_track = true;
                regime.regime_legitimacy = std::max(0, regime.regime_legitimacy - 2);
                out_msg = "Nadano TRYB PILNY ustawie " + b.title + " (-3 PC, -2 legitymizacji, silne wsparcie rzadu).";
                status_banner = out_msg;
                save_state();
                return true;
        }
        return false;
    }

    void maybe_trigger_scandal_and_crossbench(float corruption) {
        // Wplyw cyklu koniunkturalnego Phase 4 na zaufanie rzadu i ryzyko rewolucji
        if (economy.cycle == d4gse::econ::BusinessCycle::BOOM) {
            regime.pm_approval = std::min(100, regime.pm_approval + 2);
        } else if (economy.cycle == d4gse::econ::BusinessCycle::RECESSION) {
            regime.pm_approval = std::max(10, regime.pm_approval - 3);
            regime.revolution_risk = std::min(100, regime.revolution_risk + 3);
        }
        // Aktualizacja manifestu wyborczego (realne nagrody i kary + wplyw na bat partyjny)
        int unfulfilled_cnt = 0;
        for (auto& pl : pledges) {
            auto it = tracked.find(pl.policy_id);
            bool now_active = (it != tracked.end() && it->second.committed_active != 0);
            if (!pl.fulfilled && now_active) {
                pl.fulfilled = true;
                regime.regime_legitimacy = std::min(100, regime.regime_legitimacy + 4);
                regime.pm_approval = std::min(100, regime.pm_approval + 4);
                if (!parties.empty()) parties[0].whip_authority = std::min(1.0f, parties[0].whip_authority + 0.03f);
                status_banner = "SPELNIONO OBIETNICE WYBORCZA: " + pl.title_pl + " (+4 Legitymizacji, +4% zaufania)!";
            } else if (pl.fulfilled && !now_active) {
                pl.fulfilled = false;
                regime.regime_legitimacy = std::max(0, regime.regime_legitimacy - 4);
                regime.pm_approval = std::max(10, regime.pm_approval - 5);
                status_banner = "ZLAMANO OBIETNICE WYBORCZA: " + pl.title_pl + " (-4 Legitymizacji, -5% zaufania)!";
            }
            if (!pl.fulfilled) ++unfulfilled_cnt;
        }
        if (turn >= 8 && unfulfilled_cnt > 0 && !parties.empty()) {
            parties[0].whip_authority = std::max(0.45f, parties[0].whip_authority - 0.015f);
            if (coalition_pact.active) coalition_pact.partner_satisfaction = std::max(0, coalition_pact.partner_satisfaction - 2);
        }
        // Afera ministerialna przy wysokiej korupcji
        if (corruption > 0.36f && !cabinet.empty() && (turn % 3) == 0) {
            size_t si = static_cast<size_t>(turn) % cabinet.size();
            auto& minister = cabinet[si];
            uint32_t scandal_roll = campaign_seed ^ (static_cast<uint32_t>(turn + 1) * 2246822519u) ^ static_cast<uint32_t>(si * 3266489917u);
            int scandal_risk = std::clamp(65 - minister.competence / 2 + static_cast<int>((corruption - 0.36f) * 100.0f), 5, 85);
            if (minister.mp_index >= 0 && !minister.scandal_active && (scandal_roll % 100u) < static_cast<uint32_t>(scandal_risk)) {
                minister.scandal_active = true;
                regime.pm_approval = std::max(10, regime.pm_approval - 8);
                status_banner = "AFERA W RESORCIE: " + minister.minister_name + " (" + minister.title_pl + ")! Zmien obsade lub dymisjonuj.";
            }
        }
        // Rozlam poslow niezaleznych (Crossbench) przy wysokim tarciu lub licznych buntach
        if (recent_rebels >= 12 && coalition_friction >= 3) {
            Party* gov_p = nullptr;
            Party* cross_p = nullptr;
            for (auto& p : parties) {
                if (p.status == PartyStatus::GOV_LEAD) gov_p = &p;
                else if (p.status == PartyStatus::CROSSBENCH) cross_p = &p;
            }
            if (gov_p && gov_p->seats > 20) {
                int split = std::min(6, gov_p->seats / 15);
                gov_p->seats -= split;
                if (cross_p) {
                    cross_p->seats += split;
                } else {
                    Party np;
                    np.id = "crossbench_split";
                    np.name = "Niezalezni (Rozlam)";
                    np.seats = split;
                    np.r = 160; np.g = 170; np.b = 185;
                    np.status = PartyStatus::CROSSBENCH;
                    np.ideology_label = "Niezalezni";
                    parties.push_back(std::move(np));
                }
                recent_rebels = 0;
                rebuild_mps();
                status_banner = "ROZLAM W KOALICJI! " + std::to_string(split) + " poslow przeszlo do Niezaleznych (Crossbench)!";
            }
        }
    }

    std::vector<PressureGroupStance> compute_pressure_groups(const Bill& b) const {
        return {
            {"Zwiazki",      (b.ideology[0] > 0.15f) ? 1 : ((b.ideology[0] < -0.15f) ? -1 : 0)},
            {"Biznes",       (b.ideology[0] < -0.15f || b.ideology[4] > 0.15f) ? 1 : ((b.ideology[0] > 0.20f) ? -1 : 0)},
            {"Armia",        (b.ideology[5] > 0.20f || b.ideology[3] > 0.20f) ? 1 : ((b.ideology[5] < -0.25f) ? -1 : 0)},
            {"Konserwatysci",(b.ideology[1] < -0.15f || b.ideology[3] > 0.15f) ? 1 : ((b.ideology[1] > 0.25f) ? -1 : 0)},
        };
    }

    static MajorityRule int_to_rule(int r) {
        switch (std::clamp(r, 0, 3)) {
            case 1: return MajorityRule::ABS_MAJORITY;
            case 2: return MajorityRule::THREE_FIFTHS;
            case 3: return MajorityRule::TWO_THIRDS;
            default: return MajorityRule::SIMPLE;
        }
    }

    MajorityRule required_rule_for_bill(const Bill& b) const {
        if (b.is_veto_override) {
            if (b.title.find("Senatu") != std::string::npos)
                return (regime.senate_veto_mode == 2) ? MajorityRule::THREE_FIFTHS : MajorityRule::ABS_MAJORITY;
            return (regime.const_draft.veto_threshold_mode == 1) ? MajorityRule::TWO_THIRDS : MajorityRule::THREE_FIFTHS;
        }
        if (b.type == BillType::IMPEACH_PM)
            return MajorityRule::THREE_FIFTHS;
        if (b.type == BillType::IMPEACH_PRESIDENT || b.touches_presidential_office)
            return MajorityRule::TWO_THIRDS; // required_fraction_for_bill wymusza 4/5 (0.80f)
        if (b.type == BillType::CONFIDENCE || b.type == BillType::NO_CONFIDENCE ||
            b.type == BillType::MINISTER_NO_CONFIDENCE || b.type == BillType::CONSTRUCTIVE_NO_CONFIDENCE ||
            b.type == BillType::SNAP_ELECTION)
            return MajorityRule::ABS_MAJORITY;
        if (b.type == BillType::CONSTITUTIONAL_REFORM || b.type == BillType::NEW_CONSTITUTION)
            return int_to_rule(regime.rule_constitution);
        if (b.type == BillType::BUDGET_BILL || b.type == BillType::STRATEGIC_PROJECT ||
            b.department == "TAX" || b.department == "ECONOMY")
            return int_to_rule(regime.rule_economic);
        if (b.department == "LAWANDORDER" || b.department == "FOREIGNPOLICY")
            return int_to_rule(regime.rule_security);
        return int_to_rule(regime.rule_social);
    }

    // Faktyczny prog uzywany przez execute_vote. Ustawy dotykajace urzedu glowy
    // panstwa wymagaja 4/5 glosow oddanych, niezaleznie od bazowej reguly.
    static float required_fraction_for_bill(const Bill& b, MajorityRule rule) {
        if (b.touches_presidential_office)
            return 0.80f;
        switch (rule) {
            case MajorityRule::THREE_FIFTHS: return 0.60f;
            case MajorityRule::TWO_THIRDS: return 2.0f / 3.0f;
            case MajorityRule::ABS_MAJORITY: return 0.50f;
            default: return 0.50f;
        }
    }

    // Czytelny powod odrzucenia dla UI. Nie uzywac slowa "weto" dla braku
    // wiekszosci: weto to osobny etap glowy panstwa.
    std::string vote_failure_reason(const Bill& b, const DivisionResult& r) const {
        if (r.blocked_by_constitution || r.blocked_by_judiciary || r.blocked_by_family)
            return r.block_reason.empty() ? std::string("Zablokowana kontrola konstytucyjna.") : r.block_reason;
        if (!r.quorum_met) {
            const int need = static_cast<int>(std::ceil(quorum_pct * std::max(1, r.total_seats) / 100.0));
            return "BRAK KWORUM: obecnych " + std::to_string(r.for_votes + r.against_votes + r.abstain_votes) +
                   " / wymagane " + std::to_string(need) + " (" + std::to_string(quorum_pct) + "%).";
        }
        if (r.passed)
            return "PRZEJDZIE";
        const int cast = r.for_votes + r.against_votes;
        if (b.touches_presidential_office) {
            const int need = static_cast<int>(std::ceil(cast * 0.80));
            return "BRAK 4/5: potrzeba " + std::to_string(need) + " ZA, jest " +
                   std::to_string(r.for_votes) + ".";
        }
        if (r.rule == MajorityRule::ABS_MAJORITY) {
            const int need = (r.total_seats / 2) + 1;
            return "BRAK WIEKSZOSCI: potrzeba " + std::to_string(need) + " ZA, jest " +
                   std::to_string(r.for_votes) + ".";
        }
        // Zwykla wiekszosc wymaga STRICTLY wiecej ZA niz PRZECIW, wiec przy
        // parzystej liczbie glosow samo ceil(cast*0.5) nie wystarcza.
        int need;
        float frac = 0.50f;
        if (r.rule == MajorityRule::SIMPLE) {
            need = cast / 2 + 1;
        } else {
            frac = required_fraction_for_bill(b, r.rule);
            need = static_cast<int>(std::ceil(cast * frac));
        }
        char pct[32];
        std::snprintf(pct, sizeof(pct), "%.1f%%", frac * 100.0f);
        return std::string("BRAK PROGU ") + pct + ": potrzeba " + std::to_string(need) +
               " ZA, jest " + std::to_string(r.for_votes) + ".";
    }

    // Etap 4: artykuly konstytucji ustawiaja realne zmienne silnika.
    void apply_constitution_articles(bool include_election_system) {
        constitution.ensure_defaults();
        quorum_pct = std::clamp(constitution.int_value_of("quorum_pct", 50), 25, 100);
        committee_role = std::clamp(constitution.int_value_of("committee_role", 1), 0, 2);
        president_selection = std::clamp(constitution.int_value_of("president_selection", 1), 0, 2);
        civic_initiative_threshold = std::clamp(constitution.int_value_of("civic_initiative_threshold", 100000), 0, 500000);
        mp_immunity = std::clamp(constitution.int_value_of("mp_immunity", 1), 0, 2);
        union_rights = std::clamp(constitution.int_value_of("union_rights", 1), 0, 2);
        ownership_model = std::clamp(constitution.int_value_of("ownership_model", 1), 0, 2);
        legal_hierarchy = std::clamp(constitution.int_value_of("legal_hierarchy", 1), 0, 2);
        assembly_freedom = std::clamp(constitution.int_value_of("assembly_freedom", 2), 0, 2);
        regime.term_length_turns = std::clamp(constitution.int_value_of("term_length_turns", 16), 0, 24);
        regime.max_terms = std::clamp(constitution.int_value_of("max_terms", 3), 0, 8);
        regime.veto_threshold = std::clamp(constitution.value_of("veto_threshold", 0.60f), 0.50f, 0.75f);
        regime.referendum_threshold_pct =
            std::clamp(constitution.int_value_of("referendum_threshold_pct", 30), 0, 90);
        regime.court_review_pct = std::clamp(constitution.int_value_of("court_review", 90), 0, 100);
        regime.party_ban_allowed = constitution.int_value_of("party_ban_allowed", 0) != 0;
        regime.senate_veto_mode = std::clamp(constitution.int_value_of("senate_veto_mode", 1), 1, 2);
        regime.upper_chamber_mode = std::max(1, regime.upper_chamber_mode);
        regime.constitutional_ratification_mode = std::clamp(constitution.int_value_of("constitutional_ratification_mode", 1), 0, 1);
        int pv_def = std::clamp(constitution.int_value_of("presidential_veto_default", 1), 0, 1);
        regime.veto_power = pv_def == 0 ? 0 : std::max(1, regime.veto_power);
        int d_brake = constitution.int_value_of("debt_brake_pct", 60);
        regime.debt_limit_mode = (d_brake <= 45) ? 2 : ((d_brake <= 60) ? 1 : 0);
        int cb_mandate = std::clamp(constitution.int_value_of("central_bank_mandate", 0), 0, 1);
        economy.rpp_independent = (cb_mandate == 0);
        int mp_guard = std::clamp(constitution.int_value_of("media_pluralism_guard", 1), 0, 1);
        regime.media_pluralism_guard = mp_guard;
        if (mp_guard == 1 && regime.media_freedom_mode == 2) regime.media_freedom_mode = 0;
        regime.local_autonomy_mode = std::clamp(2 - constitution.int_value_of("local_autonomy_level", 2), 0, 2);
        regime.emergency_term_limit = std::clamp(constitution.int_value_of("emergency_term_limit", 3), 1, 12);
        regime.tribunal_term_years = std::clamp(constitution.int_value_of("tribunal_term_years", 12), 6, 24);
        regime.coalition_stability_clause = (constitution.int_value_of("coalition_stability_clause", 0) != 0);
        int ref_hard = std::clamp(constitution.int_value_of("referendum_quorum_hard", 50), 0, 90);
        if (ref_hard > regime.referendum_threshold_pct) regime.referendum_threshold_pct = ref_hard;
        regime.sync_executive_roles();
        if (regime.current_def().election_threshold_pct > 0.0f)
            regime.electoral_threshold_pct =
                std::clamp(static_cast<int>(std::lround(regime.current_def().election_threshold_pct)), 0, 10);
        if (include_election_system)
            electoral_system = static_cast<ElectoralSystem>(
                std::clamp(constitution.int_value_of("election_system", 0), 0, 2));
        sync_draft_from_constitution();
    }

    void sync_draft_from_constitution() {
        auto& cd = regime.const_draft;
        cd.target_regime_id = regime.current_regime_id;
        cd.quorum_pct = quorum_pct;
        cd.committee_role = committee_role;
        cd.president_selection = president_selection;
        cd.civic_initiative_threshold = civic_initiative_threshold;
        cd.mp_immunity = mp_immunity;
        cd.court_review_pct = regime.court_review_pct;
        cd.union_rights = union_rights;
        cd.ownership_model = ownership_model;
        cd.legal_hierarchy = legal_hierarchy;
        cd.assembly_freedom = assembly_freedom;
        cd.term_length_turns = regime.term_length_turns;
        cd.electoral_system = static_cast<int>(electoral_system);
        cd.senate_veto_mode = regime.senate_veto_mode;
        cd.constitutional_ratification_mode = regime.constitutional_ratification_mode;
        cd.presidential_veto_default = (regime.veto_power == 0) ? 0 : 1;
        cd.debt_brake_pct = (regime.debt_limit_mode == 2) ? 45 : 60;
        cd.central_bank_mandate = economy.rpp_independent ? 0 : 1;
        cd.media_pluralism_guard = regime.media_pluralism_guard;
        cd.emergency_term_limit = regime.emergency_term_limit;
        cd.tribunal_term_years = regime.tribunal_term_years;
        cd.coalition_stability_clause = regime.coalition_stability_clause ? 1 : 0;
        cd.referendum_quorum_hard = regime.referendum_threshold_pct;
    }

    // Nowa konstytucja ustanawia artykuly odpowiadajace wartosciom z kreatora.
    void sync_constitution_from_draft() {
        constitution.ensure_defaults();
        const auto& cd = regime.const_draft;
        auto pick = [&](const std::string& effect, float value) {
            int idx = constitution.index_for_effect_value(effect, value);
            if (idx >= 0) constitution.enacted[effect] = idx;
        };
        pick("term_length_turns", static_cast<float>(cd.term_length_turns));
        if (cd.veto_power == 1) pick("veto_threshold", 0.60f);
        else if (cd.veto_power == 2) pick("veto_threshold", 0.66f);
        pick("party_ban_allowed", cd.party_ban_clause >= 1 ? 1.0f : 0.0f);
        pick("court_review", static_cast<float>(cd.court_review_pct));
        pick("election_system", static_cast<float>(cd.electoral_system));
        constitution.set_effect_value("quorum_pct", static_cast<float>(cd.quorum_pct));
        constitution.set_effect_value("committee_role", static_cast<float>(cd.committee_role));
        constitution.set_effect_value("president_selection", static_cast<float>(cd.president_selection));
        constitution.set_effect_value("civic_initiative_threshold", static_cast<float>(cd.civic_initiative_threshold));
        constitution.set_effect_value("mp_immunity", static_cast<float>(cd.mp_immunity));
        constitution.set_effect_value("union_rights", static_cast<float>(cd.union_rights));
        constitution.set_effect_value("ownership_model", static_cast<float>(cd.ownership_model));
        constitution.set_effect_value("legal_hierarchy", static_cast<float>(cd.legal_hierarchy));
        constitution.set_effect_value("assembly_freedom", static_cast<float>(cd.assembly_freedom));
        constitution.set_effect_value("senate_veto_mode", static_cast<float>(cd.senate_veto_mode));
        constitution.set_effect_value("constitutional_ratification_mode", static_cast<float>(cd.constitutional_ratification_mode));
        const int eff_pv = (cd.veto_power == 0) ? 0 : cd.presidential_veto_default;
        constitution.set_effect_value("presidential_veto_default", static_cast<float>(eff_pv));
        const int eff_brake = (cd.debt_limit_mode == 2) ? 45 : ((cd.debt_limit_mode == 0) ? 100 : cd.debt_brake_pct);
        constitution.set_effect_value("debt_brake_pct", static_cast<float>(eff_brake));
        const int eff_cbm = (cd.rpp_constitutional != 0) ? 1 : cd.central_bank_mandate;
        constitution.set_effect_value("central_bank_mandate", static_cast<float>(eff_cbm));
        constitution.set_effect_value("media_pluralism_guard", static_cast<float>(cd.media_pluralism_guard));
        constitution.set_effect_value("local_autonomy_level", static_cast<float>(cd.local_autonomy_level));
        constitution.set_effect_value("emergency_term_limit", static_cast<float>(cd.emergency_term_limit));
        constitution.set_effect_value("tribunal_term_years", static_cast<float>(cd.tribunal_term_years));
        constitution.set_effect_value("coalition_stability_clause", static_cast<float>(cd.coalition_stability_clause));
        constitution.set_effect_value("referendum_quorum_hard", static_cast<float>(cd.referendum_quorum_hard));
        apply_constitution_articles(true);
        regime.presidential_election_cooldown_turns_left = 0; // zmiana konstytucji odblokowuje przyspieszone wybory
    }

    bool cabinet_briefing_action(size_t slot_idx, d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (slot_idx >= cabinet.size()) return false;
        auto& sl = cabinet[slot_idx];
        if (sl.party_id == "WAKAT" || sl.minister_name.empty()) {
            out_msg = "Obsadz najpierw wakat w tym resorcie.";
            status_banner = out_msg;
            return false;
        }
        if (bridge.get_pc() < 2.0f) {
            out_msg = "Odprawa resortowa wymaga 2 PC.";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(2.0f);
        sl.competence = std::min(100, sl.competence + 6);
        if (sl.scandal_active && sl.competence >= 75) sl.scandal_active = false;
        const char* neuron = (sl.key == "ECONOMY" || sl.key == "TAX") ? "GDP"
                           : (sl.key == "LAW_ORDER" || sl.key == "LAWANDORDER" ? "Corruption"
                           : (sl.key == "WELFARE" ? "PovertyRate"
                           : (sl.key == "PUBLICSERVICES" ? "Health"
                           : (sl.key == "FOREIGNPOLICY" ? "ForeignRelations"
                           : (sl.key == "TRANSPORT" ? "InternationalTrade" : "Stability")))));
        const float delta = (sl.key == "LAW_ORDER" || sl.key == "LAWANDORDER" || sl.key == "WELFARE") ? -0.015f : +0.015f;
        courts.pending_neuron_effects.push_back({neuron, delta});
        out_msg = "Odprawa resortu " + sl.title_pl + " (-2 PC): kompetencja " +
                  std::to_string(sl.competence) + "% (" + neuron + ").";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool accelerate_gov_bill(d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (bridge.get_pc() < 2.0f) {
            out_msg = "Priorytet rzadowy wymaga 2 PC.";
            status_banner = out_msg;
            return false;
        }
        for (auto& b : bills) {
            if (!b.is_opposition_bill && b.stage != BillStage::VOTING) {
                bridge.spend_pc(2.0f);
                b.stage = BillStage::VOTING;
                b.urgent_mode = true;
                out_msg = "Priorytet rzadowy (-2 PC): ustawa '" + b.title + "' skierowana bezposrednio pod glosowanie!";
                status_banner = out_msg;
                save_state();
                return true;
            }
        }
        out_msg = "Brak projektu rzadowego oczekujacego w kolejce przed glosowaniem.";
        status_banner = out_msg;
        return false;
    }

    bool court_review_decree_action(d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (bridge.get_pc() < 2.0f) {
            out_msg = "Wniosek o kontrole dekretow/stanu wyj. wymaga 2 PC.";
            status_banner = out_msg;
            return false;
        }
        if (courts.has_open_case(d4gse::courts::CourtType::CONSTITUTIONAL_TRIBUNAL,
                                 d4gse::courts::CaseType::CONSTITUTIONAL_REVIEW)) {
            out_msg = "TK juz rozpoznaje sprawe konstytucyjna.";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(2.0f);
        const float ev = (regime.emergency_state != d4gse::regime::EmergencyState::NONE) ? 72.0f : 48.0f;
        courts.open_case(d4gse::courts::CourtType::CONSTITUTIONAL_TRIBUNAL,
            d4gse::courts::CaseType::CONSTITUTIONAL_REVIEW, turn, -1, -1,
            regime.emergency_state != d4gse::regime::EmergencyState::NONE
                ? "Kontrola Stanu Wyjatkowego i Dekretow"
                : "Kontrola Dekretow Wykonawczych",
            ev, "Rzecznik Praw / Poslowie", "Art. 15 i Art. 22 Konstytucji");
        out_msg = "Zlozono wniosek do TK o kontrole dekretow i uprawnien nadzwyczajnych (-2 PC).";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool court_fast_ruling_action(d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (bridge.get_pc() < 2.0f) {
            out_msg = "Przyspieszenie rozstrzygniecia wymaga 2 PC.";
            status_banner = out_msg;
            return false;
        }
        bool has_open = false;
        for (const auto& c : courts.docket) {
            if (c.status == d4gse::courts::CaseStatus::OPEN || c.status == d4gse::courts::CaseStatus::IN_PROGRESS) {
                has_open = true;
                break;
            }
        }
        if (!has_open) {
            out_msg = "Brak otwartych spraw w wokandzie do przyspieszenia.";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(2.0f);
        int closed = courts.step(turn + 2);
        out_msg = "Przyspieszono wokande (-2 PC): rozstrzygnieto " + std::to_string(closed) + " spraw(y).";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool court_rule_of_law_audit(d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (bridge.get_pc() < 3.0f) {
            out_msg = "Audyt praworzadnosci wymaga 3 PC.";
            status_banner = out_msg;
            return false;
        }
        if (courts.avg_independence_all() < 45.0f) {
            out_msg = "Niezaleznosc sadow zbyt niska (<45%) na skuteczny audyt antykorupcyjny.";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(3.0f);
        regime.regime_legitimacy = std::min(100, regime.regime_legitimacy + 3);
        courts.pending_neuron_effects.push_back({"Corruption", -0.025f});
        courts.pending_neuron_effects.push_back({"Democracy", +0.015f});
        out_msg = "Audyt Praworzadnosci (-3 PC): +3 legitymizacji, -Korupcja, +Demokracja.";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool max_terms_reached() const {
        return regime.max_terms > 0 && terms_served >= regime.max_terms;
    }

    bool has_rebels_in_party(int party_idx) const {
        if (party_idx < 0 || party_idx >= static_cast<int>(parties.size())) return false;
        const std::string pid = parties[static_cast<size_t>(party_idx)].id;
        for (const auto& m : mps)
            if (m.party_id == pid && m.last_rebel) return true;
        return false;
    }

    bool reroll_seats_paid(d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (seat_reroll_used) {
            out_msg = "Mandaty mozna przelosowac tylko raz na kadencje (11.6).";
            status_banner = out_msg;
            return false;
        }
        const int cost = 8;
        if (bridge.get_pc() < static_cast<float>(cost)) {
            out_msg = "Za malo PC na przelosowanie mandatow (potrzeba 8 PC).";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(static_cast<float>(cost));
        seat_reroll_used = true;
        init_or_sync_from_game(bridge, true);
        out_msg = "Przelosowano mandaty Sejmu (-8 PC, raz na kadencje).";
        status_banner = out_msg;
        return true;
    }

    bool dissolve_parliament(d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (max_terms_reached()) {
            out_msg = "LIMIT KADENCJI (" + std::to_string(regime.max_terms) +
                      "): konstytucja blokuje rozwiazanie Sejmu i kolejna kadencje.";
            status_banner = out_msg;
            return false;
        }
        const int cost = 10;
        if (bridge.get_pc() < static_cast<float>(cost)) {
            out_msg = "Za malo PC na rozwiazanie Sejmu (potrzeba 10 PC).";
            status_banner = out_msg;
            return false;
        }
        bool majority = government_seats() * 2 > total_seats;
        bool failed_budget = (failed_gov_bills > 0) || gov_collapsed;
        if (!majority && !failed_budget) {
            out_msg = "Rozwiazanie Sejmu wymaga wiekszosci rzadowej lub nieudanego budzetu/wotum.";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(static_cast<float>(cost));
        out_msg = "Rozwiazano Sejm! Zarzadzono przyspieszone wybory (-10 PC).";
        status_banner = out_msg;
        save_state();
        bridge.trigger_snap_election();
        return true;
    }

    void apply_constitution_draft() {
        const auto& cd = regime.const_draft;
        if (regime.registry.count(cd.target_regime_id))
            regime.current_regime_id = cd.target_regime_id;
        regime.rule_social = std::clamp(cd.rule_social, 0, 3);
        regime.rule_economic = std::clamp(cd.rule_economic, 0, 3);
        regime.rule_security = std::clamp(cd.rule_security, 0, 3);
        regime.rule_constitution = std::clamp(cd.rule_constitution, 0, 3);
        electoral_system = static_cast<ElectoralSystem>(std::clamp(cd.electoral_system, 0, 2));
        regime.electoral_threshold_pct = std::clamp(cd.electoral_threshold_pct, 0, 10);
        regime.veto_power = std::clamp(cd.veto_power, 0, 2);
        regime.judiciary_mode = std::clamp(cd.judiciary_mode, 0, 2);
        regime.debt_limit_mode = std::clamp(cd.debt_limit_mode, 0, 2);
        regime.media_freedom_mode = std::clamp(cd.media_freedom_mode, 0, 2);
        regime.term_length_turns = std::clamp(cd.term_length_turns, 0, 24);
        regime.party_ban_clause = std::clamp(cd.party_ban_clause, 0, 2);
        regime.upper_chamber_mode = std::clamp(cd.upper_chamber_mode, 0, 2);
        regime.local_autonomy_mode = std::clamp(cd.local_autonomy_mode, 0, 2);
        regime.emergency_approval = std::clamp(cd.emergency_approval, 0, 2);
        regime.referendum_required = std::clamp(cd.referendum_required, 0, 1);
        regime.default_bill_impl_turns = std::clamp(cd.default_bill_impl_turns, 1, 6);
        regime.max_bills_per_turn = std::clamp(cd.max_bills_per_turn, 0, 12);
        economy.rpp_independent = (cd.rpp_constitutional == 0);
        if (regime.registry.count(regime.current_regime_id)) {
            auto& def = regime.registry[regime.current_regime_id];
            def.decree_mode = static_cast<d4gse::regime::DecreeMode>(std::clamp(cd.decree_mode, 0, 2));
            if (cd.term_length_turns == 0)
                def.election_mode = d4gse::regime::ElectionMode::ELECTIONS_SUSPENDED;
        }
        if (cd.judiciary_mode == 1) regime.institutions[1].control = std::max(regime.institutions[1].control, 55);
        else if (cd.judiciary_mode == 2) regime.institutions[1].control = std::max(regime.institutions[1].control, 80);
        else regime.institutions[1].control = std::min(regime.institutions[1].control, 25);
        if (cd.media_freedom_mode == 1) regime.institutions[4].control = std::max(regime.institutions[4].control, 50);
        else if (cd.media_freedom_mode == 2) regime.institutions[4].control = std::max(regime.institutions[4].control, 82);
        else regime.institutions[4].control = std::min(regime.institutions[4].control, 25);
        if (regime.current_regime_id == "PARLIAMENTARY_DEMOCRACY") {
            banned_party_ids.clear();
            banned_party_ptrs.clear();
            for (auto& p : parties) if (p.status == PartyStatus::BANNED) p.status = PartyStatus::OPPOSITION;
        }
        regime.sync_executive_roles();
        regime.institutional_lag_turns = 2;
        auto queue_const_pol = [&](const std::string& pid) {
            if (std::find(economy.pending_completed_policies.begin(), economy.pending_completed_policies.end(), pid) == economy.pending_completed_policies.end())
                economy.pending_completed_policies.push_back(pid);
        };
        if (cd.veto_power == 2) queue_const_pol("PresidentialVetoPowers");
        if (cd.judiciary_mode == 0) queue_const_pol("JudiciaryIndependence");
        else if (cd.judiciary_mode == 2) queue_const_pol("ConstitutionalTribunalCapture");
        if (cd.debt_limit_mode == 2) queue_const_pol("SovereignDebtAmortizationScheme");
        if (cd.party_ban_clause == 2) queue_const_pol("OppositionPartyBan");
        if (cd.rpp_constitutional == 0) queue_const_pol("CentralBankIndependenceAct");
        if (cd.local_autonomy_mode == 0) queue_const_pol("DecentralizedSelfGovernment");

        regime.max_terms = std::clamp(cd.max_terms, 0, 8);
        regime.veto_threshold = (cd.veto_threshold_mode != 0 || cd.veto_power == 2) ? 0.66f : 0.60f;
        regime.local_autonomy_mode = std::clamp(2 - cd.local_autonomy_level, 0, 2);
        regime.referendum_threshold_pct = std::clamp(cd.referendum_quorum_hard, 0, 90);
        // Natychmiastowe realne efekty nowej konstytucji na gre (neurony D4)
        courts.pending_neuron_effects.push_back({"Democracy", (cd.judiciary_mode == 0 ? 0.04f : -0.04f) + (cd.media_freedom_mode == 0 ? 0.03f : -0.04f)});
        courts.pending_neuron_effects.push_back({"Corruption", (cd.fiscal_audit_chamber ? -0.03f : 0.02f) + (cd.judiciary_mode == 0 ? -0.02f : 0.02f)});
        courts.pending_neuron_effects.push_back({"Inflation", (cd.rpp_constitutional == 0 ? -0.02f : 0.02f)});
        courts.pending_neuron_effects.push_back({"GDP", (cd.ownership_model == 0 ? 0.02f : (cd.ownership_model == 2 ? -0.015f : 0.0f))});
        courts.pending_neuron_effects.push_back({"Stability", 0.03f});
        courts.pending_neuron_effects.push_back({"ForeignRelations", (cd.legal_hierarchy == 2 ? 0.03f : (cd.legal_hierarchy == 0 ? -0.02f : 0.0f))});
        // Gleboki wplyw docelowego ustroju na ogol kraju (grupy spoleczne, handel, sankcje)
        const auto& rdef_c = regime.current_def();
        if (rdef_c.election_mode == d4gse::regime::ElectionMode::ELECTIONS_SUSPENDED ||
            rdef_c.decree_mode == d4gse::regime::DecreeMode::DECREE_FULL) {
            regime.international_sanctions = std::min(100, regime.international_sanctions + 12);
            courts.pending_neuron_effects.push_back({"Patriot", +0.04f});
            courts.pending_neuron_effects.push_back({"Liberal", -0.05f});
            courts.pending_neuron_effects.push_back({"InternationalTrade", -0.03f});
        } else {
            regime.international_sanctions = std::max(0, regime.international_sanctions - 8);
            courts.pending_neuron_effects.push_back({"Liberal", +0.03f});
            courts.pending_neuron_effects.push_back({"InternationalTrade", +0.02f});
        }
        courts.pending_neuron_effects.push_back({"TradeUnionist", (cd.union_rights == 2 ? +0.03f : (cd.union_rights == 0 ? -0.03f : 0.0f))});
        courts.pending_neuron_effects.push_back({"Capitalist", (cd.ownership_model == 0 ? +0.03f : (cd.ownership_model == 2 ? -0.03f : 0.0f))});
        courts.tk_seats_limit = std::clamp(regime.const_draft.tribunal_size, 5, 21);
        courts.sn_seats_limit = std::clamp(regime.const_draft.supreme_court_size, 5, 21);
        rebuild_senate_from_parties();
        sync_constitution_from_draft();
        selected_rule = int_to_rule(regime.rule_social);
        save_state();
    }

    bool president_action(int act_id, d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (act_id < 0 || act_id > 3) return false;
        if (act_id == 3 && courts.has_open_case(d4gse::courts::CourtType::SUPREME_COURT,
                                               d4gse::courts::CaseType::COMPETENCE_DISPUTE)) {
            out_msg = "Sad Najwyzszy juz rozpatruje spor kompetencyjny.";
            status_banner = out_msg;
            return false;
        }
        const bool player_controls_head = !player_party_id.empty() &&
            regime.head_of_state_party_id == player_party_id;
        const bool ai_decides = !player_controls_head;
        std::string accepted_prefix;
        if (ai_decides) {
            accepted_prefix = "Glowa Panstwa przyjela wniosek: ";
        }
        if (act_id == 2)
        {
            const bool ok = send_bill_to_tribunal(bridge, out_msg);
            if (ok && ai_decides) { out_msg = accepted_prefix + out_msg; status_banner = out_msg; save_state(); }
            return ok;
        }
        if (act_id == 3) {
            if (bridge.get_pc() < 5.0f) {
                out_msg = "Za malo PC na wniosek o rozstrzygniecie sporu (5 PC).";
                status_banner = out_msg;
                return false;
            }
            bridge.spend_pc(5.0f);
            courts.open_case(d4gse::courts::CourtType::SUPREME_COURT,
                d4gse::courts::CaseType::COMPETENCE_DISPUTE, turn, -1, -1,
                "Spor kompetencyjny: Glowa Panstwa - Rzad",
                static_cast<float>(std::clamp(regime.current_def().president_power, 0, 100)));
            out_msg = (ai_decides ? accepted_prefix : std::string{}) +
                "Zlozono do Sadu Najwyzszego wniosek o rozstrzygniecie sporu kompetencyjnego (-5 PC).";
            status_banner = out_msg;
            save_state();
            return true;
        }
        const int cost = 2;
        if (bridge.get_pc() < static_cast<float>(cost)) {
            out_msg = "Za malo PC na akcje prezydencka (" + std::to_string(cost) + " PC).";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(static_cast<float>(cost));
        const int authority = std::clamp(regime.current_def().president_power, 0, 100);
        const int effect_scale = std::clamp(authority, 20, 100);
        const bool is_mon = (regime.current_regime_id == "CONSTITUTIONAL_MONARCHY" || regime.current_regime_id == "ABSOLUTE_MONARCHY");
        const bool is_aut = (regime.current_def().decree_mode == d4gse::regime::DecreeMode::DECREE_FULL);
        if (act_id == 0) {
            if (is_mon) {
                regime.crown_neutrality = std::min(100, regime.crown_neutrality + 5);
                regime.exec_conflict.head_vs_pm = std::max(5, regime.exec_conflict.head_vs_pm - 14);
                courts.pending_neuron_effects.push_back({"Stability", +0.02f});
                out_msg = "Rada Koronna (-2 PC): +5 neutralnosci Korony, -14 konfliktu z Rzadem.";
            } else if (is_aut) {
                regime.regime_stability = std::min(100, regime.regime_stability + 6);
                regime.institutions[5].control = std::min(100, regime.institutions[5].control + 8);
                regime.regime_legitimacy = std::max(0, regime.regime_legitimacy - 3);
                courts.pending_neuron_effects.push_back({"Stability", +0.025f});
                out_msg = "Dekret Wykonawczy (-2 PC): +6 Stabilnosci, +8 Kontroli Urzedu, -3 Legitymizacji.";
            } else {
                regime.exec_conflict.head_vs_pm = std::max(5, regime.exec_conflict.head_vs_pm - (18 * effect_scale / 100));
                regime.exec_conflict.head_vs_sejm = std::max(5, regime.exec_conflict.head_vs_sejm - (15 * effect_scale / 100));
                regime.pm_approval = std::min(100, regime.pm_approval + 4);
                regime.institutions[5].loyalty = std::min(100, regime.institutions[5].loyalty + (8 * effect_scale / 100));
                courts.pending_neuron_effects.push_back({"Stability", +0.02f * (effect_scale / 100.0f)});
                out_msg = "Konsultacje z Rzadem (-2 PC): obnizono konflikt GP-PM/Sejm, +4% zaufania PM.";
            }
        } else if (act_id == 1) {
            if (regime.current_regime_id == "PRESIDENTIAL_DEMOCRACY" || is_aut) {
                regime.regime_stability = std::min(100, regime.regime_stability + 4);
                regime.institutions[5].control = std::min(100, regime.institutions[5].control + 6);
                regime.exec_conflict.head_vs_sejm = std::min(100, regime.exec_conflict.head_vs_sejm + 5);
                courts.pending_neuron_effects.push_back({"GDP", +0.015f});
                out_msg = "Rozporzadzenie Prezydenta (-2 PC): +4 Stabilnosci, +6 Kontroli, +PKB.";
            } else {
                regime.pm_approval = std::min(100, regime.pm_approval + (5 * effect_scale / 100));
                regime.regime_legitimacy = std::min(100, regime.regime_legitimacy + (4 * effect_scale / 100));
                regime.institutions[5].legitimacy = std::min(100, regime.institutions[5].legitimacy + (6 * effect_scale / 100));
                const bool is_dem = (regime.current_def().election_mode == d4gse::regime::ElectionMode::ELECTIONS_FREE);
                courts.pending_neuron_effects.push_back({is_dem ? "Democracy" : "Stability", +0.02f});
                out_msg = "Oredzie do Narodu (-2 PC): +zaufanie, +legitymizacja i " + std::string(is_dem ? "Demokracja" : "Stabilnosc") + ".";
            }
        }
        if (ai_decides) out_msg = accepted_prefix + out_msg;
        status_banner = out_msg;
        save_state();
        return true;
    }

    void reset_constitution_procedure(std::string& out_msg) {
        const_ratification_stage = ConstRatificationStage::NONE;
        const_ratification_touches_pres = false;
        bills.erase(std::remove_if(bills.begin(), bills.end(), [](const Bill& b) {
            return b.type == BillType::NEW_CONSTITUTION;
        }), bills.end());
        out_msg = "Zresetowano procedure konstytucyjna — mozesz zglosic nowy projekt do Sejmu.";
        status_banner = out_msg;
        save_state();
    }

    bool stage_new_constitution(d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        const int cost = 4;
        if (regime.const_draft.target_regime_id != regime.current_regime_id) {
            std::string missing;
            if (!regime.is_path_unlocked(regime.const_draft.target_regime_id, missing)) {
                out_msg = "Sciezka ustroju '" + regime.const_draft.target_regime_id + "' zablokowana: wymagane " + missing + ".";
                status_banner = out_msg;
                return false;
            }
        }
        if (bridge.get_pc() < static_cast<float>(cost)) {
            out_msg = "Za malo PC na zgloszenie Nowej Konstytucji (potrzeba 4 PC).";
            status_banner = out_msg;
            return false;
        }
        bool has_const_bill = false;
        for (const auto& b : bills) {
            if (b.type == BillType::NEW_CONSTITUTION) { has_const_bill = true; break; }
        }
        if (has_const_bill) {
            out_msg = "Projekt Nowej Konstytucji juz czeka w kolejce Sejmu — przejdz do zakladki USTAWY i przeglosuj go.";
            status_banner = out_msg;
            return false;
        }
        if (const_ratification_stage != ConstRatificationStage::NONE) {
            // Jesli nie ma ustawy w Sejmie a ugrzezlo na starym etapie, pozwol zresetowac lub odblokowac
            const_ratification_stage = ConstRatificationStage::NONE;
        }
        bridge.spend_pc(static_cast<float>(cost));
        const bool touches_pres = (regime.const_draft.veto_power != regime.veto_power) ||
                                  (regime.const_draft.presidential_veto_default == 0) ||
                                  (regime.const_draft.president_selection != president_selection) ||
                                  (regime.const_draft.target_regime_id != regime.current_regime_id);
        const_ratification_stage = ConstRatificationStage::SEJM_FIRST;
        const_ratification_touches_pres = touches_pres;
        Bill b;
        b.bill_id = "CONST-" + std::to_string(turn);
        b.policy_id = "NewConstitution";
        auto it_reg = regime.registry.find(regime.const_draft.target_regime_id);
        std::string rname = (it_reg != regime.registry.end()) ? it_reg->second.name_pl : regime.const_draft.target_regime_id;
        b.title = std::string("NOWA KONSTYTUCJA (") + rname + (touches_pres ? ", 4/5 Urzad GP)" : ")");
        b.department = "CONSTITUTION";
        b.type = BillType::NEW_CONSTITUTION;
        b.touches_presidential_office = touches_pres;
        b.pc_spent = cost;
        b.proposed_turn = turn;
        b.staged_draft = false;
        b.ideology = {0.0f, -0.25f, 0.0f, 0.15f, 0.0f, 0.25f};
        bills.push_back(std::move(b));
        selected_rule = int_to_rule(regime.rule_constitution);
        save_state();
        out_msg = touches_pres
            ? "Zgloszono NOWA KONSTYTUCJE (zmiana urzedu Prezydenta: wymagane 4/5 Sejmu, bez weta GP)!"
            : "Zgloszono projekt NOWEJ KONSTYTUCJI do Sejmu (Etap 1/5: Sejm I czytanie)!";
        status_banner = out_msg;
        return true;
    }

    bool advance_constitution_senate(d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (const_ratification_stage != ConstRatificationStage::SENATE_AMENDMENTS) {
            out_msg = "Konstytucja nie znajduje sie obecnie na etapie poprawek Senatu.";
            status_banner = out_msg;
            return false;
        }
        if (bridge.get_pc() < 1.0f) {
            out_msg = "Opinia Senatu o Konstytucji wymaga 1 PC.";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(1.0f);
        if (senate_gov_seats() > (senate_total_seats / 2)) {
            const_ratification_stage = ConstRatificationStage::REFERENDUM;
            out_msg = "Senat przyjal Konstytucje bez poprawek (-1 PC) -> pominieto II czytanie, przejdz do REFERENDUM!";
        } else {
            const_ratification_stage = ConstRatificationStage::SEJM_SECOND;
            Bill b;
            b.bill_id = "CONST2-" + std::to_string(turn);
            b.policy_id = "NewConstitutionSenate";
            b.title = "NOWA KONSTYTUCJA (II Czytanie po poprawkach Senatu)";
            b.department = "CONSTITUTION";
            b.type = BillType::NEW_CONSTITUTION;
            b.touches_presidential_office = const_ratification_touches_pres;
            b.pc_spent = 1;
            b.proposed_turn = turn;
            b.staged_draft = false;
            b.ideology = {0.0f, -0.20f, 0.0f, 0.10f, 0.0f, 0.20f};
            bills.push_back(std::move(b));
            selected_rule = (regime.senate_veto_mode == 2) ? MajorityRule::THREE_FIFTHS : int_to_rule(regime.rule_constitution);
            out_msg = "Senat zglosil poprawki (-1 PC) -> skierowano do II glosowania Sejmu!";
        }
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool sign_new_constitution(d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        (void)bridge;
        if (const_ratification_stage != ConstRatificationStage::HEAD_SIGNATURE) {
            out_msg = "Konstytucja nie przeszla jeszcze pelnej sciezki Sejmu, Senatu i Referendum.";
            status_banner = out_msg;
            return false;
        }
        apply_constitution_draft();
        const_ratification_stage = ConstRatificationStage::NONE;
        const_ratification_touches_pres = false;
        regime.regime_legitimacy = std::min(100, regime.regime_legitimacy + 10);
        out_msg = "NOWA KONSTYTUCJA PODPISANA I OGLOSZONA! Weszla w zycie (+10 legitymizacji)!";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool stage_revoke_presidential_veto(d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (!regime.executive_veto_active && regime.veto_power == 0) {
            out_msg = "Prawo weta Prezydenta jest juz odwolane.";
            status_banner = out_msg;
            return false;
        }
        if (bridge.get_pc() < 4.0f) {
            out_msg = "Wniosek o odwolanie weta Prezydenta wymaga 4 PC.";
            status_banner = out_msg;
            return false;
        }
        for (const auto& b : bills) {
            if (b.regime_action_id == "REVOKE_PRES_VETO") {
                out_msg = "Wniosek o odwolanie weta Prezydenta juz czeka w kolejce Sejmu.";
                status_banner = out_msg;
                return false;
            }
        }
        bridge.spend_pc(4.0f);
        Bill b;
        b.bill_id = "REV-VETO-" + std::to_string(turn);
        b.policy_id = "RevokePresidentialVeto";
        b.title = "Odwolanie Weta Prezydenta (4/5 Sejmu, bez weta GP)";
        b.department = "CONSTITUTION";
        b.type = BillType::CONSTITUTIONAL_REFORM;
        b.regime_action_id = "REVOKE_PRES_VETO";
        b.touches_presidential_office = true;
        b.pc_spent = 4;
        b.proposed_turn = turn;
        b.staged_draft = false;
        b.ideology = {0.0f, 0.25f, 0.0f, -0.10f, 0.0f, 0.15f};
        bills.push_back(std::move(b));
        out_msg = "Zgloszono Odwolanie Weta Prezydenta (-4 PC): wymaga 4/5 Sejmu, Prezydent nie moze zawetowac!";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool hold_constitutional_referendum(float approval, d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (const_ratification_stage != ConstRatificationStage::REFERENDUM) {
            out_msg = "Referendum dostepne dopiero po uchwaleniu w Sejmie i opinii Senatu (Etap 4/5)!";
            status_banner = out_msg;
            return false;
        }
        const int cost = 4;
        if (bridge.get_pc() < static_cast<float>(cost)) {
            out_msg = "Za malo PC na Referendum Konstytucyjne (4 PC).";
            status_banner = out_msg;
            return false;
        }
        bridge.spend_pc(static_cast<float>(cost));
        const auto act_pols = collect_active_policy_ids();
        bool has_civic_ref = (std::find(act_pols.begin(), act_pols.end(), "ConstitutionalReferendum") != act_pols.end());
        float support = approval * 100.0f + (regime.institutions[4].control - 30) * 0.22f + (has_civic_ref ? 6.0f : 0.0f);
        campaign_seed ^= campaign_seed << 13;
        campaign_seed ^= campaign_seed >> 17;
        campaign_seed ^= campaign_seed << 5;
        float noise = static_cast<float>(static_cast<int>(campaign_seed % 11u) - 5);
        float final_pct = std::clamp(support + noise, 15.0f, 88.0f);
        campaign_seed ^= campaign_seed << 13;
        campaign_seed ^= campaign_seed >> 17;
        campaign_seed ^= campaign_seed << 5;
        float turnout = 38.0f + (approval - 0.5f) * 25.0f + (has_civic_ref ? 8.0f : 0.0f) +
                        static_cast<float>(static_cast<int>(campaign_seed % 9u) - 4);
        turnout = std::clamp(turnout, 20.0f, 85.0f);
        const int threshold = std::clamp(regime.referendum_threshold_pct, 0, 90);
        const bool valid = turnout >= static_cast<float>(threshold);
        if (!valid) {
            regime.regime_legitimacy = std::max(0, regime.regime_legitimacy - 6);
            out_msg = "REFERENDUM NIEWAZNE: frekwencja " + std::to_string(static_cast<int>(turnout)) +
                      "% ponizej progu " + std::to_string(threshold) + "% (-6 legitymizacji, konstytucja bez zmian).";
        } else if (final_pct >= 50.0f) {
            const_ratification_stage = ConstRatificationStage::HEAD_SIGNATURE;
            out_msg = "REFERENDUM WYGRANE (" + std::to_string(static_cast<int>(final_pct)) +
                      "% ZA, frekwencja " + std::to_string(static_cast<int>(turnout)) +
                      "%)! Etap 5/5: czeka na PODPIS GLOWY PANSTWA!";
        } else {
            const_ratification_stage = ConstRatificationStage::NONE;
            regime.regime_legitimacy = std::max(0, regime.regime_legitimacy - 14);
            out_msg = "REFERENDUM PRZEGRANE (" + std::to_string(static_cast<int>(final_pct)) + "% ZA, frekwencja " +
                      std::to_string(static_cast<int>(turnout)) + "%)! Konstytucja odrzucona (-14 leg.).";
        }
        status_banner = out_msg;
        save_state();
        return valid && final_pct >= 50.0f;
    }

    bool stage_budget_bill(d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        for (const auto& b : bills) {
            if (b.type == BillType::BUDGET_BILL) {
                out_msg = "Ustawa Budzetowa juz czeka w kolejce Sejmu.";
                status_banner = out_msg;
                return false;
            }
        }
        Bill b;
        b.bill_id = "BUDGET-" + std::to_string(turn);
        b.policy_id = "AnnualBudget";
        b.title = "Ustawa Budzetowa Panstwa (Tura " + std::to_string(turn) + ")";
        b.department = "ECONOMY";
        b.type = BillType::BUDGET_BILL;
        b.pc_spent = 0;
        b.proposed_turn = turn;
        b.staged_draft = false;
        b.ideology = {0.10f, 0.0f, 0.0f, 0.0f, 0.15f, 0.05f};
        bills.push_back(std::move(b));
        economy.budget_bill_pending = true;
        out_msg = "Zgloszono Ustawe Budzetowa do Sejmu (prog wg Konstytucji)!";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool stage_strategic_project(size_t proj_idx, d4gse::engine::GameBridge& bridge, std::string& out_msg) {
        if (proj_idx >= economy.projects.size()) return false;
        const auto& pr = economy.projects[proj_idx];
        if (pr.active || pr.completed) {
            out_msg = "Ten projekt jest juz w realizacji lub zostal ukonczony.";
            status_banner = out_msg;
            return false;
        }
        if (bridge.get_pc() < static_cast<float>(pr.pc_cost)) {
            out_msg = "Za malo PC na projekt " + pr.title_pl + " (" + std::to_string(pr.pc_cost) + " PC).";
            status_banner = out_msg;
            return false;
        }
        for (const auto& b : bills) {
            if (b.regime_action_id == pr.id) {
                out_msg = "Ten projekt juz czeka na glosowanie w Sejmie.";
                status_banner = out_msg;
                return false;
            }
        }
        bridge.spend_pc(static_cast<float>(pr.pc_cost));
        economy.projects[proj_idx].phase = 1; // Faza 1: W Sejmie
        Bill b;
        b.bill_id = "EPROJ-" + pr.id + "-" + std::to_string(turn);
        b.policy_id = pr.d4_policy_id;
        b.title = "[Inwestycja] " + pr.title_pl;
        b.department = "ECONOMY";
        b.type = BillType::STRATEGIC_PROJECT;
        b.regime_action_id = pr.id;
        b.pc_spent = pr.pc_cost;
        b.proposed_turn = turn;
        b.staged_draft = false;
        b.ideology = {0.15f, 0.05f, 0.05f, 0.10f, -0.10f, 0.0f};
        bills.push_back(std::move(b));
        out_msg = "Faza 1: Zgloszono projekt inwestycyjny do Sejmu: " + pr.title_pl + " (-" + std::to_string(pr.pc_cost) + " PC).";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool finalize_strategic_project_phase2(size_t proj_idx, int variant, d4gse::engine::GameBridge* bridge, std::string& out_msg) {
        if (proj_idx >= economy.projects.size()) return false;
        auto& pr = economy.projects[proj_idx];
        if (pr.completed || pr.phase != 3) {
            out_msg = "Projekt nie oczekuje jeszcze na decyzje Fazy 2.";
            status_banner = out_msg;
            return false;
        }
        int sec_bonus = 10;
        float gdp_bonus = pr.final_gdp_bonus;
        float unemp_delta = -0.006f;
        if (variant == 2) {
            if (economy.fx_reserves_mld < 4.0f) {
                out_msg = "Za malo rezerw FX na wariant przyspieszony (potrzeba 4 mld FX).";
                status_banner = out_msg;
                return false;
            }
            economy.fx_reserves_mld = std::max(0.0f, economy.fx_reserves_mld - 4.0f);
            sec_bonus = 18;
            gdp_bonus *= 1.6f;
            unemp_delta = -0.012f;
        } else if (variant == 3) {
            if (bridge && bridge->get_pc() < 2.0f) {
                out_msg = "Za malo PC na wariant zielono-spoleczny (potrzeba 2 PC).";
                status_banner = out_msg;
                return false;
            }
            if (bridge) bridge->spend_pc(2.0f);
            sec_bonus = 12;
            gdp_bonus *= 0.95f;
            unemp_delta = -0.008f;
            if (bridge) {
                bridge->apply_neuron_delta("Environmentalist", 0.018f);
                bridge->apply_neuron_delta("TradeUnionist", 0.014f);
            }
        }
        pr.phase_event_choice = std::clamp(variant, 1, 3);
        pr.phase = 4;
        pr.completed = true;
        pr.active = false;
        economy.sectors[pr.sector_idx] = std::clamp(economy.sectors[pr.sector_idx] + sec_bonus, 0, 100);
        if (pr.id == "PROJ_RE") economy.resources[0] = std::clamp(economy.resources[0] + 18, 0, 100);
        if (pr.id == "PROJ_LNG") economy.resources[1] = std::clamp(economy.resources[1] + 18, 0, 100);
        if (pr.id == "PROJ_BAT") economy.resources[2] = std::clamp(economy.resources[2] + 18, 0, 100);
        if (pr.id == "PROJ_SEMI" || pr.id == "PROJ_AI") economy.resources[3] = std::clamp(economy.resources[3] + 18, 0, 100);
        if (!pr.d4_policy_id.empty())
            economy.pending_completed_policies.push_back(pr.d4_policy_id);
        if (bridge) {
            bridge->apply_neuron_delta("GDP", gdp_bonus);
            bridge->apply_neuron_delta("Unemployment", unemp_delta);
            bridge->apply_neuron_delta("ForeignInvestment", 0.010f);
        }
        out_msg = "Ukonczono projekt (Faza 2): " + pr.title_pl + " -> trwały impuls PKB i polityka D4!";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool apply_gov_pressure_on_president(int bill_idx, int dir, d4gse::engine::GameBridge* bridge, std::string& out_msg) {
        if (bill_idx < 0 || bill_idx >= static_cast<int>(bills.size())) {
            out_msg = "Wybierz najpierw ustawe w Sejmie lub Senacie.";
            status_banner = out_msg;
            return false;
        }
        if (bridge && bridge->get_pc() < 2.0f) {
            out_msg = "Presja Rzadu na Prezydenta wymaga 2 PC.";
            status_banner = out_msg;
            return false;
        }
        if (bridge) bridge->spend_pc(2.0f);
        auto& b = bills[static_cast<size_t>(bill_idx)];
        b.gov_pressure_on_pres = (dir < 0) ? -1 : 1;
        if (dir < 0) {
            regime.exec_conflict.head_vs_pm = std::min(100, regime.exec_conflict.head_vs_pm + 6);
            out_msg = "Rzad wywarl presje na Prezydenta: ZAWETUJ (" + b.title + ", -2 PC).";
        } else {
            regime.exec_conflict.head_vs_pm = std::max(0, regime.exec_conflict.head_vs_pm - 4);
            out_msg = "Rzad wezwal Prezydenta do PODPISU (" + b.title + ", -2 PC).";
        }
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool run_gov_extra_action(int kind, d4gse::engine::GameBridge* bridge, std::string& out_msg) {
        if (kind == 0) {
            if (bridge && bridge->get_pc() < 3.0f) {
                out_msg = "Pakt Spoleczny wymaga 3 PC.";
                status_banner = out_msg;
                return false;
            }
            if (bridge) {
                bridge->spend_pc(3.0f);
                bridge->apply_neuron_delta("TradeUnionist", 0.015f);
            }
            regime.pm_approval = std::min(100, regime.pm_approval + 8);
            regime.revolution_risk = std::max(0, regime.revolution_risk - 10);
            coalition_friction = std::max(0, coalition_friction - 5);
            out_msg = "Zawarto Pakt Spoleczny (-3 PC): +8 zaufania PM, -10 ryzyka protestow.";
            status_banner = out_msg;
            save_state();
            return true;
        }
        if (kind == 1) {
            if ((bridge && bridge->get_pc() < 3.0f) || economy.fx_reserves_mld < 2.0f) {
                out_msg = "Tarcza Antykryzysowa wymaga 3 PC i 2 mld FX.";
                status_banner = out_msg;
                return false;
            }
            if (bridge) {
                bridge->spend_pc(3.0f);
                bridge->apply_neuron_delta("GDP", 0.012f);
                bridge->apply_neuron_delta("Unemployment", -0.006f);
            }
            economy.fx_reserves_mld = std::max(0.0f, economy.fx_reserves_mld - 2.0f);
            if (economy.econ_crisis_turns > 0) economy.econ_crisis_turns = std::max(0, economy.econ_crisis_turns - 1);
            if (economy.econ_crisis_turns == 0) economy.active_econ_crisis = d4gse::econ::EconCrisisId::NONE;
            out_msg = "Wdrożono Rządowa Tarcze Antykryzysowa (-3 PC, -2 mld FX): impuls PKB w D4!";
            status_banner = out_msg;
            save_state();
            return true;
        }
        return false;
    }

    bool run_president_extra_action(int kind, int bill_idx, d4gse::engine::GameBridge* bridge, std::string& out_msg) {
        if (bridge && bridge->get_pc() < 2.0f) {
            out_msg = "Decyzja Prezydenta wymaga 2 PC.";
            status_banner = out_msg;
            return false;
        }
        if (kind == 0) {
            if (bridge) {
                bridge->spend_pc(2.0f);
                bridge->apply_neuron_delta("_winning_", 0.015f);
            }
            regime.regime_legitimacy = std::min(100, regime.regime_legitimacy + 6);
            regime.revolution_risk = std::max(0, regime.revolution_risk - 6);
            out_msg = "Oredzie Prezydenta do Narodu (-2 PC): +6 legitymacji, +1.5% poparcia.";
            status_banner = out_msg;
            save_state();
            return true;
        }
        if (kind == 1) {
            if (bridge) bridge->spend_pc(2.0f);
            regime.exec_conflict.head_vs_pm = std::max(0, regime.exec_conflict.head_vs_pm - 14);
            regime.exec_conflict.head_vs_sejm = std::max(0, regime.exec_conflict.head_vs_sejm - 10);
            coalition_friction = std::max(0, coalition_friction - 4);
            out_msg = "Zwolano Rade Gabinetowa (-2 PC): zlagodzono konflikt GP-PM i GP-Sejm.";
            status_banner = out_msg;
            save_state();
            return true;
        }
        if (kind == 2) {
            if (bill_idx < 0 || bill_idx >= static_cast<int>(bills.size())) {
                out_msg = "Wybierz najpierw ustawe w Sejmie do pre-kontroli TK.";
                status_banner = out_msg;
                return false;
            }
            if (bridge) bridge->spend_pc(2.0f);
            const auto& b = bills[static_cast<size_t>(bill_idx)];
            courts.open_case(d4gse::courts::CourtType::CONSTITUTIONAL_TRIBUNAL,
                             d4gse::courts::CaseType::CONSTITUTIONAL_REVIEW,
                             turn, static_cast<int>(b.type), -1,
                             "Pre-kontrola TK na wniosek Prezydenta: " + b.title, 72.0f);
            out_msg = "Prezydent skierowal " + b.title + " do pre-kontroli TK (-2 PC).";
            status_banner = out_msg;
            save_state();
            return true;
        }
        return false;
    }

    bool stage_impeach_president(d4gse::engine::GameBridge* bridge, std::string& out_msg) {
        if (president_immunity_lifted) {
            out_msg = "Immunitet Prezydenta zostal juz zniesiony — skieruj go do Trybunalu Stanu!";
            status_banner = out_msg;
            return false;
        }
        for (const auto& b : bills) {
            if (b.type == BillType::IMPEACH_PRESIDENT) {
                out_msg = "Wniosek o impeachment Prezydenta czeka juz w Sejmie.";
                status_banner = out_msg;
                return false;
            }
        }
        if (bridge && bridge->get_pc() < 4.0f) {
            out_msg = "Impeachment Prezydenta wymaga 4 PC.";
            status_banner = out_msg;
            return false;
        }
        if (bridge) bridge->spend_pc(4.0f);
        Bill b;
        b.bill_id = "IMP-PRES-" + std::to_string(turn);
        b.title = "[Impeachment 4/5] Zniesienie Immunitetu Prezydenta";
        b.department = "CONSTITUTION";
        b.type = BillType::IMPEACH_PRESIDENT;
        b.touches_presidential_office = true;
        b.pc_spent = 4;
        b.proposed_turn = turn;
        b.stage = BillStage::VOTING;
        b.ideology = {0.0f, 0.25f, 0.0f, 0.0f, 0.0f, 0.0f};
        bills.push_back(std::move(b));
        out_msg = "Zgloszono wniosek o Impeachment Prezydenta (wymaga 4/5 Sejmu, -4 PC).";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool send_president_to_tribunal(d4gse::engine::GameBridge* bridge, std::string& out_msg) {
        if (!president_immunity_lifted) {
            out_msg = "Najpierw przeglosuj Impeachment Prezydenta (4/5), aby zniesc immunitet!";
            status_banner = out_msg;
            return false;
        }
        if (bridge && bridge->get_pc() < 2.0f) {
            out_msg = "Skierowanie Prezydenta przed Trybunal Stanu wymaga 2 PC.";
            status_banner = out_msg;
            return false;
        }
        if (bridge) bridge->spend_pc(2.0f);
        courts.open_case(d4gse::courts::CourtType::STATE_TRIBUNAL,
                         d4gse::courts::CaseType::MINISTER_TRIAL,
                         turn, -1, -1,
                         "Impeachment Glowy Panstwa przed Trybunalem Stanu: " + head_of_state_name, 88.0f);
        president_immunity_lifted = false;
        regime.head_of_state_party_id.clear();
        head_of_state_name = "p.o. Marszalek Sejmu (Wakat GP)";
        presidential_runoff_pending = true;
        regime.regime_legitimacy = std::max(0, regime.regime_legitimacy - 6);
        out_msg = "Prezydent skierowany do Trybunalu Stanu (-2 PC)! Urzad oprozniony -> nowe wybory GP.";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool stage_impeach_pm(d4gse::engine::GameBridge* bridge, std::string& out_msg) {
        for (const auto& b : bills) {
            if (b.type == BillType::IMPEACH_PM) {
                out_msg = "Wniosek o Impeachment Premiera czeka juz w Sejmie.";
                status_banner = out_msg;
                return false;
            }
        }
        if (bridge && bridge->get_pc() < 3.0f) {
            out_msg = "Impeachment Premiera wymaga 3 PC.";
            status_banner = out_msg;
            return false;
        }
        if (bridge) bridge->spend_pc(3.0f);
        Bill b;
        b.bill_id = "IMP-PM-" + std::to_string(turn);
        b.title = "[Prezydent: Impeachment 3/5] Odwolanie Premiera";
        b.department = "CONSTITUTION";
        b.type = BillType::IMPEACH_PM;
        b.pc_spent = 3;
        b.proposed_turn = turn;
        b.stage = BillStage::VOTING;
        b.is_opposition_bill = (!player_party_id.empty() && regime.head_of_state_party_id != player_party_id);
        b.ideology = {0.0f, -0.25f, 0.0f, 0.0f, 0.0f, 0.0f};
        bills.push_back(std::move(b));
        out_msg = "Zgloszono Impeachment Premiera do Sejmu (prog 3/5, -3 PC).";
        status_banner = out_msg;
        save_state();
        return true;
    }

    void step_protests(d4gse::engine::GameBridge* bridge) {
        if (!protest_active) return;
        protest_turns--;
        if (bridge) {
            bridge->apply_neuron_delta("_winning_", -0.012f);
            bridge->apply_neuron_delta("CrimeRate", 0.008f);
            bridge->apply_neuron_delta("Democracy", -0.004f);
        }
        regime.revolution_risk = std::min(100, regime.revolution_risk + 3);
        if (protest_turns <= 0) {
            protest_active = false;
            protest_intensity = 0;
            protest_reason.clear();
        }
    }

    void step_stability_and_pacts_extra() {
        if (stabilization_pact_turns > 0) {
            stabilization_pact_turns--;
            coalition_friction = std::max(0, coalition_friction - 3);
            regime.revolution_risk = std::max(0, regime.revolution_risk - 2);
        }
        if (regime.prime_minister_name.rfind("WAKAT", 0) == 0) {
            regime.regime_stability = std::max(0, regime.regime_stability - 5);
            coalition_friction = std::min(100, coalition_friction + 6);
        }
        if (status_banner.empty() && gov_status != GovernmentStatus::OPPOSITION_MODE &&
            stabilization_pact_turns == 0 && government_seats() * 2 <= total_seats && coalition_friction >= 55) {
            status_banner = "UWAGA: Rzad mniejszosciowy i wysokie tarcia (" +
                            std::to_string(coalition_friction) + "%) \xe2\x80\x94 grozi wotum nieufnosci!";
        }
    }

    bool sign_stabilization_pact(d4gse::engine::GameBridge* bridge, std::string& out_msg) {
        if (stabilization_pact_turns > 0) {
            out_msg = "Pakt Stabilizacyjny juz obowiazuje (" + std::to_string(stabilization_pact_turns) + " t.).";
            status_banner = out_msg;
            return false;
        }
        if (bridge && bridge->get_pc() < 4.0f) {
            out_msg = "Pakt Stabilizacyjny z opozycja wymaga 4 PC.";
            status_banner = out_msg;
            return false;
        }
        if (bridge) bridge->spend_pc(4.0f);
        stabilization_pact_turns = 4;
        coalition_friction = std::max(0, coalition_friction - 10);
        out_msg = "Zawarto Pakt Stabilizacyjny (4 tury, -4 PC): opozycja wstrzymuje wotum nieufnosci!";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool convene_rbn(d4gse::engine::GameBridge* bridge, std::string& out_msg) {
        if (bridge && bridge->get_pc() < 3.0f) {
            out_msg = "Zwolanie RBN wymaga 3 PC.";
            status_banner = out_msg;
            return false;
        }
        if (bridge) bridge->spend_pc(3.0f);
        regime.coup_risk = std::max(0, regime.coup_risk - 10);
        regime.revolution_risk = std::max(0, regime.revolution_risk - 8);
        regime.international_sanctions = std::max(0, regime.international_sanctions - 6);
        regime.regime_stability = std::min(100, regime.regime_stability + 8);
        out_msg = "Posiedzenie RBN (-3 PC): +8 Stabilnosci, -10 Zamachu, -8 Rew., -6 Sankcji.";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool resolve_protest(int mode, d4gse::engine::GameBridge* bridge, std::string& out_msg) {
        if (!protest_active) {
            out_msg = "Brak aktywnych protestow spolecznych.";
            return false;
        }
        if (mode == 0) {
            if (bridge && bridge->get_pc() < 3.0f) {
                out_msg = "Dialog z protestujacymi wymaga 3 PC.";
                status_banner = out_msg;
                return false;
            }
            if (bridge) {
                bridge->spend_pc(3.0f);
                bridge->apply_neuron_delta("Democracy", 0.012f);
                bridge->apply_neuron_delta("_winning_", 0.008f);
            }
            protest_active = false;
            protest_turns = 0;
            protest_intensity = 0;
            protest_reason.clear();
            regime.revolution_risk = std::max(0, regime.revolution_risk - 8);
            out_msg = "Zawarto porozumienie z protestujacymi (-3 PC): protesty zakonczone pokojowo.";
        } else {
            if (bridge && bridge->get_pc() < 2.0f) {
                out_msg = "Silowe rozpedzenie protestow wymaga 2 PC.";
                status_banner = out_msg;
                return false;
            }
            if (bridge) {
                bridge->spend_pc(2.0f);
                bridge->apply_neuron_delta("Democracy", -0.025f);
            }
            protest_active = false;
            protest_turns = 0;
            protest_intensity = 0;
            protest_reason.clear();
            regime.regime_legitimacy = std::max(0, regime.regime_legitimacy - 8);
            regime.international_sanctions = std::min(100, regime.international_sanctions + 8);
            out_msg = "Silowo stlumiono protesty (-2 PC): -8 legitymacji, +8 sankcji miedzynarodowych.";
        }
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool convert_to_satellite_party(int party_idx, d4gse::engine::GameBridge* bridge, std::string& out_msg) {
        if (party_idx < 0 || party_idx >= static_cast<int>(parties.size())) return false;
        auto& p = parties[static_cast<size_t>(party_idx)];
        if (p.id == player_party_id || p.status == PartyStatus::GOV_LEAD || p.status == PartyStatus::BANNED || p.is_satellite) {
            out_msg = "Ta partia nie moze zostac partia satelicka.";
            status_banner = out_msg;
            return false;
        }
        if (regime.current_regime_id == "PARLIAMENTARY_DEMOCRACY" && regime.institutions[1].control < 55) {
            out_msg = "Partie satelickie wymagaja systemu prezydenckiego/autorytarnego lub silnej kontroli.";
            status_banner = out_msg;
            return false;
        }
        if (p.seats > total_seats / 3) {
            out_msg = "Ta partia jest zbyt duza na partie satelicka.";
            status_banner = out_msg;
            return false;
        }
        if (bridge && bridge->get_pc() < 5.0f) {
            out_msg = "Utworzenie partii satelickiej wymaga 5 PC.";
            status_banner = out_msg;
            return false;
        }
        if (bridge) {
            bridge->spend_pc(5.0f);
            bridge->apply_neuron_delta("Democracy", -0.015f);
        }
        p.is_satellite = true;
        p.status = PartyStatus::COALITION;
        p.relationship = 88;
        p.whip = WhipLevel::THREE_LINE;
        p.whip_authority = 0.95f;
        if (p.name.find("[Satelita]") == std::string::npos) p.name += " [Satelita]";
        regime.regime_legitimacy = std::max(0, regime.regime_legitimacy - 6);
        out_msg = "Podporzadkowano partie satelicka: " + p.name + " (-5 PC, lojalna w Sejmie i Senacie).";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool manage_institution_action(int inst_idx, int op, d4gse::engine::GameBridge* bridge, std::string& out_msg) {
        if (bridge && bridge->get_pc() < 1.0f) {
            out_msg = "Zarzadzanie instytucja wymaga 1 PC.";
            status_banner = out_msg;
            return false;
        }
        if (bridge) bridge->spend_pc(1.0f);
        out_msg = regime.manage_institution(inst_idx, op) + " (-1 PC)";
        status_banner = out_msg;
        save_state();
        return true;
    }

    bool manage_region_action(int reg_idx, int op, d4gse::engine::GameBridge* bridge, std::string& out_msg) {
        if (bridge && bridge->get_pc() < 1.0f) {
            out_msg = "Akcja regionalna wymaga 1 PC.";
            status_banner = out_msg;
            return false;
        }
        if (bridge) bridge->spend_pc(1.0f);
        out_msg = regime.manage_region(reg_idx, op) + " (-1 PC)";
        status_banner = out_msg;
        save_state();
        return true;
    }
};

} // namespace d4gse::parl
