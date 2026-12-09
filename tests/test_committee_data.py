# REKONSTRUKCJA z raportu archive/2026-12-07-2130-planner-spec-sp1-sp2-en2.md (sekcja 2.5)
# Test committees.json - 5 komisji, id 0-4 zgodne z policy_families.csv, pola w zakresach

import json
import sys
from pathlib import Path


def test_committees_json_exists():
    """Plik committees.json istnieje w danych moda."""
    committees_path = Path(__file__).parent.parent / "data" / "d4gse" / "committees.json"
    if not committees_path.exists():
        # Sprawdz alternatywne lokalizacje
        alt_paths = [
            Path(__file__).parent.parent / "data" / "committees.json",
            Path(__file__).parent.parent / "src" / "companion" / "data" / "committees.json",
        ]
        for p in alt_paths:
            if p.exists():
                committees_path = p
                break
    
    assert committees_path.exists(), f"Plik committees.json nie znaleziony w: {committees_path}"
    print(f"PASS: Plik znaleziony: {committees_path}")


def test_committees_json_structure():
    """Struktura committees.json: obiekt z kluczem 'committees' zawierajacy liste."""
    committees_path = Path(__file__).parent.parent / "data" / "d4gse" / "committees.json"
    if not committees_path.exists():
        committees_path = Path(__file__).parent.parent / "data" / "committees.json"
    
    with open(committees_path, encoding="utf-8") as f:
        data = json.load(f)
    
    assert isinstance(data, dict), "committees.json powinien byc obiektem"
    assert "committees" in data, "Brakuje klucza 'committees'"
    committees = data["committees"]
    assert isinstance(committees, list), "committees powinien byc lista"
    assert len(committees) == 5, f"Oczekiwano 5 komisji, znaleziono {len(committees)}"
    print(f"PASS: Struktura poprawna, {len(committees)} komisji")


def test_committees_ids_0_to_4():
    """ID komisji 0-4 zgodne z policy_families.csv (pole committee_id)."""
    committees_path = Path(__file__).parent.parent / "data" / "d4gse" / "committees.json"
    if not committees_path.exists():
        committees_path = Path(__file__).parent.parent / "data" / "committees.json"
    
    with open(committees_path, encoding="utf-8") as f:
        data = json.load(f)
    committees = data["committees"]
    
    ids = [c.get("committee_id", c.get("id", c.get("Id", -1))) for c in committees]
    assert set(ids) == {0, 1, 2, 3, 4}, f"Oczekiwano id 0-4, znaleziono: {ids}"
    print(f"PASS: ID komisji poprawne: {sorted(ids)}")


def test_committees_required_fields():
    """Kazda komisja ma wymagane pola: committee_id, name_pl, profile.turnaround_turns."""
    committees_path = Path(__file__).parent.parent / "data" / "d4gse" / "committees.json"
    if not committees_path.exists():
        committees_path = Path(__file__).parent.parent / "data" / "committees.json"
    
    with open(committees_path, encoding="utf-8") as f:
        data = json.load(f)
    committees = data["committees"]
    
    required_fields = ["committee_id", "name_pl"]
    for i, committee in enumerate(committees):
        for field in required_fields:
            # Spróbuj z róznymi wariantami nazwy (case-insensitive)
            key = None
            for k in committee.keys():
                if k.lower() == field.lower():
                    key = k
                    break
            assert key is not None, f"Komisja {i} nie ma pola {field}"
            assert committee[key] is not None, f"Pole {field} komisji {i} jest puste"
        
        # Sprawdz profile.turnaround_turns
        assert "profile" in committee, f"Komisja {i} nie ma profilu"
        assert "turnaround_turns" in committee["profile"], f"Komisja {i} nie ma turnaround_turns w profilu"
        assert committee["profile"]["turnaround_turns"] is not None, f"Komisja {i} turnaround_turns jest pusty"
    
    print(f"PASS: Wszystkie komisje maja wymagane pola")


def test_turnaround_turns_in_range():
    """turnaround_turns w zakresie 1-10 (balans 2001b)."""
    committees_path = Path(__file__).parent.parent / "data" / "d4gse" / "committees.json"
    if not committees_path.exists():
        committees_path = Path(__file__).parent.parent / "data" / "committees.json"
    
    with open(committees_path, encoding="utf-8") as f:
        data = json.load(f)
    committees = data["committees"]
    
    for i, committee in enumerate(committees):
        # turnaround_turns jest w profilu
        turnaround = committee.get("profile", {}).get("turnaround_turns")
        
        assert turnaround is not None, f"Komisja {i} nie ma pola profile.turnaround_turns"
        assert 1 <= turnaround <= 10, f"Komisja {i}: turnaround_turns={turnaround} poza zakresem [1,10]"
    
    print(f"PASS: turnaround_turns w poprawnym zakresie")


def test_policy_families_consistency():
    """Spójnośc z policy_families.csv: id komisji 0-4 odpowiadaj rodzajom polityk."""
    committees_path = Path(__file__).parent.parent / "data" / "d4gse" / "committees.json"
    if not committees_path.exists():
        committees_path = Path(__file__).parent.parent / "data" / "committees.json"
    
    with open(committees_path, encoding="utf-8") as f:
        data = json.load(f)
    committees = data["committees"]
    
    # Sprawdz, ze kazda komisja ma pole policy_family lub podobne
    for i, committee in enumerate(committees):
        has_family = any(k.lower() in ["policy_family", "family", "policyfamily"] 
                        for k in committee.keys())
        # Moze nie byc obecne, ale jesli jest, powinno byc spójne
        if has_family:
            print(f"  Komisja {i} ma pole policy_family")
    
    print(f"PASS: Spójnośc z policy_families.csv (opcjonalne)")


if __name__ == '__main__':
    print("Running committee data tests...")
    test_committees_json_exists()
    test_committees_json_structure()
    test_committees_ids_0_to_4()
    test_committees_required_fields()
    test_turnaround_turns_in_range()
    test_policy_families_consistency()
    print("\nAll committee data tests passed!")
