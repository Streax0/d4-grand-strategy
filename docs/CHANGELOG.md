# Changelog — Democracy 4: Grand Strategy Expansion (D4GSE)

All notable changes to the Democracy 4: Grand Strategy Expansion mod are documented in this file.
The project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

---

## [0.5.0] — 2026-11-22 (Crash Forensics Resolution & Parliament Overhaul Interactive Dashboard)

### Fixed
- **Primary Game Crash Resolution (`data/simulation/policies.csv`)**:
  - Eliminated the fatal `0xc0000005 ACCESS VIOLATION` at offset `0x0021d3f6` in `Democracy4.exe` by removing the spurious empty column preceding `#Effects` across lines 17 through 44 (including `AlgorithmicHighFrequencyTradingTax` through `ShadowBankingPrudentialOversight`), restoring `#Effects` to column index 21 and preventing corrupt pointer dereferences during game initialization.
- **Simulation Target Neuron Harmonization (`data/simulation/policies.csv`)**:
  - Corrected 6 simulation target names to strictly conform to the Democracy 4 symbol table:
    - Line 57 (`DomesticSyntheticBiologyFoundry`): changed `"Conservative,` to `"Conservatives,`
    - Line 59 (`HighSpeedMaglevCorridorFunding`): changed `"Commuters,` to `"Commuter,`
    - Line 64 (`UrbanMicrogridResilienceGrants`): changed `"Commuters,` to `"Commuter,`
    - Line 67 (`CriticalChemicalPrecursorStockpile`): changed `"ImportCosts,-0.02-(0.05*x),2"` to `"Inflation,-0.02-(0.05*x),2"`
    - Line 94 (`PortableBenefitsForGigWorkers`): changed `"Youth,` to `"Young,`
    - Line 96 (`YouthApprenticeshipWageSubsidy`): changed `"Youth,` to `"Young,`
- **Country Mission Policy Identifier (`data/missions/d4gse_contemporary/`)**:
  - Corrected invalid policy name `Telecommuting` to `TelecommutingInitiative = 0.30` on line 52 of `d4gse_contemporary.txt`.
- **Event Audio Asset Binding (`data/simulation/events/`)**:
  - Corrected missing sound references across 4 simulation events to match verified base game WAV assets:
    - `Evt_CommodityPriceSpike.txt`: `GUISound = DM4_Food Shortages.wav`
    - `Evt_GeothermalWellExplorationSuccess.txt`: `GUISound = DM4_Scientific Breakthrough.wav`
    - `Evt_SovereignCreditUpgrade.txt`: `GUISound = DM4_Credit Rating Upgraded.wav`
    - `Evt_UniversalChildcareProductivityBoom.txt`: `GUISound = DM4_Housing Market Boom.wav`
- **Mod Packaging & Staging Sanitization**:
  - Purged 9 stray batch translation artifacts (`dilemmas_batch_*.csv`, `events_batch_*.csv`, `policies_batch_*.csv`) from deployed `translations/English` directory.
  - Upgraded `src/sync_to_game.ps1` to automatically discover and synchronize both `%USERPROFILE%\Documents\My Games\Democracy4\mods\d4gse` and `%USERPROFILE%\OneDrive\Dokumenty\My Games\Democracy4\mods\d4gse` with automatic artifact cleanup.

### Added
- **Automated Verification Harness Upgrade (`verify_d4gse.ps1`)**:
  - Enhanced `TC-02` with strict index-21 validation for `#Effects` across all policy rows.
  - Added `TC-02.6` validating all effect target neurons against the 440+ symbol table of base game `votertypes.csv`, `simulation.csv`, `situations.csv`, and `policies.csv`.
- **Coalition Horse-Trading & Negotiation Engine (`src/parliament/`)**:
  - `models.py`: Introduced `ConcessionType` (`POLICY_CONCESSION`, `SPENDING_PROMISE`, `MINISTERIAL_PORTFOLIO`, `WHIP_RELIEF`), `NegotiationOffer`, `NegotiationResult`, and `faction_breakdown` in `VoteResult`.
  - `factions.py`: Added `evaluate_negotiation_offer`, `apply_negotiation_concession`, and `suggest_coalition_deals` with dynamic acceptance modeling, loyalty boosts, cabinet portfolio appointments (appointing lead MP while boosting caucus loyalty), and rebellion pacification.
  - Robust target resolution: canonicalizes target IDs from human-readable names or aliases across Factions, Parties, and individual MPs.
  - Competing caucus backlash: accurately models ideological irritation and divergence when contradictory concessions are offered to rival ideological factions.
  - `voting.py`: Upgraded `calculate_mp_utility` and `calculate_vote` to factor active coalition concessions directly into MP voting utility, rebellion thresholds, and hierarchical faction breakdown tracking.
  - Fixed `WHIP_RELIEF` handling: MPs granted whip relief are properly permitted to vote by conscience without being incorrectly flagged as party rebels or forced to resign under collective responsibility.
