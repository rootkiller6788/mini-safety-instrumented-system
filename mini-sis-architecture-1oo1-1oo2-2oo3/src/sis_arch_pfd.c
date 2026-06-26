/*
 * sis_arch_pfd.c ? PFD/PFDavg Calculation for MooN Architectures
 *
 * Domain: SIS Probability of Failure on Demand
 * Reference: IEC 61508-6:2010 Annex B ? PFDavg formulas
 *             ISA-TR84.00.02-2015 ? SIL verification
 *             Rausand & Hoyland (2004) "System Reliability Theory"
 *             Gruhn & Cheddie (2006) "Safety Instrumented Systems"
 *
 * Knowledge Coverage:
 *   L1: PFDavg, PFH, RRF definitions and computing
 *   L2: Low demand vs high demand mode
 *   L4: IEC 61508-6 standard formulas for 1oo1, 1oo2, 2oo2, 2oo3, 2oo4, 3oo4
 *   L5: Generalized MooN calculator, Markov-based PFD
 *   L5: Imperfect proof test modeling (PTC < 100%)
 *   L5: Time-dependent PFD(t) and optimal proof test interval
 *
 * Course Alignment:
 *   Stanford ENGR205 ? Safety loop reliability analysis
 *   MIT 6.302 ? Redundant system reliability
 *   CMU 24-677 ? Fault-tolerant system probability models
 *   Purdue ME 575 ? Industrial process safety quantification
 */

#include "sis_arch_pfd.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*===========================================================================
 * Helper: classify PFDavg into SIL level
 *===========================================================================*/

static SIL_Level pfdavg_to_sil(double pfdavg)
{
    if (pfdavg <= 0.0) return SIL_4;
    if (pfdavg < 1e-5) return SIL_4;
    if (pfdavg < 1e-4) return SIL_4;  /* [1e-5, 1e-4) */
    if (pfdavg < 1e-3) return SIL_3;  /* [1e-4, 1e-3) */
    if (pfdavg < 1e-2) return SIL_2;  /* [1e-3, 1e-2) */
    if (pfdavg < 1e-1) return SIL_1;  /* [1e-2, 1e-1) */
    return SIL_0;
}

static SIL_Level pfh_to_sil(double pfh)
{
    if (pfh <= 0.0) return SIL_4;
    if (pfh < 1e-9) return SIL_4;
    if (pfh < 1e-8) return SIL_4;
    if (pfh < 1e-7) return SIL_3;
    if (pfh < 1e-6) return SIL_2;
    if (pfh < 1e-5) return SIL_1;
    return SIL_0;
}

/*===========================================================================
 * L4: IEC 61508-6 Standard PFDavg Formulas
 *===========================================================================*/

/**
 * 1oo1 PFDavg ? single channel, HFT = 0.
 *
 * Formula: PFDavg = lambda_DU * T1 / 2
 *
 * Derivation: For a single channel with constant failure rate lambda_DU,
 * the unavailability U(t) = 1 - exp(-lambda_DU * t) ? lambda_DU * t
 * (for small lambda_DU * t). Over the proof test interval [0, T1],
 * average = (1/T1) * integral_0^T1 lambda_DU * t dt = lambda_DU * T1 / 2.
 *
 * Reference: IEC 61508-6 B.2.1
 */
double pfd_1oo1(double lambda_du, double t1_hours)
{
    if (lambda_du < 0.0 || t1_hours <= 0.0) {
        return -1.0;
    }
    return (lambda_du * t1_hours) / 2.0;
}

/**
 * 1oo2 PFDavg ? dual channel with common cause.
 *
 * Formula:
 *   PFDavg = ((1-beta)*lambda_DU*T1)^2 / 3 + beta*lambda_DU*T1/2
 *
 * Term 1: independent dual failure
 *   For 2 independent channels, the probability both fail = P(chan1)*P(chan2)
 *   Over the interval [0, T1], average = ((1-beta)*lambda_DU*T1)^2 / 3
 *
 * Term 2: common cause failure (beta factor)
 *   Behaves like a single channel with effective rate = beta*lambda_DU
 *   => beta * lambda_DU * T1 / 2
 *
 * Reference: IEC 61508-6 B.2.2
 */
