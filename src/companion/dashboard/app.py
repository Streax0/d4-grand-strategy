"""
src/companion/dashboard/app.py
HTTP Server and REST API backend for the Interactive Parliament Visual Dashboard.
Zero external dependencies — pure Python 3 standard library.
"""

from __future__ import annotations
import http.server
import hashlib
import json
import math
import os
import subprocess
import threading
import time
import urllib.parse
import webbrowser
import sys
from pathlib import Path

# Ensure project root is in sys.path
PROJECT_ROOT = Path(__file__).resolve().parent.parent.parent.parent
if str(PROJECT_ROOT) not in sys.path:
    sys.path.insert(0, str(PROJECT_ROOT))

from typing import Any, Dict, List, Optional, Tuple

from src.parliament.models import (
    MP,
    Bill,
    ConcessionType,
    ElectoralSystem,
    Faction,
    MajorityRule,
    NegotiationOffer,
    NegotiationResult,
    ParliamentState,
    Party,
    PartyStatus,
    VoteChoice,
    VoteResult,
    Whip,
    WhipLevel,
)
from src.parliament.voting import calculate_vote
from src.parliament.confidence import evaluate_coalition_stability
from src.parliament.factions import (
    apply_negotiation_concession,
    evaluate_negotiation_offer,
    suggest_coalition_deals,
)
from src.companion.parser import AutosaveParser, GameState
from src.companion.sync import AutosaveSync


DASHBOARD_DIR = Path(__file__).resolve().parent
HTML_FILE = DASHBOARD_DIR / "index.html"


def generate_hemicycle_coordinates(
    mps: List[MP],
    parties: Dict[str, Party],
    cx: float = 400.0,
    cy: float = 375.0,
    r_min: float = 90.0,
    r_max: float = 345.0,
    num_rows: int = 10,
) -> List[Dict[str, Any]]:
    """
    Compute 2D coordinates (x, y, angle) for an authentic European-style
    semicircular parliamentary hemicycle layout.
    Parties are ordered from political left to political right.
    """
    n_seats = len(mps)
    if n_seats == 0:
        return []

    # Sort parties from left to right based on political spectrum index
    # (High socialism / low fiscal conservatism on left; high fiscal / national on right)
    def party_spectrum_score(p: Party) -> float:
        soc = p.base_ideology.get("Socialism", 0.0)
        lib = p.base_ideology.get("Liberalism", 0.0)
        fisc = p.base_ideology.get("FiscalConservatism", 0.0)
        nat = p.base_ideology.get("Nationalism", 0.0)
        return -soc - (0.5 * lib) + fisc + nat

    sorted_party_ids = sorted(parties.keys(), key=lambda pid: party_spectrum_score(parties[pid]))

    # Group MPs by sorted party order
    party_mps_map: Dict[str, List[MP]] = {pid: [] for pid in sorted_party_ids}
    for mp in mps:
        if mp.party_id in party_mps_map:
            party_mps_map[mp.party_id].append(mp)
        else:
            sorted_party_ids.append(mp.party_id)
            party_mps_map[mp.party_id] = [mp]

    ordered_mps: List[MP] = []
    for pid in sorted_party_ids:
        # Inside each party, sort ministers first, then by loyalty
        p_mps = sorted(party_mps_map[pid], key=lambda m: (not m.is_minister, -m.loyalty))
        ordered_mps.extend(p_mps)

    # Compute seats per row proportional to arc radius
    radii = [r_min + (i * (r_max - r_min) / max(1, num_rows - 1)) for i in range(num_rows)]
    total_r = sum(radii)
    seats_per_row = [max(1, int(round(n_seats * (r / total_r)))) for r in radii]

    # Adjust rounding discrepancy to match exact n_seats
    diff = n_seats - sum(seats_per_row)
    seats_per_row[-1] += diff

    seat_slots: List[Tuple[float, float, float, int]] = []
    for row_idx, (r, count) in enumerate(zip(radii, seats_per_row)):
        if count <= 0:
            continue
        margin = math.radians(6.0)  # Inset from boundary
        arc_span = math.pi - (2 * margin)
        for seat_i in range(count):
            fraction = (seat_i + 0.5) / count
            # Left to right: theta goes from (pi - margin) down to margin
            theta = (math.pi - margin) - (fraction * arc_span)
            x = cx + (r * math.cos(theta))
            y = cy - (r * math.sin(theta))
            seat_slots.append((round(x, 2), round(y, 2), round(math.degrees(theta), 1), row_idx))

    # Sort slots spatially from left to right (by theta descending)
    seat_slots.sort(key=lambda s: -s[2])

    # Assign ordered MPs to seat coordinates
    results: List[Dict[str, Any]] = []
    for idx, mp in enumerate(ordered_mps):
        slot = seat_slots[idx] if idx < len(seat_slots) else (cx, cy, 90.0, 0)
        p = parties.get(mp.party_id)
        color = p.color_rgb if p else (128, 128, 128)
        color_hex = f"#{color[0]:02x}{color[1]:02x}{color[2]:02x}"

        results.append({
            "mp_id": mp.mp_id,
            "name": mp.name,
            "party_id": mp.party_id,
            "party_name": p.name if p else mp.party_id,
            "party_color": color_hex,
            "faction_id": mp.faction_id,
            "constituency": mp.constituency,
            "is_minister": mp.is_minister,
            "portfolio": mp.portfolio,
            "loyalty": mp.loyalty,
            "x": slot[0],
            "y": slot[1],
            "angle": slot[2],
            "row": slot[3],
        })

    return results


def get_standard_preset_bills(parliament: ParliamentState) -> List[Bill]:
    """Generate curated legislative reform bills and scenarios for interactive testing."""
    lead_id = parliament.governing_coalition[0] if parliament.governing_coalition else (list(parliament.parties.keys())[0] if parliament.parties else "GOV")
    opp_id = list(parliament.parties.keys())[-1] if parliament.parties else "OPP"

    return [
        Bill(
            bill_id="BILL-ENERGY-TRANSITION",
            title="Clean Energy & Industrial Decarbonization Act",
            department="PUBLICSERVICES",
            policy_id="CleanEnergySubsidies",
            current_slider=0.40,
            target_slider=0.75,
            ideological_direction={"Environmentalism": 0.85, "Socialism": 0.30, "FiscalConservatism": -0.40},
            voting_rule=MajorityRule.SIMPLE,
            sponsor_party_id=lead_id,
        ),
        Bill(
            bill_id="BILL-ALGO-TAX",
            title="Algorithmic High-Frequency Trading & Tobin Tax",
            department="TAX",
            policy_id="AlgorithmicHighFrequencyTradingTax",
            current_slider=0.0,
            target_slider=0.55,
            ideological_direction={"Socialism": 0.65, "FiscalConservatism": -0.20, "Liberalism": -0.15},
            voting_rule=MajorityRule.SIMPLE,
            sponsor_party_id=lead_id,
        ),
        Bill(
            bill_id="BILL-FOUR-DAY-WEEK",
            title="National Four-Day Working Week Pilot Framework",
            department="WELFARE",
            policy_id="FourDayWorkingWeekPilot",
            current_slider=0.0,
            target_slider=0.50,
            ideological_direction={"Socialism": 0.75, "Liberalism": 0.40, "FiscalConservatism": -0.50},
            voting_rule=MajorityRule.SIMPLE,
            sponsor_party_id=lead_id,
        ),
        Bill(
            bill_id="BILL-CONSTITUTIONAL-REFORM",
            title="Independent Judiciary & Electoral Reform Charter",
            department="LAWANDORDER",
            policy_id="JudicialIndependenceProtections",
            current_slider=0.50,
            target_slider=0.85,
            ideological_direction={"Liberalism": 0.85, "Socialism": 0.20, "Nationalism": -0.30},
            voting_rule=MajorityRule.TWO_THIRDS,
            sponsor_party_id=lead_id,
        ),
        Bill(
            bill_id="BILL-DEFENSE-PROCUREMENT",
            title="Autonomous Drone Swarm & Cyber Defense Act",
            department="FOREIGNPOLICY",
            policy_id="AutonomousDroneSwarmDefense",
            current_slider=0.20,
            target_slider=0.70,
            ideological_direction={"Nationalism": 0.75, "Liberalism": -0.40, "FiscalConservatism": -0.35},
            voting_rule=MajorityRule.SIMPLE,
            sponsor_party_id=lead_id,
        ),
        Bill(
            bill_id="CONFIDENCE-MOTION-GOV",
            title="Affirmative Confidence Motion in Her Majesty's Government",
            department="GENERAL",
            is_confidence_motion=True,
            ideological_direction={"Liberalism": 0.1, "Socialism": 0.1},
            voting_rule=MajorityRule.ABSOLUTE,
            sponsor_party_id=lead_id,
        ),
        Bill(
            bill_id="CONFIDENCE-MOTION-OPP",
            title="Opposition Motion of No Confidence in the Prime Minister",
            department="GENERAL",
            is_confidence_motion=True,
            ideological_direction={"Liberalism": -0.2, "FiscalConservatism": 0.3},
            voting_rule=MajorityRule.SIMPLE,
            sponsor_party_id=opp_id,
        ),
    ]


