#!/usr/bin/env python3
"""Legacy cartogram tool for schema 1; never run it on geographic schema 2 data.

World map: kartogram z panelami kontynentow (Americas, Europa, Afryka,
Azja/BW, Oceania). Kazdy kraj dostaje wlasny kafelek (osmiokat) w siatce
panelu, wiec kraje i etykiety nie nachodza na siebie.

Region map: siatka wewnatrz panelu kraju (1-2 kolumny dla 2-4 regionow,
3 kolumny dla 5-6). Kazdy region dostaje odrebny kafelek z odstepem.

Uruchom z katalogu glownego repo:
    python tools/relayout_world_regions.py
"""
from __future__ import annotations

import json
import math
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DATA = ROOT / "data" / "d4gse" / "world_regions.json"

# Uklad paneli (x, y, w, h) w przestrzeni znormalizowanej 0..1.
WORLD_PANELS = {
    "AMER": (0.020, 0.040, 0.250, 0.920),
    "EU": (0.290, 0.040, 0.400, 0.720),
    "AF": (0.290, 0.790, 0.400, 0.160),
    "AS": (0.720, 0.040, 0.260, 0.700),
    "OC": (0.720, 0.790, 0.260, 0.160),
}
CONTINENT_PANEL = {
    "NA": "AMER",
    "SA": "AMER",
    "EU": "EU",
    "AF": "AF",
    "AS": "AS",
    "ME": "AS",
    "OC": "OC",
}
# Canvas mapy w UI ma ok. 540x408 px, wiec liczymy cols z realnym aspectem.
CANVAS_ASPECT = 1.35


def octagon(x: float, y: float, w: float, h: float) -> list[list[float]]:
    """Osmiokat wpisany w prostokat; wszystkie wierzcholki w 0..1."""
    cut = min(w, h) * 0.18
    return [
        [round(x + cut, 4), round(y, 4)],
        [round(x + w - cut, 4), round(y, 4)],
        [round(x + w, 4), round(y + cut, 4)],
        [round(x + w, 4), round(y + h - cut, 4)],
        [round(x + w - cut, 4), round(y + h, 4)],
        [round(x + cut, 4), round(y + h, 4)],
        [round(x, 4), round(y + h - cut, 4)],
        [round(x, 4), round(y + cut, 4)],
    ]


def grid_shape(n: int, w: float, h: float) -> tuple[int, int]:
    aspect = (w / max(h, 1e-6)) * CANVAS_ASPECT
    cols = max(1, int(math.ceil(math.sqrt(max(1, n) * aspect))))
    cols = min(cols, max(1, n))
    rows = int(math.ceil(n / cols))
    return cols, rows


def layout_world(countries: list[dict]) -> None:
    panels: dict[str, list[dict]] = {k: [] for k in WORLD_PANELS}
    for c in countries:
        key = CONTINENT_PANEL.get(str(c.get("continent", "EU")).upper(), "EU")
        panels[key].append(c)

    for key, items in panels.items():
        if not items:
            continue
        items.sort(key=lambda c: (str(c.get("name_pl", "")), str(c.get("id", ""))))
        px, py, pw, ph = WORLD_PANELS[key]
        cols, rows = grid_shape(len(items), pw, ph)
        cw, ch = pw / cols, ph / rows
        gx, gy = 0.006, 0.010
        for k, c in enumerate(items):
            row, col = divmod(k, cols)
            in_row = min(cols, len(items) - row * cols)
            x = px + col * cw
            if in_row < cols:
                x += (cols - in_row) * cw * 0.5
            y = py + row * ch
            c["world_poly"] = octagon(x + gx, y + gy, cw - 2 * gx, ch - 2 * gy)


def layout_regions(regions: list[dict]) -> None:
    by_country: dict[str, list[dict]] = {}
    for r in regions:
        by_country.setdefault(str(r.get("country_id", "")), []).append(r)

    for items in by_country.values():
        items.sort(key=lambda r: (int(r.get("senate_zone", 0)), str(r.get("name_pl", ""))))
        if items and items[0].get("country_id") == "argentyna":
            argentina_regions = {
                "AR_NORTH": [
                    [0.3500, 0.0600], [0.6100, 0.0600], [0.6400, 0.2300],
                    [0.7200, 0.3900], [0.6600, 0.4700], [0.3400, 0.4700],
                    [0.3100, 0.3200],
                ],
                "AR_PAMPA": [
                    [0.3400, 0.4700], [0.6600, 0.4700], [0.6800, 0.5600],
                    [0.6200, 0.6800], [0.5800, 0.7400], [0.4000, 0.7200],
                    [0.3400, 0.5800],
                ],
                "AR_PATAGONIA": [
                    [0.3400, 0.5800], [0.4000, 0.7200], [0.5800, 0.7400],
                    [0.6200, 0.6800], [0.5800, 0.8400], [0.5200, 0.9600],
                    [0.4700, 0.9000], [0.4100, 0.7800],
                ],
            }
            for region in items:
                polygon = argentina_regions.get(region.get("id"))
                if polygon:
                    region["local_poly"] = polygon
            continue

        n = len(items)
        cols = n if n <= 2 else (2 if n <= 4 else 3)
        rows = int(math.ceil(n / cols))
        px, py, pw, ph = 0.055, 0.065, 0.890, 0.870
        cw, ch = pw / cols, ph / rows
        gx, gy = 0.018, 0.024
        for k, r in enumerate(items):
            row, col = divmod(k, cols)
            in_row = min(cols, n - row * cols)
            x = px + col * cw
            if in_row < cols:
                x += (cols - in_row) * cw * 0.5
            y = py + row * ch
            r["local_poly"] = octagon(x + gx, y + gy, cw - 2 * gx, ch - 2 * gy)


def main() -> None:
    data = json.loads(DATA.read_text(encoding="utf-8"))
    if data.get("schema_version", 1) >= 2:
        raise SystemExit("Refusing to replace Natural Earth boundaries with schematic cartograms.")
    layout_world(data["countries"])
    layout_regions(data["regions"])
    DATA.write_text(
        json.dumps(data, ensure_ascii=False, indent=2) + "\n",
        encoding="utf-8",
    )
    print(f"OK: {len(data['countries'])} krajow, {len(data['regions'])} regionow -> {DATA}")


if __name__ == "__main__":
    main()
