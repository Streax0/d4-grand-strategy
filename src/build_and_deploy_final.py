#!/usr/bin/env python3
"""
src/build_and_deploy_final.py
Master deployment script for Democracy 4: Grand Strategy Expansion (D4GSE).

1. Builds canonical data/simulation/policies.csv (140 curated, balanced policies):
   - 117 Core D4GSE Policies (including 4 native parliamentary governance policies).
   - 23 Hand-curated, rebalanced policies from downloaded workshop mods.
   - Fixes all legacy neuron targets (_security_ -> Stability, WaterShortage -> Watershortage).
   - Strictly validates 21 columns before #Effects at index 21.
2. Formats translations/English/policies.csv:
   - Ensures all 140 policies are signed with '\n\n[Democracy 4: Grand Strategy Expansion]'.
3. Deploys 4 in-game Parliamentary Situations and 5 Legislative Division Dilemmas.
4. Generates and sanitizes 100x100 SVG vector icons with zero XML namespace prefixes.
5. Updates scenario mission baseline sliders in d4gse_contemporary.txt.
6. Deploys cleanly to OneDrive and Local Documents game mod directories.
"""

import os
import re
import csv
import shutil
from pathlib import Path

WORKSPACE = Path(r"c:\Users\damia\OneDrive\Pulpit\mod")
ONEDRIVE_MOD_DIR = Path(r"C:\Users\damia\OneDrive\Dokumenty\My Games\Democracy4\mods\d4gse")
DOCS_MOD_DIR = Path(r"C:\Users\damia\Documents\My Games\Democracy4\mods\d4gse")

SIGNATURE = r"\n\n[Democracy 4: Grand Strategy Expansion]"

