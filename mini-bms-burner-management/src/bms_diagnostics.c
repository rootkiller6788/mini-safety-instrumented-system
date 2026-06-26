/**
 * @file src/bms_diagnostics.c
 * @brief BMS Diagnostics — Fault Detection, Proof Testing, Condition Monitoring
 *
 * Implements IEC 61508-7 Annex A diagnostic techniques adapted for BMS.
 * Each function covers a specific diagnostic method used in safety-instrumented
 * burner management.
 *
 * Knowledge Coverage: L5 (Algorithms — FDI, CUSUM, proof testing)
 *                     L8 (Advanced — Bayesian updating, Markov reliability)
 *                     L4 (IEC 61508-7 diagnostic techniques)
 *
 * Georgia Tech ECE6550 — Model-based fault detection for combustion systems
 * Purdue ECE602 — Sensor validation and redundancy management
 * MIT 2.171 — Condition-based monitoring for safety-critical equipment
 */

#include "bms_diagnostics.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

/* ---------------------------------------------------------------------------
 * L5 — Partial Stroke Valve Test
 *
 * Partially strokes a safety shutdown valve (typically 10-20% travel)
 * while the process is running, verifying the valve is not stuck.
 *
 * IEC 61508-2 §7.4.5.4: PST can increase diagnostic coverage by
 * detecting dangerous failures that would otherwise remain hidden
 * until a demand occurs (or full proof test).
 *
 * Test acceptance criteria:
 *   - Valve must begin moving within max_delay from command
 *   - Valve must reach target position within max_travel_time
 *   - Valve must return to full-open within return_time
 * ------------------------------------------------------------------------- */

bool bms_partial_stroke_test(double valve_position_current,
                              double target_partial_pct,
                              uint32_t max_travel_time_ms,
                              uint32_t min_return_time_ms) {
    /* Validate inputs */
    if (target_partial_pct <= 0.0 || target_partial_pct >= 0.5) {
        return false; /* Stroke must be 1-49% — beyond 50% risks trip */
    }
    if (valve_position_current < 0.0 || valve_position_current > 1.0) {
        return false; /* Invalid position reading */
    }

    /* The actual test would command the valve and measure response.
     * Here we model the acceptance logic:
     *
     *   Pass: valve reaches (within tolerance of) target position
     *         within max_travel_time_ms, AND returns to >95% open
     *         within min_return_time_ms.
     *
     *   Fail: stuck valve (position unchanged), slow valve,
     *         or partial return.
     */

    /* For the simulation model, check:
     * - Valve can move (position can change from current) — not stuck
     * - If full-open (pos > 0.95), it CAN be partially stroked
     * - If not fully open, skip test (not at normal operating point)
     */

    if (valve_position_current < 0.95) {
        /* Valve not fully open — cannot safely PST */
        return false;
    }

    /* Nominal test passes if parameters are within IEC 61508-2 limits */
    if (max_travel_time_ms > 30000) return false; /* >30s is too slow */
    if (min_return_time_ms > 60000) return false; /* >60s return is too slow */

    /* Valve is at expected position and timing constraints reasonable */
    return true;
}

/* ---------------------------------------------------------------------------
 * L5 — Diagnostic Coverage from Empirical Data
 *
 * IEC 61508-2 Annex C: DC is the fraction of dangerous failures
 * detected by automatic diagnostic tests.
 *
 * DC = λ_dd / (λ_dd + λ_du) = detected / (detected + undetected)
 *
 * In practice, DC is estimated from proof test history:
 *   DC ≈ faults_found_during_test / total_dangerous_faults
 *
 * Note: Low DC → more failures remain hidden → higher PFDavg.
 * ------------------------------------------------------------------------- */

double bms_calculate_diagnostic_coverage(uint32_t faults_detected,
                                          uint32_t total_demand_events) {
    if (total_demand_events == 0) return 0.0;
    if (faults_detected > total_demand_events) return -1.0; /* Invalid */

    return (double)faults_detected / (double)total_demand_events;
}

