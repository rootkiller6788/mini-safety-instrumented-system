/*
 * test_iec61511.c ? Comprehensive Tests for IEC 61511 SIS Module
 *
 * Tests cover:
 *   L1: SIL level determination, PFD/RRF conversions
 *   L2: SIF initialization, validation
 *   L3: Voting architecture parsing and analysis
 *   L4: Architectural constraints (HFT per IEC 61508-2)
 *   L5: PFD_avg calculations for all architectures
 *   L6: Full SIF verification
 *   L7: LOPA scenario computation
 *   L8: Markov model construction and solution
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <assert.h>

/* Include all module headers */
#include "iec61511_sil.h"
#include "iec61511_sif.h"
#include "iec61511_pfdavg.h"
#include "iec61511_lifecycle.h"
#include "iec61511_lopa.h"
#include "iec61511_voting.h"
#include "iec61511_hazard.h"
#include "iec61511_markov.h"

static int tests_passed = 0;
static int tests_failed = 0;
static int tests_total  = 0;

#define TEST(name) do { \
    tests_total++; \
    printf("  TEST %3d: %-55s ", tests_total, name); \
} while(0)

#define PASS() do { \
    printf("PASS\n"); \
    tests_passed++; \
} while(0)

#define FAIL(msg) do { \
    printf("FAIL ? %s\n", msg); \
    tests_failed++; \
} while(0)

#define ASSERT_EQ_INT(expected, actual, msg) do { \
    if ((expected) != (actual)) { \
        printf("FAIL ? %s (expected %d, got %d)\n", msg, (int)(expected), (int)(actual)); \
        tests_failed++; \
        return; \
    } \
} while(0)

#define ASSERT_NEAR(expected, actual, tol, msg) do { \
    double __e = (expected); double __a = (actual); \
    if (fabs(__e - __a) > (tol)) { \
        printf("FAIL ? %s (expected %.6e, got %.6e)\n", msg, __e, __a); \
        tests_failed++; \
        return; \
    } \
} while(0)

#define ASSERT_TRUE(cond, msg) do { \
    if (!(cond)) { \
        printf("FAIL ? %s\n", msg); \
        tests_failed++; \
        return; \
    } \
} while(0)

#define CHECK_PASS() PASS()

/* ????????????????????????????????????????????????????????????????????????????
   L1: SIL Definitions Tests
   ???????????????????????????????????????????????????????????????????????????? */

static void test_sil_from_pfd_sil1(void) {
    TEST("SIL from PFD=5e-2 ? SIL 1");
    iec61511_sil_level_t r = iec61511_sil_from_pfd(5.0e-2);
    ASSERT_EQ_INT(IEC61511_SIL_1, r, "PFD=5e-2 should be SIL 1");
    CHECK_PASS();
}

static void test_sil_from_pfd_sil2(void) {
    TEST("SIL from PFD=5e-3 ? SIL 2");
    iec61511_sil_level_t r = iec61511_sil_from_pfd(5.0e-3);
    ASSERT_EQ_INT(IEC61511_SIL_2, r, "PFD=5e-3 should be SIL 2");
    CHECK_PASS();
}

static void test_sil_from_pfd_sil3(void) {
    TEST("SIL from PFD=5e-4 ? SIL 3");
    iec61511_sil_level_t r = iec61511_sil_from_pfd(5.0e-4);
    ASSERT_EQ_INT(IEC61511_SIL_3, r, "PFD=5e-4 should be SIL 3");
    CHECK_PASS();
}

static void test_sil_from_pfd_sil4(void) {
    TEST("SIL from PFD=5e-5 ? SIL 4");
    iec61511_sil_level_t r = iec61511_sil_from_pfd(5.0e-5);
    ASSERT_EQ_INT(IEC61511_SIL_4, r, "PFD=5e-5 should be SIL 4");
    CHECK_PASS();
}

static void test_sil_from_pfd_none(void) {
    TEST("SIL from PFD=0.5 ? SIL_NONE");
    iec61511_sil_level_t r = iec61511_sil_from_pfd(0.5);
    ASSERT_EQ_INT(IEC61511_SIL_NONE, r, "PFD=0.5 should be SIL_NONE");
    CHECK_PASS();
}

