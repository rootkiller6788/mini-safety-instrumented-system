/*
 * iec61508_pfd.h — PFD_avg Calculations for Safety Instrumented Functions
 * Reference: IEC 61508-6:2010, Annex B
 *
 * Probability of Failure on Demand (average) is the primary metric for
 * SIL verification in low demand mode. Different voting architectures
 * have different PFD_avg formulas derived from Markov models and
 * simplified equations.
 *
 * Key formulas (simplified, assuming λ·TI << 1):
 *
 * 1oo1: PFD_avg = λ_du · TI / 2
 * 1oo2: PFD_avg ≈ (λ_du · TI)² / 3 + β · λ_du · TI / 2
 * 2oo2: PFD_avg ≈ λ_du · TI
 * 2oo3: PFD_avg ≈ (λ_du · TI)² + β · λ_du · TI / 2
 *
 * Where:
 *   λ_du = dangerous undetected failure rate [h⁻¹]
 *   TI   = proof test interval [h]
 *   β    = common cause beta factor
 *   λ_du·TI = dangerous undetected demand probability per channel
 */

#ifndef IEC61508_PFD_H
#define IEC61508_PFD_H

#include "iec61508_voting.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── PFD Calculation Input ────────────────────────────────────────────────── */
typedef struct {
    double lambda_du;          /* Dangerous undetected failure rate [h⁻¹] */
    double lambda_dd;          /* Dangerous detected failure rate [h⁻¹] */
    double proof_test_interval; /* TI: proof test interval [h] */
    double mttr;               /* Mean Time To Repair [h] */
    double beta;               /* Common cause beta factor (0-1) */
    double beta_d;             /* Beta factor for detectable dangerous failures */
    iec61508_voting_arch_t voting; /* Voting architecture */
    int    proof_test_coverage; /* PCT: proof test coverage (0-1) */
    double mission_time;       /* Mission time [h], for non-continuous operation */
    double demand_rate;        /* Demand rate [year⁻¹], for demand analysis */
} iec61508_pfd_input_t;

/* ── PFD Calculation Output ──────────────────────────────────────────────── */
typedef struct {
    double pfd_avg;             /* Average PFD */
    double pfd_max;             /* Maximum PFD (at end of proof test interval) */
    double pfd_independent;     /* PFD contribution from independent failures */
    double pfd_common_cause;    /* PFD contribution from common cause failures */
    double pfh;                 /* PFH equivalent [h⁻¹] (approximation) */
    double rrf;                 /* Risk Reduction Factor */
    double str;                 /* Spurious Trip Rate [h⁻¹] */
    double ach_sil;             /* Achievable SIL based on PFD_avg */
    int    sil_compliant;       /* 1 if meets minimum SIL requirement */
} iec61508_pfd_output_t;

/* ── PFD Calculator ──────────────────────────────────────────────────────── */

/**
 * pfd_calculate_1oo1 — PFD_avg for single channel.
 *   PFD_avg = λ_du · TI / 2
 * Derivation: uniform distribution of failure over proof test interval,
 *   average unreliability over [0, TI] is TI/2.
 * Reference: IEC 61508-6:2010, B.2.1.
 * Complexity: O(1).
 */
double pfd_calculate_1oo1(double lambda_du, double proof_test_interval);

/**
 * pfd_calculate_1oo2 — PFD_avg for 1oo2 voting.
 * Formula: PFD_avg = ( (1-β)·λ_du·TI )² / 3  +  β·λ_du·TI / 2
 * The first term covers independent failures, the second common cause.
 * Reference: IEC 61508-6:2010, B.2.2.2.
 * Complexity: O(1).
 */
double pfd_calculate_1oo2(double lambda_du, double ti, double beta);

/**
 * pfd_calculate_2oo2 — PFD_avg for 2oo2 voting.
 * Formula: PFD_avg = (1-β)·λ_du·TI + β·λ_du·TI/2
 * A single channel failure is sufficient for loss of safety (both needed).
 * Reference: IEC 61508-6:2010, B.2.3.
 * Complexity: O(1).
 */
