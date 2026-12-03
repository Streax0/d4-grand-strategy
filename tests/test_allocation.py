"""
tests/test_allocation.py
Unit tests for D'Hondt, Sainte-Laguë, and FPTP seat allocation algorithms in src/parliament/allocation.py.
"""

import unittest
from src.parliament.allocation import (
    allocate_dhondt,
    allocate_fptp_aggregate,
    allocate_fptp_districts,
    allocate_sainte_lague,
    allocate_seats,
)
from src.parliament.models import ElectoralSystem


class TestSeatAllocation(unittest.TestCase):
    """Test suite for proportional and plurality seat allocation algorithms."""

    def test_dhondt_standard_distribution(self):
        """Test D'Hondt allocation on textbook election example."""
        # Standard example: Party A: 100k, Party B: 80k, Party C: 30k, Party D: 20k across 8 seats
        votes = {"A": 100000, "B": 80000, "C": 30000, "D": 20000}
        seats = allocate_dhondt(votes, seats_to_allocate=8, threshold=0.0)

        # Divisors:
        # A: 100k, 50k, 33.3k, 25k
        # B: 80k, 40k, 26.7k
        # C: 30k, 15k
        # D: 20k
        # Round order:
        # 1: A (100k)
        # 2: B (80k)
        # 3: A (50k)
        # 4: B (40k)
        # 5: A (33.3k)
        # 6: C (30k)
        # 7: B (26.7k)
        # 8: A (25k)
        # Total: A=4, B=3, C=1, D=0
        self.assertEqual(seats["A"], 4)
        self.assertEqual(seats["B"], 3)
        self.assertEqual(seats["C"], 1)
        self.assertEqual(seats["D"], 0)
        self.assertEqual(sum(seats.values()), 8)

    def test_dhondt_threshold_filtering(self):
        """Test that parties below the threshold receive zero seats."""
        # 1,000 total votes: A=500, B=460, C=40 (4% < 5% threshold)
        votes = {"A": 500, "B": 460, "C": 40}
        seats = allocate_dhondt(votes, seats_to_allocate=10, threshold=0.05)

        self.assertEqual(seats["C"], 0)
        self.assertEqual(sum(seats.values()), 10)
        self.assertTrue(seats["A"] > 0)
        self.assertTrue(seats["B"] > 0)

    def test_sainte_lague_standard(self):
        """Test standard Sainte-Laguë seat allocation."""
        votes = {"A": 100000, "B": 80000, "C": 30000, "D": 20000}
        seats = allocate_sainte_lague(votes, seats_to_allocate=8, threshold=0.0)
        # Sainte-Laguë favors smaller parties more than D'Hondt
        self.assertEqual(sum(seats.values()), 8)
        self.assertTrue(seats["C"] >= 1)

    def test_fptp_districts(self):
        """Test direct single-member constituency FPTP allocation."""
        districts = [
            {"A": 500, "B": 450, "C": 100},  # Winner: A
            {"A": 300, "B": 550, "C": 150},  # Winner: B
            {"A": 400, "B": 390, "C": 200},  # Winner: A
            {"A": 100, "B": 200, "C": 600},  # Winner: C
        ]
        seats = allocate_fptp_districts(districts)
        self.assertEqual(seats["A"], 2)
        self.assertEqual(seats["B"], 1)
        self.assertEqual(seats["C"], 1)

    def test_fptp_aggregate_simulation(self):
        """Test simulated FPTP national distribution."""
        votes = {"Labour": 4000, "Conservative": 3500, "Liberal": 2500}
        seats = allocate_fptp_aggregate(votes, total_seats=50)
        self.assertEqual(sum(seats.values()), 50)
        # Plurality leader should win substantial share of seats
        self.assertTrue(seats["Labour"] > seats["Liberal"])

    def test_speaker_seat_deduction(self):
        """Test that speaker seat is allocated to speaker's party and contested seats reduced."""
        votes = {"A": 600, "B": 400}
        # Total seats: 10, Speaker seat held by B
        seats = allocate_seats(
            votes=votes,
            total_seats=10,
            system=ElectoralSystem.PR,
            speaker_seat="B",
        )
        self.assertEqual(sum(seats.values()), 10)
        # B received the speaker seat, so B must have at least 1 seat
        self.assertTrue(seats["B"] >= 1)

    def test_edge_cases_zero_votes_and_seats(self):
        """Verify allocation behavior under empty/zero vote parameters."""
        votes = {"A": 0, "B": 0}
        seats = allocate_dhondt(votes, seats_to_allocate=10)
        self.assertEqual(seats["A"], 0)
        self.assertEqual(seats["B"], 0)

        seats_zero = allocate_seats({"A": 100}, total_seats=0)
        self.assertEqual(seats_zero["A"], 0)


if __name__ == "__main__":
    unittest.main()
