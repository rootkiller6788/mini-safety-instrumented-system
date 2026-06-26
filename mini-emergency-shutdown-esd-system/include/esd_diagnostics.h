/**
 * @file include/esd_diagnostics.h
 * @brief ESD Diagnostics — Partial Stroke Testing, Proof Testing, Fault Detection
 *
 * Reference Standards:
 *   - IEC 61508-2:2010 section 7.4 — Diagnostics requirements
 *   - IEC 61511-1:2016 section 16 — Proof testing
 *   - ISA-TR96.05.01 — Partial Stroke Testing of Automated Valves
 *   - API RP 14C section 6 — Testing and Inspection
 *
 * Knowledge Coverage: L5 (Algorithms), L6 (Canonical Problems), L8 (Advanced)
 *
 * Diagnostics are essential for maintaining SIL integrity between proof tests.
 * Key concepts:
 *   - Partial Stroke Testing (PST): moves valve <15% to verify movement
 *     without interrupting process flow
 *   - Proof Testing: full functional test at scheduled intervals (TI)
 *   - Diagnostic Coverage (DC): fraction of dangerous failures detected
 *   - Online diagnostics: continuous monitoring during operation
 *
 * MIT 6.302 — Diagnostic coverage optimisation
 * Stanford EE392 — Bayesian fault diagnosis in safety systems
 * CMU 24-677 — Markov diagnostic coverage models
 * Georgia Tech ECE 6550 — Conditional failure probability estimation
 */

#ifndef ESD_DIAGNOSTICS_H
#define ESD_DIAGNOSTICS_H

#include "esd_core.h"
#include <stdint.h>
#include <stdbool.h>
#include <time.h>

/* ===========================================================================
 * L1 — Diagnostics Types
 * =========================================================================== */

typedef enum {
    ESD_DIAG_NONE             = 0,
    ESD_DIAG_PARTIAL_STROKE   = 1,
    ESD_DIAG_FULL_STROKE      = 2,
    ESD_DIAG_SOLENOID_TEST    = 3,
    ESD_DIAG_LEAKAGE_TEST     = 4,
    ESD_DIAG_RESPONSE_TIME    = 5,
    ESD_DIAG_CONTINUITY_CHECK = 6,
    ESD_DIAG_COUNT            = 7
} esd_diagnostic_type_t;

/** Result of a diagnostic test on one final element */
typedef struct {
    esd_diagnostic_type_t test_type;
    time_t  test_time;
    bool    passed;
    double  measured_value;       /**< e.g. stroke time, leakage rate */
    double  expected_value;
    double  tolerance_pct;        /**< Acceptable deviation */
    char    notes[120];
} esd_diagnostic_result_t;

/** Diagnostic history for trend analysis */
typedef struct {
    esd_diagnostic_result_t results[64];
    uint32_t num_results;
    double   degradation_rate;    /**< Slope of measured vs time (linear regression) */
    bool     degradation_alarm;   /**< True if approaching failure threshold */
    double   remaining_life_hours; /**< Estimated time to failure threshold */
} esd_diagnostic_history_t;

/* ===========================================================================
 * L5 — Partial Stroke Testing (PST)
 *
 * PST moves the valve a small amount (typically 10-15% of stroke)
 * and returns it to the normal position. This verifies:
 *   1. Valve is not stuck (breakout torque verified)
 *   2. Actuator and solenoid function
 *   3. Spring return operates
 *   4. Position feedback works
 *
 * PST does NOT fully close the valve, so process flow is minimally disturbed.
 *
 * Key parameters:
 *   - PST stroke percentage: typically 10-15% for ball valves
 *   - PST interval: typically 1-3 months (depends on PFDavg target)
 *   - PST duration: typically 10-60 seconds
 *   - Breakout time: time from command to first movement
 *   - Return time: time from release to normal position
 *
 * PST Coverage (PTC): fraction of DU failures detectable by PST
 *   - Stuck valve: ~90% detectable
 *   - Spring failure: ~70% detectable
 *   - Solenoid coil: ~60% detectable
 *   - Seat leakage: ~30% detectable
 *
 * Reference: ISA-TR96.05.01
 * =========================================================================== */

