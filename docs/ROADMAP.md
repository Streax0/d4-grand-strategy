# Democracy 4: Grand Strategy Expansion (D4GSE) — Master Strategic Roadmap

**Document Version**: 4.0.0  
**Updated**: 2026-11-21  
**Project Goal**: Transform Democracy 4 from a domestic political simulator into an integrated grand strategy macroeconomic simulation through a modular library of ~100 high-fidelity policies, connected dilemmas, crises, events, scenarios, and an authentic parliamentary legislative companion layer.

---

## 1. Architectural Philosophy & Strategy

D4GSE currently uses a **Hybrid Three-Tier Architecture**:
1. **Tier 1 — Native Data Mod Layer**: 100% additive mod files located in `%USERPROFILE%\Documents\My Games\Democracy4\mods\d4gse` (`policies.csv`, `dilemmas`, `events`, `missions`, SVG icons). Zero modification to base game files.
2. **Tier 2 — Local Parliament Engine**: Python runtime (`src/parliament/`, `src/companion/`) reads game telemetry and serves the existing dashboard HTML on loopback for the in-game WebView.
3. **Tier 3 — In-Game Integration**: 32-bit DLL inserts a Parliament tile before the advance-turn tile while a policy activation awaits a vote, shifts existing toolbar icons to preserve their functions, freezes pending policies in game memory, and blocks turn advance until the division resolves.

---

## 2. Milestone Progression Overview

```
[Phase 0: Feasibility & Audit] ──> [Phase 1: Core Foundation] ──> [Phase 1B: 103 Policy Expansion]
       (COMPLETED)                        (COMPLETED)                        (COMPLETED)
            │                                                                     │
            ▼                                                                     ▼
[Phase 2: Parliament Overhaul & In-Game Integration] ────────────> [Phase 3: Extended World Geopolitics]
       (Implemented; runtime verification pending)                         (Planned)
```

---

## 3. Detailed Milestone Status & Roadmap

### Phase 0: Feasibility, Audit & Engine Mining (Completed)
- **Scope**: PE header disassembly, MSVC CRT audit, modding architecture survey, and minimal additive proof-of-concept mod.
- **Deliverables**: 7 foundational technical specification files and `d4gse_test_mod`.

---

### Phase 1: Core Mod Foundation & Architecture (Completed)
- **Scope**: Production staging tree, manifest, 15 core foundation policies across 5 strategic pillars, 3 connected dilemmas, 3 connected events, contemporary scenario, 15 SVG vector icons, full localization suite, synchronization deployment tool, and an 8-suite automated test harness (`verify_d4gse.ps1`).
- **Policy Count**: 15 Policies.
- **Verification**: 8 Automated Suites (TC-01 through TC-08) passed with exit code 0.

---

### Phase 1B: 100+ Policy Grand Strategy Expansion (Completed)
- **Scope**: Massive expansion to **103 fully modeled policies** spanning all 7 official Democracy 4 government departments:
  - **ECONOMY (34 Policies)**: Capital allocation, industrial sovereign funds, critical technology, currency sovereignty, commodity buffers.
  - **PUBLICSERVICES (21 Policies)**: Advanced nuclear, fusion, geothermal baseload, supergrid, healthcare technology, water & environmental infrastructure.
  - **FOREIGNPOLICY (13 Policies)**: Integrated military deterrence, drone swarms, space domain radar, international trade compacts.
  - **TAX (11 Policies)**: Anti-speculation levies, carbon border adjustments, financial transaction taxes, mineral royalties.
  - **LAWANDORDER (9 Policies)**: Anti-corruption judiciary, digital identity frameworks, whistleblower bounties, algorithmic bias regulation.
  - **WELFARE (9 Policies)**: Universal childcare entitlement, four-day work week, parental leave, gig worker portable benefits, displaced worker retraining.
  - **TRANSPORT (6 Policies)**: Maglev corridors, automated cargo ports, electric aviation grants, hydrogen transport pipelines, drone airspace management.
- **Visual Assets**: 103 handcrafted, XML-validated 100x100 SVG vector icons in `data/svg/`.
- **Systemic Dilemmas**: 9 multi-choice dilemmas in `data/simulation/dilemmas/`.
- **Dynamic Events**: 9 systemic events with turn-gates (`MinimunTurn`) and refractory self-dampening grudges in `data/simulation/events/`.
- **Localization**: 100% complete string dictionaries in `translations/English/` (103 policies, 9 dilemmas with 25 options, 9 events, full contemporary mission text).
- **Deployment & Verification**: 128 mod files synced to `%USERPROFILE%\Documents\My Games\Democracy4\mods\d4gse`. 21/21 automated tests passed (Exit Code 0).

---

