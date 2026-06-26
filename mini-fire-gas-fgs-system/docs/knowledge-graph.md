# Knowledge Graph — mini-fire-gas-fgs-system

## L1: Definitions (Complete)
| # | Concept | C Implementation | Lean Definition |
|---|---------|-----------------|-----------------|
| 1 | FGS Detector Types (flame, heat, smoke, gas, acoustic) | `fgs_detector_type_t` enum | `inductive DetectorType` |
| 2 | Hazard Types (pool fire, jet fire, flash fire, BLEVE, toxic gas) | `fgs_hazard_type_t` enum | `inductive HazardType` |
| 3 | Detector Coverage Cone (FOV azimuth/elevation, range) | `fgs_coverage_cone_t` struct | — |
| 4 | Response Time Index (RTI model for heat detectors) | `fgs_heat_response_t.rti` | — |
| 5 | LEL (Lower Explosive Limit) conversion | `detector_gas_concentration_lel()` | — |
| 6 | Voting Architecture (MooN, geographic, coincidence, multi-criteria) | `fgs_voting_architecture_t` enum | `VotingConfig` structure |
| 7 | Alarm Priority (ISA 18.2 levels) | `fgs_alarm_priority_t` enum | `inductive AlarmPriority` |
| 8 | Suppression Agent Types (deluge, foam, CO2, clean agent) | `fgs_suppression_type_t` enum | — |
| 9 | Cause & Effect Matrix (deterministic safety logic) | `fgs_cause_effect_matrix_t` struct | — |
| 10 | Pasquill-Gifford Stability Classes (A-F) | `fgs_pasquill_stability_t` enum | — |
| 11 | Process Safety Time (PST) | `response_process_safety_time()` | — |
| 12 | t² Fire Growth Model | `response_fire_hrr()` | — |
| 13 | ALARP Risk Regions | `risk_alarp_assessment()` | `inALARPRegion` |
| 14 | SIL-to-RRF Mapping | `risk_sil_from_rrf()` | `pfdToSIL` |
| 15 | FGS Credit Factor (ISA TR84) | `risk_fgs_credit_factor()` | — |

## L2: Core Concepts (Complete)
| # | Concept | Implementation |
|---|---------|---------------|
| 1 | Fire Detection (flame, heat, smoke physics) | `fgs_detector.c` |
| 2 | Gas Detection (catalytic, IR, open-path, acoustic) | `fgs_detector.c` |
| 3 | Voting Logic for Fire & Gas | `fgs_voting.c` |
| 4 | Alarm Lifecycle (activation, ack, clear, reset, shelve) | `fgs_alarm.c` |
| 5 | Suppression System Design (NFPA 15/12/2001) | `fgs_suppression.c` |
| 6 | Deterministic Safety Logic (C&E matrix) | `fgs_cause_effect.c` |
| 7 | Detector Coverage Analysis | `fgs_coverage.c` |
| 8 | Gas Dispersion Modeling (Gaussian plume/puff) | `fgs_dispersion.c` |
| 9 | FGS Response Time Analysis | `fgs_response.c` |
| 10 | LOPA Risk Assessment with FGS | `fgs_risk.c` |

## L3: Engineering Structures (Complete)
| # | Structure | C Struct |
|---|-----------|----------|
| 1 | Detector State Machine | `fgs_detector_state_t` |
| 2 | Coverage Grid (2D probability map) | `fgs_coverage_grid_t` |
| 3 | Voting Zone with Detector Array | `fgs_voting_zone_t` |
| 4 | C&E Logic Gate Graph (OR, AND, NOT, XOR, VOTE, TIMER) | `fgs_ce_gate_t` |
| 5 | Alarm State Machine (ISA 18.2) | `fgs_alarm_state_t` |
| 6 | Suppression Activation Sequence | `fgs_suppression_state_t` |
| 7 | Atmospheric Dispersion Parameters | `fgs_atmosphere_t` |
| 8 | Fire Scenario Definition | `fgs_fire_scenario_t` |
| 9 | FGS System Architecture (conventional, addressable, PLC, distributed) | `fgs_architecture_t` |
| 10 | Event Tree Node Structure | `fgs_event_tree_node_t` |

