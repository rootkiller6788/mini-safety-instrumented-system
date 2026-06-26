/*
 * iec61508_diagnostics.h — Diagnostic Coverage & Safe Failure Fraction
 * Reference: IEC 61508-2:2010, Annex C
 *
 * Diagnostic Coverage (DC) is the fraction of dangerous failures detected
 * by automatic diagnostic tests. Safe Failure Fraction (SFF) determines
 * the maximum SIL that can be claimed for a given Hardware Fault Tolerance.
 *
 * Key formulas:
 *   DC  = Σ λ_dd / (Σ λ_dd + Σ λ_du)  =  λ_dd / λ_d
 *   SFF = (Σ λ_s + Σ λ_dd) / (Σ λ_s + Σ λ_dd + Σ λ_du)
 *       = 1 - λ_du / λ_total... wait, need to be more precise:
 *   SFF = (λ_sd + λ_su + λ_dd) / (λ_sd + λ_su + λ_dd + λ_du)
 *
 * IEC 61508-2 Table 2 (Type A):
 *   SFF < 60%:  SIL1 → HFT 0, SIL2 → HFT 1, SIL3 → HFT 2
 *   60% ≤ SFF < 90%: SIL1 → HFT 0, SIL2 → HFT 1, SIL3 → HFT 1
 *   90% ≤ SFF < 99%: SIL1 → HFT 0, SIL2 → HFT 0, SIL3 → HFT 1
 *   SFF ≥ 99%:       SIL1 → HFT 0, SIL2 → HFT 0, SIL3 → HFT 0
 *
 * IEC 61508-2 Table 3 (Type B):
 *   SFF < 60%:  SIL1 → HFT 0, SIL2 → HFT 1, SIL3 → HFT 2 (SIL4 N/P)
 *   60% ≤ SFF < 90%: SIL1 → HFT 1, SIL2 → HFT 1, SIL3 → HFT 2
 *   90% ≤ SFF < 99%: SIL1 → HFT 0, SIL2 → HFT 1, SIL3 → HFT 1
 *   SFF ≥ 99%:       SIL1 → HFT 0, SIL2 → HFT 1, SIL3 → HFT 1
 */

#ifndef IEC61508_DIAGNOSTICS_H
#define IEC61508_DIAGNOSTICS_H

#include "iec61508_sif.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── Diagnostic Test Result ───────────────────────────────────────────────── */
typedef struct {
    int    test_id;
    char   name[64];
    double coverage_du;    /* Coverage of dangerous undetected failures */
    double coverage_dd;    /* Coverage of dangerous detected failures */
    double test_interval_h; /* Interval between tests [hours] */
    double test_duration_s; /* Test duration [seconds] */
    int    is_continuous;   /* 1 if continuously running */
    int    last_result_pass;/* 1 = pass, 0 = fail */
} iec61508_diag_test_t;

/* ── Diagnostic Suite ─────────────────────────────────────────────────────── */
typedef struct {
    iec61508_diag_test_t tests[16];
    int                   n_tests;
    double                total_dc;          /* Aggregate diagnostic coverage */
    double                total_sff;         /* Aggregate safe failure fraction */
    double                proof_test_interval_h;
    int                   diagnostics_healthy;
} iec61508_diag_suite_t;

/* ── HFT Requirements Table Entry ─────────────────────────────────────────── */
typedef struct {
    iec61508_sil_level_t    sil;
    iec61508_arch_type_t    arch_type;
    double                  sff_min;       /* SFF >= this value */
    int                     hft_required;  /* Required HFT */
    iec61508_sil_level_t    max_achievable_sil;
} iec61508_hft_entry_t;

/* ── API ──────────────────────────────────────────────────────────────────── */

/**
 * diag_compute_dc — Compute diagnostic coverage from λ_dd and λ_du.
 *   DC = λ_dd / (λ_dd + λ_du)
 * If total dangerous failures = 0, returns 1.0 (full coverage assumed).
 * Complexity: O(1).
 */
double diag_compute_dc(double lambda_dd, double lambda_du);

/**
 * diag_compute_sff — Compute safe failure fraction.
 *   SFF = (λ_sd + λ_su + λ_dd) / (λ_sd + λ_su + λ_dd + λ_du)
 * If total failure rate = 0, returns 1.0.
 * Complexity: O(1).
 */
double diag_compute_sff(double lambda_sd, double lambda_su,
                        double lambda_dd, double lambda_du);

/**
 * diag_lookup_hft — Look up minimum HFT required per IEC 61508-2 Tables 2 & 3.
 * Complexity: O(1).
 */
int diag_lookup_hft(iec61508_sil_level_t sil, iec61508_arch_type_t arch,
                    double sff);

/**
 * diag_max_achievable_sil — Determine the maximum SIL that can be claimed
 * given the subsystem type, SFF, and HFT.
 * Complexity: O(1).
 */
iec61508_sil_level_t diag_max_achievable_sil(iec61508_arch_type_t arch,
                                              double sff, int hft);

/**
 * diag_suite_init — Initialize diagnostic suite.
 * Complexity: O(1).
 */
void diag_suite_init(iec61508_diag_suite_t *suite);

/**
 * diag_suite_add_test — Add a diagnostic test to the suite.
 * Complexity: O(1).
 *
 * @return 0 on success, -1 if suite full
 */
int diag_suite_add_test(iec61508_diag_suite_t *suite,
                        const iec61508_diag_test_t *test);

/**
 * diag_suite_compute_aggregate_dc — Compute aggregate diagnostic coverage
 * from all tests. Uses sum of individual coverages capped at 1.0.
 * Complexity: O(N).
 */
double diag_suite_compute_aggregate_dc(const iec61508_diag_suite_t *suite);

/**
 * diag_suite_compute_aggregate_sff — Compute aggregate SFF accounting for
 * all diagnostic tests.
 * Complexity: O(N).
 */
double diag_suite_compute_aggregate_sff(const iec61508_diag_suite_t *suite,
                                         const iec61508_subsystem_t *sub);

/**
 * diag_proof_test_coverage — Estimate proof test coverage based on
 * diagnostic coverage and test interval.
 * Reference: IEC 61508-6 Annex B.3.3.
 * Complexity: O(1).
 */
double diag_proof_test_coverage(double dc, double proof_test_interval,
                                double diag_test_interval);

/**
 * diag_validate_coverage — Validate that diagnostic coverage is sufficient
 * for the target SIL and architecture type.
 * Complexity: O(1).
 */
int diag_validate_coverage(iec61508_sil_level_t target_sil,
                           iec61508_arch_type_t arch,
                           int hft,
                           double sff);

#ifdef __cplusplus
}
#endif

#endif /* IEC61508_DIAGNOSTICS_H */
