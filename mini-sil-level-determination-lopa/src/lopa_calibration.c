/*
 * lopa_calibration.c ? LOPA Calibration & Sensitivity Analysis Implementation
 * Reference: CCPS LOPA Ch.9-10, IEC 61511-3 Annex F.6
 *
 * Implements:
 *   1. Sensitivity analysis (one-at-a-time parameter perturbation)
 *   2. Monte Carlo uncertainty propagation (log-normal sampling)
 *   3. LOPA-QRA calibration via linear regression (OLS)
 */
#include "lopa_calibration.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ?? Simple pseudo-random number generator (Linear Congruential Generator) ???? */
/* Reference: Park & Miller "Random Number Generators: Good Ones Are Hard to Find" */
#define LCG_MODULUS 2147483647
#define LCG_MULTIPLIER 16807

static unsigned int lcg_state = 1;

static void lcg_seed(unsigned int seed)
{
    lcg_state = (seed == 0) ? 1 : seed;
}

static double lcg_random(void)
{
    lcg_state = (unsigned int)(((unsigned long)LCG_MULTIPLIER * lcg_state) % LCG_MODULUS);
    return (double)lcg_state / (double)LCG_MODULUS;
}

/*
 * Box-Muller transform: generate standard normal from two uniforms.
 * Reference: Box & Muller "A Note on the Generation of Random Normal Deviates" (1958).
 */
static double box_muller(void)
{
    double u1 = lcg_random();
    double u2 = lcg_random();
    if (u1 <= 0.0) u1 = 1e-10;
    return sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
}

/*
 * Sample from log-normal(mean, std) where mean/std are the parameters
 * of the underlying normal distribution.
 */
static double sample_log_normal(double log_mean, double log_std)
{
    double z = box_muller();
    return exp(log_mean + log_std * z);
}

/* ?? Sensitivity Analysis ???????????????????????????????????????????????????? */

void sens_study_init(lopa_sensitivity_study_t *study,
                     const lopa_scenario_t *base_scn, double pert_factor)
{
    if (!study || !base_scn) return;
    memset(study, 0, sizeof(lopa_sensitivity_study_t));
    memcpy(&study->base_scenario, base_scn, sizeof(lopa_scenario_t));
    study->perturbation_factor = pert_factor;
    if (study->perturbation_factor <= 1.0) study->perturbation_factor = 2.0;
}

static void sens_add_result(lopa_sensitivity_study_t *study,
                             lopa_sens_param_t ptype, int idx,
                             const char *name,
                             double base_val, double pert_val,
                             double base_mel, double pert_mel,
                             double base_rrf, double pert_rrf)
{
    if (!study || study->n_results >= 100) return;
    lopa_sensitivity_result_t *r = &study->results[study->n_results++];
    memset(r, 0, sizeof(*r));
    r->param_type    = ptype;
    r->param_index   = idx;
    if (name) {
        strncpy(r->param_name, name, LOPA_MAX_NAME_LEN - 1);
        r->param_name[LOPA_MAX_NAME_LEN - 1] = '\0';
    }
    r->base_value      = base_val;
    r->perturbed_value = pert_val;
    r->base_mel        = base_mel;
    r->perturbed_mel   = pert_mel;
    r->base_rrf        = base_rrf;
    r->perturbed_rrf   = pert_rrf;
    double dp = fabs(pert_val - base_val);
    double dr = fabs(pert_rrf - base_rrf);
    r->rrf_sensitivity = (base_val > 1e-15 && dp > 1e-15)
                        ? (dr / base_rrf) / (dp / base_val) : 0.0;
    r->base_sil      = lopa_rrf_to_sil(base_rrf);
    r->perturbed_sil = lopa_rrf_to_sil(pert_rrf);
    r->sil_changed   = (r->base_sil != r->perturbed_sil) ? 1 : 0;
}

void sens_analyze_ie_frequency(lopa_sensitivity_study_t *study)
{
    if (!study) return;
    lopa_scenario_t scn;
    memcpy(&scn, &study->base_scenario, sizeof(lopa_scenario_t));
    lopa_scenario_determine_sil(&scn);
    double base_mel = scn.mitigated_event_likelihood;
    double base_rrf = scn.required_rrf;
    double base_freq = scn.initiating_event.frequency;

    lopa_scenario_t scn_up;
    memcpy(&scn_up, &study->base_scenario, sizeof(lopa_scenario_t));
    scn_up.initiating_event.frequency = base_freq * study->perturbation_factor;
    lopa_scenario_determine_sil(&scn_up);

    lopa_scenario_t scn_down;
    memcpy(&scn_down, &study->base_scenario, sizeof(lopa_scenario_t));
    scn_down.initiating_event.frequency = base_freq / study->perturbation_factor;
    lopa_scenario_determine_sil(&scn_down);

    sens_add_result(study, SENS_IE_FREQUENCY, 0, "IE Frequency (up)",
                    base_freq, scn_up.initiating_event.frequency,
                    base_mel, scn_up.mitigated_event_likelihood,
                    base_rrf, scn_up.required_rrf);
    sens_add_result(study, SENS_IE_FREQUENCY, 1, "IE Frequency (down)",
                    base_freq, scn_down.initiating_event.frequency,
                    base_mel, scn_down.mitigated_event_likelihood,
                    base_rrf, scn_down.required_rrf);
}

