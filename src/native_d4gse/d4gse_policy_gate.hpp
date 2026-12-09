// D4GSE K1 — bramka dostepnosci polityk (spec 2026-12-07-2010-planner-k1-policy-gate-spec.md).
// Filtr sciezki OFERTY: pule kandydatow modu zaleza od kraju (tagi na kluczach
// kanonicznych z canonical_country_id). Zero wplywu na polityki juz wdrozone
// (save-compat T3), zero zapisu do save, zero zaleznosci od engine/ui.
// Fail-open: brak/uszkodzony JSON = bramka przepuszcza wszystko (log 1x).
// Semantyka allow(): empty->true; exact (hash) -> mode; else prefix skan
// (rfind(prefix,0)==0, pierwsza pasujaca); brak reguly -> allow.
// ALLOW_ONLY_TAGS: true iff kraj ma KTORYKOLWIEK tag (OR); kraj bez wpisu = false.
// DENY_TAGS: true iff kraj nie ma ZADNEGO z tagow. DENY_ALL: zawsze false.
// Kraj zawsze spelnia tag rowny wlasnemu id kanonicznemu (kraje bez presetu,
// np. china/afghanistan, nie sa przez to odcinane od swoich polityk).
#pragma once

#include "d4gse_json.hpp"
#include <cstdio>
#include <string>
#include <unordered_map>
#include <vector>

namespace d4gse::policygate {

enum class RuleMode { DENY_ALL = 0, ALLOW_ONLY_TAGS = 1, DENY_TAGS = 2 };

struct GateRule {
    std::string policy_exact;   // niepusty = regula exact
    std::string policy_prefix;  // niepusty = regula prefix
    RuleMode mode = RuleMode::DENY_ALL;
    std::vector<std::string> tags;  // dla ALLOW_ONLY_TAGS/DENY_TAGS (semantyka OR)
};

struct PolicyGate {
    bool loaded = false;   // proba loadu wykonana (nie powtarzamy I/O)
    bool load_ok = false;  // plik wczytany i sparsowany (wynik load())
    bool tags_loaded = false;
    std::string default_mode = "allow";  // "allow" (jedyne wspierane)
    std::unordered_map<std::string, size_t> exact_rules;  // policy_id -> indeks w rules
    std::vector<GateRule> prefix_rules;                   // mala lista, skan liniowy po miss
    std::vector<GateRule> rules;                          // wlasciciel danych
    // Tagi krajow: klucz kanoniczny -> tagi.
    std::unordered_map<std::string, std::vector<std::string>> country_tags;

    // Load-raz, idempotentny (drugi call = no-op). Zwraca false, gdy pliku brak
    // lub parsowanie padlo -> bramka przepuszcza wszystko (fail-open), log 1x.
    bool load(const std::string& mod_dir, const std::string& game_dir) {
        if (loaded) return load_ok;
        const char* fname = "/policy_availability.json";
        const char* sub = "/d4gse";
        std::string txt;
        // Load order jak country_presets.json: mod_dir najpierw, game_dir fallback.
        if (!jsonutil::read_file(mod_dir + sub + fname, txt))
            jsonutil::read_file(game_dir + sub + fname, txt);
        loaded = true;  // jedna proba, bez powtornego I/O
        if (txt.empty()) {
            if (!warned_) { std::fprintf(stderr, "[d4gse] policygate: policy_availability.json absent -> all policies allowed\n"); warned_ = true; }
            return false;
        }
        if (!balanced(txt)) {
            if (!warned_) { std::fprintf(stderr, "[d4gse] policygate: policy_availability.json unbalanced -> all policies allowed\n"); warned_ = true; }
            return false;
        }
        const std::string arr = jsonutil::find_array_slice(txt, "");
        const std::string arr_txt = arr.empty() ? txt : arr;
        for (const auto& e : jsonutil::split_objects(arr_txt)) {
            GateRule r;
            r.policy_exact = jsonutil::extract_str(e, "policy");
            r.policy_prefix = jsonutil::extract_str(e, "policy_prefix");
            const std::string mode = jsonutil::extract_str(e, "mode");
            if (mode == "deny_all") r.mode = RuleMode::DENY_ALL;
            else if (mode == "allow_only_tags") r.mode = RuleMode::ALLOW_ONLY_TAGS;
            else if (mode == "deny_tags") r.mode = RuleMode::DENY_TAGS;
            else {
                // Regula bez/zly mode = blad parsowania tej reguly: skip z logiem.
                if (!warned_) { std::fprintf(stderr, "[d4gse] policygate: rule without valid mode skipped\n"); warned_ = true; }
                continue;
            }
            if (!r.policy_exact.empty() && !r.policy_prefix.empty()) {
                if (!warned_) { std::fprintf(stderr, "[d4gse] policygate: rule with both policy and policy_prefix skipped\n"); warned_ = true; }
                continue;
            }
            if (r.policy_exact.empty() && r.policy_prefix.empty()) {
                if (!warned_) { std::fprintf(stderr, "[d4gse] policygate: rule without policy id skipped\n"); warned_ = true; }
                continue;
            }
            // tags: string LUB tablica (parser akceptuje oba; semantyka OR).
            r.tags = extract_tags(e);
            if ((r.mode == RuleMode::ALLOW_ONLY_TAGS || r.mode == RuleMode::DENY_TAGS) && r.tags.empty()) {
                if (!warned_) { std::fprintf(stderr, "[d4gse] policygate: tag-mode rule without tags skipped\n"); warned_ = true; }
                continue;
            }
            rules.push_back(std::move(r));
        }
        for (size_t i = 0; i < rules.size(); ++i) {
            if (!rules[i].policy_exact.empty()) exact_rules[rules[i].policy_exact] = i;
            else prefix_rules.push_back(rules[i]);
        }
        load_ok = !rules.empty();
        return load_ok;
    }

