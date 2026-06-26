/*
 * fgs_system.h ? Complete FGS System Integration and Performance Evaluation
 * Reference: ISA TR 84.00.07:2018 (entire document)
 *            NFPA 72:2022 Chapter 24 (Emergency Communications Systems)
 *            IEC 61511:2016 (SIS for Process Industry)
 *
 * A Fire and Gas System (FGS) is a complete safety system comprising:
 *   1. Detectors (flame, heat, smoke, gas, manual call points)
 *   2. Logic Solver (FGS controller / safety PLC)
 *   3. Final Elements (alarms, suppression, ventilation, ESD)
 *   4. Support Systems (power, communications, software)
 *
 * This module integrates all FGS subsystems and evaluates overall
 * system performance: SIL achievement, coverage, response time,
 * and lifecycle management.
 */

#ifndef FGS_SYSTEM_H
#define FGS_SYSTEM_H

#include "fgs_detector.h"
#include "fgs_voting.h"
#include "fgs_alarm.h"
#include "fgs_suppression.h"
#include "fgs_cause_effect.h"
#include "fgs_coverage.h"
#include "fgs_dispersion.h"
#include "fgs_response.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ?? FGS Architecture Type ?????????????????????????????????????????????????? */
typedef enum {
    FGS_ARCH_CONVENTIONAL   = 0,  /* Hardwired, relay-based */
    FGS_ARCH_ADDRESSABLE    = 1,  /* Digital addressable loop */
    FGS_ARCH_PLC_BASED      = 2,  /* FGS integrated in safety PLC */
    FGS_ARCH_HYBRID         = 3,  /* Mix of addressable + PLC */
    FGS_ARCH_DISTRIBUTED    = 4   /* Distributed FGS with remote I/O */
} fgs_architecture_t;

/* ?? FGS Performance Metrics ??????????????????????????????????????????????? */
typedef struct {
    double      sil_achieved;             /* Achieved SIL level as float */
    double      pfd_avg_total;            /* Total system PFD_avg */
    double      rrf_total;                /* Total Risk Reduction Factor */
    double      spurious_trip_rate;       /* Nuisance trips per year */
    double      mean_coverage;            /* Average detection coverage [0-1] */
    double      worst_coverage;           /* Minimum coverage anywhere [0-1] */
    double      response_time_total;      /* End-to-end response time [s] */
    double      availability;             /* System availability [0-1] */
    int         sil_compliant;            /* 1 if achieved SIL ? target */
    int         coverage_compliant;       /* 1 if coverage meets NFPA 72 */
    int         response_time_compliant;   /* 1 if T < PST */
} fgs_performance_t;

/* ?? FGS System Core Structure ?????????????????????????????????????????????? */
typedef struct {
    char        system_name[64];
    fgs_architecture_t architecture;
    int         sil_target;               /* Target SIL level (1-4) */

    /* Subsystems */
    int         n_detectors;
    fgs_detector_t *detectors;
    int         n_zones;
    fgs_voting_zone_t *zones;
    int         n_suppression;
    fgs_suppression_t *suppression_systems;
    fgs_cause_effect_matrix_t ce_matrix;

    /* Performance */
    fgs_performance_t performance;

    /* Lifecycle */
    int         lifecycle_phase;          /* Concept, Design, Commission, Operate */
    double      commissioning_date;       /* Date commissioned */
    double      last_proof_test;          /* Last full proof test date */
    double      proof_test_interval;      /* Required proof test interval [h] */
    int         modifications_count;      /* Number of MOC since commissioning */

    /* Operational */
    double      uptime;                   /* Cumulative hours of operation */
    double      n_genuine_detections;     /* Count of real events detected */
    double      n_nuisance_activations;   /* Count of false activations */
    int         in_bypass;                /* System partially bypassed */
    int         bypassed_detectors[64];
    int         n_bypassed;
} fgs_system_t;

/* ??? System API ???????????????????????????????????????????????????????????? */

/**
 * fgs_system_init ? Initialize a complete FGS system.
 * Allocates and initializes all subsystems with safe defaults.
 * Complexity: O(1). The caller is responsible for subsequent allocations
 * (detectors, zones, suppression) and cleanup via fgs_system_free().
 *
 * @param sys        FGS system structure (caller-allocated)
 * @param name       System name/tag
 * @param arch       System architecture type
 * @param sil_target Target SIL level (1-4)
 * @param n_detectors Maximum number of detectors
 * @param n_zones    Maximum number of voting zones
 * @param n_supp     Maximum number of suppression systems
 */
void fgs_system_init(fgs_system_t *sys, const char *name,
                      fgs_architecture_t arch, int sil_target,
                      int n_detectors, int n_zones, int n_supp);

/**
 * fgs_system_free ? Release all memory allocated by fgs_system_init.
 * Complexity: O(1).
 */
void fgs_system_free(fgs_system_t *sys);

