#!/usr/bin/env python3
"""
src/apply_parliament_expansion.py
Comprehensive script to apply the Parliament and Grand Strategy Expansion updates to D4GSE:
1. Signs all existing mod policies in translations/English/policies.csv with '\\n\\n[Democracy 4: Grand Strategy Expansion]'.
2. Adds 14 new grand-strategy and parliamentary policies (policies.csv, translations, svg icons, mission sliders).
3. Adds native in-game parliamentary situations (data/simulation/situations.csv, translations, SVG icons, situations/*.txt).
4. Adds 5 in-game parliamentary division dilemmas (data/simulation/dilemmas/*.txt, translations).
5. Creates Launch_D4GSE.bat one-click launcher.
6. Synchronizes to Democracy 4 mod folders.
"""

import os
import re
import csv
from pathlib import Path

WORKSPACE = Path(r"c:\Users\damia\OneDrive\Pulpit\mod")

SIGNATURE = r"\n\n[Democracy 4: Grand Strategy Expansion]"

# 14 New Policies
NEW_POLICIES = [
    {
        "name": "SpaceDefenseAndSatelliteSovereignty",
        "display": "Space Defense & Satellite Sovereignty",
        "dept": "FOREIGNPOLICY",
        "slider": "default",
        "introduce": 22,
        "cancel": 16,
        "raise": 10,
        "lower": 8,
        "mincost": 250,
        "maxcost": 1800,
        "costfunction": "0+(1.0*x)",
        "costmult": "",
        "impl": 4,
        "mininc": 0,
        "maxinc": 0,
        "incfunc": "0+(1.0*x)",
        "incmult": "",
        "natgdp": "",
        "effects": [
            ('"Technology,0.04+(0.10*x),4"'),
            ('"_security_,0.08+(0.14*x),3"'),
            ('"Patriot,0.06+(0.08*x)"'),
            ('"Liberal,-0.03-(0.05*x)"'),
            ('"CyberWarfare,-0.08-(0.15*x),3"'),
            ('"ForeignRelations,-0.02-(0.04*x),2"'),
        ],
        "default_slider": 0.40,
        "desc": "Orbital early-warning reconnaissance, anti-satellite hardening, and sovereign dual-use launch architecture designed to secure national satellite communication constellations and counter aerospace threats.",
    },
    {
        "name": "CriticalInfrastructureCyberShield",
        "display": "Critical Infrastructure Cyber Shield",
        "dept": "FOREIGNPOLICY",
        "slider": "default",
        "introduce": 18,
        "cancel": 12,
        "raise": 8,
        "lower": 6,
        "mincost": 100,
        "maxcost": 800,
        "costfunction": "0+(1.0*x)",
        "costmult": "",
        "impl": 3,
        "mininc": 0,
        "maxinc": 0,
        "incfunc": "0+(1.0*x)",
        "incmult": "",
        "natgdp": "",
        "effects": [
            ('"CyberWarfare,-0.12-(0.25*x),2"'),
            ('"_security_,0.05+(0.10*x),2"'),
            ('"InternetCrime,-0.08-(0.18*x),3"'),
            ('"BusinessConfidence,0.03+(0.06*x),2"'),
            ('"Technology,0.02+(0.05*x),3"'),
        ],
        "default_slider": 0.50,
        "desc": "Nationwide air-gapped security protocols, cryptographic intrusion detection grids, and operational isolation standards shielding electrical networks, municipal water facilities, and transit nodes against state-sponsored digital sabotage.",
    },
    {
        "name": "StrategicLithiumBatteryReserves",
        "display": "Strategic Lithium & Battery Reserves",
        "dept": "ECONOMY",
        "slider": "default",
        "introduce": 18,
        "cancel": 10,
        "raise": 8,
        "lower": 6,
        "mincost": 90,
        "maxcost": 750,
        "costfunction": "0+(1.0*x)",
        "costmult": "",
        "impl": 3,
        "mininc": 0,
        "maxinc": 0,
        "incfunc": "0+(1.0*x)",
        "incmult": "",
        "natgdp": "",
        "effects": [
            ('"Rareearthcrisis,-0.10-(0.25*x),2"'),
            ('"ElectricCarTransition,0.04+(0.08*x),3"'),
            ('"GDP,0.02+(0.04*x),3"'),
            ('"Technology,0.03+(0.06*x),3"'),
            ('"Environmentalist,0.02+(0.04*x)"'),
        ],
        "default_slider": 0.45,
        "desc": "Physical stockpiling of refined lithium hydroxide, cobalt, nickel, and stationary grid-scale storage batteries to safeguard the renewable transition against overseas commodity squeezes and geopolitical price spikes.",
    },
    {
        "name": "ParliamentaryEthicsLobbyingBan",
        "display": "Parliamentary Ethics & Lobbying Ban",
        "dept": "LAWANDORDER",
        "slider": "default",
        "introduce": 16,
        "cancel": 14,
        "raise": 8,
        "lower": 6,
        "mincost": 20,
        "maxcost": 120,
        "costfunction": "0+(1.0*x)",
        "costmult": "",
        "impl": 2,
        "mininc": 0,
        "maxinc": 0,
        "incfunc": "0+(1.0*x)",
        "incmult": "",
        "natgdp": "",
        "effects": [
            ('"Corruption,-0.10-(0.22*x),2"'),
            ('"Democracy,0.06+(0.12*x),2"'),
            ('"Liberal,0.04+(0.07*x)"'),
            ('"Capitalist,-0.03-(0.06*x)"'),
            ('"Stability,0.02+(0.04*x),2"'),
        ],
        "default_slider": 0.60,
        "desc": "Draconian transparency legislation enforcing a five-year post-legislative lobbying moratorium, mandatory ministerial calendar disclosure, and criminal penalties for undisclosed gifts and offshore influence operations.",
    },
    {
        "name": "NationalCrisisExecutivePowersAct",
        "display": "National Crisis Executive Powers Act",
        "dept": "LAWANDORDER",
        "slider": "default",
        "introduce": 20,
        "cancel": 18,
        "raise": 10,
        "lower": 8,
        "mincost": 30,
        "maxcost": 220,
        "costfunction": "0+(1.0*x)",
        "costmult": "",
        "impl": 2,
        "mininc": 0,
        "maxinc": 0,
        "incfunc": "0+(1.0*x)",
        "incmult": "",
        "natgdp": "",
        "effects": [
            ('"Stability,0.06+(0.12*x),2"'),
            ('"_security_,0.05+(0.10*x),2"'),
            ('"Liberal,-0.07-(0.12*x)"'),
            ('"Democracy,-0.04-(0.08*x),2"'),
            ('"Conservatives,0.04+(0.06*x)"'),
        ],
        "default_slider": 0.35,
        "desc": "Statutory framework delegating expedited regulatory decrees, domestic industrial requisition mandates, and critical infrastructure deployment authority to the executive during declared national emergencies.",
    },
    {
        "name": "SovereignAIInfrastructureInitiative",
        "display": "Sovereign AI Infrastructure Initiative",
        "dept": "ECONOMY",
        "slider": "default",
        "introduce": 20,
        "cancel": 14,
        "raise": 10,
        "lower": 8,
        "mincost": 150,
        "maxcost": 1400,
        "costfunction": "0+(1.0*x)",
        "costmult": "",
        "impl": 4,
        "mininc": 0,
        "maxinc": 0,
        "incfunc": "0+(1.0*x)",
        "incmult": "",
        "natgdp": "",
        "effects": [
            ('"Technology,0.06+(0.14*x),4"'),
            ('"WorkerProductivity,0.04+(0.10*x),4"'),
            ('"GDP,0.03+(0.07*x),4"'),
            ('"Unemployment,-0.01+(0.03*x),4"'),
            ('"ForeignInvestment,0.03+(0.07*x),3"'),
        ],
        "default_slider": 0.50,
        "desc": "Publicly funded high-performance computing clusters, national foundational frontier model research institutes, and sovereign AI compute access grants prioritizing domestic economic productivity and technological independence.",
    },
    {
        "name": "DeepWaterNavalFleetExpansion",
        "display": "Deep-Water Naval Fleet Expansion",
        "dept": "FOREIGNPOLICY",
        "slider": "default",
        "introduce": 22,
        "cancel": 16,
        "raise": 12,
        "lower": 8,
        "mincost": 350,
        "maxcost": 2800,
        "costfunction": "0+(1.0*x)",
        "costmult": "",
        "impl": 5,
        "mininc": 0,
        "maxinc": 0,
        "incfunc": "0+(1.0*x)",
        "incmult": "",
        "natgdp": "",
        "effects": [
            ('"_security_,0.08+(0.16*x),3"'),
            ('"Patriot,0.06+(0.12*x)"'),
            ('"InternationalTrade,0.03+(0.06*x),3"'),
            ('"Liberal,-0.04-(0.07*x)"'),
            ('"ForeignRelations,0.02+(0.04*x),3"'),
        ],
        "default_slider": 0.45,
        "desc": "Long-term procurement program commissioning blue-water guided-missile destroyers, modern replenishment tankers, and attack submarines to secure open maritime trade lanes and defend sovereign maritime borders.",
    },
    {
        "name": "ConscriptionCivilDefenseFramework",
        "display": "Conscription & Civil Defense Framework",
        "dept": "FOREIGNPOLICY",
        "slider": "default",
        "introduce": 20,
        "cancel": 18,
        "raise": 10,
        "lower": 8,
        "mincost": 150,
        "maxcost": 1200,
        "costfunction": "0+(1.0*x)",
        "costmult": "",
        "impl": 3,
        "mininc": 0,
        "maxinc": 0,
        "incfunc": "0+(1.0*x)",
        "incmult": "",
        "natgdp": "",
        "effects": [
            ('"_security_,0.07+(0.12*x),2"'),
            ('"Patriot,0.05+(0.09*x)"'),
            ('"Young,-0.08-(0.16*x)"'),
            ('"Liberal,-0.05-(0.10*x)"'),
            ('"Unemployment,-0.03-(0.06*x),2"'),
        ],
        "default_slider": 0.30,
        "desc": "Tiered mandatory civic and military training framework preparing youth cohorts for medical trauma response, cyber resilience, search-and-rescue, and territorial defense mobilization.",
    },
    {
        "name": "ConstitutionalReferendumProtocol",
        "display": "Constitutional Referendum Protocol",
        "dept": "LAWANDORDER",
        "slider": "default",
        "introduce": 16,
        "cancel": 12,
        "raise": 8,
        "lower": 6,
        "mincost": 15,
        "maxcost": 90,
        "costfunction": "0+(1.0*x)",
        "costmult": "",
        "impl": 2,
        "mininc": 0,
        "maxinc": 0,
        "incfunc": "0+(1.0*x)",
        "incmult": "",
        "natgdp": "",
        "effects": [
            ('"Democracy,0.08+(0.15*x),2"'),
            ('"Liberal,0.05+(0.08*x)"'),
            ('"Stability,-0.02-(0.04*x),2"'),
            ('"_All_,0.02+(0.04*x)"'),
        ],
        "default_slider": 0.50,
        "desc": "Binding legal framework enabling popular citizen-initiated ballot referendums on fundamental constitutional reforms, sovereign treaty accessions, and major statutory amendments upon gathering certified threshold petitions.",
    },
    {
        "name": "CarbonBorderEqualizationTariff",
        "display": "Carbon Border Equalization Tariff",
        "dept": "TAX",
        "slider": "default",
        "introduce": 18,
        "cancel": 12,
        "raise": 8,
        "lower": 6,
        "mincost": 15,
        "maxcost": 80,
        "costfunction": "0+(1.0*x)",
        "costmult": "",
        "impl": 2,
        "mininc": 60,
        "maxinc": 700,
        "incfunc": "0+(1.0*x)",
        "incmult": "",
        "natgdp": "",
        "effects": [
            ('"CO2Emissions,-0.04-(0.08*x),2"'),
            ('"Environmentalist,0.06+(0.09*x)"'),
            ('"ForeignRelations,-0.03-(0.05*x),2"'),
            ('"EnergyEfficiency,0.03+(0.06*x),2"'),
            ('"Capitalist,-0.02-(0.04*x)"'),
        ],
        "default_slider": 0.35,
        "desc": "Statutory customs equalization duties imposed on carbon-intensive imported industrial commodities, preventing carbon leakage and preserving fair competition for heavily decarbonized domestic enterprises.",
    },
    {
        "name": "ParliamentaryWhipSystem",
        "display": "Parliamentary Whip System",
        "dept": "LAWANDORDER",
        "slider": "default",
        "introduce": 16,
        "cancel": 12,
        "raise": 8,
        "lower": 6,
        "mincost": 10,
        "maxcost": 50,
        "costfunction": "0+(1.0*x)",
        "costmult": "",
        "impl": 1,
        "mininc": 0,
        "maxinc": 0,
        "incfunc": "0+(1.0*x)",
        "incmult": "",
        "natgdp": "",
        "effects": [
            ('"Stability,0.04+(0.08*x),2"'),
            ('"Democracy,-0.04-(0.08*x),2"'),
            ('"Liberal,-0.04-(0.06*x)"'),
            ('"Conservatives,0.02+(0.04*x)"'),
        ],
        "default_slider": 0.50,
        "desc": "Institutional party enforcement mechanisms ranging from open conscience free votes to rigid three-line whips, dictating party voting discipline on legislative divisions at the risk of backbench resentment.",
    },
    {
        "name": "CoalitionAgreementFramework",
        "display": "Coalition Agreement Framework",
        "dept": "LAWANDORDER",
        "slider": "default",
        "introduce": 18,
        "cancel": 14,
        "raise": 8,
        "lower": 6,
        "mincost": 20,
        "maxcost": 100,
        "costfunction": "0+(1.0*x)",
        "costmult": "",
        "impl": 2,
        "mininc": 0,
        "maxinc": 0,
        "incfunc": "0+(1.0*x)",
        "incmult": "",
        "natgdp": "",
        "effects": [
            ('"Stability,0.06+(0.12*x),2"'),
            ('"Democracy,0.03+(0.06*x),2"'),
            ('"BusinessConfidence,0.02+(0.05*x),2"'),
            ('"_All_,0.02+(0.03*x)"'),
        ],
        "default_slider": 0.55,
        "desc": "Formalized inter-party pact defining mandatory legislative milestones, ministerial portfolio quotas, and reconciliation procedures to stabilize parliamentary multi-party coalition governance.",
    },
    {
        "name": "ParliamentaryCommitteeOversight",
        "display": "Parliamentary Committee Oversight",
        "dept": "LAWANDORDER",
        "slider": "default",
        "introduce": 16,
        "cancel": 12,
        "raise": 8,
        "lower": 6,
        "mincost": 25,
        "maxcost": 150,
        "costfunction": "0+(1.0*x)",
        "costmult": "",
        "impl": 2,
        "mininc": 0,
        "maxinc": 0,
        "incfunc": "0+(1.0*x)",
        "incmult": "",
        "natgdp": "",
        "effects": [
            ('"Corruption,-0.08-(0.16*x),2"'),
            ('"Democracy,0.05+(0.10*x),2"'),
            ('"Liberal,0.04+(0.07*x)"'),
            ('"StateEmployees,-0.02-(0.04*x)"'),
        ],
        "default_slider": 0.60,
        "desc": "Cross-bench standing committee system equipped with statutory subpoena powers to interrogate cabinet ministers, conduct forensic budget inquiries, and audit executive departments.",
    },
    {
        "name": "ConfidenceAndSupplyProtocol",
        "display": "Confidence & Supply Protocol",
        "dept": "LAWANDORDER",
        "slider": "default",
        "introduce": 16,
        "cancel": 14,
        "raise": 8,
        "lower": 6,
        "mincost": 15,
        "maxcost": 80,
        "costfunction": "0+(1.0*x)",
        "costmult": "",
        "impl": 1,
        "mininc": 0,
        "maxinc": 0,
        "incfunc": "0+(1.0*x)",
        "incmult": "",
        "natgdp": "",
        "effects": [
            ('"Stability,0.05+(0.10*x),2"'),
            ('"Democracy,0.03+(0.05*x),2"'),
            ('"Socialist,0.02+(0.04*x)"'),
            ('"Capitalist,-0.01-(0.02*x)"'),
        ],
        "default_slider": 0.50,
        "desc": "Formalized agreement with cross-bench and minority factions guaranteeing support on annual budget supply votes and motions of confidence without conceding full cabinet ministries.",
    },
]

