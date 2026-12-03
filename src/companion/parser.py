"""
src/companion/parser.py
Robust parser for Democracy 4 autosave.xml files and synthetic GameState generation.
"""

from __future__ import annotations
import math
import csv
import os
import re
import unicodedata
import xml.etree.ElementTree as ET
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any, Dict, List, Optional, Tuple

from src.parliament.models import (
    ElectoralSystem,
    Faction,
    MP,
    ParliamentState,
    Party,
    PartyStatus,
    Whip,
    WhipLevel,
)
from src.parliament.allocation import allocate_seats


@dataclass
class PolicyState:
    """State of an individual policy slider in Democracy 4."""
    name: str
    val: float
    targ: float
    imp: float = 1.0
    history: List[float] = field(default_factory=list)
    activehistory: List[int] = field(default_factory=list)
    active: int = 1

    @property
    def prev_val(self) -> float:
        if len(self.history) >= 2:
            return self.history[1]
        return self.history[0] if self.history else self.val

    @property
    def prev_active(self) -> int:
        if len(self.activehistory) >= 2:
            return self.activehistory[1]
        return self.activehistory[0] if self.activehistory else self.active

    @property
    def is_newly_introduced(self) -> bool:
        """True only for a new inactive-to-active policy transition."""
        return self.active == 1 and self.prev_active == 0 and self.targ > 0.0

    @property
    def is_newly_cancelled(self) -> bool:
        """True if policy is inactive now, but was active in previous turn history."""
        if not self.activehistory:
            return False
        if len(self.activehistory) >= 2:
            return self.active == 0 and self.activehistory[1] == 1
        return self.active == 0 and self.activehistory[0] == 1

    @property
    def is_slider_changed(self) -> bool:
        """True if active policy slider was moved significantly."""
        if self.active == 0:
            return False
        if not self.history:
            return abs(self.val - self.targ) >= 0.04
        if len(self.history) >= 2:
            return abs(self.history[0] - self.history[1]) >= 0.04 or (abs(self.targ - self.history[0]) >= 0.04 and abs(self.history[0] - self.history[1]) >= 0.02)
        return abs(self.val - self.targ) >= 0.04

    @property
    def has_pending_proposal(self) -> bool:
        """New policies, active slider amendments, and cancellations require a parliamentary division."""
        return self.is_newly_introduced or self.is_slider_changed or self.is_newly_cancelled


@dataclass
class PartyData:
    """Party record extracted from D4 savegame."""
    party_id: str
    guiname: str
    status: int  # 0: Lead Government, 1: Coalition Partner, 2: Opposition
    type: int
    members_last_turn: int = 0
    color_rgb: Tuple[int, int, int] = (128, 128, 128)


@dataclass
class VoterData:
    """Sample voter agent extracted from D4 savegame."""
    last_vote: str
    loyalty: float = 0.5
    social: float = 0.5
    liberal: float = 0.5
    income: float = 0.5
    preferred_party: str = ""
    group_affinities: Dict[str, float] = field(default_factory=dict)


@dataclass
class MinisterData:
    """Cabinet minister extracted from D4 savegame."""
    fullname: str
    job: str
    experience: float = 0.5
    sympathy_1: str = ""
    sympathy_2: str = ""


@dataclass
class ElectionData:
    """Election metadata from D4 savegame."""
    current_term: int = 1
    turns_since_election: int = 0
    coalition: bool = False
    system: str = "PR"


@dataclass
class FinancialData:
    """Macroeconomic and public finance figures from D4 savegame."""
    income: float = 0.0
    expenditure: float = 0.0
    debt: float = 0.0
    reserves: float = 0.0


@dataclass
class GameState:
    """Full parsed telemetry state from a Democracy 4 savegame."""
    policies: Dict[str, PolicyState] = field(default_factory=dict)
    parties: List[PartyData] = field(default_factory=list)
    voters: List[VoterData] = field(default_factory=list)
    ministers: List[MinisterData] = field(default_factory=list)
    election: ElectionData = field(default_factory=ElectionData)
    finances: FinancialData = field(default_factory=FinancialData)
    simvalues: Dict[str, float] = field(default_factory=dict)
    political_capital: int = 25
    max_political_capital: int = 50
    mission_name: str = "United Kingdom"
    raw_sanitized_xml: str = ""
    poll_distribution: Dict[str, Dict[int, int]] = field(default_factory=dict)
    current_poll_votes: Dict[str, int] = field(default_factory=dict)
    voter_group_names: List[str] = field(default_factory=list)