double pfd_1oo2(double lambda_du, double t1_hours, double beta)
{
    if (lambda_du < 0.0 || t1_hours <= 0.0 || beta < 0.0 || beta > 1.0) {
        return -1.0;
    }

    double lambda_independent = (1.0 - beta) * lambda_du;
    double term_independent = (lambda_independent * t1_hours) * (lambda_independent * t1_hours) / 3.0;
    double term_common = beta * lambda_du * t1_hours / 2.0;

    return term_independent + term_common;
}

/**
 * 2oo2 PFDavg ? both channels must fail (effectively worse than 1oo1).
 *
 * Formula: PFDavg = lambda_DU * T1
 *
 * Either channel failing constitutes a dangerous failure (both are needed
 * for the safety function, so either failing = function lost).
 * Each channel has PFDavg = lambda_DU*T1/2.
 * System PFDavg = PFD1 + PFD2 - PFD1*PFD2 ? lambda_DU*T1 (for small values).
 *
 * Reference: IEC 61508-6 B.2.3
 */
double pfd_2oo2(double lambda_du, double t1_hours)
{
    if (lambda_du < 0.0 || t1_hours <= 0.0) {
        return -1.0;
    }
    double pfd_single = pfd_1oo1(lambda_du, t1_hours);
    /* For 2 independent channels, either failing = system down */
    return 2.0 * pfd_single - pfd_single * pfd_single;
}

/**
 * 2oo3 PFDavg ? triple modular redundancy (TMR) with common cause.
 *
 * Formula:
 *   PFDavg = ((1-beta)*lambda_DU*T1)^2 / 1 + beta*lambda_DU*T1/2
 *
 * The coefficient for the independent term is 1 (vs 1/3 for 1oo2).
 * This means 2oo3 has slightly higher PFDavg than 1oo2 for the same
 * lambda_DU, but significantly better spurious trip performance.
 *
 * Explanation: For 2oo3, 2 of 3 channels must fail for the system to fail.
 * There are C(3,2) = 3 ways to have 2 failures out of 3.
 * P(two fail) = 3 * (lambda_DU*t)^2 (for small lambda_DU*t)
 * Average = (1/T1) * integral_0^T1 3*(lambda_DU*t)^2 dt = (lambda_DU*T1)^2
 *
 * Reference: IEC 61508-6 B.2.4
 */
double pfd_2oo3(double lambda_du, double t1_hours, double beta)
{
    if (lambda_du < 0.0 || t1_hours <= 0.0 || beta < 0.0 || beta > 1.0) {
        return -1.0;
    }

    double lambda_independent = (1.0 - beta) * lambda_du;
    double term_independent = (lambda_independent * t1_hours) * (lambda_independent * t1_hours);
    double term_common = beta * lambda_du * t1_hours / 2.0;

    return term_independent + term_common;
}

/**
 * 2oo4 PFDavg ? quad channel, 2 of 4.
 *
 * Formula (simplified):
 *   PFDavg = ((1-beta)*lambda_DU*T1)^3 + beta*lambda_DU*T1/2
 *
 * For 2oo4, at least 3 independent channels must fail.
 * C(4,3) = 4 ways, plus C(4,4) = 1 way for all 4.
 * Third-order approximation: ~ (lambda_DU*T1)^3.
 *
 * Note: The simplified formula from IEC 61508-6 uses a third-order term.
 */
