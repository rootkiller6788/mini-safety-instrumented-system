# BMS Burner Management System — Knowledge Graph (L1-L9)

## L1: Definitions — Complete ✅

| # | Concept | C Implementation | Standard Reference |
|---|---------|-----------------|-------------------|
| 1 | Burner Management System (BMS) | `bms_context_t` in bms_core.h | NFPA 85 §3.3 |
| 2 | Flame signal (µA) | `bms_flame_signal_ua` typedef | Honeywell C7027 |
| 3 | Purge air flow ratio | `bms_purge_flow_ratio` typedef | NFPA 85 §4.6.1 |
| 4 | Fuel pressure range (inWC) | `bms_fuel_pressure_t` struct | NFPA 85 §4.6.2 |
| 5 | Combustion air parameters | `bms_combustion_air_t` struct | NFPA 85 §4.6.3 |
| 6 | Burner descriptor | `bms_burner_t` struct | NFPA 85 |
| 7 | Flame detector types | `flame_detector_type_t` enum | Fireye / Honeywell |
| 8 | SIL level | `bms_sil_level_t` enum | IEC 61508-1 Table 2 |
| 9 | Safety Instrumented Function (SIF) | `bms_sif_t` struct | IEC 61511-1 §3.2.68 |
| 10 | Hardware Fault Tolerance (HFT) | `bms_voting_architecture_t` enum | IEC 61508-2 Table 3 |
| 11 | Proof Test Interval (TI) | Field in `bms_sif_t` | IEC 61511-1 §11.9 |
| 12 | PFDavg | `pf_avg` field in `bms_sif_reliability_t` | IEC 61508-4 §3.6.19 |
| 13 | Risk Reduction Factor (RRF) | `bms_calculate_rrf()` | IEC 61511-1 §3.2.57 |
| 14 | Safe Failure Fraction (SFF) | `bms_calculate_sff()` | IEC 61508-2 §7.4.3 |
| 15 | Diagnostic Coverage (DC) | `bms_calculate_diagnostic_coverage()` | IEC 61508-2 Annex C |
| 16 | Lockout codes | `bms_lockout_code_t` enum | NFPA 85 §5.6 |
| 17 | Trial For Ignition (TFI) | `tfi_timer_seconds` in `bms_context_t` | NFPA 85 §5.4.3.1 |
| 18 | Master Fuel Trip (MFT) | `bms_execute_master_fuel_trip()` | NFPA 85 §5.6 |
| 19 | De-Energise To Trip (DETT) | Philosophy in safety shutdown | NFPA 85 §5.6.2 |

## L2: Core Concepts — Complete ✅

| # | Concept | Implementation | Notes |
|---|---------|---------------|-------|
| 1 | Flame discrimination (hysteresis) | `bms_flame_discriminate()` | Two-threshold method |
| 2 | Flame failure response | `bms_check_flame_failure()` | ≤100ms response required |
| 3 | Start permissive chain | `bms_check_start_permissives()` | 8-point checklist NFPA 85 §4.6.1 |
| 4 | Run permissive monitoring | `bms_check_run_permissives()` | 7-point continuous check |
| 5 | Pre-purge concept | `BMS_STATE_PREPURGE` | 4 air volume changes |
| 6 | Post-purge concept | `BMS_STATE_POSTPURGE` | After normal shutdown |
| 7 | Hot restart | `bms_hot_restart_permitted()` | Skip prepurge criteria |
| 8 | Double-block-and-bleed | `bms_dbv_state_check()` | NFPA 85 §4.6.4 |
| 9 | Safe state determination | `bms_verify_safe_state()` | All valves closed, no flame |
| 10 | Emergency shutdown (ESD) | `bms_emergency_shutdown()` | Fastest path to safe state |
| 11 | Manual reset philosophy | `bms_manual_reset()` | Deliberate operator action required |
| 12 | Bump-less fuel transfer | `bms_fuel_transfer_step()` | Dual-fuel overlap strategy |
| 13 | Flame flicker analysis | `bms_flicker_band_energy()` | RMS in frequency band |
| 14 | Flame quality assessment | `bms_flame_quality_index()` | Multi-attribute index |
| 15 | Safety Availability | `bms_safety_availability()` | SA = 1 − PFDavg |

## L3: Engineering Structures — Complete ✅

