/*
 * iec61511_pfdavg.c ? PFD_avg Calculation Implementation
 * Reference: IEC 61508-6:2010 Annex B; IEC 61511-1:2016 Annex B
 *
 * Implements PFD_avg (Average Probability of Failure on Demand)
 * for all common SIS voting architectures. All equations are the
 * simplified forms valid when ?_DU ? TI << 1. For exact values
 * (especially when ?_DU ? TI > 0.01), use the Markov model.
 *
 * PFD_avg formulas used (source: IEC 61508-6:2010, Annex B.2):
 *
 *   Architecture      Independent PFD              CCF PFD
 *   ????????????      ??????????????               ???????
 *   1oo1              ?_DU * TI / 2                N/A (single channel)
 *   1oo2              (?_DU*TI)? / 3               ? * ?_DU * TI / 2
 *   2oo2              ?_DU * TI                    ? * ?_DU * TI / 2
 *   2oo3              (?_DU*TI)?                  ? * ?_DU * TI / 2
 *   2oo4              (?_DU*TI)?                  ? * ?_DU * TI / 2
 *   1oo2D             depends on DD + MTTR         see formula
 *
 * Total PFD = PFD_independent + PFD_common_cause
 *
 * Spurious Trip Rate approximations (IEC 61508-6 Annex B.3):
 *   1oo1: STR = ?_S
 *   1oo2: STR = 2 * ?_S  (either channel trips)
 *   2oo2: STR ? 2 * ?_S  (simplified)
 *   2oo3: STR = 6 * ?_S  (simplified: any 2 combine)
 */

#include "iec61511_pfdavg.h"
#include <math.h>
#include <float.h>
#include <string.h>

/* ?? Helper: Check for valid failure rate ???????????????????????????????????? */

static int is_valid_rate(double rate)
{
    return (rate >= 0.0 && rate == rate && rate < 1.0);
}

/* ?? PFD_avg for Voting Architectures ???????????????????????????????????????? */

void iec61511_pfd_1oo1(double lambda_du, int ti,
                       iec61511_pfd_result_t *result)
{
    if (!result) return;
    memset(result, 0, sizeof(*result));

    if (!is_valid_rate(lambda_du) || ti <= 0) {
        /* Invalid inputs: return zero PFD (conservative? no,
         * but callers should validate inputs) */
        return;
    }

    double lambda_ti = lambda_du * (double)ti;
    result->pfd_independent = lambda_ti / 2.0;
    result->pfd_common_cause = 0.0;  /* Single channel, no CCF */
    result->pfd_total = result->pfd_independent;
    result->pfd_du    = result->pfd_total;
    result->pfd_dd    = 0.0;  /* Not modeled in simplified 1oo1 */
}

void iec61511_pfd_1oo2(double lambda_du, int ti, double beta,
                       iec61511_pfd_result_t *result)
{
    if (!result) return;
    memset(result, 0, sizeof(*result));

    if (!is_valid_rate(lambda_du) || ti <= 0) return;
    if (beta < 0.0) beta = 0.0;
    if (beta > 1.0) beta = 1.0;
    if (beta != beta) beta = 0.0;  /* NaN check */

    double lambda_ti = lambda_du * (double)ti;
    double lambda_ti_sq = lambda_ti * lambda_ti;

    /* Independent failures: (?_DU ? TI)? / 3
     * The factor 1/3 comes from integrating over the interval:
     *   PFD_ind = ???? (?_DU ? t)? dt / TI = (?_DU ? TI)? / 3 */
    result->pfd_independent = lambda_ti_sq / 3.0;

    /* CCF: ? ? ?_DU ? TI / 2 (same as 1oo1 for common cause) */
    result->pfd_common_cause = beta * lambda_ti / 2.0;

    result->pfd_total = result->pfd_independent + result->pfd_common_cause;
    result->pfd_du    = result->pfd_total;
}

void iec61511_pfd_2oo2(double lambda_du, int ti, double beta,
                       iec61511_pfd_result_t *result)
{
    if (!result) return;
    memset(result, 0, sizeof(*result));

    if (!is_valid_rate(lambda_du) || ti <= 0) return;
    if (beta < 0.0) beta = 0.0;
    if (beta > 1.0) beta = 1.0;

    double lambda_ti = lambda_du * (double)ti;

    /* 2oo2: Both channels fail independently ? same as single channel
     * but with twice the lambda. PFD_ind = ?_DU ? TI
     * (Factor 2 is already in the per-channel rate; both channels at risk) */
    result->pfd_independent = lambda_ti;
    result->pfd_common_cause = beta * lambda_ti / 2.0;
    result->pfd_total = result->pfd_independent + result->pfd_common_cause;
    result->pfd_du    = result->pfd_total;
}

