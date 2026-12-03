"""
tests/test_parliament_overhaul_v2.py
Tests for:
1. Pure opposition initialization (only player status=0 starts in government).
2. Comprehensive party target groups, ideological labels, and descriptions.
3. Stable parliamentary seats across electoral terms (no intra-term seat drift).
4. Realistic government voting under standard 2-line whip (no artificial 100% lockstep).
5. Coalition pact formation and dissolution via API.
"""

import unittest
from unittest.mock import MagicMock
from src.companion.parser import AutosaveParser
from src.companion.dashboard.app import ParliamentDashboardServer
from src.parliament.models import (
    PartyStatus, WhipLevel, Bill, MajorityRule, VoteChoice
)
from src.parliament.voting import calculate_vote


class TestParliamentOverhaulV2(unittest.TestCase):
    """Test suite for user-requested parliament mechanics overhaul."""

    def test_only_player_starts_in_government(self):
        """In Democracy 4, status=0 is government lead, status=1 is main opposition.
        No opposition party should automatically enter governing coalition."""
        mock_state = AutosaveParser.generate_mock_state("Testland")
        # Ensure parties have status 0 (lead), 1 (opp), 2 (third party)
        mock_state.parties[0].status = 0
        mock_state.parties[1].status = 1
        mock_state.parties[2].status = 2

        p_state = AutosaveParser.to_parliament_state(mock_state, total_seats=460)

        # Only 1 party in governing coalition
        self.assertEqual(len(p_state.governing_coalition), 1)
        self.assertEqual(p_state.governing_coalition[0], mock_state.parties[0].party_id)

        # Other parties must be OPPOSITION
        self.assertEqual(p_state.parties[mock_state.parties[0].party_id].status, PartyStatus.GOVERNMENT_LEAD)
        self.assertEqual(p_state.parties[mock_state.parties[1].party_id].status, PartyStatus.OPPOSITION)
        self.assertEqual(p_state.parties[mock_state.parties[2].party_id].status, PartyStatus.OPPOSITION)

    def test_party_profiles_are_calculated_from_voters_not_names(self):
        """Profiles must follow each party's live voter sample, regardless of its name."""
        mock_state = AutosaveParser.generate_mock_state("Testland")
        original_names = {party.guiname: party.party_id for party in mock_state.parties}
        for voter in mock_state.voters:
            voter.preferred_party = original_names[voter.preferred_party]
        mock_state.current_poll_votes = {party.party_id: party.members_last_turn for party in mock_state.parties}
        for index, party in enumerate(mock_state.parties):
            party.guiname = f"Unrelated Label {index}"

        p_state = AutosaveParser.to_parliament_state(mock_state, total_seats=460)
        for source_party in mock_state.parties:
            party = p_state.parties[source_party.party_id]
            supporters = [voter for voter in mock_state.voters if voter.preferred_party == source_party.party_id]
            expected_socialism = sum(2.0 * voter.social - 1.0 for voter in supporters) / len(supporters)
            expected_groups = {
                name: sum(voter.group_affinities[name] for voter in supporters) / len(supporters)
                for name in supporters[0].group_affinities
            }
            self.assertEqual(party.profile_sample_size, len(supporters))
            self.assertAlmostEqual(party.base_ideology["Socialism"], expected_socialism, places=4)
            self.assertEqual(party.target_voter_groups[0], max(expected_groups, key=expected_groups.get))
            self.assertIn(str(len(supporters)), party.description)

    def test_government_voting_is_not_always_100_percent(self):
        """Under standard TWO_LINE whip, government MPs should not vote 100% in lockstep
        on a bill that conflicts with their faction or personal ideology."""
        mock_state = AutosaveParser.generate_mock_state("Testland")
        p_state = AutosaveParser.to_parliament_state(mock_state, total_seats=460)
        gov_party_id = p_state.governing_coalition[0]
        gov_party = p_state.parties[gov_party_id]

        # Ensure whip is TWO_LINE (standard government discipline)
        gov_party.whip.whip_level = WhipLevel.TWO_LINE

        # Propose a controversial bill that goes strongly against part of the party
        controversial_bill = Bill(
            bill_id="CONTROVERSIAL-REFORM",
            title="Controversial Deregulation and Fiscal Austerity Act",
            department="ECONOMY",
            sponsor_party_id=gov_party_id,
            ideological_direction={
                "FiscalConservatism": -0.85,
                "Socialism": -0.90,
                "LawAndOrder": -0.70,
            },
            voting_rule=MajorityRule.SIMPLE,
        )

        res = calculate_vote(
            bill=controversial_bill,
            mps=p_state.mps,
            parties=p_state.parties,
        )

        gov_breakdown = res.party_breakdown[gov_party_id]
        total_gov_mps = sum(gov_breakdown[c] for c in ("FOR", "AGAINST", "ABSTAIN"))

        # Government should NOT be 100% FOR
        # There should be abstentions or against votes from dissenting MPs or factions!
        self.assertLess(
            gov_breakdown["FOR"],
            total_gov_mps,
            f"Government MPs voted 100% in lockstep ({gov_breakdown['FOR']}/{total_gov_mps})!"
        )
        self.assertTrue(
            gov_breakdown["AGAINST"] > 0 or gov_breakdown["ABSTAIN"] > 0,
            "Expected at least one dissenter or abstention under 2-line whip on controversial bill!"
        )

    def test_coalition_pact_formation_and_dissolution(self):
        """Verify coalition pact formation with opposition party and subsequent dissolution."""
        mock_state = AutosaveParser.generate_mock_state("Testland")
        p_state = AutosaveParser.to_parliament_state(mock_state, total_seats=460)

        server = ParliamentDashboardServer(parliament_state=p_state)
        server.pc_balance = 50

        opp_id = next(pid for pid, p in p_state.parties.items() if p.status == PartyStatus.OPPOSITION)
        opp_seats = p_state.parties[opp_id].seats
        initial_gov_seats = p_state.government_seats

        # 1. Form coalition pact
        form_res = server.form_coalition_pact(opp_id)
        self.assertTrue(form_res["success"])
        self.assertEqual(server.pc_balance, 25)
        self.assertEqual(p_state.parties[opp_id].status, PartyStatus.COALITION_PARTNER)
        self.assertIn(opp_id, p_state.governing_coalition)
        self.assertEqual(p_state.government_seats, initial_gov_seats + opp_seats)

        # 2. Dissolve coalition pact
        break_res = server.dissolve_coalition_pact(opp_id)
        self.assertTrue(break_res["success"])
        self.assertEqual(p_state.parties[opp_id].status, PartyStatus.OPPOSITION)
        self.assertNotIn(opp_id, p_state.governing_coalition)
        self.assertEqual(p_state.government_seats, initial_gov_seats)

    def test_mp_ids_globally_unique_across_parties(self):
        """Verify that MP IDs are globally unique across all parties without collision,
        even when parties start with identical prefix words like 'The'."""
        mock_state = AutosaveParser.generate_mock_state("Testland")
        mock_state.parties[0].guiname = "The Future Democrats"
        mock_state.parties[0].party_id = "the_future_democrats"
        mock_state.parties[1].guiname = "The Labor League"
        mock_state.parties[1].party_id = "the_labor_league"
        mock_state.parties[2].guiname = "The Defenders of Faith"
        mock_state.parties[2].party_id = "the_defenders_of_faith"

        p_state = AutosaveParser.to_parliament_state(mock_state, total_seats=460)
        mp_ids = [m.mp_id for m in p_state.mps]
        self.assertEqual(len(mp_ids), 460)
        self.assertEqual(len(set(mp_ids)), 460, "Detected duplicate MP IDs across parties!")

    def test_opposition_differentiated_from_government(self):
        """Verify that opposition parties do not receive identical 0-vectors or duplicate
        ideologies matching the governing party."""
        mock_state = AutosaveParser.generate_mock_state("Testland")
        # Give two parties names that don't match any keyword to test fallback differentiation
        original_name_to_party = {party.guiname: party for party in mock_state.parties}
        mock_state.parties[0].guiname = "Alpha Civic Group"
        mock_state.parties[0].party_id = "alpha_civic"
        mock_state.parties[1].guiname = "Beta Citizen Alliance"
        mock_state.parties[1].party_id = "beta_alliance"
        for voter in mock_state.voters:
            source_party = original_name_to_party.get(voter.preferred_party)
            if source_party:
                voter.preferred_party = source_party.party_id
        mock_state.current_poll_votes = {party.party_id: party.members_last_turn for party in mock_state.parties}

        p_state = AutosaveParser.to_parliament_state(mock_state, total_seats=460)
        p_gov = p_state.parties["alpha_civic"]
        p_opp = p_state.parties["beta_alliance"]

        self.assertNotEqual(p_gov.description, p_opp.description)
        self.assertNotEqual(p_gov.base_ideology, p_opp.base_ideology)

    def test_hemicycle_coordinates_and_vote_overlay(self):
        """Verify that hemicycle seat coordinates contain exact vote results for all MPs without loss."""
        mock_state = AutosaveParser.generate_mock_state("Testland")
        p_state = AutosaveParser.to_parliament_state(mock_state, total_seats=460)
        server = ParliamentDashboardServer(parliament_state=p_state)

        bill = Bill(
            bill_id="TEST-BILL",
            title="Standard Test Reform",
            sponsor_party_id=p_state.governing_coalition[0],
            voting_rule=MajorityRule.SIMPLE,
        )
        server.bills = [bill]
        server.active_bill = bill

        res = server.execute_division(bill.bill_id)
        payload = server.get_full_state_payload()

        seats = payload["seats"]
        self.assertEqual(len(seats), 460)

        # Every single MP must have an assigned vote choice (FOR, AGAINST, or ABSTAIN)
        choices = [s["vote"]["choice"] for s in seats]
        self.assertNotIn("NONE", choices, "Detected seats with unmapped NONE vote choices!")
        self.assertEqual(len(choices), 460)

    def test_confidence_motion_voting_polarity(self):
        """Verify that governing party whips AGAINST no-confidence motions while opposition whips FOR."""
        mock_state = AutosaveParser.generate_mock_state("Testland")
        p_state = AutosaveParser.to_parliament_state(mock_state, total_seats=460)

        conf_bill = Bill(
            bill_id="CONFIDENCE-MOTION-OPP",
            title="Wniosek o wotum nieufności wobec rządu",
            is_confidence_motion=True,
            voting_rule=MajorityRule.ABSOLUTE,
        )

        res = calculate_vote(conf_bill, p_state.mps, p_state.parties)
        gov_id = p_state.governing_coalition[0]
        opp_id = next(pid for pid, p in p_state.parties.items() if p.status == PartyStatus.OPPOSITION)

        self.assertGreater(res.party_breakdown[gov_id]["AGAINST"], 0)
        self.assertEqual(res.party_breakdown[gov_id]["FOR"], 0)
        self.assertGreater(res.party_breakdown[opp_id]["FOR"], 0)


if __name__ == "__main__":
    unittest.main()