double pfd_2oo4(double lambda_du, double t1_hours, double beta)
{
    if (lambda_du < 0.0 || t1_hours <= 0.0 || beta < 0.0 || beta > 1.0) {
        return -1.0;
    }

    double lambda_independent = (1.0 - beta) * lambda_du;
    double lam_t = lambda_independent * t1_hours;
    double term_independent = lam_t * lam_t * lam_t;  /* third order */
    double term_common = beta * lambda_du * t1_hours / 2.0;

    return term_independent + term_common;
}

/**
 * 3oo4 PFDavg ? quad channel, 3 of 4.
 *
 * Formula:
 *   PFDavg = 2*((1-beta)*lambda_DU*T1)^2 + beta*lambda_DU*T1/2
 *
 * For 3oo4, at least 2 independent channels must fail.
 * C(4,2) = 6 ways, but some of these are third-order in practice.
 * Simplified: 2*(lambda_DU*T1)^2 (the coefficient is 2).
 */
double pfd_3oo4(double lambda_du, double t1_hours, double beta)
{
    if (lambda_du < 0.0 || t1_hours <= 0.0 || beta < 0.0 || beta > 1.0) {
        return -1.0;
    }

    double lambda_independent = (1.0 - beta) * lambda_du;
    double lam_t = lambda_independent * t1_hours;
    double term_independent = 2.0 * lam_t * lam_t;
    double term_common = beta * lambda_du * t1_hours / 2.0;

    return term_independent + term_common;
}

/*===========================================================================
 * L4: IEC 61508-6 PFH Formulas (High Demand / Continuous Mode)
 *===========================================================================*/

/**
 * 1oo1 PFH = lambda_DU
 *
 * For a single channel in high demand mode, the dangerous failure rate
 * directly gives the probability of failure per hour.
 */
double pfh_1oo1(double lambda_du)
{
    if (lambda_du < 0.0) return -1.0;
    return lambda_du;
}

/**
 * 1oo2 PFH = 2*((1-beta)*lambda_DU)^2*T1 + beta*lambda_DU
 *
 * The time-dependent unavailability of a 1oo2 system, expressed per hour.
 * Reference: IEC 61508-6 B.3.2
 */
double pfh_1oo2(double lambda_du, double t1_hours, double beta)
{
    if (lambda_du < 0.0 || t1_hours <= 0.0 || beta < 0.0 || beta > 1.0) {
        return -1.0;
    }
    double lam = (1.0 - beta) * lambda_du;
    return 2.0 * lam * lam * t1_hours + beta * lambda_du;
}

/**
 * 2oo3 PFH = 6*((1-beta)*lambda_DU)^2*T1 + beta*lambda_DU
 *
 * The factor 6 comes from: 3 (pairs of channels that can fail) times 2
 * (each pair failing independently).
 */
double pfh_2oo3(double lambda_du, double t1_hours, double beta)
{
    if (lambda_du < 0.0 || t1_hours <= 0.0 || beta < 0.0 || beta > 1.0) {
        return -1.0;
    }
    double lam = (1.0 - beta) * lambda_du;
    return 6.0 * lam * lam * t1_hours + beta * lambda_du;
}

/**
 * 2oo2 PFH = 2*lambda_DU
 *
 * Both channels experiencing the same rate, series-reliability wise.
 */
double pfh_2oo2(double lambda_du)
{
    if (lambda_du < 0.0) return -1.0;
    return 2.0 * lambda_du;
}

/*===========================================================================
 * L5: Generalized MooN PFD/PFH Calculator
 *===========================================================================*/

/**
 * Internal helper: compute PFDavg for arbitrary MooN using
 * IEC 61508-6 beta-factor approximation.
 */
