"""
tests/test_integration.py
End-to-end integration test for D4GSE Phase 2:
Autosave ingestion -> proposal detection -> parliament simulation -> roll-call reporting -> save sync.
"""

import tempfile
import unittest
from pathlib import Path

from src.companion.parser import AutosaveParser
from src.companion.reporter import VoteReporter
from src.companion.sync import AutosaveSync
from src.parliament.confidence import evaluate_coalition_stability
from src.parliament.voting import calculate_vote


class TestParliamentIntegration(unittest.TestCase):
    """End-to-end workflow integration tests."""

    def test_full_pipeline_flow(self):
        """
        Execute full lifecycle:
        1. Generate mock game state with pending proposal
        2. Serialize into a temporary D4 autosave XML format
        3. Parse back via AutosaveParser
        4. Synthesize ParliamentState
        5. Detect proposals via AutosaveSync
        6. Calculate deterministic vote division
        7. Format ASCII roll-call report
        8. Synchronize outcome back to savegame
        9. Verify savegame state matches legislative result
        """
        initial_xml = """
        <mission><name>Kingdom of Testing</name></mission>
        <politicalcapital>
            <points>40.000000</points>
            <max>50.000000</max>
        </politicalcapital>
        <election>
            <currentterm>1</currentterm>
            <turns_since_election>2</turns_since_election>
            <coalition>1</coalition>
            <system>PR</system>
        </election>
        <parties>
            <party>
                <guiname>The Ruling Coalition Lead</guiname>
                <status>0</status>
                <type>0</type>
                <memberslastturn>600</memberslastturn>
                <color_r>0.1</color_r><color_g>0.3</color_g><color_b>0.8</color_b>
            </party>
            <party>
                <guiname>The Opposition Bloc</guiname>
                <status>2</status>
                <type>0</type>
                <memberslastturn>400</memberslastturn>
                <color_r>0.8</color_r><color_g>0.2</color_g><color_b>0.2</color_b>
            </party>
        </parties>
        <policies>
            <policy>
                <name>CarbonTax</name>
                <val>0.200000</val>
                <targ>0.600000</targ>
                <imp>1.000000</imp>
                <activehistory>0</activehistory>
            </policy>
        </policies>
        </xml>
        """
        with tempfile.NamedTemporaryFile("w", delete=False, encoding="utf-8") as tmp:
            tmp.write(initial_xml)
            save_path = Path(tmp.name)

        try:
            # Step 1: Parse savegame
            game_state = AutosaveParser.parse_file(save_path)
            self.assertEqual(game_state.mission_name, "Kingdom of Testing")

            # Step 2: Synthesize Parliament
            parliament_state = AutosaveParser.to_parliament_state(game_state, total_seats=100)
            self.assertEqual(parliament_state.total_seats, 100)
            self.assertEqual(len(parliament_state.mps), 100)

            # Step 3: Assess government stability
            stability = evaluate_coalition_stability(parliament_state)
            self.assertIn("stability_score", stability)

            # Step 4: Detect pending proposals
            proposals = AutosaveSync.detect_proposals(game_state)
            self.assertEqual(len(proposals), 1)
            carbon_bill = proposals[0]
            self.assertEqual(carbon_bill.policy_id, "CarbonTax")

            # Step 5: Simulate voting division
            vote_result = calculate_vote(
                bill=carbon_bill,
                mps=parliament_state.mps,
                parties=parliament_state.parties,
            )

            # Step 6: Generate ASCII report
            report = VoteReporter.format_roll_call_report(
                result=vote_result,
                bill=carbon_bill,
                parliament_state=parliament_state,
                parties=parliament_state.parties,
            )
            self.assertIn("LEGISLATIVE ROLL-CALL REPORT", report)
            self.assertIn("CarbonTax", report)
            self.assertIn("FINAL VERDICT", report)

            # Step 7: Synchronize outcome back to savegame
            sync_ok = AutosaveSync.apply_vote_outcome(
                savegame_path=save_path,
                bill=carbon_bill,
                result=vote_result,
                political_capital_cost=12,
            )
            self.assertTrue(sync_ok)

            # Step 8: Re-parse savegame and verify result
            updated_state = AutosaveParser.parse_file(save_path)
            updated_policy = updated_state.policies["CarbonTax"]

            if vote_result.passed:
                # Target slider should be confirmed at 0.60
                self.assertAlmostEqual(updated_policy.targ, 0.60)
                # Political capital deducted (40 - 12 = 28)
                self.assertEqual(updated_state.political_capital, 28)
            else:
                # Target slider should be reverted to 0.20
                self.assertAlmostEqual(updated_policy.targ, 0.20)
                # Penalty deducted (40 - 5 = 35)
                self.assertEqual(updated_state.political_capital, 35)

        finally:
            if save_path.exists():
                save_path.unlink()


if __name__ == "__main__":
    unittest.main()
