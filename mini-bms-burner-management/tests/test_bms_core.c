/**
 * @file tests/test_bms_core.c
 * @brief Unit tests for BMS core functions (flame detection, permissives, state machine)
 *
 * Each test validates a specific knowledge point.
 * All tests use standard assert() — no custom macros.
 */

#include "bms_core.h"
#include "bms_safety.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) do { \
    printf("  TEST: %s ... ", name); \
} while(0)

#define PASS() do { \
    printf("PASSED\n"); \
    tests_passed++; \
} while(0)

#define FAIL(msg) do { \
    printf("FAILED: %s\n", msg); \
    tests_failed++; \
} while(0)

#define CHECK(cond, msg) do { \
    if (!(cond)) { FAIL(msg); return; } \
} while(0)

/* ---------------------------------------------------------------------------
 * Test: Flame discrimination with hysteresis
 * Knowledge: L2 — two-threshold flame detection
 * ------------------------------------------------------------------------- */
static void test_flame_discriminate_hysteresis(void) {
    TEST("flame discriminate hysteresis");
    const double ON_THRESH = 5.0;
    const double OFF_THRESH = 2.0;

    /* Clear flame present */
    bool result = bms_flame_discriminate(6.0, ON_THRESH, OFF_THRESH, false);
    CHECK(result == true, "signal > on_thresh should return true");

    /* Clear flame absent */
    result = bms_flame_discriminate(1.0, ON_THRESH, OFF_THRESH, true);
    CHECK(result == false, "signal < off_thresh should return false");

    /* Hysteresis: in band, maintain previous TRUE */
    result = bms_flame_discriminate(3.0, ON_THRESH, OFF_THRESH, true);
    CHECK(result == true, "in hysteresis band should maintain prev=true");

    /* Hysteresis: in band, maintain previous FALSE */
    result = bms_flame_discriminate(3.0, ON_THRESH, OFF_THRESH, false);
    CHECK(result == false, "in hysteresis band should maintain prev=false");

    /* At exact on threshold */
    result = bms_flame_discriminate(5.0, ON_THRESH, OFF_THRESH, false);
    CHECK(result == false, "at on_thresh (not >) should use band logic");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test: Sensor validation
 * Knowledge: L3 — sensor range and plausibility checks
 * ------------------------------------------------------------------------- */
static void test_sensor_validation(void) {
    TEST("sensor validation");
    bms_context_t bms;
    bms_init(&bms, 2);

    /* All default values should be valid (init sets safe defaults) */
    /* But flame_signal_ua is 0.0 which is in range [0, 25] */
    CHECK(bms_validate_sensors(&bms) == true, "freshly initialised sensors should be valid");

    /* Invalid flame signal */
    bms.burners[0].flame_signal_ua = 30.0;
    CHECK(bms_validate_sensors(&bms) == false, "flame signal > 25 µA should fail");

    /* Reset */
    bms.burners[0].flame_signal_ua = 0.0;

    /* Invalid airflow (negative) */
    bms.combustion_air.airflow_scfm = -100.0;
    CHECK(bms_validate_sensors(&bms) == false, "negative airflow should fail");
    bms.combustion_air.airflow_scfm = 1000.0;

    /* Invalid damper position */
    bms.combustion_air.damper_position = 1.5;
    CHECK(bms_validate_sensors(&bms) == false, "damper > 1.0 should fail");
    bms.combustion_air.damper_position = 0.0;

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test: Flicker band energy
 * Knowledge: L5 — flame flicker frequency analysis
 * ------------------------------------------------------------------------- */
static void test_flicker_band_energy(void) {
    TEST("flicker band energy");
    /* Create a test signal: 50 Hz sine + noise, sampled at 500 Hz */
    const uint32_t N = 256;
    double samples[256];
    double sample_rate = 500.0;

    for (uint32_t i = 0; i < N; i++) {
        double t = (double)i / sample_rate;
        samples[i] = 5.0 * sin(2.0 * M_PI * 50.0 * t) + 0.5 * ((double)rand() / RAND_MAX - 0.5);
    }

    /* Flicker band 40-60 Hz should contain energy from 50 Hz component */
    double energy = bms_flicker_band_energy(samples, N, sample_rate, 40.0, 60.0);
    CHECK(energy > 0.0, "flicker band containing signal should have positive energy");

    /* Band with no signal content (1-5 Hz) should have low energy */
    double energy_empty = bms_flicker_band_energy(samples, N, sample_rate, 1.0, 5.0);
    /* This band gets the low-passed version minus further low-passed, so energy should be small */
    CHECK(energy_empty >= 0.0, "empty band should return non-negative energy");

    /* Null-pointer protection */
    double err = bms_flicker_band_energy(NULL, 10, 100.0, 10.0, 50.0);
    CHECK(err < 0.0, "NULL samples should return error");

    /* Invalid parameters */
    err = bms_flicker_band_energy(samples, N, 0.0, 10.0, 50.0);
    CHECK(err < 0.0, "zero sample rate should return error");

    err = bms_flicker_band_energy(samples, N, sample_rate, 50.0, 10.0);
    CHECK(err < 0.0, "f_low > f_high should return error");

    /* Nyquist violation */
    err = bms_flicker_band_energy(samples, N, sample_rate, 10.0, 300.0);
    CHECK(err < 0.0, "Nyquist violation should return error");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test: Start permissives
 * Knowledge: L2 — pre-ignition interlock chain (NFPA 85 §4.6.1)
 * ------------------------------------------------------------------------- */
static void test_start_permissives(void) {
    TEST("start permissives");
    bms_context_t bms;
    bms_init(&bms, 1);

    /* Missing all permissives */
    CHECK(bms_check_start_permissives(&bms) == false, "bare init should fail permissives");

    /* Set FD fan running */
    bms.combustion_air.fd_fan_running = true;

    /* Set airflow */
    bms.combustion_air.airflow_scfm = bms.combustion_air.min_airflow_scfm;

    /* Set fuel pressure */
    bms.fuel_gas_main.current_inwc = 7.0;

    /* Still missing purge */
    CHECK(bms_check_start_permissives(&bms) == false, "no purge yet should fail");

    /* Set purge complete */
    bms.purge_complete = true;

    /* Now should pass */
    CHECK(bms_check_start_permissives(&bms) == true, "all permissives met should pass");

    /* Trip fuel gas high */
    bms.fuel_gas_main.current_inwc = 20.0;
    CHECK(bms_check_start_permissives(&bms) == false, "high fuel pressure should fail");
    bms.fuel_gas_main.current_inwc = 7.0;

    /* Trip low water */
    bms.low_water_cutoff = true;
    CHECK(bms_check_start_permissives(&bms) == false, "low water cutoff should fail");
    bms.low_water_cutoff = false;

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test: Run permissives
 * Knowledge: L2 — continuous run interlock monitoring
 * ------------------------------------------------------------------------- */
static void test_run_permissives(void) {
    TEST("run permissives");
    bms_context_t bms;
    bms_init(&bms, 1);

    /* Set up a "running" state */
    bms.combustion_air.fd_fan_running = true;
    bms.combustion_air.airflow_scfm = bms.combustion_air.min_airflow_scfm;
    bms.fuel_gas_main.current_inwc = 7.0;
    bms.burners[0].in_service = true;
    bms.burners[0].flame_proven = true;

    CHECK(bms_check_run_permissives(&bms) == true, "all run permissives met should pass");

    /* Flame failure */
    bms.burners[0].flame_proven = false;
    CHECK(bms_check_run_permissives(&bms) == false, "flame not proven should fail run");
    bms.burners[0].flame_proven = true;

    /* E-Stop */
    bms.emergency_stop_active = true;
    CHECK(bms_check_run_permissives(&bms) == false, "e-stop active should fail run");
    bms.emergency_stop_active = false;

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test: BMS initialisation
 * Knowledge: L1 — safe default state
 * ------------------------------------------------------------------------- */
static void test_bms_init(void) {
    TEST("bms initialisation");
    bms_context_t bms;

    bms_init(&bms, 4);
    CHECK(bms.num_burners == 4, "num_burners should be 4");
    CHECK(bms.state == BMS_STATE_OFF, "state should be OFF");
    CHECK(!bms.combustion_air.fd_fan_running, "fan should be off");
    CHECK(bms.burners[0].burner_id == 1, "first burner id should be 1");

    /* Cap at 16 */
    bms_init(&bms, 20);
    CHECK(bms.num_burners == 16, "num_burners should cap at 16");

    /* NULL protection */
    bms_init(NULL, 1);
    /* Should not crash */

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test: State and lockout name lookups
 * Knowledge: L1 — HMI display strings
 * ------------------------------------------------------------------------- */
static void test_name_lookups(void) {
    TEST("name lookups");
    CHECK(strcmp(bms_state_name(BMS_STATE_RUN), "RUN") == 0, "RUN state name");
    CHECK(strcmp(bms_state_name(BMS_STATE_LOCKOUT), "LOCKOUT") == 0, "LOCKOUT state name");
    CHECK(strcmp(bms_lockout_description(LOCKOUT_FLAME_FAILURE), "FLAME FAILURE") == 0,
          "flame failure lockout description");

    /* Out of range */
    CHECK(strcmp(bms_state_name(BMS_STATE_COUNT), "UNKNOWN") == 0, "out-of-range state");
    CHECK(strcmp(bms_lockout_description(LOCKOUT_COUNT), "Unknown lockout code") == 0,
          "out-of-range lockout");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test: Safe state verification
 * Knowledge: L6 — post-trip safe state enforcement
 * ------------------------------------------------------------------------- */
static void test_safe_state_verification(void) {
    TEST("safe state verification");
    bms_context_t bms;
    bms_init(&bms, 1);

    /* Freshly initialised = all valves closed = safe */
    CHECK(bms_verify_safe_state(&bms) == true, "fresh init should be safe");

    /* Open a valve */
    bms.burners[0].pilot_valve_open = true;
    CHECK(bms_verify_safe_state(&bms) == false, "valve open should not be safe");

    PASS();
}

int main(void) {
    printf("=== BMS Core Tests ===\n\n");

    test_flame_discriminate_hysteresis();
    test_sensor_validation();
    test_flicker_band_energy();
    test_start_permissives();
    test_run_permissives();
    test_bms_init();
    test_name_lookups();
    test_safe_state_verification();

    printf("\n=== Results: %d passed, %d failed ===\n", tests_passed, tests_failed);
    return (tests_failed > 0) ? 1 : 0;
}
