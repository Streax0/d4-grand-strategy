#!/usr/bin/env python3
"""Build playable regions and the world map from Natural Earth boundary data."""
from __future__ import annotations

import json
import math
import re
import tempfile
import unicodedata
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DATA = ROOT / "data" / "d4gse" / "world_regions.json"
NATURAL_EARTH_BASE = (
    "https://raw.githubusercontent.com/nvkelso/natural-earth-vector/master/geojson/"
)
WORLD_URL = NATURAL_EARTH_BASE + "ne_110m_admin_0_countries.geojson"
ADMIN1_URL = NATURAL_EARTH_BASE + "ne_10m_admin_1_states_provinces.geojson"
WORLD_CACHE = Path(tempfile.gettempdir()) / "d4gse-natural-earth"


def download(url: str, path: Path) -> None:
    if path.exists() and path.stat().st_size:
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    request = urllib.request.Request(url, headers={"User-Agent": "D4GSE-map-builder/1.0"})
    with urllib.request.urlopen(request, timeout=120) as response, path.open("wb") as target:
        while True:
            chunk = response.read(1024 * 1024)
            if not chunk:
                break
            target.write(chunk)


def slug(value: str) -> str:
    value = unicodedata.normalize("NFKD", value).encode("ascii", "ignore").decode("ascii")
    value = re.sub(r"[^a-zA-Z0-9]+", "_", value.strip()).strip("_").lower()
    return value or "country"


def outer_rings(geometry: dict) -> list[list[list[float]]]:
    if not geometry:
        return []
    kind = geometry.get("type")
    coords = geometry.get("coordinates", [])
    polygons = [coords] if kind == "Polygon" else coords if kind == "MultiPolygon" else []
    rings = []
    for polygon in polygons:
        if not polygon or not polygon[0]:
            continue
        ring = [[float(p[0]), float(p[1])] for p in polygon[0] if len(p) >= 2]
        if len(ring) >= 4:
            rings.append(ring)
    return rings


def point_segment_distance(point: list[float], start: list[float], end: list[float]) -> float:
    dx, dy = end[0] - start[0], end[1] - start[1]
    if dx == 0.0 and dy == 0.0:
        return math.hypot(point[0] - start[0], point[1] - start[1])
    t = max(0.0, min(1.0, ((point[0] - start[0]) * dx + (point[1] - start[1]) * dy) /
                         (dx * dx + dy * dy)))
    return math.hypot(point[0] - (start[0] + t * dx), point[1] - (start[1] + t * dy))


def simplify_ring(ring: list[list[float]], tolerance: float) -> list[list[float]]:
    points = ring[:-1] if ring and ring[0] == ring[-1] else ring[:]
    if len(points) <= 4:
        return points + [points[0]] if points and points[0] != points[-1] else points
    keep = {0, len(points) - 1}
    stack = [(0, len(points) - 1)]
    while stack:
        start, end = stack.pop()
        farthest = -1.0
        farthest_idx = -1
        for idx in range(start + 1, end):
            distance = point_segment_distance(points[idx], points[start], points[end])
            if distance > farthest:
                farthest = distance
                farthest_idx = idx
        if farthest_idx >= 0 and farthest > tolerance:
            keep.add(farthest_idx)
            stack.append((start, farthest_idx))
            stack.append((farthest_idx, end))
    result = [points[idx] for idx in sorted(keep)]
    if len(result) < 3:
        result = points[:3]
    if result[0] != result[-1]:
        result.append(result[0])
    return result


def polygon_area(ring: list[list[float]]) -> float:
    total = 0.0
    for index, point in enumerate(ring):
        nxt = ring[(index + 1) % len(ring)]
        total += point[0] * nxt[1] - nxt[0] * point[1]
    return abs(total) * 0.5


def world_parts(geometry: dict) -> list[list[list[float]]]:
    rings = [simplify_ring(r, 0.08) for r in outer_rings(geometry)]
    rings = [r for r in rings if len(r) >= 4]
    rings.sort(key=polygon_area, reverse=True)
    out = []
    for ring in rings:
        normalized = [
            [round((lon + 180.0) / 360.0, 6), round((90.0 - lat) / 180.0, 6)]
            for lon, lat in ring
        ]
        out.append(normalized)
    return out


def safe_iso(properties: dict) -> str:
    for key in ("ADM0_A3", "ISO_A3_EH", "ISO_A3", "SOV_A3"):
        value = str(properties.get(key, "")).upper()
        if len(value) == 3 and value.isalpha():
            return value
    return ""