# SVG Icon Template Generator
def generate_policy_svg(name: str) -> str:
    color_map = {
        "SpaceDefenseAndSatelliteSovereignty": ("#0D1B2A", "#1B263B", "#415A77", "#E0E1DD", "#00B4D8"),
        "CriticalInfrastructureCyberShield": ("#001219", "#005F73", "#0A9396", "#94D2BD", "#E9D8A6"),
        "StrategicLithiumBatteryReserves": ("#132A13", "#31572C", "#4F772D", "#90A955", "#ECF39E"),
        "ParliamentaryEthicsLobbyingBan": ("#1D2D44", "#3E5C76", "#748CAB", "#F0EBD8", "#E63946"),
        "NationalCrisisExecutivePowersAct": ("#3D0C11", "#671A21", "#9B2226", "#D90429", "#FFD166"),
        "SovereignAIInfrastructureInitiative": ("#10002B", "#240046", "#5A189A", "#9D4EDD", "#E0AAFF"),
        "DeepWaterNavalFleetExpansion": ("#03045E", "#023E8A", "#0077B6", "#0096C7", "#CAF0F8"),
        "ConscriptionCivilDefenseFramework": ("#283618", "#606C38", "#DDA15E", "#BC6C25", "#FEFAE0"),
        "ConstitutionalReferendumProtocol": ("#1E293B", "#334155", "#475569", "#38BDF8", "#F8FAFC"),
        "CarbonBorderEqualizationTariff": ("#143601", "#245501", "#538D22", "#73A942", "#AAD576"),
        "ParliamentaryWhipSystem": ("#4A0E17", "#721825", "#A31D31", "#E63946", "#FFB703"),
        "CoalitionAgreementFramework": ("#2B1B47", "#442D6B", "#664294", "#8B5FBF", "#E3D5FF"),
        "ParliamentaryCommitteeOversight": ("#1C2541", "#3A506B", "#5BC0BE", "#6FFFE9", "#FFFFFF"),
        "ConfidenceAndSupplyProtocol": ("#1F2421", "#334139", "#566E58", "#99B898", "#FECEAB"),
    }
    c1, c2, c3, c4, c5 = color_map.get(name, ("#111827", "#1F2937", "#374151", "#9CA3AF", "#F3F4F6"))
    return f"""<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" width="100" height="100" viewBox="0 0 100 100" version="1.1">
  <defs>
    <linearGradient id="bg_{name}" x1="0%" y1="0%" x2="100%" y2="100%">
      <stop offset="0%" stop-color="{c1}" />
      <stop offset="100%" stop-color="{c2}" />
    </linearGradient>
    <linearGradient id="acc_{name}" x1="0%" y1="0%" x2="100%" y2="100%">
      <stop offset="0%" stop-color="{c4}" />
      <stop offset="100%" stop-color="{c5}" />
    </linearGradient>
  </defs>
  <!-- Background Badge -->
  <rect x="5" y="5" width="90" height="90" rx="16" fill="url(#bg_{name})" stroke="{c3}" stroke-width="2.5" />
  <!-- Central Emblem Elements -->
  <circle cx="50" cy="50" r="28" fill="none" stroke="{c3}" stroke-width="2" opacity="0.6" />
  <circle cx="50" cy="50" r="18" fill="{c2}" stroke="url(#acc_{name})" stroke-width="2.5" />
  <!-- Icon Geometry -->
  <path d="M 50 24 L 56 38 L 72 40 L 60 52 L 64 68 L 50 60 L 36 68 L 40 52 L 28 40 L 44 38 Z" fill="url(#acc_{name})" opacity="0.3" />
  <circle cx="50" cy="50" r="8" fill="{c5}" />
  <line x1="20" y1="50" x2="32" y2="50" stroke="{c4}" stroke-width="2" stroke-linecap="round" />
  <line x1="68" y1="50" x2="80" y2="50" stroke="{c4}" stroke-width="2" stroke-linecap="round" />
  <line x1="50" y1="20" x2="50" y2="32" stroke="{c4}" stroke-width="2" stroke-linecap="round" />
  <line x1="50" y1="68" x2="50" y2="80" stroke="{c4}" stroke-width="2" stroke-linecap="round" />
</svg>"""