/**
 * fgs_system_add_detector ? Add a pre-configured detector to the system.
 * Complexity: O(1).
 *
 * @param sys       FGS system
 * @param det       Detector to add (copied into system)
 * @return          Detector index, or -1 if system full
 */
int fgs_system_add_detector(fgs_system_t *sys, const fgs_detector_t *det);

/**
 * fgs_system_add_zone ? Add a pre-configured voting zone to the system.
 * Complexity: O(1).
 */
int fgs_system_add_zone(fgs_system_t *sys, const fgs_voting_zone_t *zone);

/**
 * fgs_system_add_suppression ? Add a suppression system.
 * Complexity: O(1).
 */
int fgs_system_add_suppression(fgs_system_t *sys,
                                const fgs_suppression_t *supp);

/**
 * fgs_system_evaluate_performance ? Evaluate overall FGS system performance.
 * Computes:
 *   1. SIL achievement (total PFD_avg)
 *   2. Coverage adequacy per NFPA 72
 *   3. Response time vs. process safety time
 *   4. Spurious trip rate
 * Complexity: O(N_detectors + N_zones + N_supp).
 *
 * @param sys           FGS system
 * @param pst           Process safety time [s]
 * @param cov_grid      Coverage grid (for coverage evaluation)
 * @param det_model     Detection probability model
 * @param lambda_du_per  Per-detector DU failure rate [h??]
 * @param beta_ccf       CCF factor for voting
 */
void fgs_system_evaluate_performance(fgs_system_t *sys, double pst,
                                      const fgs_coverage_grid_t *cov_grid,
                                      const fgs_detection_model_t *det_model,
                                      double lambda_du_per, double beta_ccf);

/**
 * fgs_system_verify_sil ? SIL verification for complete FGS.
 * Ensures that PFD_avg_total < SIL upper bound AND
 * Architectural constraints satisfied AND
 * Systematic capability sufficient.
 * Complexity: O(1) (uses pre-computed performance).
 *
 * @param sys   FGS system with evaluate_performance already called
 * @return      1 if SIL target met
 */
int fgs_system_verify_sil(const fgs_system_t *sys);

/**
 * fgs_system_proof_test_coverage ? Calculate proof test coverage
 * effectiveness: what fraction of DU failures are revealed by the test?
 * Typical FGS proof test covers 70-95% depending on test thoroughness.
 * Complexity: O(N_detectors).
 *
 * @param sys   FGS system
 * @return      Proof test coverage factor [0-1]
 */
double fgs_system_proof_test_coverage(const fgs_system_t *sys);

/**
 * fgs_system_spurious_trip_rate ? Calculate overall spurious trip rate.
 * Accounts for detector false alarms, voting logic, and manual call points.
 * Complexity: O(N_detectors).
 *
 * @param sys               FGS system
 * @param det_fa_rate_per_yr Per-detector false alarm rate [yr??]
 * @return                  System spurious trip rate [yr??]
 */
double fgs_system_spurious_trip_rate(const fgs_system_t *sys,
                                       double det_fa_rate_per_yr);

/**
 * fgs_system_optimize_proof_test ? Optimize proof test interval to minimize
 * total cost: proof test cost + risk cost from PFD.
 * Total cost = N_tests/interval * cost_per_test + PFD_avg * cost_of_failure
 * Finds interval that minimizes total cost.
 * Complexity: O(log(T_max / T_min)) using golden section search.
 *
 * @param sys               FGS system
 * @param cost_per_test     Cost of one full proof test [$]
 * @param cost_of_failure   Cost of failure on demand [$]
 * @param min_interval      Minimum allowed interval [h]
 * @param max_interval      Maximum allowed interval [h]
 * @return                  Optimal proof test interval [h]
 */
double fgs_system_optimize_proof_test(const fgs_system_t *sys,
                                        double cost_per_test,
                                        double cost_of_failure,
                                        double min_interval,
                                        double max_interval);

/**
 * fgs_system_bypass_impact ? Calculate impact of bypassing detectors on
 * system SIL and coverage.
 * Complexity: O(N_detectors).
 *
 * @param sys               FGS system
 * @param bypass_ids         Array of detector IDs to bypass
 * @param n_bypass           Number to bypass
 * @param new_pfd_out        Output: new total PFD_avg with bypass
 * @param new_sil_out        Output: new achievable SIL
 */
void fgs_system_bypass_impact(const fgs_system_t *sys,
                               const int *bypass_ids, int n_bypass,
                               double *new_pfd_out, double *new_sil_out);

/**
 * fgs_system_generate_report ? Generate a comprehensive FGS performance report.
 * Complexity: O(N_detectors + N_zones + N_supp).
 *
 * @param sys       FGS system
 * @param buffer    Output buffer (caller-allocated)
 * @param buf_size  Buffer size [bytes]
 * @return          Characters written (excluding null terminator)
 */
int fgs_system_generate_report(const fgs_system_t *sys,
                                char *buffer, int buf_size);

#ifdef __cplusplus
}
#endif

#endif /* FGS_SYSTEM_H */
