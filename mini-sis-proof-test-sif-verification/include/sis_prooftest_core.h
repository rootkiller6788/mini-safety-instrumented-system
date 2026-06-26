/*
 * sis_prooftest_core.h ? Proof Test Core Definitions
 * Reference: IEC 61508-6:2010 Annex B.3, IEC 61511-1:2016 Clause 11.8
 *
 * A proof test is a periodic test performed to detect dangerous failures
 * in a Safety Instrumented System (SIS) that would otherwise remain
 * undetected until a demand occurs. Proof tests restore the SIF's
 * integrity by revealing hidden dangerous failures.
 *
 * Key concepts:
 * - Proof Test Interval (TI): time between consecutive proof tests [hours]
 * - Proof Test Coverage (PTC): fraction of dangerous failures detected [0-1]
 * - Partial Stroke Testing (PST): partial movement of final elements
 * - Staggered Testing: offset testing of redundant channels
 *
 * The PFD_avg formula with proof tests:
 *   PFD_avg = lambda_du * TI / 2   (1oo1, perfect test)
 *
 * With imperfect proof test coverage:
 *   PFD_avg_eff = PTC * lambda_du * TI/2 + (1-PTC) * lambda_du * T_life/2
 */
#ifndef SIS_PROOFTEST_CORE_H
#define SIS_PROOFTEST_CORE_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Proof Test Types */
typedef enum {
    PROOFTEST_FULL            = 0,
    PROOFTEST_PARTIAL_STROKE  = 1,
    PROOFTEST_VISUAL          = 2,
    PROOFTEST_DIAGNOSTIC      = 3,
    PROOFTEST_FUNCTIONAL      = 4,
    PROOFTEST_END_TO_END      = 5
} sis_prooftest_type_t;

/* Proof Test Interval Strategy */
typedef enum {
    PT_STRATEGY_FIXED         = 0,
    PT_STRATEGY_OPERATING_HRS = 1,
    PT_STRATEGY_CONDITION     = 2,
    PT_STRATEGY_STAGGERED     = 3,
    PT_STRATEGY_ECONOMIC_OPT  = 4
} sis_prooftest_strategy_t;

/* Proof Test Result Codes */
typedef enum {
    PT_RESULT_PASS             = 0,
    PT_RESULT_FAIL_DETECTED    = 1,
    PT_RESULT_DEGRADED         = 2,
    PT_RESULT_FAIL_UNSAFE      = 3,
    PT_RESULT_INCONCLUSIVE     = 4,
    PT_RESULT_BYPASS_ACTIVE    = 5
} sis_prooftest_result_t;

/* SIF Verification Status */
typedef enum {
    SIF_VERIFY_PASS            = 0,
    SIF_VERIFY_FAIL_PFD        = 1,
    SIF_VERIFY_FAIL_PFH        = 2,
    SIF_VERIFY_FAIL_ARCH       = 3,
    SIF_VERIFY_FAIL_SYS_CAP    = 4,
    SIF_VERIFY_FAIL_SECURITY   = 5,
    SIF_VERIFY_FAIL_PTC        = 6,
    SIF_VERIFY_FAIL_INDEP      = 7
} sis_verify_status_t;

/* SIL Level Definition */
typedef enum {
    SIL_NONE = 0,
    SIL_1    = 1,
    SIL_2    = 2,
    SIL_3    = 3,
    SIL_4    = 4
} sis_sil_level_t;

/* Demand Mode */
typedef enum {
    DEMAND_LOW        = 0,
    DEMAND_HIGH       = 1,
    DEMAND_CONTINUOUS = 2
} sis_demand_mode_t;

/* Subsystem Type */
typedef enum {
    SUBSYS_SENSOR        = 1,
    SUBSYS_LOGIC_SOLVER  = 2,
    SUBSYS_FINAL_ELEMENT = 3
} sis_subsystem_type_t;

/* Architectural Type */
typedef enum {
    ARCH_TYPE_A = 0,
    ARCH_TYPE_B = 1
} sis_arch_type_t;

