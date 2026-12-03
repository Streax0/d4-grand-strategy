"""
src/companion/web_ui.py
Entry point and standalone runner for the Interactive Visual Dashboard.
"""

from __future__ import annotations
import argparse
import sys
from pathlib import Path
from typing import Optional

from src.companion.dashboard.app import run_dashboard
from src.companion.parser import AutosaveParser


def launch_dashboard(
    savegame_path: Optional[Path] = None,
    port: int = 8080,
    open_browser: bool = True,
    blocking: bool = True,
    force_mock: bool = False,
    pc_balance: int = 100,
):
    """Launch the Parliament Visual Dashboard."""
    parliament_state = None
    if force_mock:
        mock_game = AutosaveParser.generate_mock_state()
        parliament_state = AutosaveParser.to_parliament_state(mock_game)
    elif savegame_path and Path(savegame_path).exists():
        try:
            gstate = AutosaveParser.parse_file(Path(savegame_path))
            parliament_state = AutosaveParser.to_parliament_state(gstate)
        except Exception as e:
            print(f"[Warning] Failed to parse savegame: {e}. Falling back to default state.")

    return run_dashboard(
        parliament_state=parliament_state,
        savegame_path=savegame_path,
        port=port,
        open_browser=open_browser,
        blocking=blocking,
        pc_balance=pc_balance,
    )


def main() -> None:
    parser = argparse.ArgumentParser(
        prog="d4gse-web-ui",
        description="Launch the D4GSE Parliament Overhaul Interactive Visual Dashboard",
    )
    parser.add_argument("--save", type=str, default=None, help="Path to Democracy 4 autosave.xml")
    parser.add_argument("--port", type=int, default=8080, help="Web dashboard local port (default: 8080)")
    parser.add_argument("--no-browser", action="store_true", help="Do not automatically launch web browser")
    parser.add_argument("--mock", action="store_true", help="Force synthetic mock GameState")
    parser.add_argument("--pc", type=int, default=100, help="Initial political capital budget (default: 100)")

    args = parser.parse_args()
    save_path = Path(args.save) if args.save else None

    launch_dashboard(
        savegame_path=save_path,
        port=args.port,
        open_browser=not args.no_browser,
        blocking=True,
        force_mock=args.mock,
        pc_balance=args.pc,
    )


if __name__ == "__main__":
    main()
