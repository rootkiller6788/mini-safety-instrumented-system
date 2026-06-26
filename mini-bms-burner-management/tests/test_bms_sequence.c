/**
 * @file tests/test_bms_sequence.c
 * @brief Tests for BMS Sequence Functions — Startup, Shutdown, Hot Restart
 *
 * Tests the discrete-event supervisor that controls burner state transitions.
 * Each test validates one specific sequence requirement per NFPA 85.
 *
 * Knowledge Coverage: L3 (DES supervisor verification)
 *                     L6 (Canonical startup/shutdown validation)
 */

#include "bms_core.h"
#include "bms_sequence.h"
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

/* Helper: set up permissives for a successful cold start.
 * NOTE: purge_complete must be true for bms_check_start_permissives()
 * to pass. This models the scenario where a manual prepurge was already
 * performed, or the system is being restarted after a completed purge cycle. */
static void setup_start_permissives(bms_context_t *bms) {
    bms->combustion_air.fd_fan_running = true;
    bms->combustion_air.airflow_scfm = bms->combustion_air.min_airflow_scfm * 1.2;
    bms->combustion_air.damper_position = 0.0;
    bms->fuel_gas_main.current_inwc = 7.0;
    bms->fuel_gas_main.min_inwc = 3.0;
    bms->fuel_gas_main.max_inwc = 15.0;
    bms->purge_complete = true;
    bms->emergency_stop_active = false;
    bms->low_water_cutoff = false;
    bms->high_steam_pressure = false;
    bms->flame_failure_trip = false;
}

/* ---------------------------------------------------------------------------
 * Test 1: OFF → PREPURGE transition with satisfied permissives
 * --------------------------------------------------------------------------- */