def generate_situation_svg(sit_name: str, positive: bool) -> str:
    if positive:
        bg_col = "#0B2545"
        border_col = "#134074"
        core_col = "#00B4D8"
        accent = "#90E0EF"
    else:
        bg_col = "#3A0808"
        border_col = "#7F1D1D"
        core_col = "#DC2626"
        accent = "#FCA5A5"

    return f"""<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" width="100" height="100" viewBox="0 0 100 100" version="1.1">
  <defs>
    <radialGradient id="rad_{sit_name}" cx="50%" cy="50%" r="50%">
      <stop offset="0%" stop-color="{core_col}" stop-opacity="0.8" />
      <stop offset="70%" stop-color="{bg_col}" stop-opacity="0.95" />
      <stop offset="100%" stop-color="{border_col}" />
    </radialGradient>
  </defs>
  <!-- Outer Glow Circle -->
  <circle cx="50" cy="50" r="45" fill="url(#rad_{sit_name})" stroke="{border_col}" stroke-width="3" />
  <!-- Secondary Decorative Ring -->
  <circle cx="50" cy="50" r="34" fill="none" stroke="{accent}" stroke-width="1.5" stroke-dasharray="4,3" opacity="0.7" />
  <!-- Central Pillar / Assembly Motif -->
  <rect x="44" y="32" width="12" height="36" rx="2" fill="{accent}" />
  <rect x="28" y="40" width="8" height="28" rx="2" fill="{accent}" opacity="0.8" />
  <rect x="64" y="40" width="8" height="28" rx="2" fill="{accent}" opacity="0.8" />
  <!-- Pediment Triangular Dome -->
  <polygon points="50,20 22,32 78,32" fill="{core_col}" stroke="{accent}" stroke-width="1.5" />
  <!-- Base Foundation -->
  <rect x="20" y="68" width="60" height="6" rx="2" fill="{accent}" />
</svg>"""

