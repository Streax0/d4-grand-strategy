#!/usr/bin/env python3
"""
Democracy 4: Grand Strategy Expansion (D4GSE)
Policy Icon Repair & Workshop Mod Ingestion Engine

This script:
1. Resolves and repairs all 100+ existing D4GSE policy SVGs so filenames are strictly lowercase.
2. Scans Steam Workshop (AppID 1410710) and user directories for downloaded mods.
3. Extracts and catalogs unique policies across downloaded mods.
4. Rebalances values and refines equations to fit D4GSE neural net simulation standards.
5. Remaps unsupported/invented target neurons to canonical Democracy 4 neurons.
6. Ingests or generates 100x100 SVG icons (named icons_<lowercase>.svg).
7. Appends [Democracy 4: Grand Strategy Expansion] to all English policy descriptions.
8. Updates mission scenarios so all policies have baseline slider configurations.
9. Deploys validated policies, translations, missions, and lowercase icons to game directories.
"""

import os
import re
import csv
import shutil
import xml.etree.ElementTree as ET

WORKSPACE_DIR = r"c:\Users\damia\OneDrive\Pulpit\mod"
WORKSHOP_DIR = r"C:\Program Files (x86)\Steam\steamapps\workshop\content\1410710"
DOCS_MOD_DIRS = [
    r"C:\Users\damia\OneDrive\Dokumenty\My Games\Democracy4\mods\d4gse",
    r"C:\Users\damia\Documents\My Games\Democracy4\mods\d4gse"
]
BASE_GAME_CSV = r"C:\Program Files (x86)\Steam\steamapps\common\Democracy 4\data\simulation\policies.csv"

CHEAT_MOD_IDS = {"2260951656", "2250394068"}
VALID_DEPTS = {"ECONOMY", "WELFARE", "LAWANDORDER", "PUBLICSERVICES", "TAX", "TRANSPORT", "FOREIGNPOLICY"}

