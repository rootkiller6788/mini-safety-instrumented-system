/*
 * sis_arch_voting.c ? MooN Voting Logic Implementation
 *
 * Domain: Safety Instrumented System (SIS) Architecture
 * Reference: IEC 61508-6:2010 Annex B
 *             IEC 61511-1:2016 Section 11.2 (Voting)
 *
 * Knowledge Coverage:
 *   L1: MooN voting topology definitions
 *   L1: HFT, SFF, SIL computation
 *   L2: Voting logic with diagnostics
 *   L3: C implementation of voting decisions
 *   L8: Ergonomic voting analysis
 */
#include "sis_arch_voting.h"
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <stdio.h>

/*===========================================================================
 * L1: Pre-defined Voting Topologies
 *===========================================================================*/

const VotingTopology VOTING_1oo1 = {
    .M = 1,
    .N = 1,
    .name = "1-out-of-1 (Single Channel)",
    .codename = "1oo1",
    .HFT = 0,
    .allows_spurious_trip_on_single_failure = true,
    .allows_safe_online_repair = false
};

const VotingTopology VOTING_1oo2 = {
    .M = 1,
    .N = 2,
    .name = "1-out-of-2 (Dual Channel, any trips)",
    .codename = "1oo2",
    .HFT = 1,
    .allows_spurious_trip_on_single_failure = true,
    .allows_safe_online_repair = true
};

const VotingTopology VOTING_2oo2 = {
    .M = 2,
    .N = 2,
    .name = "2-out-of-2 (Dual Channel, both must trip)",
    .codename = "2oo2",
    .HFT = 0,
    .allows_spurious_trip_on_single_failure = false,
    .allows_safe_online_repair = true
};

const VotingTopology VOTING_2oo3 = {
    .M = 2,
    .N = 3,
    .name = "2-out-of-3 (Triple Modular Redundancy)",
    .codename = "2oo3",
    .HFT = 1,
    .allows_spurious_trip_on_single_failure = false,
    .allows_safe_online_repair = true
};

const VotingTopology VOTING_2oo4 = {
    .M = 2,
    .N = 4,
    .name = "2-out-of-4 (Quad Channel, 2 of 4)",
    .codename = "2oo4",
    .HFT = 2,
    .allows_spurious_trip_on_single_failure = false,
    .allows_safe_online_repair = true
};

const VotingTopology VOTING_3oo4 = {
    .M = 3,
    .N = 4,
    .name = "3-out-of-4 (Quad Channel, 3 of 4)",
    .codename = "3oo4",
    .HFT = 1,
    .allows_spurious_trip_on_single_failure = false,
    .allows_safe_online_repair = true
};

/*===========================================================================
 * L2: Voting Execution ? Basic MooN Voting
 *===========================================================================*/

/**
 * Execute a MooN voting decision.
 *
 * This is the fundamental voting logic: count channels demanding trip,
 * compare against threshold M.
 *
 * Time: O(N)  Space: O(1)
 */
VoteDecision voting_execute(const bool demands[], int n_channels, int m_threshold)
{
    if (demands == NULL || n_channels <= 0 || m_threshold <= 0) {
        return VOTE_FAULT;
    }
    if (m_threshold > n_channels) {
        return VOTE_NO_TRIP; /* can never reach threshold */
    }

    int vote_trip = 0;
    for (int i = 0; i < n_channels; i++) {
        if (demands[i]) {
            vote_trip++;
        }
    }

    return (vote_trip >= m_threshold) ? VOTE_TRIP : VOTE_NO_TRIP;
}

/**
 * Execute voting with channel state awareness (diagnostics-aware).
 *
 * Only HEALTHY and DANGEROUS_UNDETECTED channels contribute to voting.
 * Channels in DANGEROUS_DETECTED, SAFE_FAILURE, or UNKNOWN state are excluded.
 *
 * If fewer healthy/undetected channels remain than M, returns VOTE_CANNOT_DECIDE.
 *
 * Time: O(N)  Space: O(1)
 *
 * Reference: IEC 61511-1 Section 11.2 ? Diagnostics integration in voting
 */
VoteDecision voting_execute_with_diagnostics(VotingGroup *group, const bool demands[])
{
    if (group == NULL || group->channels == NULL || demands == NULL) {
        return VOTE_FAULT;
    }
    if (group->topology == NULL) {
        return VOTE_FAULT;
    }

    int vote_trip = 0;
    int available_channels = 0;

    for (int i = 0; i < group->num_channels; i++) {
        VotingChannel *ch = &group->channels[i];
        switch (ch->state) {
            case CHANNEL_HEALTHY:
            case CHANNEL_DANGEROUS_UNDETECTED:
                available_channels++;
                if (demands[i]) {
                    vote_trip++;
                }
                break;
            case CHANNEL_DANGEROUS_DETECTED:
            case CHANNEL_SAFE_FAILURE:
            case CHANNEL_UNKNOWN:
                /* These channels are excluded from voting */
                break;
        }
    }

    if (available_channels < group->topology->M) {
        return VOTE_CANNOT_DECIDE;
    }

    return (vote_trip >= group->topology->M) ? VOTE_TRIP : VOTE_NO_TRIP;
}

/**
 * Determine if a voting architecture is still operable.
 *
 * "Operable" means at least M channels are available to vote (Healthy or DU)
 */