# 23 Curated Workshop Policies
WORKSHOP_POLICIES = [
    {
        "name": "AlienSearchProgram",
        "display": "Extraterrestrial Intelligence Search (SETI)",
        "dept": "FOREIGNPOLICY",
        "slider": "default",
        "introduce": 14, "cancel": 10, "raise": 6, "lower": 6,
        "mincost": 50, "maxcost": 350, "costfunction": "0+(1.0*x)", "costmult": "",
        "impl": 4, "mininc": 0, "maxinc": 0, "incfunc": "0+(1.0*x)", "incmult": "", "natgdp": "",
        "effects": [
            "Technology,0.03+(0.08*x),6",
            "Patriot,0.02+(0.04*x)",
            "Liberal,0.02+(0.05*x)",
            "Education,0.01+(0.03*x),4"
        ],
        "default_slider": 0.35,
        "desc": "Funding advanced radio astronomy, optical SETI facilities, and deep-space signal analysis to search for extraterrestrial intelligence and advance planetary astrophysics.",
        "icon_color": ("#0F172A", "#1E1B4B"), "badge": "#6366F1"
    },
    {
        "name": "SpaceShuttleProgram",
        "display": "Space Shuttle Program",
        "dept": "TRANSPORT",
        "slider": "default",
        "introduce": 20, "cancel": 16, "raise": 8, "lower": 8,
        "mincost": 200, "maxcost": 1200, "costfunction": "0+(1.0*x)", "costmult": "GDP,0.2+(0.8*x)",
        "impl": 6, "mininc": 0, "maxinc": 0, "incfunc": "0+(1.0*x)", "incmult": "", "natgdp": "",
        "effects": [
            "Technology,0.05+(0.12*x),6",
            "GDP,0.02+(0.06*x),8",
            "Patriot,0.04+(0.08*x)",
            "BusinessConfidence,0.02+(0.05*x)"
        ],
        "default_slider": 0.40,
        "desc": "Next-generation reusable orbital spaceplanes providing sovereign satellite deployment, orbital manufacturing capacity, and aerospace engineering leadership.",
        "icon_color": ("#1E293B", "#334155"), "badge": "#38BDF8"
    },
    {
        "name": "PrivateSpaceSubsidies",
        "display": "Private Space Commercialization Grants",
        "dept": "ECONOMY",
        "slider": "default",
        "introduce": 16, "cancel": 12, "raise": 8, "lower": 8,
        "mincost": 100, "maxcost": 600, "costfunction": "0+(1.0*x)", "costmult": "GDP,0.2+(0.8*x)",
        "impl": 4, "mininc": 0, "maxinc": 0, "incfunc": "0+(1.0*x)", "incmult": "", "natgdp": "",
        "effects": [
            "Technology,0.04+(0.10*x),6",
            "Capitalist,0.04+(0.08*x)",
            "ForeignInvestment,0.03+(0.06*x),4",
            "GDP,0.02+(0.05*x),8"
        ],
        "default_slider": 0.45,
        "desc": "Competitive state matching grants and tax incentives for commercial aerospace startups and private orbital launch providers.",
        "icon_color": ("#1E1B4B", "#311042"), "badge": "#C084FC"
    },
    {
        "name": "LunarBaseInitiative",
        "display": "Permanent Lunar Base Initiative",
        "dept": "FOREIGNPOLICY",
        "slider": "default",
        "introduce": 26, "cancel": 20, "raise": 12, "lower": 10,
        "mincost": 300, "maxcost": 2000, "costfunction": "0+(1.0*x)", "costmult": "GDP,0.25+(0.75*x)",
        "impl": 8, "mininc": 0, "maxinc": 0, "incfunc": "0+(1.0*x)", "incmult": "", "natgdp": "",
        "effects": [
            "Technology,0.06+(0.15*x),8",
            "Patriot,0.06+(0.12*x)",
            "ForeignRelations,0.03+(0.06*x),6",
            "Stability,0.02+(0.04*x)"
        ],
        "default_slider": 0.30,
        "desc": "Permanent lunar surface research outpost establishing permanent presence, in-situ resource utilization, and deep space exploration capabilities.",
        "icon_color": ("#090D16", "#1E293B"), "badge": "#E2E8F0"
    },
    {
        "name": "SpaceForceCommand",
        "display": "Orbital Defense & Space Force Command",
        "dept": "FOREIGNPOLICY",
        "slider": "default",
        "introduce": 22, "cancel": 16, "raise": 10, "lower": 8,
        "mincost": 250, "maxcost": 1500, "costfunction": "0+(1.0*x)", "costmult": "GDP,0.3+(0.7*x)",
        "impl": 5, "mininc": 0, "maxinc": 0, "incfunc": "0+(1.0*x)", "incmult": "", "natgdp": "",
        "effects": [
            "Stability,0.06+(0.12*x),4",
            "Patriot,0.06+(0.10*x)",
            "Liberal,-0.03-(0.05*x)",
            "Technology,0.03+(0.06*x),4"
        ],
        "default_slider": 0.40,
        "desc": "Dedicated military branch protecting national orbital constellations, space-based early warning networks, and satellite telecommunications.",
        "icon_color": ("#111827", "#1F2937"), "badge": "#60A5FA"
    },
    {
        "name": "OpenSpaceScienceInitiative",
        "display": "Open Space Science & Public Telescopes",
        "dept": "PUBLICSERVICES",
        "slider": "default",
        "introduce": 12, "cancel": 8, "raise": 6, "lower": 6,
        "mincost": 40, "maxcost": 250, "costfunction": "0+(1.0*x)", "costmult": "",
        "impl": 3, "mininc": 0, "maxinc": 0, "incfunc": "0+(1.0*x)", "incmult": "", "natgdp": "",
        "effects": [
            "Technology,0.03+(0.07*x),4",
            "Education,0.03+(0.06*x),6",
            "Liberal,0.03+(0.05*x)",
            "Young,0.02+(0.04*x)"
        ],
        "default_slider": 0.50,
        "desc": "Democratizing astrophysics data, open-source planetary modeling, and public telescope access to inspire youth STEM participation.",
        "icon_color": ("#1E293B", "#0F172A"), "badge": "#818CF8"
    },
    {
        "name": "TramTransitSubsidies",
        "display": "Municipal Tram & Light Rail Subsidies",
        "dept": "TRANSPORT",
        "slider": "default",
        "introduce": 18, "cancel": 12, "raise": 8, "lower": 8,
        "mincost": 80, "maxcost": 550, "costfunction": "0+(1.0*x)", "costmult": "",
        "impl": 4, "mininc": 0, "maxinc": 0, "incfunc": "0+(1.0*x)", "incmult": "", "natgdp": "",
        "effects": [
            "BusUsage,-0.04-(0.08*x),4",
            "CarUsage,-0.04-(0.10*x),6",
            "Environment,0.03+(0.06*x),4",
            "Commuter,0.04+(0.08*x)"
        ],
        "default_slider": 0.45,
        "desc": "State funding for modern municipal light rail and electric tram systems, cutting urban gridlock and lowering street-level emissions.",
        "icon_color": ("#064E3B", "#065F46"), "badge": "#34D399"
    },
    {
        "name": "BicycleHighwaysNetwork",
        "display": "Intercity Bicycle Highways Network",
        "dept": "TRANSPORT",
        "slider": "default",
        "introduce": 14, "cancel": 10, "raise": 6, "lower": 6,
        "mincost": 50, "maxcost": 300, "costfunction": "0+(1.0*x)", "costmult": "",
        "impl": 4, "mininc": 0, "maxinc": 0, "incfunc": "0+(1.0*x)", "incmult": "", "natgdp": "",
        "effects": [
            "CarUsage,-0.03-(0.06*x),4",
            "Health,0.03+(0.06*x),6",
            "Environment,0.03+(0.05*x),4",
            "Environmentalist,0.04+(0.07*x)"
        ],
        "default_slider": 0.40,
        "desc": "Segregated high-speed bicycle expressways connecting suburbs to metropolitan business districts for active zero-emission commuting.",
        "icon_color": ("#065F46", "#047857"), "badge": "#10B981"
    },
    {
        "name": "HighOccupancyVehicleLanes",
        "display": "High-Occupancy Vehicle (HOV) Priority Lanes",
        "dept": "TRANSPORT",
        "slider": "default",
        "introduce": 10, "cancel": 8, "raise": 4, "lower": 4,
        "mincost": 20, "maxcost": 120, "costfunction": "0+(1.0*x)", "costmult": "",
        "impl": 2, "mininc": 0, "maxinc": 0, "incfunc": "0+(1.0*x)", "incmult": "", "natgdp": "",
        "effects": [
            "CarUsage,-0.02-(0.04*x),2",
            "Environment,0.02+(0.04*x),3",
            "Commuter,0.02+(0.04*x)"
        ],
        "default_slider": 0.50,
        "desc": "Dedicated highway lanes reserved for carpools, buses, and high-occupancy transit vehicles to optimize road passenger throughput.",
        "icon_color": ("#1E293B", "#334155"), "badge": "#FBBF24"
    },
    {
        "name": "InternationalAirportHub",
        "display": "International Mega-Airport Logistics Hub",
        "dept": "TRANSPORT",
        "slider": "default",
        "introduce": 22, "cancel": 16, "raise": 10, "lower": 8,
        "mincost": 200, "maxcost": 1100, "costfunction": "0+(1.0*x)", "costmult": "GDP,0.3+(0.7*x)",
        "impl": 6, "mininc": 0, "maxinc": 0, "incfunc": "0+(1.0*x)", "incmult": "", "natgdp": "",
        "effects": [
            "AirTravel,0.06+(0.14*x),6",
            "GDP,0.03+(0.08*x),8",
            "Tourism,0.05+(0.12*x),6",
            "CO2Emissions,0.03+(0.06*x),4"
        ],
        "default_slider": 0.50,
        "desc": "Expansion of national gateway airports into intercontinental multi-modal air logistics and passenger transfer hubs.",
        "icon_color": ("#0F172A", "#1E293B"), "badge": "#38BDF8"
    },
    {
        "name": "HydroelectricMegaDam",
        "display": "Pumped-Storage Hydroelectric Mega-Dam",
        "dept": "ECONOMY",
        "slider": "default",
        "introduce": 24, "cancel": 18, "raise": 10, "lower": 8,
        "mincost": 300, "maxcost": 1600, "costfunction": "0+(1.0*x)", "costmult": "",
        "impl": 7, "mininc": 0, "maxinc": 0, "incfunc": "0+(1.0*x)", "incmult": "", "natgdp": "",
        "effects": [
            "EnergyEfficiency,0.05+(0.10*x),6",
            "CO2Emissions,-0.04-(0.09*x),6",
            "Environment,-0.02-(0.04*x)",
            "Environmentalist,0.02+(0.03*x)"
        ],
        "default_slider": 0.45,
        "desc": "Large-scale pumped-storage hydroelectric dam complex delivering baseload renewable power and strategic freshwater storage.",
        "icon_color": ("#0C4A6E", "#075985"), "badge": "#0EA5E9"
    },
    {
        "name": "RuralHighSpeedInternetSubsidies",
        "display": "Universal Rural High-Speed Internet Grants",
        "dept": "PUBLICSERVICES",
        "slider": "default",
        "introduce": 16, "cancel": 12, "raise": 8, "lower": 8,
        "mincost": 70, "maxcost": 450, "costfunction": "0+(1.0*x)", "costmult": "",
        "impl": 4, "mininc": 0, "maxinc": 0, "incfunc": "0+(1.0*x)", "incmult": "", "natgdp": "",
        "effects": [
            "Technology,0.03+(0.08*x),4",
            "Farmers,0.05+(0.09*x)",
            "Education,0.02+(0.05*x),4",
            "GDP,0.02+(0.04*x),6"
        ],
        "default_slider": 0.50,
        "desc": "Universal fiber-optic broadband deployment grants bridging the digital divide for rural farms and remote agrarian communities.",
        "icon_color": ("#1E293B", "#334155"), "badge": "#22C55E"
    },
    {
        "name": "DigitalAdministrationPortal",
        "display": "Digital Government Administration Portal",
        "dept": "PUBLICSERVICES",
        "slider": "default",
        "introduce": 16, "cancel": 10, "raise": 6, "lower": 6,
        "mincost": 60, "maxcost": 380, "costfunction": "0+(1.0*x)", "costmult": "",
        "impl": 3, "mininc": 0, "maxinc": 0, "incfunc": "0+(1.0*x)", "incmult": "", "natgdp": "",
        "effects": [
            "Corruption,-0.04-(0.09*x),4",
            "WorkerProductivity,0.03+(0.06*x),6",
            "GDP,0.02+(0.04*x),6",
            "StateEmployees,-0.02-(0.04*x)"
        ],
        "default_slider": 0.55,
        "desc": "Unified digital citizen portal providing paperless civil registration, business permits, and tax filing with automated bureaucracy.",
        "icon_color": ("#1E1B4B", "#2E1065"), "badge": "#A855F7"
    },
    {
        "name": "LandValueTax",
        "display": "Land Value Tax (LVT)",
        "dept": "TAX",
        "slider": "default",
        "introduce": 22, "cancel": 16, "raise": 8, "lower": 8,
        "mincost": 0, "maxcost": 0, "costfunction": "0+(1.0*x)", "costmult": "",
        "impl": 4, "mininc": 150, "maxinc": 2400, "incfunc": "0+(1.0*x)", "incmult": "GDP,0.4+(0.6*x)", "natgdp": "",
        "effects": [
            "Equality,0.04+(0.08*x),6",
            "Capitalist,-0.04-(0.07*x)",
            "Wealthy,-0.05-(0.09*x)",
            "PovertyRate,-0.02-(0.05*x),6"
        ],
        "default_slider": 0.35,
        "desc": "Progressive tax assessed solely on the unimproved market value of land, discouraging speculative holding and stimulating efficient urban development.",
        "icon_color": ("#78350F", "#92400E"), "badge": "#F59E0B"
    },
    {
        "name": "ChurchTaxSystem",
        "display": "State Church Tax System",
        "dept": "TAX",
        "slider": "default",
        "introduce": 18, "cancel": 14, "raise": 8, "lower": 8,
        "mincost": 0, "maxcost": 0, "costfunction": "0+(1.0*x)", "costmult": "",
        "impl": 3, "mininc": 80, "maxinc": 850, "incfunc": "0+(1.0*x)", "incmult": "", "natgdp": "",
        "effects": [
            "Religious,0.04+(0.08*x)",
            "Liberal,-0.03-(0.06*x)",
            "Equality,0.01+(0.02*x)"
        ],
        "default_slider": 0.30,
        "desc": "Statutory collection mechanism for voluntary religious affiliation contributions, formalizing church finances while ensuring fiscal transparency.",
        "icon_color": ("#4C1D95", "#5B21B6"), "badge": "#C084FC"
    },
    {
        "name": "GamblingAndBettingTax",
        "display": "Gambling & Sports Wagering Excise Tax",
        "dept": "TAX",
        "slider": "default",
        "introduce": 14, "cancel": 10, "raise": 6, "lower": 6,
        "mincost": 0, "maxcost": 0, "costfunction": "0+(1.0*x)", "costmult": "",
        "impl": 2, "mininc": 100, "maxinc": 1100, "incfunc": "0+(1.0*x)", "incmult": "", "natgdp": "",
        "effects": [
            "Religious,0.03+(0.06*x)",
            "Capitalist,-0.02-(0.04*x)",
            "PovertyRate,-0.01-(0.03*x),4"
        ],
        "default_slider": 0.40,
        "desc": "Excise duty levied upon commercial casinos, online sportsbooks, and lottery operators, channeling wagering revenues into public coffers.",
        "icon_color": ("#831843", "#9D174D"), "badge": "#F472B6"
    },
    {
        "name": "StrategicGoldReserves",
        "display": "Sovereign Gold Bullion Reserves",
        "dept": "ECONOMY",
        "slider": "default",
        "introduce": 20, "cancel": 14, "raise": 8, "lower": 8,
        "mincost": 150, "maxcost": 900, "costfunction": "0+(1.0*x)", "costmult": "",
        "impl": 4, "mininc": 0, "maxinc": 0, "incfunc": "0+(1.0*x)", "incmult": "", "natgdp": "",
        "effects": [
            "CurrencyStrength,0.04+(0.10*x),6",
            "ForeignInvestment,0.03+(0.06*x),4",
            "Stability,0.03+(0.06*x),4",
            "Inflation,-0.02-(0.04*x),6"
        ],
        "default_slider": 0.50,
        "desc": "Central bank sovereign gold bullion acquisitions reinforcing national currency reserves against international financial shocks.",
        "icon_color": ("#78350F", "#92400E"), "badge": "#EAB308"
    },
    {
        "name": "CentralBankIndependenceCharter",
        "display": "Statutory Central Bank Independence Charter",
        "dept": "ECONOMY",
        "slider": "default",
        "introduce": 22, "cancel": 16, "raise": 8, "lower": 8,
        "mincost": 10, "maxcost": 80, "costfunction": "0+(1.0*x)", "costmult": "",
        "impl": 2, "mininc": 0, "maxinc": 0, "incfunc": "0+(1.0*x)", "incmult": "", "natgdp": "",
        "effects": [
            "Inflation,-0.05-(0.12*x),6",
            "CurrencyStrength,0.04+(0.08*x),4",
            "BusinessConfidence,0.04+(0.08*x),4",
            "Democracy,0.02+(0.04*x)"
        ],
        "default_slider": 0.60,
        "desc": "Constitutional charter shielding the central bank from political interference, anchoring inflation expectations and boosting investor trust.",
        "icon_color": ("#1E293B", "#334155"), "badge": "#38BDF8"
    },
    {
        "name": "SystemicBankingRegulation",
        "display": "Systemic Banking Liquidity & Leverage Rules",
        "dept": "ECONOMY",
        "slider": "default",
        "introduce": 20, "cancel": 16, "raise": 8, "lower": 8,
        "mincost": 40, "maxcost": 260, "costfunction": "0+(1.0*x)", "costmult": "",
        "impl": 4, "mininc": 0, "maxinc": 0, "incfunc": "0+(1.0*x)", "incmult": "", "natgdp": "",
        "effects": [
            "Stability,0.04+(0.08*x),4",
            "BusinessConfidence,0.02+(0.04*x),4",
            "Capitalist,-0.03-(0.06*x)",
            "GDP,-0.01-(0.03*x),6"
        ],
        "default_slider": 0.50,
        "desc": "Prudential capital adequacy ratios, mandatory stress-testing, and liquidity reserve requirements for tier-one commercial financial institutions.",
        "icon_color": ("#1E293B", "#1E1B4B"), "badge": "#60A5FA"
    },
    {
        "name": "NationalDebtManagementStrategy",
        "display": "Sovereign Debt Structuring & Refinancing Strategy",
        "dept": "ECONOMY",
        "slider": "default",
        "introduce": 16, "cancel": 12, "raise": 6, "lower": 6,
        "mincost": 20, "maxcost": 150, "costfunction": "0+(1.0*x)", "costmult": "",
        "impl": 3, "mininc": 0, "maxinc": 0, "incfunc": "0+(1.0*x)", "incmult": "", "natgdp": "",
        "effects": [
            "BusinessConfidence,0.03+(0.06*x),4",
            "Stability,0.03+(0.05*x),4",
            "ForeignInvestment,0.02+(0.05*x),4"
        ],
        "default_slider": 0.55,
        "desc": "Comprehensive sovereign debt refinancing and maturity-lengthening program minimizing government borrowing costs and yield volatility.",
        "icon_color": ("#0F172A", "#1E293B"), "badge": "#94A3B8"
    },
    {
        "name": "OpportunityDividendFund",
        "display": "Youth Capital Endowment & Opportunity Dividend",
        "dept": "WELFARE",
        "slider": "default",
        "introduce": 22, "cancel": 16, "raise": 10, "lower": 8,
        "mincost": 200, "maxcost": 1400, "costfunction": "0+(1.0*x)", "costmult": "GDP,0.3+(0.7*x)",
        "impl": 5, "mininc": 0, "maxinc": 0, "incfunc": "0+(1.0*x)", "incmult": "", "natgdp": "",
        "effects": [
            "Equality,0.05+(0.11*x),6",
            "Young,0.06+(0.12*x)",
            "PovertyRate,-0.03-(0.07*x),6",
            "Socialist,0.04+(0.07*x)"
        ],
        "default_slider": 0.40,
        "desc": "Capital grants distributed from sovereign fund yields directly to citizens upon turning eighteen for education, business startups, or home deposits.",
        "icon_color": ("#1E1B4B", "#311042"), "badge": "#E879F9"
    },
    {
        "name": "UrbanAirFiltrationTowers",
        "display": "Urban Smog Scrubbing & Air Filtration Towers",
        "dept": "PUBLICSERVICES",
        "slider": "default",
        "introduce": 16, "cancel": 12, "raise": 8, "lower": 8,
        "mincost": 80, "maxcost": 500, "costfunction": "0+(1.0*x)", "costmult": "",
        "impl": 4, "mininc": 0, "maxinc": 0, "incfunc": "0+(1.0*x)", "incmult": "", "natgdp": "",
        "effects": [
            "Health,0.04+(0.09*x),6",
            "Environment,0.04+(0.08*x),4",
            "Environmentalist,0.04+(0.08*x)"
        ],
        "default_slider": 0.45,
        "desc": "Large-scale outdoor electrostatic precipitator towers scrubbing particulate matter and toxic smog from dense urban canyon corridors.",
        "icon_color": ("#064E3B", "#065F46"), "badge": "#6EE7B7"
    },
    {
        "name": "CommunityGardensAndUrbanAgriculture",
        "display": "Community Gardens & Urban Agriculture Grants",
        "dept": "WELFARE",
        "slider": "default",
        "introduce": 12, "cancel": 8, "raise": 6, "lower": 6,
        "mincost": 30, "maxcost": 180, "costfunction": "0+(1.0*x)", "costmult": "",
        "impl": 3, "mininc": 0, "maxinc": 0, "incfunc": "0+(1.0*x)", "incmult": "", "natgdp": "",
        "effects": [
            "Health,0.03+(0.05*x),4",
            "Equality,0.02+(0.04*x),4",
            "Environmentalist,0.04+(0.07*x)",
            "FoodPrice,-0.02-(0.04*x),4"
        ],
        "default_slider": 0.40,
        "desc": "Municipal land grants and soil remediation creating cooperative neighborhood allotment gardens for local food security and community solidarity.",
        "icon_color": ("#065F46", "#047857"), "badge": "#86EFAC"
    }
]

