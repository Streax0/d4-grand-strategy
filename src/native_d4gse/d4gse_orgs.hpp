#pragma once
// Wave 6.3 (P6F): organizacje miedzynarodowe.
// Samodzielny modul: definicje ONZ/NATO/UE/WTO/MFW/WHO, czlonkostwo gracza,
// rezolucje z glosowaniem, skladki i kary. Silnik nie zna WorldEngine ani
// ParliamentEngine — dostaje migawke panstw i zwraca raport efektow, ktory
// warstwa parlamentu stosuje do swiata i neuronow gry.
//
// Nazwy neuronow uzyte w efektach zweryfikowane w grze
// (data/simulation/simulation.csv): ForeignRelations, InternationalTrade,
// GDP, Stability, Inflation, Health, Lifespan, ForeignInvestment.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace d4gse::orgs {

enum class OrganizationType { POLITICAL, ECONOMIC, MILITARY, HUMANITARIAN };
enum class OrgVotingRule { SIMPLE_MAJORITY, VETO_COUNCIL, WEIGHTED };

struct OrgResolution {
    std::string id;
    std::string title_pl;
    std::string proposer;
    std::string effect_key;
    std::string target_id;
    std::string summary_pl;
    int support_count = 0;
    int oppose_count = 0;
    int abstain_count = 0;
    bool passed = false;
    bool resolved = false;
    int turn_proposed = 0;
    int turn_resolved = 0;
};

struct InternationalOrganization {
    std::string id;
    std::string abbreviation;
    std::string name_pl;
    std::string headquarters_pl;
    std::string mandate_pl;
    OrganizationType type = OrganizationType::POLITICAL;
    OrgVotingRule voting = OrgVotingRule::SIMPLE_MAJORITY;

    std::vector<std::string> veto_members;
    std::vector<std::string> members;
    std::vector<std::string> observers;
    std::map<std::string, float> contributions; // udzial w budzecie 0..1

    float annual_contribution_pct = 0.02f; // skladka gracza na ture (% PKB)
    int prestige = 50;
    int proposal_interval = 5;

    // Stan gry (serializowany).
    bool player_member = false;
    bool player_suspended = false;
    int player_arrears = 0;
    int next_resolution_turn = 0;
    int resolutions_passed = 0;
    int last_effect_turn = 0;
    OrgResolution active_resolution;
    std::vector<OrgResolution> recent_resolutions; // max 3, najnowsze pierwsze
    std::string last_outcome_pl;

    bool player_active() const { return player_member && !player_suspended; }
    bool has_member(const std::string& cid) const {
        return std::find(members.begin(), members.end(), cid) != members.end();
    }
    int member_count() const { return static_cast<int>(members.size()); }
};

struct OrgCountrySnapshot {
    std::string id;
    std::string name_pl;
    int relations_with_player = 0;
    int influence_with_player = 0;
    bool alliance = false;
    bool sanctioned_by_player = false;
    float gdp_b = 400.0f;
};

struct OrgStepContext {
    int turn = 0;
    std::string player_id;
    std::vector<OrgCountrySnapshot> countries;
    int player_influence = 0;
    float inflation = 0.20f;
    float health = 0.55f;
    float gdp_norm = 0.55f;
    float budget_balance_pct = 0.0f;
    int international_sanctions = 0;
    int tariff_level = 1;
};

struct OrgTurnReport {
    std::vector<std::string> log_lines;
    std::vector<std::pair<std::string, float>> neuron_effects;
    float budget_delta_pct = 0.0f;
    int legitimacy_delta = 0;
    int international_sanctions_delta = 0;
    std::vector<std::pair<std::string, int>> relation_deltas;
};

inline const char* org_type_pl(OrganizationType type) {
    switch (type) {
        case OrganizationType::POLITICAL: return "POLITYCZNA";
        case OrganizationType::ECONOMIC: return "GOSPODARCZA";
        case OrganizationType::MILITARY: return "WOJSKOWA";
        case OrganizationType::HUMANITARIAN: return "HUMANITARNA";
    }
    return "POLITYCZNA";
}

inline const char* voting_rule_pl(OrgVotingRule rule) {
    switch (rule) {
        case OrgVotingRule::SIMPLE_MAJORITY: return "ZWYKLA WIEKSZOSC";
        case OrgVotingRule::VETO_COUNCIL: return "RADA WETA";
        case OrgVotingRule::WEIGHTED: return "GLOSY WAZONE";
    }
    return "ZWYKLA WIEKSZOSC";
}

inline const char* membership_status_pl(const InternationalOrganization& org) {
    if (!org.player_member) return "POZA ORGANIZACJA";
    if (org.player_suspended) return "ZAWIESZONY";
    return "CZLONEK";
}

