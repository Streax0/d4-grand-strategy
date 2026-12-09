"""=============================================================================
d4gse-installer v2 — GUI installer for the D4GSE mod (Democracy 4)
===============================================================================

Implements the 7 principles from section 4 of the integration audit
(archive/2026-12-05-integru-integration-audit.md):

  1. Surface A (My Games mod folder) and Surface B (game dir) are installed
     and reported separately.
  2. Idempotent registration of the mod in mod_status.ini (fixes audit
     finding F1: d4gse missing from the enabled-mods list).
  3. Documents / My Games root is resolved through SHGetKnownFolderPath
     (FOLDERID_Documents) — never a hardcoded Documents/OneDrive path.
  4. Democracy4.exe is fingerprinted (size + PE machine + SHA-256) against
     a known-builds table; unknown hashes are warned about, recorded in the
     install log, and the install continues.
  5. Every replaced file is backed up first into a timestamped-entry
     manifest (reuses install_d4gse_full.backup_managed_file, extending the
     existing manifest schema with before-hashes in the install log).
  6. Re-runs are idempotent: files are copied only when their SHA-256
     differs; the second run is a byte-for-byte no-op.
  7. Uninstall reverses the manifests (same logic as Odinstaluj_D4GSE.ps1)
     plus a mod_status.ini reverse step driven by the install log.

The same functions serve the CLI (flags kept for tests/automation) and the
tkinter GUI.  No live install is performed by the tests: everything is
exercised in dry-run mode or on temporary directories.

CLI:
    python src/companion/installer_v2.py                # GUI
    python src/companion/installer_v2.py --status
    python src/companion/installer_v2.py --install --dry-run
    python src/companion/installer_v2.py --uninstall
===============================================================================
"""

from __future__ import annotations

import argparse
import ctypes
import hashlib
import json
import os
import re
import queue
import shutil
import subprocess
import sys
import threading
import winreg
from datetime import datetime
from pathlib import Path
from typing import Any, Callable, Dict, List, Optional, Tuple

# --- reuse the v1 engine (import-safe: only definitions at module level) -----
_REPO_ROOT = Path(__file__).resolve().parents[2]
if str(_REPO_ROOT) not in sys.path:
    sys.path.insert(0, str(_REPO_ROOT))

import install_d4gse_full as engine  # noqa: E402

INSTALLER_NAME = "d4gse-installer"
INSTALLER_VERSION = "2.0.0"

INSTALL_LOG_NAME = "d4gse_install_log.json"
GAME_BACKUP_DIR = "D4GSE_restore_point"
MOD_BACKUP_DIR = ".d4gse_rollback"
DEPLOY_SKIP: set = set()  # P2 civic_initiatives.json wdrozeny 2026-12-09 (engine+UI na zywo)

# Known Democracy4.exe builds (principle 4).  The single entry was measured
# on this machine on 2026-12-06 (D4 1.67, 32-bit Steam build).
KNOWN_EXE_SHA256: Dict[str, Dict[str, Any]] = {
    "568ae41f4de9b3688e99d28794a57c53bdabd212f8e7943e3c9dd129c105bc21": {
        "size": 3_459_584,
        "note": "Democracy 4 1.67 x86 (Steam), measured 2026-12-06",
    },
}

SURFACE_B_FILES = ("winmm.dll", "d4gse_native_overlay.dll", "d4gse_paths.ini")

_LOG: Callable[[str], None] = lambda msg: print(msg)


def set_logger(log: Callable[[str], None]) -> None:
    global _LOG
    _LOG = log


def _log(msg: str) -> None:
    _LOG(msg)


# ---------------------------------------------------------------------------
# Principle 3: known-folder resolution (never hardcode Documents/OneDrive)
# ---------------------------------------------------------------------------

_FOLDERID_DOCUMENTS = "{FDD39AD0-238F-46AF-ADB4-6C85480369C7}"


def resolve_documents_dir() -> Path:
    """Resolve the user's Documents folder via SHGetKnownFolderPath.

    Falls back to the registry "Personal" shell folder, then to
    Path.home()/Documents.  OneDrive redirection is honoured automatically
    because the OS resolves the known folder — we never guess the path.
    """
    try:
        buf = ctypes.c_wchar_p()
        guid = ctypes.c_char_p(_FOLDERID_DOCUMENTS.encode("ascii"))
        # kfolder: bytes guid, kflags: 0, htoken: None
        res = ctypes.windll.shell32.SHGetKnownFolderPath(
            guid, ctypes.c_uint(0), None, ctypes.byref(buf)
        )
        if res == 0 and buf.value:
            path = Path(buf.value)
            ctypes.windll.ole32.CoTaskMemFree(buf)
            if path.exists():
                return path
            return path
        ctypes.windll.ole32.CoTaskMemFree(buf)
    except Exception:
        pass
    # Fallback 1: registry User Shell Folders "Personal" (env-var expanded).
    try:
        with winreg.OpenKey(
            winreg.HKEY_CURRENT_USER,
            r"Software\Microsoft\Windows\CurrentVersion\Explorer\User Shell Folders",
        ) as key:
            value, _ = winreg.QueryValueEx(key, "Personal")
        return Path(os.path.expandvars(value))
    except Exception:
        pass
    # Fallback 2: plain home-relative path (last resort only).
    return Path.home() / "Documents"


def resolve_my_games_root() -> Path:
    """Return <Documents>/My Games/Democracy4 (created only when installing)."""
    return resolve_documents_dir() / "My Games" / "Democracy4"


# ---------------------------------------------------------------------------
# Principle 4: executable fingerprint
# ---------------------------------------------------------------------------

def sha256_file(path: Path) -> Optional[str]:
    try:
        h = hashlib.sha256()
        with path.open("rb") as f:
            for chunk in iter(lambda: f.read(1 << 20), b""):
                h.update(chunk)
        return h.hexdigest()
    except OSError:
        return None


