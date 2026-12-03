#!/usr/bin/env python3
"""
src/integrate_parliament_visible.py
Integrates the Parliament system directly, visibly, and actively into Democracy 4:
1. Enables 'd4gse' in mod_status.ini across OneDrive and local Documents.
2. Updates data/simulation/situations.csv so ParliamentaryMajority triggers on Turn 1 in PUBLICSERVICES.
3. Updates data/simulation/policies.csv so Parliamentary policies are in PUBLICSERVICES.
4. Prefixes policy and situation display names with 'Parliament: ' for clear visibility in UI.
5. Injects Parliamentary starting policies into major country missions (Slovakia, Poland, UK, Germany, France, USA, D4GSE Contemporary) so they are ACTIVE on Turn 1.
6. Synchronizes to game directories.
"""

import os
import re
import csv
import shutil
from pathlib import Path

WORKSPACE = Path(r"c:\Users\damia\OneDrive\Pulpit\mod")
ONEDRIVE_MY_GAMES = Path(r"C:\Users\damia\OneDrive\Dokumenty\My Games\Democracy4")
DOCS_MY_GAMES = Path(r"C:\Users\damia\Documents\My Games\Democracy4")

SIGNATURE = r"\n\n[Democracy 4: Grand Strategy Expansion]"

def update_mod_status():
    print("--- 1. Updating mod_status.ini ---")
    for mg_dir in [ONEDRIVE_MY_GAMES, DOCS_MY_GAMES]:
        if not mg_dir.exists(): continue
        ini_file = mg_dir / "mod_status.ini"
        lines = []
        if ini_file.exists():
            with open(ini_file, "r", encoding="latin1", errors="ignore") as f:
                lines = [l.strip() for l in f if l.strip()]
        
        mods = []
        in_config = False
        for l in lines:
            if l == "[config]":
                in_config = True
                continue
            if in_config:
                if l and not l.startswith("[") and l != "d4gse_test_mod":
                    mods.append(l)
        
        # Ensure d4gse is first
        if "d4gse" not in mods:
            mods.insert(0, "d4gse")
        else:
            mods.remove("d4gse")
            mods.insert(0, "d4gse")
        
        # Ensure 'world' is in the list if present in workshop
        if "world" not in mods:
            mods.append("world")

        out_content = "[config]\n" + "\n".join(mods) + "\n"
        with open(ini_file, "w", encoding="latin1", newline="\n") as f:
            f.write(out_content)
        print(f"Updated {ini_file} (enabled {len(mods)} mods, d4gse active).")