| # | Structure | Implementation | Notes |
|---|-----------|---------------|-------|
| 1 | BMS state machine (10 states) | `bms_state_t` enum + `bms_startup_sequence_step()` | DES supervisor |
| 2 | Timed transition guards | Purge timer, TFI timer, valve delays | Hybrid automaton |
| 3 | Voting architectures | `bms_voting_architecture_t` (1oo1, 1oo2, 2oo2, 2oo3, 1oo3) | IEC 61508-2 |
| 4 | Flame detector configuration | `bms_flame_detector_t` struct | Scanner configuration |
| 5 | Fuel skid configuration | `bms_fuel_skid_config_t` + `bms_fuel_skid_data_t` | API RP 556 |
| 6 | Diagnostic record structure | `bms_diagnostic_t` struct | Plausibility, range, rate checks |
| 7 | Trip record structure | `bms_trip_record_t` struct | Timestamped fault history |
| 8 | SIF reliability model | `bms_sif_reliability_t` struct | Multi-channel with CCF |
| 9 | Sequential function chart (SFC) pattern | `bms_startup_sequence_step()` case-by-case | IEC 61131-3 SFC |
| 10 | Purge duration calculation | `bms_calculate_purge_duration()` | Geometry + airflow |
| 11 | Step time remaining | `bms_step_time_remaining()` | HMI countdown display |
| 12 | Double-block-and-bleed state | `dbv_state_t` enum + checker | Mechanical integrity |

## L4: Engineering Laws / Standards — Complete ✅

| # | Law/Standard | Implementation | Reference |
|---|-------------|---------------|-----------|
| 1 | NFPA 85 Boiler Code | Entire BMS state machine, permissives | NFPA 85 (2019) |
| 2 | NFPA 86 Ovens & Furnaces | Burner sequence patterns | NFPA 86 (2019) |
| 3 | API RP 556 Gas Fired Heaters | Fuel skid functions | API RP 556 |
| 4 | IEC 61508-1 Table 2 (SIL band) | `bms_sil_from_pfdavg()` | Low-demand mode |
| 5 | IEC 61508-2 Table 3 (HFT + SFF) | `bms_max_sil_by_hft()` | Type A architectural constraints |
| 6 | IEC 61508-6 Eq. B.1 (1oo1 PFDavg) | `bms_pfdavg_1oo1()` | Simplified formula |
| 7 | IEC 61508-6 Eq. B.3+B.7 (1oo2 PFDavg) | `bms_pfdavg_1oo2()` | With CCF contribution |
| 8 | IEC 61508-6 Eq. B.4+B.7 (2oo3 PFDavg) | `bms_pfdavg_2oo3()` | TMR architecture |
| 9 | IEC 61508-7 Annex A (diagnostic techniques) | `bms_diagnostic_type_t` | Plausibility, range, rate, comparison |
| 10 | IEC 61511-1 §11.9 (proof testing) | `bms_partial_stroke_test()` | PST |
| 11 | ISA-TR84.00.02 (SIL verification) | `bms_verify_sif_compliance()` | Compliance check |
| 12 | De-energise-to-trip (DETT) | `bms_execute_master_fuel_trip()` | Fail-safe design |
| 13 | IEC 61508-2 §7.4.5.4 (partial stroke) | `bms_partial_stroke_test()` | Valve diagnostics |
| 14 | NFPA 85 §4.6.1 (pre-ignition interlocks) | `bms_check_start_permissives()` | 8-point checklist |
| 15 | NFPA 85 §5.6.1 (manual reset) | `bms_manual_reset()` | Reset enforcement |

## L5: Algorithms / Methods — Complete ✅

| # | Algorithm | Implementation | Complexity |
|---|-----------|---------------|------------|
| 1 | Two-threshold hysteresis discrimination | `bms_flame_discriminate()` | O(1) |
| 2 | Flicker band energy (RMS estimator) | `bms_flicker_band_energy()` | O(n) |
| 3 | Valve proving (leak rate) | `bms_valve_proving_test()` | O(1) |
| 4 | PFDavg for all architectures | `bms_pfdavg_1oo1/1oo2/2oo2/2oo3()` | O(1) |
| 5 | PFSavg (spurious trip) | `bms_pfsavg_calculate()` | O(1) |
| 6 | PST improvement calculation | `bms_pst_improvement()` | O(1) |
| 7 | Safety lifecycle cost | `bms_safety_lifecycle_cost()` | O(1) |
| 8 | Required DC solver | `bms_required_diagnostic_coverage()` | O(1) |
| 9 | CCF beta from score | `bms_ccf_beta_from_score()` | O(1) |
| 10 | Lambda unit conversion | `bms_lambda_fit_to_per_hour()` etc. | O(1) |
| 11 | CUSUM change detection | `bms_cusum_change_detect()` | O(1) per sample |
| 12 | Frozen signal detection | `bms_detect_frozen_signal()` | O(n) |
| 13 | Sensor drift rate | `bms_sensor_drift_rate()` | O(1) |
| 14 | Redundancy plausibility check | `bms_redundancy_plausibility_check()` | O(1) |
| 15 | MTTR calculation | `bms_calculate_mttr()` | O(n) |
| 16 | Proof test coverage | `bms_proof_test_coverage()` | O(1) |
| 17 | Stuck-at digital fault detection | `bms_detect_stuck_at_digital()` | O(1) |
| 18 | Trip circuit health check | `bms_check_trip_circuit_health()` | O(1) |
| 19 | Orifice flow estimation | `bms_fuel_flow_estimate_orifice()` | O(1) |
| 20 | Wobbe Index compensation | `bms_wobbe_compensation()` | O(1) |
| 21 | Excess air calculation | `bms_excess_air_percent()` + O₂ method | O(1) |
| 22 | System PFDavg (series) | `bms_system_pfdavg_series()` | O(n) |
| 23 | Regulator droop | `bms_regulator_droop()` | O(1) |
| 24 | Filter change detection | `bms_filter_change_needed()` | O(1) |

