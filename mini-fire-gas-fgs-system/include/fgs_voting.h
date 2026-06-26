/*
 * fgs_voting.h ? FGS-Specific Voting Logic and Architecture
 * Reference: ISA TR 84.00.07:2018 Annex F (FGS Voting)
 *            NFPA 72:2022 Chapter 17 Initiating Devices
 *
 * FGS voting differs from general SIS voting because fire and gas
 * events have spatial extent. Key concepts:
 *
 *   1. Geographic voting: detectors in same zone vote together
 *   2. Coincidence voting: time-window constraint (must trigger within T)
 *   3. Multi-criteria voting: flame+heat+smoke confirming same event
 *   4. Cluster voting: any N-out-of-K adjacent detectors
 *
 * FGS voting goals:
 *   - Meet SIL target for safety availability
 *   - Minimize spurious trips (false alarms trigger business interruption)
 *   - Maintain geographic coverage (blind spots degrade voting effectiveness)
 */

#ifndef FGS_VOTING_H
#define FGS_VOTING_H

#include "fgs_detector.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ?? FGS Voting Architecture ?????????????????????????????????????????????? */
typedef enum {
    VOTE_FGS_1oo1       = 0,  /* Single detector per zone (rare) */
    VOTE_FGS_1oo2       = 1,  /* Dual, either triggers */
    VOTE_FGS_2oo2       = 2,  /* Dual, both required (spurious trip avoidance) */
    VOTE_FGS_2oo3       = 3,  /* Triple, best balance */
    VOTE_FGS_2ooN       = 4,  /* N detectors, 2 required (gas detector arrays) */
    VOTE_FGS_GEOGRAPHIC = 5,  /* Geographic: any M in adjacent area */
    VOTE_FGS_COINCIDENCE= 6,  /* Any N within time window (confirmed event) */
    VOTE_FGS_MULTI_CRITERIA = 7 /* Different types confirming same event */
} fgs_voting_architecture_t;

/* ?? Voting Zone ??????????????????????????????????????????????????????????? */
typedef struct {
    int           zone_id;
    char          zone_name[64];
    double        min_x, max_x;          /* Bounding box [m] */
    double        min_y, max_y;
    double        min_z, max_z;
    int           detector_indices[32];  /* max 32 detectors per zone */
    int           n_detectors;
    fgs_voting_architecture_t voting_arch;
    int           m_required;            /* M in MooN */
    double        coincidence_window;    /* Time window for coincidence [s] */
    double        voting_output;         /* 1.0 = trip, 0.0 = no trip */
    double        last_voting_time;      /* Timestamp of last voting evaluation */
    double        false_alarm_probability;
} fgs_voting_zone_t;

/* ?? FGS Voting Result ???????????????????????????????????????????????????? */
typedef struct {
    int           voting_triggered;       /* 1 if voting threshold met */
    int           n_detectors_in_alarm;   /* Count of detectors in alarm */
    int           n_detectors_available;  /* Count of healthy detectors */
    double        confidence;            /* Voting confidence [0-1] */
    double        time_to_trip;          /* Time from first alarm to trip [s] */
    double        nuisance_trip_probability; /* Calculated NT probability */
} fgs_voting_result_t;

/* ?? Multi-Criteria Voting Entry ??????????????????????????????????????????? */
typedef struct {
    int           detector_id;
    fgs_detector_type_t type;
    double        timestamp;             /* When alarm was raised [s] */
    double        reading;               /* Current reading */
    double        reliability_weight;    /* Detector reliability contribution */
} fgs_voting_entry_t;

/* ??? Voting Evaluation Engine ???????????????????????????????????????????? */

/**
 * voting_zone_init ? Initialize a FGS voting zone.
 * Complexity: O(1).
 *
 * @param zone      Zone to initialize (caller-allocated)
 * @param zone_id   Unique zone identifier
 * @param arch      Voting architecture for this zone
 * @param m_req     M required votes (2 for 2ooN, etc.)
 * @param window    Coincidence time window [s]
 */
void voting_zone_init(fgs_voting_zone_t *zone, int zone_id,
                       fgs_voting_architecture_t arch, int m_req,
                       double window);

/**
 * voting_zone_add_detector ? Register a detector in a voting zone.
 * Complexity: O(1). Zone limited to 32 detectors.
 *
 * @param zone          Voting zone
 * @param detector_idx  Index of detector in the system array
 * @return              1 on success, 0 if zone is full
 */
int voting_zone_add_detector(fgs_voting_zone_t *zone, int detector_idx);

