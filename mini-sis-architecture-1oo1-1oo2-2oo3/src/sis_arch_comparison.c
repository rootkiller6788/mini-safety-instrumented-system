/*
 * sis_arch_comparison.c -- Architecture Comparison and Optimization
 * Domain: SIS Lifecycle Cost Analysis
 * Reference: Gruhn & Cheddie (2006), ISA-TR84.00.02
 * Knowledge: L5 Lifecycle cost models, L6 SIL target optimization,
 *            L8 Multi-criteria decision making
 */
#include "sis_arch_comparison.h"
#include "sis_arch_spurious_trip.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

double lifecycle_cost_compute(const LifecycleCostParams *p)
{
    if (!p) return -1.0;
    double capex = 0.0;
    for (int i = 0; i < COST_PROOF_TEST; i++)
        capex += p->costs[i];
    double opex_annual = p->costs[COST_PROOF_TEST] * p->n_proof_tests_per_year
                       + p->costs[COST_MAINTENANCE]
                       + p->costs[COST_SPURIOUS_TRIP] * p->spurious_trip_rate * 8760.0
                       + p->costs[COST_DOWNTIME] * p->spurious_trip_rate * p->downtime_cost_per_hour;
    double total = capex;
    for (int y = 0; y < (int)p->lifecycle_years; y++) {
        double discount = pow(1.0 + p->interest_rate - p->inflation_rate, (double)y);
        total += opex_annual / discount;
    }
    return total;
}
LifecycleCostResult lifecycle_cost_full(const LifecycleCostParams *p)
{
    LifecycleCostResult r; memset(&r, 0, sizeof(r));
    if (!p) return r;
    for (int i = 0; i < COST_PROOF_TEST; i++) r.capex += p->costs[i];
    r.opex_per_year = p->costs[COST_PROOF_TEST] * p->n_proof_tests_per_year
                    + p->costs[COST_MAINTENANCE]
                    + p->costs[COST_SPURIOUS_TRIP] * p->spurious_trip_rate * 8760.0;
    r.total_lifecycle_cost = lifecycle_cost_compute(p);
    r.annualized_cost = r.total_lifecycle_cost / p->lifecycle_years;
    r.npv_total = r.total_lifecycle_cost;
    r.cost_per_rrf_unit = 0.0;
    return r;
}

ArchitectureMetrics compute_architecture_metrics(const PFDParams *pfd, const LifecycleCostParams *cost)
{
    ArchitectureMetrics m; memset(&m, 0, sizeof(m));
    if (!pfd || !cost) return m;
    PFDResult pr = pfd_calculate_full(pfd, SIL_1, DEMAND_MODE_LOW);
    m.pfd_safety = pr.pfdavg;
    STRParams sp; memset(&sp, 0, sizeof(sp));
    sp.lambda_s = pfd->lambda_s; sp.lambda_du = pfd->lambda_du;
    sp.beta = pfd->beta; sp.mttr_hours = pfd->mttr_hours;
    sp.n_channels = pfd->n_channels; sp.m_threshold = pfd->m_threshold;
    m.str_operational = str_moon_general(&sp);
    m.availability = 1.0 - m.pfd_safety - m.str_operational * pfd->mttr_hours;
    if (m.availability < 0.0) m.availability = 0.0;
    m.lifecycle_cost = lifecycle_cost_compute(cost);
    m.engineering_complexity = (double)pfd->n_channels * 0.2 + (double)pfd->m_threshold * 0.1;
    m.maintenance_burden = (double)pfd->n_channels * pfd->t1_hours / 8760.0;
    m.installation_footprint = (double)pfd->n_channels;
    m.diagnostic_effectiveness = voting_compute_dc(pfd->lambda_dd, pfd->lambda_du);
    m.proof_test_burden = 8760.0 / pfd->t1_hours;
    return m;
}
void architecture_multi_criteria_decision(ScoredArchitecture *archs, int n,
    double w_safety, double w_operational, double w_cost)
{
    if (!archs || n <= 0) return;
    for (int i = 0; i < n; i++) {
        archs[i].rank_safety = 0; archs[i].rank_operational = 0;
        archs[i].rank_cost = 0; archs[i].rank_overall = 0;
    }
    /* Rank by safety (lower PFD = better) */
    for (int i = 0; i < n; i++) {
        int rank = 1;
        for (int j = 0; j < n; j++)
            if (archs[j].metrics.pfd_safety < archs[i].metrics.pfd_safety) rank++;
        archs[i].rank_safety = rank;
    }
    /* Rank by operational (lower STR = better) */
    for (int i = 0; i < n; i++) {
        int rank = 1;
        for (int j = 0; j < n; j++)
            if (archs[j].metrics.str_operational < archs[i].metrics.str_operational) rank++;
        archs[i].rank_operational = rank;
    }
    /* Rank by cost (lower = better) */
    for (int i = 0; i < n; i++) {
        int rank = 1;
        for (int j = 0; j < n; j++)
            if (archs[j].metrics.lifecycle_cost < archs[i].metrics.lifecycle_cost) rank++;
        archs[i].rank_cost = rank;
    }
    /* Weighted overall score */
    for (int i = 0; i < n; i++) {
        double score = w_safety * archs[i].rank_safety
                     + w_operational * archs[i].rank_operational
                     + w_cost * archs[i].rank_cost;
        archs[i].rank_overall = (int)(score + 0.5);
    }
}
int architecture_select_optimal(const PFDParams *params, int n, SIL_Level target, double cpt)
{
    if (!params || n <= 0) return -1;
    int best = -1; double best_cost = INFINITY;
    for (int i = 0; i < n; i++) {
        PFDResult pr = pfd_calculate_full(&params[i], target, DEMAND_MODE_LOW);
        if (!pr.sil_met) continue;
        double cost = params[i].n_channels * 1000.0 + 8760.0 / params[i].t1_hours * cpt;
        if (cost < best_cost) { best_cost = cost; best = i; }
    }
    return best;
}
double compute_architecture_efficiency(const VotingTopology *t, double pfdavg, double cost)
{
    if (!t || cost <= 0.0) return -1.0;
    double rrf = 1.0 / pfdavg;
    return rrf / cost;
}
double compute_sil_headroom(const PFDResult *r)
{
    if (!r) return 0.0;
    double max_pfd = sil_to_pfdavg_max(r->achieved_sil);
    double current = r->pfdavg;
    if (max_pfd <= 0.0) return 0.0;
    return 1.0 - current / max_pfd;
}

