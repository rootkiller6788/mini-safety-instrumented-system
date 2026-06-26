# Knowledge Graph — mini-iec61508-functional-safety

## L1: Definitions (Complete)
| # | Concept | C Implementation | Lean Definition |
|---|---------|-----------------|-----------------|
| 1 | SIL Level (1-4) | `iec61508_sil_level_t` enum | `inductive SIL` |
| 2 | PFD_avg | `iec61508_pfd_output_t.pfd_avg` | `PFDMagnitude` |
| 3 | PFH | `iec61508_pfd_output_t.pfh` | — |
| 4 | RRF (Risk Reduction Factor) | `sil_rrf_from_pfd()` | `rrfFromSil` |
| 5 | SIF (Safety Instrumented Function) | `iec61508_sif_t` | `SIFSpec` |
| 6 | SIS (Safety Instrumented System) | (SIF + voting = SIS) | — |
| 7 | Demand Mode (Low/High/Continuous) | `iec61508_demand_mode_t` | `inductive DemandMode` |
| 8 | HFT (Hardware Fault Tolerance) | `voting_hft()` | `votingHFT` |
| 9 | SFF (Safe Failure Fraction) | `sif_calculate_sff()` | `SFFBand` |
| 10 | DC (Diagnostic Coverage) | `sif_calculate_dc()` | — |
| 11 | Proof Test Interval (TI) | `iec61508_pfd_input_t.proof_test_interval` | — |
| 12 | Beta Factor (CCF) | `iec61508_pfd_input_t.beta` | `PFDModel.beta` |
| 13 | MooN Voting | `iec61508_voting_arch_t` | `VotingArch` |
| 14 | Subsystem (Sensor/LS/FE) | `iec61508_subsystem_t` | — |
| 15 | Safe State | `iec61508_srs_t.safe_state_value` | — |

## L2: Core Concepts (Complete)
| # | Concept | Implementation |
|---|---------|---------------|
| 1 | Safety Lifecycle (16 phases) | `iec61508_lifecycle.c` |
| 2 | Risk Reduction Concept | `hazard_calculate_required_risk_reduction()` |
| 3 | ALARP Principle | `hazard_t.alarp_demonstrated` |
| 4 | Systematic Capability | `sif_verify_compliance()` |
| 5 | Architectural Constraints | `sif_validate_arch_constraints()` |
| 6 | Fault Tolerance vs. Availability | Voting architecture analysis |
| 7 | Spurious Trip Rate | `pfd_str_calculate()` |
| 8 | Demand Rate Analysis | `sif_demand_rate_to_mode()` |
| 9 | Safety Requirements Specification | `iec61508_srs_t` |
| 10 | Functional Safety Assessment (FSA) | `lifecycle_requires_fsa()` |

## L3: Engineering Structures (Complete)
| # | Structure | C Struct |
|---|-----------|----------|
| 1 | Voting Architecture (1oo1, 1oo2, 2oo2, 2oo3, 1oo3, 2oo4) | `iec61508_voting_config_t` |
| 2 | Failure Rate Categories (λ_sd, λ_su, λ_dd, λ_du) | `iec61508_subsystem_t` |
| 3 | PFD Calculation Pipeline | `iec61508_pfd_input_t → pfd_calculate() → iec61508_pfd_output_t` |
| 4 | Markov Model State Space | `iec61508_markov_model_t` |
| 5 | Rate Matrix (Q-matrix) | `iec61508_markov_model_t.rate_matrix` |
| 6 | Diagnostic Suite | `iec61508_diag_suite_t` |
| 7 | HFT Lookup Tables | `hft_table_type_a`, `hft_table_type_b` |
| 8 | Safety Lifecycle State Machine | `iec61508_lifecycle_t.phases[16]` |
| 9 | CCF Checklist (37 items) | `ccf_checklist[37]` |
| 10 | Fault Tree Node | `fta_node_t` |