inline std::string effect_summary_pl(const std::string& key) {
    if (key == "sanctions_relief") return "ONZ znosi czesc sankcji miedzynarodowych i poprawia relacje.";
    if (key == "collective_sanctions") return "Sankcje zbiorowe: cel traci relacje i handel.";
    if (key == "peacekeeping_mission") return "Misja pokojowa: stabilnosc i relacje za skladke budzetowa.";
    if (key == "partnership_for_peace") return "Program wojskowy: relacje z sojusznikami NATO.";
    if (key == "collective_defense_review") return "Przeglad obrony: stabilnosc wewnetrzna i odstraszanie.";
    if (key == "cohesion_funds") return "Fundusze spojnosci: zastrzyk budzetowy i inwestycje.";
    if (key == "single_market_reform") return "Jednolity rynek: handel i PKB w gore.";
    if (key == "trade_dispute") return "WTO karze taryfy ochronne: handel i legitymacja w dol.";
    if (key == "trade_facilitation") return "Ulatwienia handlowe WTO: handel i PKB w gore.";
    if (key == "credit_line") return "MFW uruchamia linie kredytowa z warunkami reform.";
    if (key == "article_iv") return "Raport MFW: stabilnosc i zaufanie inwestorow.";
    if (key == "health_emergency") return "WHO finansuje program zdrowotny: zdrowie i dlugosc zycia.";
    if (key == "vaccination_program") return "Program szczepien WHO: zdrowie publiczne.";
    if (key == "player_suspension") return "Wniosek o zawieszenie gracza w organizacji.";
    return "Rezolucja organizacji.";
}

class OrgEngine {
public:
    std::vector<InternationalOrganization> organizations;
    bool seeded = false;
    std::string player_id;
    int org_tick = 0;
    int last_step_turn = -1;
    std::vector<std::string> pending_lines;

    void reset() {
        organizations.clear();
        seeded = false;
        player_id.clear();
        org_tick = 0;
        last_step_turn = -1;
        pending_lines.clear();
    }

    static std::string canonical_id(std::string raw) {
        size_t b = raw.find_first_not_of(" \t\r\n");
        if (b == std::string::npos) return "";
        size_t e = raw.find_last_not_of(" \t\r\n");
        raw = raw.substr(b, e - b + 1);
        for (char& c : raw) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return raw;
    }

    const InternationalOrganization* find(const std::string& org_id) const {
        for (const auto& org : organizations)
            if (org.id == org_id) return &org;
        return nullptr;
    }

    InternationalOrganization* find_mut(const std::string& org_id) {
        for (auto& org : organizations)
            if (org.id == org_id) return &org;
        return nullptr;
    }

