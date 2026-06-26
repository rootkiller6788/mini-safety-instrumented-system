/*
 * sis_arch_topology.c -- SIS Topology Optimization
 * Domain: SIS Architecture Design
 * Reference: IEC 61511-1:2016, ISA-TR84.00.02-2015
 * Knowledge: L3 SIS loop topology, L5 Pareto optimization,
 *            L6 Complete SIF design, L8 Multi-voting optimization
 */
#include "sis_arch_topology.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

double topology_pfd_sensor_subgroup(const SISTopology *t)
{
    if (!t || !t->sensor_voting) return -1.0;
    return pfd_moon_internal(t->sensor_voting->M, t->sensor_voting->N,
                              t->sensor_lambda_du, t->proof_test_interval, t->sensor_beta);
}
double topology_pfd_logic_subgroup(const SISTopology *t)
{
    if (!t || !t->logic_voting) return -1.0;
    return pfd_moon_internal(t->logic_voting->M, t->logic_voting->N,
                              t->logic_lambda_du, t->proof_test_interval, t->logic_beta);
}
double topology_pfd_actuator_subgroup(const SISTopology *t)
{
    if (!t || !t->actuator_voting) return -1.0;
    return pfd_moon_internal(t->actuator_voting->M, t->actuator_voting->N,
                              t->actuator_lambda_du, t->proof_test_interval, t->actuator_beta);
}
double topology_total_pfd_from_subgroups(double pfd_s, double pfd_l, double pfd_a)
{
    if (pfd_s < 0.0 || pfd_l < 0.0 || pfd_a < 0.0) return -1.0;
    return pfd_s + pfd_l + pfd_a;
}
TopologyPFD topology_compute_pfd(const SISTopology *t)
{
    TopologyPFD r; memset(&r, 0, sizeof(r));
    if (!t) return r;
    r.pfd_sensor = topology_pfd_sensor_subgroup(t);
    r.pfd_logic = topology_pfd_logic_subgroup(t);
    r.pfd_actuator = topology_pfd_actuator_subgroup(t);
    r.pfd_total = r.pfd_sensor + r.pfd_logic + r.pfd_actuator;
    if (r.pfd_total > 0.0) {
        r.pfd_sensor_pct = r.pfd_sensor / r.pfd_total * 100.0;
        r.pfd_logic_pct = r.pfd_logic / r.pfd_total * 100.0;
        r.pfd_actuator_pct = r.pfd_actuator / r.pfd_total * 100.0;
    }
    double max_pct = r.pfd_sensor_pct;
    if (r.pfd_logic_pct > max_pct) max_pct = r.pfd_logic_pct;
    if (r.pfd_actuator_pct > max_pct) max_pct = r.pfd_actuator_pct;
    r.weakest_link_pct = max_pct;
    if (r.pfd_total < 1e-5) r.achieved_sil = SIL_4;
    else if (r.pfd_total < 1e-4) r.achieved_sil = SIL_4;
    else if (r.pfd_total < 1e-3) r.achieved_sil = SIL_3;
    else if (r.pfd_total < 1e-2) r.achieved_sil = SIL_2;
    else if (r.pfd_total < 1e-1) r.achieved_sil = SIL_1;
    else r.achieved_sil = SIL_0;
    return r;
}
TopologyPFDDetailed topology_compute_pfd_detailed(const SISTopology *t)
{
    TopologyPFDDetailed r; memset(&r, 0, sizeof(r));
    if (!t) return r;
    r.pfd_sensors = pfd_moon_internal(t->sensor_voting->M, t->sensor_voting->N,
                                       t->sensor_lambda_du, t->proof_test_interval, 0.0);
    r.pfd_common_sensors = pfd_moon_internal(t->sensor_voting->M, t->sensor_voting->N,
                                              t->sensor_lambda_du, t->proof_test_interval, t->sensor_beta)
                         - r.pfd_sensors;
    r.pfd_logics = pfd_moon_internal(t->logic_voting->M, t->logic_voting->N,
                                      t->logic_lambda_du, t->proof_test_interval, 0.0);
    r.pfd_common_logics = pfd_moon_internal(t->logic_voting->M, t->logic_voting->N,
                                             t->logic_lambda_du, t->proof_test_interval, t->logic_beta)
                        - r.pfd_logics;
    r.pfd_actuators = pfd_moon_internal(t->actuator_voting->M, t->actuator_voting->N,
                                         t->actuator_lambda_du, t->proof_test_interval, 0.0);
    r.pfd_common_actuators = pfd_moon_internal(t->actuator_voting->M, t->actuator_voting->N,
                                                t->actuator_lambda_du, t->proof_test_interval, t->actuator_beta)
                           - r.pfd_actuators;
    r.pfd_total = r.pfd_sensors + r.pfd_logics + r.pfd_actuators
                + r.pfd_common_sensors + r.pfd_common_logics + r.pfd_common_actuators;
    return r;
}

