"""
tests/test_voting.py
Unit tests for deterministic voting utility, majority rules, quorum verification,
and collective cabinet responsibility in src/parliament/voting.py.
"""

import unittest
from src.parliament.models import (
    Bill,
    Faction,
    MajorityRule,
    MP,
    Party,
    PartyStatus,
    VoteChoice,
    Whip,
    WhipLevel,
)
from src.parliament.voting import (
    calculate_mp_utility,
    calculate_vote,
    evaluate_majority,
)


class TestVotingEngine(unittest.TestCase):
    """Test suite for deterministic legislative division and ministerial resignations."""

    def setUp(self):
        self.whip_strict = Whip(whip_level=WhipLevel.THREE_LINE, whip_authority=0.90)
        self.whip_free = Whip(whip_level=WhipLevel.ONE_LINE, whip_authority=0.0)

        self.party_gov = Party(
            party_id="gov",
            name="Government Party",
            status=PartyStatus.GOVERNMENT_LEAD,
            seats=10,
            base_ideology={"Socialism": 0.6, "Liberalism": 0.4},
            whip=self.whip_strict,
        )
        self.party_opp = Party(
            party_id="opp",
            name="Opposition Party",
            status=PartyStatus.OPPOSITION,
            seats=10,
            base_ideology={"Socialism": -0.6, "FiscalConservatism": 0.7},
            whip=self.whip_strict,
        )

    def test_evaluate_majority_rules(self):
        """Verify all four majority rule thresholds."""
        # Simple majority: FOR > AGAINST (abstentions ignored)
        self.assertTrue(evaluate_majority(MajorityRule.SIMPLE, for_votes=10, against_votes=9, total_seats=30))
        self.assertFalse(evaluate_majority(MajorityRule.SIMPLE, for_votes=10, against_votes=10, total_seats=30))

        # Absolute majority: FOR > total_seats // 2
        # For 100 seats, needs > 50 (i.e. at least 51)
        self.assertTrue(evaluate_majority(MajorityRule.ABSOLUTE, for_votes=51, against_votes=20, total_seats=100))
        self.assertFalse(evaluate_majority(MajorityRule.ABSOLUTE, for_votes=50, against_votes=10, total_seats=100))

        # Two-Thirds majority: FOR >= ceil(2/3 * (FOR + AGAINST))
        # Total votes cast: 60 -> ceil(40.0) = 40
        self.assertTrue(evaluate_majority(MajorityRule.TWO_THIRDS, for_votes=40, against_votes=20, total_seats=100))
        self.assertFalse(evaluate_majority(MajorityRule.TWO_THIRDS, for_votes=39, against_votes=21, total_seats=100))

        # Three-Fifths majority: FOR >= ceil(3/5 * (FOR + AGAINST))
        # Total cast: 50 -> ceil(30.0) = 30
        self.assertTrue(evaluate_majority(MajorityRule.THREE_FIFTHS, for_votes=30, against_votes=20, total_seats=100))
        self.assertFalse(evaluate_majority(MajorityRule.THREE_FIFTHS, for_votes=29, against_votes=21, total_seats=100))

    def test_quorum_failure(self):
        """Verify that insufficient attendance voids a division."""
        bill = Bill(bill_id="B1", title="Routine Measure", sponsor_party_id="gov")
        # 10 MPs total, but only 3 cast votes (30% < 50% quorum threshold)
        mps = [
            MP(mp_id=f"MP_{i}", name=f"MP {i}", party_id="gov")
            for i in range(3)
        ]
        parties = {"gov": self.party_gov}
        # Explicit total_seats in parties is 10
        self.party_gov.seats = 10

        result = calculate_vote(bill, mps=mps, parties=parties, quorum_threshold=0.50)
        self.assertFalse(result.quorum_met)
        self.assertFalse(result.passed)
        self.assertIn("quorum", result.message.lower())

    def test_free_vote_conscience(self):
        """Verify that MPs vote by personal ideology and not whip on a ONE_LINE vote."""
        self.party_gov.whip.whip_level = WhipLevel.ONE_LINE

        # MP1 is progressive, MP2 is conservative
        mp_prog = MP(
            mp_id="MP1", name="Progressive MP", party_id="gov",
            ideology_vector={"Liberalism": 0.8}
        )
        mp_cons = MP(
            mp_id="MP2", name="Conservative MP", party_id="gov",
            ideology_vector={"Liberalism": -0.8}
        )

        bill = Bill(
            bill_id="B_LIB",
            title="Civil Liberties Act",
            ideological_direction={"Liberalism": 0.7},
            sponsor_party_id="gov",
        )

        u1 = calculate_mp_utility(mp_prog, bill, self.party_gov)
        u2 = calculate_mp_utility(mp_cons, bill, self.party_gov)

        self.assertTrue(u1 > 0.10)
        self.assertTrue(u2 < -0.10)

        result = calculate_vote(bill, mps=[mp_prog, mp_cons], parties={"gov": self.party_gov})
        self.assertEqual(result.for_votes, 1)
        self.assertEqual(result.against_votes, 1)

    def test_collective_cabinet_responsibility(self):
        """Verify that a cabinet minister who votes against a government bill resigns."""
        # Hardline dissident minister who fiercely opposes the government's bill
        minister = MP(
            mp_id="MIN1",
            name="Sir Reginald Vance",
            party_id="gov",
            is_minister=True,
            portfolio="HOME_SECRETARY",
            loyalty=0.10,  # Extremely low loyalty
            ideology_vector={"Socialism": -0.9, "FiscalConservatism": 0.9},
        )
        # Moderate loyal backbencher
        backbencher = MP(
            mp_id="MP2",
            name="Alice Smith",
            party_id="gov",
            is_minister=False,
            loyalty=0.90,
            ideology_vector={"Socialism": 0.6},
        )

        # Faction for the dissident minister
        hawkish_faction = Faction(
            faction_id="f_hawk",
            party_id="gov",
            name="Fiscal Hawks",
            ideological_focus={"Socialism": -1.0, "FiscalConservatism": 1.0},
            rebellion_propensity=0.95,
        )
        minister.faction_id = "f_hawk"
        self.party_gov.factions = [hawkish_faction]

        # Bill: Large socialist spending expansion sponsored by the government
        socialist_bill = Bill(
            bill_id="B_EXPAND",
            title="Massive Welfare Expansion Act",
            department="WELFARE",
            ideological_direction={"Socialism": 1.0, "FiscalConservatism": -1.0},
            sponsor_party_id="gov",
        )

        result = calculate_vote(
            bill=socialist_bill,
            mps=[minister, backbencher],
            parties={"gov": self.party_gov},
        )

        # The minister should rebel against the socialist bill
        self.assertEqual(len(result.minister_resignations), 1)
        self.assertIn("Sir Reginald Vance", result.minister_resignations[0])
        self.assertIn("HOME_SECRETARY", result.minister_resignations[0])

        min_record = next(r for r in result.records if r.mp_id == "MIN1")
        self.assertTrue(min_record.resigned_minister)
        self.assertEqual(min_record.choice, VoteChoice.AGAINST)


if __name__ == "__main__":
    unittest.main()