    void seed(const std::string& raw_player, const std::vector<OrgCountrySnapshot>& countries, int turn) {
        const std::string pid = canonical_id(raw_player);
        if (pid.empty() || countries.empty()) return;
        organizations.clear();
        player_id = pid;

        std::map<std::string, float> gdp;
        std::vector<std::string> present;
        for (const auto& c : countries) {
            const std::string cid = canonical_id(c.id);
            if (cid.empty()) continue;
            if (gdp.find(cid) == gdp.end()) present.push_back(cid);
            gdp[cid] = std::max(1.0f, c.gdp_b);
        }
        if (gdp.find(pid) == gdp.end()) {
            present.push_back(pid);
            gdp[pid] = 600.0f;
        }

        // ONZ, WTO, MFW, WHO: czlonkostwo globalne (wszystkie panstwa swiata).
        auto make_global = [&](const char* id, const char* abbr, const char* name, const char* hq,
                               const char* mandate, OrganizationType type, OrgVotingRule rule,
                               float contrib, int interval) {
            InternationalOrganization org;
            org.id = id;
            org.abbreviation = abbr;
            org.name_pl = name;
            org.headquarters_pl = hq;
            org.mandate_pl = mandate;
            org.type = type;
            org.voting = rule;
            org.annual_contribution_pct = contrib;
            org.proposal_interval = interval;
            org.members = present;
            org.player_member = true;
            add_weights(org, gdp);
            organizations.push_back(std::move(org));
        };

        make_global("un", "ONZ", "Organizacja Narodow Zjednoczonych",
                    "Nowy Jork", "Bezpieczenstwo zbiorowe, prawa czlowieka, sankcje.",
                    OrganizationType::POLITICAL, OrgVotingRule::VETO_COUNCIL, 0.020f, 5);
        make_global("wto", "WTO", "Swiatowa Organizacja Handlu",
                    "Genewa", "Reguly handlu, rozstrzyganie sporow taryfowych.",
                    OrganizationType::ECONOMIC, OrgVotingRule::SIMPLE_MAJORITY, 0.010f, 4);
        make_global("imf", "MFW", "Miedzynarodowy Fundusz Walutowy",
                    "Waszyngton", "Stabilnosc finansowa, kredyty i warunki reform.",
                    OrganizationType::ECONOMIC, OrgVotingRule::WEIGHTED, 0.015f, 5);
        make_global("who", "WHO", "Swiatowa Organizacja Zdrowia",
                    "Genewa", "Koordynacja zdrowia publicznego i programy szczepien.",
                    OrganizationType::HUMANITARIAN, OrgVotingRule::SIMPLE_MAJORITY, 0.010f, 4);

        // Rada Bezpieczenstwa ONZ.
        InternationalOrganization* un = find_mut("un");
        if (un) {
            for (const char* veto : {"usa", "uk", "france", "russia", "china"})
                if (std::find(un->members.begin(), un->members.end(), std::string(veto)) != un->members.end())
                    un->veto_members.push_back(veto);
        }

        // NATO: czlonkostwo ograniczone do panstw sojuszniczych.
        {
            InternationalOrganization org;
            org.id = "nato";
            org.abbreviation = "NATO";
            org.name_pl = "Organizacja Traktatu Polnocnoatlantyckiego";
            org.headquarters_pl = "Bruksela";
            org.mandate_pl = "Obrona zbiorowa, odstraszanie, wspolne cwiczenia.";
            org.type = OrganizationType::MILITARY;
            org.voting = OrgVotingRule::SIMPLE_MAJORITY;
            org.annual_contribution_pct = 0.030f;
            org.proposal_interval = 6;
            for (const char* mid : {"usa", "uk", "france", "germany", "italy", "spain", "canada",
                                    "poland", "turkey", "holandia", "belgia", "dania", "norwegia",
                                    "portugalia", "grecja", "czechy", "slovakia", "wegry", "rumunia",
                                    "bulgaria", "estonia", "lotwa", "litwa", "chorwacja"})
                if (gdp.find(mid) != gdp.end()) org.members.push_back(mid);
            org.player_member = org.has_member(pid);
            add_weights(org, gdp);
            organizations.push_back(std::move(org));
        }

        // UE: wspolny rynek i fundusze spojnosci.
        {
            InternationalOrganization org;
            org.id = "eu";
            org.abbreviation = "UE";
            org.name_pl = "Unia Europejska";
            org.headquarters_pl = "Bruksela";
            org.mandate_pl = "Wspolny rynek, fundusze spojnosci, sankcje wspolnotowe.";
            org.type = OrganizationType::ECONOMIC;
            org.voting = OrgVotingRule::WEIGHTED;
            org.annual_contribution_pct = 0.020f;
            org.proposal_interval = 4;
            for (const char* mid : {"germany", "france", "italy", "spain", "poland", "holandia",
                                    "belgia", "dania", "irlandia", "portugalia", "grecja", "bulgaria",
                                    "rumunia", "wegry", "czechy", "slovakia", "chorwacja", "estonia",
                                    "lotwa", "litwa", "szwecja", "finlandia", "austria"})
                if (gdp.find(mid) != gdp.end()) org.members.push_back(mid);
            org.player_member = org.has_member(pid);
            add_weights(org, gdp);
            organizations.push_back(std::move(org));
        }

        // Observers: panstwa poza NATO/UE widza czesc prac (UI pokazuje liczbe).
        for (auto& org : organizations) {
            if (org.id == "nato" || org.id == "eu") {
                for (const auto& cid : present)
                    if (!org.has_member(cid)) org.observers.push_back(cid);
            }
        }

        int idx = 0;
        for (auto& org : organizations) {
            org.next_resolution_turn = turn + 2 + idx;
            org.prestige = (org.id == "un") ? 72 : (org.id == "eu") ? 65 :
                           (org.id == "nato") ? 68 : (org.id == "imf") ? 60 :
                           (org.id == "wto") ? 58 : 55;
            ++idx;
        }

        seeded = true;
        for (const auto& line : pending_lines) apply_line(line);
        pending_lines.clear();
    }

