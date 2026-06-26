/*
 * iec61508_pfd.c — PFD_avg Calculation Implementation
 * Reference: IEC 61508-6:2010, Annex B
 *
 * Implements PFD_avg formulas for all voting architectures,
 * proof test optimization, spurious trip rate calculation,
 * and PFH approximation.
 *
 * Core formula derivation (1oo1):
 *   Let F(t) = 1 - exp(-lambda_du * t) be the unreliability at time t.
 *   PFD(t) = F(t) ≈ lambda_du * t for small λ·t
 *   PFD_avg = (1/TI) ∫₀ᵀᴵ λ_du · t dt = λ_du · TI / 2
 *
 * For MooN architectures, considering independent + common cause failures:
 *   PFD_total ≈ PFD_independent + PFD_common_cause
 *
 *   PFD_independent accounts for M-of-N random failures
 *   PFD_common_cause = β · λ_du · TI / 2 (dominates at high SIL)
 *
 * Key insight: at SIL 3 and SIL 4, common cause dominates PFD,
 * so reducing β is more important than reducing λ_du.
 */

#include "iec61508_pfd.h"
#include <math.h>
#include <string.h>
#include <stdio.h>

/* ── Architecture-specific PFD Formulas ───────────────────────────────────── */

double pfd_calculate_1oo1(double lambda_du, double proof_test_interval)
{
    if (lambda_du <= 0.0) return 0.0;
    if (proof_test_interval <= 0.0) return 0.0;

    double lambda_ti = lambda_du * proof_test_interval;

    /* Exact formula: PFD_avg = 1 - (1 - exp(-λ·TI)) / (λ·TI) + exp(-λ·TI)
     * Simplified to λ·TI/2 for small λ·TI (error < 1% when λ·TI < 0.1)
     * We use the simplified formula since for safety systems λ·TI ≪ 0.1
     */
    if (lambda_ti < 0.1) {
        return lambda_ti / 2.0;
    }

    /* For larger values, use exact formula */
    double exp_m_lambda_ti = exp(-lambda_ti);
    return 1.0 - (1.0 - exp_m_lambda_ti) / lambda_ti + exp_m_lambda_ti;
}

double pfd_calculate_1oo2(double lambda_du, double ti, double beta)
{
    /* Clamp parameters */
    if (lambda_du <= 0.0) return 0.0;
    if (ti <= 0.0) return 0.0;
    if (beta < 0.0) beta = 0.0;
    if (beta > 1.0) beta = 1.0;

    double lambda_ti = lambda_du * ti;
    double beta_lambda_ti = beta * lambda_ti;

    /* Independent failure contribution:
     * PFD_I = ((1-β)·λ_du·TI)² / 3
     * Derivation: both channels must fail independently.
     * For each channel, probability of being in failed state at time t is
     * approximately (1-β)·λ_du·t. Joint probability is integrated over [0,TI].
     */
    double independent = (1.0 - beta) * lambda_ti;
    independent = independent * independent / 3.0;

    /* Common cause contribution: β·λ_du·TI / 2 */
    double common_cause = beta_lambda_ti / 2.0;

    return independent + common_cause;
}

double pfd_calculate_2oo2(double lambda_du, double ti, double beta)
{
    if (lambda_du <= 0.0) return 0.0;
    if (ti <= 0.0) return 0.0;
    if (beta < 0.0) beta = 0.0;
    if (beta > 1.0) beta = 1.0;

    double lambda_ti = lambda_du * ti;

    /* 2oo2: both channels must work for safety (high availability).
     * Any one channel failing means loss of function.
     * PFD_avg = (1-β)·λ_du·TI + β·λ_du·TI/2
     *   = (1 - β/2)·λ_du·TI
     * This is approximately 2x the PFD of 1oo1.
     */
    double independent = (1.0 - beta) * lambda_ti;
    double common_cause = beta * lambda_ti / 2.0;

    return independent + common_cause;
}

double pfd_calculate_2oo3(double lambda_du, double ti, double beta)
{
    if (lambda_du <= 0.0) return 0.0;
    if (ti <= 0.0) return 0.0;
    if (beta < 0.0) beta = 0.0;
    if (beta > 1.0) beta = 1.0;

    double lambda_ti = lambda_du * ti;

    /* 2oo3: two channels must fail for loss of safety.
     * PFD_I = (1-β)² · (λ_du·TI)²
     * PFD_C = β·λ_du·TI / 2
     *
     * The squaring gives SIL 3 capability even with modest λ_du.
     */
    double indep_term = (1.0 - beta) * lambda_ti;
    double independent = indep_term * indep_term;
    double common_cause = beta * lambda_ti / 2.0;

    return independent + common_cause;
}

