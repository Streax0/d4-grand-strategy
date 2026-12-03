"""
tests/test_negotiation.py
Unit tests for Coalition Horse-Trading, Concession Mechanics, and Backbench Swaying.
"""

import unittest
from src.parliament.models import (
    MP,
    Bill,
    ConcessionType,
    Faction,
    MajorityRule,
    NegotiationOffer,
    NegotiationResult,
    ParliamentState,
    Party,
    PartyStatus,
    VoteChoice,
    Whip,
    WhipLevel,
)
from src.parliament.factions import (
    apply_negotiation_concession,
    evaluate_negotiation_offer,
    evaluate_rebellion,
    suggest_coalition_deals,
)
from src.parliament.voting import calculate_mp_utility, calculate_vote


class TestCoalitionNegotiation(unittest.TestCase):
    """Test suite for coalition deal-making, horse-trading, and rebellion pacification."""

    def setUp(self):
        # 1. Governing Party with an internal rebellious Environmental faction
        self.fac_green = Faction(
            faction_id="fac_green",
            party_id="gov",
            name="Green Caucus",
            ideological_focus={"Environmentalism": 0.90, "Socialism": 0.30},
            rebellion_propensity=0.85,
        )

        self.party_gov = Party(
            party_id="gov",
            name="Government Alliance",
            status=PartyStatus.GOVERNMENT_LEAD,
            seats=50,
            base_ideology={"Socialism": 0.20, "Environmentalism": -0.20, "FiscalConservatism": 0.50},
            whip=Whip(whip_level=WhipLevel.THREE_LINE, whip_authority=0.80),
            factions=[self.fac_green],
        )

        # 2. Coalition Partner Party
        self.party_partner = Party(
            party_id="partner",
            name="Agrarian Reformers",
            status=PartyStatus.COALITION_PARTNER,
            seats=15,
            base_ideology={"Environmentalism": 0.40, "FiscalConservatism": -0.30},
            whip=Whip(whip_level=WhipLevel.TWO_LINE, whip_authority=0.70),
        )

        # 3. Opposition Party
        self.party_opp = Party(
            party_id="opp",
            name="United Opposition",
            status=PartyStatus.OPPOSITION,
            seats=35,
            base_ideology={"Socialism": -0.70, "FiscalConservatism": 0.80},
            whip=Whip(whip_level=WhipLevel.THREE_LINE, whip_authority=0.90),
        )

        # Build MPs
        self.mps = []
        # 35 Loyal Gov MPs
        for i in range(35):
            self.mps.append(MP(
                mp_id=f"MP_GOV_{i+1:02d}",
                name=f"Gov MP #{i+1}",
                party_id="gov",
                loyalty=0.85,
                ideology_vector=dict(self.party_gov.base_ideology),
            ))
        # 15 Rebellious Green Caucus Gov MPs
        for i in range(15):
            self.mps.append(MP(
                mp_id=f"MP_GREEN_{i+1:02d}",
                name=f"Green MP #{i+1}",
                party_id="gov",
                faction_id="fac_green",
                loyalty=0.45,  # Low base loyalty
                ideology_vector={"Environmentalism": 0.95, "Socialism": 0.30},
            ))
        # 15 Partner MPs
        for i in range(15):
            self.mps.append(MP(
                mp_id=f"MP_PARTNER_{i+1:02d}",
                name=f"Partner MP #{i+1}",
                party_id="partner",
                loyalty=0.70,
                ideology_vector=dict(self.party_partner.base_ideology),
            ))
        # 35 Opposition MPs
        for i in range(35):
            self.mps.append(MP(
                mp_id=f"MP_OPP_{i+1:02d}",
                name=f"Opp MP #{i+1}",
                party_id="opp",
                loyalty=0.90,
                ideology_vector=dict(self.party_opp.base_ideology),
            ))

        self.parliament = ParliamentState(
            total_seats=100,
            parties={"gov": self.party_gov, "partner": self.party_partner, "opp": self.party_opp},
            mps=self.mps,
            governing_coalition=["gov", "partner"],
        )

        # Bill: Industrial Deregulation (Hostile to Environmentalism)
        self.bill = Bill(
            bill_id="BILL-IND-DEREG",
            title="Strategic Industrial Deregulation Act",
            department="ECONOMY",
            ideological_direction={"Environmentalism": -0.85, "FiscalConservatism": 0.60},
            voting_rule=MajorityRule.SIMPLE,
            sponsor_party_id="gov",
        )

    def test_rebellion_without_concessions(self):
        """Without concessions, Green caucus rebels vote AGAINST, threatening the bill."""
        result = calculate_vote(
            bill=self.bill,
            mps=self.parliament.mps,
            parties=self.parliament.parties,
        )

        # Green MPs should break ranks and rebel against party line
        green_rebel_records = [r for r in result.rebellions if "Green" in r.mp_name]
        self.assertGreater(len(green_rebel_records), 0)
        # All 15 Green MPs should rebel
        self.assertEqual(len(green_rebel_records), 15)

    def test_policy_concession_pacifies_rebellious_caucus(self):
        """Offering an environmental policy compromise persuades Green caucus to back the bill."""
        offer = NegotiationOffer(
            offer_id="DEAL-CLEAN-POWER",
            target_type="FACTION",
            target_id="fac_green",
            target_name="Green Caucus",
            concession_type=ConcessionType.POLICY_CONCESSION,
            description="Parallel Investment in Renewable Microgrids Amendment",
            cost_pc=15,
            value=0.75,
            ideological_shift={"Environmentalism": 0.80},
        )

        # Evaluate offer
        res = evaluate_negotiation_offer(
            bill=self.bill,
            offer=offer,
            parliament=self.parliament,
            available_pc=100,
        )

        self.assertTrue(res.accepted)
        self.assertEqual(res.cost_paid, 15)
        self.assertIn("agreed", res.dialogue.lower())
        self.assertEqual(len(res.persuaded_mp_ids), 15)

        # Re-run vote division with active concession
        new_result = calculate_vote(
            bill=self.bill,
            mps=self.parliament.mps,
            parties=self.parliament.parties,
            concessions=self.parliament.active_concessions,
        )

        # Rebellions should drop to 0!
        green_rebel_records = [r for r in new_result.rebellions if "Green" in r.mp_name]
        self.assertEqual(len(green_rebel_records), 0)
        self.assertTrue(new_result.passed)

    def test_spending_promise_sways_dissenting_caucus(self):
        """Offering a spending promise to a faction increases MP loyalty and dampens rebellion."""
        offer = NegotiationOffer(
            offer_id="DEAL-SPEND",
            target_type="FACTION",
            target_id="fac_green",
            concession_type=ConcessionType.SPENDING_PROMISE,
            description="Constituency Clean Air Infrastructure Fund",
            cost_pc=20,
            value=0.80,
        )

        res = evaluate_negotiation_offer(
            bill=self.bill,
            offer=offer,
            parliament=self.parliament,
            available_pc=50,
        )

        self.assertTrue(res.accepted)
        self.assertEqual(res.cost_paid, 20)

    def test_ministerial_portfolio_appointment(self):
        """Awarding a cabinet portfolio to an MP sets minister status and collective responsibility."""
        target_mp_id = "MP_GREEN_01"
        offer = NegotiationOffer(
            offer_id="DEAL-MINISTER",
            target_type="MP",
            target_id=target_mp_id,
            concession_type=ConcessionType.MINISTERIAL_PORTFOLIO,
            description="Appoint to Cabinet as Minister of State for Clean Energy",
            cost_pc=18,
            value=0.85,
            portfolio_name="Minister of State for Clean Energy",
        )

        res = evaluate_negotiation_offer(
            bill=self.bill,
            offer=offer,
            parliament=self.parliament,
            available_pc=100,
        )

        self.assertTrue(res.accepted)
        target_mp = next(m for m in self.parliament.mps if m.mp_id == target_mp_id)
        self.assertTrue(target_mp.is_minister)
        self.assertEqual(target_mp.portfolio, "Minister of State for Clean Energy")
        self.assertGreater(target_mp.loyalty, 0.45)

    def test_insufficient_political_capital_fails_negotiation(self):
        """Negotiation offer is rejected immediately if sponsor lacks political capital."""
        offer = NegotiationOffer(
            offer_id="DEAL-EXPENSIVE",
            target_type="FACTION",
            target_id="fac_green",
            concession_type=ConcessionType.SPENDING_PROMISE,
            description="Multi-Billion Transit Accord",
            cost_pc=40,
            value=0.90,
        )

        res = evaluate_negotiation_offer(
            bill=self.bill,
            offer=offer,
            parliament=self.parliament,
            available_pc=25,  # Only 25 PC available vs 40 required
        )

        self.assertFalse(res.accepted)
        self.assertEqual(res.cost_paid, 0)
        self.assertIn("insufficient", res.dialogue.lower())

    def test_suggest_coalition_deals_returns_ranked_offers(self):
        """suggest_coalition_deals analyzes dissenting caucuses and suggests targeted deals."""
        suggestions = suggest_coalition_deals(self.bill, self.parliament, max_deals=5)

        self.assertGreater(len(suggestions), 0)
        # Should identify the Green caucus as the primary target
        green_deals = [s for s in suggestions if s.target_id == "fac_green"]
        self.assertGreater(len(green_deals), 0)

        top_deal = green_deals[0]
        self.assertIn(top_deal.concession_type, [ConcessionType.POLICY_CONCESSION, ConcessionType.SPENDING_PROMISE])
        self.assertGreater(top_deal.cost_pc, 0)

    def test_concession_matching_by_name(self):
        """Concession targeting works when specifying target by human-readable name instead of raw ID."""
        init_prop = self.fac_green.rebellion_propensity
        green_mp = next(m for m in self.parliament.mps if m.faction_id == "fac_green")
        init_loyalty = green_mp.loyalty

        offer = NegotiationOffer(
            offer_id="DEAL-BY-NAME",
            target_type="FACTION",
            target_id="Green Caucus",  # Name instead of 'fac_green'
            concession_type=ConcessionType.SPENDING_PROMISE,
            description="Constituency Clean Air Guarantee",
            cost_pc=15,
            value=0.8,
        )

        res = evaluate_negotiation_offer(self.bill, offer, self.parliament, available_pc=100)
        self.assertTrue(res.accepted)
        self.assertLess(self.fac_green.rebellion_propensity, init_prop)
        self.assertGreater(green_mp.loyalty, init_loyalty)

        # Division should reflect pacification
        vote_res = calculate_vote(self.bill, self.parliament.mps, self.parliament.parties, concessions=self.parliament.active_concessions)
        green_rebels = [r for r in vote_res.rebellions if "Green" in r.mp_name]
        self.assertEqual(len(green_rebels), 0)

    def test_whip_relief_prevents_rebel_classification(self):
        """Granting whip relief permits MPs to vote by conscience without being labeled party rebels."""
        offer = NegotiationOffer(
            offer_id="DEAL-WHIP-RELIEF",
            target_type="FACTION",
            target_id="fac_green",
            concession_type=ConcessionType.WHIP_RELIEF,
            description="Conscience vote granted to Green Caucus",
            cost_pc=10,
            value=1.0,
        )

        res = evaluate_negotiation_offer(self.bill, offer, self.parliament, available_pc=100)
        self.assertTrue(res.accepted)

        vote_res = calculate_vote(self.bill, self.parliament.mps, self.parliament.parties, concessions=self.parliament.active_concessions)
        # Green MPs vote AGAINST, but are NOT marked as rebels because whip relief was granted
        green_records = [r for r in vote_res.records if "Green" in r.mp_id or "GREEN" in r.mp_id]
        self.assertTrue(all(not r.is_rebel for r in green_records))
        self.assertEqual(vote_res.party_breakdown["gov"]["REBELS"], 0)

    def test_party_level_portfolio_appoints_lead_mp_only(self):
        """Offering cabinet portfolio to a PARTY appoints the lead MP as minister and boosts party loyalty."""
        offer = NegotiationOffer(
            offer_id="DEAL-PARTY-PORTFOLIO",
            target_type="PARTY",
            target_id="Agrarian Reformers",  # By name
            concession_type=ConcessionType.MINISTERIAL_PORTFOLIO,
            description="Coalition Ministry Agreement",
            cost_pc=18,
            value=0.8,
            portfolio_name="Minister for Agriculture & Rural Development",
        )

        res = evaluate_negotiation_offer(self.bill, offer, self.parliament, available_pc=100)
        self.assertTrue(res.accepted)

        partner_mps = [m for m in self.parliament.mps if m.party_id == "partner"]
        ministers = [m for m in partner_mps if m.is_minister]
        self.assertEqual(len(ministers), 1)
        self.assertEqual(ministers[0].portfolio, "Minister for Agriculture & Rural Development")
        self.assertTrue(all(m.loyalty > 0.70 for m in partner_mps))


if __name__ == "__main__":
    unittest.main()