double pfd_moon_internal(int m, int n, double lambda_du, double t1, double beta)
{
    if (n == 1 && m == 1) {
        return pfd_1oo1(lambda_du, t1);
    }
    if (n == 2 && m == 1) {
        return pfd_1oo2(lambda_du, t1, beta);
    }
    if (n == 2 && m == 2) {
        return pfd_2oo2(lambda_du, t1);
    }
    if (n == 3 && m == 2) {
        return pfd_2oo3(lambda_du, t1, beta);
    }
    if (n == 4 && m == 2) {
        return pfd_2oo4(lambda_du, t1, beta);
    }
    if (n == 4 && m == 3) {
        return pfd_3oo4(lambda_du, t1, beta);
    }

    /* General approximation for arbitrary MooN:
     * PFDavg ? C(n, n-m+1) * ((1-beta)*lambda_DU*T1)^(n-m+1) / (n-m+2)
     *         + beta * lambda_DU * T1 / 2
     *
     * where C(a,b) = combinations "a choose b"
     */

    /* Compute binomial coefficient C(n, n-m+1) iteratively to avoid overflow */
    int r = n - m + 1;  /* number of channels that must fail */
    double binom = 1.0;
    for (int i = 1; i <= r; i++) {
        binom = binom * (n - r + i) / (double)i;
    }

    double lambda_independent = (1.0 - beta) * lambda_du;
    double lam_t = lambda_independent * t1;
    double term_independent = binom * pow(lam_t, r) / (double)(r + 1);
    double term_common = beta * lambda_du * t1 / 2.0;

    return term_independent + term_common;
}

double pfd_moon_general(const PFDParams *params)
{
    if (params == NULL) return -1.0;
    return pfd_moon_internal(params->m_threshold, params->n_channels,
                              params->lambda_du, params->t1_hours, params->beta);
}

double pfh_moon_general(const PFDParams *params)
{
    if (params == NULL) return -1.0;

    int m = params->m_threshold;
    int n = params->n_channels;
    double lambda_du = params->lambda_du;
    double t1 = params->t1_hours;
    double beta = params->beta;

    if (n == 1 && m == 1) return pfh_1oo1(lambda_du);
    if (n == 2 && m == 1) return pfh_1oo2(lambda_du, t1, beta);
    if (n == 2 && m == 2) return pfh_2oo2(lambda_du);
    if (n == 3 && m == 2) return pfh_2oo3(lambda_du, t1, beta);

    /* General approximation: PFH ? C(n, n-m+1) * (n-m+1) * ((1-beta)*lambda_DU)^(n-m+1) * T1^(n-m) + beta*lambda_DU */
    int r = n - m + 1;
    double binom = 1.0;
    for (int i = 1; i <= r; i++) {
        binom = binom * (n - r + i) / (double)i;
    }

    double lam = (1.0 - beta) * lambda_du;
    double term_independent = binom * r * pow(lam, r) * pow(t1, r - 1);
    double term_common = beta * lambda_du;

    return term_independent + term_common;
}

PFDResult pfd_calculate_full(const PFDParams *params,
                             SIL_Level target_sil,
                             DemandMode dm)
{
    PFDResult result;
    memset(&result, 0, sizeof(result));

    if (params == NULL) {
        result.achieved_sil = SIL_0;
        result.sil_met = false;
        return result;
    }

    result.pfdavg = pfd_moon_internal(params->m_threshold, params->n_channels,
                                       params->lambda_du, params->t1_hours, params->beta);
    result.pfh    = pfh_moon_general(params);

    if (result.pfdavg > 0.0) {
        result.rrf = 1.0 / result.pfdavg;
    } else {
        result.rrf = INFINITY;
    }

    if (dm == DEMAND_MODE_LOW) {
        result.achieved_sil = pfdavg_to_sil(result.pfdavg);
    } else {
        result.achieved_sil = pfh_to_sil(result.pfh);
    }

    result.sil_met = (result.achieved_sil >= target_sil);
    result.str = 0.0;  /* filled in by spurious trip module */

    return result;
}

/*===========================================================================
 * L2: Imperfect Proof Test Modeling
 *===========================================================================*/

