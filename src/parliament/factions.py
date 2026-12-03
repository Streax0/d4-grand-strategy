"""
src/parliament/factions.py
Ideological distance calculations, faction caucus dynamics, and backbench rebellion evaluation.
"""

from __future__ import annotations
import math
from typing import Dict, List, Optional, Tuple
from src.parliament.models import (
    MP,
    Bill,
    ConcessionType,
    Faction,
    NegotiationOffer,
    NegotiationResult,
    ParliamentState,
    Party,
    PartyStatus,
    VoteChoice,
    Whip,
    WhipLevel,
)


def calculate_ideological_distance(v1: Dict[str, float], v2: Dict[str, float]) -> float:
    """
    Calculate normalized Euclidean distance between two multidimensional ideology vectors.
    Returns float in range [0.0, 1.0].
    """
    all_keys = set(v1.keys()) | set(v2.keys())
    if not all_keys:
        return 0.0

    sum_sq = 0.0
    for k in all_keys:
        val1 = v1.get(k, 0.0)
        val2 = v2.get(k, 0.0)
        diff = val1 - val2
        sum_sq += diff * diff

    # Max possible difference along any dimension is 2.0 (range -1.0 to +1.0)
    max_dist = math.sqrt(len(all_keys) * 4.0)
    return min(1.0, math.sqrt(sum_sq) / max_dist) if max_dist > 0 else 0.0


def calculate_cosine_similarity(v1: Dict[str, float], v2: Dict[str, float]) -> float:
    """
    Calculate cosine similarity between two multidimensional ideology vectors.
    Returns float in range [-1.0, 1.0]. Returns 0.0 if either vector has zero magnitude.
    """
    all_keys = set(v1.keys()) | set(v2.keys())
    if not all_keys:
        return 0.0

    dot = 0.0
    norm1_sq = 0.0
    norm2_sq = 0.0

    for k in all_keys:
        val1 = v1.get(k, 0.0)
        val2 = v2.get(k, 0.0)
        dot += val1 * val2
        norm1_sq += val1 * val1
        norm2_sq += val2 * val2

    if norm1_sq <= 1e-12 or norm2_sq <= 1e-12:
        return 0.0

    similarity = dot / (math.sqrt(norm1_sq) * math.sqrt(norm2_sq))
    return max(-1.0, min(1.0, similarity))


def calculate_bill_alignment(mp_ideology: Dict[str, float], bill_direction: Dict[str, float]) -> float:
    """
    Calculate how strongly an MP's ideology aligns with a bill's directional shift.
    Positive values mean the MP favors the bill's direction; negative values mean opposition.
    Returns float in range [-1.0, 1.0].
    """
    if not bill_direction:
        return 0.0

    shared_keys = [k for k in bill_direction if k in mp_ideology]
    if not shared_keys:
        # If no overlapping explicit dimensions, neutral
        return 0.0

    weighted_alignment = 0.0
    total_weight = 0.0

    for k in shared_keys:
        shift = bill_direction[k]
        pos = mp_ideology[k]
        # Alignment is positive if MP position and bill shift have the same sign
        weighted_alignment += pos * shift
        total_weight += abs(shift)

    if total_weight <= 1e-9:
        return 0.0

    return max(-1.0, min(1.0, weighted_alignment / total_weight))