/* Voting Architecture */
typedef enum {
    VOTE_1OO1 = 0,
    VOTE_1OO2 = 1,
    VOTE_2OO2 = 2,
    VOTE_2OO3 = 3,
    VOTE_1OO3 = 4,
    VOTE_2OO4 = 5
} sis_voting_arch_t;

/* Proof Test Record */
typedef struct {
    char                   record_id[32];
    char                   sif_tag[64];
    double                 test_date_h;
    double                 test_duration_h;
    sis_prooftest_type_t   test_type;
    double                 coverage_achieved;
    int                    failures_detected;
    double                 repair_time_h;
    sis_prooftest_result_t result;
    double                 pfd_before;
    double                 pfd_after;
    char                   technician_id[32];
    char                   notes[256];
} sis_prooftest_record_t;

/* Proof Test Schedule */
typedef struct {
    char                   sif_tag[64];
    sis_prooftest_type_t   next_test_type;
    double                 base_interval_h;
    double                 last_test_date_h;
    double                 next_test_due_h;
    double                 operating_hours_since;
    double                 utilization_factor;
    sis_prooftest_strategy_t strategy;
    int                    n_channels;
    int                    channel_id;
    int                    overdue;
} sis_prooftest_schedule_t;

/* Proof Test Coverage Model */
typedef struct {
    double    ptc_sensor;
    double    ptc_logic_solver;
    double    ptc_final_element;
    double    ptc_overall;
    double    pst_dc;
    double    pst_interval_h;
    double    degradation_rate;
    double    time_since_proof;
} sis_prooftest_coverage_t;

/* API */
double prooftest_calc_pfd_1oo1(double lambda_du, double ti_h);
double prooftest_calc_pfd_1oo2(double lambda_du, double ti_h, double beta);
double prooftest_calc_pfd_2oo3(double lambda_du, double ti_h, double beta);
double prooftest_calc_pfd_1oo3(double lambda_du, double ti_h, double beta);
double prooftest_calc_pfd_2oo2(double lambda_du, double ti_h, double beta);
double prooftest_calc_pfd_2oo4(double lambda_du, double ti_h, double beta);
double prooftest_calc_pfd(sis_voting_arch_t arch, double lambda_du,
                          double ti_h, double beta);
double prooftest_interval_from_pfd(double lambda_du, double pfd_target,
                                    sis_voting_arch_t arch, double beta);
void   prooftest_record_init(sis_prooftest_record_t *rec, const char *sif_tag);
void   prooftest_schedule_init(sis_prooftest_schedule_t *sched,
                                const char *sif_tag, double interval_h);
void   prooftest_schedule_update(sis_prooftest_schedule_t *sched,
                                  double test_date_h, double test_duration_h);
int    prooftest_is_overdue(const sis_prooftest_schedule_t *sched,
                             double current_time_h);
double prooftest_calc_coverage_effective(double pfd_base, double ptc,
                                          double lambda_du, double lifetime_h);
double prooftest_coverage_degradation(double ptc_initial,
                                       double degradation_rate,
                                       double time_since_proof_h);
double prooftest_calc_stagger_offset(double base_ti_h, int n_channels,
                                      int channel_id);
double prooftest_calc_pfh(double lambda_du, double lambda_dd,
                           double mttr_h, sis_voting_arch_t arch);
sis_sil_level_t prooftest_sil_from_pfd(double pfd_avg);
sis_sil_level_t prooftest_sil_from_pfh(double pfh);
int    prooftest_validate_pfd(sis_sil_level_t sil, double pfd_avg);
int    prooftest_validate_pfh(sis_sil_level_t sil, double pfh);
double prooftest_calc_str(double lambda_s, double mttr_h,
                           sis_voting_arch_t arch);
double prooftest_single_test_cost(double labor_rate_per_h,
                                   double test_duration_h,
                                   double downtime_cost_per_h,
                                   double parts_cost);
double prooftest_pfd_to_rrf(double pfd_avg);
double prooftest_rrf_to_pfd(double rrf);
void   prooftest_coverage_init(sis_prooftest_coverage_t *cov);
double prooftest_coverage_overall(const sis_prooftest_coverage_t *cov);

#ifdef __cplusplus
}
#endif

#endif /* SIS_PROOFTEST_CORE_H */
