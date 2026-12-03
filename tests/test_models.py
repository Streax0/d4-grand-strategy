"""
tests/test_models.py
Unit tests for core dataclasses, enums, serialization, and invariants in src/parliament/models.py.
"""

import unittest
from src.parliament.models import (
    Bill,
    ElectoralSystem,
    Faction,
    MajorityRule,
    MP,
    ParliamentState,
    Party,
    PartyStatus,
    RebellionRecord,
    SeatAllocation,
    VoteChoice,
    VoteRecord,
    VoteResult,
    Whip,
    WhipLevel,
)


class TestParliamentModels(unittest.TestCase):
    """Test suite for parliamentary data models and state invariants."""

    def test_enums(self):
        """Verify enum definitions and string representation."""
        self.assertEqual(ElectoralSystem.PR.value, "PR")
        self.assertEqual(ElectoralSystem.FPTP.value, "FPTP")
        self.assertEqual(PartyStatus.GOVERNMENT_LEAD.value, "GOVERNMENT_LEAD")
        self.assertEqual(PartyStatus.COALITION_PARTNER.value, "COALITION_PARTNER")
        self.assertEqual(WhipLevel.THREE_LINE.value, "THREE_LINE")
        self.assertEqual(MajorityRule.SIMPLE.value, "SIMPLE")
        self.assertEqual(VoteChoice.FOR.value, "FOR")

    def test_whip_pressure_calculation(self):
        """Verify whip pressure scaling based on whip levels and ministerial status."""
        whip_3 = Whip(whip_level=WhipLevel.THREE_LINE, whip_authority=0.8)
        whip_2 = Whip(whip_level=WhipLevel.TWO_LINE, whip_authority=0.8)
        whip_1 = Whip(whip_level=WhipLevel.ONE_LINE, whip_authority=0.8)

        bill = Bill(bill_id="B1", title="Test Bill")
        mp_backbench = MP(mp_id="MP1", name="Backbencher", party_id="P1", is_minister=False)
        mp_minister = MP(mp_id="MP2", name="Minister", party_id="P1", is_minister=True)

        # ONE_LINE free vote has 0 pressure
        self.assertEqual(whip_1.calculate_pressure(mp_backbench, bill), 0.0)
        self.assertEqual(whip_1.calculate_pressure(mp_minister, bill), 0.0)

        # TWO_LINE has 0.5 * authority = 0.4
        self.assertAlmostEqual(whip_2.calculate_pressure(mp_backbench, bill), 0.4)
        # Minister adds +0.25 bonus: 0.4 + 0.25 = 0.65
        self.assertAlmostEqual(whip_2.calculate_pressure(mp_minister, bill), 0.65)

        # THREE_LINE has 1.0 * authority = 0.8
        self.assertAlmostEqual(whip_3.calculate_pressure(mp_backbench, bill), 0.8)
        # Minister capped at 1.0 (0.8 + 0.25 = 1.05 -> 1.0)
        self.assertAlmostEqual(whip_3.calculate_pressure(mp_minister, bill), 1.0)

    def test_serialization_roundtrip_party_mp_faction(self):
        """Test dictionary serialization and deserialization of Party, MP, and Faction."""
        faction = Faction(
            faction_id="f_trad",
            party_id="p_cons",
            name="Traditionalists",
            ideological_focus={"LawAndOrder": 0.8, "Socialism": -0.6},
            rebellion_propensity=0.6,
            member_ids=["MP_01", "MP_02"],
        )
        f_dict = faction.to_dict()
        f_reconstructed = Faction.from_dict(f_dict)
        self.assertEqual(faction, f_reconstructed)

        mp = MP(
            mp_id="MP_01",
            name="Hon. James Sterling",
            party_id="p_cons",
            faction_id="f_trad",
            constituency="South Wessex",
            ideology_vector={"LawAndOrder": 0.7, "FiscalConservatism": 0.5},
            loyalty=0.82,
            is_minister=True,
            portfolio="HOME_SECRETARY",
        )
        mp_dict = mp.to_dict()
        mp_reconstructed = MP.from_dict(mp_dict)
        self.assertEqual(mp, mp_reconstructed)

        party = Party(
            party_id="p_cons",
            name="Conservative Alliance",
            color_rgb=(30, 144, 255),
            status=PartyStatus.GOVERNMENT_LEAD,
            seats=52,
            base_ideology={"FiscalConservatism": 0.6},
            whip=Whip(whip_level=WhipLevel.THREE_LINE, whip_authority=0.9),
            factions=[faction],
            mps=[mp],
        )
        p_dict = party.to_dict()
        p_reconstructed = Party.from_dict(p_dict)
        self.assertEqual(party.party_id, p_reconstructed.party_id)
        self.assertEqual(party.seats, p_reconstructed.seats)
        self.assertEqual(party.color_rgb, p_reconstructed.color_rgb)
        self.assertEqual(len(p_reconstructed.factions), 1)
        self.assertEqual(len(p_reconstructed.mps), 1)

    def test_bill_serialization(self):
        """Test serialization of Bill dataclass."""
        bill = Bill(
            bill_id="BILL-TAX-01",
            title="Carbon Border Adjustment Bill",
            policy_id="CarbonTax",
            target_slider=0.75,
            current_slider=0.30,
            department="TAX",
            ideological_direction={"Environmentalism": 0.8, "FiscalConservatism": -0.2},
            is_confidence_motion=False,
            voting_rule=MajorityRule.SIMPLE,
            sponsor_party_id="p_gov",
        )
        b_dict = bill.to_dict()
        b_reconstructed = Bill.from_dict(b_dict)
        self.assertEqual(bill, b_reconstructed)

    def test_parliament_state_invariants(self):
        """Verify computed properties on ParliamentState."""
        p_lead = Party(party_id="p1", name="Party 1", status=PartyStatus.GOVERNMENT_LEAD, seats=45)
        p_coal = Party(party_id="p2", name="Party 2", status=PartyStatus.COALITION_PARTNER, seats=10)
        p_opp = Party(party_id="p3", name="Party 3", status=PartyStatus.OPPOSITION, seats=40)
        p_ind = Party(party_id="p4", name="Independents", status=PartyStatus.CROSSBENCH, seats=5)

        state = ParliamentState(
            total_seats=100,
            parties={"p1": p_lead, "p2": p_coal, "p3": p_opp, "p4": p_ind},
            mps=[],
            governing_coalition=["p1", "p2"],
        )

        self.assertEqual(state.government_seats, 55)
        self.assertEqual(state.opposition_seats, 45)
        self.assertTrue(state.is_majority_government)

        # Alter seats to minority government
        p_lead.seats = 38
        p_coal.seats = 10
        self.assertEqual(state.government_seats, 48)
        self.assertFalse(state.is_majority_government)


if __name__ == "__main__":
    unittest.main()
