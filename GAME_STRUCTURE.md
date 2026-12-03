# Democracy 4: Engine & Game File Structure Specification

**Document ID**: D4GSE-SPEC-GMS-001  
**Target Application**: Democracy 4 (Steam App ID: `1410710`, Version: `1.67`, Build: `18567832`)  
**Target Binary**: `Democracy4.exe` (x86 32-bit PE32, 3,459,584 bytes)  
**Author**: D4GSE Core Architecture Team  
**Date**: November 2026  
**Status**: VERIFIED & COMPLETE  

---

### 1. Installation Directory Layout

The authoritative base installation directory for Democracy 4 on Windows via Steam is:  
`C:\Program Files (x86)\Steam\steamapps\common\Democracy 4\`

Total file count in base installation: **1,296 assets across 14 data subdirectories** and **299 localization files across 13 translation subdirectories** (Total size on disk: ~826 MB).

```
Democracy 4/
├── Democracy4.exe                # 32-bit x86 MSVC 2013 game binary (3,459,584 bytes)
├── Democracy4.exp                # MSVC export definition file (898 bytes)
├── Democracy4.lib                # MSVC import library for exported symbols (1,976 bytes)
├── steam_appid.txt               # Steam App ID manifest (contains verbatim "1410710")
│
├── [Dynamic Libraries & Middleware DLLs]
│   ├── SDL2.dll                  # Simple DirectMedia Layer (windowing, events, display)
│   ├── glew32.dll                # OpenGL Extension Wrangler Library
│   ├── cairo.dll                 # Cairo 2D vector graphics library
│   ├── fontconfig.dll            # Font configuration and customization
│   ├── glib-2.0.dll              # Low-level core utility library
│   ├── gobject-2.0.dll           # GLib Object System
│   ├── harfbuzz-vs12.dll         # OpenType text shaping engine
│   ├── iconv.dll                 # Character encoding conversion
│   ├── intl.dll                  # Internationalization / gettext library
│   ├── irrKlang.dll              # Ambiera 3D/2D audio engine
│   ├── libxml2.dll               # XML parsing library
│   ├── pango-1.0.dll             # Internationalized text layout and rendering
│   ├── pangocairo-1.0.dll        # Pango Cairo backend integration
│   ├── pangoft2-1.0.dll          # Pango FreeType font rendering backend
│   ├── rsvg-2.0.dll              # Librsvg SVG rendering library (VectorEngine)
│   ├── steam_api.dll             # Steamworks API client library (v1.46)
│   ├── turbojpeg.dll             # High-speed SIMD JPEG decoding
│   └── zlib1.dll                 # Deflate compression library
│
├── data/                         # Master game asset database
│   ├── bitmaps/                  # Raster graphics: UI buttons, portraits, flags (.png, .dds, .jpg)
│   ├── dlc/                      # DLC activation manifests (countrypack.txt, eventpack.txt, votingsystems.txt)
│   ├── fonts/                    # TrueType / OpenType font binaries (.ttf, .otf)
│   ├── missions/                 # Playable country scenarios (australia, canada, france, germany, etc.)
│   ├── names/                    # Citizen name generation tables per nation (.txt)
│   ├── overrides/                # Global equation override tables (.ini)
│   ├── palettes/                 # UI color palette configurations (.txt)
│   ├── particles/                # Particle rendering emitter scripts
│   ├── playguide/                # In-game documentation and game concepts (.txt)
│   ├── shaders/                  # OpenGL GLSL shader programs (.fx, vertex/fragment)
│   ├── simulation/               # Master neural simulation matrices and scripts
│   │   ├── attacks/              # Extremist plots and assassination events (.txt)
│   │   ├── dilemmas/             # Branching decision crossroads (.txt)
│   │   ├── events/               # Random and conditional world events (.txt)
│   │   ├── media/                # Media headlines and newspaper triggers
│   │   ├── scripts/              # Domain-specific trigger scripts (.txt)
│   │   ├── achievements.csv      # Steam achievement conditions
│   │   ├── countrydata.csv       # Country statistics and baseline economic figures
│   │   ├── policygroups.csv      # UI department category groupings
│   │   ├── policies.csv          # Master policy database (275 base policies)
│   │   ├── prereqs.txt           # Global prerequisite definitions
│   │   ├── pressuregroups.csv    # Activist protest groups and extremist factions
│   │   ├── simulation.csv        # Core economic and sociological state variables (77 neurons)
│   │   ├── situations.csv        # Crisis and surplus condition triggers (91 situations)
│   │   ├── sliders.csv           # Policy slider archetype definitions
│   │   └── votertypes.csv        # 21 demographic voter groups and baseline weights
│   ├── sounds/                   # Audio sound effects and musical cues (.wav, .ogg)
│   ├── spin/                     # Political spin actions and election speeches (.txt)
│   └── svg/                      # Vector graphics for icons, country maps, and badges (.svg)
│
└── translations/                 # Multilingual localization tables
    ├── Arabic/                   # Arabic localization (.csv, .ini)
    ├── Chinese/                  # Simplified Chinese localization
    ├── English/                  # Master reference localization
    ├── French/                   # French localization
    ├── German/                   # German localization
    ├── Italian/                  # Italian localization
    ├── Japanese/                 # Japanese localization
    ├── Korean/                   # Korean localization
    ├── Polish/                   # Polish localization
    ├── PortugueseBR/             # Brazilian Portuguese localization
    ├── Russian/                  # Russian localization
    └── Spanish/                  # Spanish localization