def continent_code(value: str) -> str:
    return {
        "North America": "NA",
        "South America": "SA",
        "Europe": "EU",
        "Africa": "AF",
        "Asia": "AS",
        "Oceania": "OC",
    }.get(value, "AS")


def stable_color(key: str) -> list[int]:
    value = 2166136261
    for char in key.encode("utf-8"):
        value = ((value ^ char) * 16777619) & 0xFFFFFFFF
    return [55 + value % 90, 75 + (value >> 8) % 90, 100 + (value >> 16) % 90]


def region_features(features: list[dict], iso: str) -> list[dict]:
    matches = [
        feature for feature in features
        if str(feature["properties"].get("adm0_a3", "")).upper() == iso
    ]
    levels = []
    for feature in matches:
        try:
            level = int(feature["properties"].get("gadm_level", 0))
        except (TypeError, ValueError):
            level = 0
        if level > 0:
            levels.append(level)
    if levels:
        first_level = min(levels)
        matches = [
            feature for feature in matches
            if int(feature["properties"].get("gadm_level", 0) or 0) == first_level
        ]
    return [feature for feature in matches if outer_rings(feature.get("geometry"))]


def region_centroid(feature: dict) -> tuple[float, float]:
    rings = outer_rings(feature.get("geometry"))
    points = [point for ring in rings for point in ring]
    if not points:
        return 0.0, 0.0
    return (
        sum(point[0] for point in points) / len(points),
        sum(point[1] for point in points) / len(points),
    )


def assign_zone(lon: float, lat: float, bounds: tuple[float, float, float, float]) -> int:
    min_lon, min_lat, max_lon, max_lat = bounds
    nx = (lon - min_lon) / max(max_lon - min_lon, 1e-6)
    ny = (max_lat - lat) / max(max_lat - min_lat, 1e-6)
    dx, dy = nx - 0.5, ny - 0.5
    if abs(dx) < 0.18 and abs(dy) < 0.18:
        return 0
    if abs(dy) >= abs(dx):
        return 1 if dy < 0 else 2
    return 3 if dx > 0 else 4


def local_geometry(
    feature: dict,
    min_lon: float,
    min_lat: float,
    max_lon: float,
    max_lat: float,
    cos_lat: float,
) -> list[list[list[float]]]:
    parts = []
    for ring in outer_rings(feature.get("geometry")):
        ring = simplify_ring(ring, 0.025)
        normalized = [
            [
                round((lon * cos_lat - min_lon) / max(max_lon - min_lon, 1e-6), 6),
                round((max_lat - lat) / max(max_lat - min_lat, 1e-6), 6),
            ]
            for lon, lat in ring
        ]
        if len(normalized) >= 4:
            parts.append(normalized)
    parts.sort(key=polygon_area, reverse=True)
    return parts


