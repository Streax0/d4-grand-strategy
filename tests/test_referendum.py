# -*- coding: utf-8 -*-
"""P5-T1 — dane referendum_rules.json (spec 2026-12-09-1645).

Waliduje schemat, zakresy wartosci i znane neurony w
 data/d4gse/referendum_rules.json.
Run: python -m unittest tests.test_referendum
"""
from __future__ import annotations

import csv
import io
import json
import re
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
RULES = REPO / "data" / "d4gse" / "referendum_rules.json"
MOD_POLICIES = REPO / "data" / "simulation" / "policies.csv"
GAME_POLICIES = Path(r"C:\Program Files (x86)\Steam\steamapps\common"
                     r"\Democracy 4\data\simulation\policies.csv")

REQUIRED = [
    "version", "campaign_turns", "pc_cost", "boost_pc", "boost_support",
    "turnout_base_pct", "turnout_approval_weight", "turnout_civic_bonus",
    "success_threshold_pct", "legitimacy_invalid", "legitimacy_lose",
    "legitimacy_win", "neuron_win", "neuron_lose",
]
NEURON_RE = re.compile(r"^[A-Za-z_0-9]+$")


def _effect_targets(path: Path) -> set:
    targets = set()
    if not path.is_file():
        return targets
    for line in path.read_text(encoding="utf-8",
                               errors="ignore").splitlines():
        if "#Effects" not in line:
            continue
        for m in re.finditer(r'"([A-Za-z_0-9]+),', line.split("#Effects", 1)[1]):
            targets.add(m.group(1))
    return targets


class TestReferendumRules(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rules = json.loads(RULES.read_text(encoding="utf-8"))
        cls.neurons = (_effect_targets(MOD_POLICIES)
                       | _effect_targets(GAME_POLICIES))
        # neurony systemowe spoza policies.csv
        cls.neurons |= {"_winning_", "Democracy", "Stability",
                        "ForeignRelations", "Corruption", "Inflation",
                        "GDP", "Equality", "Health"}

    def test_schema(self):
        for key in REQUIRED:
            self.assertIn(key, self.rules, f"brak pola {key}")
        self.assertEqual(self.rules["version"], 1)

    def test_numeric_ranges(self):
        r = self.rules
        self.assertGreaterEqual(r["campaign_turns"], 1)
        self.assertGreaterEqual(r["pc_cost"], 0)
        self.assertGreaterEqual(r["boost_pc"], 0)
        self.assertGreater(r["boost_support"], 0)
        self.assertGreaterEqual(r["turnout_base_pct"], 0)
        self.assertLessEqual(r["turnout_base_pct"], 100)
        self.assertGreaterEqual(r["success_threshold_pct"], 0)
        self.assertLessEqual(r["success_threshold_pct"], 100)
        for k in ("legitimacy_invalid", "legitimacy_lose", "legitimacy_win"):
            self.assertLessEqual(r[k], 0, f"{k} powinno byc <= 0")

    def test_neurons_known_format(self):
        for key in ("neuron_win", "neuron_lose"):
            arr = self.rules[key]
            self.assertTrue(arr, f"{key} puste")
            for e in arr:
                self.assertIn("neuron", e)
                self.assertIn("delta", e)
                self.assertRegex(e["neuron"], NEURON_RE)
                self.assertIsInstance(e["delta"], (int, float))
                self.assertLessEqual(abs(e["delta"]), 0.02,
                                     f"{key}: delta > cap 0.02")
                self.assertIn(e["neuron"], self.neurons,
                              f"{key}: nieznany neuron {e['neuron']}")

    def test_win_lose_asymmetry(self):
        win = {e["neuron"]: e["delta"] for e in self.rules["neuron_win"]}
        lose = {e["neuron"]: e["delta"] for e in self.rules["neuron_lose"]}
        self.assertIn("_winning_", win)
        self.assertGreater(win["_winning_"], 0)
        self.assertLess(lose["_winning_"], 0)


if __name__ == "__main__":
    unittest.main()