typedef struct {
    double stroke_pct;           /**< Target stroke percentage (0.10-0.30) */
    double breakout_time_ms;     /**< Max allowed time to start moving */
    double stroke_time_ms;       /**< Max allowed time to complete PST stroke */
    double return_time_ms;       /**< Max allowed time to return to normal */
    double min_breakout_pressure_bar; /**< Min actuator pressure for movement */
    double pst_interval_hours;   /**< How often to run PST */
    double ptc;                  /**< Proof test coverage of PST (0.0-1.0) */
} esd_pst_config_t;

/**
 * Execute a partial stroke test on a final element.
 *
 * Sequence:
 *   1. Verify process conditions allow PST (no trip in progress)
 *   2. Command valve to partial stroke position
 *   3. Monitor breakout time (must exceed minimum threshold)
 *   4. Monitor stroke to target position
 *   5. Command return to normal position
 *   6. Monitor return time
 *   7. Record results
 *
 * @param element  Final element to test
 * @param config   PST configuration
 * @param result   Output: PST result
 * @return true if PST completed successfully
 *
 * Complexity: O(1) — single element test
 */
bool esd_pst_execute(esd_final_element_t *element,
                      const esd_pst_config_t *config,
                      esd_diagnostic_result_t *result);

/**
 * Determine if PST is due for an element.
 *
 * @param element     Element to check
 * @param current_time Current system time
 * @return true if PST interval has elapsed
 *
 * Complexity: O(1)
 */
bool esd_pst_is_due(const esd_final_element_t *element, double current_time);

/**
 * Compute PST coverage (PTC) based on element type and stroke percentage.
 *
 * Higher stroke = higher coverage (can detect more failure modes).
 * But higher stroke = more process disturbance.
 *
 * @param type        Final element type
 * @param stroke_pct  Stroke percentage used in PST (0.0-1.0)
 * @return Proof test coverage factor (0.0-1.0)
 *
 * Complexity: O(1) — lookup table
 */
double esd_pst_coverage_estimate(esd_final_element_type_t type,
                                  double stroke_pct);

/* ===========================================================================
 * L5 — Full Proof Testing
 *
 * A proof test is a complete functional test performed at scheduled
 * intervals (TI). Unlike PST, the proof test fully exercises the
 * safety function from sensor to final element.
 *
 * Proof test sequence:
 *   1. Bypass the SIF to avoid spurious trip
 *   2. Force sensor to trip condition
 *   3. Verify logic solver processes trip
 *   4. Verify final element reaches safe state
 *   5. Measure response time
 *   6. Remove bypass
 *   7. Document results
 *
 * Reference: IEC 61511-1 section 16.2
 * =========================================================================== */

typedef struct {
    double ti_hours;             /**< Proof test interval (hours) */
    double last_test_time;       /**< Clock of last proof test */
    double test_duration_hours;  /**< Expected duration of test */
    double ptc;                  /**< Proof test coverage (0.0-1.0) */
    bool   test_in_progress;
} esd_proof_test_config_t;

/**
 * Determine time remaining until next proof test is due.
 *
 * @param config      Proof test configuration
 * @param current_time Current system time
 * @return Hours until next proof test (negative = overdue)
 *
 * Complexity: O(1)
 */
double esd_proof_test_remaining_hours(const esd_proof_test_config_t *config,
                                       double current_time);

/**
 * Compute effective PFDavg considering imperfect proof test coverage.
 *
 * Theorem (IEC 61508-6 Eq. B.6 extended):
 *   PFDavg_eff = lambda_du * TI * PTC / 2 + lambda_du * LT * (1-PTC) / 2
 *
 * First term: failures detectable by proof test (reset every TI).
 * Second term: undetectable failures (persist until LT/turnaround).
 *
 * @param lambda_du  DU failure rate (/hr)
 * @param ti_hours   Proof test interval
 * @param ptc        Proof test coverage
 * @param lt_hours   Equipment lifetime or turnaround interval
 * @return Effective PFDavg
 *
 * Complexity: O(1)
 */
double esd_effective_pfdavg(double lambda_du, double ti_hours,
                             double ptc, double lt_hours);

/* ===========================================================================
 * L5 — Fault Detection Algorithms
 * =========================================================================== */

