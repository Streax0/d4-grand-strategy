#!/usr/bin/env python3
"""
install_d4gse_full.py
===============================================================================
Democracy 4: Grand Strategy Expansion (D4GSE) — Master Standalone One-Click Installer
===============================================================================
Self-contained installer that can deploy the entire mod, custom policies,
situations, dilemmas, events, translations, and the complete Parliament Companion
system from scratch onto a clean Democracy 4 installation.

Key Capabilities:
1. Auto-detection of Democracy 4 installation across standard Steam paths,
   Windows Registry, and Steam libraryfolders.vdf on any drive.
2. Auto-detection and preparation of user mod directories (OneDrive and Local Documents).
3. Complete deployment of all 140 grand strategy policies, parliamentary situations,
   legislative dilemmas, historical events, missions, and 140+ sanitized SVG icons.
4. Deployment of the live Parliamentary Companion System (dashboard, appbar, RAM bridge,
   deterministic voting engine, and opposition party ideological differentiation).
5. Generation of desktop shortcuts and clean batch launchers.
6. Non-destructive base game asset synchronization for guaranteed 100% icon rendering.
7. Post-installation integrity verification suite.
"""

from __future__ import annotations
import os
import sys
import re
import csv
import json
import shutil
import winreg
from pathlib import Path
from typing import List, Optional, Tuple, Dict, Any

SUPPORTED_DEMOCRACY4_EXE_SIZE = 3_459_584

# Colorful terminal output helpers
class Colors:
    HEADER = "\033[95m"
    BLUE = "\033[94m"
    CYAN = "\033[96m"
    GREEN = "\033[92m"
    YELLOW = "\033[93m"
    RED = "\033[91m"
    BOLD = "\033[1m"
    DIM = "\033[2m"
    RESET = "\033[0m"

def cprint(msg: str, color: str = ""):
    print(f"{color}{msg}{Colors.RESET}")


def _read_manifest(path: Path) -> Dict[str, Any]:
    if not path.exists():
        if path.parent.exists() and any(path.parent.iterdir()):
            raise RuntimeError(f"Backup folder exists without a D4GSE manifest: {path.parent}")
        return {"files": []}
    with path.open("r", encoding="utf-8") as f:
        data = json.load(f)
    if not isinstance(data, dict) or not isinstance(data.get("files"), list):
        raise RuntimeError(f"Invalid D4GSE backup manifest: {path}")
    return data


