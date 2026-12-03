# Democracy 4: Grand Strategy Expansion (D4GSE) — Game Mechanics & System Architecture

**Document Version**: 3.0.0  
**Target Engine**: Democracy 4 (Build 18567832, Version 1.67)  
**Author**: D4GSE Core Architecture Team  
**Status**: VERIFIED & AUTHORITATIVE  

---

## 1. Core Simulation Architecture (`SIM_Neuron`)

Democracy 4 operates on a continuous, data-driven directed cyclic neural network. All physical, economic, demographic, and political conditions are modeled as continuous state variables (termed **neurons** in the source engine, instantiated via `SIM_Neuron.cpp`).

### 1.1 State Representation & Value Normalization
- **Primary Domain**: Continuous normalized floating-point range $[0.0, 1.0]$.
  - $0.0$: Complete absence or complete collapse of the variable.
  - $1.0$: Theoretical maximum or saturation of the variable.
- **Bipolar Domain** (Income Disparity): Continuous range $[-1.0, 1.0]$.
  - Used exclusively for `_LowIncome`, `_MiddleIncome`, and `_HighIncome` to represent purchasing power deviations relative to national baseline.
- **Valence Emotions**: Each neuron defines an emotional reaction archetype:
  - `HIGHGOOD`: High values make voters generally happier (e.g., `GDP`, `WorkerProductivity`, `Stability`).
  - `HIGHBAD`: High values cause distress and anger (e.g., `Corruption`, `Unemployment`, `CrimeRate`).
  - `UNKNOWN`: Morally neutral or mixed valence (e.g., `OilPrice`, `Inflation`, `WorkingWeek`).

---

## 2. Policy Schema & Neural Connection Rules (`policies.csv`)

The policy database in `data/simulation/policies.csv` defines the executive instruments available to the player.

### 2.1 Standardized 22-Column CSV Schema
Every valid policy row consists of exactly 21 metadata fields, followed by an `#Effects` delimiter and arbitrary effect tuples:

```csv
#,name,slider,flags,opposites,introduce,cancel,raise,lower,department,prereqs,mincost,maxcost,costfunction,cost multiplier,implementation,minincome,maxincome,incomefunction,incomemultiplier,nationalisation GDP percentage,,,#Effects,"TargetNeuron,Equation[,Inertia]",...
```

| Field Index | Column Header | Data Type | Permitted Values & Description |
|:---:|---|---|---|
| **0** | `#` | Literal | Active row identifier `#`. Rows without `#` are skipped. |
| **1** | `name` | Alphanumeric | Unique token (e.g., `NationalSemiconductorInitiative`). |
| **2** | `slider` | Token | Archetype token defined in `sliders.csv` (`default`, `tax`, `ban`). |
| **3** | `flags` | Keyword | `UNCANCELLABLE`, `MULTIPLYINCOME`, `NO_MINISTER_BONUS`, `NATIONALISATION`. |
| **4** | `opposites` | Token | Mutually exclusive policy automatically abolished if this is enacted. |
| **5** | `introduce` | Integer | Political capital required to enact policy from inactive state. |
| **6** | `cancel` | Integer | Political capital required to abolish an active policy. |
| **7** | `raise` | Integer | Political capital required to increase the slider setting. |
| **8** | `lower` | Integer | Political capital required to decrease the slider setting. |
| **9** | `department` | Token | One of 7 valid UI groups: `FOREIGNPOLICY`, `WELFARE`, `ECONOMY`, `TAX`, `PUBLICSERVICES`, `LAWANDORDER`, `TRANSPORT`. |
| **10** | `prereqs` | Token | Prerequisite token from `prereqs.txt` (e.g., `_prereq_sovereign_currency`, `_prereq_nuclear_tech`). |
| **11** | `mincost` | Float | Quarterly fiscal expenditure in millions ($M) at slider $x = 0.0$. |
| **12** | `maxcost` | Float | Quarterly fiscal expenditure in millions ($M) at slider $x = 1.0$. |
| **13** | `costfunction` | Equation | Formula mapping slider $x$ to cost scalar; standard linear is `0+(1.0*x)`. |
| **14** | `cost multiplier` | Equation List | Multiplier or semicolon list (e.g., `"GDP,0.25+(0.75*x)"`). |
| **15** | `implementation` | Integer | Propagation delay in quarters (turns) before policy reaches target slider. |
| **16** | `minincome` | Float | Quarterly revenue in millions ($M) at slider $x = 0.0$. |
| **17** | `maxincome` | Float | Quarterly revenue in millions ($M) at slider $x = 1.0$. |
| **18** | `incomefunction` | Equation | Formula mapping slider $x$ to revenue scalar; standard is `0+(1.0*x)`. |
| **19** | `incomemultiplier`| Equation List | Semicolon-separated multipliers scaling revenue (e.g., `"InternationalTrade,0.4+(0.6*x)"`). |
| **20** | `nationalisation GDP percentage` | Float | Asset share nationalized when using `NATIONALISATION` flag. |
| **21** | `#Effects` | Literal | Mandatory delimiter separating metadata from dynamic effect tuples. |
| **22..N** | Effect Tuples | Quoted Tuple | Formatted as `"TargetNeuron,Equation[,Inertia]"`. |