void iec61511_pfd_2oo3(double lambda_du, int ti, double beta,
                       iec61511_pfd_result_t *result)
{
    if (!result) return;
    memset(result, 0, sizeof(*result));

    if (!is_valid_rate(lambda_du) || ti <= 0) return;
    if (beta < 0.0) beta = 0.0;
    if (beta > 1.0) beta = 1.0;

    double lambda_ti = lambda_du * (double)ti;
    double lambda_ti_sq = lambda_ti * lambda_ti;

    /* 2oo3: Any 2 out of 3 must fail.
     * PFD_ind ? (?_DU ? TI)?
     * More precisely: 3C2 ? (?_DU ? TI/2)? ? (1) but simplified
     * gives the dominant term (?_DU ? TI)?. */
    result->pfd_independent = lambda_ti_sq;
    result->pfd_common_cause = beta * lambda_ti / 2.0;
    result->pfd_total = result->pfd_independent + result->pfd_common_cause;
    result->pfd_du    = result->pfd_total;
}

void iec61511_pfd_2oo4(double lambda_du, int ti, double beta,
                       iec61511_pfd_result_t *result)
{
    if (!result) return;
    memset(result, 0, sizeof(*result));

    if (!is_valid_rate(lambda_du) || ti <= 0) return;
    if (beta < 0.0) beta = 0.0;
    if (beta > 1.0) beta = 1.0;

    double lambda_ti = lambda_du * (double)ti;
    double lambda_ti_cu = lambda_ti * lambda_ti * lambda_ti;

    /* 2oo4: Any 2 out of 4 must fail (but can tolerate 2 failures).
     * PFD_ind ? (?_DU ? TI)?
     * This is extremely low ? 2oo4 provides very high safety. */
    result->pfd_independent = lambda_ti_cu;
    result->pfd_common_cause = beta * lambda_ti / 2.0;
    result->pfd_total = result->pfd_independent + result->pfd_common_cause;
    result->pfd_du    = result->pfd_total;
}

void iec61511_pfd_1oo2d(double lambda_du, double lambda_dd, int ti,
                        double mttr, double beta, double beta_d,
                        iec61511_pfd_result_t *result)
{
    if (!result) return;
    memset(result, 0, sizeof(*result));

    if (!is_valid_rate(lambda_du) || ti <= 0 || mttr <= 0.0) return;
    if (beta < 0.0) beta = 0.0;
    if (beta > 1.0) beta = 1.0;
    if (beta_d < 0.0) beta_d = 0.0;
    if (beta_d > 1.0) beta_d = 1.0;

    double lambda_ti  = lambda_du * (double)ti;
    double lambda_ti_sq = lambda_ti * lambda_ti;

    /* 1oo2D: Dual channel with diagnostics.
     * DD failures are detected and repaired in MTTR.
     * This reduces spurious trips significantly.
     *
     * PFD_ind = (?_DU ? TI)? / 3 + (?_DD ? MTTR) ? (?_DU ? TI)
     * The second term accounts for DD failure masking DU in the other channel. */
    double dd_term = (lambda_dd * mttr) * lambda_ti;
    result->pfd_independent = lambda_ti_sq / 3.0 + dd_term;

    /* CCF with separate beta for DU and DD contributions */
    result->pfd_common_cause = beta * lambda_ti / 2.0
                             + beta_d * lambda_dd * mttr;

    result->pfd_total = result->pfd_independent + result->pfd_common_cause;
    result->pfd_du    = lambda_ti_sq / 3.0 + beta * lambda_ti / 2.0;
    result->pfd_dd    = dd_term + beta_d * lambda_dd * mttr;

    /* Spurious trip rate (dominant contribution from safe failures) */
    result->spurious_trip_rate = 2.0 * lambda_dd;  /* Double channel DD */
}

/* ?? Proof Test Coverage ?????????????????????????????????????????????????????? */

double iec61511_pfd_apply_ptc(double lambda_du, double ptc)
{
    if (!is_valid_rate(lambda_du)) return 0.0;
    if (ptc < 0.0) ptc = 0.0;
    if (ptc > 1.0) ptc = 1.0;
    if (ptc != ptc) ptc = 0.0;

    /* ?_DU_effective = ?_DU ? (1 - PTC)
     * Proof testing only detects (PTC ? 100)% of DU failures.
     * Remaining (1-PTC) failures persist across proof tests. */
    return lambda_du * (1.0 - ptc);
}

