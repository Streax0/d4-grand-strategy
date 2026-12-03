"""
tests/test_confidence.py
Unit tests for confidence votes, no-confidence motions, and coalition stability in src/parliament/confidence.py.
"""

import unittest
from src.parliament.models import (
    Bill,
    MP,
    ParliamentState,
    Party,
    PartyStatus,
    Whip,
    WhipLevel,
)
from src.parliament.confidence import (
    create_government_confidence_vote,
    create_no_confidence_motion,
    evaluate_coalition_stability,
    evaluate_confidence,
)


class TestConfidenceMechanics(unittest.TestCase):
    """Test suite for government confidence procedures and stability metrics."""

    def test_no_confidence_motion_success(self):
        """Test a successful motion of no confidence bringing down a minority government."""
        # Minority government: 40 seats vs Opposition: 60 seats
        p_gov = Party(
            party_id="gov",
            name="Minority Lead",
            status=PartyStatus.GOVERNMENT_LEAD,
            seats=40,
            whip=Whip(whip_level=WhipLevel.THREE_LINE),
        )
        p_opp = Party(
            party_id="opp",
            name="United Opposition",
            status=PartyStatus.OPPOSITION,
            seats=60,
            whip=Whip(whip_level=WhipLevel.THREE_LINE),
        )

        mps = []
        for i in range(40):
            mps.append(MP(mp_id=f"G_{i}", name=f"Gov MP {i}", party_id="gov", loyalty=0.9))
        for i in range(60):
            mps.append(MP(mp_id=f"O_{i}", name=f"Opp MP {i}", party_id="opp", loyalty=0.9))

        state = ParliamentState(
            total_seats=100,
            parties={"gov": p_gov, "opp": p_opp},
            mps=mps,
            governing_coalition=["gov"],
        )

        motion = create_no_confidence_motion(sponsor_party_id="opp")
        retained, crisis_msg, result = evaluate_confidence(motion, state)

        self.assertFalse(retained)
        self.assertTrue(result.passed)
        self.assertTrue(result.government_collapsed)
        self.assertIsNotNone(crisis_msg)
        self.assertIn("fallen", crisis_msg.lower())
        self.assertEqual(result.for_votes, 60)
        self.assertEqual(result.against_votes, 40)

    def test_no_confidence_motion_defeated(self):
        """Test a majority government defeating an opposition motion of no confidence."""
        p_gov = Party(
            party_id="gov",
            name="Majority Lead",
            status=PartyStatus.GOVERNMENT_LEAD,
            seats=60,
            whip=Whip(whip_level=WhipLevel.THREE_LINE),
        )
        p_opp = Party(
            party_id="opp",
            name="Opposition",
            status=PartyStatus.OPPOSITION,
            seats=40,
            whip=Whip(whip_level=WhipLevel.THREE_LINE),
        )

        mps = []
        for i in range(60):
            mps.append(MP(mp_id=f"G_{i}", name=f"Gov MP {i}", party_id="gov", loyalty=0.9))
        for i in range(40):
            mps.append(MP(mp_id=f"O_{i}", name=f"Opp MP {i}", party_id="opp", loyalty=0.9))

        state = ParliamentState(
            total_seats=100,
            parties={"gov": p_gov, "opp": p_opp},
            mps=mps,
            governing_coalition=["gov"],
        )

        motion = create_no_confidence_motion(sponsor_party_id="opp")
        retained, crisis_msg, result = evaluate_confidence(motion, state)

        self.assertTrue(retained)
        self.assertFalse(result.passed)
        self.assertFalse(result.government_collapsed)
        self.assertIsNone(crisis_msg)
        self.assertEqual(result.for_votes, 40)
        self.assertEqual(result.against_votes, 60)

    def test_affirmative_confidence_vote_failure(self):
        """Test a government failing its own affirmative confidence vote."""
        p_gov = Party(
            party_id="gov",
            name="Failing Gov",
            status=PartyStatus.GOVERNMENT_LEAD,
            seats=45,
            whip=Whip(whip_level=WhipLevel.THREE_LINE),
        )
        p_opp = Party(
            party_id="opp",
            name="Opposition",
            status=PartyStatus.OPPOSITION,
            seats=55,
            whip=Whip(whip_level=WhipLevel.THREE_LINE),
        )

        mps = []
        for i in range(45):
            mps.append(MP(mp_id=f"G_{i}", name=f"Gov MP {i}", party_id="gov", loyalty=0.9))
        for i in range(55):
            mps.append(MP(mp_id=f"O_{i}", name=f"Opp MP {i}", party_id="opp", loyalty=0.9))

        state = ParliamentState(
            total_seats=100,
            parties={"gov": p_gov, "opp": p_opp},
            mps=mps,
            governing_coalition=["gov"],
        )

        vote = create_government_confidence_vote(sponsor_party_id="gov")
        retained, crisis_msg, result = evaluate_confidence(vote, state)

        self.assertFalse(retained)
        self.assertFalse(result.passed)
        self.assertTrue(result.government_collapsed)
        self.assertIn("failed", crisis_msg.lower())

    def test_coalition_stability_assessment(self):
        """Test calculation of coalition stability score and risk factor detection."""
        p1 = Party(
            party_id="p1",
            name="Party 1",
            status=PartyStatus.GOVERNMENT_LEAD,
            seats=40,
            base_ideology={"Socialism": 0.8, "Nationalism": -0.5},
        )
        p2 = Party(
            party_id="p2",
            name="Party 2",
            status=PartyStatus.COALITION_PARTNER,
            seats=15,
            # Severe ideological divergence with lead partner
            base_ideology={"Socialism": -0.8, "Nationalism": 0.9},
        )
        p3 = Party(party_id="p3", name="Party 3", status=PartyStatus.OPPOSITION, seats=45)

        state = ParliamentState(
            total_seats=100,
            parties={"p1": p1, "p2": p2, "p3": p3},
            mps=[],
            governing_coalition=["p1", "p2"],
        )

        stability = evaluate_coalition_stability(state)
        self.assertEqual(stability["government_seats"], 55)
        self.assertEqual(stability["majority_margin"], 5)
        self.assertFalse(stability["is_minority"])
        # Ideological tension should be flagged
        self.assertTrue(len(stability["friction_notes"]) > 0)
        self.assertTrue(0.0 <= stability["stability_score"] <= 100.0)


if __name__ == "__main__":
    unittest.main()
