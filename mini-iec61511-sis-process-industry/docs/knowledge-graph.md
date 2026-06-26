# Knowledge Graph — mini-iec61511-sis-process-industry

## L1: Definitions (Complete)

| Knowledge Point | C Struct/Enum | Lean Definition |
|----------------|---------------|-----------------|
| SIL Level (1-4) | `iec61511_sil_level_t` | `SIL` inductive type |
| Demand Mode (Low/High/Continuous) | `iec61511_demand_mode_t` | `DemandMode` inductive type |
| Subsystem Type (A/B) | `iec61511_subsystem_type_t` | `ArchType` inductive type |
| PFD_avg Range Bounds | `iec61511_sil_table_t` | `pfdUpperBound` |
| RRF (Risk Reduction Factor) | `iec61511_sil_target_t` | `rrfFromSil` |
| SFF (Safe Failure Fraction) | computed in `iec61511_voting_sff()` | `SFFBand` inductive type |
| HFT (Hardware Fault Tolerance) | `iec61511_voting_arch_t.hft` | `votingComputeHFT` |
| Diagnostic Coverage | computed in `iec61511_voting_diagnostic_coverage()` | — |
| Common Cause Failure (beta) | `beta`, `beta_d` in subsystem structs | `beta` in `PFDModel` |
| Proof Test Coverage | `proof_test_coverage` in subsystem structs | — |

## L2: Core Concepts (Complete)

| Concept | Implementation |
|---------|---------------|
| SIF (Safety Instrumented Function) | `iec61511_sif_t` struct + `iec61511_sif_init()` |
| SIS Safety Lifecycle | `iec61511_lifecycle_t` with 9 phases |
| Independent Protection Layer (IPL) | `iec61511_ipl_t` in LOPA |
| Risk Reduction via Layers | `iec61511_lopa_compute()` |
| BPCS vs SIS Separation | Enforced via `iec61511_ipl_type_t` |
| De-energize to Trip | `iec61511_sif_operating_mode_t` |

## L3: Engineering Structures (Complete)

| Structure | Implementation |
|-----------|---------------|
| Voting Architecture MooN | `iec61511_voting_arch_t`, `iec61511_voting_parse()` |
| 1oo1 Architecture PFD | `iec61511_pfd_1oo1()` |
| 1oo2 Architecture PFD | `iec61511_pfd_1oo2()` |
| 2oo2 Architecture PFD | `iec61511_pfd_2oo2()` |
| 2oo3 Architecture PFD | `iec61511_pfd_2oo3()` |
| 2oo4 Architecture PFD | `iec61511_pfd_2oo4()` |
| 1oo2D Architecture with Diagnostics | `iec61511_pfd_1oo2d()` |
| SIS Subsystem Partitioning | Sensor, Logic Solver, Final Element in `iec61511_sif_t` |
| Markov State-Space Model | `iec61511_markov_model_t` with Q matrix |

## L4: Engineering Laws/Standards (Complete)

| Standard/Law | Implementation |
|-------------|---------------|
| IEC 61511-1:2016 SIL Table 4 (Low Demand) | `iec61511_sil_get_table()` |
| IEC 61511-1:2016 SIL Table 5 (High Demand) | `iec61511_sil_from_pfh()` |
| IEC 61508-2 Table 2 (Type A HFT) | `iec61511_sil_get_hft()` — Type A |
| IEC 61508-2 Table 3 (Type B HFT) | `iec61511_sil_get_hft()` — Type B |
| IEC 61511-1 Figure 7 (Safety Lifecycle) | `iec61511_lifecycle_t` 9 phases |
| IEC 61511-1 Clause 5.2.6 (FSA Stages) | `iec61511_fsa_stage_t` (5 stages) |
| IEC 61508-6 Annex B (PFD Formulas) | All `iec61511_pfd_*()` functions |
| PFD Budget Allocation (35/15/50) | `iec61511_sil_allocate_budget()` |
| SFF >= 99% Type A SIL 3 HFT 0 | `minHFT SIL.sil3 ArchType.typeA SFFBand.ge99 = some 0` |

## L5: Algorithms/Methods (Complete)

| Algorithm | Implementation |
|-----------|---------------|
| SIL Determination from PFD_avg | `iec61511_sil_from_pfd()` |
| SIL Determination from RRF | `iec61511_sil_from_rrf()` |
| PFD_avg 1oo1 (Simplified) | `iec61511_pfd_1oo1()` |
| PFD_avg 1oo2 with Beta CCF | `iec61511_pfd_1oo2()` |
| PFD_avg 2oo3 with Beta CCF | `iec61511_pfd_2oo3()` |
| PFD_avg 1oo2D with Diagnostics | `iec61511_pfd_1oo2d()` |
| PFD with Proof Test Coverage | `iec61511_pfd_apply_ptc()` |
| PFD with Partial Stroke Test | `iec61511_pfd_apply_pst()` |
| Full SIF Verification | `iec61511_verify_sif()` |
| LOPA Quantification | `iec61511_lopa_compute()` |
| Markov Steady-State (Gauss-Seidel) | `iec61511_markov_solve_steady_state()` |
| Markov Transient (RK4) | `iec61511_markov_solve_transient()` |
| Voting Architecture Comparison | `iec61511_voting_compare()` |
| HAZOP Risk Matrix (5x5) | `iec61511_hazard_risk_category()` |

## L6: Canonical Problems (Complete)

| Problem | Example |
|---------|---------|
| SIF Verification (Overpressure Protection) | `example_sif_verification.c` |
| LOPA for Exothermic Runaway | `example_lopa_analysis.c` |
| Proof Test Interval Optimization | `example_prooftest_optimization.c` |
| HAZOP Deviation Assessment | `test_hazard_risk_matrix()` |
| Markov PFD for 1oo1/1oo2 | `test_markov_1oo1()`, `test_markov_1oo2()` |

## L7: Industrial Applications (Partial)

| Application | Reference |
|-------------|-----------|
| Hydrotreater Reactor Overpressure SIF | `example_sif_verification.c` — exida/OREDA failure data |
| Batch Reactor LOPA | `example_lopa_analysis.c` — process industry risk matrix |
| ESDV Valve Proof Testing | `example_prooftest_optimization.c` — lifecycle cost optimization |

## L8: Advanced Topics (Partial)

| Topic | Implementation |
|-------|---------------|
| Markov Chain Reliability (CTMC) | `iec61511_markov.c` — RK4 transient solver |
| Common Cause Failure (Beta Factor) | All PFD functions with beta parameter |
| Partial Stroke Testing Optimization | `iec61511_pfd_apply_pst()` |
| Architectural Constraint Verification | `iec61511_sil_get_hft()` with full IEC 61508-2 Tables 2&3 |

## L9: Industry Frontiers (Partial — documented only)

| Topic | Status |
|-------|--------|
| IT/OT Convergence for SIS | Documented in gap-report.md |
| Digital Twin for SIS Validation | Documented |
| AI-Assisted SIL Determination | Future work |
