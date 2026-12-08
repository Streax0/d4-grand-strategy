#!/usr/bin/env python3
"""DANE-NAT deploy: merge natywnych wartosci moda do katalogu gry.

REKREACJA po stracie plikow (OneDrive loss); zachowanie odtworzone z
wdrozonego stanu gry i naglowka data/d4gse/campaign_focus_effects.txt
("Deployed by tools/apply_native_data.py").

Co robi:
  1. simconfig (merge KLUCZOWY — simconfig nie ma loadera z katalogu moda,
     facts.md #21): kazdy klucz z data/d4gse/simconfig_d4gse.ini jest
     wpisywany do <game>/data/simconfig.txt jako
         KEY = value ;D4GSE:KEY
     (trailing marker nazwa klucz). Zasada z naglowka ini: TYLKO istniejace
     klucze — klucz, ktorego nie ma w simconfig.txt gry, jest bledem (rc=1),
     nie dopisujemy nowych. Idempotencja: linia z markerem jest aktualizowana
     in place, drugi przebieg = 0 zmian.
  2. <game>/data/d4gse/* — pelne kopie plikow z data/d4gse moda (katalog
     wlasny moda; vanilla go nie ma, wiec nie nadpisuje danych gry poza
     simconfig.txt). Wyjatek: civic_initiatives.json — dane P2, deploy
     po merge C++ (dopisz do DEPLOY_SKIP przy deploju P2).

Bezpieczenstwo:
  - Backups z znacznikiem czasu: <game>/data/d4gse_native_backups/<ts>/
    (kopia kazdego nadpisanego pliku + manifest.json z sha256 przed/po).
  - --dry-run: plan bez zapisu; report rc=1 gdy verify planu failuje.
  - --revert: odtwarza z najnowszego (lub --to <ts>) backupu; pliki, ktorych
    w backupie nie bylo (nowo utworzone), sa usuwane. Tez rozumie --dry-run.
  - Verify po kazdym zapisie; jakikolwiek mismatch = rc=1.

Uzycie (z roota repo):
  python tools/apply_native_data.py --dry-run
  python tools/apply_native_data.py
  python tools/apply_native_data.py --revert --dry-run
  python tools/apply_native_data.py --revert
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import shutil
import sys
import time
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
DEFAULT_GAME_DIR = Path(r"C:\Program Files (x86)\Steam"
                        r"\steamapps\common\Democracy 4")
MOD_DATA = REPO_ROOT / "data" / "d4gse"
SIMCONFIG_INI = MOD_DATA / "simconfig_d4gse.ini"
MARKER_RE = re.compile(r"^(?P<indent>\s*)(?P<key>[A-Za-z0-9_]+)\s*=\s*"
                       r"(?P<val>[^;]*?)\s*;\s*D4GSE:(?P=key)[A-Za-z0-9_]*\s*$")
VANILLA_RE = re.compile(r"^(?P<indent>\s*)(?P<key>[A-Za-z0-9_]+)\s*=\s*"
                        r"(?P<rest>.*)$")
BACKUP_ROOT_NAME = "d4gse_native_backups"
# Pliki data/d4gse nieprzeznaczone do full-copy deployu:
# civic_initiatives.json = dane P2 (deploy po merge C++).
DEPLOY_SKIP = {"civic_initiatives.json"}


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fh:
        for chunk in iter(lambda: fh.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def read_text_keep_eol(path: Path) -> tuple[str, str]:
    """Tekst + wykryty koniec linii ('\\r\\n' lub '\\n'); dekodowanie UTF-8
    z fallbackiem latin-1 (round-trip bajtow dla starych plikow gry)."""
    raw = path.read_bytes()
    try:
        text = raw.decode("utf-8")
        enc = "utf-8"
    except UnicodeDecodeError:
        text = raw.decode("latin-1")
        enc = "latin-1"
    eol = "\r\n" if "\r\n" in text else "\n"
    return text, eol


def write_text_keep_eol(path: Path, text: str, eol: str) -> None:
    path.write_bytes(text.replace("\r\n", "\n").replace("\n", eol)
                     .encode("utf-8", errors="surrogateescape"))


def parse_ini_keys(ini_path: Path) -> dict[str, str]:
    """KEY -> value (czesc przed ';'); sekcje ignorowane (jeden [config])."""
    out: dict[str, str] = {}
    for line in ini_path.read_text(encoding="utf-8").splitlines():
        s = line.strip()
        if not s or s.startswith(";") or s.startswith("["):
            continue
        m = VANILLA_RE.match(s)
        if m:
            out[m.group("key")] = m.group("rest").split(";", 1)[0].strip()
    return out


def plan_simconfig_merge(game_dir: Path) -> dict:
    """Plan merge'u simconfig: lista (akcja, key, value, line_no)."""
    game_cfg = game_dir / "data" / "simconfig.txt"
    if not game_cfg.is_file():
        return {"error": f"missing {game_cfg}", "changes": []}
    text, eol = read_text_keep_eol(game_cfg)
    lines = text.split(eol)
    keys = parse_ini_keys(SIMCONFIG_INI)
    changes: list[dict] = []
    for key, value in keys.items():
        marker_hits = [i for i, ln in enumerate(lines)
                       if MARKER_RE.match(ln) and
                       MARKER_RE.match(ln).group("key") == key]
        if len(marker_hits) > 1:
            changes.append({"action": "error", "key": key,
                            "detail": f"{len(marker_hits)} marker lines"})
            continue
        if marker_hits:
            i = marker_hits[0]
            m = MARKER_RE.match(lines[i])
            if m.group("val").strip() == value:
                changes.append({"action": "same", "key": key, "line": i + 1})
            else:
                changes.append({"action": "update", "key": key, "line": i + 1,
                                "before": m.group("val").strip(),
                                "after": value, "line_no": i})
            continue
        vanilla_hits = [i for i, ln in enumerate(lines)
                        if VANILLA_RE.match(ln) and
                        VANILLA_RE.match(ln).group("key") == key]
        if not vanilla_hits:
            # existing keys ONLY (naglowek simconfig_d4gse.ini / audit 9.4)
            changes.append({"action": "error", "key": key,
                            "detail": "key not present in game simconfig.txt"})
            continue
        changes.append({"action": "replace", "key": key,
                        "line": vanilla_hits[0] + 1,
                        "line_no": vanilla_hits[0], "after": value})
    return {"error": None, "changes": changes, "eol": eol}


