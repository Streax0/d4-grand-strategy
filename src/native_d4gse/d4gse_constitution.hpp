#pragma once
// D4GSE - Constitution articles as data (stage 4).
// Each article changes a real engine variable (see d4gse_parliament.hpp
// apply_constitution_articles). CSV: id,tytul_pl,efekt,wartosc,entrenchment
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace d4gse::constitution {

struct Article {
    std::string id;
    std::string title_pl;
    std::string effect;
    float value = 0.0f;
    int entrenchment = 0;
};

struct PendingRatification {
    std::string article_id;
    int stage = 0;      // 0 = czeka na podpis Glowy Panstwa, 1 = czeka na referendum
    int turn_opened = 0;
};

class ConstitutionEngine {
public:
    std::vector<Article> articles;
    std::map<std::string, int> enacted; // effect -> index in articles
    std::map<std::string, float> value_overrides; // user-selected legal option within an article's range
    std::vector<PendingRatification> pending;
    bool loaded = false;

    static std::string trim(const std::string& s) {
        size_t b = 0;
        while (b < s.size() && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r' || s[b] == '\n')) ++b;
        size_t e = s.size();
        while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r' || s[e - 1] == '\n')) --e;
        return s.substr(b, e - b);
    }

    void seed_builtin() {
        articles.clear();
        auto add = [&](const char* id, const char* title, const char* eff, float val, int ent) {
            articles.push_back({id, title, eff, val, ent});
        };
        add("A01", "Kworum Sejmu 50 procent", "quorum_pct", 50.0f, 1);
        add("A02", "Kworum Sejmu 33 procent", "quorum_pct", 33.0f, 0);
        add("A03", "Kworum Sejmu 60 procent", "quorum_pct", 60.0f, 0);
        add("A04", "Kadencja Sejmu 4 lata", "term_length_turns", 16.0f, 1);
        add("A05", "Kadencja Sejmu 5 lat", "term_length_turns", 20.0f, 0);
        add("A06", "Kadencja Sejmu 3 lata", "term_length_turns", 12.0f, 0);
        add("A07", "Limit 3 kadencji", "max_terms", 3.0f, 0);
        add("A08", "Limit 2 kadencji", "max_terms", 2.0f, 1);
        add("A09", "Weto zawieszajace 3/5", "veto_threshold", 0.60f, 0);
        add("A10", "Weto konstytucyjne 2/3", "veto_threshold", 0.66f, 0);
        add("A11", "Referendum wazne od 30 procent", "referendum_threshold_pct", 30.0f, 0);
        add("A12", "Referendum wazne od 40 procent", "referendum_threshold_pct", 40.0f, 0);
        add("A13", "Ochrona wielopartyjnosci", "party_ban_allowed", 0.0f, 1);
        add("A14", "Dopuszczalny zakaz partii", "party_ban_allowed", 1.0f, 1);
        add("A15", "Silna kontrola sadow konstytucyjnych", "court_review", 90.0f, 1);
        add("A16", "Umiarkowana kontrola sadow", "court_review", 60.0f, 0);
        add("A17", "Ograniczona kontrola sadow", "court_review", 40.0f, 0);
        add("A18", "Ordynacja proporcjonalna D'Hondt", "election_system", 0.0f, 0);
        add("A19", "Ordynacja Sainte-Lague", "election_system", 1.0f, 0);
        add("A20", "Ordynacja wiekszosciowa JOW", "election_system", 2.0f, 0);
        // A21-A30 add policy areas only when ParliamentEngine has a consumer for each key.
        add("A21", "Kworum bez progu frekwencji", "quorum_pct", 25.0f, 0);
        add("A22", "Komisje opiniodawcze", "committee_role", 1.0f, 0);
        add("A23", "Glowa Panstwa wybierana bezposrednio", "president_selection", 0.0f, 0);
        add("A24", "Inicjatywa obywatelska: 100 tys. podpisow", "civic_initiative_threshold", 100000.0f, 0);
        add("A25", "Immunitet uchylany przez sad", "mp_immunity", 1.0f, 0);
        add("A26", "Brak kontroli konstytucyjnosci", "court_review", 0.0f, 0);
        add("A27", "Standardowe prawa zwiazkowe", "union_rights", 1.0f, 0);
        add("A28", "Mieszany model wlasnosci", "ownership_model", 1.0f, 0);
        add("A29", "Rownowaga prawa krajowego i miedzynarodowego", "legal_hierarchy", 1.0f, 0);
        add("A30", "Wolnosc zgromadzen", "assembly_freedom", 2.0f, 0);
        add("A31", "Brak izby wyzszej (jednoizbowy)", "senate_veto_mode", 0.0f, 0);
        add("A32", "Senat z prawem poprawek (zwykla wiekszosc Sejmu)", "senate_veto_mode", 1.0f, 0);
        add("A33", "Silny Senat (odrzucenie poprawek 3/5 Sejmu)", "senate_veto_mode", 2.0f, 1);
        add("A34", "Szybka ratyfikacja konstytucji", "constitutional_ratification_mode", 0.0f, 0);
        add("A35", "Pelna ratyfikacja: Sejm-Senat-Sejm-Referendum-Podpis", "constitutional_ratification_mode", 1.0f, 1);
        add("A36", "Domyslne prawo weta Prezydenta (aktywne)", "presidential_veto_default", 1.0f, 1);
        add("A37", "Zniesienie weta Prezydenta (wymaga 4/5 Sejmu)", "presidential_veto_default", 0.0f, 1);
        add("A38", "Kotwica dlugu publicznego 60 proc. PKB", "debt_brake_pct", 60.0f, 1);
        add("A39", "Twarda kotwica dlugu 45 proc. PKB", "debt_brake_pct", 45.0f, 1);
        add("A40", "Niezalezna RPP (cel inflacyjny)", "central_bank_mandate", 0.0f, 1);
        add("A41", "Podwojny mandat RPP (wzrost i zatrudnienie)", "central_bank_mandate", 1.0f, 0);
        add("A42", "Konstytucyjna ochrona pluralizmu mediow", "media_pluralism_guard", 1.0f, 1);
        add("A43", "Panstwowa Rada Mediow (ograniczona ochrona)", "media_pluralism_guard", 0.0f, 0);
        add("A44", "Silna autonomia regionow i samorzadu", "local_autonomy_level", 2.0f, 0);
        add("A45", "Zcentralizowana administracja terenowa", "local_autonomy_level", 0.0f, 0);
        add("A46", "Limit stanu wyjatkowego: max 3 tury", "emergency_term_limit", 3.0f, 1);
        add("A47", "Limit stanu wyjatkowego: max 6 tur", "emergency_term_limit", 6.0f, 0);
        add("A48", "Kadencja sedziow TK i SN: 12 tur", "tribunal_term_years", 12.0f, 1);
        add("A49", "Konstruktywne wotum nieufnosci obowiazkowe", "coalition_stability_clause", 1.0f, 1);
        add("A50", "Twardy prog frekwencji referendum: 50 proc.", "referendum_quorum_hard", 50.0f, 1);
        // PREZ-1: tryb wyboru glowy panstwa (A23 = wybor bezposredni) + kadencja Prezydenta.
        add("A51", "Tryb wyboru glowy: glos parlamentu", "president_selection", 1.0f, 0);
        add("A52", "Tryb wyboru glowy: nominacja mieszana", "president_selection", 2.0f, 0);
        add("A53", "Kadencja Prezydenta: 12 tur", "presidential_term_turns", 12.0f, 0);
        add("A54", "Kadencja Prezydenta: 16 tur", "presidential_term_turns", 16.0f, 0);
        add("A55", "Kadencja Prezydenta: 20 tur", "presidential_term_turns", 20.0f, 0);
        loaded = false;
        init_defaults();
    }

    void init_defaults() {
        enacted.clear();
        value_overrides.clear();
        for (size_t i = 0; i < articles.size(); ++i) {
            const auto& a = articles[i];
            if (!enacted.count(a.effect)) enacted[a.effect] = static_cast<int>(i);
        }
    }

    void ensure_defaults() {
        if (articles.empty()) seed_builtin();
        if (enacted.empty()) init_defaults();
    }

    bool load_csv(const std::string& path) {
        std::ifstream f(path);
        if (!f) return false;
        std::vector<Article> parsed;
        std::string ln;
        bool header_checked = false;
        while (std::getline(f, ln)) {
            if (!ln.empty() && ln.back() == '\r') ln.pop_back();
            if (ln.empty() || ln[0] == '#') continue;
            if (!header_checked) {
                header_checked = true;
                std::string lo = ln;
                for (char& c : lo) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                if (lo.rfind("id,", 0) == 0) continue;
            }
            std::vector<std::string> cols;
            std::stringstream ss(ln);
            std::string col;
            while (std::getline(ss, col, ',')) cols.push_back(trim(col));
            if (cols.size() < 5) continue;
            Article a;
            a.id = cols[0];
            a.title_pl = cols[1];
            a.effect = cols[2];
            a.value = std::strtof(cols[3].c_str(), nullptr);
            a.entrenchment = (std::atoi(cols[4].c_str()) != 0) ? 1 : 0;
            if (a.id.empty() || a.effect.empty()) continue;
            parsed.push_back(std::move(a));
        }
        if (parsed.size() < 8) return false;
        articles = std::move(parsed);
        loaded = true;
        init_defaults();
        return true;
    }

    int index_of(const std::string& article_id) const {
        for (size_t i = 0; i < articles.size(); ++i)
            if (articles[i].id == article_id) return static_cast<int>(i);
        return -1;
    }

    int index_for_effect_value(const std::string& effect, float value) const {
        for (size_t i = 0; i < articles.size(); ++i) {
            const auto& a = articles[i];
            if (a.effect == effect && std::fabs(a.value - value) < 0.005f)
                return static_cast<int>(i);
        }
        return -1;
    }

    bool set_enacted(const std::string& article_id, bool on) {
        int idx = index_of(article_id);
        if (idx < 0) return false;
        const auto& a = articles[static_cast<size_t>(idx)];
        if (on) { enacted[a.effect] = idx; value_overrides.erase(a.effect); }
        else {
            auto it = enacted.find(a.effect);
            if (it != enacted.end() && it->second == idx) enacted.erase(it);
            value_overrides.erase(a.effect);
        }
        return true;
    }

    bool is_enacted_index(int idx) const {
        if (idx < 0 || idx >= static_cast<int>(articles.size())) return false;
        auto it = enacted.find(articles[static_cast<size_t>(idx)].effect);
        return it != enacted.end() && it->second == idx;
    }

    float value_of(const std::string& effect, float fallback) const {
        auto override_it = value_overrides.find(effect);
        if (override_it != value_overrides.end()) return override_it->second;
        auto it = enacted.find(effect);
        if (it == enacted.end()) return fallback;
        int idx = it->second;
        if (idx < 0 || idx >= static_cast<int>(articles.size())) return fallback;
        return articles[static_cast<size_t>(idx)].value;
    }

    int int_value_of(const std::string& effect, int fallback) const {
        auto it = enacted.find(effect);
        if (it == enacted.end()) return fallback;
        return static_cast<int>(std::lround(value_of(effect, static_cast<float>(fallback))));
    }

    bool set_effect_value(const std::string& effect, float value) {
        int idx = -1;
        for (size_t i = 0; i < articles.size(); ++i)
            if (articles[i].effect == effect) { idx = static_cast<int>(i); break; }
        if (idx < 0) return false;
        enacted[effect] = idx;
        value_overrides[effect] = value;
        return true;
    }

    bool is_entrenched(const std::string& effect) const {
        auto it = enacted.find(effect);
        if (it == enacted.end()) return false;
        return articles[static_cast<size_t>(it->second)].entrenchment != 0;
    }

    bool entrench_effect(const std::string& effect) {
        auto it = enacted.find(effect);
        if (it == enacted.end()) return false;
        articles[static_cast<size_t>(it->second)].entrenchment = 1;
        return true;
    }

    // Zwraca -1 dla nieznanego article_id (brak cichego fallbacku: wywolujacy
    // musi jawnie zdecydowac, jaki prog stosowac dla niezaklasyfikowanej ustawy).
    int sejm_threshold_pct(const std::string& article_id) const {
        int idx = index_of(article_id);
        if (idx < 0) return -1;
        return articles[static_cast<size_t>(idx)].entrenchment ? 80 : 67;
    }

    // 0 = odrzucona, 1 = uchwalona od razu, 2 = czeka na referendum, 3 = czeka na podpis GP
    int propose_amendment(const std::string& article_id, int sejm_pct, bool head_signature, int turn) {
        int idx = index_of(article_id);
        if (idx < 0) return 0;
        const auto& a = articles[static_cast<size_t>(idx)];
        if (a.entrenchment) {
            if (sejm_pct < 80) return 0;
            add_pending(article_id, 1, turn);
            return 2;
        }
        if (sejm_pct < 60) return 0;
        if (sejm_pct >= 67 && head_signature) {
            enacted[a.effect] = idx;
            return 1;
        }
        add_pending(article_id, sejm_pct >= 67 ? 0 : 1, turn);
        return sejm_pct >= 67 ? 3 : 2;
    }

    void add_pending(const std::string& id, int stage, int turn) {
        for (auto& p : pending) {
            if (p.article_id == id) { p.stage = stage; p.turn_opened = turn; return; }
        }
        pending.push_back({id, stage, turn});
    }

    bool resolve_pending(const std::string& article_id, bool referendum_passed, bool signed_by_head) {
        for (size_t i = 0; i < pending.size(); ++i) {
            if (pending[i].article_id != article_id) continue;
            bool stage_ref = pending[i].stage == 1;
            pending.erase(pending.begin() + static_cast<long>(i));
            if (stage_ref) {
                if (!referendum_passed) return false;
                return set_enacted(article_id, true);
            }
            if (!signed_by_head) return false;
            return set_enacted(article_id, true);
        }
        return false;
    }

    size_t enacted_effect_count() const { return enacted.size(); }

    std::string status_line() const {
        return "Przepisy: " + std::to_string(articles.size()) + " | Aktywne obszary: " + std::to_string(enacted_effect_count()) + " | Poprawki oczekujace: " +
               std::to_string(pending.size()) + " | CSV: " + (loaded ? "zaladowany" : "wbudowany");
    }

    std::vector<std::string> serialize_lines() const {
        std::vector<std::string> out;
        for (size_t i = 0; i < articles.size(); ++i) {
            out.push_back("ca|" + articles[i].id + "|" + (is_enacted_index(static_cast<int>(i)) ? "1" : "0"));
        }
        for (const auto& p : pending) {
            out.push_back("rat|" + p.article_id + "|" + std::to_string(p.stage) + "|" +
                          std::to_string(p.turn_opened));
        }
        for (const auto& ov : value_overrides)
            out.push_back("cv|" + ov.first + "|" + std::to_string(ov.second));
        return out;
    }

    bool deserialize_line(const std::string& ln) {
        if (ln.rfind("ca|", 0) == 0) {
            std::stringstream ss(ln);
            std::string tag, id, on;
            std::getline(ss, tag, '|');
            std::getline(ss, id, '|');
            std::getline(ss, on, '|');
            if (id.empty()) return false;
            set_enacted(id, std::atoi(on.c_str()) != 0);
            return true;
        }
        if (ln.rfind("cv|", 0) == 0) {
            std::stringstream ss(ln);
            std::string tag, effect, value;
            std::getline(ss, tag, '|'); std::getline(ss, effect, '|'); std::getline(ss, value, '|');
            bool known = false;
            for (const auto& a : articles) if (a.effect == effect) { known = true; break; }
            if (!known || value.empty()) return false;
            set_effect_value(effect, std::strtof(value.c_str(), nullptr));
            return true;
        }
        if (ln.rfind("rat|", 0) == 0) {
            std::stringstream ss(ln);
            std::string tag, id, st, tr;
            std::getline(ss, tag, '|');
            std::getline(ss, id, '|');
            std::getline(ss, st, '|');
            std::getline(ss, tr, '|');
            if (id.empty()) return false;
            PendingRatification p;
            p.article_id = id;
            p.stage = std::clamp(std::atoi(st.c_str()), 0, 1);
            p.turn_opened = std::atoi(tr.c_str());
            pending.push_back(p);
            return true;
        }
        return false;
    }
};

} // namespace d4gse::constitution