void sens_analyze_ipl_pfd(lopa_sensitivity_study_t *study)
{
    if (!study) return;
    lopa_scenario_t scn_base;
    memcpy(&scn_base, &study->base_scenario, sizeof(lopa_scenario_t));
    lopa_scenario_determine_sil(&scn_base);
    double base_mel = scn_base.mitigated_event_likelihood;
    double base_rrf = scn_base.required_rrf;

    for (int i = 0; i < study->base_scenario.n_ipls; i++) {
        if (!study->base_scenario.ipls[i].is_credited) continue;
        double base_pfd = study->base_scenario.ipls[i].pfd;

        lopa_scenario_t scn_pert;
        memcpy(&scn_pert, &study->base_scenario, sizeof(lopa_scenario_t));
        double new_pfd = base_pfd * study->perturbation_factor;
        if (new_pfd > 1.0) new_pfd = 1.0;
        scn_pert.ipls[i].pfd = new_pfd;
        lopa_scenario_determine_sil(&scn_pert);

        char buf[64];
        snprintf(buf, sizeof(buf), "IPL[%d] PFD (up)", i);
        sens_add_result(study, SENS_IPL_PFD, i, buf,
                        base_pfd, new_pfd,
                        base_mel, scn_pert.mitigated_event_likelihood,
                        base_rrf, scn_pert.required_rrf);
    }
}

void sens_analyze_conditional_modifiers(lopa_sensitivity_study_t *study)
{
    if (!study) return;
    lopa_scenario_t scn_base;
    memcpy(&scn_base, &study->base_scenario, sizeof(lopa_scenario_t));
    lopa_scenario_determine_sil(&scn_base);
    double base_mel = scn_base.mitigated_event_likelihood;
    double base_rrf = scn_base.required_rrf;

    for (int i = 0; i < study->base_scenario.n_conditional_modifiers; i++) {
        if (!study->base_scenario.conditional_modifiers[i].is_credited)
            continue;
        double base_prob = study->base_scenario.conditional_modifiers[i].probability;

        lopa_scenario_t scn_pert;
        memcpy(&scn_pert, &study->base_scenario, sizeof(lopa_scenario_t));
        double new_prob = base_prob * study->perturbation_factor;
        if (new_prob > 1.0) new_prob = 1.0;
        scn_pert.conditional_modifiers[i].probability = new_prob;
        lopa_scenario_determine_sil(&scn_pert);

        char buf[64];
        snprintf(buf, sizeof(buf), "CM[%d] (up)", i);
        sens_add_result(study, SENS_CONDITIONAL_MOD, i, buf,
                        base_prob, new_prob,
                        base_mel, scn_pert.mitigated_event_likelihood,
                        base_rrf, scn_pert.required_rrf);
    }
}

void sens_analyze_tolerable_frequency(lopa_sensitivity_study_t *study)
{
    if (!study) return;
    lopa_scenario_t scn_base;
    memcpy(&scn_base, &study->base_scenario, sizeof(lopa_scenario_t));
    lopa_scenario_determine_sil(&scn_base);
    double base_mel = scn_base.mitigated_event_likelihood;
    double base_rrf = scn_base.required_rrf;
    double base_tol = scn_base.tolerable_frequency;

    lopa_scenario_t scn_pert;
    memcpy(&scn_pert, &study->base_scenario, sizeof(lopa_scenario_t));
    scn_pert.tolerable_frequency = base_tol / study->perturbation_factor;
    lopa_scenario_determine_sil(&scn_pert);

    sens_add_result(study, SENS_TOLERABLE_FREQ, 0, "Tolerable Freq (lowered)",
                    base_tol, scn_pert.tolerable_frequency,
                    base_mel, scn_pert.mitigated_event_likelihood,
                    base_rrf, scn_pert.required_rrf);
}

void sens_run_all(lopa_sensitivity_study_t *study)
{
    sens_analyze_ie_frequency(study);
    sens_analyze_ipl_pfd(study);
    sens_analyze_conditional_modifiers(study);
    sens_analyze_tolerable_frequency(study);
}

