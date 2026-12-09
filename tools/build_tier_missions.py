#!/usr/bin/env python3
"""K4 H5-A: generuje misje d4gse_contemporary_<cc> per kanoniczny kraj
oraz wstrzykuje flagi _prereq_tag_*/_prereq_country_* do istniejacych
misji modowych (data/missions/<kraj>/<kraj>.txt).

Wejscie:
  data/d4gse/country_presets.json   — kanoniczni krajowie + tagi
  data/d4gse/prereqs_d4gse.txt      — zarejestrowane klucze prereq (19)
  data/missions/d4gse_contemporary/d4gse_contemporary.txt — misja bazowa

Wyjscie:
  data/missions/d4gse_contemporary_<cc>/d4gse_contemporary_<cc>.txt (NOWE)
  data/missions/<kraj>/<kraj>.txt — dopis flag w [policies] (idempotentne)

Semantyka flag: _prereq_tag_<bloc>=1 dla kazdego tagu bloku kraju, ktory
ma zarejestrowany klucz; _prereq_country_<cc>=1 tylko dla krajow z
politykami krajowymi (klucz w prereqs_d4gse.txt). Flagi laduja na koncu
sekcji [policies] (przed [options]) — tak jak vanilla _prereq_*.

Uzycie: python tools/build_tier_missions.py [--apply]
Domyslnie --dry-run (tylko raport)."""

from __future__ import annotations

import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MISSIONS = ROOT / "data" / "missions"
BASE_MISSION = MISSIONS / "d4gse_contemporary" / "d4gse_contemporary.txt"
PRESETS = ROOT / "data" / "d4gse" / "country_presets.json"
PREREQS = ROOT / "data" / "d4gse" / "prereqs_d4gse.txt"

# Alias z canonical_country_id (d4gse_world.hpp) — zminimalizowany podzbior
# potrzebny do mapowania nazw katalogow misji na klucze kanoniczne.
ALIASES = {
    "polska": "poland", "chiny": "china", "niemcy": "germany",
    "united_kingdom": "uk", "britain": "uk", "great_britain": "uk",
    "united_states": "usa", "stany_zjednoczone": "usa", "francja": "france",
    "wlochy": "italy", "hiszpania": "spain", "japonia": "japan",
    "korea": "southkorea", "south_korea": "southkorea", "kanada": "canada",
    "czechia": "czechy", "czech_republic": "czechy", "sweden": "szwecja",
    "norway": "norwegia", "finland": "finlandia", "ukraine": "ukraina",
    "turkey": "turcja", "egypt": "egipt", "south_africa": "rpa",
    "india": "indie", "indonesia": "indonezja", "mexico": "meksyk",
    "brazil": "brazylia", "argentina": "argentyna",
    "slowacja": "slovakia", "slovak_republic": "slovakia",
    "hungary": "wegry", "romania": "rumunia", "croatia": "chorwacja",
    "lithuania": "litwa", "latvia": "lotwa", "ireland": "irlandia",
    "israel": "izrael", "denmark": "dania", "netherlands": "holandia",
    "belgium": "belgia", "switzerland": "szwajcaria",
    "portugal": "portugalia", "greece": "grecja",
}

GUID_START = -131  # vanilla 1-10, mod -94..-130, base contemporary 1001


def canon(raw: str) -> str:
    r = raw.strip().lower()
    return ALIASES.get(r, r)


def load_prereq_keys() -> set[str]:
    keys = set()
    for line in PREREQS.read_text(encoding="utf-8").splitlines():
        s = line.strip()
        if not s or s.startswith("#") or s.startswith("["):
            continue
        if "=" in s:
            keys.add(s.split("=", 1)[1].strip())
        elif s.startswith("_"):
            keys.add(s)
    return keys


def flags_for(country: str, tags: list[str], keys: set[str]) -> list[str]:
    out = []
    for t in tags:
        k = f"_prereq_tag_{t}"
        if k in keys:
            out.append(f"{k} = 1")
    ck = f"_prereq_country_{country}"
    if ck in keys:
        out.append(f"{ck} = 1")
    return out