def determine_party_line(party: Party, bill: Bill) -> VoteChoice:
    """
    Determine the official party voting instruction (the whip line) for a given bill.
    """
    # Sponsoring party always supports its own bill
    if bill.sponsor_party_id == party.party_id:
        return VoteChoice.FOR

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

    # Confidence Motions
    if bill.is_confidence_motion:
        if is_no_conf:
            # Government and coalition partners always whip AGAINST no-confidence motions
            if party.status in (PartyStatus.GOVERNMENT_LEAD, PartyStatus.COALITION_PARTNER):
                return VoteChoice.AGAINST
            elif party.status == PartyStatus.CONFIDENCE_AND_SUPPLY:
                return VoteChoice.AGAINST
            else:
                return VoteChoice.FOR
        else:
            # Affirmative government confidence vote
            if party.status in (
                PartyStatus.GOVERNMENT_LEAD,
                PartyStatus.COALITION_PARTNER,
                PartyStatus.CONFIDENCE_AND_SUPPLY,
            ):
                return VoteChoice.FOR
            else:
                return VoteChoice.AGAINST

    # Standard Legislation: Government-sponsored bill
    is_gov_bill = bool(bill.sponsor_party_id and (
        party.status in (PartyStatus.GOVERNMENT_LEAD, PartyStatus.COALITION_PARTNER)
    ))

    if is_gov_bill:
        gov_alignment = calculate_bill_alignment(party.base_ideology, bill.ideological_direction)
        if gov_alignment < -0.65:
            return VoteChoice.AGAINST
        return VoteChoice.FOR

    if party.status == PartyStatus.CONFIDENCE_AND_SUPPLY:
        if "BUDGET" in bill.department.upper() or "ECONOMY" in bill.department.upper():
            return VoteChoice.FOR
        align = calculate_bill_alignment(party.base_ideology, bill.ideological_direction)
        return VoteChoice.FOR if align > 0.15 else VoteChoice.AGAINST

    # Opposition or Crossbench
    opp_alignment = calculate_bill_alignment(party.base_ideology, bill.ideological_direction)
    if opp_alignment > 0.35:
        return VoteChoice.FOR
    return VoteChoice.AGAINST


def evaluate_rebellion(
    mp: MP,
    bill: Bill,
    party: Party,
    whip: Whip,
    faction: Optional[Faction] = None,
    concessions: Optional[List[NegotiationOffer]] = None,
) -> Tuple[bool, float, str]:
    """
    Evaluate whether an individual MP will break the party whip line (rebel).
    Accounts for active coalition concessions (horse-trading).
    
    Returns:
        (will_rebel: bool, divergence: float, reason: str)
    """
    party_line = determine_party_line(party, bill)

    # Free votes (ONE_LINE) have no party whip; voting is by personal conscience, not rebellion
    if whip.whip_level == WhipLevel.ONE_LINE:
        return False, 0.0, "Free vote (One-Line Whip)"

    # Check for whip relief concession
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
                    return False, 0.0, "Whip relief granted under coalition agreement"

    # Calculate ideological alignment of the MP with the bill
    mp_alignment = calculate_bill_alignment(mp.ideology_vector, bill.ideological_direction)

    # Calculate faction pressure if MP is a member of an organized caucus
    faction_pressure = 0.0
    faction_alignment = 0.0
    if faction is not None and faction.ideological_focus:
        faction_alignment = calculate_bill_alignment(faction.ideological_focus, bill.ideological_direction)
        # If faction's stance contradicts party line, faction exerts rebellion pressure
        if (party_line == VoteChoice.FOR and faction_alignment < -0.2) or (
            party_line == VoteChoice.AGAINST and faction_alignment > 0.2
        ):
            faction_pressure = faction.rebellion_propensity * abs(faction_alignment)

    # Compute personal ideological divergence against party position
    # If party wants FOR but MP opposes (mp_alignment < 0) -> divergence is positive
    # If party wants AGAINST but MP favors (mp_alignment > 0) -> divergence is positive
    if party_line == VoteChoice.FOR:
        divergence = -mp_alignment  # Positive divergence means MP strongly disagrees with party FOR
    else:
        divergence = mp_alignment   # Positive divergence means MP disagrees with party AGAINST

    # Effective resistance to party line
    whip_strength = whip.calculate_pressure(mp, bill)
    loyalty_resistance = (mp.loyalty * 0.5) + (whip_strength * 0.5)

    # Confidence motions increase obedience significantly (+0.30)
    if bill.is_confidence_motion:
        loyalty_resistance += 0.30

    # Dampen divergence and boost resistance from active concessions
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
                # Competing faction backlash on conflicting policy amendments
                if faction and faction.ideological_focus and c.ideological_shift:
                    comp_align = calculate_bill_alignment(faction.ideological_focus, c.ideological_shift)
                    if comp_align < -0.3:
                        divergence = min(1.0, divergence + (0.20 * c.value))
                        faction_pressure = min(1.0, faction_pressure + (0.25 * c.value))
                continue

            if c.concession_type == ConcessionType.POLICY_CONCESSION:
                faction_pressure = max(0.0, faction_pressure - (0.70 * c.value))
                divergence = max(-1.0, divergence - (0.40 * c.value))
            elif c.concession_type == ConcessionType.SPENDING_PROMISE:
                loyalty_resistance += 0.25 * c.value
            elif c.concession_type == ConcessionType.MINISTERIAL_PORTFOLIO:
                loyalty_resistance += 0.35 * c.value

    # Net rebellion score: positive indicates rebellion impulse overcomes party discipline
    net_rebellion_score = (divergence * 0.60) + (faction_pressure * 0.40) - loyalty_resistance

    if net_rebellion_score > 0.05:
        # MP rebels against party instruction!
        target_choice = VoteChoice.AGAINST if party_line == VoteChoice.FOR else VoteChoice.FOR
        reason = (
            f"Ideological divergence ({divergence:+.2f}) and faction pressure ({faction_pressure:.2f}) "
            f"exceeded whip resistance ({loyalty_resistance:.2f})"
        )
        return True, divergence, reason

    return False, divergence, "Complied with party whip"