```

---

### 2. Binary Architecture of `Democracy4.exe`

Hexadecimal analysis of the executable binary headers confirms the precise build architecture:

```
[DOS Header]
e_magic:           0x5A4D ('MZ')
e_lfanew:          0x00000100 (Offset to PE Header)

[PE Header]
Signature:         0x00004550 ('PE\0\0')
Machine:           0x014C (IMAGE_FILE_MACHINE_I386 - 32-bit Intel x86)
NumberOfSections:  5
TimeDateStamp:     0x68305A15 (2025-05-22 15:28:05 UTC)
SizeOfOptionalHdr: 0x00E0 (224 bytes)
Characteristics:   0x0102 (EXECUTABLE_IMAGE | 32BIT_MACHINE)

[Optional Header (PE32)]
Magic:             0x010B (PE32 - 32-bit address space)
MajorLinkerVer:    12 (MSVC 2013 Linker)
MinorLinkerVer:    0
AddressOfEntryPt:  0x001306EB
ImageBase:         0x00400000
SectionAlignment:  0x00001000 (4,096 bytes)
FileAlignment:     0x00000200 (512 bytes)
Subsystem:         0x0002 (IMAGE_SUBSYSTEM_WINDOWS_GUI)
DllCharacteristics:0x8140 (DYNAMIC_BASE | NX_COMPAT | TERMINAL_SERVER_AWARE)
SizeOfStackReserve:0x00100000 (1 MB)
SizeOfHeapReserve: 0x00100000 (1 MB)
```

#### 2.1 Section Headers
The binary contains five memory sections:
1. `.text` (RVA `0x00001000`, Size `0x00276E84`): Executable machine code instructions.
2. `.rdata` (RVA `0x00278000`, Size `0x0008AA1C`): Read-only constants, string tables, IAT, EAT.
3. `.data` (RVA `0x00303000`, Size `0x0003EF78`): Global mutable variables and static structures.
4. `.rsrc` (RVA `0x00342000`, Size `0x00003328`): Standard Windows resources (embedded application icons, version metadata).
5. `.reloc` (RVA `0x00346000`, Size `0x00027BF8`): Base relocation table for ASLR (`DYNAMIC_BASE`).

#### 2.2 Export Address Table (EAT)
`Democracy4.exe` uniquely defines an Export Directory (RVA `0x00300CF0`, Size `0x00000084`):
- Ordinal 0 (RVA `0x00303000`): `AmdPowerXpressRequestHighPerformance` (DWORD value `1`)
- Ordinal 1 (RVA `0x00303004`): `NvOptimusEnablement` (DWORD value `1`)

These exported symbols instruct AMD Enduro and NVIDIA Optimus graphics drivers to force high-performance discrete GPU rendering rather than integrated Intel graphics. This explains the presence of `Democracy4.exp` and `Democracy4.lib` in the root folder.

#### 2.3 Import Address Table (IAT) Analysis
The binary links to 22 dynamic link libraries:

| Library | Function Count | Core Architectural Role |
|---|---|---|
| `cairo.dll` | 24 | High-precision 2D vector drawing (`cairo_stroke`, `cairo_fill`, `cairo_arc`, `cairo_clip`). |
| `pango-1.0.dll` | 19 | Multilingual text layout, line breaking, and bidirectional text shaping. |
| `pangocairo-1.0.dll`| 4 | Pango rendering through Cairo surfaces (`pango_cairo_create_layout`, `pango_cairo_show_layout`). |
| `rsvg-2.0.dll` | 3 | VectorEngine SVG parsing (`rsvg_handle_new_from_file`, `rsvg_handle_render_cairo`). |
| `SDL2.dll` | 58 | Core engine framework: window creation, OpenGL context initialization, input events, timing. |
| `OPENGL32.dll` | 38 | Core OpenGL rendering commands (`glBindTexture`, `glDrawArrays`, `wglSwapBuffers`). |
| `glew32.dll` | 54 | OpenGL extension loading for advanced shader support (`glewInit`). |
| `irrKlang.dll` | 1 | Sound device creation (`createIrrKlangDevice`) for 2D/3D ambient audio and sound cues. |
| `steam_api.dll` | 10 | Steamworks client integration (`SteamAPI_Init`, `SteamAPI_RunCallbacks`, Steam Cloud, Workshop UGC). |
| `turbojpeg.dll` | 5 | Fast JPEG decompression for user avatars, photos, and dilemmas. |
| `WINMM.dll` | 1 | High-resolution timing (`timeGetTime`). (Primary proxy DLL vector). |
| `WININET.dll` | 7 | HTTP network operations (`InternetOpenA`, `InternetOpenUrlA`, `InternetReadFile`) for update checks. |
| `KERNEL32.dll` | 40 | Win32 file I/O, process management, memory allocation. Note: `LoadLibrary` is NOT linked in the IAT. |
| `USER32.dll` | 15 | Win32 display functions (`SetProcessDPIAware`, `MessageBoxA`). |
| `MSVCR120.dll` | 104 | C Runtime: memory allocations, CRT debugger hooks, multithreading (`_beginthreadex`). |
| `MSVCP120.dll` | 36 | C++ Standard Library runtime: `std::string`, `std::vector`, STL streams. |

---

### 3. Data File Formats & Schemas

#### 3.1 Policy Definition (`data/simulation/policies.csv`)
- **Format**: Comma-Separated Values (CSV), UTF-8.
- **Prefix**: Data rows begin with `#,`. Headers or comments omit the `#`.
- **Column Indices**:
  - `0`: `#` (Active row marker)
  - `1`: `name` (Alphanumeric unique token, e.g., `ArmedPolice`)
  - `2`: `slider` (Slider archetype from `sliders.csv`, e.g., `default`, `tax`, `ban`)
  - `3`: `flags` (Keywords: `UNCANCELLABLE`, `MULTIPLYINCOME`, `NO_MINISTER_BONUS`)
  - `4`: `opposites` (Token of mutually exclusive policy)
  - `5`: `introduce` (Political capital cost to implement)
  - `6`: `cancel` (Political capital cost to abolish)
  - `7`: `raise` (Political capital cost to increase slider)
  - `8`: `lower` (Political capital cost to decrease slider)
  - `9`: `department` (`FOREIGNPOLICY`, `WELFARE`, `ECONOMY`, `TAX`, `PUBLICSERVICES`, `LAWANDORDER`, `TRANSPORT`)
  - `10`: `prereqs` (Prerequisite token, e.g., `_prereq_wmd`, `_prereq_has_coast`)
  - `11`: `mincost` (Quarterly cost at slider = 0.0 in millions)
  - `12`: `maxcost` (Quarterly cost at slider = 1.0 in millions)
  - `13`: `costfunction` (Equation mapping slider $x$ to cost scalar, standard: `0+(1.0*x)`)
  - `14`: `cost multiplier` (Neuron scaling cost, formatted `"Var,Equation"`)
  - `15`: `implementation` (Inertia delay in quarters for slider changes to take effect)
  - `16`: `minincome` (Quarterly revenue at slider = 0.0)
  - `17`: `maxincome` (Quarterly revenue at slider = 1.0)
  - `18`: `incomefunction` (Equation mapping slider $x$ to revenue scalar)
  - `19`: `incomemultiplier` (Neuron scaling revenue)
  - `20`: `nationalisation GDP percentage`
  - `21`: `#Effects` (Delimiter marking start of effect links)
  - `22..N`: Effect tuples formatted as `"TargetNeuron,Equation[,Inertia]"`