- **Interactive Visual Dashboard (`src/companion/dashboard/`, `src/companion/web_ui.py`)**:
  - Full-featured, local browser dashboard running on Python standard library HTTP server (zero external dependencies).
  - Dynamic SVG chamber hemicycle layout with left-to-right political spectrum ordering, interactive MP dossiers, and live vote coloring (Green FOR, Red AGAINST, Slate ABSTAIN, Gold Ministers, Ruby Rebels).
  - Real-time legislative division progress bar with dynamic supermajority threshold line positioning (Simple, Absolute, Two-Thirds, Three-Fifths).
  - Party and internal faction caucus vote breakdowns with animated tallies and rebel badges.
  - Party breakdown breakdown cards, rebellion audit ticker, and forced ministerial resignation alerts.
  - Interactive Coalition Horse-Trading desk with AI Deal Advisor and custom concession builder with dynamic PC cost calculations.
  - Party whip discipline toggles (`ONE_LINE`, `TWO_LINE`, `THREE_LINE`) with instant real-time division re-simulation.
  - Fixed `/api/sync` savegame telemetry integration utilizing `AutosaveSync.apply_vote_outcome`.
- **Companion CLI Expansion (`src/companion/cli.py`)**:
  - Added `dashboard` subcommand with `--port`, `--no-browser`, and `--pc` flags.
  - Added `negotiate` subcommand with `--suggest` advisor mode and targeted deal submission supporting both IDs and human-readable names.
- **Comprehensive Unit Test Suite Expansion (`tests/`)**:
  - Added `tests/test_negotiation.py` (9 tests), `tests/test_dashboard.py` (10 tests), and `tests/test_cli_ext.py` (5 tests). Total test suite expanded to 55 tests with 100% pass rate.

---

## [0.4.0] — 2026-11-21 (Phase 2: Parliament Overhaul & Tier 2 Companion)

### Added
- **Tier 2 Parliamentary Simulation Core (`src/parliament/`)**:
  - `models.py`: Comprehensive data structures for parliamentary state modeling (`SeatAllocation`, `Party`, `MP`, `Faction`, `Whip`, `Bill`, `VoteRecord`, `RebellionRecord`, `VoteResult`, `ParliamentState`) and enums (`ElectoralSystem`, `PartyStatus`, `WhipLevel`, `MajorityRule`, `VoteChoice`).
  - `allocation.py`: High-accuracy electoral seat allocation algorithms:
    - D'Hondt quotient highest-averages method with 5% threshold filtering.
    - Sainte-Laguë (Webster) method with standard odd integer and modified 1.4 initial divisors.
    - First-Past-The-Post (FPTP) single-member constituency plurality and simulated national regional variance.
    - Non-voting Speaker seat deduction and allocation.
  - `factions.py`: Multidimensional ideological distance vector calculus:
    - Euclidean distance, Cosine similarity, and directional legislative alignment.
    - Faction caucus modeling, rebellion pressure, and party whip line determination.
  - `voting.py`: Deterministic, non-random legislative division engine:
    - Utility calculation $U_{MP}$ based on ideological alignment, whip pressure, government status, and faction conflict.
    - Decision cutoffs for FOR, AGAINST, and ABSTAIN.
    - Constitutional majority rules evaluation: Simple, Absolute, Two-Thirds, and Three-Fifths majorities.
    - Statutory chamber quorum verification (50% attendance requirement).
    - Collective Cabinet Responsibility enforcement: automatic resignation of ministers voting against government legislation.
  - `confidence.py`: Formal Motion of No Confidence and affirmative confidence divisions, with coalition collapse triggers and minority government stability assessment.
  - `__init__.py`: Clean public API exports.

