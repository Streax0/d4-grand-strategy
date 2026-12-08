// K1: test standalone bramki polityk (d4gse_policy_gate.hpp).
// PGT-1..10 wg spec 2010. Uruchomienie: build_policy_gate_test.bat z roota repo
// (cl /std:c++17 /EHsc /Isrc\native_d4gse tests\test_policy_gate.cpp).
// Probenki JSON pisane do tmp pod tests\pgt_tmp (data/ nietknięte).
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

#include "d4gse_policy_gate.hpp"

using d4gse::policygate::PolicyGate;

namespace {

int failures = 0;

void check(bool ok, const char* msg) {
    if (ok) { std::cout << "OK: " << msg << "\n"; }
    else { std::cerr << "FAIL: " << msg << "\n"; ++failures; }
}

void write_file(const std::string& path, const std::string& content) {
    std::ofstream f(path, std::ios::binary);
    f << content;
}

const char* kAvailability = R"json([
  { "policy": "human_sacrifice", "mode": "deny_all" },
  { "policy_prefix": "balkans_integration", "mode": "allow_only_tags", "tags": "balkans" },
  { "policy": "carbon_border_tax", "mode": "allow_only_tags", "tags": ["eu", "eea"] },
  { "policy": "state_atheism", "mode": "deny_tags", "tags": "monarchy" },
  { "policy": "first_match", "mode": "deny_all" },
  { "policy_prefix": "first", "mode": "allow_only_tags", "tags": "baltic" }
])json";

const char* kPresets = R"json({
  "serbia": { "seats": 250, "tags": ["balkans"] },
  "poland": { "seats": 460, "tags": ["eu", "visegrad"] },
  "uk": { "seats": 650, "tags": ["monarchy"] },
  "estonia": { "seats": 101, "tags": ["baltic"] },
  "usa": { "seats": 535 }
})json";

} // namespace

int main() {
    namespace fs = std::filesystem;
    const std::string tmp = "tests/pgt_tmp";
    fs::create_directories(tmp + "/d4gse");
    write_file(tmp + "/d4gse/policy_availability.json", kAvailability);
    write_file(tmp + "/d4gse/country_presets.json", kPresets);

    // PGT-1: load OK + idempotencja.
    {
        PolicyGate g;
        check(g.load(tmp, ""), "PGT-1a: load z mod_dir OK");
        check(g.loaded, "PGT-1b: loaded=true");
        const bool before = g.allow("teleportation_research", "poland");
        g.load(tmp, "");
        check(g.loaded && g.allow("teleportation_research", "poland") == before,
              "PGT-1c: drugi load = no-op (idempotentny)");
    }

    // PGT-2: deny_all exact.
    {
        PolicyGate g; g.load(tmp, "");
        check(!g.allow("human_sacrifice", "poland"), "PGT-2a: deny_all blokuje poland");
        check(!g.allow("human_sacrifice", "usa"), "PGT-2b: deny_all blokuje kraj bez tagow");
    }

    // PGT-3: allow_only_tags prefix + kanonizacja poza gate (test dostaje kanoniczny).
    {
        PolicyGate g; g.load(tmp, ""); g.load_country_tags(tmp, "", nullptr);
        check(g.allow("balkans_integration_1", "serbia"), "PGT-3a: prefix widoczny dla serbia[balkans]");
        check(!g.allow("balkans_integration_1", "poland"), "PGT-3b: prefix niewidoczny dla poland");
        check(!g.allow("balkans_integration_1", "usa"), "PGT-3c: prefix niewidoczny dla usa");
    }

    // PGT-4: deny_tags.
    {
        PolicyGate g; g.load(tmp, ""); g.load_country_tags(tmp, "", nullptr);
        check(g.allow("state_atheism", "poland"), "PGT-4a: state_atheism widoczny dla poland");
        check(!g.allow("state_atheism", "uk"), "PGT-4b: state_atheism niewidoczny dla uk[monarchy]");
    }

    // PGT-5: OR wielu tagow.
    {
        PolicyGate g; g.load(tmp, ""); g.load_country_tags(tmp, "", nullptr);
        check(g.allow("carbon_border_tax", "poland"), "PGT-5a: OR - poland ma eu");
        // estonia ma tylko baltic, nie eu/eea -> deny
        check(!g.allow("carbon_border_tax", "estonia"), "PGT-5b: OR - estonia bez eu/eea");
    }

    // PGT-6: priorytet - exact wygrywa z prefix; pierwsza pasujaca prefix wygrywa.
    {
        PolicyGate g; g.load(tmp, ""); g.load_country_tags(tmp, "", nullptr);
        check(!g.allow("first_match", "estonia"),
              "PGT-6a: exact first_match (deny_all) wygrywa z prefix first (baltic)");
        check(g.allow("first_other", "estonia"),
              "PGT-6b: pierwsza pasujaca regula prefix decyduje");
    }

    // PGT-7: fail-open - brak pliku, uszkodzony JSON, regula bez mode.
    // (loaded = proba wykonana; load_ok = wynik. Fail-open: allow() = true.)
    {
        PolicyGate g;
        g.load("tests/pgt_nie_ma_tego_katalogu", "");
        check(!g.load_ok && g.allow("human_sacrifice", "poland"),
              "PGT-7a: brak pliku -> fail-open (wszystko przepuszcza)");
        PolicyGate g2;
        write_file(tmp + "/d4gse/policy_availability.json", "{ zepsuty json ][");
        g2.load(tmp, "");
        check(!g2.load_ok && g2.allow("human_sacrifice", "poland"),
              "PGT-7b: uszkodzony JSON -> fail-open");
        write_file(tmp + "/d4gse/policy_availability.json",
                   "[{ \"policy\": \"x\", \"mode\": \"brak_znanego\" }]");
        PolicyGate g3;
        g3.load(tmp, "");
        check(!g3.load_ok && g3.allow("x", "poland"),
              "PGT-7c: regula bez znanego mode -> skip, fail-open");
        write_file(tmp + "/d4gse/policy_availability.json", kAvailability);
    }

    // PGT-8: brak reguly -> allow (default).
    {
        PolicyGate g; g.load(tmp, "");
        check(g.allow("zupelnie_nieznana_polityka", "usa"), "PGT-8: brak reguly = allow");
    }

    // PGT-9: hot path determinizm (10k wywolan, wyniki stabilne).
    {
        PolicyGate g; g.load(tmp, ""); g.load_country_tags(tmp, "", nullptr);
        bool stable = true;
        const bool ref = g.allow("balkans_integration_1", "serbia");
        for (int i = 0; i < 10000; ++i) {
            if (g.allow("balkans_integration_1", "serbia") != ref ||
                g.allow("state_atheism", "uk") != false ||
                g.allow("state_atheism", "poland") != true) stable = false;
        }
        check(stable, "PGT-9: 10k wywolan, wyniki deterministyczne");
    }

    // PGT-10: kraj bez wpisu vs ALLOW_ONLY_TAGS -> false.
    {
        PolicyGate g; g.load(tmp, "");
        check(!g.allow("balkans_integration_1", "kanada_bez_wpisu"),
              "PGT-10a: kraj bez wpisu w country_tags -> deny (allow_only_tags)");
        check(!g.allow("balkans_integration_1", "usa"),
              "PGT-10b: usa (wpis bez tagow) -> deny (allow_only_tags)");
    }

    // Cleanup tmp (wlasny artefakt testowy).
    std::error_code ec;
    fs::remove_all(tmp, ec);

    if (failures == 0) { std::cout << "ALL OK\n"; return 0; }
    std::cerr << failures << " failures\n";
    return 1;
}
