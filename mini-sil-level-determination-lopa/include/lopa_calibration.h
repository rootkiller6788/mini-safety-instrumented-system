/*
 * lopa_calibration.h ? LOPA Parameter Calibration & Sensitivity Analysis
 * Reference: CCPS LOPA Ch.9-10, IEC 61511-3 Annex F.6
 *
 * LOPA results are sensitive to parameter choices: IE frequency, IPL PFD
 * values, conditional modifier probabilities. This module provides:
 *
 *   1. Sensitivity analysis ? identify which parameters dominate the result
 *   2. Calibration ? adjust parameters against known tolerable risk criteria
 *   3. Uncertainty propagation ? Monte Carlo and interval methods
 *   4. Validation ? check LOPA against QRA benchmark results
 *
 * Key insight from CCPS: "A LOPA is only as good as its input data.
 * Sensitivity analysis is not optional ? it is essential for demonstrating
 * the robustness of the SIL determination."
 */

#ifndef LOPA_CALIBRATION_H
#define LOPA_CALIBRATION_H

#include "lopa_common.h"
#include "lopa_scenario.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ?? Sensitivity Parameter ???????????????????????????????????????????????????? */
typedef enum {
    SENS_IE_FREQUENCY     = 0,
    SENS_IPL_PFD          = 1,
    SENS_CONDITIONAL_MOD  = 2,
    SENS_TOLERABLE_FREQ   = 3,
    SENS_ENABLING_COND    = 4
} lopa_sens_param_t;

/* ?? Sensitivity Result ???????????????????????????????????????????????????????? */
typedef struct {
    lopa_sens_param_t param_type;
    int               param_index;
    char              param_name[LOPA_MAX_NAME_LEN];
    double            base_value;
    double            perturbed_value;
    double            base_mel;
    double            perturbed_mel;
    double            base_rrf;
    double            perturbed_rrf;
    double            rrf_sensitivity;
    int               sil_changed;
    lopa_sil_level_t  base_sil;
    lopa_sil_level_t  perturbed_sil;
} lopa_sensitivity_result_t;

/* ?? Sensitivity Study ???????????????????????????????????????????????????????? */
typedef struct {
    int                      n_results;
    lopa_sensitivity_result_t results[100];
    lopa_scenario_t          base_scenario;
    double                   perturbation_factor;
} lopa_sensitivity_study_t;

/* ?? Monte Carlo Uncertainty Config ???????????????????????????????????????????? */
typedef struct {
    int    n_iterations;
    double lambda_du_distribution[3];
    double beta_distribution;
    int    use_log_normal;
    int    seed;
} lopa_mc_config_t;

typedef struct {
    double mean;
    double std_dev;
    double percentile_5;
    double percentile_50;
    double percentile_95;
    double min;
    double max;
    int    n_iterations;
} lopa_mc_result_t;

/* ?? LOPA-QRA Calibration ?????????????????????????????????????????????????????? */
/*
 * Quantitative Risk Analysis (QRA) provides a benchmark for LOPA
 * calibration. If LOPA results deviate systematically from QRA,
 * the LOPA parameters need adjustment.
 */
typedef struct {
    int     n_benchmark_scenarios;
    double  lopa_results[50];
    double  qra_results[50];
    double  slope;
    double  intercept;
    double  r_squared;
    double  mean_bias;
    double  max_deviation;
    int     is_calibrated;
    double  calibration_factor;
} lopa_qra_calibration_t;

/* ?? Sensitivity Analysis API ?????????????????????????????????????????????????? */

/**
 * sens_study_init ? Initialize a sensitivity study for a base scenario.
 * Copies the scenario as the baseline.
 * Complexity: O(N_ipl).
 *
 * @param study       Pointer to caller-allocated study struct
 * @param base_scn    The base scenario (copied)
 * @param pert_factor Perturbation factor (e.g., 2.0 = ?2 / ?2)
 */
void sens_study_init(lopa_sensitivity_study_t *study,
                     const lopa_scenario_t *base_scn, double pert_factor);

/**
 * sens_analyze_ie_frequency ? Perform sensitivity analysis on IE frequency.
 * Perturbs the initiating event frequency up and down by the perturbation
 * factor and records the impact on RRF and SIL.
 * Complexity: O(N_ipl).
 *
 * @param study  The sensitivity study (appends result)
 */
void sens_analyze_ie_frequency(lopa_sensitivity_study_t *study);

/**
 * sens_analyze_ipl_pfd ? Perform sensitivity analysis on each IPL's PFD.
 * For each credited IPL, perturb its PFD and record the effect.
 * Complexity: O(N_ipl^2).
 *
 * @param study  The sensitivity study (appends N_ipl results)
 */
void sens_analyze_ipl_pfd(lopa_sensitivity_study_t *study);

/**
 * sens_analyze_conditional_modifiers ? Sensitivity on conditional modifiers.
 * Complexity: O(N_cm ? N_ipl).
 *
 * @param study  The sensitivity study
 */
void sens_analyze_conditional_modifiers(lopa_sensitivity_study_t *study);

/**
 * sens_analyze_tolerable_frequency ? Sensitivity on tolerable frequency.
 * Complexity: O(1).
 *
 * @param study  The sensitivity study
 */