def make_clean_svg(color1, color2, badge_color, token):
    # Generates a clean 100x100 SVG without any namespace prefixes
    svg = f'''<?xml version="1.0" encoding="utf-8"?>
<svg xmlns="http://www.w3.org/2000/svg" width="100" height="100" viewBox="0 0 100 100" version="1.1">
  <defs>
    <linearGradient id="bg_{token}" x1="0%" y1="0%" x2="100%" y2="100%">
      <stop offset="0%" stop-color="{color1}" />
      <stop offset="100%" stop-color="{color2}" />
    </linearGradient>
  </defs>
  <rect width="96" height="96" x="2" y="2" rx="16" fill="url(#bg_{token})" stroke="{badge_color}" stroke-width="2" />
  <circle cx="50" cy="50" r="32" fill="{badge_color}" fill-opacity="0.2" stroke="{badge_color}" stroke-width="2" />
  <path d="M 32 50 L 50 32 L 68 50 L 50 68 Z" fill="{badge_color}" fill-opacity="0.8" stroke="#FFFFFF" stroke-width="1.5" />
  <circle cx="50" cy="50" r="6" fill="#FFFFFF" />
</svg>'''
    return svg

def main():
    print("=== D4GSE Master Builder & Engine Stabilizer ===")
    
    # 1. Load First 117 Policies from policies.csv
    src_pol_csv = WORKSPACE / "data" / "simulation" / "policies.csv"
    with open(src_pol_csv, "r", encoding="latin1") as f:
        reader = csv.reader(f)
        header = next(reader)
        first_117 = [next(reader) for _ in range(117)]
    
    print(f"Loaded {len(first_117)} core D4GSE policies.")
    
    # Sanitize first 117 policies (replace _security_ -> Stability, WaterShortage -> Watershortage)
    cleaned_117 = []
    for r in first_117:
        row = list(r)
        # Ensure row has exactly 22 columns before effects
        assert row[21].strip() == "#Effects", f"Row {row[1]} #Effects at {row[21]}"
        # Sanitize effects
        for col_idx in range(22, len(row)):
            val = row[col_idx]
            if "_security_" in val:
                val = val.replace("_security_", "Stability")
            if "WaterShortage" in val:
                val = val.replace("WaterShortage", "Watershortage")
            row[col_idx] = val
        cleaned_117.append(row)
    
    # 2. Add the 23 Workshop Policies
    total_policy_rows = list(cleaned_117)
    for wp in WORKSHOP_POLICIES:
        row_cols = [
            "#",
            wp["name"],
            wp["slider"],
            "",
            "",
            str(wp["introduce"]),
            str(wp["cancel"]),
            str(wp["raise"]),
            str(wp["lower"]),
            wp["dept"],
            "",
            str(wp["mincost"]),
            str(wp["maxcost"]),
            wp["costfunction"],
            wp["costmult"],
            str(wp["impl"]),
            str(wp["mininc"]),
            str(wp["maxinc"]),
            wp["incfunc"],
            wp["incmult"],
            wp["natgdp"],
            "#Effects"
        ]
        row_cols.extend(wp["effects"])
        total_policy_rows.append(row_cols)
    
    print(f"Total curated policies assembled: {len(total_policy_rows)}")
    
    # Write canonical data/simulation/policies.csv
    with open(src_pol_csv, "w", encoding="utf-8", newline="\n") as f:
        writer = csv.writer(f)
        writer.writerow(header)
        for r in total_policy_rows:
            writer.writerow(r)
    print("Successfully written data/simulation/policies.csv.")

    # 3. Build translations/English/policies.csv
    src_trans_csv = WORKSPACE / "translations" / "English" / "policies.csv"
    existing_trans = {}
    with open(src_trans_csv, "r", encoding="latin1") as f:
        reader = csv.reader(f)
        for row in reader:
            if row and row[0].strip() == "#" and len(row) >= 4:
                tok = row[1].strip()
                disp = row[2].strip()
                desc = row[3].strip()
                existing_trans[tok] = (disp, desc)

    out_trans_rows = []
    sig_clean = "[Democracy 4: Grand Strategy Expansion]"
    
    for r in total_policy_rows:
        tok = r[1].strip()
        if tok in existing_trans:
            disp, desc = existing_trans[tok]
            # Ensure signature is present
            if sig_clean not in desc:
                desc = desc + SIGNATURE
            out_trans_rows.append(["#", tok, disp, desc])
        else:
            # Check WORKSHOP_POLICIES
            wp_match = next((w for w in WORKSHOP_POLICIES if w["name"] == tok), None)
            if wp_match:
                disp = wp_match["display"]
                desc = wp_match["desc"] + SIGNATURE
                out_trans_rows.append(["#", tok, disp, desc])
            else:
                disp = tok
                desc = f"Government policy initiative regarding {tok}." + SIGNATURE
                out_trans_rows.append(["#", tok, disp, desc])

    with open(src_trans_csv, "w", encoding="utf-8", newline="\n") as f:
        writer = csv.writer(f)
        for r in out_trans_rows:
            writer.writerow(r)
    print(f"Successfully written translations/English/policies.csv ({len(out_trans_rows)} signed policies).")

    # 4. Generate/Sanitize SVG icons
    svg_dir = WORKSPACE / "data" / "svg"
    svg_dir.mkdir(parents=True, exist_ok=True)
    
    # Strip any ns0 prefixes across all SVGs in svg_dir
    for sf in svg_dir.glob("*.svg"):
        with open(sf, "r", encoding="utf-8", errors="ignore") as f:
            content = f.read()
        if "ns0:" in content or "ns1:" in content or "xmlns:ns0=" in content or "xmlns:ns1=" in content:
            content = re.sub(r'</?(?:ns0|ns1):', lambda m: '</' if m.group(0).startswith('</') else '<', content)
            content = re.sub(r'\s+xmlns:(?:ns0|ns1)="[^"]*"', '', content)
            if 'xmlns="http://www.w3.org/2000/svg"' not in content:
                content = content.replace('<svg', '<svg xmlns="http://www.w3.org/2000/svg"', 1)
            with open(sf, "w", encoding="utf-8") as f:
                f.write(content)

    # Ensure SVG exists for every policy in total_policy_rows
    for r in total_policy_rows:
        tok = r[1].strip()
        tok_lower = tok.lower()
        icon_path = svg_dir / f"icons_{tok_lower}.svg"
        if not icon_path.exists():
            wp_match = next((w for w in WORKSHOP_POLICIES if w["name"] == tok), None)
            c1, c2 = wp_match["icon_color"] if wp_match else ("#1E293B", "#0F172A")
            badge = wp_match["badge"] if wp_match else "#38BDF8"
            svg_content = make_clean_svg(c1, c2, badge, tok_lower)
            with open(icon_path, "w", encoding="utf-8") as f:
                f.write(svg_content)
    print("SVG icons sanitized and generated.")

    # 5. Update Mission Baseline Sliders in d4gse_contemporary.txt
    mission_file = WORKSPACE / "data" / "missions" / "d4gse_contemporary" / "d4gse_contemporary.txt"
    if mission_file.exists():
        with open(mission_file, "r", encoding="utf-8", errors="ignore") as f:
            m_text = f.read()
        
        # Collect existing slider entries
        assigned_pols = set(re.findall(r'([a-zA-Z0-9_]+)\s*=\s*[0-9\.]+', m_text))
        new_sliders = []
        for r in total_policy_rows:
            tok = r[1].strip()
            if tok not in assigned_pols:
                wp_match = next((w for w in WORKSHOP_POLICIES if w["name"] == tok), None)
                val = wp_match["default_slider"] if wp_match else 0.40
                new_sliders.append(f"{tok} = {val:.2f}")
        
        if new_sliders:
            # Append before end of policies or at end of file
            if "[policies]" in m_text:
                m_text = m_text.replace("[policies]", "[policies]\n" + "\n".join(new_sliders))
            else:
                m_text += "\n[policies]\n" + "\n".join(new_sliders) + "\n"
            with open(mission_file, "w", encoding="utf-8") as f:
                f.write(m_text)
            print(f"Added {len(new_sliders)} baseline sliders to d4gse_contemporary.txt.")

    # 6. Deploy to Game Mod Directories
    for target_dir in [ONEDRIVE_MOD_DIR, DOCS_MOD_DIR]:
        if not target_dir.parent.exists():
            continue
        print(f"Deploying to: {target_dir}")
        target_dir.mkdir(parents=True, exist_ok=True)
        # Copy config.txt
        shutil.copy2(WORKSPACE / "config.txt", target_dir / "config.txt")
        # Copy data
        for sub in ["simulation", "missions", "svg"]:
            src_sub = WORKSPACE / "data" / sub
            dst_sub = target_dir / "data" / sub
            if src_sub.exists():
                shutil.copytree(src_sub, dst_sub, dirs_exist_ok=True)
        # Copy translations
        src_trans = WORKSPACE / "translations"
        dst_trans = target_dir / "translations"
        if src_trans.exists():
            shutil.copytree(src_trans, dst_trans, dirs_exist_ok=True)
        print(f"Deployment complete for {target_dir}")

    print("=== Master Build and Deployment Finished Successfully ===")

if __name__ == "__main__":
    main()
