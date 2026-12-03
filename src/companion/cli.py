"""
src/companion/cli.py
Command-Line Interface and Companion Runner for D4GSE Parliament & Savegame Synchronization.
"""

from __future__ import annotations
import argparse
import sys
from pathlib import Path
from typing import Optional

from src.parliament.models import (
    Bill,
    ConcessionType,
    ElectoralSystem,
    Faction,
    MajorityRule,
    MP,
    NegotiationOffer,
    NegotiationResult,
    ParliamentState,
    Party,
    PartyStatus,
    VoteChoice,
    Whip,
    WhipLevel,
)
from src.parliament.voting import calculate_vote
from src.parliament.confidence import (
    create_government_confidence_vote,
    create_no_confidence_motion,
    evaluate_coalition_stability,
    evaluate_confidence,
)
from src.parliament.factions import (
    evaluate_negotiation_offer,
    suggest_coalition_deals,
)
from src.companion.dashboard.app import run_dashboard
from src.companion.parser import AutosaveParser, GameState
from src.companion.reporter import VoteReporter
from src.companion.sync import AutosaveSync


DEFAULT_SAVE_PATH = Path.home() / "Documents" / "My Games" / "Democracy4" / "savegames" / "autosave.xml"


def resolve_savegame(custom_path: Optional[str] = None, force_mock: bool = False) -> GameState:
    """Load real Democracy 4 savegame if present, otherwise generate synthetic GameState."""
    if force_mock:
        return AutosaveParser.generate_mock_state()

    path_to_try = Path(custom_path) if custom_path else DEFAULT_SAVE_PATH
    if not path_to_try.exists():
        home = Path.home()
        candidates = [
            home / "Documents" / "My Games" / "Democracy4" / "savegames" / "autosave.xml",
            home / "OneDrive" / "Documents" / "My Games" / "Democracy4" / "savegames" / "autosave.xml",
            home / "OneDrive" / "Dokumenty" / "My Games" / "Democracy4" / "savegames" / "autosave.xml",
            home / "Dokumenty" / "My Games" / "Democracy4" / "savegames" / "autosave.xml",
        ]
        existing = [candidate for candidate in candidates if candidate.exists()]
        if existing:
            path_to_try = max(existing, key=lambda candidate: candidate.stat().st_mtime)

    if path_to_try.exists():
        try:
            return AutosaveParser.parse_file(path_to_try)
        except Exception as e:
            print(f"[Warning] Failed to parse savegame at {path_to_try}: {e}. Falling back to mock state.")

    return AutosaveParser.generate_mock_state()


def run_rollcall(args: argparse.Namespace) -> int:
    """Run legislative division simulation on pending policy proposals."""
    game_state = resolve_savegame(args.save, force_mock=args.mock)
    p_state = AutosaveParser.to_parliament_state(game_state, total_seats=args.seats)

    proposals = AutosaveSync.detect_proposals(game_state)
    if not proposals:
        print("[Info] No pending policy proposals found in savegame (val == targ for all policies).")
        print("Generating a sample legislative bill for demonstration...")
        proposals = [
            Bill(
                bill_id="BILL-2026-DEMO",
                title="Strategic Energy & Carbon Transition Act",
                policy_id="CarbonTax",
                target_slider=0.65,
                current_slider=0.30,
                department="ENVIRONMENT",
                ideological_direction={"Environmentalism": 0.8, "FiscalConservatism": -0.3, "Socialism": 0.2},
                voting_rule=MajorityRule.SIMPLE,
                sponsor_party_id=p_state.governing_coalition[0] if p_state.governing_coalition else "",
            )
        ]

    save_path = Path(args.save) if args.save else DEFAULT_SAVE_PATH
    if not save_path.exists():
        onedrive_path = Path.home() / "OneDrive" / "Dokumenty" / "My Games" / "Democracy4" / "savegames" / "autosave.xml"
        if onedrive_path.exists():
            save_path = onedrive_path

    for bill in proposals:
        result = calculate_vote(
            bill=bill,
            mps=p_state.mps,
            parties=p_state.parties,
            quorum_threshold=0.50,
        )

        report = VoteReporter.format_roll_call_report(
            result=result,
            bill=bill,
            parliament_state=p_state,
            parties=p_state.parties,
        )
        print(report)

        if args.sync and save_path.exists() and not args.mock:
            success = AutosaveSync.apply_vote_outcome(
                savegame_path=save_path,
                bill=bill,
                result=result,
            )
            status_msg = "Successfully synchronized" if success else "Failed to sync"
            print(f"[{status_msg} outcome with {save_path}]")

    return 0