    OrgTurnReport step_turn(const OrgStepContext& ctx) {
        OrgTurnReport report;
        const std::string pid = canonical_id(ctx.player_id);
        if (!seeded || pid != player_id) {
            reset();
            seed(pid, ctx.countries, ctx.turn);
        }
        if (!seeded) return report;

        org_tick = ctx.turn;
        last_step_turn = ctx.turn;

        std::map<std::string, OrgCountrySnapshot> by_id;
        for (const auto& c : ctx.countries) by_id[canonical_id(c.id)] = c;

        // 1) Skladki i zaleglosci (obowiazki czlonkostwa).
        for (auto& org : organizations) {
            if (!org.player_member) continue;
            if (org.player_suspended) {
                if (ctx.budget_balance_pct >= -2.0f && org.player_arrears > 0) --org.player_arrears;
                if (org.player_arrears == 0) {
                    org.player_suspended = false;
                    report.legitimacy_delta += 1;
                    report.log_lines.push_back("Przywrocono czlonkostwo w " + org.abbreviation +
                                               " po splacie zaleglosci.");
                    org.last_outcome_pl = "T" + std::to_string(ctx.turn) + ": przywrocono czlonkostwo.";
                }
                continue;
            }
            report.budget_delta_pct -= org.annual_contribution_pct;
            if (ctx.budget_balance_pct < -4.0f) {
                org.player_arrears = std::min(6, org.player_arrears + 1);
                if (org.player_arrears >= 3) {
                    org.player_suspended = true;
                    report.legitimacy_delta -= 2;
                    org.prestige = std::max(0, org.prestige - 2);
                    org.last_outcome_pl = "T" + std::to_string(ctx.turn) +
                        ": zawieszono gracza za zalegle skladki.";
                    report.log_lines.push_back("Zawieszono czlonkostwo w " + org.abbreviation +
                                               " z powodu zaleglych skladek.");
                    for (const auto& mid : org.members)
                        if (mid != pid) report.relation_deltas.push_back({mid, -1});
                }
            } else if (ctx.budget_balance_pct >= -2.0f && org.player_arrears > 0) {
                --org.player_arrears;
            }
        }

        // 2) Kary za lamanie regul organizacji (sankcje wobec czlonkow, taryfy).
        for (auto& org : organizations) {
            if (!org.player_active()) continue;
            int sanctioned_members = 0;
            for (const auto& mid : org.members) {
                if (mid == pid) continue;
                auto it = by_id.find(mid);
                if (it != by_id.end() && it->second.sanctioned_by_player) ++sanctioned_members;
            }
            if (sanctioned_members >= 2 && (org.id == "eu" || org.id == "nato")) {
                if (!org.active_resolution.id.empty() || org.active_resolution.turn_proposed == 0)
                    propose(org, ctx, by_id, "player_suspension", "", report);
            } else if (sanctioned_members > 0 && org.id == "un" && ctx.turn % 4 == 0) {
                report.legitimacy_delta -= 1;
                report.neuron_effects.push_back({"ForeignRelations", -0.004f});
                report.log_lines.push_back("ONZ krytykuje sankcje gracza wobec " +
                    std::to_string(sanctioned_members) + " czlonkow.");
            }
        }

        // 3) Korzysci czlonkostwa -> neurony zycia gry.
        for (const auto& org : organizations) {
            if (!org.player_active()) {
                // KARA za brak czlonkostwa w organizacjach globalnych.
                if (org.id == "un") report.neuron_effects.push_back({"ForeignRelations", -0.002f});
                else if (org.id == "wto") report.neuron_effects.push_back({"InternationalTrade", -0.002f});
                else if (org.id == "imf") report.neuron_effects.push_back({"Stability", -0.001f});
                else if (org.id == "who") report.neuron_effects.push_back({"Health", -0.001f});
                continue;
            }
            if (org.id == "un") {
                report.neuron_effects.push_back({"ForeignRelations", 0.0015f});
            } else if (org.id == "nato") {
                int allies = 0;
                for (const auto& mid : org.members) {
                    auto it = by_id.find(mid);
                    if (it != by_id.end() && it->second.alliance) ++allies;
                }
                if (allies >= 2) report.neuron_effects.push_back({"Stability", 0.0020f});
                else report.neuron_effects.push_back({"Stability", 0.0008f});
            } else if (org.id == "eu") {
                report.neuron_effects.push_back({"InternationalTrade", 0.0020f});
                report.neuron_effects.push_back({"GDP", 0.0008f});
            } else if (org.id == "wto") {
                report.neuron_effects.push_back({"InternationalTrade", 0.0015f});
            } else if (org.id == "imf") {
                report.neuron_effects.push_back({"Stability", 0.0010f});
                if (ctx.inflation > 0.35f) report.neuron_effects.push_back({"Inflation", -0.0020f});
            } else if (org.id == "who") {
                if (ctx.health < 0.55f) report.neuron_effects.push_back({"Health", 0.0020f});
                else report.neuron_effects.push_back({"Health", 0.0005f});
            }
        }

        // 4) Rozstrzygniecie aktywnych rezolucji (glosowanie AI + gracz).
        for (auto& org : organizations) {
            if (org.active_resolution.id.empty() || org.active_resolution.resolved) continue;
            if (org.active_resolution.turn_proposed >= ctx.turn) continue;
            resolve(org, ctx, by_id, report);
        }

        // 5) Nowe rezolucje wedlug kadencji organizacji.
        int idx = 0;
        for (auto& org : organizations) {
            if (!org.active_resolution.id.empty()) { ++idx; continue; }
            if (ctx.turn < org.next_resolution_turn) { ++idx; continue; }
            propose(org, ctx, by_id, "", "", report);
            org.next_resolution_turn = ctx.turn + org.proposal_interval + (idx % 2);
            ++idx;
        }

        return report;
    }