double iec61511_pfd_apply_pst(double lambda_du, double pst_coverage)
{
    if (!is_valid_rate(lambda_du)) return 0.0;
    if (pst_coverage < 0.0) pst_coverage = 0.0;
    if (pst_coverage > 1.0) pst_coverage = 1.0;
    if (pst_coverage != pst_coverage) pst_coverage = 0.0;

    /* Partial stroke testing reduces the effective DU failure rate:
     * ?_DU_effective = ?_DU ? (1 - PST_coverage)
     *
     * This is a simplification. In rigorous analysis, PST is modeled
     * as an intermediate proof test between full proof tests. */
    return lambda_du * (1.0 - pst_coverage);
}

/* ?? Subsystem PFD Computations ?????????????????????????????????????????????? */

void iec61511_pfd_sensor_subsystem(const iec61511_sensor_subsystem_t *sensor,
                                   iec61511_pfd_result_t *result)
{
    if (!sensor || !result) return;
    memset(result, 0, sizeof(*result));

    /* Apply proof test coverage to effective DU rate */
    double lambda_du_eff = iec61511_pfd_apply_ptc(
        sensor->lambda_du_per_sensor, sensor->proof_test_coverage);

    int ti = sensor->proof_test_interval;
    double beta = sensor->beta;

    /* Select architecture formula */
    if (sensor->voting_n == 1 && sensor->voting_m == 1) {
        iec61511_pfd_1oo1(lambda_du_eff, ti, result);
    } else if (sensor->voting_n == 2 && sensor->voting_m == 1) {
        iec61511_pfd_1oo2(lambda_du_eff, ti, beta, result);
    } else if (sensor->voting_n == 2 && sensor->voting_m == 2) {
        iec61511_pfd_2oo2(lambda_du_eff, ti, beta, result);
    } else if (sensor->voting_n == 3 && sensor->voting_m == 2) {
        iec61511_pfd_2oo3(lambda_du_eff, ti, beta, result);
    } else if (sensor->voting_n == 4 && sensor->voting_m == 2) {
        iec61511_pfd_2oo4(lambda_du_eff, ti, beta, result);
    } else {
        /* Default: 1oo1 */
        iec61511_pfd_1oo1(lambda_du_eff, ti, result);
    }

    /* Spurious trip rate from safe failures */
    double lambda_s = sensor->lambda_s_per_sensor;
    int m = sensor->voting_m;
    int n = sensor->voting_n;
    /* STR ? M ? ?_S for MooN (simplified) */
    result->spurious_trip_rate = (double)m * lambda_s;
    /* Adjust for redundancy: more channels = more spurious trips */
    if (n > 1 && m == 1) {
        /* 1ooN: any single channel trips ? spurious shutdown */
        result->spurious_trip_rate = (double)n * lambda_s;
    }
}

void iec61511_pfd_ls_subsystem(const iec61511_logic_solver_subsystem_t *ls,
                               iec61511_pfd_result_t *result)
{
    if (!ls || !result) return;
    memset(result, 0, sizeof(*result));

    double lambda_du_eff = iec61511_pfd_apply_ptc(
        ls->lambda_du, ls->proof_test_coverage);

    int ti = ls->proof_test_interval;

    /* Logic solvers typically use 1oo1 or 1oo2 architecture */
    if (ls->num_channels > 1) {
        iec61511_pfd_1oo2(lambda_du_eff, ti, ls->beta, result);
    } else {
        iec61511_pfd_1oo1(lambda_du_eff, ti, result);
    }

    result->spurious_trip_rate = (double)ls->num_channels * ls->lambda_s;
}

