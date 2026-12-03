"""
src/parliament/voting.py
Deterministic legislative voting engine, majority rules evaluation, and collective cabinet responsibility.
"""

from __future__ import annotations
import math
from typing import Dict, List, Optional
from src.parliament.models import (
    MP,
    Bill,
    ConcessionType,
    Faction,
    MajorityRule,
    NegotiationOffer,
    Party,
    PartyStatus,
    RebellionRecord,
    VoteChoice,
    VoteRecord,
    VoteResult,
    WhipLevel,
)
from src.parliament.factions import (
    calculate_bill_alignment,
    determine_party_line,
    evaluate_rebellion,
)


def calculate_mp_utility(
    mp: MP,
    bill: Bill,
    party: Party,
    faction: Optional[Faction] = None,
    concessions: Optional[List[NegotiationOffer]] = None,
) -> float:
    """
    Calculate deterministic voting utility U_MP for an individual MP on a submitted bill.
    Supports active coalition concessions (horse-trading).
    
    Formula:
        U_MP = w_ideo * Alignment(MP, Bill)
             + w_whip * WhipPressure * PartyDirection
             + w_gov  * GovernmentAlignment
             - w_fac  * FactionConflict
             + ConcessionBonus
    """
    whip = party.whip
    party_line = determine_party_line(party, bill)
    party_dir = 1.0 if party_line == VoteChoice.FOR else -1.0

    # 1. Ideological alignment of MP with bill [-1.0, 1.0]
    ideo_alignment = calculate_bill_alignment(mp.ideology_vector, bill.ideological_direction)

    # 2. Whip pressure [0.0, 1.0]
    whip_pressure = whip.calculate_pressure(mp, bill)

    # Whip pressure weights
    if whip.whip_level == WhipLevel.ONE_LINE:
        w_ideo = 0.85
        w_whip = 0.00
        w_gov = 0.00
        w_fac = 0.15
    elif whip.whip_level == WhipLevel.TWO_LINE:
        # Standard legislative whip: allows realistic backbencher dissent & faction nuances
        w_ideo = 0.45
        w_whip = 0.25
        w_gov = 0.10
        w_fac = 0.20
    else:
        # Strict 3-line whip
        w_ideo = 0.35
        w_whip = 0.40
        w_gov = 0.15
        w_fac = 0.10

    # 3. Government status alignment
    is_gov_party = party.status in (PartyStatus.GOVERNMENT_LEAD, PartyStatus.COALITION_PARTNER)
    is_gov_bill = bool(bill.sponsor_party_id and (
        bill.sponsor_party_id == party.party_id or
        party.status in (PartyStatus.GOVERNMENT_LEAD, PartyStatus.COALITION_PARTNER)
    ))
    is_no_conf = bill.is_confidence_motion and (
        "NO CONFIDENCE" in bill.title.upper()
        or "NOCONF" in bill.bill_id.upper()
        or "NIEUFNOŚĆ" in bill.title.upper()
        or "NIEUFNOŚCI" in bill.title.upper()
        or "NIEUFNOSC" in bill.title.upper()
        or "NIEUFNOSCI" in bill.title.upper()
        or "WOTUM" in bill.title.upper()
        or getattr(bill, "policy_id", None) == "NO_CONFIDENCE_MOTION"
        or "CONFIDENCE-MOTION-OPP" in bill.bill_id.upper()
        or "VOTE_OF_NO_CONFIDENCE" in bill.bill_id.upper()
    )

    gov_align = 0.0
    if is_gov_party:
        if is_no_conf:
            # Governing parties must vote AGAINST no-confidence motions
            gov_align = -1.5
        elif is_gov_bill:
            gov_align = 1.0
            if bill.is_confidence_motion:
                gov_align = 1.5
    elif party.status == PartyStatus.CONFIDENCE_AND_SUPPLY and bill.is_confidence_motion:
        gov_align = -1.0 if is_no_conf else 1.0
    elif party.status in (PartyStatus.OPPOSITION, PartyStatus.CROSSBENCH):
        if is_no_conf:
            # Opposition parties support no-confidence motions to bring down the government!
            gov_align = 1.5

    # 4. Faction conflict: if faction opposes party line, exerts negative pull
    faction_conflict = 0.0
    if faction is not None and faction.ideological_focus:
        fac_align = calculate_bill_alignment(faction.ideological_focus, bill.ideological_direction)
        # If party is FOR but faction strongly opposes, or vice versa
        if (party_dir > 0 and fac_align < -0.15) or (party_dir < 0 and fac_align > 0.15):
            faction_conflict = faction.rebellion_propensity * abs(fac_align) * party_dir

    # 5. Coalition Concessions Bonus (horse-trading impact)
    concession_bonus = 0.0
    if concessions:
        for c in concessions:
            c_target_id = (c.target_id or "").lower()
            c_target_name = (c.target_name or "").lower()
            p_id = party.party_id.lower()
            p_name = party.name.lower()
            f_id = faction.faction_id.lower() if faction else ""
            f_name = faction.name.lower() if faction else ""
            m_id = mp.mp_id.lower()
            m_name = mp.name.lower()

            is_target = (
                (c.target_type == "PARTY" and (c_target_id in (p_id, p_id.replace("the_", "").replace(" ", "_")) or c_target_name == p_name)) or
                (c.target_type == "FACTION" and faction and (c_target_id in (f_id, f_name) or c_target_name == f_name)) or
                (c.target_type == "MP" and (c_target_id in (m_id, m_name) or c_target_name == m_name))
            )
            if not is_target:
                # Check for ideological backlash if this is a competing caucus in the same party
                if faction and faction.ideological_focus and c.ideological_shift:
                    comp_align = calculate_bill_alignment(faction.ideological_focus, c.ideological_shift)
                    if comp_align < -0.3:
                        concession_bonus -= 0.15 * c.value
                continue

            if c.concession_type == ConcessionType.POLICY_CONCESSION:
                concession_bonus += 0.35 * c.value
            elif c.concession_type == ConcessionType.SPENDING_PROMISE:
                concession_bonus += 0.25 * c.value
            elif c.concession_type == ConcessionType.MINISTERIAL_PORTFOLIO:
                concession_bonus += 0.30 * c.value
            elif c.concession_type == ConcessionType.WHIP_RELIEF:
                # Whip relief relaxes leadership discipline pressure
                whip_pressure = 0.0

    # Scale loyalty dampening
    loyalty_factor = (mp.loyalty - 0.5) * 0.2  # [-0.1, +0.1]

    utility = (
        (w_ideo * ideo_alignment) +
        (w_whip * whip_pressure * party_dir) +
        (w_gov * gov_align) -
        (w_fac * faction_conflict) +
        (loyalty_factor * party_dir) +
        concession_bonus
    )

    return utility


