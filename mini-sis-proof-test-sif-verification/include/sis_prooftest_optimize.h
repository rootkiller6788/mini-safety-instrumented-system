/*
 * sis_prooftest_optimize.h ? Proof Test Interval Optimization
 * Reference: IEC 61508-6:2010 Annex B, OLF 070:2004, ISA-TR84.00.02-2015
 *
 * Optimizing proof test intervals involves balancing:
 *   - Safety: more frequent tests ? lower PFD_avg
 *   - Economics: each test costs money (labor, downtime, parts)
 *   - Operations: testing may require partial/total shutdown
 *
 * Key methods:
 *   1. Economic optimization (cost-benefit analysis)
 *   2. Staggered scheduling (maintain redundancy during tests)
 *   3. Risk-based optimization (ALARP demonstration)
 *   4. Multi-SIF coordinated scheduling
 */
#ifndef SIS_PROOFTEST_OPTIMIZE_H
#define SIS_PROOFTEST_OPTIMIZE_H

#include "sis_prooftest_core.h"
#include "sis_sif_verify.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Economic cost model for proof testing */
typedef struct {
    double cost_per_test_usd;
    double downtime_cost_per_hour;
    double test_duration_h;
    double cost_per_dangerous_failure;
    double cost_per_spurious_trip;
    double annual_discount_rate;
    int    years_lifetime;
} sis_pt_cost_model_t;

/* Optimization result */
typedef struct {
    double optimal_ti_h;
    double pfd_at_optimal;
    double pfh_at_optimal;
    double annual_cost_usd;
    double annual_risk_usd;
    double npv_safety_benefit;
    int    violates_constraint;
    double max_allowed_ti_h;
    double min_practical_ti_h;
} sis_pt_optimize_result_t;

/* Staggered test schedule */
typedef struct {
    int     n_channels;
    int     n_groups;
    double  base_ti_h;
    double  staggered_offset_h[4];
    int     channel_assignment[4];
    double  overlap_time_h;
} sis_pt_staggered_t;

/* Multi-SIF coordination */
typedef struct {
    char    group_name[64];
    int     n_sifs;
    char    sif_tags[8][64];
    double  coordinated_ti_h;
    double  window_start_h;
    double  window_duration_h;
    double  total_downtime_h;
} sis_pt_coordinated_t;

/* API */
void   pt_optimize_economic(const sis_pt_cost_model_t *cost,
                              double lambda_du, double demand_rate,
                              sis_voting_arch_t arch, double beta,
                              sis_sil_level_t sil_target,
                              sis_pt_optimize_result_t *result);
void   pt_optimize_risk_based(double lambda_du, double tolerable_risk,
                               double baseline_risk, double demand_rate,
                               sis_pt_optimize_result_t *result);
void   pt_optimize_alarp(double lambda_du, double pfd_target,
                          double cost_per_test, double cost_per_fatality,
                          double potential_lives_saved,
                          sis_pt_optimize_result_t *result);
void   pt_staggered_init(sis_pt_staggered_t *st, int n_channels,
                          double base_ti_h);
double pt_staggered_channel_offset(const sis_pt_staggered_t *st,
                                    int channel_id);
int    pt_staggered_validate(const sis_pt_staggered_t *st);
void   pt_coordinated_init(sis_pt_coordinated_t *coord,
                            const char *group_name, int n_sifs);
void   pt_coordinated_add_sif(sis_pt_coordinated_t *coord,
                               const char *sif_tag);
double pt_coordinated_optimal_window(const sis_pt_coordinated_t *coord,
                                      double *total_downtime_out);
double pt_npv_safety_benefit(double annual_benefit,
                               double discount_rate, int years);
double pt_annual_cost_total(const sis_pt_cost_model_t *cost,
                              double ti_h, double lambda_du,
                              double demand_rate, sis_voting_arch_t arch,
                              double beta);
int    pt_validate_cost_model(const sis_pt_cost_model_t *cost);
void   pt_optimize_result_init(sis_pt_optimize_result_t *result);
void   pt_cost_model_init(sis_pt_cost_model_t *cost);

#ifdef __cplusplus
}
#endif

#endif /* SIS_PROOFTEST_OPTIMIZE_H */