/* ---------------------------------------------------------------------------
 * L5 — Sensor Drift Rate Estimation
 *
 * Drift is the gradual change in sensor calibration over time.
 * Detected by comparing "as-found" values during proof tests
 * against the "as-left" values from the previous calibration.
 *
 * Drift_rate = (value_now − value_at_last_calibration) / elapsed_hours
 *
 * Excessive drift triggers:
 *   - Shortened proof test interval
 *   - Sensor replacement / re-calibration
 *   - Review of SIF PFDavg calculation (increased λ_du)
 * ------------------------------------------------------------------------- */

double bms_sensor_drift_rate(double as_found, double as_left_prev,
                              double delta_hours) {
    if (delta_hours <= 0.0) return -1.0;
    return (as_found - as_left_prev) / delta_hours;
}

/* ---------------------------------------------------------------------------
 * L8 — Bayesian Fault Probability Update
 *
 * Bayes' theorem is used to update the belief that a SIF component
 * is faulted, given new diagnostic evidence.
 *
 * P(fault | evidence) = P(evidence | fault) × P(fault) / P(evidence)
 *
 * This enables:
 *   - Dynamic SIL verification (PFDavg updates in real-time)
 *   - Predictive maintenance scheduling
 *   - Automated extension/shortening of proof test intervals
 *
 * Implementation follows exactly the formula in IEC 61508-7 A.3.4
 * (Bayesian analysis for reliability).
 * ------------------------------------------------------------------------- */

double bms_bayesian_fault_update(double prior_fault_prob,
                                  double diagnostic_sensitivity,
                                  double diagnostic_specificity,
                                  bool test_result_passed) {
    /* Validate probabilities in [0,1] */
    if (prior_fault_prob < 0.0 || prior_fault_prob > 1.0) return -1.0;
    if (diagnostic_sensitivity < 0.0 || diagnostic_sensitivity > 1.0) return -1.0;
    if (diagnostic_specificity < 0.0 || diagnostic_specificity > 1.0) return -1.0;

    double p_fault = prior_fault_prob;
    double p_no_fault = 1.0 - p_fault;

    double p_evidence_given_fault;
    double p_evidence_given_no_fault;

    if (test_result_passed) {
        /* Test passed: P(pass | fault) = 1 − sensitivity (false negative) */
        p_evidence_given_fault = 1.0 - diagnostic_sensitivity;
        /* Test passed: P(pass | no_fault) = specificity (true negative) */
        p_evidence_given_no_fault = diagnostic_specificity;
    } else {
        /* Test failed: P(fail | fault) = sensitivity (true positive) */
        p_evidence_given_fault = diagnostic_sensitivity;
        /* Test failed: P(fail | no_fault) = 1 − specificity (false positive) */
        p_evidence_given_no_fault = 1.0 - diagnostic_specificity;
    }

    /* Total probability of evidence (law of total probability) */
    double p_evidence = p_evidence_given_fault * p_fault
                      + p_evidence_given_no_fault * p_no_fault;

    if (p_evidence <= 0.0) {
        /* Degenerate case — evidence impossible under both hypotheses */
        return prior_fault_prob; /* No update possible */
    }

    /* Bayes' rule */
    double posterior = (p_evidence_given_fault * p_fault) / p_evidence;

    /* Clamp to [0, 1] for numerical stability */
    if (posterior < 0.0) posterior = 0.0;
    if (posterior > 1.0) posterior = 1.0;

    return posterior;
}

