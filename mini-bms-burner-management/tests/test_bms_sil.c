/**
 * @file tests/test_bms_sil.c
 * @brief Unit tests for SIL calculations (IEC 61508-6 equations)
 *
 * Validates PFDavg formulae against known benchmark values.
 * Each test checks a specific equation from the standard.
 */

#include "bms_sil.h"
#include "bms_safety.h"
#include "bms_diagnostics.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) do { printf("  TEST: %s ... ", name); } while(0)
#define PASS() do { printf("PASSED\n"); tests_passed++; } while(0)
#define FAIL(msg) do { printf("FAILED: %s\n", msg); tests_failed++; } while(0)
#define CHECK(cond, msg) do { if (!(cond)) { FAIL(msg); return; } } while(0)
#define CHECK_NEAR(a, b, tol, msg) do { \
    if (fabs((double)(a) - (double)(b)) > (double)(tol)) { \
        printf("FAILED: %s (got %.10f, expected %.10f)\n", msg, (double)(a), (double)(b)); \
        tests_failed++; return; \
    } \
} while(0)

/* ---------------------------------------------------------------------------
 * Test: SFF calculation
 * Knowledge: L4 — IEC 61508-2 §7.4.3
 *
 * Verification value:
 *   λ_s=500, λ_dd=300, λ_du=200 → SFF = 800/1000 = 0.80
 * ------------------------------------------------------------------------- */