def update_policies_csv():
    policy_csv_path = WORKSPACE / "data" / "simulation" / "policies.csv"
    with open(policy_csv_path, "r", encoding="utf-8") as f:
        content = f.read().splitlines()

    existing_tokens = set()
    for line in content[1:]:
        if line.startswith("#,"):
            tok = line.split(",")[1].strip()
            existing_tokens.add(tok)

    new_rows = []
    for p in NEW_POLICIES:
        if p["name"] in existing_tokens:
            continue
        # Construct strict 22-column prefix
        # 0:#, 1:name, 2:slider, 3:flags, 4:opposites, 5:intro, 6:cancel, 7:raise, 8:lower,
        # 9:dept, 10:prereqs, 11:mincost, 12:maxcost, 13:costfunc, 14:costmult, 15:impl,
        # 16:mininc, 17:maxinc, 18:incfunc, 19:incmult, 20:natgdp, 21:#Effects
        row_cols = [
            "#",
            p["name"],
            p["slider"],
            "",
            "",
            str(p["introduce"]),
            str(p["cancel"]),
            str(p["raise"]),
            str(p["lower"]),
            p["dept"],
            "",
            str(p["mincost"]),
            str(p["maxcost"]),
            p["costfunction"],
            p["costmult"],
            str(p["impl"]),
            str(p["mininc"]),
            str(p["maxinc"]),
            p["incfunc"],
            p["incmult"],
            p["natgdp"],
            "#Effects"
        ]
        assert len(row_cols) == 22, f"Expected exactly 22 columns before effects, got {len(row_cols)}"
        assert row_cols[21] == "#Effects"
        full_row = ",".join(row_cols) + "," + ",".join(p["effects"])
        new_rows.append(full_row)

    if new_rows:
        content.extend(new_rows)
        with open(policy_csv_path, "w", encoding="utf-8", newline="\n") as f:
            f.write("\n".join(content) + "\n")
        print(f"[OK] Appended {len(new_rows)} policies to data/simulation/policies.csv")
    else:
        print("[SKIP] Policies already present in data/simulation/policies.csv")

def update_translations_policies():
    trans_path = WORKSPACE / "translations" / "English" / "policies.csv"
    with open(trans_path, "r", encoding="utf-8") as f:
        lines = [l.strip() for l in f if l.strip()]

    updated_lines = []
    signed_count = 0
    existing_tokens = set()

    sig_clean = "[Democracy 4: Grand Strategy Expansion]"

    for line in lines:
        if not line.startswith("#,"):
            updated_lines.append(line)
            continue

        parts = line.split(",", 2)
        if len(parts) < 3:
            updated_lines.append(line)
            continue

        tok = parts[1].strip()
        existing_tokens.add(tok)
        rest = parts[2]
        # rest is: Display Name,"Description"
        # Parse display name and description
        m = re.match(r'^([^,]+),"(.*)"$', rest)
        if m:
            disp = m.group(1).strip()
            desc = m.group(2).strip()
            if sig_clean not in desc:
                # Add signature
                desc = desc + SIGNATURE
                signed_count += 1
            updated_lines.append(f'#,{tok},{disp},"{desc}"')
        else:
            updated_lines.append(line)

    # Append new policies
    new_appended = 0
    for p in NEW_POLICIES:
        if p["name"] in existing_tokens:
            continue
        desc = p["desc"] + SIGNATURE
        updated_lines.append(f'#,{p["name"]},{p["display"]},"{desc}"')
        new_appended += 1

    with open(trans_path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(updated_lines) + "\n")
    print(f"[OK] Signed {signed_count} existing policies and added {new_appended} new policies in translations/English/policies.csv")