def run_status(args: argparse.Namespace) -> int:
    """Display current parliament chamber breakdown."""
    game_state = resolve_savegame(args.save, force_mock=args.mock)
    p_state = AutosaveParser.to_parliament_state(game_state, total_seats=args.seats)

    summary = VoteReporter.format_chamber_summary(p_state)
    print(summary)

    stability = evaluate_coalition_stability(p_state)
    print("\n[GOVERNMENT STABILITY ASSESSMENT]")
    print(f"Stability Score : {stability['stability_score']}/100.0 (Risk Level: {stability['risk_level']})")
    print(f"Majority Margin : {stability['majority_margin']:+d} seats")
    if stability["friction_notes"]:
        print("Identified Risk Factors:")
        for note in stability["friction_notes"]:
            print(f" - {note}")
    print("=" * 70)
    return 0


def run_scenario(args: argparse.Namespace) -> int:
    """Run an isolated, dramatic political crisis scenario."""
    scenario_type = args.type.lower()
    total_seats = args.seats

    if scenario_type == "minority-crisis":
        print(">>> RUNNING SCENARIO: Minority Government Confidence Crisis <<<\n")
        # Build 100-seat chamber with 42 gov, 10 confidence & supply, 48 opposition
        p_gov = Party(
            party_id="gov",
            name="Centrist Alliance",
            status=PartyStatus.GOVERNMENT_LEAD,
            seats=42,
            base_ideology={"Liberalism": 0.3, "FiscalConservatism": 0.2},
            whip=Whip(whip_level=WhipLevel.THREE_LINE, whip_authority=0.85),
        )
        p_cs = Party(
            party_id="cs",
            name="Agrarian League",
            status=PartyStatus.CONFIDENCE_AND_SUPPLY,
            seats=10,
            base_ideology={"Environmentalism": 0.3, "Nationalism": 0.1, "Socialism": -0.2},
            whip=Whip(whip_level=WhipLevel.TWO_LINE, whip_authority=0.60),
        )
        p_opp = Party(
            party_id="opp",
            name="Socialist Opposition",
            status=PartyStatus.OPPOSITION,
            seats=48,
            base_ideology={"Socialism": 0.8, "Liberalism": 0.6, "FiscalConservatism": -0.7},
            whip=Whip(whip_level=WhipLevel.THREE_LINE, whip_authority=0.90),
        )

        parties = {"gov": p_gov, "cs": p_cs, "opp": p_opp}
        mps: List[MP] = []

        # Populate MPs
        for i in range(42):
            mps.append(MP(
                mp_id=f"MP_GOV_{i+1:02d}", name=f"Gov MP #{i+1}", party_id="gov",
                loyalty=0.85, ideology_vector=dict(p_gov.base_ideology)
            ))
        for i in range(10):
            mps.append(MP(
                mp_id=f"MP_CS_{i+1:02d}", name=f"Agrarian MP #{i+1}", party_id="cs",
                loyalty=0.55, ideology_vector=dict(p_cs.base_ideology)
            ))
        for i in range(48):
            mps.append(MP(
                mp_id=f"MP_OPP_{i+1:02d}", name=f"Opp MP #{i+1}", party_id="opp",
                loyalty=0.90, ideology_vector=dict(p_opp.base_ideology)
            ))

        p_state = ParliamentState(
            total_seats=100,
            parties=parties,
            mps=mps,
            governing_coalition=["gov"],
        )

        motion = create_no_confidence_motion(sponsor_party_id="opp")
        retained, crisis_msg, result = evaluate_confidence(motion, p_state)

        report = VoteReporter.format_roll_call_report(result, motion, p_state, parties)
        print(report)
        print(f"\nGovernment Survival: {'CONFIDENCE RETAINED' if retained else 'GOVERNMENT COLLAPSED'}")
        if crisis_msg:
            print(f"Crisis Detail: {crisis_msg}")

    elif scenario_type == "coalition-rebellion":
        print(">>> RUNNING SCENARIO: Coalition Rebellion on Controversial Reform <<<\n")
        # Senior partner (Conservative) + Junior partner (Green-Left)
        p_lead = Party(
            party_id="lead",
            name="Unionist Conservative Party",
            status=PartyStatus.GOVERNMENT_LEAD,
            seats=54,
            base_ideology={"Nationalism": 0.7, "FiscalConservatism": 0.6, "Environmentalism": -0.4},
            whip=Whip(whip_level=WhipLevel.THREE_LINE, whip_authority=0.85),
        )
        p_junior = Party(
            party_id="junior",
            name="Green Ecologist Party",
            status=PartyStatus.COALITION_PARTNER,
            seats=14,
            base_ideology={"Environmentalism": 0.9, "Socialism": 0.5, "Nationalism": -0.6},
            whip=Whip(whip_level=WhipLevel.TWO_LINE, whip_authority=0.60),
        )
        p_opp = Party(
            party_id="opp",
            name="Democratic Coalition",
            status=PartyStatus.OPPOSITION,
            seats=32,
            base_ideology={"Liberalism": 0.5, "FiscalConservatism": -0.2},
            whip=Whip(whip_level=WhipLevel.THREE_LINE, whip_authority=0.80),
        )

        parties = {"lead": p_lead, "junior": p_junior, "opp": p_opp}
        mps: List[MP] = []

        # Senior MPs
        for i in range(54):
            mps.append(MP(
                mp_id=f"MP_LEAD_{i+1:02d}", name=f"Conservative MP #{i+1}", party_id="lead",
                loyalty=0.85, ideology_vector=dict(p_lead.base_ideology)
            ))
        # Junior MPs (Green MPs facing fossil fuel deregulation bill!)
        for i in range(14):
            is_min = (i == 0) # Green Environment Minister
            mps.append(MP(
                mp_id=f"MP_JUN_{i+1:02d}", name=f"Green MP #{i+1}", party_id="junior",
                loyalty=0.45, ideology_vector=dict(p_junior.base_ideology),
                is_minister=is_min, portfolio="ENVIRONMENT" if is_min else None
            ))
        for i in range(32):
            mps.append(MP(
                mp_id=f"MP_OPP_{i+1:02d}", name=f"Democratic MP #{i+1}", party_id="opp",
                loyalty=0.80, ideology_vector=dict(p_opp.base_ideology)
            ))

        p_state = ParliamentState(
            total_seats=100,
            parties=parties,
            mps=mps,
            governing_coalition=["lead", "junior"],
        )

        # Bill: Fossil fuel deregulation (anti-environmental)
        bill = Bill(
            bill_id="BILL-ENERGY-DEREG",
            title="Strategic Fossil Fuel Deregulation Act",
            department="ENERGY",
            ideological_direction={"Environmentalism": -0.9, "FiscalConservatism": 0.7, "Nationalism": 0.5},
            voting_rule=MajorityRule.SIMPLE,
            sponsor_party_id="lead",
        )

        result = calculate_vote(bill, mps, parties)
        report = VoteReporter.format_roll_call_report(result, bill, p_state, parties)
        print(report)

    elif scenario_type == "free-vote":
        print(">>> RUNNING SCENARIO: Conscience Vote (One-Line Free Vote) <<<\n")
        # 100 MPs voting strictly on personal ideology
        p_all = Party(
            party_id="house",
            name="House of Representatives",
            status=PartyStatus.GOVERNMENT_LEAD,
            seats=100,
            whip=Whip(whip_level=WhipLevel.ONE_LINE, whip_authority=0.0),
        )
        parties = {"house": p_all}
        mps = []
        for i in range(100):
            # Spread from conservative (-1.0) to progressive (+1.0)
            val = -1.0 + (i * 0.02)
            mps.append(MP(
                mp_id=f"MP_{i+1:03d}", name=f"Representative #{i+1}", party_id="house",
                loyalty=0.5, ideology_vector={"Liberalism": val}
            ))

        bill = Bill(
            bill_id="BILL-ETHICS-2026",
            title="End of Life Choice and Conscience Act",
            department="JUSTICE",
            ideological_direction={"Liberalism": 0.5},
            voting_rule=MajorityRule.SIMPLE,
            sponsor_party_id="house",
        )
        result = calculate_vote(bill, mps, parties)
        report = VoteReporter.format_roll_call_report(result, bill, None, parties)
        print(report)

    else:
        print(f"[Error] Unknown scenario type '{scenario_type}'. Options: minority-crisis, coalition-rebellion, free-vote.")
        return 1

    return 0


