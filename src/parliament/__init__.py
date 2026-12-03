"""
src/parliament/__init__.py
Public API exports for the D4GSE Parliamentary Data & State Model.
"""

from src.parliament.models import (
    ElectoralSystem,
    PartyStatus,
    WhipLevel,
    MajorityRule,
    VoteChoice,
    Faction,
    Whip,
    MP,
    Party,
    Bill,
    VoteRecord,
    RebellionRecord,
    VoteResult,
    SeatAllocation,
    ParliamentState,
)
from src.parliament.allocation import (
    allocate_seats,
    allocate_dhondt,
    allocate_sainte_lague,
    allocate_fptp_districts,
    allocate_fptp_aggregate,
)
from src.parliament.factions import (
    calculate_ideological_distance,
    calculate_cosine_similarity,
    calculate_bill_alignment,
    determine_party_line,
    evaluate_rebellion,
)
from src.parliament.voting import (
    calculate_mp_utility,
    evaluate_majority,
    calculate_vote,
)
from src.parliament.confidence import (
    create_no_confidence_motion,
    create_government_confidence_vote,
    evaluate_confidence,
    evaluate_coalition_stability,
)

__all__ = [
    # Enums
    "ElectoralSystem",
    "PartyStatus",
    "WhipLevel",
    "MajorityRule",
    "VoteChoice",
    # Dataclasses
    "Faction",
    "Whip",
    "MP",
    "Party",
    "Bill",
    "VoteRecord",
    "RebellionRecord",
    "VoteResult",
    "SeatAllocation",
    "ParliamentState",
    # Allocation
    "allocate_seats",
    "allocate_dhondt",
    "allocate_sainte_lague",
    "allocate_fptp_districts",
    "allocate_fptp_aggregate",
    # Factions
    "calculate_ideological_distance",
    "calculate_cosine_similarity",
    "calculate_bill_alignment",
    "determine_party_line",
    "evaluate_rebellion",
    # Voting
    "calculate_mp_utility",
    "evaluate_majority",
    "calculate_vote",
    # Confidence
    "create_no_confidence_motion",
    "create_government_confidence_vote",
    "evaluate_confidence",
    "evaluate_coalition_stability",
]