def game_fingerprint(game_dir: Path) -> Dict[str, Any]:
    """Fingerprint Democracy4.exe: size, PE x86 check, SHA-256 vs known builds."""
    exe = game_dir / "Democracy4.exe"
    result: Dict[str, Any] = {
        "path": str(exe),
        "exists": exe.is_file(),
        "size": None,
        "sha256": None,
        "pe_x86": False,
        "known": False,
        "known_note": None,
    }
    if not result["exists"]:
        return result
    result["size"] = exe.stat().st_size
    result["sha256"] = sha256_file(exe)
    result["pe_x86"] = engine.is_supported_game_build(game_dir)
    info = KNOWN_EXE_SHA256.get(result["sha256"] or "")
    if info and info.get("size") == result["size"]:
        result["known"] = True
        result["known_note"] = info.get("note")
    return result


# ---------------------------------------------------------------------------
# Principle 6: idempotent copies
# ---------------------------------------------------------------------------

def copy_if_differs(src: Path, dst: Path) -> bool:
    """Copy src over dst only when the destination hash differs. True if copied."""
    if dst.is_file() and sha256_file(dst) == sha256_file(src):
        return False
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(src, dst)
    return True


def write_if_differs(dst: Path, content: str) -> bool:
    """Write text content only when it differs from what is on disk.

    Byte-exact compare/write: matches verify_propagation (raw bytes), so a
    CRLF file on disk is rewritten to the canonical LF bytes instead of being
    silently treated as up to date (verify then failed with a false positive).
    """
    payload = content.encode("utf-8")
    try:
        if dst.is_file() and dst.read_bytes() == payload:
            return False
    except OSError:
        pass
    dst.parent.mkdir(parents=True, exist_ok=True)
    dst.write_bytes(payload)
    return True


# ---------------------------------------------------------------------------
# Principle 2: idempotent mod_status.ini registration
# ---------------------------------------------------------------------------

def register_mod(my_games_root: Path, dry_run: bool = False) -> Dict[str, Any]:
    """Ensure 'd4gse' is listed under [config] in mod_status.ini (idempotent).

    Re-runs make no change; dry_run reports the planned change without
    touching the file.
    """
    ini_path = my_games_root / "mod_status.ini"
    lines: List[str] = []
    if ini_path.is_file():
        lines = ini_path.read_text(encoding="utf-8", errors="ignore").splitlines()

    before = list(lines)
    has_d4gse = any(ln.strip().lower() == "d4gse" for ln in lines)
    changed = False
    if not has_d4gse:
        header_idx = next(
            (i for i, ln in enumerate(lines) if ln.strip().lower() == "[config]"),
            None,
        )
        if header_idx is None:
            if lines and lines[-1].strip() == "":
                lines.insert(len(lines) - 1, "[config]")
                lines.insert(len(lines) - 1, "d4gse")
            else:
                lines = ["[config]", "d4gse"] + lines
        else:
            lines.insert(header_idx + 1, "d4gse")
        changed = True

    result: Dict[str, Any] = {
        "path": str(ini_path),
        "changed": changed,
        "added": ["d4gse"] if changed else [],
        "dry_run": dry_run,
        "before_lines": before,
        "after_lines": lines,
    }
    if changed and not dry_run:
        ini_path.parent.mkdir(parents=True, exist_ok=True)
        write_if_differs(ini_path, "\n".join(lines) + "\n")
        _log(f"[OK] mod_status.ini: zarejestrowano 'd4gse' ({ini_path})")
    elif changed and dry_run:
        _log(f"[DRY-RUN] mod_status.ini: dodalby linie 'd4gse' ({ini_path})")
    else:
        _log(f"[OK] mod_status.ini: 'd4gse' juz zarejestrowany ({ini_path})")
    return result


def unregister_mod(my_games_root: Path, added_lines: Optional[List[str]] = None,
                   before_lines: Optional[List[str]] = None) -> bool:
    """Reverse of register_mod: remove only the lines a previous install added.

    If before_lines is available from the install log, the file is restored to
    exactly that content (deterministic and idempotent).  Otherwise only bare
    'd4gse' lines are removed and [config] is kept.
    """
    ini_path = my_games_root / "mod_status.ini"
    if not ini_path.is_file():
        return False
    if before_lines is not None:
        current = ini_path.read_text(encoding="utf-8", errors="ignore").splitlines()
        restored = "\n".join(before_lines) + "\n"
        if "\n".join(current) + "\n" != restored:
            write_if_differs(ini_path, restored)
            _log(f"[OK] mod_status.ini: przywrocono stan sprzed instalacji")
            return True
        return False
    lines = ini_path.read_text(encoding="utf-8", errors="ignore").splitlines()
    targets = {ln.strip().lower() for ln in (added_lines or ["d4gse"])}
    filtered = [ln for ln in lines if ln.strip().lower() not in targets]
    if len(filtered) != len(lines):
        write_if_differs(ini_path, "\n".join(filtered) + "\n")
        _log(f"[OK] mod_status.ini: usunieto wpisy d4gse")
        return True
    return False


# ---------------------------------------------------------------------------
# Surface A planning / application (principles 1, 5, 6)
# ---------------------------------------------------------------------------

