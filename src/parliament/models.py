"""
src/parliament/models.py
Core dataclasses and enums for the Parliamentary Data & State Model in D4GSE.
"""

from __future__ import annotations
from dataclasses import dataclass, field
from enum import Enum
from typing import Dict, List, Optional, Tuple, Any


class ElectoralSystem(str, Enum):
    """Supported electoral allocation systems."""
    PR = "PR"                      # Proportional Representation (D'Hondt / Sainte-Laguë)
    FPTP = "FPTP"                  # First-Past-The-Post (Plurality)
    STV = "STV"                    # Single Transferable Vote
    SAINTE_LAGUE = "SAINTE_LAGUE"  # Pure Sainte-Laguë


class PartyStatus(str, Enum):
    """Role and status of a political party in the legislature."""
    GOVERNMENT_LEAD = "GOVERNMENT_LEAD"              # Senior governing party (holds Prime Minister)
    COALITION_PARTNER = "COALITION_PARTNER"          # Formal coalition partner in cabinet
    CONFIDENCE_AND_SUPPLY = "CONFIDENCE_AND_SUPPLY"  # External legislative support
    OPPOSITION = "OPPOSITION"                        # Formal parliamentary opposition
    CROSSBENCH = "CROSSBENCH"                        # Non-aligned independents or minor parties


class WhipLevel(str, Enum):
    """Enforcement level of the party whip on a legislative vote."""
    ONE_LINE = "ONE_LINE"      # Free vote / conscience vote. Party recommendation only, no sanctions.
    TWO_LINE = "TWO_LINE"      # Standard party policy vote. Rebel MPs face disciplinary warnings.
    THREE_LINE = "THREE_LINE"  # Strict party directive. Rebellions risk expulsion from the parliamentary group.


class MajorityRule(str, Enum):
    """Required majority threshold for bill enactment."""
    SIMPLE = "SIMPLE"              # More FOR votes than AGAINST votes (abstentions excluded)
    ABSOLUTE = "ABSOLUTE"          # FOR votes > 50% of total parliamentary seats
    TWO_THIRDS = "TWO_THIRDS"      # FOR votes >= 66.67% of votes cast
    THREE_FIFTHS = "THREE_FIFTHS"  # FOR votes >= 60.0% of votes cast


class VoteChoice(str, Enum):
    """Recorded vote choice of an individual Member of Parliament."""
    FOR = "FOR"
    AGAINST = "AGAINST"
    ABSTAIN = "ABSTAIN"


class ConcessionType(str, Enum):
    """Types of concessions offered during coalition horse-trading."""
    POLICY_CONCESSION = "POLICY_CONCESSION"          # Ideological amendment / legislative policy concession
    SPENDING_PROMISE = "SPENDING_PROMISE"            # Budget allocation to constituency or faction priority
    MINISTERIAL_PORTFOLIO = "MINISTERIAL_PORTFOLIO"  # Appointment to Cabinet / Ministerial post
    WHIP_RELIEF = "WHIP_RELIEF"                      # Free vote or relaxation of disciplinary sanctions


@dataclass
class NegotiationOffer:
    """An executive concession offered to sway a party, faction, or MP before a division."""
    offer_id: str
    target_type: str                            # "PARTY", "FACTION", "MP"
    target_id: str                              # party_id, faction_id, or mp_id
    concession_type: ConcessionType
    description: str
    cost_pc: int = 10                           # Political capital expenditure required
    value: float = 0.5                          # Magnitude / generosity of concession [0.1, 1.0]
    ideological_shift: Dict[str, float] = field(default_factory=dict)
    portfolio_name: Optional[str] = None
    target_name: str = ""

    def to_dict(self) -> Dict[str, Any]:
        return {
            "offer_id": self.offer_id,
            "target_type": self.target_type,
            "target_id": self.target_id,
            "target_name": self.target_name,
            "concession_type": self.concession_type.value,
            "description": self.description,
            "cost_pc": self.cost_pc,
            "value": self.value,
            "ideological_shift": dict(self.ideological_shift),
            "portfolio_name": self.portfolio_name,
        }

    @classmethod
    def from_dict(cls, data: Dict[str, Any]) -> NegotiationOffer:
        ctype = data.get("concession_type", ConcessionType.POLICY_CONCESSION.value)
        if isinstance(ctype, ConcessionType):
            ctype_val = ctype
        else:
            ctype_val = ConcessionType(ctype)
        return cls(
            offer_id=data["offer_id"],
            target_type=data.get("target_type", "FACTION"),
            target_id=data["target_id"],
            target_name=data.get("target_name", ""),
            concession_type=ctype_val,
            description=data.get("description", ""),
            cost_pc=int(data.get("cost_pc", 10)),
            value=float(data.get("value", 0.5)),
            ideological_shift=data.get("ideological_shift", {}),
            portfolio_name=data.get("portfolio_name"),
        )