def run_dashboard_cmd(args: argparse.Namespace) -> int:
    """Launch the Parliament Visual Dashboard Web UI."""
    save_path = Path(args.save) if args.save else None
    if save_path and not save_path.exists():
        save_path = None

    if args.mock:
        mock_game = AutosaveParser.generate_mock_state()
        parliament_state = AutosaveParser.to_parliament_state(mock_game, total_seats=args.seats)
    else:
        gstate = resolve_savegame(args.save, force_mock=False)
        parliament_state = AutosaveParser.to_parliament_state(gstate, total_seats=args.seats)

    port = getattr(args, "port", 8080)
    no_browser = getattr(args, "no_browser", False)
    pc = getattr(args, "pc", 100)

    server, _ = run_dashboard(
        parliament_state=parliament_state,
        savegame_path=save_path,
        port=port,
        open_browser=not no_browser,
        blocking=not args.headless,
        pc_balance=pc,
    )
    if args.headless:
        try:
            server.server_close()
        except Exception:
            pass
    return 0


def run_negotiate_cmd(args: argparse.Namespace) -> int:
    """Execute coalition horse-trading and concession offering."""
    gstate = resolve_savegame(args.save, force_mock=args.mock)
    p_state = AutosaveParser.to_parliament_state(gstate, total_seats=args.seats)

    # Resolve bill
    bill = None
    proposals = AutosaveSync.detect_proposals(gstate)
    if args.bill:
        for p in proposals:
            if p.bill_id == args.bill or (p.policy_id and p.policy_id.lower() == args.bill.lower()):
                bill = p
                break
    if not bill:
        bill = proposals[0] if proposals else Bill(
            bill_id="BILL-2026-COMP",
            title="Strategic Infrastructure & Clean Power Accord",
            department="ECONOMY",
            ideological_direction={"Environmentalism": 0.6, "Socialism": 0.4, "FiscalConservatism": -0.3},
            voting_rule=MajorityRule.SIMPLE,
            sponsor_party_id=p_state.governing_coalition[0] if p_state.governing_coalition else "",
        )

    pc = getattr(args, "pc", 100)
    print("=" * 60)
    print(" Democracy 4: GSE — Coalition Horse-Trading & Negotiation")
    print("=" * 60)
    print(f" Legislative Bill : {bill.title} ({bill.department})")
    print(f" Sponsor Party    : {bill.sponsor_party_id}")
    print(f" Available Budget : {pc} Political Capital (PC)")
    print("-" * 60)

    # Initial simulated vote
    initial_res = calculate_vote(bill, p_state.mps, p_state.parties, concessions=p_state.active_concessions)
    print(f" Initial Projection: {'PASSED' if initial_res.passed else 'DEFEATED'}")
    print(f" Current Division  : Ayes: {initial_res.for_votes} | Noes: {initial_res.against_votes} | Abstain: {initial_res.abstain_votes}")
    if initial_res.rebellions:
        print(f" Dissenting Rebels : {len(initial_res.rebellions)} MPs breaking ranks")
    print("-" * 60)

    if not args.target or getattr(args, "suggest", False):
        # Suggest deals mode
        print("\n>>> AI DEAL ADVISOR: RECOMMENDED CONCESSIONS <<<")
        suggestions = suggest_coalition_deals(bill, p_state)
        if not suggestions:
            print(" No urgent concessions recommended. Bill is currently passing under standard party whip.")
            return 0

        for idx, deal in enumerate(suggestions, 1):
            print(f" [{idx}] Target: {deal.target_name} ({deal.target_type})")
            print(f"     Instrument : {deal.concession_type.value}")
            print(f"     Description: {deal.description}")
            print(f"     Cost & Scale: {deal.cost_pc} PC | Generosity: {deal.value:.1f}")
            print()
        print("To offer a concession, run:")
        print(f"  python -m src.companion.cli negotiate --target <ID> --type <policy|spending|portfolio|whip> --cost <PC>")
        return 0

    # Specific deal offering mode
    ctype_map = {
        "policy": ConcessionType.POLICY_CONCESSION,
        "spending": ConcessionType.SPENDING_PROMISE,
        "portfolio": ConcessionType.MINISTERIAL_PORTFOLIO,
        "whip": ConcessionType.WHIP_RELIEF,
    }
    ctype = ctype_map.get(args.type.lower(), ConcessionType.POLICY_CONCESSION)
    target_type = args.target_type.upper() if args.target_type else "FACTION"

    offer = NegotiationOffer(
        offer_id=f"OFFER-CLI-{bill.bill_id}",
        target_type=target_type,
        target_id=args.target,
        concession_type=ctype,
        description=args.desc or f"Executive {ctype.value} concession",
        cost_pc=args.cost,
        value=args.value,
        portfolio_name=args.portfolio if ctype == ConcessionType.MINISTERIAL_PORTFOLIO else None,
    )

    print(f"\n[ACTION] Submitting offer to {target_type} '{args.target}'...")
    res = evaluate_negotiation_offer(bill, offer, p_state, available_pc=pc)

    if res.accepted:
        print(" >>> OFFER ACCEPTED! <<<")
        print(f" Dialogue : {res.dialogue}")
        print(f" Persuaded: {len(res.persuaded_mp_ids)} MPs pledged support")
        print(f" PC Spent : {res.cost_paid} PC (Remaining: {pc - res.cost_paid} PC)")

        # Recalculate division
        new_res = calculate_vote(bill, p_state.mps, p_state.parties, concessions=p_state.active_concessions)
        print("\n" + "=" * 60)
        print(" UPDATED DIVISION OUTCOME:")
        print("=" * 60)
        print(f" Status: {'PASSED (ROYAL ASSENT)' if new_res.passed else 'DEFEATED'}")
        print(f" Ayes  : {new_res.for_votes} (Shift: +{new_res.for_votes - initial_res.for_votes})")
        print(f" Noes  : {new_res.against_votes} (Shift: {new_res.against_votes - initial_res.against_votes})")
    else:
        print(" >>> OFFER REJECTED! <<<")
        print(f" Dialogue: {res.dialogue}")
        print(" No political capital was deducted.")

    return 0


