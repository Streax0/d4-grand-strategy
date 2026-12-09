# -*- coding: utf-8 -*-
"""P3-T1 — dane konstytucji v2 (spec 2245 sekcja 1.3).

Waliduje constitution_paper_template.json i constitution_reactions.json:
schemat, alignment thresholds/deltas, targets = realne id krajow
world_regions.json, article_type = klucz 'efekt' z
constitution_articles.csv.
Run: python -m unittest tests.test_constitution_p3_data
"""
from __future__ import annotations

import csv
import json
import re
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
D4 = REPO / "data" / "d4gse"
PAPER = D4 / "constitution_paper_template.json"
REACTIONS = D4 / "constitution_reactions.json"
ARTICLES = D4 / "constitution_articles.csv"
WORLD_REGIONS = D4 / "world_regions.json"


class TestConstitutionPaperTemplate(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.t = json.loads(PAPER.read_text(encoding="utf-8"))

    def test_schema(self):
        self.assertEqual(self.t.get("version"), 1)
        for key in ("header_pl", "footer_pl", "article_format",
                    "highlight_color", "paper_color", "font_face"):
            self.assertIn(key, self.t, f"brak pola {key}")

    def test_placeholders(self):
        self.assertIn("{turn}", self.t["header_pl"])
        self.assertIn("{stage}", self.t["footer_pl"])
        self.assertIn("{num}", self.t["article_format"])
        self.assertIn("{title}", self.t["article_format"])
        self.assertIn("{text}", self.t["article_format"])

    def test_colors(self):
        for key in ("highlight_color", "paper_color", "ink_color"):
            self.assertRegex(self.t[key], r"^#[0-9a-fA-F]{6}$",
                             f"{key}: zly kolor")

    def test_stage_names(self):
        stages = self.t.get("stage_names_pl", {})
        for s in ("SEJM_FIRST", "SENATE_AMENDMENTS", "SEJM_SECOND",
                  "REFERENDUM", "HEAD_SIGNATURE"):
            self.assertIn(s, stages, f"brak nazwy etapu {s}")


class TestConstitutionReactions(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.doc = json.loads(REACTIONS.read_text(encoding="utf-8"))
        with ARTICLES.open(encoding="utf-8") as fh:
            cls.effects = {r["efekt"] for r in csv.DictReader(fh)}
        wr = json.loads(WORLD_REGIONS.read_text(encoding="utf-8"))
        cls.countries = {c["id"] for c in wr["countries"]}

    def test_schema(self):
        self.assertEqual(self.doc.get("version"), 1)
        self.assertTrue(self.doc["reactions"])

    def test_reaction_fields(self):
        for r in self.doc["reactions"]:
            for key in ("article_type", "thresholds", "deltas", "targets"):
                self.assertIn(key, r, f"{r.get('article_type')}: brak {key}")
            self.assertEqual(len(r["thresholds"]), len(r["deltas"]),
                             f"{r['article_type']}: thresholds/deltas roznej dlugosci")
            self.assertTrue(r["targets"], f"{r['article_type']}: puste targets")
            for t in r["targets"]:
                self.assertIn(t, self.countries,
                              f"{r['article_type']}: nieznany kraj {t}")

    def test_article_types_known(self):
        for r in self.doc["reactions"]:
            self.assertIn(r["article_type"], self.effects,
                          f"nieznany article_type {r['article_type']}")

    def test_deltas_small(self):
        for r in self.doc["reactions"]:
            for d in r["deltas"]:
                self.assertLessEqual(abs(d), 10,
                                     f"{r['article_type']}: delta {d} > 10")

    def test_thresholds_sorted(self):
        for r in self.doc["reactions"]:
            th = r["thresholds"]
            self.assertEqual(th, sorted(th),
                             f"{r['article_type']}: thresholds nieposortowane")


if __name__ == "__main__":
    unittest.main()