def inject_flags(text: str, flags: list[str]) -> tuple[str, int]:
    """Dopis flag na koncu [policies] (przed [options]). Idempotentne:
    pomija klucze juz obecne; zwraca (nowy_tekst, liczba_dopisanych)."""
    if not flags:
        return text, 0
    present = {ln.split("=")[0].strip() for ln in text.splitlines() if "=" in ln}
    missing = [f for f in flags if f.split("=")[0].strip() not in present]
    if not missing:
        return text, 0
    lines = text.splitlines()
    idx = next((i for i, ln in enumerate(lines) if ln.strip() == "[options]"), len(lines))
    lines[idx:idx] = missing
    return "\n".join(lines) + "\n", len(missing)


def main() -> int:
    apply = "--apply" in sys.argv
    presets = json.loads(PRESETS.read_text(encoding="utf-8"))
    canonical = sorted(k for k, v in presets.items() if v.get("tags"))
    keys = load_prereq_keys()
    base = BASE_MISSION.read_text(encoding="utf-8")

    created, injected = [], []
    for i, cc in enumerate(canonical):
        flags = flags_for(cc, presets[cc].get("tags", []), keys)
        # 1) nowa misja d4gse_contemporary_<cc>
        mname = f"d4gse_contemporary_{cc}"
        txt = base.replace("name = d4gse_contemporary\n",
                           f"name = {mname}\n", 1)
        txt = txt.replace("GUID = 1001", f"GUID = {GUID_START - i}", 1)
        txt, _ = inject_flags(txt, flags)
        out = MISSIONS / mname / f"{mname}.txt"
        if apply:
            out.parent.mkdir(parents=True, exist_ok=True)
            out.write_text(txt, encoding="utf-8")
            #tlumaczenia misji (missions browser czyta je po `name`)
            for lang, gui in (("English", f"Contemporary {cc} (D4GSE)"),
                              ("Polish", f"Wspolczesne {cc} (D4GSE)")):
                tdir = ROOT / "translations" / lang / "missions"
                tfile = tdir / f"{mname}.txt"
                if tfile.is_file():
                    continue
                base_tr = (ROOT / "translations" / lang / "missions" /
                           "d4gse_contemporary.txt")
                if not base_tr.is_file():
                    continue
                tr = base_tr.read_text(encoding="utf-8")
                tr = tr.replace("name = d4gse_contemporary",
                                f"name = {mname}", 1)
                tr = tr.replace('guiname = "Contemporary Superpower (D4GSE)"',
                                f'guiname = "{gui}"', 1)
                tr = tr.replace('guiname = "Supermocarstwo 2026 (D4GSE)"',
                                f'guiname = "{gui}"', 1)
                tdir.mkdir(parents=True, exist_ok=True)
                tfile.write_text(tr, encoding="utf-8")
        created.append((mname, len(flags), out))

    # 2) inject do istniejacych misji modowych (catalog pod canonical_country_id)
    for d in sorted(MISSIONS.iterdir()):
        if not d.is_dir() or d.name.startswith("d4gse_contemporary"):
            continue
        f = d / f"{d.name}.txt"
        if not f.is_file():
            continue
        cc = canon(d.name)
        if cc not in canonical:
            continue
        flags = flags_for(cc, presets[cc].get("tags", []), keys)
        txt = f.read_text(encoding="utf-8")
        new_txt, n = inject_flags(txt, flags)
        if n:
            injected.append((d.name, n, f))
            if apply:
                f.write_text(new_txt, encoding="utf-8")

    mode = "APPLY" if apply else "DRY-RUN"
    print(f"[{mode}] canonical countries: {len(canonical)}, prereq keys: {len(keys)}")
    print(f"[{mode}] new missions: {len(created)}")
    for m, nf, p in created:
        print(f"  + {m} ({nf} flags) -> {p.relative_to(ROOT)}")
    print(f"[{mode}] existing missions patched: {len(injected)}")
    for m, n, p in injected:
        print(f"  ~ {m} (+{n} flags)")
    if not apply:
        print("dry-run: nic nie zapisano (uzyj --apply)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