    // Hot path: brak alokacji, brak I/O. exact O(1), miss -> prefix skan (n < ~20).
    bool allow(const std::string& policy_id, const std::string& canonical_country) const {
        if (policy_id.empty()) return true;
        const GateRule* r = rule_for(policy_id);
        if (!r) return true;  // default_mode == "allow"
        switch (r->mode) {
            case RuleMode::DENY_ALL: return false;
            case RuleMode::ALLOW_ONLY_TAGS:
                for (const auto& t : r->tags)
                    if (country_has_tag(canonical_country, t)) return true;
                return false;
            case RuleMode::DENY_TAGS:
                for (const auto& t : r->tags)
                    if (country_has_tag(canonical_country, t)) return false;
                return true;
        }
        return true;
    }

    // Diagnostyka do testow/logu.
    const GateRule* rule_for(const std::string& policy_id) const {
        if (policy_id.empty()) return nullptr;
        const auto it = exact_rules.find(policy_id);
        if (it != exact_rules.end()) return &rules[it->second];
        for (const auto& r : prefix_rules)
            if (!r.policy_prefix.empty() && policy_id.rfind(r.policy_prefix, 0) == 0) return &r;
        return nullptr;
    }

    bool country_has_tag(const std::string& canonical_country, const std::string& tag) const {
        if (canonical_country.empty() || tag.empty()) return false;
        if (tag == canonical_country) return true;  // tozsamosc kraju = jego tag
        const auto it = country_tags.find(canonical_country);
        if (it == country_tags.end()) return false;
        for (const auto& t : it->second)
            if (t == tag) return true;
        return false;
    }

    // Wczytuje tags z country_presets.json: pole "tags" na kluczach KANONICZNYCH
    // (klucz kanonizowany przed zapisem, aliasy nie duplikuja). Brak pliku = brak tagow.
    void load_country_tags(const std::string& mod_dir, const std::string& game_dir,
                           std::string (*canon)(const std::string&)) {
        if (tags_loaded) return;
        tags_loaded = true;
        const char* fname = "/country_presets.json";
        const char* sub = "/d4gse";
        std::string txt;
        if (!jsonutil::read_file(mod_dir + sub + fname, txt))
            jsonutil::read_file(game_dir + sub + fname, txt);
        if (txt.empty()) return;
        size_t pos = 0;
        while ((pos = txt.find('"', pos)) != std::string::npos) {
            const size_t key_end = txt.find('"', pos + 1);
            if (key_end == std::string::npos) break;
            const std::string key = txt.substr(pos + 1, key_end - pos - 1);
            pos = key_end + 1;
            const size_t colon = txt.find(':', pos);
            if (colon == std::string::npos) break;
            // Obiekt wartosci klucza: od '{' do zbilansowanego '}'.
            const size_t b1 = txt.find('{', colon + 1);
            if (b1 == std::string::npos) break;
            int depth = 0; size_t i = b1;
            for (; i < txt.size(); ++i) {
                if (txt[i] == '{') ++depth;
                else if (txt[i] == '}') { --depth; if (depth == 0) break; }
            }
            if (depth != 0) break;
            pos = i + 1;
            const std::string obj = txt.substr(b1, i - b1 + 1);
            std::vector<std::string> tags = extract_tags(obj);
            if (tags.empty()) continue;
            country_tags[canon ? canon(key) : key] = std::move(tags);
        }
    }

private:
    // "tags": "x" albo "tags": ["x","y"] — extract_str na tablicy zwrocilby
    // tylko pierwszy element, dlatego jawny test znaku po dwukropku.
    static std::vector<std::string> extract_tags(const std::string& obj) {
        std::vector<std::string> out;
        const std::string pat = "\"tags\"";
        const size_t p = obj.find(pat);
        if (p == std::string::npos) return out;
        const size_t colon = obj.find(':', p + pat.size());
        if (colon == std::string::npos) return out;
        size_t v = colon + 1;
        while (v < obj.size() && (obj[v] == ' ' || obj[v] == '\t' || obj[v] == '\r' || obj[v] == '\n')) ++v;
        if (v >= obj.size()) return out;
        if (obj[v] == '[') return jsonutil::extract_str_arr(obj, "tags");
        const std::string single = jsonutil::extract_str(obj, "tags");
        if (!single.empty()) out.push_back(single);
        return out;
    }

