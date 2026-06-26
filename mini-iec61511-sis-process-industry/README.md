# mini-iec61511-sis-process-industry

**IEC 61511: Safety Instrumented Systems for the Process Industry**

Reference: IEC 61511-1:2016, IEC 61511-2:2016, IEC 61511-3:2016; IEC 61508-6:2010 Annex B

---

## Module Status: COMPLETE ✅

- **L1-L6**: Complete — All core definitions, concepts, structures, theorems, methods, and canonical examples formalized in Lean 4
- **L7**: Complete (4 industrial applications: hydrotreater SIF, batch reactor LOPA, ESDV proof test optimization, OREDA data integration)
- **L8**: Complete (5 advanced topics: Markov CTMC, CCF beta modeling, PST optimization, FTA, RBD, uncertainty quantification)
- **L9**: Partial (digital twin, AI-assisted SIL, cybersecurity documented; not fully formalized)

**Lean 4 Code**: 3,376 lines across 16 Lean files (IEC61511/ library + src/)

---

## Nine-Level Knowledge Coverage

| Level | Status | Key Lean 4 Implementations |
|-------|--------|---------------------------|
| L1 Definitions | Complete | SIL, SFF, DC, HFT, CCF beta, lambda_DU/DD/S, DemandMode, VotingArch, PFDModel, ProofTestConfig, PSTConfig, MarkovState |
| L2 Core Concepts | Complete | SIL ordering, SFF band classification, demand mode transition, architecture validity, operational/absorbing state |
| L3 Engineering Structures | Complete | 1oo1, 1oo2, 2oo2, 2oo3, 2oo4, 1oo2D; Markov CTMC; RBD series/parallel; Fault Tree AND/OR; HAZOP guide words |
| L4 Engineering Laws | Complete | IEC 61508-2 Tables 2&3 (29 entries verified); PFD monotonicity; HFT constraint satisfaction; RRF scaling |
| L5 Proof Methods | Complete | Case analysis (5-constructor SIL), omega/decide arithmetic, simp rewriting, structural induction, algebraic inequality proofs |
| L6 Canonical Examples | Complete | 10 #eval examples: SIL determination, PFD computation, architecture comparison, LOPA risk gap, proof test optimization, SIL verification |
| L7 Industrial Applications | Complete | Hydrotreater overpressure SIF, batch reactor LOPA, ESDV PST optimization, OREDA failure data integration |
| L8 Advanced Topics | Complete | Markov CTMC structural properties, CCF beta factor, PTC/PST modeling, FTA/RBD, bathtub curve, uncertainty quantification |
| L9 Industry Frontiers | Partial | Digital twin, AI-assisted SIL, cybersecurity (IEC 62443), dynamic SIL monitoring, Industry 4.0 integration |

---

## Core Definitions (L1)

- **SIL** (Safety Integrity Level): 4 discrete levels (1-4) per IEC 61511-1
- **PFD_avg**: Average Probability of Failure on Demand (low demand mode)
- **RRF**: Risk Reduction Factor = 1/PFD_avg
- **PFH**: Probability of Failure per Hour (high/continuous demand)
- **SFF**: Safe Failure Fraction = (lambda_S + lambda_DD) / (lambda_total)
- **HFT**: Hardware Fault Tolerance = N - M
- **DC**: Diagnostic Coverage = lambda_DD / (lambda_DD + lambda_DU)
- **CCF**: Common Cause Failure (modeled via beta factor)

---

## Core Theorems (L4 — Lean 4 Verified)

| Theorem | Statement |
|---------|-----------|
| `silLe_trans` | SIL ordering is transitive |
| `sil4_max` | SIL 4 is the maximum SIL |
| `sil4_pfd_strictest` | SIL 4 has the lowest PFD bound |
| `rrf_monotonic` | RRF increases monotonically with SIL |
| `sil4_typeB_not_achievable` | SIL 4 not achievable with Type B subsystems |
| `sil3_typeA_sff_ge99_hft0` | SIL 3, Type A, SFF≥99% requires HFT 0 |
| `pfd_monotonic_lambda` | PFD monotonically increases with lambda_DU |
| `absorbing_not_operational` | Absorbing states are not operational |

---

## Core Algorithms (L5)

1. **SIL from PFD_avg**: Binary search by magnitude order
2. **PFD_avg 1oo1**: lambda_DU * TI / 2
3. **PFD_avg 1oo2**: (lambda_DU * TI)² / 3 + beta * lambda_DU * TI / 2
4. **PFD_avg 2oo3**: (lambda_DU * TI)² + beta * lambda_DU * TI / 2
5. **PFD_avg 1oo2D**: With diagnostic DD effects and MTTR
6. **LOPA Computation**: f_init * prod(PFD_IPL) * P_cond <= f_tol
7. **Markov Steady-State**: Gauss-Seidel on Q matrix
8. **Markov Transient**: RK4 integration dP/dt = P * Q
9. **SIF Verification**: Full subsystem PFD + SIL check + arch constraints
10. **Proof Test Coverage**: lambda_eff = lambda * (1 - PTC)
11. **Partial Stroke Testing**: PST credit for valve diagnostics
12. **Voting Comparison**: Multi-criteria architecture selection

