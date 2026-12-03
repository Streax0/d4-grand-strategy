"""
src/companion/watcher.py
Savegame file watcher and turn advance listener with Windows file-lock retry handling.
"""

from __future__ import annotations
import os
import time
import threading
from pathlib import Path
from typing import Callable, Optional

from src.companion.parser import AutosaveParser, GameState


class SavegameWatcher:
    """
    Watches Democracy 4 autosave.xml for file modification timestamps,
    robustly handling Windows file locks with retry backoff.
    """

    def __init__(
        self,
        savegame_path: str | Path,
        on_turn_advance: Optional[Callable[[GameState], None]] = None,
        poll_interval: float = 1.5,
        max_retries: int = 5,
        retry_delay: float = 0.2,
    ):
        self.savegame_path = Path(savegame_path)
        self.on_turn_advance = on_turn_advance
        self.poll_interval = poll_interval
        self.max_retries = max_retries
        self.retry_delay = retry_delay

        self._last_mtime: Optional[float] = None
        self._running = False
        self._thread: Optional[threading.Thread] = None

        if self.savegame_path.exists():
            try:
                self._last_mtime = os.path.getmtime(self.savegame_path)
            except OSError:
                self._last_mtime = None

    def read_savegame_safely(self) -> Optional[GameState]:
        """
        Attempt to read and parse the savegame with retry handling for file-locking conflicts.
        """
        if not self.savegame_path.exists():
            return None

        for attempt in range(self.max_retries):
            try:
                state = AutosaveParser.parse_file(self.savegame_path)
                return state
            except (PermissionError, OSError) as e:
                if attempt == self.max_retries - 1:
                    return None
                time.sleep(self.retry_delay * (attempt + 1))
            except Exception:
                return None

        return None

    def check_once(self) -> Optional[GameState]:
        """
        Check once whether the savegame has been updated since last check.
        Returns parsed GameState if changed, otherwise None.
        """
        if not self.savegame_path.exists():
            return None

        try:
            current_mtime = os.path.getmtime(self.savegame_path)
        except OSError:
            return None

        if self._last_mtime is None or current_mtime > self._last_mtime:
            self._last_mtime = current_mtime
            # Small brief delay to allow engine to release file lock completely
            time.sleep(self.retry_delay)
            state = self.read_savegame_safely()
            if state and self.on_turn_advance:
                self.on_turn_advance(state)
            return state

        return None

    def _watch_loop(self) -> None:
        """Internal daemon loop for polling."""
        while self._running:
            self.check_once()
            time.sleep(self.poll_interval)

    def start(self) -> None:
        """Start background polling thread."""
        if self._running:
            return
        self._running = True
        self._thread = threading.Thread(target=self._watch_loop, daemon=True)
        self._thread.start()

    def stop(self) -> None:
        """Stop background polling thread."""
        self._running = False
        if self._thread and self._thread.is_alive():
            self._thread.join(timeout=2.0)
            self._thread = None
