# -*- coding: utf-8 -*-
"""REKONSTRUKCJA z raportu 2026-12-06-2205-vappi-woj1-silnik.md (WOJ-1 KON).

Odtworzone testy frontów wojennych (pierwotna wersja utracona przy churnie
plików). WarEngine to nagłówek C++ — test w Pythonie weryfikuje dane
(war_rules.json) i statyczne kotwice kodu, wg konwencji testów danych repo
(test_policy_gate_data.py). Nagłówki zależności (d4gse_json/world/wai/defence)
ISTNIEJĄ w repo — test pomijany nie jest.

Run: python -X utf8 -m unittest discover -s tests
"""
from __future__ import annotations

import json
import re
import unittest
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
WAR_HPP = REPO_ROOT / "src" / "native_d4gse" / "d4gse_war.hpp"
WAR_RULES = REPO_ROOT / "data" / "d4gse" / "war_rules.json"
NATIVE = REPO_ROOT / "src" / "native_d4gse"

# pola progu: nazwa w JSON <-> nazwa pola w WarEngine (defaults musza sie zgadzac)
TUNING_FIELDS = {
    "resolve_every_turns": "resolve_every_turns",
    "war_support_win_step": "war_support_win_step",
    "war_support_loss_step": "war_support_loss_step",
    "casus_relations_threshold": "casus_relations_threshold",
    "ai_war_cooldown_turns": "ai_war_cooldown_turns",
    "max_ai_ai_wars": "max_ai_ai_wars",
    "justify_pc_cost": "justify_pc_cost",
    "justify_turns": "justify_turns",
    "justify_cooldown_turns": "justify_cooldown_turns",
}


def _war_text() -> str:
    return WAR_HPP.read_text(encoding="utf-8", errors="ignore")


def _load_rules() -> dict:
    return json.loads(WAR_RULES.read_text(encoding="utf-8"))


class WarRulesDataTests(unittest.TestCase):
    """war_rules.json — dane modulu wojny."""

    def setUp(self) -> None:
        self.assertTrue(WAR_RULES.is_file(), f"brak {WAR_RULES}")
        self.rules = _load_rules()

    def test_version_and_required_keys(self):
        self.assertEqual(self.rules.get("version"), 1)
        for key in ("casus_types", "resolve_every_turns", "capitulation_region_pct",
                    "white_peace_max_turns", "player_declare_pc_cost",
                    "white_peace_pc_cost", "player_declare_readiness_req",
                    "readiness_weight", "stability_weight", "treaty_weight",
                    "justify_pc_cost", "justify_turns", "justify_cooldown_turns"):
            self.assertIn(key, self.rules, f"brak klucza {key} w war_rules.json")

    def test_tuning_matches_engine_defaults(self):
        text = _war_text()
        for json_key, field in TUNING_FIELDS.items():
            m = re.search(rf"int {field} = (-?\d+);", text)
            self.assertIsNotNone(m, f"brak pola WarEngine::{field}")
            self.assertEqual(
                int(m.group(1)), self.rules[json_key],
                f"rozjazd {json_key}: JSON={self.rules[json_key]} vs hpp={m.group(1)}",
            )

    def test_casus_types_nonempty(self):
        self.assertIsInstance(self.rules["casus_types"], list)
        self.assertTrue(self.rules["casus_types"], "casus_types puste")
        for ct in self.rules["casus_types"]:
            self.assertRegex(ct, r"^[a-z_]+$", f"zly format casus_type: {ct}")


class WarEngineCodeTests(unittest.TestCase):
    """d4gse_war.hpp — kotwice silnika frontow (statycznie)."""

    def setUp(self) -> None:
        self.text = _war_text()

    def test_warpair_and_engine_exist(self):
        self.assertIn("struct WarPair", self.text)
        self.assertIn("class WarEngine", self.text)
        for field in ("a", "b", "start_turn", "casus_id", "casus_region",
                      "last_resolve_turn", "transfers_a"):
            self.assertIn(field, self.text, f"brak pola WarPair::{field}")

    def test_war_support_counter(self):
        self.assertIn("int war_support = 50;", self.text)
        # licznik trzymany w zakresie 0..100
        self.assertIn("war_support = std::clamp(war_support - 1, 0, 100);", self.text)
        self.assertIn("std::clamp(war_support + (player_won ? war_support_win_step", self.text)

    def test_justify_pipeline(self):
        for anchor in ("bool start_justify(", "bool cancel_justify(",
                       "void step_justify(int turn)", "bool has_pending_justify()",
                       "bool has_justified_casus(", "void consume_justify_events(",
                       "void m8_add(", "bool m8_has_room("):
            self.assertIn(anchor, self.text, f"brak kotwicy W1: {anchor}")

    def test_front_resolution(self):
        self.assertIn("any_war_involving(", self.text)
        self.assertIn("find_war_with(", self.text)
        # rozstrzygniecie co resolve_every_turns — dwa punkty petli (info + resolve)
        self.assertGreaterEqual(self.text.count("resolve_every_turns"), 4)

    def test_guarantee_and_casus(self):
        self.assertIn("bool guarantee_country(", self.text)
        self.assertIn("std::string casus_belli_check(", self.text)
        self.assertIn("bool is_guaranteed(", self.text)

    def test_save_load_lines(self):
        # wzorzec append: linie "war|" i "warsup|"
        self.assertIn('f << "warsup|" << war_support', self.text)
        self.assertIn("war_support = std::clamp(std::atoi(ln.c_str() + 4), 0, 100);", self.text)

    def test_dependencies_present(self):
        for inc in ("d4gse_json.hpp", "d4gse_world.hpp", "d4gse_wai.hpp", "d4gse_defence.hpp"):
            self.assertIn(f'#include "{inc}"', self.text, f"brak include {inc}")
            self.assertTrue((NATIVE / inc).is_file(), f"plik {inc} nie istnieje w repo")


if __name__ == "__main__":
    unittest.main()
