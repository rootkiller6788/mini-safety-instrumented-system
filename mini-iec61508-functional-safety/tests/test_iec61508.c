/*
 * test_iec61508.c — Comprehensive Test Suite for mini-iec61508-functional-safety
 *
 * Tests cover all core APIs with mathematical assertions:
 *   L1: SIL level determination and validation
 *   L2: SIF initialization and SFF/DC computation
 *   L3: Voting architecture HFT and state management
 *   L4: PFD_avg formulas and SIL compliance verification
 *   L5: Markov model construction and steady-state solution
 *   L6: Diagnostic coverage, HFT lookup, architectural constraints
 *
 * Assertions use standard assert() from <assert.h>.
 */

#include "iec61508_sil.h"
#include "iec61508_sif.h"
#include "iec61508_voting.h"
#include "iec61508_pfd.h"
#include "iec61508_markov.h"
#include "iec61508_diagnostics.h"
#include "iec61508_lifecycle.h"
#include "iec61508_common_cause.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define TEST_PASS() printf("  PASS: %s\n", __func__)
#define EPS 1.0e-12

/* ── L1: SIL Level Tests ─────────────────────────────────────────────────── */

static void test_sil_from_pfd_boundaries(void)
{
    assert(sil_level_from_pfd(1.0e-1) == SIL_NONE);
    assert(sil_level_from_pfd(5.0e-2) == SIL_1);
    assert(sil_level_from_pfd(1.5e-2) == SIL_1);
    assert(sil_level_from_pfd(5.0e-3) == SIL_2);
    assert(sil_level_from_pfd(1.5e-3) == SIL_2);
    assert(sil_level_from_pfd(5.0e-4) == SIL_3);
    assert(sil_level_from_pfd(1.5e-4) == SIL_3);
    assert(sil_level_from_pfd(5.0e-5) == SIL_4);
    assert(sil_level_from_pfd(1.5e-5) == SIL_4);
    assert(sil_level_from_pfd(0.0) == SIL_4);
    assert(sil_level_from_pfd(-1.0) == SIL_4);
    TEST_PASS();
}

static void test_sil_from_rrf(void)
{
    assert(sil_level_from_rrf(1.0) == SIL_NONE);
    assert(sil_level_from_rrf(10.0) == SIL_NONE);
    assert(sil_level_from_rrf(50.0) == SIL_1);
    assert(sil_level_from_rrf(500.0) == SIL_2);
    assert(sil_level_from_rrf(5000.0) == SIL_3);
    assert(sil_level_from_rrf(50000.0) == SIL_4);
    assert(sil_level_from_rrf(0.0) == SIL_NONE);
    TEST_PASS();
}

static void test_sil_validate_pfd(void)
{
    assert(sil_validate_pfd(SIL_1, 5.0e-2) == 1);
    assert(sil_validate_pfd(SIL_1, 0.15) == 0);
    assert(sil_validate_pfd(SIL_2, 5.0e-3) == 1);
    assert(sil_validate_pfd(SIL_2, 0.05) == 0);
    assert(sil_validate_pfd(SIL_3, 5.0e-4) == 1);
    assert(sil_validate_pfd(SIL_3, 5.0e-3) == 0);
    assert(sil_validate_pfd(SIL_4, 5.0e-5) == 1);
    assert(sil_validate_pfd(SIL_NONE, 0.5) == 1);
    TEST_PASS();
}

static void test_sil_validate_pfh(void)
{
    assert(sil_validate_pfh(SIL_1, 5.0e-6) == 1);
    assert(sil_validate_pfh(SIL_1, 2.0e-5) == 0);
    assert(sil_validate_pfh(SIL_2, 5.0e-7) == 1);
    assert(sil_validate_pfh(SIL_3, 5.0e-8) == 1);
    assert(sil_validate_pfh(SIL_4, 5.0e-9) == 1);
    assert(sil_validate_pfh(SIL_4, 2.0e-8) == 0);
    TEST_PASS();
}