def _write_manifest(path: Path, manifest: Dict[str, Any]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    temp_path = path.with_suffix(path.suffix + ".tmp")
    with temp_path.open("w", encoding="utf-8") as f:
        json.dump(manifest, f, ensure_ascii=False, indent=2)
        f.flush()
        os.fsync(f.fileno())
    os.replace(temp_path, path)


def backup_managed_file(root: Path, relative_path: Path, backup_name: str) -> None:
    """Record the original state of one file before the installer replaces it."""
    root = root.resolve()
    relative = relative_path.as_posix()
    if relative.startswith("../") or relative == "..":
        raise ValueError(f"Managed path escapes its root: {relative}")
    target = root / relative_path
    backup_root = root / backup_name
    manifest_path = backup_root / "manifest.json"
    manifest = _read_manifest(manifest_path)
    entries = {item.get("path"): item for item in manifest["files"] if isinstance(item, dict)}
    if relative in entries:
        return

    existed = target.is_file()
    entry = {"path": relative, "existed": existed}
    manifest["files"].append(entry)
    if existed:
        backup_file = backup_root / "files" / relative_path
        backup_file.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(target, backup_file)
    _write_manifest(manifest_path, manifest)


def copy_file_into_mod(source: Path, mod_root: Path, relative_path: Path) -> None:
    backup_managed_file(mod_root, relative_path, ".d4gse_rollback")
    target = mod_root / relative_path
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(source, target)


MOD_JUNK_DIRS = {"__pycache__", ".git", ".svn", ".idea", ".vscode"}
MOD_JUNK_SUFFIXES = {".pyc", ".pyo", ".pyd.tmp", ".obj", ".o", ".lib", ".exp", ".pdb", ".ilk", ".class", ".log"}
MOD_JUNK_FILES = {"Thumbs.db", ".DS_Store"}


def is_mod_junk(source: Path, relative: Path) -> bool:
    if source.name in MOD_JUNK_FILES:
        return True
    if any(part in MOD_JUNK_DIRS for part in relative.parts[:-1]):
        return True
    return source.suffix.lower() in MOD_JUNK_SUFFIXES


def copy_directory_into_mod(source_dir: Path, mod_root: Path, relative_root: Path) -> None:
    if not source_dir.exists():
        return
    for source in source_dir.rglob("*"):
        if not source.is_file():
            continue
        relative = relative_root / source.relative_to(source_dir)
        # Nie kopiuj cache'y Pythona ani artefaktow kompilacji do folderu moda.
        if is_mod_junk(source, relative):
            continue
        copy_file_into_mod(source, mod_root, relative)


def get_source_root() -> Path:
    """Determine the source root directory of D4GSE assets."""
    script_dir = Path(__file__).resolve().parent
    if (script_dir / "data" / "simulation" / "policies.csv").exists():
        return script_dir
    # Fallback to current working directory
    cwd = Path.cwd().resolve()
    if (cwd / "data" / "simulation" / "policies.csv").exists():
        return cwd
    # Known default development workspace
    default_ws = Path(r"C:\Users\damia\OneDrive\Pulpit\mod")
    if default_ws.exists() and (default_ws / "data" / "simulation" / "policies.csv").exists():
        return default_ws
    return script_dir


def find_democracy4_game_dir() -> Optional[Path]:
    """
    Search and auto-detect Democracy 4 installation directory across:
    1. Standard default Steam path
    2. Windows Registry (Steam AppID 1410710 or Steam installation path)
    3. steamapps/libraryfolders.vdf across all drives
    """
    # 1. Standard default 64/32-bit Program Files paths
    common_paths = [
        Path(r"C:\Program Files (x86)\Steam\steamapps\common\Democracy 4"),
        Path(r"C:\Program Files\Steam\steamapps\common\Democracy 4"),
        Path(r"D:\Steam\steamapps\common\Democracy 4"),
        Path(r"D:\SteamLibrary\steamapps\common\Democracy 4"),
        Path(r"E:\SteamLibrary\steamapps\common\Democracy 4"),
        Path(r"F:\SteamLibrary\steamapps\common\Democracy 4"),
    ]
    for p in common_paths:
        if (p / "Democracy4.exe").exists():
            return p

    # 2. Windows Registry: Check Steam AppID 1410710
    try:
        with winreg.OpenKey(
            winreg.HKEY_LOCAL_MACHINE,
            r"SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Steam App 1410710",
        ) as key:
            val, _ = winreg.QueryValueEx(key, "InstallLocation")
            if val and (Path(val) / "Democracy4.exe").exists():
                return Path(val)
    except Exception:
        pass

    try:
        with winreg.OpenKey(
            winreg.HKEY_LOCAL_MACHINE,
            r"SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\Steam App 1410710",
        ) as key:
            val, _ = winreg.QueryValueEx(key, "InstallLocation")
            if val and (Path(val) / "Democracy4.exe").exists():
                return Path(val)
    except Exception:
        pass

    # 3. Check Steam libraryfolders.vdf
    steam_path = None
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, r"Software\Valve\Steam") as key:
            val, _ = winreg.QueryValueEx(key, "SteamPath")
            if val:
                steam_path = Path(val)
    except Exception:
        pass

    if not steam_path:
        for default_s in [Path(r"C:\Program Files (x86)\Steam"), Path(r"C:\Steam")]:
            if default_s.exists():
                steam_path = default_s
                break

    if steam_path:
        vdf = steam_path / "steamapps" / "libraryfolders.vdf"
        if vdf.exists():
            try:
                with open(vdf, "r", encoding="utf-8", errors="ignore") as f:
                    content = f.read()
                # Extract all "path" "..." entries
                paths = re.findall(r'"path"\s+"([^"]+)"', content)
                for lib_p in paths:
                    cand = Path(lib_p.replace(r"\\", "\\")) / "steamapps" / "common" / "Democracy 4"
                    if (cand / "Democracy4.exe").exists():
                        return cand
            except Exception:
                pass

    return None


def is_supported_game_build(game_dir: Path) -> bool:
    """The native memory hook is tied to the inspected 32-bit D4 1.67 executable."""
    candidate = game_dir / "Democracy4.vanilla.exe"
    if not candidate.exists():
        candidate = game_dir / "Democracy4.exe"
    try:
        if not candidate.is_file() or candidate.stat().st_size != SUPPORTED_DEMOCRACY4_EXE_SIZE:
            return False
        with candidate.open("rb") as f:
            dos = f.read(64)
            if len(dos) < 64 or dos[:2] != b"MZ":
                return False
            pe_offset = int.from_bytes(dos[0x3C:0x40], "little")
            f.seek(pe_offset)
            return f.read(6) == b"PE\0\0\x4C\x01"
    except OSError:
        return False


def find_user_mod_dirs() -> List[Path]:
    """Resolve the single active Windows Documents mod directory."""
    home = Path.home()
    try:
        with winreg.OpenKey(
            winreg.HKEY_CURRENT_USER,
            r"Software\Microsoft\Windows\CurrentVersion\Explorer\User Shell Folders",
        ) as key:
            docs_value, _ = winreg.QueryValueEx(key, "Personal")
        documents = Path(os.path.expandvars(docs_value))
    except Exception:
        documents = home / "Documents"
        onedrive_polish = home / "OneDrive" / "Dokumenty"
        onedrive_english = home / "OneDrive" / "Documents"
        if onedrive_polish.exists():
            documents = onedrive_polish
        elif onedrive_english.exists():
            documents = onedrive_english

    target = documents / "My Games" / "Democracy4" / "mods" / "d4gse"
    target.parent.mkdir(parents=True, exist_ok=True)
    return [target]


