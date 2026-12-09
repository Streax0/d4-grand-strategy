# -*- coding: utf-8 -*-
"""G-K4-2 — walidator emisji polityk tierowych do CSV (H1/K4).

Sprawdza, ze build_tier_policies_csv.py --apply zostawilo spójny stan:
polityki.csv ma dokladnie po jednym wierszu na kazde id tierowe,
struktura wiersza (#Effects na indeksie 21), tlumaczenia EN+PL,
slidery w sliders.csv i klucze prereq w prereqs_d4gse.txt.
Run: python -m unittest tests.test_tier_policies_emitted
"""
from __future__ import annotations

import csv
import io
import json
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
D4 = REPO / "data" / "d4gse"
TIER_FILES = ["policies_ogolne.json", "policies_regionalne.json",
              "policies_krajowe.json"]
POLICIES_CSV = REPO / "data" / "simulation" / "policies.csv"
SLIDERS_CSV = REPO / "data" / "simulation" / "sliders.csv"
EN_TRANS = REPO / "translations" / "English" / "policies.csv"
PL_TRANS = REPO / "translations" / "Polish" / "policies.csv"
PREREQS_OUT = D4 / "prereqs_d4gse.txt"
MANIFEST = D4 / "policies_tiers_emitted.json"
GAME_PREREQS = Path(r"C:\Program Files (x86)\Steam\steamapps\common"
                    r"\Democracy 4\data\simulation\prereqs.txt")


def _rows(path: Path) -> dict[str, list[str]]:
    """id (row[1]) -> row; pierwszy wygrywa nieistotne, klucze unikalne."""
    out: dict[str, list[str]] = {}
    for line in path.read_text(encoding="utf-8",
                               errors="replace").splitlines():
        if not line.strip():
            continue
        row = next(csv.reader(io.StringIO(line)))
        if len(row) > 1 and row[1].strip():
            out[row[1].strip()] = row
    return out


def _tier_ids() -> set[str]:
    ids = set()
    for name in TIER_FILES:
        doc = json.loads((D4 / name).read_text(encoding="utf-8"))
        ids.update(p["id"] for p in doc["policies"])
    return ids


class TestTierEmission(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.ids = _tier_ids()
        cls.policies = _rows(POLICIES_CSV)
        cls.en = _rows(EN_TRANS)
        cls.pl = _rows(PL_TRANS)
        cls.sliders = _rows(SLIDERS_CSV)
        cls.manifest = json.loads(MANIFEST.read_text(encoding="utf-8"))

    def test_manifest_matches_tiers(self):
        emitted = set()
        for ids in self.manifest["files"].values():
            emitted.update(ids)
        self.assertEqual(emitted, self.ids)

    def test_policies_csv_has_all_ids_once(self):
        for pid in self.ids:
            self.assertIn(pid, self.policies,
                          f"{pid}: brak wiersza w policies.csv")
        # brak duplikatow: _rows() by ich nie pokazal, wiec liczymy surowo
        count = 0
        for line in POLICIES_CSV.read_text(encoding="utf-8").splitlines():
            row = next(csv.reader(io.StringIO(line)))
            if len(row) > 1 and row[1].strip() in self.ids:
                count += 1
        self.assertEqual(count, len(self.ids), "duplikaty wierszy tierowych")

    def test_row_structure(self):
        for pid in self.ids:
            row = self.policies[pid]
            self.assertGreaterEqual(len(row), 23, f"{pid}: za krotki wiersz")
            self.assertEqual(row[0], "#")
            self.assertEqual(row[21], "#Effects",
                             f"{pid}: #Effects nie na indeksie 21")
            self.assertGreater(len(row), 22, f"{pid}: brak efektow")
            for eff in row[22:]:
                self.assertRegex(eff, r"^[A-Za-z_0-9]+,",
                                 f"{pid}: zly efekt {eff!r}")

    def test_prereq_field_single_key(self):
        for pid in self.ids:
            pre = self.policies[pid][10].strip()
            if pre:
                self.assertTrue(pre.startswith("_prereq_"),
                                f"{pid}: zly prereq {pre}")

    def test_translations_complete(self):
        for pid in self.ids:
            self.assertIn(pid, self.en, f"{pid}: brak w EN")
            self.assertIn(pid, self.pl, f"{pid}: brak w PL")
            self.assertEqual(len(self.en[pid]), 4, f"{pid}: zla kolumna EN")
            self.assertEqual(len(self.pl[pid]), 4, f"{pid}: zla kolumna PL")

    def test_sliders_present(self):
        need = set()
        for name in TIER_FILES:
            doc = json.loads((D4 / name).read_text(encoding="utf-8"))
            for p in doc["policies"]:
                sl = p["slider"].strip()
                if sl and sl not in ("default", "tax"):  # tax = gra
                    need.add(sl)
        # kanoniczna postac: "energynetwork " z trailing space
        canon = {"energynetwork": "energynetwork "}
        have = {r[1] for r in self.sliders.values()}
        for sl in need:
            self.assertIn(canon.get(sl, sl), have,
                          f"brak slidra {sl} w sliders.csv")

    def test_prereqs_file_keys(self):
        if not PREREQS_OUT.is_file():
            self.skipTest("prereqs_d4gse.txt nie istnieje")
        keys = {l.strip() for l in
                PREREQS_OUT.read_text(encoding="utf-8").splitlines()
                if l.strip().startswith("_prereq_")}
        used = set()
        for name in TIER_FILES:
            doc = json.loads((D4 / name).read_text(encoding="utf-8"))
            for p in doc["policies"]:
                used.update(p.get("prereqs", []))
        self.assertTrue(keys <= used, "klucze spoza uzywanych prereq")
        for k in keys:
            self.assertRegex(k, r"^_prereq_(tag|country)_[a-z_]+$",
                             f"zly klucz prereq {k}")
        # Uwaga: po deployu K4 klucze sa juz ZMERDZONE w prereqs.txt gry —
        # nie assertujemy nieobecnosci (bylo to zalozenie pre-deploy).


if __name__ == "__main__":
    unittest.main()
