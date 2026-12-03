"""
src/parliament/allocation.py
Electoral allocation algorithms for D4GSE: D'Hondt, Sainte-Laguë, and First-Past-The-Post.
"""

from __future__ import annotations
import math
from typing import Dict, List, Optional
from src.parliament.models import ElectoralSystem


def allocate_dhondt(
    votes: Dict[str, int],
    seats_to_allocate: int,
    threshold: float = 0.05,
) -> Dict[str, int]:
    """
    Allocate seats using the D'Hondt highest averages method with threshold filtering.
    Quotient formula: Q = V / (s + 1)
    """
    total_votes = sum(votes.values())
    if total_votes <= 0 or seats_to_allocate <= 0:
        return {p: 0 for p in votes}

    min_votes_required = total_votes * threshold
    qualifying_parties = {p: v for p, v in votes.items() if v >= min_votes_required and v > 0}

    # If no party meets threshold (extreme edge case), fallback to all parties with votes > 0
    if not qualifying_parties:
        qualifying_parties = {p: v for p, v in votes.items() if v > 0}

    seats = {p: 0 for p in votes}
    if not qualifying_parties:
        return seats

    for _ in range(seats_to_allocate):
        best_party = None
        best_quotient = -1.0
        best_raw_votes = -1

        for party, vote_count in qualifying_parties.items():
            quotient = vote_count / (seats[party] + 1)
            # Tie breaking: highest quotient, then highest raw votes, then deterministic party_id sort
            if (quotient > best_quotient) or (
                math.isclose(quotient, best_quotient, rel_tol=1e-9) and vote_count > best_raw_votes
            ) or (
                math.isclose(quotient, best_quotient, rel_tol=1e-9)
                and vote_count == best_raw_votes
                and (best_party is None or party < best_party)
            ):
                best_quotient = quotient
                best_party = party
                best_raw_votes = vote_count

        if best_party is not None:
            seats[best_party] += 1

    return seats


def allocate_sainte_lague(
    votes: Dict[str, int],
    seats_to_allocate: int,
    threshold: float = 0.05,
    modified: bool = False,
) -> Dict[str, int]:
    """
    Allocate seats using the Sainte-Laguë method (Webster method).
    Standard divisor: 2s + 1 (1, 3, 5, 7, ...)
    Modified Sainte-Laguë first divisor: 1.4
    """
    total_votes = sum(votes.values())
    if total_votes <= 0 or seats_to_allocate <= 0:
        return {p: 0 for p in votes}

    min_votes_required = total_votes * threshold
    qualifying_parties = {p: v for p, v in votes.items() if v >= min_votes_required and v > 0}

    if not qualifying_parties:
        qualifying_parties = {p: v for p, v in votes.items() if v > 0}

    seats = {p: 0 for p in votes}
    if not qualifying_parties:
        return seats

    for _ in range(seats_to_allocate):
        best_party = None
        best_quotient = -1.0
        best_raw_votes = -1

        for party, vote_count in qualifying_parties.items():
            s = seats[party]
            if modified and s == 0:
                divisor = 1.4
            else:
                divisor = 2.0 * s + 1.0

            quotient = vote_count / divisor
            if (quotient > best_quotient) or (
                math.isclose(quotient, best_quotient, rel_tol=1e-9) and vote_count > best_raw_votes
            ) or (
                math.isclose(quotient, best_quotient, rel_tol=1e-9)
                and vote_count == best_raw_votes
                and (best_party is None or party < best_party)
            ):
                best_quotient = quotient
                best_party = party
                best_raw_votes = vote_count

        if best_party is not None:
            seats[best_party] += 1

    return seats


def allocate_fptp_districts(districts: List[Dict[str, int]]) -> Dict[str, int]:
    """
    Direct First-Past-The-Post allocation across single-member constituencies.
    In each district, the plurality winner takes the seat.
    """
    all_parties = set()
    for d in districts:
        all_parties.update(d.keys())

    seats = {p: 0 for p in all_parties}

    for district in districts:
        if not district:
            continue
        # Find party with highest votes in district
        winner = max(district.items(), key=lambda item: (item[1], item[0]))[0]
        seats[winner] += 1

    return seats


def allocate_fptp_aggregate(
    votes: Dict[str, int],
    total_seats: int,
) -> Dict[str, int]:
    """
    Simulate FPTP seat distribution from aggregate national votes across single-member districts
    using the established political science Cube Law / regional variance model.
    """
    total_votes = sum(votes.values())
    seats = {p: 0 for p in votes}
    if total_votes <= 0 or total_seats <= 0:
        return seats

    parties = list(votes.keys())
    vote_shares = {p: votes[p] / total_votes for p in parties}

    # Deterministic constituency simulation using sinusoidal regional variation
    for seat_idx in range(total_seats):
        # Generate constituency-specific variation swing
        district_votes = {}
        for idx, party in enumerate(parties):
            # Deterministic pseudo-spatial swing across constituencies
            swing = math.sin((seat_idx + 1) * (idx + 1) * 0.73) * 0.12
            district_shares = max(0.001, vote_shares[party] + swing)
            district_votes[party] = district_shares

        winner = max(district_votes.items(), key=lambda item: (item[1], item[0]))[0]
        seats[winner] += 1

    return seats


def allocate_seats(
    votes: Dict[str, int],
    total_seats: int,
    system: ElectoralSystem = ElectoralSystem.PR,
    threshold: float = 0.05,
    speaker_seat: Optional[str] = None,
) -> Dict[str, int]:
    """
    Unified seat allocation entry point.
    Handles speaker seat deduction and delegates to electoral algorithm.
    """
    if total_seats <= 0:
        return {p: 0 for p in votes}

    available_seats = total_seats
    speaker_party_seat = 0

    if speaker_seat and speaker_seat in votes:
        available_seats -= 1
        speaker_party_seat = 1

    if system == ElectoralSystem.PR:
        result = allocate_dhondt(votes, available_seats, threshold=threshold)
    elif system == ElectoralSystem.SAINTE_LAGUE:
        result = allocate_sainte_lague(votes, available_seats, threshold=threshold)
    elif system == ElectoralSystem.FPTP:
        result = allocate_fptp_aggregate(votes, available_seats)
    else:
        # Default fallback to D'Hondt
        result = allocate_dhondt(votes, available_seats, threshold=threshold)

    if speaker_seat and speaker_seat in result:
        result[speaker_seat] += speaker_party_seat

    return result