### 2.2 Mathematical Equation Grammar
Effect tuples govern how slider position $x \in [0.0, 1.0]$ alters target variables:
- **Operators Supported**: Addition `+`, Subtraction `-`, Multiplication `*`, Division `/`, Exponentiation `^`, Parentheses `()`.
- **Inertia Mechanics**: The 3rd parameter in `"Target,Equation,Inertia"` specifies a delay in quarterly turns. The engine queues effect deltas in a circular buffer, gradually phasing in the change over the specified duration.

---

## 3. Systemic Crises & Hysteresis (`situations.csv`)

Situations represent enduring crises or structural booms (e.g., `CyberWarfare`, `Rareearthcrisis`, `DebtCrisis`).
- **Hysteresis Dual Thresholds**:
  - `start trigger`: The sum of all active input equations must reach this threshold to trigger the situation (e.g. `0.60`).
  - `stop trigger`: The input sum must drop below this threshold to deactivate the situation (e.g. `0.40`).
  - This prevents high-frequency flickering between turns.
- **Direct Policy Interactions**: D4GSE policies suppress situations by targeting them directly with negative modifier equations (e.g., `NationalSemiconductorInitiative` applies `"Rareearthcrisis,-0.05-(0.15*x),4"`).

---

## 4. Dilemmas & Branching Executive Decisions (`dilemmas/*.txt`)

Dilemmas force the executive to resolve high-stakes policy trade-offs that cannot be addressed purely through continuous sliders:
- **Structure**:
  - `[dilemma]`: Unique `name` matching the filename and translation key.
  - `[influences]`: Probability triggers calculated by summing inputs from simulation neurons and `_random_,min,max`.
  - `[option0]`, `[option1]`, and optional `[option2]`: Distinct choices executing `OnImplement = CreateGrudge(Target, Value, DecayMultiplier);`.
- **Grudge Decay Mechanics**:
  - `Value`: Magnitude of the initial voter happiness or variable shift $[-1.0, 1.0]$.
  - `DecayMultiplier`: Multiplier applied each turn ($0.85^{\Delta t}$). A decay of `1.0` creates a permanent baseline offset.

---

## 5. Dynamic Events & Refractory Self-Grudges (`events/*.txt`)

Events model unforeseen systemic shocks, technological breakthroughs, or infrastructure failures:
- **Structure**:
  - `[config]`: `Name`, `Texture`, `GUISound`, `MinimunTurn`, and `OnImplement`.
  - `[influences]`: Weighted activation equations combining base probability `_default_`, random jitter `_random_`, and simulation neurons.
- **Turn Gate (`MinimunTurn`)**:
  - Delays event availability until Turn $N$, preventing catastrophic early-game strikes before policy adjustments take effect.
  - *Engine Note*: The engine parses the exact spelling `MinimunTurn` (with 'n').
- **Self-Dampening Refractory Grudge**:
  - Every event MUST apply a negative grudge against its own internal name upon triggering:
    ```ini
    OnImplement = CreateGrudge(Evt_SemiconductorBreakthrough,-0.9,0.85);CreateGrudge(GDP,0.04,0.92);
    ```
  - This refractory dampener lowers the event's own activation score immediately after firing, preventing consecutive-turn spamming while naturally decaying over time.

---

## 6. Country Scenarios & Economic Normalization (`data/missions/`)

Scenarios establish sovereign balance sheets and starting environments:
- **Currency & FX Rate Normalization**:
  - The engine standardizes all macroeconomic accounts relative to GBP (£1.00):
    - `fx_rate_to_pound = 1.30` for USD.
    - `starting_debt`: Denominated in native currency millions ($38.5T = `38500000`).
