# Knowledge Graph — mini-emergency-shutdown-esd-system

## L1: Definitions (Complete)

| # | Definition | Type | Standard |
|---|-----------|------|----------|
| 1 | ESD Shutdown Levels (L0-L3) | esd_shutdown_level_t | IEC 61511-1 |
| 2 | ESD Zone | esd_zone_t | API RP 14C |
| 3 | ESD System | esd_system_t | IEC 61511-1 |
| 4 | Sensor/Initiator | esd_sensor_t | IEC 61511-1 |
| 5 | Final Element | esd_final_element_t | IEC 61511-1 |
| 6 | Cause-Effect Pair | esd_cause_effect_pair_t | ISA-84.00.01 |
| 7 | Voting Architecture | esd_voting_architecture_t | IEC 61508-6 |
| 8 | SIL Level | esd_sil_level_t | IEC 61508-1 |
| 9 | PFDavg Parameters | esd_pfdavg_params_t | IEC 61508-6 |
| 10 | Trip Event Record | esd_trip_event_t | IEC 61511-1 |
| 11 | Bypass Entry | esd_bypass_entry_t | IEC 61511-1 |
| 12 | SRS Entry | esd_srs_entry_t | IEC 61511-1 |
| 13 | Shutdown Sequence | esd_shutdown_sequence_t | IEC 61131-3 |
| 14 | PST Configuration | esd_pst_config_t | ISA-TR96.05.01 |
| 15 | Diagnostic Result | esd_diagnostic_result_t | IEC 61508-2 |
| 16 | Lifecycle Phase | esd_lifecycle_phase_t | IEC 61511-1 |
| 17 | Reset Mode | esd_reset_mode_t | IEC 61511-1 |
| 18 | Risk Graph Parameters | esd_risk_graph_*_t | IEC 61511-3 |

## L2: Core Concepts (Complete)

| # | Concept | Implementation |
|---|---------|---------------|
| 1 | De-Energize To Trip (DETT) | esd_de_energize_element() |
| 2 | Cause-Effect Matrix | esd_evaluate_ce_pair() |
| 3 | M-out-of-N Voting | esd_voting_moon_evaluate() |
| 4 | Shutdown Hierarchy (L0-L3) | esd_determinant_trip_level() |
| 5 | Zone-Based Shutdown | esd_execute_zone_shutdown() |
| 6 | Global Emergency Shutdown | esd_global_emergency_shutdown() |
| 7 | Manual ESD Pushbutton (1oo2) | esd_manual_esd_evaluate() |
| 8 | Fire & Gas Interface | esd_fgs_evaluate() |
| 9 | Bypass Management | esd_bypass_register() |
| 10 | Reset After Trip | esd_zone_reset() |
| 11 | Trip Delay (nuisance prevention) | esd_evaluate_ce_pair() |
| 12 | Safety Lifecycle Compliance | esd_lifecycle_compliance_score() |
| 13 | LOPA Risk Assessment | esd_lopa_analyse() |
| 14 | Risk Graph SIL Determination | esd_risk_graph_sil() |
| 15 | SRS Completeness Verification | esd_srs_verify_completeness() |

## L3: Engineering Structures (Complete)

| # | Structure | Implementation |
|---|-----------|---------------|
| 1 | ESD Zone descriptor | esd_zone_t |
| 2 | ESD System (top-level manager) | esd_system_t |
| 3 | C&E matrix as array of pairs | ce_pairs[] in zone |
| 4 | Voting group abstraction | voting_group_ids[] |
| 5 | Bypass registry with expiry | bypasses[] |
| 6 | Shutdown sequence DES | esd_shutdown_sequence_t |
| 7 | Reset state machine | esd_reset_manager_t |
| 8 | Diagnostic history for trending | esd_diagnostic_history_t |
| 9 | Trip event log | esd_trip_event_t |
| 10 | Safety lifecycle phase tracking | esd_lifecycle_phase_t |
| 11 | C&E matrix completeness validator | esd_ce_completeness_check() |
| 12 | C&E conflict detector | esd_ce_conflict_detect() |

## L4: Engineering Laws / Standards (Complete)

| # | Theorem / Law | C Implementation | Lean Theorem |
|---|---------------|-----------------|--------------|
| 1 | PFDavg 1oo1 = lambda_du * TI / 2 | esd_pfdavg_1oo1() | classifySIL |
| 2 | PFDavg 1oo2 with CCF | esd_pfdavg_1oo2() | -- |
| 3 | PFDavg 2oo2 = lambda_du * TI | esd_pfdavg_2oo2() | -- |
| 4 | PFDavg 2oo3 with CCF | esd_pfdavg_2oo3() | -- |
| 5 | PFDavg 2oo4 with CCF | esd_pfdavg_2oo4() | -- |
| 6 | PFDavg 1oo2D (diagnostics) | esd_pfdavg_1oo2d() | -- |
| 7 | SFF = (lambda_s + lambda_dd) / total | esd_sff_compute() | -- |
| 8 | Architectural Constraints | esd_architectural_constraint_check() | hft_nonnegative |
| 9 | PFDavg_SIF = sum of 3 subsystems | esd_sif_pfdavg_total() | -- |
| 10 | DETT idempotence | esd_de_energize_element() | dett_idempotent |
| 11 | Voting sufficiency (m >= MooN) | esd_voting_moon_evaluate() | voting_trip_sufficient |
| 12 | Shutdown level priority | esd_determinant_trip_level() | worstLevel_absorbs_level0 |
| 13 | HFT = N - M | esd_voting_hft() | hft_oneoo1_zero |
| 14 | Bypass expiration | esd_bypass_expired() | bypass_ineffective_when_expired |
| 15 | Max TI = 2 * PFDavg / lambda_du | esd_max_proof_test_interval() | -- |

