"""DANE-NAT — wartosci natywne wpisane w pliki gry z markerami ;D4GSE.

REKREACJA po stracie plikow roboczych (OneDrive loss + recovery e67991d);
marker w simconfig.txt ma format `;D4GSE:KEY` (13 linii wdrozonych),
campaign_focus_effects.txt zyje w <game>/data/d4gse/ (sciezka fixna silnika).
"""
from __future__ import annotations

import unittest
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
GAME_DIR = Path(r"C:\Program Files (x86)\Steam\steamapps\common\Democracy 4")
GAME_D4GSE = GAME_DIR / "data" / "d4gse"

EXPECTED_SIMCONFIG_MARKERS = 13
EXPECTED_CFE_ROWS = 8


def read_markers(path, marker):
    out = []
    if not path.is_file():
        return out
    for line in path.read_text(encoding="utf-8", errors="ignore").splitlines():
        if marker in line:
            out.append(line.strip())
    return out


class TestSimconfigNativeValues(unittest.TestCase):
    def test_game_simconfig_has_d4gse_markers(self):
        p = GAME_DIR / "data" / "simconfig.txt"
        self.assertTrue(p.is_file(), "game simconfig.txt missing")
        lines = read_markers(p, ";D4GSE:")
        self.assertGreaterEqual(len(lines), EXPECTED_SIMCONFIG_MARKERS,
                                f"expected >= {EXPECTED_SIMCONFIG_MARKERS} "
                                f"markers, got {len(lines)}")

    def test_each_marker_names_an_existing_key(self):
        """Marker `KEY = value ;D4GSE:KEY` — klucz z markera istnieje w pliku."""
        p = GAME_DIR / "data" / "simconfig.txt"
        text = p.read_text(encoding="utf-8", errors="ignore")
        keys = set()
        for line in text.splitlines():
            if ";D4GSE:" in line:
                key = line.split(";D4GSE:", 1)[1].strip()
                self.assertGreater(len(key), 0, line)
                self.assertIn(f"{key} =", line, line)
                keys.add(key)
        self.assertGreaterEqual(len(keys), EXPECTED_SIMCONFIG_MARKERS)

    def test_repo_simconfig_ini_exists(self):
        p = REPO_ROOT / "data" / "d4gse" / "simconfig_d4gse.ini"
        self.assertTrue(p.is_file())
        self.assertTrue(p.read_text(encoding="utf-8", errors="ignore").strip())


class TestCampaignFocusEffects(unittest.TestCase):
    def test_game_file_exists(self):
        p = GAME_D4GSE / "campaign_focus_effects.txt"
        self.assertTrue(p.is_file(),
                        "campaign_focus_effects.txt missing in game data/d4gse")

    def test_game_file_has_effects_rows(self):
        p = GAME_D4GSE / "campaign_focus_effects.txt"
        rows = _cfe_data_rows(p)
        self.assertGreaterEqual(len(rows), EXPECTED_CFE_ROWS,
                                f"expected >= {EXPECTED_CFE_ROWS} rows, "
                                f"got {len(rows)}")
        for r in rows:
            self.assertEqual(len(r), 2, f"row must be TARGET,Voter: {r}")

    def test_repo_copy_matches_game_rows(self):
        repo = _cfe_data_rows(REPO_ROOT / "data" / "d4gse"
                              / "campaign_focus_effects.txt")
        game = _cfe_data_rows(GAME_D4GSE / "campaign_focus_effects.txt")
        self.assertEqual(repo, game,
                         "repo and deployed campaign_focus_effects differ")


def _cfe_data_rows(path):
    if not path.is_file():
        return []
    out = []
    for line in path.read_text(encoding="utf-8", errors="ignore").splitlines():
        line = line.strip()
        if not line or line.startswith(";") or line.startswith("["):
            continue
        out.append([f.strip() for f in line.split(",")])
    return out


if __name__ == "__main__":
    unittest.main()