- **Democracy 4 Savegame Integration & Companion Layer (`src/companion/`)**:
  - `parser.py`: Robust `AutosaveParser` sanitizing Democracy 4's multi-root structure, trailing `</xml>`, and illegal numeric tags (`<0>` -> `<elem_0>`) in sub-second speed; extracts policies, parties, 2,000 voter agents, ministers, and political capital; includes standalone mock state generation and `to_parliament_state` synthesis.
  - `sync.py`: `AutosaveSync` bidirectional telemetry layer:
    - Detects pending policy slider shifts ($val \ne targ$) as formal legislative bills.
    - Confirms passed legislation and adjusts political capital.
    - Vetoes defeated legislation by reverting `<targ>` back to `<val>` directly in savegame XML, applying defeat penalties.
    - Atomic temporary file write-back preventing save corruption.
  - `reporter.py`: Formatted terminal ASCII roll-call reporting, chamber seat distribution bar, party voting breakdown table, backbench rebellion audit, and ministerial resignation alerts.
  - `watcher.py`: Savegame turn advance file listener with Windows sharing violation / file-lock retry handling.
  - `cli.py`: Interactive and headless CLI runner with subcommands `rollcall`, `status`, and `scenario` (`minority-crisis`, `coalition-rebellion`, `free-vote`).
  - `__init__.py`: Clean public API exports.

- **Automated Unit & Integration Test Suite (`tests/`)**:
  - 31 automated tests implemented in standard library `unittest`:
    - `test_models.py` (5 tests): Dataclasses, serialization, whip pressure, parliament invariants.
    - `test_allocation.py` (7 tests): D'Hondt, Sainte-Laguë, FPTP, threshold filtering, speaker seat deduction.
    - `test_voting.py` (5 tests): Majority rules, quorum failure, free votes, ministerial resignations.
    - `test_confidence.py` (4 tests): No-confidence passage/defeat, confidence failure, coalition stability.
    - `test_parser.py` (5 tests): XML sanitization, state extraction, mock generation, live save parse.
    - `test_sync.py` (5 tests): Proposal detection, regex slider reversion, confirmation, atomic save write.
    - `test_integration.py` (1 test): Full end-to-end pipeline from savegame to voting and sync.
  - 100% test pass rate (31/31 passed in ~0.55s).

- **Documentation (`docs/`)**:
  - `docs/PARLIAMENT_SPEC.md`: Exhaustive architectural and mathematical specification of the voting utility equations, faction dynamics, and companion integration.
  - Updated `docs/ROADMAP.md` to reflect Phase 2 completion and define Phase 3 scope.

---

## [0.3.0] — 2026-11-21 (100+ Policy Grand Strategy Expansion)

