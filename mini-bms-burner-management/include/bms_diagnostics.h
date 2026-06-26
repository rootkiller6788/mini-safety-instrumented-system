/**
 * @file include/bms_diagnostics.h
 * @brief BMS Diagnostics — Fault Detection, Proof Testing, and Condition Monitoring
 *
 * Reference Standards:
 *   - IEC 61508-7 Annex A — Diagnostic techniques for SIS
 *   - IEC 61511-1 §11.7 — Operation and maintenance requirements
 *   - ISA-TR84.00.03 — Mechanical integrity of SIS
 *
 * Knowledge Coverage: L4 (Engineering Laws), L5 (Algorithms/Methods), L8 (Advanced Topics)
 *
 * Georgia Tech ECE6550 — Fault detection and isolation (FDI) in safety-critical systems
 * Purdue ECE602 — Diagnostic coverage optimisation
 * MIT 2.171 — Condition-based maintenance for safety loops
 */

#ifndef BMS_DIAGNOSTICS_H
#define BMS_DIAGNOSTICS_H

#include "bms_core.h"
#include "bms_safety.h"
#include <stdint.h>
#include <stdbool.h>
#include <time.h>

/* ---------------------------------------------------------------------------
 * L4 — Diagnostic Coverage per IEC 61508-2 Annex A
 * ------------------------------------------------------------------------- */

/** Diagnostic technique categories — IEC 61508-7 Table A.1 */
typedef enum {
    DIAG_PLAUSIBILITY_CHECK = 0,  /**< Comparison of redundant channels */
    DIAG_RANGE_CHECK,             /**< Signal within expected range */
    DIAG_CHANGE_RATE,             /**< Rate-of-change monitoring (stuck sensor) */
    DIAG_COMPARISON,              /**< Cross-vote between channels */
    DIAG_REFERENCE_SENSOR,        /**< Compare against physical reference */
    DIAG_SELF_TEST,               /**< Internal BIST (built-in self-test) */
    DIAG_COUNT
} bms_diagnostic_type_t;

/** Diagnostic record for a single check */
typedef struct {
    bms_diagnostic_type_t type;
    uint32_t    check_id;
    const char* description;
    bool        passed;
    double      measured_value;
    double      expected_min;
    double      expected_max;
    double      deviation;             /**< |measured − expected_mid| */
    time_t      last_check_time;
    uint32_t    consecutive_failures;  /**< For persistence-based alarming */
    uint32_t    failure_threshold;     /**< Consecutive failures to declare fault */
} bms_diagnostic_t;

/** BMS diagnostic health roll-up */
typedef struct {
    bms_diagnostic_t flame_detector_diag[4];  /**< Up to 4 flame detectors */
    bms_diagnostic_t fuel_pressure_diag;      /**< Fuel pressure transmitter checks */
    bms_diagnostic_t air_flow_diag;           /**< Combustion air transmitter checks */
    bms_diagnostic_t valve_position_diag;     /**< Valve limit switch feedback */
    bms_diagnostic_t purge_flow_diag;         /**< Purge airflow verification */
    double           overall_health_pct;      /**< Aggregated health 0-100% */
    uint32_t         active_fault_count;
} bms_diagnostics_t;

/* ---------------------------------------------------------------------------
 * L5 — Proof Testing (IEC 61511-1 §11.9)
 * ------------------------------------------------------------------------- */

/** Proof test result record */
typedef struct {
    uint32_t  test_id;
    time_t    test_timestamp;
    bool      test_passed;               /**< All SIF elements functioned correctly */
    double    as_found_ma;               /**< As-found analog value (if applicable) */
    double    as_left_ma;                /**< As-left analog value after calibration */
    double    drift_since_last;          /**< Sensor drift since previous test */
    bool      valve_stroke_ok;           /**< Valve full stroke test passed */
    double    valve_closing_time_ms;     /**< Measured closing time */
    double    valve_leak_rate;           /**< Seat leakage test result */
    bool      trip_initiated;            /**< Trip circuit actually de-energised */
    double    trip_response_time_ms;     /**< Actual trip response time */
} bms_proof_test_result_t;

/**
 * @brief  Execute a partial-stroke valve test.
 *         Moves valve a small amount (10-20%) to verify it is not stuck,
 *         without fully closing and disrupting process.
 *         IEC 61508-2 §7.4.5.4 — Partial valve stroke testing.
 *
 * @param valve_position_current  Measured valve position (0 = closed, 1 = open)
 * @param target_partial_pct      Target partial stroke (e.g. 0.12 for 12%)
 * @param max_travel_time_ms      Max allowed time to achieve partial stroke
 * @param min_return_time_ms      Max time to return to full open
 * @return true if test passed
 */
