# REKONSTRUKCJA z raportu archive/2026-12-05-1933-kappi-gui-overall-improvement.md
# Test pledge cross-sync - weryfikacja istniejacej struktury ElectionPledge
# i spójności z formatem save pledge|

import sys
from pathlib import Path

# Import z modułów
sys.path.insert(0, str(Path(__file__).parent.parent / "src" / "native_d4gse"))


def test_election_pledge_struct():
    """Weryfikacja struktury ElectionPledge w d4gse_parliament.hpp."""
    parl_path = Path(__file__).parent.parent / "src" / "native_d4gse" / "d4gse_parliament.hpp"
    if not parl_path.exists():
        parl_path = Path(__file__).parent.parent / "d4gse_parliament.hpp"
    
    content = parl_path.read_text(encoding="utf-8")
    
    # Sprawdz, ze istnieje struktura ElectionPledge
    assert "ElectionPledge" in content, "Brakuje struktury ElectionPledge"
    
    # Sprawdz kluczowe pola
    required_fields = [
        "id",
        "title_pl",
        "policy_id",
        "fulfilled",
        "turn_created",
        "turn_fulfilled",
        "voter_impact",
        "game_pledge_name",
        "game_fulfilled"
    ]
    
    for field in required_fields:
        assert field in content, f"Brakuje pola {field} w ElectionPledge"
    
    print("PASS: Struktura ElectionPledge poprawna")


def test_pledges_vector():
    """Weryfikacja, ze ParliamentEngine ma wektor pledges."""
    parl_path = Path(__file__).parent.parent / "src" / "native_d4gse" / "d4gse_parliament.hpp"
    if not parl_path.exists():
        parl_path = Path(__file__).parent.parent / "d4gse_parliament.hpp"
    
    content = parl_path.read_text(encoding="utf-8")
    
    # Sprawdz wektor pledges
    assert "std::vector<ElectionPledge> pledges" in content, "Brakuje wektora pledges"
    
    print("PASS: Wektor pledges obecny")


def test_pledge_save_format():
    """Weryfikacja formatu save pledge| w try_restore_saved_state."""
    parl_path = Path(__file__).parent.parent / "src" / "native_d4gse" / "d4gse_parliament.hpp"
    if not parl_path.exists():
        parl_path = Path(__file__).parent.parent / "d4gse_parliament.hpp"
    
    content = parl_path.read_text(encoding="utf-8")
    
    # Sprawdz zapis pledges
    assert '"pledge|"' in content, "Brakuje formatu save pledge|"
    
    # Sprawdz, ze zapisuje pole id, title_pl, policy_id, fulfilled, turn_created, turn_fulfilled, voter_impact
    pledge_save_fields = ["pledge.id", "pledge.title_pl", "pledge.policy_id", 
                          "pledge.fulfilled", "pledge.turn_created", "pledge.turn_fulfilled",
                          "pledge.voter_impact"]
    for field in pledge_save_fields:
        assert field in content, f"Brakuje pola {field} w zapisie pledge|"
    
    print("PASS: Format save pledge| poprawny")


def test_pledge_load_format():
    """Weryfikacja parsowania pledge| w try_restore_saved_state."""
    parl_path = Path(__file__).parent.parent / "src" / "native_d4gse" / "d4gse_parliament.hpp"
    if not parl_path.exists():
        parl_path = Path(__file__).parent.parent / "d4gse_parliament.hpp"
    
    content = parl_path.read_text(encoding="utf-8")
    
    # Sprawdz, ze parsuje pledge|
    assert '"pledge|"' in content or "ln.rfind(\"pledge|\"" in content, "Brakuje parsowania pledge|"
    
    # Sprawdz, ze tworzona jest ElectionPledge
    assert "restored.game_pledge_name" in content, "Brakuje odtwarzania game_pledge_name"
    
    print("PASS: Format load pledge| poprawny")


def test_pledge_initialization():
    """Weryfikacja inicjalizacji pledges w init_cabinet_and_pledges."""
    parl_path = Path(__file__).parent.parent / "src" / "native_d4gse" / "d4gse_parliament.hpp"
    if not parl_path.exists():
        parl_path = Path(__file__).parent.parent / "d4gse_parliament.hpp"
    
    content = parl_path.read_text(encoding="utf-8")
    
    # Sprawdz funcje init_cabinet_and_pledges
    assert "init_cabinet_and_pledges" in content, "Brakuje init_cabinet_and_pledges"
    
    # Sprawdz inicjalizacje pledges
    assert "pledges = {" in content, "Brakuje inicjalizacji pledges"
    
    print("PASS: Inicjalizacja pledges poprawna")


def test_pledge_clear_on_election():
    """Weryfikacja, ze pledges sa czyszczone przy nowej kampanii."""
    parl_path = Path(__file__).parent.parent / "src" / "native_d4gse" / "d4gse_parliament.hpp"
    if not parl_path.exists():
        parl_path = Path(__file__).parent.parent / "d4gse_parliament.hpp"
    
    content = parl_path.read_text(encoding="utf-8")
    
    # Sprawdz czyszczenie pledges
    assert "pledges.clear()" in content, "Brakuje pledges.clear()"
    
    print("PASS: Czyszczenie pledges poprawne")


if __name__ == '__main__':
    print("Running pledge sync tests...")
    test_election_pledge_struct()
    test_pledges_vector()
    test_pledge_save_format()
    test_pledge_load_format()
    test_pledge_initialization()
    test_pledge_clear_on_election()
    print("\nAll pledge sync tests passed!")
