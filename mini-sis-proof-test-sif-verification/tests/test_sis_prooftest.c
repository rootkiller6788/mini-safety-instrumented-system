/*
 * test_sis_prooftest.c ? Unit Tests for Proof Test and SIF Verification
 */
#include <stdio.h>
#include <math.h>
#include <string.h>
#include <assert.h>

#include "sis_prooftest_core.h"
#include "sis_sif_verify.h"
#include "sis_prooftest_optimize.h"
#include "sis_pst_partial_stroke.h"
#include "sis_prooftest_coverage.h"
#include "sis_verification_report.h"

#define EPS 1e-6

static int tests_run = 0;
static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) do { tests_run++; printf("  TEST %s ... ", name); } while(0)
#define PASS() do { tests_passed++; printf("PASS\n"); } while(0)
#define CHECK(cond) do { if (!(cond)) { printf("FAIL at %s:%d\n", __FILE__, __LINE__); tests_failed++; return; } } while(0)

static void test_pfd_1oo1(void) { TEST("PFD 1oo1"); double pfd = prooftest_calc_pfd_1oo1(1.0e-6, 8760.0); CHECK(fabs(pfd - 0.00438) < EPS); PASS(); }
static void test_pfd_1oo2(void) { TEST("PFD 1oo2"); double pfd = prooftest_calc_pfd_1oo2(5.0e-7, 8760.0, 0.10); double pfd1 = prooftest_calc_pfd_1oo1(5.0e-7, 8760.0); CHECK(pfd < pfd1); PASS(); }
static void test_pfd_2oo3(void) { TEST("PFD 2oo3"); double pfd = prooftest_calc_pfd_2oo3(1.0e-6, 8760.0, 0.10); CHECK(pfd >= 0.0 && pfd < 1.0); PASS(); }
static void test_pfd_1oo3(void) { TEST("PFD 1oo3"); double pfd = prooftest_calc_pfd_1oo3(1.0e-6, 8760.0, 0.10); CHECK(pfd < 1.0e-3); PASS(); }
static void test_pfd_2oo2(void) { TEST("PFD 2oo2"); double p2 = prooftest_calc_pfd_2oo2(1.0e-6, 8760.0, 0.10); double p1 = prooftest_calc_pfd_1oo1(1.0e-6, 8760.0); CHECK(p2 > p1); PASS(); }
static void test_pfd_2oo4(void) { TEST("PFD 2oo4"); double p = prooftest_calc_pfd_2oo4(1.0e-6, 8760.0, 0.10); CHECK(p >= 0.0 && p < 1.0); PASS(); }
static void test_pfd_dispatch(void) { TEST("PFD dispatch"); double p = prooftest_calc_pfd(VOTE_1OO1, 1.0e-6, 8760.0, 0.0); double d = prooftest_calc_pfd_1oo1(1.0e-6, 8760.0); CHECK(fabs(p-d) < EPS); PASS(); }

static void test_interval_inversion(void) { TEST("Interval inversion"); double ti = prooftest_interval_from_pfd(1.0e-6, 0.00438, VOTE_1OO1, 0.0); double pfd = prooftest_calc_pfd_1oo1(1.0e-6, ti); CHECK(fabs(pfd - 0.00438) < 1e-4); PASS(); }
static void test_pfd_zero_lambda(void) { TEST("PFD zero lambda"); CHECK(fabs(prooftest_calc_pfd_1oo1(0.0, 8760.0)) < EPS); PASS(); }
static void test_pfd_zero_ti(void) { TEST("PFD zero TI"); CHECK(fabs(prooftest_calc_pfd_1oo1(1.0e-6, 0.0)) < EPS); PASS(); }
static void test_beta_extremes(void) { TEST("Beta extremes"); double b0 = prooftest_calc_pfd_1oo2(1.0e-6, 8760.0, 0.0); double b1 = prooftest_calc_pfd_1oo2(1.0e-6, 8760.0, 1.0); CHECK(b1 >= b0); PASS(); }

static void test_pfh(void) { TEST("PFH"); double pfh = prooftest_calc_pfh(1.0e-6, 0.5e-6, 8.0, VOTE_1OO1); CHECK(pfh > 0.0 && pfh < 1.0e-4); PASS(); }
static void test_sil_from_pfd(void) { TEST("SIL from PFD"); CHECK(prooftest_sil_from_pfd(5.0e-5) == SIL_3); CHECK(prooftest_sil_from_pfd(5.0e-4) == SIL_2); CHECK(prooftest_sil_from_pfd(5.0e-3) == SIL_1); CHECK(prooftest_sil_from_pfd(5.0e-2) == SIL_NONE); PASS(); }
static void test_validate_pfd(void) { TEST("Validate PFD"); CHECK(prooftest_validate_pfd(SIL_2, 5.0e-3) == 1); CHECK(prooftest_validate_pfd(SIL_2, 5.0e-2) == 0); PASS(); }
static void test_str(void) { TEST("STR"); CHECK(prooftest_calc_str(1.0e-6, 8.0, VOTE_1OO2) > prooftest_calc_str(1.0e-6, 8.0, VOTE_1OO1)); PASS(); }
static void test_rrf(void) { TEST("RRF"); CHECK(fabs(prooftest_pfd_to_rrf(1.0e-3) - 1000.0) < EPS); PASS(); }

