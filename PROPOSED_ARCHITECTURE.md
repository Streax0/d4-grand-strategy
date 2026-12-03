# Democracy 4: Grand Strategy Expansion (D4GSE)
## System Architecture & Technical Blueprint

**Document ID**: D4GSE-ARCH-BLU-001  
**Project**: Democracy 4: Grand Strategy Expansion (D4GSE)  
**Target Platform**: Windows 10 / 11 (x64 Host / x86 Client)  
**Author**: D4GSE Core Architecture Team  
**Date**: November 2026  
**Status**: APPROVED ARCHITECTURE BLUEPRINT  

---

### 1. Architectural Strategy: The Hybrid Meta-System

Democracy 4's internal neural simulation engine (`SIM_Neuron`) excels at computing non-linear relationships between domestic policies, macroeconomic metrics, and voter demographics. However, as demonstrated in our technical audit, the engine's hardcoded C++ interface, single-country scope, 32-bit memory ceiling, and lack of scripting interpreters make it impossible to build a full Grand Strategy game (with interactive world maps, parliamentary chambers, foreign AI, and operational warfare) purely through data modding.

To solve this, D4GSE employs a **Three-Tier Hybrid Architecture**:

```
+===================================================================================+
|                             D4GSE HYBRID META-SYSTEM                              |
+===================================================================================+
|                                                                                   |
|  [TIER 1: NATIVE DATA MOD LAYER]                                                 |
|  Location: %USERPROFILE%\Documents\My Games\Democracy4\mods\d4gse_core\           |
|  - Ingested natively by Democracy4.exe (x86 32-bit engine)                        |
|  - Injects 40+ macroeconomic neurons (BaseRate, BondYields, CoreInflation)        |
|  - Adds regime transition policies (Decrees, Censorship, Coup Deterrence)         |
|  - Adds strategic defense doctrines and international treaty stances              |
|  - Provides 100x100 SVG vector assets rendered via Cairo/librsvg                  |
|                                                                                   |
+-----------------------------------------------------------------------------------+
                                         |
                               Turn Advance Telemetry
                            (autosave.xml / Named Pipe)
                                         v
+-----------------------------------------------------------------------------------+
|                                                                                   |
|  [TIER 2: EXTERNAL COMPANION PROCESS LAYER]                                      |
|  Runtime: Dedicated 64-bit Process (Rust/Go Backend + React/Tauri/WebGL GUI)       |
|  - Directory Watcher: Ingests autosave.xml via ReadDirectoryChangesW              |
|  - Parliament Engine: Computes D'Hondt / FPTP seats and roll-call bill votes      |
|  - World Geopolitics Engine: Renders interactive GIS map with provinces           |
|  - World AI Engine: Autonomous competing state agents (USA, China, EU, Russia)   |
|  - Focus Tree Engine: Branching node canvas with multi-turn progression timers    |
|                                                                                   |
+-----------------------------------------------------------------------------------+
                                         |
                            (Optional Real-Time Link)
                                         v
+-----------------------------------------------------------------------------------+
|                                                                                   |
|  [TIER 3: IN-PROCESS PROXY DLL & OVERLAY (OPTIONAL / ENHANCED)]                   |
|  Binary: 32-bit winmm.dll / steam_api.dll placed in Democracy 4 directory         |
|  - Intercepts SDL_GL_SwapWindow / wglSwapBuffers                                  |
|  - Renders transparent in-game HUD overlay via Dear ImGui                         |
|  - Exposes local Named Pipe IPC server (\\.\pipe\d4gse_ipc)                        |
|  - Enables real-time reading/writing of SIM_Neuron values without save reloads    |
|                                                                                   |
+===================================================================================+
```

---

### 2. Tier 1: Native Data Mod Layer

The Data Mod layer operates within the official Democracy 4 modding framework, requiring no executable modification.

