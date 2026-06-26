# mini-fire-gas-fgs-system

Fire & Gas Detection and Safety System — FGS Engineering

## Module Status: COMPLETE ✅

- **L1-L6**: Complete
- **L7**: Complete (5 industrial applications: offshore FGS, refinery tank farm, process area coverage, gas detection C&E, LOPA risk)
- **L8**: Partial+ (6 advanced topics: dispersion modeling, dense gas, multi-agent suppression, greedy coverage optimization, CBA, sensor fusion)
- **L9**: Partial (documented: AI flame detection, Bayesian fusion, digital twin)

**Lean 4 Code: 4,604 lines across 10 modules + lakefile.lean**

**Score: 16/18**

---

## Quick Start

```bash
# C tests (existing)
make test       # Run all tests (35 tests, all pass)
make examples   # Run all examples
make clean      # Clean build artifacts
make count      # Count lines of code

# Lean 4 verification (requires lake / Lean 4 toolchain)
lake build      # Build Lean 4 formal verification library
```

---

## Quick Start

```bash
make test       # Run all tests (35 tests, all pass)
make examples   # Run all examples
make clean      # Clean build artifacts
make count      # Count lines of code
```

---

## Knowledge Coverage Summary

| Level | Name | Status | Key Deliverables |
|-------|------|--------|-----------------|
| **L1** | Definitions | Complete | 15 core definitions (detector types, hazard types, voting, alarm, SIL...) |
| **L2** | Core Concepts | Complete | Fire/gas detection, voting logic, alarm lifecycle, suppression design |
| **L3** | Engineering Structures | Complete | Coverage grid, voting zones, C&E matrix, alarm state machine |
| **L4** | Engineering Laws/Standards | Complete | NFPA 72/15/12/2001, ISA 18.2/TR84, IEC 61508/61511, ALARP |
| **L5** | Algorithms/Methods | Complete | 10 algorithms (Gaussian plume, dense gas box, RTI response, greedy opt.) |
| **L6** | Canonical Problems | Complete | 3 end-to-end examples (gas detection, fire suppression, coverage analysis) |
| **L7** | Industrial Applications | Partial+ | Offshore FGS, refinery tank farm, process area coverage |
| **L8** | Advanced Topics | Partial+ | Dispersion modeling, sensor fusion, coverage optimization, CBA |
| **L9** | Research Frontiers | Partial | AI flame detection, Bayesian fusion, digital twin (documented) |

---

## Core Definitions (L1)

| Term | Definition | Reference |
|------|-----------|-----------|
| **FGS** | Fire & Gas System: detects fire/gas and triggers safety actions | ISA TR 84.00.07 |
| **LEL** | Lower Explosive Limit: minimum gas concentration for combustion | NFPA 325 |
| **RTI** | Response Time Index: heat detector thermal response constant | NFPA 72 |
| **FOV** | Field of View: detector angular detection cone | NFPA 72 Annex A |
| **MooN Voting** | M out of N channels required for safety action | IEC 61508-6 |
| **PST** | Process Safety Time: time from event to maximum tolerable consequence | ISA TR 84.00.07 |
| **ALARP** | As Low As Reasonably Practicable: UK HSE risk framework | HSE R2P2 |
| **C&E Matrix** | Cause & Effect: deterministic mapping of inputs to safety actions | ISA TR 84.00.07 |

### Detector Types

- **Flame**: UV, IR, UV/IR, Multi-IR, CCTV visual
- **Heat**: Fixed temperature, Rate-of-rise, Combination, Linear cable
- **Smoke**: Ionization, Photoelectric, Beam, Aspirating (VESDA), Duct
- **Gas (Combustible)**: Catalytic bead, IR point, IR open-path, Electrochemical, Semiconductor, Laser TDLAS
- **Gas (Toxic)**: Electrochemical, Colorimetric, PID
- **Specialty**: Acoustic ultrasonic, Multi-criteria, Manual call point

### Suppression Types

