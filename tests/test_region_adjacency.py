# REKONSTRUKCJA z raportu 2026-12-07-1927-integru-en1-adjacency.md
# (oryginalny plik testowy utracony w churnie; 5 bramek G-EN1 odtworzonych
# z raportu — dane zweryfikowane w zywo z region_adjacency.json).
"""EN1 — dane sasiedztwa regionow (gate G-EN1, 5 bramek).

  1. loader/parse: plik parsuje sie jako JSON, ma edges i edge_types.
  2. coverage: kazdy koniec krawedzi jest id istniejacego regionu
     w world_regions.json.
  3. symetria: brak duplikatow (a,b) w obu porzadkach.
  4. multiplier: typ kazdej krawedzi wystepuje w edge_types;
     land=1.0, sea=0.5.
  5. graceful missing + idempotentny re-load.

Run: python -m unittest tests.test_region_adjacency
"""
from __future__ import annotations

import json
import unittest
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
D4GSE = REPO_ROOT / "data" / "d4gse"
ADJ = D4GSE / "region_adjacency.json"
WORLD = D4GSE / "world_regions.json"

EXPECTED_MULTIPLIERS = {"land": 1.0, "sea": 0.5}


def load_adjacency(path=ADJ):
    """Minimalny loader (odtworzony; pelny loader siedzial w utraconym kodzie):
    zwraca dict danych albo None, gdy pliku brak (graceful missing)."""
    if not path.is_file():
        return None
    with open(path, encoding="utf-8") as f:
        return json.load(f)


class RegionAdjacency(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.data = load_adjacency()
        with open(WORLD, encoding="utf-8") as f:
            cls.world = json.load(f)

    def test_loader_parse(self):
        self.assertIsNotNone(self.data)
        self.assertIsInstance(self.data["edges"], list)
        self.assertGreater(len(self.data["edges"]), 0)
        self.assertIsInstance(self.data["edge_types"], dict)
        for e in self.data["edges"]:
            self.assertIn("a", e)
            self.assertIn("b", e)
            self.assertIn("t", e)
            self.assertIsInstance(e.get("gap_km"), (int, float))

    def test_coverage_edges_reference_world_regions(self):
        region_ids = {r["id"] for r in self.world["regions"]}
        for e in self.data["edges"]:
            self.assertIn(e["a"], region_ids, e)
            self.assertIn(e["b"], region_ids, e)

    def test_symmetry_no_reverse_duplicates(self):
        seen = set()
        for e in self.data["edges"]:
            key = frozenset((e["a"], e["b"]))
            self.assertNotIn(key, seen, e)
            seen.add(key)

    def test_edge_types_and_multipliers(self):
        edge_types = self.data["edge_types"]
        for t, spec in edge_types.items():
            self.assertAlmostEqual(
                spec["front_multiplier"], EXPECTED_MULTIPLIERS[t], t
            )
        for e in self.data["edges"]:
            self.assertIn(e["t"], edge_types, e)

    def test_graceful_missing_and_idempotent_reload(self):
        self.assertIsNone(load_adjacency(REPO_ROOT / "data" / "d4gse" / "no_such.json"))
        first = load_adjacency()
        second = load_adjacency()
        self.assertEqual(first, second)


if __name__ == "__main__":
    unittest.main()