def build() -> dict:
    download(WORLD_URL, WORLD_CACHE / "ne_110m_admin_0_countries.geojson")
    download(ADMIN1_URL, WORLD_CACHE / "ne_10m_admin_1_states_provinces.geojson")
    world_source = json.loads((WORLD_CACHE / "ne_110m_admin_0_countries.geojson").read_text(encoding="utf-8"))
    admin1_source = json.loads((WORLD_CACHE / "ne_10m_admin_1_states_provinces.geojson").read_text(encoding="utf-8"))
    existing = json.loads(DATA.read_text(encoding="utf-8"))

    campaign = {country["iso3"]: country for country in existing["countries"]}
    map_countries = []
    used_ids = set()
    for feature in world_source["features"]:
        properties = feature.get("properties", {})
        iso = safe_iso(properties)
        parts = world_parts(feature.get("geometry"))
        if not iso or not parts:
            continue
        source_country = campaign.get(iso)
        name = str(properties.get("ADMIN") or properties.get("NAME") or iso)
        country_id = source_country["id"] if source_country else slug(name)
        if country_id in used_ids:
            country_id += "_" + iso.lower()
        used_ids.add(country_id)
        map_countries.append({
            "id": country_id,
            "name_pl": source_country["name_pl"] if source_country else name,
            "iso3": iso,
            "continent": source_country["continent"] if source_country else continent_code(
                str(properties.get("CONTINENT", "Asia"))
            ),
            "color_rgb": source_country["color_rgb"] if source_country else stable_color(iso),
            "base_pop_m": source_country["base_pop_m"] if source_country else max(
                0.1, float(properties.get("POP_EST", 1.0) or 1.0) / 1_000_000.0
            ),
            "base_gdp_b": source_country["base_gdp_b"] if source_country else max(
                1.0, float(properties.get("GDP_MD", 1.0) or 1.0) / 1000.0
            ),
            "base_regime": source_country["base_regime"] if source_country else "NOT_IN_CAMPAIGN",
            "campaign_available": source_country is not None,
            "world_poly": parts[0],
            "world_polys": parts,
        })
    map_countries.sort(key=lambda country: sum(polygon_area(p) for p in country["world_polys"]), reverse=True)

    campaign_countries = []
    old_regions = existing["regions"]
    new_regions = []
    admin1_features = admin1_source["features"]
    for country in existing["countries"]:
        iso = country["iso3"]
        world_record = next(item for item in map_countries if item["iso3"] == iso)
        copied = dict(country)
        copied["world_poly"] = world_record["world_poly"]
        copied["world_polys"] = world_record["world_polys"]
        features = region_features(admin1_features, iso)
        if not features:
            raise ValueError(f"No Natural Earth admin-1 boundaries for {iso} ({country['id']})")

        coordinates = [
            point
            for feature in features
            for ring in outer_rings(feature.get("geometry"))
            for point in ring
        ]
        min_lon = min(point[0] for point in coordinates)
        max_lon = max(point[0] for point in coordinates)
        min_lat = min(point[1] for point in coordinates)
        max_lat = max(point[1] for point in coordinates)
        cos_lat = max(0.15, math.cos(math.radians((min_lat + max_lat) * 0.5)))
        projected_min_lon, projected_max_lon = min_lon * cos_lat, max_lon * cos_lat
        copied["local_aspect"] = round(
            (projected_max_lon - projected_min_lon) / max(max_lat - min_lat, 1e-6), 5
        )
        campaign_countries.append(copied)

        previous = [region for region in old_regions if region["country_id"] == country["id"]]
        if not previous:
            raise ValueError(f"No previous regional values for {country['id']}")
        old_by_zone = {}
        for zone in range(5):
            items = [item for item in previous if int(item.get("senate_zone", 0)) == zone]
            old_by_zone[zone] = items or previous
        country_total_population = sum(float(region["population_m"]) for region in previous)
        region_areas = [
            max(1.0, float(feature["properties"].get("area_sqkm", 1.0) or 1.0))
            for feature in features
        ]
        area_total = sum(region_areas)
        bounds = (min_lon, min_lat, max_lon, max_lat)
        for index, (feature, area) in enumerate(zip(features, region_areas)):
            properties = feature["properties"]
            lon, lat = region_centroid(feature)
            zone = assign_zone(lon, lat, bounds)
            source_stats = old_by_zone[zone]
            local_polys = local_geometry(
                feature, projected_min_lon, min_lat, projected_max_lon, max_lat, cos_lat
            )
            if not local_polys:
                continue
            region_id = str(properties.get("iso_3166_2") or properties.get("adm1_code") or "")
            if not region_id or region_id == "-99":
                region_id = f"{iso}-{slug(str(properties.get('name_en') or properties.get('name') or index))}"
            if any(region["id"] == region_id for region in new_regions):
                region_id = f"{region_id}-{index + 1}"
            average = lambda key: round(sum(float(item.get(key, 0)) for item in source_stats) / len(source_stats), 2)
            infra = [
                round(sum(float(item.get("infra", [50] * 4)[slot]) for item in source_stats) / len(source_stats))
                for slot in range(4)
            ]
            resources = [
                round(sum(float(item.get("resources", [35] * 4)[slot]) for item in source_stats) / len(source_stats))
                for slot in range(4)
            ]
            name_pl = str(properties.get("name_pl") or properties.get("name_en") or properties.get("name") or region_id)
            new_regions.append({
                "id": region_id,
                "country_id": country["id"],
                "name_pl": name_pl,
                "population_m": round(country_total_population * area / area_total, 5),
                "output_index": int(round(average("output_index"))),
                "strategic_value": int(round(average("strategic_value"))),
                "senate_zone": zone,
                "infra": infra,
                "resources": resources,
                "local_poly": local_polys[0],
                "local_polys": local_polys,
            })

    return {
        "schema_version": 2,
        "geodata_source": "Natural Earth 1:110m Admin 0 and 1:10m Admin 1",
        "geodata_license": "Public domain; Natural Earth terms of use",
        "countries": campaign_countries,
        "map_countries": map_countries,
        "regions": new_regions,
    }


def main() -> None:
    data = build()
    DATA.write_text(json.dumps(data, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(
        f"OK: {len(data['map_countries'])} world countries, "
        f"{len(data['countries'])} campaign countries, {len(data['regions'])} regions"
    )


if __name__ == "__main__":
    main()
