"""K2/K3 — dane tierow polityk (spec 2300 sekcje K2/K3).

Pliki: data/d4gse/policies_{ogolne,regionalne,krajowe}.json + tagi w
country_presets.json. Run: python -m unittest tests.test_policy_tiers_data
"""
from __future__ import annotations

import csv
import io
import json
import re
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
D4 = REPO / "data" / "d4gse"
OGOLNE = D4 / "policies_ogolne.json"
REGIONALNE = D4 / "policies_regionalne.json"
KRAJOWE = D4 / "policies_krajowe.json"
PRESETS = D4 / "country_presets.json"
FAMILIES = D4 / "policy_families.csv"
MOD_POLICIES = REPO / "data" / "simulation" / "policies.csv"
GAME_POLICIES = Path(r"C:\Program Files (x86)\Steam\steamapps\common"
                     r"\Democracy 4\data\simulation\policies.csv")
GAME_SLIDERS = Path(r"C:\Program Files (x86)\Steam\steamapps\common"
                    r"\Democracy 4\data\simulation\sliders.csv")
WORLD_SLIDERS = Path(r"C:\Program Files (x86)\Steam\steamapps\workshop\content"
                     r"\1410710\3569286199\data\simulation\sliders.csv")
ANNEX = Path(r"C:\Users\damia\OpenBot\Shared\DEM4-Pipeline\archive"
             r"\2026-12-07-planner-policies-workshop-annex.csv")
WORLD_HPP = REPO / "src" / "native_d4gse" / "d4gse_world.hpp"

VALID_DEPTS = {"ECONOMY", "PUBLICSERVICES", "LAWANDORDER", "TAX",
               "TRANSPORT", "FOREIGNPOLICY", "WELFARE"}
GLOBAL_PREREQS = {"", "_prereq_sovereign_currency", "_prereq_reserve_currency",
                  "_prereq_nuclear_tech", "_prereq_mining_industry",
                  "_prereq_has_coast", "_prereq_wmd"}
EFFECT_TARGET_RE = re.compile(r"^[A-Za-z_0-9]+$")
EQUATION_RE = re.compile(r"^[0-9+\-*/().x^,\s]+$")
POLICY_ID_RE = re.compile(r"^[A-Za-z_][A-Za-z_0-9]*$")


def _policy_names(path: Path) -> set:
    names = set()
    if not path.is_file():
        return names
    for line in path.read_text(encoding="utf-8", errors="ignore").splitlines():
        if not line.startswith("#"):
            continue
        row = next(csv.reader(io.StringIO(line)))
        if len(row) > 1 and row[1].strip():
            names.add(row[1].strip())
    return names


def _effect_targets(path: Path) -> set:
    targets = set()
    if not path.is_file():
        return targets
    for line in path.read_text(encoding="utf-8", errors="ignore").splitlines():
        if "#Effects" not in line:
            continue
        for m in re.finditer(r'"([A-Za-z_0-9]+),', line.split("#Effects", 1)[1]):
            targets.add(m.group(1))
    return targets


def _slider_names(path: Path) -> set:
    names = set()
    if not path.is_file():
        return names
    for line in path.read_text(encoding="utf-8", errors="ignore").splitlines():
        row = next(csv.reader(io.StringIO(line)))
        if len(row) > 1 and row[1].strip():
            names.add(row[1].strip().lower())
    return names


def _canonical_keys():
    """Klucze kanoniczne: return "x" z canonical_country_id + klucze presets
    niebedace aliasami (jak w teście D-3 K1)."""
    keys, aliases = set(), set()
    text = WORLD_HPP.read_text(encoding="utf-8", errors="ignore")
    fn = text[text.find("canonical_country_id(const std::string"):]
    for m in re.finditer(r'return "([a-z0-9_]+)"', fn):
        keys.add(m.group(1))
    for m in re.finditer(r'raw == "([a-z0-9_]+)"', fn):
        aliases.add(m.group(1))
    return keys, aliases


