# REKONSTRUKCJA (2026-12-09): odtworzone z history vappi (captured work steps).
# Testy dla systemu voter feedback.
"""test_voter_feedback.py — weryfikacja systemu feedbacku wyborców."""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
UI_PATH = ROOT / "src" / "native_d4gse" / "d4gse_ui.hpp"


class VoterFeedbackSystem(unittest.TestCase):
    """Testy systemu feedbacku wyborców."""

    @classmethod
    def setUpClass(cls):
        with open(UI_PATH, encoding="utf-8") as f:
            cls.src = f.read()

    def test_voter_impact_present(self):
        """Wplyw na wyborcow jest renderowany."""
        self.assertIn("voter_impact", self.src,
                      "brak voter_impact")

    def test_pledge_status_texts(self):
        """Statusy obietnic istnieja w kodzie."""
        # Sprawdzamy obecnosc statusow (w formie unicode escape \u0141 = ł)
        self.assertIn("SPE\\u0141NIONA", self.src,
                      "brak statusu SPELNIONA")
        self.assertIn("Z\\u0141AMANA", self.src,
                      "brak statusu ZLAMANA")
        self.assertIn("OCZEKUJE", self.src,
                      "brak statusu OCZEKUJE")

    def test_pledge_color_mapping(self):
        """Kolory statusow obietnic sa zmapowane."""
        self.assertTrue(
            "c_green" in self.src and "c_red" in self.src and "c_muted" in self.src,
            "brak kolorow statusow"
        )

    def test_impact_buffer_formatting(self):
        """Bufor impaktu formatowany z ++ i kolorem."""
        self.assertIn("%+.2f", self.src,
                      "brak formatowania impaktu %+.2f")


if __name__ == "__main__":
    unittest.main()
