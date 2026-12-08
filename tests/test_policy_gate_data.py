"""K1 — dane bramki polityk (spec 2010 sekcja 7b, D-1..D-4).

D-5 (propagacja instalera) dojdzie z deployem — instalator v2 nie jest jeszcze
w repo narzędzi (patrz raport K1). Run: python -m unittest tests.test_policy_gate_data
"""
from __future__ import annotations

import csv
import json
import re
import unittest
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
AVAIL = REPO_ROOT / "data" / "d4gse" / "policy_availability.json"
PRESETS = REPO_ROOT / "data" / "d4gse" / "country_presets.json"
WORLD_HPP = REPO_ROOT / "src" / "native_d4gse" / "d4gse_world.hpp"
ANNEX = Path(r"C:\Users\damia\OpenBot\Shared\DEM4-Pipeline\archive"
             r"\2026-12-07-planner-policies-workshop-annex.csv")
MOD_POLICIES = REPO_ROOT / "data" / "simulation" / "policies.csv"
GAME_POLICIES = Path(r"C:\Program Files (x86)\Steam\steamapps\common"
                     r"\Democracy 4\data\simulation\policies.csv")

VALID_MODES = {"deny_all", "allow_only_tags", "deny_tags"}


def _load_policy_names(path: Path) -> set:
    if not path.is_file():
        return set()
    names = set()
    for line in path.read_text(encoding="utf-8", errors="ignore").splitlines():
        parts = line.split(",")
        if len(parts) > 1 and parts[1].strip():
            names.add(parts[1].strip())
    return names


def _canonical_keys_from_hpp() -> set:
    """Klucze kanoniczne: zwracane wprost przez canonical_country_id (regex
    return \"x\") + klucze presets, ktore nie sa zrodlem zadnego aliasu
    (klucz bez aliasu jest kanoniczny sam w sobie)."""
    keys = set()
    aliases = set()
    if WORLD_HPP.is_file():
        text = WORLD_HPP.read_text(encoding="utf-8", errors="ignore")
        fn = text[text.find("canonical_country_id(const std::string"):]
        for m in re.finditer(r'return "([a-z0-9_]+)"', fn):
            keys.add(m.group(1))
        for m in re.finditer(r'raw == "([a-z0-9_]+)"', fn):
            aliases.add(m.group(1))
    return keys, aliases