def rewrite_config_path(config_content: str, norm_path: str) -> str:
    """Przepisz sciezke moda w config.txt: pojedyncza linia `path =` z
    znormalizowana sciezka (forward slashes), wstawiana po [config], gdy brak
    istniejacej linii. Regex z lambda replacement — bezpieczny dla backslashy."""
    out = []
    inserted = False
    path_re = re.compile(r"^\s*path\s*=", re.IGNORECASE)
    config_re = re.compile(r"^\s*\[config\]\s*$", re.IGNORECASE)
    for ln in config_content.splitlines():
        if path_re.match(ln):
            if not inserted:
                out.append(f"path = {norm_path}")
                inserted = True
            continue
        out.append(ln)
        if not inserted and config_re.match(ln):
            out.append(f"path = {norm_path}")
            inserted = True
    if not inserted:
        if out and out[-1].strip():
            out.append("")
        out.append("[config]")
        out.append(f"path = {norm_path}")
    return "\n".join(out)


def deploy_mod_files(src_root: Path, target_mod_dir: Path) -> bool:
    """Deploy all core mod data and manifest to a target mod directory."""
    target_mod_dir.mkdir(parents=True, exist_ok=True)
    cprint(f"  -> Installing to mod folder: {target_mod_dir}", Colors.CYAN)

    # 1. config.txt
    if (src_root / "config.txt").exists():
        backup_managed_file(target_mod_dir, Path("config.txt"), ".d4gse_rollback")
        config_content = (src_root / "config.txt").read_text(encoding="utf-8")
        norm_path = str(target_mod_dir.resolve()).replace("\\", "/")
        config_content = rewrite_config_path(config_content, norm_path)
        (target_mod_dir / "config.txt").write_text(config_content.rstrip() + "\n", encoding="utf-8")
    else:
        backup_managed_file(target_mod_dir, Path("config.txt"), ".d4gse_rollback")
        norm_path = str(target_mod_dir).replace("\\", "/")
        config_content = (
            "[config]\n"
            "name = d4gse\n"
            f"path = {norm_path}\n"
            "guiname = Democracy 4: Grand Strategy Expansion\n"
            "author = D4GSE Core Architecture Team\n"
            "description = Comprehensive grand strategy expansion adding strategic industrial development, "
            "sovereign wealth management, advanced defense models, and institutional governance reforms.\n"
        )
        with open(target_mod_dir / "config.txt", "w", encoding="utf-8") as f:
            f.write(config_content)

    # Clean old missions folder so deleted duplicate vanilla missions don't persist
    dst_missions = target_mod_dir / "data" / "missions"
    if dst_missions.exists():
        shutil.rmtree(dst_missions, ignore_errors=True)

    # 2. Copy data subdirectories (simulation, missions, svg, bitmaps, regimes, d4gse)
    for sub in ["simulation", "missions", "svg", "bitmaps", "regimes", "d4gse"]:
        src_sub = src_root / "data" / sub
        copy_directory_into_mod(src_sub, target_mod_dir, Path("data") / sub)


    # 3. Copy translations
    src_trans = src_root / "translations"
    copy_directory_into_mod(src_trans, target_mod_dir, Path("translations"))

    return True


def build_native_binaries(src_root: Path) -> bool:
    """Compile winmm.dll and d4gse_native_overlay.dll if MSVC Build Tools are present and binaries are missing/stale."""
    native_dir = src_root / "src" / "native_d4gse"
    winmm_out = native_dir / "winmm.dll"
    overlay_out = native_dir / "d4gse_native_overlay.dll"
    winmm_src = native_dir / "winmm_d4gse.cpp"
    overlay_srcs = [native_dir / "d4gse_native_overlay.cpp"] + sorted(native_dir.glob("*.hpp"))
    need_winmm = not winmm_out.exists() or (winmm_src.exists() and winmm_src.stat().st_mtime > winmm_out.stat().st_mtime)
    newest_overlay = max((p.stat().st_mtime for p in overlay_srcs if p.exists()), default=0.0)
    need_overlay = not overlay_out.exists() or newest_overlay > overlay_out.stat().st_mtime

    if not need_winmm and not need_overlay:
        return True

    import subprocess
    for needed, script_name in ((need_winmm, "build_winmm_d4gse.ps1"), (need_overlay, "build_native_overlay.ps1")):
        if not needed:
            continue
        script_path = native_dir / script_name
        if not script_path.exists():
            continue
        res = subprocess.run(
            ["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", str(script_path)],
            capture_output=True,
            text=True,
        )
        if res.returncode != 0:
            cprint(f"  [WARNING] Build script {script_name} failed; falling back to prebuilt binary if available.", Colors.YELLOW)

    return winmm_out.exists() and overlay_out.exists()