class TestPolicyTiers(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tiers = {
            "ogolne": json.loads(OGOLNE.read_text(encoding="utf-8")),
            "regionalne": json.loads(REGIONALNE.read_text(encoding="utf-8")),
            "krajowe": json.loads(KRAJOWE.read_text(encoding="utf-8")),
        }
        cls.presets = json.loads(PRESETS.read_text(encoding="utf-8"))
        with FAMILIES.open(encoding="utf-8") as fh:
            cls.families = {r["family_id"] for r in csv.DictReader(fh)}
        cls.all_policies = (_policy_names(MOD_POLICIES)
                            | _policy_names(GAME_POLICIES))
        # H1/K4: emisja CSV (build_tier_policies_csv.py) dopisuje tierowe
        # polityki do policies.csv — manifest je oznacza, nie sa kolizja.
        manifest = D4 / "policies_tiers_emitted.json"
        cls.emitted = set()
        if manifest.is_file():
            man = json.loads(manifest.read_text(encoding="utf-8"))
            for ids in man.get("files", {}).values():
                cls.emitted.update(ids)
            cls.all_policies -= cls.emitted
        cls.neurons = (_effect_targets(MOD_POLICIES)
                       | _effect_targets(GAME_POLICIES))
        # neurony z definicji workshopowych (world = wlaczony mod)
        ws_idx = Path(r"C:\Users\damia\OpenBot\Agents"
                      r"\agent-211f6949-dbb4-4e44-8fd8-98fdc90472ca"
                      r"\workshop_index.json")
        if ws_idx.is_file():
            idx = json.loads(ws_idx.read_text(encoding="utf-8"))
            for variants in idx.values():
                for v in variants:
                    for e in v.get("effects", []):
                        if e.get("target"):
                            cls.neurons.add(e["target"])
        cls.sliders = (_slider_names(GAME_SLIDERS)
                       | _slider_names(WORLD_SLIDERS))
        cls.canonical, cls.aliases = _canonical_keys()
        cls.canonical |= {k for k in cls.presets if k not in cls.aliases}
        cls.preset_tags = {t for v in cls.presets.values()
                           for t in v.get("tags", [])}
        cls.annex = {}
        if ANNEX.is_file():
            with ANNEX.open(encoding="utf-8-sig") as fh:
                for row in csv.DictReader(fh):
                    cls.annex[row["policy_id"]] = row["kategoria_propozycja"]

    def _all_entries(self):
        for tier, doc in self.tiers.items():
            for p in doc["policies"]:
                yield tier, p

    def _check_common(self, tier, p):
        pid = p["id"]
        self.assertRegex(pid, POLICY_ID_RE, f"{tier}/{pid}: zle id")
        self.assertNotIn(pid, self.all_policies,
                         f"{tier}/{pid}: kolizja z policies.csv (mod/gra)")
        self.assertIn(p["family"], self.families,
                      f"{tier}/{pid}: nieznana rodzina {p['family']}")
        self.assertIn(p["department"], VALID_DEPTS,
                      f"{tier}/{pid}: zly department {p['department']}")
        self.assertTrue(p["name"] and p["name_pl"],
                        f"{tier}/{pid}: brak name/name_pl")
        self.assertTrue(p["description"] and p["description_pl"],
                        f"{tier}/{pid}: brak description/description_pl")
        self.assertTrue(p["effects"], f"{tier}/{pid}: puste effects")
        for e in p["effects"]:
            self.assertTrue(EFFECT_TARGET_RE.match(e["target"]),
                            f"{tier}/{pid}: zly target {e['target']}")
            self.assertIn(e["target"], self.neurons,
                          f"{tier}/{pid}: nieznany neuron {e['target']}")
            self.assertTrue(EQUATION_RE.match(e["equation"]),
                            f"{tier}/{pid}: zle rownanie {e['equation']}")
        for pr in p["prereqs"]:
            self.assertTrue(pr.startswith("_prereq_"),
                            f"{tier}/{pid}: zly prereq {pr}")

    def test_counts(self):
        self.assertGreaterEqual(len(self.tiers["ogolne"]["policies"]), 16)
        self.assertLessEqual(len(self.tiers["ogolne"]["policies"]), 24)
        self.assertGreaterEqual(len(self.tiers["regionalne"]["policies"]), 20)
        self.assertLessEqual(len(self.tiers["regionalne"]["policies"]), 30)
        self.assertGreaterEqual(len(self.tiers["krajowe"]["policies"]), 10)
        self.assertLessEqual(len(self.tiers["krajowe"]["policies"]), 15)

    def test_schema_version_and_tier(self):
        for tier, doc in self.tiers.items():
            self.assertEqual(doc["schema_version"], 1, tier)
            self.assertEqual(doc["tier"], tier)
            self.assertTrue(doc["policies"], tier)

    def test_unique_ids_across_tiers(self):
        ids = [p["id"] for _, p in self._all_entries()]
        self.assertEqual(len(ids), len(set(ids)),
                         "duplikaty id miedzy tiery")

    def test_common_fields(self):
        for tier, p in self._all_entries():
            self._check_common(tier, p)

    def test_ogolne_from_bez_decyzji_and_global_prereqs(self):
        for p in self.tiers["ogolne"]["policies"]:
            self.assertEqual(self.annex.get(p["annex_id"]), "BEZ_DECYZJI",
                             f"{p['id']}: nie z BEZ_DECYZJI")
            for pr in p["prereqs"]:
                self.assertIn(pr, GLOBAL_PREREQS,
                              f"{p['id']}: prereq {pr} nie jest globalny")
            self.assertEqual(p["tags"], ["ogolne"])
            self.assertTrue(p["source"].startswith("workshop:"))

    def test_regionalne_tags_and_prereqs(self):
        for p in self.tiers["regionalne"]["policies"]:
            self.assertEqual(len(p["prereqs"]), 1, p["id"])
            pre = p["prereqs"][0]
            self.assertRegex(pre, r"^_prereq_tag_[a-z_]+$", p["id"])
            bloc = pre.removeprefix("_prereq_tag_")
            self.assertEqual(p["country_tags"], [bloc], p["id"])
            self.assertIn(bloc, self.preset_tags,
                          f"{p['id']}: tag {bloc} nieobecny w presets")
            self.assertIn("regionalne", p["tags"])
            self.assertIn(f"regionalne_{bloc}", p["tags"])

    def test_krajowe_tags_and_prereqs(self):
        for p in self.tiers["krajowe"]["policies"]:
            self.assertEqual(len(p["prereqs"]), 1, p["id"])
            pre = p["prereqs"][0]
            self.assertRegex(pre, r"^_prereq_country_[a-z_]+$", p["id"])
            cc = pre.removeprefix("_prereq_country_")
            self.assertEqual(p["country"], cc, p["id"])
            self.assertIn(cc, self.canonical,
                          f"{p['id']}: {cc} nie jest kluczem kanonicznym")
            tag = f"krajowe_{cc}"
            self.assertIn(tag, self.preset_tags,
                          f"{p['id']}: tag {tag} nieobecny w presets")
            self.assertIn(tag, p["country_tags"])

    def test_ogolne_sliders_known(self):
        for p in self.tiers["ogolne"]["policies"]:
            sl = p["slider"].strip().lower()
            if sl and sl != "default":
                self.assertIn(sl, self.sliders,
                              f"{p['id']}: nieznany slider {sl}")

    def test_preset_tags_only_canonical(self):
        aliases = {"polska", "niemcy", "britain", "united_kingdom",
                   "united_states", "slowacja", "korea", "south_korea"}
        for k, v in self.presets.items():
            if "tags" not in v:
                continue
            self.assertIn(k, self.canonical, f"{k}: tags na niekanonicznym")
            self.assertNotIn(k, aliases, f"{k}: alias z tags")


if __name__ == "__main__":
    unittest.main()