_last_proc_check_time: float = 0.0
_last_proc_check_res: bool = False


def check_game_process_running() -> bool:
    """Check if Democracy4.exe is running on the system with 5-second TTL cache."""
    global _last_proc_check_time, _last_proc_check_res
    now = time.time()
    if now - _last_proc_check_time < 5.0:
        return _last_proc_check_res

    _last_proc_check_time = now
    res = False
    try:
        import psutil
        for p in psutil.process_iter(['name']):
            name = p.info.get('name')
            if name and 'democracy4' in name.lower():
                res = True
                break
    except Exception:
        pass

    if not res:
        try:
            output = subprocess.check_output(
                'tasklist /FI "IMAGENAME eq Democracy4.exe"',
                shell=True,
                text=True,
                stderr=subprocess.DEVNULL
            )
            res = "Democracy4.exe" in output
        except Exception:
            res = False

    _last_proc_check_res = res
    return res


def find_default_savegame() -> Optional[Path]:
    """Locate the most recently updated Democracy 4 autosave.xml."""
    candidates: List[Path] = []
    home = Path.home()
    candidate_roots = [
        home / "Documents",
        home / "OneDrive" / "Documents",
        home / "OneDrive" / "Dokumenty",
        home / "Dokumenty",
    ]
    for root in candidate_roots:
        candidates.append(root / "My Games" / "Democracy4" / "savegames" / "autosave.xml")

    try:
        import ctypes
        from ctypes import wintypes
        buf = ctypes.create_unicode_buffer(260)
        if ctypes.windll.shell32.SHGetFolderPathW(None, 5, None, 0, buf) == 0:
            candidates.append(Path(buf.value) / "My Games" / "Democracy4" / "savegames" / "autosave.xml")
    except Exception:
        pass

    candidates = list(dict.fromkeys(candidates))
    valid = [p for p in candidates if p.exists()]
    if valid:
        return max(valid, key=lambda p: os.path.getmtime(p))
    return None