def apply_negotiation_concession(parliament: ParliamentState, offer: NegotiationOffer) -> None:
    """
    Apply an accepted negotiation offer directly to the parliament state.
    Modifies MP loyalty, ministerial appointments, or faction rebellion propensity.
    """
    if offer not in parliament.active_concessions:
        parliament.active_concessions.append(offer)

    target_mps: List[MP] = []
    c_target_id = (offer.target_id or "").lower()
    c_target_name = (offer.target_name or "").lower()

    if offer.target_type == "MP":
        target_mps = [m for m in parliament.mps if m.mp_id.lower() == c_target_id or (c_target_name and m.name.lower() == c_target_name)]
    elif offer.target_type == "FACTION":
        # Find matching faction
        matched_faction: Optional[Faction] = None
        for party in parliament.parties.values():
            for f in party.factions:
                if f.faction_id.lower() == c_target_id or f.name.lower() in (c_target_id, c_target_name):
                    matched_faction = f
                    f.rebellion_propensity = max(0.05, f.rebellion_propensity - (0.40 * offer.value))
                    break
            if matched_faction:
                break

        target_mps = [
            m for m in parliament.mps
            if (matched_faction and m.faction_id == matched_faction.faction_id)
            or (m.faction_id and m.faction_id.lower() in (c_target_id, c_target_name))
        ]
    elif offer.target_type == "PARTY":
        clean_target = c_target_id.replace("the_", "").replace(" ", "_")
        target_mps = [
            m for m in parliament.mps
            if m.party_id.lower() == c_target_id
            or m.party_id.lower().replace("the_", "").replace(" ", "_") == clean_target
            or (c_target_name and parliament.parties.get(m.party_id) and parliament.parties[m.party_id].name.lower() == c_target_name)
        ]

    if offer.concession_type == ConcessionType.MINISTERIAL_PORTFOLIO:
        if offer.target_type == "MP":
            for mp in target_mps:
                mp.is_minister = True
                mp.portfolio = offer.portfolio_name or "Minister of State"
                mp.loyalty = min(1.0, mp.loyalty + (0.25 * offer.value))
        else:
            # For FACTION or PARTY: appoint lead MP to cabinet, give party/faction MPs coalition loyalty boost
            if target_mps:
                lead_mp = target_mps[0]
                lead_mp.is_minister = True
                lead_mp.portfolio = offer.portfolio_name or "Minister of State"
                lead_mp.loyalty = min(1.0, lead_mp.loyalty + (0.25 * offer.value))
                for mp in target_mps[1:]:
                    mp.loyalty = min(1.0, mp.loyalty + (0.15 * offer.value))
    elif offer.concession_type == ConcessionType.SPENDING_PROMISE:
        for mp in target_mps:
            mp.loyalty = min(1.0, mp.loyalty + (0.20 * offer.value))
    elif offer.concession_type == ConcessionType.POLICY_CONCESSION:
        for mp in target_mps:
            mp.loyalty = min(1.0, mp.loyalty + (0.10 * offer.value))