def update_mission_sliders():
    mission_path = WORKSPACE / "data" / "missions" / "d4gse_contemporary" / "d4gse_contemporary.txt"
    with open(mission_path, "r", encoding="utf-8") as f:
        raw = f.read()

    new_sliders = []
    for p in NEW_POLICIES:
        if not re.search(rf"\b{p['name']}\s*=", raw):
            new_sliders.append(f"{p['name']} = {p['default_slider']:.2f}")

    if new_sliders:
        raw = raw.rstrip() + "\n" + "\n".join(new_sliders) + "\n"
        with open(mission_path, "w", encoding="utf-8", newline="\n") as f:
            f.write(raw)
        print(f"[OK] Added {len(new_sliders)} baseline sliders to d4gse_contemporary.txt")
    else:
        print("[SKIP] Baseline sliders already present in d4gse_contemporary.txt")

def generate_svg_icons():
    svg_dir = WORKSPACE / "data" / "svg"
    svg_dir.mkdir(parents=True, exist_ok=True)

    # Policy icons
    for p in NEW_POLICIES:
        svg_file = svg_dir / f"icons_{p['name']}.svg"
        if not svg_file.exists():
            svg_content = generate_policy_svg(p["name"])
            with open(svg_file, "w", encoding="utf-8", newline="\n") as f:
                f.write(svg_content)

    # Situation icons
    sits = [
        ("parliamentarymajority", True),
        ("hungparliament", False),
        ("coalitionfriction", False),
        ("backbenchrebellion", False),
    ]
    for sname, pos in sits:
        svg_file = svg_dir / f"sit_icons_{sname}.svg"
        if not svg_file.exists():
            svg_content = generate_situation_svg(sname, pos)
            with open(svg_file, "w", encoding="utf-8", newline="\n") as f:
                f.write(svg_content)
    print(f"[OK] Verified/generated SVG icons in {svg_dir}")

def create_situations_csv():
    # Write data/simulation/situations.csv
    sit_csv_path = WORKSPACE / "data" / "simulation" / "situations.csv"
    sit_rows = [
        ",,,prereqs,,positive,start trigger,stop trigger,cost,costfunction,income,incomefunction,,,,,,,,,,,,",
        '#,ParliamentaryMajority,LAWANDORDER,,sit_icons_parliamentarymajority,1,0.65,0.45,0,0+(1.0*x),0,0+(1.0*x),"_default_,0.1","Stability,0.4+(0.4*x)","CoalitionAgreementFramework,0.2+(0.3*x)","ParliamentaryWhipSystem,0.1+(0.2*x)","ConfidenceAndSupplyProtocol,0.15+(0.2*x)","Corruption,-0.1-(0.2*x)",#,"Stability,0.06+(0.06*x)","BusinessConfidence,0.05+(0.05*x)","Democracy,0.04+(0.04*x)","_All_,0.05+(0.05*x)","ForeignInvestment,0.03+(0.04*x)",',
        '#,HungParliament,LAWANDORDER,,sit_icons_hungparliament,0,0.60,0.40,0,0+(1.0*x),0,0+(1.0*x),"_default_,0.2","Stability,-0.4-(0.4*x)","Democracy,0.2-(0.3*x)","Corruption,0.1+(0.25*x)","CoalitionAgreementFramework,-0.2-(0.2*x)","ConfidenceAndSupplyProtocol,-0.2-(0.2*x)",#,"Stability,-0.08-(0.08*x)","BusinessConfidence,-0.06-(0.08*x)","_All_,-0.05-(0.05*x)","ForeignInvestment,-0.04-(0.06*x)","GDP,-0.03-(0.04*x)",',
        '#,CoalitionFriction,LAWANDORDER,,sit_icons_coalitionfriction,0,0.58,0.38,0,0+(1.0*x),0,0+(1.0*x),"_default_,0.15","CoalitionAgreementFramework,0.3-(0.5*x)","ParliamentaryWhipSystem,-0.2+(0.3*x)","Corruption,0.15+(0.2*x)","Equality,-0.2+(0.3*x)",#,"Stability,-0.05-(0.05*x)","Democracy,-0.03-(0.04*x)","Liberal,-0.04-(0.05*x)","Conservatives,-0.04-(0.05*x)",',
        '#,BackbenchRebellion,LAWANDORDER,,sit_icons_backbenchrebellion,0,0.62,0.42,0,0+(1.0*x),0,0+(1.0*x),"_default_,0.1","ParliamentaryWhipSystem,0.2+(0.5*x)","Stability,-0.3-(0.3*x)","ParliamentaryCommitteeOversight,-0.2-(0.2*x)","ParliamentaryEthicsLobbyingBan,-0.1-(0.2*x)",#,"Stability,-0.07-(0.07*x)","Democracy,-0.05-(0.05*x)","_All_,-0.06-(0.06*x)","Liberal,-0.05-(0.06*x)","Conservatives,-0.05-(0.06*x)",'
    ]
    with open(sit_csv_path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(sit_rows) + "\n")
    print(f"[OK] Created {sit_csv_path}")

    # Write translations/English/situations.csv
    sit_trans_path = WORKSPACE / "translations" / "English" / "situations.csv"
    trans_rows = [
        '#,ParliamentaryMajority,Stable Parliamentary Majority,"Our administration commands a disciplined working majority across parliamentary benches. Government legislation passes through divisions with swift efficiency, enhancing political capital creation and national policy stability. [Democracy 4: Grand Strategy Expansion]","Whips report our parliamentary majority is disciplined and firmly in command of the legislative calendar.","Our comfortable parliamentary majority has dissipated into legislative division and deadlock."',
        '#,HungParliament,Hung Parliament,"Neither government nor opposition commands a dependable majority on the floor of the house. Crucial bills face paralysis, filibusters, and crippling procedural amendments, draining cabinet political capital. [Democracy 4: Grand Strategy Expansion]","Parliamentary divisions confirm a hung parliament; cross-bench rebellion threatens government legislative failure.","The paralysis of a hung parliament has ended as a workable legislative alignment is re-established."',
        '#,CoalitionFriction,Coalition Friction,"Ideological disagreements between coalition partners and confidence parties have escalated into public bickering. Backbenchers threaten to vote against government budget supply unless concessions are granted. [Democracy 4: Grand Strategy Expansion]","Coalition partners warn that policy divergence is threatening the stability of our parliamentary alliance.","Inter-party negotiations have resolved coalition friction and restored collective cabinet responsibility."',
        '#,BackbenchRebellion,Backbench Rebellion,"Radical government policies and rigid three-line party whips have provoked an open revolt among backbench members of parliament, devastating party discipline and public trust in our administration. [Democracy 4: Grand Strategy Expansion]","Party whips confirm that dozens of backbench MPs have defied instructions and voted against government bills.","Party whips have pacified rebellious backbench MPs and restored party discipline in legislative divisions."'
    ]
    with open(sit_trans_path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(trans_rows) + "\n")
    print(f"[OK] Created {sit_trans_path}")

    # Write data/simulation/situations/ Situation_*.txt files
    sit_dir = WORKSPACE / "data" / "simulation" / "situations"
    sit_dir.mkdir(parents=True, exist_ok=True)

    sit_txts = {
        "Situation_ParliamentaryMajority.txt": """[situation]
name = Situation_ParliamentaryMajority
token = ParliamentaryMajority
department = LAWANDORDER
positive = 1
start_trigger = 0.65
stop_trigger = 0.45
icon = sit_icons_parliamentarymajority

[influences]
0 = _default_,0.1
1 = Stability,0.4+(0.4*x)
2 = CoalitionAgreementFramework,0.2+(0.3*x)
3 = ParliamentaryWhipSystem,0.1+(0.2*x)
4 = ConfidenceAndSupplyProtocol,0.15+(0.2*x)
5 = Corruption,-0.1-(0.2*x)

[effects]
0 = Stability,0.06+(0.06*x)
1 = BusinessConfidence,0.05+(0.05*x)
2 = Democracy,0.04+(0.04*x)
3 = _All_,0.05+(0.05*x)
4 = ForeignInvestment,0.03+(0.04*x)
""",
        "Situation_HungParliament.txt": """[situation]
name = Situation_HungParliament
token = HungParliament
department = LAWANDORDER
positive = 0
start_trigger = 0.60
stop_trigger = 0.40
icon = sit_icons_hungparliament

[influences]
0 = _default_,0.2
1 = Stability,-0.4-(0.4*x)
2 = Democracy,0.2-(0.3*x)
3 = Corruption,0.1+(0.25*x)
4 = CoalitionAgreementFramework,-0.2-(0.2*x)
5 = ConfidenceAndSupplyProtocol,-0.2-(0.2*x)

[effects]
0 = Stability,-0.08-(0.08*x)
1 = BusinessConfidence,-0.06-(0.08*x)
2 = _All_,-0.05-(0.05*x)
3 = ForeignInvestment,-0.04-(0.06*x)
4 = GDP,-0.03-(0.04*x)
""",
        "Situation_CoalitionFriction.txt": """[situation]
name = Situation_CoalitionFriction
token = CoalitionFriction
department = LAWANDORDER
positive = 0
start_trigger = 0.58
stop_trigger = 0.38
icon = sit_icons_coalitionfriction

[influences]
0 = _default_,0.15
1 = CoalitionAgreementFramework,0.3-(0.5*x)
2 = ParliamentaryWhipSystem,-0.2+(0.3*x)
3 = Corruption,0.15+(0.2*x)
4 = Equality,-0.2+(0.3*x)

[effects]
0 = Stability,-0.05-(0.05*x)
1 = Democracy,-0.03-(0.04*x)
2 = Liberal,-0.04-(0.05*x)
3 = Conservatives,-0.04-(0.05*x)
""",
        "Situation_BackbenchRebellion.txt": """[situation]
name = Situation_BackbenchRebellion
token = BackbenchRebellion
department = LAWANDORDER
positive = 0
start_trigger = 0.62
stop_trigger = 0.42
icon = sit_icons_backbenchrebellion

[influences]
0 = _default_,0.1
1 = ParliamentaryWhipSystem,0.2+(0.5*x)
2 = Stability,-0.3-(0.3*x)
3 = ParliamentaryCommitteeOversight,-0.2-(0.2*x)
4 = ParliamentaryEthicsLobbyingBan,-0.1-(0.2*x)

[effects]
0 = Stability,-0.07-(0.07*x)
1 = Democracy,-0.05-(0.05*x)
2 = _All_,-0.06-(0.06*x)
3 = Liberal,-0.05-(0.06*x)
4 = Conservatives,-0.05-(0.06*x)
"""
    }

    for fname, content in sit_txts.items():
        with open(sit_dir / fname, "w", encoding="utf-8", newline="\n") as f:
            f.write(content)
    print(f"[OK] Created 4 situation files in {sit_dir}")

