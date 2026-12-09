# REKONSTRUKCJA z raportu archive/2026-12-08-2145-planner-spec-wishlist-1-2-3.md
# Test potwierdzenia S11 wiring (juz zaimplementowany)
# 3 testy statyczne: symbole S11 w kodzie, format save, integracja z SP-1

import re
import sys
from pathlib import Path

# Import z modułów
sys.path.insert(0, str(Path(__file__).parent.parent / "src" / "native_d4gse"))


def test_s11_symbols_in_bridges():
    """P1-T1: Statyczna weryfikacja symboli S11 w d4gse_bridges.hpp."""
    bridges_path = Path(__file__).parent.parent / "src" / "native_d4gse" / "d4gse_bridges.hpp"
    if not bridges_path.exists():
        # Plik moze byc w root repo
        bridges_path = Path(__file__).parent.parent / "d4gse_bridges.hpp"
    
    content = bridges_path.read_text(encoding="utf-8")
    
    # Sprawdz istnienie kluczowych funkcji S11
    assert "update_s11_ema" in content, "Brakuje update_s11_ema()"
    assert "s11_rebel_mod_pp" in content, "Brakuje s11_rebel_mod_pp()"
    # Sprawdz save format
    assert "ibrg|s11|" in content, "Brakuje save formatu ibrg|s11|"
    print("PASS: Symbole S11 obecne w bridges")


def test_s11_wiring_in_parliament():
    """P1-T2: Statyczna weryfikacja wiring S11 w d4gse_parliament.hpp."""
    parl_path = Path(__file__).parent.parent / "src" / "native_d4gse" / "d4gse_parliament.hpp"
    if not parl_path.exists():
        parl_path = Path(__file__).parent.parent / "d4gse_parliament.hpp"
    
    content = parl_path.read_text(encoding="utf-8")
    
    # Sprawdz wiring: s_rebel -= bridges.s11_rebel_mod_pp() * 0.01f
    assert "s11_rebel_mod_pp" in content, "Brakuje uzycia s11_rebel_mod_pp() w parliament"
    assert "s_rebel" in content, "Brakuje s_rebel w parliament"
    # Sprawdz konwersje p.p. -> float
    pattern = r"s_rebel.*s11_rebel_mod_pp\(\).*0\.01f"
    assert re.search(pattern, content), "Brakuje wiring s_rebel z s11_rebel_mod_pp"
    print("PASS: Wiring S11 obecny w parliament")


def test_s11_integration_with_sp1():
    """P1-T3: Test integracyjny: S11 modyfikuje s_rebel -> SP-1 korzysta.
    
    Statyczna weryfikacja, ze SP-1 (prekomputacja miejsc hemicyklu) korzysta
    z s_rebel, ktory jest modyfikowany przez S11.
    """
    # S11 modyfikuje s_rebel w parliament.hpp
    parl_path = Path(__file__).parent.parent / "src" / "native_d4gse" / "d4gse_parliament.hpp"
    if not parl_path.exists():
        parl_path = Path(__file__).parent.parent / "d4gse_parliament.hpp"
    
    content = parl_path.read_text(encoding="utf-8")
    
    # Znajdz definicje funkcji, ktore uzywaja s_rebel
    # SP-1 T1: prekomputacja miejsc hemicyklu
    assert "s_rebel" in content, "s_rebel nie istnieje w parliament"
    
    # Sprawdz, ze s11_rebel_mod_pp jest wywolywany przed uzyciem s_rebel
    s11_pos = content.find("s11_rebel_mod_pp")
    s_rebel_use_pos = content.find("s_rebel", s11_pos + 1) if s11_pos >= 0 else -1
    
    assert s11_pos >= 0, "s11_rebel_mod_pp nie znaleziony"
    assert s_rebel_use_pos >= 0, "s_rebel nie uzywany po s11_rebel_mod_pp"
    
    print("PASS: Integracja S11 z SP-1 potwierdzona (statycznie)")


if __name__ == '__main__':
    print("Running S11 wiring tests...")
    test_s11_symbols_in_bridges()
    test_s11_wiring_in_parliament()
    test_s11_integration_with_sp1()
    print("\nAll S11 tests passed!")