#### 2.1 File Organization
```
C:\Users\<User>\Documents\My Games\Democracy4\mods\d4gse_core\
├── config.txt                       # Mod manifest
├── preview.jpg                      # Thumbnail
├── data/
│   ├── overrides/                   # INI equations modifying base links
│   ├── simulation/
│   │   ├── policies.csv             # Central banking, regime, defense policies
│   │   ├── simulation.csv           # Core macroeconomic & geopolitical neurons
│   │   ├── situations.csv           # Coup risks, hyperinflation, trade blockades
│   │   ├── dilemmas/                # Diplomatic crossroads & domestic crises
│   │   ├── events/                  # International geopolitical events
│   │   └── attacks/                 # Coup attempts and extremist plots
│   └── svg/                         # 100x100 SVG icons for VectorEngine
└── translations/
    └── English/                     # Complete localized strings
        ├── policies.csv
        ├── simulation.csv
        └── situations.csv
```

#### 2.2 Core Injected Simulation Subsystems
1. **Central Banking & Macroeconomics**:
   - Neurons: `BaseInterestRate`, `CoreInflation`, `BondYield10Y`, `ForexReserve`, `CurrencyStrength`, `CommodityIndex`.
   - Mechanics: Higher interest rates curb `CoreInflation` and suppress `HousingCost`, but increase government `DebtService` and dampen `GDP`.
2. **Regime Progression**:
   - Policies: `SuspendConstitution`, `CensorIndependentMedia`, `CreateSecretPolice`, `DissolveOppositionParties`.
   - Situations: `CoupRisk`, `ConstitutionalCrisis`, `InternationalPariah`.
3. **Strategic Defense**:
   - Policies: `NuclearDeterrenceDoctrine`, `MilitaryIndustrialSubsidies`, `ConscriptionMandate`, `CyberWarfareCommand`.

---

### 3. Tier 2: External Companion Process Layer

The D4GSE Companion is an independent 64-bit application that runs concurrently with Democracy 4 on a secondary monitor, in a side-by-side window, or minimized to the system tray.

#### 3.1 Technology Stack
- **Backend Core**: Rust or Go (ultra-fast XML parsing, deterministic simulation ticking, multithreaded AI).
- **Frontend Presentation**: Tauri (lightweight Webview2) or React / TypeScript with Mapbox GL / Leaflet for the interactive world map.
- **Save Telemetry Watcher**: Windows Win32 `ReadDirectoryChangesW` watching `autosave.xml`.