static void test_sil_get_params(void)
{
    iec61508_sil_params_t p;
    sil_get_params(SIL_3, DEMAND_MODE_LOW, &p);
    assert(p.level == SIL_3);
    assert(p.demand_mode == DEMAND_MODE_LOW);
    assert(p.pfd_lower == 1.0e-4);
    assert(p.pfd_upper == 1.0e-3);
    assert(p.rrf > 1000.0);
    assert(p.rrf < 10000.0);
    TEST_PASS();
}

static void test_sil_rrf_pfd_roundtrip(void)
{
    double pfd = 5.0e-4;
    double rrf = sil_rrf_from_pfd(pfd);
    assert(rrf == 2000.0);
    double pfd2 = sil_pfd_from_rrf(rrf);
    assert(pfd2 == 0.0005);
    TEST_PASS();
}

static void test_sil_pfh_bounds(void)
{
    assert(sil_pfh_bound(SIL_1) == 1.0e-5);
    assert(sil_pfh_bound(SIL_2) == 1.0e-6);
    assert(sil_pfh_bound(SIL_3) == 1.0e-7);
    assert(sil_pfh_bound(SIL_4) == 1.0e-8);
    TEST_PASS();
}

/* ── L2: SIF Tests ───────────────────────────────────────────────────────── */

static void test_sif_init(void)
{
    iec61508_sif_t sif;
    sif_init(&sif);
    assert(sif.target_sil == SIL_1);
    assert(sif.demand_mode == DEMAND_MODE_LOW);
    assert(sif.demand_rate == 1.0);
    assert(sif.sensor.type == SUBSYS_SENSOR);
    assert(sif.logic_solver.type == SUBSYS_LOGIC_SOLVER);
    assert(sif.final_element.type == SUBSYS_FINAL_ELEMENT);
    TEST_PASS();
}

static void test_sif_calculate_sff(void)
{
    iec61508_subsystem_t sub;
    sif_init_subsystem(&sub, SUBSYS_SENSOR);

    /* All zero rates: SFF = 1.0 */
    assert(sif_calculate_sff(&sub) == 1.0);

    /* 50% dangerous, 50% safe: SFF = 0.5 */
    sub.lambda_du = 1.0e-6;
    sub.lambda_su = 1.0e-6;
    double sff = sif_calculate_sff(&sub);
    assert(fabs(sff - 0.5) < EPS);

    /* 10% dangerous undetected: SFF = 0.9 */
    sub.lambda_du = 1.0e-7;
    sub.lambda_sd = 4.5e-7;
    sub.lambda_su = 4.5e-7;
    sff = sif_calculate_sff(&sub);
    assert(fabs(sff - 0.9) < EPS);
    TEST_PASS();
}

static void test_sif_calculate_dc(void)
{
    iec61508_subsystem_t sub;
    sif_init_subsystem(&sub, SUBSYS_SENSOR);

    /* All zero: DC = 1.0 */
    assert(sif_calculate_dc(&sub) == 1.0);

    /* 60% diagnostic coverage */
    sub.lambda_dd = 6.0e-6;
    sub.lambda_du = 4.0e-6;
    double dc = sif_calculate_dc(&sub);
    assert(fabs(dc - 0.6) < EPS);
    TEST_PASS();
}

static void test_sif_lambda_total(void)
{
    iec61508_subsystem_t sub;
    sif_init_subsystem(&sub, SUBSYS_SENSOR);
    sub.lambda_du = 1.0e-6;
    sub.lambda_dd = 2.0e-6;
    sub.lambda_su = 3.0e-6;
    sub.lambda_sd = 4.0e-6;

    double total = sif_calculate_lambda_total(&sub);
    assert(fabs(total - 10.0e-6) < EPS);
    TEST_PASS();
}

