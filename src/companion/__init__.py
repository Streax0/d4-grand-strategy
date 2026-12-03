"""
src/companion/__init__.py
Public API exports for the D4GSE Tier 2 Companion & Savegame Integration Layer.
"""

from src.companion.parser import (
    AutosaveParser,
    GameState,
    PolicyState,
    PartyData,
    VoterData,
    MinisterData,
    ElectionData,
    FinancialData,
)
from src.companion.sync import AutosaveSync
from src.companion.reporter import VoteReporter
from src.companion.watcher import SavegameWatcher

__all__ = [
    "AutosaveParser",
    "GameState",
    "PolicyState",
    "PartyData",
    "VoterData",
    "MinisterData",
    "ElectionData",
    "FinancialData",
    "AutosaveSync",
    "VoteReporter",
    "SavegameWatcher",
]