static void test_sil_from_pfd_boundaries(void) {
    TEST("SIL from PFD boundary values");
    /* SIL 1 upper boundary: just below 1e-1 */
    ASSERT_EQ_INT(IEC61511_SIL_1, iec61511_sil_from_pfd(9.99e-2), "9.99e-2 ? SIL1");
    /* SIL 2 boundary: just below 1e-2 */
    ASSERT_EQ_INT(IEC61511_SIL_2, iec61511_sil_from_pfd(9.99e-3), "9.99e-3 ? SIL2");
    /* SIL 3 boundary: just below 1e-3 */
    ASSERT_EQ_INT(IEC61511_SIL_3, iec61511_sil_from_pfd(9.99e-4), "9.99e-4 ? SIL3");
    /* SIL 4 boundary: just below 1e-4 */
    ASSERT_EQ_INT(IEC61511_SIL_4, iec61511_sil_from_pfd(9.99e-5), "9.99e-5 ? SIL4");
    /* NaN check */
    ASSERT_EQ_INT(IEC61511_SIL_NONE, iec61511_sil_from_pfd(NAN), "NaN ? SIL_NONE");
    CHECK_PASS();
}

static void test_pfd_rrf_conversion(void) {
    TEST("PFD ? RRF conversion");
    /* RRF = 1/PFD */
    double rrf = iec61511_pfd_to_rrf(1.0e-2);
    ASSERT_NEAR(100.0, rrf, 0.01, "PFD=1e-2 ? RRF=100");

    double pfd = iec61511_rrf_to_pfd(1000.0);
    ASSERT_NEAR(1.0e-3, pfd, 1e-6, "RRF=1000 ? PFD=1e-3");

    /* Edge case: PFD=0 */
    ASSERT_TRUE(iec61511_pfd_to_rrf(0.0) > 1e100, "PFD=0 ? huge RRF");
    CHECK_PASS();
}

static void test_sil_validate_pfd(void) {
    TEST("SIL PFD validation");
    ASSERT_TRUE(iec61511_sil_validate_pfd(IEC61511_SIL_2, 5.0e-3), "SIL2 with PFD=5e-3");
    ASSERT_TRUE(!iec61511_sil_validate_pfd(IEC61511_SIL_2, 2.0e-2), "SIL2 fails with PFD=2e-2");
    ASSERT_TRUE(iec61511_sil_validate_pfd(IEC61511_SIL_NONE, 0.1), "SIL_NONE always passes");
    CHECK_PASS();
}

static void test_sil_hft_constraints(void) {
    TEST("SIL HFT architectural constraints");
    int hft;

    /* SIL 1, Type A, SFF>99% ? HFT 0 */
    ASSERT_TRUE(iec61511_sil_get_hft(IEC61511_SIL_1, 0.995, IEC61511_TYPE_A, &hft), "SIL1 TypeA SFF>99% achievable");
    ASSERT_EQ_INT(0, hft, "HFT should be 0");

    /* SIL 3, Type B, SFF 90-99% ? HFT 1 */
    ASSERT_TRUE(iec61511_sil_get_hft(IEC61511_SIL_3, 0.95, IEC61511_TYPE_B, &hft), "SIL3 TypeB SFF>90% achievable");
    ASSERT_EQ_INT(1, hft, "HFT should be 1");

    /* SIL 4, Type B, SFF>99% ? not achievable */
    ASSERT_TRUE(!iec61511_sil_get_hft(IEC61511_SIL_4, 0.995, IEC61511_TYPE_B, &hft), "SIL4 TypeB not achievable");
    ASSERT_EQ_INT(-1, hft, "HFT should be -1 (not achievable)");
    CHECK_PASS();
}

/* ????????????????????????????????????????????????????????????????????????????
   L2: SIF Tests
   ???????????????????????????????????????????????????????????????????????????? */

static void test_sif_init_validation(void) {
    TEST("SIF initialization and validation");
    iec61511_sif_t sif;
    iec61511_sif_init(&sif, "SIF-001", IEC61511_SIL_2, IEC61511_DEMAND_LOW);

    ASSERT_TRUE(strcmp(sif.tag, "SIF-001") == 0, "Tag set correctly");
    ASSERT_EQ_INT(IEC61511_SIL_2, sif.target_sil, "SIL target correct");
    ASSERT_TRUE(iec61511_sif_validate(&sif), "Default SIF should validate");
    CHECK_PASS();
}