def evaluate_negotiation_offer(
    bill: Bill,
    offer: NegotiationOffer,
    parliament: ParliamentState,
    available_pc: int = 100,
) -> NegotiationResult:
    """
    Evaluate an executive concession offer during coalition horse-trading.
    Determines whether the target accepts, calculates vote shifts, and logs dialogue.
    """
    if available_pc < offer.cost_pc:
        return NegotiationResult(
            offer=offer,
            accepted=False,
            dialogue=f"Insufficient political capital ({available_pc} PC available, {offer.cost_pc} PC required).",
            cost_paid=0,
        )

    # Locate target entity
    target_mps: List[MP] = []
    target_name = offer.target_name or offer.target_id
    faction_target: Optional[Faction] = None
    party_target: Optional[Party] = None

    if offer.target_type == "FACTION":
        for party in parliament.parties.values():
            for f in party.factions:
                if f.faction_id.lower() == offer.target_id.lower() or \
                   f.name.lower() == offer.target_id.lower():
                    faction_target = f
                    target_name = f.name
                    target_mps = [m for m in parliament.mps if m.faction_id == f.faction_id or m.mp_id in f.member_ids]
                    party_target = party
                    # Canonicalize offer target
                    offer.target_id = f.faction_id
                    offer.target_name = f.name
                    break
        if not faction_target:
            return NegotiationResult(offer=offer, accepted=False, dialogue=f"Faction '{offer.target_id}' not found.")

    elif offer.target_type == "PARTY":
        clean_target = offer.target_id.lower().replace("the_", "").replace(" ", "_")
        for pid, p in parliament.parties.items():
            clean_pid = pid.lower().replace("the_", "").replace(" ", "_")
            if pid.lower() == offer.target_id.lower() or \
               clean_pid == clean_target or \
               p.name.lower() == offer.target_id.lower():
                party_target = p
                offer.target_id = p.party_id
                offer.target_name = p.name
                break
        if not party_target:
            return NegotiationResult(offer=offer, accepted=False, dialogue=f"Party '{offer.target_id}' not found.")
        target_name = party_target.name
        target_mps = [m for m in parliament.mps if m.party_id == party_target.party_id]

    elif offer.target_type == "MP":
        for m in parliament.mps:
            if m.mp_id.lower() == offer.target_id.lower() or m.name.lower() == offer.target_id.lower():
                target_mps = [m]
                target_name = m.name
                offer.target_id = m.mp_id
                offer.target_name = m.name
                party_target = parliament.parties.get(m.party_id)
                break
        if not target_mps:
            return NegotiationResult(offer=offer, accepted=False, dialogue=f"MP '{offer.target_id}' not found.")

    # Evaluate acceptance conditions
    accepted = False
    dialogue = ""

    if offer.concession_type == ConcessionType.MINISTERIAL_PORTFOLIO:
        # Ministerial portfolios carry immense prestige; accepted unless target is radical opposition
        if party_target and party_target.status == PartyStatus.OPPOSITION and offer.value < 0.6:
            accepted = False
            dialogue = f"{target_name} declined the ministerial portfolio to avoid being co-opted by the government."
        else:
            accepted = True
            dialogue = f"{target_name} accepted the appointment to the Cabinet ({offer.portfolio_name or 'Minister of State'}) and committed to collective responsibility."

    elif offer.concession_type == ConcessionType.SPENDING_PROMISE:
        # Spending promises are accepted if offer value meets expectations
        if offer.value >= 0.25:
            accepted = True
            dialogue = f"{target_name} welcomed the constituency spending commitment of {offer.description} and pledged floor support."
        else:
            accepted = False
            dialogue = f"{target_name} dismissed the funding promise as insufficient to offset policy concerns."

    elif offer.concession_type == ConcessionType.POLICY_CONCESSION:
        # Policy concessions: evaluate alignment with target focus
        target_focus = faction_target.ideological_focus if faction_target else (party_target.base_ideology if party_target else {})
        align = calculate_bill_alignment(target_focus, offer.ideological_shift) if offer.ideological_shift else offer.value

        if align >= 0.0 or offer.value >= 0.40:
            accepted = True
            dialogue = f"{target_name} agreed to the legislative compromise ({offer.description}) and withdrew rebellion threats."
        else:
            accepted = False
            dialogue = f"{target_name} rejected the policy concession as incompatible with core principles."

    elif offer.concession_type == ConcessionType.WHIP_RELIEF:
        accepted = True
        dialogue = f"{target_name} gratefully accepted the relaxation of party whip pressure."

    if not accepted:
        return NegotiationResult(
            offer=offer,
            accepted=False,
            persuaded_mp_ids=[],
            votes_gained=0,
            stability_delta=-0.02,
            dialogue=dialogue,
            cost_paid=0,
        )

    # Concession Accepted: Apply to state and calculate vote shifts
    apply_negotiation_concession(parliament, offer)
    persuaded_ids = [m.mp_id for m in target_mps]
    votes_gained = len(target_mps)
    stability_delta = round(min(0.20, 0.05 + (0.10 * offer.value)), 3)

    return NegotiationResult(
        offer=offer,
        accepted=True,
        persuaded_mp_ids=persuaded_ids,
        votes_gained=votes_gained,
        stability_delta=stability_delta,
        dialogue=dialogue,
        cost_paid=offer.cost_pc,
    )