static void test_sif_hft_required(void)
{
    /* Type A, SIL 3, SFF > 60 → HFT 1 */
    int hft = sif_hft_required(SIL_3, ARCH_TYPE_A, 0.75);
    assert(hft == 1);

    /* Type B, SIL 4 → not achievable */
    hft = sif_hft_required(SIL_4, ARCH_TYPE_B, 0.75);
    assert(hft == -1);

    /* Type A, SIL 2, SFF > 99 → HFT 0 */
    hft = sif_hft_required(SIL_2, ARCH_TYPE_A, 0.995);
    assert(hft == 0);

    /* Type B, SIL 1, SFF > 60 → HFT 1 */
    hft = sif_hft_required(SIL_1, ARCH_TYPE_B, 0.75);
    assert(hft == 1);
    TEST_PASS();
}

static void test_sif_arch_constraints(void)
{
    iec61508_sif_t sif;
    sif_init(&sif);
    sif.target_sil = SIL_2;
    sif.sensor.arch_type = ARCH_TYPE_A;
    sif.sensor.sff = 0.95;
    sif.logic_solver.arch_type = ARCH_TYPE_A;
    sif.logic_solver.sff = 0.95;
    sif.final_element.arch_type = ARCH_TYPE_A;
    sif.final_element.sff = 0.95;

    assert(sif_validate_arch_constraints(&sif) == 1);
    TEST_PASS();
}

static void test_sif_set_failure_rates(void)
{
    iec61508_subsystem_t sub;
    sif_init_subsystem(&sub, SUBSYS_SENSOR);

    sif_set_subsystem_failure_rates(&sub, 1.0e-5, 0.6, 0.8);

    /* λ_total should be distributed:
     * λ_safe = 0.8 * 1e-5 = 8e-6 → λ_sd = λ_su = 4e-6
     * λ_danger = 0.2 * 1e-5 = 2e-6 → λ_dd = 0.6*2e-6=1.2e-6, λ_du=0.8e-6 */
    double total_check = sub.lambda_sd + sub.lambda_su + sub.lambda_dd + sub.lambda_du;
    assert(fabs(total_check - 1.0e-5) < 1.0e-12);
    assert(fabs(sub.dc - 0.6) < EPS);
    assert(fabs(sub.sff - 0.8) < EPS);
    TEST_PASS();
}

/* ── L3: Voting Architecture Tests ────────────────────────────────────────── */

static void test_voting_config_init(void)
{
    iec61508_voting_config_t cfg;

    voting_config_init(VOTE_1oo1, &cfg);
    assert(cfg.n_channels == 1);
    assert(cfg.m_required == 1);
    assert(cfg.hft == 0);

    voting_config_init(VOTE_1oo2, &cfg);
    assert(cfg.n_channels == 2);
    assert(cfg.m_required == 1);
    assert(cfg.hft == 1);

    voting_config_init(VOTE_2oo3, &cfg);
    assert(cfg.n_channels == 3);
    assert(cfg.m_required == 2);
    assert(cfg.hft == 1);

    voting_config_init(VOTE_2oo4, &cfg);
    assert(cfg.n_channels == 4);
    assert(cfg.m_required == 2);
    assert(cfg.hft == 2);
    TEST_PASS();
}

static void test_voting_hft(void)
{
    iec61508_voting_config_t cfg;
    voting_config_init(VOTE_1oo2, &cfg);
    assert(voting_hft(&cfg) == 1);

    voting_config_init(VOTE_2oo3, &cfg);
    assert(voting_hft(&cfg) == 1);
    TEST_PASS();
}

static void test_voting_spurious_trip_factor(void)
{
    iec61508_voting_config_t cfg;

    voting_config_init(VOTE_1oo1, &cfg);
    assert(fabs(voting_spurious_trip_factor(&cfg) - 1.0) < EPS);

    voting_config_init(VOTE_1oo2, &cfg);
    assert(fabs(voting_spurious_trip_factor(&cfg) - 2.0) < EPS);

    voting_config_init(VOTE_2oo3, &cfg);
    assert(fabs(voting_spurious_trip_factor(&cfg) - 1.5) < EPS);
    TEST_PASS();
}

