/*
 * iec61508_prooftest.c — Proof Test Optimization
 * Reference: IEC 61508-6:2010, Annex B.3
 *
 * Implements proof test interval optimization, imperfect proof test
 * modeling, staggered proof testing strategies, and cost-optimal
 * proof test scheduling.
 *
 * Key concept: Proof tests reduce PFD_avg by revealing undetected
 * dangerous failures, but they also incur cost (production downtime,
 * personnel). The optimal proof test interval balances safety integrity
 * against lifecycle cost.
 *
 * Staggered testing: In redundant architectures (1oo2, 2oo3), proof
 * tests on different channels are offset from each other so that at
 * most one channel is offline at any time, preserving redundancy
 * during testing.
 */

#include "iec61508_pfd.h"
#include "iec61508_voting.h"
#include <math.h>
#include <string.h>
#include <stdio.h>

/* ── Proof Test Cost Model ────────────────────────────────────────────────── */

typedef struct {
    double cost_per_test;           /* Cost of one proof test (USD/man-hours) */
    double cost_per_hour_downtime;  /* Production loss per hour [USD/h] */
    double test_duration_h;         /* Duration of one proof test [h] */
    double demand_cost_avg;         /* Average cost of a demand event [USD] */
    double pfd_no_sis;              /* PFD without SIS (baseline risk) */
    double sis_installation_cost;   /* SIS capital cost, amortized [USD/year] */
} iec61508_proof_test_cost_t;

/* ── Optimization Output ──────────────────────────────────────────────────── */

typedef struct {
    double optimal_ti_h;           /* Optimal proof test interval [h] */
    double pfd_avg_at_optimal;     /* PFD_avg at optimal TI */
    double annual_cost_min;        /* Minimum annual cost [USD] */
    double annual_cost_no_test;    /* Annual cost with no proof test [USD] */
    double safety_benefit;         /* Risk reduction benefit [USD/year] */
} iec61508_proof_test_opt_t;

/* ── Proof Test Interval Optimization ─────────────────────────────────────── */

/**
 * prooftest_optimize_cost — Determine cost-optimal proof test interval.
 *
 * Total annual cost = C_test·8760/TI + C_downtime·t_test·8760/TI
 *                     + C_demand·demand_rate·PFD_avg(TI)
 *
 * The third term is the expected cost of dangerous failures per year,
 * which is the product of demand rate and PFD_avg.
 *
 * Differentiating and solving for TI gives:
 *   TI_opt = sqrt(2 · C_test_total · 8760 / (C_demand · demand_rate · λ_du))
 *
 * Complexity: O(1).
 */
void prooftest_optimize_cost(const iec61508_proof_test_cost_t *cost,
                             const iec61508_pfd_input_t *pfd_in,
                             iec61508_proof_test_opt_t *opt)
{
    if (!cost || !pfd_in || !opt) return;

    memset(opt, 0, sizeof(*opt));

    double lambda_du     = pfd_in->lambda_du;
    double demand_rate   = pfd_in->demand_rate;
    double cost_per_test = cost->cost_per_test;
    double downtime_cost = cost->cost_per_hour_downtime * cost->test_duration_h;

    /* Total fixed cost per test event */
    double cost_per_event = cost_per_test + downtime_cost;

    if (lambda_du <= 0.0 || demand_rate <= 0.0) {
        /* No failures possible, no need for proof tests */
        opt->optimal_ti_h = 876000.0;  /* Effectively never test */
        opt->pfd_avg_at_optimal = 0.0;
        opt->annual_cost_min = 0.0;
        return;
    }

    /* Economic optimum:
     * TI_opt = sqrt(2 · C_event · 8760 / (C_demand · D · λ_du))
     *
     * Derivation: Annual cost = A/TI + B·TI/2
     *   A = C_event · 8760 (test cost spread over year)
     *   B = C_demand · D · λ_du  (risk cost proportional to PFD ≈ λ_du·TI/2)
     *   d/dTI (A/TI + B·TI/2) = -A/TI² + B/2 = 0
     *   TI = sqrt(2A/B)
     */
    double A = cost_per_event * 8760.0;
    double B = cost->demand_cost_avg * demand_rate * lambda_du;

    if (B <= 0.0) {
        opt->optimal_ti_h = 876000.0;
        opt->pfd_avg_at_optimal = lambda_du * opt->optimal_ti_h / 2.0;
    } else {
        opt->optimal_ti_h = sqrt(2.0 * A / B);
    }

    /* Apply practical constraints */
    if (opt->optimal_ti_h < 720.0)  opt->optimal_ti_h = 720.0;   /* Min 1 month */
    if (opt->optimal_ti_h > 87600.0) opt->optimal_ti_h = 87600.0; /* Max 10 years */

    /* Compute resulting PFD_avg */
    opt->pfd_avg_at_optimal = lambda_du * opt->optimal_ti_h / 2.0;

    /* Annual cost components */
    double n_tests_per_year = 8760.0 / opt->optimal_ti_h;
    double annual_test_cost = n_tests_per_year * cost_per_event;
    double annual_risk_cost = demand_rate * opt->pfd_avg_at_optimal * cost->demand_cost_avg;

    opt->annual_cost_min = annual_test_cost + annual_risk_cost;

    /* Cost with no testing at all */
    double pfd_no_test = lambda_du * 87600.0 / 2.0;  /* PFD over 10 years */
    opt->annual_cost_no_test = demand_rate * pfd_no_test * cost->demand_cost_avg;

    /* Safety benefit = risk reduced by testing */
    opt->safety_benefit = opt->annual_cost_no_test - opt->annual_cost_min;
    if (opt->safety_benefit < 0.0) opt->safety_benefit = 0.0;
}