class AutosaveParser:
    """
    Parser for Democracy 4 autosave.xml with sanitization for multi-root documents,
    trailing </xml> tags, and illegal numeric tag names.
    """

    DEFAULT_VOTER_GROUP_NAMES = [
        "Socialist", "Capitalist", "Retired", "Commuter", "Patriot", "Motorist",
        "Liberal", "Religious", "TradeUnionist", "SelfEmployed", "Environmentalist",
        "Wealthy", "Poor", "MiddleIncome", "Parents", "Farmers", "StateEmployees",
        "Conservatives", "Young", "EthnicMinorities",
    ]

    @classmethod
    def voter_group_names(cls) -> List[str]:
        """Read the group's actual order from Democracy 4's voter type definitions."""
        candidates: List[Path] = []
        game_dir = os.environ.get("D4GSE_GAME_DIR")
        if game_dir:
            candidates.append(Path(game_dir) / "data" / "simulation" / "votertypes.csv")
        candidates.extend([
            Path(r"C:\Program Files (x86)\Steam\steamapps\common\Democracy 4\data\simulation\votertypes.csv"),
            Path(r"C:\Program Files\Steam\steamapps\common\Democracy 4\data\simulation\votertypes.csv"),
        ])
        for candidate in candidates:
            try:
                with candidate.open("r", encoding="utf-8-sig", newline="") as source:
                    rows = csv.DictReader(source)
                    names = [
                        str(row.get("name", "")).strip()
                        for row in rows
                        if str(row.get("name", "")).strip() and str(row.get("name", "")).strip() != "_All_"
                    ]
                if names:
                    return names
            except (OSError, csv.Error):
                continue
        return list(cls.DEFAULT_VOTER_GROUP_NAMES)

    @staticmethod
    def sanitize_xml(raw_content: str) -> str:
        """
        Sanitize Democracy 4 savegame XML:
        1. Strip trailing dangling '</xml>'
        2. Prefix illegal numeric tag names (<0> -> <elem_0>, </0> -> </elem_0>)
        3. Wrap in synthetic '<root>...</root>'
        """
        raw_clean = raw_content.strip()
        if raw_clean.endswith("</xml>"):
            raw_clean = raw_clean[:-6].strip()

        # Strip illegal XML 1.0 control chars and escape bare '&'
        raw_clean = re.sub(r"[\x00-\x08\x0b\x0c\x0e-\x1f]", "", raw_clean)
        raw_clean = re.sub(r"&(?!amp;|lt;|gt;|quot;|apos;|#)", "&amp;", raw_clean)
        # Handle numeric tag names (Democracy 4 serializes arrays as <0>...</0>)
        sanitized = re.sub(r"<(/?)(\d+)", r"<\1elem_\2", raw_clean)

        return f"<root>{sanitized}</root>"

    @classmethod
    def parse_string(cls, xml_text: str) -> GameState:
        """Parse raw Democracy 4 XML string into structured GameState."""
        sanitized_xml = cls.sanitize_xml(xml_text)
        root = ET.fromstring(sanitized_xml)

        state = GameState()
        state.raw_sanitized_xml = sanitized_xml
        state.voter_group_names = cls.voter_group_names()

        # 1. Mission / Header
        mission_elem = root.find(".//mission/name")
        if mission_elem is not None and mission_elem.text:
            state.mission_name = mission_elem.text.strip()

        # 2. Policies
        policies_elem = root.find(".//policies")
        if policies_elem is not None:
            for p in policies_elem.findall("policy"):
                name_elem = p.find("name")
                val_elem = p.find("val")
                targ_elem = p.find("targ")
                imp_elem = p.find("imp")
                act_elem = p.find("active")
                hist_elem = p.find("history")
                ahist_elem = p.find("activehistory")

                if name_elem is not None and name_elem.text:
                    p_name = name_elem.text.strip()
                    val = float(val_elem.text) if val_elem is not None and val_elem.text else 0.0
                    targ = float(targ_elem.text) if targ_elem is not None and targ_elem.text else val
                    imp = float(imp_elem.text) if imp_elem is not None and imp_elem.text else 1.0
                    active = int(act_elem.text.strip()) if act_elem is not None and act_elem.text else (1 if (val > 0.0 or targ > 0.0) else 0)

                    history = []
                    if hist_elem is not None and hist_elem.text:
                        history = [float(x) for x in hist_elem.text.split(",") if x.strip()]

                    activehistory = []
                    if ahist_elem is not None and ahist_elem.text:
                        activehistory = [int(x) for x in ahist_elem.text.split(",") if x.strip()]

                    state.policies[p_name] = PolicyState(
                        name=p_name,
                        val=val,
                        targ=targ,
                        imp=imp,
                        history=history,
                        activehistory=activehistory,
                        active=active,
                    )

        # 3. Parties
        parties_elem = root.find(".//parties")
        if parties_elem is not None:
            for p_elem in parties_elem.findall("party"):
                name_elem = p_elem.find("guiname")
                if name_elem is None or not name_elem.text:
                    continue
                guiname = name_elem.text.strip()
                party_id = re.sub(r"[^a-zA-Z0-9_]+", "_", guiname.lower()).strip("_")

                status_elem = p_elem.find("status")
                status = int(status_elem.text) if status_elem is not None and status_elem.text else 2

                type_elem = p_elem.find("type")
                p_type = int(type_elem.text) if type_elem is not None and type_elem.text else 0

                members_elem = p_elem.find("memberslastturn")
                members = int(members_elem.text) if members_elem is not None and members_elem.text else 0

                r_elem = p_elem.find("color_r")
                g_elem = p_elem.find("color_g")
                b_elem = p_elem.find("color_b")

                def _parse_channel(el) -> int:
                    if el is None or not el.text:
                        return 128
                    try:
                        v = float(el.text.strip())
                        if 0.0 < v <= 1.0:
                            v = v * 255.0
                        return max(0, min(255, int(round(v))))
                    except (ValueError, TypeError):
                        return 128

                r = _parse_channel(r_elem)
                g = _parse_channel(g_elem)
                b = _parse_channel(b_elem)

                state.parties.append(
                    PartyData(
                        party_id=party_id,
                        guiname=guiname,
                        status=status,
                        type=p_type,
                        members_last_turn=members,
                        color_rgb=(r, g, b),
                    )
                )

        # 4. Voters
        voters_elem = root.find(".//voters")
        if voters_elem is not None:
            for v_elem in voters_elem.findall("voter"):
                lv_elem = v_elem.find("lastvote")
                lastvote = lv_elem.text.strip() if lv_elem is not None and lv_elem.text else ""

                # Extract party affiliation or highest sympathy
                pref = ""
                party_elem = v_elem.find("party")
                if party_elem is not None and party_elem.text and party_elem.text.strip() != "0":
                    pref = party_elem.text.strip()
                else:
                    symps_elem = v_elem.find("sympathies")
                    if symps_elem is not None:
                        best_p = ""
                        best_val = 0.0
                        for s_elem in symps_elem.findall("symp"):
                            sn = s_elem.find("name")
                            sv = s_elem.find("sy")
                            if sn is not None and sn.text and sv is not None and sv.text:
                                try:
                                    s_score = float(sv.text)
                                    if s_score > best_val:
                                        best_val = s_score
                                        best_p = sn.text.strip()
                                except ValueError:
                                    pass
                        if best_p:
                            pref = best_p

                loy_elem = v_elem.find("loy")
                loy = float(loy_elem.text) if loy_elem is not None and loy_elem.text else 0.5

                soc_elem = v_elem.find("insocial")
                soc = float(soc_elem.text) if soc_elem is not None and soc_elem.text else 0.5

                lib_elem = v_elem.find("inliberal")
                lib = float(lib_elem.text) if lib_elem is not None and lib_elem.text else 0.5

                inc_elem = v_elem.find("inincome")
                inc = float(inc_elem.text) if inc_elem is not None and inc_elem.text else 0.5

                group_affinities: Dict[str, float] = {}
                innate_elem = v_elem.find("innates")
                if innate_elem is not None and innate_elem.text:
                    for match in re.finditer(r"(\d+)\s*=\s*(-?\d+(?:\.\d+)?)", innate_elem.text):
                        group_index = int(match.group(1))
                        if 0 <= group_index < len(state.voter_group_names):
                            group_affinities[state.voter_group_names[group_index]] = float(match.group(2))

                state.voters.append(
                    VoterData(
                        last_vote=lastvote,
                        loyalty=loy,
                        social=soc,
                        liberal=lib,
                        income=inc,
                        preferred_party=pref,
                        group_affinities=group_affinities,
                    )
                )

        # 5. Ministers
        ministers_elem = root.find(".//ministers")
        if ministers_elem is not None:
            for m_elem in ministers_elem.findall("minister"):
                fn_elem = m_elem.find("fullname")
                job_elem = m_elem.find("job")
                exp_elem = m_elem.find("exp")
                s1_elem = m_elem.find("sym1")
                s2_elem = m_elem.find("sym2")

                if fn_elem is not None and fn_elem.text:
                    state.ministers.append(
                        MinisterData(
                            fullname=fn_elem.text.strip(),
                            job=job_elem.text.strip() if job_elem is not None and job_elem.text else "none",
                            experience=float(exp_elem.text) if exp_elem is not None and exp_elem.text else 0.5,
                            sympathy_1=s1_elem.text.strip() if s1_elem is not None and s1_elem.text else "",
                            sympathy_2=s2_elem.text.strip() if s2_elem is not None and s2_elem.text else "",
                        )
                    )

        # 6. Election
        election_elem = root.find(".//election")
        if election_elem is not None:
            ct_elem = election_elem.find("currentterm")
            tse_elem = election_elem.find("turns_since_election")
            coal_elem = election_elem.find("coalition")
            sys_elem = election_elem.find("system")

            state.election = ElectionData(
                current_term=int(ct_elem.text) if ct_elem is not None and ct_elem.text else 1,
                turns_since_election=int(tse_elem.text) if tse_elem is not None and tse_elem.text else 0,
                coalition=bool(int(coal_elem.text)) if coal_elem is not None and coal_elem.text else False,
                system=sys_elem.text.strip() if sys_elem is not None and sys_elem.text else "PR",
            )

        # 6b. Polls & Electoral Distribution
        polls_dist_elem = root.find(".//polls/distribution")
        if polls_dist_elem is not None:
            tse = state.election.turns_since_election
            for dist in polls_dist_elem.findall("dist"):
                name_elem = dist.find("name")
                if name_elem is None or not name_elem.text:
                    continue
                p_name = name_elem.text.strip()
                state.poll_distribution[p_name] = {}
                for child in dist:
                    if child.tag.startswith("elem_") and child.text:
                        try:
                            t_idx = int(child.tag.replace("elem_", ""))
                            c_voters = sum(int(x) for x in child.text.split(",") if x.strip())
                            state.poll_distribution[p_name][t_idx] = c_voters
                        except Exception:
                            pass

                # Resolve current turn polling for this party
                if tse in state.poll_distribution[p_name]:
                    state.current_poll_votes[p_name] = state.poll_distribution[p_name][tse]
                elif state.poll_distribution[p_name]:
                    latest_turn = max(state.poll_distribution[p_name].keys())
                    state.current_poll_votes[p_name] = state.poll_distribution[p_name][latest_turn]

            # If all resolved current_poll_votes are 0, search for latest turn with non-zero votes
            if sum(state.current_poll_votes.values()) == 0 and state.poll_distribution:
                all_turns = set()
                for p_turns in state.poll_distribution.values():
                    all_turns.update(p_turns.keys())
                for t in sorted(all_turns, reverse=True):
                    candidate_sum = sum(state.poll_distribution[pn].get(t, 0) for pn in state.poll_distribution)
                    if candidate_sum > 0:
                        for pn in state.poll_distribution:
                            state.current_poll_votes[pn] = state.poll_distribution[pn].get(t, 0)
                        break

        # 7. Political Capital
        pc_elem = root.find(".//politicalcapital")
        if pc_elem is not None:
            pts_elem = pc_elem.find("points")
            max_elem = pc_elem.find("max")
            state.political_capital = int(float(pts_elem.text)) if pts_elem is not None and pts_elem.text else 25
            state.max_political_capital = int(float(max_elem.text)) if max_elem is not None and max_elem.text else 50

        # 8. SimValues
        sim_elem = root.find(".//simvalues")
        if sim_elem is not None:
            for sv in sim_elem.findall("simvalue"):
                name = sv.get("name")
                val_str = sv.get("value")
                if name and val_str:
                    try:
                        state.simvalues[name] = float(val_str)
                    except ValueError:
                        pass

        return state

    @classmethod
    def parse_file(cls, path: str | Path) -> GameState:
        """Read and parse savegame file from disk."""
        file_path = Path(path)
        with open(file_path, "r", encoding="utf-8", errors="ignore") as f:
            content = f.read()
        state = cls.parse_string(content)
        mission_roots = [
            Path.cwd() / "data" / "missions",
            Path(__file__).resolve().parents[2] / "data" / "missions",
        ]
        game_dir = os.environ.get("D4GSE_GAME_DIR")
        if game_dir:
            mission_roots.insert(0, Path(game_dir) / "data" / "missions")
        voting_system = cls.mission_voting_system(state.mission_name, mission_roots)
        if voting_system:
            state.election.system = voting_system
        return state

    @staticmethod
    def mission_voting_system(mission_name: str, mission_roots: List[Path]) -> str:
        """Read votingsystem from the same mission definitions the game loads."""
        def normalize(value: str) -> str:
            ascii_value = unicodedata.normalize("NFKD", value).encode("ascii", "ignore").decode("ascii")
            return re.sub(r"[^a-z0-9]+", "", ascii_value.lower())

        aliases = {
            "unitedkingdom": "uk",
            "britain": "uk",
            "unitedstates": "usa",
            "america": "usa",
            "poland": "polska",
            "slovakia": "slowacja",
        }
        wanted = aliases.get(normalize(mission_name), normalize(mission_name))
        for root in mission_roots:
            if not root.exists():
                continue
            for mission_file in root.rglob("*.txt"):
                try:
                    content = mission_file.read_text(encoding="utf-8", errors="ignore")
                except OSError:
                    continue
                config_name = re.search(r"(?im)^\s*name\s*=\s*[\"']?([^\"'\r\n]+)", content)
                voting = re.search(r"(?im)^\s*votingsystem\s*=\s*([^\s#]+)", content)
                file_name = normalize(mission_file.stem)
                mission_id = normalize(config_name.group(1).strip()) if config_name else file_name
                mission_id = aliases.get(mission_id, mission_id)
                if (wanted == mission_id or wanted == file_name) and voting:
                    return voting.group(1).strip().upper()
        return ""

    @staticmethod
    def seats_for_mission(game_state: GameState) -> int:
        """Return the usual elected chamber size for the active D4 mission."""
        def normalize(value: str) -> str:
            ascii_value = unicodedata.normalize("NFKD", value).encode("ascii", "ignore").decode("ascii")
            return re.sub(r"[^a-z0-9]+", "", ascii_value.lower())

        known_seats = {
            "australia": 150,
            "canada": 343,
            "france": 577,
            "germany": 630,
            "italy": 400,
            "japan": 465,
            "southkorea": 300,
            "korea": 300,
            "spain": 350,
            "unitedkingdom": 650,
            "uk": 650,
            "unitedstates": 435,
            "usa": 435,
            "polska": 460,
            "poland": 460,
            "slowacja": 150,
            "slovakia": 150,
        }
        mission = normalize(game_state.mission_name)
        for key, count in known_seats.items():
            if mission == normalize(key) or mission.startswith(normalize(key)):
                return count

        reported = sum(max(0, party.members_last_turn) for party in game_state.parties)
        return reported if reported > 0 else 460

    @classmethod
    def generate_mock_state(cls, country_name: str = "United Kingdom") -> GameState:
        """
        Generate a fully fleshed-out synthetic GameState for offline simulation and tests.
        """
        state = GameState()
        state.mission_name = country_name
        state.political_capital = 34
        state.max_political_capital = 50

        state.parties = [
            PartyData(
                party_id="defenders_of_the_faith",
                guiname="The Defenders Of The Faith",
                status=0,  # Lead
                type=0,
                members_last_turn=218,
                color_rgb=(41, 128, 185),
            ),
            PartyData(
                party_id="social_democrats",
                guiname="The Social Democrats",
                status=1,  # Coalition partner
                type=1,
                members_last_turn=145,
                color_rgb=(231, 76, 60),
            ),
            PartyData(
                party_id="no_going_back_party",
                guiname="The No Going Back Party",
                status=2,  # Opposition
                type=0,
                members_last_turn=180,
                color_rgb=(241, 196, 15),
            ),
        ]

        state.election = ElectionData(
            current_term=1,
            turns_since_election=3,
            coalition=True,
            system="PR",
        )

        state.policies = {
            "ArmedPolice": PolicyState(name="ArmedPolice", val=0.40, targ=0.40, imp=1.0),
            "CarbonTax": PolicyState(name="CarbonTax", val=0.25, targ=0.55, imp=0.6),  # Pending proposal
            "NationalSemiconductor": PolicyState(name="NationalSemiconductor", val=0.30, targ=0.70, imp=0.2), # Pending
            "JudicialIndependence": PolicyState(name="JudicialIndependence", val=0.80, targ=0.80, imp=1.0),
        }

        # 2,000 synthetic voters with ideologically differentiated blocs per party
        for i in range(2000):
            if i < 860:
                vote = "The Defenders Of The Faith"
                social = 0.25 + (i % 30) * 0.008
                liberal = 0.16 + (i % 25) * 0.008
                income = 0.56 + (i % 35) * 0.008
                aff = {
                    "Socialist": -0.35 + (i % 20) * 0.01,
                    "Capitalist": 0.45 + (i % 20) * 0.01,
                    "Liberal": -0.40 + (i % 20) * 0.01,
                    "Conservatives": 0.72 + (i % 15) * 0.01,
                    "Patriot": 0.65 + (i % 15) * 0.01,
                    "Young": -0.25 + (i % 30) * 0.01,
                }
            elif i < 1440:
                vote = "The Social Democrats"
                social = 0.72 + (i % 25) * 0.009
                liberal = 0.66 + (i % 25) * 0.009
                income = 0.22 + (i % 30) * 0.008
                aff = {
                    "Socialist": 0.75 + (i % 15) * 0.01,
                    "Capitalist": -0.45 + (i % 20) * 0.01,
                    "Liberal": 0.60 + (i % 20) * 0.01,
                    "Conservatives": -0.50 + (i % 20) * 0.01,
                    "Patriot": -0.15 + (i % 20) * 0.01,
                    "Young": 0.55 + (i % 20) * 0.01,
                }
            else:
                vote = "The No Going Back Party"
                social = 0.12 + (i % 25) * 0.007
                liberal = 0.34 + (i % 30) * 0.008
                income = 0.76 + (i % 20) * 0.009
                aff = {
                    "Socialist": -0.68 + (i % 20) * 0.01,
                    "Capitalist": 0.78 + (i % 15) * 0.01,
                    "Liberal": 0.15 + (i % 25) * 0.01,
                    "Conservatives": 0.25 + (i % 25) * 0.01,
                    "Patriot": 0.48 + (i % 20) * 0.01,
                    "Young": -0.10 + (i % 20) * 0.01,
                }
            state.voters.append(
                VoterData(
                    last_vote=vote,
                    loyalty=0.4 + (i % 50) * 0.01,
                    social=social,
                    liberal=liberal,
                    income=income,
                    preferred_party=vote,
                    group_affinities=aff,
                )
            )

        # Ministers
        state.ministers = [
            MinisterData(fullname="Sir Arthur Sterling", job="CHANCELLOR", experience=0.85),
            MinisterData(fullname="Evelyn Cross", job="HOME_SECRETARY", experience=0.72),
            MinisterData(fullname="Marcus Vance", job="FOREIGN_SECRETARY", experience=0.68),
            MinisterData(fullname="Clara Bowden", job="HEALTH", experience=0.60),
            MinisterData(fullname="David Thorne", job="ECONOMY", experience=0.75),
        ]

        state.current_poll_votes = {
            "The Defenders Of The Faith": 860,
            "The Social Democrats": 580,
            "The No Going Back Party": 560,
        }

        return state

    @classmethod
    def to_parliament_state(
        cls,
        game_state: GameState,
        total_seats: Optional[int] = None,
        speaker_seat: Optional[str] = None,
    ) -> ParliamentState:
        """
        Synthesize an active ParliamentState from parsed GameState:
        1. Tally voter preferences.
        2. Execute seat allocation (D'Hondt for PR, FPTP for plurality).
        3. Instantiate representative MPs with ideological vectors, factions, and cabinet roles.
        """
        if total_seats is None:
            total_seats = cls.seats_for_mission(game_state)

        party_votes: Dict[str, int] = {}
        party_map: Dict[str, PartyData] = {p.party_id: p for p in game_state.parties}

        # Build robust mapping for resolving party names, IDs, and aliases
        name_to_id: Dict[str, str] = {}
        for p in game_state.parties:
            name_to_id[p.guiname] = p.party_id
            name_to_id[p.guiname.lower()] = p.party_id
            name_to_id[p.party_id] = p.party_id
            norm_id = re.sub(r"[^a-zA-Z0-9_]+", "_", p.guiname.lower()).strip("_")
            name_to_id[norm_id] = p.party_id

        # 1. Primary source: current poll distribution from Democracy 4 game engine
        if getattr(game_state, "current_poll_votes", None):
            for pname, vcount in game_state.current_poll_votes.items():
                pid = (
                    name_to_id.get(pname)
                    or name_to_id.get(pname.lower())
                    or name_to_id.get(re.sub(r"[^a-zA-Z0-9_]+", "_", pname.lower()).strip("_"))
                )
                if pid:
                    party_votes[pid] = party_votes.get(pid, 0) + vcount

        # 2. Secondary source: count voter records with preference resolution
        if not party_votes or sum(party_votes.values()) == 0:
            if game_state.voters:
                idx_to_id = {str(i): p.party_id for i, p in enumerate(game_state.parties)}
                for v in game_state.voters:
                    p_id = (
                        name_to_id.get(v.preferred_party)
                        or (name_to_id.get(v.preferred_party.lower()) if v.preferred_party else None)
                    )
                    if not p_id:
                        p_id = (
                            name_to_id.get(v.last_vote)
                            or idx_to_id.get(v.last_vote)
                            or (name_to_id.get(v.last_vote.lower()) if v.last_vote else None)
                        )
                    if p_id:
                        party_votes[p_id] = party_votes.get(p_id, 0) + 1

        # 3. Tertiary fallback: use saved party support; never invent a governing majority.
        if not party_votes or sum(party_votes.values()) == 0:
            for p in game_state.parties:
                party_votes[p.party_id] = p.members_last_turn if p.members_last_turn > 0 else 1

        system_name = (game_state.election.system or "PR").strip().upper().replace("-", "_").replace(" ", "_")
        if system_name in {"FPTP", "FIRST_PAST_THE_POST", "PLURALITY"}:
            system = ElectoralSystem.FPTP
        elif "SAINTE" in system_name or "LAGUE" in system_name:
            system = ElectoralSystem.SAINTE_LAGUE
        else:
            system = ElectoralSystem.PR

        seat_counts = allocate_seats(
            votes=party_votes,
            total_seats=total_seats,
            system=system,
            threshold=0.05,
            speaker_seat=speaker_seat,
        )

        parties_obj: Dict[str, Party] = {}
        mps_all: List[MP] = []
        governing_coalition: List[str] = []

        ministers_assigned = 0
        lead_assigned = False
        lead_p = next(
            (party for party in game_state.parties if party.status == 0),
            game_state.parties[0] if game_state.parties else None,
        )

        def resolve_voter_party(voter: VoterData) -> Optional[str]:
            preference = voter.preferred_party
            party_id = (
                name_to_id.get(preference)
                or name_to_id.get(preference.lower())
                or name_to_id.get(re.sub(r"[^a-zA-Z0-9_]+", "_", preference.lower()).strip("_"))
            ) if preference else None
            if party_id:
                return party_id
            last_vote = voter.last_vote
            return (
                name_to_id.get(last_vote)
                or name_to_id.get(last_vote.lower())
                or name_to_id.get(re.sub(r"[^a-zA-Z0-9_]+", "_", last_vote.lower()).strip("_"))
                or idx_to_id.get(last_vote)
            )

        def clamp_axis(value: float) -> float:
            return max(-1.0, min(1.0, float(value)))

        def voter_ideology(voter: VoterData) -> Dict[str, float]:
            groups = voter.group_affinities
            def group(name: str) -> float:
                return clamp_axis(groups.get(name, 0.0))
            return {
                "Nationalism": clamp_axis((group("Patriot") - group("EthnicMinorities")) * 0.5),
                "Liberalism": clamp_axis(2.0 * voter.liberal - 1.0),
                "FiscalConservatism": clamp_axis(2.0 * voter.income - 1.0),
                "Socialism": clamp_axis(2.0 * voter.social - 1.0),
                "LawAndOrder": clamp_axis((group("Conservatives") + group("Religious") + group("Patriot")) / 3.0),
                "Environmentalism": clamp_axis((group("Environmentalist") - group("Motorist")) * 0.5),
            }

        idx_to_id = {str(i): p.party_id for i, p in enumerate(game_state.parties)}
        supporters_by_party: Dict[str, List[VoterData]] = {p.party_id: [] for p in game_state.parties}
        for voter in game_state.voters:
            voter_party_id = resolve_voter_party(voter)
            if voter_party_id in supporters_by_party:
                supporters_by_party[voter_party_id].append(voter)

        party_profiles: Dict[str, Dict[str, float]] = {}
        party_group_profiles: Dict[str, Dict[str, float]] = {}
        party_supporters: Dict[str, List[VoterData]] = {}
        for p_data in game_state.parties:
            supporters = supporters_by_party[p_data.party_id]
            party_supporters[p_data.party_id] = supporters
            if not supporters:
                party_profiles[p_data.party_id] = {}
                party_group_profiles[p_data.party_id] = {}
                continue
            vectors = [voter_ideology(voter) for voter in supporters]
            axes = vectors[0].keys()
            party_profiles[p_data.party_id] = {
                axis: round(sum(vector[axis] for vector in vectors) / len(vectors), 4)
                for axis in axes
            }
            group_names = sorted({name for voter in supporters for name in voter.group_affinities})
            party_group_profiles[p_data.party_id] = {
                name: round(clamp_axis(sum(voter.group_affinities.get(name, 0.0) for voter in supporters) / len(supporters)), 4)
                for name in group_names
            }

        sorted_parties = sorted(
            game_state.parties,
            key=lambda party: (0 if party == lead_p or party.status == 0 else 1, -seat_counts.get(party.party_id, 0), party.guiname),
        )

        for p_data in sorted_parties:
            p_id = p_data.party_id
            seats = max(0, seat_counts.get(p_id, 0))
            if not lead_assigned and (p_data == lead_p or p_data.status == 0):
                p_status = PartyStatus.GOVERNMENT_LEAD
                governing_coalition.append(p_id)
                lead_assigned = True
            else:
                p_status = PartyStatus.OPPOSITION

            supporters = party_supporters[p_id]
            base_ideo = party_profiles[p_id]
            group_profile = party_group_profiles[p_id]
            ranked_groups = sorted(group_profile.items(), key=lambda item: (-item[1], item[0]))
            target_groups = [name for name, value in ranked_groups if value > 0.0][:5]

            if not supporters:
                ideology_label = "Brak próby wyborców"
                description = "Brak wyborców wskazujących tę partię w bieżącym zapisie."
            else:
                social = base_ideo.get("Socialism", 0.0)
                liberal = base_ideo.get("Liberalism", 0.0)
                social_label = "socjalny" if social >= 0.2 else ("rynkowy" if social <= -0.2 else "centrowy")
                liberal_label = "liberalny" if liberal >= 0.2 else ("konserwatywny" if liberal <= -0.2 else "umiarkowany")
                ideology_label = f"Profil {social_label}-{liberal_label}"
                description = f"Poglądy i grupy wyliczone z {len(supporters)} wyborców tej partii w bieżącym zapisie."

            # Internal caucuses are formed from real voter variation on the social axis.
            vectors = [voter_ideology(voter) for voter in supporters]
            sorted_supporters = sorted(
                zip(supporters, vectors),
                key=lambda pair: pair[1].get("Socialism", 0.0),
            )
            if len(sorted_supporters) >= 8:
                split = len(sorted_supporters) // 2
                lower_axis = sorted_supporters[0][1].get("Socialism", 0.0)
                upper_axis = sorted_supporters[-1][1].get("Socialism", 0.0)
                if upper_axis - lower_axis >= 0.15:
                    caucus_samples = [sorted_supporters[:split], sorted_supporters[split:]]
                else:
                    caucus_samples = [sorted_supporters]
            else:
                caucus_samples = [sorted_supporters]

            factions: List[Faction] = []
            for caucus_index, samples in enumerate(caucus_samples, 1):
                if samples:
                    focus = {
                        axis: sum(vector[axis] for _, vector in samples) / len(samples)
                        for axis in samples[0][1]
                    }
                    mean_loyalty = sum(voter.loyalty for voter, _ in samples) / len(samples)
                    social_values = [vector.get("Socialism", 0.0) for _, vector in samples]
                    dispersion = max(social_values) - min(social_values) if social_values else 0.0
                    rebellion = max(0.05, min(0.95, 0.25 + (1.0 - mean_loyalty) * 0.45 + dispersion * 0.25))
                    if len(caucus_samples) == 2:
                        side = "bardziej rynkowe" if caucus_index == 1 else "bardziej socjalne"
                        faction_name = f"Skrzydło {side}"
                    else:
                        faction_name = "Klub parlamentarny"
                else:
                    focus, rebellion, faction_name = {}, 0.25, "Klub parlamentarny"
                factions.append(Faction(
                    faction_id=f"{p_id}_caucus_{caucus_index}",
                    party_id=p_id,
                    name=faction_name,
                    ideological_focus=focus,
                    rebellion_propensity=rebellion,
                ))

            whip = Whip(
                whip_level=WhipLevel.TWO_LINE,
                whip_authority=0.80 if p_status in (PartyStatus.GOVERNMENT_LEAD, PartyStatus.COALITION_PARTNER) else 0.75,
            )

            party_mps: List[MP] = []
            for seat_index in range(seats):
                mp_id = f"MP_{p_id.upper()}_{seat_index + 1:04d}"
                sample = supporters[(seat_index * len(supporters)) // seats] if supporters and seats else None
                mp_ideo = voter_ideology(sample) if sample else dict(base_ideo)
                loyalty = max(0.0, min(1.0, sample.loyalty)) if sample else 0.5
                if len(factions) == 2 and mp_ideo:
                    faction_index = 0 if mp_ideo.get("Socialism", 0.0) <= (factions[0].ideological_focus.get("Socialism", 0.0) + factions[1].ideological_focus.get("Socialism", 0.0)) / 2.0 else 1
                else:
                    faction_index = 0
                assigned_faction = factions[faction_index]
                assigned_faction.member_ids.append(mp_id)

                is_minister = False
                portfolio = None
                if p_status in (PartyStatus.GOVERNMENT_LEAD, PartyStatus.COALITION_PARTNER) and ministers_assigned < len(game_state.ministers):
                    minister = game_state.ministers[ministers_assigned]
                    if minister.job != "none":
                        is_minister = True
                        portfolio = minister.job
                        loyalty = max(0.88, loyalty)
                        ministers_assigned += 1

                mp_obj = MP(
                    mp_id=mp_id,
                    name=f"MP {p_data.guiname[:4]} #{seat_index + 1}",
                    party_id=p_id,
                    faction_id=assigned_faction.faction_id,
                    constituency=f"Constituency {seat_index + 1}",
                    ideology_vector=mp_ideo,
                    loyalty=loyalty,
                    is_minister=is_minister,
                    portfolio=portfolio,
                )
                party_mps.append(mp_obj)
                mps_all.append(mp_obj)

            party_obj = Party(
                party_id=p_id,
                name=p_data.guiname,
                color_rgb=p_data.color_rgb,
                status=p_status,
                seats=seats,
                base_ideology=base_ideo,
                target_voter_groups=target_groups,
                voter_group_affinity=group_profile,
                profile_sample_size=len(supporters),
                game_party_type=p_data.type,
                ideology_label=ideology_label,
                description=description,
                whip=whip,
                factions=factions,
                mps=party_mps,
            )
            parties_obj[p_id] = party_obj

        if not lead_assigned and parties_obj:
            first_pid = next(iter(parties_obj))
            parties_obj[first_pid].status = PartyStatus.GOVERNMENT_LEAD
            governing_coalition.append(first_pid)

        return ParliamentState(
            total_seats=total_seats,
            parties=parties_obj,
            mps=mps_all,
            speaker_seat=speaker_seat,
            governing_coalition=governing_coalition,
            electoral_system=system,
        )