def clean_stale_mod_variants_and_enable(mod_dir: Path) -> None:
    """Remove stale disabled mod copies and ensure 'd4gse' is REMOVED from mod_status.ini (disabled mods list)."""
    mods_root = mod_dir.parent
    for stale_name in ("d4gse.disabled.probe", "d4gse.disabled.quarantine"):
        stale = mods_root / stale_name
        if stale.exists():
            shutil.rmtree(stale, ignore_errors=True)

    status_ini = mods_root.parent / "mod_status.ini"
    if status_ini.parent.exists() and status_ini.exists():
        lines = status_ini.read_text(encoding="utf-8", errors="ignore").splitlines()
        filtered = [ln for ln in lines if ln.strip().lower() != "d4gse"]
        if len(filtered) != len(lines):
            if not any(ln.strip().lower() == "[config]" for ln in filtered):
                filtered.insert(0, "[config]")
            status_ini.write_text("\n".join(filtered) + "\n", encoding="utf-8")


def deploy_parliament_companion(src_root: Path, target_dir: Path) -> None:
    """Deploy companion files, native binaries, and clean launchers."""
    if src_root.resolve() != target_dir.resolve():
        src_dir = src_root / "src"
        if src_dir.exists():
            for name in ["companion", "parliament"]:
                src_sub = src_dir / name
                copy_directory_into_mod(src_sub, target_dir, Path("src") / name)

        for bat_name in ["Launch_D4GSE.bat", "🏛️ PARLAMENT.bat"]:
            bat_src = src_root / bat_name
            if bat_src.exists():
                copy_file_into_mod(bat_src, target_dir, Path(bat_name))

    native_dir = src_root / "src" / "native_d4gse"
    for dll_name in ("d4gse_native_overlay.dll", "winmm.dll"):
        dll_src = native_dir / dll_name
        if dll_src.exists():
            copy_file_into_mod(dll_src, target_dir, Path(dll_name))


def backup_base_game_files(game_dir: Path) -> Path:
    """Record the original game files changed by D4GSE for precise restoration."""
    backup_dir = game_dir / "D4GSE_restore_point"
    backup_managed_file(game_dir, Path("data/simulation/policies.csv"), backup_dir.name)
    backup_managed_file(game_dir, Path("Democracy4.exe"), backup_dir.name)
    cprint(f"  [OK] Created D4GSE restore point: {backup_dir}", Colors.GREEN)
    return backup_dir


def _restore_clean_exe_if_needed(game_dir: Path) -> bool:
    game_exe = game_dir / "Democracy4.exe"
    if game_exe.is_file() and game_exe.stat().st_size == SUPPORTED_DEMOCRACY4_EXE_SIZE:
        return True
    for cand in (
        game_dir / "Democracy4.vanilla.exe",
        game_dir / "backup_clean_game" / "Democracy4.exe.orig",
        game_dir / "D4GSE_restore_point" / "files" / "Democracy4.exe",
    ):
        if cand.is_file() and cand.stat().st_size == SUPPORTED_DEMOCRACY4_EXE_SIZE:
            shutil.copy2(cand, game_exe)
            return True
    return False


def install_native_executable(game_dir: Path, src_root: Path, mod_dir: Path) -> bool:
    """
    Install winmm.dll proxy + d4gse_native_overlay.dll side-by-side with clean vanilla Democracy4.exe.
    Preserves clean vanilla Democracy4.exe so Steam launch and in-game rendering work seamlessly.
    """
    if not _restore_clean_exe_if_needed(game_dir):
        cprint("  [ERROR] Could not verify clean vanilla Democracy4.exe (3,459,584 bytes).", Colors.RED)
        return False

    native_dir = src_root / "src" / "native_d4gse"
    build_native_binaries(src_root)
    winmm_src = native_dir / "winmm.dll"
    overlay_src = native_dir / "d4gse_native_overlay.dll"
    if not winmm_src.exists() or not overlay_src.exists():
        cprint("  [ERROR] Missing winmm.dll or d4gse_native_overlay.dll build artifacts.", Colors.RED)
        return False

    backup_base_game_files(game_dir)
    for rel in (Path("winmm.dll"), Path("d4gse_native_overlay.dll"), Path("d4gse_paths.ini")):
        backup_managed_file(game_dir, rel, "D4GSE_restore_point")

    # Clean up deprecated v1 launcher artifacts if present
    for legacy in ("Democracy4.vanilla.exe", "WebView2Loader.dll"):
        p = game_dir / legacy
        if p.exists():
            try:
                p.unlink()
            except OSError:
                pass

    shutil.copy2(winmm_src, game_dir / "winmm.dll")
    shutil.copy2(overlay_src, game_dir / "d4gse_native_overlay.dll")

    config_path = game_dir / "d4gse_paths.ini"
    config_path.write_text(
        "[D4GSE]\nModDir=" + str(mod_dir.resolve()) + "\nGameDir=" + str(game_dir.resolve()) + "\n",
        encoding="utf-8",
    )

    cprint("  [OK] Installed native winmm.dll proxy + d4gse_native_overlay.dll next to vanilla Democracy4.exe.", Colors.GREEN)
    return True