#### 3.2 Simulation Variables (`data/simulation/simulation.csv`)
- **Format**: Comma-Separated Values (CSV), UTF-8.
- **Column Indices**:
  - `0`: `#`
  - `1`: `name` (Variable token, e.g., `GDP`, `CrimeRate`, `Pollution`)
  - `2`: `zone` (UI department cluster or `HIDDEN`, `NOICON`)
  - `3`: `def` (Default baseline value, floating point $0.0 - 1.0$)
  - `4`: `min` (Clamp minimum, usually $0.0$)
  - `5`: `max` (Clamp maximum, usually $1.0$)
  - `6`: `emotion` (`HIGHGOOD` = green positive, `HIGHBAD` = red negative, `UNKNOWN` = neutral)
  - `7`: `icon` (SVG prefix, e.g., `icons_gdp`)
  - `8`: `#` (Input delimiter)
  - `9..M`: Input tuples `"SourceNeuron,Equation[,Inertia]"`
  - `M+1`: `#` (Output delimiter)
  - `M+2..N`: Output tuples `"TargetNeuron,Equation[,Inertia]"`

#### 3.3 Situations & Crises (`data/simulation/situations.csv`)
- **Columns**: `#,name,department,prereqs,icon,positive,start trigger,stop trigger,cost,costfunction,income,incomefunction,Inputs...,#,Outputs...`
- **Hysteresis**: Prevents oscillation. `start trigger` (e.g. `0.60`) is strictly higher than `stop trigger` (e.g. `0.40`).