def _render_config_txt(src_config: Path, mod_dir: Path) -> str:
    """Mirror install_d4gse_full.deploy_mod_files' config.txt rewrite."""
    norm_path = str(mod_dir.resolve()).replace("\\", "/")
    content = src_config.read_text(encoding="utf-8") if src_config.is_file() else ""
    if content:
        if re.search(r"(?im)^\s*path\s*=", content):
            # lambda replacement: a Windows path contains backslash escapes
            # (e.g. \U in C:\Users) that re.sub would reject in a template.
            content = re.sub(
                r"(?im)^\s*path\s*=.*$",
                lambda _m: "path = " + norm_path,
                content,
            )
        else:
            content = re.sub(
                r"(?im)^(\s*\[config\]\s*)$",
                lambda m: m.group(1) + "\npath = " + norm_path,
                content,
                count=1,
            )
    else:
        content = (
            "[config]\n"
            "name = d4gse\n"
            f"path = {norm_path}\n"
            "guiname = Democracy 4: Grand Strategy Expansion\n"
            "author = D4GSE Core Architecture Team\n"
            "description = Comprehensive grand strategy expansion adding strategic "
            "industrial development, sovereign wealth management, advanced defense "
            "models, and institutional governance reforms.\n"
        )
    return content.rstrip() + "\n"


def _plan_copy_file(src: Path, dst: Path, rel: str, plan: List[Dict[str, Any]]) -> None:
    if not src.is_file():
        return
    dst_hash = sha256_file(dst) if dst.is_file() else None
    action = "same" if dst_hash == sha256_file(src) else ("update" if dst_hash else "add")
    plan.append({
        "path": rel,
        "action": action,
        "before_sha256": dst_hash,
        "source": str(src),
    })


def _plan_copy_tree(src_dir: Path, mod_dir: Path, rel_root: Path,
                    plan: List[Dict[str, Any]], skip_files: Optional[set] = None) -> None:
    if not src_dir.exists():
        return
    for src in sorted(src_dir.rglob("*")):
        if not src.is_file() or engine.is_mod_junk(src, src.relative_to(src_dir)):
            continue
        if skip_files and src.name in skip_files:
            continue
        rel = (rel_root / src.relative_to(src_dir)).as_posix()
        _plan_copy_file(src, mod_dir / rel, rel, plan)


def plan_surface_a(src_root: Path, mod_dir: Path) -> List[Dict[str, Any]]:
    """Read-only plan of every Surface A change an install would make."""
    plan: List[Dict[str, Any]] = []
    cfg_src = src_root / "config.txt"
    cfg_dst = mod_dir / "config.txt"
    rendered = _render_config_txt(cfg_src, mod_dir)
    dst_hash = sha256_file(cfg_dst) if cfg_dst.is_file() else None
    import hashlib as _h
    rendered_hash = _h.sha256(rendered.encode("utf-8")).hexdigest()
    plan.append({
        "path": "config.txt",
        "action": "same" if dst_hash == rendered_hash else ("update" if dst_hash else "add"),
        "before_sha256": dst_hash,
        "source": None,
        "content": rendered,
    })
    # missions are cleaned by the v1 deployer before copying; plan reflects copy only
    for sub in ("simulation", "missions", "svg", "bitmaps", "regimes", "d4gse"):
        _plan_copy_tree(src_root / "data" / sub, mod_dir, Path("data") / sub, plan)
    _plan_copy_tree(src_root / "translations", mod_dir, Path("translations"), plan)
    # parliament companion (v1 deploy_parliament_companion, when not in-place)
    try:
        if src_root.resolve() != mod_dir.resolve():
            for name in ("companion", "parliament"):
                _plan_copy_tree(src_root / "src" / name, mod_dir, Path("src") / name, plan)
            for bat in ("Launch_D4GSE.bat", "\U0001F3DB\uFE0F PARLAMENT.bat"):
                _plan_copy_file(src_root / bat, mod_dir / bat, bat, plan)
    except OSError:
        pass
    native_dir = src_root / "src" / "native_d4gse"
    for dll in ("d4gse_native_overlay.dll", "winmm.dll"):
        _plan_copy_file(native_dir / dll, mod_dir / dll, dll, plan)
    return plan


def apply_surface_a(plan: List[Dict[str, Any]], mod_dir: Path) -> int:
    """Apply a Surface A plan (skips 'same' entries). Returns number of copies."""
    copied = 0
    for entry in plan:
        if entry["action"] == "same":
            continue
        rel = Path(entry["path"])
        dst = mod_dir / rel
        if entry.get("content") is not None:
            engine.backup_managed_file(mod_dir, rel, MOD_BACKUP_DIR)
            if write_if_differs(dst, entry["content"]):
                copied += 1
            continue
        src = Path(entry["source"])
        if not src.is_file():
            continue
        engine.backup_managed_file(mod_dir, rel, MOD_BACKUP_DIR)
        if copy_if_differs(src, dst):
            copied += 1
    return copied


# ---------------------------------------------------------------------------
# Surface B (game dir) — principle 1, idempotent (principle 6)
# ---------------------------------------------------------------------------

def _render_paths_ini(game_dir: Path, mod_dir: Path) -> str:
    return (
        "[D4GSE]\nModDir=" + str(mod_dir.resolve()) + "\nGameDir="
        + str(game_dir.resolve()) + "\n"
    )


def _merge_prereq_keys(existing: str, extra_keys: List[str]) -> Optional[str]:
    """Dolacza brakujace klucze _prereq_* do prereqs.txt (format [config]
    + "N = _key"). Zwraca None gdy nie ma czego dopisywac."""
    lines = existing.splitlines()
    present = set()
    max_idx = -1
    for ln in lines:
        s = ln.strip()
        if not s or s.startswith("#") or s.startswith("[") or "=" not in s:
            continue
        k = s.split("=", 1)[1].strip()
        present.add(k)
        try:
            max_idx = max(max_idx, int(s.split("=", 1)[0].strip()))
        except ValueError:
            pass
    missing = [k for k in extra_keys if k not in present]
    if not missing:
        return None
    while lines and not lines[-1].strip():
        lines.pop()
    for k in missing:
        max_idx += 1
        lines.append(f"{max_idx} = {k}")
    return "\n".join(lines) + "\n"