## L5: Algorithms / Methods (Complete)

| # | Algorithm | Function | Complexity |
|---|-----------|----------|------------|
| 1 | PFDavg 1oo1 | esd_pfdavg_1oo1() | O(1) |
| 2 | PFDavg 1oo2 with CCF | esd_pfdavg_1oo2() | O(1) |
| 3 | PFDavg 2oo3 with CCF | esd_pfdavg_2oo3() | O(1) |
| 4 | PFDavg 2oo4 with CCF | esd_pfdavg_2oo4() | O(1) |
| 5 | PFDavg 1oo2D | esd_pfdavg_1oo2d() | O(1) |
| 6 | Complete SIL Verification | esd_sil_verify() | O(1) |
| 7 | Spurious Trip Rate | esd_str_compute() | O(1) |
| 8 | MooN Voting Evaluation | esd_voting_moon_evaluate() | O(n) |
| 9 | C&E Matrix Scan | esd_evaluate_zone() | O(n*m) |
| 10 | C&E Conflict Detection | esd_ce_conflict_detect() | O(n^2) |
| 11 | C&E Completeness Check | esd_ce_completeness_check() | O(n*m) |
| 12 | PST Execution | esd_pst_execute() | O(1) |
| 13 | PST Coverage Estimation | esd_pst_coverage_estimate() | O(1) |
| 14 | CUSUM Change Detection | esd_cusum_detect() | O(1)/sample |
| 15 | Frozen Signal Detection | esd_detect_frozen_signal() | O(n) |
| 16 | Sensor Drift Estimation | esd_detect_drift() | O(n) |
| 17 | Remaining Useful Life | esd_remaining_useful_life() | O(1) |
| 18 | Bayesian Fault Update | esd_bayesian_fault_update() | O(1) |
| 19 | Diagnostic Coverage | esd_diagnostic_coverage() | O(1) |
| 20 | LOPA Analysis | esd_lopa_analyse() | O(n) |
| 21 | Risk Graph -> SIL | esd_risk_graph_sil() | O(1) |
| 22 | Optimal Trip Delay | esd_optimal_trip_delay() | O(1) |
| 23 | Lifecycle Cost Estimate | esd_lifecycle_cost_estimate() | O(1) |
| 24 | PFDavg with PTC | esd_pfdavg_with_ptc() | O(1) |

## L6: Canonical Problems (Complete)

| # | Problem | Example/Location |
|---|---------|-----------------|
| 1 | Separator High-Pressure ESD | examples/example_esd_zone_shutdown.c |
| 2 | C&E Matrix Design & Validation | examples/example_cause_effect_matrix.c |
| 3 | PST Analysis & SIL Verification | examples/example_partial_stroke_test.c |
| 4 | Global ESD via Pushbutton/F&G | test_global_emergency_shutdown |
| 5 | Post-Trip Reset Workflow | test_zone_reset |
| 6 | Bypass Lifecycle Management | test_bypass_management |
| 7 | Optimal Trip Delay Trade-off | test_optimal_trip_delay |
| 8 | SIL Verification for SIF | test_sil_verification |

## L7: Industrial Applications (Complete)

| # | Application | Coverage |
|---|------------|----------|
| 1 | Offshore Oil & Gas ESD | API RP 14C, NORSOK S-001 zone model |
| 2 | Gas Compression Train | example_cause_effect_matrix.c |
| 3 | Production Separator | example_esd_zone_shutdown.c |
| 4 | Fire & Gas Detection Integration | FGS interface in esd_safety.h/c |
| 5 | HIPPS Valve Management | ESD_ELEMENT_HIPPS_VALVE type |
| 6 | IEC 61511 SIS Lifecycle | Full lifecycle in esd_lifecycle.h/c |
| 7 | ISA-84 SIS Applications | C&E matrix per ISA-84 Annex F |

## L8: Advanced Topics (Complete)

| # | Topic | Implementation |
|---|-------|---------------|
| 1 | Bayesian Fault Diagnosis | esd_bayesian_fault_update() |
| 2 | CUSUM Change Detection | esd_cusum_detect() |
| 3 | Remaining Useful Life (RUL) | esd_remaining_useful_life() |
| 4 | PST Coverage Modeling | esd_pst_coverage_estimate() |
| 5 | Optimal Trip Delay | esd_optimal_trip_delay() |
| 6 | Markov Reliability (documented) | PFDavg derivations |

## L9: Industry Frontiers (Partial)

| # | Topic | Status |
|---|-------|--------|
| 1 | Digital Twin for ESD | Documented |
| 2 | Autonomous Safety L4 | Documented |
| 3 | IT/OT Convergence | Documented |
| 4 | Industrial 5G for ESD | Documented |