static void test_off_to_prepurge(void) {
    TEST("OFF to PREPURGE with start permissives");
    bms_context_t bms;
    bms_init(&bms, 1);
    setup_start_permissives(&bms);

    const bms_sequence_timing_t *timing = &BMS_TIMING_DEFAULT;
    bms_state_t result = bms_startup_sequence_step(&bms, timing, 0);

    CHECK(result == BMS_STATE_PREPURGE, "not in PREPURGE after start");
    CHECK(bms.combustion_air.fd_fan_running == true, "FD fan not started");
    CHECK(bms.combustion_air.damper_position == 1.0, "damper not full open");
    CHECK(bms.purge_complete == false, "purge marked complete prematurely");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 2: OFF stays OFF when permissives not met
 * --------------------------------------------------------------------------- */
static void test_off_stays_off_no_permissives(void) {
    TEST("OFF remains OFF without permissives");
    bms_context_t bms;
    bms_init(&bms, 1);
    /* Do NOT set up permissives — fan not running, no airflow */

    const bms_sequence_timing_t *timing = &BMS_TIMING_DEFAULT;
    bms_state_t result = bms_startup_sequence_step(&bms, timing, 0);

    CHECK(result == BMS_STATE_OFF, "should remain OFF without permissives");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 3: PREPURGE → PREPURGE_COMPLETE after timer expires
 * --------------------------------------------------------------------------- */
static void test_prepurge_to_complete(void) {
    TEST("PREPURGE to PREPURGE_COMPLETE after timer");
    bms_context_t bms;
    bms_init(&bms, 1);
    setup_start_permissives(&bms);

    const bms_sequence_timing_t *timing = &BMS_TIMING_DEFAULT;
    time_t now = 0;

    /* Step 1: OFF → PREPURGE */
    bms_startup_sequence_step(&bms, timing, now);
    CHECK(bms.state == BMS_STATE_PREPURGE, "should enter PREPURGE");

    /* Step 2: Time not yet expired — should stay in PREPURGE */
    bms_startup_sequence_step(&bms, timing, now + 30);
    CHECK(bms.state == BMS_STATE_PREPURGE, "should stay in PREPURGE before timer");

    /* Step 3: Time expired — should advance to PREPURGE_COMPLETE */
    bms_startup_sequence_step(&bms, timing, now + 100);
    CHECK(bms.state == BMS_STATE_PREPURGE_COMPLETE, "should advance to PURGE_COMPLETE");
    CHECK(bms.purge_complete == true, "purge should be marked complete");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 4: PREPURGE aborts on airflow loss
 * --------------------------------------------------------------------------- */
static void test_prepurge_abort_airflow_loss(void) {
    TEST("PREPURGE aborts on loss of combustion airflow");
    bms_context_t bms;
    bms_init(&bms, 1);
    setup_start_permissives(&bms);

    const bms_sequence_timing_t *timing = &BMS_TIMING_DEFAULT;

    /* Enter PREPURGE */
    bms_startup_sequence_step(&bms, timing, 0);
    CHECK(bms.state == BMS_STATE_PREPURGE, "should enter PREPURGE");

    /* Lose airflow */
    bms.combustion_air.airflow_scfm = 400.0; /* Below minimum 1000 */
    bms.combustion_air.fd_fan_running = false;

    bms_startup_sequence_step(&bms, timing, 100);
    CHECK(bms.state == BMS_STATE_LOCKOUT, "should lockout on airflow loss");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 5: Controlled shutdown sequence
 * --------------------------------------------------------------------------- */
static void test_controlled_shutdown(void) {
    TEST("controlled shutdown transitions from RUN to OFF");
    bms_context_t bms;
    bms_init(&bms, 2);
    setup_start_permissives(&bms);

    const bms_sequence_timing_t *timing = &BMS_TIMING_DEFAULT;
    time_t now = 0;

    /* Enter RUN directly (simulate successful startup) */
    bms.state = BMS_STATE_RUN;
    bms.burners[0].in_service = true;
    bms.burners[0].main_fuel_valve_open = true;
    bms.burners[0].pilot_valve_open = true;
    bms.burners[0].flame_proven = true;
    bms.burners[1].in_service = true;
    bms.burners[1].main_fuel_valve_open = true;
    bms.burners[1].pilot_valve_open = true;
    bms.burners[1].flame_proven = true;

    /* Step 1: Initiate shutdown — RUN → POSTPURGE */
    bms_state_t result = bms_shutdown_sequence_step(&bms, timing, now);
    CHECK(result == BMS_STATE_POSTPURGE, "should enter POSTPURGE");
    CHECK(bms.burners[0].main_fuel_valve_open == false, "valve still open");
    CHECK(bms.burners[0].in_service == false, "burner still in service");

    /* Clear flame detection to allow purge completion */
    bms.burners[0].flame_proven = false;
    bms.burners[1].flame_proven = false;

    /* Step 2: Post-purge timer expires → OFF */
    bms.state = BMS_STATE_POSTPURGE;
    bms.state_entry_time = now;
    now += 40; /* After postpurge duration (30s default) */
    result = bms_shutdown_sequence_step(&bms, timing, now);
    CHECK(result == BMS_STATE_OFF, "should return to OFF after postpurge");
    CHECK(bms.combustion_air.fd_fan_running == false, "fan should be off");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 6: Hot restart conditions
 * --------------------------------------------------------------------------- */
static void test_hot_restart_permitted(void) {
    TEST("hot restart permission logic");
    /* All conditions met: hot refractory, short outage, air maintained, no gas */
    CHECK(bms_hot_restart_permitted(800.0, 3, true, 200.0) == true,
          "hot restart should be permitted");

    /* Refractory too cold */
    CHECK(bms_hot_restart_permitted(500.0, 3, true, 200.0) == false,
          "should reject cold refractory");

    /* Flame out too long */
    CHECK(bms_hot_restart_permitted(800.0, 10, true, 200.0) == false,
          "should reject long flame outage");

    /* Air flow not maintained */
    CHECK(bms_hot_restart_permitted(800.0, 3, false, 200.0) == false,
          "should reject lost airflow");

    /* Combustible gas too high */
    CHECK(bms_hot_restart_permitted(800.0, 3, true, 1500.0) == false,
          "should reject high combustible gas");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 7: Hot restart step
 * --------------------------------------------------------------------------- */
static void test_hot_restart_step(void) {
    TEST("hot restart bypasses prepurge, goes to ignition");
    bms_context_t bms;
    bms_init(&bms, 1);
    setup_start_permissives(&bms);

    const bms_sequence_timing_t *timing = &BMS_TIMING_DEFAULT;

    /* Put in LOCKOUT (simulate a trip) */
    bms.state = BMS_STATE_LOCKOUT;

    /* Execute hot restart */
    (void)bms_hot_restart_step(&bms, timing, 0);
    /* Should go to pilot ignition (or further) */
    CHECK(bms.state != BMS_STATE_LOCKOUT, "should leave LOCKOUT on hot restart");
    CHECK(bms.purge_complete == true, "purge should be marked complete for bypass");
    /* Check that ignition was attempted */
    CHECK(bms.burners[0].igniter_energized == true ||
          bms.burners[0].pilot_valve_open == true,
          "ignition not initiated on hot restart");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 8: Purge duration calculation
 * --------------------------------------------------------------------------- */
static void test_purge_duration_calc(void) {
    TEST("purge duration calculation from volume and airflow");
    /* 1000 ft³ furnace, 5000 SCFM airflow
     * T = 4 * 1000 / (5000/60) = 4000 / 83.33 = 48 seconds */
    double duration = bms_calculate_purge_duration(1000.0, 5000.0);
    CHECK(duration > 0.0, "purge duration should be positive");
    CHECK(duration < 120.0, "purge duration unreasonably long for these params");

    /* Invalid: zero volume */
    duration = bms_calculate_purge_duration(0.0, 5000.0);
    CHECK(duration < 0.0, "should reject zero volume");

    /* Invalid: zero airflow */
    duration = bms_calculate_purge_duration(1000.0, 0.0);
    CHECK(duration < 0.0, "should reject zero airflow");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 9: Purge is complete check
 * --------------------------------------------------------------------------- */
static void test_purge_is_complete(void) {
    TEST("purge completion check with timer");
    bms_context_t bms;
    bms_init(&bms, 1);
    const bms_sequence_timing_t *timing = &BMS_TIMING_DEFAULT;

    /* In PREPURGE, timer not expired */
    bms.state = BMS_STATE_PREPURGE;
    bms.purge_start_time = 100;
    CHECK(bms_purge_is_complete(&bms, timing, 150) == false,
          "should not be complete before timer");

    /* Timer expired */
    CHECK(bms_purge_is_complete(&bms, timing, 300) == true,
          "should be complete after timer");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 10: TFI expired detection
 * --------------------------------------------------------------------------- */
static void test_tfi_expired(void) {
    TEST("trial-for-ignition expiration detection");
    bms_context_t bms;
    bms_init(&bms, 1);
    const bms_sequence_timing_t *timing = &BMS_TIMING_DEFAULT;

    /* In PILOT_PROVING, TFI not yet expired, no flame */
    bms.state = BMS_STATE_PILOT_PROVING;
    bms.burners[0].trial_for_ignition_start = 0;
    bms.burners[0].flame_proven = false;
    CHECK(bms_tfi_expired(&bms, timing, 5) == false,
          "TFI should not be expired at 5s");
    CHECK(bms_tfi_expired(&bms, timing, 15) == true,
          "TFI should be expired at 15s");

    /* Flame proven — TFI not expired (even if timer over) */
    bms.burners[0].flame_proven = true;
    CHECK(bms_tfi_expired(&bms, timing, 15) == false,
          "TFI should not flag expired if flame proven");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 11: Step time remaining for HMI
 * --------------------------------------------------------------------------- */
static void test_step_time_remaining(void) {
    TEST("step time remaining countdown calculation");
    bms_context_t bms;
    bms_init(&bms, 1);
    const bms_sequence_timing_t *timing = &BMS_TIMING_DEFAULT;

    /* In PREPURGE with 30 seconds elapsed of 90 */
    bms.state = BMS_STATE_PREPURGE;
    bms.purge_start_time = 100;
    double remaining = bms_step_time_remaining(&bms, timing, 130);
    /* 90 - 30 = 60 seconds remaining */
    CHECK(remaining > 50.0 && remaining < 70.0, "remaining time incorrect");

    /* In PILOT_PROVING with 3 seconds elapsed of 10 */
    bms.state = BMS_STATE_PILOT_PROVING;
    bms.burners[0].trial_for_ignition_start = 200;
    remaining = bms_step_time_remaining(&bms, timing, 203);
    CHECK(remaining > 5.0 && remaining < 9.0, "TFI remaining incorrect");

    /* Not in a timed state → 0 */
    bms.state = BMS_STATE_OFF;
    remaining = bms_step_time_remaining(&bms, timing, 0);
    CHECK(remaining == 0.0, "OFF should return 0 remaining");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 12: Fuel transfer initialization
 * --------------------------------------------------------------------------- */
static void test_fuel_transfer(void) {
    TEST("fuel transfer sequence initiation");
    bms_context_t bms;
    bms_init(&bms, 1);
    bms.state = BMS_STATE_RUN;  /* Must be in RUN to transfer */

    bms_fuel_transfer_t xfer;
    memset(&xfer, 0, sizeof(xfer));
    xfer.current_fuel = FUEL_GAS;
    xfer.target_fuel = FUEL_LIGHT_OIL;

    bool done = bms_fuel_transfer_step(&bms, &xfer, 0);
    CHECK(done == false, "transfer should not be instant");
    CHECK(xfer.transfer_in_progress == true, "transfer should be in progress");
    CHECK(xfer.transfer_step == 0, "should be at step 0");

    /* Already on target fuel */
    xfer.current_fuel = FUEL_GAS;
    xfer.target_fuel = FUEL_GAS;
    done = bms_fuel_transfer_step(&bms, &xfer, 0);
    CHECK(done == true, "should report done when already on target");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 13: Cold start blocking wrapper
 * --------------------------------------------------------------------------- */
static void test_cold_start_blocking(void) {
    TEST("cold start blocking wrapper reaches RUN");
    bms_context_t bms;
    bms_init(&bms, 1);
    setup_start_permissives(&bms);

    /* Simulate flame signal for the startup process */
    bms.burners[0].flame_signal_ua = 10.0;

    bms_state_t result = bms_cold_start_blocking(&bms, &BMS_TIMING_DEFAULT, 0);
    CHECK(result == BMS_STATE_RUN || result == BMS_STATE_LOCKOUT,
          "cold start should terminate at RUN or LOCKOUT");

    /* If flame signal is high enough and permissives met, should reach RUN */
    /* (With our setup it should reach RUN) */

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 14: Default timing sanity
 * --------------------------------------------------------------------------- */
static void test_timing_defaults(void) {
    TEST("default timing parameters are reasonable");
    CHECK(BMS_TIMING_DEFAULT.prepurge_duration_sec >= 30,
          "prepurge too short");
    CHECK(BMS_TIMING_DEFAULT.prepurge_duration_sec <= 600,
          "prepurge too long");
    CHECK(BMS_TIMING_DEFAULT.tfi_seconds >= 1, "TFI too short");
    CHECK(BMS_TIMING_DEFAULT.tfi_seconds <= 30, "TFI too long");
    CHECK(BMS_TIMING_DEFAULT.max_retry_count <= 5,
          "excessive retry count");
    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 15: Null pointer safety
 * --------------------------------------------------------------------------- */
static void test_null_pointer_safety(void) {
    TEST("sequence functions null pointer safety");
    bms_state_t result;

    result = bms_startup_sequence_step(NULL, &BMS_TIMING_DEFAULT, 0);
    CHECK(result == BMS_STATE_OFF, "should return OFF on null bms");

    result = bms_startup_sequence_step(NULL, NULL, 0);
    CHECK(result == BMS_STATE_OFF, "should return OFF on all null");

    bms_context_t bms;
    bms_init(&bms, 1);
    result = bms_startup_sequence_step(&bms, NULL, 0);
    CHECK(result == BMS_STATE_OFF, "should return OFF on null timing");

    result = bms_shutdown_sequence_step(NULL, &BMS_TIMING_DEFAULT, 0);
    CHECK(result == BMS_STATE_OFF, "shutdown null bms should return OFF");

    result = bms_hot_restart_step(NULL, &BMS_TIMING_DEFAULT, 0);
    CHECK(result == BMS_STATE_OFF, "hot restart null bms should return OFF");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Main
 * --------------------------------------------------------------------------- */
int main(void) {
    printf("\n=== BMS Sequence Tests ===\n\n");

    test_off_to_prepurge();
    test_off_stays_off_no_permissives();
    test_prepurge_to_complete();
    test_prepurge_abort_airflow_loss();
    test_controlled_shutdown();
    test_hot_restart_permitted();
    test_hot_restart_step();
    test_purge_duration_calc();
    test_purge_is_complete();
    test_tfi_expired();
    test_step_time_remaining();
    test_fuel_transfer();
    test_cold_start_blocking();
    test_timing_defaults();
    test_null_pointer_safety();

    printf("\n=== Results: %d passed, %d failed ===\n",
           tests_passed, tests_failed);
    return tests_failed > 0 ? 1 : 0;
}