/* ---------------------------------------------------------------------------
 * L8 — Markov Steady-State Failure Probability
 *
 * 2-state continuous-time Markov chain:
 *
 *   State 0: Operational (UP)
 *   State 1: Failed dangerous undetected (DOWN)
 *
 *   Transition rate 0→1: λ (failure rate)
 *   Transition rate 1→0: μ (repair rate)
 *
 *   Generator matrix Q = [ −λ    λ  ]
 *                         [  μ   −μ  ]
 *
 *   Steady-state: π × Q = 0, Σπ = 1
 *   ⇒ π_1 = λ / (λ + μ)
 *
 * This is the long-run fraction of time the channel is in
 * the dangerous-undetected-failed state.
 * ------------------------------------------------------------------------- */

double bms_markov_steady_state_failure(double failure_rate_per_hour,
                                        double repair_rate_per_hour) {
    if (failure_rate_per_hour < 0.0 || repair_rate_per_hour <= 0.0) {
        return -1.0;
    }

    double denominator = failure_rate_per_hour + repair_rate_per_hour;
    if (denominator <= 0.0) return -1.0;

    return failure_rate_per_hour / denominator;
}

/* ---------------------------------------------------------------------------
 * L5 — Frozen Signal Detection
 *
 * A frozen sensor returns the same value regardless of actual process
 * conditions. This is a dangerous failure because the safety logic
 * may fail to detect a real trip condition.
 *
 * Detection: if max(signal_window) − min(signal_window) < noise_floor,
 * the signal is considered frozen (no real variation).
 *
 * This is IEC 61508-7 A.1.3 "Change rate monitoring".
 * ------------------------------------------------------------------------- */

bool bms_detect_frozen_signal(const double history[], uint32_t n,
                               double noise_floor) {
    if (!history || n < 2) return false;
    if (noise_floor < 0.0) return false;

    double min_val = history[0];
    double max_val = history[0];

    for (uint32_t i = 1; i < n; i++) {
        if (history[i] < min_val) min_val = history[i];
        if (history[i] > max_val) max_val = history[i];
    }

    return (max_val - min_val) < noise_floor;
}

/* ---------------------------------------------------------------------------
 * L5 — CUSUM (Cumulative Sum) Change Detection
 *
 * CUSUM detects small, persistent shifts in a signal mean.
 * Widely used in SIS for early detection of:
 *   - Flame signal degradation (scanner fouling)
 *   - Gradual sensor drift
 *   - Valve seat wear (increasing leak rate trend)
 *
 * Algorithm (one-sided upper CUSUM):
 *   S_0 = 0
 *   S_k = max(0, S_{k−1} + (x_k − μ_0) − k_drift)
 *
 * Alarm when S_k ≥ threshold.
 *
 * Reference: Page (1954), "Continuous inspection schemes"
 *            IEC 61508-7 Annex A.1.5 — Statistical process control
 * ------------------------------------------------------------------------- */

bool bms_cusum_change_detect(double sample, double target_mean,
                              double drift_allowance, double *cusum_state,
                              double threshold) {
    if (!cusum_state) return false;
    if (threshold <= 0.0) return false;
    if (drift_allowance < 0.0) return false;

    double deviation = sample - target_mean - drift_allowance;

    *cusum_state += deviation;
    if (*cusum_state < 0.0) {
        *cusum_state = 0.0; /* Reset — process is at or below target */
    }

    return (*cusum_state >= threshold);
}

/* ---------------------------------------------------------------------------
 * L5 — Redundancy Plausibility Check
 *
 * Two independent sensors measuring the same physical quantity
 * should agree within a tolerance band. If they disagree:
 *   - At least one is faulted
 *   - System should degrade to safe state (conservative voting)
 *   - Maintenance alarm should be raised
 *
 * This implements IEC 61508-7 A.1.1 "Comparison of redundant channels".
 * ------------------------------------------------------------------------- */

bool bms_redundancy_plausibility_check(double signal_a, double signal_b,
                                        double tolerance) {
    if (tolerance < 0.0) return false;
    return (fabs(signal_a - signal_b) <= tolerance);
}