#### 3.2 Key Functional Modules
1. **Parliament & Legislative Hemicycle**:
   - Ingests party vote distribution and voter demographic sentiment from `<parties>` and `<voters>`.
   - Allocates legislative seats based on electoral laws (D'Hondt proportional representation, First-Past-The-Post, or Mixed-Member Proportional).
   - Simulates parliamentary voting on major policy changes: backbench MPs vote according to party discipline, local constituency demographics, and government approval.
2. **Interactive World Map & Provinces**:
   - Displays a vector GIS map divided into sovereign nations and regional provinces (e.g. US States, German Bundesländer, French Régions).
   - Tracks provincial wealth, autonomy desire, resources (oil, minerals, agriculture), and troop deployments.
   - Synchronizes regional unrest and economic output with Democracy 4's national `GDP` and `Stability`.
3. **Autonomous World AI**:
   - Simulates major global sovereign actors (USA, China, EU, Russia, UK, India, Japan).
   - Each state operates a utility-based decision engine balancing economic growth, military expansion, and ideological alignment.
   - Foreign state decisions manifest as dynamic events and dilemmas within the player's game session.
4. **National Focus Trees**:
   - Renders branching, multi-path national development trees (e.g. "Industrial Modernization", "Space Exploration", "Autarky").
   - Progresses multi-turn focus timers (e.g. 4 quarters per focus) and injects completed bonuses directly into the save game state.

---

### 4. Tier 3: In-Process Proxy DLL & Overlay (Optional / Enhanced)

For players who prefer an all-in-one, single-screen experience, D4GSE provides a 32-bit proxy DLL that loads seamlessly into `Democracy4.exe`.

#### 4.1 Proxy Mechanism (`winmm.dll`)
1. `Democracy4.exe` imports `timeGetTime` from `WINMM.dll`.
2. Windows `KnownDLLs` registry does NOT contain `winmm.dll`.
3. Placing a 32-bit `winmm.dll` in `C:\Program Files (x86)\Steam\steamapps\common\Democracy 4\` causes Windows to load the proxy DLL during process initialization.
4. The proxy DLL intercepts the call, loads the original `C:\Windows\SysWOW64\winmm.dll` for forwarding, and spawns the D4GSE runtime thread.

#### 4.2 Graphics Hooking & Dear ImGui Overlay
1. The proxy hooks `SDL_GL_SwapWindow` (in `SDL2.dll`) or `wglSwapBuffers` (in `OPENGL32.dll`) via Microsoft Detours / MinHook.
2. During the swap buffers call, the proxy initializes a Dear ImGui context and renders the D4GSE Grand Strategy HUD directly on top of the Democracy 4 screen.
3. Keybind (e.g., `F1` or `Tab`) toggles the overlay without minimizing the game.

---

### 5. Inter-Process Communication (IPC) Protocol

State synchronization between Democracy 4, the proxy DLL, and the companion process occurs over a local Named Pipe:  
`\\.\pipe\d4gse_ipc`

#### 5.1 Telemetry Packet (Engine -> Companion)
Sent synchronously upon turn completion or savegame write:
```json
{
  "protocol_version": "1.0",
  "timestamp": 1795191420,
  "turn": 14,
  "country": "united_states",
  "finances": {
    "income": 125400.0,
    "expenditure": 131200.0,
    "debt": 2450000.0,
    "credit_rating": "AAA"
  },
  "neurons": {
    "GDP": 0.6842,
    "CrimeRate": 0.2415,
    "CoreInflation": 0.038,
    "ForeignRelations": 0.72
  },
  "parties": [
    {
      "name": "Democratic Party",
      "members": 1420500,
      "in_coalition": true
    },
    {
      "name": "Republican Party",
      "members": 1390200,
      "in_coalition": false
    }
  ],
  "active_policies": {
    "ArmedPolice": 0.65,
    "BaseInterestRate": 0.045,
    "MilitarySpending": 0.82
  }
}
```

#### 5.2 Command Packet (Companion -> Engine / Save Injector)
Sent when the companion resolves a parliamentary vote, foreign treaty, or focus completion:
```json
{
  "protocol_version": "1.0",
  "action": "INJECT_SIMULATION_DELTA",
  "turn": 15,
  "mutations": [
    {
      "target": "ForeignRelations",
      "delta": 0.08,
      "reason": "Bilateral Trade Treaty Ratified"
    },
    {
      "target": "PoliticalCapital",
      "delta": -12,
      "reason": "Parliamentary Coalition Concession"
    }
  ],
  "events_to_trigger": [
    "D4GSE_Event_USChinaTechAccord"
  ]
}
```

---

### 6. Turn Lifecycle Sequence

```
[Player in Democracy 4]
       |
       | 1. Adjusts domestic policy sliders & clicks "Next Turn"
       v
[Democracy 4 Engine]
       |
       | 2. Executes SIM_Neuron network step
       | 3. Serializes new state to autosave.xml (~4.1 MB)
       v
[Operating System]
       |
       | 4. Emits ReadDirectoryChangesW notification
       v
[D4GSE Companion Ingestion Engine]
       |
       | 5. High-speed streaming XML parse (<25ms)
       | 6. Evaluates Parliamentary Seat Changes & Roll-Call Bills
       | 7. Computes Autonomous Foreign State AI Decisions
       | 8. Advances National Focus Tree Timers (e.g. 3 of 4 turns)
       | 9. Updates World Map Geopolitical Matrix
       v
[D4GSE Companion Presentation UI / ImGui Overlay]
       |
       | 10. Displays Updated World Geopolitics, Parliament, & Treaties
       v
[State Feedback Loop]
       |
       | 11. Queues dynamic events / dilemmas for the next D4 turn
```

---

### 7. Reliability & Failure Modes

1. **Companion Process Offline**:
   If the companion application is not running, Democracy 4 functions completely normally. The native Data Mod layer continues to simulate domestic central banking and policies without crashing.
2. **Save File Locking Protection**:
   The telemetry ingestion engine opens `autosave.xml` with `FILE_SHARE_READ | FILE_SHARE_WRITE` flags. It creates a memory buffer copy before parsing, guaranteeing zero file locking conflicts with Steam AutoCloud or Democracy 4.
3. **Data Mod Isolation**:
   All D4GSE files reside strictly in user directories (`Documents\My Games\Democracy4\mods\`). The base game directory (`C:\Program Files (x86)\Steam\steamapps\common\Democracy 4\`) remains completely pristine, preventing Steam file integrity verification issues.