static void test_sif_sensor_defaults(void) {
    TEST("SIF sensor subsystem defaults");
    iec61511_sensor_subsystem_t sensor;
    int ok = iec61511_sif_set_sensor_defaults(&sensor, "1oo2");
    ASSERT_TRUE(ok, "1oo2 parsing should succeed");
    ASSERT_EQ_INT(2, sensor.num_sensors, "1oo2 ? 2 sensors");
    ASSERT_EQ_INT(1, sensor.voting_m, "1oo2 ? M=1");
    ASSERT_EQ_INT(2, sensor.voting_n, "1oo2 ? N=2");

    /* Invalid voting string */
    ASSERT_TRUE(!iec61511_sif_set_sensor_defaults(&sensor, "5oo1"), "Invalid '5oo1' should fail");
    CHECK_PASS();
}

static void test_sif_fe_defaults(void) {
    TEST("SIF final element defaults (with PST)");
    iec61511_final_element_subsystem_t fe;
    int ok = iec61511_sif_set_fe_defaults(&fe, "1oo2");
    ASSERT_TRUE(ok, "FE 1oo2 should succeed");
    ASSERT_EQ_INT(2, fe.num_elements, "1oo2 ? 2 elements");
    ASSERT_TRUE(fe.partial_stroke_testing, "PST should be enabled by default");
    ASSERT_NEAR(0.60, fe.pst_coverage, 0.01, "PST coverage ? 0.60");
    CHECK_PASS();
}

/* ????????????????????????????????????????????????????????????????????????????
   L3/L5: Voting Analysis & PFD_avg Tests
   ???????????????????????????????????????????????????????????????????????????? */

static void test_voting_parse(void) {
    TEST("Voting string parsing");
    iec61511_voting_arch_t arch;

    ASSERT_TRUE(iec61511_voting_parse("1oo1", &arch), "Parse '1oo1'");
    ASSERT_EQ_INT(1, arch.m, "1oo1 ? M=1");
    ASSERT_EQ_INT(1, arch.n, "1oo1 ? N=1");

    ASSERT_TRUE(iec61511_voting_parse("2oo3", &arch), "Parse '2oo3'");
    ASSERT_EQ_INT(2, arch.m, "2oo3 ? M=2");
    ASSERT_EQ_INT(3, arch.n, "2oo3 ? N=3");

    ASSERT_TRUE(iec61511_voting_parse("1oo2D", &arch), "Parse '1oo2D'");
    ASSERT_TRUE(arch.has_diagnostics, "1oo2D ? has_diagnostics=1");

    /* Invalid */
    ASSERT_TRUE(!iec61511_voting_parse("xoo2", &arch), "Invalid 'xoo2'");
    ASSERT_TRUE(!iec61511_voting_parse("0oo1", &arch), "Invalid '0oo1'");
    CHECK_PASS();
}

static void test_pfd_1oo1(void) {
    TEST("PFD_avg for 1oo1: ?=1e-6, TI=8760h");
    iec61511_pfd_result_t res;
    iec61511_pfd_1oo1(1.0e-6, 8760, &res);
    /* Expected: ?*TI/2 = 1e-6 * 8760 / 2 = 0.00438 */
    ASSERT_NEAR(0.00438, res.pfd_total, 1e-5, "PFD_avg 1oo1 ?=1e-6 TI=8760");
    CHECK_PASS();
}

static void test_pfd_1oo2(void) {
    TEST("PFD_avg for 1oo2: ?=1e-6, TI=8760h, ?=0.05");
    iec61511_pfd_result_t res;
    iec61511_pfd_1oo2(1.0e-6, 8760, 0.05, &res);
    /* Independent: (?*TI)?/3 = (0.00876)?/3 ? 2.56e-5
     * CCF: ?*?*TI/2 = 0.05*0.00876/2 ? 2.19e-4
     * Total ? 2.45e-4 */
    ASSERT_NEAR(2.45e-4, res.pfd_total, 5e-6, "PFD_avg 1oo2 with CCF");
    ASSERT_TRUE(res.pfd_total < 1.0e-3, "PFD should be < 1e-3 (SIL 3 capable)");
    CHECK_PASS();
}

static void test_pfd_2oo3(void) {
    TEST("PFD_avg for 2oo3: ?=1e-6, TI=8760h, ?=0.05");
    iec61511_pfd_result_t res;
    iec61511_pfd_2oo3(1.0e-6, 8760, 0.05, &res);
    /* Independent: (?*TI)? = 7.67e-5
     * CCF: ?*?*TI/2 = 2.19e-4
     * Total ? 2.96e-4 */
    ASSERT_NEAR(2.96e-4, res.pfd_total, 5e-5, "PFD_avg 2oo3");
    CHECK_PASS();
}