bool bms_partial_stroke_test(double valve_position_current, double target_partial_pct,
                              uint32_t max_travel_time_ms, uint32_t min_return_time_ms);

/**
 * @brief  Calculate diagnostic coverage from proof test history.
 *         DC = number_of_faults_detected / total_number_of_faults
 *         (IEC 61508-2 Eq. C.1 concept, simplified empirical form)
 *
 * @param faults_detected       Faults found during proof tests
 * @param total_demand_events   Total number of safety demands (trip initiations)
 * @return Diagnostic coverage (0.0 to 1.0)
 */
double bms_calculate_diagnostic_coverage(uint32_t faults_detected, uint32_t total_demand_events);

/**
 * @brief  Estimate sensor drift rate from consecutive proof test results.
 *         Drift_rate = (as_found_current − as_left_previous) / Δt
 *
 * @param as_found       Current as-found value
 * @param as_left_prev   Previous as-left calibration value
 * @param delta_hours    Hours elapsed between calibrations
 * @return Drift rate per hour
 */
double bms_sensor_drift_rate(double as_found, double as_left_prev, double delta_hours);

/* ---------------------------------------------------------------------------
 * L8 — Advanced: Bayesian fault probability update
 * ------------------------------------------------------------------------- */

/**
 * @brief  Update posterior probability of a SIF element being in fault state
 *         using Bayes' theorem with diagnostic evidence.
 *
 *         P(fault | test_fail) = P(test_fail | fault) × P(fault) / P(test_fail)
 *
 *         where:
 *           P(test_fail | fault) = diagnostic_coverage (sensitivity)
 *           P(test_fail | no_fault) = 1 − specificity
 *           P(test_fail) = P(test_fail|fault)×P(fault) + P(test_fail|no_fault)×(1−P(fault))
 *
 * @param prior_fault_prob       P(fault) — prior belief (e.g., industry failure rate)
 * @param diagnostic_sensitivity P(test_fail | fault) — true positive rate
 * @param diagnostic_specificity P(pass | no_fault) — true negative rate
 * @param test_result_passed     true if diagnostic test passed
 * @return Posterior probability of fault ∈ [0, 1]
 */
double bms_bayesian_fault_update(double prior_fault_prob,
                                  double diagnostic_sensitivity,
                                  double diagnostic_specificity,
                                  bool test_result_passed);

/**
 * @brief  Markov model: compute steady-state probability of being in failed state
 *         for a 2-state Markov model (Operational ↔ Failed).
 *         Transition matrix:
 *           [ 1−λ     λ   ]
 *           [  μ    1−μ   ]
 *         where λ = failure rate, μ = repair rate.
 *         Steady-state: π_failed = λ / (λ + μ)
 *
 * @param failure_rate_per_hour  λ — dangerous undetected failure rate
 * @param repair_rate_per_hour   μ — repair rate (1 / MTTR)
 * @return Steady-state failure probability
 */
double bms_markov_steady_state_failure(double failure_rate_per_hour,
                                        double repair_rate_per_hour);

/* ---------------------------------------------------------------------------
 * L5 — Condition monitoring and trending
 * ------------------------------------------------------------------------- */

/**
 * @brief  Detect if a sensor signal has frozen (no change over N consecutive samples).
 *         Frozen sensors are dangerous because the system may not detect real changes.
 *
 * @param history      Array of previous samples (index 0 = newest)
 * @param n            Number of samples in history
 * @param noise_floor  Values below this absolute change are considered noise
 * @return true if signal is frozen (maximum pairwise difference < noise_floor)
 */
bool bms_detect_frozen_signal(const double history[], uint32_t n, double noise_floor);

/**
 * @brief  Compute CUSUM (Cumulative Sum) statistic for change detection.
 *         Used to detect subtle degradations (e.g., flame signal weakening)
 *         before they trigger a hard trip.
 *
 *         S_k = max(0, S_{k−1} + (x_k − μ_0) − k)
 *
 *         where μ_0 is the target mean and k is the drift allowance.
 *
 * @param sample         New sample value
 * @param target_mean    Expected mean under normal conditions (μ_0)
 * @param drift_allowance  Slack parameter to reduce false alarms (k)
 * @param cusum_state    Pointer to accumulated CUSUM state (persistent across calls)
 * @param threshold      Detection threshold — alarm when cusum_state ≥ threshold
 * @return true if change is detected (cusum_state ≥ threshold)
 */
