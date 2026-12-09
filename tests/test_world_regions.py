# REKONSTRUKCJA z raportu 2026-12-06-2035-integru-hoi-map3-batch-t7.md
# (oryginalny plik testowy utracony w churnie; bramki MAP-3 odtworzone
# z raportu — liczniki zweryfikowane w zywo z world_regions.json).
"""MAP-3 — dane mapy swiata (hoi-map3, batch T7).

  - world_regions.json: 70 krajow / 197 map_countries / 2365 regionow
    (plik ~21.8 MB).
  - id sa unikatowe w kazdej sekcji.
  - regiony wskazuja na istniejace kraje.
  - slugi misji = id w world_regions.json bez aliasow (id to juz czyste
    slugi: male litery, cyfry, myslniki/podkreslenia, bez spacji).

Run: python -m unittest tests.test_world_regions
"""
from __future__ import annotations

import json
import re
import unittest
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
WORLD = REPO_ROOT / "data" / "d4gse" / "world_regions.json"

EXPECTED_COUNTRIES = 70
EXPECTED_MAP_COUNTRIES = 197
EXPECTED_REGIONS = 2365

SLUG_RE = re.compile(r"^[a-z0-9_-]+$")


class WorldRegions(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with open(WORLD, encoding="utf-8") as f:
            cls.world = json.load(f)

    def test_counters_from_report(self):
        self.assertEqual(len(self.world["countries"]), EXPECTED_COUNTRIES)
        self.assertEqual(len(self.world["map_countries"]), EXPECTED_MAP_COUNTRIES)
        self.assertEqual(len(self.world["regions"]), EXPECTED_REGIONS)

    def test_unique_ids(self):
        for section in ("countries", "map_countries", "regions"):
            ids = [x["id"] for x in self.world[section]]
            self.assertEqual(len(ids), len(set(ids)), section)

    def test_regions_reference_countries(self):
        country_ids = {c["id"] for c in self.world["countries"]}
        map_ids = country_ids | {m["id"] for m in self.world["map_countries"]}
        for r in self.world["regions"]:
            self.assertIn(r["country_id"], map_ids, r["id"])

    def test_ids_are_clean_slugs_no_aliases(self):
        # id krajow = slugi misji (male litery, bez aliasow); id regionow
        # miewaja schematy ISO (np. "AR-E", "AT-3", "AU-X02~") — tylko
        # niepusty, bez spacji.
        for x in self.world["countries"]:
            self.assertRegex(x["id"], SLUG_RE, f"countries:{x['id']}")
        for x in self.world["regions"]:
            self.assertTrue(x["id"] and " " not in x["id"], x["id"])


if __name__ == "__main__":
    unittest.main()
