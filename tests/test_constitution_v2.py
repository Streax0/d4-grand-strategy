# -*- coding: utf-8 -*-
"""REKONSTRUKCJA z raportu 2026-12-08-2245-planner-spec-wishlist-3-5-2-7.md (sekcja 1)
oraz 2026-12-08-1745-designer-wishlist-initiatives-constitution-regimes.md.

Odtworzone testy konstytucji v2 (pierwotna wersja utracona przy churnie plików;
plik wspólny z vappim wg integru). Zakres: ConstitutionEngine jako dane
(articles z CSV), drabina ratyfikacji, odczyt wartości artykułów.

Run: python -X utf8 -m unittest discover -s tests
"""
from __future__ import annotations

import csv
import re
import unittest
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
CONSTITUTION_HPP = REPO_ROOT / "src" / "native_d4gse" / "d4gse_constitution.hpp"
PARLIAMENT_HPP = REPO_ROOT / "src" / "native_d4gse" / "d4gse_parliament.hpp"
ARTICLES_CSV = REPO_ROOT / "data" / "d4gse" / "constitution_articles.csv"

CSV_COLUMNS = ["id", "tytul_pl", "efekt", "wartosc", "entrenchment"]

# Artykuly referencyjne z CSV (kotwice danych — nie wszystkie, tylko reprezentatywne)
EXPECTED_ARTICLES = {
    "A01": "quorum_pct",
    "A02": "quorum_pct",
    "A03": "quorum_pct",
    "A04": "term_length_turns",
}

# Efekty czytane przez silnik (kotwice int_value_of w parliament.hpp)
CONSUMED_EFFECTS = [
    "quorum_pct",
    "term_length_turns",
    "referendum_threshold_pct",
    "president_selection",
    "party_ban_allowed",
    "civic_initiative_threshold",
    "assembly_freedom",
]


def _constitution_text() -> str:
    return CONSTITUTION_HPP.read_text(encoding="utf-8", errors="ignore")


def _parliament_text() -> str:
    return PARLIAMENT_HPP.read_text(encoding="utf-8", errors="ignore")


class ConstitutionDataTests(unittest.TestCase):
    """constitution_articles.csv — dane konstytucji."""

    def setUp(self) -> None:
        self.assertTrue(ARTICLES_CSV.is_file(), f"brak {ARTICLES_CSV}")

    def test_csv_header(self):
        with ARTICLES_CSV.open(encoding="utf-8-sig", newline="") as f:
            header = next(csv.reader(f))
        self.assertEqual(header, CSV_COLUMNS)

    def test_articles_unique_ids(self):
        with ARTICLES_CSV.open(encoding="utf-8-sig", newline="") as f:
            rows = list(csv.DictReader(f))
        self.assertTrue(rows, "CSV bez wierszy")
        ids = [r["id"] for r in rows]
        self.assertEqual(len(ids), len(set(ids)), "duplikaty id w articles CSV")
        for rid in ids:
            self.assertRegex(rid, r"^A\d{2}$", f"id poza formatem A##: {rid}")

    def test_reference_articles_present(self):
        with ARTICLES_CSV.open(encoding="utf-8-sig", newline="") as f:
            rows = {r["id"]: r for r in csv.DictReader(f)}
        for aid, effect in EXPECTED_ARTICLES.items():
            self.assertIn(aid, rows, f"brak artykulu {aid}")
            self.assertEqual(rows[aid]["efekt"], effect)

    def test_entrenchment_values(self):
        with ARTICLES_CSV.open(encoding="utf-8-sig", newline="") as f:
            rows = list(csv.DictReader(f))
        for r in rows:
            self.assertIn(r["entrenchment"], ("0", "1"), f"entrenchment poza {0,1}: {r['id']}")


class ConstitutionEngineTests(unittest.TestCase):
    """d4gse_constitution.hpp — silnik konstytucji jako dane."""

    def setUp(self) -> None:
        self.text = _constitution_text()

    def test_engine_and_article_struct(self):
        self.assertIn("class ConstitutionEngine", self.text)
        self.assertIn("struct Article", self.text)
        for field in ("id", "title", "effect", "value", "entrenchment"):
            self.assertIn(field, self.text, f"brak pola Article::{field}")

    def test_load_csv(self):
        self.assertIn("bool load_csv(const std::string& path)", self.text)

    def test_int_value_of_reader(self):
        m = re.search(r"int int_value_of\(const std::string& effect, int fallback\) const", self.text)
        self.assertIsNotNone(m, "brak int_value_of(effect, fallback)")

    def test_apply_constitution_articles_mentioned(self):
        self.assertIn("apply_constitution_articles", self.text)

    def test_seed_builtin_fallback(self):
        self.assertIn("seed_builtin", self.text, "brak fallbacku seed_builtin gdy brak CSV")


class ConstitutionParliamentIntegrationTests(unittest.TestCase):
    """Spiecie z parlamentem: drabina ratyfikacji i konsumenci artykulow."""

    def setUp(self) -> None:
        self.text = _parliament_text()

    def test_constitution_engine_member_used(self):
        self.assertRegex(self.text, r"constitution\.int_value_of\(")
        self.assertRegex(self.text, r"constitution\.value_of\(")

    def test_consumed_effects_wired(self):
        for effect in CONSUMED_EFFECTS:
            self.assertIn(f'"{effect}"', self.text, f"efekt {effect} nieczytany przez silnik")

    def test_ratification_stage_saved_and_loaded(self):
        # zapis/odczyt etapu ratyfikacji (clamp 0..5)
        self.assertRegex(
            self.text,
            r"const_ratification_stage = static_cast<ConstRatificationStage>\(std::clamp\(std::atoi\(st\.c_str\(\)\), 0, 5\)\)",
        )


if __name__ == "__main__":
    unittest.main()
