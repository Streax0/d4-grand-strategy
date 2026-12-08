"""P2 — Inicjatywy obywatelskie AMB (spec planner 2026-12-08-2145, sekcja 2).

REKREACJA po stracie plikow roboczych (OneDrive loss + recovery commit e67991d);
tresc odtworzona z kontekstu sesji, wartosci zgodne z civic_initiatives.json.

P2-T1: save `cit|` roundtrip (format referencyjny wg spec 2.7).
P2-T2: walidacja schema data/d4gse/civic_initiatives.json.
P2-T3: spawn 0-3/tura (limit max_active).
P2-T4: licznik podpisow — wzrost z legitimacy, STALL ponizej support_threshold,
       efekty WESPRZYJ/ZWALCZ wg decyzji sensi.
P2-T5: deadline — usuwanie po 0.
P2-T6: projekt do Sejmu po przekroczeniu progu.

Testy obecnosci C++ aktywuja sie po wpisaniu kodu P2 (marker
step_civic_initiatives w parliament.hpp) — do tego czasu skip.
"""
from __future__ import annotations

import json
import random
import re
import unittest
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
CIVIC_JSON = REPO_ROOT / "data" / "d4gse" / "civic_initiatives.json"
PARLIAMENT = REPO_ROOT / "src" / "native_d4gse" / "d4gse_parliament.hpp"
UI = REPO_ROOT / "src" / "native_d4gse" / "d4gse_ui.hpp"
OVERLAY = REPO_ROOT / "src" / "native_d4gse" / "d4gse_native_overlay.cpp"

REQUIRED_SCHEMA = (
    "id", "label_pl", "desc_pl", "base_signatures_per_turn",
    "legitimacy_multiplier", "support_threshold", "min_deadline_turns",
    "max_deadline_turns", "on_success_bill_type", "on_success_title_pl",
    "on_failure_message_pl",
)


def _p2_code_present() -> bool:
    return PARLIAMENT.is_file() and "step_civic_initiatives" in PARLIAMENT.read_text(
        encoding="utf-8", errors="ignore")


def signatures_per_turn(base: int, legitimacy: int, multiplier: int,
                        support_value: float, threshold: float) -> int:
    """Spec 2.3/2.5 + sensi: przyrost podpisow; 0 (STALL) gdy zrodlo poparcia
    (legitymizacja, wg decyzji sensi) ponizej support_threshold."""
    if support_value < threshold:
        return 0
    return base + legitimacy * multiplier


def serialize_cit(init_id: str, signatures: int, deadline_left: int,
                  is_stalled: bool) -> str:
    """Spec 2.7: cit|<id>|<signatures>|<deadline_left>|<is_stalled>."""
    return f"cit|{init_id}|{signatures}|{deadline_left}|{1 if is_stalled else 0}"


_CIT_RE = re.compile(r"^cit\|([A-Za-z0-9_]+)\|(\d+)\|(\d+)\|([01])$")


def parse_cit(line: str):
    m = _CIT_RE.match(line)
    if not m:
        return None
    return (m.group(1), int(m.group(2)), int(m.group(3)), m.group(4) == "1")