- **Prerequisite Flags**:
  - Countries assign binary prerequisite flags in `[policies]` (e.g. `_prereq_sovereign_currency = 1`, `_prereq_nuclear_tech = 1`), enabling conditional policy availability.
- **Unique GUID Requirement**:
  - Each custom country MUST assign a unique high GUID (e.g., `GUID = 1001` for `d4gse_contemporary`) to prevent save-game collisions with base countries (`GUID = 1..10`).

---

## 7. Vector Graphics & SVG Engine (`data/svg/`)

- **Rendering Engine**: Hardware-accelerated vector rasterization via `librsvg-2.0.dll` and Cairo.
- **Specifications**:
  - Dimensions: `width="100"` `height="100"` `viewBox="0 0 100 100"`.
  - Format: Strictly well-formed XML (`.svg`).
  - Naming Convention: `icons_<PolicyToken>.svg`.
- **Fault-Tolerant Behavior**: Missing or malformed SVGs are caught by the engine and logged to `debug/errors.txt` without causing executable termination.

---

## 8. Master 103-Policy Grand Strategy Taxonomy

D4GSE deploys **103 fully-modeled grand strategy policies** categorized across the 7 native Democracy 4 government departments. Each policy is calibrated with bounded cause-and-effect formulas, implementation lags, political capital costs, and fiscal parameters:

### 8.1 Summary by Department
| Department | Policy Count | Primary Focus Areas | Key Macro Targets |
|---|:---:|---|---|
| **ECONOMY** | 34 | Sovereign Wealth, Tech Subsidies, Critical Minerals, Space, BioFoundry | GDP, Productivity, Industrial Autonomy |
| **PUBLICSERVICES** | 21 | Nuclear, Fusion, SMR, Supergrids, Telehealth, Water & Civil Defense | Energy Supply, Health, Environment, Blackout Resistance |
| **FOREIGNPOLICY** | 13 | Autonomous Swarms, Space Radar, Hypersonics, Sanctions, Alliances | Deterrence, Global Influence, Cyber Resilience |
| **TAX** | 11 | Anti-Speculation, Carbon Border Adjustments, Tobin Tax, Asset Levies | Progressive Revenue, Volatility Reduction |
| **LAWANDORDER** | 9 | Anti-Corruption, Digital ID, Whistleblower Protections, AI Auditing | Rule of Law, Crime Suppression, Institutional Trust |
| **WELFARE** | 9 | Universal Childcare, 4-Day Work Week, Retraining, Housing Land Trusts | Workforce Participation, Poverty Reduction, Equality |
| **TRANSPORT** | 6 | Maglev, Automated Ports, Electric Aviation, Hydrogen Pipelines | Freight Throughput, Transport Efficiency, Emissions |
| **TOTAL** | **103** | **Grand Strategy Comprehensive Coverage** | **Complete Macroeconomic Simulation** |

---

### 8.2 Detailed Departmental Policy Inventories

#### ECONOMY Department (34 Policies)