- **Water**: Deluge (NFPA 15), Sprinkler (NFPA 13), Water mist (NFPA 750)
- **Foam**: Low/Medium/High expansion (NFPA 11)
- **CO2**: Total flooding, Local application (NFPA 12)
- **Clean Agent**: FM-200 (HFC-227ea), Novec 1230 (FK-5-1-12), Inergen (IG-541) per NFPA 2001
- **Dry/Wet Chemical**: For specific hazards

---

## Core Formulas (L4)

### Gaussian Plume Dispersion (Turner, 1970)
```
C(x,y,z) = (Q / (2*pi * u * sigma_y * sigma_z)) *
           exp(-y^2/(2*sigma_y^2)) *
           [exp(-(z-H)^2/(2*sigma_z^2)) + exp(-(z+H)^2/(2*sigma_z^2))]
```

### Heat Detector Response (Heskestad & Smith RTI Model)
```
t_resp = (RTI / sqrt(u)) * ln((T_gas - T_amb) / (T_gas - T_act))
```

### Clean Agent Mass (NFPA 2001 Cup Burner)
```
m = (V / s) * (C / (100 - C))
```

### t^2 Fire Growth (NFPA 72)
```
Q(t) = alpha * t^2, where alpha = 1000 / tg^2 [kW/s^2]
```

### Safety Availability (MooN Voting)
```
PFD_MooN = PFD_independent + beta * lambda_du * TI / 2
```

---

## Core Algorithms (L5)

| # | Algorithm | Complexity | Source |
|---|-----------|------------|--------|
| 1 | RTI Heat Detector Response | O(iterations) | Heskestad & Smith (1978) |
| 2 | Gaussian Plume Dispersion | O(1) | Turner (1970) |
| 3 | Gaussian Puff Dispersion | O(1) | Turner (1970) |
| 4 | Dense Gas Box Model | O(1) | Cox & Carpenter (1980) |
| 5 | Ceiling Jet (Alpert) | O(1) | Alpert (1972) |
| 6 | Binomial False Alarm Probability | O(N) | Probability theory |
| 7 | Voting Configuration Optimization | O(N^2) | IEC 61508-6 |
| 8 | Greedy Detector Placement | O(N*K*nx*ny) | Combinatorial optimization |
| 9 | Combined Detection Probability | O(K*nx*ny) | Independent failure model |
| 10 | Economic Proof Test Optimization | O(log N) | Operations research |

---

## Canonical Problems (L6)

### 1. Gas Leak Detection & Response
**File:** `examples/example_gas_detection_response.c`
- Methane leak at compressor station (0.5 kg/s)
- Gaussian plume dispersion modeling
- 2oo3 IR gas detector voting
- LEL/response time analysis with deluge activation

### 2. Pool Fire Suppression
**File:** `examples/example_fire_suppression.c`
- 2 MW pool fire at storage tank
- t^2 fire growth with peak HRR
- Alpert ceiling jet model for heat detection
- C&E matrix: flame AND heat gate, timer-based ESD

### 3. FGS Coverage Analysis
**File:** `examples/example_fgs_coverage_analysis.c`
- 20m x 20m process area with 0.5m grid
- Manual vs. optimized detector placement (4 vs. 6 detectors)
- Coverage statistics, blind spot detection
- Detector overlap matrix for CCF estimation

---

## Nine-School Curriculum Mapping

| School | Course | Coverage |
|--------|--------|----------|
| **MIT** | 6.302 Feedback Systems | FGS as detection-decision-action loop |
| **Stanford** | ENGR205 Process Control | Safety functions in process design |
| **Berkeley** | ME233 Advanced Control | Detection-suppression control system |
| **CMU** | 24-677 Adv Ctrl Systems | Systematic FGS design verification |
| **Georgia Tech** | ECE 6550 Nonlinear Control | Nonlinear fire growth dynamics |
| **Purdue** | ME 575 Industrial Control | Industrial FGS per NFPA/ISA standards |
| **RWTH Aachen** | Industrial Control Systems | EU FGS per EN 54 / VdS |
| **Tsinghua** | Process Control Engineering | Petrochemical FGS engineering |
| **ISA/IEC** | ISA TR84 / NFPA 72 | Complete FGS standard implementation |

---

## File Structure