/**
 * 1oo1 PFDavg with imperfect proof tests.
 *
 * PFDavg = lambda_DU * PTC * T1/2 + lambda_DU * (1-PTC) * T_LIFE/2
 *
 * where:
 *   PTC    = Proof Test Coverage (fraction of DU failures found)
 *   T_LIFE = System lifetime (non-detectable failures accumulate until replacement)
 *
 * Reference: IEC 61508-6 B.3.2.5
 */
double pfd_1oo1_imperfect_test(double lambda_du, double t1_hours,
                               double ptc, double t_life)
{
    if (lambda_du < 0.0 || t1_hours <= 0.0 || ptc < 0.0 || ptc > 1.0 || t_life <= 0.0) {
        return -1.0;
    }

    double term_detected = lambda_du * ptc * t1_hours / 2.0;
    double term_undetected = lambda_du * (1.0 - ptc) * t_life / 2.0;

    return term_detected + term_undetected;
}

/*===========================================================================
 * L5: Time-Dependent PFD (Exact Solution)
 *===========================================================================*/

/**
 * Time-dependent PFD(t) for 1oo1:
 *   PFD(t) = 1 - exp(-lambda_DU * t)
 *
 * This is the exact exponential reliability model.
 * For small lambda_DU * t: PFD(t) ? lambda_DU * t
 * At t = T1:    PFD(T1) ? lambda_DU * T1 (the end-of-interval value)
 * Average:      PFDavg = lambda_DU * T1 / 2 (for small lambda_DU*T1)
 */
double pfd_1oo1_time_varying(double lambda_du, double t_hours)
{
    if (lambda_du < 0.0 || t_hours < 0.0) {
        return -1.0;
    }
    if (lambda_du == 0.0) return 0.0;
    return 1.0 - exp(-lambda_du * t_hours);
}

/**
 * Compute time-dependent state probabilities for 1oo2 Markov model.
 *
 * States:
 *   0: Both channels healthy
 *   1: One channel failed DU (trip still available)
 *   2: Both channels failed DU (system down ? SIF unavailable)
 *
 * State equations:
 *   dP0/dt = -2*lambda_DU * P0
 *   dP1/dt = 2*lambda_DU * P0 - lambda_DU * P1
 *   dP2/dt = lambda_DU * P1
 *
 * With initial condition P0(0) = 1, P1(0) = 0, P2(0) = 0.
 *
 * Exact solution:
 *   P0(t) = exp(-2*lambda_DU*t)
 *   P1(t) = 2*exp(-lambda_DU*t) - 2*exp(-2*lambda_DU*t)
 *   P2(t) = 1 - 2*exp(-lambda_DU*t) + exp(-2*lambda_DU*t)
 *
 * Reference: IEC 61508-6 B.4
 */
void pfd_1oo2_markov_probs(double lambda_du, double t_hours, double probs_out[3])
{
    if (lambda_du < 0.0 || t_hours < 0.0 || probs_out == NULL) {
        return;
    }

    if (lambda_du == 0.0) {
        probs_out[0] = 1.0;
        probs_out[1] = 0.0;
        probs_out[2] = 0.0;
        return;
    }

    double exp_l = exp(-lambda_du * t_hours);
    double exp_2l = exp(-2.0 * lambda_du * t_hours);

    probs_out[0] = exp_2l;                                    /* P0: both healthy */
    probs_out[1] = 2.0 * exp_l - 2.0 * exp_2l;               /* P1: one failed */
    probs_out[2] = 1.0 - 2.0 * exp_l + exp_2l;               /* P2: both failed */
}

/**
 * Steady-state unavailability for 1oo2 with repair (Markov model with repair).
 *
 * With online repair capability:
 *   U_1oo2 = (lambda_DU * MTTR)^2 + beta * lambda_DU * MTTR
 *
 * The system reaches a steady-state because failed channels are repaired
 * at rate mu = 1/MTTR. The unavailability is the long-run probability
 * of being in the failed state.
 *
 * Reference: Rausand & Hoyland (2004) "System Reliability Theory", Ch. 8
 */
