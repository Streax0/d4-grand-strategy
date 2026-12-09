# REKONSTRUKCJA z raportu archive/2026-12-06-1312-bug-hunter-installer-v1-resub-fix.md
# Test regresyjny dla install_d4gse_full.py::deploy_mod_files
# 4 testy: surowa sciezka backslash, injekcja po [config], case-insensitive, end-to-end

import os
import re
import shutil
import tempfile
import unittest
from pathlib import Path

# Import z modułu instalatora
import sys
sys.path.insert(0, str(Path(__file__).parent.parent / "src" / "companion"))
from install_d4gse_full import deploy_mod_files, rewrite_config_path


class TestRewriteConfigPath(unittest.TestCase):
    """Helper rewrite_config_path: lambda replacement zamiast re.sub z backslash."""

    def test_existing_path_line(self):
        """Istniejaca linia path = z surowa sciezka backslash (dawniej re.error)."""
        config = "path = C:\\Users\\test\\old_path\\mods\\d4gse"
        norm_path = "C:/Users/test/new_path/mods/d4gse"
        result = rewrite_config_path(config, norm_path)
        # Powinna zamienic sciezke na znormalizowana
        self.assertIn("path = C:/Users/test/new_path/mods/d4gse", result)
        # Nie powinno byc backslashy
        self.assertNotIn("\\", result)

    def test_injection_after_config(self):
        """Injekcja po [config] gdy brak linii path =."""
        config = "[config]\nother_setting=value"
        norm_path = "C:/test/path"
        result = rewrite_config_path(config, norm_path)
        self.assertIn("[config]", result)
        self.assertIn("path = C:/test/path", result)

    def test_case_insensitive_path(self):
        """Case-insensitive PATH = (duze litery)."""
        config = "PATH = C:\\old\\path"
        norm_path = "C:/new/path"
        result = rewrite_config_path(config, norm_path)
        self.assertIn("path = C:/new/path", result)
        # Powinno znormalizowac naglowek do malej litery
        self.assertNotIn("PATH =", result)

    def test_single_result_line(self):
        """Pojedyncza linia wynikowa (nie duplikaty)."""
        config = "path = old\npath = very_old"
        norm_path = "C:/new/path"
        result = rewrite_config_path(config, norm_path)
        # Powinno byc tylko jedna linia path =
        path_lines = [l for l in result.split('\n') if l.strip().startswith('path =')]
        self.assertEqual(len(path_lines), 1)


class TestDeployModFiles(unittest.TestCase):
    """End-to-end deploy_mod_files do katalogu tymczasowego."""

    def setUp(self):
        self.temp_dir = tempfile.mkdtemp()
        self.source_dir = Path(self.temp_dir) / "source"
        self.target_dir = Path(self.temp_dir) / "target"
        self.source_dir.mkdir()
        self.target_dir.mkdir()

    def tearDown(self):
        shutil.rmtree(self.temp_dir, ignore_errors=True)

    def test_end_to_end_deploy(self):
        """Pelne deploy_mod_files(source -> target) z poprawna linia path =."""
        # Utworz pliki zrodlowe
        config_content = "[config]\nversion=1.0"
        (self.source_dir / "config.txt").write_text(config_content)
        
        # Utworz katalogi w strukturze oczekiwanej przez deploy_mod_files
        # d4gse jest kopiowany z src_root/data/d4gse
        data_d4gse_dir = self.source_dir / "data" / "d4gse"
        data_d4gse_dir.mkdir(parents=True)
        (data_d4gse_dir / "test_file.txt").write_text("test")
        (data_d4gse_dir / "test.json").write_text('{"test": true}')
        
        # translations sa kopiowane z src_root/translations
        translations_dir = self.source_dir / "translations"
        translations_dir.mkdir()
        (translations_dir / "pl.txt").write_text("Polski")

        # Wywolaj deploy
        deploy_mod_files(self.source_dir, self.target_dir)

        # Sprawdz config.txt
        config_path = self.target_dir / "config.txt"
        self.assertTrue(config_path.exists())
        config_result = config_path.read_text()
        self.assertIn("path =", config_result)
        # Sciezka powinna byc znormalizowana (forward slash)
        self.assertNotIn("\\", config_result)

        # Sprawdz kopiowanie katalogow
        # d4gse jest kopiowany do target/data/d4gse
        self.assertTrue((self.target_dir / "data" / "d4gse" / "test_file.txt").exists())
        self.assertTrue((self.target_dir / "data" / "d4gse" / "test.json").exists())
        # translations sa kopiowane do target/translations
        self.assertTrue((self.target_dir / "translations" / "pl.txt").exists())


class TestBugHunterRegression(unittest.TestCase):
    """Test regresyjny dla bleda re.error: bad escape \\U."""

    def test_raw_backslash_path_causes_no_error(self):
        """Surowa sciezka Windows NIE powinna powodowac re.error."""
        # To dawniej powodowalo: re.error: bad escape \U at position 9
        config = "path = C:\\Users\\test\\mods\\d4gse"
        norm_path = "C:/normalized/path"
        
        # Nie powinien rzucic wyjatku
        try:
            result = rewrite_config_path(config, norm_path)
            self.assertIsInstance(result, str)
        except re.error as e:
            self.fail(f"re.error should not be raised: {e}")


if __name__ == '__main__':
    unittest.main()
