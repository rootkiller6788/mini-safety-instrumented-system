/*
 * iec61508_voting.c — Voting Architecture Implementation
 * Reference: IEC 61508-6:2010, Annex B
 *
 * Implements voting architectures (MooN), channel state management,
 * and voting evaluation logic. Each voting architecture represents
 * a different tradeoff between safety integrity and availability.
 *
 * The core insight: M-out-of-N voting evaluates whether a trip is needed.
 * A channel FAIL_DANGER_UNDETECTED means it cannot demand trip when needed.
 * A channel FAIL_SAFE means it spuriously demands a trip.
 *
 * Voting logic for trip evaluation:
 *   - Trip if >= M channels are in a state requiring trip
 *   - OR if (N - dangerous_undetected) < M (not enough healthy channels)
 */

#include "iec61508_voting.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ── Voting Configuration ─────────────────────────────────────────────────── */

void voting_config_init(iec61508_voting_arch_t arch, iec61508_voting_config_t *cfg)
{
    if (!cfg) return;

    memset(cfg, 0, sizeof(*cfg));
    cfg->architecture = arch;

    switch (arch) {
        case VOTE_1oo1:
            cfg->n_channels = 1;
            cfg->m_required = 1;
            cfg->hft        = 0;
            cfg->beta       = 0.0;
            break;
        case VOTE_1oo2:
            cfg->n_channels = 2;
            cfg->m_required = 1;
            cfg->hft        = 1;
            cfg->beta       = 0.10;
            break;
        case VOTE_2oo2:
            cfg->n_channels = 2;
            cfg->m_required = 2;
            cfg->hft        = 0;
            cfg->beta       = 0.10;
            break;
        case VOTE_1oo3:
            cfg->n_channels = 3;
            cfg->m_required = 1;
            cfg->hft        = 2;
            cfg->beta       = 0.05;
            break;
        case VOTE_2oo3:
            cfg->n_channels = 3;
            cfg->m_required = 2;
            cfg->hft        = 1;
            cfg->beta       = 0.05;
            break;
        case VOTE_2oo4:
            cfg->n_channels = 4;
            cfg->m_required = 2;
            cfg->hft        = 2;
            cfg->beta       = 0.02;
            break;
        default:
            cfg->n_channels = 1;
            cfg->m_required = 1;
            cfg->hft        = 0;
            break;
    }
    cfg->beta_d = cfg->beta * 0.5;  /* Default: beta_d = beta/2 */
}

int voting_hft(const iec61508_voting_config_t *cfg)
{
    if (!cfg) return 0;
    return cfg->n_channels - cfg->m_required;
}

double voting_spurious_trip_factor(const iec61508_voting_config_t *cfg)
{
    if (!cfg || cfg->n_channels <= 0) return 0.0;

    /* Spurious trip factor measures how many times more likely
     * a spurious trip is compared to a single channel.
     *
     * 1oo1: factor = 1 (single channel)
     * 1oo2: factor = 2 (either channel trips -> system trips)
     * 2oo2: factor = 0.5 (both must trip; very unlikely)
     * 2oo3: factor = 1.5 (two out of three must trip)
     * 1oo3: factor = 3
     * 2oo4: factor = 1.0
     */
    switch (cfg->architecture) {
        case VOTE_1oo1: return 1.0;
        case VOTE_1oo2: return 2.0;
        case VOTE_2oo2: return 0.5;
        case VOTE_1oo3: return 3.0;
        case VOTE_2oo3: return 1.5;
        case VOTE_2oo4: return 1.0;
        default:        return 1.0;
    }
}

double voting_dangerous_failure_coverage(const iec61508_voting_config_t *cfg)
{
    if (!cfg || cfg->n_channels <= 0) return 0.0;

    /* Dangerous failure coverage = fraction of dangerous failures
     * the architecture can tolerate while still providing protection.
     *
     * 1oo1: 0 → no tolerance
     * 1oo2: 1 → can lose one channel
     * 2oo2: 0 → any one failure compromises
     * 2oo3: 1 → can lose one channel out of three
     * 1oo3: 2 → can lose two channels
     * 2oo4: 2 → can lose two channels
     */
    return (double)cfg->hft;
}