def create_parliamentary_dilemmas():
    dilemma_dir = WORKSPACE / "data" / "simulation" / "dilemmas"
    dilemma_dir.mkdir(parents=True, exist_ok=True)

    dilemmas_data = {
        "Dil_ParliamentaryDivision_Infrastructure": {
            "name": "Dil_ParliamentaryDivision_Infrastructure",
            "file": "Dil_ParliamentaryDivision_Infrastructure.txt",
            "influences": [
                "_random_,0.1,0.5",
                "Stability,0.2+(0.3*x)",
                "CriticalInfrastructureModernization,0.2+(0.4*x)"
            ],
            "opt0": "CreateGrudge(Stability,0.05,0.9);CreateGrudge(Liberal,-0.06,0.85);CreateGrudge(TradeUnionist,0.06,0.9);CreateGrudge(Conservatives,-0.04,0.9);",
            "opt1": "CreateGrudge(Stability,0.03,0.95);CreateGrudge(Capitalist,0.05,0.9);CreateGrudge(TradeUnionist,-0.04,0.85);CreateGrudge(Socialist,-0.04,0.85);",
            "opt2": "CreateGrudge(Democracy,0.08,0.9);CreateGrudge(Stability,-0.04,0.85);CreateGrudge(Liberal,0.05,0.9);CreateGrudge(Conservatives,0.04,0.9);",
            "title": "PARLIAMENTARY DIVISION: Critical Infrastructure Bill",
            "desc": "The omnibus Critical Infrastructure Modernization Act has reached its final legislative reading. Opposition caucuses threaten an amendment filibuster unless concession amendments are granted or an unyielding 3-line party whip is enforced.",
            "opt0_name": "Enforce 3-Line Party Whip",
            "opt0_desc": "Impose strict party discipline to force the infrastructure bill through unamended, securing critical capital projects while risking backbench resentment.",
            "opt1_name": "Concede Amendments to Coalition",
            "opt1_desc": "Negotiate fiscal concessions with coalition partners, preserving government stability and securing a bi-partisan legislative majority.",
            "opt2_name": "Grant Conscience Free Vote",
            "opt2_desc": "Allow individual MPs to vote their conscience without party sanctions, celebrating democratic autonomy at the expense of executive control."
        },
        "Dil_ParliamentaryDivision_Defense": {
            "name": "Dil_ParliamentaryDivision_Defense",
            "file": "Dil_ParliamentaryDivision_Defense.txt",
            "influences": [
                "_random_,0.1,0.5",
                "_security_,0.2+(0.3*x)",
                "DefenseProcurementModernization,0.2+(0.4*x)"
            ],
            "opt0": "CreateGrudge(_security_,0.08,0.95);CreateGrudge(Patriot,0.08,0.9);CreateGrudge(Liberal,-0.07,0.85);CreateGrudge(Democracy,-0.04,0.9);",
            "opt1": "CreateGrudge(_security_,0.04,0.95);CreateGrudge(Democracy,0.06,0.9);CreateGrudge(Liberal,0.04,0.9);CreateGrudge(Patriot,0.03,0.9);CreateGrudge(Corruption,-0.05,0.9);",
            "opt2": "CreateGrudge(Stability,-0.05,0.9);CreateGrudge(_security_,-0.05,0.9);CreateGrudge(Liberal,0.05,0.85);CreateGrudge(Patriot,-0.08,0.85);",
            "title": "PARLIAMENTARY DIVISION: Emergency Defense Procurement",
            "desc": "A classified strategic review recommends immediate capital allocation for naval fleet and space defense expansion. The parliamentary defense committee is split along partisan lines regarding procurement oversight.",
            "opt0_name": "Force Executive Defense Allocation",
            "opt0_desc": "Invoke urgent executive security powers to fast-track defense appropriations through the division lobbies without diluting amendments.",
            "opt1_name": "Accept Bi-Partisan Committee Oversight",
            "opt1_desc": "Grant parliamentary defense committees full audit subpoena authority in exchange for broad cross-bench legislative passage.",
            "opt2_name": "Postpone Bill for Strategic Audit",
            "opt2_desc": "Pause the defense division until an independent judicial audit verifies cost efficiency, placating anti-militarist critics."
        },
        "Dil_ParliamentaryDivision_SovereignWealth": {
            "name": "Dil_ParliamentaryDivision_SovereignWealth",
            "file": "Dil_ParliamentaryDivision_SovereignWealth.txt",
            "influences": [
                "_random_,0.1,0.5",
                "SovereignWealthFund,0.2+(0.4*x)",
                "Stability,0.2+(0.2*x)"
            ],
            "opt0": "CreateGrudge(Environmentalist,0.08,0.9);CreateGrudge(Technology,0.05,0.9);CreateGrudge(Capitalist,-0.04,0.85);CreateGrudge(GDP,0.03,0.9);",
            "opt1": "CreateGrudge(Stability,0.06,0.95);CreateGrudge(Capitalist,0.06,0.9);CreateGrudge(CurrencyStrength,0.04,0.9);CreateGrudge(Poor,-0.04,0.85);",
            "opt2": "CreateGrudge(Equality,0.07,0.9);CreateGrudge(Poor,0.08,0.9);CreateGrudge(Socialist,0.06,0.9);CreateGrudge(Inflation,0.03,0.85);CreateGrudge(Capitalist,-0.05,0.85);",
            "title": "PARLIAMENTARY DIVISION: Sovereign Wealth Fund Appropriations",
            "desc": "Legislation governing the capital mandate of the Sovereign Wealth Fund faces parliamentary division between factions demanding green reinvestment versus long-term reserve defense.",
            "opt0_name": "Mandate Domestic Green Reinvestment",
            "opt0_desc": "Direct fund allocations strictly toward domestic clean technology, grid interconnectors, and strategic lithium battery reserves.",
            "opt1_name": "Direct Capital to Sovereign Reserve Buffers",
            "opt1_desc": "Prioritize international hard currency bonds and gold reserves to maximize balance sheet resilience against global macroeconomic crises.",
            "opt2_name": "Authorize Citizen Equality Dividend",
            "opt2_desc": "Allocate annual fund earnings directly to lower-income citizens as a universal sovereign dividend, dramatically reducing poverty."
        },
        "Dil_ParliamentaryCrisis_NoConfidence": {
            "name": "Dil_ParliamentaryCrisis_NoConfidence",
            "file": "Dil_ParliamentaryCrisis_NoConfidence.txt",
            "influences": [
                "_random_,0.1,0.5",
                "Stability,0.4-(0.5*x)",
                "Corruption,0.1+(0.3*x)"
            ],
            "opt0": "CreateGrudge(Stability,0.08,0.9);CreateGrudge(Democracy,-0.05,0.85);CreateGrudge(Liberal,-0.06,0.85);CreateGrudge(Conservatives,0.05,0.9);",
            "opt1": "CreateGrudge(Stability,0.04,0.95);CreateGrudge(Socialist,0.05,0.9);CreateGrudge(TradeUnionist,0.05,0.9);CreateGrudge(Capitalist,-0.04,0.85);CreateGrudge(Corruption,0.02,0.9);",
            "opt2": "CreateGrudge(Democracy,0.09,0.95);CreateGrudge(Stability,-0.08,0.85);CreateGrudge(BusinessConfidence,-0.06,0.85);CreateGrudge(_All_,0.04,0.9);",
            "title": "PARLIAMENTARY CRISIS: Vote of No Confidence",
            "desc": "Accusing the cabinet of overreach and ministerial mismanagement, the unified opposition benches have tabled a formal motion of No Confidence in the government.",
            "opt0_name": "Enforce Severe 3-Line Whip & Party Discipline",
            "opt0_desc": "Threaten all rebel MPs with immediate expulsion and withdrawal of party endorsement to defeat the motion with an iron fist.",
            "opt1_name": "Sign Emergency Coalition Concession Pact",
            "opt1_desc": "Offer junior coalition partners immediate cabinet seats and legislative vetoes to secure their votes in the confidence division.",
            "opt2_name": "Dissolve Parliament for Snap General Election",
            "opt2_desc": "Reject parliamentary blackmail and advise the head of state to dissolve parliament for an immediate general election campaign."
        },
        "Dil_ParliamentaryAmendment_CoalitionConcession": {
            "name": "Dil_ParliamentaryAmendment_CoalitionConcession",
            "file": "Dil_ParliamentaryAmendment_CoalitionConcession.txt",
            "influences": [
                "_random_,0.1,0.5",
                "Stability,0.2-(0.3*x)",
                "Corruption,0.2+(0.2*x)"
            ],
            "opt0": "CreateGrudge(Stability,0.06,0.95);CreateGrudge(Corruption,-0.07,0.9);CreateGrudge(Democracy,0.07,0.9);CreateGrudge(Liberal,0.06,0.9);CreateGrudge(Conservatives,-0.04,0.85);",
            "opt1": "CreateGrudge(Stability,-0.07,0.85);CreateGrudge(Democracy,-0.04,0.9);CreateGrudge(Liberal,-0.05,0.85);CreateGrudge(Patriot,0.05,0.9);CreateGrudge(Conservatives,0.04,0.9);",
            "opt2": "CreateGrudge(Stability,0.03,0.95);CreateGrudge(Corruption,-0.04,0.9);CreateGrudge(Democracy,0.04,0.9);CreateGrudge(_All_,0.03,0.9);",
            "title": "PARLIAMENTARY AMENDMENT: Coalition Concession Demand",
            "desc": "Junior coalition partners have threatened to withdraw their confidence and supply support unless the cabinet accepts an urgent statutory amendment banning lobbying.",
            "opt0_name": "Accept All Coalition Reform Demands",
            "opt0_desc": "Incorporate statutory lobbying bans and committee oversight to guarantee long-term parliamentary legislative stability.",
            "opt1_name": "Reject Demands and Assert Prime Ministerial Prerogative",
            "opt1_desc": "Stand firm on prime ministerial authority and call the coalition partners' bluff, daring them to collapse the government.",
            "opt2_name": "Compromise on Independent Ethics Oversight",
            "opt2_desc": "Form an independent parliamentary ethics advisory panel without conceding immediate statutory bans, pacifying moderate partners."
        }
    }

    # Write dilemma TXT files
    for tok, d in dilemmas_data.items():
        fpath = dilemma_dir / d["file"]
        influences_str = "\n".join(f"{i} = {inf}" for i, inf in enumerate(d["influences"]))
        txt_content = f"""[dilemma]
name = {d['name']}

[influences]
{influences_str}

[option0]
OnImplement = {d['opt0']}

[option1]
OnImplement = {d['opt1']}

[option2]
OnImplement = {d['opt2']}
"""
        with open(fpath, "w", encoding="utf-8", newline="\n") as f:
            f.write(txt_content)

    print(f"[OK] Created 5 dilemma files in {dilemma_dir}")

    # Update translations/English/dilemmas.csv
    trans_dilemmas_path = WORKSPACE / "translations" / "English" / "dilemmas.csv"
    with open(trans_dilemmas_path, "r", encoding="utf-8") as f:
        existing_lines = [l.strip() for l in f if l.strip()]

    existing_dilemma_tokens = set()
    for l in existing_lines:
        if l.startswith("#,"):
            existing_dilemma_tokens.add(l.split(",")[1].strip())

    new_dil_lines = []
    for tok, d in dilemmas_data.items():
        if tok not in existing_dilemma_tokens:
            new_dil_lines.append(f'#,{tok},{d["title"]},"{d["desc"]}"')
            new_dil_lines.append(f'#,{tok}_0,{d["opt0_name"]},"{d["opt0_desc"]}"')
            new_dil_lines.append(f'#,{tok}_1,{d["opt1_name"]},"{d["opt1_desc"]}"')
            new_dil_lines.append(f'#,{tok}_2,{d["opt2_name"]},"{d["opt2_desc"]}"')

    if new_dil_lines:
        existing_lines.extend(new_dil_lines)
        with open(trans_dilemmas_path, "w", encoding="utf-8", newline="\n") as f:
            f.write("\n".join(existing_lines) + "\n")
        print(f"[OK] Appended {len(new_dil_lines)} lines to translations/English/dilemmas.csv")
    else:
        print("[SKIP] Dilemmas already in translations/English/dilemmas.csv")