### Added
- **Full 103-Policy Grand Strategy Taxonomy (`data/simulation/policies.csv`)**:
  - Expanded policy catalog from initial 15 to **103 fully modeled policies** spanning all 7 official Democracy 4 government departments:
    - **ECONOMY (34 Policies)**: Macroeconomic resilience, sovereign finance, industrial capacity, capital formation, strategic tech innovation, and resource buffering (e.g., `NationalSemiconductorInitiative`, `SovereignWealthFund`, `CentralBankDigitalCurrency`, `NationalQuantumComputingProgram`, `BatteryGigafactorySubsidies`, `StateVentureCapitalFund`, `AgriculturalCommodityPriceStabilizer`, `RegionalDevelopmentBank`, `CriticalImportBufferSubsidy`, `FreeTradeZoneCustomsExemption`, `SovereignCreditRatingDefenseFund`, `RareEarthPermanentMagnetFacility`, `DomesticSyntheticBiologyFoundry`, `TimberConstructionIncentives`, etc.).
    - **PUBLICSERVICES (21 Policies)**: Advanced energy systems, grid sovereignty, healthcare innovation, digital connectivity, and civil protection (e.g., `SmartGridInterconnectors`, `NuclearEnergyExpansion`, `FusionEnergyResearchConsortium`, `GeothermalDeepDrillingInitiative`, `OffshoreWindSupergridTransmission`, `SatelliteBroadbandConstellation`, `StrategicPetroleumDepotUnderground`, `DesalinationAndAquiferRecharge`, `SmartWaterMeteringAndCanalLining`, `UrbanMicrogridResilienceGrants`, `CarbonCaptureAndStorageMandate`, `ReforestationBiodiversityCorridors`, `PreventiveMedicineTelehealthService`, `CleanIndoorAirVentilationStandard`, `RuralBroadbandAndClinicIncentive`, `NationalCivilDefenseShelterProgram`, etc.).
    - **FOREIGNPOLICY (13 Policies)**: Geopolitical power projection, strategic deterrence, trade networks, and sovereign security (e.g., `DefenseProcurementModernization`, `CyberDefenseCommand`, `MilitaryReadinessReserve`, `AutonomousDroneSwarmDefense`, `HypersonicInterceptionSystem`, `SpaceDomainAwarenessRadar`, `CriticalSoftwareSupplyChainAudit`, `CryptographicSovereigntyStandard`, `DiplomaticTradeMissionExpansion`, `InternationalArbitrationTribunal`, `BilateralCurrencySwapLines`, `GoldenVisaInvestmentScheme`, `ForeignDirectInvestmentScreening`).
    - **TAX (11 Policies)**: Targeted fiscal instruments, anti-speculation duties, and environmental border protections (e.g., `CarbonBorderAdjustment`, `StrategicMineralRoyalties`, `AlgorithmicHighFrequencyTradingTax`, `WindfallProfitsTaxOnBanking`, `FinancialTransactionTobinTax`, `LuxuryAssetRegistryAndLevy`, `CommercialRealEstateSpeculationTax`, `OffshoreAssetRepatriationAmnesty`, `DigitalServicesEqualizationLevy`, `PortModernizationTariff`, `MaritimeShippingTonnageTax`).
    - **LAWANDORDER (9 Policies)**: Institutional integrity, anti-corruption, civil liberties, and digital governance oversight (e.g., `IndependentAntiCorruptionAgency`, `JudicialIndependenceProtections`, `CampaignFinanceCaps`, `ForeignDisinformationCountermeasures`, `BilateralExtraditionTreatyModernization`, `WhistleblowerBountyAndImmunity`, `ParliamentaryInspectorGeneralOffice`, `AlgorithmicBiasAuditingAgency`, `NationalIdentificationCardDigital`).
    - **WELFARE (9 Policies)**: Demographic sustainability, human capital development, labor equity, and family support (e.g., `UniversalChildcareEntitlement`, `ParentalLeaveEqualizationAllowance`, `AutomationDisplacedWorkerRetraining`, `PortableBenefitsForGigWorkers`, `FourDayWorkingWeekPilot`, `YouthApprenticeshipWageSubsidy`, `PublicHousingLandTrustExpansion`, `ElderCareCommunityLivingGrant`, `UniversalEarlyChildhoodNutrition`).
    - **TRANSPORT (6 Policies)**: High-throughput logistics corridors, automated shipping, and advanced transit (e.g., `CriticalInfrastructureModernization`, `AutomatedCargoPortInfrastructure`, `HighSpeedMaglevCorridorFunding`, `ElectricAviationDevelopmentGrants`, `HydrogenPipelineTransmissionNetwork`, `DroneAirspaceManagementCorridor`).

- **Full Vector Visual Asset Library (`data/svg/`)**:
  - Expanded library to **103 custom 100x100 SVG vector icons** (`icons_<PolicyToken>.svg`), strictly XML-validated with uniform viewBox (`0 0 100 100`), distinct linear gradients, and semantic iconography matching all 103 policies.

- **Systemic Dilemmas Suite (`data/simulation/dilemmas/`)**:
  - Expanded from 3 to **9 branching interactive dilemmas**:
    - `Dil_RareEarthMining.txt`: Mining fast-track waivers vs. environmental baseline vs. bio-leaching R&D.
    - `Dil_GridInterconnectorRoute.txt`: Direct overland eminent domain vs. funded underground/subsea conduit.
    - `Dil_JudicialWhistleblower.txt`: Televised public inquiry vs. classified administrative review.
    - `Dil_DigitalCurrencyRun.txt`: CBDC wallet holding caps vs. emergency interbank liquidity vs. stabilization levy.
    - `Dil_OffshoreTaxHavenPressure.txt`: Non-compliant haven blacklisting vs. concessionary repatriation vs. multilateral transparency pact.
    - `Dil_FusionSafetyWaiver.txt`: Experimental magnetic testing waiver vs. precautionary simulation delay vs. robotic containment baffles.
    - `Dil_LithiumRefiningEmissions.txt`: Peak battery production quotas vs. zero-discharge slurry mandates vs. closed-loop hydrometallurgical recycling subsidies.
    - `Dil_AutonomousDroneRulesOfEngagement.txt`: Autonomous kinetic targeting authority vs. strict human-in-the-loop veto vs. defensive interception only.
    - `Dil_DigitalIDPrivacyProtests.txt`: Enforce mandatory universal adoption vs. voluntary paper alternatives vs. zero-knowledge cryptographic architecture.