void iec61511_pfd_fe_subsystem(const iec61511_final_element_subsystem_t *fe,
                               iec61511_pfd_result_t *result)
{
    if (!fe || !result) return;
    memset(result, 0, sizeof(*result));

    /* Apply proof test coverage */
    double lambda_du_nominal = fe->lambda_du_per_element;
    double lambda_du_ptc = iec61511_pfd_apply_ptc(
        lambda_du_nominal, fe->proof_test_coverage);

    /* Apply partial stroke testing credit if enabled */
    double lambda_du_eff = lambda_du_ptc;
    if (fe->partial_stroke_testing) {
        /* PST provides intermediate detection between proof tests.
         * Effective DU rate after PST consideration:
         * More sophisticated models treat PST as a separate test interval,
         * but for simplified analysis, we apply PTC+PST credit. */
        double ptc_total = fe->proof_test_coverage
                         + (1.0 - fe->proof_test_coverage) * fe->pst_coverage;
        if (ptc_total > 0.99) ptc_total = 0.99;
        lambda_du_eff = iec61511_pfd_apply_ptc(lambda_du_nominal, ptc_total);
    }

    int ti = fe->proof_test_interval;
    double beta = fe->beta;

    /* Select architecture */
    if (fe->voting_n == 1 && fe->voting_m == 1) {
        iec61511_pfd_1oo1(lambda_du_eff, ti, result);
    } else if (fe->voting_n == 2 && fe->voting_m == 1) {
        iec61511_pfd_1oo2(lambda_du_eff, ti, beta, result);
    } else if (fe->voting_n == 2 && fe->voting_m == 2) {
        iec61511_pfd_2oo2(lambda_du_eff, ti, beta, result);
    } else if (fe->voting_n == 3 && fe->voting_m == 2) {
        iec61511_pfd_2oo3(lambda_du_eff, ti, beta, result);
    } else {
        iec61511_pfd_1oo1(lambda_du_eff, ti, result);
    }

    /* STR for final elements */
    double lambda_s = fe->lambda_s_per_element;
    int n = fe->voting_n;
    if (fe->voting_m == 1) {
        result->spurious_trip_rate = (double)n * lambda_s;
    } else {
        result->spurious_trip_rate = (double)fe->voting_m * lambda_s;
    }
}

double iec61511_pfd_total_sif(const iec61511_sif_t *sif)
{
    if (!sif) return DBL_MAX;
    return sif->pfd_sensor + sif->pfd_ls + sif->pfd_fe;
}

/* ?? Full SIF Verification ??????????????????????????????????????????????????? */

void iec61511_verify_sif(iec61511_sif_t *sif)
{
    if (!sif) return;

    iec61511_pfd_result_t sens_res, ls_res, fe_res;

    /* Compute subsystem PFDs */
    iec61511_pfd_sensor_subsystem(&sif->sensor, &sens_res);
    iec61511_pfd_ls_subsystem(&sif->logic_solver, &ls_res);
    iec61511_pfd_fe_subsystem(&sif->final_element, &fe_res);

    /* Store results */
    sif->pfd_sensor = sens_res.pfd_total;
    sif->pfd_ls     = ls_res.pfd_total;
    sif->pfd_fe     = fe_res.pfd_total;
    sif->pfd_total  = sens_res.pfd_total + ls_res.pfd_total + fe_res.pfd_total;

    /* Compute achieved RRF */
    sif->rrf_achieved = (sif->pfd_total > 0.0)
                       ? 1.0 / sif->pfd_total
                       : DBL_MAX;

    /* PFH for high demand (simplified: PFH ? PFD_avg / TI_avg) */
    sif->pfh = (sif->pfd_total > 0.0)
              ? sif->pfd_total / (double)sif->sensor.proof_test_interval
              : 0.0;

    /* SIL verification */
    sif->sil_verified = iec61511_sil_validate_pfd(sif->target_sil,
                                                   sif->pfd_total);

    /* Architectural constraints check
     * Simplified: verify HFT for each subsystem */
    int hft_sensor = sif->sensor.voting_n - sif->sensor.voting_m;
    int hft_ls     = sif->logic_solver.voting_n - sif->logic_solver.voting_m;
    int hft_fe     = sif->final_element.voting_n - sif->final_element.voting_m;

    /* Type B (typical for field devices), use SFF bands */
    int hft_req_s = 0, hft_req_ls = 0, hft_req_fe = 0;
    int ok_s  = iec61511_sil_get_hft(sif->target_sil, 0.95,
                                     IEC61511_TYPE_B, &hft_req_s);
    int ok_ls = iec61511_sil_get_hft(sif->target_sil, 0.99,
                                     IEC61511_TYPE_B, &hft_req_ls);
    int ok_fe = iec61511_sil_get_hft(sif->target_sil, 0.90,
                                     IEC61511_TYPE_B, &hft_req_fe);

    sif->arch_ok = 1;
    if (ok_s  && hft_sensor < hft_req_s)   sif->arch_ok = 0;
    if (ok_ls && hft_ls < hft_req_ls)     sif->arch_ok = 0;
    if (ok_fe && hft_fe < hft_req_fe)     sif->arch_ok = 0;
}