def apply_simconfig_merge(game_dir: Path, plan: dict) -> bool:
    if plan.get("error"):
        return False
    game_cfg = game_dir / "data" / "simconfig.txt"
    lines = read_text_keep_eol(game_cfg)[0].split(plan["eol"])
    changed = False
    for ch in plan["changes"]:
        if ch["action"] == "update":
            m = MARKER_RE.match(lines[ch["line_no"]])
            lines[ch["line_no"]] = (f"{m.group('indent')}{ch['key']} = "
                                    f"{ch['after']} ;D4GSE:{ch['key']}")
            changed = True
        elif ch["action"] == "replace":
            m = VANILLA_RE.match(lines[ch["line_no"]])
            lines[ch["line_no"]] = (f"{m.group('indent')}{ch['key']} = "
                                    f"{ch['after']} ;D4GSE:{ch['key']}")
            changed = True
    if changed:
        write_text_keep_eol(game_cfg, plan["eol"].join(lines), plan["eol"])
    return changed


def verify_simconfig(game_dir: Path) -> list[str]:
    game_cfg = game_dir / "data" / "simconfig.txt"
    if not game_cfg.is_file():
        return [f"missing {game_cfg}"]
    text, _ = read_text_keep_eol(game_cfg)
    lines = text.splitlines()
    problems: list[str] = []
    for key, value in parse_ini_keys(SIMCONFIG_INI).items():
        hits = [ln for ln in lines
                if MARKER_RE.match(ln) and MARKER_RE.match(ln).group("key") == key]
        if len(hits) != 1:
            problems.append(f"{key}: {len(hits)} marker lines, expected 1")
        elif hits[0].split("=", 1)[1].split(";", 1)[0].strip() != value:
            problems.append(f"{key}: value mismatch ({hits[0]!r})")
    return problems