const lopa_sensitivity_result_t *sens_get_dominant_parameter(
    const lopa_sensitivity_study_t *study)
{
    if (!study || study->n_results == 0) return NULL;
    const lopa_sensitivity_result_t *best = &study->results[0];
    double max_sens = fabs(study->results[0].rrf_sensitivity);
    for (int i = 1; i < study->n_results; i++) {
        double s = fabs(study->results[i].rrf_sensitivity);
        if (s > max_sens) {
            max_sens = s;
            best = &study->results[i];
        }
    }
    return best;
}

void sens_print_report(const lopa_sensitivity_study_t *study)
{
    if (!study) return;
    printf("============================================================\n");
    printf("  LOPA SENSITIVITY ANALYSIS REPORT\n");
    printf("============================================================\n");
    printf("Base scenario: %s\n", study->base_scenario.name);
    printf("Base MEL: %.2e  |  Base RRF: %.1f  |  Base SIL: %s\n",
           study->base_scenario.mitigated_event_likelihood,
           study->base_scenario.required_rrf,
           lopa_scenario_get_sil_name(study->base_scenario.required_sil));
    printf("Perturbation factor: %.1fx\n", study->perturbation_factor);
    printf("------------------------------------------------------------\n");
    printf(" %-25s %12s %12s %10s %s\n",
           "Parameter", "Base Val", "Pert Val", "Sensitivity", "SIL Chg");
    printf("------------------------------------------------------------\n");
    for (int i = 0; i < study->n_results; i++) {
        lopa_sensitivity_result_t *r = &study->results[i];
        printf(" %-25s %-12.2e %-12.2e %-10.3f %s\n",
               r->param_name, r->base_value, r->perturbed_value,
               r->rrf_sensitivity, r->sil_changed ? "YES" : "no");
    }
    printf("============================================================\n");
}

/* ?? Monte Carlo ???????????????????????????????????????????????????????????? */

void mc_config_init(lopa_mc_config_t *config)
{
    if (!config) return;
    config->n_iterations = 10000;
    config->lambda_du_distribution[0] = -14.0;
    config->lambda_du_distribution[1] = -13.5;
    config->lambda_du_distribution[2] = 0.5;
    config->beta_distribution = 0.10;
    config->use_log_normal = 1;
    config->seed = 42;
}

void mc_run_scenario(const lopa_scenario_t *scn,
                     const lopa_mc_config_t *config,
                     lopa_mc_result_t *result)
{
    if (!scn || !config || !result) return;
    memset(result, 0, sizeof(lopa_mc_result_t));

    int n = config->n_iterations;
    if (n <= 0) n = 1000;
    if (n > 1000000) n = 1000000;

    lcg_seed((unsigned int)config->seed);

    double sum = 0.0, sum_sq = 0.0;
    double min_val = 1e100, max_val = -1e100;
    int sorted_size = (n < 100000) ? n : 100000;
    double *samples = (double *)calloc((size_t)sorted_size, sizeof(double));
    if (!samples) return;

    double ie_freq = scn->initiating_event.frequency;
    double ie_log_mean = (ie_freq > 0.0) ? log(ie_freq) : -10.0;
    double ie_log_std  = 0.5;

    for (int iter = 0; iter < n; iter++) {
        double ie_sample = sample_log_normal(ie_log_mean, ie_log_std);
        if (ie_sample <= 0.0) ie_sample = 1e-10;

        double pfd_product = 1.0;
        for (int i = 0; i < scn->n_ipls; i++) {
            if (scn->ipls[i].is_credited) {
                double pfd_i = scn->ipls[i].pfd;
                double log_mean = (pfd_i > 0.0) ? log(pfd_i) : -10.0;
                double log_std = 0.3;
                double samp = sample_log_normal(log_mean, log_std);
                if (samp < 0.0) samp = 0.0;
                if (samp > 1.0) samp = 1.0;
                pfd_product *= samp;
            }
        }

        double mel = ie_sample * pfd_product;
        if (mel < 0.0) mel = 0.0;

        sum += mel;
        sum_sq += mel * mel;
        if (mel < min_val) min_val = mel;
        if (mel > max_val) max_val = mel;

        if (iter < sorted_size) {
            samples[iter] = mel;
        }
    }

    double mean = sum / (double)n;
    result->mean = mean;
    result->std_dev = sqrt((sum_sq / (double)n) - mean * mean);
    result->min = min_val;
    result->max = max_val;
    result->n_iterations = n;

    if (sorted_size > 0) {
        for (int i = 0; i < sorted_size - 1; i++) {
            for (int j = 0; j < sorted_size - 1 - i; j++) {
                if (samples[j] > samples[j + 1]) {
                    double tmp = samples[j];
                    samples[j] = samples[j + 1];
                    samples[j + 1] = tmp;
                }
            }
        }
        int idx_5  = (int)(0.05 * (sorted_size - 1));
        int idx_50 = (int)(0.50 * (sorted_size - 1));
        int idx_95 = (int)(0.95 * (sorted_size - 1));
        result->percentile_5  = samples[idx_5];
        result->percentile_50 = samples[idx_50];
        result->percentile_95 = samples[idx_95];
    }
    free(samples);
}

