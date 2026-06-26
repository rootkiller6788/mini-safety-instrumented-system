# mini-iec61508-functional-safety

IEC 61508 Functional Safety — Safety Instrumented System (SIS) Engineering

## Module Status: COMPLETE ✅

- **L1-L6**: Complete
- **L7**: Complete (industrial applications with process safety structures)
- **L8**: Complete (advanced topics: CCF models, Markov, FTA, diagnostics)
- **L9**: Partial (documented, not implemented)

**Score: 17/18**

---

## Quick Start

```bash
make test       # Run all tests
make examples   # Run all examples
make clean      # Clean build artifacts
```

---

## Knowledge Coverage Summary

| Level | Name | Status | Key Deliverables |
|-------|------|--------|-----------------|
| **L1** | Definitions | Complete | 15 core definitions (SIL, PFD, PFH, RRF, HFT, SFF, DC, MooN...) |
| **L2** | Core Concepts | Complete | Safety lifecycle, risk reduction, ALARP, architectural constraints |
| **L3** | Engineering Structures | Complete | Voting architectures, failure rate models, Markov state spaces |
| **L4** | Engineering Laws/Standards | Complete | IEC 61508-1/2/6 exact formulas, HFT lookup tables |
| **L5** | Algorithms/Methods | Complete | 15 algorithms (PFD, Markov, FTA, Monte Carlo, MGL...) |
| **L6** | Canonical Problems | Complete | 3 end-to-end examples (SIL verification, voting analysis, proof test opt.) |
| **L7** | Industrial Applications | Complete | Oil & Gas SIS, BMS, refinery economics (real cost data) |
| **L8** | Advanced Topics | Complete | Monte Carlo uncertainty, Markov models, FTA importance, MGL CCF, proof test opt. |
| **L9** | Research Frontiers | Partial | Bayesian reliability, autonomous safety (documented) |

---

## Core Definitions (L1)

| Term | Definition | IEC 61508 Ref |
|------|-----------|--------------|
| **SIL** | Safety Integrity Level (1-4); discrete levels of risk reduction | Part 1, Table 2 |
| **PFD_avg** | Average Probability of Failure on Demand (low demand mode) | Part 1, 3.5.12 |
| **PFH** | Probability of Failure per Hour (high/continuous demand) | Part 1, 3.5.15 |
| **RRF** | Risk Reduction Factor = 1 / PFD_avg | Part 1, Table 2 |
| **HFT** | Hardware Fault Tolerance = N - M for MooN architecture | Part 2, 3.6.10 |
| **SFF** | Safe Failure Fraction = (safe + dd) / total | Part 2, Annex C |
| **DC** | Diagnostic Coverage = dd / (dd + du) | Part 2, Annex C |
| **SIF** | Safety Instrumented Function (a single safety loop) | Part 4, 3.5.1 |
| **SIS** | Safety Instrumented System (collection of SIFs) | Part 4, 3.5.2 |
| **beta** | Common Cause Failure beta factor | Part 6, Annex D |

### SIL to PFD Mapping (IEC 61508-1 Table 2)

| SIL | PFD_avg Range | RRF Range | PFH [h^{-1}] |
|-----|--------------|-----------|-------------|
| 4 | [10^{-5}, 10^{-4}) | (10000, 100000] | < 10^{-8} |
| 3 | [10^{-4}, 10^{-3}) | (1000, 10000] | < 10^{-7} |
| 2 | [10^{-3}, 10^{-2}) | (100, 1000] | < 10^{-6} |
| 1 | [10^{-2}, 10^{-1}) | (10, 100] | < 10^{-5} |

---

## Core Formulas (L4)

### PFD_avg for Voting Architectures

**1oo1 (Single Channel):**
```
PFD_avg = lambda_du * TI / 2
```

**1oo2 (Dual, Fail-Safe):**
```
PFD_avg = [(1-beta) * lambda_du * TI]^2 / 3 + beta * lambda_du * TI / 2
```

**2oo2 (Dual, High Availability):**
```
PFD_avg = (1-beta) * lambda_du * TI + beta * lambda_du * TI / 2
```

**2oo3 (Triple Modular Redundancy):**
```
PFD_avg = [(1-beta) * lambda_du * TI]^2 + beta * lambda_du * TI / 2
```

**1oo3 (Triple, Fail-Safe):**
```
PFD_avg = [(1-beta) * lambda_du * TI]^3 / 4 + beta * lambda_du * TI / 2
```

### Diagnostic Coverage & SFF

```
DC = lambda_dd / (lambda_dd + lambda_du)
SFF = (lambda_sd + lambda_su + lambda_dd) / (lambda_sd + lambda_su + lambda_dd + lambda_du)
```

### Spurious Trip Rate (STR)

| Architecture | STR |
|-------------|-----|
| 1oo1 | lambda_s |
| 1oo2 | 2 * lambda_s |
| 2oo2 | 2 * lambda_s^2 * MTTR |
| 2oo3 | 6 * lambda_s^2 * MTTR |

---

## Core Algorithms (L5)

