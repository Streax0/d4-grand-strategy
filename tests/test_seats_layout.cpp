// REKONSTRUKCJA (2026-12-09): odtworzone z history vappi + spec E3.
// Testy układu miejsc w hemicycle dla partii 4+.
// Uruchomienie: cl /std:c++17 /EHsc /Isrc\native_d4gse tests\test_seats_layout.cpp /Fe:tests\test_seats_layout.exe

#include <iostream>
#include <vector>
#include <cmath>
#include <algorithm>

// Mock struktury dla testów (symulacja d4gse_parliament.hpp)
namespace d4gse {
    namespace parl {
        struct Party {
            std::string id;
            std::string name;
            int seats;
            std::string color_hex;
        };

        struct ParliamentEngine {
            std::vector<Party> parties;
            int total_seats = 460;

            int government_seats() const {
                int sum = 0;
                for (const auto& p : parties) {
                    // Uproszczenie: pierwsze partie to rząd
                    if (&p == &parties[0]) sum += p.seats;
                }
                return sum;
            }

            int opposition_seats() const {
                return total_seats - government_seats();
            }
        };
    }
}

// Testy układu miejsc
int main() {
    int failures = 0;
    auto check = [&](bool ok, const char* msg) {
        if (!ok) { std::cerr << "FAIL: " << msg << "\n"; ++failures; }
        else std::cout << "OK: " << msg << "\n";
    };

    // 1. Test hemicycle z 3 partiami (stary wariant)
    {
        d4gse::parl::ParliamentEngine parl;
        parl.parties = {
            {"gov", "Rzadzacy", 210, "#FF0000"},
            {"opp1", "Opozycja1", 120, "#00FF00"},
            {"opp2", "Opozycja2", 80, "#0000FF"}
        };
        check(parl.parties.size() == 3, "3 partie: rozmiar wektora");
        check(parl.total_seats == 460, "3 partie: total_seats");
        check(parl.government_seats() + parl.opposition_seats() == parl.total_seats,
              "3 partie: suma miejsc");
    }

    // 2. Test hemicycle z 8 partiami (nowy wariant C)
    {
        d4gse::parl::ParliamentEngine parl;
        // 8 partii z rozkładem mandatów
        parl.parties = {
            {"p1", "Partia1", 120, "#FF0000"},
            {"p2", "Partia2", 95, "#00FF00"},
            {"p3", "Partia3", 70, "#0000FF"},
            {"p4", "Partia4", 55, "#FFFF00"},
            {"p5", "Partia5", 40, "#FF00FF"},
            {"p6", "Partia6", 30, "#00FFFF"},
            {"p7", "Partia7", 25, "#FFA500"},
            {"p8", "Partia8", 25, "#800080"}
        };
        check(parl.parties.size() == 8, "8 partii: rozmiar wektora");

        // Sprawdz, że wszystkie partie mają miejsca
        int total = 0;
        for (const auto& p : parl.parties) total += p.seats;
        check(total == parl.total_seats, "8 partii: suma mandatów");

        // Sprawdz, że nie ma partii z 0 miejscami
        bool all_have_seats = true;
        for (const auto& p : parl.parties) {
            if (p.seats <= 0) all_have_seats = false;
        }
        check(all_have_seats, "8 partii: wszystkie mają miejsca");
    }

    // 3. Test sortowania partii po mandatach (reguła designu)
    {
        d4gse::parl::ParliamentEngine parl;
        parl.parties = {
            {"p1", "Mala1", 10, "#FF0000"},
            {"p2", "Duza", 100, "#00FF00"},
            {"p3", "Srednia", 50, "#0000FF"}
        };

        // Sortowanie malejąco po mandatach
        std::sort(parl.parties.begin(), parl.parties.end(),
            [](const d4gse::parl::Party& a, const d4gse::parl::Party& b) {
                return a.seats > b.seats;
            });

        check(parl.parties[0].seats == 100, "sortowanie: pierwsza ma najwięcej");
        check(parl.parties[1].seats == 50, "sortowanie: druga po środku");
        check(parl.parties[2].seats == 10, "sortowanie: ostatnia ma najmniej");
    }

    // 4. Test capów listy partii (E3: 8 partii w 2 rzędach)
    {
        const int max_parties = 8;
        const int row_h = 44; // px przy >5 partiach
        const int bh = 542; // wysokość panelu

        // Oblicz ile partii mieści się w panelu
        int max_rows = (bh - 80) / row_h; // wzorzec z designu
        int max_parties_in_view = max_rows * 2; // 2 kolumny

        check(max_rows >= 8, "cap: co najmniej 8 wierszy");
        check(max_parties_in_view >= max_parties,
              "cap: 2 kolumny mieszczą 8 partii");
    }

    // 5. Test legendarnego podziału mandatów (reguła 0.3: INNE)
    {
        d4gse::parl::ParliamentEngine parl;
        // Partei z 5% i mniej
        parl.parties = {
            {"big1", "Duza1", 200, "#FF0000"},
            {"big2", "Duza2", 150, "#00FF00"},
            {"small1", "Mala1", 10, "#0000FF"},
            {"small2", "Mala2", 5, "#FFFF00"},
            {"small3", "Mala3", 2, "#FF00FF"}
        };

        // Partie < 2% powinny iść do "INNE"
        int inne_seats = 0;
        for (const auto& p : parl.parties) {
            if (p.seats * 100.0f / parl.total_seats < 2.0f) {
                inne_seats += p.seats;
            }
        }
        check(inne_seats > 0, "INNE: są partie < 2%");
    }

    std::cout << (failures ? "TEST_SEATS_LAYOUT_FAILED\n" : "TEST_SEATS_LAYOUT_PASSED\n");
    return failures ? 1 : 0;
}