static void test_record(void) { TEST("Record"); sis_prooftest_record_t r; prooftest_record_init(&r, "SIF-101"); CHECK(strcmp(r.sif_tag, "SIF-101") == 0); PASS(); }
static void test_schedule(void) { TEST("Schedule"); sis_prooftest_schedule_t s; prooftest_schedule_init(&s, "SIF-102", 8760.0); CHECK(!prooftest_is_overdue(&s, 5000.0)); prooftest_schedule_update(&s, 0.0, 4.0); CHECK(prooftest_is_overdue(&s, 9000.0)); PASS(); }
static void test_stagger(void) { TEST("Stagger"); CHECK(fabs(prooftest_calc_stagger_offset(8760.0, 2, 0)) < EPS); CHECK(fabs(prooftest_calc_stagger_offset(8760.0, 2, 1) - 4380.0) < EPS); PASS(); }

static void test_coverage_eff(void) { TEST("Coverage eff"); CHECK(prooftest_calc_coverage_effective(0.004, 0.80, 1.0e-6, 175200.0) > 0.004); PASS(); }
static void test_coverage_deg(void) { TEST("Coverage deg"); double ptc = prooftest_coverage_degradation(0.95, 1.0e-6, 50000.0); CHECK(ptc < 0.95 && ptc > 0.0); PASS(); }

static void test_sif_verify(void) {
    TEST("SIF verify");
    sis_verify_config_t cfg; verify_config_init(&cfg, "SIF-201", SIL_2);
    sis_verify_subsystem_t s, l, f;
    verify_subsystem_init(&s, SUBSYS_SENSOR); verify_subsystem_init(&l, SUBSYS_LOGIC_SOLVER); verify_subsystem_init(&f, SUBSYS_FINAL_ELEMENT);
    verify_subsystem_set_failure(&s, 1.0e-7, 1.0e-7, 1.0e-7, 0.05); verify_subsystem_set_testing(&s, 8760.0, 0.95, 2);
    verify_subsystem_set_failure(&l, 5.0e-8, 5.0e-7, 5.0e-8, 0.02); verify_subsystem_set_testing(&l, 8760.0, 0.99, 3);
    verify_subsystem_set_failure(&f, 5.0e-7, 2.0e-7, 1.0e-7, 0.10); verify_subsystem_set_testing(&f, 8760.0, 0.85, 2);
    sis_verify_subsystem_t sa[3] = {s,s,s}, fa[3] = {f,f,f};
    sis_verify_result_t r; verify_sif_execute(&cfg, sa, &l, fa, &r);
    CHECK(r.n_criteria_total == 8);
    PASS();
}

static void test_subsystem_pfd(void) {
    TEST("Subsystem PFD");
    sis_verify_subsystem_t sub; verify_subsystem_init(&sub, SUBSYS_SENSOR);
    sub.lambda_du = 1.0e-6; sub.proof_test_interval_h = 8760.0; sub.ptc = 1.0;
    CHECK(verify_pfd_subsystem(&sub) > 0.0);
    PASS();
}

static void test_economic_opt(void) {
    TEST("Economic opt");
    sis_pt_cost_model_t cost; pt_cost_model_init(&cost);
    sis_pt_optimize_result_t r; pt_optimize_economic(&cost, 1.0e-6, 1.0, VOTE_1OO1, 0.0, SIL_2, &r);
    CHECK(r.optimal_ti_h > 0.0 && r.optimal_ti_h <= 87600.0);
    PASS();
}

static void test_risk_opt(void) {
    TEST("Risk opt");
    sis_pt_optimize_result_t r; pt_optimize_risk_based(1.0e-6, 1.0e-5, 1.0e-2, 1.0, &r);
    CHECK(r.optimal_ti_h > 0.0);
    PASS();
}

static void test_npv(void) { TEST("NPV"); double npv = pt_npv_safety_benefit(10000.0, 0.07, 20); CHECK(npv > 10000.0 && npv < 200000.0); PASS(); }

static void test_pst_config(void) {
    TEST("PST config"); sis_pst_config_t c; pst_config_init(&c, "XV-301");
    CHECK(pst_validate_config(&c) == 1); PASS();
}