| # | Algorithm | Complexity | Source |
|---|-----------|------------|--------|
| 1 | PFD_avg calculation for any MooN | O(1) | IEC 61508-6 B.2 |
| 2 | Markov steady-state solver (Gaussian elim.) | O(n^3) | -- |
| 3 | CCF Beta estimation from checklist | O(1) | IEC 61508-6 D.5 |
| 4 | Proof test interval optimization (economic) | O(1) | -- |
| 5 | Staggered proof test scheduling | O(1) | -- |
| 6 | Fault tree probability computation | O(N) | IEC 61025 |
| 7 | Fussell-Vesely importance | O(N) | -- |
| 8 | Birnbaum importance | O(N) | -- |
| 9 | Monte Carlo PFD uncertainty | O(N) | ISA-TR84.00.02 |
| 10 | MGL CCF model | O(1) | -- |
| 11 | Aggregate diagnostic coverage | O(N) | -- |
| 12 | Imperfect proof test adjustment | O(1) | IEC 61508-6 B.3.3 |
| 13 | Voting state evaluation | O(N) | -- |
| 14 | SRS response time validation | O(1) | -- |
| 15 | Confidence interval computation (CLT) | O(1) | -- |

---

## Canonical Problems (L6)

### 1. HP Separator Overpressure SIL Verification
**File:** `examples/example_sil_verification.c`
- End-to-end SIL 2 verification for a high-pressure separator
- Real failure rate data: 500 FIT sensors, 50 FIT logic solver, 1000 FIT valves
- 1oo2 sensor voting, 1oo1 logic solver, 1oo2 final elements
- Result: SIF achieves SIL 3 with total PFD_avg = 7.93e-4

### 2. Voting Architecture Comparison
**File:** `examples/example_voting_analysis.c`
- Compares 1oo1, 1oo2, 2oo2, 2oo3, 1oo3 architectures
- Tradeoff analysis: PFD_avg vs. Spurious Trip Rate
- Architectural constraints verification per IEC 61508-2

### 3. Burner Management System Proof Test Optimization
**File:** `examples/example_proof_test_optimization.c`
- Cost-optimal proof test interval: $5K/test, $50K/hr downtime, $5M demand cost
- Imperfect proof test coverage impact analysis
- CCF beta factor sensitivity analysis

---

## Nine-School Curriculum Mapping

| School | Course | Coverage |
|--------|--------|----------|
| **MIT** | 6.302 Feedback Systems | SIL as feedback on risk |
| **Stanford** | ENGR205 Process Control | Safety lifecycle in process design |
| **Berkeley** | ME233 Advanced Control | Markov reliability models |
| **CMU** | 24-677 Adv Ctrl Systems | Systematic safety analysis |
| **Georgia Tech** | ECE 6550 Nonlinear Control | Fault tolerance |
| **Purdue** | ME 575 Industrial Control | Process SIS design |
| **RWTH Aachen** | Industrial Control Systems | IEC 61508/61511 compliance |
| **Tsinghua** | Process Control Engineering | SIS design, SIL verification |
| **ISA/IEC** | ISA-84 / IEC 61508/61511 | Complete standard |

---

## File Structure

```
mini-iec61508-functional-safety/
├── Makefile
├── README.md
├── lakefile.lean
├── Iec61508.lean             # Main Lean 4 formalization (3,090 lines)
├── include/ (8 headers)
│   ├── iec61508_sil.h
│   ├── iec61508_sif.h
│   ├── iec61508_voting.h
│   ├── iec61508_pfd.h
│   ├── iec61508_diagnostics.h
│   ├── iec61508_markov.h
│   ├── iec61508_lifecycle.h
│   └── iec61508_common_cause.h
├── src/ (12 C files)
│   ├── iec61508_sil.c
│   ├── iec61508_sif.c
│   ├── iec61508_voting.c
│   ├── iec61508_pfd.c
│   ├── iec61508_diagnostics.c
│   ├── iec61508_markov.c
│   ├── iec61508_lifecycle.c
│   ├── iec61508_common_cause.c
│   ├── iec61508_prooftest.c
│   ├── iec61508_fta.c
│   ├── iec61508_uncertainty.c
│   └── iec61508_safety_requirement.c
├── tests/
│   └── test_iec61508.c (46 tests)
├── examples/
│   ├── example_sil_verification.c
│   ├── example_voting_analysis.c
│   └── example_proof_test_optimization.c
└── docs/
    ├── knowledge-graph.md
    ├── coverage-report.md
    ├── gap-report.md
    ├── course-alignment.md
    └── course-tree.md
```

## Source Lines of Code

| Directory | Lines |
|-----------|-------|
| include/ (8 headers) | 1,350 |
| src/ (12 C files) | 3,306 |
| src/ (1 Lean file) | 3,090 |
| **Total Lean** | **3,098** |
| tests/ | 827 |
| examples/ | 436 |

## Key References

- **IEC 61508**: Functional Safety of E/E/PE Safety-Related Systems (2010)
- **IEC 61511**: Functional Safety for Process Industry (ISA-84)
- **Gruhn & Cheddie**: Safety Instrumented Systems (2006)
- **Smith & Simpson**: Functional Safety -- IEC 61508 (2004)
- **ISA-TR84.00.02**: Safety Integrity Level Verification (2015)
- **ISA-TR96.05.01**: Partial Stroke Testing of Automated Valves