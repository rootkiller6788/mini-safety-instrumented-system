/*
 * iec61508_voting.h — Voting Architectures for Safety Instrumented Functions
 * Reference: IEC 61508-6:2010, Annex B
 *
 * Voting architectures determine how redundant channels are combined to
 * achieve both safety integrity and availability. The notation MooN means
 * "M out of N" channels must agree for the safety function to actuate.
 *
 * Common architectures:
 *   1oo1 — Single channel (no fault tolerance)
 *   1oo2 — Dual redundant, one out of two (fail-safe, high safety)
 *   2oo2 — Dual redundant, both required (high availability)
 *   2oo3 — Triple modular redundant, two out of three
 *   2oo4 — Quad redundant, two out of four
 *
 * Key metrics per architecture:
 *   - HFT (Hardware Fault Tolerance): N - M
 *   - Spurious Trip Rate
 *   - PFD_avg formulas (see iec61508_pfd.h)
 */

#ifndef IEC61508_VOTING_H
#define IEC61508_VOTING_H

#include "iec61508_sif.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── Voting Architecture Types ────────────────────────────────────────────── */
typedef enum {
    VOTE_1oo1 = 0,  /* 1 out of 1: single channel */
    VOTE_1oo2 = 1,  /* 1 out of 2: dual, fail-safe */
    VOTE_2oo2 = 2,  /* 2 out of 2: dual, high availability */
    VOTE_1oo3 = 3,  /* 1 out of 3: triple, fail-safe */
    VOTE_2oo3 = 4,  /* 2 out of 3: triple modular redundancy */
    VOTE_2oo4 = 5   /* 2 out of 4: quad */
} iec61508_voting_arch_t;

/* ── Voting Configuration ─────────────────────────────────────────────────── */
typedef struct {
    iec61508_voting_arch_t architecture;
    int                     n_channels;  /* Total number of channels */
    int                     m_required;  /* Channels required for trip */
    int                     hft;         /* Hardware Fault Tolerance = N - M */
    double                  beta;        /* Common cause beta factor */
    double                  beta_d;      /* Beta factor for detectable dangerous */
} iec61508_voting_config_t;

/* ── Channel State ───────────────────────────────────────────────────────── */
typedef enum {
    CHANNEL_OK       = 0,
    CHANNEL_FAIL_SAFE = 1,  /* Fail-safe: channel trips spuriously */
    CHANNEL_FAIL_DANGER_DETECTED   = 2,  /* Dangerous failure, detected by diagnostics */
    CHANNEL_FAIL_DANGER_UNDETECTED = 3   /* Dangerous failure, undetected */
} iec61508_channel_state_t;

/* ── Voting Status ────────────────────────────────────────────────────────── */
typedef struct {
    iec61508_voting_config_t config;
    iec61508_channel_state_t *channel_states; /* Array of N channel states */
    int    n_channels_ok;
    int    n_channels_fail_safe;
    int    n_channels_fail_danger_detected;
    int    n_channels_fail_danger_undetected;
    int    trip_condition_met;  /* 1 if ≥ M channels demanding trip */
} iec61508_voting_status_t;

/* ── API ──────────────────────────────────────────────────────────────────── */

/**
 * voting_config_init — Initialize a voting configuration.
 * Complexity: O(1).
 *
 * @param  arch  Voting architecture enum
 * @param  cfg   Output config (caller-allocated)
 */
void voting_config_init(iec61508_voting_arch_t arch, iec61508_voting_config_t *cfg);

/**
 * voting_hft — Compute Hardware Fault Tolerance for a voting architecture.
 *   HFT = N - M
 * Complexity: O(1).
 *
 * @param  cfg  Voting configuration
 * @return      HFT value
 */
int voting_hft(const iec61508_voting_config_t *cfg);

/**
 * voting_spurious_trip_factor — Compute spurious trip rate factor relative
 * to single channel safe failure rate.
 * 1oo2: 2× more spurious trips (either channel trips → SIS trips)
 * 2oo2: 1× (both must trip)
 * 2oo3: 1.5× (2 of 3 must trip)
 * Complexity: O(1).
 */
double voting_spurious_trip_factor(const iec61508_voting_config_t *cfg);

/**
 * voting_dangerous_failure_coverage — Fraction of dangerous failures that
 * the voting logic can tolerate while still providing protection.
 * Complexity: O(1).
 */
double voting_dangerous_failure_coverage(const iec61508_voting_config_t *cfg);

/**
 * voting_status_init — Initialize voting status structure.
 * Allocates channel state array.
 * Complexity: O(N).
 */
int voting_status_init(iec61508_voting_status_t *vs, const iec61508_voting_config_t *cfg);

/**
 * voting_status_free — Free channel state array.
 * Complexity: O(1).
 */
void voting_status_free(iec61508_voting_status_t *vs);

/**
 * voting_evaluate — Evaluate trip condition based on channel states.
 * Trip if ≥ M channels are in FAIL_DANGER_UNDETECTED state (demanding trip)
 * OR if required channels for safe state are met.
 * Complexity: O(N).
 *
 * @return 1 if trip condition met, 0 otherwise
 */
int voting_evaluate(iec61508_voting_status_t *vs);

/**
 * voting_set_channel_state — Set state of a single channel and recalculate statistics.
 * Complexity: O(1).
 */
void voting_set_channel_state(iec61508_voting_status_t *vs,
                              int channel_index,
                              iec61508_channel_state_t state);

/**
 * voting_remaining_fault_tolerance — How many more dangerous undetected
 * failures can be tolerated before losing safety function.
 *   = N - (dangerous_undetected_count + M - 1)
 *     simplified: remaining = HFT - dangerous_undetected_count
 * Complexity: O(1).
 */
int voting_remaining_fault_tolerance(const iec61508_voting_status_t *vs);

/**
 * voting_is_degraded — Check if voting architecture is degraded
 * (some channels in failed state but still functional).
 * Complexity: O(1).
 */
int voting_is_degraded(const iec61508_voting_status_t *vs);

/**
 * voting_availability — Fraction of channels currently operational.
 *   = n_channels_ok / N
 * Complexity: O(1).
 */
double voting_availability(const iec61508_voting_status_t *vs);

#ifdef __cplusplus
}
#endif

#endif /* IEC61508_VOTING_H */
