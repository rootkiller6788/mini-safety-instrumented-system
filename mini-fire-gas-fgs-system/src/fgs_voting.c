/*
 * fgs_voting.c ? FGS Voting Logic Implementation
 * Reference: ISA TR 84.00.07:2018 Annex F
 *
 * Implements FGS-specific voting: geographic, coincidence,
 * multi-criteria, and coverage-overlap based voting.
 * Each function teaches an independent knowledge point:
 *   - Binomial probability for false alarm rate
 *   - Safety availability vs spurious trip tradeoff
 *   - Voting configuration optimization
 */
#include "fgs_voting.h"
#include <math.h>
#include <string.h>
#include <stdio.h>

/* ?? Zone Management ???????????????????????????????????????????????????????? */

void voting_zone_init(fgs_voting_zone_t *zone, int zone_id,
                       fgs_voting_architecture_t arch, int m_req,
                       double window)
{
    if (!zone) return;
    memset(zone, 0, sizeof(fgs_voting_zone_t));
    zone->zone_id = zone_id;
    snprintf(zone->zone_name, sizeof(zone->zone_name), "Zone-%d", zone_id);
    zone->voting_arch = arch;
    zone->m_required = (m_req > 0) ? m_req : 1;
    zone->coincidence_window = window;
    zone->voting_output = 0.0;
}

int voting_zone_add_detector(fgs_voting_zone_t *zone, int detector_idx)
{
    if (!zone) return 0;
    if (zone->n_detectors >= 32) return 0;
    zone->detector_indices[zone->n_detectors++] = detector_idx;
    return 1;
}

/* ?? Voting Evaluation ?????????????????????????????????????????????????????? */

void voting_evaluate_zone(const fgs_voting_zone_t *zone,
                           const fgs_detector_t *detectors,
                           int n_detectors,
                           double current_time,
                           fgs_voting_result_t *result_out)
{
    if (!zone || !detectors || !result_out) return;
    (void)current_time;
    memset(result_out, 0, sizeof(fgs_voting_result_t));

    int n_alarm = 0;
    int n_avail = 0;

    /* Count detectors in alarm within this zone */
    for (int i = 0; i < zone->n_detectors && i < 32; i++) {
        int idx = zone->detector_indices[i];
        if (idx < 0 || idx >= n_detectors) continue;

        const fgs_detector_t *det = &detectors[idx];

        /* Only count healthy or alarm-state detectors as available */
        if (det->state == DET_STATE_HEALTHY ||
            det->state == DET_STATE_PRE_ALARM ||
            det->state == DET_STATE_ALARM) {
            n_avail++;
        }

        if (det->state == DET_STATE_ALARM) {
            n_alarm++;
        }
    }

    result_out->n_detectors_in_alarm = n_alarm;
    result_out->n_detectors_available = n_avail;

    /* Voting threshold check */
    if (n_alarm >= zone->m_required && zone->m_required > 0) {
        result_out->voting_triggered = 1;
    }

    /* Confidence: ratio of alarms to required votes */
    if (zone->m_required > 0) {
        result_out->confidence = (double)n_alarm / (double)zone->m_required;
        if (result_out->confidence > 1.0) result_out->confidence = 1.0;
    }

    /* Nuisance trip probability: binomial model */
    /* Assume per-detector false alarm probability of 0.01 for this evaluation */
    double p_fa = 0.01;
    double prob = 0.0;
    if (n_avail > 0 && zone->m_required > 0) {
        for (int k = zone->m_required; k <= n_avail; k++) {
            /* C(n_avail, k) * p^k * (1-p)^(n-k) */
            int n = n_avail;
            int choose_k = 1;
            for (int j = 1; j <= k; j++) {
                choose_k = choose_k * (n - k + j) / j;
            }
            prob += choose_k * pow(p_fa, k) * pow(1.0 - p_fa, n - k);
        }
    }
    result_out->nuisance_trip_probability = prob;
}

/* ?? False Alarm & Safety Availability ?????????????????????????????????????? */

double voting_compute_false_alarm_prob(const fgs_voting_zone_t *zone,
                                        double detector_fa_rate,
                                        double mission_time)
{
    if (!zone) return 0.0;

    /* Binomial model for false alarm probability over mission time.
     * P(detector FA in mission) = 1 - exp(-?_fa * T_mission)
     * P(zone FA) = ?_{k=m}^{n} C(n,k) * p_fa^k * (1-p_fa)^(n-k)
     */
    double p_per_detector = 1.0 - exp(-detector_fa_rate * mission_time);
    int n = zone->n_detectors;
    int m = zone->m_required;
    if (n < m || m <= 0) return 1.0; /* Infeasible: guaranteed to fail */

    double total_prob = 0.0;

    /* Compute binomial sum */
    for (int k = m; k <= n; k++) {
        int choose_k = 1;
        for (int j = 1; j <= k; j++) {
            choose_k = choose_k * (n - k + j) / j;
        }
        total_prob += choose_k * pow(p_per_detector, k) *
                      pow(1.0 - p_per_detector, n - k);
    }

    return total_prob;
}