def main() -> None:
    """Main CLI entry point."""
    common_parser = argparse.ArgumentParser(add_help=False)
    common_parser.add_argument("--save", type=str, default=None, help="Path to Democracy 4 autosave.xml")
    common_parser.add_argument("--mock", action="store_true", default=False, help="Force synthetic mock GameState")
    common_parser.add_argument("--seats", type=int, default=460, help="Parliament chamber seat count (default: 460)")
    common_parser.add_argument("--sync", action="store_true", default=False, help="Synchronize voting results directly back into autosave.xml")
    common_parser.add_argument("--headless", action="store_true", default=False, help="Run without interactive confirmation prompts")

    common_sub = argparse.ArgumentParser(add_help=False)
    common_sub.add_argument("--save", type=str, default=argparse.SUPPRESS, help="Path to Democracy 4 autosave.xml")
    common_sub.add_argument("--mock", action="store_true", default=argparse.SUPPRESS, help="Force synthetic mock GameState")
    common_sub.add_argument("--seats", type=int, default=argparse.SUPPRESS, help="Parliament chamber seat count")
    common_sub.add_argument("--sync", action="store_true", default=argparse.SUPPRESS, help="Synchronize voting results directly back into autosave.xml")
    common_sub.add_argument("--headless", action="store_true", default=argparse.SUPPRESS, help="Run without interactive confirmation prompts")

    parser = argparse.ArgumentParser(
        prog="d4gse-parliament",
        description="Democracy 4: Grand Strategy Expansion — Parliamentary Division Engine & Savegame Companion",
        parents=[common_parser],
    )

    subparsers = parser.add_subparsers(dest="subcommand", help="Available subcommands")

    # rollcall
    parser_rollcall = subparsers.add_parser("rollcall", parents=[common_sub], help="Run division on pending policy proposals")

    # status
    parser_status = subparsers.add_parser("status", parents=[common_sub], help="Show chamber seat breakdown and stability assessment")

    # scenario
    parser_scenario = subparsers.add_parser("scenario", parents=[common_sub], help="Run pre-built political crisis scenarios")
    parser_scenario.add_argument(
        "--type",
        type=str,
        default="minority-crisis",
        choices=["minority-crisis", "coalition-rebellion", "free-vote"],
        help="Scenario template to execute",
    )

    # dashboard
    parser_dash = subparsers.add_parser("dashboard", parents=[common_sub], help="Launch interactive visual dashboard web UI")
    parser_dash.add_argument("--port", type=int, default=8080, help="Local HTTP port (default: 8080)")
    parser_dash.add_argument("--no-browser", action="store_true", help="Do not auto-open browser")
    parser_dash.add_argument("--pc", type=int, default=100, help="Initial political capital balance (default: 100)")

    # negotiate
    parser_neg = subparsers.add_parser("negotiate", parents=[common_sub], help="Coalition horse-trading and deal-making")
    parser_neg.add_argument("--bill", type=str, default="", help="Bill or policy ID")
    parser_neg.add_argument("--suggest", action="store_true", help="Suggest recommended concession deals")
    parser_neg.add_argument("--target", type=str, default="", help="Target ID (faction_id, party_id, or mp_id)")
    parser_neg.add_argument("--target-type", type=str, default="FACTION", choices=["FACTION", "PARTY", "MP"], help="Type of target")
    parser_neg.add_argument("--type", type=str, default="policy", choices=["policy", "spending", "portfolio", "whip"], help="Concession type")
    parser_neg.add_argument("--desc", type=str, default="", help="Concession description")
    parser_neg.add_argument("--cost", type=int, default=15, help="PC cost of concession")
    parser_neg.add_argument("--value", type=float, default=0.6, help="Concession generosity scale (0.1 to 1.0)")
    parser_neg.add_argument("--portfolio", type=str, default="Minister of State", help="Cabinet portfolio name if offering ministerial post")
    parser_neg.add_argument("--pc", type=int, default=100, help="Available Political Capital budget")

    args = parser.parse_args()

    if not args.subcommand or args.subcommand == "rollcall":
        sys.exit(run_rollcall(args))
    elif args.subcommand == "status":
        sys.exit(run_status(args))
    elif args.subcommand == "scenario":
        sys.exit(run_scenario(args))
    elif args.subcommand == "dashboard":
        sys.exit(run_dashboard_cmd(args))
    elif args.subcommand == "negotiate":
        sys.exit(run_negotiate_cmd(args))
    else:
        parser.print_help()


if __name__ == "__main__":
    main()