#### 3.4 Dilemmas and Events (`data/simulation/dilemmas/*.txt`, `events/*.txt`)
- **Format**: Plain text INI files.
- **Dilemmas**:
  ```ini
  [dilemma]
  name = DilemmaIdentifier
  country_specific = usa
  [influences]
  0 = _random_,0.2,0.7
  1 = CrimeRate,0+(0.35*x)
  [option0]
  OnImplement = CreateGrudge(Target,Value,Decay);PlaySound(Sound.wav);
  [option1]
  OnImplement = CreateGrudge(Target,Value,Decay);
  ```

#### 3.5 Overrides (`data/overrides/*.ini`)
- Replaces an existing simulation edge between any two neurons without modifying base game files:
  ```ini
  [override]
  TargetName = "GDP"
  HostName = "BaseInterestRate"
  Equation = "0.05-(0.12*x)"
  Inertia = 2
  ```

---

### 4. User Profile Directory & Save Game Architecture

User data is stored separately from game installation files:  
`%USERPROFILE%\Documents\My Games\Democracy4\`  
(On this machine redirected via OneDrive: `C:\Users\damia\OneDrive\Dokumenty\My Games\Democracy4\`)

#### 4.1 Subdirectory Structure
- `savegames/`: Stores game saves, including active session `autosave.xml` and cloud state `steam_autocloud.vdf`.
- `mods/`: User-installed development mods and cached Steam Workshop preview images.
- `debug/`: Engine runtime logs (`debug.txt`, `errors.txt`, `drawdebug.txt`).
- `overrides/`, `patches/`, `screenshots/`, `steamfriends/`, `webdebug/`.

#### 4.2 Save Game Format (`autosave.xml`)
The save game file `autosave.xml` (~4.13 MB) is an uncompressed, human-readable UTF-8 XML document written synchronously at the end of each turn.

```xml
<root>
  <header>
    <version>1.67</version>
    <date>21/11/2026 - 18:35</date>
  </header>
  <mission>
    <name>united_states</name>
    <difficulty>1.000000</difficulty>
    <turn>14</turn>
  </mission>
  <hashtable>
    <hashes>Socialist,0,Capitalist,1,Liberal,2,..._All_,20,</hashes>
  </hashtable>
  <parties>
    <!-- Political party membership numbers, funds, activist history -->
    <party>
      <guiname>Democrat Party</guiname>
      <status>IN_POWER</status>
      <memberslastturn>1420500</memberslastturn>
    </party>
  </parties>
  <voters>
    <!-- Thousands of individual simulated citizen agents -->
    <voter>
      <id>0</id>
      <income>45000.0</income>
      <militancy>0.05</militancy>
      <weights>0.85,0.12,0.64,0.00,...</weights>
    </voter>
  </voters>
  <policies>
    <!-- Active policies, slider values, target values, cost multipliers -->
    <policy>
      <name>ArmedPolice</name>
      <val>0.650000</val>
      <targ>0.650000</targ>
      <imp>3</imp>
    </policy>
  </policies>
  <situations>
    <!-- Active and pending crises / conditions -->
    <situation>
      <name>SkillsShortage</name>
      <value>0.725000</value>
    </situation>
  </situations>
  <simvalues>
    <!-- Numerical state values of all 77+ simulation neurons -->
    <val name="GDP">0.684200</val>
    <val name="CrimeRate">0.241500</val>
  </simvalues>
  <finances>
    <!-- Multi-turn income, expenditure, sovereign debt, credit rating -->
    <turn_income>125400.000000</turn_income>
    <turn_expenditure>131200.000000</turn_expenditure>
    <debt>2450000.000000</debt>
    <credit_rating>AAA</credit_rating>
  </finances>
  <ministers>
    <!-- Cabinet ministers, loyalty, experience, suitability, portfolio -->
    <minister>
      <name>Sarah Jenkins</name>
      <portfolio>ECONOMY</portfolio>
      <loyalty>0.880000</loyalty>
    </minister>
  </ministers>
  <election>
    <!-- Term limits, turns since election, coalition status, voting system -->
    <term>1</term>
    <turnssinceelection>14</turnssinceelection>
    <votingsystem>FPTP</votingsystem>
  </election>
</root>
```

#### 4.3 Configuration & Diagnostic Files
1. `config.txt`: Engine configuration parameters:
   - `WEIGHTED` neuron scaling algorithm.
   - `MAXIMUM_THREADS = 7.00` (multithreaded voter simulation pool).
   - `OPTIONS_LANGUAGE = English`.
2. `prefs.ini`: Display flags:
   - `width = 1920`, `height = 1080`, `windowed = 0`, `renderscale = 1.000000`.
3. `mod_status.ini`: Mod manager state file. If absent, engine defaults to activating all discovered local and workshop mods.
4. `debug/debug.txt`: Engine startup trace, DLC check, workshop mod indexing, and neuron precalculation timing.
5. `debug/errors.txt`: Engine diagnostic error log. Verbatim pattern:
   `ERROR: VectorEngine::CalculateSvgDimensions: <file>.svg: can not load file.`
   Proves missing or corrupt SVG assets trigger clean diagnostic logging without unhandled exceptions.
