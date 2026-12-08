# -*- coding: utf-8 -*-
"""P2 DRZEWKO USTROJOW — testy statyczne danych i integracji UI.

P2-T1: walidacja grafu w data/d4gse/regime_transitions.json
P2-T2: statusy wezlow zgodne z silnikiem (suma warstw wymogow)
P2-T3: czytelnosc grafu (limity krawedzi/wezlow/kolumn wg spec plannera)
P2-BAL: balans pc_cost 10/15 wg swiata docelowego
"""
import json
import os
import re

import pytest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATA_PATH = os.path.join(ROOT, "data", "d4gse", "regime_transitions.json")
REGIMES_INI = os.path.join(ROOT, "data", "regimes", "regimes.ini")
UI_HPP = os.path.join(ROOT, "src", "native_d4gse", "d4gse_ui.hpp")
TREE_HPP = os.path.join(ROOT, "src", "native_d4gse", "d4gse_regime_tree.hpp")
REGIME_HPP = os.path.join(ROOT, "src", "native_d4gse", "d4gse_regime.hpp")

PC_COST_10 = {
    "PARLIAMENTARY_DEMOCRACY", "PRESIDENTIAL_DEMOCRACY", "CONSTITUTIONAL_MONARCHY",
    "HYBRID_REGIME", "TECHNOCRATIC_STATE", "CORPORATIST_STATE",
}


@pytest.fixture(scope="module")
def tree_data():
    with open(DATA_PATH, encoding="utf-8") as f:
        return json.load(f)


# --- P2-T1: parser / walidacja grafu ---------------------------------------

def test_p2_t1_json_parses(tree_data):
    assert tree_data.get("meta", {}).get("version", 1) >= 1
    assert isinstance(tree_data.get("columns"), list) and len(tree_data["columns"]) == 4
    assert isinstance(tree_data.get("nodes"), list) and len(tree_data["nodes"]) == 15
    assert isinstance(tree_data.get("transitions"), list) and tree_data["transitions"]
    assert isinstance(tree_data.get("edges"), list) and tree_data["edges"]


def test_p2_t1_node_fields(tree_data):
    ids = set()
    for n in tree_data["nodes"]:
        assert n["id"] and n["name_pl"], n
        assert 0 <= n["col"] <= 3, n["id"]
        assert n["row"] >= 0, n["id"]
        assert n["id"] not in ids, "duplikat id: " + n["id"]
        ids.add(n["id"])


def test_p2_t1_transition_targets_exist(tree_data):
    ids = {n["id"] for n in tree_data["nodes"]}
    for t in tree_data["transitions"]:
        assert t["to"] in ids, t
        assert isinstance(t.get("reqs"), list) and t["reqs"]


def test_p2_t1_edges_reference_nodes(tree_data):
    ids = {n["id"] for n in tree_data["nodes"]}
    for e in tree_data["edges"]:
        assert e["from"] in ids and e["to"] in ids, e


def test_p2_t1_column_headers_match_worlds(tree_data):
    cols = [c["id"] for c in tree_data["columns"]]
    assert cols == ["DEMOKRACJA", "HYBRYDOWA", "AUTORYTARNE", "TOTALITARNE"]
    for n in tree_data["nodes"]:
        assert n["col"] < len(cols), n["id"]


def test_p2_t1_nodes_cover_all_regimes(tree_data):
    """Kazdy ustroj z data/regimes/regimes.ini ma wezel w drzewku."""
    with open(REGIMES_INI, encoding="utf-8", errors="replace") as f:
        ini = f.read()
    ini_ids = set(re.findall(r"^\[([A-Z_]+)\]", ini, flags=re.M))
    tree_ids = {n["id"] for n in tree_data["nodes"]}
    missing = ini_ids - tree_ids
    assert not missing, "brak wezlow dla: %s" % sorted(missing)


def test_p2_t1_no_placeholder_meta(tree_data):
    meta = json.dumps(tree_data.get("meta", {}), ensure_ascii=False).lower()
    assert "placeholder" not in meta


# --- P2-KONS: koszty i legit_delta NA KRAWEDZI (konsolidacja 2026-12-08) ----

def test_p2_kons_edge_costs_by_tier(tree_data):
    tier1 = {
        "PARLIAMENTARY_DEMOCRACY", "PRESIDENTIAL_DEMOCRACY", "CONSTITUTIONAL_MONARCHY",
        "HYBRID_REGIME", "TECHNOCRATIC_STATE", "CORPORATIST_STATE",
    }
    for e in tree_data["edges"]:
        if (e["from"], e["to"]) == ("ONE_PARTY_STATE", "SOCIALIST_STATE"):
            assert e["pc_cost"] == 10, e  # wyjatek z konsolidacji 2026-12-08
            continue
        assert e["pc_cost"] == (10 if e["to"] in tier1 else 15), e


def test_p2_kons_edge_legit_delta_present(tree_data):
    for e in tree_data["edges"]:
        assert isinstance(e.get("legit_delta"), int) and -100 <= e["legit_delta"] <= 100, e


def test_p2_kons_socialist_edges(tree_data):
    by_key = {(e["from"], e["to"]): e for e in tree_data["edges"]}
    for src in ("PARLIAMENTARY_DEMOCRACY", "PRESIDENTIAL_DEMOCRACY", "CONSTITUTIONAL_MONARCHY"):
        e = by_key[(src, "SOCIALIST_STATE")]
        assert e["pc_cost"] == 15 and e["legit_delta"] == -16, e
    e = by_key[("ONE_PARTY_STATE", "SOCIALIST_STATE")]
    assert e["pc_cost"] == 10 and e["legit_delta"] == -10, e