    std::vector<std::string> serialize_lines() const {
        std::vector<std::string> out;
        for (const auto& org : organizations) {
            const auto& r = org.active_resolution;
            std::ostringstream os;
            os << "org|" << org.id << "|" << (org.player_member ? 1 : 0) << "|"
               << (org.player_suspended ? 1 : 0) << "|" << org.player_arrears << "|"
               << org.prestige << "|" << org.next_resolution_turn << "|"
               << org.resolutions_passed << "|" << org.last_effect_turn << "|"
               << r.id << "|" << sanitize(r.title_pl) << "|" << r.effect_key << "|"
               << r.target_id << "|" << r.proposer << "|" << r.support_count << "|"
               << r.oppose_count << "|" << r.abstain_count << "|" << r.turn_proposed << "|"
               << (r.passed ? 1 : 0) << "|" << (r.resolved ? 1 : 0) << "|"
               << sanitize(org.last_outcome_pl);
            out.push_back(os.str());
            for (const auto& rr : org.recent_resolutions) {
                std::ostringstream rs;
                rs << "orgres|" << org.id << "|" << rr.id << "|" << sanitize(rr.title_pl) << "|"
                   << rr.proposer << "|" << rr.effect_key << "|" << rr.target_id << "|"
                   << sanitize(rr.summary_pl) << "|" << rr.support_count << "|" << rr.oppose_count
                   << "|" << rr.abstain_count << "|" << (rr.passed ? 1 : 0) << "|"
                   << rr.turn_proposed << "|" << rr.turn_resolved;
                out.push_back(rs.str());
            }
        }
        return out;
    }

    // Zwraca true, gdy linia nalezala do modulu organizacji.
    bool deserialize_line(const std::string& ln) {
        if (ln.rfind("org|", 0) != 0 && ln.rfind("orgres|", 0) != 0) return false;
        if (!seeded) {
            pending_lines.push_back(ln);
            return true;
        }
        apply_line(ln);
        return true;
    }

private:
    static std::string sanitize(std::string s) {
        for (char& c : s) {
            if (c == '|' || c == '\n' || c == '\r') c = ' ';
        }
        return s;
    }

    static uint32_t fnv1a(const std::string& s) {
        uint32_t h = 2166136261u;
        for (unsigned char c : s) {
            h ^= c;
            h *= 16777619u;
        }
        return h;
    }

    static float roll(const std::string& seed_text) {
        return static_cast<float>(fnv1a(seed_text) % 1000u) / 1000.0f;
    }

    static int atoi_field(const std::string& s) {
        return s.empty() ? 0 : std::atoi(s.c_str());
    }

    static void add_weights(InternationalOrganization& org, const std::map<std::string, float>& gdp) {
        float total = 0.0f;
        for (const auto& mid : org.members) {
            auto it = gdp.find(mid);
            total += (it == gdp.end() ? 1.0f : it->second);
        }
        if (total <= 0.0f) total = 1.0f;
        for (const auto& mid : org.members) {
            auto it = gdp.find(mid);
            org.contributions[mid] = (it == gdp.end() ? 1.0f : it->second) / total;
        }
    }