## L4: Engineering Laws/Standards (Complete)
| # | Law/Standard | Code Reference |
|---|-------------|---------------|
| 1 | NFPA 72:2022 Detector Spacing | `detector_calculate_coverage_area()` |
| 2 | NFPA 15:2022 Water Spray Density | `suppression_calculate_water_demand()` |
| 3 | NFPA 12:2022 CO2 Total Flooding | `suppression_calculate_co2_quantity()` |
| 4 | NFPA 2001:2022 Clean Agent Cup Burner | `suppression_calculate_clean_agent_mass()` |
| 5 | ISA 18.2:2016 Alarm Management | `alarm_is_flooding()` |
| 6 | ISA TR 84.00.07:2018 FGS Design | `fgs_system_evaluate_performance()` |
| 7 | IEC 61508-1 Table 2 (SIL-PFD) | `risk_sil_from_rrf()` |
| 8 | IEC 61511:2016 SIS for Process Industry | `risk_lopa_evaluate()` |
| 9 | UK HSE ALARP Framework | `risk_alarp_assessment()` |
| 10 | Pasquill-Gifford Dispersion Parameters | `dispersion_pasquill_sigma_y/z()` |

## L5: Algorithms/Methods (Complete)
| # | Algorithm | Implementation |
|---|-----------|---------------|
| 1 | RTI Heat Detector Response Time (Heskestad & Smith) | `detector_response_time_heat()` |
| 2 | Gaussian Plume Dispersion | `dispersion_gaussian_plume()` |
| 3 | Gaussian Puff Dispersion | `dispersion_gaussian_puff()` |
| 4 | Dense Gas Box Model (Cox & Carpenter) | `dispersion_dense_gas_box()` |
| 5 | Ceiling Jet Correlations (Alpert) | `response_ceiling_jet()` |
| 6 | Binomial Voting False Alarm Probability | `voting_compute_false_alarm_prob()` |
| 7 | Voting Configuration Optimization | `voting_optimize_configuration()` |
| 8 | Greedy Detector Placement Optimization | `coverage_optimize_placement()` |
| 9 | Combined Detection Probability (independent failures) | `coverage_grid_evaluate_all()` |
| 10 | Economic Proof Test Interval Optimization | `fgs_system_optimize_proof_test()` |

## L6: Canonical Problems (Complete)
| # | Problem | Example |
|---|---------|---------|
| 1 | Gas Leak Detection & Response | `example_gas_detection_response.c` |
| 2 | Pool Fire Suppression at Storage Tank | `example_fire_suppression.c` |
| 3 | FGS Coverage Analysis & Detector Placement | `example_fgs_coverage_analysis.c` |

## L7: Industrial Applications (Partial+)
| # | Application | Reference |
|---|------------|-----------|
| 1 | Offshore Platform FGS (gas detection + deluge) | `example_gas_detection_response.c` |
| 2 | Refinery Tank Farm FGS (fire + foam) | `example_fire_suppression.c` |
| 3 | Process Area Coverage Optimization | `example_fgs_coverage_analysis.c` |

## L8: Advanced Topics (Partial+)
| # | Topic | Implementation |
|---|-------|---------------|
| 1 | Gaussian Dispersion Modeling (Pasquill-Gifford) | `fgs_dispersion.c` |
| 2 | Dense Gas Transition (Richardson Criterion) | `dispersion_is_dense_gas()` |
| 3 | Multi-Criteria Detector Fusion | `voting_multi_criteria_confirm()` |
| 4 | Cost-Benefit Analysis for FGS | `risk_cost_benefit_analysis()` |
| 5 | Greedy Coverage Optimization | `coverage_optimize_placement()` |

## L9: Research Frontiers (Partial)
| # | Topic | Status |
|---|-------|--------|
| 1 | AI-based flame detection (video analytics) | Documented, not implemented |
| 2 | Bayesian sensor fusion for FGS | Documented, not implemented |
| 3 | Digital twin for FGS health monitoring | Documented, not implemented |
| 4 | Autonomous FGS reconfiguration | Documented, not implemented |