class TestK1Data(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rules = json.loads(AVAIL.read_text(encoding="utf-8"))
        cls.presets = json.loads(PRESETS.read_text(encoding="utf-8"))
        cls.canonical, cls.aliases = _canonical_keys_from_hpp()
        cls.canonical |= {k for k in cls.presets if k not in cls.aliases}
        cls.policies = (_load_policy_names(MOD_POLICIES)
                        | _load_policy_names(GAME_POLICIES))
        cls.annex = {}
        if ANNEX.is_file():
            for row in csv.DictReader(ANNEX.open(encoding="utf-8-sig")):
                cls.annex[row["policy_id"]] = row["kategoria_propozycja"]

    def _policy_ids(self):
        ids = set()
        for r in self.rules:
            ids.add(r.get("policy") or r.get("policy_prefix"))
        return ids

    # D-1: schema
    def test_every_rule_has_valid_mode(self):
        for r in self.rules:
            self.assertIn(r.get("mode"), VALID_MODES, r)

    def test_exact_rule_has_no_prefix_and_vice_versa(self):
        for r in self.rules:
            has_exact = bool(r.get("policy"))
            has_prefix = bool(r.get("policy_prefix"))
            self.assertNotEqual(has_exact, has_prefix,
                                f"regula z oboma/nadmiar: {r}")
            self.assertTrue(has_exact or has_prefix, r)

    def test_tag_rules_have_tags(self):
        for r in self.rules:
            if r["mode"] != "deny_all":
                self.assertTrue(r.get("tags"), f"brak tagow: {r}")

    def test_no_duplicate_exact(self):
        exact = [r["policy"] for r in self.rules if r.get("policy")]
        self.assertEqual(len(exact), len(set(exact)))

    # D-2: polityki istnieja (annex lub policies.csv gry/moda);
    # regula prefix jest OK, gdy ktorekolwiek znane id zaczyna sie od prefixu.
    def test_policy_ids_exist_in_annex_or_policies(self):
        known = set(self.annex) | self.policies
        unknown = set()
        for r in self.rules:
            pid = r.get("policy") or r.get("policy_prefix")
            if r.get("policy"):
                if pid not in known:
                    unknown.add(pid)
            else:
                if not any(p.startswith(pid) for p in known):
                    unknown.add(pid)
        self.assertFalse(unknown, f"nieznane polityki (literowki?): {sorted(unknown)}")

    # D-3: tags tylko na kluczach kanonicznych
    def test_tags_only_on_canonical_keys(self):
        tagged = {k for k, v in self.presets.items() if v.get("tags")}
        # klucz presets, ktory canonical_country_id zwraca bezposrednio, jest
        # kanoniczny; aliasy (polska, niemcy, britain...) sa w mapie jako zrodlo
        # innych kluczy -> nie moga miec tags.
        aliases = {"polska", "niemcy", "britain", "united_kingdom",
                   "united_states", "slowacja", "korea", "south_korea"}
        for k in tagged:
            self.assertIn(k, self.canonical,
                          f"{k}: tags na kluczu niekanonicznym/nieobecnym w mapie")
            self.assertNotIn(k, aliases, f"{k}: alias z tags")

    def test_tagged_countries_have_nonempty_tags(self):
        for k, v in self.presets.items():
            if "tags" in v:
                self.assertTrue(v["tags"], f"{k}: puste tags")

    # D-4: spojnosc z annexem + finalne decyzje sensi (review 2026-12-07).
    # Reguly matchuja po lp.name (policies.csv gry/moda) — w JSON tylko nazwy
    # gry: StateAtheismCampaign (nie annexowe state_atheism). ABSURD-klasa:
    # 11 deny_all (annex ABSURD) + StateAtheismCampaign deny_tags "monarchy"
    # = 12 pozycji. ABSURD? (aliensearch, freetaxpreparationclasses) bez reguly:
    # AlienSearchProgram ma byc dostepny wszedzie, a freetaxpreparationclasses
    # nie istnieje w policies.csv (regula byliby martwa; D-2 pilnuje ID przy
    # przyszlym dodaniu).
    def test_absurd_all_have_deny_all(self):
        absurd = {p for p, k in self.annex.items() if k == "ABSURD"}
        denied = {r.get("policy") for r in self.rules if r["mode"] == "deny_all"}
        self.assertLessEqual(absurd, denied,
                             f"ABSURD bez deny_all: {sorted(absurd - denied)}")

    def test_absurd_class_covers_12_entries(self):
        absurd = {p for p, k in self.annex.items() if k == "ABSURD"}
        covered = {r.get("policy") for r in self.rules
                   if r.get("policy") in absurd
                   or r.get("policy") == "StateAtheismCampaign"}
        self.assertEqual(len(covered), 12,
                         f"ABSURD-klasa ma byc 12 pozycji: {sorted(covered)}")

    def test_state_atheism_campaign_deny_tags_monarchy(self):
        rules = [r for r in self.rules if r.get("policy") == "StateAtheismCampaign"]
        self.assertEqual(len(rules), 1, "dokladnie jedna regula StateAtheismCampaign")
        self.assertEqual(rules[0]["mode"], "deny_tags")
        self.assertIn("monarchy", rules[0]["tags"])
        # annexowe id nie jest lp.name — w JSON tylko nazwy gry:
        self.assertNotIn("state_atheism", self._policy_ids())

    def test_absurd_question_mark_excluded_pending_sensi(self):
        absurd_q = {p for p, k in self.annex.items() if k == "ABSURD?"}
        self.assertFalse(absurd_q & self._policy_ids(),
                         "ABSURD? w JSON po decyzji sensi (bez reguly)")
        self.assertNotIn("AlienSearchProgram", self._policy_ids(),
                         "AlienSearchProgram: brak reguly (allow wszedzie)")

    def test_integration_and_regim_are_allow_only_tags(self):
        wanted = {p for p, k in self.annex.items()
                  if k in ("INTEGRACJA", "REGIM", "REGIM/KRAJ")}
        modes = {}
        for r in self.rules:
            pid = r.get("policy") or r.get("policy_prefix")
            if pid in wanted:
                modes[pid] = r["mode"]
        for pid in wanted:
            self.assertEqual(modes.get(pid), "allow_only_tags",
                             f"{pid}: oczekiwano allow_only_tags")

    def test_no_bez_decyzji_in_json(self):
        bez = {p for p, k in self.annex.items() if k == "BEZ_DECYZJI"}
        self.assertFalse(bez & self._policy_ids(),
                         "BEZ_DECYZJI w JSON (ma byc allow bez reguly)")

    def test_coverage_all_53_decided(self):
        decided = {p for p, k in self.annex.items() if k != "BEZ_DECYZJI"
                   and k != "ABSURD?"}
        self.assertLessEqual(decided, self._policy_ids(),
                             f"brak regul dla: {sorted(decided - self._policy_ids())}")


if __name__ == "__main__":
    unittest.main()