static void test_voting_status_evaluate(void)
{
    iec61508_voting_config_t cfg;
    voting_config_init(VOTE_1oo2, &cfg);

    iec61508_voting_status_t vs;
    int ret = voting_status_init(&vs, &cfg);
    assert(ret == 0);
    assert(vs.n_channels_ok == 2);

    /* Both OK: trip condition not met (1 out of 2 required, both healthy) */
    assert(voting_evaluate(&vs) == 0);

    /* One channel fails DU: still 1 healthy, trip not met */
    voting_set_channel_state(&vs, 0, CHANNEL_FAIL_DANGER_UNDETECTED);
    assert(vs.n_channels_fail_danger_undetected == 1);
    assert(voting_evaluate(&vs) == 0);

    /* Both channels fail DU: 0 healthy < 1 required → trip! */
    voting_set_channel_state(&vs, 1, CHANNEL_FAIL_DANGER_UNDETECTED);
    assert(voting_evaluate(&vs) == 1);

    voting_status_free(&vs);
    TEST_PASS();
}

static void test_voting_remaining_fault_tolerance(void)
{
    iec61508_voting_config_t cfg;
    voting_config_init(VOTE_2oo3, &cfg);

    iec61508_voting_status_t vs;
    voting_status_init(&vs, &cfg);

    /* HFT = 1, all OK → remaining = 1 */
    assert(voting_remaining_fault_tolerance(&vs) == 1);

    /* One DU failure → remaining = 0 */
    voting_set_channel_state(&vs, 0, CHANNEL_FAIL_DANGER_UNDETECTED);
    assert(voting_remaining_fault_tolerance(&vs) == 0);

    voting_status_free(&vs);
    TEST_PASS();
}

/* ── L4/L5: PFD Calculation Tests ────────────────────────────────────────── */

static void test_pfd_1oo1_formula(void)
{
    double lambda_du = 1.0e-6;   /* 1 FIT → 1e-9, but using higher for testing */
    double ti = 8760.0;          /* 1 year */
    double pfd = pfd_calculate_1oo1(lambda_du, ti);
    double expected = lambda_du * ti / 2.0;
    assert(fabs(pfd - expected) < 1.0e-8);
    TEST_PASS();
}

static void test_pfd_1oo2_formula(void)
{
    /* With beta=0, PFD_1oo2 = (lambda*TI)^2 / 3 */
    double lambda_du = 1.0e-5;
    double ti = 8760.0;
    double pfd_ind = pfd_calculate_1oo2(lambda_du, ti, 0.0);
    double expected_ind = (lambda_du * ti) * (lambda_du * ti) / 3.0;
    assert(fabs(pfd_ind - expected_ind) < 1.0e-12);

    /* With beta=0.10, common cause dominates */
    double pfd_cc = pfd_calculate_1oo2(lambda_du, ti, 0.10);
    /* PFD should be larger than independent-only */
    assert(pfd_cc > pfd_ind);
    TEST_PASS();
}

static void test_pfd_2oo3_formula(void)
{
    double lambda_du = 1.0e-5;
    double ti = 8760.0;

    double pfd = pfd_calculate_2oo3(lambda_du, ti, 0.05);

    /* PFD_2oo3 should be between 1oo1 and 1oo2 */
    double pfd_1oo1 = pfd_calculate_1oo1(lambda_du, ti);
    double pfd_1oo2 = pfd_calculate_1oo2(lambda_du, ti, 0.05);
    assert(pfd < pfd_1oo1);
    assert(pfd > pfd_1oo2 * 0.1); /* Should be of similar magnitude */
    TEST_PASS();
}

static void test_pfd_calculate_full(void)
{
    iec61508_pfd_input_t input;
    pfd_input_init(&input);
    input.lambda_du = 1.0e-6;
    input.proof_test_interval = 8760.0;
    input.beta = 0.10;
    input.voting = VOTE_2oo3;

    iec61508_pfd_output_t output;
    int ret = pfd_calculate(&input, &output);
    assert(ret == 0);
    assert(output.pfd_avg > 0.0);
    assert(output.rrf > 1.0);
    assert(output.pfd_independent >= 0.0);
    assert(output.pfd_common_cause >= 0.0);

    /* 2oo3 with these params should achieve at least SIL 2 */
    assert(output.ach_sil >= 2.0);
    TEST_PASS();
}

