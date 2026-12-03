"""
src/companion/sync.py
Bidirectional synchronization between Democracy 4 autosave.xml and the Parliamentary legislative engine.
"""

from __future__ import annotations
import os
import re
import tempfile
import json
import csv
import uuid
from pathlib import Path
from typing import Dict, List, Optional, Tuple

from src.parliament.models import Bill, MajorityRule, VoteResult
from src.companion.parser import GameState, PolicyState


class AutosaveSync:
    """
    Ingestion and modification layer for Democracy 4 savegame files.
    Detects pending slider shifts as legislative proposals and applies voting outcomes.
    """

    # Domain classification for common policy keywords
    DEPARTMENT_MAPPINGS = {
        "Tax": ("TAX", {"FiscalConservatism": 0.4, "Socialism": 0.3}),
        "IncomeTax": ("TAX", {"Socialism": 0.5, "FiscalConservatism": -0.4}),
        "CorporationTax": ("TAX", {"Socialism": 0.6, "FiscalConservatism": -0.5}),
        "Carbon": ("ENVIRONMENT", {"Environmentalism": 0.8, "FiscalConservatism": -0.2}),
        "Police": ("LAW_AND_ORDER", {"LawAndOrder": 0.7, "Liberalism": -0.4}),
        "Military": ("DEFENSE", {"Nationalism": 0.7, "FiscalConservatism": -0.3}),
        "Defense": ("DEFENSE", {"Nationalism": 0.7, "FiscalConservatism": -0.3}),
        "Border": ("DEFENSE", {"Nationalism": 0.8, "Liberalism": -0.5}),
        "Welfare": ("WELFARE", {"Socialism": 0.7, "FiscalConservatism": -0.5}),
        "Healthcare": ("HEALTH", {"Socialism": 0.6, "Liberalism": 0.3}),
        "Education": ("EDUCATION", {"Liberalism": 0.5, "Socialism": 0.4}),
        "Judicial": ("JUSTICE", {"Liberalism": 0.6, "LawAndOrder": 0.4}),
        "Corruption": ("GOVERNANCE", {"Liberalism": 0.5, "LawAndOrder": 0.3}),
    }

    @staticmethod
    def native_runtime_dir() -> Path:
        """Return the isolated temporary folder shared with this game launch."""
        session_id = re.sub(r"[^A-Za-z0-9_-]", "_", os.environ.get("D4GSE_SESSION_ID", "default"))
        temp_root = Path(os.environ.get("TEMP") or tempfile.gettempdir())
        runtime_dir = temp_root / "D4GSE" / session_id
        runtime_dir.mkdir(parents=True, exist_ok=True)
        return runtime_dir

    @staticmethod
    def is_no_confidence_motion(bill: Bill) -> bool:
        """Identify a motion that removes the government; exclude affirmative confidence votes."""
        if bill.bill_id.upper() in {"CONFIDENCE-MOTION-OPP", "MOTION-NOCONF-001"}:
            return True
        if bill.policy_id == "NO_CONFIDENCE_MOTION":
            return True
        title = bill.title.upper()
        return (
            "NO CONFIDENCE" in title
            or "VOTE OF NO CONFIDENCE" in title
            or "NIEUFNOŚĆ" in title
            or "NIEUFNOŚCI" in title
            or "NOCONF" in bill.bill_id.upper()
        )

    @staticmethod
    def write_native_verdict(
        bill: Bill,
        result: VoteResult,
        turn: int = 1,
    ) -> bool:
        """Publish one atomic verdict packet for the injected native 32-bit hook."""
        if not bill.policy_id:
            return True

        temp_dir = AutosaveSync.native_runtime_dir()
        queue_dir = temp_dir / "queue"
        queue_dir.mkdir(parents=True, exist_ok=True)
        verdict_path = temp_dir / "d4gse_verdict.json"
        applied_path = temp_dir / "d4gse_verdict.json.applied"
        target = bill.target_slider if bill.target_slider is not None else 0.5
        revert = bill.current_slider if bill.current_slider is not None else 0.0
        implementation_rate = bill.implementation_rate or AutosaveSync.get_policy_implementation_rate(bill.policy_id)
        pkt_uuid = uuid.uuid4().hex
        payload = {
            "protocol": "D4GSE-NATIVE-1",
            "uuid": pkt_uuid,
            "turn": turn,
            "bill_id": bill.bill_id,
            "policy_id": bill.policy_id,
            "passed": bool(result.passed),
            "target_slider": target,
            "revert_slider": revert,
            "implementation_rate": implementation_rate,
        }

        try:
            q_path = queue_dir / f"{pkt_uuid}.json"
            with open(q_path, "w", encoding="utf-8") as qf:
                json.dump(payload, qf, ensure_ascii=False)
                qf.flush()
                os.fsync(qf.fileno())
            applied_path.unlink(missing_ok=True)
            with tempfile.NamedTemporaryFile(
                "w",
                encoding="utf-8",
                dir=temp_dir,
                delete=False,
            ) as tmp:
                json.dump(payload, tmp, ensure_ascii=False)
                tmp.flush()
                os.fsync(tmp.fileno())
                tmp_name = tmp.name
            os.replace(tmp_name, verdict_path)
            return True
        except Exception as exc:
            print(f"[AutosaveSync] Native verdict packet failed: {exc}")
            return False

    @staticmethod
    def write_native_docket(proposals: List[Bill]) -> bool:
        """Publish pending policy targets for the injected native 32-bit hook."""
        temp_dir = AutosaveSync.native_runtime_dir()
        docket_path = temp_dir / "d4gse_docket.json"
        payload = {
            "protocol": "D4GSE-NATIVE-1",
            "pending": [
                {
                    "policy_id": bill.policy_id,
                    "target_slider": bill.target_slider if bill.target_slider is not None else 0.5,
                    "implementation_rate": bill.implementation_rate or AutosaveSync.get_policy_implementation_rate(bill.policy_id),
                }
                for bill in proposals
                if bill.policy_id
            ],
        }
        try:
            with tempfile.NamedTemporaryFile(
                "w",
                encoding="utf-8",
                dir=temp_dir,
                delete=False,
            ) as tmp:
                json.dump(payload, tmp, ensure_ascii=False)
                tmp.flush()
                os.fsync(tmp.fileno())
                tmp_name = tmp.name
            os.replace(tmp_name, docket_path)
            return True
        except Exception as exc:
            print(f"[AutosaveSync] Native docket packet failed: {exc}")
            return False

    @classmethod
    def verify_policy_outcome(
        cls,
        savegame_path: str | Path,
        bill: Bill,
        result: VoteResult,
    ) -> bool:
        """Verify that an applied policy verdict is persisted exactly as requested."""
        if not bill.policy_id or bill.is_confidence_motion:
            return True
        try:
            content = Path(savegame_path).read_text(encoding="utf-8", errors="ignore")
            match = re.search(
                rf"<policy>\s*<name>{re.escape(bill.policy_id)}</name>.*?</policy>",
                content,
                re.DOTALL,
            )
            if not match:
                return False

            block = match.group(0)
            targ_match = re.search(r"<targ>([\d\.\-]+)</targ>", block)
            val_match = re.search(r"<val>([\d\.\-]+)</val>", block)
            active_match = re.search(r"<active>(\d+)</active>", block)
            if not targ_match or not val_match:
                return False

            if result.passed:
                expected = bill.target_slider if bill.target_slider is not None else 0.5
                expected_rate = bill.implementation_rate or cls.get_policy_implementation_rate(bill.policy_id)
                imp_match = re.search(r"<imp>([\d\.\-]+)</imp>", block)
                return (
                    abs(float(targ_match.group(1)) - expected) < 1e-5
                    and abs(float(val_match.group(1)) - (bill.current_slider or 0.0)) < 1e-5
                    and (not active_match or int(active_match.group(1)) == 1)
                    and (not imp_match or abs(float(imp_match.group(1)) - expected_rate) < 1e-5)
                )

            expected = bill.current_slider if bill.current_slider is not None else 0.0
            if expected <= 0.0:
                active = int(active_match.group(1)) if active_match else 0
                imp_match = re.search(r"<imp>([\d\.\-]+)</imp>", block)
                return (
                    abs(float(targ_match.group(1))) < 1e-5
                    and abs(float(val_match.group(1))) < 1e-5
                    and active == 0
                    and (not imp_match or abs(float(imp_match.group(1))) < 1e-5)
                )
            return (
                abs(float(targ_match.group(1)) - expected) < 1e-5
                and abs(float(val_match.group(1)) - expected) < 1e-5
                and (not active_match or int(active_match.group(1)) == 1)
            )
        except Exception:
            return False

    @classmethod
    def _policy_csv_paths(cls) -> List[Path]:
        """Find the active mod policy table and, if needed, the base-game table."""
        candidates = [
            Path.cwd() / "data" / "simulation" / "policies.csv",
            Path(__file__).resolve().parents[2] / "data" / "simulation" / "policies.csv",
        ]
        game_dir = os.environ.get("D4GSE_GAME_DIR")
        if game_dir:
            candidates.append(Path(game_dir) / "data" / "simulation" / "policies.csv")
        seen = set()
        unique = []
        for candidate in candidates:
            if not candidate.exists():
                continue
            resolved = str(candidate.resolve())
            if resolved in seen:
                continue
            seen.add(resolved)
            unique.append(candidate)
        return unique

    @classmethod
    def get_policy_implementation_rate(cls, policy_name: str, fallback: float = 1.0) -> float:
        """Convert the policy definition's implementation-turn count into the game's per-turn rate."""
        for csv_path in cls._policy_csv_paths():
            try:
                with csv_path.open("r", encoding="utf-8-sig", errors="ignore", newline="") as f:
                    rows = list(csv.reader(f))
                header_index = next(
                    (i for i, row in enumerate(rows) if "name" in [cell.strip().lower() for cell in row]
                     and "implementation" in [cell.strip().lower() for cell in row]),
                    None,
                )
                if header_index is None:
                    continue
                header = [cell.strip().lower() for cell in rows[header_index]]
                name_index = header.index("name")
                implementation_index = header.index("implementation")
                for row in rows[header_index + 1:]:
                    if len(row) <= max(name_index, implementation_index):
                        continue
                    if row[name_index].strip() != policy_name:
                        continue
                    turns = float(row[implementation_index].strip())
                    return 1.0 / max(1.0, turns)
            except (OSError, ValueError, IndexError):
                continue
        try:
            rate = float(fallback)
            return min(1.0, max(0.001, rate))
        except (TypeError, ValueError):
            return 1.0

    @classmethod
    def get_policy_costs(cls) -> Dict[str, Dict[str, int]]:
        """Parse policy costs (introduce, cancel, raise, lower) from policies.csv."""
        costs = {}
        for csv_path in cls._policy_csv_paths():
            try:
                with csv_path.open("r", encoding="utf-8-sig", errors="ignore", newline="") as f:
                    rows = list(csv.reader(f))
                header_index = next(
                    (i for i, row in enumerate(rows) if "name" in [cell.strip().lower() for cell in row]),
                    None,
                )
                if header_index is None:
                    continue
                header = [cell.strip().lower() for cell in rows[header_index]]
                name_idx = header.index("name")
                field_indices = {key: header.index(key) for key in ("introduce", "cancel", "raise", "lower") if key in header}
                for row in rows[header_index + 1:]:
                    if len(row) <= name_idx or not row[name_idx].strip():
                        continue
                    policy_name = row[name_idx].strip()
                    values = {}
                    for key, index in field_indices.items():
                        try:
                            values[key] = int(float(row[index])) if len(row) > index and row[index].strip() else 18
                        except ValueError:
                            values[key] = 18
                    costs.setdefault(policy_name, values)
            except (OSError, ValueError, IndexError):
                continue
        return costs

    @classmethod
    def infer_policy_department(cls, policy_name: str) -> Tuple[str, Dict[str, float]]:
        """Infer responsible government department and ideological vector from policy name."""
        for keyword, (dept, ideo) in cls.DEPARTMENT_MAPPINGS.items():
            if keyword.lower() in policy_name.lower():
                return dept, dict(ideo)
        return "GENERAL", {"Liberalism": 0.1, "Socialism": 0.1}

    @classmethod
    def detect_proposals(cls, state: GameState, sponsor_party_id: str = "") -> List[Bill]:
        """
        Scan parsed GameState for newly enabled policies and create one bill per activation.
        """
        bills: List[Bill] = []

        if not sponsor_party_id and state.parties:
            lead = next((p for p in state.parties if p.status == 0), state.parties[0])
            sponsor_party_id = lead.party_id

        costs = cls.get_policy_costs()

        for name, policy in state.policies.items():
            if not policy.is_newly_introduced:
                continue

            dept, base_ideo = cls.infer_policy_department(name)
            p_cost_map = costs.get(name, {})

            target_slider = policy.targ
            current_slider = 0.0
            pc_cost = p_cost_map.get("introduce", 18)
            title = f"Projekt Ustawy: {name} (Wprowadzenie nowej ustawy, poziom {target_slider:.2f})"
            direction_multiplier = 1.0

            ideological_direction = {k: v * direction_multiplier for k, v in base_ideo.items()}

            bill = Bill(
                bill_id=f"BILL-{name.upper()}",
                title=title,
                policy_id=name,
                target_slider=target_slider,
                current_slider=current_slider,
                department=dept,
                ideological_direction=ideological_direction,
                is_confidence_motion=False,
                voting_rule=MajorityRule.SIMPLE,
                sponsor_party_id=sponsor_party_id,
                political_capital_cost=pc_cost,
                implementation_rate=cls.get_policy_implementation_rate(name, policy.imp),
            )
            bills.append(bill)

        return bills

    @classmethod
    def get_all_active_policy_bills(cls, state: GameState, sponsor_party_id: str = "") -> List[Bill]:
        """
        Return bills for all currently active policies in the country,
        allowing the player to initiate parliamentary debate/repeal/reform on ANY existing law.
        """
        bills = []
        if not sponsor_party_id and state.parties:
            lead = next((p for p in state.parties if p.status == 0), state.parties[0])
            sponsor_party_id = lead.party_id
        costs = cls.get_policy_costs()

        for name, policy in sorted(state.policies.items()):
            if policy.active == 1 and policy.val > 0.0:
                dept, base_ideo = cls.infer_policy_department(name)
                bill = Bill(
                    bill_id=f"BILL-ACTIVE-{name.upper()}",
                    title=f"[OBOWIĄZUJĄCE PRAWO] {name} (Poziom: {policy.val:.2f})",
                    policy_id=name,
                    target_slider=policy.val,
                    current_slider=policy.val,
                    department=dept,
                    ideological_direction=dict(base_ideo),
                    is_confidence_motion=False,
                    voting_rule=MajorityRule.SIMPLE,
                    sponsor_party_id=sponsor_party_id,
                    political_capital_cost=costs.get(name, {}).get("cancel", 10),
                )
                bills.append(bill)
        return bills

    @staticmethod
    def unsanitize_xml(sanitized_xml: str) -> str:
        """
        Reverse the parser's sanitization:
        1. Remove synthetic <root> and </root>
        2. Convert <elem_0> back to <0> and </elem_0> back to </0>
        3. Ensure proper trailing newline and </xml> tag if present
        """
        text = sanitized_xml.strip()
        if text.startswith("<root>"):
            text = text[6:]
        if text.endswith("</root>"):
            text = text[:-7]

        # Revert elem_ tags back to pure numeric tags
        text = re.sub(r"<(/?)elem_(\d+)", r"<\1\2", text)
        return text.strip() + "\n</xml>\n"

    @classmethod
    def revert_policy_proposal_in_xml(
        cls,
        raw_xml: str,
        policy_name: str,
        revert_val: float,
    ) -> str:
        """
        Revert a defeated policy's <targ>, <val>, and <active> directly in the XML text.
        Preserves original document formatting, comments, and spacing.
        """
        pattern = re.compile(
            rf"(<policy>\s*<name>{re.escape(policy_name)}</name>.*?</policy>)",
            re.DOTALL,
        )
        def repl(match: re.Match) -> str:
            block = match.group(1)
            block = re.sub(r"(<targ>)[\d\.\-]+(</targ>)", rf"\g<1>{revert_val:.6f}\g<2>", block)
            block = re.sub(r"(<val>)[\d\.\-]+(</val>)", rf"\g<1>{revert_val:.6f}\g<2>", block)
            block = re.sub(r"(<imp>)[\d\.\-]+(</imp>)", r"\g<1>0.000000\g<2>", block)
            block = re.sub(r"(<active>)\d+(</active>)", r"\g<1>0\g<2>", block)
            return block

        modified_xml, count = pattern.subn(repl, raw_xml)
        return modified_xml

    @classmethod
    def confirm_policy_proposal_in_xml(
        cls,
        raw_xml: str,
        policy_name: str,
        target_val: float,
        implementation_rate: Optional[float] = None,
    ) -> str:
        """
        Confirm a passed policy:
        Restore its normal implementation pace and full target slider in XML.
        """
        pattern = re.compile(
            rf"(<policy>\s*<name>{re.escape(policy_name)}</name>.*?</policy>)",
            re.DOTALL,
        )
        def repl(match: re.Match) -> str:
            block = match.group(1)
            block = re.sub(r"(<targ>)[\d\.\-]+(</targ>)", rf"\g<1>{target_val:.6f}\g<2>", block)
            # Keep the new policy dormant at zero; the game now advances it at its native rate.
            block = re.sub(r"(<val>)[\d\.\-]+(</val>)", r"\g<1>0.000000\g<2>", block)
            rate = implementation_rate or cls.get_policy_implementation_rate(policy_name)
            block = re.sub(r"(<imp>)[\d\.\-]+(</imp>)", rf"\g<1>{rate:.6f}\g<2>", block)
            if target_val > 0.0:
                block = re.sub(r"(<active>)\d+(</active>)", r"\g<1>1\g<2>", block)
            return block

        modified_xml, count = pattern.subn(repl, raw_xml)
        return modified_xml

    @classmethod
    def freeze_policy_implementation_in_xml(
        cls,
        raw_xml: str,
        policy_name: str,
    ) -> str:
        """
        Kept for backwards compatibility. Pending proposals are frozen in game memory,
        never by editing a live save file.
        """
        return raw_xml

    @classmethod
    def apply_confidence_defeat_in_xml(cls, raw_xml: str) -> str:
        """
        When a Motion of No Confidence passes in Parliament, the government falls:
        1. Political capital drops to 0.0 (government collapsed).
        2. Set turns_since_election to 16 (triggers immediate general election on turn advance).
        3. Clear minister jobs to 'none' (collective cabinet dissolution).
        """
        content = raw_xml
        # 1. Zero PC
        content = re.sub(
            r"(<politicalcapital>\s*<points>)[\d\.\-]+(</points>)",
            r"\g<1>0.000000\g<2>",
            content
        )
        # 2. Advance turns_since_election to 16
        content = re.sub(
            r"(<turns_since_election>)\d+(</turns_since_election>)",
            r"\g<1>16\g<2>",
            content
        )
        # 3. Disband cabinet ministers
        content = re.sub(
            r"(<job>)[^<]+(</job>)",
            r"\g<1>none\g<2>",
            content
        )
        return content

    @classmethod
    def adjust_political_capital_in_xml(
        cls,
        raw_xml: str,
        delta: int,
    ) -> str:
        """Adjust current political capital points in the savegame XML."""
        pattern = re.compile(r"(<politicalcapital>\s*<points>)([\d\.\-]+)(</points>)", re.DOTALL)
        match = pattern.search(raw_xml)
        if match:
            current_points = float(match.group(2))
            new_points = max(0.0, current_points + delta)
            return pattern.sub(rf"\g<1>{new_points:.6f}\g<3>", raw_xml)
        return raw_xml

    @classmethod
    def confirm_proposal(
        cls,
        savegame_path: str | Path,
        policy_name: str,
        target_val: Optional[float] = None,
        output_path: Optional[str | Path] = None,
    ) -> bool:
        """Confirm a policy proposal directly in the savegame file."""
        source_path = Path(savegame_path)
        dest_path = Path(output_path) if output_path else source_path
        if not source_path.exists():
            return False

        with open(source_path, "r", encoding="utf-8", errors="ignore") as f:
            raw_content = f.read()

        if target_val is None:
            # Look up current target in XML
            pattern = re.compile(
                rf"<policy>\s*<name>{re.escape(policy_name)}</name>.*?<targ>([\d\.\-]+)</targ>",
                re.DOTALL,
            )
            match = pattern.search(raw_content)
            target_val = float(match.group(1)) if match else 0.5

        implementation_rate = cls.get_policy_implementation_rate(policy_name)
        updated_content = cls.confirm_policy_proposal_in_xml(raw_content, policy_name, target_val, implementation_rate)
        updated_content = cls.adjust_political_capital_in_xml(updated_content, -10)

        temp_dir = dest_path.parent
        with tempfile.NamedTemporaryFile("w", encoding="utf-8", dir=temp_dir, delete=False) as tmp:
            tmp.write(updated_content)
            temp_name = tmp.name

        try:
            os.replace(temp_name, dest_path)
            # Real-time Live RAM sync into running Democracy4.exe process
            try:
                from src.companion.memory_bridge import get_memory_bridge
                bridge = get_memory_bridge()
                if bridge.is_attached() and policy_name:
                    bridge.confirm_policy(policy_name, target_val, implementation_rate)
            except Exception as me:
                print(f"[AutosaveSync] Memory bridge sync note: {me}")
            return True
        except Exception:
            if os.path.exists(temp_name):
                os.remove(temp_name)
            return False
    @classmethod
    def veto_proposal(
        cls,
        savegame_path: str | Path,
        policy_name: str,
        revert_val: Optional[float] = None,
        output_path: Optional[str | Path] = None,
    ) -> bool:
        """Veto and revert a policy proposal directly in the savegame file."""
        source_path = Path(savegame_path)
        dest_path = Path(output_path) if output_path else source_path
        if not source_path.exists():
            return False

        with open(source_path, "r", encoding="utf-8", errors="ignore") as f:
            raw_content = f.read()

        if revert_val is None:
            pattern = re.compile(
                rf"<policy>\s*<name>{re.escape(policy_name)}</name>.*?<val>([\d\.\-]+)</val>",
                re.DOTALL,
            )
            match = pattern.search(raw_content)
            revert_val = float(match.group(1)) if match else 0.0

        updated_content = cls.revert_policy_proposal_in_xml(raw_content, policy_name, revert_val)
        updated_content = cls.adjust_political_capital_in_xml(updated_content, -5)

        temp_dir = dest_path.parent
        with tempfile.NamedTemporaryFile("w", encoding="utf-8", dir=temp_dir, delete=False) as tmp:
            tmp.write(updated_content)
            temp_name = tmp.name

        try:
            os.replace(temp_name, dest_path)
            # Real-time Live RAM sync into running Democracy4.exe process
            try:
                from src.companion.memory_bridge import get_memory_bridge
                bridge = get_memory_bridge()
                if bridge.is_attached() and policy_name:
                    bridge.veto_policy(policy_name)
            except Exception as me:
                print(f"[AutosaveSync] Memory bridge sync note: {me}")
            return True
        except Exception:
            if os.path.exists(temp_name):
                os.remove(temp_name)
            return False

    @classmethod
    def update_policy_rejection_notice(
        cls,
        policy_name: str,
        rejected: bool,
        turn: int = 1,
    ) -> bool:
        """
        Dynamically update or clear the rejection badge in translations/English/policies.csv
        and deployed mod directories.
        """
        translation_paths = [
            Path("translations/English/policies.csv"),
            Path(r"C:\Users\damia\OneDrive\Dokumenty\My Games\Democracy4\mods\d4gse\translations\English\policies.csv"),
            Path(r"C:\Users\damia\Documents\My Games\Democracy4\mods\d4gse\translations\English\policies.csv"),
        ]
        badge = f"[⚠️ Odrzucono przez większość sejmową w turze {turn} - projekt wymaga poparcia koalicji]"

        for p in translation_paths:
            if not p.exists():
                continue
            try:
                with open(p, "r", encoding="utf-8", errors="ignore") as f:
                    content = f.read()

                pattern = re.compile(
                    rf'(#,{re.escape(policy_name)},[^,\n\r]+,")(.*?)(")',
                    re.DOTALL
                )
                m = pattern.search(content)
                if not m:
                    continue

                prefix, desc, suffix = m.group(1), m.group(2), m.group(3)
                # Strip any existing rejection notes and normalize double newlines
                clean_desc = re.sub(r'(\\n|\n)*\[⚠️ Odrzucono przez większość sejmową[^\]]*\]', '', desc).strip()
                clean_desc = re.sub(r'(\\n|\n){3,}', r'\\n\\n', clean_desc)

                if rejected:
                    if "[Democracy 4: Grand Strategy Expansion]" in clean_desc:
                        new_desc = clean_desc.replace(
                            "[Democracy 4: Grand Strategy Expansion]",
                            f"{badge}\\n\\n[Democracy 4: Grand Strategy Expansion]"
                        )
                    else:
                        new_desc = f"{clean_desc}\\n\\n{badge}\\n\\n[Democracy 4: Grand Strategy Expansion]"
                else:
                    new_desc = clean_desc

                updated_content = content[:m.start()] + f"{prefix}{new_desc}{suffix}" + content[m.end():]
                with open(p, "w", encoding="utf-8") as f:
                    f.write(updated_content)
            except Exception as e:
                print(f"[AutosaveSync] Note updating translation {p}: {e}")
        return True

    @classmethod
    def apply_vote_outcome(
        cls,
        savegame_path: str | Path,
        bill: Bill,
        result: VoteResult,
        political_capital_cost: Optional[int] = None,
        refund_pc: Optional[int] = None,
        output_path: Optional[str | Path] = None,
        turn: int = 1,
    ) -> bool:
        """
        Apply legislative division outcome to savegame:
        - If passed: Confirms target slider, deducts PC cost if specified, and clears rejection notices.
        - If defeated: Reverts target slider back to current slider (0.0 if new),
          applies refund or defeat penalty, and records dynamic rejection notice in translations.
        Uses atomic file replacement to protect save integrity.
        """
        source_path = Path(savegame_path)
        dest_path = Path(output_path) if output_path else source_path

        if not source_path.exists():
            return False

        with open(source_path, "r", encoding="utf-8", errors="ignore") as f:
            raw_content = f.read()

        if bill.is_confidence_motion or bill.policy_id == "NO_CONFIDENCE_MOTION" or bill.bill_id.startswith("CONFIDENCE-MOTION"):
            is_no_confidence = cls.is_no_confidence_motion(bill)
            collapse_government = (
                (is_no_confidence and result.passed)
                or (not is_no_confidence and not result.passed)
            )
            if collapse_government:
                updated_content = cls.apply_confidence_defeat_in_xml(raw_content)
                temp_dir = dest_path.parent
                with tempfile.NamedTemporaryFile("w", encoding="utf-8", dir=temp_dir, delete=False) as tmp:
                    tmp.write(updated_content)
                    temp_name = tmp.name
                try:
                    os.replace(temp_name, dest_path)
                    return True
                except Exception:
                    if os.path.exists(temp_name):
                        os.remove(temp_name)
                    return False
            return True

        if not bill.policy_id:
            # Not tied to a specific policy slider
            return True

        if result.passed:
            # Enable the new policy and restore its normal game-defined implementation rate.
            target = bill.target_slider if bill.target_slider is not None else 0.5
            implementation_rate = bill.implementation_rate or cls.get_policy_implementation_rate(bill.policy_id)
            updated_content = cls.confirm_policy_proposal_in_xml(raw_content, bill.policy_id, target, implementation_rate)
            pc_deduct = political_capital_cost if political_capital_cost is not None else getattr(bill, "political_capital_cost", 10)
            if pc_deduct > 0:
                updated_content = cls.adjust_political_capital_in_xml(updated_content, -pc_deduct)
            cls.update_policy_rejection_notice(bill.policy_id, rejected=False)
        else:
            # Revert slider back to current val (0.0 for new policies)
            revert = bill.current_slider if bill.current_slider is not None else 0.0
            updated_content = cls.revert_policy_proposal_in_xml(raw_content, bill.policy_id, revert)
            if refund_pc is not None:
                # Refund specified amount of PC
                updated_content = cls.adjust_political_capital_in_xml(updated_content, +refund_pc)
            else:
                # Standard legislative defeat penalty: -5 PC
                updated_content = cls.adjust_political_capital_in_xml(updated_content, -5)
            cls.update_policy_rejection_notice(bill.policy_id, rejected=True, turn=turn)

        # Write to temporary file first, then atomically replace
        temp_dir = dest_path.parent
        with tempfile.NamedTemporaryFile("w", encoding="utf-8", dir=temp_dir, delete=False) as tmp:
            tmp.write(updated_content)
            temp_name = tmp.name

        try:
            os.replace(temp_name, dest_path)
            verified = cls.verify_policy_outcome(dest_path, bill, result)
            cls.write_native_verdict(bill, result, turn)
            return verified
        except Exception:
            if os.path.exists(temp_name):
                os.remove(temp_name)
            return False