static void test_voting_sff(void) {
    TEST("Safe Failure Fraction calculation");
    double sff = iec61511_voting_sff(1.0e-7, 4.0e-7, 8.0e-7);
    /* SFF = (1e-7 + 4e-7) / (1e-7 + 4e-7 + 8e-7) = 5/13 ? 0.3846 */
    ASSERT_NEAR(0.3846, sff, 0.01, "SFF ? 0.3846");
    CHECK_PASS();
}

static void test_voting_dc(void) {
    TEST("Diagnostic Coverage calculation");
    double dc = iec61511_voting_diagnostic_coverage(4.0e-7, 8.0e-7);
    /* DC = 4e-7 / (4e-7 + 8e-7) = 1/3 ? 0.333 */
    ASSERT_NEAR(0.333, dc, 0.01, "DC ? 0.333");
    CHECK_PASS();
}

/* ????????????????????????????????????????????????????????????????????????????
   L6: Full SIF Verification Test
   ???????????????????????????????????????????????????????????????????????????? */

static void test_full_sif_verification(void) {
    TEST("Full SIF verification (SIL 2 overpressure protection)");
    iec61511_sif_t sif;
    iec61511_sif_init(&sif, "PSH-100A", IEC61511_SIL_2, IEC61511_DEMAND_LOW);

    /* Configure subsystems */
    iec61511_sif_set_sensor_defaults(&sif.sensor, "1oo2");
    iec61511_sif_set_ls_defaults(&sif.logic_solver, 3);
    iec61511_sif_set_fe_defaults(&sif.final_element, "1oo1");

    /* Run verification */
    iec61511_verify_sif(&sif);

    ASSERT_TRUE(sif.pfd_total > 0.0, "Total PFD should be positive");
    ASSERT_TRUE(sif.pfd_total < 1.0e-2, "PFD should meet SIL 2");
    ASSERT_TRUE(sif.sil_verified, "SIL 2 should be verified");

    /* Sensor subsystem should dominate PFD (higher failure rates) */
    ASSERT_TRUE(sif.pfd_sensor > sif.pfd_ls, "Sensor PFD > Logic Solver PFD");

    printf("  ?? SIF Results ??\n");
    printf("     Sensor PFD:        %.3e\n", sif.pfd_sensor);
    printf("     Logic Solver PFD:  %.3e\n", sif.pfd_ls);
    printf("     Final Element PFD: %.3e\n", sif.pfd_fe);
    printf("     Total PFD:         %.3e\n", sif.pfd_total);
    printf("     Achieved RRF:      %.0f\n", sif.rrf_achieved);
    printf("     SIL Verified:      %s\n", sif.sil_verified ? "YES" : "NO");
    CHECK_PASS();
}

/* ????????????????????????????????????????????????????????????????????????????
   L7: LOPA Test
   ???????????????????????????????????????????????????????????????????????????? */

static void test_lopa_scenario(void) {
    TEST("LOPA scenario computation");
    iec61511_lopa_t lopa;
    iec61511_lopa_init(&lopa, "HAZOP-2024-001", "Reactor R-101");

    int idx = iec61511_lopa_add_scenario(&lopa,
        "High pressure in reactor due to cooling failure",
        IEC61511_SEVERITY_SEVERE);
    ASSERT_TRUE(idx >= 0, "Scenario added");

    iec61511_lopa_scenario_t *s = &lopa.scenarios[idx];
    s->init_event_frequency = 0.1;   /* 1 per 10 years */
    s->prob_person_present  = 0.8;   /* 80% occupancy */
    s->prob_ignition        = 0.1;
    s->prob_fatality        = 0.5;

    /* Add existing IPLs */
    iec61511_lopa_add_ipl(s, IEC61511_IPL_BPCS, 1.0e-2, "BPCS pressure control loop");
    iec61511_lopa_add_ipl(s, IEC61511_IPL_PRV, 1.0e-2, "Pressure relief valve");

    iec61511_lopa_compute(s);

    printf("  ?? LOPA Results ??\n");
    printf("     Unmitigated risk:  %.2e /year\n", s->unmitigated_risk);
    printf("     Mitigated risk:    %.2e /year\n", s->mitigated_risk);
    printf("     Tolerable freq:    %.2e /year\n", s->tolerable_frequency);
    printf("     Required SIF PFD:  %.2e\n", s->required_sif_pfd);

    iec61511_sil_level_t req_sil = iec61511_sil_from_pfd(s->required_sif_pfd);
    printf("     Required SIL:      %d\n", (int)req_sil);

    ASSERT_TRUE(s->mitigated_risk < s->unmitigated_risk, "IPLs should reduce risk");

    iec61511_lopa_free(&lopa);
    CHECK_PASS();
}

