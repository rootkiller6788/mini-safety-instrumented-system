/**
 * @file tests/test_bms_diagnostics.c
 * @brief Tests for BMS Diagnostics — PST, CUSUM, Bayesian, Markov, Sensor Checks
 *
 * Tests each diagnostic algorithm implemented in bms_diagnostics.c.
 * Covers IEC 61508-7 Annex A diagnostic techniques.
 *
 * Knowledge Coverage: L5 (Algorithm verification)
 *                     L8 (Bayesian, Markov, fuzzy)
 */

#include "bms_core.h"
#include "bms_diagnostics.h"
#include "bms_safety.h"
#include <stdio.h>
#include <math.h>
#include <assert.h>
#include <string.h>

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) do { \
    printf("  TEST: %s ... ", name); \
} while(0)

#define PASS() do { \
    printf("PASSED\n"); tests_passed++; \
} while(0)

#define FAIL(msg) do { \
    printf("FAILED: %s\n", msg); tests_failed++; \
} while(0)

#define CHECK(cond, msg) do { \
    if (!(cond)) { FAIL(msg); return; } \
} while(0)

#define CHECK_CLOSE(a, b, tol, msg) do { \
    if (fabs((a) - (b)) > (tol)) { \
        printf("FAILED: %s (%.6f vs %.6f)\n", msg, (a), (b)); \
        tests_failed++; return; \
    } \
} while(0)

/* ---------------------------------------------------------------------------
 * Test 1: Partial stroke test — healthy valve
 * --------------------------------------------------------------------------- */