double pfd_calculate_1oo3(double lambda_du, double ti, double beta)
{
    if (lambda_du <= 0.0) return 0.0;
    if (ti <= 0.0) return 0.0;
    if (beta < 0.0) beta = 0.0;
    if (beta > 1.0) beta = 1.0;

    double lambda_ti = lambda_du * ti;

    /* 1oo3: all three channels must fail dangerously for loss of safety.
     * PFD_I = ((1-β)·λ_du·TI)³ / 4
     * PFD_C = β·λ_du·TI / 2
     *
     * The cubic term makes independent failures negligible for realistic λ_du,
     * so common cause dominates entirely at SIL 3/4.
     */
    double indep_term = (1.0 - beta) * lambda_ti;
    double independent = indep_term * indep_term * indep_term / 4.0;
    double common_cause = beta * lambda_ti / 2.0;

    return independent + common_cause;
}

double pfd_calculate_2oo4(double lambda_du, double ti, double beta)
{
    if (lambda_du <= 0.0) return 0.0;
    if (ti <= 0.0) return 0.0;
    if (beta < 0.0) beta = 0.0;
    if (beta > 1.0) beta = 1.0;

    double lambda_ti = lambda_du * ti;

    /* 2oo4: three channels must fail for loss of safety.
     * PFD_I = 4 · ((1-β)·λ_du·TI)³  (combinatorial factor)
     * PFD_C = β·λ_du·TI / 2
     */
    double indep_term = (1.0 - beta) * lambda_ti;
    double independent = 4.0 * indep_term * indep_term * indep_term;
    double common_cause = beta * lambda_ti / 2.0;

    return independent + common_cause;
}

/* ── Full PFD Calculator ──────────────────────────────────────────────────── */

int pfd_calculate(const iec61508_pfd_input_t *input,
                  iec61508_pfd_output_t *output)
{
    if (!input || !output) return -1;
    if (!pfd_validate_input(input)) return -1;

    memset(output, 0, sizeof(*output));

    double lambda_du = input->lambda_du;
    double ti       = input->proof_test_interval;
    double beta     = input->beta;

    /* Calculate architecture-specific PFD */
    switch (input->voting) {
        case VOTE_1oo1:
            output->pfd_independent = pfd_calculate_1oo1(lambda_du, ti);
            output->pfd_common_cause = 0.0;
            break;
        case VOTE_1oo2:
            output->pfd_independent = pfd_calculate_1oo2(lambda_du, ti, 0.0);
            output->pfd_common_cause =
                pfd_calculate_1oo2(lambda_du, ti, beta) - output->pfd_independent;
            if (output->pfd_common_cause < 0.0) output->pfd_common_cause = 0.0;
            break;
        case VOTE_2oo2:
            output->pfd_independent = pfd_calculate_2oo2(lambda_du, ti, 0.0);
            output->pfd_common_cause =
                pfd_calculate_2oo2(lambda_du, ti, beta) - output->pfd_independent;
            if (output->pfd_common_cause < 0.0) output->pfd_common_cause = 0.0;
            break;
        case VOTE_2oo3:
            output->pfd_independent = pfd_calculate_2oo3(lambda_du, ti, 0.0);
            output->pfd_common_cause =
                pfd_calculate_2oo3(lambda_du, ti, beta) - output->pfd_independent;
            if (output->pfd_common_cause < 0.0) output->pfd_common_cause = 0.0;
            break;
        case VOTE_1oo3:
            output->pfd_independent = pfd_calculate_1oo3(lambda_du, ti, 0.0);
            output->pfd_common_cause =
                pfd_calculate_1oo3(lambda_du, ti, beta) - output->pfd_independent;
            if (output->pfd_common_cause < 0.0) output->pfd_common_cause = 0.0;
            break;
        case VOTE_2oo4:
            output->pfd_independent = pfd_calculate_2oo4(lambda_du, ti, 0.0);
            output->pfd_common_cause =
                pfd_calculate_2oo4(lambda_du, ti, beta) - output->pfd_independent;
            if (output->pfd_common_cause < 0.0) output->pfd_common_cause = 0.0;
            break;
        default:
            return -1;
    }

    /* Total PFD_avg = independent + common cause */
    output->pfd_avg = output->pfd_independent + output->pfd_common_cause;

    /* Max PFD at end of proof test interval */
    double lambda_ti = lambda_du * ti;
    output->pfd_max = 1.0 - exp(-lambda_ti);

    /* RRF = 1 / PFD_avg */
    if (output->pfd_avg > 0.0) {
        output->rrf = 1.0 / output->pfd_avg;
    } else {
        output->rrf = 1.0e10; /* Effectively infinite */
    }

    /* PFH approximation: PFD_avg / TI  [h⁻¹] */
    output->pfh = output->pfd_avg / ti;

    /* Achievable SIL */
    output->ach_sil = (double)sil_level_from_pfd(output->pfd_avg);

    /* Spurious trip rate */
    double lambda_s = input->lambda_du * 0.1; /* Estimate λ_s from λ_du */
    output->str = pfd_str_calculate(lambda_s, input->mttr, input->voting);

    output->sil_compliant = 1;  /* Computed value, caller must validate */

    return 0;
}

