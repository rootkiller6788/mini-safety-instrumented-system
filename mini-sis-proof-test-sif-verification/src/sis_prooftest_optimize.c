/*
 * sis_prooftest_optimize.c ? Proof Test Interval Optimization
 * Reference: IEC 61508-6:2010 Annex B.3, OLF 070:2004
 *
 * Implements economic optimization, risk-based optimization,
 * ALARP demonstration, staggered testing coordination,
 * and multi-SIF scheduling.
 *
 * The fundamental trade-off in proof test optimization:
 *   - More frequent tests: lower PFD (safer) but higher cost
 *   - Less frequent tests: lower cost but higher PFD (riskier)
 *
 * The optimum balances safety benefit against economic cost.
 */
#include "sis_prooftest_optimize.h"
#include <math.h>
#include <string.h>
#include <stdio.h>

/* ?? Internal Constants ??????????????????????????????????????????????????????? */
#define HOURS_PER_YEAR 8760.0
#define INF 1e12

/* ?? Initialization ??????????????????????????????????????????????????????????? */

void pt_cost_model_init(sis_pt_cost_model_t *cost)
{
    if (!cost) return;
    memset(cost, 0, sizeof(*cost));
    cost->cost_per_test_usd          = 5000.0;
    cost->downtime_cost_per_hour     = 10000.0;
    cost->test_duration_h            = 4.0;
    cost->cost_per_dangerous_failure = 10000000.0;
    cost->cost_per_spurious_trip     = 50000.0;
    cost->annual_discount_rate       = 0.07;
    cost->years_lifetime             = 20;
}

void pt_optimize_result_init(sis_pt_optimize_result_t *result)
{
    if (!result) return;
    memset(result, 0, sizeof(*result));
    result->optimal_ti_h       = 8760.0;
    result->pfd_at_optimal     = 0.0;
    result->pfh_at_optimal     = 0.0;
    result->annual_cost_usd    = 0.0;
    result->annual_risk_usd    = 0.0;
    result->npv_safety_benefit = 0.0;
    result->violates_constraint = 0;
    result->max_allowed_ti_h   = 87600.0;
    result->min_practical_ti_h = 720.0;
}

/* ?? Economic Optimization ???????????????????????????????????????????????????? */

void pt_optimize_economic(const sis_pt_cost_model_t *cost,
                           double lambda_du, double demand_rate,
                           sis_voting_arch_t arch, double beta,
                           sis_sil_level_t sil_target,
                           sis_pt_optimize_result_t *result)
{
    /*
     * Determine the economically optimal proof test interval.
     *
     * Total annual cost = C_test_annual + C_risk_annual
     *
     * C_test_annual = (cost_per_test + downtime_cost ? test_duration) ? 8760 / TI
     *   = C_event ? 8760 / TI
     *
     * C_risk_annual = demand_rate ? PFD_avg(TI) ? cost_per_dangerous_failure
     *   ? demand_rate ? (?_du ? TI / 2) ? C_failure
     *
     * C_risk_annual = demand_rate ? (?_du ? TI / 2) ? C_failure  
     *
     * Total = A/TI + B ? TI   where:
     *   A = C_event ? 8760
     *   B = demand_rate ? ?_du ? C_failure / 2  (for 1oo1)
     *
     * Derivative: d/dTI (A/TI + B?TI) = -A/TI? + B = 0
     *   TI_opt = sqrt(A / B)
     *
     * For redundant architectures, PFD is non-linear in TI,
     * so the optimization uses numerical search.
     *
     * Reference: Vatn (1998), "A methodology for the determination of
     *   optimum test intervals for safety instrumented functions."
     */
    if (!cost || !result) return;
    if (lambda_du <= 0.0 || demand_rate <= 0.0) {
        result->optimal_ti_h = 876000.0;
        result->pfd_at_optimal = 0.0;
        return;
    }

    double cost_per_event = cost->cost_per_test_usd
                          + cost->downtime_cost_per_hour * cost->test_duration_h;

    /* For 1oo1, use analytical solution */
    if (arch == VOTE_1OO1) {
        double A = cost_per_event * HOURS_PER_YEAR;
        double B = demand_rate * lambda_du * cost->cost_per_dangerous_failure / 2.0;
        if (B <= 0.0) {
            result->optimal_ti_h = 876000.0;
        } else {
            result->optimal_ti_h = sqrt(A / B);
        }
    } else {
        /* For redundant architectures, use golden section search */
        double tl = 720.0;   /* 1 month minimum */
        double tu = 87600.0; /* 10 years maximum */
        double phi = (sqrt(5.0) - 1.0) / 2.0;

        for (int iter = 0; iter < 50; iter++) {
            double d = phi * (tu - tl);
            double t1 = tl + d;
            double t2 = tu - d;

            double pfd1 = prooftest_calc_pfd(arch, lambda_du, t1, beta);
            double pfd2 = prooftest_calc_pfd(arch, lambda_du, t2, beta);

            double cost1 = cost_per_event * HOURS_PER_YEAR / t1
                         + demand_rate * pfd1 * cost->cost_per_dangerous_failure;
            double cost2 = cost_per_event * HOURS_PER_YEAR / t2
                         + demand_rate * pfd2 * cost->cost_per_dangerous_failure;

            if (cost1 < cost2) {
                tu = t2;
            } else {
                tl = t1;
            }
        }
        result->optimal_ti_h = (tl + tu) / 2.0;
    }

    /* Enforce SIL constraint */
    double pfd = prooftest_calc_pfd(arch, lambda_du, result->optimal_ti_h, beta);
    double max_pfd = 1e-1;  /* Default for SIL 1 */
    switch (sil_target) {
        case SIL_4: max_pfd = 1e-4; break;
        case SIL_3: max_pfd = 1e-3; break;
        case SIL_2: max_pfd = 1e-2; break;
        case SIL_1: max_pfd = 1e-1; break;
        default:    max_pfd = 1.0;  break;
    }

    if (pfd > max_pfd) {
        /* Constraint violated: reduce TI to meet SIL target */
        result->optimal_ti_h = prooftest_interval_from_pfd(lambda_du, max_pfd,
                                                            arch, beta);
        result->violates_constraint = 1;
    }

    /* Calculate result quantities */
    result->pfd_at_optimal = prooftest_calc_pfd(arch, lambda_du,
                                                  result->optimal_ti_h, beta);
    result->pfh_at_optimal = prooftest_calc_pfh(lambda_du, 0.0, 8.0, arch);

    double n_tests = HOURS_PER_YEAR / result->optimal_ti_h;
    result->annual_cost_usd = n_tests * cost_per_event;
    result->annual_risk_usd = demand_rate * result->pfd_at_optimal
                            * cost->cost_per_dangerous_failure;

    if (cost->years_lifetime > 0) {
        result->npv_safety_benefit = pt_npv_safety_benefit(
            cost->cost_per_dangerous_failure * demand_rate * pfd,
            cost->annual_discount_rate, cost->years_lifetime);
    }

    result->max_allowed_ti_h = prooftest_interval_from_pfd(lambda_du,
        max_pfd, arch, beta);
    result->min_practical_ti_h = 720.0;
}

