"""
tests/test_native_architecture.py
Verification tests for verified Democracy 4 v1.67 RVAs/offsets,
amendment/repeal bill proposal detection, and native winmm.dll installer checks.
"""

import struct
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import install_d4gse_full as installer
from src.companion.memory_bridge import MemoryBridge
from src.companion.parser import PolicyState


class TestNativeArchitecture(unittest.TestCase):
    """Verify binary RVAs, policy state transitions, and native installer checks."""

    def test_memory_bridge_verified_rvas(self):
        with patch.object(MemoryBridge, "connect", return_value=False):
            bridge = MemoryBridge()
        self.assertEqual(bridge.vtable_rva, 0x2BD928)
        self.assertEqual(bridge.policy_mgr_rva, 0x3100A4)
        self.assertEqual(bridge.pol_cap_rva, 0x3102A8)

    def test_has_pending_proposal_covers_new_amend_and_repeal(self):
        new_pol = PolicyState(name="CarbonTax", val=0.0, targ=0.5, active=1, activehistory=[0])
        amend_pol = PolicyState(name="HealthCare", val=0.2, targ=0.9, active=1, activehistory=[1])
        unchanged = PolicyState(name="PoliceForce", val=0.5, targ=0.5, active=1, activehistory=[1])
        repeal_pol = PolicyState(name="StateRailways", val=0.4, targ=0.0, active=0, activehistory=[1])

        self.assertTrue(new_pol.has_pending_proposal)
        self.assertTrue(amend_pol.has_pending_proposal)
        self.assertFalse(unchanged.has_pending_proposal)
        self.assertTrue(repeal_pol.has_pending_proposal)

    def test_installer_verifies_native_winmm_bundle(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            game_dir = root / "game"
            mod_dir = root / "mod"
            (game_dir).mkdir(parents=True)
            (mod_dir / "data" / "simulation").mkdir(parents=True)
            (mod_dir / "data" / "d4gse").mkdir(parents=True)
            (mod_dir / "src" / "companion" / "dashboard").mkdir(parents=True)

            (mod_dir / "data" / "simulation" / "policies.csv").write_text(",name\n#,Test\n", encoding="utf-8")
            (mod_dir / "data" / "d4gse" / "country_presets.json").write_text('{"poland":{"seats":460}}', encoding="utf-8")
            art_rows = ["id,tytul_pl,efekt,wartosc,entrenchment"] + [f"A{i:02d},Art {i},quorum_pct,50,0" for i in range(1, 51)]
            (mod_dir / "data" / "d4gse" / "constitution_articles.csv").write_text("\n".join(art_rows) + "\n", encoding="utf-8")
            (mod_dir / "src" / "companion" / "dashboard" / "app.py").write_text("# app\n", encoding="utf-8")
            (mod_dir / "Launch_D4GSE.bat").write_text("@echo off\n", encoding="utf-8")
            (mod_dir / "d4gse_native_overlay.dll").write_bytes(b"MZ")

            # Valid-sized mock PE header (x86 Machine 0x014C)
            exe_bytes = bytearray(installer.SUPPORTED_DEMOCRACY4_EXE_SIZE)
            exe_bytes[0:2] = b"MZ"
            struct.pack_into("<I", exe_bytes, 0x3C, 0x80)
            exe_bytes[0x80:0x86] = b"PE\x00\x00\x4C\x01"
            (game_dir / "Democracy4.exe").write_bytes(exe_bytes)
            (game_dir / "winmm.dll").write_bytes(b"MZ")
            (game_dir / "d4gse_native_overlay.dll").write_bytes(b"MZ")
            (game_dir / "d4gse_paths.ini").write_text("[D4GSE]\n", encoding="utf-8")

            info = installer.verify_installation(mod_dir, game_dir=game_dir)
            self.assertTrue(info["valid"])
            self.assertTrue(info["native_game"])
            self.assertTrue(installer.is_supported_game_build(game_dir))


if __name__ == "__main__":
    unittest.main()