- **Dynamic Events Suite (`data/simulation/events/`)**:
  - Expanded from 3 to **9 dynamic systemic events** featuring turn gates (`MinimunTurn`) and refractory self-dampening grudges:
    - `Evt_SemiconductorBreakthrough.txt`: Sub-nanometer lithography breakthrough driving GDP and high-tech output.
    - `Evt_GridOverload.txt`: Peak industrial demand overwhelming transmission corridors, causing regional blackouts.
    - `Evt_ForeignCyberIntrusion.txt`: State-sponsored APT intrusion compromising government servers and SCADA systems.
    - `Evt_SovereignCreditUpgrade.txt`: Prudent debt amortization and reserves driving international debt rating to AAA.
    - `Evt_CommodityPriceSpike.txt`: Global agricultural drought triggering staple food price inflation.
    - `Evt_QuantumDecryptionAlarm.txt`: Breakthrough quantum computing lab cracking legacy RSA keys, prompting encryption overhaul.
    - `Evt_GeothermalWellExplorationSuccess.txt`: Supercritical geothermal discovery unlocking clean gigawatt baseload power.
    - `Evt_DisinformationNetworkBusted.txt`: Counter-intelligence busting hostile foreign bot farm command networks.
    - `Evt_UniversalChildcareProductivityBoom.txt`: Universal subsidized childcare returning tens of thousands of skilled parents to the workforce.

- **100% Comprehensive English Localization (`translations/English/`)**:
  - Consolidated localization coverage across all components:
    - `translations/English/policies.csv`: 103 localized policy titles and detailed macroeconomic descriptions.
    - `translations/English/dilemmas.csv`: 34 localization strings covering all 9 dilemmas and 25 branching options.
    - `translations/English/events.csv`: 9 localized event headlines and narrative consequence descriptions.
    - `translations/English/missions/d4gse_contemporary.txt`: Complete contemporary scenario narrative, statistics, and cabinet titles.

- **Expanded Contemporary Country Scenario (`data/missions/d4gse_contemporary/`)**:
  - `d4gse_contemporary.txt`: Enacted realistic baseline starting slider calibrations across all 103 D4GSE policies alongside prerequisite flags (`_prereq_sovereign_currency`, `_prereq_reserve_currency`, `_prereq_nuclear_tech`, `_prereq_mining_industry`, `_prereq_has_coast`, `_prereq_wmd`) and modern $38.5T sovereign debt profile.

- **Synchronized Deployment & Automated Verification (`verify_d4gse.ps1`)**:
  - Synchronized all 128 active mod files to the live Democracy 4 user mod directory (`%USERPROFILE%\Documents\My Games\Democracy4\mods\d4gse`).
  - Automated verification test suite verified with **21 passed tests (0 failures)** across 8 comprehensive suites (manifest, 103-policy schema and bounds, 103 SVGs, 100% localization, 9 dilemmas, 9 events, scenario GUID 1001, base game isolation, and staging sync).

---

## [0.2.0] — 2026-11-21 (Phase 1: Core Mod Implementation)

### Added
- **Core Staging & Packaging Architecture**:
  - Authoritative workspace repository established with standard `data/`, `translations/`, `docs/`, and `src/` hierarchy.
  - Manifest `config.txt` configured with mod ID `name = d4gse`, `guiname = Democracy 4: Grand Strategy Expansion`, and dynamic OneDrive/Documents path resolution.
  - Deployment tool `src/sync_to_game.ps1` synchronizing staging workspace with active game mods directory (`C:\Users\damia\OneDrive\Dokumenty\My Games\Democracy4\mods\d4gse`).