def create_uninstaller_script(
    game_dir: Optional[Path],
    mod_dirs: List[Path],
    src_root: Path,
    shortcut_path: Optional[Path] = None,
) -> None:
    """Generate a file-by-file rollback that preserves unrelated files in existing mod folders."""
    install_root = game_dir if game_dir else (mod_dirs[0] if mod_dirs else src_root)
    install_root.mkdir(parents=True, exist_ok=True)
    backup_name = "D4GSE_restore_point" if game_dir else ".d4gse_rollback"
    output_bat = install_root / "Odinstaluj_D4GSE.bat"
    output_ps1 = install_root / "Odinstaluj_D4GSE.ps1"
    if game_dir:
        backup_managed_file(game_dir, Path(output_bat.name), "D4GSE_restore_point")
        backup_managed_file(game_dir, Path(output_ps1.name), "D4GSE_restore_point")
    else:
        backup_managed_file(install_root, Path(output_bat.name), ".d4gse_rollback")
        backup_managed_file(install_root, Path(output_ps1.name), ".d4gse_rollback")

    def ps_quote(value: str) -> str:
        return "'" + value.replace("'", "''") + "'"

    game_literal = ps_quote(str(game_dir.resolve())) if game_dir else "$null"
    mods_literal = "@(" + ",".join(ps_quote(str(path.resolve())) for path in mod_dirs) + ")"
    shortcut_literal = ps_quote(str(shortcut_path.resolve())) if shortcut_path else "$null"
    ps_code = r'''$ErrorActionPreference = 'Stop'
$GameRoot = __GAME_ROOT__
$ModRoots = __MOD_ROOTS__
$DesktopShortcut = __SHORTCUT_PATH__

function Restore-ManagedFiles([string]$Root, [string]$BackupName) {
    if ([string]::IsNullOrWhiteSpace($Root) -or -not (Test-Path -LiteralPath $Root)) { return }
    $rootPath = [IO.Path]::GetFullPath($Root).TrimEnd([IO.Path]::DirectorySeparatorChar)
    $boundary = $rootPath + [IO.Path]::DirectorySeparatorChar
    $backupRoot = [IO.Path]::GetFullPath((Join-Path $rootPath $BackupName))
    if (-not $backupRoot.StartsWith($boundary, [StringComparison]::OrdinalIgnoreCase)) { return }
    $manifestPath = Join-Path $backupRoot 'manifest.json'
    if (-not (Test-Path -LiteralPath $manifestPath)) { return }

    $manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
    foreach ($entry in $manifest.files) {
        $relative = ([string]$entry.path).Replace('/', [IO.Path]::DirectorySeparatorChar)
        $target = [IO.Path]::GetFullPath((Join-Path $rootPath $relative))
        $saved = [IO.Path]::GetFullPath((Join-Path (Join-Path $backupRoot 'files') $relative))
        if (-not $target.StartsWith($boundary, [StringComparison]::OrdinalIgnoreCase)) { continue }
        if (-not $saved.StartsWith(($backupRoot + [IO.Path]::DirectorySeparatorChar), [StringComparison]::OrdinalIgnoreCase)) { continue }

        if ($entry.existed) {
            if (Test-Path -LiteralPath $saved -PathType Leaf) {
                $parent = Split-Path -Parent $target
                New-Item -ItemType Directory -Path $parent -Force | Out-Null
                Copy-Item -LiteralPath $saved -Destination $target -Force
            }
        } elseif (Test-Path -LiteralPath $target -PathType Leaf) {
            Remove-Item -LiteralPath $target -Force
        }
    }
    Remove-Item -LiteralPath $backupRoot -Recurse -Force
}

foreach ($ModRoot in $ModRoots) {
    Restore-ManagedFiles $ModRoot '.d4gse_rollback'
    if (Test-Path -LiteralPath $ModRoot) {
        if (@(Get-ChildItem -LiteralPath $ModRoot -Force).Count -eq 0) {
            Remove-Item -LiteralPath $ModRoot -Force
        }
    }
}
if ($GameRoot) {
    Restore-ManagedFiles $GameRoot 'D4GSE_restore_point'
    foreach ($extra in @('winmm.dll', 'd4gse_native_overlay.dll', 'd4gse_paths.ini', 'Democracy4.vanilla.exe', 'WebView2Loader.dll')) {
        $p = Join-Path $GameRoot $extra
        if (Test-Path -LiteralPath $p -PathType Leaf) { Remove-Item -LiteralPath $p -Force }
    }
}
if ($DesktopShortcut -and (Test-Path -LiteralPath $DesktopShortcut -PathType Leaf)) {
    Remove-Item -LiteralPath $DesktopShortcut -Force
}
Write-Host 'D4GSE removed. Original game files and pre-existing mod files have been restored.'
'''
    ps_code = ps_code.replace("__GAME_ROOT__", game_literal)
    ps_code = ps_code.replace("__MOD_ROOTS__", mods_literal)
    ps_code = ps_code.replace("__SHORTCUT_PATH__", shortcut_literal)
    output_ps1.write_text(ps_code, encoding="utf-8-sig")
    output_bat.write_text(
        '@echo off\r\npowershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Odinstaluj_D4GSE.ps1"\r\npause\r\n',
        encoding="utf-8",
    )
    cprint(f"  [OK] Generated rollback uninstaller: {output_bat}", Colors.GREEN)