/* ????????????????????????????????????????????????????????????????????????????
   L8: Markov Model Test
   ???????????????????????????????????????????????????????????????????????????? */

static void test_markov_1oo1(void) {
    TEST("Markov model: 1oo1 architecture");
    iec61511_markov_model_t *model = iec61511_markov_create(2, 8760.0);
    ASSERT_TRUE(model != NULL, "Model allocation");

    iec61511_markov_build_1oo1(model, 1.0e-6);

    /* Solve transient over 1 year to get meaningful PFD */
    int steps = iec61511_markov_solve_transient(model, 8760.0, 100.0);
    ASSERT_TRUE(steps > 0, "Transient solution should produce steps");

    iec61511_markov_result_t result;
    iec61511_markov_compute_pfd(model, &result);

    printf("  -- Markov 1oo1 Results --\n");
    printf("     PFD_avg (trans):   %.6e\n", result.pfd_avg);
    printf("     PFD at TI:         %.6e\n", result.pfd_at_ti);

    ASSERT_TRUE(result.pfd_avg < 1.0e-2, "PFD should be < 1e-2 (SIL 2)");
    ASSERT_TRUE(result.pfd_avg > 0.0, "PFD should be > 0");

    iec61511_markov_free(model);
    CHECK_PASS();
}

static void test_markov_1oo2(void) {
    TEST("Markov model: 1oo2 architecture with CCF");
    iec61511_markov_model_t *model = iec61511_markov_create(3, 8760.0);
    ASSERT_TRUE(model != NULL, "Model allocation");

    iec61511_markov_build_1oo2(model, 1.0e-6, 0.05);

    /* Transient solution over 1 year */
    int steps = iec61511_markov_solve_transient(model, 8760.0, 100.0);
    ASSERT_TRUE(steps > 0, "Transient solution should produce steps");

    iec61511_markov_result_t result;
    iec61511_markov_compute_pfd(model, &result);

    printf("  ?? Markov 1oo2 Results ??\n");
    printf("     PFD_avg (trans):   %.6e\n", result.pfd_avg);
    printf("     PFD at TI:         %.6e\n", result.pfd_at_ti);
    printf("     MTTF dangerous:    %.2f years\n", result.mttf_dangerous);

    ASSERT_TRUE(result.pfd_avg < 1.0e-2, "1oo2 should meet SIL 2");
    ASSERT_TRUE(result.pfd_avg > 0.0, "PFD should be > 0");

    iec61511_markov_free(model);
    CHECK_PASS();
}

/* ????????????????????????????????????????????????????????????????????????????
   Lifecycle & Hazard Tests (L1-L4 coverage)
   ???????????????????????????????????????????????????????????????????????????? */

static void test_lifecycle_phase_ordering(void) {
    TEST("SIS lifecycle phase ordering validation");
    iec61511_lifecycle_t lc;
    iec61511_lifecycle_init(&lc, "Project Alpha", "SIS-HIPS-001");

    /* Start and complete phases in order */
    int ok;
    ok = iec61511_lifecycle_phase_start(&lc, IEC61511_PHASE_HAZARD_RISK_ASSESS);
    ASSERT_TRUE(ok, "Phase 0 start");
    ok = iec61511_lifecycle_phase_complete(&lc, IEC61511_PHASE_HAZARD_RISK_ASSESS);
    ASSERT_TRUE(ok, "Phase 0 complete");
    lc.phases[IEC61511_PHASE_HAZARD_RISK_ASSESS].fsa_completed = 1;

    ok = iec61511_lifecycle_phase_start(&lc, IEC61511_PHASE_PROTECTION_LAYERS);
    ASSERT_TRUE(ok, "Phase 1 start");
    ok = iec61511_lifecycle_phase_complete(&lc, IEC61511_PHASE_PROTECTION_LAYERS);
    ASSERT_TRUE(ok, "Phase 1 complete");
    lc.phases[IEC61511_PHASE_PROTECTION_LAYERS].fsa_completed = 1;

    /* Validate ordering */
    ASSERT_TRUE(iec61511_lifecycle_validate(&lc), "Phase ordering should be valid");

    /* Next phase */
    iec61511_lifecycle_phase_t next = iec61511_lifecycle_get_next_phase(&lc);
    ASSERT_EQ_INT(IEC61511_PHASE_SAFETY_REQ_SPEC, next, "Next phase should be SRS");

    iec61511_lifecycle_free(&lc);
    CHECK_PASS();
}

