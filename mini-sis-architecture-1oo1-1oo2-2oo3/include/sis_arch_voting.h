/**
 * sis_arch_voting.h — MooN Voting Architecture Definitions
 *
 * Domain: Safety Instrumented System (SIS) Architecture
 * Reference: IEC 61508-6:2010 Annex B — "Example of estimating PFDavg"
 *             IEC 61511-1:2016 — "Framework, definitions, system,
 *                                hardware and application programming"
 *
 * Knowledge Coverage:
 *   L1: MooN voting topology definitions (1oo1, 1oo2, 2oo2, 2oo3, 2oo4, 3oo4)
 *   L1: Hardware Fault Tolerance (HFT), Safe Failure Fraction (SFF)
 *   L2: Voting logic decision algorithms
 *   L3: C struct representations for MooN architectures
 *
 * Course Alignment:
 *   MIT 6.302 — Redundancy in feedback systems
 *   Stanford ENGR205 — Safety loops and voting
 *   CMU 24-677 — Fault-tolerant systems
 *   ISA/IEC 61508/61511 — SIS architecture design
 */

#ifndef SIS_ARCH_VOTING_H
#define SIS_ARCH_VOTING_H

#include <stdint.h>
#include <stdbool.h>

/*===========================================================================
 * L1: Core Definitions — MooN Voting Architectures
 *===========================================================================*/

/**
 * Voting topology: M-out-of-N (MooN) architecture.
 *
 * M = number of channels that must vote for trip
 * N = total number of parallel channels
 *
 * Key properties:
 *   - Configurable voting threshold M
 *   - Total redundancy N
 *   - Solenoid/relay output logic
 *   - De-energize-to-trip (DETT) or Energize-to-trip (ETT)
 */
typedef struct {
    int M;
    int N;
    const char *name;
    const char *codename;
    int HFT;
    bool allows_spurious_trip_on_single_failure;
    bool allows_safe_online_repair;
} VotingTopology;

/* Pre-defined voting topologies per IEC 61508-6 */
extern const VotingTopology VOTING_1oo1;
extern const VotingTopology VOTING_1oo2;
extern const VotingTopology VOTING_2oo2;
extern const VotingTopology VOTING_2oo3;
extern const VotingTopology VOTING_2oo4;
extern const VotingTopology VOTING_3oo4;

/*===========================================================================
 * L2: Channel State & Voting Logic
 *===========================================================================*/

typedef enum {
    CHANNEL_HEALTHY   = 0,
    CHANNEL_DANGEROUS_UNDETECTED = 1,
    CHANNEL_DANGEROUS_DETECTED   = 2,
    CHANNEL_SAFE_FAILURE = 3,
    CHANNEL_UNKNOWN      = 4
} ChannelState;

typedef enum {
    VOTE_NO_TRIP       = 0,
    VOTE_TRIP          = 1,
    VOTE_CANNOT_DECIDE = 2,
    VOTE_FAULT         = 3
} VoteDecision;

typedef struct {
    int channel_id;
    ChannelState state;
    bool process_demand;
    double failure_rate;
    double diagnostic_coverage;
    double mtbf_hours;
    double last_proof_test;
} VotingChannel;

typedef struct {
    const VotingTopology *topology;
    int num_channels;
    VotingChannel *channels;
    double beta_factor;
    double proof_test_interval;
    double mttr_hours;
    double mission_time;
} VotingGroup;

/*===========================================================================
 * L1: SIL Level Definitions per IEC 61508
 *
 * SIL  PFDavg (low)         PFH (high/cont)      RRF
 *  4   [1e-5, 1e-4)         [1e-9, 1e-8)       10^4+
 *  3   [1e-4, 1e-3)         [1e-8, 1e-7)       10^3+
 *  2   [1e-3, 1e-2)         [1e-7, 1e-6)       10^2+
 *  1   [1e-2, 1e-1)         [1e-6, 1e-5)       10^1+
 *===========================================================================*/

typedef enum {
    SIL_0 = 0,
    SIL_1 = 1,
    SIL_2 = 2,
    SIL_3 = 3,
    SIL_4 = 4
} SIL_Level;

static inline double sil_to_rrf_min(SIL_Level sil) {
    static const double rrf_min[] = {1.0, 10.0, 100.0, 1000.0, 10000.0};
    return rrf_min[(int)sil];
}

static inline double sil_to_pfdavg_max(SIL_Level sil) {
    if (sil == SIL_0) return 1.0;
    return 1.0 / sil_to_rrf_min(sil);
}

static inline double sil_to_pfh_max(SIL_Level sil) {
    static const double pfh_max[] = {1.0, 1e-5, 1e-6, 1e-7, 1e-8};
    return pfh_max[(int)sil];
}

/*===========================================================================
 * L2: Voting Logic Functions
 *===========================================================================*/

VoteDecision voting_execute(const bool demands[], int n_channels, int m_threshold);

VoteDecision voting_execute_with_diagnostics(VotingGroup *group, const bool demands[]);

bool voting_is_operable(const VotingGroup *group);

void voting_count_states(const VotingGroup *group,
                         int *dangerous_u, int *dangerous_d,
                         int *safe, int *healthy);

/*===========================================================================
 * L1: HFT & SFF
 *===========================================================================*/

int voting_compute_hft(int n_channels, int m_votes);

double voting_compute_sff(double lambda_s, double lambda_dd, double lambda_du);

SIL_Level voting_max_sil_for_hft_sff(int hft, double sff);

int voting_min_hft_for_sil(SIL_Level target_sil, double sff);

double voting_compute_dc(double lambda_dd, double lambda_du);

/*===========================================================================
 * L8: Voting Architecture Enumeration & Analysis
 *===========================================================================*/

int voting_enumerate_topologies(int n_channels,
                                const VotingTopology **topologies_out,
                                int max_out);

const VotingTopology *voting_topology_by_name(const char *codename);

int voting_fail_to_trip_tolerance(const VotingTopology *topology);

int voting_spurious_trip_tolerance(const VotingTopology *topology);

#endif /* SIS_ARCH_VOTING_H */