| Policy Token | Display Name | Cost Range | Revenue Range | Intro PC |
|---|---|:---:|:---:|:---:|
| `NationalSemiconductorInitiative` | National Semiconductor Initiative | $100M - $800M | $0M | 18 |
| `RareEarthExtractionProgram` | Rare Earth Extraction Program | $80M - $600M | $20M - $300M | 16 |
| `SovereignWealthFund` | Sovereign Wealth Fund | $200M - $1500M | $0M | 22 |
| `StrategicEnergyReserves` | Strategic Energy Reserves | $60M - $500M | $0M | 16 |
| `CentralBankDigitalCurrency` | Central Bank Digital Currency | $80M - $650M | $0M | 22 |
| `SovereignDebtAmortizationScheme` | Sovereign Debt Amortization Scheme | $100M - $1200M | $0M | 18 |
| `StrategicForeignExchangeReserve` | Strategic Foreign Exchange Reserve | $120M - $950M | $0M | 18 |
| `ExportCreditGuaranteeFacility` | Export Credit Guarantee Facility | $60M - $500M | $2M - $10M | 16 |
| `StateVentureCapitalFund` | State Venture Capital Fund | $150M - $1200M | $4M - $20M | 20 |
| `AgriculturalCommodityPriceStabilizer` | Agricultural Commodity Price Stabilizer | $80M - $700M | $0M | 16 |
| `RegionalDevelopmentBank` | Regional Development Bank | $120M - $1000M | $4M - $10M | 22 |
| `MicrofinanceDevelopmentGrants` | Microfinance Development Grants | $40M - $350M | $0M | 14 |
| `NationalInfrastructureBankBond` | National Infrastructure Bank Bond | $180M - $1400M | $4M - $40M | 24 |
| `StrategicGrainReserve` | Strategic Grain Reserve | $60M - $480M | $0M | 16 |
| `CriticalImportBufferSubsidy` | Critical Import Buffer Subsidy | $70M - $550M | $0M | 18 |
| `FreeTradeZoneCustomsExemption` | Free Trade Zone Customs Exemption | $20M - $150M | $30M - $450M | 20 |
| `SovereignCreditRatingDefenseFund` | Sovereign Credit Rating Defense Fund | $140M - $1100M | $0M | 22 |
| `SmallBusinessWorkingCapitalFacility` | Small Business Working Capital Facility | $75M - $600M | $2M - $10M | 16 |
| `InflationIndexedSavingsBonds` | Inflation-Indexed Savings Bonds | $50M - $450M | $2M - $20M | 16 |
| `ShadowBankingPrudentialOversight` | Shadow Banking Prudential Oversight | $35M - $280M | $0M | 22 |
| `NationalQuantumComputingProgram` | National Quantum Computing Program | $120M - $950M | $0M | 20 |
| `AdvancedRoboticsAndAutomationSubsidies` | Advanced Robotics & Automation Subsidies | $150M - $1100M | $0M | 18 |
| `CommercialSpaceLaunchIncentives` | Commercial Space Launch Incentives | $80M - $650M | $0M | 16 |
| `BatteryGigafactorySubsidies` | Battery Gigafactory Subsidies | $120M - $900M | $0M | 18 |
| `LithiumAndCobaltRefiningComplex` | Lithium & Cobalt Refining Complex | $110M - $850M | $30M - $350M | 20 |
| `RareEarthPermanentMagnetFacility` | Rare Earth Permanent Magnet Facility | $90M - $700M | $15M - $160M | 18 |
| `DomesticSyntheticBiologyFoundry` | Domestic Synthetic Biology Foundry | $110M - $850M | $0M | 20 |
| `TimberConstructionIncentives` | Timber Construction Incentives | $40M - $350M | $0M | 16 |
| `IndustrialWasteHeatRecoveryCredits` | Industrial Waste Heat Recovery Credits | $50M - $400M | $0M | 16 |
| `AdvancedCompositesManufacturingGrant` | Advanced Composites Manufacturing Grant | $80M - $650M | $0M | 18 |
| `CriticalChemicalPrecursorStockpile` | Critical Chemical Precursor Stockpile | $60M - $480M | $0M | 16 |
| `PrecisionAgricultureSensorSubsidies` | Precision Agriculture Sensor Subsidies | $50M - $420M | $0M | 16 |
| `PlasticsCircularEconomyRequirement` | Plastics Circular Economy Requirement | $50M - $400M | $0M | 20 |
| `CriticalMineralRecyclingMandate` | Critical Mineral Recycling Mandate | $60M - $480M | $10M - $120M | 18 |

#### PUBLICSERVICES Department (21 Policies)

