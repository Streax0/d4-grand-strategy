"""
tests/test_installer_v2.py
Behaviour tests for src/companion/installer_v2.py.

Recreated from the installer's behaviour after the original file was lost
(opti 2340).  Everything runs on temporary directories — no live install is
performed and Democracy4.exe is never touched:

  - rglob of data/d4gse: a NEW JSON dropped into data/d4gse propagates to the
    game/mod dirs with no manual file list (Fala C auto-scope),
  - SHA-256 idempotency: second run is a byte-for-byte no-op (rc=0),
  - verify_propagation fail-fast: missing/tampered files are reported and
    main_cli --install returns rc=1,
  - mod_status.ini registration idempotency + uninstall reverse step,
  - manifest revert (reverse_apply_manifest).
"""

import importlib.util
import json
import os
import unittest
from pathlib import Path
from unittest import mock

REPO_ROOT = Path(__file__).resolve().parents[1]
_SPEC = importlib.util.spec_from_file_location(
    "installer_v2", REPO_ROOT / "src" / "companion" / "installer_v2.py"
)
installer_v2 = importlib.util.module_from_spec(_SPEC)
_SPEC.loader.exec_module(installer_v2)


def make_src_root(tmp: Path) -> Path:
    """A minimal but complete mod source tree (config, data, translations)."""
    src = tmp / "src_root"
    (src / "data" / "simulation").mkdir(parents=True)
    (src / "data" / "d4gse" / "deep" / "nested").mkdir(parents=True)
    (src / "translations").mkdir()
    (src / "svg").mkdir()
    (src / "config.txt").write_text("[config]\nname = d4gse\n", encoding="utf-8")
    (src / "data" / "simulation" / "policies.csv").write_text("id,name\n", encoding="utf-8")
    (src / "data" / "d4gse" / "economy.json").write_text(
        '{"module": "economy"}', encoding="utf-8")
    (src / "data" / "d4gse" / "deep" / "nested" / "defence.json").write_text(
        '{"module": "defence"}', encoding="utf-8")
    (src / "translations" / "ui.csv").write_text("key,en\n", encoding="utf-8")
    (src / "svg" / "icon.svg").write_text("<svg/>", encoding="utf-8")
    return src


def plan_paths(plan):
    return {e["path"]: e for e in plan}


class TestHashIdempotency(unittest.TestCase):
    """copy_if_differs / write_if_differs compare SHA-256 (or exact bytes)."""

    def setUp(self):
        import tempfile
        self.tmp = Path(tempfile.mkdtemp(prefix="d4gse_inst_v2_"))

    def test_copy_if_differs_only_when_hash_differs(self):
        src = self.tmp / "a.bin"
        dst = self.tmp / "sub" / "a.bin"
        src.write_bytes(b"payload-v1")
        self.assertTrue(installer_v2.copy_if_differs(src, dst))
        self.assertEqual(installer_v2.sha256_file(dst),
                         installer_v2.sha256_file(src))
        # Same content -> no copy.
        self.assertFalse(installer_v2.copy_if_differs(src, dst))
        # Changed content -> copy again.
        src.write_bytes(b"payload-v2")
        self.assertTrue(installer_v2.copy_if_differs(src, dst))
        self.assertEqual(installer_v2.sha256_file(dst),
                         installer_v2.sha256_file(src))

    def test_write_if_differs_is_byte_exact(self):
        dst = self.tmp / "x.ini"
        self.assertTrue(installer_v2.write_if_differs(dst, "a=1\nb=2\n"))
        self.assertEqual(dst.read_bytes(), b"a=1\nb=2\n")
        # CRLF on disk is NOT treated as up to date (verify compares raw bytes).
        dst.write_bytes(b"a=1\r\nb=2\r\n")
        self.assertTrue(installer_v2.write_if_differs(dst, "a=1\nb=2\n"))
        self.assertEqual(dst.read_bytes(), b"a=1\nb=2\n")
        # Identical bytes -> no write.
        self.assertFalse(installer_v2.write_if_differs(dst, "a=1\nb=2\n"))


