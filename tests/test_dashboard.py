"""
tests/test_dashboard.py
Unit tests for the Parliament Overhaul Visual Dashboard, REST API, and Hemicycle Seating Layout.
"""

import json
import threading
import unittest
import urllib.request
from pathlib import Path

from src.parliament.models import (
    MP,
    Bill,
    ConcessionType,
    Faction,
    MajorityRule,
    NegotiationOffer,
    ParliamentState,
    Party,
    PartyStatus,
    Whip,
    WhipLevel,
)
from src.companion.dashboard.app import (
    ParliamentDashboardServer,
    create_dashboard_server,
    generate_hemicycle_coordinates,
    get_standard_preset_bills,
)


class TestParliamentDashboard(unittest.TestCase):
    """Test suite for the Visual Dashboard backend, REST API, and Hemicycle Layout."""

    @classmethod
    def setUpClass(cls):
        # Create a sample parliament state with 100 seats across 3 parties
        p_gov = Party(
            party_id="gov",
            name="Labour & Greens",
            color_rgb=(16, 185, 129),
            status=PartyStatus.GOVERNMENT_LEAD,
            seats=52,
            base_ideology={"Socialism": 0.7, "Environmentalism": 0.8},
            whip=Whip(whip_level=WhipLevel.THREE_LINE, whip_authority=0.85),
            factions=[
                Faction(
                    faction_id="fac_left",
                    party_id="gov",
                    name="Democratic Left",
                    ideological_focus={"Socialism": 0.9},
                )
            ],
        )
        p_opp = Party(
            party_id="opp",
            name="Conservative Opposition",
            color_rgb=(239, 68, 68),
            status=PartyStatus.OPPOSITION,
            seats=48,
            base_ideology={"Socialism": -0.6, "FiscalConservatism": 0.7},
            whip=Whip(whip_level=WhipLevel.THREE_LINE, whip_authority=0.90),
        )

        mps = []
        for i in range(52):
            is_min = i < 8
            mps.append(MP(
                mp_id=f"MP_GOV_{i+1:02d}",
                name=f"Gov MP #{i+1}",
                party_id="gov",
                faction_id="fac_left" if i < 15 else None,
                is_minister=is_min,
                portfolio=f"Cabinet Portfolio #{i+1}" if is_min else None,
                loyalty=0.80,
                ideology_vector=dict(p_gov.base_ideology),
            ))
        for i in range(48):
            mps.append(MP(
                mp_id=f"MP_OPP_{i+1:02d}",
                name=f"Opp MP #{i+1}",
                party_id="opp",
                loyalty=0.85,
                ideology_vector=dict(p_opp.base_ideology),
            ))

        cls.parliament = ParliamentState(
            total_seats=100,
            parties={"gov": p_gov, "opp": p_opp},
            mps=mps,
            governing_coalition=["gov"],
        )

        # Launch background test server on dynamic free port 8991
        cls.port = 8991
        cls.httpd, cls.manager = create_dashboard_server(
            parliament_state=cls.parliament,
            port=cls.port,
            pc_balance=120,
        )
        cls.server_thread = threading.Thread(target=cls.httpd.serve_forever, daemon=True)
        cls.server_thread.start()
        cls.base_url = f"http://127.0.0.1:{cls.port}"

    @classmethod
    def tearDownClass(cls):
        try:
            threading.Thread(target=cls.httpd.shutdown, daemon=True).start()
        except Exception:
            pass
        try:
            cls.httpd.server_close()
        except Exception:
            pass

    def test_hemicycle_geometry_and_sorting(self):
        """Hemicycle seat generator creates valid bounded (x, y) coordinates for all MPs."""
        coords = generate_hemicycle_coordinates(self.parliament.mps, self.parliament.parties)

        self.assertEqual(len(coords), 100)
        for s in coords:
            # Check coordinate bounds
            self.assertGreaterEqual(s["x"], 50.0)
            self.assertLessEqual(s["x"], 750.0)
            self.assertGreaterEqual(s["y"], 30.0)
            self.assertLessEqual(s["y"], 390.0)
            # Check color string format #rrggbb
            self.assertTrue(s["party_color"].startswith("#"))
            self.assertEqual(len(s["party_color"]), 7)

        # Left-wing government MPs should be situated predominantly on the left (higher theta)
        gov_seats = [s for s in coords if s["party_id"] == "gov"]
        opp_seats = [s for s in coords if s["party_id"] == "opp"]
        avg_gov_x = sum(s["x"] for s in gov_seats) / len(gov_seats)
        avg_opp_x = sum(s["x"] for s in opp_seats) / len(opp_seats)
        self.assertLess(avg_gov_x, avg_opp_x)

    def test_get_dashboard_html(self):
        """GET / returns valid HTML5 dashboard document."""
        req = urllib.request.Request(f"{self.base_url}/")
        with urllib.request.urlopen(req) as resp:
            self.assertEqual(resp.status, 200)
            self.assertIn("text/html", resp.headers.get("Content-Type"))
            html_text = resp.read().decode("utf-8")
            self.assertIn("<svg id=\"hemicycleSvg\"", html_text)
            self.assertIn("PARLIAMENT DIVISION", html_text)

    def test_api_state_endpoint(self):
        """GET /api/state returns comprehensive JSON payload with stability and seats."""
        req = urllib.request.Request(f"{self.base_url}/api/state")
        with urllib.request.urlopen(req) as resp:
            self.assertEqual(resp.status, 200)
            data = json.loads(resp.read().decode("utf-8"))

            self.assertEqual(data["total_seats"], 100)
            self.assertEqual(data["government_seats"], 52)
            self.assertTrue(data["is_majority_government"])
            self.assertEqual(len(data["seats"]), 100)
            self.assertIn("coalition_stability", data)
            self.assertIn("pc_balance", data)
            self.assertGreater(data["pc_balance"], 0)

    def test_api_bills_endpoint(self):
        """GET /api/bills returns preset and scenario bills."""
        req = urllib.request.Request(f"{self.base_url}/api/bills")
        with urllib.request.urlopen(req) as resp:
            self.assertEqual(resp.status, 200)
            data = json.loads(resp.read().decode("utf-8"))
            bills = data.get("bills", [])
            self.assertGreater(len(bills), 0)
            self.assertIn("bill_id", bills[0])

    def test_api_vote_endpoint(self):
        """POST /api/vote executes division and updates division outcome."""
        payload = json.dumps({
            "bill_id": "BILL-ENERGY-TRANSITION",
            "voting_rule": "SIMPLE",
            "whip_levels": {"gov": "THREE_LINE", "opp": "THREE_LINE"},
        }).encode("utf-8")

        req = urllib.request.Request(
            f"{self.base_url}/api/vote",
            data=payload,
            headers={"Content-Type": "application/json"},
        )
        with urllib.request.urlopen(req) as resp:
            self.assertEqual(resp.status, 200)
            data = json.loads(resp.read().decode("utf-8"))
            result = data.get("vote_result")
            self.assertIsNotNone(result)
            self.assertIn("passed", result)
            self.assertIn("for_votes", result)
            self.assertEqual(result["total_seats"], 100)

    def test_api_whip_endpoint(self):
        """POST /api/whip updates party whip configuration."""
        payload = json.dumps({
            "party_id": "gov",
            "whip_level": "ONE_LINE",
            "whip_authority": 0.5,
        }).encode("utf-8")

        req = urllib.request.Request(
            f"{self.base_url}/api/whip",
            data=payload,
            headers={"Content-Type": "application/json"},
        )
        with urllib.request.urlopen(req) as resp:
            self.assertEqual(resp.status, 200)
            data = json.loads(resp.read().decode("utf-8"))
            self.assertTrue(data.get("success"))
            self.assertEqual(self.manager.state.parties["gov"].whip.whip_level, WhipLevel.ONE_LINE)

    def test_api_negotiate_endpoint(self):
        """POST /api/negotiate evaluates concession offer and deducts political capital."""
        initial_pc = self.manager.pc_balance
        offer_data = {
            "offer_id": "DEAL-API-TEST",
            "target_type": "FACTION",
            "target_id": "fac_left",
            "concession_type": "POLICY_CONCESSION",
            "description": "Green Industrial Investment Guarantee",
            "cost_pc": 15,
            "value": 0.8,
            "ideological_shift": {"Socialism": 0.8},
        }

        payload = json.dumps({"offer": offer_data}).encode("utf-8")
        req = urllib.request.Request(
            f"{self.base_url}/api/negotiate",
            data=payload,
            headers={"Content-Type": "application/json"},
        )
        with urllib.request.urlopen(req) as resp:
            self.assertEqual(resp.status, 200)
            data = json.loads(resp.read().decode("utf-8"))
            neg_res = data.get("negotiation_result")
            self.assertTrue(neg_res.get("accepted"))
            self.assertEqual(self.manager.pc_balance, initial_pc - 15)

    def test_api_suggestions_endpoint(self):
        """GET /api/suggestions returns ranked AI deal suggestions."""
        req = urllib.request.Request(f"{self.base_url}/api/suggestions")
        with urllib.request.urlopen(req) as resp:
            self.assertEqual(resp.status, 200)
            data = json.loads(resp.read().decode("utf-8"))
            self.assertIn("suggestions", data)
            self.assertIsInstance(data["suggestions"], list)

    def test_faction_breakdown_and_whip_resimulation(self):
        """POST /api/vote includes faction breakdown, and POST /api/whip re-simulates division."""
        payload = json.dumps({
            "bill_id": "BILL-ENERGY-TRANSITION",
            "voting_rule": "SIMPLE",
        }).encode("utf-8")
        req = urllib.request.Request(
            f"{self.base_url}/api/vote",
            data=payload,
            headers={"Content-Type": "application/json"},
        )
        with urllib.request.urlopen(req) as resp:
            data = json.loads(resp.read().decode("utf-8"))
            result = data["vote_result"]
            self.assertIn("faction_breakdown", result)
            self.assertIn("fac_left", result["faction_breakdown"])
            initial_for = result["for_votes"]

        # Now change whip on opposition to ONE_LINE (free vote)
        whip_payload = json.dumps({"party_id": "opp", "whip_level": "ONE_LINE"}).encode("utf-8")
        whip_req = urllib.request.Request(
            f"{self.base_url}/api/whip",
            data=whip_payload,
            headers={"Content-Type": "application/json"},
        )
        with urllib.request.urlopen(whip_req) as resp:
            whip_data = json.loads(resp.read().decode("utf-8"))
            self.assertTrue(whip_data["success"])
            # The manager's last vote result should have been re-simulated automatically
            self.assertIsNotNone(self.manager.last_vote_result)

    def test_api_sync_endpoint(self):
        """POST /api/sync executes savegame update via AutosaveSync."""
        import tempfile
        xml_stub = "<root><policy><name>CleanEnergySubsidies</name><val>0.400000</val><targ>0.750000</targ></policy><politicalcapital><points>50.000000</points></politicalcapital></root>"
        with tempfile.NamedTemporaryFile("w", encoding="utf-8", suffix=".xml", delete=False) as tmp:
            tmp.write(xml_stub)
            tmp_path = Path(tmp.name)

        try:
            self.manager.savegame_path = tmp_path
            # First ensure a division was executed
            self.manager.execute_division("BILL-ENERGY-TRANSITION")

            req = urllib.request.Request(
                f"{self.base_url}/api/sync",
                data=b"{}",
                headers={"Content-Type": "application/json"},
            )
            with urllib.request.urlopen(req) as resp:
                self.assertEqual(resp.status, 200)
                data = json.loads(resp.read().decode("utf-8"))
                self.assertTrue(data.get("success"))

            with open(tmp_path, "r", encoding="utf-8") as f:
                saved = f.read()
            self.assertIn("<targ>0.750000</targ>", saved)
        finally:
            self.manager.savegame_path = None
            if tmp_path.exists():
                tmp_path.unlink()


if __name__ == "__main__":
    unittest.main()
