/**
 * @file tests/test_bms_safety.c
 * @brief Tests for BMS Safety Functions — MFT, ESD, Reset, Valve Proving
 *
 * Tests the safety-instrumented functions that protect the furnace/boiler.
 * Each test verifies one specific safety requirement per NFPA 85 / IEC 61511.
 *
 * Knowledge Coverage: L4 (IEC 61508/61511 verification)
 *                     L6 (Canonical safety problem validation)
 */

#include "bms_core.h"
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

/* ---------------------------------------------------------------------------
 * Test 1: MFT closes all valves on all burners
 * --------------------------------------------------------------------------- */
static void test_mft_closes_all_valves(void) {
    TEST("MFT closes all fuel valves");
    bms_context_t bms;
    bms_init(&bms, 3);

    /* Set burners in RUN state with open valves */
    bms.state = BMS_STATE_RUN;
    for (uint32_t i = 0; i < 3; i++) {
        bms.burners[i].in_service = true;
        bms.burners[i].main_fuel_valve_open = true;
        bms.burners[i].pilot_valve_open = true;
        bms.burners[i].igniter_energized = true;
        bms.burners[i].flame_proven = true;
    }

    /* Execute MFT */
    bms_execute_master_fuel_trip(&bms, LOCKOUT_FLAME_FAILURE, 100);

    /* Verify ALL burner valves are closed */
    for (uint32_t i = 0; i < 3; i++) {
        CHECK(bms.burners[i].main_fuel_valve_open == false,
              "main fuel valve not closed");
        CHECK(bms.burners[i].pilot_valve_open == false,
              "pilot valve not closed");
        CHECK(bms.burners[i].igniter_energized == false,
              "igniter not de-energised");
        CHECK(bms.burners[i].flame_proven == false,
              "flame proven not cleared");
    }

    /* Verify state transition */
    CHECK(bms.state == BMS_STATE_LOCKOUT, "not in LOCKOUT after MFT");
    CHECK(bms.flame_failure_trip == true, "flame failure flag not set");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 2: MFT with null pointer safety
 * --------------------------------------------------------------------------- */
static void test_mft_null_pointer(void) {
    TEST("MFT null pointer safety");
    bms_execute_master_fuel_trip(NULL, LOCKOUT_NONE, 0);
    /* Must not crash — just return */
    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 3: Emergency shutdown behaviour
 * --------------------------------------------------------------------------- */
static void test_emergency_shutdown(void) {
    TEST("emergency shutdown de-energises everything");
    bms_context_t bms;
    bms_init(&bms, 2);

    /* Preconditions: RUN state with everything running */
    bms.state = BMS_STATE_RUN;
    bms.combustion_air.fd_fan_running = true;
    bms.combustion_air.damper_position = 0.8;
    bms.burners[0].in_service = true;
    bms.burners[0].main_fuel_valve_open = true;
    bms.burners[0].pilot_valve_open = true;
    bms.burners[0].igniter_energized = true;
    bms.burners[0].flame_proven = true;

    /* Execute ESD */
    bms_emergency_shutdown(&bms, 200);

    /* Verify all de-energised */
    CHECK(bms.burners[0].main_fuel_valve_open == false, "main valve open after ESD");
    CHECK(bms.burners[0].pilot_valve_open == false, "pilot valve open after ESD");
    CHECK(bms.burners[0].igniter_energized == false, "igniter energised after ESD");
    CHECK(bms.combustion_air.fd_fan_running == false, "fan still running after ESD");
    CHECK(bms.emergency_stop_active == true, "emergency stop not set");
    CHECK(bms.state == BMS_STATE_SAFETY_SHUTDOWN, "not in SAFETY_SHUTDOWN");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 4: Manual reset — refuses when trip conditions active
 * --------------------------------------------------------------------------- */
static void test_manual_reset_refuses_active_trips(void) {
    TEST("manual reset rejects active trip conditions");
    bms_context_t bms;
    bms_init(&bms, 1);

    /* Put in LOCKOUT with active trip */
    bms.state = BMS_STATE_LOCKOUT;
    bms.emergency_stop_active = true;  /* Still active */

    bool reset_ok = bms_manual_reset(&bms);
    CHECK(reset_ok == false, "reset accepted with active emergency stop");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 5: Manual reset succeeds when all trips clear
 * --------------------------------------------------------------------------- */
static void test_manual_reset_succeeds_clear(void) {
    TEST("manual reset succeeds with all trips cleared");
    bms_context_t bms;
    bms_init(&bms, 1);

    /* Put in LOCKOUT — all trip sources clear */
    bms.state = BMS_STATE_LOCKOUT;
    bms.emergency_stop_active = false;
    bms.flame_failure_trip = false;
    bms.low_water_cutoff = false;
    bms.high_steam_pressure = false;
    bms.fuel_gas_main.current_inwc = 7.0;  /* Good pressure */

    bool reset_ok = bms_manual_reset(&bms);
    CHECK(reset_ok == true, "reset rejected with clear trip conditions");
    CHECK(bms.state == BMS_STATE_OFF, "not in OFF after reset");
    CHECK(bms.purge_complete == false, "purge still marked complete");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 6: Valve proving — passing case
 * --------------------------------------------------------------------------- */
static void test_valve_proving_pass(void) {
    TEST("valve proving test passes with low leak rate");
    /* 0.1 psig drop over 300 seconds = 0.02 psig/min → well under 0.1 limit */
    bool pass = bms_valve_proving_test(30.0, 29.9, 300, 0.1);
    CHECK(pass == true, "valve test failed with acceptable leak rate");
    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 7: Valve proving — failing case
 * --------------------------------------------------------------------------- */
static void test_valve_proving_fail(void) {
    TEST("valve proving test fails with high leak rate");
    /* 5 psig drop over 60 seconds = 5 psig/min → over 0.1 limit */
    bool pass = bms_valve_proving_test(30.0, 25.0, 60, 0.1);
    CHECK(pass == false, "valve test passed with excessive leak rate");
    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 8: Safe state verification
 * --------------------------------------------------------------------------- */
static void test_verify_safe_state(void) {
    TEST("safe state verification after MFT");
    bms_context_t bms;
    bms_init(&bms, 2);

    /* Initial state: OFF = safe */
    CHECK(bms_verify_safe_state(&bms) == true, "OFF not recognised as safe");

    /* After MFT: should be safe */
    bms_execute_master_fuel_trip(&bms, LOCKOUT_FLAME_FAILURE, 100);
    CHECK(bms_verify_safe_state(&bms) == true, "post-MFT not recognised as safe");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 9: Unsafe state detection
 * --------------------------------------------------------------------------- */
static void test_detect_unsafe_state(void) {
    TEST("unsafe state detection with open fuel valve");
    bms_context_t bms;
    bms_init(&bms, 1);

    /* Manually set a valve open */
    bms.burners[0].main_fuel_valve_open = true;
    CHECK(bms_verify_safe_state(&bms) == false, "open valve not detected as unsafe");

    /* Fix it */
    bms.burners[0].main_fuel_valve_open = false;
    bms.burners[0].igniter_energized = true;
    CHECK(bms_verify_safe_state(&bms) == false, "energised igniter not detected as unsafe");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 10: Safety availability bounds
 * --------------------------------------------------------------------------- */
static void test_safety_availability(void) {
    TEST("safety availability domain checks");
    double sa = bms_safety_availability(0.001);  /* PFDavg = 10^-3 */
    CHECK(fabs(sa - 0.999) < 1e-9, "SA for SIL2 incorrect");

    sa = bms_safety_availability(0.0);
    CHECK(fabs(sa - 1.0) < 1e-9, "SA for perfect safety incorrect");

    sa = bms_safety_availability(1.0);
    CHECK(fabs(sa - 0.0) < 1e-9, "SA for zero safety incorrect");

    /* Invalid inputs */
    sa = bms_safety_availability(-0.1);
    CHECK(sa < 0.0, "negative PFDavg should return error");
    sa = bms_safety_availability(1.5);
    CHECK(sa < 0.0, "PFDavg > 1 should return error");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 11: Max proof test interval
 * --------------------------------------------------------------------------- */
static void test_max_proof_test_interval(void) {
    TEST("maximum proof test interval calculation");
    /* Target SIL2: PFDavg < 1e-3, lambda_du = 5e-7 */
    double ti_max = bms_max_proof_test_interval(1e-3, 5e-7);
    CHECK(ti_max > 0.0, "negative proof test interval");
    /* Expected: 2 * 1e-3 / 5e-7 = 4000 hours */
    CHECK(fabs(ti_max - 4000.0) < 1.0, "TI_max calculation incorrect");

    /* Invalid: target = 0 */
    ti_max = bms_max_proof_test_interval(0.0, 5e-7);
    CHECK(ti_max < 0.0, "should reject zero target");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 12: SIL to integer mapping
 * --------------------------------------------------------------------------- */
static void test_sil_to_int(void) {
    TEST("SIL to integer conversion");
    CHECK(bms_sil_to_int(SIL_NONE) == 0, "SIL_NONE != 0");
    CHECK(bms_sil_to_int(SIL_1) == 1, "SIL_1 != 1");
    CHECK(bms_sil_to_int(SIL_2) == 2, "SIL_2 != 2");
    CHECK(bms_sil_to_int(SIL_3) == 3, "SIL_3 != 3");
    CHECK(bms_sil_to_int(SIL_4) == 4, "SIL_4 != 4");
    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 13: RRF calculation
 * --------------------------------------------------------------------------- */
static void test_rrf_calculation(void) {
    TEST("risk reduction factor calculation");
    double rrf = bms_calculate_rrf(0.001);
    CHECK(fabs(rrf - 1000.0) < 0.01, "RRF for SIL2 incorrect");

    rrf = bms_calculate_rrf(0.0001);
    CHECK(fabs(rrf - 10000.0) < 0.1, "RRF for SIL3 incorrect");

    /* Invalid */
    rrf = bms_calculate_rrf(0.0);
    CHECK(rrf < 0.0, "RRF for zero PFDavg should error");
    rrf = bms_calculate_rrf(2.0);
    CHECK(rrf < 0.0, "RRF for PFDavg > 1 should error");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 14: MTTF spurious for 1oo1
 * --------------------------------------------------------------------------- */
static void test_mttf_spurious_1oo1(void) {
    TEST("MTTF spurious 1oo1 calculation");
    /* lambda_s = 1e-6 per hour → MTTF = 1e6 hours */
    double mttf = bms_mttf_spurious_1oo1(1e-6);
    CHECK(fabs(mttf - 1e6) < 1000.0, "MTTF spurious 1oo1 incorrect");

    /* Invalid input */
    mttf = bms_mttf_spurious_1oo1(0.0);
    CHECK(mttf < 0.0, "should reject zero failure rate");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 15: MTTF spurious for 1oo2
 * --------------------------------------------------------------------------- */
static void test_mttf_spurious_1oo2(void) {
    TEST("MTTF spurious 1oo2 calculation");
    /* lambda_s = 1e-6, MTTR = 8h → STR ≈ 2 * 1e-12 * 8 = 1.6e-11
     * MTTF ≈ 6.25e10 hours */
    double mttf = bms_mttf_spurious_1oo2(1e-6, 8.0);
    CHECK(mttf > 0.0, "MTTF should be positive");
    /* 1oo2 MTTF should be much larger than 1oo1 */
    double mttf_1oo1 = bms_mttf_spurious_1oo1(1e-6);
    CHECK(mttf > mttf_1oo1, "1oo2 not better than 1oo1 for spurious trips");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test 16: Achieved SIL from PFDavg
 * --------------------------------------------------------------------------- */
static void test_compute_achieved_sil(void) {
    TEST("achieved SIL computation from PFDavg");
    CHECK(bms_compute_achieved_sil(5e-6) == SIL_4, "5e-6 not SIL4");
    CHECK(bms_compute_achieved_sil(5e-5) == SIL_3, "5e-5 not SIL3");
    CHECK(bms_compute_achieved_sil(5e-4) == SIL_2, "5e-4 not SIL2");
    CHECK(bms_compute_achieved_sil(5e-3) == SIL_1, "5e-3 not SIL1");
    CHECK(bms_compute_achieved_sil(0.1) == SIL_NONE, "0.1 not SIL_NONE");
    PASS();
}

/* ---------------------------------------------------------------------------
 * Main test runner
 * --------------------------------------------------------------------------- */
int main(void) {
    printf("\n=== BMS Safety Functions Tests ===\n\n");

    test_mft_closes_all_valves();
    test_mft_null_pointer();
    test_emergency_shutdown();
    test_manual_reset_refuses_active_trips();
    test_manual_reset_succeeds_clear();
    test_valve_proving_pass();
    test_valve_proving_fail();
    test_verify_safe_state();
    test_detect_unsafe_state();
    test_safety_availability();
    test_max_proof_test_interval();
    test_sil_to_int();
    test_rrf_calculation();
    test_mttf_spurious_1oo1();
    test_mttf_spurious_1oo2();
    test_compute_achieved_sil();

    printf("\n=== Results: %d passed, %d failed ===\n",
           tests_passed, tests_failed);
    return tests_failed > 0 ? 1 : 0;
}