@dataclass
class NegotiationResult:
    """Outcome of an evaluated coalition negotiation offer."""
    offer: NegotiationOffer
    accepted: bool
    persuaded_mp_ids: List[str] = field(default_factory=list)
    votes_gained: int = 0
    stability_delta: float = 0.0
    dialogue: str = ""
    cost_paid: int = 0

    def to_dict(self) -> Dict[str, Any]:
        return {
            "offer": self.offer.to_dict(),
            "accepted": self.accepted,
            "persuaded_mp_ids": list(self.persuaded_mp_ids),
            "votes_gained": self.votes_gained,
            "stability_delta": self.stability_delta,
            "dialogue": self.dialogue,
            "cost_paid": self.cost_paid,
        }

    @classmethod
    def from_dict(cls, data: Dict[str, Any]) -> NegotiationResult:
        return cls(
            offer=NegotiationOffer.from_dict(data["offer"]),
            accepted=bool(data["accepted"]),
            persuaded_mp_ids=list(data.get("persuaded_mp_ids", [])),
            votes_gained=int(data.get("votes_gained", 0)),
            stability_delta=float(data.get("stability_delta", 0.0)),
            dialogue=data.get("dialogue", ""),
            cost_paid=int(data.get("cost_paid", 0)),
        )


@dataclass
class Faction:
    """An ideological faction or organized caucus within a political party."""
    faction_id: str
    party_id: str
    name: str
    ideological_focus: Dict[str, float] = field(default_factory=dict)
    rebellion_propensity: float = 0.5  # Sensitivity to party line divergence [0.0, 1.0]
    member_ids: List[str] = field(default_factory=list)

    def to_dict(self) -> Dict[str, Any]:
        return {
            "faction_id": self.faction_id,
            "party_id": self.party_id,
            "name": self.name,
            "ideological_focus": dict(self.ideological_focus),
            "rebellion_propensity": self.rebellion_propensity,
            "member_ids": list(self.member_ids),
        }

    @classmethod
    def from_dict(cls, data: Dict[str, Any]) -> Faction:
        return cls(
            faction_id=data["faction_id"],
            party_id=data["party_id"],
            name=data["name"],
            ideological_focus=data.get("ideological_focus", {}),
            rebellion_propensity=float(data.get("rebellion_propensity", 0.5)),
            member_ids=list(data.get("member_ids", [])),
        )


@dataclass
class Whip:
    """Party discipline manager and whip enforcement model."""
    whip_level: WhipLevel = WhipLevel.THREE_LINE
    whip_authority: float = 0.8  # Executive authority / whip strength [0.0, 1.0]

    def calculate_pressure(self, mp: MP, bill: Bill) -> float:
        """Calculate effective whip enforcement pressure on an MP."""
        if self.whip_level == WhipLevel.ONE_LINE:
            return 0.0
        base_multiplier = 0.5 if self.whip_level == WhipLevel.TWO_LINE else 1.0
        # Ministers face higher structural pressure due to collective responsibility
        minister_bonus = 0.25 if mp.is_minister else 0.0
        return min(1.0, (self.whip_authority * base_multiplier) + minister_bonus)

    def to_dict(self) -> Dict[str, Any]:
        return {
            "whip_level": self.whip_level.value,
            "whip_authority": self.whip_authority,
        }

    @classmethod
    def from_dict(cls, data: Dict[str, Any]) -> Whip:
        return cls(
            whip_level=WhipLevel(data.get("whip_level", WhipLevel.THREE_LINE.value)),
            whip_authority=float(data.get("whip_authority", 0.8)),
        )


