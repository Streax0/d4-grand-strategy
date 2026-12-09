# -*- coding: utf-8 -*-
"""build_tier_policies_csv.py — emisja polityk tierowych K2/K3 do CSV gry.

Wejscie: data/d4gse/policies_{ogolne,regionalne,krajowe}.json
Wyjscie (tylko z --apply):
  - data/simulation/policies.csv        — wiersze polityk (idempotentne)
  - translations/English/policies.csv   — name + description
  - translations/Polish/policies.csv    — name_pl + description_pl (tworzy)
  - data/simulation/sliders.csv         — 6 sliderow ze swiata (R1/K4)
  - data/d4gse/prereqs_d4gse.txt        — klucze _prereq_tag_*/_prereq_country_*
                                        do merge'u w prereqs.txt GRY (kappi)
  - data/d4gse/policies_tiers_emitted.json — manifest idempotencji

Domyslnie --dry-run: tylko raport, zero zapisu.
Uzycie: python tools/build_tier_policies_csv.py [--apply]
"""
from __future__ import annotations

import argparse
import csv
import io
import json
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
D4 = REPO / "data" / "d4gse"
TIER_FILES = ["policies_ogolne.json", "policies_regionalne.json",
              "policies_krajowe.json"]
POLICIES_CSV = REPO / "data" / "simulation" / "policies.csv"
SLIDERS_CSV = REPO / "data" / "simulation" / "sliders.csv"
EN_TRANS = REPO / "translations" / "English" / "policies.csv"
PL_TRANS = REPO / "translations" / "Polish" / "policies.csv"
PREREQS_OUT = D4 / "prereqs_d4gse.txt"
MANIFEST = D4 / "policies_tiers_emitted.json"
GAME_PREREQS = Path(r"C:\Program Files (x86)\Steam\steamapps\common"
                    r"\Democracy 4\data\simulation\prereqs.txt")

# Kanoniczne nazwy sliderow jak w world mod (3569286199) — w tym
# "energynetwork " z trailing space; polityki emituja te same nazwy.
SLIDER_CANON = {"energynetwork": "energynetwork "}
GAME_SLIDERS = {"default", "tax"}
# (name, type, wartosc) — wiersze 1:1 z world/data/simulation/sliders.csv
SLIDER_DEFS = [
    ("extrahealthinsur", "DISCRETE", "0"),
    ("refugeecamps", "DISCRETE", "6"),
    ("sexedu", "DISCRETE", "7"),
    ("age", "DISCRETE", "7"),
    ("energynetwork ", "DISCRETE", "7"),
    ("widowpension", "DISCRETE", "6"),
]


def load_tiers() -> list[dict]:
    policies = []
    for name in TIER_FILES:
        doc = json.loads((D4 / name).read_text(encoding="utf-8"))
        policies.extend(doc["policies"])
    return policies


def canon_slider(slider: str) -> str:
    s = slider.strip()
    return SLIDER_CANON.get(s.lower(), s)


def policy_row(p: dict) -> list[str]:
    prereq = p["prereqs"][0] if p.get("prereqs") else ""
    row = [
        "#", p["id"], canon_slider(p["slider"]), p.get("flags", ""),
        p.get("opposites", ""), str(p["introduce"]), str(p["cancel"]),
        str(p["raise"]), str(p["lower"]), p["department"], prereq,
        str(p["mincost"]), str(p["maxcost"]), p["costfunction"],
        p.get("cost_multiplier", ""), str(p["implementation"]),
        str(p["minincome"]), str(p["maxincome"]),
        p.get("incomefunction", ""), p.get("incomemultiplier", ""), "",
        "#Effects",
    ]
    for e in p["effects"]:
        eff = f"{e['target']},{e['equation']}"
        if e.get("turns"):
            eff += f",{e['turns']}"
        row.append(eff)
    return row


def trans_row(p: dict, pl: bool) -> list[str]:
    if pl:
        return ["#", p["id"], p["name_pl"], p["description_pl"]]
    return ["#", p["id"], p["name"], p["description"]]


def read_rows(path: Path) -> list[list[str]]:
    if not path.is_file():
        return []
    rows = []
    for line in path.read_text(encoding="utf-8",
                               errors="replace").splitlines():
        if not line.strip():
            continue
        rows.append(next(csv.reader(io.StringIO(line))))
    return rows


def row_id(row: list[str]) -> str:
    return row[1].strip() if len(row) > 1 else ""