static void test_pfd_invalid_input(void)
{
    iec61508_pfd_input_t input;
    pfd_input_init(&input);
    input.lambda_du = -1.0;  /* Invalid */

    assert(pfd_validate_input(&input) == 0);

    iec61508_pfd_output_t output;
    int ret = pfd_calculate(&input, &output);
    assert(ret != 0);  /* Should reject */
    TEST_PASS();
}

static void test_pfd_proof_test_interval(void)
{
    double ti = pfd_proof_test_interval_from_target(1.0e-6, 1.0e-3);
    double expected = 2.0 * 1.0e-3 / 1.0e-6;
    assert(fabs(ti - expected) < EPS);
    TEST_PASS();
}

static void test_pfd_str_calculate(void)
{
    /* 1oo1: STR = lambda_s */
    double str_1oo1 = pfd_str_calculate(1.0e-6, 8.0, VOTE_1oo1);
    assert(fabs(str_1oo1 - 1.0e-6) < EPS);

    /* 1oo2: STR = 2 * lambda_s */
    double str_1oo2 = pfd_str_calculate(1.0e-6, 8.0, VOTE_1oo2);
    assert(fabs(str_1oo2 - 2.0e-6) < EPS);

    TEST_PASS();
}

static void test_pfd_pfh_approximate(void)
{
    double pfh = pfd_pfh_approximate(1.0e-3, 1.0);
    double expected = 1.0e-3 * 1.0 / 8760.0;
    assert(fabs(pfh - expected) < 1.0e-15);
    TEST_PASS();
}

/* ── L5: Markov Model Tests ──────────────────────────────────────────────── */

static void test_markov_1oo1_build_solve(void)
{
    iec61508_markov_model_t model;
    markov_build_1oo1(&model, 1.0e-6, 5.0e-6, 1.0e-6, 8.0);

    assert(model.n_states == 4);
    assert(model.n_transitions > 0);

    markov_build_rate_matrix(&model);
    int ret = markov_solve_steady_state(&model);
    assert(ret == 0);

    double pfd = markov_compute_pfd(&model);
    /* PFD should be dominated by the DU state probability */
    assert(pfd > 0.0);
    assert(pfd < 1.0);

    double pfh = markov_compute_pfh(&model);
    assert(pfh >= 0.0);
    TEST_PASS();
}

static void test_markov_1oo2_build_solve(void)
{
    iec61508_markov_model_t model;
    markov_build_1oo2(&model, 1.0e-6, 5.0e-6, 1.0e-6, 0.10, 8.0);

    assert(model.n_states == 6);
    assert(model.n_transitions > 0);

    markov_build_rate_matrix(&model);
    int ret = markov_solve_steady_state(&model);
    assert(ret == 0);

    double pfd = markov_compute_pfd(&model);
    assert(pfd >= 0.0);
    assert(pfd < 1.0);

    /* 1oo2 PFD should be lower than 1oo1 */
    iec61508_markov_model_t model_1oo1;
    markov_build_1oo1(&model_1oo1, 1.0e-6, 5.0e-6, 1.0e-6, 8.0);
    markov_build_rate_matrix(&model_1oo1);
    markov_solve_steady_state(&model_1oo1);
    double pfd_1oo1 = markov_compute_pfd(&model_1oo1);

    assert(pfd < pfd_1oo1); /* 1oo2 safer than 1oo1 */
    TEST_PASS();
}

static void test_markov_2oo3_build(void)
{
    iec61508_markov_model_t model;
    markov_build_2oo3(&model, 1.0e-6, 5.0e-6, 1.0e-6, 0.05, 8.0);

    assert(model.n_states == 6);
    assert(model.n_transitions > 0);

    markov_build_rate_matrix(&model);
    int ret = markov_solve_steady_state(&model);
    assert(ret == 0);
    TEST_PASS();
}