class ParliamentDashboardServer:
    """Stateful companion manager coordinating HTTP requests and parliamentary state."""

    def __init__(
        self,
        parliament_state: Optional[ParliamentState] = None,
        savegame_path: Optional[str | Path] = None,
        pc_balance: int = 100,
    ) -> None:
        self.lock = threading.RLock()
        self.state_version: int = 1
        self._cached_hemicycle: Optional[List[Dict[str, Any]]] = None
        self._custom_state = parliament_state is not None
        if savegame_path is not None:
            self.savegame_path = Path(savegame_path)
        elif self._custom_state:
            self.savegame_path = None
        else:
            self.savegame_path = find_default_savegame()

        self.pc_balance = pc_balance
        self.active_bill: Optional[Bill] = None
        self.last_vote_result: Optional[VoteResult] = None
        self.proposals: List[Bill] = []
        self._legislative_docket: Dict[str, Bill] = {}
        self._pending_verdicts: Dict[str, Tuple[Bill, VoteResult]] = {}
        self._resolved_bills: set[str] = set()
        self._applied_verdict_bills: set[str] = set()
        self.turn_number: int = 1
        self.country_name: str = "Polska"
        self._last_country_name: str = ""
        self._last_turn_number: int = -1
        self._frozen_policies: set = set()
        self.active_coalition_partners: set[str] = set()
        self._native_last_command_id: str = ""
        self._native_last_command_ok: bool = True
        self._native_last_command_message: str = ""
        self._native_suggestions: List[Dict[str, Any]] = []

        if parliament_state is not None:
            self.state = parliament_state
        elif self.savegame_path and self.savegame_path.exists():
            try:
                gstate = AutosaveParser.parse_file(self.savegame_path)
                self.state = AutosaveParser.to_parliament_state(gstate)
                self.pc_balance = int(gstate.political_capital)
                self.country_name = getattr(gstate, "mission_name", "Polska").capitalize()
            except Exception as e:
                print(f"[DashboardServer] Note: Falling back to mock state: {e}")
                mock_game = AutosaveParser.generate_mock_state()
                self.state = AutosaveParser.to_parliament_state(mock_game)
        else:
            mock_game = AutosaveParser.generate_mock_state()
            self.state = AutosaveParser.to_parliament_state(mock_game)

        self.bills: List[Bill] = get_standard_preset_bills(self.state)
        self.active_bill = self.bills[0] if self.bills else None

        self._last_save_mtime = 0.0
        if self.savegame_path and self.savegame_path.exists():
            try:
                self._last_save_mtime = os.path.getmtime(self.savegame_path)
            except Exception:
                pass

        # Scan real savegame proposals if save file available and not custom state
        if not self._custom_state:
            self.refresh_from_savegame()

    def check_savegame_change(self) -> bool:
        """Check if autosave.xml has updated on disk, and refresh if changed."""
        if self._custom_state:
            return False
        if not self.savegame_path or not self.savegame_path.exists():
            candidate = find_default_savegame()
            if candidate and candidate.exists():
                self.savegame_path = candidate
            else:
                return False
        try:
            mtime = os.path.getmtime(self.savegame_path)
            if mtime > self._last_save_mtime:
                self._last_save_mtime = mtime
                self.refresh_from_savegame()
                return True
        except Exception:
            pass
        return False

    def consume_native_proposals(self) -> bool:
        """Import policy activations captured directly from the running game process."""
        if self._custom_state or not self.savegame_path or not self.savegame_path.exists():
            return False
        proposal_dir = AutosaveSync.native_runtime_dir() / "proposals"
        if not proposal_dir.exists():
            return False

        changed = False
        for event_path in sorted(proposal_dir.glob("*.json")):
            try:
                payload = json.loads(event_path.read_text(encoding="utf-8"))
                policy_id = str(payload.get("policy_id", "")).strip()
                target = float(payload.get("target_slider", 0.0))
                if not policy_id or target <= 0.0:
                    continue

                bill_id = f"BILL-{policy_id.upper()}"
                # A new game-memory activation is an explicit re-proposal after rejection.
                self._resolved_bills.discard(bill_id)
                self._resolved_bills.discard(policy_id)
                self._applied_verdict_bills.discard(bill_id)

                if bill_id not in self._legislative_docket:
                    department, ideology = AutosaveSync.infer_policy_department(policy_id)
                    lead = next((p for p in self.state.parties.values()
                                 if p.status == PartyStatus.GOVERNMENT_LEAD), None)
                    cost = AutosaveSync.get_policy_costs().get(policy_id, {}).get("introduce", 18)
                    self._legislative_docket[bill_id] = Bill(
                        bill_id=bill_id,
                        title=f"Projekt Ustawy: {policy_id} (Wprowadzenie nowej ustawy, poziom {target:.2f})",
                        policy_id=policy_id,
                        target_slider=target,
                        current_slider=0.0,
                        department=department,
                        ideological_direction=ideology,
                        voting_rule=MajorityRule.SIMPLE,
                        sponsor_party_id=lead.party_id if lead else "",
                        political_capital_cost=cost,
                        implementation_rate=float(payload.get("implementation_rate", 1.0)),
                    )
                    changed = True

                event_path.unlink(missing_ok=True)
            except (OSError, ValueError, TypeError, json.JSONDecodeError):
                continue

        if changed:
            self.proposals = list(self._legislative_docket.values())
            AutosaveSync.write_native_docket(self.proposals)
            self.bills = self.proposals + [
                bill for bill in self.bills if bill.is_confidence_motion
            ]
            if self.proposals:
                self.active_bill = self.proposals[0]
            self.state_version += 1
        return changed

    @staticmethod
    def _native_safe_field(value: Any) -> str:
        return str(value if value is not None else "").replace("|", "/").replace("\r", " ").replace("\n", " ")

    def consume_native_ui_command(self) -> bool:
        """Apply one action sent by the in-game C++ panel."""
        command_path = AutosaveSync.native_runtime_dir() / "native-ui-command.json"
        if not command_path.exists():
            return False
        try:
            payload = json.loads(command_path.read_text(encoding="utf-8"))
            command_path.unlink(missing_ok=True)
        except (OSError, ValueError, TypeError, json.JSONDecodeError):
            return False

        command_id = str(payload.get("command_id", ""))
        action = str(payload.get("action", ""))
        ok = False
        message = "Nieznane polecenie."
        try:
            if action == "vote":
                bill_id = str(payload.get("bill_id", ""))
                rule = str(payload.get("voting_rule", "SIMPLE"))
                if not any(item.bill_id == bill_id for item in self.proposals):
                    raise ValueError("Ten projekt nie oczekuje już na głosowanie.")
                result = self.execute_division(bill_id=bill_id, voting_rule=rule)
                ok = True
                message = result.message or ("Ustawa przyjęta." if result.passed else "Ustawa odrzucona.")
            elif action == "select_bill":
                bill_id = str(payload.get("bill_id", ""))
                bill = next((item for item in self.bills if item.bill_id == bill_id), None)
                if bill:
                    self.active_bill = bill
                    self.state_version += 1
                    ok, message = True, "Wybrano projekt ustawy."
                else:
                    message = "Nie znaleziono projektu ustawy."
            elif action == "whip":
                party_id = str(payload.get("party_id", ""))
                party = self.state.parties.get(party_id)
                if party and party.status in (PartyStatus.GOVERNMENT_LEAD, PartyStatus.COALITION_PARTNER):
                    party.whip.whip_level = WhipLevel(str(payload.get("whip_level", WhipLevel.TWO_LINE.value)))
                    party.whip.whip_authority = max(0.0, min(1.0, float(payload.get("whip_authority", party.whip.whip_authority))))
                    self.state_version += 1
                    ok, message = True, f"Zmieniono dyscyplinę: {party.name}."
                else:
                    message = "Dyscyplinę można zmienić tylko w partii rządzącej."
            elif action == "coalition_form":
                result = self.form_coalition_pact(str(payload.get("party_id", "")))
                ok, message = bool(result.get("success")), str(result.get("message", ""))
            elif action == "coalition_break":
                result = self.dissolve_coalition_pact(str(payload.get("party_id", "")))
                ok, message = bool(result.get("success")), str(result.get("message", ""))
            elif action == "negotiate":
                if not self.proposals:
                    raise ValueError("Negocjacje są dostępne tylko przy oczekującym projekcie z gry.")
                offer = {
                    "offer_id": command_id or f"NATIVE-{int(time.time() * 1000)}",
                    "target_type": str(payload.get("target_type", "PARTY")),
                    "target_id": str(payload.get("target_id", "")),
                    "target_name": str(payload.get("target_name", "")),
                    "concession_type": str(payload.get("concession_type", "POLICY_CONCESSION")),
                    "description": str(payload.get("description", "Oferta z panelu parlamentu")),
                    "cost_pc": int(payload.get("cost_pc", 15)),
                    "value": max(0.1, min(1.0, float(payload.get("value", 0.5)))),
                }
                result = self.negotiate(offer)
                self._native_suggestions = []
                ok, message = True, result.dialogue or "Zakończono negocjacje."
            elif action == "offer_suggestion":
                if not self.proposals:
                    raise ValueError("Nie ma projektu z gry do negocjowania.")
                offer_id = str(payload.get("offer_id", ""))
                suggestion = next((item for item in self._native_suggestions if item.get("offer_id") == offer_id), None)
                if suggestion is None:
                    self._native_suggestions = self.get_suggestions()
                    suggestion = next((item for item in self._native_suggestions if item.get("offer_id") == offer_id), None)
                if suggestion is None:
                    raise ValueError("Ta podpowiedź nie jest już dostępna.")
                result = self.negotiate(suggestion)
                self._native_suggestions = []
                ok, message = True, result.dialogue or "Zakończono negocjacje."
            elif action == "suggestions":
                if not self.proposals:
                    raise ValueError("Nie ma projektu z gry do przygotowania podpowiedzi.")
                self._native_suggestions = self.get_suggestions()
                ok, message = True, f"Załadowano {len(self._native_suggestions)} propozycje negocjacyjne."
            elif action == "refresh":
                self.refresh_from_savegame()
                ok, message = True, "Odświeżono dane z zapisu gry."
        except Exception as exc:
            message = f"Nie udało się wykonać polecenia: {exc}"
        self._native_last_command_id = command_id
        self._native_last_command_ok = ok
        self._native_last_command_message = message
        return True

    def write_native_ui_state(self) -> bool:
        """Publish a compact text snapshot for the native in-game renderer."""
        try:
            with self.lock:
                state = self.state
                lines = [
                    "D4GSE_NATIVE_UI_V1",
                    "META|{}|{}|{}|{}|{}|{}|{}|{}".format(
                        self._native_safe_field(self.country_name),
                        self.turn_number,
                        state.total_seats,
                        state.government_seats,
                        state.opposition_seats,
                        self.pc_balance,
                        len(self.proposals),
                        int(state.is_majority_government),
                    ),
                ]
                for party in sorted(state.parties.values(), key=lambda item: (-item.seats, item.name)):
                    r, g, b = party.color_rgb
                    lines.append("PARTY|{}|{}|{}|{}|{}|{}|{}|{}|{:.3f}".format(
                        self._native_safe_field(party.party_id), self._native_safe_field(party.name),
                        party.seats, r, g, b, party.status.value, party.whip.whip_level.value,
                        party.whip.whip_authority,
                    ))
                    lines.append("PROFILE|{}|{}|{}|{}|{}".format(
                        self._native_safe_field(party.party_id),
                        self._native_safe_field(party.ideology_label),
                        self._native_safe_field(party.description),
                        party.profile_sample_size,
                        party.game_party_type if party.game_party_type is not None else -1,
                    ))
                    for axis, value in sorted(party.base_ideology.items()):
                        lines.append("IDEOLOGY|{}|{}|{:.4f}".format(
                            self._native_safe_field(party.party_id), self._native_safe_field(axis), value,
                        ))
                    for group, value in sorted(party.voter_group_affinity.items(), key=lambda item: (-item[1], item[0])):
                        lines.append("GROUP|{}|{}|{:.4f}".format(
                            self._native_safe_field(party.party_id), self._native_safe_field(group), value,
                        ))
                    lines.append("TARGET|PARTY|{}|{}".format(
                        self._native_safe_field(party.party_id), self._native_safe_field(party.name),
                    ))
                    for faction in party.factions:
                        lines.append("TARGET|FACTION|{}|{}".format(
                            self._native_safe_field(faction.faction_id),
                            self._native_safe_field(faction.name + " (" + party.name + ")"),
                        ))
                for mp in state.mps[:15]:
                    lines.append("TARGET|MP|{}|{}".format(
                        self._native_safe_field(mp.mp_id),
                        self._native_safe_field(mp.name + " (" + mp.party_id + ")"),
                    ))
                for mp in state.mps:
                    lines.append("MP|{}|{}|{}|{}|{}|{:.3f}|{}|{}".format(
                        self._native_safe_field(mp.mp_id), self._native_safe_field(mp.name),
                        self._native_safe_field(mp.party_id), self._native_safe_field(mp.faction_id or ""),
                        self._native_safe_field(mp.constituency), mp.loyalty, int(mp.is_minister),
                        self._native_safe_field(mp.portfolio or ""),
                    ))
                for suggestion in self._native_suggestions:
                    lines.append("SUGGESTION|{}|{}|{}|{}|{}|{}|{}|{:.3f}".format(
                        self._native_safe_field(suggestion.get("offer_id", "")),
                        self._native_safe_field(suggestion.get("target_type", "PARTY")),
                        self._native_safe_field(suggestion.get("target_id", "")),
                        self._native_safe_field(suggestion.get("target_name", "")),
                        self._native_safe_field(suggestion.get("concession_type", "POLICY_CONCESSION")),
                        self._native_safe_field(suggestion.get("description", "")),
                        int(suggestion.get("cost_pc", 0)), float(suggestion.get("value", 0.5)),
                    ))
                # The in-game chamber list must match its pending counter exactly.
                # Confidence motions and historical/default bills are not new policy activations.
                for bill in self.proposals:
                    lines.append("BILL|{}|{}|{}|{:.4f}|{:.4f}|{:.4f}|{}|{}|{}".format(
                        self._native_safe_field(bill.bill_id), self._native_safe_field(bill.title),
                        self._native_safe_field(bill.policy_id or ""),
                        bill.target_slider if bill.target_slider is not None else 0.0,
                        bill.current_slider if bill.current_slider is not None else 0.0,
                        bill.implementation_rate if bill.implementation_rate is not None else 1.0,
                        bill.political_capital_cost, int(bill.is_confidence_motion), bill.voting_rule.value,
                    ))
                result = self.last_vote_result
                if result:
                    lines.append("RESULT|{}|{}|{}|{}|{}|{}|{}".format(
                        int(result.passed), result.for_votes, result.against_votes, result.abstain_votes,
                        result.total_seats, result.majority_rule.value, int(result.quorum_met),
                    ))
                for result in state.history[-8:]:
                    lines.append("HISTORY|{}|{}|{}|{}|{}|{}".format(
                        self._native_safe_field(result.bill_id), int(result.passed), result.for_votes,
                        result.against_votes, result.abstain_votes, result.majority_rule.value,
                    ))
                lines.append("ACK|{}|{}|{}".format(
                    self._native_safe_field(self._native_last_command_id),
                    int(self._native_last_command_ok),
                    self._native_safe_field(self._native_last_command_message),
                ))
            runtime = AutosaveSync.native_runtime_dir()
            temp_path = runtime / "native-ui-state.tmp"
            state_path = runtime / "native-ui-state.txt"
            temp_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
            os.replace(temp_path, state_path)
            return True
        except (OSError, ValueError, TypeError):
            return False

    def refresh_from_savegame(self) -> None:
        """Scan real savegame for active legislative proposals and latest political capital."""
        if not self.savegame_path or not self.savegame_path.exists():
            return
        try:
            gstate = AutosaveParser.parse_file(self.savegame_path)
            current_country = getattr(gstate, "mission_name", "Polska").capitalize()
            current_turn = gstate.election.turns_since_election + 1 if hasattr(gstate, "election") and gstate.election else 1
            current_term_idx = gstate.election.current_term if hasattr(gstate, "election") and gstate.election else 0

            # Detect fresh game reset, country switch, or new election
            is_new_game = (
                current_country != self._last_country_name
                or (self._last_turn_number != -1 and current_turn < self._last_turn_number)
                or getattr(self, "state", None) is None
                or getattr(self, "_last_term_idx", -1) != current_term_idx
            )

            if is_new_game:
                if hasattr(self, "state") and self.state:
                    self.state.history.clear()
                self.last_vote_result = None
                self.active_bill = None
                self._frozen_policies.clear()
                self._legislative_docket.clear()
                self._pending_verdicts.clear()
                self._applied_verdict_bills.clear()
                self.active_coalition_partners.clear()
                self._cached_hemicycle = None
                self.state_version += 1
                if not self._custom_state:
                    self.state = AutosaveParser.to_parliament_state(gstate)

            if current_turn != self._last_turn_number:
                self.state_version += 1
                # When advancing to a new turn, clear old resolved bills so new proposals this turn are fresh
                self._resolved_bills.clear()
                self._applied_verdict_bills.clear()
                self._legislative_docket.clear()

            self._last_country_name = current_country
            self._last_turn_number = current_turn
            self._last_term_idx = current_term_idx

            if not self._custom_state and self.state is not None:
                self.pc_balance = int(gstate.political_capital)
                self.country_name = current_country
                self.turn_number = current_turn

                # Preserve active coalition pacts formed by the player!
                for cid in self.active_coalition_partners:
                    if cid in self.state.parties:
                        c_party = self.state.parties[cid]
                        c_party.status = PartyStatus.COALITION_PARTNER
                        if cid not in self.state.governing_coalition:
                            self.state.governing_coalition.append(cid)

            # Assign autonomous whip for opposition parties per legislative term
            for pid, party in self.state.parties.items():
                if party.status == PartyStatus.OPPOSITION:
                    term_idx = (self.turn_number - 1) // 4
                    key = f"{self.country_name}|{term_idx}|{pid}".encode("utf-8")
                    seed = int.from_bytes(hashlib.sha256(key).digest()[:4], "big") % 100
                    if seed < 55:
                        party.whip.whip_level = WhipLevel.THREE_LINE
                    elif seed < 85:
                        party.whip.whip_level = WhipLevel.TWO_LINE
                    else:
                        party.whip.whip_level = WhipLevel.ONE_LINE

            # Accumulate detected proposals into persistent Legislative Docket, excluding resolved bills
            detected = AutosaveSync.detect_proposals(gstate)
            for p in detected:
                if p.bill_id not in self._resolved_bills and (not p.policy_id or p.policy_id not in self._resolved_bills):
                    if p.bill_id not in self._legislative_docket:
                        self._legislative_docket[p.bill_id] = p

            # Clean out any resolved bills from docket
            self._legislative_docket = {
                bid: bill for bid, bill in self._legislative_docket.items()
                if bid not in self._resolved_bills and (not bill.policy_id or bill.policy_id not in self._resolved_bills)
            }
            proposals = list(self._legislative_docket.values())
            proposals.sort(key=lambda b: b.title)
            self.proposals = proposals
            AutosaveSync.write_native_docket(proposals)

            # Motion of No Confidence: The ONLY allowed premade bill!
            opp_lead_id = next((pid for pid, p in self.state.parties.items() if p.status == PartyStatus.OPPOSITION), "opp")
            no_confidence_bill = Bill(
                bill_id="CONFIDENCE-MOTION-OPP",
                title="Wniosek o wotum nieufności wobec rządu (Odwołanie rządu i dymisja Premiera)",
                department="GOVERNANCE",
                policy_id="NO_CONFIDENCE_MOTION",
                current_slider=1.0,
                target_slider=0.0,
                ideological_direction={"Liberalism": -0.4, "FiscalConservatism": 0.4},
                voting_rule=MajorityRule.ABSOLUTE,
                is_confidence_motion=True,
                sponsor_party_id=opp_lead_id,
                political_capital_cost=20,
            )

            # In live game: ALL real proposals accumulated in docket, plus the Motion of No Confidence!
            if not self._custom_state:
                self.bills = proposals + [no_confidence_bill]
            else:
                self.bills = get_standard_preset_bills(self.state) + [no_confidence_bill]

            # Preserve active_bill if still in bills, else default to first proposal
            existing_ids = [b.bill_id for b in self.bills]
            if not self.active_bill or self.active_bill.bill_id not in existing_ids:
                if self.last_vote_result and self.last_vote_result.bill_id in existing_ids:
                    self.active_bill = next(b for b in self.bills if b.bill_id == self.last_vote_result.bill_id)
                elif proposals:
                    self.active_bill = proposals[0]
                else:
                    self.active_bill = self.bills[0] if self.bills else None
        except Exception as e:
            print(f"[DashboardServer] Note: Could not refresh savegame: {e}")

    def get_full_state_payload(self) -> Dict[str, Any]:
        """Serialize current state and calculated metrics into JSON payload."""
        with self.lock:
            self.check_savegame_change()
            is_game_running = check_game_process_running()
            is_country_selected = bool(self.country_name and self.savegame_path and self.savegame_path.exists())

            stability_info = evaluate_coalition_stability(self.state)

            if self._cached_hemicycle is None:
                self._cached_hemicycle = generate_hemicycle_coordinates(self.state.mps, self.state.parties)

            # Map current vote choice if active_bill was voted, has pending verdict, or last_vote_result exists
            vote_map: Dict[str, Dict[str, Any]] = {}
            active_vote_result = self.last_vote_result
            if not active_vote_result and self.active_bill and self.active_bill.bill_id in self._pending_verdicts:
                active_vote_result = self._pending_verdicts[self.active_bill.bill_id][1]

            if active_vote_result:
                for rec in active_vote_result.records:
                    vote_map[rec.mp_id] = {
                        "choice": rec.choice.value,
                        "utility": round(rec.utility, 3),
                        "is_rebel": rec.is_rebel,
                        "resigned_minister": rec.resigned_minister,
                        "reason": rec.reason,
                    }

            # Overlay vote info onto fast copy of hemicycle seat coordinates
            hemicycle = []
            for s in self._cached_hemicycle:
                seat_copy = dict(s)
                mp_id = s["mp_id"]
                if mp_id in vote_map:
                    seat_copy["vote"] = vote_map[mp_id]
                else:
                    seat_copy["vote"] = {"choice": "NONE", "utility": 0.0, "is_rebel": False}
                hemicycle.append(seat_copy)

            total_seats = self.state.total_seats
            maj_threshold = (total_seats // 2) + 1

            # Prepare structured party seat breakdown for UI charts
            party_breakdown = []
            for pid, p in sorted(self.state.parties.items(), key=lambda item: -item[1].seats):
                color_hex = f"#{p.color_rgb[0]:02x}{p.color_rgb[1]:02x}{p.color_rgb[2]:02x}"
                pct = round((p.seats / total_seats) * 100, 1) if total_seats > 0 else 0.0
                party_breakdown.append({
                    "party_id": pid,
                    "name": p.name,
                    "seats": p.seats,
                    "percentage": pct,
                    "color_hex": color_hex,
                    "color_rgb": list(p.color_rgb),
                    "status": p.status.value,
                    "is_government": p.status in (PartyStatus.GOVERNMENT_LEAD, PartyStatus.COALITION_PARTNER),
                    "ideology_label": p.ideology_label,
                    "target_voter_groups": list(p.target_voter_groups),
                })

            return {
                "state_version": self.state_version,
                "game_process_running": is_game_running,
                "country_selected": is_country_selected,
                "country": self.country_name if is_country_selected else None,
                "country_name": self.country_name if is_country_selected else None,
                "turn_number": self.turn_number,
                "total_seats": total_seats,
                "majority_threshold": maj_threshold,
                "supermajority_two_thirds": int(math.ceil(total_seats * (2 / 3))),
                "supermajority_three_fifths": int(math.ceil(total_seats * (3 / 5))),
                "government_seats": self.state.government_seats,
                "opposition_seats": self.state.opposition_seats,
                "is_majority_government": self.state.is_majority_government,
                "governing_coalition": list(self.state.governing_coalition),
                "electoral_system": self.state.electoral_system.value,
                "pc_balance": self.pc_balance,
                "coalition_stability": {
                    "stability_score": stability_info.get("stability_score", 75.0),
                    "stability_index": round(stability_info.get("stability_score", 75.0) / 100.0, 3),
                    "is_stable": stability_info.get("risk_level") != "HIGH",
                    "risk_level": stability_info.get("risk_level", "LOW"),
                    "is_minority": stability_info.get("is_minority", False),
                    "majority_margin": stability_info.get("majority_margin", 0),
                    "friction_notes": stability_info.get("friction_notes", []),
                },
                "party_breakdown": party_breakdown,
                "parties": {
                    pid: {
                        "party_id": p.party_id,
                        "name": p.name,
                        "color_rgb": list(p.color_rgb),
                        "color_hex": f"#{p.color_rgb[0]:02x}{p.color_rgb[1]:02x}{p.color_rgb[2]:02x}",
                        "status": p.status.value,
                        "seats": p.seats,
                        "percentage": round((p.seats / total_seats) * 100, 1) if total_seats > 0 else 0.0,
                        "base_ideology": dict(p.base_ideology),
                        "target_voter_groups": list(p.target_voter_groups),
                        "ideology_label": p.ideology_label,
                        "description": p.description,
                        "whip": p.whip.to_dict(),
                        "factions": [f.to_dict() for f in p.factions],
                    }
                    for pid, p in self.state.parties.items()
                },
                "seats": hemicycle,
                "active_concessions": [c.to_dict() for c in self.state.active_concessions],
                "active_bill": self.active_bill.to_dict() if self.active_bill else None,
                "last_result": active_vote_result.to_dict() if active_vote_result else None,
                "history": [
                    {
                        "bill_id": h.bill_id,
                        "passed": h.passed,
                        "for_votes": h.for_votes,
                        "against_votes": h.against_votes,
                        "abstain_votes": h.abstain_votes,
                        "majority_rule": h.majority_rule.value if hasattr(h.majority_rule, "value") else str(h.majority_rule),
                        "rebellions": [{"mp_id": r.mp_id} for r in h.rebellions],
                        "minister_resignations": list(h.minister_resignations),
                    }
                    for h in self.state.history[-10:]
                ],
                "pending_proposals": [b.to_dict() for b in self.proposals],
                "bills": [b.to_dict() for b in self.bills],
                "pending_count": len(self.proposals),
                "pending_verdicts_count": len(self._pending_verdicts),
                "pending_verdicts": [
                    {"bill_id": bid, "title": b.title, "passed": res.passed}
                    for bid, (b, res) in self._pending_verdicts.items()
                ],
                "savegame_loaded": bool(self.savegame_path and self.savegame_path.exists()),
            }

    def execute_division(
        self,
        bill_id: str,
        whip_levels: Optional[Dict[str, str]] = None,
        voting_rule: Optional[str] = None,
    ) -> VoteResult:
        """Execute deterministic parliamentary vote division."""
        with self.lock:
            # Match bill
            matched_bill = next((b for b in self.bills if b.bill_id == bill_id), None)
            if not matched_bill:
                if self.active_bill and self.active_bill.bill_id == bill_id:
                    matched_bill = self.active_bill
                else:
                    raise KeyError(f"Unknown bill_id: {bill_id}")

            self.active_bill = matched_bill

            # Update voting rule if specified
            if voting_rule:
                try:
                    matched_bill.voting_rule = MajorityRule(voting_rule)
                except ValueError:
                    pass

            # Update party whips if specified
            if whip_levels:
                for pid, level_str in whip_levels.items():
                    if pid in self.state.parties:
                        try:
                            self.state.parties[pid].whip.whip_level = WhipLevel(level_str)
                        except ValueError:
                            pass

            result = calculate_vote(
                bill=matched_bill,
                mps=self.state.mps,
                parties=self.state.parties,
                quorum_threshold=0.50,
                concessions=self.state.active_concessions,
            )

            self.last_vote_result = result
            self.state.history.append(result)
            self._pending_verdicts[matched_bill.bill_id] = (matched_bill, result)
            self.state_version += 1

            # Automatically apply verdict outcome immediately to game save, RAM, and docket
            self.apply_division_verdict(matched_bill, result)
            return result

    def apply_division_verdict(self, bill: Bill, result: VoteResult) -> bool:
        """Immediately apply the result of a parliamentary division to savegame, PC, and docket."""
        if bill.bill_id in self._applied_verdict_bills:
            return True
        self._applied_verdict_bills.add(bill.bill_id)
        save_path = self.savegame_path
        if not save_path or not save_path.exists():
            save_path = find_default_savegame()
            self.savegame_path = save_path

        is_no_conf = (
            bill.is_confidence_motion
            or bill.policy_id == "NO_CONFIDENCE_MOTION"
            or bill.bill_id == "CONFIDENCE-MOTION-OPP"
            or "NIEUFNOŚĆ" in bill.title.upper()
            or "NIEUFNOŚCI" in bill.title.upper()
        )

        cost = getattr(bill, "political_capital_cost", 18)
        # Upon legislative veto/defeat: refund spent PC minus 5 PC defeat penalty
        refund = max(0, cost - 5) if not result.passed else None

        success = True
        if save_path and save_path.exists():
            try:
                success = AutosaveSync.apply_vote_outcome(
                    savegame_path=save_path,
                    bill=bill,
                    result=result,
                    political_capital_cost=0,
                    refund_pc=refund,
                    turn=self.turn_number,
                )
            except Exception as e:
                print(f"[DashboardServer] Error applying vote outcome to save: {e}")
                success = False

        if refund:
            self.pc_balance += refund
            self.sync_political_capital_to_game()

        # Mark bill and policy as permanently resolved so it never clutters the docket again
        self._resolved_bills.add(bill.bill_id)
        if bill.policy_id:
            self._resolved_bills.add(bill.policy_id)

        self._legislative_docket.pop(bill.bill_id, None)
        self.proposals = [p for p in self.proposals if p.bill_id != bill.bill_id and p.policy_id != bill.policy_id]
        AutosaveSync.write_native_docket(self.proposals)
        if not self._custom_state:
            no_conf = next((b for b in self.bills if b.bill_id == "CONFIDENCE-MOTION-OPP"), None)
            self.bills = list(self.proposals)
            if no_conf and no_conf not in self.bills:
                self.bills.append(no_conf)
            elif not no_conf:
                opp_lead_id = next((pid for pid, p in self.state.parties.items() if p.status == PartyStatus.OPPOSITION), "opp")
                self.bills.append(
                    Bill(
                        bill_id="CONFIDENCE-MOTION-OPP",
                        title="Wniosek o wotum nieufności wobec rządu (Odwołanie rządu i dymisja Premiera)",
                        department="GOVERNANCE",
                        policy_id="NO_CONFIDENCE_MOTION",
                        current_slider=1.0,
                        target_slider=0.0,
                        ideological_direction={"Liberalism": -0.4, "FiscalConservatism": 0.4},
                        voting_rule=MajorityRule.ABSOLUTE,
                        is_confidence_motion=True,
                        sponsor_party_id=opp_lead_id,
                        political_capital_cost=20,
                    )
                )
        if self.bills:
            self.active_bill = bill if bill in self.bills else self.bills[0]
        else:
            self.active_bill = bill

        return success

    def sync_political_capital_to_game(self) -> None:
        """Synchronize companion pc_balance into live Democracy 4 RAM and autosave.xml."""
        try:
            from src.companion.memory_bridge import get_memory_bridge
            bridge = get_memory_bridge()
            if bridge.is_attached():
                bridge.write_political_capital(float(self.pc_balance))
        except Exception:
            pass

        if self.savegame_path and self.savegame_path.exists():
            try:
                with open(self.savegame_path, "r", encoding="utf-8", errors="ignore") as f:
                    xml_content = f.read()
                updated = re.sub(
                    r"(<politicalcapital>\s*<points>)[\d\.\-]+(</points>)",
                    rf"\g<1>{float(self.pc_balance):.6f}\g<2>",
                    xml_content,
                )
                if updated != xml_content:
                    with open(self.savegame_path, "w", encoding="utf-8") as f:
                        f.write(updated)
                    self._last_save_mtime = os.path.getmtime(self.savegame_path)
            except Exception:
                pass

    def negotiate(self, offer_data: Dict[str, Any]) -> NegotiationResult:
        """Evaluate and apply a coalition negotiation offer."""
        with self.lock:
            offer = NegotiationOffer.from_dict(offer_data)
            bill = self.active_bill or self.bills[0]

            res = evaluate_negotiation_offer(
                bill=bill,
                offer=offer,
                parliament=self.state,
                available_pc=self.pc_balance,
            )

            if res.accepted:
                self.pc_balance = max(0, self.pc_balance - res.cost_paid)
                self.sync_political_capital_to_game()
                # Re-run division automatically with new concession in place
                self.execute_division(bill.bill_id)

            return res

    def get_suggestions(self) -> List[Dict[str, Any]]:
        """Get ranked AI deal suggestions for current bill."""
        with self.lock:
            bill = self.active_bill or self.bills[0]
            deals = suggest_coalition_deals(bill=bill, parliament=self.state)
            return [d.to_dict() for d in deals]

    def form_coalition_pact(self, party_id: str) -> Dict[str, Any]:
        """Form a formal coalition pact with an opposition party to achieve government majority."""
        with self.lock:
            if not self.state or party_id not in self.state.parties:
                return {"success": False, "message": f"Partia {party_id} nie istnieje."}
            party = self.state.parties[party_id]
            if party.status in (PartyStatus.GOVERNMENT_LEAD, PartyStatus.COALITION_PARTNER):
                return {"success": False, "message": f"Partia {party.name} już znajduje się w koalicji rządowej."}

            # Deduct political capital if available (up to 25 PC), but never block coalition formation
            cost_pc = 25
            if self.pc_balance >= cost_pc:
                self.pc_balance -= cost_pc
            else:
                self.pc_balance = 0
            self.sync_political_capital_to_game()

            # Set as coalition partner
            party.status = PartyStatus.COALITION_PARTNER
            if party_id not in self.state.governing_coalition:
                self.state.governing_coalition.append(party_id)
            self.active_coalition_partners.add(party_id)

            # Align whip to government standard
            party.whip.whip_level = WhipLevel.TWO_LINE
            party.whip.whip_authority = 0.75

            # Re-evaluate coalition stability
            evaluate_coalition_stability(self.state)
            self._cached_hemicycle = None
            self.state_version += 1

            return {
                "success": True,
                "message": f"Zawarto Pakt Koalicyjny z {party.name}! Koalicja rządowa posiada teraz {self.state.government_seats}/460 mandatów.",
            }

    def dissolve_coalition_pact(self, party_id: str) -> Dict[str, Any]:
        """Dissolve a formal coalition pact, returning party to opposition."""
        with self.lock:
            if not self.state or party_id not in self.state.parties:
                return {"success": False, "message": "Partia nie istnieje."}
            party = self.state.parties[party_id]
            if party.status != PartyStatus.COALITION_PARTNER:
                return {"success": False, "message": "Ta partia nie jest partnerem koalicyjnym."}

            party.status = PartyStatus.OPPOSITION
            if party_id in self.state.governing_coalition:
                self.state.governing_coalition.remove(party_id)
            self.active_coalition_partners.discard(party_id)

            # Re-evaluate coalition stability
            evaluate_coalition_stability(self.state)
            self._cached_hemicycle = None
            self.state_version += 1

            return {
                "success": True,
                "message": f"Zerwano Pakt Koalicyjny z {party.name}. Partia przeszła do opozycji ({self.state.government_seats}/460 mandatów rządowych).",
            }


class DashboardRequestHandler(http.server.SimpleHTTPRequestHandler):
    """Custom HTTP Request Handler serving dashboard frontend and REST endpoints."""

    server_context: ParliamentDashboardServer
    protocol_version = "HTTP/1.0"

    def do_GET(self) -> None:
        parsed = urllib.parse.urlparse(self.path)
        path = parsed.path

        if path in ("/", "/index.html", "/dashboard"):
            self.serve_dashboard_html()
        elif path == "/api/state":
            self.send_json_response(self.server_context.get_full_state_payload())
        elif path == "/api/refresh":
            with self.server_context.lock:
                self.server_context.refresh_from_savegame()
            self.send_json_response(self.server_context.get_full_state_payload())
        elif path == "/api/bills":
            with self.server_context.lock:
                self.server_context.check_savegame_change()
                payload = [b.to_dict() for b in self.server_context.bills]
            self.send_json_response({"bills": payload})
        elif path == "/api/suggestions":
            self.send_json_response({"suggestions": self.server_context.get_suggestions()})
        else:
            self.send_error(404, "Endpoint Not Found")

    def do_POST(self) -> None:
        parsed = urllib.parse.urlparse(self.path)
        path = parsed.path

        content_len = int(self.headers.get("Content-Length", 0))
        body = self.rfile.read(content_len).decode("utf-8") if content_len > 0 else "{}"
        try:
            data = json.loads(body)
        except Exception:
            data = {}

        if path == "/api/vote":
            bill_id = data.get("bill_id", "")
            whip_levels = data.get("whip_levels")
            voting_rule = data.get("voting_rule")
            result = self.server_context.execute_division(
                bill_id=bill_id,
                whip_levels=whip_levels,
                voting_rule=voting_rule,
            )
            # Return updated full state
            self.send_json_response({
                "vote_result": result.to_dict(),
                "state": self.server_context.get_full_state_payload(),
            })

        elif path == "/api/negotiate":
            offer_data = data.get("offer", {})
            res = self.server_context.negotiate(offer_data)
            self.send_json_response({
                "negotiation_result": res.to_dict(),
                "state": self.server_context.get_full_state_payload(),
            })

        elif path == "/api/coalition/form":
            party_id = data.get("party_id", "")
            res = self.server_context.form_coalition_pact(party_id)
            self.send_json_response({
                "result": res,
                "state": self.server_context.get_full_state_payload(),
            })

        elif path == "/api/coalition/break":
            party_id = data.get("party_id", "")
            res = self.server_context.dissolve_coalition_pact(party_id)
            self.send_json_response({
                "result": res,
                "state": self.server_context.get_full_state_payload(),
            })

        elif path == "/api/whip":
            party_id = data.get("party_id")
            whip_level = data.get("whip_level")
            whip_auth = data.get("whip_authority")

            with self.server_context.lock:
                if party_id in self.server_context.state.parties:
                    p = self.server_context.state.parties[party_id]
                    # Player can only control whip for their governing coalition!
                    if p.status in (PartyStatus.GOVERNMENT_LEAD, PartyStatus.COALITION_PARTNER):
                        if whip_level:
                            p.whip.whip_level = WhipLevel(whip_level)
                        if whip_auth is not None:
                            p.whip.whip_authority = float(whip_auth)
                        self.server_context.state_version += 1
                # Note: Do NOT automatically re-simulate active division on whip change!
                # Vote outcomes are only calculated and revealed when the player clicks [ ZARZĄDŹ GŁOSOWANIE ]!
            self.send_json_response({"success": True, "state": self.server_context.get_full_state_payload()})

        elif path == "/api/select_bill":
            bill_id = data.get("bill_id", "")
            with self.server_context.lock:
                matched = next((b for b in self.server_context.bills if b.bill_id == bill_id), None)
                if matched:
                    self.server_context.active_bill = matched
                    self.server_context.state_version += 1
            self.send_json_response({"success": True, "state": self.server_context.get_full_state_payload()})

        elif path == "/api/sync":
            # Sync to savegame if active bill was voted
            save_path = self.server_context.savegame_path
            if not save_path or not save_path.exists():
                save_path = find_default_savegame()
                self.server_context.savegame_path = save_path

            if save_path and save_path.exists() and self.server_context.last_vote_result:
                try:
                    bill = self.server_context.active_bill
                    result = self.server_context.last_vote_result
                    if bill:
                        verdict_already_applied = bill.bill_id in self.server_context._applied_verdict_bills
                        # Special handling for Motion of No Confidence
                        is_no_conf = AutosaveSync.is_no_confidence_motion(bill)
                        if is_no_conf:
                            success = True
                            if not verdict_already_applied:
                                success = AutosaveSync.apply_vote_outcome(
                                    savegame_path=save_path,
                                    bill=bill,
                                    result=result,
                                    turn=self.server_context.turn_number,
                                )
                                if success:
                                    self.server_context._applied_verdict_bills.add(bill.bill_id)
                            if result.passed:
                                msg = "RZĄD UPADŁ! Sejm uchwalił wotum nieufności wobec Premiera. Gabinet został rozwiązany, a procedura wyborcza zostanie uruchomiona w następnej turze."
                            else:
                                msg = "🛡️ Wotum nieufności zostało ODRZUCONE przez Sejm! Rząd utrzymał zaufanie większości parlamentarnej."
                            self.server_context.last_vote_result = None
                            self.server_context.refresh_from_savegame()
                            self.send_json_response({
                                "success": success,
                                "message": msg,
                                "reload_required": False,
                                "state": self.server_context.get_full_state_payload(),
                            })
                            return

                        if bill.is_confidence_motion:
                            success = True
                            if not verdict_already_applied:
                                success = AutosaveSync.apply_vote_outcome(
                                    savegame_path=save_path,
                                    bill=bill,
                                    result=result,
                                    turn=self.server_context.turn_number,
                                )
                                if success:
                                    self.server_context._applied_verdict_bills.add(bill.bill_id)
                            if result.passed:
                                msg = "Rząd uzyskał wotum zaufania. Gabinet pozostaje u władzy."
                            else:
                                msg = "Rząd nie uzyskał wotum zaufania i musi ustąpić."
                            self.server_context.last_vote_result = None
                            self.server_context.refresh_from_savegame()
                            self.send_json_response({
                                "success": success,
                                "message": msg,
                                "reload_required": False,
                                "state": self.server_context.get_full_state_payload(),
                            })
                            return

                        cost = getattr(bill, "political_capital_cost", 18)
                        # On rejection: 100% full refund of PC cost!
                        # On approval: cost was already deducted when introduced in game, do not double-charge!
                        refund = cost if not result.passed else None
                        success = True
                        if not verdict_already_applied:
                            success = AutosaveSync.apply_vote_outcome(
                                savegame_path=save_path,
                                bill=bill,
                                result=result,
                                political_capital_cost=0,
                                refund_pc=refund,
                                turn=self.server_context.turn_number,
                            )
                            if success:
                                self.server_context._applied_verdict_bills.add(bill.bill_id)
                        if refund and not verdict_already_applied:
                            self.server_context.pc_balance += refund
                            self.server_context.sync_political_capital_to_game()

                        # Remove resolved proposal from pending proposals list and docket
                        self.server_context.proposals = [p for p in self.server_context.proposals if p.policy_id != bill.policy_id]
                        self.server_context._legislative_docket.pop(bill.bill_id, None)
                        self.server_context._pending_verdicts.pop(bill.bill_id, None)
                        self.server_context.last_vote_result = None
                        self.server_context.refresh_from_savegame()
                        status_str = "UCHWALONA (WDROŻONA DO GRY)" if result.passed else "ODRZUCONA (ANULOWANA Z GRY)"
                        refund_msg = f" (Zwrócono {refund} PC [100%])" if refund else ""
                        self.send_json_response({
                            "success": success,
                            "message": f"⚡ Decyzja Sejmu [{status_str}]{refund_msg} została natychmiast wprowadzona w pamięci RAM gry oraz w pliku zapisu! Możesz grać dalej w Democracy 4 bez przeładowywania zapisu.",
                            "reload_required": False,
                            "ram_synced": True,
                            "state": self.server_context.get_full_state_payload(),
                        })
                        return
                    self.send_json_response({"success": True, "message": "Głosowanie proceduralne zakończone (brak powiązanej polityki)."})
                    return
                except Exception as e:
                    self.send_json_response({"success": False, "error": str(e)}, status=500)
                    return
            self.send_json_response({"success": True, "message": "Symulacja zakończona (brak aktywnego pliku zapisu)."})

        elif path == "/api/sync_batch":
            save_path = self.server_context.savegame_path
            if not save_path or not save_path.exists():
                save_path = find_default_savegame()
                self.server_context.savegame_path = save_path

            if not save_path or not save_path.exists():
                self.send_json_response({"success": False, "error": "Brak pliku zapisu autosave.xml"}, status=400)
                return

            verdicts = dict(self.server_context._pending_verdicts)
            if not verdicts:
                self.send_json_response({"success": False, "message": "Brak oczekujących werdyktów w kolejce sesji."})
                return

            try:
                passed_count = 0
                rejected_count = 0
                total_refund = 0
                for bid, (bill, result) in verdicts.items():
                    if bid in self.server_context._applied_verdict_bills:
                        continue
                    cost = getattr(bill, "political_capital_cost", 18)
                    refund = cost if not result.passed else None
                    success = AutosaveSync.apply_vote_outcome(
                        savegame_path=save_path,
                        bill=bill,
                        result=result,
                        political_capital_cost=0,
                        refund_pc=refund,
                        turn=self.server_context.turn_number,
                    )
                    if success:
                        self.server_context._applied_verdict_bills.add(bid)
                    if result.passed:
                        passed_count += 1
                    else:
                        rejected_count += 1
                        total_refund += (refund or 0)

                    self.server_context._legislative_docket.pop(bid, None)

                if total_refund > 0:
                    self.server_context.pc_balance += total_refund
                    self.server_context.sync_political_capital_to_game()

                self.server_context._pending_verdicts.clear()
                self.server_context.last_vote_result = None
                self.server_context.refresh_from_savegame()

                msg = (
                    f"⚡ ZASTOSOWANO PAKIET {len(verdicts)} USTAW BEZPOŚREDNIO W RAM I ZAPISIE! "
                    f"Uchwalono: {passed_count}, Odrzucono: {rejected_count}. "
                    f"Zwrócono łącznie {total_refund} PC. "
                    f"Zmiany obowiązują natychmiast w działającej grze – graj dalej bez wchodzenia w menu wczytywania."
                )
                self.send_json_response({
                    "success": True,
                    "message": msg,
                    "reload_required": False,
                    "ram_synced": True,
                    "state": self.server_context.get_full_state_payload(),
                })
                return
            except Exception as e:
                self.send_json_response({"success": False, "error": str(e)}, status=500)
                return

        else:
            self.send_error(404, "Endpoint Not Found")

    def serve_dashboard_html(self) -> None:
        """Serve the modern visual dashboard HTML document."""
        if not HTML_FILE.exists():
            self.send_error(500, "Dashboard index.html not found.")
            return

        content = HTML_FILE.read_bytes()
        self.send_response(200)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.send_header("Content-Length", str(len(content)))
        self.end_headers()
        self.wfile.write(content)

    def send_json_response(self, data: Any, status: int = 200) -> None:
        encoded = json.dumps(data, indent=2).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(encoded)))
        self.end_headers()
        self.wfile.write(encoded)

    def log_message(self, format: str, *args: Any) -> None:
        # Suppress noisy HTTP request logging during tests
        pass