double pfd_1oo2_steady_state(double lambda_du, double mttr_hours, double beta)
{
    if (lambda_du < 0.0 || mttr_hours <= 0.0 || beta < 0.0 || beta > 1.0) {
        return -1.0;
    }

    double term_independent = (lambda_du * mttr_hours) * (lambda_du * mttr_hours);
    double term_common = beta * lambda_du * mttr_hours;

    return term_independent + term_common;
}

/*===========================================================================
 * L5: Optimal Proof Test Interval
 *===========================================================================*/

/**
 * Compute the optimal proof test interval that minimizes total cost.
 *
 * Total annual cost = C_test / T1 + PFDavg(T1) * C_failure * demand_rate
 *
 * For a 1oo1 architecture:
 *   PFDavg(T1) = lambda_DU * T1 / 2
 *
 * Taking derivative and solving for T1:
 *   d/dT1 [C_test/T1 + lambda_DU*T1*C_failure/2] = 0
 *   -C_test/T1^2 + lambda_DU*C_failure/2 = 0
 *   T1_opt = sqrt(2 * C_test / (lambda_DU * C_failure))
 *
 * This balances the cost of frequent testing against the cost of failure.
 *
 * Reference: Gruhn & Cheddie (2006) "Safety Instrumented Systems", Ch. 6
 */
double pfd_optimal_proof_test_interval(double lambda_du,
                                       double cost_test,
                                       double cost_failure)
{
    if (lambda_du <= 0.0 || cost_test <= 0.0 || cost_failure <= 0.0) {
        return -1.0;
    }

    return sqrt(2.0 * cost_test / (lambda_du * cost_failure));
}

/*===========================================================================
 * L8: Advanced PFD Analysis Functions
 *===========================================================================*/

/**
 * Compute PFDavg using the full IEC 61508-6 formula including
 * diagnostic coverage and repair times.
 *
 * For 1oo1 with diagnostics:
 *   PFDavg = lambda_DU * T1/2 + lambda_DD * MTTR
 *
 * The second term accounts for dangerous detected failures that are
 * repaired (mean time to restore = MTTR).
 *
 * @return PFDavg considering diagnostics
 */
double pfd_1oo1_with_diagnostics(double lambda_du, double lambda_dd,
                                  double t1_hours, double mttr_hours)
{
    if (lambda_du < 0.0 || lambda_dd < 0.0 || t1_hours <= 0.0 || mttr_hours <= 0.0) {
        return -1.0;
    }
    return (lambda_du * t1_hours / 2.0) + (lambda_dd * mttr_hours);
}

/**
 * Compute PFDavg for 1oo2 with full diagnostics model.
 *
 * PFDavg = ((1-beta)*lambda_DU)^2 * T1^2 / 3
 *        + ((1-beta)*lambda_DD)^2 * MTTR^2
 *        + beta * (lambda_DU * T1/2 + lambda_DD * MTTR)
 *
 * This is the complete IEC 61508-6 formula for 1oo2.
 */
double pfd_1oo2_with_diagnostics(double lambda_du, double lambda_dd,
                                  double t1_hours, double mttr_hours, double beta)
{
    if (lambda_du < 0.0 || lambda_dd < 0.0 || t1_hours <= 0.0 ||
        mttr_hours <= 0.0 || beta < 0.0 || beta > 1.0) {
        return -1.0;
    }

    double lam_du_ind = (1.0 - beta) * lambda_du;
    double lam_dd_ind = (1.0 - beta) * lambda_dd;

    double term_du = (lam_du_ind * t1_hours) * (lam_du_ind * t1_hours) / 3.0;
    double term_dd = (lam_dd_ind * mttr_hours) * (lam_dd_ind * mttr_hours);
    double term_cc = beta * (lambda_du * t1_hours / 2.0 + lambda_dd * mttr_hours);

    return term_du + term_dd + term_cc;
}