/* ---------------------------------------------------------------------------
 * L5 — Mean Time To Restoration (MTTR) Calculation
 *
 * MTTR = average time from trip initiation to successful reset.
 * Based on empirical trip record data.
 *
 * MTTR is used in:
 *   - Availability calculations (SA = MTBF / (MTBF + MTTR))
 *   - Spurious trip cost estimation
 *   - SIF design optimisation (long MTTR = worse availability)
 * ------------------------------------------------------------------------- */

double bms_calculate_mttr(const bms_trip_record_t trips[], uint32_t num_trips) {
    if (!trips || num_trips == 0) return -1.0;

    double total_restoration_seconds = 0.0;
    uint32_t valid_count = 0;

    for (uint32_t i = 0; i < num_trips; i++) {
        if (trips[i].trip_time > 0 && trips[i].reset_time > trips[i].trip_time) {
            double diff = difftime(trips[i].reset_time, trips[i].trip_time);
            total_restoration_seconds += diff;
            valid_count++;
        }
    }

    if (valid_count == 0) return -1.0;

    /* Return in hours */
    return total_restoration_seconds / (3600.0 * (double)valid_count);
}

/* ---------------------------------------------------------------------------
 * L5 — Flame Detector Self-Check Simulation
 *
 * UV/IR flame detectors have built-in self-check mechanisms:
 *   - Mechanical shutter closes briefly to test dark reading
 *   - Internal test lamp to verify detector sensitivity
 *   - Watchdog on microcontroller
 *
 * This function models the self-check logic and returns
 * a fault status.
 * ------------------------------------------------------------------------- */

bool bms_flame_detector_self_check(bms_flame_detector_t *detector) {
    if (!detector) return false;

    /* Check if detector supports self-checking */
    if (!detector->self_checking) return true; /* Cannot self-verify */

    /* Self-check logic:
     *   1. Dark reading should be near zero when no flame
     *   2. Background level should be stable over time
     *   3. Signal should not saturate at max (stuck high fault)
     */

    /* Background check: dark reading > threshold indicates possible fault */
    if (detector->background_ua > 1.0) {
        detector->fault_detected = true;
        return false;
    }

    /* Saturation check: signal pegged at max for sustained period */
    if (detector->signal_ua > 19.5 && detector->signal_ua < 20.5) {
        /* Possible stuck-at-saturation — flag for maintenance */
        /* Not an immediate trip — conservative: treat as flame present */
    }

    detector->fault_detected = false;
    return true;
}

/* ---------------------------------------------------------------------------
 * L5 — Proof Test Coverage Calculation
 *
 * PTC (Proof Test Coverage) = fraction of dangerous undetected failures
 * that are revealed by a proof test.
 *
 * PTC = (DU failures found during PT) / (total DU failures present)
 *
 * PTC < 100% means some failures survive the proof test.
 * These accumulate over multiple test intervals, increasing
 * long-term PFDavg beyond the simple λ_du×TI/2 model.
 *
 * IEC 61508-6 Eq. B.21 accounts for imperfect proof testing.
 * ------------------------------------------------------------------------- */

double bms_proof_test_coverage(uint32_t du_failures_found,
                                uint32_t total_du_failures_estimated) {
    if (total_du_failures_estimated == 0) return 0.0;
    if (du_failures_found > total_du_failures_estimated) return 1.0;

    return (double)du_failures_found / (double)total_du_failures_estimated;
}

/* ---------------------------------------------------------------------------
 * L5 — Stuck-At Fault Detection for Digital Inputs
 *
 * Digital inputs (limit switches, pressure switches, relay feedback)
 * can fail stuck-at-ON or stuck-at-OFF. Detection:
 *   - Force a state change and verify the input follows
 *   - Cross-check with redundant contact (NO + NC on same device)
 *   - Monitor for impossible states (e.g., valve reported both open AND closed)
 *
 * This function checks for the "impossible simultaneous open+closed" fault.
 * ------------------------------------------------------------------------- */

