"""
src/companion/reporter.py
ASCII roll-call reporting, chamber hemicycle visualization, and rebellion auditing for D4GSE.
"""

from __future__ import annotations
import math
from typing import Dict, List, Optional
from src.parliament.models import (
    Bill,
    MajorityRule,
    ParliamentState,
    Party,
    PartyStatus,
    VoteChoice,
    VoteResult,
    WhipLevel,
)


class VoteReporter:
    """Formatter for terminal and log reports of parliamentary votes."""

    @staticmethod
    def _progress_bar(percentage: float, width: int = 30) -> str:
        """Render a solid ASCII progress bar."""
        filled = int(round(percentage * width))
        filled = max(0, min(width, filled))
        empty = width - filled
        return f"[{'#' * filled}{' ' * empty}]"

    @classmethod
    def format_roll_call_report(
        cls,
        result: VoteResult,
        bill: Bill,
        parliament_state: Optional[ParliamentState] = None,
        parties: Optional[Dict[str, Party]] = None,
    ) -> str:
        """
        Generate a comprehensive, beautifully styled ASCII roll-call division report.
        """
        lines: List[str] = []
        width = 80
        sep_double = "=" * width
        sep_single = "-" * width

        # Header
        lines.append(sep_double)
        lines.append("PARLIAMENT OF DEMOCRACY 4: D4GSE".center(width))
        lines.append("LEGISLATIVE ROLL-CALL REPORT".center(width))
        lines.append(sep_double)

        # Bill Metadata
        sponsor_name = bill.sponsor_party_id
        if parties and bill.sponsor_party_id in parties:
            p = parties[bill.sponsor_party_id]
            sponsor_name = f"{p.name} ({p.status.value})"

        conf_str = "YES" if bill.is_confidence_motion else "NO"
        present_pct = (result.total_cast / result.total_seats * 100.0) if result.total_seats > 0 else 0.0
        quorum_str = "QUORUM MET" if result.quorum_met else "QUORUM FAILED"

        lines.append(f"Bill ID      : {bill.bill_id}")
        lines.append(f"Title        : {bill.title}")
        lines.append(f"Department   : {bill.department}")
        lines.append(f"Sponsor      : {sponsor_name}")
        lines.append(f"Rule         : {bill.voting_rule.value} MAJORITY (Confidence Motion: {conf_str})")
        lines.append(
            f"Quorum Req.  : 50% ({math.ceil(result.total_seats * 0.5)}/{result.total_seats} Seats) | "
            f"Present: {result.total_cast}/{result.total_seats} ({present_pct:.1f}%) [{quorum_str}]"
        )
        lines.append(sep_single)

        # Chamber distribution bar (if state is available)
        if parliament_state is not None:
            gov_seats = parliament_state.government_seats
            opp_seats = parliament_state.opposition_seats
            total = parliament_state.total_seats or 1
            gov_pct = gov_seats / total
            opp_pct = opp_seats / total

            lines.append("")
            lines.append("[CHAMBER SEAT DISTRIBUTION]")
            lines.append(
                f"Government Coalition : {cls._progress_bar(gov_pct, 26)} {gov_seats:3d} / {total} Seats ({gov_pct * 100:.1f}%)"
            )
            lines.append(
                f"Opposition           : {cls._progress_bar(opp_pct, 26)} {opp_seats:3d} / {total} Seats ({opp_pct * 100:.1f}%)"
            )
            lines.append("")
            lines.append(sep_single)

        # Party Voting Breakdown Table
        lines.append("PARTY VOTING BREAKDOWN:")
        lines.append(sep_single)
        header_row = f"{'PARTY NAME':<28} {'SEATS':>5} {'WHIP LEVEL':<12} {'FOR':>6} {'AGAINST':>8} {'ABSTAIN':>8} {'REBELS':>7}"
        lines.append(header_row)
        lines.append(sep_single)

        total_seats_sum = 0
        total_for = 0
        total_against = 0
        total_abstain = 0
        total_rebels = 0

        for party_id, counts in result.party_breakdown.items():
            party_obj = parties.get(party_id) if parties else None
            p_name = party_obj.name if party_obj else party_id
            seats = party_obj.seats if party_obj else sum(counts.values()) - counts.get("REBELS", 0)
            whip_lvl = party_obj.whip.whip_level.value if party_obj else WhipLevel.THREE_LINE.value

            p_for = counts.get("FOR", 0)
            p_against = counts.get("AGAINST", 0)
            p_abstain = counts.get("ABSTAIN", 0)
            p_rebels = counts.get("REBELS", 0)

            total_seats_sum += seats
            total_for += p_for
            total_against += p_against
            total_abstain += p_abstain
            total_rebels += p_rebels

            p_display = (p_name[:26] + "..") if len(p_name) > 28 else p_name
            lines.append(
                f"{p_display:<28} {seats:5d} {whip_lvl:<12} {p_for:6d} {p_against:8d} {p_abstain:8d} {p_rebels:7d}"
            )

        lines.append(sep_single)
        totals_row = f"{'TOTALS':<28} {total_seats_sum:5d} {'':<12} {total_for:6d} {total_against:8d} {total_abstain:8d} {total_rebels:7d}"
        lines.append(totals_row)
        lines.append(sep_double)

        # Rebellion Audit Section
        if result.rebellions:
            lines.append("")
            lines.append("[BACKBENCH REBELLION AUDIT]")
            for reb in result.rebellions:
                p_obj = parties.get(reb.party_id) if parties else None
                p_display = p_obj.name if p_obj else reb.party_id
                fac_display = f" - {reb.faction_name}" if reb.faction_name else ""
                lines.append(f" * {reb.mp_name} ({p_display}{fac_display}):")
                lines.append(
                    f"   Voted {reb.choice.value} (Divergence: {reb.ideological_divergence:+.2f} | "
                    f"Loyalty: {reb.loyalty:.2f} | {reb.reason})"
                )
            lines.append("")

        # Collective Ministerial Resignations Section
        if result.minister_resignations:
            lines.append("[COLLECTIVE CABINET RESPONSIBILITY — MINISTERIAL RESIGNATIONS]")
            for min_name in result.minister_resignations:
                lines.append(f" ! Minister {min_name} has RESIGNED from Cabinet after voting AGAINST the Government.")
            lines.append("")

        # Final Verdict
        lines.append(sep_double)
        lines.append("FINAL VERDICT:")
        votes_cast_active = result.for_votes + result.against_votes
        for_pct = (result.for_votes / votes_cast_active * 100.0) if votes_cast_active > 0 else 0.0
        against_pct = (result.against_votes / votes_cast_active * 100.0) if votes_cast_active > 0 else 0.0

        lines.append(f"  Votes FOR     : {result.for_votes:4d} ({for_pct:.1f}% of active votes cast)")
        lines.append(f"  Votes AGAINST : {result.against_votes:4d} ({against_pct:.1f}% of active votes cast)")
        lines.append(f"  Abstentions   : {result.abstain_votes:4d}")

        if bill.voting_rule == MajorityRule.SIMPLE:
            lines.append(f"  Majority Req. : > {result.against_votes} votes (Simple Majority)")
        elif bill.voting_rule == MajorityRule.ABSOLUTE:
            lines.append(f"  Majority Req. : > {result.total_seats // 2} votes (Absolute Majority)")
        elif bill.voting_rule == MajorityRule.TWO_THIRDS:
            lines.append(f"  Majority Req. : >= {math.ceil(2/3 * votes_cast_active)} votes (Two-Thirds Majority)")
        elif bill.voting_rule == MajorityRule.THREE_FIFTHS:
            lines.append(f"  Majority Req. : >= {math.ceil(3/5 * votes_cast_active)} votes (Three-Fifths Majority)")

        lines.append("")
        if not result.quorum_met:
            lines.append("  >>> RESULT: NO QUORUM — VOTE VOID <<<")
        elif result.passed:
            lines.append("  >>> RESULT: BILL PASSED <<<")
            if bill.policy_id:
                lines.append(f"  Action: Policy '{bill.policy_id}' slider enacted to {bill.target_slider:.2f} in autosave.xml.")
        else:
            lines.append("  >>> RESULT: BILL DEFEATED <<<")
            if bill.policy_id:
                lines.append(f"  Action: Policy '{bill.policy_id}' change blocked; slider reverted to {bill.current_slider:.2f}.")

        if result.government_collapsed:
            lines.append("  !!! GOVERNMENT COLLAPSE: Prime Minister has lost the confidence of the House !!!")

        lines.append(sep_double)
        return "\n".join(lines)

    @classmethod
    def format_chamber_summary(cls, parliament_state: ParliamentState) -> str:
        """Render a formatted overview of current parliamentary composition."""
        lines: List[str] = []
        width = 70
        lines.append("=" * width)
        lines.append("PARLIAMENTARY CHAMBER COMPOSITION".center(width))
        lines.append("-" * width)
        lines.append(f"Total Seats: {parliament_state.total_seats} | Electoral System: {parliament_state.electoral_system.value}")
        if parliament_state.speaker_seat:
            lines.append(f"Speaker: Held by {parliament_state.speaker_seat}")
        lines.append("-" * width)

        for p in parliament_state.parties.values():
            pct = (p.seats / parliament_state.total_seats * 100.0) if parliament_state.total_seats > 0 else 0.0
            status_tag = f"[{p.status.value}]"
            bar = cls._progress_bar(pct / 100.0, 20)
            lines.append(f"{p.name:<26} {status_tag:<22} {bar} {p.seats:3d} seats ({pct:5.1f}%)")

        lines.append("-" * width)
        gov_seats = parliament_state.government_seats
        opp_seats = parliament_state.opposition_seats
        gov_pct = (gov_seats / parliament_state.total_seats * 100.0) if parliament_state.total_seats > 0 else 0.0
        lines.append(f"Government Coalition : {gov_seats} seats ({gov_pct:.1f}%)")
        lines.append(f"Opposition Benches   : {opp_seats} seats ({100.0 - gov_pct:.1f}%)")
        maj_str = "YES (Majority Government)" if parliament_state.is_majority_government else "NO (Minority Government)"
        lines.append(f"Working Majority     : {maj_str}")
        lines.append("=" * width)
        return "\n".join(lines)
