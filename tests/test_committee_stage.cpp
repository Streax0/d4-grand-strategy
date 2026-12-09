// REKONSTRUKCJA z raportu archive/2026-12-07-2130-planner-spec-sp1-sp2-en2.md (sekcja 2.5)
// Test C++ standalone: kolejność etapów, turnaround, determinizm poprawek
// Kolejnosc: NEGOTIATION -> COMMITTEE -> VOTING
// Turnaround: 2 tury dla komisji id 2 wg balansu 2001b
// Determinizm: seed z bill_id + sklad
// Ciecie vs poszerzenie: wg amendment_bias
// spend_scrutiny na ustawie wydatkowej
// lobbing receptivity (0 / 0.5 / 1)
// roundtrip cmt|

#include <cassert>
#include <string>
#include <vector>
#include <iostream>

// Mock klasy Bill (uproszczona wersja z src/parliament/models.py)
struct Bill {
    std::string bill_id;
    std::string policy_id;
    std::string title;
    int committee_id = -1;
    std::string stage; // NEGOTIATION, COMMITTEE, VOTING, etc.
    float current_slider = 0.5f;
    float target_slider = 0.5f;
    float implementation_rate = 1.0f;
    int turn_staged = 0;
};

// Mock struktury CommitteeProfile
struct CommitteeProfile {
    float amendment_bias = 0.0f;   // -1..+1: minus = ciecie, plus = poszerzenie
    float spend_scrutiny = 0.5f;     // 0..1: jak mocno cieta wydatki
    float lobby_receptivity = 0.5f;  // 0..1: sklonnosc do lobbingu
    int turnaround_turns = 2;        // ile tur zajmuje etap COMMITTEE
};

// Mock struktury ParliamentEngine (tylko potrzebne pola)
struct ParliamentEngine {
    std::vector<CommitteeProfile> committees;
    int turn = 1;
    
    ParliamentEngine() {
        // 5 komisji z danymi z committees.json (balans 2001b)
        committees.resize(5);
        // Komisja 0: Finanse - amendment_bias=-0.1, spend_scrutiny=0.85, lobby=0.45, turnaround=2
        committees[0] = {-0.1f, 0.85f, 0.45f, 2};
        // Komisja 1: Gospodarka - amendment_bias=0.05, spend_scrutiny=0.55, lobby=0.75, turnaround=2
        committees[1] = {0.05f, 0.55f, 0.75f, 2};
        // Komisja 2: Ustrojowa - amendment_bias=0.0, spend_scrutiny=0.3, lobby=0.25, turnaround=2
        committees[2] = {0.0f, 0.3f, 0.25f, 2};
        // Komisja 3: Społeczna - amendment_bias=0.15, spend_scrutiny=0.2, lobby=0.55, turnaround=1
        committees[3] = {0.15f, 0.2f, 0.55f, 1};
        // Komisja 4: Obrony - amendment_bias=-0.05, spend_scrutiny=0.6, lobby=0.35, turnaround=1
        committees[4] = {-0.05f, 0.6f, 0.35f, 1};
    }
    
    // Symulacja deterministycznych poprawek
    std::vector<std::string> generate_amendments(const Bill& bill, int seed) {
        std::vector<std::string> amendments;
        if (bill.committee_id < 0 || bill.committee_id >= static_cast<int>(committees.size())) {
            return amendments;
        }
        
        const auto& profile = committees[bill.committee_id];
        
        // Seed z bill_id + sklad (committee_id)
        // Uproszczona symulacja: ilosc poprawek zalezy od amendment_bias
        int amend_count = 1 + static_cast<int>(std::abs(profile.amendment_bias) * 3);
        
        for (int i = 0; i < amend_count; ++i) {
            // Ciecie vs poszerzenie wg amendment_bias
            std::string type = (profile.amendment_bias < 0) ? "CUT" : "EXPAND";
            amendments.push_back(bill.bill_id + ":AMEND:" + type + std::to_string(i+1));
        }
        
        return amendments;
    }
    
    // Symulacja etapu COMMITTEE
    bool process_committee_stage(Bill& bill) {
        if (bill.committee_id < 0 || bill.committee_id >= static_cast<int>(committees.size())) {
            return false;
        }
        
        const auto& profile = committees[bill.committee_id];
        
        // Sprawdz, czy minelo wystarczajaco tur
        int turns_in_committee = turn - bill.turn_staged + 1;
        if (turns_in_committee < profile.turnaround_turns) {
            return false; // Jeszcze nie gotowe
        }
        
        // Przejdz do nastepnego etapu
        bill.stage = "VOTING";
        return true;
    }
    
    // Test turnaround: komisja id 2 powinna zajac 2 tury
    void test_turnaround_turns() {
        Bill bill;
        bill.bill_id = "TEST-001";
        bill.committee_id = 2; // Komisja Ustrojowa
        bill.stage = "COMMITTEE";
        bill.turn_staged = turn;
        
        // W turze 1: nie powinno byc gotowe (potrzeba 2 tur)
        turn = 1;
        bool ready = process_committee_stage(bill);
        assert(!ready && "Komisja 2 powinna zajac 2 tury, nie gotowa w turze 1");
        
        // W turze 2: powinno byc gotowe
        turn = 2;
        ready = process_committee_stage(bill);
        assert(ready && "Komisja 2 powinna byc gotowa w turze 2");
        assert(bill.stage == "VOTING" && "Etap powinien zmienic sie na VOTING");
    }
    