def suggest_coalition_deals(
    bill: Bill,
    parliament: ParliamentState,
    max_deals: int = 4,
) -> List[NegotiationOffer]:
    """
    Generate intelligent, ranked negotiation concession suggestions to sway dissenting
    caucuses or coalition partners before a vote on the submitted bill.
    """
    deals: List[NegotiationOffer] = []
    deal_counter = 1

    # 1. Check factions within governing coalition parties
    gov_party_ids = set(parliament.governing_coalition)
    for p_id in gov_party_ids:
        party = parliament.parties.get(p_id)
        if not party:
            continue

        for faction in party.factions:
            # Check if faction opposes bill direction
            fac_align = calculate_bill_alignment(faction.ideological_focus, bill.ideological_direction)
            if fac_align < 0.1:
                # Suggest a targeted policy concession matching faction's primary trait
                top_trait = max(faction.ideological_focus.items(), key=lambda x: abs(x[1])) if faction.ideological_focus else ("Socialism", 0.5)
                dim, sign = top_trait

                deals.append(NegotiationOffer(
                    offer_id=f"DEAL-FAC-{deal_counter:02d}",
                    target_type="FACTION",
                    target_id=faction.faction_id,
                    target_name=faction.name,
                    concession_type=ConcessionType.POLICY_CONCESSION,
                    description=f"{dim} Protection Amendment for {faction.name}",
                    cost_pc=12,
                    value=0.6,
                    ideological_shift={dim: sign * 0.8},
                ))
                deal_counter += 1

                # Suggest a spending promise as an alternative
                deals.append(NegotiationOffer(
                    offer_id=f"DEAL-SPEND-{deal_counter:02d}",
                    target_type="FACTION",
                    target_id=faction.faction_id,
                    target_name=faction.name,
                    concession_type=ConcessionType.SPENDING_PROMISE,
                    description=f"Regional Infrastructure & Grant Allocation for {faction.name}",
                    cost_pc=15,
                    value=0.7,
                ))
                deal_counter += 1

    # 2. Check coalition partners or crossbench parties
    for p_id, party in parliament.parties.items():
        if party.status in (PartyStatus.COALITION_PARTNER, PartyStatus.CONFIDENCE_AND_SUPPLY, PartyStatus.CROSSBENCH):
            p_align = calculate_bill_alignment(party.base_ideology, bill.ideological_direction)
            if p_align < 0.2:
                if party.status == PartyStatus.CROSSBENCH:
                    deals.append(NegotiationOffer(
                        offer_id=f"DEAL-CROSS-{deal_counter:02d}",
                        target_type="PARTY",
                        target_id=party.party_id,
                        target_name=party.name,
                        concession_type=ConcessionType.SPENDING_PROMISE,
                        description=f"Crossbench Regional Infrastructure Allocation for {party.name}",
                        cost_pc=14,
                        value=0.65,
                    ))
                    deal_counter += 1
                else:
                    deals.append(NegotiationOffer(
                        offer_id=f"DEAL-CAB-{deal_counter:02d}",
                        target_type="PARTY",
                        target_id=party.party_id,
                        target_name=party.name,
                        concession_type=ConcessionType.MINISTERIAL_PORTFOLIO,
                        description=f"Cabinet Portfolio Appointment for Senior {party.name} Leader",
                        cost_pc=18,
                        value=0.8,
                        portfolio_name=f"Secretary of State for {bill.department.capitalize()}",
                    ))
                    deal_counter += 1

    return deals[:max_deals]
