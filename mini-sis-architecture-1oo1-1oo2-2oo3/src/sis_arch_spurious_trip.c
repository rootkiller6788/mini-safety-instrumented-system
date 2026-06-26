/*
 * sis_arch_spurious_trip.c -- Spurious Trip Rate Analysis
 * Domain: SIS Operational Reliability
 * Reference: IEC 61508-6:2010, ISA-TR84.00.02
 * Knowledge: L1 Spurious trip definition, L4 IEC STR formulas,
 *            L5 STR cost optimization, L8 Availability impact
 */
#include "sis_arch_spurious_trip.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

double str_1oo1(double lambda_s)
{
    if (lambda_s < 0.0) return -1.0;
    return lambda_s;
}
double str_1oo2(double lambda_s, double beta)
{
    if (lambda_s < 0.0 || beta < 0.0 || beta > 1.0) return -1.0;
    return 2.0 * (1.0 - beta) * lambda_s + beta * lambda_s;
}
double str_2oo2(double lambda_s)
{
    if (lambda_s < 0.0) return -1.0;
    double r = exp(-lambda_s * 8760.0);
    return lambda_s * (1.0 - r * r) / (1.0 - r);
}
double str_2oo3(double lambda_s, double beta, double mttr_hours)
{
    if (lambda_s < 0.0 || beta < 0.0 || beta > 1.0 || mttr_hours <= 0.0) return -1.0;
    double lam_ind = (1.0 - beta) * lambda_s;
    return 6.0 * lam_ind * lam_ind * mttr_hours + 3.0 * beta * lambda_s;
}
double str_2oo4(double lambda_s, double beta, double mttr_hours)
{
    if (lambda_s < 0.0 || beta < 0.0 || beta > 1.0 || mttr_hours <= 0.0) return -1.0;
    double lam_ind = (1.0 - beta) * lambda_s;
    return 8.0 * lam_ind * lam_ind * mttr_hours + 4.0 * beta * lambda_s;
}
double str_3oo4(double lambda_s, double beta, double mttr_hours)
{
    if (lambda_s < 0.0 || beta < 0.0 || beta > 1.0 || mttr_hours <= 0.0) return -1.0;
    double lam_ind = (1.0 - beta) * lambda_s;
    return 4.0 * lam_ind * lam_ind * mttr_hours + 3.0 * beta * lambda_s;
}
double str_moon_general(const STRParams *p)
{
    if (!p) return -1.0;
    int m = p->m_threshold, n = p->n_channels;
    double ls = p->lambda_s, beta = p->beta, mttr = p->mttr_hours;
    if (n == 1 && m == 1) return str_1oo1(ls);
    if (n == 2 && m == 1) return str_1oo2(ls, beta);
    if (n == 2 && m == 2) return str_2oo2(ls);
    if (n == 3 && m == 2) return str_2oo3(ls, beta, mttr);
    if (n == 4 && m == 2) return str_2oo4(ls, beta, mttr);
    if (n == 4 && m == 3) return str_3oo4(ls, beta, mttr);
    /* General approximation */
    int r = n - m + 1;
    double lam_ind = (1.0 - beta) * ls;
    double binom = 1.0;
    for (int i = 1; i <= r; i++) binom = binom * n / (double)i;
    return binom * pow(lam_ind, r) * pow(mttr, r - 1) + beta * ls;
}

STRResult str_calculate_full(const STRParams *p, STRFormulaType formula)
{
    STRResult r; memset(&r, 0, sizeof(r));
    if (!p) return r;
    r.str = str_moon_general(p);
    if (r.str > 0.0) r.mttfs = 1.0 / r.str;
    else r.mttfs = INFINITY;
    r.str_contrib_common_cause = p->beta * p->lambda_s;
    r.str_contrib_independent = r.str - r.str_contrib_common_cause;
    if (r.str_contrib_independent < 0.0) r.str_contrib_independent = 0.0;
    r.annual_spurious_trips = r.str * 8760.0;
    r.availability_loss_due_to_str = r.str * p->restart_time_hours;
    r.mean_downtime_per_trip_hours = p->restart_time_hours;
    return r;
}
double str_cost_annual(const STRParams *p, double cost_per_trip)
{
    if (!p || cost_per_trip < 0.0) return -1.0;
    double str = str_moon_general(p);
    if (str < 0.0) return -1.0;
    return str * 8760.0 * cost_per_trip;
}
double str_optimal_architecture_for_availability(double lambda_s, double lambda_du,
    double beta, double mttr_hours, double target_availability,
    const VotingTopology **candidates, int n_candidates)
{
    if (!candidates || n_candidates <= 0) return -1.0;
    int best_idx = -1;
    double best_str = INFINITY;
    for (int i = 0; i < n_candidates; i++) {
        const VotingTopology *t = candidates[i];
        STRParams p;
        memset(&p, 0, sizeof(p));
        p.lambda_s = lambda_s; p.lambda_du = lambda_du;
        p.beta = beta; p.mttr_hours = mttr_hours;
        p.n_channels = t->N; p.m_threshold = t->M;
        double s = str_moon_general(&p);
        if (s < best_str) { best_str = s; best_idx = i; }
    }
    return (best_idx >= 0) ? (double)best_idx : -1.0;
}
double availability_impact_of_str(double str, double restart_time_hours)
{
    if (str < 0.0 || restart_time_hours < 0.0) return -1.0;
    double downtime_fraction = str * restart_time_hours;
    if (downtime_fraction > 1.0) downtime_fraction = 1.0;
    return 1.0 - downtime_fraction;
}
double compute_str_reduction_from_diagnostics(double str_base,
    double diagnostic_coverage, double proof_test_interval)
{
    if (str_base < 0.0 || diagnostic_coverage < 0.0 || diagnostic_coverage > 1.0
        || proof_test_interval <= 0.0) return -1.0;
    return str_base * (1.0 - diagnostic_coverage * 0.5);
}