def copyable_files() -> list[Path]:
    return sorted(p for p in MOD_DATA.iterdir()
                  if p.is_file() and p.name not in DEPLOY_SKIP)


def plan_copies(game_dir: Path) -> list[dict]:
    dst_root = game_dir / "data" / "d4gse"
    plan = []
    for src in copyable_files():
        dst = dst_root / src.name
        action = "same"
        if not dst.is_file():
            action = "add"
        elif sha256_file(dst) != sha256_file(src):
            action = "update"
        plan.append({"action": action, "name": src.name,
                     "src": str(src), "dst": str(dst)})
    return plan


def make_backup(game_dir: Path) -> Path:
    ts = time.strftime("%Y%m%d-%H%M%S")
    bdir = game_dir / "data" / BACKUP_ROOT_NAME / ts
    bdir.mkdir(parents=True, exist_ok=True)
    return bdir


def backup_file(bdir: Path, src: Path, created: bool) -> None:
    if created:
        return  # nowo utworzone: revert = usuniecie, kopia niepotrzebna
    shutil.copy2(src, bdir / src.name)


def write_manifest(bdir: Path, entries: list[dict]) -> None:
    (bdir / "manifest.json").write_text(
        json.dumps({"created": bdir.name, "files": entries},
                   ensure_ascii=False, indent=2), encoding="utf-8")


def run_apply(game_dir: Path, dry_run: bool) -> int:
    print(f"[apply_native_data] game_dir={game_dir} dry_run={dry_run}")
    splan = plan_simconfig_merge(game_dir)
    cplan = plan_copies(game_dir)
    errors = [c for c in splan["changes"] if c["action"] == "error"]
    for c in splan["changes"]:
        mark = "!" if c["action"] == "error" else ("." if c["action"] == "same" else "+")
        detail = c.get("detail") or (f"{c.get('before', '-')} -> {c['after']}"
                                     if c["action"] in ("update", "replace") else "")
        print(f"  {mark} simconfig {c['key']}: {c['action']} {detail}")
    for c in cplan:
        print(f"  {'.' if c['action'] == 'same' else '+'} d4gse/{c['name']}: {c['action']}")
    if errors or splan.get("error"):
        for e in errors:
            print(f"  ERROR {e['key']}: {e.get('detail')}", file=sys.stderr)
        print("verify FAIL (plan) -> rc=1", file=sys.stderr)
        return 1
    pending = [c for c in splan["changes"] if c["action"] in ("update", "replace")] \
        + [c for c in cplan if c["action"] in ("add", "update")]
    if not pending:
        print("nothing to do (idempotent)")
        return run_verify(game_dir)
    if dry_run:
        print("dry-run: no writes")
        return 0
    bdir = make_backup(game_dir)
    dst_root = game_dir / "data" / "d4gse"
    dst_root.mkdir(parents=True, exist_ok=True)
    manifest: list[dict] = []
    simcfg = game_dir / "data" / "simconfig.txt"
    if any(c["action"] in ("update", "replace") for c in splan["changes"]):
        backup_file(bdir, simcfg, created=False)
        manifest.append({"file": "data/simconfig.txt",
                         "before_sha256": sha256_file(simcfg)})
        apply_simconfig_merge(game_dir, splan)
        manifest[-1]["after_sha256"] = sha256_file(simcfg)
    for c in cplan:
        if c["action"] not in ("add", "update"):
            continue
        dst = Path(c["dst"])
        backup_file(bdir, dst, created=c["action"] == "add")
        manifest.append({"file": f"data/d4gse/{c['name']}",
                         "created": c["action"] == "add",
                         "before_sha256": sha256_file(dst) if dst.is_file() else None})
        shutil.copy2(Path(c["src"]), dst)
        manifest[-1]["after_sha256"] = sha256_file(dst)
    write_manifest(bdir, manifest)
    print(f"backup: {bdir}")
    return run_verify(game_dir)