```
mini-fire-gas-fgs-system/
├── Makefile
├── README.md
├── lakefile.lean              # Lake build configuration for Lean 4
├── FgsFormal/                 # Lean 4 formal verification library (NEW: 4,604 lines)
│   ├── Basic.lean             — Core FGS type definitions (685 lines)
│   ├── Voting.lean            — MooN voting, HFT, SFF, binomial (683 lines)
│   ├── Alarm.lean             — ISA 18.2 alarm state machine (497 lines)
│   ├── SIL.lean               — Safety integrity level determination (542 lines)
│   ├── Coverage.lean          — Detector coverage & placement (351 lines)
│   ├── CauseEffect.lean       — C&E matrix formal logic gates (321 lines)
│   ├── Dispersion.lean        — Gaussian/dense gas dispersion (340 lines)
│   ├── Risk.lean              — ALARP, LOPA, event tree analysis (413 lines)
│   ├── Response.lean          — PST, t² fire growth, ceiling jet (344 lines)
│   └── Suppression.lean       — NFPA 12/15/2001 agent design (391 lines)
├── include/ (8 headers)
│   ├── fgs_detector.h       — Detector types, states, FOV, response models
│   ├── fgs_voting.h         — FGS voting architectures & evaluation
│   ├── fgs_alarm.h          — Alarm management, ISA 18.2 state machine
│   ├── fgs_suppression.h    — Suppression design (NFPA 15/12/2001)
│   ├── fgs_cause_effect.h   — C&E matrix, logic gates
│   ├── fgs_coverage.h       — Coverage grid, placement optimization
│   ├── fgs_dispersion.h     — Gaussian plume/puff, dense gas models
│   ├── fgs_response.h       — End-to-end response time analysis
│   ├── fgs_system.h         — FGS system integration & performance
│   └── fgs_risk.h           — LOPA, ALARP, CBA, event tree
├── src/ (10 C + 1 Lean)
│   ├── fgs_detector.c
│   ├── fgs_voting.c
│   ├── fgs_alarm.c
│   ├── fgs_suppression.c
│   ├── fgs_cause_effect.c
│   ├── fgs_coverage.c
│   ├── fgs_dispersion.c
│   ├── fgs_response.c
│   ├── fgs_system.c
│   ├── fgs_risk.c
│   └── fgs_formal.lean       (original formal spec, 204 lines)
├── tests/
│   └── test_fgs.c            (35 tests, all passing)
├── examples/
│   ├── example_gas_detection_response.c
│   ├── example_fire_suppression.c
│   └── example_fgs_coverage_analysis.c
├── docs/
│   ├── knowledge-graph.md
│   ├── coverage-report.md
│   ├── gap-report.md
│   ├── course-alignment.md
│   └── course-tree.md
├── demos/
└── benches/
```

## Source Lines of Code

| Directory | Lines |
|-----------|-------|
| include/ (8 headers) | 2,440 |
| src/ (10 C files) | 3,645 |
| src/ (1 Lean file) | 204 |
| FgsFormal/ (10 Lean files) | **4,567** |
| lakefile.lean | 37 |
| **Total Lean 4** | **4,808** |
| **Total include/ + src/ C** | **6,085** |
| tests/ | 769 |
| examples/ | 536 |

## Key References

- **ISA TR 84.00.07:2018** — Guidance on the Evaluation of Fire and Gas System Effectiveness
- **NFPA 72:2022** — National Fire Alarm and Signaling Code
- **NFPA 15:2022** — Water Spray Fixed Systems for Fire Protection
- **NFPA 12:2022** — Carbon Dioxide Extinguishing Systems
- **NFPA 2001:2022** — Clean Agent Fire Extinguishing Systems
- **IEC 61508:2010** — Functional Safety of E/E/PE Safety-Related Systems
- **IEC 61511:2016** — Functional Safety for the Process Industry Sector
- **ISA 18.2:2016** — Management of Alarm Systems for the Process Industries
- **EEMUA 191** — Alarm Systems: A Guide to Design, Management and Procurement
- **Turner (1970)** — Workbook of Atmospheric Dispersion Estimates
- **SFPE Handbook, 5th Ed.** — Fire Protection Engineering