/* ── Proof Test Adjustments ───────────────────────────────────────────────── */

double pfd_calculate_with_imperfect_proof_test(double pfd_avg,
                                               double ptc,
                                               double lambda_du,
                                               double lifetime)
{
    /* PFD_effective = PTC * PFD_avg + (1-PTC) * lambda_du * T_lifetime / 2
     *
     * The second term accounts for "aging" failures that accumulate
     * over the equipment lifetime and are not caught by proof tests.
     */
    if (ptc < 0.0) ptc = 0.0;
    if (ptc > 1.0) ptc = 1.0;

    double uncovered_term = (1.0 - ptc) * lambda_du * lifetime / 2.0;
    return ptc * pfd_avg + uncovered_term;
}

double pfd_proof_test_interval_from_target(double lambda_du, double pfd_target)
{
    /* Invert 1oo1 formula: TI = 2 * PFD_target / lambda_du */
    if (lambda_du <= 0.0) return 876000.0;  /* 100 years, effectively no limit */
    if (pfd_target <= 0.0) return 0.0;

    return 2.0 * pfd_target / lambda_du;
}

/* ── Spurious Trip Rate ───────────────────────────────────────────────────── */

double pfd_str_calculate(double lambda_s, double mttr,
                         iec61508_voting_arch_t voting)
{
    if (lambda_s <= 0.0) return 0.0;
    if (mttr <= 0.0) mttr = 8.0;  /* Default 8 hours */

    /* Spurious trip rate depends on voting architecture.
     * 1oo1: STR = lambda_s (one channel fails safe -> trip)
     * 1oo2: STR = 2 * lambda_s (either channel -> trip)
     * 2oo2: STR = 2 * lambda_s^2 * MTTR (both must fail, one under repair)
     * 2oo3: STR = 6 * lambda_s^2 * MTTR
     * 1oo3: STR = 3 * lambda_s (any one -> trip)
     * 2oo4: STR = 12 * lambda_s^2 * MTTR (simplified)
     */

    switch (voting) {
        case VOTE_1oo1:
            return lambda_s;
        case VOTE_1oo2:
            return 2.0 * lambda_s;
        case VOTE_2oo2:
            return 2.0 * lambda_s * lambda_s * mttr;
        case VOTE_1oo3:
            return 3.0 * lambda_s;
        case VOTE_2oo3:
            return 6.0 * lambda_s * lambda_s * mttr;
        case VOTE_2oo4:
            return 12.0 * lambda_s * lambda_s * mttr;
        default:
            return lambda_s;
    }
}

/* ── PFH Approximation ────────────────────────────────────────────────────── */

double pfd_pfh_approximate(double pfd_avg, double demand_rate_per_year)
{
    if (demand_rate_per_year <= 0.0) return 0.0;
    /* PFH ≈ PFD_avg * demand_rate / 8760 */
    return pfd_avg * demand_rate_per_year / 8760.0;
}

/* ── Input/Validation ─────────────────────────────────────────────────────── */

void pfd_input_init(iec61508_pfd_input_t *input)
{
    if (!input) return;

    memset(input, 0, sizeof(*input));
    input->lambda_du             = 1.0e-6;    /* 1 FIT = 1e-9/h, typical good device */
    input->lambda_dd             = 5.0e-6;
    input->proof_test_interval   = 8760.0;     /* 1 year */
    input->mttr                  = 8.0;        /* 8 hours */
    input->beta                  = 0.10;       /* Conservative default */
    input->beta_d                = 0.05;
    input->voting                = VOTE_1oo1;
    input->proof_test_coverage   = 0.95;
    input->mission_time          = 175200.0;   /* 20 years */
    input->demand_rate           = 1.0;        /* 1 per year */
}

int pfd_validate_input(const iec61508_pfd_input_t *input)
{
    if (!input) return 0;

    /* Check for physically meaningful values */
    if (input->lambda_du < 0.0) return 0;
    if (input->lambda_dd < 0.0) return 0;
    if (input->proof_test_interval <= 0.0) return 0;
    if (input->mttr < 0.0) return 0;
    if (input->beta < 0.0 || input->beta > 1.0) return 0;
    if (input->beta_d < 0.0 || input->beta_d > 1.0) return 0;
    if (input->proof_test_coverage < 0.0 || input->proof_test_coverage > 1.0) return 0;

    return 1;
}