def create_one_click_launcher():
    bat_content = """@echo off
setlocal enabledelayedexpansion
title Democracy 4: Grand Strategy Expansion (D4GSE) Launcher
color 0B

echo ===============================================================================
echo        DEMOCRACY 4: GRAND STRATEGY EXPANSION (D4GSE) LAUNCHER
echo ===============================================================================
echo.
echo [1/3] Synchronizing latest mod policies, situations, and dilemmas to game...
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0src\\sync_to_game.ps1"
if %ERRORLEVEL% NEQ 0 (
    echo [WARNING] Automatic sync returned exit code %ERRORLEVEL%. Continuing launch...
) else (
    echo [OK] Mod files synchronized successfully.
)

echo.
echo [2/3] Checking Democracy 4 installation...
set "D4_EXE=C:\\Program Files (x86)\\Steam\\steamapps\\common\\Democracy 4\\Democracy4.exe"

if exist "%D4_EXE%" (
    echo [OK] Democracy 4 found at: "%D4_EXE%"
    echo.
    echo [3/3] Launching Democracy 4 with D4GSE Grand Strategy Expansion...
    start "" "%D4_EXE%"
) else (
    echo [INFO] Direct executable not found. Launching via Steam protocol...
    echo.
    echo [3/3] Launching Democracy 4 via Steam (AppID 1410710)...
    start steam://rungameid/1410710
)

echo.
echo ===============================================================================
echo  D4GSE is active! Have fun managing your Parliament and Grand Strategy!
echo ===============================================================================
timeout /t 5 >nul
"""
    bat_path = WORKSPACE / "Launch_D4GSE.bat"
    with open(bat_path, "w", encoding="utf-8", newline="\r\n") as f:
        f.write(bat_content)
    print(f"[OK] Created {bat_path}")