def create_dashboard_server(
    parliament_state: Optional[ParliamentState] = None,
    savegame_path: Optional[Path] = None,
    port: int = 8080,
    pc_balance: int = 100,
) -> Tuple[http.server.HTTPServer, ParliamentDashboardServer]:
    """Create configured HTTPServer instance without blocking."""
    manager = ParliamentDashboardServer(parliament_state, savegame_path, pc_balance)

    class CustomHandler(DashboardRequestHandler):
        server_context = manager

    server = http.server.ThreadingHTTPServer(("127.0.0.1", port), CustomHandler)
    server.daemon_threads = True

    return server, manager


def run_dashboard(
    parliament_state: Optional[ParliamentState] = None,
    savegame_path: Optional[Path] = None,
    port: int = 8080,
    open_browser: bool = True,
    blocking: bool = True,
    pc_balance: int = 100,
) -> Tuple[http.server.HTTPServer, ParliamentDashboardServer]:
    """
    Launch the interactive visual dashboard web server.
    """
    server, manager = create_dashboard_server(
        parliament_state=parliament_state,
        savegame_path=savegame_path,
        port=port,
        pc_balance=pc_balance,
    )

    port = int(server.server_address[1])
    try:
        runtime_dir = AutosaveSync.native_runtime_dir()
        port_file = runtime_dir / "dashboard-port"
        temp_port_file = runtime_dir / "dashboard-port.tmp"
        temp_port_file.write_text(str(port), encoding="ascii")
        os.replace(temp_port_file, port_file)
    except OSError as exc:
        print(f"[DashboardServer] Could not publish local panel port: {exc}")

    url = f"http://127.0.0.1:{port}/"
    print("=" * 60)
    print(" Democracy 4: Grand Strategy Expansion — Parliament Dashboard")
    print("=" * 60)
    print(f" [INFO] Live Parliament Web Dashboard running at: {url}")
    print(f" [INFO] Chamber Size: {manager.state.total_seats} seats")
    print(f" [INFO] Majority Status: {'Majority' if manager.state.is_majority_government else 'Minority'} Government")
    print(" Press Ctrl+C in terminal to stop.")
    print("=" * 60)

    if open_browser:
        t = threading.Timer(0.8, lambda: webbrowser.open(url))
        t.daemon = True
        t.start()

    def live_save_watcher() -> None:
        while getattr(server, "d4gse_watcher_active", True):
            try:
                with manager.lock:
                    manager.check_savegame_change()
                    manager.consume_native_proposals()
                    manager.consume_native_ui_command()
                    manager.write_native_ui_state()
            except Exception:
                pass
            time.sleep(1.0)

    server.d4gse_watcher_active = True
    watcher_thread = threading.Thread(
        target=live_save_watcher,
        name="D4GSE-LiveSaveWatcher",
        daemon=True,
    )
    watcher_thread.start()

    if blocking:
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            print("\n[INFO] Dashboard server stopped.")
            server.server_close()

    return server, manager


def run_native_companion(savegame_path: Optional[Path] = None) -> None:
    """Run the voting engine and file bridge used by the in-process C++ panel."""
    manager = ParliamentDashboardServer(savegame_path=savegame_path)
    runtime_dir = AutosaveSync.native_runtime_dir()
    manager.write_native_ui_state()
    print("[D4GSE] Native Parliament service ready; no browser UI is started.")
    print(f"[D4GSE] Chamber: {manager.state.total_seats} seats; session: {runtime_dir.name}")
    while True:
        try:
            with manager.lock:
                manager.check_savegame_change()
                manager.consume_native_proposals()
                manager.consume_native_ui_command()
                manager.write_native_ui_state()
            time.sleep(0.25)
        except KeyboardInterrupt:
            break
        except Exception as exc:
            print(f"[D4GSE] Native Parliament service retry: {exc}")
            time.sleep(0.5)


if __name__ == "__main__":
    run_native_companion()


