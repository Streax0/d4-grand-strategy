"""
src/parliament/confidence.py
Confidence votes, no-confidence motions, and coalition stability evaluation for D4GSE.
"""

from __future__ import annotations
from typing import Dict, List, Optional, Tuple, Any
from src.parliament.models import (
    Bill,
    MajorityRule,
    ParliamentState,
    PartyStatus,
    VoteChoice,
    VoteResult,
    WhipLevel,
)
from src.parliament.voting import calculate_vote


def create_no_confidence_motion(
    sponsor_party_id: str,
    title: str = "Motion of No Confidence in the Government",
    bill_id: str = "MOTION-NOCONF-001",
) -> Bill:
    """
    Construct a formal parliamentary Motion of No Confidence.
    Requires an absolute or simple majority to bring down the executive.
    """
    return Bill(
        bill_id=bill_id,
        title=title,
        department="GOVERNANCE",
        is_confidence_motion=True,
        voting_rule=MajorityRule.SIMPLE,
        sponsor_party_id=sponsor_party_id,
        ideological_direction={"Governance": -1.0},
    )


def create_government_confidence_vote(
    sponsor_party_id: str,
    title: str = "Confidence Vote on the Prime Minister's Legislative Program",
    bill_id: str = "VOTE-CONF-001",
) -> Bill:
    """
    Construct an affirmative confidence vote tied to the government's program or budget.
    """
    return Bill(
        bill_id=bill_id,
        title=title,
        department="GOVERNANCE",
        is_confidence_motion=True,
        voting_rule=MajorityRule.SIMPLE,
        sponsor_party_id=sponsor_party_id,
        ideological_direction={"Governance": 1.0},
    )


def evaluate_confidence(
    motion: Bill,
    parliament_state: ParliamentState,
) -> Tuple[bool, Optional[str], VoteResult]:
    """
    Execute a formal confidence division and evaluate government survival.
    
    Returns:
        (confidence_retained: bool, crisis_reason: Optional[str], result: VoteResult)
    """
    # Enforce THREE_LINE whip on all major parties for confidence motions
    for party in parliament_state.parties.values():
        if party.status in (
            PartyStatus.GOVERNMENT_LEAD,
            PartyStatus.COALITION_PARTNER,
            PartyStatus.OPPOSITION,
        ):
            party.whip.whip_level = WhipLevel.THREE_LINE

    vote_result = calculate_vote(
        bill=motion,
        mps=parliament_state.mps,
        parties=parliament_state.parties,
        quorum_threshold=0.50,
    )

    is_no_confidence_motion = (
        "NO CONFIDENCE" in motion.title.upper()
        or "NOCONF" in motion.bill_id.upper()
        or "NIEUFNOŚĆ" in motion.title.upper()
        or "NIEUFNOŚCI" in motion.title.upper()
        or "CONFIDENCE-MOTION-OPP" in motion.bill_id.upper()
        or "VOTE_OF_NO_CONFIDENCE" in motion.bill_id.upper()
    )

    if is_no_confidence_motion:
        # If a motion of NO CONFIDENCE passes, the government falls!
        if vote_result.passed:
            confidence_retained = False
            crisis_reason = (
                f"Motion of No Confidence passed with {vote_result.for_votes} FOR to "
                f"{vote_result.against_votes} AGAINST. Government has fallen."
            )
            vote_result.government_collapsed = True
        else:
            confidence_retained = True
            crisis_reason = None
    else:
        # Affirmative government confidence vote
        if vote_result.passed:
            confidence_retained = True
            crisis_reason = None
        else:
            confidence_retained = False
            crisis_reason = (
                f"Government failed confidence division ({vote_result.for_votes} FOR to "
                f"{vote_result.against_votes} AGAINST). Prime Minister must resign."
            )
            vote_result.government_collapsed = True

    parliament_state.history.append(vote_result)
    return confidence_retained, crisis_reason, vote_result


def evaluate_coalition_stability(parliament_state: ParliamentState) -> Dict[str, Any]:
    """
    Analyze stability of the governing coalition or minority government.
    Computes stability index [0.0 - 100.0] and risk factors.
    """
    gov_seats = parliament_state.government_seats
    total_seats = parliament_state.total_seats
    majority_threshold = total_seats // 2

    majority_margin = gov_seats - majority_threshold
    is_minority = majority_margin <= 0

    lead_party = next(
        (p for p in parliament_state.parties.values() if p.status == PartyStatus.GOVERNMENT_LEAD),
        None,
    )
    coalition_partners = [
        p for p in parliament_state.parties.values() if p.status == PartyStatus.COALITION_PARTNER
    ]
    confidence_partners = [
        p for p in parliament_state.parties.values() if p.status == PartyStatus.CONFIDENCE_AND_SUPPLY
    ]

    base_stability = 50.0
    # Seat margin bonus / penalty
    base_stability += majority_margin * 2.5

    # Coalition partner friction
    friction_notes = []
    if lead_party and coalition_partners:
        for cp in coalition_partners:
            # Check ideological divergence between coalition partners
            divergence = sum(
                abs(lead_party.base_ideology.get(k, 0.0) - cp.base_ideology.get(k, 0.0))
                for k in set(lead_party.base_ideology) | set(cp.base_ideology)
            )
            if divergence > 2.0:
                penalty = min(25.0, divergence * 5.0)
                base_stability -= penalty
                friction_notes.append(
                    f"Ideological tension with coalition partner '{cp.name}' (-{penalty:.1f}%)"
                )

    if is_minority:
        cs_seats = sum(p.seats for p in confidence_partners)
        if (gov_seats + cs_seats) <= majority_threshold:
            base_stability -= 30.0
            friction_notes.append("Fragile minority: no guaranteed parliamentary majority (-30.0%)")
        else:
            base_stability -= 15.0
            friction_notes.append("Minority dependent on Confidence & Supply agreement (-15.0%)")

    # Factor in active coalition concessions and ministerial appointments
    if hasattr(parliament_state, "active_concessions") and parliament_state.active_concessions:
        concession_boost = 0.0
        for c in parliament_state.active_concessions:
            ctype_name = getattr(c.concession_type, "value", str(c.concession_type))
            if "MINISTERIAL_PORTFOLIO" in ctype_name or "SPENDING_PROMISE" in ctype_name:
                concession_boost += 3.5 * float(c.value)
            elif "POLICY_CONCESSION" in ctype_name:
                concession_boost += 2.0 * float(c.value)
            elif "WHIP_RELIEF" in ctype_name:
                concession_boost += 1.0 * float(c.value)
        base_stability += min(15.0, concession_boost)

    stability_score = max(0.0, min(100.0, base_stability))

    return {
        "stability_score": round(stability_score, 1),
        "is_minority": is_minority,
        "majority_margin": majority_margin,
        "government_seats": gov_seats,
        "total_seats": total_seats,
        "coalition_partners_count": len(coalition_partners),
        "confidence_partners_count": len(confidence_partners),
        "friction_notes": friction_notes,
        "risk_level": "HIGH" if stability_score < 40.0 else ("MEDIUM" if stability_score < 70.0 else "LOW"),
    }
