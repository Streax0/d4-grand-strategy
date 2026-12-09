# -*- coding: utf-8 -*-
"""P7-T1 — dane president_ai_procedures.json (spec 2026-12-09-1645).

Waliduje schemat, zakresy wartosci i znane neurony w
 data/d4gse/president_ai_procedures.json.
Run: python -m unittest tests.test_president_ai
"""
from __future__ import annotations

import json
import re
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
RULES = REPO / "data" / "d4gse" / "president_ai_procedures.json"
MOD_POLICIES = REPO / "data" / "simulation" / "policies.csv"
GAME_POLICIES = Path(r"C:\Program Files (x86)\Steam\steamapps\common"
                     r"\Democracy 4\data\simulation\policies.csv")

NEURON_RE = re.compile(r"^[A-Za-z_0-9]+$")
SYSTEM_NEURONS = {"_winning_", "Democracy", "Stability",
                  "ForeignRelations", "Corruption", "Inflation",
                  "GDP", "Equality", "Health", "Patriot", "Liberal",
                  "Socialist", "Capitalist", "TradeUnionist"}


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


class TestPresidentAiRules(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rules = json.loads(RULES.read_text(encoding="utf-8"))
        cls.neurons = (_effect_targets(MOD_POLICIES)
                       | _effect_targets(GAME_POLICIES)
                       | SYSTEM_NEURONS)

    def _check_deltas(self, arr, cap=0.05):
        self.assertIsInstance(arr, list)
        self.assertTrue(arr, "pusta tablica neuronow")
        for e in arr:
            self.assertIn("neuron", e)
            self.assertIn("delta", e)
            self.assertRegex(e["neuron"], NEURON_RE)
            self.assertIsInstance(e["delta"], (int, float))
            self.assertLessEqual(abs(e["delta"]), cap)
            self.assertIn(e["neuron"], self.neurons,
                          f"nieznany neuron {e['neuron']}")

    def test_schema(self):
        self.assertEqual(self.rules.get("version"), 1)
        for key in ("initiative", "address", "investiture",
                    "interpellation", "cnc"):
            self.assertIn(key, self.rules, f"brak sekcji {key}")

    def test_cooldowns_positive(self):
        r = self.rules
        self.assertGreaterEqual(r["initiative"]["cooldown_turns"], 1)
        self.assertGreaterEqual(r["address"]["interval_turns"], 1)
        self.assertGreaterEqual(r["investiture"]["cooldown_turns"], 1)
        self.assertGreaterEqual(r["interpellation"]["cooldown_turns"], 1)
        self.assertGreaterEqual(
            r["interpellation"]["answer_delay_turns"], 0)
        self.assertGreaterEqual(r["cnc"]["cooldown_turns"], 1)
        self.assertGreaterEqual(r["cnc"]["min_coalition_stability"], 0)
        self.assertLessEqual(r["cnc"]["min_coalition_stability"], 100)

    def test_neuron_deltas(self):
        r = self.rules
        self._check_deltas(r["address"]["neuron_deltas"], cap=0.02)
        self._check_deltas(r["investiture"]["neuron_deltas_win"], cap=0.05)
        self._check_deltas(r["investiture"]["neuron_deltas_lose"], cap=0.05)
        self._check_deltas(r["interpellation"]["neuron_ok"], cap=0.05)
        self._check_deltas(r["interpellation"]["neuron_bad"], cap=0.05)

    def test_asymmetry(self):
        win = {e["neuron"]: e["delta"]
               for e in self.rules["investiture"]["neuron_deltas_win"]}
        lose = {e["neuron"]: e["delta"]
                for e in self.rules["investiture"]["neuron_deltas_lose"]}
        self.assertTrue(any(d > 0 for d in win.values()))
        self.assertTrue(any(d < 0 for d in lose.values()))


if __name__ == "__main__":
    unittest.main()