# Mapping unknown or invented targets to canonical Democracy 4 simulation neurons
TARGET_REMAP = {
    "ActualThreat": "_security_",
    "AgriculturalEconomy": "Farmers",
    "ArmsIndustry": "GDP",
    "BankruptcyRate": "BusinessConfidence",
    "ClassConsciousness": "Socialist",
    "CoalIndustry": "CO2Emissions",
    "CoalMining": "CO2Emissions",
    "Competitiveness": "GDP",
    "ConsumerDemand": "GDP",
    "Culture": "ArtsSubsidies",
    "CyberCrime": "InternetCrime",
    "CyberSecurity": "Cyberwarfare",
    "DebtDeflationSpiral": "DebtCrisis",
    "FinancialFragility": "DebtCrisis",
    "ForeignThreat": "_security_",
    "GlobalInfluence": "ForeignRelations",
    "HighIncome": "Wealthy",
    "HouseholdFinancialStress": "PovertyRate",
    "ImmigrantProtests": "RacialTension",
    "IndustrialUnrest": "TradeUnionist",
    "InflationTarget": "Inflation",
    "InternationalCooperation": "ForeignRelations",
    "InvestmentDemand": "ForeignInvestment",
    "LaborConfidence": "TradeUnionist",
    "MiddleEastChaos": "ForeignRelations",
    "MilitaryPower": "Patriot",
    "MilitaryStrength": "Patriot",
    "MinskyMoment": "DebtCrisis",
    "NuclearProliferation": "_security_",
    "OrganisedCrime": "Organised Crime",
    "OrphansAndHomelessMinors": "Homelessness",
    "Patriots": "Patriot",
    "PoliticalCapital": "Stability",
    "PrivateBankruptcies": "DebtCrisis",
    "PrivateDebtRatio": "DebtCrisis",
    "PublicHealth": "Health",
    "RealInterestRate": "Inflation",
    "RuralDevelopment": "Farmers",
    "SpaceCost": "Technology",
    "SpaceSupremacy": "Technology",
    "SpaceTourism": "Tourism",
    "landtax_income": "GDP",
    "StrayAnimals": "Environment",
    "UnionDensity": "TradeUnionist",
    "UnionReformism": "TradeUnionist",
    "_default_": "Stability",
    "_effectivedebt_": "DebtCrisis",
    "_global_interest_rates_": "Inflation",
    "_global_liberalism": "_global_liberalism_",
    "_global_socialism": "_global_socialism_",
    "_globaleconomy_": "GDP",
    "_percept_compassion": "Liberal",
    "_percept_strength": "Patriot",
    "_percept_trust": "Stability",
    "_year": "Stability",
    "agricultural_industry": "Farmers",
    "agriculture_productivity_crisis": "FoodPrice",
    "agriculture_sector": "Farmers",
    "average_travel_time": "TrafficCongestion",
    "bank_liquidity": "ForeignInvestment",
    "bicycle_usage": "BusUsage",
    "booming_car_industry": "CarUsage",
    "business_spending": "GDP",
    "communications_sector": "Technology",
    "construction_activity": "GDP",
    "consumer_goods_industry": "GDP",
    "consumer_spending": "GDP",
    "domestic_trade": "GDP",
    "economically_independent": "GDP",
    "electromechanical_industry": "Technology",
    "energy_prices": "OilPrice",
    "envrionment": "Environment",
    "everyone": "_all_",
    "exports": "InternationalTrade",
    "extractivist_industry": "Environment",
    "financial_sector": "ForeignInvestment",
    "food_price_slump": "FoodPrice",
    "foreign_exchange_markets": "CurrencyStrength",
    "high_tech_industry": "Technology",
    "hydrocarbon_industry": "OilDemand",
    "idl_standing": "ForeignRelations",
    "imports": "InternationalTrade",
    "infraestructural_profusion": "RailUsage",
    "infrastructure_quality": "RailUsage",
    "kingdom": "Patriot",
    "labor_unrest": "TradeUnionist",
    "manufacturing_sector": "GDP",
    "market_distortion_index": "Corruption",
    "military_strength": "Patriot",
    "noise_pollution": "Environment",
    "passport_fraud": "ImmigrationDemand",
    "railway_monopoly": "RailUsage",
    "reaction": "Conservatives",
    "road_freight": "CarUsage",
    "services_participation": "GDP",
    "state_controlled_gdp": "GDP",
    "stock_market_stability": "ForeignInvestment",
    "tax_welfare_equity": "Equality",
    "trade_balance": "InternationalTrade",
    "trade_war": "InternationalTrade",
    "traffic_accidents": "TrafficCongestion",
    "trams_usage": "BusUsage",
    "transformation_industry": "Technology",
    "truck_driver_shortage": "OilDemand",
    "underground_unions": "TradeUnionist",
    "united_against_global_warming": "Environmentalist",
    "wage_gains_": "Wages",
    "youthcrime": "ViolentCrimeRate"
}

