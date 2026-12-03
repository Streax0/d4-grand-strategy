"""
src/companion/dashboard/__init__.py
Interactive Visual Dashboard for D4GSE Parliament Overhaul.
"""

from src.companion.dashboard.app import (
    ParliamentDashboardServer,
    create_dashboard_server,
    generate_hemicycle_coordinates,
    run_dashboard,
)

__all__ = [
    "ParliamentDashboardServer",
    "create_dashboard_server",
    "generate_hemicycle_coordinates",
    "run_dashboard",
]