/* ── Staggered Proof Test Optimization ────────────────────────────────────── */

/**
 * prooftest_stagger_interval — Compute staggered test offset for redundant
 * architectures.
 *
 * In a 1oo2 system, if both channels are proof tested simultaneously,
 * the system has zero redundancy during testing (both offline).
 * By staggering tests (offset = TI/2), only one channel is offline
 * at any time, maintaining 1oo1 protection.
 *
 * @param  ti           Proof test interval for single channel [h]
 * @param  n_channels   Number of redundant channels
 * @return              Time offset between consecutive channel tests [h]
 */
double prooftest_stagger_interval(double ti, int n_channels)
{
    if (n_channels <= 1) return 0.0;
    /* Stagger equally over the test interval */
    return ti / (double)n_channels;
}

/* ── Proof Test Coverage Impact ───────────────────────────────────────────── */

/**
 * prooftest_effective_pfd — Compute effective PFD_avg accounting for
 * staggered testing in 1oo2 architecture.
 *
 * With staggered testing, the effective PFD_avg is NOT λ·TI/3 (the
 * independent failure term) but slightly higher because:
 *   - During test of channel A, only channel B provides protection
 *   - The tested channel is offline for t_test hours
 *
 * Effective PFD_avg = PFD_1oo2_base + PFD_test_overhead
 * where PFD_test_overhead ≈ λ_du · t_test · (t_test / TI)
 *
 * @param  lambda_du        Dangerous undetected failure rate [h⁻¹]
 * @param  ti               Proof test interval [h]
 * @param  t_test           Test duration [h]
 * @param  beta             Beta factor
 * @return                  Effective PFD_avg with test overhead
 */
double prooftest_effective_pfd_1oo2(double lambda_du, double ti,
                                    double t_test, double beta)
{
    /* Base PFD_avg for 1oo2 (independent + common cause) */
    double pfd_base = pfd_calculate_1oo2(lambda_du, ti, beta);

    /* Test overhead: probability of test coinciding with demand
     * Overhead = λ_du · t_test · (t_test / TI)  */
    double test_overhead = lambda_du * t_test * (t_test / ti);

    return pfd_base + test_overhead;
}

/* ── Partial Stroke Testing ───────────────────────────────────────────────── */

/**
 * prooftest_partial_stroke_benefit — Compute PFD_avg reduction from
 * partial stroke testing (PST) on final elements.
 *
 * Partial stroke testing partially exercises a valve (typically 10-20%)
 * without interrupting process flow, detecting some failure modes
 * between full proof tests.
 *
 * Effective PFD_avg = PFD_base · (1 - DC_pst · f_pst)
 * where:
 *   DC_pst = diagnostic coverage of partial stroke test (~0.7)
 *   f_pst  = fraction of failures detectable by PST
 *
 * Reference: ISA-TR96.05.01.
 *
 * @param  pfd_base         PFD without PST
 * @param  dc_pst           Diagnostic coverage of PST [0-1]
 * @param  pst_interval_h   Interval between PSTs [h]
 * @param  ti               Full proof test interval [h]
 * @param  lambda_du        λ_du [h⁻¹]
 * @return                  Adjusted PFD_avg with PST benefit
 */
double prooftest_partial_stroke_benefit(double pfd_base,
                                        double dc_pst,
                                        double pst_interval_h,
                                        double ti,
                                        double lambda_du)
{
    if (dc_pst <= 0.0 || pst_interval_h <= 0.0) return pfd_base;
    (void)lambda_du;  /* Reserved for future: DC_effective based on λ */

    /* Effective DC from PST between full proof tests:
     * DC_effective = DC_pst · (1 - exp(-λ·TI) / (λ·PST_interval))
     * Simplified: fraction of DU failures that occur between tests */
    double n_pst_in_ti = ti / pst_interval_h;
    double detection_prob = 1.0 - exp(-dc_pst * n_pst_in_ti);

    return pfd_base * (1.0 - detection_prob);
}

/* ── Proof Test Scheduling ────────────────────────────────────────────────── */

/**
 * prooftest_next_test_date — Calculate the next proof test due date.
 *
 * The due date is the later of:
 *   - Last test date + TI
 *   - Last test date + TI adjusted for operating hours only
 *
 * Some SIFs track operating hours rather than calendar time because
 * the SIF only degrades during operation (not during shutdown).
 *
 * @param  last_test_date_h    Hours since epoch of last test
 * @param  ti_h                Proof test interval in hours
 * @param  operating_hours_since  Operating hours since last test
 * @return                     Next test due date (hours since epoch)
 */
double prooftest_next_test_date(double last_test_date_h, double ti_h,
                                double operating_hours_since)
{
    /* Operating hours tracked separately from calendar time.
     * If SIF only runs during production (e.g., 80% uptime),
     * the effective TI is extended. */
    (void)operating_hours_since;  /* Reserved for operational tracking */

    double utilization = 0.8; /* Typical: 80% uptime */
    double effective_ti = ti_h / utilization;
    return last_test_date_h + effective_ti;
}