# Department visual themes for procedural SVG generation
DEPT_STYLES = {
    "ECONOMY": {
        "bg_start": "#1E293B", "bg_end": "#0F172A", "accent": "#F59E0B", "stroke": "#FBBF24",
        "symbol": "M 32 68 L 32 52 M 44 68 L 44 42 M 56 68 L 56 34 M 68 68 L 68 24 M 28 46 L 44 32 L 56 40 L 72 20"
    },
    "WELFARE": {
        "bg_start": "#1E293B", "bg_end": "#0F172A", "accent": "#EC4899", "stroke": "#F472B6",
        "symbol": "M 50 72 C 30 54 24 42 24 34 C 24 26 30 22 38 22 C 44 22 48 26 50 29 C 52 26 56 22 62 22 C 70 22 76 26 76 34 C 76 42 70 54 50 72 Z"
    },
    "LAWANDORDER": {
        "bg_start": "#1E293B", "bg_end": "#0F172A", "accent": "#3B82F6", "stroke": "#60A5FA",
        "symbol": "M 50 20 L 74 30 V 50 C 74 65 64 74 50 80 C 36 74 26 65 26 50 V 30 Z M 50 32 V 64 M 38 48 H 62"
    },
    "PUBLICSERVICES": {
        "bg_start": "#1E293B", "bg_end": "#0F172A", "accent": "#06B6D4", "stroke": "#22D3EE",
        "symbol": "M 24 74 H 76 V 78 H 24 Z M 28 74 V 40 H 72 V 74 Z M 50 22 L 76 36 H 24 Z M 44 54 H 56 V 74 H 44 Z"
    },
    "TAX": {
        "bg_start": "#1E293B", "bg_end": "#0F172A", "accent": "#10B981", "stroke": "#34D399",
        "symbol": "M 50 18 C 34 18 24 28 24 44 C 24 62 38 72 50 82 C 62 72 76 62 76 44 C 76 28 66 18 50 18 Z M 46 32 H 54 M 50 32 V 58 M 44 40 H 56 M 44 50 H 56"
    },
    "TRANSPORT": {
        "bg_start": "#1E293B", "bg_end": "#0F172A", "accent": "#F97316", "stroke": "#FB923C",
        "symbol": "M 26 34 H 74 V 62 C 74 66 70 70 66 70 H 34 C 30 70 26 66 26 62 Z M 32 70 L 28 78 M 68 70 L 72 78 M 36 44 H 46 V 54 H 36 Z M 54 44 H 64 V 54 H 54 Z"
    },
    "FOREIGNPOLICY": {
        "bg_start": "#1E293B", "bg_end": "#0F172A", "accent": "#8B5CF6", "stroke": "#A78BFA",
        "symbol": "M 50 20 A 30 30 0 1 0 50 80 A 30 30 0 1 0 50 20 Z M 22 50 H 78 M 50 20 C 60 32 64 42 64 50 C 64 58 60 68 50 80 C 40 68 36 58 36 50 C 36 42 40 32 50 20 Z"
    }
}


def generate_svg_icon(policy_name: str, department: str, output_path: str):
    """Generates a valid 100x100 SVG icon matching the policy's department theme."""
    style = DEPT_STYLES.get(department, DEPT_STYLES["PUBLICSERVICES"])
    svg_content = f'''<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" width="100" height="100" viewBox="0 0 100 100" version="1.1" id="svg_{policy_name.lower()}">
  <defs>
    <linearGradient id="bg_{policy_name.lower()}" x1="0%" y1="0%" x2="100%" y2="100%">
      <stop offset="0%" stop-color="{style['bg_start']}" />
      <stop offset="100%" stop-color="{style['bg_end']}" />
    </linearGradient>
    <linearGradient id="accent_{policy_name.lower()}" x1="0%" y1="0%" x2="100%" y2="100%">
      <stop offset="0%" stop-color="{style['accent']}" />
      <stop offset="100%" stop-color="{style['stroke']}" />
    </linearGradient>
  </defs>
  <rect x="5" y="5" width="90" height="90" rx="18" fill="url(#bg_{policy_name.lower()})" stroke="{style['stroke']}" stroke-width="2.2" />
  <circle cx="50" cy="50" r="32" fill="none" stroke="{style['accent']}" stroke-width="1.2" stroke-dasharray="3,3" opacity="0.4" />
  <path d="{style['symbol']}" fill="none" stroke="#FFFFFF" stroke-width="2.6" stroke-linecap="round" stroke-linejoin="round" />
</svg>
'''
    with open(output_path, "w", encoding="utf-8") as f:
        f.write(svg_content)


def normalize_svg_file(input_path: str, output_path: str, department: str, policy_name: str):
    """Ensures an existing SVG is strictly 100x100 with valid root attributes."""
    try:
        tree = ET.parse(input_path)
        root = tree.getroot()
        root.attrib["width"] = "100"
        root.attrib["height"] = "100"
        root.attrib["viewBox"] = "0 0 100 100"
        tree.write(output_path, encoding="utf-8", xml_declaration=True)
    except Exception:
        # Fallback to procedural generation if corrupt
        generate_svg_icon(policy_name, department, output_path)