    void apply_line(const std::string& ln) {
        if (ln.rfind("org|", 0) == 0) {
            std::stringstream ss(ln);
            std::string tok;
            std::vector<std::string> f;
            while (std::getline(ss, tok, '|')) f.push_back(tok);
            if (f.size() < 21) return;
            InternationalOrganization* org = find_mut(f[1]);
            if (!org) return;
            org->player_member = atoi_field(f[2]) != 0;
            org->player_suspended = atoi_field(f[3]) != 0;
            org->player_arrears = std::clamp(atoi_field(f[4]), 0, 6);
            org->prestige = std::clamp(atoi_field(f[5]), 0, 100);
            org->next_resolution_turn = std::max(0, atoi_field(f[6]));
            org->resolutions_passed = std::max(0, atoi_field(f[7]));
            org->last_effect_turn = std::max(0, atoi_field(f[8]));
            OrgResolution r;
            r.id = f[9];
            r.title_pl = f[10];
            r.effect_key = f[11];
            r.target_id = f[12];
            r.proposer = f[13];
            r.support_count = std::max(0, atoi_field(f[14]));
            r.oppose_count = std::max(0, atoi_field(f[15]));
            r.abstain_count = std::max(0, atoi_field(f[16]));
            r.turn_proposed = std::max(0, atoi_field(f[17]));
            r.passed = atoi_field(f[18]) != 0;
            r.resolved = atoi_field(f[19]) != 0;
            org->active_resolution = r;
            org->last_outcome_pl = f[20];
        } else if (ln.rfind("orgres|", 0) == 0) {
            std::stringstream ss(ln);
            std::string tok;
            std::vector<std::string> f;
            while (std::getline(ss, tok, '|')) f.push_back(tok);
            if (f.size() < 14) return;
            InternationalOrganization* org = find_mut(f[1]);
            if (!org || org->recent_resolutions.size() >= 3) return;
            OrgResolution r;
            r.id = f[2];
            r.title_pl = f[3];
            r.proposer = f[4];
            r.effect_key = f[5];
            r.target_id = f[6];
            r.summary_pl = f[7];
            r.support_count = std::max(0, atoi_field(f[8]));
            r.oppose_count = std::max(0, atoi_field(f[9]));
            r.abstain_count = std::max(0, atoi_field(f[10]));
            r.passed = atoi_field(f[11]) != 0;
            r.turn_proposed = std::max(0, atoi_field(f[12]));
            r.turn_resolved = std::max(0, atoi_field(f[13]));
            r.resolved = true;
            org->recent_resolutions.push_back(std::move(r));
        }
    }

    // Kadencja: jaka rezolucja ma sens w danej sytuacji.
    void propose(InternationalOrganization& org, const OrgStepContext& ctx,
                 const std::map<std::string, OrgCountrySnapshot>& by_id,
                 const std::string& forced_key, const std::string& forced_target,
                 OrgTurnReport& report) {
        (void)report;
        std::string key = forced_key;
        std::string target = forced_target;
        std::string title;
        std::string summary;

        if (key.empty()) {
            if (org.id == "un") {
                if (ctx.international_sanctions > 0) {
                    key = "sanctions_relief";
                } else {
                    const OrgCountrySnapshot* worst = nullptr;
                    for (const auto& pair : by_id) {
                        if (pair.first == player_id) continue;
                        if (org.has_member(pair.first) && pair.second.relations_with_player <= -55 &&
                            (!worst || pair.second.relations_with_player < worst->relations_with_player))
                            worst = &pair.second;
                    }
                    if (worst) {
                        key = "collective_sanctions";
                        target = worst->id;
                    } else {
                        key = "peacekeeping_mission";
                    }
                }
            } else if (org.id == "nato") {
                int allies = 0;
                for (const auto& mid : org.members) {
                    auto it = by_id.find(mid);
                    if (it != by_id.end() && it->second.alliance) ++allies;
                }
                key = (allies < 2) ? "partnership_for_peace" : "collective_defense_review";
            } else if (org.id == "eu") {
                key = (ctx.budget_balance_pct < -1.0f || ctx.gdp_norm < 0.50f)
                          ? "cohesion_funds" : "single_market_reform";
            } else if (org.id == "wto") {
                key = (ctx.tariff_level >= 2) ? "trade_dispute" : "trade_facilitation";
            } else if (org.id == "imf") {
                key = (ctx.inflation > 0.35f || ctx.gdp_norm < 0.45f) ? "credit_line" : "article_iv";
            } else if (org.id == "who") {
                key = (ctx.health < 0.50f) ? "health_emergency" : "vaccination_program";
            }
        }

        if (key.empty()) return;

        if (key == "sanctions_relief") title = "Czesciowe zniesienie sankcji miedzynarodowych";
        else if (key == "collective_sanctions") {
            auto it = by_id.find(target);
            const std::string tname = (it != by_id.end()) ? it->second.name_pl : target;
            title = "Sankcje zbiorowe wobec " + tname;
        }
        else if (key == "peacekeeping_mission") title = "Misja pokojowa ONZ";
        else if (key == "partnership_for_peace") title = "Program Partnerstwo dla Pokoju";
        else if (key == "collective_defense_review") title = "Przeglad obrony zbiorowej";
        else if (key == "cohesion_funds") title = "Fundusze spojnosci UE";
        else if (key == "single_market_reform") title = "Reforma jednolitego rynku";
        else if (key == "trade_dispute") title = "Postepowanie sporne WTO";
        else if (key == "trade_facilitation") title = "Ulatwienia handlowe WTO";
        else if (key == "credit_line") title = "Linia kredytowa MFW";
        else if (key == "article_iv") title = "Raport Article IV MFW";
        else if (key == "health_emergency") title = "Program zdrowotny WHO";
        else if (key == "vaccination_program") title = "Program szczepien WHO";
        else if (key == "player_suspension") title = "Wniosek o zawieszenie gracza";
        else title = "Rezolucja " + org.abbreviation;

        summary = effect_summary_pl(key);

        OrgResolution r;
        r.id = org.id + "-t" + std::to_string(ctx.turn) + "-" + key;
        r.title_pl = title;
        r.proposer = org.abbreviation + " Sekretariat";
        r.effect_key = key;
        r.target_id = target;
        r.summary_pl = summary;
        r.turn_proposed = ctx.turn;
        org.active_resolution = r;
        org.last_outcome_pl = "T" + std::to_string(ctx.turn) + ": zlozono wniosek - " + title + ".";
        report.log_lines.push_back(org.abbreviation + ": nowa rezolucja - " + title + ".");
    }

