"""Walidacja danych fali modu (focus tree, dilemmas, events, native data).

REKREACJA po stracie plikow roboczych (OneDrive loss + recovery e67991d);
schematy sprawdzone na zywo (requires jako {kind,value}, neuron_deltas jako
{neuron,delta}, sloty unikalne per (path_id, level, row)).
"""
from __future__ import annotations

import csv
import json
import unittest
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
GAME_DATA = Path(r"C:\Program Files (x86)\Steam\steamapps\common\Democracy 4"
                r"\data\simulation")

FOCUS_TREE = REPO_ROOT / "data" / "d4gse" / "focus_tree.json"
TRANS_DIR = REPO_ROOT / "translations"

MAX_NEURON_DELTAS = 2
MAX_DELTA_ABS = 0.04
MAX_LEVEL = 15
MAX_ROWS = 1
MIN_COST_PC = 3
MAX_COST_PC = 6
MAX_DURATION = 240
KNOWN_REQ_KINDS = {"legitimacy", "stability", "relations", "node"}


def load_focus_tree():
    return json.loads(FOCUS_TREE.read_text(encoding="utf-8"))


def engine_targets():
    """Zbior poprawnych targetow z danych gry (simulation.csv + situations.csv)."""
    targets = set()
    for name in ("simulation.csv", "situations.csv"):
        p = GAME_DATA / name
        if not p.is_file():
            continue
        with p.open(encoding="utf-8-sig", errors="ignore", newline="") as fh:
            for row in csv.reader(fh):
                # format gry: `#,<SimValueName>,...` — nazwa w 2. kolumnie
                if len(row) >= 2 and row[0].strip() == "#":
                    targets.add(row[1].strip().lower())
    return targets


class TestFocusTreeEngineLimits(unittest.TestCase):
    """Limity narzucone przez silnik modu (bez crashy przy wczytywaniu)."""

    @classmethod
    def setUpClass(cls):
        cls.tree = load_focus_tree()

    def test_structure(self):
        self.assertIn("nodes", self.tree)
        self.assertIsInstance(self.tree["nodes"], list)
        self.assertGreaterEqual(len(self.tree["nodes"]), 50)

    def test_ids_unique(self):
        ids = [n["id"] for n in self.tree["nodes"]]
        self.assertEqual(len(ids), len(set(ids)))

    def test_neuron_deltas_limit_and_magnitude(self):
        for n in self.tree["nodes"]:
            deltas = n.get("neuron_deltas", [])
            self.assertLessEqual(len(deltas), MAX_NEURON_DELTAS,
                                 f"{n['id']}: >{MAX_NEURON_DELTAS} deltas")
            for d in deltas:
                self.assertIn("neuron", d, n["id"])
                self.assertIn("delta", d, n["id"])
                self.assertLessEqual(abs(d["delta"]), MAX_DELTA_ABS,
                                     f"{n['id']}: |delta|>{MAX_DELTA_ABS}")

    def test_level_rows_cost_duration(self):
        for n in self.tree["nodes"]:
            self.assertLessEqual(n.get("level", 0), MAX_LEVEL, n["id"])
            self.assertLessEqual(n.get("row", 0), MAX_ROWS, n["id"])
            self.assertGreaterEqual(n.get("cost_pc", 0), MIN_COST_PC, n["id"])
            self.assertLessEqual(n.get("cost_pc", 0), MAX_COST_PC, n["id"])
            self.assertLessEqual(n.get("duration_turns", 0), MAX_DURATION,
                                 n["id"])

    def test_no_dead_value_with_node_kind(self):
        for n in self.tree["nodes"]:
            if n.get("kind") == "node":
                self.assertNotIn("value", n, n["id"])

    def test_requires_known_kinds(self):
        for n in self.tree["nodes"]:
            for r in n.get("requires", []):
                self.assertIn(r.get("kind"), KNOWN_REQ_KINDS,
                              f"{n['id']}: unknown kind {r.get('kind')}")

    def test_node_requires_reference_existing_nodes(self):
        """Regresja z balansu sensi F-G: req(node=0,node=0)."""
        ids = {n["id"] for n in self.tree["nodes"]}
        for n in self.tree["nodes"]:
            node_reqs = [r.get("node") for r in n.get("requires", [])
                         if r.get("kind") == "node"]
            self.assertEqual(len(node_reqs), len(set(node_reqs)), n["id"])
            for r in node_reqs:
                self.assertIn(r, ids, f"{n['id']}: requires missing node {r}")
                self.assertNotEqual(r, n["id"], f"{n['id']}: self-requirement")

    def test_slots_unique_per_path_level_row(self):
        seen = {}
        for n in self.tree["nodes"]:
            key = (n.get("path_id"), n.get("level", 0), n.get("row", 0))
            self.assertNotIn(key, seen,
                             f"slot collision {key}: {seen.get(key)} vs {n['id']}")
            seen[key] = n["id"]


class TestFocusTreeTargets(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tree = load_focus_tree()
        cls.targets = engine_targets()

    @unittest.skipUnless(GAME_DATA.is_dir(), "game data dir not found")
    def test_neuron_targets_exist_in_game_data(self):
        missing = []
        for n in self.tree["nodes"]:
            for d in n.get("neuron_deltas", []):
                if d.get("neuron", "").strip().lower() not in self.targets:
                    missing.append((n["id"], d.get("neuron")))
        self.assertFalse(missing, f"targets not in game data: {missing[:10]}")


class TestTranslationsWave(unittest.TestCase):
    """EN/PL pary CSV fali modu (dylematy, zdarzenia): format #,ID,Tytul,Opis."""

    @classmethod
    def setUpClass(cls):
        cls.tables = {}
        for lang in ("English", "Polish"):
            for name in ("dilemmas.csv", "events.csv"):
                p = TRANS_DIR / lang / name
                if p.is_file():
                    cls.tables[(lang, name)] = _read_id_csv(p)

    def test_en_and_pl_present_for_dilemmas_and_events(self):
        for name in ("dilemmas.csv", "events.csv"):
            self.assertIn(("English", name), self.tables, name)
            self.assertIn(("Polish", name), self.tables, name)

    def test_ids_unique_per_file(self):
        for key, rows in self.tables.items():
            ids = [r[0] for r in rows]
            self.assertEqual(len(ids), len(set(ids)), str(key))

    def test_pl_ids_subset_of_en(self):
        for name in ("dilemmas.csv", "events.csv"):
            en = {r[0] for r in self.tables[("English", name)]}
            pl = {r[0] for r in self.tables[("Polish", name)]}
            extra = pl - en
            self.assertFalse(extra, f"{name}: PL ids not in EN: {sorted(extra)[:5]}")

    def test_no_empty_fields(self):
        for key, rows in self.tables.items():
            for r in rows:
                self.assertTrue(all(f.strip() for f in r), f"{key}: {r[0]}")

    def test_wave_content_present(self):
        en_dil = {r[0] for r in self.tables[("English", "dilemmas.csv")]}
        self.assertTrue(any("Dil_" in i for i in en_dil), "no Dil_* ids in EN")


def _read_id_csv(path):
    out = []
    with path.open(encoding="utf-8-sig", errors="ignore", newline="") as fh:
        for row in csv.reader(fh):
            if len(row) >= 2 and row[1].strip():
                out.append((row[1].strip(),))
    return out


if __name__ == "__main__":
    unittest.main()