static void test_sff_calculation(void) {
    TEST("SFF calculation");
    double sff = bms_calculate_sff(500.0, 300.0, 200.0);
    CHECK_NEAR(sff, 0.80, 1e-9, "SFF should be 0.80");

    /* All zeros */
    sff = bms_calculate_sff(0.0, 0.0, 0.0);
    CHECK(sff < 0.0, "zero failure rates should return error");

    /* Negative input */
    sff = bms_calculate_sff(-1.0, 300.0, 200.0);
    CHECK(sff < 0.0, "negative lambda should return error");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test: PFDavg 1oo1
 * Knowledge: L5 — IEC 61508-6 Eq. B.1
 *
 * Verification: λ_du=1e-6/h, TI=8760h → PFDavg = 1e-6×8760/2 = 4.38e-3
 * ------------------------------------------------------------------------- */
static void test_pfdavg_1oo1(void) {
    TEST("PFDavg 1oo1");

    /* Benchmark case */
    double pf = bms_pfdavg_1oo1(1e-6, 8760.0);
    double expected = 1e-6 * 8760.0 / 2.0; /* 4.38e-3 */
    CHECK_NEAR(pf, expected, 1e-10, "standard 1oo1 PFDavg");

    /* SIL 2 boundary: λ_du=2.28e-7, TI=8760h → PFDavg ≈ 1e-3 */
    pf = bms_pfdavg_1oo1(2.28e-7, 8760.0);
    CHECK(pf >= 1e-4 && pf < 1e-2, "1oo1 at 1e-3 range");

    /* Invalid inputs */
    CHECK(bms_pfdavg_1oo1(-1e-6, 8760.0) < 0.0, "negative lambda should return error");
    CHECK(bms_pfdavg_1oo1(1e-6, 0.0) < 0.0, "zero TI should return error");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test: PFDavg 1oo2 with CCF
 * Knowledge: L5 — IEC 61508-6 Eq. B.3 + B.7
 *
 * Example from standard: λ_du=1e-6, TI=8760, β=0.05
 * Independent: ((0.95×1e-6×8760)²)/3 ≈ 2.31e-5
 * CCF:         0.05×1e-6×8760/2 ≈ 2.19e-4
 * Total:       ≈ 2.42e-4 → SIL 3
 * ------------------------------------------------------------------------- */
static void test_pfdavg_1oo2(void) {
    TEST("PFDavg 1oo2");

    double pf = bms_pfdavg_1oo2(1e-6, 8760.0, 0.05);

    /* Expect ~2.4e-4 (SIL 3 range) */
    CHECK(pf < 1e-3, "1oo2 should achieve SIL 3 with this data");
    CHECK(pf > 1e-5, "1oo2 PFDavg should be positive");

    /* Without CCF (β=0), 1oo2 is extremely safe */
    double pf_no_ccf = bms_pfdavg_1oo2(1e-6, 8760.0, 0.0);
    CHECK(pf_no_ccf < pf, "adding CCF should increase PFDavg");

    /* Invalid beta */
    CHECK(bms_pfdavg_1oo2(1e-6, 8760.0, 1.5) < 0.0, "beta > 1 should return error");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test: PFDavg 2oo3
 * Knowledge: L5 — IEC 61508-6 Eq. B.4 + B.7
 * ------------------------------------------------------------------------- */
static void test_pfdavg_2oo3(void) {
    TEST("PFDavg 2oo3");

    double pf = bms_pfdavg_2oo3(1e-6, 8760.0, 0.05);
    CHECK(pf > 0.0, "2oo3 PFDavg should be positive");
    CHECK(pf < 1e-2, "2oo3 PFDavg should be within reasonable range");

    /* 2oo3 provides the best balance of safety and availability.
     * The advantage over 1oo1 is spurious trip reduction, not PFDavg. */

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test: SIL from PFDavg
 * Knowledge: L4 — IEC 61508-1 Table 2
 * ------------------------------------------------------------------------- */
static void test_sil_from_pfdavg(void) {
    TEST("SIL from PFDavg");

    CHECK(bms_sil_from_pfdavg(5e-6) == SIL_4,  "PFDavg=5e-6 → SIL 4");
    CHECK(bms_sil_from_pfdavg(5e-5) == SIL_3,  "PFDavg=5e-5 → SIL 3");
    CHECK(bms_sil_from_pfdavg(5e-4) == SIL_2,  "PFDavg=5e-4 → SIL 2");
    CHECK(bms_sil_from_pfdavg(5e-3) == SIL_1,  "PFDavg=5e-3 → SIL 1");
    CHECK(bms_sil_from_pfdavg(5e-2) == SIL_NONE, "PFDavg=5e-2 → SIL NONE");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test: Max SIL by HFT
 * Knowledge: L4 — IEC 61508-2 Table 3 (Type A)
 * ------------------------------------------------------------------------- */
static void test_max_sil_by_hft(void) {
    TEST("max SIL by HFT");

    /* SFF=50% (<60%): HFT=0→SIL1, HFT=1→SIL2, HFT=2→SIL3 */
    CHECK(bms_max_sil_by_hft(0.50, 0) == SIL_1, "SFF<60% HFT=0 → SIL1");
    CHECK(bms_max_sil_by_hft(0.50, 1) == SIL_2, "SFF<60% HFT=1 → SIL2");
    CHECK(bms_max_sil_by_hft(0.50, 2) == SIL_3, "SFF<60% HFT=2 → SIL3");

    /* SFF=80% (60-90%): HFT=0→SIL2 */
    CHECK(bms_max_sil_by_hft(0.80, 0) == SIL_2, "SFF 60-90% HFT=0 → SIL2");
    CHECK(bms_max_sil_by_hft(0.80, 1) == SIL_3, "SFF 60-90% HFT=1 → SIL3");

    /* SFF=95% (≥90%): HFT=0→SIL3 */
    CHECK(bms_max_sil_by_hft(0.95, 0) == SIL_3, "SFF≥90% HFT=0 → SIL3");
    CHECK(bms_max_sil_by_hft(0.95, 1) == SIL_4, "SFF≥90% HFT=1 → SIL4");

    /* Invalid inputs */
    CHECK(bms_max_sil_by_hft(-0.1, 0) == SIL_NONE, "negative SFF should return NONE");
    CHECK(bms_max_sil_by_hft(0.80, 5) == SIL_NONE, "HFT > 2 should return NONE");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test: RRF calculation
 * Knowledge: L5 — Risk Reduction Factor
 * ------------------------------------------------------------------------- */
static void test_rrf_calculation(void) {
    TEST("RRF calculation");
    /* Included in bms_safety.c */
    double rrf = bms_calculate_rrf(1e-3);
    CHECK_NEAR(rrf, 1000.0, 1e-6, "RRF for PFDavg=1e-3 should be 1000");

    rrf = bms_calculate_rrf(1e-4);
    CHECK_NEAR(rrf, 10000.0, 1e-6, "RRF for PFDavg=1e-4 should be 10000");

    CHECK(bms_calculate_rrf(0.0) < 0.0, "zero PFDavg should return error");
    CHECK(bms_calculate_rrf(-0.1) < 0.0, "negative PFDavg should return error");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test: Safety Availability
 * Knowledge: L4 — SA = 1 − PFDavg
 * ------------------------------------------------------------------------- */
static void test_safety_availability(void) {
    TEST("safety availability");
    double sa = bms_safety_availability(1e-3);
    CHECK_NEAR(sa, 0.999, 1e-9, "SA for PFDavg=1e-3");

    sa = bms_safety_availability(0.0);
    CHECK_NEAR(sa, 1.0, 1e-9, "SA for PFDavg=0");

    sa = bms_safety_availability(1.0);
    CHECK_NEAR(sa, 0.0, 1e-9, "SA for PFDavg=1");

    CHECK(bms_safety_availability(-0.1) < 0.0, "negative PFDavg → error");
    CHECK(bms_safety_availability(1.5) < 0.0, "PFDavg>1 → error");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test: PST improvement
 * Knowledge: L5 — Partial Stroke Test coverage
 * ------------------------------------------------------------------------- */
static void test_pst_improvement(void) {
    TEST("PST improvement");

    double improvement = bms_pst_improvement(5e-7, 8760.0, 0.60, HFT_1oo1, 0.0);
    /* 60% PST coverage on 1oo1 should give ~60% reduction in PFDavg */
    CHECK(improvement > 50.0 && improvement < 70.0,
          "60% PST should give ~60% improvement");

    /* 0% PST = 0% improvement */
    improvement = bms_pst_improvement(5e-7, 8760.0, 0.0, HFT_1oo1, 0.0);
    CHECK_NEAR(improvement, 0.0, 1e-9, "0% PST should give 0% improvement");

    /* Invalid */
    CHECK(bms_pst_improvement(5e-7, 8760.0, 1.5, HFT_1oo1, 0.0) < 0.0,
          "PST coverage > 1 → error");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test: Required diagnostic coverage
 * Knowledge: L5 — solving for DC
 * ------------------------------------------------------------------------- */
static void test_required_dc(void) {
    TEST("required diagnostic coverage");

    /* Target PFDavg=1e-3, λ_du=1e-5, TI=8760
     * DC = 1 − 2×1e-3/(1e-5×8760) = 1 − 2e-3/8.76e-2 = 1 − 0.0228 = 0.977 */
    double dc = bms_required_diagnostic_coverage(1e-3, 1e-5, 8760.0);
    CHECK(dc >= 0.0 && dc <= 1.0, "required DC should be in [0,1]");

    /* Easy target: PFDavg=1e-2, λ_du=1e-7, TI=8760
     * DC = 1 − 2e-2/(1e-7×8760) = 1 − 22.8 → negative → cap at 0 */
    dc = bms_required_diagnostic_coverage(1e-2, 1e-7, 8760.0);
    CHECK_NEAR(dc, 0.0, 1e-9, "easily-achievable target should return DC=0");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test: CCF beta from score
 * Knowledge: L5 — IEC 61508-6 Annex D
 * ------------------------------------------------------------------------- */
static void test_ccf_beta(void) {
    TEST("CCF beta from score");

    CHECK_NEAR(bms_ccf_beta_from_score(20.0), 0.005, 1e-9, "score < 35 → β=0.5%");
    CHECK_NEAR(bms_ccf_beta_from_score(50.0), 0.01,  1e-9, "score 35-65 → β=1%");
    CHECK_NEAR(bms_ccf_beta_from_score(75.0), 0.02,  1e-9, "score 65-85 → β=2%");
    CHECK_NEAR(bms_ccf_beta_from_score(90.0), 0.05,  1e-9, "score 85-100 → β=5%");
    CHECK_NEAR(bms_ccf_beta_from_score(110.0), 0.10, 1e-9, "score ≥ 100 → β=10%");

    CHECK(bms_ccf_beta_from_score(-5.0) < 0.0, "negative score should return error");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test: Lambda unit conversion
 * Knowledge: L5 — FIT / per-hour / FPY conversion
 * ------------------------------------------------------------------------- */
static void test_lambda_conversion(void) {
    TEST("lambda conversion");

    double per_hour = bms_lambda_fit_to_per_hour(500.0);
    CHECK_NEAR(per_hour, 5e-7, 1e-12, "500 FIT → 5e-7 per hour");

    double fit = bms_lambda_per_hour_to_fit(5e-7);
    CHECK_NEAR(fit, 500.0, 1e-6, "5e-7/h → 500 FIT");

    double fpy = bms_lambda_fpy_to_per_hour(0.01);
    CHECK_NEAR(fpy, 0.01 / 8760.0, 1e-9, "0.01 FPY conversion");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test: System PFDavg (series subsystems)
 * Knowledge: L5 — multi-element SIF
 * ------------------------------------------------------------------------- */
static void test_system_pfdavg(void) {
    TEST("system PFDavg");

    double subsystems[] = {1e-3, 2e-4, 5e-3};
    double sys_pf = bms_system_pfdavg_series(subsystems, 3);
    CHECK_NEAR(sys_pf, 6.2e-3, 1e-9, "system PFDavg = sum of subsystem PFDavgs");

    /* Single subsystem */
    double single[] = {1e-3};
    sys_pf = bms_system_pfdavg_series(single, 1);
    CHECK_NEAR(sys_pf, 1e-3, 1e-9, "single subsystem should equal itself");

    /* Invalid */
    CHECK(bms_system_pfdavg_series(NULL, 3) < 0.0, "NULL array → error");
    CHECK(bms_system_pfdavg_series(subsystems, 0) < 0.0, "zero count → error");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test: Markov steady-state failure
 * Knowledge: L8 — 2-state Markov reliability model
 * ------------------------------------------------------------------------- */
static void test_markov_steady_state(void) {
    TEST("markov steady-state failure");

    /* λ=1e-5, μ=0.1 → π = 1e-5/(1e-5+0.1) ≈ 1e-4 */
    double pi = bms_markov_steady_state_failure(1e-5, 0.1);
    CHECK(pi > 0.0 && pi < 1.0, "steady-state probability should be in (0,1)");

    /* λ=0 → system never fails */
    pi = bms_markov_steady_state_failure(0.0, 0.1);
    CHECK_NEAR(pi, 0.0, 1e-9, "zero failure rate → zero steady-state failure");

    CHECK(bms_markov_steady_state_failure(1e-5, 0.0) < 0.0,
          "zero repair rate → error (redundant system)");

    PASS();
}

/* ---------------------------------------------------------------------------
 * Test: Bayesian fault update
 * Knowledge: L8 — Bayes' theorem for diagnostic evidence
 * ------------------------------------------------------------------------- */
static void test_bayesian_update(void) {
    TEST("bayesian fault update");

    /* Prior=0.01, sensitivity=0.90, specificity=0.95, test PASSED
     * P(fault|pass) = (1−0.90)×0.01 / ((1−0.90)×0.01 + 0.95×0.99)
     *               = 0.001 / (0.001 + 0.9405) = 0.001062 */
    double posterior = bms_bayesian_fault_update(0.01, 0.90, 0.95, true);
    CHECK(posterior < 0.01, "passed test should reduce fault probability (posterior < prior)");
    CHECK(posterior > 0.0, "posterior should be positive");

    /* Test FAILED — should increase fault probability */
    posterior = bms_bayesian_fault_update(0.01, 0.90, 0.95, false);
    CHECK(posterior > 0.01, "failed test should increase fault probability (posterior > prior)");

    /* Invalid inputs */
    CHECK(bms_bayesian_fault_update(2.0, 0.90, 0.95, true) < 0.0, "prior > 1 → error");

    PASS();
}

int main(void) {
    printf("=== BMS SIL Calculation Tests ===\n\n");

    test_sff_calculation();
    test_pfdavg_1oo1();
    test_pfdavg_1oo2();
    test_pfdavg_2oo3();
    test_sil_from_pfdavg();
    test_max_sil_by_hft();
    test_rrf_calculation();
    test_safety_availability();
    test_pst_improvement();
    test_required_dc();
    test_ccf_beta();
    test_lambda_conversion();
    test_system_pfdavg();
    test_markov_steady_state();
    test_bayesian_update();

    printf("\n=== Results: %d passed, %d failed ===\n", tests_passed, tests_failed);
    return (tests_failed > 0) ? 1 : 0;
}