def update_sync_script():
    sync_script_path = WORKSPACE / "src" / "sync_to_game.ps1"
    with open(sync_script_path, "r", encoding="utf-8") as f:
        content = f.read()

    # Ensure situations.csv and situations dir are in sync items
    if '"data\\simulation\\situations.csv"' not in content:
        content = content.replace(
            '"data\\simulation\\policies.csv",',
            '"data\\simulation\\policies.csv",\n    "data\\simulation\\situations.csv",\n    "data\\simulation\\situations",'
        )
        with open(sync_script_path, "w", encoding="utf-8", newline="\n") as f:
            f.write(content)
        print("[OK] Updated src/sync_to_game.ps1 to include situations.csv and situations/")

def update_verify_script():
    verify_path = WORKSPACE / "verify_d4gse.ps1"
    with open(verify_path, "r", encoding="utf-8") as f:
        content = f.read()

    # Ensure situations.csv is in TC-08 sync check
    if '"data\\simulation\\situations.csv"' not in content:
        content = content.replace(
            '"data\\simulation\\policies.csv",',
            '"data\\simulation\\policies.csv",\n    "data\\simulation\\situations.csv",'
        )
        with open(verify_path, "w", encoding="utf-8", newline="\n") as f:
            f.write(content)
        print("[OK] Updated verify_d4gse.ps1 to verify situations.csv in TC-08")

def main():
    print("=== D4GSE Full Parliamentary & Grand Strategy Application ===")
    update_policies_csv()
    update_translations_policies()
    update_mission_sliders()
    generate_svg_icons()
    create_situations_csv()
    create_parliamentary_dilemmas()
    create_one_click_launcher()
    update_sync_script()
    update_verify_script()
    print("=== Application completed successfully! ===")

if __name__ == "__main__":
    main()