static void test_markov_validate(void)
{
    iec61508_markov_model_t model;
    markov_build_1oo1(&model, 1.0e-6, 5.0e-6, 1.0e-6, 8.0);
    markov_build_rate_matrix(&model);
    markov_solve_steady_state(&model);

    /* Validate the solved model */
    assert(markov_validate(&model) == 1);
    TEST_PASS();
}

/* ── L6: Diagnostics Tests ───────────────────────────────────────────────── */

static void test_diag_compute_dc(void)
{
    double dc = diag_compute_dc(6.0e-6, 4.0e-6);
    assert(fabs(dc - 0.6) < EPS);

    /* Zero dangerous failures → perfect DC */
    assert(diag_compute_dc(0.0, 0.0) == 1.0);
    TEST_PASS();
}

static void test_diag_compute_sff(void)
{
    double sff = diag_compute_sff(4.0e-6, 4.0e-6, 1.0e-6, 1.0e-6);
    /* SFF = (4+4+1) / (4+4+1+1) = 9/10 = 0.9 */
    assert(fabs(sff - 0.9) < EPS);
    TEST_PASS();
}

static void test_diag_lookup_hft(void)
{
    /* Type A, SIL 3, SFF < 60% → HFT 2 */
    int hft = diag_lookup_hft(SIL_3, ARCH_TYPE_A, 0.55);
    assert(hft == 2);

    /* Type B, SIL 4 → not achievable */
    hft = diag_lookup_hft(SIL_4, ARCH_TYPE_B, 0.95);
    assert(hft == -1);

    /* Type A, SIL 2, SFF >= 99% → HFT 0 */
    hft = diag_lookup_hft(SIL_2, ARCH_TYPE_A, 0.995);
    assert(hft == 0);
    TEST_PASS();
}

static void test_diag_max_achievable_sil(void)
{
    iec61508_sil_level_t sil;

    /* Type A, SFF=0.95, HFT=2 → should achieve SIL 3 */
    sil = diag_max_achievable_sil(ARCH_TYPE_A, 0.95, 2);
    assert(sil >= SIL_3);

    /* Type B, SFF=0.95, HFT=1 → should achieve at most SIL 3 */
    sil = diag_max_achievable_sil(ARCH_TYPE_B, 0.95, 1);
    assert(sil >= SIL_1);
    assert(sil <= SIL_3);
    TEST_PASS();
}

static void test_diag_suite_aggregate_dc(void)
{
    iec61508_diag_suite_t suite;
    diag_suite_init(&suite);

    iec61508_diag_test_t t1;
    memset(&t1, 0, sizeof(t1));
    t1.test_id = 1;
    t1.coverage_du = 0.6;
    t1.coverage_dd = 0.0;
    strncpy(t1.name, "Test1", 63);

    iec61508_diag_test_t t2;
    memset(&t2, 0, sizeof(t2));
    t2.test_id = 2;
    t2.coverage_du = 0.4;
    t2.coverage_dd = 0.0;
    strncpy(t2.name, "Test2", 63);

    diag_suite_add_test(&suite, &t1);
    diag_suite_add_test(&suite, &t2);

    double dc = diag_suite_compute_aggregate_dc(&suite);
    /* DC = 1 - (1-0.6)*(1-0.4) = 1 - 0.4*0.6 = 1 - 0.24 = 0.76 */
    assert(fabs(dc - 0.76) < EPS);
    TEST_PASS();
}

/* ── Lifecycle Tests ──────────────────────────────────────────────────────── */

static void test_lifecycle_init(void)
{
    iec61508_lifecycle_t lc;
    lifecycle_init(&lc, "Test Project");

    assert(lc.current_phase == LC_CONCEPT);
    assert(lc.lifecycle_started == 0);
    assert(lifecycle_is_phase_complete(&lc, LC_CONCEPT) == 0);
    TEST_PASS();
}