static void test_pst_dc(void) { TEST("PST DC"); double dc = pst_calc_diagnostic_coverage(15.0, 3.0, 10.0); CHECK(dc > 0.0 && dc < 1.0); PASS(); }
static void test_pst_eff(void) { TEST("PST eff"); double e = pst_calc_effective_pfd(1.0e-6, 8760.0, 720.0, 0.70, 0.10, VOTE_1OO1); CHECK(e >= 0.0); PASS(); }
static void test_pst_analysis(void) { TEST("PST analysis"); sis_pst_analysis_t a; pst_analyze(&a, 1.0e-6, 8760.0, 720.0, 0.70, 0.10, VOTE_1OO1); CHECK(a.effective_pfd_without_pst >= a.effective_pfd_with_pst); PASS(); }

static void test_comp_cov(void) {
    TEST("Component cov"); sis_ptc_component_t c; ptc_component_init(&c, "PT-101");
    ptc_component_set_factors(&c, 0.95, 0.90, 0.95, 0.90); CHECK(ptc_component_calculate(&c) > 0.60); PASS();
}

static void test_subsys_cov(void) {
    TEST("Subsys cov"); sis_ptc_subsystem_t s; ptc_subsystem_init(&s, SUBSYS_SENSOR);
    sis_ptc_component_t c; ptc_component_init(&c, "PT-101"); ptc_subsystem_add_component(&s, &c);
    CHECK(ptc_subsystem_weighted(&s, NULL) > 0.0); PASS();
}

static void test_sensitivity(void) {
    TEST("Sensitivity"); sis_ptc_sensitivity_t s; ptc_sensitivity_analyze(&s, 1.0e-6, 8760.0, 0.90, 175200.0, 10.0);
    CHECK(fabs(s.lambda_du_sensitivity) > 0.0); PASS();
}

static void test_report_gen(void) {
    TEST("Report gen"); sis_verification_report_t r; verif_report_init(&r, "SIF-401", "Project");
    sis_verify_config_t c; verify_config_init(&c, "SIF-401", SIL_2);
    sis_verify_subsystem_t s; verify_subsystem_init(&s, SUBSYS_SENSOR);
    verify_subsystem_set_failure(&s, 1.0e-7, 1.0e-7, 1.0e-7, 0.05);
    sis_verify_subsystem_t sa[3] = {s,s,s}; sis_verify_result_t res;
    verify_sif_execute(&c, sa, &s, sa, &res);
    verif_report_set_result(&r, &res); verif_report_set_config(&r, &c);
    verif_report_set_subsystems(&r, &s, &s, &s); verif_report_generate_automatic(&r);
    CHECK(r.report_complete == 1); PASS();
}

static void test_report_approve(void) {
    TEST("Report approve"); sis_verification_report_t r; verif_report_init(&r, "SIF-402", "Project");
    sis_verify_config_t c; verify_config_init(&c, "SIF-402", SIL_2);
    sis_verify_subsystem_t s; verify_subsystem_init(&s, SUBSYS_SENSOR);
    sis_verify_subsystem_t sa[3] = {s,s,s}; sis_verify_result_t res;
    verify_sif_execute(&c, sa, &s, sa, &res);
    verif_report_set_result(&r, &res); verif_report_set_config(&r, &c);
    verif_report_generate_automatic(&r); verif_report_approve(&r, "Engineer");
    CHECK(r.report_approved == 1); PASS();
}

static void test_compliance_idx(void) {
    TEST("Compliance idx"); sis_verification_report_t r; verif_report_init(&r, "SIF-403", "Project");
    sis_verify_config_t c; verify_config_init(&c, "SIF-403", SIL_2);
    sis_verify_subsystem_t s; verify_subsystem_init(&s, SUBSYS_SENSOR);
    sis_verify_subsystem_t sa[3] = {s,s,s}; sis_verify_result_t res;
    verify_sif_execute(&c, sa, &s, sa, &res); verif_report_set_result(&r, &res);
    CHECK(verif_report_sil_compliance_index(&r) >= 0.0); PASS();
}

int main(void) {
    printf("\n=== mini-sis-proof-test-sif-verification Unit Tests ===\n\n");
    test_pfd_1oo1(); test_pfd_1oo2(); test_pfd_2oo3(); test_pfd_1oo3();
    test_pfd_2oo2(); test_pfd_2oo4(); test_pfd_dispatch(); test_interval_inversion();
    test_pfd_zero_lambda(); test_pfd_zero_ti(); test_beta_extremes();
    test_pfh(); test_sil_from_pfd(); test_validate_pfd(); test_str(); test_rrf();
    test_record(); test_schedule(); test_stagger();
    test_coverage_eff(); test_coverage_deg();
    test_sif_verify(); test_subsystem_pfd();
    test_economic_opt(); test_risk_opt(); test_npv();
    test_pst_config(); test_pst_dc(); test_pst_eff(); test_pst_analysis();
    test_comp_cov(); test_subsys_cov(); test_sensitivity();
    test_report_gen(); test_report_approve(); test_compliance_idx();

    printf("\n=== Results: %d run, %d passed, %d failed ===\n\n", tests_run, tests_passed, tests_failed);
    return tests_failed == 0 ? 0 : 1;
}