/* ── Voting Status Management ─────────────────────────────────────────────── */

int voting_status_init(iec61508_voting_status_t *vs,
                       const iec61508_voting_config_t *cfg)
{
    if (!vs || !cfg || cfg->n_channels <= 0) return -1;

    memcpy(&vs->config, cfg, sizeof(*cfg));
    vs->channel_states = (iec61508_channel_state_t *)calloc(
        (size_t)cfg->n_channels, sizeof(iec61508_channel_state_t));
    if (!vs->channel_states) return -1;

    vs->n_channels_ok               = cfg->n_channels;
    vs->n_channels_fail_safe        = 0;
    vs->n_channels_fail_danger_detected   = 0;
    vs->n_channels_fail_danger_undetected = 0;
    vs->trip_condition_met          = 0;

    return 0;
}

void voting_status_free(iec61508_voting_status_t *vs)
{
    if (!vs) return;
    free(vs->channel_states);
    vs->channel_states = NULL;
}

int voting_evaluate(iec61508_voting_status_t *vs)
{
    if (!vs || !vs->channel_states) return 0;

    /* Trip condition: number of healthy channels < M required
     * "Healthy" means not FAIL_DANGER_UNDETECTED (the channel can still trip)
     */
    int n_healthy = vs->n_channels_ok +
                    vs->n_channels_fail_safe +
                    vs->n_channels_fail_danger_detected;

    /* If not enough healthy channels to meet voting quorum, must trip */
    if (n_healthy < vs->config.m_required) {
        vs->trip_condition_met = 1;
        return 1;
    }

    vs->trip_condition_met = 0;
    return 0;
}

void voting_set_channel_state(iec61508_voting_status_t *vs,
                              int channel_index,
                              iec61508_channel_state_t state)
{
    if (!vs || !vs->channel_states) return;
    if (channel_index < 0 || channel_index >= vs->config.n_channels) return;

    iec61508_channel_state_t old_state = vs->channel_states[channel_index];

    /* Decrement old state counter */
    switch (old_state) {
        case CHANNEL_OK:                    vs->n_channels_ok--; break;
        case CHANNEL_FAIL_SAFE:             vs->n_channels_fail_safe--; break;
        case CHANNEL_FAIL_DANGER_DETECTED:  vs->n_channels_fail_danger_detected--; break;
        case CHANNEL_FAIL_DANGER_UNDETECTED: vs->n_channels_fail_danger_undetected--; break;
    }

    /* Set new state and increment counter */
    vs->channel_states[channel_index] = state;
    switch (state) {
        case CHANNEL_OK:                    vs->n_channels_ok++; break;
        case CHANNEL_FAIL_SAFE:             vs->n_channels_fail_safe++; break;
        case CHANNEL_FAIL_DANGER_DETECTED:  vs->n_channels_fail_danger_detected++; break;
        case CHANNEL_FAIL_DANGER_UNDETECTED: vs->n_channels_fail_danger_undetected++; break;
    }

    /* Re-evaluate trip condition */
    voting_evaluate(vs);
}

int voting_remaining_fault_tolerance(const iec61508_voting_status_t *vs)
{
    if (!vs) return -1;

    int remaining = vs->config.hft - vs->n_channels_fail_danger_undetected;
    return (remaining < 0) ? 0 : remaining;
}

int voting_is_degraded(const iec61508_voting_status_t *vs)
{
    if (!vs) return 0;
    return (vs->n_channels_ok < vs->config.n_channels) ? 1 : 0;
}

double voting_availability(const iec61508_voting_status_t *vs)
{
    if (!vs || vs->config.n_channels <= 0) return 0.0;
    return (double)vs->n_channels_ok / (double)vs->config.n_channels;
}