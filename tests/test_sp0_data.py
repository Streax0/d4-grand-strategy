# REKONSTRUKCJA z raportu 2026-12-07-1934-integru-sp0-chamber-data.md
# (oryginalny plik testowy utracony w churnie; bramki SP-0 odtworzone 1:1
# z raportu — wartosci liczbowe zweryfikowane w zywo z plikami danych).
"""SP-0 — dane sali: strategie debaty plenarnej, komisje, bitmapa sali.

Bramki z raportu SP-0:
  - debate_strategies.json: dokladnie 3 strategie (DISCIPLINE, OFFENSIVE,
    CONSENSUS), koszt PC 6/12/9.
  - granice wartosci: pass_margin_bonus [-0.05,+0.05], scandal_chance
    [0,0.35], pc_cost [5..15].
  - committees.json: 5 komisji id 0-4; wszystkie 22 rodziny z
    policy_families.csv przydzielone dokladnie raz, zgodnie z kolumna
    committee_id; pelny profil kazdej komisji.
  - data/bitmaps/chamber_sejm.png: 1024x640 (bitmapa utracona w churnie —
    test pominie sie, az plik wroci).

Run: python -m unittest tests.test_sp0_data
"""
from __future__ import annotations

import csv
import json
import struct
import unittest
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
D4GSE = REPO_ROOT / "data" / "d4gse"
DEBATE = D4GSE / "debate_strategies.json"
COMMITTEES = D4GSE / "committees.json"
FAMILIES = D4GSE / "policy_families.csv"
CHAMBER_PNG = REPO_ROOT / "data" / "bitmaps" / "chamber_sejm.png"

EXPECTED_STRATEGIES = {"DISCIPLINE": 6, "OFFENSIVE": 12, "CONSENSUS": 9}
PROFILE_FIELDS = (
    "amendment_bias",
    "spend_scrutiny",
    "lobby_receptivity",
    "turnaround_turns",
    "amendment_budget",
)


def _load(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def _png_size(path: Path):
    data = path.read_bytes()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        return None
    w, h = struct.unpack(">II", data[16:24])
    return w, h


class DebateStrategies(unittest.TestCase):
    def test_three_strategies_with_pc_costs(self):
        data = _load(DEBATE)
        self.assertEqual(data.get("schema_version"), 1)
        strategies = data["strategies"]
        self.assertEqual(
            {s["id"]: s["pc_cost"] for s in strategies},
            EXPECTED_STRATEGIES,
        )

    def test_modifier_and_risk_bounds(self):
        for s in _load(DEBATE)["strategies"]:
            self.assertGreaterEqual(s["pc_cost"], 5)
            self.assertLessEqual(s["pc_cost"], 15)
            pmb = s["modifiers"]["pass_margin_bonus"]
            self.assertGreaterEqual(pmb, -0.05)
            self.assertLessEqual(pmb, 0.05)
            scandal = s["risk"]["scandal_chance"]
            self.assertGreaterEqual(scandal, 0.0)
            self.assertLessEqual(scandal, 0.35)


class Committees(unittest.TestCase):
    def test_five_committees_ids_0_to_4(self):
        committees = _load(COMMITTEES)["committees"]
        self.assertEqual([c["committee_id"] for c in committees], [0, 1, 2, 3, 4])

    def test_full_profiles(self):
        for c in _load(COMMITTEES)["committees"]:
            for field in PROFILE_FIELDS:
                self.assertIn(field, c["profile"], c["committee_id"])
            self.assertTrue(c.get("name_pl"))
            self.assertTrue(c.get("short_pl"))

    def test_families_assigned_exactly_once_matching_csv(self):
        committees = _load(COMMITTEES)["committees"]
        assigned = [fam for c in committees for fam in c["families"]]
        self.assertEqual(len(assigned), len(set(assigned)), "duplikat rodziny")
        with open(FAMILIES, encoding="utf-8", newline="") as f:
            rows = list(csv.DictReader(f))
        self.assertEqual(len(rows), 22)
        csv_by_family = {r["family_id"]: r["committee_id"] for r in rows}
        self.assertEqual(set(assigned), set(csv_by_family))
        for c in committees:
            for fam in c["families"]:
                self.assertEqual(
                    csv_by_family[fam],
                    str(c["committee_id"]),
                    fam,
                )


class ChamberBitmap(unittest.TestCase):
    @unittest.skipUnless(CHAMBER_PNG.is_file(), "chamber_sejm.png utracona w churnie")
    def test_chamber_png_1024x640(self):
        self.assertEqual(_png_size(CHAMBER_PNG), (1024, 640))


if __name__ == "__main__":
    unittest.main()