int architecture_find_minimum_cost_for_sil(SIL_Level target, double ldu, double beta,
    double t1, double cpc, double cpt, double cst_unused, double *min_cost, int *best_hft)
{
    if (!min_cost || !best_hft) return -1;
    *min_cost = INFINITY;
    *best_hft = -1;
    PFDParams test_configs[6];
    int n_configs = 0;
    /* 1oo1 (HFT=0) */
    test_configs[n_configs].lambda_du = ldu; test_configs[n_configs].beta = beta;
    test_configs[n_configs].t1_hours = t1; test_configs[n_configs].n_channels = 1;
    test_configs[n_configs].m_threshold = 1; n_configs++;
    /* 1oo2 (HFT=1) */
    test_configs[n_configs].lambda_du = ldu; test_configs[n_configs].beta = beta;
    test_configs[n_configs].t1_hours = t1; test_configs[n_configs].n_channels = 2;
    test_configs[n_configs].m_threshold = 1; n_configs++;
    /* 2oo2 (HFT=0) */
    test_configs[n_configs].lambda_du = ldu; test_configs[n_configs].beta = beta;
    test_configs[n_configs].t1_hours = t1; test_configs[n_configs].n_channels = 2;
    test_configs[n_configs].m_threshold = 2; n_configs++;
    /* 2oo3 (HFT=1) */
    test_configs[n_configs].lambda_du = ldu; test_configs[n_configs].beta = beta;
    test_configs[n_configs].t1_hours = t1; test_configs[n_configs].n_channels = 3;
    test_configs[n_configs].m_threshold = 2; n_configs++;
    /* 2oo4 (HFT=2) */
    test_configs[n_configs].lambda_du = ldu; test_configs[n_configs].beta = beta;
    test_configs[n_configs].t1_hours = t1; test_configs[n_configs].n_channels = 4;
    test_configs[n_configs].m_threshold = 2; n_configs++;
    /* 3oo4 (HFT=1) */
    test_configs[n_configs].lambda_du = ldu; test_configs[n_configs].beta = beta;
    test_configs[n_configs].t1_hours = t1; test_configs[n_configs].n_channels = 4;
    test_configs[n_configs].m_threshold = 3; n_configs++;
    int best_idx = architecture_select_optimal(test_configs, n_configs, target, cpt);
    if (best_idx >= 0) {
        *best_hft = test_configs[best_idx].n_channels - test_configs[best_idx].m_threshold;
        *min_cost = test_configs[best_idx].n_channels * cpc + 8760.0 / test_configs[best_idx].t1_hours * cpt;
        return best_idx;
    }
    return -1;
}