| Policy Token | Display Name | Cost Range | Revenue Range | Intro PC |
|---|---|:---:|:---:|:---:|
| `NuclearEnergyExpansion` | Nuclear Energy Expansion | $250M - $2000M | $0M | 24 |
| `SmartGridInterconnectors` | Smart Grid Interconnectors | $90M - $750M | $0M | 16 |
| `SatelliteBroadbandConstellation` | Satellite Broadband Constellation | $100M - $750M | $20M - $180M | 18 |
| `FusionEnergyResearchConsortium` | Fusion Energy Research Consortium | $200M - $1600M | $0M | 24 |
| `GeothermalDeepDrillingInitiative` | Geothermal Deep Drilling Initiative | $90M - $700M | $0M | 18 |
| `OffshoreWindSupergridTransmission` | Offshore Wind Supergrid Transmission | $140M - $1200M | $0M | 20 |
| `CarbonCaptureAndStorageMandate` | Carbon Capture & Storage Mandate | $80M - $650M | $0M | 22 |
| `DesalinationAndAquiferRecharge` | Desalination & Aquifer Recharge | $100M - $800M | $0M | 18 |
| `SmartWaterMeteringAndCanalLining` | Smart Water Metering & Canal Lining | $60M - $450M | $10M - $90M | 16 |
| `UrbanMicrogridResilienceGrants` | Urban Microgrid Resilience Grants | $70M - $550M | $0M | 16 |
| `MethaneEmissionsEliminationMandate` | Methane Emissions Elimination Mandate | $40M - $320M | $0M | 20 |
| `ReforestationBiodiversityCorridors` | Reforestation & Biodiversity Corridors | $60M - $500M | $0M | 18 |
| `OceanThermalEnergyConversionPilot` | Ocean Thermal Energy Conversion Pilot | $80M - $620M | $0M | 20 |
| `StrategicPetroleumDepotUnderground` | Underground Strategic Petroleum Depot | $90M - $720M | $0M | 16 |
| `NationalCivilDefenseShelterProgram` | National Civil Defense Shelter Program | $140M - $1150M | $0M | 18 |
| `OpenGovernmentDataMandate` | Open Government Data Mandate | $20M - $160M | $0M | 14 |
| `PreventiveMedicineTelehealthService` | Preventive Telehealth Service | $110M - $880M | $0M | 16 |
| `NationalRareDiseaseTherapySubsidy` | National Rare Disease Therapy Subsidy | $130M - $1050M | $0M | 18 |
| `CleanIndoorAirVentilationStandard` | Clean Indoor Air Ventilation Standard | $50M - $420M | $0M | 16 |
| `RuralBroadbandAndClinicIncentive` | Rural Broadband & Clinic Incentive | $150M - $1200M | $0M | 18 |
| `MentalHealthParityEnforcement` | Mental Health Parity Enforcement | $40M - $320M | $0M | 16 |

#### FOREIGNPOLICY Department (13 Policies)

| Policy Token | Display Name | Cost Range | Revenue Range | Intro PC |
|---|---|:---:|:---:|:---:|
| `DefenseProcurementModernization` | Defense Procurement Modernization | $300M - $2500M | $0M | 20 |
| `CyberDefenseCommand` | Cyber Defense Command | $80M - $650M | $0M | 18 |
| `MilitaryReadinessReserve` | Military Readiness Reserve | $120M - $900M | $0M | 16 |
| `GoldenVisaInvestmentScheme` | Golden Visa Investment Scheme | $10M - $60M | $80M - $850M | 16 |
| `BilateralCurrencySwapLines` | Bilateral Currency Swap Lines | $40M - $350M | $0M | 20 |
| `ForeignDirectInvestmentScreening` | Foreign Direct Investment Screening | $25M - $180M | $0M | 18 |
| `AutonomousDroneSwarmDefense` | Autonomous Drone Swarm Defense | $150M - $1100M | $0M | 20 |
| `HypersonicInterceptionSystem` | Hypersonic Interception System | $280M - $2200M | $0M | 24 |
| `SpaceDomainAwarenessRadar` | Space Domain Awareness Radar | $120M - $950M | $0M | 18 |
| `CriticalSoftwareSupplyChainAudit` | Critical Software Supply Chain Audit | $50M - $400M | $0M | 16 |
| `CryptographicSovereigntyStandard` | Cryptographic Sovereignty Standard | $40M - $320M | $0M | 16 |
| `DiplomaticTradeMissionExpansion` | Diplomatic Trade Mission Expansion | $45M - $360M | $0M | 16 |
| `InternationalArbitrationTribunal` | International Arbitration Tribunal | $30M - $240M | $0M | 14 |

#### TAX Department (11 Policies)

| Policy Token | Display Name | Cost Range | Revenue Range | Intro PC |
|---|---|:---:|:---:|:---:|
| `CarbonBorderAdjustment` | Carbon Border Adjustment | $20M - $120M | $50M - $650M | 18 |
| `StrategicMineralRoyalties` | Strategic Mineral Royalties | $10M - $50M | $40M - $500M | 16 |
| `AlgorithmicHighFrequencyTradingTax` | Algorithmic High-Frequency Trading Tax | $15M - $90M | $40M - $550M | 16 |
| `WindfallProfitsTaxOnBanking` | Windfall Profits Tax on Banking | $10M - $70M | $100M - $1100M | 22 |
| `FinancialTransactionTobinTax` | Financial Transaction Tobin Tax | $15M - $80M | $80M - $900M | 20 |
| `LuxuryAssetRegistryAndLevy` | Luxury Asset Registry and Levy | $20M - $110M | $50M - $600M | 16 |
| `CommercialRealEstateSpeculationTax` | Commercial Real Estate Speculation Tax | $15M - $90M | $60M - $750M | 18 |
| `OffshoreAssetRepatriationAmnesty` | Offshore Asset Repatriation Amnesty | $25M - $140M | $90M - $1300M | 20 |
| `DigitalServicesEqualizationLevy` | Digital Services Equalization Levy | $15M - $80M | $60M - $800M | 18 |
| `PortModernizationTariff` | Port Modernization Tariff | $30M - $250M | $40M - $600M | 16 |
| `MaritimeShippingTonnageTax` | Maritime Shipping Tonnage Tax | $10M - $60M | $45M - $520M | 16 |