def run_verify(game_dir: Path) -> int:
    problems = verify_simconfig(game_dir)
    cplan = plan_copies(game_dir)
    problems += [f"d4gse/{c['name']}: differs from mod"
                 for c in cplan if c["action"] in ("add", "update")]
    if problems:
        for p in problems:
            print(f"verify FAIL: {p}", file=sys.stderr)
        return 1
    print("verify OK")
    return 0


def find_backup_dir(game_dir: Path, ts: str | None) -> Path | None:
    root = game_dir / "data" / BACKUP_ROOT_NAME
    if not root.is_dir():
        return None
    if ts:
        return root / ts if (root / ts / "manifest.json").is_file() else None
    cands = sorted(d for d in root.iterdir()
                   if d.is_dir() and (d / "manifest.json").is_file())
    return cands[-1] if cands else None


def run_revert(game_dir: Path, ts: str | None, dry_run: bool) -> int:
    bdir = find_backup_dir(game_dir, ts)
    if not bdir:
        print(f"no backup found{f' for {ts}' if ts else ''}", file=sys.stderr)
        return 1
    manifest = json.loads((bdir / "manifest.json").read_text(encoding="utf-8"))
    print(f"[revert] backup={bdir} dry_run={dry_run}")
    for entry in manifest["files"]:
        target = game_dir / entry["file"]
        if entry.get("created"):
            print(f"  - delete {entry['file']}")
            if not dry_run and target.is_file():
                target.unlink()
        else:
            src = bdir / target.name
            print(f"  - restore {entry['file']} from {src.name}")
            if not dry_run and src.is_file():
                shutil.copy2(src, target)
    if dry_run:
        print("dry-run: no writes")
        return 0
    problems: list[str] = []
    for entry in manifest["files"]:
        target = game_dir / entry["file"]
        if entry.get("created"):
            if target.is_file():
                problems.append(f"{entry['file']}: still present after revert")
        elif not target.is_file():
            problems.append(f"{entry['file']}: missing after revert")
        elif sha256_file(target) != entry.get("before_sha256"):
            problems.append(f"{entry['file']}: sha256 mismatch after revert")
    if problems:
        for p in problems:
            print(f"revert FAIL: {p}", file=sys.stderr)
        return 1
    print("revert OK (stan sprzed deployu odtworzony)")
    return 0


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--game-dir", default=str(DEFAULT_GAME_DIR))
    ap.add_argument("--mod-dir", default=str(REPO_ROOT))
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--verify-only", action="store_true")
    ap.add_argument("--revert", action="store_true")
    ap.add_argument("--to", default=None, help="revert: timestamp backupu")
    args = ap.parse_args(argv)
    global MOD_DATA, SIMCONFIG_INI
    MOD_DATA = Path(args.mod_dir) / "data" / "d4gse"
    SIMCONFIG_INI = MOD_DATA / "simconfig_d4gse.ini"
    game_dir = Path(args.game_dir)
    if not SIMCONFIG_INI.is_file():
        print(f"missing {SIMCONFIG_INI}", file=sys.stderr)
        return 1
    if args.verify_only:
        return run_verify(game_dir)
    if args.revert:
        return run_revert(game_dir, args.to, args.dry_run)
    return run_apply(game_dir, args.dry_run)


if __name__ == "__main__":
    sys.exit(main())