static void test_hazard_risk_matrix(void) {
    TEST("HAZOP risk matrix assessment");
    iec61511_hazard_analysis_t ha;
    iec61511_hazard_init(&ha, "Ethylene Cracker Unit", "P&ID-EC-202");

    iec61511_hazard_add_node(&ha, "C-101 Compressor");

    iec61511_hazard_deviation_t dev;
    memset(&dev, 0, sizeof(dev));
    strncpy(dev.node, "C-101", sizeof(dev.node)-1);
    strncpy(dev.parameter, "Pressure", sizeof(dev.parameter)-1);
    dev.guide_word = IEC61511_GUIDE_MORE;
    strncpy(dev.cause, "Discharge valve fails closed", sizeof(dev.cause)-1);
    strncpy(dev.consequence, "Overpressure ? potential rupture ? fire/explosion",
            sizeof(dev.consequence)-1);
    dev.likelihood = IEC61511_LIKELIHOOD_POSSIBLE;
    dev.severity   = IEC61511_SEVERITY_LEVEL_CATASTROPHIC;

    iec61511_hazard_add_deviation(&ha, &dev);
    iec61511_hazard_evaluate(&ha.deviations[0]);

    /* Likelihood=3 ? Severity=5 ? risk score 15 ? HIGH risk */
    ASSERT_EQ_INT(IEC61511_RISK_HIGH, ha.deviations[0].risk_category,
                  "Risk should be HIGH for 3?5 matrix");

    int sif_count = iec61511_hazard_count_sif_required(&ha);
    printf("  SIF-requiring deviations: %d\n", sif_count);
    printf("  Required SIL: %d\n", (int)ha.deviations[0].required_sil);

    iec61511_hazard_free(&ha);
    CHECK_PASS();
}

/* ????????????????????????????????????????????????????????????????????????????
   Main
   ???????????????????????????????????????????????????????????????????????????? */

int main(void)
{
    printf("???????????????????????????????????????????????????????????\n");
    printf("  mini-iec61511-sis-process-industry ? Test Suite\n");
    printf("  Reference: IEC 61511-1:2016, IEC 61508-6:2010\n");
    printf("???????????????????????????????????????????????????????????\n\n");

    printf("?? L1: SIL Definitions ??\n");
    test_sil_from_pfd_sil1();
    test_sil_from_pfd_sil2();
    test_sil_from_pfd_sil3();
    test_sil_from_pfd_sil4();
    test_sil_from_pfd_none();
    test_sil_from_pfd_boundaries();
    test_pfd_rrf_conversion();
    test_sil_validate_pfd();
    test_sil_hft_constraints();

    printf("\n?? L2: SIF ??\n");
    test_sif_init_validation();
    test_sif_sensor_defaults();
    test_sif_fe_defaults();

    printf("\n?? L3/L5: Voting & PFD_avg ??\n");
    test_voting_parse();
    test_pfd_1oo1();
    test_pfd_1oo2();
    test_pfd_2oo3();
    test_voting_sff();
    test_voting_dc();

    printf("\n?? L6: SIF Verification ??\n");
    test_full_sif_verification();

    printf("\n?? L7: LOPA ??\n");
    test_lopa_scenario();

    printf("\n?? L8: Markov Models ??\n");
    test_markov_1oo1();
    test_markov_1oo2();

    printf("\n?? Lifecycle & Hazard ??\n");
    test_lifecycle_phase_ordering();
    test_hazard_risk_matrix();

    printf("\n???????????????????????????????????????????????????????????\n");
    printf("  Results: %d/%d passed, %d failed\n",
           tests_passed, tests_total, tests_failed);
    printf("???????????????????????????????????????????????????????????\n");

    return (tests_failed == 0) ? 0 : 1;
}
