# REKONSTRUKCJA (2026-12-09): odtworzone z historii vappi + archiwum
# (2026-12-08-2130-designer-audit-tabs.md) i aktualnego d4gse_ui.hpp.
# Testy statyczne struktury natywnego UI — bez uruchamiania gry i bez GDI+.
"""test_native_ui.py — kontrakt struktury natywnego panelu (d4gse_ui.hpp)."""

import os
import re

import pytest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
UI_PATH = os.path.join(ROOT, "src", "native_d4gse", "d4gse_ui.hpp")
NATIVE_DIR = os.path.join(ROOT, "src", "native_d4gse")


@pytest.fixture(scope="module")
def ui_source():
    with open(UI_PATH, encoding="utf-8") as f:
        return f.read()


def test_include_guard_and_local_includes_resolve(ui_source):
    assert ui_source.startswith("#pragma once")
    includes = re.findall(r'^\s*#include\s+"([^"]+)"', ui_source, re.M)
    assert includes, "brak lokalnych include"
    for inc in includes:
        assert os.path.isfile(os.path.join(NATIVE_DIR, inc)), "brak naglowka: " + inc


def test_action_enum_values_unique(ui_source):
    entries = re.findall(r"^\s*(ACT_[A-Z0-9_]+)\s*=\s*(\d+)", ui_source, re.M)
    assert len(entries) >= 200, "enum akcji wyglada na obciety"
    values = {}
    for name, val in entries:
        values.setdefault(int(val), []).append(name)
    duplicates = {v: n for v, n in values.items() if len(n) > 1}
    assert not duplicates, "duplikaty wartosci akcji: %r" % duplicates
    assert int(dict(entries)["ACT_NONE"]) == 0
    assert max(int(v) for _, v in entries) <= 255, "kod akcji poza zakresem int8"


def test_tab_bar_has_15_slots(ui_source):
    assert re.search(r"const int tab_count = 15;", ui_source)
    assert re.search(r"tabs\[15\]", ui_source)
    block = re.search(r"tabs\[15\]\s*=\s*\{(.*?)\};", ui_source, re.S)
    assert block, "brak tablicy tabs[15]"
    labels = re.findall(r'L"([^"]+)"', block.group(1))
    assert len(labels) == 15, "oczekiwano 15 etykiet, jest %d" % len(labels)
    for must in ("USTAWY", "KOALICJA", "DYSCYPLINA", "MAPA", "DYPLOMACJA"):
        assert any(must in lbl for lbl in labels), "brak zakladki " + must


def test_all_tab_renderers_exist(ui_source):
    expected = {
        "legislation", "coalition", "discipline", "mps", "noconf", "history",
        "pledges", "stats", "diplomacy", "regime", "economy", "president",
        "courts", "government", "senate", "map",
    }
    found = set(re.findall(r"void render_tab_([a-z0-9_]+)\s*\(", ui_source))
    missing = expected - found
    assert not missing, "brak rendererow: %r" % sorted(missing)


def test_native_panel_entry_points(ui_source):
    for needle in (
        "class NativeSejmUI",
        "void draw_main_panel(",
        "bool handle_click(",
        "int add_hitbox(",
        "std::wstring utf8_w(",
        "void modal_scrim(",
    ):
        assert needle in ui_source, "brak punktu wejscia: " + needle


def test_tab_navigation_fits_above_bottom_bars(ui_source):
    m = re.search(r"const float nav_y0 = ([\d.]+)f, nav_step = ([\d.]+)f", ui_source)
    assert m, "brak stalych nawigacji zakladek"
    y0, step = float(m.group(1)), float(m.group(2))
    tab_count = 15
    bottom = y0 + tab_count * step
    assert bottom <= 674.0, "nawigacja wchodzi w pasek protestu (%.1f > 674)" % bottom