void mc_compute_confidence_interval(const lopa_mc_result_t *result,
                                     double *ci_low, double *ci_high,
                                     double level)
{
    if (!result) {
        if (ci_low)  *ci_low = 0.0;
        if (ci_high) *ci_high = 0.0;
        return;
    }
    if (level >= 1.0) level = 0.90;
    double alpha = 1.0 - level;
    double lo_idx = alpha / 2.0;
    double hi_idx = 1.0 - alpha / 2.0;

    double lo = result->percentile_5;
    double hi = result->percentile_95;
    if (fabs(level - 0.90) < 0.01) {
        lo = result->percentile_5;
        hi = result->percentile_95;
    } else if (fabs(level - 0.50) < 0.01) {
        lo = result->percentile_50;
        hi = result->percentile_50;
    }

    if (ci_low)  *ci_low  = lo;
    if (ci_high) *ci_high = hi;
}

/* ?? LOPA-QRA Calibration ??????????????????????????????????????????????????? */

void qra_calibration_init(lopa_qra_calibration_t *calib)
{
    if (!calib) return;
    memset(calib, 0, sizeof(lopa_qra_calibration_t));
    calib->is_calibrated = 0;
}

int qra_calibration_add_pair(lopa_qra_calibration_t *calib,
                              double lopa_rrf, double qra_rrf)
{
    if (!calib) return -1;
    if (calib->n_benchmark_scenarios >= 50) return -1;
    calib->lopa_results[calib->n_benchmark_scenarios] = lopa_rrf;
    calib->qra_results[calib->n_benchmark_scenarios] = qra_rrf;
    return calib->n_benchmark_scenarios++;
}

void qra_calibration_fit(lopa_qra_calibration_t *calib)
{
    if (!calib || calib->n_benchmark_scenarios < 2) return;

    int n = calib->n_benchmark_scenarios;
    double sum_x = 0.0, sum_y = 0.0, sum_xy = 0.0, sum_x2 = 0.0, sum_y2 = 0.0;

    for (int i = 0; i < n; i++) {
        double x = calib->lopa_results[i];
        double y = calib->qra_results[i];
        sum_x  += x;
        sum_y  += y;
        sum_xy += x * y;
        sum_x2 += x * x;
        sum_y2 += y * y;
    }

    double denominator = n * sum_x2 - sum_x * sum_x;
    if (fabs(denominator) < 1e-15) {
        calib->slope = 1.0;
        calib->intercept = 0.0;
    } else {
        calib->slope = (n * sum_xy - sum_x * sum_y) / denominator;
        calib->intercept = (sum_y - calib->slope * sum_x) / (double)n;
    }

    double mean_y = sum_y / (double)n;
    double ss_tot = 0.0, ss_res = 0.0;
    for (int i = 0; i < n; i++) {
        double y_pred = calib->slope * calib->lopa_results[i] + calib->intercept;
        ss_tot += (calib->qra_results[i] - mean_y) * (calib->qra_results[i] - mean_y);
        ss_res += (calib->qra_results[i] - y_pred) * (calib->qra_results[i] - y_pred);
    }
    calib->r_squared = (ss_tot > 1e-15) ? 1.0 - ss_res / ss_tot : 0.0;

    double sum_bias = 0.0;
    double max_dev = 0.0;
    for (int i = 0; i < n; i++) {
        double bias = calib->lopa_results[i] - calib->qra_results[i];
        sum_bias += bias;
        if (fabs(bias) > max_dev) max_dev = fabs(bias);
    }
    calib->mean_bias = sum_bias / (double)n;
    calib->max_deviation = max_dev;
    calib->calibration_factor = (fabs(calib->slope) > 1e-15)
                                ? 1.0 / calib->slope : 1.0;
    calib->is_calibrated = 1;
}

int qra_calibration_is_acceptable(const lopa_qra_calibration_t *calib)
{
    if (!calib || !calib->is_calibrated) return 0;
    if (fabs(calib->slope - 1.0) > 0.30) return 0;
    if (calib->r_squared < 0.70) return 0;
    if (fabs(calib->mean_bias) > 0.50) return 0;
    return 1;
}

const char *sens_param_name(lopa_sens_param_t param)
{
    switch (param) {
        case SENS_IE_FREQUENCY:    return "IE Frequency";
        case SENS_IPL_PFD:         return "IPL PFD";
        case SENS_CONDITIONAL_MOD: return "Conditional Modifier";
        case SENS_TOLERABLE_FREQ:  return "Tolerable Frequency";
        case SENS_ENABLING_COND:   return "Enabling Condition";
        default:                   return "Unknown";
    }
}