/**
 * voting_evaluate_zone ? Evaluate voting logic for a zone.
 * Given current detector states, determine if trip condition is met.
 * Complexity: O(N) where N = detectors in zone.
 *
 * For FGS, this implements:
 *   - Standard MooN voting
 *   - Geographic proximity check for adjacent detectors
 *   - Coincidence time window filtering
 *
 * @param zone          Voting zone
 * @param detectors     Array of all detectors in the system
 * @param n_detectors   Total number of detectors
 * @param current_time  Current simulation time [s]
 * @param result_out    Voting result (caller-allocated)
 */
void voting_evaluate_zone(const fgs_voting_zone_t *zone,
                           const fgs_detector_t *detectors,
                           int n_detectors,
                           double current_time,
                           fgs_voting_result_t *result_out);

/**
 * voting_compute_false_alarm_prob ? Calculate false alarm (nuisance trip)
 * probability for a voting configuration.
 * Uses binomial model: P(FA) = ? C(n,k) * p^k * (1-p)^(n-k) for k ? m
 * Complexity: O(N).
 *
 * @param zone              Voting zone
 * @param detector_fa_rate  Per-detector false alarm rate [yr??]
 * @param mission_time      Mission time period [yr]
 * @return                  Probability of at least one false alarm
 */
double voting_compute_false_alarm_prob(const fgs_voting_zone_t *zone,
                                        double detector_fa_rate,
                                        double mission_time);

/**
 * voting_compute_safety_availability ? Calculate safety availability
 * (1-PFD) for a voting configuration.
 * Uses simplified IEC 61508-6 formulas adapted for FGS detector arrays.
 * Complexity: O(1).
 *
 * @param zone         Voting zone config
 * @param lambda_du    Per-detector dangerous undetected failure rate [h??]
 * @param beta         Common cause failure factor [0-1]
 * @param ti           Proof test interval [h]
 * @return             Safety availability [0-1]
 */
double voting_compute_safety_availability(const fgs_voting_zone_t *zone,
                                           double lambda_du, double beta,
                                           double ti);

/**
 * voting_optimize_configuration ? Find optimal MooN for given constraints.
 * Sweeps M from 1 to N, evaluating safety availability vs spurious trip rate.
 * Selects configuration that meets SIL target with minimum nuisance trips.
 * Complexity: O(N?).
 *
 * @param n_channels       Number of available channels
 * @param sil_target       Required SIL (1-4)
 * @param lambda_du        Per-channel DU failure rate [h??]
 * @param beta             CCF factor
 * @param ti               Proof test interval [h]
 * @param fa_rate          Per-channel false alarm rate [yr??]
 * @param best_m_out       Output: optimal M value
 * @param best_avail_out   Output: safety availability of optimal config
 * @return                 1 if feasible config found, 0 if SIL target impossible
 */
int voting_optimize_configuration(int n_channels, int sil_target,
                                    double lambda_du, double beta, double ti,
                                    double fa_rate,
                                    int *best_m_out, double *best_avail_out);

/**
 * voting_geographic_adjacency ? Check if two detectors are within voting
 * proximity of each other.
 * Uses the overlapping coverage cone check.
 * Complexity: O(1).
 *
 * @param d1, d2             Two detectors
 * @param adjacency_radius   Maximum distance for adjacency [m]
 * @return                   1 if adjacent, 0 if not
 */
int voting_geographic_adjacency(const fgs_detector_t *d1,
                                 const fgs_detector_t *d2,
                                 double adjacency_radius);

/**
 * voting_multi_criteria_confirm ? Multi-criteria confirmation: determine if
 * different detector types (flame+heat, gas+flame, etc.) confirm the same event.
 * Implements the multi-criteria fusion from ISA TR 84.00.07.
 * Complexity: O(K) where K = number of candidate entries.
 *
 * @param entries        Array of voting entries from different detectors
 * @param n_entries      Number of entries
 * @param time_window    Maximum time spread for confirmed event [s]
 * @param min_criteria   Minimum number of distinct criteria required
 * @return               1 if confirmed, 0 if not
 */
int voting_multi_criteria_confirm(const fgs_voting_entry_t *entries,
                                   int n_entries, double time_window,
                                   int min_criteria);

/**
 * voting_coverage_overlap ? Compute overlapping coverage between two detectors.
 * Returns the fraction of area ? (overlap ratio) for CCF estimation.
 * Complexity: O(1).
 *
 * @param d1, d2         Two detectors with coverage set
 * @return               Coverage overlap ratio [0-1]
 */
double voting_coverage_overlap(const fgs_detector_t *d1,
                                const fgs_detector_t *d2);

#ifdef __cplusplus
}
#endif

#endif /* FGS_VOTING_H */