static void test_pst_healthy_valve(void) {
    TEST("partial stroke test — healthy fully-open valve");
    /* Valve at 100% open, target 12%, reasonable timing */
    bool pass = bms_partial_stroke_test(1.0, 0.12, 5000, 30000);
    CHECK(pass == true, "healthy valve failed PST");
    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 2: Partial stroke test — stuck valve
 * --------------------------------------------------------------------------- */
static void test_pst_stuck_valve(void) {
    TEST("partial stroke test — stuck partially-open valve");
    /* Valve stuck at 60% — cannot safely PST */
    bool pass = bms_partial_stroke_test(0.6, 0.12, 5000, 30000);
    CHECK(pass == false, "stuck valve passed PST when it should fail");
    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 3: Partial stroke test — invalid parameters
 * --------------------------------------------------------------------------- */
static void test_pst_invalid_params(void) {
    TEST("partial stroke test — invalid parameters rejected");
    /* Target stroke > 50% */
    CHECK(bms_partial_stroke_test(1.0, 0.6, 5000, 30000) == false,
          "accepted >50 percent stroke");
    /* Negative target */
    CHECK(bms_partial_stroke_test(1.0, -0.1, 5000, 30000) == false,
          "accepted negative stroke");
    /* Excessive travel time */
    CHECK(bms_partial_stroke_test(1.0, 0.12, 40000, 30000) == false,
          "accepted excessive travel time");
    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 4: Diagnostic coverage calculation
 * --------------------------------------------------------------------------- */
static void test_diagnostic_coverage(void) {
    TEST("diagnostic coverage from proof test history");
    double dc = bms_calculate_diagnostic_coverage(70, 100);
    CHECK_CLOSE(dc, 0.70, 1e-9, "DC 70/100 incorrect");

    dc = bms_calculate_diagnostic_coverage(0, 50);
    CHECK_CLOSE(dc, 0.0, 1e-9, "DC for no faults should be 0");

    dc = bms_calculate_diagnostic_coverage(100, 100);
    CHECK_CLOSE(dc, 1.0, 1e-9, "DC for all faults should be 1");

    /* Invalid: more faults than events */
    dc = bms_calculate_diagnostic_coverage(150, 100);
    CHECK(dc < 0.0, "should reject faults > events");

    /* Zero events */
    dc = bms_calculate_diagnostic_coverage(0, 0);
    CHECK_CLOSE(dc, 0.0, 1e-9, "DC for 0 events should be 0");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 5: Sensor drift rate
 * --------------------------------------------------------------------------- */
static void test_sensor_drift_rate(void) {
    TEST("sensor drift rate estimation");
    /* Drifted 0.5 units over 8760 hours (1 year) */
    double drift = bms_sensor_drift_rate(10.5, 10.0, 8760.0);
    CHECK_CLOSE(drift, 5.70776e-5, 1e-9, "drift rate incorrect");

    /* Negative drift (sensor reading decreasing) */
    drift = bms_sensor_drift_rate(9.5, 10.0, 8760.0);
    CHECK(drift < 0.0, "negative drift should be detectable");

    /* Invalid: zero time */
    drift = bms_sensor_drift_rate(10.0, 10.0, 0.0);
    CHECK(drift < 0.0, "should fail on zero time");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 6: Bayesian fault update — test passed
 * --------------------------------------------------------------------------- */
static void test_bayesian_test_passed(void) {
    TEST("Bayesian update — diagnostic test passes");
    /* Prior: 1% fault probability, sensitivity=0.95, specificity=0.90 */
    double posterior = bms_bayesian_fault_update(0.01, 0.95, 0.90, true);
    /* P(fault | pass) = 0.05 * 0.01 / (0.05*0.01 + 0.90*0.99) ≈ 0.00056 */
    CHECK(posterior >= 0.0 && posterior <= 1.0, "posterior out of bounds");
    CHECK(posterior < 0.01, "passing test should decrease fault probability");
    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 7: Bayesian fault update — test failed
 * --------------------------------------------------------------------------- */
static void test_bayesian_test_failed(void) {
    TEST("Bayesian update — diagnostic test fails");
    double posterior = bms_bayesian_fault_update(0.01, 0.95, 0.90, false);
    /* P(fault | fail) = 0.95 * 0.01 / (0.95*0.01 + 0.10*0.99) ≈ 0.0876 */
    CHECK(posterior > 0.01, "failing test should increase fault probability");
    CHECK(posterior >= 0.0 && posterior <= 1.0, "posterior out of bounds");
    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 8: Bayesian — invalid inputs
 * --------------------------------------------------------------------------- */
static void test_bayesian_invalid_inputs(void) {
    TEST("Bayesian update — invalid inputs rejected");
    CHECK(bms_bayesian_fault_update(-0.1, 0.95, 0.90, true) < 0.0,
          "accepted negative prior");
    CHECK(bms_bayesian_fault_update(1.5, 0.95, 0.90, true) < 0.0,
          "accepted prior > 1");
    CHECK(bms_bayesian_fault_update(0.5, 1.5, 0.90, true) < 0.0,
          "accepted sensitivity > 1");
    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 9: Markov steady-state failure
 * --------------------------------------------------------------------------- */
static void test_markov_steady_state(void) {
    TEST("Markov model steady-state failure probability");
    /* lambda = 5e-7, mu = 1/8 = 0.125 → pi ≈ 4e-6 */
    double pi = bms_markov_steady_state_failure(5e-7, 0.125);
    CHECK(pi > 0.0 && pi < 1.0, "steady state out of bounds");
    CHECK(pi < 1e-5, "unreasonably high failure probability");

    /* Invalid: negative lambda */
    pi = bms_markov_steady_state_failure(-0.1, 0.1);
    CHECK(pi < 0.0, "should reject negative lambda");

    /* Invalid: zero repair rate */
    pi = bms_markov_steady_state_failure(0.001, 0.0);
    CHECK(pi < 0.0, "should reject zero repair rate");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 10: Frozen signal detection
 * --------------------------------------------------------------------------- */
static void test_frozen_signal_detection(void) {
    TEST("frozen signal detection with noisy vs stuck sensor");
    /* Healthy sensor: varying readings */
    double healthy[] = {10.1, 10.5, 9.8, 10.3, 10.0, 10.7, 9.9, 10.4};
    bool frozen = bms_detect_frozen_signal(healthy, 8, 0.1);
    CHECK(frozen == false, "healthy signal flagged as frozen");

    /* Frozen sensor: essentially constant */
    double stuck[] = {10.01, 10.02, 10.01, 10.02, 10.01, 10.03, 10.01, 10.02};
    frozen = bms_detect_frozen_signal(stuck, 8, 0.1);
    CHECK(frozen == true, "frozen signal not detected");

    /* Too few samples */
    frozen = bms_detect_frozen_signal(stuck, 1, 0.1);
    CHECK(frozen == false, "single sample should not trigger");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 11: CUSUM change detection
 * --------------------------------------------------------------------------- */
static void test_cusum_change_detection(void) {
    TEST("CUSUM change detection — gradual degradation");
    double cusum_state = 0.0;
    bool alarm;

    /* Feed 5 samples at target mean (10.0) — no alarm */
    for (int i = 0; i < 5; i++) {
        alarm = bms_cusum_change_detect(10.0, 10.0, 0.5, &cusum_state, 3.0);
    }
    CHECK(alarm == false, "false alarm at target mean");
    CHECK(cusum_state == 0.0, "CUSUM should stay at 0 for on-target");

    /* Feed 5 samples at elevated mean (10.5) — small drift */
    for (int i = 0; i < 5; i++) {
        alarm = bms_cusum_change_detect(10.5, 10.0, 0.0, &cusum_state, 3.0);
    }
    /* 5 × 0.5 = 2.5 — should be close to but not above 3.0 */
    CHECK(cusum_state > 0.0, "CUSUM should accumulate positive deviation");

    /* One more sample → 3.0 ≥ 3.0 threshold */
    alarm = bms_cusum_change_detect(10.5, 10.0, 0.0, &cusum_state, 3.0);
    CHECK(alarm == true, "CUSUM should trigger at 3.0");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 12: CUSUM null pointer and invalid inputs
 * --------------------------------------------------------------------------- */
static void test_cusum_invalid(void) {
    TEST("CUSUM — null pointer and invalid threshold");
    double state = 0.0;
    CHECK(bms_cusum_change_detect(10.0, 10.0, 0.5, NULL, 3.0) == false,
          "should reject null state pointer");
    CHECK(bms_cusum_change_detect(10.0, 10.0, 0.5, &state, -1.0) == false,
          "should reject negative threshold");
    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 13: Redundancy plausibility check
 * --------------------------------------------------------------------------- */
static void test_redundancy_plausibility(void) {
    TEST("redundancy plausibility cross-check");
    /* Two sensors agree within tolerance */
    CHECK(bms_redundancy_plausibility_check(10.2, 10.4, 0.5) == true,
          "sensors within tolerance should agree");
    /* Two sensors disagree */
    CHECK(bms_redundancy_plausibility_check(10.0, 12.0, 0.5) == false,
          "divergent sensors should not pass");
    /* Negative tolerance */
    CHECK(bms_redundancy_plausibility_check(10.0, 10.0, -0.1) == false,
          "negative tolerance should fail");
    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 14: MTTR calculation from trip records
 * --------------------------------------------------------------------------- */
static void test_mttr_calculation(void) {
    TEST("mean time to restoration from trip records");
    bms_trip_record_t trips[3];
    memset(trips, 0, sizeof(trips));

    trips[0].trip_time = 1000;
    trips[0].reset_time = 4600;  /* 3600s = 1 hour */
    trips[1].trip_time = 5000;
    trips[1].reset_time = 12200; /* 7200s = 2 hours */
    trips[2].trip_time = 15000;
    trips[2].reset_time = 22200; /* 7200s = 2 hours */

    double mttr = bms_calculate_mttr(trips, 3);
    /* Average: (3600 + 7200 + 7200) / 3 = 6000 seconds = 1.667 hours */
    CHECK_CLOSE(mttr, 1.6667, 0.01, "MTTR incorrect");

    /* Null array */
    mttr = bms_calculate_mttr(NULL, 3);
    CHECK(mttr < 0.0, "should reject null trip array");

    /* Zero trips */
    mttr = bms_calculate_mttr(trips, 0);
    CHECK(mttr < 0.0, "should reject zero trips");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 15: Flame detector self-check
 * --------------------------------------------------------------------------- */
static void test_flame_detector_self_check(void) {
    TEST("flame detector built-in self-check");
    bms_flame_detector_t detector;
    memset(&detector, 0, sizeof(detector));

    /* Healthy detector */
    detector.self_checking = true;
    detector.background_ua = 0.2;  /* Low dark reading */
    detector.signal_ua = 10.0;
    detector.fault_detected = false;

    bool ok = bms_flame_detector_self_check(&detector);
    CHECK(ok == true, "healthy detector flagged as faulty");
    CHECK(detector.fault_detected == false, "fault flag set on healthy detector");

    /* Faulty detector — high background */
    detector.background_ua = 2.5;
    ok = bms_flame_detector_self_check(&detector);
    CHECK(ok == false, "faulty detector passed self-check");

    /* No self-check capability */
    detector.self_checking = false;
    ok = bms_flame_detector_self_check(&detector);
    CHECK(ok == true, "no-self-check should pass by default");

    /* Null pointer */
    ok = bms_flame_detector_self_check(NULL);
    CHECK(ok == false, "null pointer should fail");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 16: Proof test coverage
 * --------------------------------------------------------------------------- */
static void test_proof_test_coverage(void) {
    TEST("proof test coverage calculation");
    double ptc = bms_proof_test_coverage(85, 100);
    CHECK_CLOSE(ptc, 0.85, 1e-9, "PTC 85/100 incorrect");

    ptc = bms_proof_test_coverage(0, 50);
    CHECK_CLOSE(ptc, 0.0, 1e-9, "PTC for zero found should be 0");

    /* More found than estimated → cap at 1.0 */
    ptc = bms_proof_test_coverage(120, 100);
    CHECK_CLOSE(ptc, 1.0, 1e-9, "PTC should cap at 1.0");

    /* Zero estimated */
    ptc = bms_proof_test_coverage(0, 0);
    CHECK_CLOSE(ptc, 0.0, 1e-9, "PTC for 0/0 should be 0");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 17: Stuck-at digital fault detection
 * --------------------------------------------------------------------------- */
static void test_stuck_at_digital(void) {
    TEST("stuck-at digital input fault detection");
    /* Normal: NO and NC are complementary */
    CHECK(bms_detect_stuck_at_digital(false, true) == false,
          "complementary should not flag fault");
    CHECK(bms_detect_stuck_at_digital(true, false) == false,
          "complementary should not flag fault");

    /* Fault: both closed (stuck at) */
    CHECK(bms_detect_stuck_at_digital(false, false) == true,
          "both false is a fault");
    CHECK(bms_detect_stuck_at_digital(true, true) == true,
          "both true is a fault");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 18: Fuzzy flame quality index
 * --------------------------------------------------------------------------- */
static void test_flame_quality_index(void) {
    TEST("fuzzy flame quality index computation");
    /* Strong, flickering, stable flame */
    double qi = bms_flame_quality_index(12.0, 0.8, 0.05, 0.4, 0.3, 0.3);
    CHECK(qi > 0.7, "strong flame should have high quality");
    CHECK(qi <= 1.0, "quality index should not exceed 1.0");

    /* Weak, no flicker, unstable flame */
    qi = bms_flame_quality_index(2.0, 0.1, 0.8, 0.4, 0.3, 0.3);
    CHECK(qi < 0.6, "weak flame should have low quality");
    CHECK(qi >= 0.0, "quality index should not be negative");

    /* Zero weights */
    qi = bms_flame_quality_index(10.0, 0.5, 0.1, 0.0, 0.0, 0.0);
    CHECK(qi < 0.0, "zero weights should error");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 19: Trip circuit health monitoring
 * --------------------------------------------------------------------------- */
static void test_trip_circuit_health(void) {
    TEST("trip circuit health monitoring");
    /* Healthy: coil=200Ω, bus=24V, relay energised, feedback matches */
    CHECK(bms_check_trip_circuit_health(200.0, 24.0, 22.0, true) == true,
          "healthy circuit flagged faulty");

    /* Open coil */
    CHECK(bms_check_trip_circuit_health(10.0, 24.0, 22.0, true) == false,
          "open coil not detected");

    /* Low bus voltage */
    CHECK(bms_check_trip_circuit_health(200.0, 15.0, 22.0, true) == false,
          "low bus voltage not detected");

    /* Relay commanded OFF but feedback HIGH → welded contact */
    CHECK(bms_check_trip_circuit_health(200.0, 24.0, 22.0, false) == false,
          "welded contact not detected");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Main
 * --------------------------------------------------------------------------- */
int main(void) {
    printf("\n=== BMS Diagnostics Tests ===\n\n");

    test_pst_healthy_valve();
    test_pst_stuck_valve();
    test_pst_invalid_params();
    test_diagnostic_coverage();
    test_sensor_drift_rate();
    test_bayesian_test_passed();
    test_bayesian_test_failed();
    test_bayesian_invalid_inputs();
    test_markov_steady_state();
    test_frozen_signal_detection();
    test_cusum_change_detection();
    test_cusum_invalid();
    test_redundancy_plausibility();
    test_mttr_calculation();
    test_flame_detector_self_check();
    test_proof_test_coverage();
    test_stuck_at_digital();
    test_flame_quality_index();
    test_trip_circuit_health();

    printf("\n=== Results: %d passed, %d failed ===\n",
           tests_passed, tests_failed);
    return tests_failed > 0 ? 1 : 0;
}