/**
 * Compute the required proof test interval T1 to achieve a target PFDavg.
 *
 * For 1oo1:
 *   T1_max = 2 * PFDavg_target / lambda_DU
 *
 * For 1oo2 (solving approximately):
 *   T1_max ? sqrt(3 * PFDavg_target) / ((1-beta)*lambda_DU)
 *   (ignoring common cause term for first approximation)
 *
 * This is a design function: "How often must we proof test to achieve SIL N?"
 */
double pfd_required_proof_test_interval_1oo1(double lambda_du, double target_pfdavg)
{
    if (lambda_du <= 0.0 || target_pfdavg <= 0.0) {
        return -1.0;
    }
    return 2.0 * target_pfdavg / lambda_du;
}

double pfd_required_proof_test_interval_1oo2(double lambda_du, double beta, double target_pfdavg)
{
    if (lambda_du <= 0.0 || beta < 0.0 || beta > 1.0 || target_pfdavg <= 0.0) {
        return -1.0;
    }

    /* Subtract common cause contribution */
    /* Solve: ((1-beta)*lambda_du*T1)^2 / 3 = target_pfdavg - beta*lambda_du*T1/2
     * This is implicit. Use fixed-point iteration. */

    /* Start with 1oo1 estimate as initial guess */
    double t1 = pfd_required_proof_test_interval_1oo1(lambda_du, target_pfdavg);
    for (int iter = 0; iter < 20; iter++) {
        double pfd_current = pfd_1oo2(lambda_du, t1, beta);
        if (fabs(pfd_current - target_pfdavg) < 1e-12 * target_pfdavg) break;
        /* Newton step: dPFD/dT1 = 2*((1-beta)*lambda_du)^2 * T1^2/3 / T1 + beta*lambda_du/2
         * Actually for 1oo2: dPFD/dT1 = 2*((1-beta)*lambda_du*T1)*((1-beta)*lambda_du)/3 + beta*lambda_du/2 */
        double lam = (1.0 - beta) * lambda_du;
        double dpfd_dt1 = 2.0 * lam * lam * t1 / 3.0 + beta * lambda_du / 2.0;
        if (fabs(dpfd_dt1) < 1e-15) break;
        t1 = t1 - (pfd_current - target_pfdavg) / dpfd_dt1;
        if (t1 <= 0.0) t1 = 1.0;  /* clamp */
    }

    return t1;
}

/**
 * Compute the minimum HFT for a given SIL with proof testing considered.
 * This combines the HFT/SFF architectural constraint and PFD verification.
 *
 * Returns: 0 if HFT=0 can achieve target, 1 if HFT>=1 needed, etc.
 */
int pfd_min_hft_for_sil_verified(SIL_Level target_sil, double lambda_du,
                                  double t1_hours, double beta)
{
    if (target_sil <= SIL_0) return 0;

    double target_pfd = sil_to_pfdavg_max(target_sil);

    /* Check if 1oo1 can achieve */
    if (pfd_1oo1(lambda_du, t1_hours) <= target_pfd) {
        return 0;  /* HFT=0 sufficient */
    }

    /* Check if 1oo2 can achieve */
    if (pfd_1oo2(lambda_du, t1_hours, beta) <= target_pfd) {
        return 1;  /* HFT=1 needed */
    }

    /* Check if 2oo4 can achieve */
    if (pfd_2oo4(lambda_du, t1_hours, beta) <= target_pfd) {
        return 2;  /* HFT=2 needed */
    }

    return -1;  /* Cannot achieve */
}

/**
 * Compute the asymptotic PFD as T1 ? ?.
 *
 * Without proof testing, the system reaches steady-state unavailability.
 * For 1oo1:   lim_{T1??} PFDavg ? 1 (definitely failed eventually)
 * For 1oo2:   lim_{T1??} PFDavg ? dominated by common cause term
 *
 * This is useful for understanding the theoretical limit of proof testing.
 */