@dataclass
class MP:
    """Individual Member of Parliament (legislator)."""
    mp_id: str
    name: str
    party_id: str
    faction_id: Optional[str] = None
    constituency: str = ""
    ideology_vector: Dict[str, float] = field(default_factory=dict)
    loyalty: float = 0.8          # Base loyalty to party leadership [0.0, 1.0]
    is_minister: bool = False     # Member of the executive cabinet
    portfolio: Optional[str] = None

    def to_dict(self) -> Dict[str, Any]:
        return {
            "mp_id": self.mp_id,
            "name": self.name,
            "party_id": self.party_id,
            "faction_id": self.faction_id,
            "constituency": self.constituency,
            "ideology_vector": dict(self.ideology_vector),
            "loyalty": self.loyalty,
            "is_minister": self.is_minister,
            "portfolio": self.portfolio,
        }

    @classmethod
    def from_dict(cls, data: Dict[str, Any]) -> MP:
        return cls(
            mp_id=data["mp_id"],
            name=data["name"],
            party_id=data["party_id"],
            faction_id=data.get("faction_id"),
            constituency=data.get("constituency", ""),
            ideology_vector=data.get("ideology_vector", {}),
            loyalty=float(data.get("loyalty", 0.8)),
            is_minister=bool(data.get("is_minister", False)),
            portfolio=data.get("portfolio"),
        )


@dataclass
class Party:
    """A registered parliamentary party organization."""
    party_id: str
    name: str
    color_rgb: Tuple[int, int, int] = (128, 128, 128)
    status: PartyStatus = PartyStatus.OPPOSITION
    seats: int = 0
    base_ideology: Dict[str, float] = field(default_factory=dict)
    target_voter_groups: List[str] = field(default_factory=list)
    voter_group_affinity: Dict[str, float] = field(default_factory=dict)
    profile_sample_size: int = 0
    game_party_type: Optional[int] = None
    ideology_label: str = ""
    description: str = ""
    whip: Whip = field(default_factory=Whip)
    factions: List[Faction] = field(default_factory=list)
    mps: List[MP] = field(default_factory=list)

    def to_dict(self) -> Dict[str, Any]:
        return {
            "party_id": self.party_id,
            "name": self.name,
            "color_rgb": list(self.color_rgb),
            "status": self.status.value,
            "seats": self.seats,
            "base_ideology": dict(self.base_ideology),
            "target_voter_groups": list(self.target_voter_groups),
            "voter_group_affinity": dict(self.voter_group_affinity),
            "profile_sample_size": self.profile_sample_size,
            "game_party_type": self.game_party_type,
            "ideology_label": self.ideology_label,
            "description": self.description,
            "whip": self.whip.to_dict(),
            "factions": [f.to_dict() for f in self.factions],
            "mps": [mp.to_dict() for mp in self.mps],
        }

    @classmethod
    def from_dict(cls, data: Dict[str, Any]) -> Party:
        color = tuple(data.get("color_rgb", [128, 128, 128]))
        return cls(
            party_id=data["party_id"],
            name=data["name"],
            color_rgb=(int(color[0]), int(color[1]), int(color[2])),
            status=PartyStatus(data.get("status", PartyStatus.OPPOSITION.value)),
            seats=int(data.get("seats", 0)),
            base_ideology=data.get("base_ideology", {}),
            target_voter_groups=list(data.get("target_voter_groups", [])),
            voter_group_affinity={str(key): float(value) for key, value in data.get("voter_group_affinity", {}).items()},
            profile_sample_size=int(data.get("profile_sample_size", 0)),
            game_party_type=data.get("game_party_type"),
            ideology_label=data.get("ideology_label", ""),
            description=data.get("description", ""),
            whip=Whip.from_dict(data.get("whip", {})),
            factions=[Faction.from_dict(f) for f in data.get("factions", [])],
            mps=[MP.from_dict(mp) for mp in data.get("mps", [])],
        )