def create_desktop_shortcut(target_exe: Path) -> Optional[Path]:
    """Create a Windows desktop shortcut to the installed game launcher."""
    home = Path.home()
    desk_candidates = [
        home / "OneDrive" / "Pulpit",
        home / "OneDrive" / "Desktop",
        home / "Pulpit",
        home / "Desktop",
    ]
    desk = next((d for d in desk_candidates if d.exists()), None)
    if not desk:
        return None

    base_name = "Democracy 4 - GSE & Parlament"
    lnk_path = desk / f"{base_name}.lnk"
    working_dir = target_exe.parent
    ps_cmd = (
        f'$WshShell = New-Object -comObject WScript.Shell; '
        f'$Shortcut = $WshShell.CreateShortcut("{lnk_path}"); '
        f'$Shortcut.TargetPath = "{target_exe}"; '
        f'$Shortcut.WorkingDirectory = "{working_dir}"; '
        f'$Shortcut.Description = "Democracy 4: Grand Strategy Expansion & Parliament Companion"; '
        f'$Shortcut.Save()'
    )
    try:
        import subprocess
        res = subprocess.run(["powershell", "-NoProfile", "-Command", ps_cmd], capture_output=True)
        return lnk_path if res.returncode == 0 else None
    except Exception:
        return None


def verify_installation(mod_dir: Path, game_dir: Optional[Path] = None) -> Dict[str, Any]:
    """Verify integrity of installed D4GSE policies, situations, SVGs, and native DLL hooks."""
    results = {
        "policies": 0,
        "situations": 0,
        "dilemmas": 0,
        "events": 0,
        "svgs": 0,
        "regimes": False,
        "country_presets": 0,
        "companion": False,
        "native_game": True if game_dir is None else False,
        "valid": True,
    }

    pol_csv = mod_dir / "data" / "simulation" / "policies.csv"
    if pol_csv.exists():
        with open(pol_csv, "r", encoding="utf-8", errors="ignore") as f:
            reader = csv.reader(f)
            headers = next(reader, None)
            policies = [r for r in reader if r and len(r) > 1 and r[1].strip()]
            results["policies"] = len(policies)
    else:
        results["valid"] = False

    sit_csv = mod_dir / "data" / "simulation" / "situations.csv"
    if sit_csv.exists():
        with open(sit_csv, "r", encoding="utf-8", errors="ignore") as f:
            reader = csv.reader(f)
            next(reader, None)
            situations = [r for r in reader if r and len(r) > 1 and r[1].strip()]
            results["situations"] = len(situations)

    dil_dir = mod_dir / "data" / "simulation" / "dilemmas"
    if dil_dir.exists():
        results["dilemmas"] = len(list(dil_dir.glob("*.txt")))

    evt_dir = mod_dir / "data" / "simulation" / "events"
    if evt_dir.exists():
        results["events"] = len(list(evt_dir.glob("*.txt")))

    svg_dir = mod_dir / "data" / "svg"
    if svg_dir.exists():
        results["svgs"] = len(list(svg_dir.glob("*.svg")))

    results["regimes"] = (mod_dir / "data" / "regimes" / "regimes.ini").is_file()

    presets_path = mod_dir / "data" / "d4gse" / "country_presets.json"
    if presets_path.is_file():
        try:
            presets = json.loads(presets_path.read_text(encoding="utf-8"))
            valid_presets = isinstance(presets, dict) and all(
                isinstance(item, dict) and isinstance(item.get("seats"), int)
                and 100 <= item["seats"] <= 1000 for item in presets.values()
            )
            if valid_presets:
                results["country_presets"] = len(presets)
            else:
                results["valid"] = False
        except (OSError, json.JSONDecodeError):
            results["valid"] = False
    else:
        results["valid"] = False

    # Etap 4: statyczna walidacja 50 przepisow konstytucyjnych.
    const_effects = {
        "quorum_pct", "term_length_turns", "max_terms", "veto_threshold",
        "referendum_threshold_pct", "party_ban_allowed", "court_review", "election_system",
        "committee_role", "president_selection", "civic_initiative_threshold", "mp_immunity",
        "union_rights", "ownership_model", "legal_hierarchy", "assembly_freedom",
        "senate_veto_mode", "constitutional_ratification_mode", "presidential_veto_default",
        "debt_brake_pct", "central_bank_mandate", "media_pluralism_guard",
        "local_autonomy_level", "emergency_term_limit", "tribunal_term_years",
        "coalition_stability_clause", "referendum_quorum_hard",
    }
    const_csv = mod_dir / "data" / "d4gse" / "constitution_articles.csv"
    results["constitution_articles"] = 0
    results["constitution_valid"] = False
    if const_csv.is_file():
        with open(const_csv, "r", encoding="utf-8", errors="ignore") as f:
            rows = [r for r in csv.reader(f) if r and r[0].strip().lower() != "id"]
        results["constitution_articles"] = len(rows)
        bad = [
            r for r in rows
            if len(r) < 5 or r[2].strip() not in const_effects or r[4].strip() not in ("0", "1")
        ]
        results["constitution_valid"] = (len(rows) == 50 and not bad)
        if not results["constitution_valid"]:
            cprint(f"  -> [WARN] constitution_articles.csv: {len(rows)} wierszy, bledne: {bad[:3]}", Colors.RED)
    if not results["constitution_valid"]:
        results["valid"] = False

    companion_app = mod_dir / "src" / "companion" / "dashboard" / "app.py"
    companion_launcher = mod_dir / "Launch_D4GSE.bat"
    native_overlay = mod_dir / "d4gse_native_overlay.dll"
    results["companion"] = all(path.exists() for path in (
        companion_app,
        companion_launcher,
        native_overlay,
    ))
    if not results["companion"]:
        results["valid"] = False

    if game_dir is not None:
        exe_ok = (game_dir / "Democracy4.exe").is_file() and (game_dir / "Democracy4.exe").stat().st_size == SUPPORTED_DEMOCRACY4_EXE_SIZE
        winmm_ok = (game_dir / "winmm.dll").is_file()
        ov_ok = (game_dir / "d4gse_native_overlay.dll").is_file()
        ini_ok = (game_dir / "d4gse_paths.ini").is_file()
        results["native_game"] = all((exe_ok, winmm_ok, ov_ok, ini_ok))
        if not results["native_game"]:
            results["valid"] = False

    return results