## L6: Canonical Problems — Complete ✅

| # | Problem | Solution | Location |
|---|---------|----------|----------|
| 1 | Boiler cold-start light-off sequence | `bms_cold_start_blocking()` | src/bms_sequence.c + examples/example_burner_startup.c |
| 2 | Emergency shutdown response to low-water | `bms_emergency_shutdown()` + example | examples/example_emergency_shutdown.c |
| 3 | SIL determination for BMS SIF | Complete SIL verification workflow | examples/example_sil_calculation.c |
| 4 | Controlled normal shutdown | `bms_shutdown_sequence_step()` | src/bms_sequence.c |
| 5 | Hot restart after short flame-out | `bms_hot_restart_step()` | src/bms_sequence.c |
| 6 | Fuel gas skid tightness testing | `bms_fuel_skid_tightness_test()` | src/bms_fuel_skid.c |
| 7 | Flame safeguard through TFI | BMS_STATE_PILOT_PROVING logic | src/bms_sequence.c |
| 8 | Double-block-and-bleed fault detection | `bms_dbv_state_check()` | src/bms_fuel_skid.c |

## L7: Industrial Applications — Complete ✅ (7 identified)

| # | Application | Implementation | Domain |
|---|------------|---------------|--------|
| 1 | API RP 556 fuel gas skid | `bms_fuel_skid_config_t` + all fuel functions | Oil & Gas (API, ISO) |
| 2 | EPA GHG emissions tracking | `bms_co2_emissions_estimate()` | Environmental compliance |
| 3 | Orifice plate flow metering (AGA No. 3) | `bms_fuel_flow_estimate_orifice()` | Custody transfer |
| 4 | Wobbe Index fuel quality compensation | `bms_wobbe_index()` + compensation | Gas turbine / refinery |
| 5 | Boiler LWCO (steam drum protection) | ESD example scenario | Power generation |
| 6 | Combustion efficiency (excess air) | `bms_excess_air_percent()` + O₂ method | Energy optimisation |
| 7 | Proof test management (IEC 61511) | Full proof test record + PST | Maintenance planning |
| 8 | Gas turbine fuel skid (API RP 556) | Temperature-compensated flow | Power generation |

## L8: Advanced Topics — Complete ✅ (4 implemented)

| # | Topic | Implementation | Relevance |
|---|-------|---------------|-----------|
| 1 | Bayesian reliability updating | `bms_bayesian_fault_update()` | Dynamic SIL verification |
| 2 | Markov steady-state reliability | `bms_markov_steady_state_failure()` | 2-state CTMC model |
| 3 | Fuzzy flame quality index | `bms_flame_quality_index()` | Multi-attribute fusion |
| 4 | CUSUM degradation detection | `bms_cusum_change_detect()` | Early warning |
| 5 | Lyapunov-based stability analysis | Documented (see course-tree.md) | Safety boundary estimation |
| 6 | Agent-based maintenance scheduling | Documented (see course-tree.md) | Predictive maintenance |

## L9: Research Frontiers — Partial (documented)

| # | Topic | Status | Notes |
|---|-------|--------|-------|
| 1 | Digital twin for BMS safety | Documented | Real-time SIL monitoring from operating data |
| 2 | IT/OT convergence in burner safety | Documented | OPC UA + MQTT for cloud-based proof test tracking |
| 3 | Autonomous burner optimisation | Documented | Reinforcement learning for combustion efficiency |
| 4 | Industrial 5G for remote BMS monitoring | Documented | Low-latency wireless safety telemetry |
| 5 | Zero-trust BMS cybersecurity | Documented | IEC 62443 applied to burner safety loops |