/**
 * Detect a frozen sensor (stuck-at-value fault).
 *
 * Algorithm: If max-min value over window < threshold, flag as frozen.
 * Frozen sensors are dangerous undetected — they mask real process changes.
 *
 * @param history     Recent process values (n samples)
 * @param n           Number of samples
 * @param threshold   Minimum expected variation
 * @return true if sensor appears frozen
 *
 * Complexity: O(n) — single pass for min/max
 */
bool esd_detect_frozen_signal(const double *history, uint32_t n,
                               double threshold);

/**
 * Detect sensor out-of-range fault.
 *
 * @param value       Current sensor reading
 * @param min_valid   Minimum valid engineering value
 * @param max_valid   Maximum valid engineering value
 * @return true if value is outside valid range
 *
 * Complexity: O(1)
 */
bool esd_detect_out_of_range(double value, double min_valid, double max_valid);

/**
 * Compute sensor drift rate using linear regression on recent values.
 *
 * Drift is a dangerous failure — the sensor slowly deviates from true value.
 *
 * @param x           Time values (hours)
 * @param y           Sensor readings
 * @param n           Number of data points
 * @return Drift rate (units/hour), positive = increasing drift
 *
 * Complexity: O(n) — single-pass linear regression
 */
double esd_detect_drift(const double *x, const double *y, uint32_t n);

/**
 * Compute CUSUM (Cumulative Sum) statistic for change detection.
 *
 * CUSUM detects small, persistent shifts in a signal.
 * Used to detect incipient sensor degradation.
 *
 * Algorithm (Page, 1954):
 *   S_0 = 0
 *   S_k = max(0, S_{k-1} + x_k - mu_0 - k_sensitivity)
 *   Alarm when S_k > h_threshold
 *
 * @param current_value   Current sensor reading
 * @param expected_mean   Expected mean under normal operation
 * @param sensitivity     Sensitivity parameter (k in CUSUM)
 * @param threshold       Alarm threshold (h in CUSUM)
 * @param cusum_state     Input/output: current CUSUM accumulator value
 * @return true if CUSUM exceeds threshold (change detected)
 *
 * Complexity: O(1) — per-sample update
 */
bool esd_cusum_detect(double current_value, double expected_mean,
                       double sensitivity, double threshold,
                       double *cusum_state);

/**
 * Estimate remaining useful life (RUL) from degradation trend.
 *
 * Uses linear extrapolation from recent measurements.
 * RUL = (failure_threshold - current_value) / degradation_rate
 *
 * @param current_value     Most recent measurement
 * @param degradation_rate  Estimated degradation rate (units/hour)
 * @param failure_threshold Value at which failure is declared
 * @return Estimated hours until failure threshold reached
 *
 * Complexity: O(1)
 */
double esd_remaining_useful_life(double current_value,
                                  double degradation_rate,
                                  double failure_threshold);

/* ===========================================================================
 * L8 — Advanced: Bayesian Fault Probability Update
 *
 * Given a diagnostic test with known sensitivity and specificity,
 * update the posterior probability of a fault.
 *
 * Theorem (Bayes):
 *   P(fault | test_positive) = P(test_positive | fault) * P(fault)
 *                             / P(test_positive)
 *
 * where:
 *   P(test_positive | fault) = sensitivity
 *   P(test_positive) = sensitivity * prior + (1-specificity) * (1-prior)
 *
 * Reference: Bayesian Reliability, Hamada et al. (2008)
 *
 * @param prior       Prior probability of fault (0.0-1.0)
 * @param sensitivity P(test_positive | fault)
 * @param specificity P(test_negative | no_fault)
 * @return Posterior probability of fault (0.0-1.0)
 *
 * Complexity: O(1)
 */
double esd_bayesian_fault_update(double prior, double sensitivity,
                                  double specificity);

/**
 * Compute diagnostic coverage (DC) from test sensitivity and test interval.
 *
 * DC represents the fraction of dangerous failures detected by diagnostics.
 * DC = sensitivity * P(failure occurs between tests)
 *
 * @param sensitivity    Test sensitivity (0.0-1.0)
 * @param lambda_du      DU failure rate (/hr)
 * @param test_interval_hours Interval between diagnostic tests
 * @return Diagnostic coverage factor (0.0-1.0)
 *
 * Complexity: O(1)
 */
double esd_diagnostic_coverage(double sensitivity, double lambda_du,
                                double test_interval_hours);

#endif /* ESD_DIAGNOSTICS_H */