def evaluate_majority(
    rule: MajorityRule,
    for_votes: int,
    against_votes: int,
    total_seats: int,
) -> bool:
    """
    Evaluate whether a bill satisfies the required majority rule.
    """
    votes_cast = for_votes + against_votes

    if rule == MajorityRule.SIMPLE:
        return for_votes > against_votes

    if rule == MajorityRule.ABSOLUTE:
        return for_votes > (total_seats // 2)

    if rule == MajorityRule.TWO_THIRDS:
        if votes_cast == 0:
            return False
        required = math.ceil((2.0 / 3.0) * votes_cast)
        return for_votes >= required

    if rule == MajorityRule.THREE_FIFTHS:
        if votes_cast == 0:
            return False
        required = math.ceil((3.0 / 5.0) * votes_cast)
        return for_votes >= required

    return for_votes > against_votes


def calculate_vote(
    bill: Bill,
    mps: List[MP],
    parties: Dict[str, Party],
    quorum_threshold: float = 0.50,
    concessions: Optional[List[NegotiationOffer]] = None,
) -> VoteResult:
    """
    Simulate deterministic parliamentary roll-call division on a submitted bill.
    Supports active coalition concessions (horse-trading).
    """
    total_seats = max(len(mps), sum(p.seats for p in parties.values()))
    if total_seats == 0:
        total_seats = len(mps)

    vote_records: List[VoteRecord] = []
    rebellion_records: List[RebellionRecord] = []
    minister_resignations: List[str] = []

    party_breakdown: Dict[str, Dict[str, int]] = {
        p_id: {"FOR": 0, "AGAINST": 0, "ABSTAIN": 0, "REBELS": 0}
        for p_id in parties
    }

    faction_breakdown: Dict[str, Dict[str, Any]] = {}
    for p in parties.values():
        for f in p.factions:
            faction_breakdown[f.faction_id] = {
                "name": f.name,
                "party_id": f.party_id,
                "FOR": 0,
                "AGAINST": 0,
                "ABSTAIN": 0,
                "REBELS": 0,
            }

    # Map faction lookup
    faction_map: Dict[str, Faction] = {}
    for p in parties.values():
        for f in p.factions:
            faction_map[f.faction_id] = f

    is_gov_bill = bool(bill.sponsor_party_id and (
        parties.get(bill.sponsor_party_id) and
        parties[bill.sponsor_party_id].status in (
            PartyStatus.GOVERNMENT_LEAD, PartyStatus.COALITION_PARTNER
        )
    ))

    for mp in mps:
        party = parties.get(mp.party_id)
        if not party:
            continue

        faction = faction_map.get(mp.faction_id) if mp.faction_id else None
        party_line = determine_party_line(party, bill)

        # Check for rebellion (accounting for active concessions)
        will_rebel, divergence, rebel_reason = evaluate_rebellion(
            mp=mp, bill=bill, party=party, whip=party.whip, faction=faction, concessions=concessions
        )

        utility = calculate_mp_utility(
            mp=mp, bill=bill, party=party, faction=faction, concessions=concessions
        )

        # Check for whip relief concession
        has_whip_relief = False
        if concessions:
            for c in concessions:
                if c.concession_type == ConcessionType.WHIP_RELIEF:
                    c_target_id = (c.target_id or "").lower()
                    c_target_name = (c.target_name or "").lower()
                    p_id = party.party_id.lower()
                    p_name = party.name.lower()
                    f_id = faction.faction_id.lower() if faction else ""
                    f_name = faction.name.lower() if faction else ""
                    m_id = mp.mp_id.lower()
                    m_name = mp.name.lower()
                    if (
                        (c.target_type == "PARTY" and (c_target_id in (p_id, p_id.replace("the_", "").replace(" ", "_")) or c_target_name == p_name)) or
                        (c.target_type == "FACTION" and faction and (c_target_id in (f_id, f_name) or c_target_name == f_name)) or
                        (c.target_type == "MP" and (c_target_id in (m_id, m_name) or c_target_name == m_name))
                    ):
                        has_whip_relief = True
                        break

        # Decision threshold cutoffs
        if will_rebel:
            # Rebellious MPs vote directly against party line
            choice = VoteChoice.AGAINST if party_line == VoteChoice.FOR else VoteChoice.FOR
            is_rebel = not has_whip_relief
        else:
            if utility > 0.10:
                choice = VoteChoice.FOR
            elif utility < -0.10:
                choice = VoteChoice.AGAINST
            else:
                choice = VoteChoice.ABSTAIN

            # An MP is marked as rebel if their choice opposes party line under a TWO_LINE or THREE_LINE whip
            is_rebel = (
                not has_whip_relief and
                party.whip.whip_level != WhipLevel.ONE_LINE and
                ((party_line == VoteChoice.FOR and choice == VoteChoice.AGAINST) or
                 (party_line == VoteChoice.AGAINST and choice == VoteChoice.FOR))
            )

        # Collective Cabinet Responsibility:
        # A government minister who votes AGAINST a government bill must resign!
        # Exempt during free votes (ONE_LINE) or when whip relief was explicitly granted.
        resigned_minister = False
        if mp.is_minister and is_gov_bill and choice == VoteChoice.AGAINST and party.whip.whip_level != WhipLevel.ONE_LINE and not has_whip_relief:
            resigned_minister = True
            minister_resignations.append(f"{mp.name} ({mp.portfolio or 'Cabinet Minister'})")

        # Record tally
        record = VoteRecord(
            mp_id=mp.mp_id,
            party_id=mp.party_id,
            choice=choice,
            utility=utility,
            is_rebel=is_rebel,
            resigned_minister=resigned_minister,
            reason=rebel_reason if is_rebel else ("Whip relief granted" if has_whip_relief else "Party line compliance"),
        )
        vote_records.append(record)

        party_breakdown[mp.party_id][choice.value] += 1
        if mp.faction_id and mp.faction_id in faction_breakdown:
            faction_breakdown[mp.faction_id][choice.value] += 1

        if is_rebel:
            party_breakdown[mp.party_id]["REBELS"] += 1
            if mp.faction_id and mp.faction_id in faction_breakdown:
                faction_breakdown[mp.faction_id]["REBELS"] += 1
            rebellion_records.append(RebellionRecord(
                mp_id=mp.mp_id,
                mp_name=mp.name,
                party_id=mp.party_id,
                faction_name=faction.name if faction else None,
                choice=choice,
                ideological_divergence=divergence,
                loyalty=mp.loyalty,
                reason=rebel_reason,
            ))

    for_votes = sum(1 for r in vote_records if r.choice == VoteChoice.FOR)
    against_votes = sum(1 for r in vote_records if r.choice == VoteChoice.AGAINST)
    abstain_votes = sum(1 for r in vote_records if r.choice == VoteChoice.ABSTAIN)
    total_cast = for_votes + against_votes + abstain_votes

    # Quorum check
    quorum_met = (total_cast >= math.ceil(total_seats * quorum_threshold)) if total_seats > 0 else False

    # Majority evaluation
    if not quorum_met:
        passed = False
        message = f"Failed to meet quorum requirement ({total_cast}/{total_seats} present, threshold {quorum_threshold:.0%})"
    else:
        passed = evaluate_majority(
            rule=bill.voting_rule,
            for_votes=for_votes,
            against_votes=against_votes,
            total_seats=total_seats,
        )
        status_str = "PASSED" if passed else "DEFEATED"
        message = f"Bill {status_str} under {bill.voting_rule.value} majority rule ({for_votes} FOR, {against_votes} AGAINST)"

    # Confidence motion impact
    is_no_conf = bill.is_confidence_motion and (
        "NO CONFIDENCE" in bill.title.upper()
        or "NOCONF" in bill.bill_id.upper()
        or "NIEUFNOŚĆ" in bill.title.upper()
        or "NIEUFNOŚCI" in bill.title.upper()
        or "NIEUFNOSC" in bill.title.upper()
        or "NIEUFNOSCI" in bill.title.upper()
        or "WOTUM" in bill.title.upper()
        or getattr(bill, "policy_id", None) == "NO_CONFIDENCE_MOTION"
        or "CONFIDENCE-MOTION-OPP" in bill.bill_id.upper()
        or "VOTE_OF_NO_CONFIDENCE" in bill.bill_id.upper()
    )
    government_collapsed = False
    if bill.is_confidence_motion:
        if is_no_conf:
            government_collapsed = passed
            if government_collapsed:
                message += " | GOVERNMENT COLLAPSED: No-confidence motion carried"
        else:
            government_collapsed = not passed
            if government_collapsed:
                message += " | GOVERNMENT COLLAPSED: Prime Minister lost affirmative confidence division"

    return VoteResult(
        bill_id=bill.bill_id,
        passed=passed,
        for_votes=for_votes,
        against_votes=against_votes,
        abstain_votes=abstain_votes,
        total_cast=total_cast,
        total_seats=total_seats,
        quorum_met=quorum_met,
        majority_rule=bill.voting_rule,
        party_breakdown=party_breakdown,
        faction_breakdown=faction_breakdown,
        records=vote_records,
        rebellions=rebellion_records,
        minister_resignations=minister_resignations,
        government_collapsed=government_collapsed,
        message=message,
    )