#### LAWANDORDER Department (9 Policies)

| Policy Token | Display Name | Cost Range | Revenue Range | Intro PC |
|---|---|:---:|:---:|:---:|
| `IndependentAntiCorruptionAgency` | Independent Anti-Corruption Agency | $40M - $300M | $0M | 22 |
| `JudicialIndependenceProtections` | Judicial Independence Protections | $25M - $180M | $0M | 20 |
| `CampaignFinanceCaps` | Campaign Finance Caps | $10M - $80M | $0M | 18 |
| `ForeignDisinformationCountermeasures` | Foreign Disinformation Countermeasures | $60M - $480M | $0M | 18 |
| `BilateralExtraditionTreatyModernization` | Bilateral Extradition Treaty Modernization | $25M - $180M | $0M | 16 |
| `WhistleblowerBountyAndImmunity` | Whistleblower Bounty & Immunity Act | $15M - $120M | $0M | 16 |
| `ParliamentaryInspectorGeneralOffice` | Parliamentary Inspector General Office | $35M - $280M | $0M | 20 |
| `AlgorithmicBiasAuditingAgency` | Algorithmic Bias Auditing Agency | $30M - $240M | $0M | 16 |
| `NationalIdentificationCardDigital` | Digital National Identification System | $60M - $450M | $0M | 22 |

#### WELFARE Department (9 Policies)

| Policy Token | Display Name | Cost Range | Revenue Range | Intro PC |
|---|---|:---:|:---:|:---:|
| `UniversalChildcareEntitlement` | Universal Childcare Entitlement | $350M - $2800M | $0M | 24 |
| `ParentalLeaveEqualizationAllowance` | Parental Leave Equalization Allowance | $180M - $1400M | $0M | 18 |
| `AutomationDisplacedWorkerRetraining` | Automation-Displaced Worker Retraining | $160M - $1300M | $0M | 18 |
| `PortableBenefitsForGigWorkers` | Portable Benefits for Gig Workers | $120M - $950M | $0M | 16 |
| `FourDayWorkingWeekPilot` | Four-Day Working Week Pilot | $80M - $640M | $0M | 20 |
| `YouthApprenticeshipWageSubsidy` | Youth Apprenticeship Wage Subsidy | $140M - $1100M | $0M | 16 |
| `PublicHousingLandTrustExpansion` | Public Housing Land Trust Expansion | $220M - $1800M | $0M | 22 |
| `ElderCareCommunityLivingGrant` | Elder Care Community Living Grant | $200M - $1600M | $0M | 18 |
| `UniversalEarlyChildhoodNutrition` | Universal Early Childhood Nutrition | $160M - $1300M | $0M | 18 |

#### TRANSPORT Department (6 Policies)

| Policy Token | Display Name | Cost Range | Revenue Range | Intro PC |
|---|---|:---:|:---:|:---:|
| `CriticalInfrastructureModernization` | Critical Infrastructure Modernization | $150M - $1200M | $0M | 20 |
| `HydrogenPipelineTransmissionNetwork` | Hydrogen Pipeline Transmission Network | $130M - $1050M | $0M | 20 |
| `AutomatedCargoPortInfrastructure` | Automated Cargo Port Infrastructure | $120M - $950M | $3M - $25M | 18 |
| `HighSpeedMaglevCorridorFunding` | High-Speed Maglev Corridor Funding | $180M - $1500M | $0M | 24 |
| `ElectricAviationDevelopmentGrants` | Electric Aviation Development Grants | $90M - $750M | $0M | 18 |
| `DroneAirspaceManagementCorridor` | Drone Airspace Management Corridor | $50M - $380M | $5M - $70M | 16 |