class ReferenceModel:
    """Deterministyczny model silnika P2 (spec 2.5 + decyzje sensi)."""

    def __init__(self, pool, cfg, threshold=100000, rng=None):
        self.pool = pool
        self.cfg = cfg
        self.threshold = threshold
        self.rng = rng or random.Random(7)
        self.active = []
        self.bills = []
        self.rejected = []
        self.grudges = []

    def spawn(self, turn):
        n = self.rng.randint(0, self.cfg["spawn_per_turn_max"])
        n = min(n, self.cfg["max_active"] - len(self.active))
        used = {a["id"] for a in self.active}
        candidates = [p for p in self.pool if p["id"] not in used]
        self.rng.shuffle(candidates)
        for p in candidates[:n]:
            self.active.append({
                "id": p["id"],
                "signatures": 0,
                "deadline_left": self.rng.randint(p["min_deadline_turns"],
                                                  p["max_deadline_turns"]),
                "is_stalled": False,
                "forced_stall_left": 0,
                "support_used": 0,
                "defeat_used": 0,
            })
        return n

    def step(self, support_value):
        for a in list(self.active):
            p = next(x for x in self.pool if x["id"] == a["id"])
            a["deadline_left"] -= 1
            if a["forced_stall_left"] > 0:
                a["forced_stall_left"] -= 1
                a["is_stalled"] = True
            else:
                gained = signatures_per_turn(p["base_signatures_per_turn"], 60,
                                             p["legitimacy_multiplier"],
                                             support_value, p["support_threshold"])
                a["is_stalled"] = gained == 0
                a["signatures"] += gained
            if a["signatures"] >= self.threshold:
                self.active.remove(a)
                self.bills.append(p["on_success_title_pl"])
            elif a["deadline_left"] <= 0:
                self.active.remove(a)
                self.rejected.append(p["on_failure_message_pl"])

    def support(self, idx):
        """WESPRZYJ (sensi): +8000 podpisow natychmiast + znosi STALL; 1 uzycie."""
        eff = self.cfg["support_effect"]
        a = self.active[idx]
        if a["support_used"] >= eff["uses_limit_per_initiative"]:
            return False
        a["support_used"] += 1
        a["signatures"] += eff["bonus_signatures"]
        if eff["clears_stall"]:
            a["is_stalled"] = False
            a["forced_stall_left"] = 0
        return True

    def defeat(self, idx):
        """ZWALCZ (sensi): -40% podpisow + 3 tury wymuszonego STALL + grudge."""
        eff = self.cfg["defeat_effect"]
        a = self.active[idx]
        if a["defeat_used"] >= eff["uses_limit_per_initiative"]:
            return False
        a["defeat_used"] += 1
        a["signatures"] = int(a["signatures"] * (1.0 - eff["signatures_pct_loss"]))
        a["forced_stall_left"] = eff["forced_stall_turns"]
        a["is_stalled"] = True
        self.grudges.append((eff["grudge_neuron"], eff["grudge_delta"]))
        return True


