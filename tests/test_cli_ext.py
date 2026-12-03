"""
tests/test_cli_ext.py
Unit tests for extended CLI subcommands: dashboard and negotiate.
"""

import io
import sys
import unittest
from unittest.mock import patch

from src.companion.cli import main


class TestCliExtensions(unittest.TestCase):
    """Test suite for new CLI subcommands: dashboard and negotiate."""

    def test_cli_negotiate_suggest(self):
        """CLI negotiate --mock --suggest prints AI deal advisor recommendations."""
        test_args = ["d4gse-parliament", "--mock", "negotiate", "--suggest"]
        stdout_capture = io.StringIO()

        with patch.object(sys, "argv", test_args):
            with patch("sys.stdout", stdout_capture):
                with self.assertRaises(SystemExit) as cm:
                    main()
                self.assertEqual(cm.exception.code, 0)

        output = stdout_capture.getvalue()
        self.assertIn("Democracy 4: GSE — Coalition Horse-Trading", output)
        self.assertIn("AI DEAL ADVISOR", output)

    def test_cli_negotiate_offer_deal(self):
        """CLI negotiate with specific target and concession executes horse-trading."""
        test_args = [
            "d4gse-parliament",
            "--mock",
            "negotiate",
            "--target", "social_democrats",
            "--target-type", "PARTY",
            "--type", "portfolio",
            "--cost", "15",
            "--value", "0.8",
        ]
        stdout_capture = io.StringIO()

        with patch.object(sys, "argv", test_args):
            with patch("sys.stdout", stdout_capture):
                with self.assertRaises(SystemExit) as cm:
                    main()
                self.assertEqual(cm.exception.code, 0)

        output = stdout_capture.getvalue()
        self.assertIn("Submitting offer to PARTY", output)
        self.assertIn("OFFER ACCEPTED", output)
        self.assertIn("UPDATED DIVISION OUTCOME", output)

    def test_cli_dashboard_headless(self):
        """CLI dashboard --mock --headless --no-browser initializes and exits cleanly."""
        test_args = [
            "d4gse-parliament",
            "--mock",
            "--headless",
            "dashboard",
            "--no-browser",
            "--port", "8995",
        ]
        stdout_capture = io.StringIO()

        with patch.object(sys, "argv", test_args):
            with patch("sys.stdout", stdout_capture):
                with self.assertRaises(SystemExit) as cm:
                    main()
                self.assertEqual(cm.exception.code, 0)

        output = stdout_capture.getvalue()
        self.assertIn("Live Parliament Web Dashboard running at", output)
        self.assertIn("Chamber Size: 460 seats", output)

    def test_cli_negotiate_by_faction_name(self):
        """CLI negotiate resolves human-readable faction names accurately."""
        test_args = [
            "d4gse-parliament",
            "--mock",
            "negotiate",
            "--target", "Skrzydło bardziej rynkowe",
            "--target-type", "FACTION",
            "--type", "spending",
            "--cost", "15",
            "--value", "0.7",
        ]
        stdout_capture = io.StringIO()

        with patch.object(sys, "argv", test_args):
            with patch("sys.stdout", stdout_capture):
                with self.assertRaises(SystemExit) as cm:
                    main()
                self.assertEqual(cm.exception.code, 0)

        output = stdout_capture.getvalue()
        self.assertIn("Submitting offer to FACTION", output)
        self.assertIn("OFFER ACCEPTED", output)

    def test_cli_negotiate_whip_relief(self):
        """CLI negotiate with whip relief executes concession without errors."""
        test_args = [
            "d4gse-parliament",
            "--mock",
            "negotiate",
            "--target", "social_democrats",
            "--target-type", "PARTY",
            "--type", "whip",
            "--cost", "10",
        ]
        stdout_capture = io.StringIO()

        with patch.object(sys, "argv", test_args):
            with patch("sys.stdout", stdout_capture):
                with self.assertRaises(SystemExit) as cm:
                    main()
                self.assertEqual(cm.exception.code, 0)

        output = stdout_capture.getvalue()
        self.assertIn("OFFER ACCEPTED", output)
        self.assertIn("relaxation of party whip pressure", output)


if __name__ == "__main__":
    unittest.main()