double voting_compute_safety_availability(const fgs_voting_zone_t *zone,
                                           double lambda_du, double beta,
                                           double ti)
{
    if (!zone) return 0.0;

    /* IEC 61508-6 formulas adapted for FGS MooN architectures.
     * For 1ooN (fail-safe): PFD ? (?_du*TI)^N / (N+1) + ?*?_du*TI/2
     * For MooN: depends on M out of N required.
     */
    int n = zone->n_detectors;
    int m = zone->m_required;
    if (n < m || m <= 0) return 0.0;

    double lambda_ti = lambda_du * ti;
    double pfd_independent;
    double pfd_cc = beta * lambda_ti / 2.0;

    if (m == 1) {
        /* 1ooN: fail-safe voting, requires all N to fail */
        double pow_term = 1.0;
        for (int i = 1; i <= n; i++) {
            pow_term *= lambda_ti;
        }
        pfd_independent = pow_term / (double)(n + 1);
    } else if (m == n) {
        /* NooN: requires all N to work, any single failure = trip */
        pfd_independent = (double)n * lambda_ti / 2.0;
    } else {
        /* MooN: combinatorial failure probability */
        /* PFD_independent ? C(N, N-M+1) * (?_du*TI)^(N-M+1) / (N-M+2) */
        int nf = n - m + 1; /* Number of failures that defeat voting */
        double pow_term = 1.0;
        for (int i = 0; i < nf; i++) {
            pow_term *= lambda_ti;
        }
        /* Compute binomial coefficient C(n, nf) */
        int binomial = 1;
        for (int j = 1; j <= nf; j++) {
            binomial = binomial * (n - nf + j) / j;
        }
        pfd_independent = (double)binomial * pow_term / (double)(nf + 1);
    }

    /* If m == 1, CCF can be reduced by diverse detection technologies */
    if (m == 1) {
        /* With diverse detectors, effective beta is lower */
        double diverse_factor = 0.5;
        pfd_cc *= diverse_factor;
    }

    double pfd_total = pfd_independent + pfd_cc;
    if (pfd_total > 1.0) pfd_total = 1.0;
    return 1.0 - pfd_total;
}

/* ?? Voting Optimization ???????????????????????????????????????????????????? */

int voting_optimize_configuration(int n_channels, int sil_target,
                                    double lambda_du, double beta, double ti,
                                    double fa_rate,
                                    int *best_m_out, double *best_avail_out)
{
    if (!best_m_out || !best_avail_out) return 0;
    if (n_channels < 1 || sil_target < 1 || sil_target > 4) return 0;

    /* SIL PFD upper bounds */
    static const double sil_pfd_bound[5] = {
        1.0, 1.0e-1, 1.0e-2, 1.0e-3, 1.0e-4
    };
    double pfd_target = sil_pfd_bound[sil_target];

    int best_m = -1;
    double best_nt_rate = INFINITY;
    double best_avail = 0.0;

    for (int m = 1; m <= n_channels; m++) {
        /* Create temporary zone */
        fgs_voting_zone_t tmp_zone;
        memset(&tmp_zone, 0, sizeof(tmp_zone));
        tmp_zone.n_detectors = n_channels;
        tmp_zone.m_required = m;

        double avail = voting_compute_safety_availability(&tmp_zone,
                                                           lambda_du, beta, ti);
        double pfd = 1.0 - avail;

        /* Must meet PFD target */
        if (pfd > pfd_target) continue;

        /* Compute nuisance trip rate */
        double nt_prob = voting_compute_false_alarm_prob(&tmp_zone,
                                                           fa_rate, 1.0);
        if (nt_prob < best_nt_rate) {
            best_nt_rate = nt_prob;
            best_m = m;
            best_avail = avail;
        }
    }

    if (best_m < 0) return 0; /* No feasible configuration */
    *best_m_out = best_m;
    *best_avail_out = best_avail;
    return 1;
}

/* ?? Geographic & Multi-Criteria ???????????????????????????????????????????? */

int voting_geographic_adjacency(const fgs_detector_t *d1,
                                 const fgs_detector_t *d2,
                                 double adjacency_radius)
{
    if (!d1 || !d2) return 0;
    double dist = detector_distance_to_point(d1, d2->pos_x, d2->pos_y, d2->pos_z);
    return (dist <= adjacency_radius) ? 1 : 0;
}

int voting_multi_criteria_confirm(const fgs_voting_entry_t *entries,
                                   int n_entries, double time_window,
                                   int min_criteria)
{
    if (!entries || n_entries < min_criteria) return 0;

    /* Count distinct detector types within time window */
    int type_mask = 0;
    int count = 0;

    /* Find time range */
    double t_min = entries[0].timestamp;
    double t_max = entries[0].timestamp;
    for (int i = 0; i < n_entries; i++) {
        if (entries[i].timestamp < t_min) t_min = entries[i].timestamp;
        if (entries[i].timestamp > t_max) t_max = entries[i].timestamp;
    }

    /* Check if all entries within window */
    if (t_max - t_min > time_window) return 0;

    /* Count unique types using bitmask */
    for (int i = 0; i < n_entries; i++) {
        int bit = 1 << ((int)entries[i].type & 0x0F); /* Use low nibble */
        if (!(type_mask & bit)) {
            type_mask |= bit;
            count++;
        }
    }

    return (count >= min_criteria) ? 1 : 0;
}

double voting_coverage_overlap(const fgs_detector_t *d1,
                                const fgs_detector_t *d2)
{
    if (!d1 || !d2) return 0.0;

    /* Simplification: overlap based on distance between detectors
     * and their coverage ranges.
     * overlap = (1 - d / (R1+R2)) clamped to [0,1]
     */
    double dx = d2->pos_x - d1->pos_x;
    double dy = d2->pos_y - d1->pos_y;
    double dz = d2->pos_z - d1->pos_z;
    double dist = sqrt(dx*dx + dy*dy + dz*dz);

    double r_sum = d1->coverage.max_range + d2->coverage.max_range;
    if (dist >= r_sum) return 0.0;
    if (dist <= 0.0) return 1.0;

    double overlap = 1.0 - dist / r_sum;
    return overlap > 0.0 ? overlap : 0.0;
}