double pfd_calculate_2oo2(double lambda_du, double ti, double beta);

/**
 * pfd_calculate_2oo3 — PFD_avg for 2oo3 voting.
 * Formula: PFD_avg = (1-β)·(λ_du·TI)² + β·λ_du·TI/2
 * Two out of three must fail dangerously for loss of safety.
 * Reference: IEC 61508-6:2010, B.2.4.
 * Complexity: O(1).
 */
double pfd_calculate_2oo3(double lambda_du, double ti, double beta);

/**
 * pfd_calculate_1oo3 — PFD_avg for 1oo3 voting.
 * Formula: PFD_avg = (λ_du·TI)³ / 4 + β·λ_du·TI/2
 * Highly fail-safe; all three must fail dangerously for loss.
 * Complexity: O(1).
 */
double pfd_calculate_1oo3(double lambda_du, double ti, double beta);

/**
 * pfd_calculate_2oo4 — PFD_avg for 2oo4 voting.
 * Complexity: O(1).
 */
double pfd_calculate_2oo4(double lambda_du, double ti, double beta);

/**
 * pfd_calculate — Full PFD calculation for any architecture.
 * Delegates to architecture-specific formulas. Fills output struct.
 * Complexity: O(1).
 *
 * @param  input   Input parameters (λ, TI, β, voting architecture)
 * @param  output  Output structure (caller-allocated)
 * @return         0 on success, -1 on invalid input
 */
int pfd_calculate(const iec61508_pfd_input_t *input,
                  iec61508_pfd_output_t *output);

/**
 * pfd_calculate_with_imperfect_proof_test — Adjust PFD_avg for imperfect
 * proof test coverage (PTC < 100%).
 *   PFD_avg_effective = PTC · PFD_avg + (1-PTC) · λ_du · T_lifetime / 2
 * Reference: IEC 61508-6:2010, B.3.3.
 * Complexity: O(1).
 */
double pfd_calculate_with_imperfect_proof_test(double pfd_avg,
                                               double ptc,
                                               double lambda_du,
                                               double lifetime);

/**
 * pfd_proof_test_interval_from_target — Calculate required proof test
 * interval to achieve target PFD_avg.
 * Inverts the PFD_avg formula for 1oo1:
 *   TI = 2 · PFD_target / λ_du
 * Complexity: O(1).
 */
double pfd_proof_test_interval_from_target(double lambda_du, double pfd_target);

/**
 * pfd_str_calculate — Compute Spurious Trip Rate (STR) for a voting
 * architecture.
 * 1oo1: STR = λ_s
 * 1oo2: STR = 2·λ_s
 * 2oo2: STR ≈ 2·λ_s²·MTTR / (1 + λ_s·MTTR)
 * 2oo3: STR = 6·λ_s²·MTTR
 * Complexity: O(1).
 */
double pfd_str_calculate(double lambda_s, double mttr,
                         iec61508_voting_arch_t voting);

/**
 * pfd_pfh_approximate — Approximate PFH from PFD_avg for low demand mode.
 *   PFH ≈ PFD_avg · demand_rate / 8760
 * where 8760 = hours per year.
 * Complexity: O(1).
 */
double pfd_pfh_approximate(double pfd_avg, double demand_rate_per_year);

/**
 * pfd_input_init — Initialize PFD input structure with safe defaults.
 * Complexity: O(1).
 */
void pfd_input_init(iec61508_pfd_input_t *input);

/**
 * pfd_validate_input — Check for physically meaningful input values.
 * Returns 1 if valid, 0 with error indicators otherwise.
 * Complexity: O(1).
 */
int pfd_validate_input(const iec61508_pfd_input_t *input);

#ifdef __cplusplus
}
#endif

#endif /* IEC61508_PFD_H */