@dataclass
class Bill:
    """A proposed legislative statute submitted to the parliamentary chamber."""
    bill_id: str
    title: str
    policy_id: Optional[str] = None          # Democracy 4 policy neuron identifier
    target_slider: Optional[float] = None    # Proposed slider value [0.0, 1.0]
    current_slider: Optional[float] = None   # Existing slider value [0.0, 1.0]
    department: str = "GENERAL"
    ideological_direction: Dict[str, float] = field(default_factory=dict)
    is_confidence_motion: bool = False
    voting_rule: MajorityRule = MajorityRule.SIMPLE
    sponsor_party_id: str = ""
    political_capital_cost: int = 15
    implementation_rate: Optional[float] = None  # Native policy implementation rate after passage

    def to_dict(self) -> Dict[str, Any]:
        return {
            "bill_id": self.bill_id,
            "title": self.title,
            "policy_id": self.policy_id,
            "target_slider": self.target_slider,
            "current_slider": self.current_slider,
            "implementation_rate": self.implementation_rate,
            "department": self.department,
            "ideological_direction": dict(self.ideological_direction),
            "is_confidence_motion": self.is_confidence_motion,
            "voting_rule": self.voting_rule.value,
            "sponsor_party_id": self.sponsor_party_id,
            "political_capital_cost": self.political_capital_cost,
        }

    @classmethod
    def from_dict(cls, data: Dict[str, Any]) -> Bill:
        return cls(
            bill_id=data["bill_id"],
            title=data["title"],
            policy_id=data.get("policy_id"),
            target_slider=data.get("target_slider"),
            current_slider=data.get("current_slider"),
            implementation_rate=(float(data["implementation_rate"]) if data.get("implementation_rate") is not None else None),
            department=data.get("department", "GENERAL"),
            ideological_direction=data.get("ideological_direction", {}),
            is_confidence_motion=bool(data.get("is_confidence_motion", False)),
            voting_rule=MajorityRule(data.get("voting_rule", MajorityRule.SIMPLE.value)),
            sponsor_party_id=data.get("sponsor_party_id", ""),
            political_capital_cost=int(data.get("political_capital_cost", 15)),
        )


@dataclass
class VoteRecord:
    """The individual voting action recorded for a single MP."""
    mp_id: str
    party_id: str
    choice: VoteChoice
    utility: float
    is_rebel: bool = False
    resigned_minister: bool = False
    reason: str = ""

    def to_dict(self) -> Dict[str, Any]:
        return {
            "mp_id": self.mp_id,
            "party_id": self.party_id,
            "choice": self.choice.value,
            "utility": self.utility,
            "is_rebel": self.is_rebel,
            "resigned_minister": self.resigned_minister,
            "reason": self.reason,
        }


@dataclass
class RebellionRecord:
    """Detailed audit entry for an MP rebelling against party instructions."""
    mp_id: str
    mp_name: str
    party_id: str
    faction_name: Optional[str]
    choice: VoteChoice
    ideological_divergence: float
    loyalty: float
    reason: str

    def to_dict(self) -> Dict[str, Any]:
        return {
            "mp_id": self.mp_id,
            "mp_name": self.mp_name,
            "party_id": self.party_id,
            "faction_name": self.faction_name,
            "choice": self.choice.value,
            "ideological_divergence": self.ideological_divergence,
            "loyalty": self.loyalty,
            "reason": self.reason,
        }