    struct Voter {
        std::string id;
        bool yes = false;
        bool no = false;
        bool abstain = false;
        float weight = 0.0f;
    };

    void resolve(InternationalOrganization& org, const OrgStepContext& ctx,
                 const std::map<std::string, OrgCountrySnapshot>& by_id,
                 OrgTurnReport& report) {
        OrgResolution& r = org.active_resolution;
        std::vector<Voter> voters;

        auto make_voter = [&](const std::string& mid, float p_yes) {
            Voter v;
            v.id = mid;
            v.weight = (org.contributions.count(mid) ? org.contributions[mid] : 0.01f);
            const float x = roll(org.id + "|" + r.id + "|" + mid + "|" + std::to_string(ctx.turn));
            if (x < std::clamp(p_yes, 0.05f, 0.95f)) v.yes = true;
            else if (x > std::clamp(p_yes + 0.18f, 0.20f, 0.97f)) v.no = true;
            else v.abstain = true;
            if (mid == player_id) { v.yes = true; v.no = false; v.abstain = false; }
            voters.push_back(v);
        };

        if (org.player_active() && org.has_member(player_id)) make_voter(player_id, 1.0f);

        for (const auto& mid : org.members) {
            if (mid == player_id) continue;
            auto it = by_id.find(mid);
            const int rel = (it != by_id.end()) ? it->second.relations_with_player : 0;
            const bool allied = (it != by_id.end()) && it->second.alliance;
            const bool sanctioned = (it != by_id.end()) && it->second.sanctioned_by_player;
            float p = 0.50f + static_cast<float>(rel) / 300.0f;
            if (allied) p += 0.10f;
            if (sanctioned) p -= 0.15f;
            if (org.id == "un") p += 0.04f;
            else if (org.id == "who") p += 0.06f;
            else if (org.id == "nato") p += 0.03f;
            else if (org.id == "eu") p += 0.02f;
            else if (org.id == "imf") p -= 0.02f;
            if (r.effect_key == "collective_sanctions" && mid == r.target_id) p = 0.02f;
            if (r.effect_key == "player_suspension") {
                if (rel >= 45) p -= 0.25f;
                else if (rel < 0) p += 0.15f;
            }
            make_voter(mid, p);
        }

        int yes = 0, no = 0, abstain = 0;
        float yes_w = 0.0f, no_w = 0.0f, cast_w = 0.0f;
        bool veto_opposed = false;
        for (const auto& v : voters) {
            if (v.yes) { ++yes; yes_w += v.weight; cast_w += v.weight; }
            else if (v.no) {
                ++no;
                no_w += v.weight;
                cast_w += v.weight;
                if (std::find(org.veto_members.begin(), org.veto_members.end(), v.id) != org.veto_members.end())
                    veto_opposed = true;
            } else {
                ++abstain;
            }
        }

        bool passed = false;
        if (org.voting == OrgVotingRule::WEIGHTED)
            passed = yes_w > no_w && yes_w > cast_w * 0.5f;
        else if (org.voting == OrgVotingRule::VETO_COUNCIL)
            passed = yes > no && !veto_opposed;
        else
            passed = yes > no;

        r.support_count = yes;
        r.oppose_count = no;
        r.abstain_count = abstain;
        r.passed = passed;
        r.resolved = true;
        r.turn_resolved = ctx.turn;
        org.prestige = std::clamp(org.prestige + (passed ? 2 : -1), 0, 100);
        org.resolutions_passed += passed ? 1 : 0;

        std::string outcome = "T" + std::to_string(ctx.turn) + ": " +
            std::string(passed ? "przyjeto" : (veto_opposed ? "odrzucono (weto)" : "odrzucono")) +
            " - " + r.title_pl + " (" + std::to_string(yes) + "/" +
            std::to_string(no) + "/" + std::to_string(abstain) + ").";
        if (passed) apply_effect(org, r, ctx, by_id, report);
        report.log_lines.push_back(org.abbreviation + ": " +
            std::string(passed ? "przyjeto rezolucje" : "odrzucono rezolucje") + " - " + r.title_pl + ".");

        org.last_outcome_pl = outcome;
        org.last_effect_turn = passed ? ctx.turn : org.last_effect_turn;
        org.recent_resolutions.insert(org.recent_resolutions.begin(), r);
        if (org.recent_resolutions.size() > 3) org.recent_resolutions.resize(3);
        org.active_resolution = OrgResolution{};
    }