bool bms_cusum_change_detect(double sample, double target_mean, double drift_allowance,
                              double *cusum_state, double threshold);

/**
 * @brief  Perform plausibility cross-check between redundant flame detectors.
 *         Two detectors on the same burner should agree within a tolerance band.
 *
 * @param signal_a    Signal from detector A
 * @param signal_b    Signal from detector B
 * @param tolerance   Maximum allowable difference
 * @return true if signals are plausibly consistent
 */
bool bms_redundancy_plausibility_check(double signal_a, double signal_b, double tolerance);

/**
 * @brief  Calculate mean time to restoration (MTTR) from trip event records.
 *         MTTR = Σ(time to reset) / number of trip events
 *
 * @param trips       Array of trip records
 * @param num_trips   Number of entries (must include reset time)
 * @return MTTR in hours, or -1 on error
 */
double bms_calculate_mttr(const bms_trip_record_t trips[], uint32_t num_trips);

/**
 * @brief  Run built-in self-check on a flame detector.
 *         UV/IR detectors check dark reading, background stability, and
 *         saturation. This function models that diagnostic logic.
 *         IEC 61508-7 A.2.1 — Internal self-tests.
 *
 * @param detector  Flame detector state (populated with current readings)
 * @return true if self-check passed (detector healthy)
 */
bool bms_flame_detector_self_check(bms_flame_detector_t *detector);

/**
 * @brief  Compute proof test coverage (PTC) — the fraction of dangerous
 *         undetected failures revealed by a single proof test.
 *         PTC = DU_failures_found / total_DU_failures_estimated
 *         IEC 61508-6 Eq. B.21 concept.
 *
 * @param du_failures_found          Faults detected during proof test
 * @param total_du_failures_estimated Total DU failures estimated
 * @return Proof test coverage ∈ [0, 1]
 */
double bms_proof_test_coverage(uint32_t du_failures_found,
                                uint32_t total_du_failures_estimated);

/**
 * @brief  Detect stuck-at fault in digital inputs with complementary contacts.
 *         For a healthy device with NO+NC contacts, the states are complementary
 *         (one open, one closed). If they match, a fault is present.
 *         IEC 61508-7 A.1.2 — Dynamic signal change monitoring.
 *
 * @param normally_open_contact   State of NO contact
 * @param normally_closed_contact State of NC contact
 * @return true if a stuck-at fault is detected (both contacts same)
 */
bool bms_detect_stuck_at_digital(bool normally_open_contact,
                                  bool normally_closed_contact);

/**
 * @brief  Compute a fuzzy flame quality index from multiple signal features.
 *         Combines signal amplitude, flicker energy, and stability (CV)
 *         into a weighted quality score Q ∈ [0, 1].
 *         L8: Fuzzy logic applied to combustion diagnostics.
 *
 * @param signal_amplitude_ua  Raw flame detector signal
 * @param flicker_energy       RMS flicker band energy
 * @param cv_signal            Coefficient of variation (stability)
 * @param amplitude_weight     Weight for signal amplitude component
 * @param flicker_weight       Weight for flicker energy component
 * @param stability_weight     Weight for signal stability component
 * @return Flame quality index ∈ [0, 1], or -1 on error
 */
double bms_flame_quality_index(double signal_amplitude_ua,
                                double flicker_energy,
                                double cv_signal,
                                double amplitude_weight,
                                double flicker_weight,
                                double stability_weight);

/**
 * @brief  Verify trip circuit health — checks relay coil, bus voltage,
 *         and contact weld detection.
 *         The trip circuit is the final element that de-energises fuel valves.
 *         IEC 61508-2 §7.4.5 — Diagnostic test interval for final elements.
 *
 * @param coil_resistance_ohms       Measured coil resistance
 * @param bus_voltage_vdc            Trip bus voltage
 * @param relay_feedback_voltage     Feedback confirming relay position
 * @param relay_commanded_energised  True if relay should be energised
 * @return true if trip circuit is healthy
 */
bool bms_check_trip_circuit_health(double coil_resistance_ohms,
                                    double bus_voltage_vdc,
                                    double relay_feedback_voltage,
                                    bool relay_commanded_energised);

#endif /* BMS_DIAGNOSTICS_H */
