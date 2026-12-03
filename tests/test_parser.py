"""
tests/test_parser.py
Unit tests for XML sanitization, parsing of Democracy 4 autosave.xml quirks,
and ParliamentState synthesis in src/companion/parser.py.
"""

import unittest
from pathlib import Path
from src.companion.parser import AutosaveParser, GameState, PartyData, VoterData


class TestAutosaveParser(unittest.TestCase):
    """Test suite for parsing Democracy 4 savegame files and handling format quirks."""

    def test_sanitize_xml_multi_root_and_numeric_tags(self):
        """Verify that malformed D4 XML (numeric tags, trailing </xml>, missing root) is sanitized."""
        raw_d4_xml = """
        <header>
            <version>1.67</version>
        </header>
        <policies>
            <0>
                <name>ArmedPolice</name>
                <val>0.400000</val>
                <targ>0.600000</targ>
            </0>
            <1>
                <name>CarbonTax</name>
                <val>0.200000</val>
                <targ>0.200000</targ>
            </1>
        </policies>
        </xml>
        """
        sanitized = AutosaveParser.sanitize_xml(raw_d4_xml)
        self.assertTrue(sanitized.startswith("<root>"))
        self.assertTrue(sanitized.endswith("</root>"))
        self.assertNotIn("</xml>", sanitized)
        # Check that numeric tags became <elem_0>
        self.assertIn("<elem_0>", sanitized)
        self.assertIn("</elem_0>", sanitized)
        self.assertIn("<elem_1>", sanitized)

    def test_parse_string_extracts_state(self):
        """Test extraction of policies, parties, and political capital from XML text."""
        xml_sample = """
        <mission>
            <name>United Kingdom</name>
        </mission>
        <politicalcapital>
            <points>28.500000</points>
            <max>50.000000</max>
        </politicalcapital>
        <election>
            <currentterm>2</currentterm>
            <turns_since_election>4</turns_since_election>
            <coalition>1</coalition>
            <system>PR</system>
        </election>
        <parties>
            <party>
                <guiname>The Defenders Of The Faith</guiname>
                <status>0</status>
                <type>0</type>
                <memberslastturn>210</memberslastturn>
                <color_r>0.200000</color_r>
                <color_g>0.400000</color_g>
                <color_b>0.800000</color_b>
            </party>
            <party>
                <guiname>The Opposition Alliance</guiname>
                <status>2</status>
                <type>0</type>
                <memberslastturn>150</memberslastturn>
                <color_r>0.800000</color_r>
                <color_g>0.200000</color_g>
                <color_b>0.200000</color_b>
            </party>
        </parties>
        <policies>
            <policy>
                <name>ArmedPolice</name>
                <val>0.400000</val>
                <targ>0.700000</targ>
                <imp>0.500000</imp>
                <activehistory>0</activehistory>
            </policy>
        </policies>
        </xml>
        """
        state = AutosaveParser.parse_string(xml_sample)
        self.assertEqual(state.mission_name, "United Kingdom")
        self.assertEqual(state.political_capital, 28)
        self.assertEqual(state.max_political_capital, 50)
        self.assertEqual(state.election.current_term, 2)
        self.assertEqual(state.election.system, "PR")
        self.assertEqual(len(state.parties), 2)
        self.assertEqual(len(state.policies), 1)

        policy = state.policies["ArmedPolice"]
        self.assertAlmostEqual(policy.val, 0.40)
        self.assertAlmostEqual(policy.targ, 0.70)
        self.assertTrue(policy.has_pending_proposal)

    def test_mock_state_generation(self):
        """Test standalone synthetic GameState generation."""
        mock_state = AutosaveParser.generate_mock_state("Republic of Test")
        self.assertEqual(mock_state.mission_name, "Republic of Test")
        self.assertEqual(len(mock_state.parties), 3)
        self.assertEqual(len(mock_state.voters), 2000)
        self.assertEqual(len(mock_state.ministers), 5)
        self.assertTrue(len(mock_state.policies) > 0)

    def test_parse_voter_group_affinities_from_game_save(self):
        xml_sample = """
        <parties><party><guiname>Live Social Party</guiname><status>0</status><type>7</type>
        <memberslastturn>10</memberslastturn></party></parties>
        <voters><voter><lastvote>0</lastvote><party>Live Social Party</party><loy>0.7</loy>
        <insocial>0.8</insocial><inliberal>0.4</inliberal><inincome>0.6</inincome>
        <innates>0 = 0.75,2 = -0.50,19 = 0.25,20 = 1.0,</innates>
        </voter></voters>
        </xml>
        """
        state = AutosaveParser.parse_string(xml_sample)
        voter = state.voters[0]
        names = AutosaveParser.voter_group_names()
        self.assertEqual(voter.group_affinities[names[0]], 0.75)
        self.assertEqual(voter.group_affinities[names[2]], -0.5)
        self.assertNotIn("_All_", voter.group_affinities)

    def test_parliament_party_profiles_come_from_voter_sample(self):
        game = GameState()
        game.election.system = "FPTP"
        game.parties = [
            PartyData("green_party", "The Green Party", 0, 0, color_rgb=(12, 180, 90)),
            PartyData("justice_party", "Justice Alliance", 2, 1, color_rgb=(240, 60, 20)),
        ]
        game.current_poll_votes = {"The Green Party": 99, "Justice Alliance": 1}
        game.voters = [
            VoterData("0", 0.8, 0.9, 0.2, 0.3, "The Green Party", {"Socialist": 0.8, "Young": 0.5}),
            VoterData("0", 0.6, 0.7, 0.4, 0.5, "The Green Party", {"Socialist": 0.6, "Young": 0.3}),
            VoterData("1", 0.9, 0.2, 0.9, 0.8, "Justice Alliance", {"Capitalist": 0.9, "Patriot": 0.8}),
        ]

        parliament = AutosaveParser.to_parliament_state(game, total_seats=20)
        green = parliament.parties["green_party"]
        justice = parliament.parties["justice_party"]
        self.assertEqual(green.color_rgb, (12, 180, 90))
        self.assertEqual(green.profile_sample_size, 2)
        self.assertAlmostEqual(green.base_ideology["Socialism"], 0.6)
        self.assertAlmostEqual(green.voter_group_affinity["Socialist"], 0.7)
        self.assertEqual(green.target_voter_groups[0], "Socialist")
        self.assertEqual(justice.profile_sample_size, 1)
        self.assertGreater(justice.base_ideology["FiscalConservatism"], 0.0)
        self.assertIn("justice_party", parliament.parties)  # Kept even with zero seats.
        self.assertEqual(justice.seats, 0)

    def test_to_parliament_state_synthesis(self):
        """Verify synthesis of ParliamentState from GameState."""
        mock_state = AutosaveParser.generate_mock_state()
        p_state = AutosaveParser.to_parliament_state(mock_state, total_seats=100)

        self.assertEqual(p_state.total_seats, 100)
        self.assertEqual(len(p_state.mps), 100)
        self.assertTrue(len(p_state.parties) >= 2)
        self.assertEqual(sum(p.seats for p in p_state.parties.values()), 100)

        # Check ministerial appointments
        ministers = [mp for mp in p_state.mps if mp.is_minister]
        self.assertTrue(len(ministers) > 0)
        for m in ministers:
            self.assertIsNotNone(m.portfolio)

    def test_parse_live_savegame_if_present(self):
        """Optionally verify against actual Democracy 4 installation file if accessible."""
        candidate_paths = [
            Path.home() / "OneDrive" / "Dokumenty" / "My Games" / "Democracy4" / "savegames" / "autosave.xml",
            Path.home() / "Documents" / "My Games" / "Democracy4" / "savegames" / "autosave.xml",
        ]
        found = next((p for p in candidate_paths if p.exists()), None)
        if found:
            state = AutosaveParser.parse_file(found)
            self.assertTrue(len(state.policies) > 100)
            self.assertTrue(len(state.parties) >= 2)
            self.assertTrue(len(state.voters) >= 1000)


if __name__ == "__main__":
    unittest.main()