- **15 Grand Strategy Expansion Policies (`data/simulation/policies.csv`)**:
  - *Strategic Industry & Industrial Development*:
    - `NationalSemiconductorInitiative`: Subsidies and research grants for advanced sub-nanometer fabrication.
    - `CriticalInfrastructureModernization`: Transit, port, and high-speed rail freight modernization.
    - `RareEarthExtractionProgram`: Domestic critical mineral exploration and processing.
  - *Public Finance & Sovereign Wealth*:
    - `SovereignWealthFund`: State investment fund investing fiscal windfalls across global asset classes.
    - `CarbonBorderAdjustment`: Import carbon adjustment tariffs protecting domestic green manufacturers.
    - `StrategicMineralRoyalties`: Statutory severance tax capturing resource rents from commercial extraction.
  - *Security & Defense Models*:
    - `DefenseProcurementModernization`: Procurement overhaul for unmanned systems, stealth, and tactical readiness.
    - `CyberDefenseCommand`: Unified cyber command hardening critical infrastructure against APT groups.
    - `MilitaryReadinessReserve`: Operational armed forces reserve balancing deterrence and peacetime fiscal cost.
  - *Energy & Resource Sovereignty*:
    - `StrategicEnergyReserves`: Physical stockpiling of crude, petroleum products, and gas.
    - `NuclearEnergyExpansion`: Capital financing and regulatory streamlining for modular and utility nuclear reactors.
    - `SmartGridInterconnectors`: HVDC cross-regional electrical interconnectors preventing blackout cascades.
  - *Governance & Institutional Reforms*:
    - `IndependentAntiCorruptionAgency`: Autonomous statutory anti-graft commission with subpoena and prosecutorial powers.
    - `JudicialIndependenceProtections`: Constitutional safeguards, lifetime tenure, and salary protections for magistrates.
    - `CampaignFinanceCaps`: Statutory donation limits and dark money PAC disclosure rules.

- **Systemic Dilemmas (`data/simulation/dilemmas/`)**:
  - `Dil_RareEarthMining.txt`: Fast-track ecological waivers vs. strict environmental baselines vs. green bio-leaching R&D.
  - `Dil_GridInterconnectorRoute.txt`: Overland eminent domain across agricultural land vs. expensive underground/subsea routing.
  - `Dil_JudicialWhistleblower.txt`: Televised public inquiry vs. classified administrative review.

- **Systemic Events (`data/simulation/events/`)**:
  - `Evt_SemiconductorBreakthrough.txt`: Breakthrough in sub-nanometer semiconductor fabrication driving GDP and technology.
  - `Evt_GridOverload.txt`: Rolling blackouts caused by outdated regional load transmission lines during high demand.
  - `Evt_ForeignCyberIntrusion.txt`: State-sponsored APT intrusion into civilian and critical infrastructure networks.

- **Contemporary Country Scenario (`data/missions/d4gse_contemporary/`)**:
  - `d4gse_contemporary.txt`: Modern 2026 economic baseline with $38.5T sovereign debt, contemporary GDP ranges, baseline slider allocations across all 15 D4GSE policies, and prerequisite flags (`_prereq_sovereign_currency`, `_prereq_nuclear_tech`, `_prereq_mining_industry`, `_prereq_has_coast`, `_prereq_wmd`).
  - Narrative profile, economic statistics, and custom cabinet job titles in `translations/English/missions/d4gse_contemporary.txt`.

- **Vector Asset Library (`data/svg/`)**:
  - 15 handcrafted, XML-validated 100x100 SVG vector icons with distinct linear gradients and iconography matching all 15 policies.

- **English Localization Suite (`translations/English/`)**:
  - Complete string dictionaries for policies (`policies.csv`), dilemmas (`dilemmas.csv`), events (`events.csv`), and country scenario (`missions/d4gse_contemporary.txt`).

- **Automated Verification Harness (`verify_d4gse.ps1`)**:
  - Enterprise-grade 8-suite automated test harness (TC-01 through TC-08) testing manifest compliance, CSV syntax, mathematical equation boundaries for $x \in [0, 1]$, XML SVG validity, 100% localization coverage, INI dilemma/event logic with refractory dampeners, scenario schemas, base game immutability, and workspace synchronization with strict exit code compliance (exit 0 on pass, exit 1 on failure).

---

## [0.1.0] — 2026-11-21 (Phase 0: Technical Feasibility & Discovery)

### Added
- Comprehensive engine audits of Democracy 4 v1.67 x86 architecture.
- Technical documentation deliverables: `TECHNICAL_FEASIBILITY_REPORT.md`, `GAME_STRUCTURE.md`, `MODDING_CAPABILITIES.md`, `TECHNICAL_LIMITATIONS.md`, `PROPOSED_ARCHITECTURE.md`, `PHASE_0_TEST_PLAN.md`, and `EVIDENCE_LOG.md`.
- Verified minimal additive test mod `d4gse_test_mod` loading in Democracy 4 without base game file modification.