def _plan_prereqs_merge(src_root: Path, game_dir: Path) -> Optional[Dict[str, Any]]:
    """K4: merge kluczy _prereq_* z data/d4gse/prereqs_d4gse.txt do
    data/simulation/prereqs.txt gry. Plik gry — istniejace klucze
    zachowane (integru: np. _prereq_nuclear_tech juz jest)."""
    src = src_root / "data" / "d4gse" / "prereqs_d4gse.txt"
    if not src.is_file():
        return None
    extra: List[str] = []
    for line in src.read_text(encoding="utf-8").splitlines():
        s = line.strip()
        if not s or s.startswith("#") or s.startswith("["):
            continue
        extra.append(s.split("=", 1)[1].strip() if "=" in s else s)
    if not extra:
        return None
    dst = game_dir / "data" / "simulation" / "prereqs.txt"
    existing = dst.read_text(encoding="utf-8") if dst.is_file() else "[config]\n"
    merged = _merge_prereq_keys(existing, extra)
    content = merged if merged is not None else existing
    action = "same" if merged is None else ("update" if dst.is_file() else "add")
    return {
        "path": "data/simulation/prereqs.txt",
        "action": action,
        "before_sha256": sha256_file(dst) if dst.is_file() else None,
        "source": None,
        "content": content,
    }


def plan_surface_b(src_root: Path, game_dir: Path, mod_dir: Path) -> List[Dict[str, Any]]:
    """Read-only plan of Surface B (native) changes; empty when unsupported."""
    plan: List[Dict[str, Any]] = []
    native_dir = src_root / "src" / "native_d4gse"
    for name in ("winmm.dll", "d4gse_native_overlay.dll"):
        _plan_copy_file(native_dir / name, game_dir / name, name, plan)
    content = _render_paths_ini(game_dir, mod_dir)
    ini = game_dir / "d4gse_paths.ini"
    # Porownanie tekstowe (read_text normalizuje koncowki linii): CRLF w zywym
    # pliku nie jest zmiana do wprowadzenia, tylko gdy tresc logiczna rozna.
    ini_same = False
    if ini.is_file():
        try:
            ini_same = ini.read_text(encoding="utf-8") == content
        except OSError:
            ini_same = False
    plan.append({
        "path": "d4gse_paths.ini",
        "action": "same" if ini_same else ("update" if ini.is_file() else "add"),
        "before_sha256": sha256_file(ini) if ini.is_file() else None,
        "source": None,
        "content": content,
    })
    # Zasoby ladowane przez gre/DLL z katalogu gry (fallback gdy mod_dir nie
    # odpowiada): ikony SVG, flagi misji i dane data\d4gse. _plan_copy_tree
    # przechodzi cale drzewo, wiec NOWE pliki z repo tez przechodza (Fala C).
    for sub in ("svg", Path("bitmaps") / "missions", "d4gse"):
        skip = DEPLOY_SKIP if sub == "d4gse" else None
        _plan_copy_tree(src_root / "data" / sub, game_dir, Path("data") / sub, plan, skip)
    prereqs = _plan_prereqs_merge(src_root, game_dir)
    if prereqs is not None:
        plan.append(prereqs)
    return plan


def verify_propagation(plan: List[Dict[str, Any]], dst_root: Path) -> List[str]:
    """Fail-fast check: every planned file must exist at dst with matching hash.

    Returns the list of relative paths that are missing or differ after the
    apply step (empty list = propagation complete). Catches silent copy
    failures that used to yield rc=0 with an empty game-dir data tree.
    """
    problems: List[str] = []
    for entry in plan:
        if entry.get("action") == "same":
            continue
        rel = entry["path"]
        dst = dst_root / rel
        if entry.get("content") is not None:
            if not dst.is_file() or dst.read_bytes() != entry["content"].encode("utf-8"):
                problems.append(rel)
            continue
        src = Path(entry.get("source") or "")
        if not dst.is_file() or (src.is_file() and sha256_file(dst) != sha256_file(src)):
            problems.append(rel)
    return problems


def apply_surface_b(plan: List[Dict[str, Any]], game_dir: Path) -> int:
    copied = 0
    for entry in plan:
        if entry["action"] == "same":
            continue
        rel = Path(entry["path"])
        engine.backup_managed_file(game_dir, rel, GAME_BACKUP_DIR)
        dst = game_dir / rel
        if entry.get("source"):
            if copy_if_differs(Path(entry["source"]), dst):
                copied += 1
        elif entry.get("content") is not None:
            if write_if_differs(dst, entry["content"]):
                copied += 1
    return copied


# ---------------------------------------------------------------------------
# Install log (principles 4, 5, 7): manifest preview + uninstall driver
# ---------------------------------------------------------------------------

def write_install_log(mod_dir: Path, payload: Dict[str, Any]) -> Path:
    log_path = mod_dir / INSTALL_LOG_NAME
    payload.update({
        "installer": INSTALLER_NAME,
        "version": INSTALLER_VERSION,
        "updated": datetime.now().isoformat(timespec="seconds"),
    })
    tmp = log_path.with_suffix(".json.tmp")
    tmp.write_text(json.dumps(payload, ensure_ascii=False, indent=2), encoding="utf-8")
    os.replace(tmp, log_path)
    return log_path