class TestP2T2Schema(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.data = json.loads(CIVIC_JSON.read_text(encoding="utf-8"))

    def test_count_8_to_12(self):
        n = len(self.data["initiatives"])
        self.assertGreaterEqual(n, 8)
        self.assertLessEqual(n, 12)

    def test_schema_fields(self):
        for it in self.data["initiatives"]:
            for f in REQUIRED_SCHEMA:
                self.assertIn(f, it, f"{it.get('id')}: missing {f}")

    def test_ids_unique_and_slug(self):
        ids = [it["id"] for it in self.data["initiatives"]]
        self.assertEqual(len(ids), len(set(ids)))
        for i in ids:
            self.assertRegex(i, r"^[a-z][a-z0-9_]*$", i)

    def test_ranges_and_deadline_order(self):
        for it in self.data["initiatives"]:
            self.assertGreater(it["base_signatures_per_turn"], 0)
            self.assertGreater(it["legitimacy_multiplier"], 0)
            self.assertGreater(it["support_threshold"], 0)
            self.assertLessEqual(it["support_threshold"], 100)
            self.assertGreaterEqual(it["max_deadline_turns"],
                                    it["min_deadline_turns"])
            self.assertGreaterEqual(it["min_deadline_turns"], 1)

    def test_global_cfg(self):
        self.assertEqual(self.data["spawn_per_turn_max"], 3)
        self.assertEqual(self.data["max_active"], 3)
        self.assertIn(self.data["support_cost_pc"], (3, 4, 5, 6))
        self.assertIn(self.data["defeat_cost_pc"], (4, 5, 6, 7, 8))

    def test_player_effects_cfg_sensi(self):
        se = self.data["support_effect"]
        self.assertEqual(se["bonus_signatures"], 8000)
        self.assertTrue(se["clears_stall"])
        self.assertEqual(se["uses_limit_per_initiative"], 1)
        de = self.data["defeat_effect"]
        self.assertEqual(de["signatures_pct_loss"], 0.40)
        self.assertEqual(de["forced_stall_turns"], 3)
        self.assertEqual(de["grudge_neuron"], "Democracy")
        self.assertEqual(de["grudge_delta"], -0.03)
        self.assertEqual(de["uses_limit_per_initiative"], 1)

    def test_stall_reason_mentions_legitimacy(self):
        self.assertIn("legitymizacji", self.data["stall_reason_pl"])


class TestP2T1SaveFormat(unittest.TestCase):
    def test_roundtrip(self):
        cases = [("anti_corruption", 45000, 12, False),
                 ("ecology", 18000, 8, True),
                 ("farmers_support", 0, 14, False)]
        for c in cases:
            line = serialize_cit(*c)
            self.assertEqual(parse_cit(line), c, line)

    def test_spec_examples_parse(self):
        self.assertEqual(parse_cit("cit|anti_corruption|45000|12|0"),
                         ("anti_corruption", 45000, 12, False))
        self.assertEqual(parse_cit("cit|ecology|18000|8|1"),
                         ("ecology", 18000, 8, True))

    def test_rejects_garbage(self):
        for bad in ("cit|", "cit|a|x|1|0", "cit|a|1|2|9", "cit |a|1|2|0",
                    "cit|a|1|2"):
            self.assertIsNone(parse_cit(bad), bad)

    def test_append_only_semantics(self):
        for other in ("elrred|", "regint|", "ibrg|", "seat|"):
            self.assertFalse(other.startswith("cit|"))
            self.assertFalse(parse_cit(other + "x"))


class TestP2T3Spawn(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.data = json.loads(CIVIC_JSON.read_text(encoding="utf-8"))

    def _model(self, seed):
        return ReferenceModel(self.data["initiatives"], self.data,
                              rng=random.Random(seed))

    def test_spawn_range_0_to_3(self):
        for seed in range(30):
            m = self._model(seed)
            for _ in range(20):
                n = m.spawn(0)
                m.step(70.0)
                self.assertLessEqual(n, 3)
            self.assertLessEqual(len(m.active), 3)

    def test_max_active_cap(self):
        m = self._model(3)
        for _ in range(50):
            m.spawn(0)
            m.step(70.0)
            self.assertLessEqual(len(m.active), self.data["max_active"])

    def test_no_duplicate_active_topic(self):
        m = self._model(5)
        for _ in range(50):
            m.spawn(0)
            m.step(70.0)
            ids = [a["id"] for a in m.active]
            self.assertEqual(len(ids), len(set(ids)))


class TestP2T4Signatures(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.data = json.loads(CIVIC_JSON.read_text(encoding="utf-8"))

    def test_growth_with_legitimacy(self):
        low = signatures_per_turn(6000, 40, 40, 70.0, 50)
        high = signatures_per_turn(6000, 80, 40, 70.0, 50)
        self.assertEqual(low, 6000 + 1600)
        self.assertEqual(high, 6000 + 3200)
        self.assertGreater(high, low)

    def test_stall_below_threshold(self):
        self.assertEqual(signatures_per_turn(6000, 60, 40, 49.9, 50), 0)
        self.assertGreater(signatures_per_turn(6000, 60, 40, 50.0, 50), 0)

    def test_stalled_flag_flips_in_model(self):
        m = ReferenceModel(self.data["initiatives"], self.data,
                           rng=random.Random(11))
        m.spawn(0)
        self.assertTrue(m.active, "model should spawn at least one")
        m.step(10.0)
        for a in m.active:
            self.assertTrue(a["is_stalled"], a["id"])
        m.step(95.0)
        for a in m.active:
            self.assertFalse(a["is_stalled"], a["id"])

    def test_support_action_moves_counter(self):
        m = ReferenceModel(self.data["initiatives"], self.data,
                           rng=random.Random(13))
        m.spawn(0)
        a = m.active[0]
        before = a["signatures"]
        self.assertTrue(m.support(0))
        self.assertEqual(a["signatures"], before + 8000)

    def test_support_clears_stall_and_is_once_only(self):
        m = ReferenceModel(self.data["initiatives"], self.data,
                           rng=random.Random(31))
        while not m.active:
            m.spawn(0)
        a = m.active[0]
        m.step(10.0)
        self.assertTrue(a["is_stalled"])
        self.assertTrue(m.support(0))
        self.assertFalse(a["is_stalled"])
        self.assertFalse(m.support(0), "WESPRZYJ raz na inicjatywe")

    def test_defeat_cuts_signatures_forces_stall_grudge(self):
        m = ReferenceModel(self.data["initiatives"], self.data,
                           rng=random.Random(37))
        while not m.active:
            m.spawn(0)
        a = m.active[0]
        a["signatures"] = 50000
        self.assertTrue(m.defeat(0))
        self.assertEqual(a["signatures"], 30000)
        self.assertTrue(a["is_stalled"])
        self.assertEqual(a["forced_stall_left"], 3)
        m.step(95.0)
        self.assertTrue(a["is_stalled"], "wymuszony STALL tura 1")
        self.assertEqual(a["signatures"], 30000, "zero przyrostu w STALL")
        m.step(95.0)
        m.step(95.0)
        m.step(95.0)
        self.assertEqual(a["forced_stall_left"], 0, "STALL wygasa po 3 turach")
        self.assertEqual(len(m.grudges), 1)
        self.assertEqual(m.grudges[0], ("Democracy", -0.03))
        self.assertFalse(m.defeat(0), "ZWALCZ raz na inicjatywe")

    def test_defeat_stall_blocks_growth_for_3_turns(self):
        m = ReferenceModel(self.data["initiatives"], self.data,
                           rng=random.Random(41))
        m.spawn(0)
        a = m.active[0]
        m.defeat(0)
        grown = 0
        for _ in range(3):
            m.step(95.0)
            if not a["is_stalled"]:
                grown += 1
        self.assertEqual(grown, 0, "przez 3 tury wymuszony STALL")
        m.step(95.0)
        self.assertFalse(a["forced_stall_left"] > 0)


class TestP2T5Deadline(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.data = json.loads(CIVIC_JSON.read_text(encoding="utf-8"))

    def test_removal_after_deadline(self):
        m = ReferenceModel(self.data["initiatives"], self.data,
                           threshold=10**12, rng=random.Random(17))
        m.spawn(0)
        ids = {a["id"] for a in m.active}
        for _ in range(20):
            m.step(95.0)
            if not m.active:
                break
        self.assertFalse(m.active, "deadline must clear all (threshold off)")
        for a_id in ids:
            p = next(x for x in self.data["initiatives"] if x["id"] == a_id)
            self.assertIn(p["on_failure_message_pl"], m.rejected, a_id)

    def test_no_negative_deadline(self):
        m = ReferenceModel(self.data["initiatives"], self.data,
                           threshold=10**12, rng=random.Random(19))
        for _ in range(30):
            m.spawn(0)
            m.step(95.0)
            for a in m.active:
                self.assertGreaterEqual(a["deadline_left"], 0)


class TestP2T6Bill(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.data = json.loads(CIVIC_JSON.read_text(encoding="utf-8"))

    def test_threshold_generates_opposition_bill(self):
        m = ReferenceModel(self.data["initiatives"], self.data,
                           threshold=6000, rng=random.Random(23))
        m.spawn(0)
        self.assertTrue(m.active)
        m.step(95.0)
        for _ in range(5):
            m.step(95.0)
        self.assertTrue(m.bills, "threshold hit must deliver a bill")
        for b in m.bills:
            self.assertIn("inicjatywa obywatelska", b)

    def test_below_threshold_no_bill(self):
        m = ReferenceModel(self.data["initiatives"], self.data,
                           threshold=10**12, rng=random.Random(29))
        m.spawn(0)
        for _ in range(5):
            m.step(95.0)
        self.assertFalse(m.bills)


class TestP2CodePresence(unittest.TestCase):
    """Aktywuje sie po wpisaniu kodu P2 do parliament.hpp/ui.hpp/overlay.cpp."""

    @unittest.skipUnless(_p2_code_present(),
                         "P2 C++ not merged yet (czeka na deploj K1+P1)")
    def setUp(self):
        self.parl = PARLIAMENT.read_text(encoding="utf-8", errors="ignore")
        self.ui = UI.read_text(encoding="utf-8", errors="ignore")
        self.overlay = OVERLAY.read_text(encoding="utf-8", errors="ignore")

    def test_struct_and_vector(self):
        self.assertIn("struct CivicInitiative", self.parl)
        self.assertIn("active_civic_initiatives", self.parl)

    def test_functions_present(self):
        for fn in ("load_civic_initiatives_data", "spawn_civic_initiatives",
                   "step_civic_initiatives"):
            self.assertIn(fn, self.parl, fn)

    def test_save_prefix_cit(self):
        self.assertRegex(self.parl, r'cit\|')

    def test_act_codes_238_240(self):
        for code in ("ACT_CIVIC_INITIATIVES_OPEN = 238",
                     "ACT_CIVIC_INITIATIVES_CLOSE = 239",
                     "ACT_CIVIC_INITIATIVES_SUPPORT = 240"):
            self.assertIn(code, self.ui, code)

    def test_hook_replaced_in_overlay(self):
        self.assertIn("step_civic_initiatives", self.overlay)
        self.assertNotIn("step_citizen_initiative(live_pols)", self.overlay)


if __name__ == "__main__":
    unittest.main()