## L4: Engineering Laws/Standards (Complete)
| # | Law/Standard | Code Reference |
|---|-------------|---------------|
| 1 | IEC 61508-1 Table 2 (SIL-PFD mapping) | `sil_level_from_pfd()` |
| 2 | IEC 61508-1 Table 3 (PFH bounds) | `sil_pfh_bound()` |
| 3 | IEC 61508-2 Table 2 (Type A HFT) | `hft_table_type_a` |
| 4 | IEC 61508-2 Table 3 (Type B HFT) | `hft_table_type_b` |
| 5 | IEC 61508-6 B.2.1 (1oo1 PFD formula) | `pfd_calculate_1oo1()` |
| 6 | IEC 61508-6 B.2.2 (1oo2 PFD formula) | `pfd_calculate_1oo2()` |
| 7 | IEC 61508-6 B.2.3 (2oo2 PFD formula) | `pfd_calculate_2oo2()` |
| 8 | IEC 61508-6 B.2.4 (2oo3 PFD formula) | `pfd_calculate_2oo3()` |
| 9 | IEC 61508-6 Annex D (CCF checklist) | `ccf_assessment_init()` |
| 10 | IEC 61508-2 Annex C (DC and SFF) | `diag_compute_dc()`, `diag_compute_sff()` |
| 11 | ISA-TR84.00.02 (PFD uncertainty) | `iec61508_uncertainty.c` |
| 12 | ISA-TR96.05.01 (Partial Stroke Testing) | `prooftest_partial_stroke_benefit()` |

## L5: Algorithms/Methods (Complete)
| # | Algorithm | Implementation |
|---|-----------|---------------|
| 1 | Discrete PFD_avg calculation | `pfd_calculate()` |
| 2 | Markov steady-state solver (Gaussian elimination) | `markov_solve_steady_state()` |
| 3 | CCF Beta estimation from checklist | `ccf_assessment_compute_beta()` |
| 4 | Proof test interval optimization (economic) | `prooftest_optimize_cost()` |
| 5 | Staggered proof test scheduling | `prooftest_stagger_interval()` |
| 6 | Fault tree probability computation (bottom-up) | `fta_compute_probability()` |
| 7 | Fussell-Vesely importance | `fta_compute_fussell_vesely()` |
| 8 | Birnbaum importance | `fta_compute_birnbaum()` |
| 9 | Monte Carlo PFD uncertainty | `mc_uncertainty_run()` |
| 10 | MGL (Multiple Greek Letter) CCF model | `ccf_mgl_multiple_failure_probability()` |
| 11 | Rate matrix assembly from transitions | `markov_build_rate_matrix()` |
| 12 | Proof test imperfect coverage adjustment | `pfd_calculate_with_imperfect_proof_test()` |
| 13 | Voting state evaluation | `voting_evaluate()` |
| 14 | SFF/DC calculation from failure rates | `sif_calculate_sff()`, `sif_calculate_dc()` |
| 15 | Confidence interval computation (CLT) | `mc_compute_confidence_interval()` |

## L6: Canonical Problems (Complete)
| # | Problem | Example |
|---|---------|---------|
| 1 | HP Separator Overpressure SIL Verification | `example_sil_verification.c` |
| 2 | Voting Architecture Trade-off Analysis | `example_voting_analysis.c` |
| 3 | Burner Management System Proof Test Optimization | `example_proof_test_optimization.c` |

## L7: Industrial Applications (Partial+)
| # | Application | Reference |
|---|------------|-----------|
| 1 | Process Industry SIS (overpressure protection) | `example_sil_verification.c` |
| 2 | Burner Management System (BMS) | `example_proof_test_optimization.c` |
| 3 | High-Pressure Separator (Oil & Gas) | BMS example with real cost data |

## L8: Advanced Topics (Partial+)
| # | Topic | Implementation |
|---|-------|---------------|
| 1 | Monte Carlo PFD Uncertainty Analysis | `iec61508_uncertainty.c` |
| 2 | Markov Model for Safety Integrity | `iec61508_markov.c` |
| 3 | Multiple Greek Letter CCF Model | `ccf_mgl_multiple_failure_probability()` |
| 4 | Fault Tree Importance Measures | `fta_compute_fussell_vesely()`, `fta_compute_birnbaum()` |
| 5 | Economic Proof Test Optimization | `prooftest_optimize_cost()` |

## L9: Research Frontiers (Partial)
| # | Topic | Status |
|---|-------|--------|
| 1 | Bayesian reliability updating with field data | Documented in coverage-report |
| 2 | Autonomous safety system reconfiguration | Documented, not implemented |
| 3 | AI-assisted CCF analysis | Documented, not implemented |
| 4 | Digital twin for SIS health monitoring | Documented, not implemented |