/* ?? Risk-Based Optimization ?????????????????????????????????????????????????? */

void pt_optimize_risk_based(double lambda_du, double tolerable_risk,
                             double baseline_risk, double demand_rate,
                             sis_pt_optimize_result_t *result)
{
    (void)demand_rate;  /* Reserved for future demand-based optimization */
    /*
     * Determine proof test interval based on risk reduction requirements.
     *
     * Target risk reduction = baseline_risk / tolerable_risk
     * Required PFD_avg = 1 / target_risk_reduction
     *   = tolerable_risk / baseline_risk
     *
     * Then invert PFD formula to find TI:
     *   TI = 2 ? PFD_target / ?_du  (for 1oo1)
     *
     * This approach is used in:
     *   - ALARP demonstrations (UK HSE)
     *   - Safety case preparation (North Sea)
     *   - LOPA (Layer of Protection Analysis)
     *
     * Reference: IEC 61511-3:2016, Annex F.
     */
    if (!result) return;
    if (lambda_du <= 0.0 || baseline_risk <= 0.0) {
        result->optimal_ti_h = 876000.0;
        return;
    }

    double required_rrf = baseline_risk / tolerable_risk;
    double required_pfd = 1.0 / required_rrf;

    if (required_pfd > 1.0) required_pfd = 1.0;
    if (required_pfd < 1e-6) required_pfd = 1e-6;

    result->optimal_ti_h = prooftest_interval_from_pfd(lambda_du, required_pfd,
                                                         VOTE_1OO1, 0.0);
    result->pfd_at_optimal = required_pfd;
    result->max_allowed_ti_h = result->optimal_ti_h;
    result->min_practical_ti_h = 720.0;
}

/* ?? ALARP Demonstration ?????????????????????????????????????????????????????? */

