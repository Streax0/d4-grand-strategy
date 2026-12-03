# Democracy 4: Official Modding Capabilities & Data Specification

**Document ID**: D4GSE-SPEC-MOD-001  
**Target Application**: Democracy 4 (App ID: `1410710`, Version: `1.67`)  
**Author**: D4GSE Core Architecture Team  
**Date**: November 2026  
**Status**: VERIFIED & AUTHORITATIVE  

---

### 1. Catalog of Modding Capabilities

Every modding capability supported by Democracy 4 is evaluated below and assigned an explicit empirical status label:
- `[VERIFIED]`: Directly proven through file inspection, binary analysis, and runtime verification.
- `[INFERRED]`: Strongly supported by engine architecture and configuration patterns, but requiring secondary testing.
- `[UNKNOWN]`: Unconfirmed behaviors or undocumented internal variables.
- `[NOT SUPPORTED]`: Definitively absent from engine architecture; confirmed impossible natively.

| Capability Area | Modding Mechanism | Status | Evidence Citation |
|---|---|:---:|---|
| **Additive Custom Policies** | Appending rows to `<mod>/data/simulation/policies.csv` with slider, costs, department, and effects | `[VERIFIED]` | Verified in base game CSVs, developer mod `2239861757`, and test mod `d4gse_test_mod`. |
| **New Simulation Neurons** | Adding rows to `<mod>/data/simulation/simulation.csv` with emotional polarity and input/output equations | `[VERIFIED]` | Audited in base game and workshop mods (e.g. `3661078065` adding custom neurons). |
| **Crises & Situations** | Defining threshold-triggered conditions in `<mod>/data/simulation/situations.csv` with hysteresis | `[VERIFIED]` | Verified in `situations.csv`; engine logs show `SIM_GetEventManager()->Initialise()`. |
| **Equation Overrides** | Non-destructive formula replacement via `<mod>/data/overrides/*.ini` | `[VERIFIED]` | Audited in base `data/overrides/` and country mission folders; logged in `debug.txt`. |
| **Branching Dilemmas** | Adding INI files to `<mod>/data/simulation/dilemmas/*.txt` with probabilistic and neuron influences | `[VERIFIED]` | Verified in `data/simulation/dilemmas/`; runtime logs confirm `SIM_GetDilemmaManager()`. |
| **Random & Historical Events** | Adding INI files to `<mod>/data/simulation/events/*.txt` with conditions and sound/image bindings | `[VERIFIED]` | Verified in `data/simulation/events/`; triggers `CreateGrudge` commands. |
| **Attacks & Assassinations** | Adding INI files to `<mod>/data/simulation/attacks/*.txt` triggered by extremist group strength | `[VERIFIED]` | Scanned `data/simulation/attacks/` (plots, assassinations, `GameOver` calls). |
| **Custom Countries & Scenarios**| Creating `<mod>/data/missions/<country_id>/` with country config, policies, and overrides | `[VERIFIED]` | Audited 10 base countries and workshop country mods (e.g. `2254424981`). |
| **Custom Voter Demographics** | Defining voter types in `votertypes.csv` and mutual exclusions in `opposites.ini` | `[VERIFIED]` | Verified in `data/simulation/votertypes.csv` and `data/opposites.ini`. |
| **Slider Customization** | Creating custom slider notches and discrete steps in `<mod>/data/simulation/sliders.csv` | `[VERIFIED]` | Audited `sliders.csv`; used by policies to define non-linear or notched behaviors. |
| **Vector Icon Rendering** | Adding well-formed SVG icons in `<mod>/data/svg/*.svg` (viewBox `0 0 100 100`) | `[VERIFIED]` | Parsed by `rsvg-2.0.dll` (`VectorEngine`). Missing icons logged in `errors.txt`. |
| **Multilingual Localization** | Localized text mapping in `<mod>/translations/<Language>/*.csv` | `[VERIFIED]` | Audited 13 language folders; verified string overlay mechanism in `translations/English/`. |
| **Custom Political Parties** | Modifying party definitions, colors, and initial voter affiliations | `[VERIFIED]` | Audited `party_colors.ini` and `<parties>` schema in `autosave.xml`. |
| **Custom Sounds & Music** | Supplying WAV and OGG audio files referenced in events and dilemmas | `[VERIFIED]` | Verified in `data/sounds/`; loaded via `irrKlang.dll`. |
| **General Scripting Runtimes** | Executing custom Python, Lua, Mono/C#, or JavaScript scripts | `[NOT SUPPORTED]` | Scanned binary string table; zero matches for scripting DLLs or interpreters. |
| **Executable Mod Loading** | Running external `.dll` or `.exe` binaries dropped into mod folders | `[NOT SUPPORTED]` | Mod loader explicitly filters for text/asset extensions; ignores executable binaries. |
| **Custom Interactive UI Tabs** | Adding new buttons, navigation tabs, or full-screen custom UI views natively | `[NOT SUPPORTED]` | Binary scan confirmed procedural hardcoded C++ GUI classes (Cairo/Pango/OpenGL). |
| **Multi-Provincial World Map** | Interactive multi-region territorial map rendered inside Democracy 4 executable | `[NOT SUPPORTED]` | Map SVGs are static backdrop images; internal engine simulation is strictly national. |
| **Autonomous Foreign State AI** | Dynamic foreign state decision-making running inside the game process | `[NOT SUPPORTED]` | Simulation loop is architecturally limited to a single nation (the player's). |

---

### 2. Mathematical Equation Grammar & Syntax

The simulation engine (`SIM_Neuron.cpp`) parses infix mathematical expressions evaluating the relationship between a source neuron (or slider position $x$) and a target neuron.

#### 2.1 Operators
- `+` : Addition
- `-` : Subtraction / unary negation
- `*` : Multiplication
- `/` : Division
- `^` : Exponentiation (e.g. `x^2`, `x^0.5`, `(x-1)^3`)
- `(` `)` : Order of operations grouping

#### 2.2 Operands & Variables
- `x`: Current normalized value of the source neuron or slider ($x \in [0.0, 1.0]$).
- `<NeuronName>`: The current value of any registered simulation neuron (e.g., `GDP`, `CrimeRate`, `AirTravel`).
- `_inv_<NeuronName>`: Normalized inverse variable, equivalent to $(1.0 - \text{NeuronName})$.
- `_default_`: Constant baseline intensity applied to situations (e.g., `"_default_,0.75"`).
- `_globaleconomy_`: Global economic cycle variable ($0.0 - 1.0$, sine wave modulated).
- `_year`: Number of elapsed game turns (used to scale long-term trends).
- `_winning_`: Current election victory margin percentage.
- `_security_`: National security index.
- `_effectivedebt_`: Sovereign debt-to-GDP ratio scalar.
- `_percept_trust`, `_percept_strength`, `_percept_compassion`: Ministerial perception metrics.
- `_random_`: Uniform random roll ($0.0 - 1.0$) used in event and dilemma influence gates.

#### 2.3 Delay & Inertia Specification
An effect tuple can take an optional third parameter specifying propagation delay in quarterly turns:
```text
"TargetNeuron,Equation,Inertia"
```
- Example: `"CrimeRate,-0.10*(x^0.68)+0.01,2"` (Takes 2 full turns to take effect).
- If omitted, `Inertia` defaults to `0` (immediate effect).

---

### 3. Scripting Domain Commands

Democracy 4 replaces general-purpose scripting with a secure, hardcoded command domain-specific language (DSL) parsed exclusively in event, dilemma, and country initialization files:

1. `CreateGrudge(Reason, Category, Target, Value, DecayMultiplier [, Flag]);`
   - *Country scripts*: `CreateGrudge(US History,USA,RacialTension,0.16,1,0);` (Permanent starting friction; decay = 1.0).
   - *Events & Dilemmas*: `CreateGrudge(Target,Value,DecayMultiplier);` (Decaying temporary modifier; e.g. decay = 0.85 means the grudge value decays by 15% each quarter).
2. `PlaySound(filename.wav);`
   - Plays an audio file from `data/sounds/`.
3. `TriggerEvent(EventName);`
   - Forces immediate triggering of a registered event.
4. `GameOver("ReasonString");`
   - Terminates the game session, displaying the specified game-over screen (e.g., used in successful assassinations).

---

### 4. Mod Packaging & Engine Loading Mechanics

#### 4.1 Mod Locations
1. **User Development Mods**:
   `%USERPROFILE%\Documents\My Games\Democracy4\mods\<ModFolderName>\`  
   *(Local mods under development take precedence over Workshop mods).*
2. **Steam Workshop Subscribed Mods**:
   `C:\Program Files (x86)\Steam\steamapps\workshop\content\1410710\<WorkshopItemID>\`

#### 4.2 Mod Manifest Specification (`config.txt`)
Every mod directory MUST have a `config.txt` in its root:
```ini
[config]
name = d4gse_core
path = C:\Users\damia\OneDrive\Dokumenty/My Games/democracy4/mods/d4gse_core
guiname = Democracy 4: Grand Strategy Expansion
author = D4GSE Team
description = Comprehensive grand strategy expansion adding central banking, regime types, and strategic warfare.
```
- `name`: Unique internal mod identifier. If a local mod and a Workshop mod share the same `name`, the engine logs:
  `Removed workshop mod [%s] as a duplicate of [%s]` and loads the local version.
- `guiname`: String displayed in the in-game MODS browser.

#### 4.3 Directory Structure of an Additive Mod
```
<mod_root>/
├── config.txt
├── preview.jpg
├── data/
│   ├── overrides/            # .ini override files
│   ├── simulation/
│   │   ├── attacks/          # Custom attacks (.txt)
│   │   ├── dilemmas/         # Custom dilemmas (.txt)
│   │   ├── events/           # Custom events (.txt)
│   │   ├── policies.csv      # Additive policies
│   │   ├── situations.csv    # Additive situations
│   │   ├── simulation.csv    # Additive neurons
│   │   └── sliders.csv       # Custom sliders
│   └── svg/                  # 100x100 SVG icons (.svg)
└── translations/
    └── English/
        ├── policies.csv      # Localization strings
        ├── simulation.csv
        └── situations.csv
```

#### 4.4 Engine Mod Loading & Precedence Pipeline
1. `Democracy4.exe` queries Steam UGC for subscribed items.
2. Scans `%USERPROFILE%\Documents\My Games\Democracy4\mods\`.
3. Checks `mod_status.ini` in user documents. If absent, all discovered mods default to enabled.
4. Instantiates `SIM_Neuron` network with base game files.
5. Ingests mod data additively. If a policy or variable exists in both base and mod, the mod entry is appended.
6. Ingests `data/overrides/*.ini`, replacing internal connection equations.
7. Overlays `translations/<Language>/` files on top of default strings.
8. Logs parsing anomalies to `debug/errors.txt` without crashing the game.