static void test_lifecycle_phase_advance(void)
{
    iec61508_lifecycle_t lc;
    lifecycle_init(&lc, "Test");

    /* Cannot advance without completing current phase */
    int ret = lifecycle_next_phase(&lc);
    assert(ret != 0);

    /* Complete phase 1, then advance */
    lifecycle_complete_phase(&lc, LC_CONCEPT);
    ret = lifecycle_next_phase(&lc);
    assert(ret == 0);
    assert(lc.current_phase == LC_SCOPE_DEFINITION);
    TEST_PASS();
}

static void test_lifecycle_verify_phase(void)
{
    iec61508_lifecycle_t lc;
    lifecycle_init(&lc, "Test");

    lifecycle_complete_phase(&lc, LC_HAZARD_RISK_ANALYSIS);
    lifecycle_verify_phase(&lc, LC_HAZARD_RISK_ANALYSIS);

    iec61508_phase_t *p = lifecycle_get_phase(&lc, LC_HAZARD_RISK_ANALYSIS);
    assert(p != NULL);
    assert(p->status == STATUS_VERIFIED);
    TEST_PASS();
}

static void test_lifecycle_fsa_check(void)
{
    iec61508_lifecycle_t lc;
    lifecycle_init(&lc, "Test");

    /* Phase 3 (Hazard Analysis) requires FSA */
    assert(lifecycle_requires_fsa(&lc, LC_HAZARD_RISK_ANALYSIS) == 1);

    /* Phase 1 (Concept) does not require FSA */
    assert(lifecycle_requires_fsa(&lc, LC_CONCEPT) == 0);
    TEST_PASS();
}

static void test_hazard_risk_reduction(void)
{
    iec61508_hazard_t h;
    hazard_init(&h, "HZ-001", "Overpressure in reactor");

    h.risk_no_protection = 5.0e-3;  /* 5/1000 years */
    h.tolerable_risk     = 1.0e-6;  /* stringent target */

    double rrf = hazard_calculate_required_risk_reduction(&h);
    assert(fabs(rrf - 5000.0) < EPS);

    iec61508_sil_level_t sil = hazard_determine_sil(&h);
    assert(sil == SIL_3);  /* RRF=5000 → SIL 3 (within range 1000-10000) */
    TEST_PASS();
}

static void test_lifecycle_audit_trail(void)
{
    iec61508_lifecycle_t lc;
    lifecycle_init(&lc, "Audit Test");

    lifecycle_complete_phase(&lc, LC_CONCEPT);
    lifecycle_complete_phase(&lc, LC_SCOPE_DEFINITION);

    char buffer[4096];
    lifecycle_audit_trail(&lc, buffer, sizeof(buffer));
    assert(strlen(buffer) > 0);
    assert(strstr(buffer, "Audit Test") != NULL);
    TEST_PASS();
}

/* ── Common Cause Tests ───────────────────────────────────────────────────── */

static void test_ccf_beta_default(void)
{
    assert(fabs(ccf_beta_default(2, 1) - 0.10) < EPS);  /* 1oo2 → 0.10 */
    assert(fabs(ccf_beta_default(3, 2) - 0.05) < EPS);  /* 2oo3 → 0.05 */
    assert(fabs(ccf_beta_default(4, 2) - 0.02) < EPS);  /* 2oo4 → 0.02 */
    assert(fabs(ccf_beta_default(1, 1) - 0.0) < EPS);   /* 1oo1 → 0 */
    TEST_PASS();
}

static void test_ccf_beta_from_score(void)
{
    /* Perfect score → minimum beta */
    double beta_perfect = ccf_beta_from_score(370.0, 370.0, 0.10);
    assert(fabs(beta_perfect - 0.005) < EPS);

    /* Zero score → maximum beta */
    double beta_zero = ccf_beta_from_score(0.0, 370.0, 0.10);
    assert(fabs(beta_zero - 0.10) < EPS);

    /* Half score → mid-range beta */
    double beta_half = ccf_beta_from_score(185.0, 370.0, 0.10);
    assert(beta_half > 0.005 && beta_half < 0.10);
    TEST_PASS();
}