    static bool balanced(const std::string& txt) {
        int braces = 0, brackets = 0;
        bool in_str = false;
        for (size_t i = 0; i < txt.size(); ++i) {
            const char c = txt[i];
            if (c == '"' && (i == 0 || txt[i - 1] != '\\')) { in_str = !in_str; continue; }
            if (in_str) continue;
            if (c == '{') ++braces;
            else if (c == '}') --braces;
            else if (c == '[') ++brackets;
            else if (c == ']') --brackets;
            if (braces < 0 || brackets < 0) return false;
        }
        return braces == 0 && brackets == 0 && !in_str;
    }

    mutable bool warned_ = false;
};

// K4 — piorytety polityk (ogolne / regionalne / krajowe), zrodlo:
// data/d4gse/policies_{ogolne,regionalne,krajowe}.json (integru K2/K3).
// Wzorzec load(): lazy, idempotentny, fail-open (brak plikow = puste
// entries = allows() przepuszcza wszystko). Filtr jak K1: tylko pula
// kandydatow, zero wplywu na wdrozenie polityki, zero zapisu.
// Semantyka allows():
//   ogolne     -> zawsze true
//   regionalne -> kraj ma KTORYKOLWIEK tag z country_tags polityki (OR;
//                 tagi z country_presets.json, mapę podaje PolicyGate)
//   krajowe    -> canonical_country == country polityki
struct PolicyTierSet {
    bool loaded = false;   // proba loadu wykonana
    bool load_ok = false;  // >=1 polityka wczytana
    struct Entry {
        int kind = 0;       // 0=ogolne 1=regionalne 2=krajowe
        std::string country;         // kind==2: klucz kanoniczny kraju
        std::vector<std::string> tags; // kind==1: tagi blokowe (OR)
    };
    std::unordered_map<std::string, Entry> entries;

    bool load(const std::string& mod_dir, const std::string& game_dir,
              std::string (*canon)(const std::string&)) {
        if (loaded) return load_ok;
        loaded = true;
        static const char* files[3] = {
            "/policies_ogolne.json", "/policies_regionalne.json", "/policies_krajowe.json"};
        for (int k = 0; k < 3; ++k) {
            std::string txt;
            if (!jsonutil::read_file(mod_dir + "/d4gse" + files[k], txt))
                jsonutil::read_file(game_dir + "/d4gse" + files[k], txt);
            if (txt.empty()) continue;
            for (const auto& obj : jsonutil::extract_obj_arr(txt, "policies")) {
                Entry e; e.kind = k;
                const std::string id = jsonutil::extract_str(obj, "id");
                if (id.empty()) continue;
                if (k == 2) {
                    std::string c = jsonutil::extract_str(obj, "country");
                    if (c.empty()) {
                        // fallback: tag krajowe_<cc>
                        for (const auto& t : jsonutil::extract_str_arr(obj, "tags"))
                            if (t.rfind("krajowe_", 0) == 0) { c = t.substr(8); break; }
                    }
                    e.country = canon ? canon(c) : c;
                } else if (k == 1) {
                    e.tags = jsonutil::extract_str_arr(obj, "country_tags");
                }
                entries[id] = std::move(e);
            }
        }
        load_ok = !entries.empty();
        return load_ok;
    }

    bool allows(const std::string& policy_id, const std::string& canonical_country,
                const std::unordered_map<std::string, std::vector<std::string>>& country_tags) const {
        if (policy_id.empty() || canonical_country.empty()) return true;
        const auto it = entries.find(policy_id);
        if (it == entries.end()) return true;  // nie jest polityka tierowa
        const Entry& e = it->second;
        if (e.kind == 0) return true;                       // ogolne
        if (e.kind == 2) return e.country == canonical_country; // krajowe
        // regionalne: OR po tagach bloku
        for (const auto& t : e.tags) {
            if (t == canonical_country) return true;
            const auto ct = country_tags.find(canonical_country);
            if (ct != country_tags.end())
                for (const auto& kt : ct->second)
                    if (kt == t) return true;
        }
        return false;
    }
};

} // namespace d4gse::policygate