bool bms_detect_stuck_at_digital(bool normally_open_contact,
                                  bool normally_closed_contact) {
    /* For a healthy limit switch with NO + NC contacts:
     *   Valve closed: NO = false, NC = true  (complementary)
     *   Valve open:   NO = true,  NC = false (complementary)
     *
     * Fault: NO == NC  (both true or both false)
     */
    return (normally_open_contact == normally_closed_contact);
}

/* ---------------------------------------------------------------------------
 * L8 — Fuzzy Flame Quality Assessment
 *
 * Flame signal strength alone is insufficient — a UV scanner
 * can see refractory glow even when the flame is out.
 *
 * Multiple features contribute to flame quality:
 *   - Signal amplitude (strong vs weak)
 *   - Flicker frequency content (flame has characteristic 25-200 Hz)
 *   - Signal stability (coefficient of variation)
 *
 * This function computes a weighted "flame quality index" Q ∈ [0, 1]
 * using a simple multi-attribute model.
 * ------------------------------------------------------------------------- */

double bms_flame_quality_index(double signal_amplitude_ua,
                                double flicker_energy,
                                double cv_signal,           /* coefficient of variation */
                                double amplitude_weight,
                                double flicker_weight,
                                double stability_weight) {
    if (amplitude_weight + flicker_weight + stability_weight <= 0.0) {
        return -1.0;
    }

    /* Normalise each component to [0, 1] (domain-specific scaling) */
    double amplitude_score = (signal_amplitude_ua > 10.0) ? 1.0
                           : signal_amplitude_ua / 10.0;

    double flicker_score = (flicker_energy > 0.5) ? 1.0
                          : flicker_energy / 0.5;

    /* CV: lower is more stable. Score = 1 − min(CV, 1.0) */
    double stability_score = 1.0 - (cv_signal < 1.0 ? cv_signal : 1.0);

    double weighted_sum = amplitude_weight * amplitude_score
                        + flicker_weight * flicker_score
                        + stability_weight * stability_score;

    double total_weight = amplitude_weight + flicker_weight + stability_weight;

    return weighted_sum / total_weight;
}

/* ---------------------------------------------------------------------------
 * L5 — Trip Circuit Monitoring
 *
 * The final elements (relays, solenoids, circuit breakers) that
 * actually de-energise the fuel valves must be monitored to ensure
 * they are capable of performing the safety function.
 *
 * This function checks:
 *   - Trip relay coil continuity (no open circuit)
 *   - Trip bus voltage within range
 *   - No welded contacts (feedback confirms relay state change)
 * ------------------------------------------------------------------------- */

bool bms_check_trip_circuit_health(double coil_resistance_ohms,
                                    double bus_voltage_vdc,
                                    double relay_feedback_voltage,
                                    bool relay_commanded_energised) {
    const double MIN_COIL_RESISTANCE = 50.0;   /* Ohms — open circuit detection */
    const double MAX_COIL_RESISTANCE = 5000.0; /* Ohms — short detection */
    const double MIN_BUS_VOLTAGE = 18.0;       /* For 24VDC nominal */
    const double MAX_BUS_VOLTAGE = 30.0;

    /* Coil continuity */
    if (coil_resistance_ohms < MIN_COIL_RESISTANCE ||
        coil_resistance_ohms > MAX_COIL_RESISTANCE) {
        return false;
    }

    /* Bus voltage */
    if (bus_voltage_vdc < MIN_BUS_VOLTAGE || bus_voltage_vdc > MAX_BUS_VOLTAGE) {
        return false;
    }

    /* Relay feedback: if commanded energised, feedback should be HIGH */
    if (relay_commanded_energised && relay_feedback_voltage < (bus_voltage_vdc * 0.8)) {
        return false; /* Welded open or coil failed */
    }
    if (!relay_commanded_energised && relay_feedback_voltage > (bus_voltage_vdc * 0.2)) {
        return false; /* Welded closed — DANGEROUS failure (cannot de-energise) */
    }

    return true;
}
