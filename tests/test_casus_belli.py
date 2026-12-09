# REKONSTRUKCJA z danych + commit 92b49e3 (P3 AMB: per-casus konsekwencje
# dyplomatyczne); oryginalny plik testowy utracony w churnie.
"""P3 AMB — konfiguracja fabrykowanego casus belli (moj remit).

casus_belli_config.json:
  - version=1.
  - fabricated_casus: id/label_pl/desc_pl, justify_pc_cost=10,
    justify_turns=16, relations_delta=-0.2, m8_risk=0.08.
  - org_reaction dokladnie UN / NATO / Amnesty_International
    z wartosciami -0.15 / -0.1 / -0.2.

Run: python -m unittest tests.test_casus_belli
"""
from __future__ import annotations

import json
import unittest
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
CASUS = REPO_ROOT / "data" / "d4gse" / "casus_belli_config.json"

EXPECTED_ORG_REACTION = {
    "UN": -0.15,
    "NATO": -0.1,
    "Amnesty_International": -0.2,
}


def _load():
    with open(CASUS, encoding="utf-8") as f:
        return json.load(f)


class CasusBelliConfig(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.config = _load()
        cls.fc = cls.config["fabricated_casus"]

    def test_schema_version(self):
        self.assertEqual(self.config["version"], 1)

    def test_identity_and_texts(self):
        self.assertEqual(self.fc["id"], "fabricated")
        self.assertTrue(self.fc["label_pl"])
        self.assertTrue(self.fc["desc_pl"])

    def test_justify_cost_and_timing(self):
        self.assertEqual(self.fc["justify_pc_cost"], 10)
        self.assertEqual(self.fc["justify_turns"], 16)

    def test_diplomatic_consequences(self):
        self.assertEqual(self.fc["relations_delta"], -0.2)
        self.assertEqual(self.fc["org_reaction"], EXPECTED_ORG_REACTION)

    def test_m8_risk(self):
        self.assertEqual(self.fc["m8_risk"], 0.08)


if __name__ == "__main__":
    unittest.main()