def update_situations_csv():
    print("--- 2. Updating situations.csv (Turn 1 Parliamentary Visibility) ---")
    sit_file = WORKSPACE / "data" / "simulation" / "situations.csv"
    
    # Header + 4 situations
    lines = [
        ",,,prereqs,,positive,start trigger,stop trigger,cost,costfunction,income,incomefunction,,,,,,,,,,,,",
        '#,ParliamentaryMajority,PUBLICSERVICES,,sit_icons_parliamentarymajority,1,0.45,0.35,0,0+(1.0*x),0,0+(1.0*x),"_default_,0.55","Stability,0.3+(0.4*x)","CoalitionAgreementFramework,0.2+(0.3*x)","ParliamentaryWhipSystem,0.1+(0.2*x)","ConfidenceAndSupplyProtocol,0.15+(0.2*x)","Corruption,-0.1-(0.2*x)",#,"Stability,0.06+(0.06*x)","BusinessConfidence,0.05+(0.05*x)","Democracy,0.04+(0.04*x)","_All_,0.05+(0.05*x)","ForeignInvestment,0.03+(0.04*x)",',
        '#,HungParliament,PUBLICSERVICES,,sit_icons_hungparliament,0,0.55,0.38,0,0+(1.0*x),0,0+(1.0*x),"_default_,0.05","Stability,-0.5-(0.5*x)","Democracy,0.2-(0.3*x)","Corruption,0.2+(0.3*x)","CoalitionAgreementFramework,-0.3-(0.3*x)","ConfidenceAndSupplyProtocol,-0.3-(0.3*x)",#,"Stability,-0.08-(0.08*x)","BusinessConfidence,-0.06-(0.08*x)","_All_,-0.05-(0.05*x)","ForeignInvestment,-0.04-(0.06*x)","GDP,-0.03-(0.04*x)",',
        '#,CoalitionFriction,PUBLICSERVICES,,sit_icons_coalitionfriction,0,0.55,0.38,0,0+(1.0*x),0,0+(1.0*x),"_default_,0.1","CoalitionAgreementFramework,0.3-(0.5*x)","ParliamentaryWhipSystem,-0.2+(0.3*x)","Corruption,0.15+(0.2*x)","Equality,-0.2+(0.3*x)",#,"Stability,-0.05-(0.05*x)","Democracy,-0.03-(0.04*x)","Liberal,-0.04-(0.05*x)","Conservatives,-0.04-(0.05*x)",',
        '#,BackbenchRebellion,PUBLICSERVICES,,sit_icons_backbenchrebellion,0,0.58,0.40,0,0+(1.0*x),0,0+(1.0*x),"_default_,0.05","ParliamentaryWhipSystem,0.4+(0.6*x)","Stability,-0.3-(0.3*x)","ParliamentaryCommitteeOversight,-0.2-(0.2*x)",#,"Stability,-0.07-(0.07*x)","Democracy,-0.05-(0.05*x)","_All_,-0.06-(0.06*x)","Liberal,-0.05-(0.06*x)","Conservatives,-0.05-(0.06*x)",'
    ]
    with open(sit_file, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    print(f"Updated {sit_file}.")

def update_situations_translations():
    print("--- 3. Updating translations/English/situations.csv ---")
    trans_sit_file = WORKSPACE / "translations" / "English" / "situations.csv"
    lines = [
        '#,ParliamentaryMajority,Parliament: Working Government Majority,"Our administration commands a disciplined working majority across parliamentary benches. Government legislation passes through divisions with swift efficiency, enhancing political capital creation and national policy stability. [Democracy 4: Grand Strategy Expansion]","Whips report our parliamentary majority is disciplined and firmly in command of the legislative calendar.","Our comfortable parliamentary majority has dissipated into legislative division and deadlock."',
        '#,HungParliament,Parliament: Hung Parliament & Deadlock,"Neither government nor opposition commands a dependable majority on the floor of the house. Crucial bills face paralysis, filibusters, and crippling procedural amendments, draining cabinet political capital. [Democracy 4: Grand Strategy Expansion]","Parliamentary divisions confirm a hung parliament; cross-bench rebellion threatens government legislative failure.","The paralysis of a hung parliament has ended as a workable legislative alignment is re-established."',
        '#,CoalitionFriction,Parliament: Coalition Inter-Party Friction,"Ideological disagreements between coalition partners and confidence parties have escalated into public bickering. Backbenchers threaten to vote against government budget supply unless concessions are granted. [Democracy 4: Grand Strategy Expansion]","Coalition partners warn that policy divergence is threatening the stability of our parliamentary alliance.","Inter-party negotiations have resolved coalition friction and restored collective cabinet responsibility."',
        '#,BackbenchRebellion,Parliament: Backbench MP Rebellion,"Radical government policies and rigid three-line party whips have provoked an open revolt among backbench members of parliament, devastating party discipline and public trust in our administration. [Democracy 4: Grand Strategy Expansion]","Party whips confirm that dozens of backbench MPs have defied instructions and voted against government bills.","Party whips have pacified rebellious backbench MPs and restored party discipline in legislative divisions."'
    ]
    with open(trans_sit_file, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    print(f"Updated {trans_sit_file}.")

def update_policies_csv():
    print("--- 4. Updating policies.csv (Move Parliamentary policies to PUBLICSERVICES) ---")
    pol_file = WORKSPACE / "data" / "simulation" / "policies.csv"
    with open(pol_file, "r", encoding="utf-8") as f:
        reader = csv.reader(f)
        header = next(reader)
        rows = list(reader)
    
    parl_pols = {
        "ParliamentaryWhipSystem",
        "CoalitionAgreementFramework",
        "ParliamentaryCommitteeOversight",
        "ConfidenceAndSupplyProtocol"
    }
    
    updated = 0
    for r in rows:
        if len(r) > 9 and r[1].strip() in parl_pols:
            r[9] = "PUBLICSERVICES"
            updated += 1
            
    with open(pol_file, "w", encoding="utf-8", newline="\n") as f:
        writer = csv.writer(f)
        writer.writerow(header)
        for r in rows:
            writer.writerow(r)
    print(f"Moved {updated} Parliamentary policies to PUBLICSERVICES in {pol_file}.")

def update_policies_translations():
    print("--- 5. Updating policies.csv Translations (Prefix 'Parliament: ') ---")
    trans_file = WORKSPACE / "translations" / "English" / "policies.csv"
    with open(trans_file, "r", encoding="utf-8") as f:
        reader = csv.reader(f)
        rows = list(reader)

    parl_display = {
        "ParliamentaryWhipSystem": "Parliament: Party Whip System",
        "CoalitionAgreementFramework": "Parliament: Coalition Agreement Framework",
        "ParliamentaryCommitteeOversight": "Parliament: Committee Oversight & Inquiries",
        "ConfidenceAndSupplyProtocol": "Parliament: Confidence & Supply Agreement"
    }

    updated = 0
    for r in rows:
        if len(r) > 2 and r[1].strip() in parl_display:
            r[2] = parl_display[r[1].strip()]
            updated += 1

    with open(trans_file, "w", encoding="utf-8", newline="\n") as f:
        writer = csv.writer(f)
        for r in rows:
            writer.writerow(r)
    print(f"Updated {updated} Parliamentary policy titles in {trans_file}.")

def setup_country_missions():
    print("--- 6. Setting up Country Mission Baselines (Turn 1 Active Policies) ---")
    missions_dir = WORKSPACE / "data" / "missions"
    
    # 1. Base game countries from C:\Program Files (x86)\Steam\steamapps\common\Democracy 4\data\missions
    base_missions_dir = Path(r"C:\Program Files (x86)\Steam\steamapps\common\Democracy 4\data\missions")
    
    # 2. Workshop countries (like Slovakia / Poland from mod 3569286199)
    workshop_missions_dir = Path(r"C:\Program Files (x86)\Steam\steamapps\workshop\content\1410710\3569286199\data\missions")
    
    target_countries = ["uk", "germany", "france", "usa", "canada", "australia"]
    
    for c in target_countries:
        c_src_file = base_missions_dir / c / f"{c}.txt"
        if c_src_file.exists():
            c_dst_dir = missions_dir / c
            c_dst_dir.mkdir(parents=True, exist_ok=True)
            c_dst_file = c_dst_dir / f"{c}.txt"
            
            with open(c_src_file, "r", encoding="utf-8", errors="ignore") as f:
                content = f.read()
                
            # Add parliamentary starting policies under [policies]
            parl_add = "\nParliamentaryWhipSystem = 0.50\nParliamentaryCommitteeOversight = 0.40\nCoalitionAgreementFramework = 0.50\n"
            if "[policies]" in content:
                content = content.replace("[policies]", "[policies]" + parl_add, 1)
                
            with open(c_dst_file, "w", encoding="utf-8") as f:
                f.write(content)
            print(f"Created active parliamentary mission baseline for {c}.")

    # Workshop countries (słowacja, polska)
    for c in ["słowacja", "polska"]:
        c_src_file = workshop_missions_dir / c / f"{c}.txt"
        if c_src_file.exists():
            c_dst_dir = missions_dir / c
            c_dst_dir.mkdir(parents=True, exist_ok=True)
            c_dst_file = c_dst_dir / f"{c}.txt"
            
            with open(c_src_file, "r", encoding="utf-8", errors="ignore") as f:
                content = f.read()
                
            parl_add = "\nParliamentaryWhipSystem = 0.50\nParliamentaryCommitteeOversight = 0.40\nCoalitionAgreementFramework = 0.50\n"
            if "[policies]" in content:
                content = content.replace("[policies]", "[policies]" + parl_add, 1)
                
            with open(c_dst_file, "w", encoding="utf-8") as f:
                f.write(content)
            print(f"Created active parliamentary mission baseline for {c}.")

    # Also update d4gse_contemporary.txt
    d4gse_txt = missions_dir / "d4gse_contemporary" / "d4gse_contemporary.txt"
    if d4gse_txt.exists():
        with open(d4gse_txt, "r", encoding="utf-8", errors="ignore") as f:
            content = f.read()
        for p in ["ParliamentaryWhipSystem", "ParliamentaryCommitteeOversight", "CoalitionAgreementFramework"]:
            content = re.sub(rf"{p}\s*=\s*[0-9\.]+", f"{p} = 0.50", content)
        with open(d4gse_txt, "w", encoding="utf-8") as f:
            f.write(content)
        print("Updated d4gse_contemporary.txt with active Parliamentary policies.")

def sync_all():
    print("--- 7. Synchronizing all files to Game Mod Directories ---")
    destinations = [
        Path(r"C:\Users\damia\OneDrive\Dokumenty\My Games\Democracy4\mods\d4gse"),
        Path(r"C:\Users\damia\Documents\My Games\Democracy4\mods\d4gse")
    ]
    for dst in destinations:
        if not dst.parent.exists(): continue
        dst.mkdir(parents=True, exist_ok=True)
        # config.txt
        shutil.copy2(WORKSPACE / "config.txt", dst / "config.txt")
        # data
        for sub in ["simulation", "missions", "svg"]:
            src_sub = WORKSPACE / "data" / sub
            dst_sub = dst / "data" / sub
            if src_sub.exists():
                shutil.copytree(src_sub, dst_sub, dirs_exist_ok=True)
        # translations
        src_tr = WORKSPACE / "translations"
        dst_tr = dst / "translations"
        if src_tr.exists():
            shutil.copytree(src_tr, dst_tr, dirs_exist_ok=True)
        print(f"Synced to {dst}.")

def main():
    update_mod_status()
    update_situations_csv()
    update_situations_translations()
    update_policies_csv()
    update_policies_translations()
    setup_country_missions()
    sync_all()
    print("=== Parliamentary In-Game Integration Complete! ===")

if __name__ == "__main__":
    main()