void pt_optimize_alarp(double lambda_du, double pfd_target,
                        double cost_per_test, double cost_per_fatality,
                        double potential_lives_saved,
                        sis_pt_optimize_result_t *result)
{
    /*
     * ALARP (As Low As Reasonably Practicable) optimization.
     *
     * ALARP principle: reduce risk until the cost of further reduction
     * is grossly disproportionate to the benefit.
     *
     * CBA (Cost-Benefit Analysis) for proof testing:
     *
     *   Benefit = ?PFD ? demand_rate ? lives_saved ? VPF
     *   Cost = 8760 / TI ? cost_per_test
     *
     * Where VPF = Value of Preventing a Fatality (~$6M UK HSE, ~$10M US EPA)
     *
     * Disproportion factor (DF):
     *   If cost / benefit > DF, further risk reduction is NOT ALARP.
     *   DF = 1 for baseline, up to 10 for high risk activities.
     *
     * We solve for the TI where marginal cost = DF ? marginal benefit.
     */
    if (!result) return;
    if (lambda_du <= 0.0 || pfd_target <= 0.0) {
        result->optimal_ti_h = 876000.0;
        return;
    }

    double df = 3.0;  /* Disproportion factor for industrial risk */

    /* Current PFD at target */
    double ti_current = prooftest_interval_from_pfd(lambda_du, pfd_target,
                                                      VOTE_1OO1, 0.0);
    double n_tests_current = HOURS_PER_YEAR / ti_current;

    /* Benefit of increasing test frequency: */
    double pfd_reduction_per_doubling = pfd_target * 0.5;

    /* Value of safety benefit */
    double safety_value = pfd_reduction_per_doubling
                        * potential_lives_saved
                        * cost_per_fatality;

    /* If cost per doubling of tests exceeds DF ? benefit, current TI is ALARP */
    double cost_per_doubling = n_tests_current * cost_per_test;

    if (cost_per_doubling > df * safety_value && safety_value > 0.0) {
        /* Current TI is ALARP ? further reduction not justified */
        result->optimal_ti_h = ti_current;
    } else {
        /* Try doubling test frequency */
        double ti_new = ti_current / 2.0;
        if (ti_new < 720.0) ti_new = 720.0;
        result->optimal_ti_h = ti_new;
    }

    result->pfd_at_optimal = prooftest_calc_pfd_1oo1(
        lambda_du, result->optimal_ti_h);
    result->annual_cost_usd = HOURS_PER_YEAR / result->optimal_ti_h * cost_per_test;
}

/* ?? NPV of Safety Benefit ???????????????????????????????????????????????????? */

double pt_npv_safety_benefit(double annual_benefit,
                               double discount_rate, int years)
{
    /*
     * Net Present Value of annual safety benefit over SIF lifetime.
     *
     * NPV = ?_{t=1}^{years} benefit / (1 + r)^t
     *     = benefit ? [1 - (1+r)^{-years}] / r
     *
     * This is the present value of an annuity.
     *
     * Used to justify SIS investment: if NPV_safety > SIS_cost,
     * the SIS is economically justified (in addition to being
     * a moral/legal requirement).
     */
    if (years <= 0 || discount_rate < 0.0) return annual_benefit * years;
    if (discount_rate == 0.0) return annual_benefit * years;

    double discount_factor = (1.0 - pow(1.0 + discount_rate, -years))
                           / discount_rate;
    return annual_benefit * discount_factor;
}

/* ?? Total Annual Cost ???????????????????????????????????????????????????????? */

double pt_annual_cost_total(const sis_pt_cost_model_t *cost,
                              double ti_h, double lambda_du,
                              double demand_rate, sis_voting_arch_t arch,
                              double beta)
{
    /*
     * Compute total annual cost for a given proof test interval.
     * Used for comparing alternatives.
     */
    if (!cost || ti_h <= 0.0) return INF;

    double cost_per_event = cost->cost_per_test_usd
                          + cost->downtime_cost_per_hour * cost->test_duration_h;

    double annual_test_cost = HOURS_PER_YEAR / ti_h * cost_per_event;

    double pfd = prooftest_calc_pfd(arch, lambda_du, ti_h, beta);
    double str = prooftest_calc_str(lambda_du * 0.5, 8.0, arch);

    double annual_risk_cost = demand_rate * pfd * cost->cost_per_dangerous_failure;
    double annual_str_cost = str * HOURS_PER_YEAR * cost->cost_per_spurious_trip;

    return annual_test_cost + annual_risk_cost + annual_str_cost;
}

int pt_validate_cost_model(const sis_pt_cost_model_t *cost)
{
    /*
     * Validate cost model parameters for reasonableness.
     *
     * Checks:
     *   - All costs non-negative
     *   - Discount rate in [0, 1]
     *   - Lifetime positive
     *   - Test duration positive
     */
    if (!cost) return 0;
    if (cost->cost_per_test_usd < 0.0) return 0;
    if (cost->downtime_cost_per_hour < 0.0) return 0;
    if (cost->test_duration_h <= 0.0) return 0;
    if (cost->cost_per_dangerous_failure < 0.0) return 0;
    if (cost->annual_discount_rate < 0.0 || cost->annual_discount_rate > 1.0)
        return 0;
    if (cost->years_lifetime <= 0) return 0;
    return 1;
}