void sens_analyze_tolerable_frequency(lopa_sensitivity_study_t *study);

/**
 * sens_run_all ? Run all sensitivity analyses.
 * Complexity: O(N_ipl^2 + N_cm ? N_ipl).
 *
 * @param study  The sensitivity study (populates all results)
 */
void sens_run_all(lopa_sensitivity_study_t *study);

/**
 * sens_get_dominant_parameter ? After running sensitivity analysis,
 * identify which parameter has the largest impact on RRF.
 *
 * Uses the relative sensitivity: |?RRF / RRF_base| / |?param / param_base|.
 *
 * Complexity: O(N_results).
 *
 * @param study  The completed sensitivity study
 * @return       Pointer to the result with maximum |rrf_sensitivity|
 */
const lopa_sensitivity_result_t *sens_get_dominant_parameter(
    const lopa_sensitivity_study_t *study);

/**
 * sens_print_report ? Print a formatted sensitivity analysis report.
 * Shows all parameters ranked by impact on required SIL.
 * Complexity: O(N_results ? log(N_results)).
 *
 * @param study  The completed sensitivity study
 */
void sens_print_report(const lopa_sensitivity_study_t *study);

/* ?? Monte Carlo API ?????????????????????????????????????????????????????????? */

/**
 * mc_config_init ? Initialize Monte Carlo configuration with defaults.
 * Sets 10000 iterations, log-normal distribution, seed=42.
 * Complexity: O(1).
 */
void mc_config_init(lopa_mc_config_t *config);

/**
 * mc_run_scenario ? Run Monte Carlo simulation on a LOPA scenario.
 *
 * For each iteration:
 *   1. Sample IE frequency from log-normal(?, ?)
 *   2. Sample each IPL PFD from log-normal(?, ?)
 *   3. Compute MEL and RRF
 *   4. Record statistics
 *
 * Log-normal distribution is used because failure rates and PFDs
 * are multiplicative quantities.
 *
 * Reference: ISA-TR84.00.02 Part 2, Annex D.
 * Complexity: O(N_iterations ? N_ipl).
 *
 * @param scn     The LOPA scenario (unchanged)
 * @param config  MC configuration
 * @param result  Output: MC statistics
 */
void mc_run_scenario(const lopa_scenario_t *scn,
                     const lopa_mc_config_t *config,
                     lopa_mc_result_t *result);

/**
 * mc_compute_confidence_interval ? Compute confidence intervals from
 * the Monte Carlo percentile data.
 *
 * Uses the percentile method (non-parametric bootstrap):
 *   CI_90 = [p5, p95]
 *   CI_50 = [p25, p75]
 *
 * Complexity: O(1).
 *
 * @param result  MC result containing percentile data
 * @param ci_low   Output: lower confidence bound
 * @param ci_high  Output: upper confidence bound
 * @param level    Confidence level (0.90 for 90% CI)
 */
void mc_compute_confidence_interval(const lopa_mc_result_t *result,
                                     double *ci_low, double *ci_high,
                                     double level);

/* ?? LOPA-QRA Calibration API ?????????????????????????????????????????????????? */

/**
 * qra_calibration_init ? Initialize a LOPA-QRA calibration study.
 * Complexity: O(1).
 *
 * @param calib  Pointer to caller-allocated calibration struct
 */
void qra_calibration_init(lopa_qra_calibration_t *calib);

/**
 * qra_calibration_add_pair ? Add a (LOPA_result, QRA_result) pair
 * for calibration.
 * Returns index or -1 if full.
 * Complexity: O(1).
 */
int qra_calibration_add_pair(lopa_qra_calibration_t *calib,
                              double lopa_rrf, double qra_rrf);

/**
 * qra_calibration_fit ? Perform linear regression of LOPA vs QRA results.
 *
 * Model: QRA_RRF = slope ? LOPA_RRF + intercept
 *
 * If slope deviates from 1.0 by more than tolerance, LOPA needs
 * recalibration. The calibration_factor = 1/slope can be applied
 * to future LOPA RRF calculations for alignment with QRA.
 *
 * Uses ordinary least squares (OLS) with analytical formula.
 * Reference: Montgomery & Runger "Applied Statistics for Engineers".
 * Complexity: O(N).
 *
 * @param calib  The calibration dataset (populates slope, intercept, R?)
 */
void qra_calibration_fit(lopa_qra_calibration_t *calib);

/**
 * qra_calibration_is_acceptable ? Check if LOPA calibration is acceptable
 * against QRA benchmark.
 *
 * Acceptance criteria:
 *   - |slope - 1.0| < 0.30  (within 30% of unity)
 *   - R? > 0.70              (reasonable correlation)
 *   - |mean_bias| < 0.50     (log-scale bias within factor of 3)
 *
 * Complexity: O(1).
 *
 * @param calib  Fitted calibration
 * @return       1 if acceptable, 0 if recalibration needed
 */
int qra_calibration_is_acceptable(const lopa_qra_calibration_t *calib);

/**
 * sens_param_name ? Return string name for sensitivity parameter type.
 * Complexity: O(1).
 */
const char *sens_param_name(lopa_sens_param_t param);

#ifdef __cplusplus
}
#endif

#endif /* LOPA_CALIBRATION_H */
