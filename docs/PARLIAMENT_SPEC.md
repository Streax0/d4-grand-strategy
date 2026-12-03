# Democracy 4: Grand Strategy Expansion (D4GSE)
## Technical Specification: Parliamentary Overhaul & Tier 2 Companion Architecture

**Specification Version**: 1.0.0  
**Status**: Historical prototype specification; superseded for in-game behavior  
**Date**: 2026-11-21  
**Runtime**: Pure Python 3 (Python 3.13 Standard Library)  
**Package Scope**: `src/parliament/`, `src/companion/`, `tests/`

> This document describes the original out-of-process design. Current in-game requirements and integration are recorded in `docs/PHASE_2_IN_GAME_INTEGRATION.md`; the user's current request takes precedence over instructions or assumptions in this historical document.

---

## 1. Executive Summary & Architecture Overview

The native Democracy 4 engine models domestic governance through a direct democracy / presidential neural network (`SIM_Neuron`), where player slider adjustments take immediate effect without parliamentary scrutiny, coalition negotiations, or backbench rebellions.

**D4GSE Phase 2** transforms this dynamic by introducing an authentic, deterministic Parliamentary Simulation & Companion Layer (Tier 2 of the D4GSE Three-Tier Architecture):
1. **Parliamentary State Model (`src/parliament/`)**:
   - Multi-party chamber representation with proportional (D'Hondt / Sainte-Laguë) and plurality (FPTP) seat distribution.
   - Individual Member of Parliament (`MP`) simulation with ideological vectors, faction caucuses, baseline loyalty, and ministerial portfolios.
   - Dynamic party discipline management via formal Three-Tier Whip mechanisms (`ONE_LINE`, `TWO_LINE`, `THREE_LINE`).
2. **Legislative Engine (`src/parliament/voting.py`, `confidence.py`)**:
   - Converts executive policy slider adjustments into formal legislative Bills.
   - Computes deterministic, non-random voting utility $U_{MP}$ across all legislators based on multidimensional ideological alignment, whip pressure, government stability obligations, and faction conflict.
   - Enforces Collective Cabinet Responsibility: government ministers who rebel and vote against government bills are compelled to resign.
   - Evaluates constitutional majority rules (Simple, Absolute, Two-Thirds, Three-Fifths) and chamber quorum thresholds.
   - Executes formal Confidence Divisions and Motions of No Confidence with coalition collapse conditions.
3. **Savegame Companion & Synchronization Layer (`src/companion/`)**:
   - Telemetry ingestion from `autosave.xml`, overcoming Democracy 4's multi-root and illegal numeric tag constraints.
   - Bidirectional policy synchronization: automatically identifies enacted policy proposals ($val \ne targ$), simulates parliamentary divisions, confirms passed legislation, and vetoes defeated legislation by reverting sliders directly in the savegame file.
   - Terminal roll-call reporting, chamber hemicycle visualization, and backbench rebellion audits.

---

## 2. Mathematical State & Voting Utility Model

### 2.1 Multidimensional Ideological Coordinate System

Every Member of Parliament $MP_i$, party organization $P_j$, internal faction caucus $F_k$, and proposed legislative bill $B$ is mapped into an $N$-dimensional normalized ideological vector space:
$$\vec{I} \in [-1.0, +1.0]^N$$

Core tracked ideological dimensions:
- **Socialism** ($-1.0$ Free Market Capitalism $\leftrightarrow$ $+1.0$ Democratic Socialism)
- **Liberalism** ($-1.0$ Social Conservatism/Authoritarianism $\leftrightarrow$ $+1.0$ Civil Libertarianism/Progressivism)
- **Environmentalism** ($-1.0$ Industrial Resource Exploitation $\leftrightarrow$ $+1.0$ Radical Ecological Protection)
- **Nationalism** ($-1.0$ Multilateral Globalism $\leftrightarrow$ $+1.0$ Sovereign Nationalism)
- **FiscalConservatism** ($-1.0$ Deficit Spending $\leftrightarrow$ $+1.0$ Balanced Budget / Austerity)
- **LawAndOrder** ($-1.0$ Restorative / Civil Liberties $\leftrightarrow$ $+1.0$ Punitive State Security)

#### Vector Distance & Alignment Metrics:
- **Normalized Euclidean Ideological Distance**:
  $$D_{E}(\vec{I}_1, \vec{I}_2) = \frac{\sqrt{\sum_{d=1}^K (I_{1,d} - I_{2,d})^2}}{\sqrt{4K}} \in [0.0, 1.0]$$
- **Cosine Similarity**:
  $$\text{Sim}_{\cos}(\vec{I}_1, \vec{I}_2) = \frac{\vec{I}_1 \cdot \vec{I}_2}{\|\vec{I}_1\| \|\vec{I}_2\|} \in [-1.0, +1.0]$$
- **Directional Legislative Alignment**:
  $$\text{Align}(MP_i, B) = \frac{\sum_{d \in \text{dims}(B)} I_{MP, d} \cdot \Delta I_{B, d}}{\sum_{d \in \text{dims}(B)} |\Delta I_{B, d}|} \in [-1.0, +1.0]$$

---

### 2.2 Deterministic Voting Utility Equation

Rather than relying on non-deterministic pseudorandom rolls, legislators evaluate bills using a transparent, deterministic utility function $U_{MP}$:

$$U_{MP} = w_{ideo} \cdot \text{Align}(MP_i, B) + w_{whip} \cdot W_{eff} \cdot P_{dir} + w_{gov} \cdot G_{align} - w_{fac} \cdot F_{conflict} + L_{damp}$$

Where:
- $\text{Align}(MP_i, B) \in [-1.0, 1.0]$: Ideological concordance between the legislator and the bill's policy vector.
- $W_{eff} \in [0.0, 1.0]$: Effective whip pressure exerted by the party leadership:
  $$W_{eff} = \begin{cases}
    0.0 & \text{if WhipLevel} = \text{ONE\_LINE (Free Vote)} \\
    0.5 \cdot W_{auth} + M_{bonus} & \text{if WhipLevel} = \text{TWO\_LINE} \\
    1.0 \cdot W_{auth} + M_{bonus} & \text{if WhipLevel} = \text{THREE\_LINE}
  \end{cases}$$
  *(where $M_{bonus} = +0.25$ if $MP_i$ is a Cabinet Minister, capped at $1.0$)*.
- $P_{dir} \in \{-1.0, +1.0\}$: Official party whip direction ($+1.0$ for FOR, $-1.0$ for AGAINST).
- $G_{align}$: Institutional obligation to government stability ($+1.0$ for government coalition MPs on government bills; $+1.5$ on affirmative confidence motions; $-1.5$ on opposition no-confidence motions).
- $F_{conflict}$: Organized faction caucus pressure pulling against the party whip.
- $L_{damp} = (Loyalty_{MP} - 0.5) \cdot 0.2 \cdot P_{dir}$: Individual loyalty dampener.

#### Calibrated Parameter Weights:
| Parameter | Standard Division (`THREE_LINE`) | Free Vote (`ONE_LINE`) | Description |
|---|:---:|:---:|---|
| $w_{ideo}$ | $0.40$ | $0.85$ | Weight of personal ideological conscience |
| $w_{whip}$ | $0.35$ | $0.00$ | Weight of party leadership discipline |
| $w_{gov}$ | $0.15$ | $0.00$ | Weight of government stability obligation |
| $w_{fac}$ | $0.10$ | $0.15$ | Weight of internal faction caucus pressure |

#### Legislator Decision Thresholds:
$$\text{Choice}(MP_i) = \begin{cases}
  \textbf{FOR} & \text{if } U_{MP} > +0.10 \\
  \textbf{AGAINST} & \text{if } U_{MP} < -0.10 \\
  \textbf{ABSTAIN} & \text{if } -0.10 \le U_{MP} \le +0.10
\end{cases}$$

---

### 2.3 Backbench Rebellion Mechanics & Collective Responsibility

An individual legislator rebels against their party whip if the net rebellion score exceeds the discipline threshold:
$$S_{rebel} = 0.60 \cdot \text{Divergence} + 0.40 \cdot \text{Pressure}_{faction} - \text{Resistance}_{loyalty}$$

Where:
- $\text{Divergence}$: Absolute ideological disagreement with the party whip position.
- $\text{Resistance}_{loyalty} = 0.5 \cdot Loyalty_{MP} + 0.5 \cdot W_{eff} (+ 0.30 \text{ if Confidence Motion})$.
- When $S_{rebel} > 0.05$, the MP breaks ranks and casts a rebellious vote against the whip line.

#### Collective Cabinet Responsibility Rule:
Under constitutional convention, ministers of the Crown must publicly support government policy.
$$\text{If } MP_i.\text{is\_minister} = \text{True} \land \text{Bill}.\text{is\_gov\_bill} = \text{True} \land \text{Choice}(MP_i) = \textbf{AGAINST} \implies \textbf{Forced Resignation}$$
The minister is immediately stripped of their portfolio, removed from the cabinet roster, and logged in the rebellion audit.

---

### 2.4 Coalition Negotiation Mechanics (Horse-Trading)

To model authentic parliamentary politics, executive sponsors can negotiate and offer targeted political concessions before a division to pacify rebellious backbenchers or sway reluctant coalition partners:

$$\text{Instruments}: \begin{cases}
  \textbf{POLICY\_CONCESSION} & \text{Amends policy direction in targeted ideological dimensions} \\
  \textbf{SPENDING\_PROMISE} & \text{Earmarks discretionary constituency funding to targeted caucuses} \\
  \textbf{MINISTERIAL\_PORTFOLIO} & \text{Appoints targeted MP to Cabinet (activates collective responsibility)} \\
  \textbf{WHIP\_RELIEF} & \text{Grants free vote, waiving party disciplinary sanctions}
\end{cases}$$

#### Mathematical Impact on Legislator Utility & Rebellion:
When concession $C$ with generosity scale $v \in [0.1, 1.0]$ is accepted:
1. **Utility Shift**:
   $$U_{MP} \leftarrow U_{MP} + \begin{cases}
     +0.35 \cdot v & \text{if Policy Concession} \\
     +0.25 \cdot v & \text{if Spending Promise} \\
     +0.30 \cdot v & \text{if Ministerial Portfolio}
   \end{cases}$$
2. **Rebellion Dampener**:
   $$F_{pressure} \leftarrow \max(0.0, F_{pressure} - 0.70 \cdot v)$$
   $$\text{Divergence} \leftarrow \max(-1.0, \text{Divergence} - 0.40 \cdot v)$$
   $$R_{loyalty} \leftarrow R_{loyalty} + 0.35 \cdot v \quad (\text{or } +0.25 \cdot v \text{ for spending})$$
3. **Ministerial Portfolios**:
   The appointed legislator is designated `is_minister = True`, receives the ministerial whip authority bonus ($+0.25$), and becomes subject to forced resignation if they break ranks on government legislation.

---

### 2.5 Quorum & Constitutional Majority Rules

Before evaluating passage, the chamber must satisfy the statutory quorum requirement:
$$N_{cast} = V_{FOR} + V_{AGAINST} + V_{ABSTAIN}$$
$$\text{Quorum Satisfied} \iff \frac{N_{cast}}{N_{total\_seats}} \ge 0.50$$

If quorum is satisfied, passage is determined according to `MajorityRule`:
1. **Simple Majority (`SIMPLE`)**:
   $$V_{FOR} > V_{AGAINST}$$
2. **Absolute Majority (`ABSOLUTE`)**:
   $$V_{FOR} > \left\lfloor \frac{N_{total\_seats}}{2} \right\rfloor$$
3. **Two-Thirds Supermajority (`TWO_THIRDS`)**:
   $$V_{FOR} \ge \left\lceil \frac{2}{3} \cdot (V_{FOR} + V_{AGAINST}) \right\rceil$$
4. **Three-Fifths Supermajority (`THREE_FIFTHS`)**:
   $$V_{FOR} \ge \left\lceil \frac{3}{5} \cdot (V_{FOR} + V_{AGAINST}) \right\rceil$$

---

## 3. Electoral Allocation Algorithms (`src/parliament/allocation.py`)

### 3.1 D'Hondt Method (Proportional Representation)
Divides raw votes by successive integer quotients:
$$Q_p = \frac{V_p}{s_p + 1}$$
- **Threshold Rule**: Parties receiving $< 5.0\%$ of nationwide votes are disqualified prior to allocation.
- **Seat Assignment**: Across $N$ rounds, the party with the highest quotient $Q_p$ is awarded the seat ($s_p \leftarrow s_p + 1$).
- **Tie-Breaking**: Evaluates raw popular vote totals, followed by deterministic alphanumeric sorting.

### 3.2 Sainte-Laguë Method (Webster Method)
Divides votes by odd integers:
$$Q_p = \frac{V_p}{2 s_p + 1} \quad (1, 3, 5, 7, \dots)$$
Supports modified Sainte-Laguë with an initial divisor of $1.4$ for the first seat.

### 3.3 First-Past-The-Post (FPTP)
- **District Level**: Plurality winner takes the seat in each constituency.
- **Aggregate Simulation**: Models national vote shares across single-member districts using political science regional variance modeling.

### 3.4 Non-Voting Speaker Seat
If a Speaker's seat is designated, the contested seat pool is adjusted ($N_{seats} - 1$), ensuring standard constitutional chamber neutrality.

---

## 4. Democracy 4 Savegame Ingestion & Synchronization (`src/companion/`)

### 4.1 Format Sanitizer & Parser (`parser.py`)
Democracy 4's native `autosave.xml` departs from the W3C XML standard in three empirical ways:
1. **Multi-Root Document**: Lacks an enclosing `<root>` tag (begins directly with `<header>`).
2. **Dangling Trailing Tag**: Terminates with `</xml>` without a matching opening `<xml>`.
3. **Illegal Numeric Identifiers**: Serializes lists as numeric tags (`<0>...</0>`, `<1>...</1>`).

The `AutosaveParser` sanitizer executes in sub-second time:
```python
raw_clean = raw_content.strip()
if raw_clean.endswith("</xml>"):
    raw_clean = raw_clean[:-6].strip()
sanitized = re.sub(r"<(/?)(\d+)", r"<\1elem_\2", raw_clean)
root = ET.fromstring(f"<root>{sanitized}</root>")
```

### 4.2 Bidirectional Policy Proposal Synchronization (`sync.py`)
- **Detection**: Policies where $|val - targ| > 10^{-4}$ represent pending executive proposals submitted by the player during their turn.
- **Enactment (Bill Passed)**: Retains `<targ>`, deducts political capital cost (e.g. 10-12 points), and confirms implementation.
- **Veto (Bill Defeated)**: Reverts `<targ>` back to `<val>`, vetoing the policy adjustment in the game simulation and assessing a defeat political capital penalty (-5 points).
- **Atomic File Writing**: Modifications are staged to temporary files before atomic file-system replacement (`os.replace`), preventing savegame corruption.

---

### 4.3 Interactive Visual Dashboard Architecture (`src/companion/dashboard/`)

A modern, standalone browser-based command center powered by Python's standard library `http.server` (zero external dependencies):
1. **European-Style Hemicycle Seating Engine (`generate_hemicycle_coordinates`)**:
   - Computes bounded Cartesian coordinates $(x, y)$ in concentric semicircular rows across an $800 \times 420$ viewBox.
   - Partisan sorting: legislators are distributed from political Left to Right based on ideological index score $(-Socialism - 0.5 \cdot Liberalism + FiscalConservatism + Nationalism)$.
   - Real-time MP node styling: party colors, dynamic division stances (Green FOR, Red AGAINST, Slate ABSTAIN), Crown halo for Ministers, and animated pulse for rebels.
2. **Division & Progress Progress Bar**:
   - Segmented division progress with dynamic majority threshold indicators (Simple, Absolute, Two-Thirds, Three-Fifths).
   - Ticker audit reporting backbench dissenters and ministerial resignations.
3. **Coalition Horse-Trading Desk**:
   - Interactive deal submission with Political Capital budget accounting.
   - AI Deal Advisor querying `/api/suggestions` for high-impact compromise opportunities.
4. **REST API Surface**:
   - `GET /api/state`: Full chamber snapshot, stability indices, hemicycle seat coordinates.
   - `GET /api/bills`: Catalog of pending savegame proposals, statutory reforms, and crisis scenarios.
   - `POST /api/vote`: Executes deterministic division, updates whip levels, and archives division.
   - `POST /api/negotiate`: Evaluates concession offers and updates legislative alignment.
   - `POST /api/whip`: Adjusts party whip enforcement levels in real-time.
   - `POST /api/sync`: Writes bill enactments/vetoes back into `autosave.xml`.

---

## 5. Companion CLI & Headless Runner (`src/companion/cli.py`)

### Available Commands:
1. **`python -m src.companion.cli rollcall [--save <path>] [--seats <N>] [--sync]`**:
   Scans `autosave.xml`, detects pending policy slider proposals, simulates parliamentary voting, prints the ASCII roll-call division report, and optionally synchronizes outcomes back into the save.
2. **`python -m src.companion.cli status [--save <path>] [--mock]`**:
   Outputs the current chamber seat composition, government working majority status, and coalition stability metrics.
3. **`python -m src.companion.cli scenario --type <minority-crisis | coalition-rebellion | free-vote>`**:
   Executes pre-built political crisis scenarios demonstrating no-confidence motions, coalition walkouts, and conscience votes.
4. **`python -m src.companion.cli dashboard [--port 8080] [--no-browser] [--pc <N>] [--mock]`**:
   Launches the interactive visual dashboard web UI with live SVG hemicycle, voting controls, and negotiation desk.
5. **`python -m src.companion.cli negotiate [--suggest] [--target <ID>] [--type <policy|spending|portfolio|whip>] [--cost <PC>] [--value <0.1-1.0>]`**:
   Interactive coalition horse-trading tool for swaying rebellious backbenchers or reluctant partners.

---

## 6. Verification & Automated Test Suite

The system is validated by an automated, dependency-free test harness in `tests/`:
```powershell
python -m unittest discover -s tests -p "test_*.py" -v
```

### Test Coverage Registry:
- `test_models.py` (5 tests): State class serialization, enums, whip pressure scaling, parliament invariants.
- `test_allocation.py` (7 tests): D'Hondt textbook allocation, threshold filtering, Sainte-Laguë, FPTP district plurality, speaker deduction, edge cases.
- `test_voting.py` (5 tests): Simple, absolute, two-thirds, three-fifths majorities, quorum failures, free votes, collective cabinet responsibility.
- `test_confidence.py` (4 tests): No-confidence passage and defeat, affirmative confidence failures, coalition stability indices.
- `test_parser.py` (5 tests): Multi-root and numeric tag XML sanitization, state extraction, mock generation, live savegame verification.
- `test_sync.py` (5 tests): Proposal detection, regex XML slider reversion, confirmation, political capital adjustment, atomic roundtrip save.
- `test_integration.py` (1 test): Complete end-to-end lifecycle from save ingestion to vote simulation and state sync.
- `test_negotiation.py` (9 tests): Concession types, policy amendment evaluation, spending promises, cabinet portfolio appointments, loyalty boosts, rebellion pacification, AI deal suggestions, target name resolution, whip relief non-rebellion guarantees, and party-level portfolio single-minister appointment.
- `test_dashboard.py` (10 tests): Hemicycle coordinate geometry, HTML delivery, `/api/state`, `/api/bills`, `/api/vote`, `/api/whip`, `/api/negotiate`, `/api/suggestions`, savegame `/api/sync`, and faction breakdown tracking.
- `test_cli_ext.py` (5 tests): CLI subcommands `dashboard` (headless), `negotiate --suggest`, targeted deal offering, name-based faction resolution, and whip relief.

**Total**: 55 Tests | **Pass Rate**: 100% | **Execution Time**: ~0.32s.