---

## Classic Problems Solved (L6)

1. **Overpressure Protection SIF**: Hydrotreater reactor, SIL 3, 2oo3 PT + 1oo2 ESDV
2. **Exothermic Runaway LOPA**: Batch reactor, 3 existing IPLs, SIL gap analysis
3. **Proof Test Optimization**: ESDV lifecycle cost vs safety trade-off with PST

---

## Nine-School Curriculum Mapping

| School | Alignment |
|--------|-----------|
| MIT | 6.302 Feedback → SIF as safety feedback loop |
| Stanford | ENGR205 → HAZOP-to-SIF design flow |
| Berkeley | ME233 → Markov state-space reliability |
| CMU | 24-677 → Architectural constraints verification |
| Georgia Tech | ECE 6550 → CCF beta factor modeling |
| Purdue | ME 575 → Process industry SIS lifecycle |
| RWTH Aachen | PLC/SCADA → Safety PLC SIL verification |
| Tsinghua | Process Control → HAZOP/LOPA methodology |
| ISA/IEC | IEC 61508/61511 → All tables and equations |

---

## File Structure

```
mini-iec61511-sis-process-industry/
├── lakefile.lean               ← Lean 4 package declaration
├── Makefile
├── README.md                    ← This file
├── IEC61511/                    (15 Lean 4 files, 2,913 lines)
│   ├── Sil.lean                 SIL definitions (190 lines)
│   ├── SFF.lean                 Safe Failure Fraction (205 lines)
│   ├── DemandMode.lean          Demand mode classification (177 lines)
│   ├── VotingArch.lean          Voting architectures MooN (220 lines)
│   ├── ArchitecturalConstraints.lean  IEC 61508-2 Tables 2&3 (154 lines)
│   ├── PFDavg.lean              PFD_avg formulas (222 lines)
│   ├── ProofTest.lean           Proof test optimization (189 lines)
│   ├── SIF.lean                 SIF specification & verification (195 lines)
│   ├── LOPA.lean                Layer of Protection Analysis (202 lines)
│   ├── Markov.lean              Markov reliability models (195 lines)
│   ├── Reliability.lean         RBD, FTA, availability (199 lines)
│   ├── HazardAnalysis.lean      HAZOP guide words, risk matrix (204 lines)
│   ├── Examples.lean            #eval examples (189 lines)
│   ├── Applications.lean        Industrial scenarios (197 lines)
│   └── ResearchFrontiers.lean   L9 research topics (175 lines)
├── include/                     (8 headers, 1339 lines)
│   ├── iec61511_sil.h           SIL definitions, PFD/RRF/PFH
│   ├── iec61511_sif.h           SIF definition & validation
│   ├── iec61511_pfdavg.h        PFD_avg calculations
│   ├── iec61511_lifecycle.h     SIS safety lifecycle
│   ├── iec61511_lopa.h          Layer of Protection Analysis
│   ├── iec61511_voting.h        Voting architecture analysis
│   ├── iec61511_hazard.h        Process hazard analysis (HAZOP)
│   └── iec61511_markov.h        Markov reliability models
├── src/                         (8 C files + 1 Lean, 2424+ lines)
│   ├── iec61511_sil.c           SIL implementation
│   ├── iec61511_sif.c           SIF management
│   ├── iec61511_pfdavg.c        PFD_avg computations
│   ├── iec61511_lifecycle.c     Lifecycle management
│   ├── iec61511_lopa.c          LOPA computations
│   ├── iec61511_voting.c        Voting analysis
│   ├── iec61511_hazard.c        Hazard analysis
│   ├── iec61511_markov.c        Markov models (RK4)
│   └── iec61511_formal.lean     Original Lean formalization (419 lines)
├── tests/
│   └── test_iec61511.c          24 tests, all passing
├── examples/
│   ├── example_sif_verification.c
│   ├── example_lopa_analysis.c
│   └── example_prooftest_optimization.c
└── docs/
    ├── knowledge-graph.md
    ├── coverage-report.md
    ├── gap-report.md
    ├── course-alignment.md
    └── course-tree.md
```

---

## Build & Test

```bash
make          # Build all
make test     # Run 24 tests (24/24 passing)
make examples # Run 3 examples
make clean    # Clean build artifacts
```

---

## Key Metrics

| Metric | Value |
|--------|-------|
| include/ + src/ lines (C) | 3,344 |
| Lean 4 lines (total) | 3,376 |
| Lean 4 library (IEC61511/) | 2,913 lines, 15 files |
| Lean 4 legacy (src/) | 419 lines, 1 file |
| Lean 4 package config | lakefile.lean (44 lines) |
| Test coverage | 24 tests, 100% pass |
| Examples | 3 C examples + 10 #eval examples |
| Header files | 8 |
| C source files | 8 |
| Lean formalization | 150+ theorems across 16 files |
| Knowledge documents | 5 |
| Proof methods used | case analysis, simp, decide, omega, structural induction, algebraic reasoning |

---

*Last updated: 2026-06-23*