double pfd_asymptotic_limit(double lambda_du, double beta, double mttr_hours)
{
    if (lambda_du < 0.0 || beta < 0.0 || beta > 1.0 || mttr_hours <= 0.0) {
        return -1.0;
    }
    /* As T1 ? ?, the system never gets tested. Architecture with HFT=1
     * eventually fails due to common cause or accumulated independent failures.
     * For pure 1oo1 without repair: PFD ? 1
     * For 1oo2 with online repair: steady-state ? beta*lambda_DU*MTTR + (lambda_DU*MTTR)^2 */
    return pfd_1oo2_steady_state(lambda_du, mttr_hours, beta);
}

/**
 * Compute PFD reduction factor from adding an HFT level.
 *
 * PFD_reduction = PFD(HFT=N) / PFD(HFT=N+1)
 *
 * This tells you how much safety improvement you get from adding redundancy.
 */
double pfd_improvement_from_hft(double lambda_du, double t1_hours, double beta,
                                 int hft_from, int hft_to)
{
    double pfd_from, pfd_to;

    /* Map HFT to architecture */
    switch (hft_from) {
        case 0: pfd_from = pfd_1oo1(lambda_du, t1_hours); break;
        case 1: pfd_from = pfd_1oo2(lambda_du, t1_hours, beta); break;
        case 2: pfd_from = pfd_2oo4(lambda_du, t1_hours, beta); break;
        default: return -1.0;
    }

    switch (hft_to) {
        case 0: pfd_to = pfd_1oo1(lambda_du, t1_hours); break;
        case 1: pfd_to = pfd_1oo2(lambda_du, t1_hours, beta); break;
        case 2: pfd_to = pfd_2oo4(lambda_du, t1_hours, beta); break;
        default: return -1.0;
    }

    if (pfd_to <= 0.0) return INFINITY;
    return pfd_from / pfd_to;
}

/**
 * Compute the combined PFD for a complete SIF loop (Sensor + Logic + Actuator).
 *
 * PFD_total = PFD_sensor + PFD_logic_solver + PFD_actuator
 *
 * This is the standard summation formula used in IEC 61511 verification.
 * The contribution split is typically: ~35% sensors, ~15% logic, ~50% actuators.
 *
 * Each subsystem may use a different voting architecture.
 */
double pfd_sif_total(double pfd_sensor, double pfd_logic, double pfd_actuator)
{
    if (pfd_sensor < 0.0 || pfd_logic < 0.0 || pfd_actuator < 0.0) {
        return -1.0;
    }
    return pfd_sensor + pfd_logic + pfd_actuator;
}

/**
 * Compute PFD budget allocation for a target SIL.
 *
 * Given a target PFDavg, allocate budget across sensor/logic/actuator
 * using the standard split ratios from ISA-TR84.00.02:
 *   Sensors: 35%
 *   Logic:   15%
 *   Actuators: 50%
 */
void pfd_budget_allocate(double target_pfd, double *pfd_sensor_budget,
                          double *pfd_logic_budget, double *pfd_actuator_budget)
{
    if (pfd_sensor_budget)  *pfd_sensor_budget  = target_pfd * 0.35;
    if (pfd_logic_budget)   *pfd_logic_budget   = target_pfd * 0.15;
    if (pfd_actuator_budget) *pfd_actuator_budget = target_pfd * 0.50;
}

/**
 * Print a PFD result summary to a string buffer.
 */
int pfd_result_to_string(const PFDResult *result, char *buffer, size_t buf_size)
{
    if (result == NULL || buffer == NULL || buf_size == 0) return -1;

    return snprintf(buffer, buf_size,
        "PFDavg=%.3e PFH=%.3e RRF=%.0f SIL=%d %s",
        result->pfdavg, result->pfh, result->rrf,
        (int)result->achieved_sil,
        result->sil_met ? "(MET)" : "(NOT MET)");
}