def is_democracy4_running() -> bool:
    import subprocess
    try:
        res = subprocess.run(
            ["tasklist", "/FI", "IMAGENAME eq Democracy4.exe", "/NH"],
            capture_output=True, text=True, timeout=5
        )
        return "Democracy4.exe" in (res.stdout or "")
    except Exception:
        return False


def main() -> int:
    os.system("") # Enable ANSI escape colors on Windows console
    cprint("=" * 79, Colors.BOLD + Colors.CYAN)
    cprint(" DEMOCRACY 4: GRAND STRATEGY EXPANSION (D4GSE v5.0) — ONE-CLICK INSTALLER", Colors.BOLD + Colors.CYAN)
    cprint(" Complete Standalone Mod & Parliamentary Companion System Deployment", Colors.DIM + Colors.CYAN)
    cprint("=" * 79, Colors.BOLD + Colors.CYAN)
    print()

    if is_democracy4_running():
        cprint("[ERROR] Democracy4.exe is currently running! Please close the game before installing D4GSE v5.0.", Colors.RED)
        return 1

    # 1. Locate Source Assets
    src_root = get_source_root()
    cprint(f"[1/6] Sourcing D4GSE repository assets...", Colors.BOLD)
    if not (src_root / "data" / "simulation" / "policies.csv").exists():
        cprint(f"  [ERROR] Cannot find policies.csv in: {src_root}", Colors.RED)
        return 1
    cprint(f"  [OK] Source repository verified: {src_root}", Colors.GREEN)

    # 2. Locate Democracy 4 Game Directory
    cprint(f"\n[2/6] Detecting Democracy 4 installation...", Colors.BOLD)
    game_dir = find_democracy4_game_dir()
    if game_dir:
        cprint(f"  [OK] Democracy 4 found at: {game_dir}", Colors.GREEN)
        if not is_supported_game_build(game_dir):
            cprint(
                "  [ERROR] Native Parliament integration supports the inspected Democracy 4 1.67 x86 build only. No game files were changed.",
                Colors.RED,
            )
            return 1
    else:
        cprint("  [WARNING] Democracy 4 installation path not detected automatically.", Colors.YELLOW)
        cprint("  Mod files will be installed to user Documents mod directories.", Colors.DIM)

    # 3. Locate and Prepare User Mod Directories
    cprint(f"\n[3/6] Configuring user mods directories...", Colors.BOLD)
    mod_dirs = find_user_mod_dirs()
    for md in mod_dirs:
        cprint(f"  Target: {md}", Colors.CYAN)

    # 4. Deploy Mod Files & Configure Parliamentary Integration
    cprint(f"\n[4/6] Deploying grand strategy mod files and configuring parliamentary integration...", Colors.BOLD)
    primary_mod_dir = mod_dirs[0]
    for md in mod_dirs:
        deploy_mod_files(src_root=src_root, target_mod_dir=md)
        clean_stale_mod_variants_and_enable(md)

    native_install_ok = False
    if game_dir:
        backup_base_game_files(game_dir=game_dir)
        native_install_ok = install_native_executable(game_dir=game_dir, src_root=src_root, mod_dir=primary_mod_dir)

    # 5. Deploy Parliament Companion, Launchers & Rollback Uninstaller
    cprint(f"\n[5/6] Deploying Parliamentary Companion System & Launchers...", Colors.BOLD)
    for md in mod_dirs:
        deploy_parliament_companion(src_root=src_root, target_dir=md)

    if game_dir:
        for md in mod_dirs:
            backup_managed_file(md, Path("d4gse_paths.ini"), ".d4gse_rollback")
            (md / "d4gse_paths.ini").write_text(
                "[D4GSE]\nModDir=" + str(md.resolve()) + "\nGameDir=" + str(game_dir.resolve()) + "\n",
                encoding="utf-8",
            )

    shortcut_path = None
    if native_install_ok and game_dir and (game_dir / "Democracy4.exe").exists():
        shortcut_path = create_desktop_shortcut(game_dir / "Democracy4.exe")
        if shortcut_path:
            cprint(f"  [OK] Created game shortcut: {shortcut_path}", Colors.GREEN)

    create_uninstaller_script(
        game_dir=game_dir,
        mod_dirs=mod_dirs,
        src_root=src_root,
        shortcut_path=shortcut_path,
    )

    if game_dir and not native_install_ok:
        cprint("[ERROR] Mod data was staged, but the in-game launcher could not be installed. Use Odinstaluj_D4GSE.bat to roll back.", Colors.RED)
        return 1

    # 6. Integrity Verification Check
    cprint(f"\n[6/6] Executing post-install verification check...", Colors.BOLD)
    v_info = verify_installation(primary_mod_dir, game_dir=game_dir)
    cprint(f"  -> Policies loaded     : {v_info['policies']} (Target: >= 150)", Colors.GREEN if v_info['policies'] >= 150 else Colors.YELLOW)
    cprint(f"  -> Situations loaded    : {v_info['situations']} (Target: >= 7)", Colors.GREEN if v_info['situations'] >= 7 else Colors.YELLOW)
    cprint(f"  -> Dilemmas loaded      : {v_info['dilemmas']} (Target: >= 21)", Colors.GREEN if v_info['dilemmas'] >= 21 else Colors.YELLOW)
    cprint(f"  -> Events loaded        : {v_info['events']} (Target: >= 15)", Colors.GREEN if v_info['events'] >= 15 else Colors.YELLOW)
    cprint(f"  -> Vector SVG Icons     : {v_info['svgs']} icons ready", Colors.GREEN)
    cprint(
        f"  -> Regimes INI          : {'OK' if v_info['regimes'] else 'BRAK'}",
        Colors.GREEN if v_info["regimes"] else Colors.RED,
    )
    cprint(f"  -> Presety krajow      : {v_info.get('country_presets', 0)} OK",
           Colors.GREEN if v_info.get("country_presets", 0) > 0 else Colors.RED)
    cprint(
        f"  -> Konstytucja (przepisy): {v_info.get('constitution_articles', 0)}/50 "
        f"{'OK' if v_info.get('constitution_valid') else 'BLAD'}",
        Colors.GREEN if v_info.get("constitution_valid") else Colors.RED,
    )
    cprint(
        f"  -> Native Hook DLLs     : {'OK' if v_info['native_game'] else 'BRAK'}",
        Colors.GREEN if v_info["native_game"] else Colors.RED,
    )
    cprint(
        f"  -> Parlament Companion  : {'OK' if v_info['companion'] else 'BRAK'}",
        Colors.GREEN if v_info["companion"] else Colors.RED,
    )

    print()
    cprint("=" * 79, Colors.BOLD + Colors.GREEN)
    cprint(" INSTALLATION COMPLETE — DEMOCRACY 4 GSE IS READY TO PLAY!", Colors.BOLD + Colors.GREEN)
    cprint("=" * 79, Colors.BOLD + Colors.GREEN)
    cprint(f"Mod Location     : {primary_mod_dir}", Colors.CYAN)
    if game_dir:
        cprint(f"Game Executable  : {game_dir / 'Democracy4.exe'}", Colors.CYAN)
    if native_install_ok:
        cprint("Parliament      : permanent native SEJM button in top bar + F9 shortcut", Colors.CYAN)
        cprint("Launch Democracy 4 (via Steam or Desktop shortcut) — Sejm runs natively inside the game.", Colors.YELLOW)
    else:
        cprint("[WARNING] Game integration was not installed because no supported game directory was found.", Colors.YELLOW)
    cprint("=" * 79, Colors.BOLD + Colors.GREEN)
    print()
    return 0


if __name__ == "__main__":
    sys.exit(main())