### Phase 2: Parliament Overhaul & In-Game Integration (Implemented; runtime verification pending)
- **Scope**: Local parliamentary simulation plus a native in-game policy gate:
  - **Parliamentary State Model (`src/parliament/models.py`)**: Representation of seats, parties, representative MPs, ideological factions, whip levels (`ONE_LINE`, `TWO_LINE`, `THREE_LINE`), and bills.
  - **Electoral Allocation Engine (`src/parliament/allocation.py`)**: D'Hondt quotient allocation, Sainte-Laguë (standard & modified), and FPTP single-member district plurality with 5% threshold filtering and non-voting Speaker seat handling.
  - **Faction Caucus & Rebellion Mechanics (`src/parliament/factions.py`)**: Multidimensional ideological distance calculus (Euclidean, Cosine, Alignment), faction rebellion pressure, and whip compliance.
  - **Deterministic Legislative Voting Engine (`src/parliament/voting.py`)**: Non-random MP voting utility equation $U_{MP}$ based on ideological alignment, whip pressure, government status, and faction conflict. Evaluates Simple, Absolute, Two-Thirds, and Three-Fifths majorities and quorum.
  - **Collective Cabinet Responsibility**: Compels ministers who vote against government legislation to tender immediate resignation.
  - **Confidence & Coalition Collapse (`src/parliament/confidence.py`)**: Motions of No Confidence and affirmative confidence divisions triggering government fall on defeat, with minority government stability index evaluation.
  - **Savegame Parser & Sanitizer (`src/companion/parser.py`)**: Robust multi-root, numeric-tag (`elem_\d+`), and trailing `</xml>` sanitizer parsing live savegames in sub-second speed, with synthetic mock state generator and Parliament synthesis.
  - **Policy Activation Gate (`src/native_d4gse/d4gse_native_overlay.cpp`)**: Detects first-time policy activation, freezes it at zero effect, inserts a Parliament tile before the green advance button, and blocks turn advance while the bill is pending.
  - **Vote Outcome Sync (`src/companion/sync.py`)**: Only newly enabled policies create bills. Passing resumes the policy's definition-based implementation rate; rejection sets it inactive and leaves it available to propose again.
  - **Mission-Based Parliament (`src/companion/parser.py`)**: Seat allocation uses saved party support, chamber size by mission, and the mission's configured electoral system without inventing a government majority.
  - **Embedded Dashboard**: Existing `src/companion/dashboard/index.html` is displayed in a WebView child of the game window. The dashboard server listens only on `127.0.0.1` and is stopped when the game closes.
  - **Install / Rollback (`install_d4gse_full.py`)**: Installs the launcher, native DLL, dashboard, and mod assets with file-level manifests; uninstaller restores original game and pre-existing mod files.
  - **Roll-Call Reporter & Companion CLI (`src/companion/reporter.py`, `cli.py`)**: Formatted terminal ASCII roll-call reporting, chamber seat breakdown, party tallies, backbench rebellion audit, and interactive/headless scenario runner (`minority-crisis`, `coalition-rebellion`, `free-vote`).
  - **Turn Watcher (`src/companion/watcher.py`)**: File-system turn advance listener with Windows sharing violation / file-lock retry handling.
  - **Build State (2026-11-30)**: The x86 native overlay compiled and `install_d4gse_full.py` deployed it to the live Democracy 4 installation. Installer verification passed: 229 policies, 7 situations, 21 dilemmas, 15 events, 736 SVG, 30/30 constitution rows, native DLL, and companion. Runtime election/save behavior still needs confirmation in-game; automated tests were not run.
  - **Design Notes**: `docs/PHASE_2_IN_GAME_INTEGRATION.md` records the current integration. `docs/PARLIAMENT_SPEC.md` describes the earlier out-of-process prototype.

---

### Phase 3: Extended World Geopolitics, Regional Maps & World AI (Next Milestone)
- **Scope**: Multi-country diplomatic negotiations, provincial resource mapping, regional crises, and foreign power AI simulating international reactions to player reforms.

---

## 4. Feature Progression Matrix

| Metric | Phase 1 (Core) | Phase 1B (100+ Expansion) | Phase 2 (Parliament & Companion) | Phase 3 (World Geopolitics) |
|---|:---:|:---:|:---:|:---:|
| **Total Policies** | 15 | **103 (Active)** | **103 (Active)** | 103+ |
| **Connected Dilemmas** | 3 | **9 (Active)** | **9 (Active)** | 15+ |
| **Connected Events** | 3 | **9 (Active)** | **9 (Active)** | 15+ |
| **Playable Scenarios** | 1 | **1 (Contemporary)** | **1 (Contemporary)** | 3+ |
| **SVG Vector Icons** | 15 | **103 (Active)** | **103 (Active)** | 103+ |
| **Parliamentary Engine** | None | None | **Full Simulation Core (`src/parliament/`)** | Enhanced Multi-Chamber |
| **Electoral Systems** | Native FPTP | Native FPTP | **D'Hondt, Sainte-Laguë, FPTP** | Mixed-Member Proportional |
| **Legislative Divisions** | None | None | **Deterministic $U_{MP}$ Engine** | Dynamic Amendments |
| **Savegame Synchronization** | None | None | **Bidirectional `autosave.xml` Sync** | Continuous Telemetry |
| **Companion CLI Runner** | None | None | **Interactive & Headless CLI** | GUI / Web Dashboard |
| **Automated Test Suite** | 8 Suites / 8 Checks | 8 Suites / 21 Checks | **31 Unit & Integration Tests (100% PASS)** | Extended E2E Suite |
