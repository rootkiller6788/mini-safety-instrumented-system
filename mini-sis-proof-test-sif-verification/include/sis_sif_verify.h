/*
 * sis_sif_verify.h ? SIF Verification Engine
 * Reference: IEC 61511-1:2016 Clause 11.9, IEC 61508-4:2010 Clause 3.5
 *
 * SIF Verification is the confirmation by examination and provision of
 * objective evidence that the Safety Instrumented Function meets the
 * requirements specified in the Safety Requirements Specification (SRS).
 *
 * Verification scope per IEC 61511:
 *   - PFD_avg / PFH meets target SIL
 *   - Architectural constraints (HFT) satisfied
 *   - Systematic capability >= target SIL
 *   - Independence between SIS and BPCS maintained
 *   - Proof test interval and coverage sufficient
 *   - Response time <= process safety time
 *   - Spurious trip rate acceptable
 */
#ifndef SIS_SIF_VERIFY_H
#define SIS_SIF_VERIFY_H

#include "sis_prooftest_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/* SIF Verification Configuration */
typedef struct {
    char            sif_tag[64];
    char            sif_description[256];
    sis_sil_level_t target_sil;
    sis_demand_mode_t demand_mode;
    double          demand_rate_per_year;
    double          mission_time_h;
    double          process_safety_time_s;
    double          max_response_time_s;
    double          max_spurious_trip_rate;
    int             requires_independent_bpcs;
    int             requires_manual_reset;
} sis_verify_config_t;

/* Subsystem Failure Data */
typedef struct {
    sis_subsystem_type_t type;
    sis_arch_type_t      arch_type;
    sis_voting_arch_t    voting;
    double               lambda_du;
    double               lambda_dd;
    double               lambda_s;
    double               beta;
    double               dc;
    double               sff;
    double               mttr_h;
    double               proof_test_interval_h;
    double               ptc;
    int                  systematic_capability;
} sis_verify_subsystem_t;

/* SIF Verification Result */
typedef struct {
    sis_verify_status_t  overall_status;
    double               pfd_avg_computed;
    double               pfh_computed;
    double               rrf_computed;
    sis_sil_level_t      achieved_sil;
    int                  pfd_criterion_pass;
    int                  pfh_criterion_pass;
    int                  arch_criterion_pass;
    int                  syscap_criterion_pass;
    int                  response_time_pass;
    int                  independence_pass;
    int                  ptc_sufficient;
    int                  spurious_rate_pass;
    char                 failure_reason[256];
    double               safety_margin_pfd;
    double               safety_margin_pfh;
    int                  n_criteria_total;
    int                  n_criteria_pass;
} sis_verify_result_t;

/* SIF Verification API */
void   verify_config_init(sis_verify_config_t *cfg, const char *tag,
                           sis_sil_level_t target_sil);
void   verify_subsystem_init(sis_verify_subsystem_t *sub,
                              sis_subsystem_type_t type);
void   verify_subsystem_set_failure( sis_verify_subsystem_t *sub,
                                     double lambda_du, double lambda_dd,
                                     double lambda_s, double beta);
void   verify_subsystem_set_testing(sis_verify_subsystem_t *sub,
                                     double ti_h, double ptc,
                                     int systematic_capability);
int    verify_sif_execute(const sis_verify_config_t *cfg,
                           const sis_verify_subsystem_t sensor[3],
                           const sis_verify_subsystem_t *logic,
                           const sis_verify_subsystem_t final_element[3],
                           sis_verify_result_t *result);
double verify_pfd_subsystem(const sis_verify_subsystem_t *sub);
double verify_pfd_total(const sis_verify_subsystem_t *sensor,
                         const sis_verify_subsystem_t *logic,
                         const sis_verify_subsystem_t *final_element);
double verify_pfh_subsystem(const sis_verify_subsystem_t *sub);
int    verify_arch_constraint(const sis_verify_subsystem_t *sub,
                               sis_sil_level_t target_sil);
double verify_safety_margin(double computed, double target_max);
int    verify_response_time(double max_response_s, double process_safety_s);
int    verify_spurious_trip_rate(double str, double max_allowed);
void   verify_result_init(sis_verify_result_t *result);
const char* verify_status_string(sis_verify_status_t status);
double verify_pfd_upper_bound(sis_sil_level_t sil);
double verify_pfh_upper_bound(sis_sil_level_t sil);
double verify_rrf_lower_bound(sis_sil_level_t sil);
int    verify_spurious_trip_acceptable(sis_voting_arch_t arch,
                                        double lambda_s, double mttr_h,
                                        double max_str);
void   verify_recommend_voting(sis_sil_level_t target_sil,
                                double lambda_du, double beta,
                                double sff, sis_arch_type_t arch_type,
                                sis_voting_arch_t *recommended_arch,
                                double *estimated_pfd);

#ifdef __cplusplus
}
#endif

#endif /* SIS_SIF_VERIFY_H */