def write_csv(path: Path, rows: list[list[str]]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    buf = io.StringIO()
    w = csv.writer(buf, lineterminator="\n")
    w.writerows(rows)
    path.write_text(buf.getvalue(), encoding="utf-8")


def merge_file(path: Path, new_rows: list[list[str]],
               old_ids: set[str], dry: bool) -> tuple[int, int, list[str]]:
    """Usun wiersze ze starego manifestu, dopisz new_rows.
    Zwraca (usuniete, dodane, bledy)."""
    existing = read_rows(path)
    kept, removed, errors = [], 0, []
    seen_new = set()
    for row in existing:
        rid = row_id(row)
        if rid in old_ids:
            removed += 1
            continue
        if rid in {r[1] for r in new_rows}:
            errors.append(f"{path.name}: kolizja z istniejacym wierszem {rid}")
        kept.append(row)
    for r in new_rows:
        rid = row_id(r)
        if rid in seen_new:
            errors.append(f"{path.name}: duplikat w emisji {rid}")
        seen_new.add(rid)
    out = kept + new_rows
    if not dry and not errors:
        write_csv(path, out)
    return removed, len(new_rows), errors


def merge_sliders(dry: bool) -> tuple[int, list[str]]:
    existing = read_rows(SLIDERS_CSV)
    have = {row_id(r).strip().lower() for r in existing}
    added, rows = 0, list(existing)
    for name, typ, val in SLIDER_DEFS:
        if name.strip().lower() in have:
            continue
        rows.append(["#", name, typ, val, ""])
        added += 1
    if not dry and added:
        write_csv(SLIDERS_CSV, rows)
    return added, []


def tier_prereqs(policies: list[dict]) -> list[str]:
    keys = set()
    for p in policies:
        for pr in p.get("prereqs", []):
            keys.add(pr)
    game_keys = set()
    if GAME_PREREQS.is_file():
        import re
        for m in re.finditer(r"(_prereq_[A-Za-z0-9_]+)",
                             GAME_PREREQS.read_text(encoding="utf-8",
                                                    errors="replace")):
            game_keys.add(m.group(1))
    return sorted(k for k in keys
                  if k not in game_keys and k.startswith("_prereq_"))


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--apply", action="store_true",
                    help="zapisz zmiany (domyslnie dry-run)")
    args = ap.parse_args()
    dry = not args.apply

    policies = load_tiers()
    old = {}
    if MANIFEST.is_file():
        old = json.loads(MANIFEST.read_text(encoding="utf-8")).get("files", {})

    plan = {
        "policies.csv": [policy_row(p) for p in policies],
        "en": [trans_row(p, False) for p in policies],
        "pl": [trans_row(p, True) for p in policies],
    }
    errors: list[str] = []
    removed_total = added_total = 0

    for path, key, rows in [
        (POLICIES_CSV, "data/simulation/policies.csv", plan["policies.csv"]),
        (EN_TRANS, "translations/English/policies.csv", plan["en"]),
        (PL_TRANS, "translations/Polish/policies.csv", plan["pl"]),
    ]:
        old_ids = set(old.get(key, []))
        rem, add, errs = merge_file(path, rows, old_ids, dry)
        removed_total += rem
        added_total += add
        errors += errs
        print(f"{'DRY ' if dry else ''}{key}: -{rem} +{add}")

    n_sl, errs = merge_sliders(dry)
    errors += errs
    print(f"{'DRY ' if dry else ''}data/simulation/sliders.csv: +{n_sl}")

    prereqs = tier_prereqs(policies)
    pre_text = ("# D4GSE tier prereq keys — merge do "
                "data/simulation/prereqs.txt gry (installer v2).\n"
                + "\n".join(prereqs) + "\n")
    if dry:
        print(f"DRY data/d4gse/prereqs_d4gse.txt: {len(prereqs)} kluczy")
    else:
        PREREQS_OUT.write_text(pre_text, encoding="utf-8")
        print(f"data/d4gse/prereqs_d4gse.txt: {len(prereqs)} kluczy")

    if errors:
        for e in errors:
            print(f"ERROR: {e}", file=sys.stderr)
        return 1

    if not dry:
        manifest = {"schema_version": 1, "files": {
            "data/simulation/policies.csv":
                [p["id"] for p in policies],
            "translations/English/policies.csv":
                [p["id"] for p in policies],
            "translations/Polish/policies.csv":
                [p["id"] for p in policies],
        }}
        MANIFEST.write_text(json.dumps(manifest, ensure_ascii=False,
                                       indent=1) + "\n",
                            encoding="utf-8")
        json.loads(MANIFEST.read_text(encoding="utf-8"))
    print(f"{'DRY-RUN' if dry else 'APPLIED'}: {len(policies)} polityk, "
          f"-{removed_total} +{added_total} wierszy")
    return 0


if __name__ == "__main__":
    sys.exit(main())