def sanitize_equation(eq_str: str, target_neuron: str = "") -> str:
    """Refines equations to fit D4GSE neural net standards."""
    eq = eq_str.strip()
    if not eq:
        return "0+(0.02*x)"

    # If it's raw currency (magnitude > 10.0), scale down to neural net percentage (e.g. 0.05 + 0.10*x)
    if any(k in target_neuron.lower() for k in ["_income_fixed", "_fixed"]) or re.search(r'\b[1-9][0-9]+\b', eq):
        is_neg = eq.startswith("-") or "0-" in eq
        if is_neg:
            return "0-(0.05*x)"
        else:
            return "0.03+(0.06*x)"

    # Fix syntax glitches
    eq = eq.replace("--", "+").replace("++", "+")
    eq = eq.replace("+-", "-").replace("-+", "-")
    eq = eq.replace("-,", ",-").replace("+,", ",+")
    eq = eq.replace("0+(-", "0-(")

    # Fix missing operator before parenthesis: 0.4(+0.1*x) -> 0.4+(0.1*x)
    eq = re.sub(r'([0-9\.]+)\(([+-])', r'\1\2(', eq)
    eq = re.sub(r'([0-9\.]+)\(', r'\1*(', eq)

    # Fix trailing operators
    eq = re.sub(r'[\+\-\*\/]+$', '', eq).strip()

    # Ensure parentheses match
    open_c = eq.count("(")
    close_c = eq.count(")")
    if open_c > close_c:
        eq += ")" * (open_c - close_c)
    elif close_c > open_c:
        eq = "(" * (close_c - open_c) + eq
    return eq


def get_base_game_policies() -> set:
    names = set()
    if os.path.exists(BASE_GAME_CSV):
        with open(BASE_GAME_CSV, "r", encoding="latin1", errors="ignore") as f:
            reader = csv.reader(f)
            for row in reader:
                if row and len(row) > 1 and row[0].strip().startswith("#"):
                    names.add(row[1].strip().lower())
    return names


def normalize_title(name: str) -> str:
    """Converts snake_case or camelCase to Clean Title Case."""
    if "_" in name:
        return " ".join(word.capitalize() for word in name.split("_"))
    return re.sub(r'([A-Z])', r' \1', name).strip()