class TestSurfaceAInstall(unittest.TestCase):
    """Install to a fake My Games root (game_dir=None: Surface B skipped)."""

    def setUp(self):
        import tempfile
        self.tmp = Path(tempfile.mkdtemp(prefix="d4gse_inst_v2_"))
        self.src = make_src_root(self.tmp)
        self.my_games = self.tmp / "My Games" / "Democracy4"
        self.mod_dir = self.my_games / "mods" / "d4gse"

    def do_install(self, dry_run=False):
        return installer_v2.do_install(self.my_games, None, dry_run=dry_run,
                                       src_root=self.src)

    def test_plan_surface_a_includes_data_d4gse_rglob(self):
        plan = installer_v2.plan_surface_a(self.src, self.mod_dir)
        paths = plan_paths(plan)
        self.assertIn("data/d4gse/economy.json", paths)
        self.assertIn("data/d4gse/deep/nested/defence.json", paths)
        self.assertEqual(paths["data/d4gse/economy.json"]["action"], "add")
        self.assertIn("config.txt", paths)
        self.assertIn("data/simulation/policies.csv", paths)

    def test_install_creates_files_and_registers_mod(self):
        report = self.do_install()
        self.assertEqual(report["errors"], [])
        self.assertGreater(report["surface_a_copied"], 0)
        self.assertTrue((self.mod_dir / "config.txt").is_file())
        self.assertTrue((self.mod_dir / "data" / "d4gse" / "economy.json").is_file())
        self.assertTrue(
            (self.mod_dir / "data" / "d4gse" / "deep" / "nested" / "defence.json").is_file())
        # mod_status.ini: d4gse registered under [config].
        ini = (self.my_games / "mod_status.ini").read_text(encoding="utf-8")
        self.assertIn("[config]", ini)
        self.assertIn("d4gse", ini)
        # config.txt got the rewritten mod path.
        cfg = (self.mod_dir / "config.txt").read_text(encoding="utf-8")
        self.assertIn("path = ", cfg)
        # Install log written.
        self.assertTrue((self.mod_dir / installer_v2.INSTALL_LOG_NAME).is_file())

    def test_second_install_is_byte_for_byte_noop(self):
        self.do_install()
        snap = {}
        for p in sorted(self.mod_dir.rglob("*")):
            if p.name == installer_v2.INSTALL_LOG_NAME:
                continue  # rewritten by every run (fresh timestamp), not part of the plan
            if p.is_file():
                st = p.stat()
                snap[p.relative_to(self.mod_dir).as_posix()] = (
                    p.read_bytes(), st.st_mtime_ns)
        report = self.do_install()
        self.assertEqual(report["surface_a_copied"], 0)
        self.assertEqual(report["surface_a_plan"], [])
        self.assertEqual(report["errors"], [])
        for rel, (data, mtime) in snap.items():
            p = self.mod_dir / rel
            self.assertEqual(p.read_bytes(), data, rel)
            self.assertEqual(p.stat().st_mtime_ns, mtime, rel)

    def test_new_json_auto_scoped_without_manual_entry(self):
        """A NEW JSON in data/d4gse propagates on the next install run."""
        self.do_install()
        self.assertFalse((self.mod_dir / "data" / "d4gse" / "brand_new.json").is_file())
        (self.src / "data" / "d4gse" / "brand_new.json").write_text(
            '{"module": "brand_new"}', encoding="utf-8")
        report = self.do_install()
        self.assertEqual(report["errors"], [])
        self.assertTrue((self.mod_dir / "data" / "d4gse" / "brand_new.json").is_file())
        # Verify passes: propagation complete after the update.
        plan = installer_v2.plan_surface_a(self.src, self.mod_dir)
        self.assertEqual(installer_v2.verify_propagation(plan, self.mod_dir), [])

    def test_dry_run_writes_nothing(self):
        report = self.do_install(dry_run=True)
        self.assertTrue(report["dry_run"])
        self.assertGreater(len(report["surface_a_plan"]), 0)
        self.assertFalse(self.mod_dir.exists())
        self.assertFalse((self.my_games / "mod_status.ini").is_file())


class TestSurfaceBPlan(unittest.TestCase):
    """Game-dir plan (no Democracy4.exe present — read-only plan/apply)."""

    def setUp(self):
        import tempfile
        self.tmp = Path(tempfile.mkdtemp(prefix="d4gse_inst_v2_"))
        self.src = make_src_root(self.tmp)
        self.game_dir = self.tmp / "GameDir"
        self.game_dir.mkdir()
        self.mod_dir = self.tmp / "My Games" / "Democracy4" / "mods" / "d4gse"

    def test_new_json_auto_scoped_in_game_dir(self):
        plan = installer_v2.plan_surface_b(self.src, self.game_dir, self.mod_dir)
        paths = plan_paths(plan)
        self.assertIn("data/d4gse/economy.json", paths)
        self.assertIn("data/d4gse/deep/nested/defence.json", paths)
        self.assertIn("d4gse_paths.ini", paths)
        # Apply and verify: fail-fast returns no problems.
        copied = installer_v2.apply_surface_b(plan, self.game_dir)
        self.assertGreater(copied, 0)
        self.assertTrue((self.game_dir / "data" / "d4gse" / "economy.json").is_file())
        self.assertEqual(installer_v2.verify_propagation(plan, self.game_dir), [])
        # Idempotent: re-plan sees nothing left to do (paths.ini byte-identical).
        plan2 = installer_v2.plan_surface_b(self.src, self.game_dir, self.mod_dir)
        self.assertEqual([e["path"] for e in plan2 if e["action"] != "same"], [])