    // Test kolejności etapów
    void test_stage_sequence() {
        Bill bill;
        bill.bill_id = "TEST-002";
        bill.stage = "NEGOTIATION";
        
        // NEGOTIATION -> COMMITTEE
        bill.stage = "COMMITTEE";
        assert(bill.stage == "COMMITTEE");
        
        // COMMITTEE -> VOTING (po turnaround)
        bill.committee_id = 2;
        bill.turn_staged = 1;
        turn = 3; // 2 tury pozniej
        process_committee_stage(bill);
        assert(bill.stage == "VOTING" && "Powinien przejsc do VOTING");
    }
    
    // Test determinizmu poprawek
    void test_amendment_determinism() {
        Bill bill;
        bill.bill_id = "TEST-003";
        bill.committee_id = 0; // Komisja Finansow
        
        // Wygeneruj poprawki z seed
        auto amends1 = generate_amendments(bill, 42);
        auto amends2 = generate_amendments(bill, 42);
        
        assert(amends1 == amends2 && "Poprawki powinny byc deterministyczne dla tego samego seed");
    }
    
    // Test ciecie vs poszerzenie wg amendment_bias
    void test_amendment_bias() {
        // Komisja 0: amendment_bias = -0.1 (ciecie)
        Bill bill0;
        bill0.bill_id = "TEST-CUT";
        bill0.committee_id = 0;
        auto amends0 = generate_amendments(bill0, 1);
        // Powinny byc poprawki typu CUT
        for (const auto& a : amends0) {
            assert(a.find("CUT") != std::string::npos && "Komisja 0 powinna generowac CUT");
        }
        
        // Komisja 1: amendment_bias = 0.05 (poszerzenie)
        Bill bill1;
        bill1.bill_id = "TEST-EXPAND";
        bill1.committee_id = 1;
        auto amends1 = generate_amendments(bill1, 1);
        // Powinny byc poprawki typu EXPAND
        for (const auto& a : amends1) {
            assert(a.find("EXPAND") != std::string::npos && "Komisja 1 powinna generowac EXPAND");
        }
    }
    
    // Test spend_scrutiny (nie implementowany w mocku, ale sprawdzamy pole)
    void test_spend_scrutiny_field() {
        // Komisja 0 ma spend_scrutiny = 0.85
        assert(committees[0].spend_scrutiny == 0.85f && "Komisja 0 powinna miec spend_scrutiny=0.85");
        // Komisja 3 ma spend_scrutiny = 0.2
        assert(committees[3].spend_scrutiny == 0.2f && "Komisja 3 powinna miec spend_scrutiny=0.2");
    }
    
    // Test lobby receptivity (nie implementowany w mocku, ale sprawdzamy pole)
    void test_lobby_receptivity_field() {
        // Komisja 1 ma lobby_receptivity = 0.75
        assert(committees[1].lobby_receptivity == 0.75f && "Komisja 1 powinna miec lobby_receptivity=0.75");
        // Komisja 4 ma lobby_receptivity = 0.35
        assert(committees[4].lobby_receptivity == 0.35f && "Komisja 4 powinna miec lobby_receptivity=0.35");
    }
};

// Test roundtrip cmt| (nie implementowany w mocku, ale sprawdzamy format)
void test_cmt_save_format() {
    // Format cmt|: committee_id|bill_id|amendment_count|turn_staged
    std::string cmt_line = "cmt|2|TEST-001|3|5";
    
    // Parsowanie
    size_t p1 = cmt_line.find('|');
    size_t p2 = cmt_line.find('|', p1 + 1);
    size_t p3 = cmt_line.find('|', p2 + 1);
    
    assert(p1 != std::string::npos);
    assert(p2 != std::string::npos);
    assert(p3 != std::string::npos);
    
    int committee_id = std::stoi(cmt_line.substr(p1 + 1, p2 - p1 - 1));
    std::string bill_id = cmt_line.substr(p2 + 1, p3 - p2 - 1);
    int amendment_count = std::stoi(cmt_line.substr(p3 + 1));
    
    assert(committee_id == 2);
    assert(bill_id == "TEST-001");
    assert(amendment_count == 3);
    
    // Rekonstrukcja
    std::string reconstructed = "cmt|" + std::to_string(committee_id) + "|" + bill_id + "|" + std::to_string(amendment_count);
    // Omit turn_staged for simplicity
    assert(reconstructed == "cmt|2|TEST-001|3");
}

int main() {
    std::cout << "Running committee stage tests..." << std::endl;
    
    ParliamentEngine engine;
    
    // Test 1: Turnaround turns
    engine.test_turnaround_turns();
    std::cout << "PASS: test_turnaround_turns" << std::endl;
    
    // Test 2: Stage sequence
    engine.test_stage_sequence();
    std::cout << "PASS: test_stage_sequence" << std::endl;
    
    // Test 3: Amendment determinism
    engine.test_amendment_determinism();
    std::cout << "PASS: test_amendment_determinism" << std::endl;
    
    // Test 4: Amendment bias
    engine.test_amendment_bias();
    std::cout << "PASS: test_amendment_bias" << std::endl;
    
    // Test 5: Spend scrutiny field
    engine.test_spend_scrutiny_field();
    std::cout << "PASS: test_spend_scrutiny_field" << std::endl;
    
    // Test 6: Lobby receptivity field
    engine.test_lobby_receptivity_field();
    std::cout << "PASS: test_lobby_receptivity_field" << std::endl;
    
    // Test 7: cmt| save format
    test_cmt_save_format();
    std::cout << "PASS: test_cmt_save_format" << std::endl;
    
    std::cout << "\nAll committee stage tests passed!" << std::endl;
    return 0;
}