def run_pipeline():
    print("=" * 70)
    print(" Democracy 4: Grand Strategy Expansion - Policy & Icon Engine")
    print("=" * 70)

    base_names = get_base_game_policies()
    print(f"[INFO] Loaded {len(base_names)} base game policies.")

    # 1. Inspect existing D4GSE policies
    d4gse_pol_csv = os.path.join(WORKSPACE_DIR, "data", "simulation", "policies.csv")
    d4gse_trans_csv = os.path.join(WORKSPACE_DIR, "translations", "English", "policies.csv")
    d4gse_svg_dir = os.path.join(WORKSPACE_DIR, "data", "svg")
    d4gse_scenario = os.path.join(WORKSPACE_DIR, "data", "missions", "d4gse_contemporary", "d4gse_contemporary.txt")

    os.makedirs(d4gse_svg_dir, exist_ok=True)

    # Lowercase and normalize all existing SVGs in workspace
    for fname in os.listdir(d4gse_svg_dir):
        lower_name = fname.lower()
        src = os.path.join(d4gse_svg_dir, fname)
        if fname != lower_name:
            tmp = os.path.join(d4gse_svg_dir, f"__tmp__{lower_name}")
            dst = os.path.join(d4gse_svg_dir, lower_name)
            os.rename(src, tmp)
            os.rename(tmp, dst)
            src = dst
        # Normalize dimension to 100x100
        try:
            tree = ET.parse(src)
            root = tree.getroot()
            root.attrib["width"] = "100"
            root.attrib["height"] = "100"
            root.attrib["viewBox"] = "0 0 100 100"
            tree.write(src, encoding="utf-8", xml_declaration=True)
        except Exception:
            pass

    print("[OK] Workspace SVG directory sanitized and normalized to 100x100.")

    # Load existing D4GSE original 117 policies
    existing_policies = {} # lower_name -> dict
    with open(d4gse_pol_csv, "r", encoding="latin1", errors="ignore") as f:
        reader = csv.reader(f)
        header = next(reader)
        for row in reader:
            if row and len(row) > 1 and row[0].strip().startswith("#"):
                pname = row[1].strip()
                # Only keep original 117 (before any imported expansion)
                if len(existing_policies) < 117:
                    cleaned_row = [cell.strip('"') if idx > 21 else cell for idx, cell in enumerate(row)]
                    existing_policies[pname.lower()] = {
                        "name": pname,
                        "row": cleaned_row,
                        "is_d4gse_original": True
                    }

    print(f"[INFO] Loaded {len(existing_policies)} existing D4GSE native policies.")

    # Load existing translations
    existing_trans = {}
    if os.path.exists(d4gse_trans_csv):
        with open(d4gse_trans_csv, "r", encoding="latin1", errors="ignore") as f:
            reader = csv.reader(f)
            for row in reader:
                if row and len(row) > 1 and row[0].strip().startswith("#"):
                    pname = row[1].strip()
                    display = row[2].strip() if len(row) > 2 else pname
                    desc = row[3].strip() if len(row) > 3 else ""
                    existing_trans[pname.lower()] = (display, desc)

    # 2. Scan Workshop Mods for unique policies
    print(f"[INFO] Scanning workshop directory: {WORKSHOP_DIR}...")
    workshop_policies = {} # lower_name -> dict

    for item in sorted(os.listdir(WORKSHOP_DIR)):
        if item in CHEAT_MOD_IDS:
            continue
        mod_dir = os.path.join(WORKSHOP_DIR, item)
        if not os.path.isdir(mod_dir):
            continue

        pol_file = os.path.join(mod_dir, "data", "simulation", "policies.csv")
        trans_file = os.path.join(mod_dir, "translations", "English", "policies.csv")
        svg_dir = os.path.join(mod_dir, "data", "svg")

        if not os.path.exists(pol_file):
            continue

        # Load mod translations
        mod_trans = {}
        if os.path.exists(trans_file):
            with open(trans_file, "r", encoding="latin1", errors="ignore") as tf:
                treader = csv.reader(tf)
                for trow in treader:
                    if trow and len(trow) > 2 and trow[0].strip().startswith("#"):
                        tpname = trow[1].strip().lower()
                        tdisplay = trow[2].strip()
                        tdesc = trow[3].strip() if len(trow) > 3 else ""
                        mod_trans[tpname] = (tdisplay, tdesc)

        # Map mod SVGs
        mod_svgs = {}
        if os.path.exists(svg_dir):
            for sf in os.listdir(svg_dir):
                if sf.lower().endswith(".svg"):
                    mod_svgs[sf.lower()] = os.path.join(svg_dir, sf)

        with open(pol_file, "r", encoding="latin1", errors="ignore") as pf:
            reader = csv.reader(pf)
            for row in reader:
                if not row or len(row) < 2 or not row[0].strip().startswith("#"):
                    continue
                pname = row[1].strip()
                plow = pname.lower()

                # Skip if already in base game or existing D4GSE
                if plow in base_names or plow in existing_policies:
                    continue

                if plow not in workshop_policies:
                    workshop_policies[plow] = {
                        "name": pname,
                        "mod": item,
                        "row": row,
                        "trans": mod_trans.get(plow),
                        "svg": mod_svgs.get(f"icons_{plow}.svg") or mod_svgs.get(f"{plow}.svg")
                    }

    print(f"[OK] Extracted {len(workshop_policies)} unique high-value policies from workshop mods.")

    # 3. Process, Rebalance, & Neural-Net Refine Imported Policies
    imported_rows = []
    imported_trans = []
    svgs_copied = 0
    svgs_generated = 0

    for plow, pdata in sorted(workshop_policies.items()):
        pname = pdata["name"]
        raw_row = pdata["row"]
        mod_id = pdata["mod"]

        # Determine department
        dept = "PUBLICSERVICES"
        dept_idx = 9
        for idx in [9, 8, 7, 6, 10]:
            if idx < len(raw_row) and raw_row[idx].strip() in VALID_DEPTS:
                dept = raw_row[idx].strip()
                dept_idx = idx
                break

        slider = "default"
        if dept == "TAX":
            slider = "tax"
        elif len(raw_row) > 2 and raw_row[2].strip() and raw_row[2].strip() != pname:
            slider = raw_row[2].strip()

        shift = (dept_idx - 9) if dept_idx in [7, 8, 9, 10] else 0

        # Rebalance political capital
        introduce = 20
        cancel = 18
        raise_cap = 10
        lower_cap = 10
        try:
            introduce = max(6, min(40, int(float(raw_row[5 + shift])))) if len(raw_row) > 5 + shift and raw_row[5 + shift].strip() else 20
            cancel = max(4, min(35, int(float(raw_row[6 + shift])))) if len(raw_row) > 6 + shift and raw_row[6 + shift].strip() else 18
            raise_cap = max(2, min(20, int(float(raw_row[7 + shift])))) if len(raw_row) > 7 + shift and raw_row[7 + shift].strip() else 10
            lower_cap = max(2, min(20, int(float(raw_row[8 + shift])))) if len(raw_row) > 8 + shift and raw_row[8 + shift].strip() else 10
        except (ValueError, TypeError):
            pass

        # Clear country-specific prereqs
        prereqs = ""
        prereq_idx = 10 + shift
        if len(raw_row) > prereq_idx and raw_row[prereq_idx].strip():
            raw_prereq = raw_row[prereq_idx].strip()
            if not any(raw_prereq.startswith(p) for p in ["_prereq_pl", "_prereq_arg", "_prereq_bra", "_prereq_eu", "_prereq_ru"]):
                prereqs = raw_prereq

        # Cost & Income parsing with monotonicity guarantee
        mincost = 0.0
        maxcost = 0.0
        try:
            c1_idx = 11 + shift
            c2_idx = 12 + shift
            val1 = float(raw_row[c1_idx]) if len(raw_row) > c1_idx and raw_row[c1_idx].strip() else 0.0
            val2 = float(raw_row[c2_idx]) if len(raw_row) > c2_idx and raw_row[c2_idx].strip() else 0.0
            mincost, maxcost = sorted([max(0.0, val1), max(0.0, val2)])
        except (ValueError, TypeError):
            pass

        minincome = 0.0
        maxincome = 0.0
        try:
            i1_idx = 16 + shift
            i2_idx = 17 + shift
            val1 = float(raw_row[i1_idx]) if len(raw_row) > i1_idx and raw_row[i1_idx].strip() else 0.0
            val2 = float(raw_row[i2_idx]) if len(raw_row) > i2_idx and raw_row[i2_idx].strip() else 0.0
            minincome, maxincome = sorted([max(0.0, val1), max(0.0, val2)])
        except (ValueError, TypeError):
            pass

        # Enforce financial monotonicity bounds
        mincost, maxcost = sorted([mincost, maxcost])
        minincome, maxincome = sorted([minincome, maxincome])

        implementation = 2
        impl_idx = 15 + shift
        try:
            implementation = max(1, min(8, int(float(raw_row[impl_idx])))) if len(raw_row) > impl_idx and raw_row[impl_idx].strip() else 2
        except (ValueError, TypeError):
            pass

        # Parse & sanitize neural net effects
        effects = []
        eff_start = False
        for col in raw_row:
            col_s = col.strip()
            if col_s in ["#Effects", "#"]:
                eff_start = True
                continue
            if eff_start and col_s and col_s != "#Effects":
                parts = [p.strip() for p in col_s.split(",")]
                if len(parts) >= 2:
                    raw_target = parts[0].strip('"')
                    clean_target = raw_target.strip('#" ,').strip().lower()
                    if clean_target in ["effects", "uncancellable", "#", ""]:
                        continue

                    # Remap unknown targets
                    target = TARGET_REMAP.get(raw_target, raw_target)
                    target = TARGET_REMAP.get(clean_target, target)
                    if target.endswith("_income_fixed"):
                        # Convert fixed income to standard voter income
                        target = target.replace("_income_fixed", "_income")
                    elif target.endswith("_income") and target[:-7].lower() in base_names:
                        target = target[:-7]

                    eq = sanitize_equation(parts[1], target)
                    delay = f",{parts[2]}" if len(parts) >= 3 and parts[2].isdigit() else ""
                    if target and eq:
                        effects.append(f"{target},{eq}{delay}")

        # Fallback effect if empty
        if not effects:
            if dept == "ECONOMY":
                effects.append("GDP,0.02+(0.03*x),4")
            elif dept == "TAX":
                effects.append("GDP,-0.01-(0.02*x),4")
            elif dept == "WELFARE":
                effects.append("Equality,0.03+(0.04*x),4")
            else:
                effects.append("Stability,0.02+(0.03*x),4")

        # Construct sanitized CSV row with #Effects at index 21
        rebalanced_row = [
            "#",
            pname,
            slider,
            "",
            "",
            str(introduce),
            str(cancel),
            str(raise_cap),
            str(lower_cap),
            dept,
            prereqs,
            str(mincost),
            str(maxcost),
            "0+(1.0*x)",
            "",
            str(implementation),
            str(minincome),
            str(maxincome),
            "0+(1.0*x)",
            "",
            "",
            "#Effects"
        ] + effects

        imported_rows.append(rebalanced_row)

        # Translation
        display_name = normalize_title(pname)
        desc_text = f"Strategic national initiative governing {display_name.lower()} to advance governmental priorities and domestic stability."
        if pdata["trans"]:
            tdisplay, tdesc = pdata["trans"]
            if tdisplay:
                display_name = tdisplay
            if tdesc:
                desc_text = tdesc

        # Guarantee suffix
        suffix = "\n\n[Democracy 4: Grand Strategy Expansion]"
        if not desc_text.endswith("[Democracy 4: Grand Strategy Expansion]"):
            desc_text = desc_text.strip() + suffix

        imported_trans.append([
            "#",
            pname,
            display_name,
            desc_text
        ])

        # Icon handling: strictly icons_<lowercase>.svg
        target_icon_name = f"icons_{plow}.svg"
        target_icon_path = os.path.join(d4gse_svg_dir, target_icon_name)

        if pdata["svg"] and os.path.exists(pdata["svg"]):
            normalize_svg_file(pdata["svg"], target_icon_path, dept, pname)
            svgs_copied += 1
        else:
            generate_svg_icon(pname, dept, target_icon_path)
            svgs_generated += 1

    print(f"[OK] Icon Processing Complete: {svgs_copied} processed from workshop, {svgs_generated} procedurally generated.")

    # 4. Write Unified Policies CSV
    all_rows = [header]
    for pdata in existing_policies.values():
        all_rows.append(pdata["row"])
    for row in imported_rows:
        all_rows.append(row)

    with open(d4gse_pol_csv, "w", newline="", encoding="utf-8") as f:
        writer = csv.writer(f)
        for r in all_rows:
            writer.writerow(r)

    print(f"[SUCCESS] data/simulation/policies.csv updated: {len(all_rows)-1} total policies (117 native + {len(imported_rows)} imported).")

    # 5. Write Unified English Translations CSV
    all_trans = []
    for plow, pdata in existing_policies.items():
        pname = pdata["name"]
        if plow in existing_trans:
            disp, dsc = existing_trans[plow]
            if not dsc.endswith("[Democracy 4: Grand Strategy Expansion]"):
                dsc = dsc.strip() + "\n\n[Democracy 4: Grand Strategy Expansion]"
            all_trans.append(["#", pname, disp, dsc])
        else:
            all_trans.append(["#", pname, normalize_title(pname), f"National strategic policy.\\n\\n[Democracy 4: Grand Strategy Expansion]"])
    for trow in imported_trans:
        all_trans.append(trow)

    with open(d4gse_trans_csv, "w", newline="", encoding="utf-8") as f:
        writer = csv.writer(f)
        for r in all_trans:
            writer.writerow(r)

    print(f"[SUCCESS] translations/English/policies.csv updated: {len(all_trans)} total translation entries.")

    # 6. Update Mission Scenario (d4gse_contemporary.txt) with baseline sliders for all policies
    if os.path.exists(d4gse_scenario):
        with open(d4gse_scenario, "r", encoding="latin1") as f:
            sc_lines = f.readlines()

        new_sc_lines = []
        in_policies = False
        seen_scenario_policies = set()

        for line in sc_lines:
            stripped = line.strip()
            if stripped == "[policies]":
                in_policies = True
                new_sc_lines.append(line)
                continue
            if in_policies and stripped.startswith("["):
                # Append missing imported policies before the next section
                for r in imported_rows:
                    tok = r[1]
                    if tok.lower() not in seen_scenario_policies:
                        new_sc_lines.append(f"{tok} = 0.0\n")
                        seen_scenario_policies.add(tok.lower())
                in_policies = False
                new_sc_lines.append(line)
                continue

            if in_policies and "=" in stripped:
                p_key = stripped.split("=")[0].strip()
                seen_scenario_policies.add(p_key.lower())
            new_sc_lines.append(line)

        if in_policies:
            for r in imported_rows:
                tok = r[1]
                if tok.lower() not in seen_scenario_policies:
                    new_sc_lines.append(f"{tok} = 0.0\n")
                    seen_scenario_policies.add(tok.lower())

        with open(d4gse_scenario, "w", encoding="utf-8") as f:
            f.writelines(new_sc_lines)

        print(f"[SUCCESS] Scenario d4gse_contemporary.txt synchronized with {len(seen_scenario_policies)} policy baseline sliders.")

    # 7. Deploy to User Mod Directories
    print("\n[DEPLOY] Synchronizing all policies, translations, missions, and lowercase SVGs to Democracy 4 user folders...")
    for mod_dir in DOCS_MOD_DIRS:
        if not os.path.exists(os.path.dirname(mod_dir)):
            continue
        os.makedirs(mod_dir, exist_ok=True)

        # 7a. Copy policies.csv
        dest_sim = os.path.join(mod_dir, "data", "simulation")
        os.makedirs(dest_sim, exist_ok=True)
        shutil.copyfile(d4gse_pol_csv, os.path.join(dest_sim, "policies.csv"))

        # 7b. Copy translations/English/policies.csv
        dest_trans = os.path.join(mod_dir, "translations", "English")
        os.makedirs(dest_trans, exist_ok=True)
        shutil.copyfile(d4gse_trans_csv, os.path.join(dest_trans, "policies.csv"))

        # 7c. Copy scenario
        dest_mission = os.path.join(mod_dir, "data", "missions", "d4gse_contemporary")
        os.makedirs(dest_mission, exist_ok=True)
        shutil.copyfile(d4gse_scenario, os.path.join(dest_mission, "d4gse_contemporary.txt"))

        # 7d. Clean and copy SVGs to ensure NO NTFS uppercase retention
        dest_svg = os.path.join(mod_dir, "data", "svg")
        os.makedirs(dest_svg, exist_ok=True)
        for f in os.listdir(dest_svg):
            if f.lower().endswith(".svg"):
                try:
                    os.remove(os.path.join(dest_svg, f))
                except OSError:
                    pass

        # Copy all lowercase SVGs
        for sf in os.listdir(d4gse_svg_dir):
            if sf.lower().endswith(".svg"):
                shutil.copyfile(os.path.join(d4gse_svg_dir, sf), os.path.join(dest_svg, sf.lower()))

        print(f"[DEPLOY] Successfully deployed to: {mod_dir}")

    print("\n" + "=" * 70)
    print(" D4GSE Grand Strategy Expansion: Import & Icon Repair Complete!")
    print("=" * 70)


if __name__ == "__main__":
    run_pipeline()