@dataclass
class VoteResult:
    """Complete aggregated outcome and audit trail of a parliamentary division."""
    bill_id: str
    passed: bool
    for_votes: int
    against_votes: int
    abstain_votes: int
    total_cast: int
    total_seats: int
    quorum_met: bool
    majority_rule: MajorityRule
    party_breakdown: Dict[str, Dict[str, int]]
    faction_breakdown: Dict[str, Dict[str, Any]] = field(default_factory=dict)
    records: List[VoteRecord] = field(default_factory=list)
    rebellions: List[RebellionRecord] = field(default_factory=list)
    minister_resignations: List[str] = field(default_factory=list)
    government_collapsed: bool = False
    message: str = ""

    def to_dict(self) -> Dict[str, Any]:
        return {
            "bill_id": self.bill_id,
            "passed": self.passed,
            "for_votes": self.for_votes,
            "against_votes": self.against_votes,
            "abstain_votes": self.abstain_votes,
            "total_cast": self.total_cast,
            "total_seats": self.total_seats,
            "quorum_met": self.quorum_met,
            "majority_rule": self.majority_rule.value,
            "party_breakdown": self.party_breakdown,
            "faction_breakdown": self.faction_breakdown,
            "records": [r.to_dict() for r in self.records],
            "rebellions": [reb.to_dict() for reb in self.rebellions],
            "minister_resignations": list(self.minister_resignations),
            "government_collapsed": self.government_collapsed,
            "message": self.message,
        }


@dataclass
class SeatAllocation:
    """Seat distribution across parties in the assembly."""
    total_seats: int = 460
    electoral_system: ElectoralSystem = ElectoralSystem.PR
    threshold: float = 0.05
    allocations: Dict[str, int] = field(default_factory=dict)
    speaker_seat: Optional[str] = None


@dataclass
class ParliamentState:
    """Comprehensive snapshot of the parliamentary chamber and government configuration."""
    total_seats: int
    parties: Dict[str, Party]
    mps: List[MP]
    speaker_seat: Optional[str] = None
    governing_coalition: List[str] = field(default_factory=list)
    electoral_system: ElectoralSystem = ElectoralSystem.PR
    history: List[VoteResult] = field(default_factory=list)
    active_concessions: List[NegotiationOffer] = field(default_factory=list)

    @property
    def government_seats(self) -> int:
        return sum(
            p.seats for p in self.parties.values()
            if p.status in (PartyStatus.GOVERNMENT_LEAD, PartyStatus.COALITION_PARTNER)
        )

    @property
    def opposition_seats(self) -> int:
        return sum(
            p.seats for p in self.parties.values()
            if p.status in (PartyStatus.OPPOSITION, PartyStatus.CROSSBENCH)
        )

    @property
    def is_majority_government(self) -> bool:
        return self.government_seats > (self.total_seats // 2)

    def to_dict(self) -> Dict[str, Any]:
        return {
            "total_seats": self.total_seats,
            "speaker_seat": self.speaker_seat,
            "governing_coalition": list(self.governing_coalition),
            "electoral_system": self.electoral_system.value,
            "government_seats": self.government_seats,
            "opposition_seats": self.opposition_seats,
            "is_majority_government": self.is_majority_government,
            "parties": {pid: p.to_dict() for pid, p in self.parties.items()},
            "mps": [mp.to_dict() for mp in self.mps],
            "active_concessions": [c.to_dict() for c in self.active_concessions],
            "history": [h.to_dict() for h in self.history],
        }

    @classmethod
    def from_dict(cls, data: Dict[str, Any]) -> ParliamentState:
        parties = {pid: Party.from_dict(p_data) for pid, p_data in data.get("parties", {}).items()}
        mps = [MP.from_dict(mp_data) for mp_data in data.get("mps", [])]
        concessions = [NegotiationOffer.from_dict(c) for c in data.get("active_concessions", [])]
        return cls(
            total_seats=int(data.get("total_seats", 460)),
            parties=parties,
            mps=mps,
            speaker_seat=data.get("speaker_seat"),
            governing_coalition=list(data.get("governing_coalition", [])),
            electoral_system=ElectoralSystem(data.get("electoral_system", ElectoralSystem.PR.value)),
            active_concessions=concessions,
        )