bool voting_is_operable(const VotingGroup *group)
{
    if (group == NULL || group->channels == NULL || group->topology == NULL) {
        return false;
    }

    int available = 0;
    for (int i = 0; i < group->num_channels; i++) {
        ChannelState s = group->channels[i].state;
        if (s == CHANNEL_HEALTHY || s == CHANNEL_DANGEROUS_UNDETECTED) {
            available++;
        }
    }
    return available >= group->topology->M;
}

/**
 * Count channels in each state.
 *
 * Time: O(N)  Space: O(1)
 */
void voting_count_states(const VotingGroup *group,
                         int *dangerous_u, int *dangerous_d,
                         int *safe, int *healthy)
{
    int du = 0, dd = 0, sf = 0, hy = 0;

    if (group != NULL && group->channels != NULL) {
        for (int i = 0; i < group->num_channels; i++) {
            switch (group->channels[i].state) {
                case CHANNEL_HEALTHY:               hy++; break;
                case CHANNEL_DANGEROUS_UNDETECTED:   du++; break;
                case CHANNEL_DANGEROUS_DETECTED:     dd++; break;
                case CHANNEL_SAFE_FAILURE:           sf++; break;
                case CHANNEL_UNKNOWN:                /* ignore */ break;
            }
        }
    }

    if (dangerous_u) *dangerous_u = du;
    if (dangerous_d) *dangerous_d = dd;
    if (safe) *safe = sf;
    if (healthy) *healthy = hy;
}

/*===========================================================================
 * L1: Hardware Fault Tolerance (HFT)
 *===========================================================================*/

int voting_compute_hft(int n_channels, int m_votes)
{
    if (n_channels <= 0 || m_votes <= 0 || m_votes > n_channels) {
        return -1;
    }
    return n_channels - m_votes;
}

double voting_compute_sff(double lambda_s, double lambda_dd, double lambda_du)
{
    if (lambda_s < 0.0 || lambda_dd < 0.0 || lambda_du < 0.0) {
        return -1.0;
    }
    double total = lambda_s + lambda_dd + lambda_du;
    if (total <= 0.0) {
        return 1.0;
    }
    return (lambda_s + lambda_dd) / total;
}

SIL_Level voting_max_sil_for_hft_sff(int hft, double sff)
{
    if (sff < 0.0 || sff > 1.0 || hft < 0 || hft > 2) {
        return SIL_0;
    }

    if (sff < 0.60) {
        if (hft == 0) return SIL_1;
        if (hft == 1) return SIL_2;
        return SIL_3;
    } else if (sff < 0.90) {
        if (hft == 0) return SIL_2;
        if (hft == 1) return SIL_3;
        return SIL_4;
    } else if (sff < 0.99) {
        if (hft == 0) return SIL_3;
        return SIL_4;
    } else {
        if (hft == 0) return SIL_3;
        return SIL_4;
    }
}

int voting_min_hft_for_sil(SIL_Level target_sil, double sff)
{
    if (target_sil <= SIL_0) return 0;

    for (int hft = 0; hft <= 2; hft++) {
        if (voting_max_sil_for_hft_sff(hft, sff) >= target_sil) {
            return hft;
        }
    }
    return -1;
}

double voting_compute_dc(double lambda_dd, double lambda_du)
{
    if (lambda_dd < 0.0 || lambda_du < 0.0) {
        return -1.0;
    }
    double total = lambda_dd + lambda_du;
    if (total <= 0.0) return 1.0;
    return lambda_dd / total;
}

/*===========================================================================
 * L8: Voting Architecture Enumeration & Analysis
 *===========================================================================*/

int voting_enumerate_topologies(int n_channels,
                                const VotingTopology **topologies_out,
                                int max_out)
{
    if (n_channels < 1 || n_channels > 4 || topologies_out == NULL) {
        return 0;
    }

    int count = 0;
    for (int m = 1; m <= n_channels && count < max_out; m++) {
        char codename[16];
        snprintf(codename, sizeof(codename), "%doo%d", m, n_channels);
        const VotingTopology *t = voting_topology_by_name(codename);
        if (t) {
            topologies_out[count++] = t;
        }
    }
    return count;
}

const VotingTopology *voting_topology_by_name(const char *codename)
{
    if (codename == NULL) return NULL;

    if (strcmp(codename, "1oo1") == 0) return &VOTING_1oo1;
    if (strcmp(codename, "1oo2") == 0) return &VOTING_1oo2;
    if (strcmp(codename, "2oo2") == 0) return &VOTING_2oo2;
    if (strcmp(codename, "2oo3") == 0) return &VOTING_2oo3;
    if (strcmp(codename, "2oo4") == 0) return &VOTING_2oo4;
    if (strcmp(codename, "3oo4") == 0) return &VOTING_3oo4;
    return NULL;
}

int voting_fail_to_trip_tolerance(const VotingTopology *topology)
{
    if (topology == NULL) return -1;
    return topology->N - topology->M;
}

int voting_spurious_trip_tolerance(const VotingTopology *topology)
{
    if (topology == NULL) return -1;

    if (topology == &VOTING_1oo1) return 0;
    if (topology == &VOTING_1oo2) return 0;
    if (topology == &VOTING_2oo2) return 1;
    if (topology == &VOTING_2oo3) return 1;
    if (topology == &VOTING_2oo4) return 2;
    if (topology == &VOTING_3oo4) return 1;
    return -1;
}