def read_install_log(mod_dir: Path) -> Optional[Dict[str, Any]]:
    log_path = mod_dir / INSTALL_LOG_NAME
    if not log_path.is_file():
        return None
    try:
        return json.loads(log_path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return None


# ---------------------------------------------------------------------------
# Orchestration
# ---------------------------------------------------------------------------

def surface_status(my_games_root: Path, game_dir: Optional[Path],
                   src_root: Optional[Path] = None) -> Dict[str, Any]:
    """Read-only status of both surfaces (no writes, no mkdir)."""
    src_root = src_root or engine.get_source_root()
    mod_dir = my_games_root / "mods" / "d4gse"
    ini_path = my_games_root / "mod_status.ini"

    a_present = {
        "config.txt": (mod_dir / "config.txt").is_file(),
        "data/simulation/policies.csv": (mod_dir / "data" / "simulation" / "policies.csv").is_file(),
        "translations": (mod_dir / "translations").is_dir(),
    }
    surface_a = {
        "mod_dir": str(mod_dir),
        "installed": all(a_present.values()),
        "files": a_present,
        "pending_changes": (
            sum(1 for e in plan_surface_a(src_root, mod_dir) if e["action"] != "same")
            if mod_dir.is_dir() else None
        ),
    }

    surface_b: Dict[str, Any] = {"game_dir": str(game_dir) if game_dir else None}
    if game_dir and (game_dir / "Democracy4.exe").is_file():
        native_dir = src_root / "src" / "native_d4gse"
        files: Dict[str, Any] = {}
        for name in SURFACE_B_FILES:
            tgt = game_dir / name
            src = native_dir / name if name != "d4gse_paths.ini" else None
            entry: Dict[str, Any] = {"present": tgt.is_file()}
            if tgt.is_file() and src and src.is_file():
                entry["hash_match"] = sha256_file(tgt) == sha256_file(src)
            files[name] = entry
        surface_b["files"] = files
        surface_b["installed"] = all(f["present"] for f in files.values())
    else:
        surface_b["files"] = {}
        surface_b["installed"] = False

    registered = False
    if ini_path.is_file():
        registered = any(
            ln.strip().lower() == "d4gse"
            for ln in ini_path.read_text(encoding="utf-8", errors="ignore").splitlines()
        )

    fingerprint = game_fingerprint(game_dir) if game_dir else {
        "exists": False, "known": False, "sha256": None, "size": None,
        "pe_x86": False, "path": None, "known_note": None,
    }
    return {
        "my_games_root": str(my_games_root),
        "surface_a": surface_a,
        "surface_b": surface_b,
        "mod_status_registered": registered,
        "mod_status_path": str(ini_path),
        "fingerprint": fingerprint,
        "game_running": engine.is_democracy4_running(),
        "installer_version": INSTALLER_VERSION,
    }


def do_install(my_games_root: Path, game_dir: Optional[Path], dry_run: bool = False,
               src_root: Optional[Path] = None) -> Dict[str, Any]:
    """Full idempotent install of both surfaces; dry_run writes nothing."""
    src_root = src_root or engine.get_source_root()
    mod_dir = my_games_root / "mods" / "d4gse"
    report: Dict[str, Any] = {"dry_run": dry_run, "warnings": [], "errors": []}

    # Fingerprint (principle 4): warn + record + continue when unknown.
    fingerprint = game_fingerprint(game_dir) if game_dir else {"exists": False, "known": False}
    report["fingerprint"] = fingerprint
    if game_dir is None:
        report["warnings"].append("Nie znaleziono katalogu gry (Democracy4.exe) — pomijam Surface B.")
    elif not fingerprint.get("exists"):
        report["warnings"].append("Democracy4.exe nie istnieje w katalogu gry — pomijam Surface B.")
    elif not fingerprint.get("known"):
        report["warnings"].append(
            "Nieznany hash Democracy4.exe (sha256=%s, size=%s) — instalacja kontynuowana, "
            "ale hook natywny moze nie byc kompatybilny." % (fingerprint.get("sha256"), fingerprint.get("size"))
        )
    native_ok = bool(game_dir) and fingerprint.get("exists") and fingerprint.get("pe_x86")

    # Surface A
    plan_a = plan_surface_a(src_root, mod_dir)
    report["surface_a_plan"] = [
        e for e in plan_a if e["action"] != "same"
    ]
    report["surface_a_copied"] = 0 if dry_run else apply_surface_a(plan_a, mod_dir)
    _log("[DRY-RUN] Surface A: %d plikow do zapisania" % len(report["surface_a_plan"])
         if dry_run else f"[OK] Surface A: skopiowano {report['surface_a_copied']} plikow -> {mod_dir}")

    # Surface B
    if native_ok and game_dir:
        engine._restore_clean_exe_if_needed(game_dir)
        plan_b = plan_surface_b(src_root, game_dir, mod_dir)
        report["surface_b_plan"] = [e for e in plan_b if e["action"] != "same"]
        report["surface_b_copied"] = 0 if dry_run else apply_surface_b(plan_b, game_dir)
        _log("[DRY-RUN] Surface B: %d plikow do zapisania" % len(report["surface_b_plan"])
             if dry_run else f"[OK] Surface B: zapisano {report['surface_b_copied']} plikow -> {game_dir}")
    else:
        plan_b = []
        report["surface_b_plan"] = []
        report["surface_b_copied"] = 0
        _log("[SKIP] Surface B: pominieto (brak kompatybilnego Democracy4.exe)")

    # Fail-fast (Fala C hotfix): po instalacji kazdy zaplanowany plik musi
    # istniec z wlasciwym hashem — inaczej raport ma errors i CLI zwraca 1.
    if not dry_run:
        # plan_b jest pusty, gdy Surface B pominiety -> verify nie czyta sciezek.
        problems = (verify_propagation(plan_a, mod_dir)
                    + ["game:" + p for p in verify_propagation(plan_b, game_dir)])
        if problems:
            # Re-run raz: plik zmieniony w repo w trakcie instalacji (wyscig
            # Fala C na integration.ini) dostaje druga szanse bez rc=1.
            plan_a = plan_surface_a(src_root, mod_dir)
            apply_surface_a(plan_a, mod_dir)
            if game_dir:
                plan_b = plan_surface_b(src_root, game_dir, mod_dir)
                apply_surface_b(plan_b, game_dir)
            problems = (verify_propagation(plan_a, mod_dir)
                        + ["game:" + p for p in verify_propagation(plan_b, game_dir)])
        if problems:
            report["errors"].append(
                "PROPAGACJA NIEKOMPLETNA (%d plikow): %s%s"
                % (len(problems), ", ".join(problems[:25]),
                   " ..." if len(problems) > 25 else ""))
            _log("[ERROR] " + report["errors"][-1])
        report["surface_a_plan"] = [e for e in plan_a if e["action"] != "same"]
        if game_dir:
            report["surface_b_plan"] = [e for e in plan_b if e["action"] != "same"]

    # mod_status.ini registration (principle 2, fixes F1)
    reg = register_mod(my_games_root, dry_run=dry_run)
    report["mod_status"] = {k: v for k, v in reg.items() if k != "after_lines"}
    if reg["before_lines"] is not None:
        report["mod_status"]["before_lines"] = reg["before_lines"]

    # Uninstaller scripts (principle 7) — deterministic content, only if differs
    if not dry_run and game_dir:
        _ensure_uninstaller_scripts(game_dir, mod_dir, src_root)

    # Install log (principles 4, 5, 7)
    report["my_games_root"] = str(my_games_root)
    report["game_dir"] = str(game_dir) if game_dir else None
    report["timestamp"] = datetime.now().isoformat(timespec="seconds")
    if not dry_run and mod_dir.is_dir():
        log_path = write_install_log(mod_dir, report)
        _log(f"[OK] Log instalacji: {log_path}")
        report["install_log"] = str(log_path)
    else:
        report["install_log"] = None
    return report


def _ensure_uninstaller_scripts(game_dir: Path, mod_dir: Path, src_root: Path) -> None:
    """Regenerate Odinstaluj_D4GSE scripts only when their content changed."""
    bat_path = game_dir / "Odinstaluj_D4GSE.bat"
    ps1_path = game_dir / "Odinstaluj_D4GSE.ps1"
    before = ((ps1_path.read_text(encoding="utf-8-sig", errors="ignore") if ps1_path.is_file() else None),
              (bat_path.read_text(encoding="utf-8", errors="ignore") if bat_path.is_file() else None))
    engine.create_uninstaller_script(game_dir, [mod_dir], src_root)
    after = ((ps1_path.read_text(encoding="utf-8-sig", errors="ignore") if ps1_path.is_file() else None),
             (bat_path.read_text(encoding="utf-8", errors="ignore") if bat_path.is_file() else None))
    if before == after:
        _log("[OK] Skrypty odinstalowania aktualne (bez zmian)")
    else:
        _log("[OK] Wygenerowano skrypty odinstalowania (Odinstaluj_D4GSE.bat/.ps1)")


# ---------------------------------------------------------------------------
# Uninstall (principle 7): reverse-apply manifests + mod_status reverse step
# ---------------------------------------------------------------------------

def reverse_apply_manifest(root: Path, backup_name: str) -> Dict[str, Any]:
    """Python port of the Odinstaluj_D4GSE.ps1 Restore-ManagedFiles logic."""
    backup_root = root / backup_name
    manifest_path = backup_root / "manifest.json"
    summary = {"root": str(root), "backup": str(backup_root), "restored": 0, "deleted": 0}
    if not manifest_path.is_file():
        summary["skipped"] = "brak manifestu"
        return summary
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    for entry in manifest.get("files", []):
        rel = Path(str(entry.get("path", "")).replace("/", os.sep))
        if not rel or rel.is_absolute() or ".." in rel.parts:
            continue
        target = root / rel
        saved = backup_root / "files" / rel
        if entry.get("existed"):
            if saved.is_file():
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(saved, target)
                summary["restored"] += 1
        elif target.is_file():
            target.unlink()
            summary["deleted"] += 1
    shutil.rmtree(backup_root, ignore_errors=True)
    return summary


def do_uninstall(my_games_root: Path, game_dir: Optional[Path]) -> Dict[str, Any]:
    """Uninstall D4GSE: manifests reverse-apply + mod_status reverse step."""
    mod_dir = my_games_root / "mods" / "d4gse"
    report: Dict[str, Any] = {"steps": [], "errors": []}

    # 1. Read the install log BEFORE any file removal (principle 7).
    install_log = read_install_log(mod_dir)

    # 2. Prefer the generated PowerShell uninstaller when present.
    ps1 = game_dir / "Odinstaluj_D4GSE.ps1" if game_dir else None
    if ps1 and ps1.is_file():
        _log("[..] Uruchamiam Odinstaluj_D4GSE.ps1 ...")
        try:
            res = subprocess.run(
                ["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass",
                 "-File", str(ps1)],
                capture_output=True, text=True, timeout=300,
            )
            report["steps"].append({
                "step": "ps1_uninstaller", "returncode": res.returncode,
                "stdout": (res.stdout or "")[-2000:], "stderr": (res.stderr or "")[-2000:],
            })
            _log("[OK] Odinstaluj_D4GSE.ps1 zakonczony (rc=%s)" % res.returncode)
        except Exception as exc:  # timeout, powershell missing, ...
            report["errors"].append(f"ps1_uninstaller: {exc}")
            _log(f"[ERROR] Odinstaluj_D4GSE.ps1: {exc}")
    else:
        # 3. Fallback: reverse-apply the manifests in Python.
        if mod_dir.is_dir():
            summary = reverse_apply_manifest(mod_dir, MOD_BACKUP_DIR)
            report["steps"].append({"step": "reverse_manifest_mod", **summary})
            _log("[OK] Manifest moda odwrócony: %s" % summary)
            if mod_dir.is_dir() and not any(mod_dir.iterdir()):
                mod_dir.rmdir()
        if game_dir and (game_dir / GAME_BACKUP_DIR / "manifest.json").is_file():
            summary = reverse_apply_manifest(game_dir, GAME_BACKUP_DIR)
            report["steps"].append({"step": "reverse_manifest_game", **summary})
            _log("[OK] Manifest gry odwrócony: %s" % summary)
        for name in ("winmm.dll", "d4gse_native_overlay.dll", "d4gse_paths.ini"):
            p = game_dir / name if game_dir else None
            if p and p.is_file():
                p.unlink()
                report["steps"].append({"step": "remove_native", "path": str(p)})

    # 4. mod_status.ini reverse step from the install log.
    mod_status = (install_log or {}).get("mod_status") or {}
    unregistered = unregister_mod(
        my_games_root,
        added_lines=mod_status.get("added"),
        before_lines=mod_status.get("before_lines"),
    )
    report["steps"].append({"step": "mod_status_reverse", "changed": unregistered})

    report["install_log_removed"] = False
    if mod_dir.is_dir() and (mod_dir / INSTALL_LOG_NAME).is_file():
        (mod_dir / INSTALL_LOG_NAME).unlink()
        report["install_log_removed"] = True
    return report


# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------

def _build_cli() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(
        prog="installer_v2",
        description="d4gse-installer v2: instalator moda D4GSE (GUI / CLI, idempotentny).",
    )
    p.add_argument("--install", action="store_true", help="instaluj moda (Surface A + B + mod_status.ini)")
    p.add_argument("--uninstall", action="store_true", help="odinstaluj moda (odwraca manifesty)")
    p.add_argument("--status", action="store_true", help="pokaz status obu powierzchni (tylko odczyt)")
    p.add_argument("--dry-run", action="store_true", help="pokaz plan zmian bez zapisywania czegokolwiek")
    p.add_argument("--my-games", metavar="PATH", help="katalog My Games/Democracy4 (domyslnie autodetekcja)")
    p.add_argument("--game-dir", metavar="PATH", help="katalog gry Democracy 4 (domyslnie autodetekcja)")
    p.add_argument("--src-root", metavar="PATH", help="katalog zrodlowy moda (domyslnie repo)")
    p.add_argument("--no-gui", action="store_true", help="nie otwieraj GUI przy braku flag akcji")
    return p


def main_cli(argv: Optional[List[str]] = None) -> int:
    args = _build_cli().parse_args(argv)
    my_games = Path(args.my_games) if args.my_games else resolve_my_games_root()
    game_dir = Path(args.game_dir) if args.game_dir else engine.find_democracy4_game_dir()
    src_root = Path(args.src_root) if args.src_root else engine.get_source_root()

    if args.status:
        print(json.dumps(surface_status(my_games, game_dir, src_root),
                         ensure_ascii=False, indent=2, default=str))
        return 0
    if args.install:
        report = do_install(my_games, game_dir, dry_run=args.dry_run, src_root=src_root)
        print(json.dumps({k: v for k, v in report.items()
                          if k not in ("surface_a_plan", "surface_b_plan")},
                         ensure_ascii=False, indent=2, default=str))
        # Fail-fast: niekompletna propagacja = kod wyjscia 1 (nie "sukces").
        return 1 if report["errors"] else 0
    if args.uninstall:
        if args.dry_run:
            print("[DRY-RUN] Odinstalowanie nie jest wykonywane w trybie dry-run.")
            return 0
        report = do_uninstall(my_games, game_dir)
        print(json.dumps(report, ensure_ascii=False, indent=2, default=str))
        return 0
    if args.no_gui:
        _build_cli().print_help()
        return 0
    return run_gui()


# ---------------------------------------------------------------------------
# GUI (tkinter)
# ---------------------------------------------------------------------------

def run_gui() -> int:
    try:
        import tkinter as tk
        from tkinter import filedialog, scrolledtext, ttk
    except ImportError:
        print("tkinter niedostepny — uzyj flag CLI (--status / --install / --uninstall).")
        return 2

    root = tk.Tk()
    root.title("D4GSE Installer v2")
    root.geometry("760x560")
    root.minsize(680, 480)

    q: "queue.Queue[Tuple[str, Any]]" = queue.Queue()
    state: Dict[str, Any] = {"busy": False, "status": None}

    main = ttk.Frame(root, padding=10)
    main.pack(fill="both", expand=True)

    # --- My Games root picker ---
    row1 = ttk.Frame(main)
    row1.pack(fill="x", pady=(0, 4))
    ttk.Label(row1, text="Katalog My Games\\Democracy4:").pack(side="left")
    root_var = tk.StringVar(value=str(resolve_my_games_root()))
    entry = ttk.Entry(row1, textvariable=root_var)
    entry.pack(side="left", fill="x", expand=True, padx=6)

    def browse():
        chosen = filedialog.askdirectory(title="Wybierz katalog My Games\\Democracy4")
        if chosen:
            root_var.set(chosen)
            refresh_async()

    def autodetect():
        root_var.set(str(resolve_my_games_root()))
        refresh_async()

    ttk.Button(row1, text="Przeglądaj…", command=browse).pack(side="left", padx=2)
    ttk.Button(row1, text="Autodetekcja", command=autodetect).pack(side="left")

    # --- status labels ---
    status_frame = ttk.LabelFrame(main, text="Status", padding=8)
    status_frame.pack(fill="x", pady=4)
    lbl_a = ttk.Label(status_frame, text="Powierzchnia A (mod): —")
    lbl_a.grid(row=0, column=0, sticky="w")
    lbl_b = ttk.Label(status_frame, text="Powierzchnia B (gra): —")
    lbl_b.grid(row=1, column=0, sticky="w")
    lbl_ms = ttk.Label(status_frame, text="mod_status.ini: —")
    lbl_ms.grid(row=2, column=0, sticky="w")
    lbl_fp = ttk.Label(status_frame, text="Odcisk Democracy4.exe: —", foreground="#B00020")
    lbl_fp.grid(row=3, column=0, sticky="w")
    lbl_run = ttk.Label(status_frame, text="")
    lbl_run.grid(row=4, column=0, sticky="w")

    # --- buttons ---
    btns = ttk.Frame(main)
    btns.pack(fill="x", pady=4)
    log_box = scrolledtext.ScrolledText(main, height=14, state="disabled", font=("Consolas", 9))
    log_box.pack(fill="both", expand=True, pady=4)

    def append_log(msg: str):
        log_box.configure(state="normal")
        log_box.insert("end", msg.rstrip() + "\n")
        log_box.see("end")
        log_box.configure(state="disabled")

    def set_busy(busy: bool):
        state["busy"] = busy
        for w in (btn_install, btn_uninstall, btn_refresh):
            w.configure(state="disabled" if busy else "normal")

    def worker(fn, *fargs, **fkwargs):
        def run():
            try:
                result = fn(*fargs, **fkwargs)
                q.put(("done", result))
            except Exception as exc:
                q.put(("error", f"{type(exc).__name__}: {exc}"))
        threading.Thread(target=run, daemon=True).start()

    def current_paths():
        my_games = Path(root_var.get()) if root_var.get() else resolve_my_games_root()
        game_dir = engine.find_democracy4_game_dir()
        return my_games, game_dir

    def refresh_async():
        if state["busy"]:
            return
        set_busy(True)
        my_games, game_dir = current_paths()
        worker(surface_status, my_games, game_dir)

    def apply_status(st: Dict[str, Any]):
        state["status"] = st
        a = st["surface_a"]
        lbl_a.configure(text="Powierzchnia A (mod): " + (
            "zainstalowana" if a["installed"] else "niekompletna / brak")
            + ("  [plan: %s zmian]" % a["pending_changes"] if a["pending_changes"] else ""),
            foreground="#0A7D28" if a["installed"] else "#8A6D00")
        b = st["surface_b"]
        lbl_b.configure(text="Powierzchnia B (gra): " + (
            "zainstalowana" if b["installed"] else "brak / niekompletna"),
            foreground="#0A7D28" if b["installed"] else "#8A6D00")
        lbl_ms.configure(
            text="mod_status.ini: " + ("d4gse zarejestrowany" if st["mod_status_registered"]
                                       else "d4gse NIEzarejestrowany (F1)"),
            foreground="#0A7D28" if st["mod_status_registered"] else "#B00020")
        fp = st["fingerprint"]
        if fp.get("known"):
            lbl_fp.configure(
                text="Odcisk Democracy4.exe: znany (%s)" % (fp.get("known_note") or "OK"),
                foreground="#0A7D28")
        elif fp.get("exists"):
            lbl_fp.configure(
                text="Ostrzeżenie: nieznany hash Democracy4.exe (sha256=%s…)"
                     % (fp.get("sha256") or "?")[:16],
                foreground="#B00020")
        else:
            lbl_fp.configure(text="Democracy4.exe: nie znaleziono (Surface B pominięty)",
                             foreground="#B00020")
        lbl_run.configure(
            text="Gra uruchomiona — zamknij Democracy 4 przed instalacją."
            if st["game_running"] else "")

    def do_install_gui():
        if state["busy"]:
            return
        my_games, game_dir = current_paths()
        append_log("=== INSTALACJA (kliknięcie) ===")
        set_busy(True)
        worker(do_install, my_games, game_dir, False)

    def do_uninstall_gui():
        if state["busy"]:
            return
        my_games, game_dir = current_paths()
        append_log("=== ODINSTALOWANIE (kliknięcie) ===")
        set_busy(True)
        worker(do_uninstall, my_games, game_dir)

    def install_dry_run_gui():
        if state["busy"]:
            return
        my_games, game_dir = current_paths()
        append_log("=== PLAN INSTALACJI (dry-run) ===")
        set_busy(True)
        worker(do_install, my_games, game_dir, True)

    btn_install = ttk.Button(btns, text="Instaluj", command=do_install_gui)
    btn_install.pack(side="left", padx=(0, 6))
    btn_dry = ttk.Button(btns, text="Pokaż plan (dry-run)", command=install_dry_run_gui)
    btn_dry.pack(side="left", padx=(0, 6))
    btn_uninstall = ttk.Button(btns, text="Odinstaluj", command=do_uninstall_gui)
    btn_uninstall.pack(side="left", padx=(0, 6))
    btn_refresh = ttk.Button(btns, text="Odśwież status", command=refresh_async)
    btn_refresh.pack(side="left")

    def poll():
        try:
            while True:
                kind, payload = q.get_nowait()
                if kind == "log":
                    append_log(str(payload))
                elif kind == "done":
                    if isinstance(payload, dict) and "surface_a" in payload:
                        apply_status(payload)
                        append_log("[OK] Status odświeżony.")
                        set_busy(False)
                    else:
                        append_log("[OK] Gotowe. Szczegóły w logu instalacji moda.")
                        set_busy(False)
                        refresh_async()  # odśwież panel statusu po instalacji/odinstalowaniu
                elif kind == "error":
                    append_log("[BŁĄD] " + str(payload))
                    set_busy(False)
        except queue.Empty:
            pass
        root.after(150, poll)

    # route module log lines into the GUI queue
    set_logger(lambda msg: q.put(("log", msg)))
    poll()
    refresh_async()
    root.mainloop()
    return 0


if __name__ == "__main__":
    sys.exit(main_cli())
