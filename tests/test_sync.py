"""
tests/test_sync.py
Unit tests for pending proposal detection, XML roundtrip modifications,
and savegame synchronization in src/companion/sync.py.
"""

import tempfile
import unittest
import json
import os
from pathlib import Path
from src.companion.parser import GameState, PolicyState
from src.companion.sync import AutosaveSync
from src.parliament.models import Bill, MajorityRule, VoteResult


class TestAutosaveSync(unittest.TestCase):
    """Test suite for bidirectional savegame synchronization."""

    def test_write_native_verdict_packet(self):
        bill = Bill(
            bill_id="B-NATIVE",
            title="Native Policy Bill",
            policy_id="ArmedPolice",
            target_slider=0.75,
            current_slider=0.40,
        )
        result = VoteResult(
            bill_id="B-NATIVE",
            passed=True,
            for_votes=60,
            against_votes=40,
            abstain_votes=0,
            total_cast=100,
            total_seats=100,
            quorum_met=True,
            majority_rule=MajorityRule.SIMPLE,
            party_breakdown={},
        )
        self.assertTrue(AutosaveSync.write_native_verdict(bill, result, turn=7))
        verdict = AutosaveSync.native_runtime_dir() / "d4gse_verdict.json"
        try:
            payload = json.loads(verdict.read_text(encoding="utf-8"))
            self.assertEqual(payload["policy_id"], "ArmedPolice")
            self.assertTrue(payload["passed"])
            self.assertEqual(payload["target_slider"], 0.75)
        finally:
            if verdict.exists():
                verdict.unlink()

    def test_detect_pending_proposals(self):
        """Test identification of policy slider modifications as bills."""
        state = GameState()
        state.policies = {
            "ArmedPolice": PolicyState(name="ArmedPolice", val=0.00, targ=0.65, activehistory=[0]),  # New activation
            "CarbonTax": PolicyState(name="CarbonTax", val=0.30, targ=0.30, activehistory=[1]),    # Unchanged
            "IncomeTax": PolicyState(name="IncomeTax", val=0.00, targ=0.35, activehistory=[0]),    # New activation
        }

        bills = AutosaveSync.detect_proposals(state, sponsor_party_id="gov")
        self.assertEqual(len(bills), 2)

        p_names = {b.policy_id for b in bills}
        self.assertIn("ArmedPolice", p_names)
        self.assertIn("IncomeTax", p_names)

        police_bill = next(b for b in bills if b.policy_id == "ArmedPolice")
        self.assertEqual(police_bill.department, "LAW_AND_ORDER")
        self.assertEqual(police_bill.target_slider, 0.65)
        self.assertEqual(police_bill.current_slider, 0.0)

        tax_bill = next(b for b in bills if b.policy_id == "IncomeTax")
        self.assertEqual(tax_bill.department, "TAX")
        self.assertEqual(tax_bill.target_slider, 0.35)

    def test_revert_policy_proposal_in_xml(self):
        """Test reverting a rejected policy's <targ> back to <val> in raw XML."""
        raw_xml = """
        <policies>
            <policy>
                <name>ArmedPolice</name>
                <val>0.000000</val>
                <targ>0.800000</targ>
                <imp>1.000000</imp>
            </policy>
            <policy>
                <name>CarbonTax</name>
                <val>0.200000</val>
                <targ>0.200000</targ>
                <imp>1.000000</imp>
            </policy>
        </policies>
        """
        reverted_xml = AutosaveSync.revert_policy_proposal_in_xml(
            raw_xml=raw_xml,
            policy_name="ArmedPolice",
            revert_val=0.40,
        )
        self.assertIn("<targ>0.400000</targ>", reverted_xml)
        self.assertNotIn("<targ>0.800000</targ>", reverted_xml)
        # Ensure other policy was untouched
        self.assertIn("<name>CarbonTax</name>", reverted_xml)

    def test_confirm_policy_proposal_in_xml(self):
        """Test confirming a passed policy's <targ> in raw XML."""
        raw_xml = """
        <policies>
            <policy>
                <name>ArmedPolice</name>
                <val>0.400000</val>
                <targ>0.500000</targ>
                <imp>1.000000</imp>
            </policy>
        </policies>
        """
        confirmed_xml = AutosaveSync.confirm_policy_proposal_in_xml(
            raw_xml=raw_xml,
            policy_name="ArmedPolice",
            target_val=0.75,
        )
        self.assertIn("<targ>0.750000</targ>", confirmed_xml)

    def test_verify_passed_and_rejected_policy_outcomes(self):
        """Persisted XML must match both the passed target and rejected zero/restore state."""
        with tempfile.NamedTemporaryFile("w", delete=False, encoding="utf-8") as tmp:
            tmp.write("""
            <policies>
                <policy>
                    <name>ArmedPolice</name>
                    <val>0.400000</val>
                    <targ>0.750000</targ>
                    <active>1</active>
                </policy>
            </policies>
            """)
            tmp_path = Path(tmp.name)

        passed_bill = Bill(
            bill_id="B1",
            title="Armed Police",
            policy_id="ArmedPolice",
            target_slider=0.75,
            current_slider=0.0,
        )
        passed_result = VoteResult(
            bill_id="B1", passed=True, for_votes=60, against_votes=40,
            abstain_votes=0, total_cast=100, total_seats=100,
            quorum_met=True, majority_rule=MajorityRule.SIMPLE, party_breakdown={},
        )
        try:
            tmp_path.write_text(
                AutosaveSync.confirm_policy_proposal_in_xml(
                    tmp_path.read_text(encoding="utf-8"),
                    "ArmedPolice",
                    0.75,
                ),
                encoding="utf-8",
            )
            self.assertTrue(AutosaveSync.verify_policy_outcome(tmp_path, passed_bill, passed_result))

            rejected_content = AutosaveSync.revert_policy_proposal_in_xml(
                tmp_path.read_text(encoding="utf-8"),
                "ArmedPolice",
                0.0,
            )
            tmp_path.write_text(rejected_content, encoding="utf-8")
            rejected_result = VoteResult(
                bill_id="B1", passed=False, for_votes=40, against_votes=60,
                abstain_votes=0, total_cast=100, total_seats=100,
                quorum_met=True, majority_rule=MajorityRule.SIMPLE, party_breakdown={},
            )
            self.assertTrue(AutosaveSync.verify_policy_outcome(tmp_path, passed_bill, rejected_result))
        finally:
            tmp_path.unlink()

    def test_adjust_political_capital_in_xml(self):
        """Test adjusting political capital points in savegame XML."""
        raw_xml = """
        <politicalcapital>
            <points>35.000000</points>
            <max>50.000000</max>
        </politicalcapital>
        """
        # Deduct 10 points
        updated = AutosaveSync.adjust_political_capital_in_xml(raw_xml, delta=-10)
        self.assertIn("<points>25.000000</points>", updated)

        # Penalty beyond zero clamps at 0.0
        clamped = AutosaveSync.adjust_political_capital_in_xml(raw_xml, delta=-100)
        self.assertIn("<points>0.000000</points>", clamped)

    def test_affirmative_confidence_pass_does_not_collapse_government(self):
        """Passing an affirmative confidence vote must retain the government."""
        raw_xml = "<politicalcapital><points>20.000000</points></politicalcapital>"
        bill = Bill(
            bill_id="CONFIDENCE-MOTION-GOV",
            title="Affirmative Confidence Motion",
            is_confidence_motion=True,
        )
        result = VoteResult(
            bill_id=bill.bill_id,
            passed=True,
            for_votes=60,
            against_votes=40,
            abstain_votes=0,
            total_cast=100,
            total_seats=100,
            quorum_met=True,
            majority_rule=MajorityRule.SIMPLE,
            party_breakdown={},
        )

        with tempfile.NamedTemporaryFile("w", delete=False, encoding="utf-8") as tmp:
            tmp.write(raw_xml)
            tmp_path = Path(tmp.name)
        try:
            self.assertTrue(AutosaveSync.apply_vote_outcome(tmp_path, bill, result))
            content = tmp_path.read_text(encoding="utf-8")
            self.assertNotIn("<points>0.000000</points>", content)
        finally:
            tmp_path.unlink()

    def test_no_confidence_failure_does_not_collapse_government(self):
        """A defeated no-confidence motion must leave the government in office."""
        raw_xml = "<politicalcapital><points>20.000000</points></politicalcapital>"
        bill = Bill(
            bill_id="CONFIDENCE-MOTION-OPP",
            title="Opposition Motion of No Confidence",
            is_confidence_motion=True,
        )
        result = VoteResult(
            bill_id=bill.bill_id,
            passed=False,
            for_votes=40,
            against_votes=60,
            abstain_votes=0,
            total_cast=100,
            total_seats=100,
            quorum_met=True,
            majority_rule=MajorityRule.SIMPLE,
            party_breakdown={},
        )

        with tempfile.NamedTemporaryFile("w", delete=False, encoding="utf-8") as tmp:
            tmp.write(raw_xml)
            tmp_path = Path(tmp.name)
        try:
            self.assertTrue(AutosaveSync.apply_vote_outcome(tmp_path, bill, result))
            content = tmp_path.read_text(encoding="utf-8")
            self.assertNotIn("<points>0.000000</points>", content)
        finally:
            tmp_path.unlink()

    def test_apply_vote_outcome_file_roundtrip(self):
        """Test writing back outcome to a temporary file atomically."""
        sample_xml = """
        <header><version>1.67</version></header>
        <politicalcapital><points>30.000000</points></politicalcapital>
        <policies>
            <policy>
                <name>ArmedPolice</name>
                <val>0.000000</val>
                <targ>0.750000</targ>
            </policy>
        </policies>
        </xml>
        """
        with tempfile.NamedTemporaryFile("w", delete=False, encoding="utf-8") as tmp:
            tmp.write(sample_xml)
            tmp_path = Path(tmp.name)

        try:
            bill = Bill(
                bill_id="B1",
                title="Armed Police Reform",
                policy_id="ArmedPolice",
                current_slider=0.00,
                target_slider=0.75,
            )

            # 1. Defeated new bill -> keep it at zero and penalize political capital (-5 -> 25)
            defeat_result = VoteResult(
                bill_id="B1",
                passed=False,
                for_votes=10,
                against_votes=50,
                abstain_votes=0,
                total_cast=60,
                total_seats=100,
                quorum_met=True,
                majority_rule=MajorityRule.SIMPLE,
                party_breakdown={},
            )
            success = AutosaveSync.apply_vote_outcome(tmp_path, bill, defeat_result)
            self.assertTrue(success)

            with open(tmp_path, "r", encoding="utf-8") as f:
                content_after_defeat = f.read()
            self.assertIn("<targ>0.000000</targ>", content_after_defeat)
            self.assertIn("<points>25.000000</points>", content_after_defeat)

            # 2. Passed bill -> should confirm slider to 0.85 and deduct cost (-10 -> 15)
            bill.target_slider = 0.85
            pass_result = VoteResult(
                bill_id="B1",
                passed=True,
                for_votes=60,
                against_votes=40,
                abstain_votes=0,
                total_cast=100,
                total_seats=100,
                quorum_met=True,
                majority_rule=MajorityRule.SIMPLE,
                party_breakdown={},
            )
            success2 = AutosaveSync.apply_vote_outcome(tmp_path, bill, pass_result, political_capital_cost=10)
            self.assertTrue(success2)

            with open(tmp_path, "r", encoding="utf-8") as f:
                content_after_pass = f.read()
            self.assertIn("<targ>0.850000</targ>", content_after_pass)
            self.assertIn("<points>15.000000</points>", content_after_pass)

        finally:
            if tmp_path.exists():
                tmp_path.unlink()
            verdict = AutosaveSync.native_runtime_dir() / "d4gse_verdict.json"
            if verdict.exists():
                verdict.unlink()


if __name__ == "__main__":
    unittest.main()