    void apply_effect(InternationalOrganization& org, const OrgResolution& r,
                      const OrgStepContext& ctx,
                      const std::map<std::string, OrgCountrySnapshot>& by_id,
                      OrgTurnReport& report) {
        const std::string& key = r.effect_key;
        if (key == "sanctions_relief") {
            report.international_sanctions_delta -= 10;
            report.neuron_effects.push_back({"ForeignRelations", 0.020f});
            report.legitimacy_delta += 1;
        } else if (key == "collective_sanctions") {
            if (!r.target_id.empty()) {
                report.relation_deltas.push_back({r.target_id, -10});
                report.neuron_effects.push_back({"InternationalTrade", -0.005f});
                report.neuron_effects.push_back({"ForeignRelations", 0.005f});
                report.legitimacy_delta += 1;
            }
        } else if (key == "peacekeeping_mission") {
            report.budget_delta_pct -= 0.040f;
            report.neuron_effects.push_back({"Stability", 0.008f});
            report.neuron_effects.push_back({"ForeignRelations", 0.006f});
        } else if (key == "partnership_for_peace") {
            report.budget_delta_pct -= 0.030f;
            std::vector<std::pair<int, std::string>> ranked;
            for (const auto& mid : org.members) {
                if (mid == player_id) continue;
                auto it = by_id.find(mid);
                ranked.push_back({(it == by_id.end() ? -100 : it->second.relations_with_player), mid});
            }
            std::sort(ranked.begin(), ranked.end());
            for (size_t i = 0; i < ranked.size() && i < 2; ++i)
                report.relation_deltas.push_back({ranked[i].second, 4});
            report.neuron_effects.push_back({"ForeignRelations", 0.010f});
        } else if (key == "collective_defense_review") {
            report.budget_delta_pct -= 0.050f;
            report.neuron_effects.push_back({"Stability", 0.012f});
        } else if (key == "cohesion_funds") {
            report.budget_delta_pct += 0.200f;
            report.neuron_effects.push_back({"GDP", 0.004f});
            report.neuron_effects.push_back({"Stability", 0.002f});
        } else if (key == "single_market_reform") {
            report.budget_delta_pct -= 0.040f;
            report.neuron_effects.push_back({"InternationalTrade", 0.015f});
            report.neuron_effects.push_back({"GDP", 0.003f});
        } else if (key == "trade_dispute") {
            report.neuron_effects.push_back({"InternationalTrade", -0.020f});
            report.legitimacy_delta -= 1;
        } else if (key == "trade_facilitation") {
            report.neuron_effects.push_back({"InternationalTrade", 0.012f});
            report.neuron_effects.push_back({"GDP", 0.002f});
        } else if (key == "credit_line") {
            report.budget_delta_pct += 0.250f;
            report.neuron_effects.push_back({"Stability", 0.015f});
            report.neuron_effects.push_back({"InternationalTrade", 0.005f});
            report.legitimacy_delta -= 1; // warunkowosc reform
        } else if (key == "article_iv") {
            report.neuron_effects.push_back({"Stability", 0.006f});
            report.neuron_effects.push_back({"ForeignRelations", 0.004f});
        } else if (key == "health_emergency") {
            report.budget_delta_pct -= 0.050f;
            report.neuron_effects.push_back({"Health", 0.020f});
            report.neuron_effects.push_back({"Lifespan", 0.010f});
        } else if (key == "vaccination_program") {
            report.neuron_effects.push_back({"Health", 0.006f});
            report.neuron_effects.push_back({"Lifespan", 0.003f});
        } else if (key == "player_suspension") {
            org.player_member = false;
            org.player_suspended = false;
            report.legitimacy_delta -= 5;
            report.neuron_effects.push_back({"ForeignRelations", -0.030f});
            for (const auto& mid : org.members)
                if (mid != player_id) report.relation_deltas.push_back({mid, -3});
        }
        org.last_effect_turn = ctx.turn;
    }
};

} // namespace d4gse::orgs