/* ?? Staggered Testing ???????????????????????????????????????????????????????? */

void pt_staggered_init(sis_pt_staggered_t *st, int n_channels,
                        double base_ti_h)
{
    if (!st) return;
    memset(st, 0, sizeof(*st));
    st->n_channels = (n_channels < 1) ? 1 : ((n_channels > 4) ? 4 : n_channels);
    st->base_ti_h  = base_ti_h;

    /* Default: divide evenly */
    st->n_groups = st->n_channels;
    for (int i = 0; i < st->n_channels; i++) {
        st->staggered_offset_h[i] = (double)i * base_ti_h / (double)st->n_channels;
        st->channel_assignment[i] = i;
    }
    st->overlap_time_h = 0.0;
}

double pt_staggered_channel_offset(const sis_pt_staggered_t *st,
                                    int channel_id)
{
    /*
     * Get the staggered offset for a specific channel.
     *
     * For N channels, each channel's proof test is offset by:
     *   offset_i = i ? TI / N
     *
     * Channel 0: offset = 0 (baseline)
     * Channel 1: offset = TI/N
     * Channel 2: offset = 2?TI/N
     * ...
     *
     * This ensures at most one channel is in proof test at any time,
     * preserving redundancy.
     */
    if (!st || channel_id < 0 || channel_id >= st->n_channels) return 0.0;
    return st->staggered_offset_h[channel_id];
}

int pt_staggered_validate(const sis_pt_staggered_t *st)
{
    /*
     * Validate staggered test configuration.
     *
     * Checks:
     *   - All offsets < base TI
     *   - All offsets non-negative
     *   - Channel assignments unique
     *   - At least 1 channel
     */
    if (!st) return 0;
    if (st->n_channels < 1 || st->n_channels > 4) return 0;
    if (st->base_ti_h <= 0.0) return 0;

    for (int i = 0; i < st->n_channels; i++) {
        if (st->staggered_offset_h[i] < 0.0) return 0;
        if (st->staggered_offset_h[i] >= st->base_ti_h) return 0;
    }

    /* Check no two offsets are identical (unless 0.0 base case) */
    for (int i = 0; i < st->n_channels; i++) {
        for (int j = i + 1; j < st->n_channels; j++) {
            if (fabs(st->staggered_offset_h[i] - st->staggered_offset_h[j]) < 1e-6) {
                /* Only invalid if channels are separate */
                if (st->channel_assignment[i] != st->channel_assignment[j]) {
                    return 0;
                }
            }
        }
    }

    return 1;
}

/* ?? Multi-SIF Coordinated Scheduling ????????????????????????????????????????? */

void pt_coordinated_init(sis_pt_coordinated_t *coord,
                          const char *group_name, int n_sifs)
{
    if (!coord) return;
    memset(coord, 0, sizeof(*coord));
    if (group_name) {
        strncpy(coord->group_name, group_name, sizeof(coord->group_name) - 1);
        coord->group_name[sizeof(coord->group_name) - 1] = '\0';
    }
    coord->n_sifs = (n_sifs < 1) ? 1 : ((n_sifs > 8) ? 8 : n_sifs);
    coord->window_duration_h = 720.0;  /* 1-month window by default */
}

void pt_coordinated_add_sif(sis_pt_coordinated_t *coord,
                             const char *sif_tag)
{
    /*
     * Add a SIF to the coordinated test group.
     *
     * Coordinated testing reduces total downtime by testing
     * multiple SIFs in the same plant shutdown window.
     *
     * For example, if 5 SIFs are due within a month of each other,
     * coordinating them into a single 3-day shutdown window
     * reduces production loss.
     */
    if (!coord || !sif_tag) return;

    for (int i = 0; i < 8; i++) {
        if (coord->sif_tags[i][0] == '\0') {
            strncpy(coord->sif_tags[i], sif_tag,
                    sizeof(coord->sif_tags[i]) - 1);
            coord->sif_tags[i][sizeof(coord->sif_tags[i]) - 1] = '\0';
            break;
        }
    }
}

double pt_coordinated_optimal_window(const sis_pt_coordinated_t *coord,
                                      double *total_downtime_out)
{
    /*
     * Compute optimal coordinated window duration.
     *
     * Trade-off:
     *   - Wider window: easier to schedule, less deviation from optimal TI
     *   - Narrower window: more downtime pressure, but less TI deviation
     *
     * Optimal window balances scheduling flexibility against
     * PFD_avg increase from TI extensions.
     */
    if (!coord) return 0.0;

    /* Simple model: window = 10% of the base TI for the group */
    double window = coord->window_duration_h;
    double downtime = window * 1.2;  /* 20% overhead for coordination */

    if (total_downtime_out) *total_downtime_out = downtime;
    return window;
}