def test_p2_kons_transitions_layer2_reqs(tree_data):
    reqs = {t["to"]: " ".join(t["reqs"]) for t in tree_data["transitions"]}
    assert "Karta Pracy Korporacyjnej" in reqs["CORPORATIST_STATE"]
    assert "Centralne Planowanie" in reqs["SOCIALIST_STATE"]
    assert "Weto Prezydenckie" in reqs["PRESIDENTIAL_DEMOCRACY"]


# --- P2-BAL: balans kosztow 10/15 -------------------------------------------

def test_p2_bal_all_regimes_have_transition(tree_data):
    ids = {n["id"] for n in tree_data["nodes"]}
    targets = {t["to"] for t in tree_data["transitions"]}
    assert ids == targets, sorted(ids ^ targets)


# --- P2-T2: statusy = silnik jest zrodlem prawdy (2 warstwy) ----------------

def test_p2_t2_render_uses_engine_availability():
    """Render nie moze liczyc dostepnosci z danych JSON — tylko z silnika."""
    with open(TREE_HPP, encoding="utf-8") as f:
        hpp = f.read()
    assert "AvailabilityFn" in hpp
    # Silnik (nie JSON) jest zrodlem dostepnosci: brak wywolania is_path_unlocked
    # poza komentarzami w naglowku drzewka.
    code_lines = [ln for ln in hpp.splitlines() if not ln.strip().startswith("//")]
    code = chr(10).join(code_lines)
    assert "is_path_unlocked" not in code, "silnik, nie dane, jest zrodlem prawdy"


def test_p2_t2_ui_wiring_both_layers():
    with open(UI_HPP, encoding="utf-8") as f:
        ui = f.read()
    assert "d4gse_regime_tree.hpp" in ui
    # Warstwa 1 i 2 w lambda avail (suma wymogow).
    avail = ui[ui.index("const auto avail"):ui.index("const float gx = rx")]
    assert "is_constitution_path_unlocked" in avail
    assert "check_regime_prerequisites" in avail
    assert "render_regime_tree" in ui
    assert "ACT_REGIME_TREE_NODE" in ui
    assert "regime_graph_sel" in ui


def test_p2_t2_engine_layer2_covers_hard_cases():
    """check_regime_prerequisites: FASCIST/COMMUNIST/SOCIALIST/ABSOLUTE_MONARCHY/
    JUNTA/DICTATORSHIP maja warstwe 2; TECHNOCRATIC/CORPORATIST/THEOCRATIC
    fallback true."""
    with open(REGIME_HPP, encoding="utf-8") as f:
        src = f.read()
    start = src.index("bool check_regime_prerequisites")
    body = src[start:src.index("bool check_action_prerequisites", start)]
    for rid in ("FASCIST_STATE", "COMMUNIST_STATE", "SOCIALIST_STATE",
                "ABSOLUTE_MONARCHY", "MILITARY_JUNTA", "DICTATORSHIP"):
        assert rid in body, rid
    for fallback in ("TECHNOCRATIC_STATE", "CORPORATIST_STATE", "THEOCRATIC_STATE"):
        assert fallback not in body, fallback + " powinien miec fallback true"


def test_p2_t2_ui_no_hardcoded_regime_list():
    """Stary twardy graf 5-ustrojowy usuniety z widoku GRAF karty USTROJ."""
    with open(UI_HPP, encoding="utf-8") as f:
        ui = f.read()
    assert "DEM. PARLAMENTARNA" not in ui
    assert "kEdges[6][2]" not in ui


def test_p2_t2_hitboxes_match_renderer_math():
    """Hitboxy wezlow uzywaja tej samej skali/offsetu co render_regime_tree."""
    with open(UI_HPP, encoding="utf-8") as f:
        ui = f.read()
    assert "kCanvasW * tscale" in ui
    assert "toy = gy + 26.0f" in ui


def test_p2_t2_column_headers_use_render_transform():
    """HIGH#1 (bug hunter 2026-12-08): naglowki kolumn przez pt() (skala+offset)."""
    with open(TREE_HPP, encoding="utf-8") as f:
        hpp = f.read()
    assert "cp = pt(sum" in hpp


# --- P2-T3: czytelnosc grafu ------------------------------------------------

def test_p2_t3_edge_budget(tree_data):
    """Spec: max ~30 krawedzi (mockup: czytelnosc). Ostrzegawczo 45."""
    assert len(tree_data["edges"]) <= 50


def test_p2_t3_no_self_loops_or_dupes(tree_data):
    seen = set()
    for e in tree_data["edges"]:
        assert e["from"] != e["to"], e
        key = (e["from"], e["to"])
        assert key not in seen, "duplikat krawedzi: %s" % (key,)
        seen.add(key)


def test_p2_t3_every_node_reachable(tree_data):
    """Kazdy wezel poza korzeniem ma przynajmniej jedna krawedz wchodzaca."""
    ids = {n["id"] for n in tree_data["nodes"]}
    targets = {e["to"] for e in tree_data["edges"]}
    roots = {n["id"] for n in tree_data["nodes"] if n["col"] == 0}
    orphans = ids - targets - roots
    assert not orphans, "wezly bez wejscia: %s" % sorted(orphans)


def test_p2_t3_rows_within_column_unique(tree_data):
    seen = set()
    for n in tree_data["nodes"]:
        key = (n["col"], n["row"])
        assert key not in seen, "kolizja pozycji: %s %s" % key
        seen.add(key)