class TestVerifyPropagationFailFast(unittest.TestCase):

    def setUp(self):
        import tempfile
        self.tmp = Path(tempfile.mkdtemp(prefix="d4gse_inst_v2_"))
        self.src = make_src_root(self.tmp)
        self.mod_dir = self.tmp / "mods" / "d4gse"
        self.plan = installer_v2.plan_surface_a(self.src, self.mod_dir)
        installer_v2.apply_surface_a(self.plan, self.mod_dir)
        self.assertEqual(installer_v2.verify_propagation(self.plan, self.mod_dir), [])

    def test_missing_file_is_reported(self):
        (self.mod_dir / "data" / "d4gse" / "economy.json").unlink()
        problems = installer_v2.verify_propagation(self.plan, self.mod_dir)
        self.assertEqual(problems, ["data/d4gse/economy.json"])

    def test_tampered_file_is_reported(self):
        (self.mod_dir / "data" / "d4gse" / "deep" / "nested" / "defence.json").write_text(
            "{}", encoding="utf-8")
        problems = installer_v2.verify_propagation(self.plan, self.mod_dir)
        self.assertEqual(problems, ["data/d4gse/deep/nested/defence.json"])

    def test_install_returns_errors_and_cli_rc1_when_propagation_fails(self):
        """Silent copy failure must yield report errors and main_cli rc=1."""
        real_copy = installer_v2.copy_if_differs

        def failing_copy(src, dst):
            if Path(src).name == "economy.json":
                return False  # pretend the copy silently failed
            return real_copy(src, dst)

        with mock.patch.object(installer_v2, "copy_if_differs", failing_copy):
            report = installer_v2.do_install(self.tmp / "My Games" / "Democracy4",
                                             None, src_root=self.src)
        self.assertEqual(len(report["errors"]), 1)
        self.assertIn("PROPAGACJA NIEKOMPLETNA", report["errors"][0])
        self.assertIn("data/d4gse/economy.json", report["errors"][0])
        with mock.patch.object(installer_v2, "copy_if_differs", failing_copy):
            rc = installer_v2.main_cli([
                "--install",
                "--my-games", str(self.tmp / "My Games" / "Democracy4"),
                "--game-dir", str(self.tmp / "NoSuchGameDir"),
                "--src-root", str(self.src),
            ])
        self.assertEqual(rc, 1)


class TestModStatusRegisterUnregister(unittest.TestCase):

    def setUp(self):
        import tempfile
        self.tmp = Path(tempfile.mkdtemp(prefix="d4gse_inst_v2_"))
        self.my_games = self.tmp / "My Games" / "Democracy4"
        self.my_games.mkdir(parents=True)
        self.ini = self.my_games / "mod_status.ini"

    def test_register_is_idempotent(self):
        first = installer_v2.register_mod(self.my_games)
        self.assertTrue(first["changed"])
        second = installer_v2.register_mod(self.my_games)
        self.assertFalse(second["changed"])
        lines = self.ini.read_text(encoding="utf-8").splitlines()
        self.assertEqual(lines, ["[config]", "d4gse"])

    def test_register_keeps_existing_content(self):
        self.ini.write_text("[config]\nother_mod\n\n", encoding="utf-8")
        installer_v2.register_mod(self.my_games)
        lines = self.ini.read_text(encoding="utf-8").splitlines()
        self.assertEqual(lines, ["[config]", "d4gse", "other_mod", ""])

    def test_unregister_restores_before_state(self):
        original = "[config]\nother_mod\n"
        self.ini.write_text(original, encoding="utf-8")
        reg = installer_v2.register_mod(self.my_games)
        self.assertTrue(reg["changed"])
        changed = installer_v2.unregister_mod(
            self.my_games, added_lines=reg["added"],
            before_lines=reg["before_lines"])
        self.assertTrue(changed)
        self.assertEqual(self.ini.read_text(encoding="utf-8"), original)
        # Idempotent: second unregister is a no-op.
        self.assertFalse(installer_v2.unregister_mod(
            self.my_games, added_lines=reg["added"],
            before_lines=reg["before_lines"]))


class TestManifestRevert(unittest.TestCase):
    """reverse_apply_manifest: restore replaced files, delete new ones."""

    def test_revert_restores_and_deletes(self):
        import tempfile
        tmp = Path(tempfile.mkdtemp(prefix="d4gse_inst_v2_"))
        root = tmp / "root"
        backup = root / ".d4gse_rollback"
        (backup / "files" / "sub").mkdir(parents=True)
        target_sub = root / "sub"
        target_sub.mkdir(parents=True)
        # existed=True: current content was replaced -> restore saved bytes.
        (backup / "files" / "sub" / "a.txt").write_bytes(b"original")
        (target_sub / "a.txt").write_bytes(b"replaced")
        # existed=False: file is new -> delete on revert.
        (root / "new.txt").write_bytes(b"added")
        (backup / "manifest.json").write_text(json.dumps({
            "files": [
                {"path": "sub/a.txt", "existed": True},
                {"path": "new.txt", "existed": False},
                {"path": "../escape.txt", "existed": True},
            ]}), encoding="utf-8")
        summary = installer_v2.reverse_apply_manifest(root, ".d4gse_rollback")
        self.assertEqual(summary["restored"], 1)
        self.assertEqual(summary["deleted"], 1)
        self.assertEqual((target_sub / "a.txt").read_bytes(), b"original")
        self.assertFalse((root / "new.txt").exists())
        self.assertFalse(backup.exists())


if __name__ == "__main__":
    unittest.main()