static void test_ccf_partition_rate(void)
{
    double lambda_ind, lambda_cc;
    ccf_partition_rate(1.0e-5, 0.10, &lambda_ind, &lambda_cc);

    assert(fabs(lambda_ind - 9.0e-6) < EPS);
    assert(fabs(lambda_cc - 1.0e-6) < EPS);
    assert(fabs(lambda_ind + lambda_cc - 1.0e-5) < EPS);
    TEST_PASS();
}

static void test_ccf_assessment(void)
{
    iec61508_ccf_assessment_t assessment;
    ccf_assessment_init(&assessment, 2);

    assert(assessment.n_items == 37);
    assert(assessment.total_max > 0);

    /* Score some items */
    ccf_assessment_score(&assessment, 0, 10);  /* Full marks on cable separation */
    ccf_assessment_score(&assessment, 5, 5);   /* Half marks on diverse tech */
    ccf_assessment_score(&assessment, 10, 3);  /* Some on complexity */

    double beta = ccf_assessment_compute_beta(&assessment);
    assert(beta > 0.0);
    assert(beta < 1.0);
    assert(beta <= 0.10);  /* Should be <= default max */
    TEST_PASS();
}

static void test_ccf_sensitivity(void)
{
    double sensitivity = ccf_sensitivity_analysis(1.0e-3, 0.10, 1.0e-4);
    /* With large CCF contribution, sensitivity should be high */
    assert(sensitivity > 0.5);
    assert(sensitivity <= 1.0);
    TEST_PASS();
}

/* ── Run All Tests ────────────────────────────────────────────────────────── */

int main(void)
{
    printf("=== mini-iec61508-functional-safety Test Suite ===\n\n");

    printf("L1: SIL Level Tests\n");
    test_sil_from_pfd_boundaries();
    test_sil_from_rrf();
    test_sil_validate_pfd();
    test_sil_validate_pfh();
    test_sil_get_params();
    test_sil_rrf_pfd_roundtrip();
    test_sil_pfh_bounds();

    printf("\nL2: SIF Tests\n");
    test_sif_init();
    test_sif_calculate_sff();
    test_sif_calculate_dc();
    test_sif_lambda_total();
    test_sif_hft_required();
    test_sif_arch_constraints();
    test_sif_set_failure_rates();

    printf("\nL3: Voting Architecture Tests\n");
    test_voting_config_init();
    test_voting_hft();
    test_voting_spurious_trip_factor();
    test_voting_status_evaluate();
    test_voting_remaining_fault_tolerance();

    printf("\nL4/L5: PFD Calculation Tests\n");
    test_pfd_1oo1_formula();
    test_pfd_1oo2_formula();
    test_pfd_2oo3_formula();
    test_pfd_calculate_full();
    test_pfd_invalid_input();
    test_pfd_proof_test_interval();
    test_pfd_str_calculate();
    test_pfd_pfh_approximate();

    printf("\nL5: Markov Model Tests\n");
    test_markov_1oo1_build_solve();
    test_markov_1oo2_build_solve();
    test_markov_2oo3_build();
    test_markov_validate();

    printf("\nL6: Diagnostics Tests\n");
    test_diag_compute_dc();
    test_diag_compute_sff();
    test_diag_lookup_hft();
    test_diag_max_achievable_sil();
    test_diag_suite_aggregate_dc();

    printf("\nLifecycle Tests\n");
    test_lifecycle_init();
    test_lifecycle_phase_advance();
    test_lifecycle_verify_phase();
    test_lifecycle_fsa_check();
    test_hazard_risk_reduction();
    test_lifecycle_audit_trail();

    printf("\nCommon Cause Tests\n");
    test_ccf_beta_default();
    test_ccf_beta_from_score();
    test_ccf_partition_rate();
    test_ccf_assessment();
    test_ccf_sensitivity();

    printf("\n=== ALL TESTS PASSED ===\n");
    return 0;
}