void topology_optimize_for_sil(SIL_Level target, double lam_s, double lam_l, double lam_a,
    double beta, double t1, TopologyCandidate *results, int max_r, int *n_r)
{
    if (!results || !n_r) return;
    *n_r = 0;
    const VotingTopology *opts[] = {&VOTING_1oo1, &VOTING_1oo2, &VOTING_2oo2, &VOTING_2oo3, &VOTING_2oo4, &VOTING_3oo4};
    int n_opts = 6;
    for (int si = 0; si < n_opts && *n_r < max_r; si++) {
        for (int li = 0; li < n_opts && *n_r < max_r; li++) {
            for (int ai = 0; ai < n_opts && *n_r < max_r; ai++) {
                double pfd_s = pfd_moon_internal(opts[si]->M, opts[si]->N, lam_s, t1, beta);
                double pfd_l = pfd_moon_internal(opts[li]->M, opts[li]->N, lam_l, t1, beta);
                double pfd_a = pfd_moon_internal(opts[ai]->M, opts[ai]->N, lam_a, t1, beta);
                double pfd_total = pfd_s + pfd_l + pfd_a;
                bool met = false;
                double max_pfd = sil_to_pfdavg_max(target);
                if (pfd_total <= max_pfd) met = true;
                results[*n_r].pfd_total = pfd_total;
                results[*n_r].sil_met = met;
                results[*n_r].cost_total = (double)(opts[si]->N + opts[li]->N + opts[ai]->N);
                results[*n_r].topology = NULL;
                (*n_r)++;
            }
        }
    }
}
int topology_count_variants(const VotingTopology **so, int ns,
    const VotingTopology **lo, int nl,
    const VotingTopology **ao, int na)
{
    if (ns <= 0 || nl <= 0 || na <= 0) return 0;
    return ns * nl * na;
}
void topology_generate_all(const VotingTopology **so, int ns,
    const VotingTopology **lo, int nl,
    const VotingTopology **ao, int na,
    double lds, double ldl, double lda, double beta, double t1,
    SIL_Level target, TopologyCandidate *out, int max_out, int *n_out)
{
    if (!out || !n_out || !so || !lo || !ao) { if (n_out) *n_out = 0; return; }
    *n_out = 0;
    for (int si = 0; si < ns && *n_out < max_out; si++) {
        for (int li = 0; li < nl && *n_out < max_out; li++) {
            for (int ai = 0; ai < na && *n_out < max_out; ai++) {
                double pfd_s = pfd_moon_internal(so[si]->M, so[si]->N, lds, t1, beta);
                double pfd_l = pfd_moon_internal(lo[li]->M, lo[li]->N, ldl, t1, beta);
                double pfd_a = pfd_moon_internal(ao[ai]->M, ao[ai]->N, lda, t1, beta);
                double pfd_t = pfd_s + pfd_l + pfd_a;
                out[*n_out].pfd_total = pfd_t;
                out[*n_out].sil_met = (pfd_t <= sil_to_pfdavg_max(target));
                out[*n_out].cost_total = (double)(so[si]->N + lo[li]->N + ao[ai]->N);
                out[*n_out].topology = NULL;
                (*n_out)++;
            }
        }
    }
}
void topology_sort_candidates(TopologyCandidate *c, int n, int by_pfd, int by_cost)
{
    if (!c || n <= 1) return;
    for (int i = 0; i < n - 1; i++) {
        for (int j = 0; j < n - i - 1; j++) {
            int swap = 0;
            if (by_pfd && c[j].pfd_total > c[j+1].pfd_total) swap = 1;
            if (by_cost && c[j].cost_total > c[j+1].cost_total) swap = 1;
            if (swap) {
                TopologyCandidate tmp = c[j];
                c[j] = c[j+1];
                c[j+1] = tmp;
            }
        }
    }
}
void topology_pareto_frontier(TopologyCandidate *c, int n,
    TopologyCandidate *pareto, int max_p, int *n_p)
{
    if (!c || !pareto || !n_p) return;
    *n_p = 0;
    for (int i = 0; i < n && *n_p < max_p; i++) {
        int dominated = 0;
        for (int j = 0; j < n; j++) {
            if (i == j) continue;
            if (c[j].pfd_total <= c[i].pfd_total && c[j].cost_total <= c[i].cost_total
                && (c[j].pfd_total < c[i].pfd_total || c[j].cost_total < c[i].cost_total)) {
                dominated = 1; break;
            }
        }
        if (!dominated) pareto[(*n_p)++] = c[i];
    }
}
SIL_Level topology_best_achievable_sil(double pfd_s, double pfd_l, double pfd_a)
{
    double total = pfd_s + pfd_l + pfd_a;
    if (total < 0.0) return SIL_0;
    if (total < 1e-5) return SIL_4;
    if (total < 1e-4) return SIL_4;
    if (total < 1e-3) return SIL_3;
    if (total < 1e-2) return SIL_2;
    if (total < 1e-1) return SIL_1;
    return SIL_0;
}
const char *topology_structure_name(TopologyStructureType t)
{
    switch (t) {
        case TOPOLOGY_PURE_PARALLEL: return "Pure Parallel";
        case TOPOLOGY_HYBRID: return "Hybrid Series-Parallel";
        case TOPOLOGY_DISTRIBUTED: return "Distributed";
        case TOPOLOGY_NESTED: return "Nested Voting";
        default: return "Unknown";
    }
}
