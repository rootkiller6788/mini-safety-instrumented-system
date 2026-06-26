/*
 * iec61508_uncertainty.c — PFD Uncertainty Quantification via Monte Carlo
 * Reference: IEC 61508-6:2010 Annex B, ISA-TR84.00.02 Part 1
 *
 * Implements Monte Carlo simulation for PFD_avg uncertainty analysis.
 * When input parameters (λ_du, β, TI) have uncertainty distributions
 * rather than point estimates, Monte Carlo simulation can estimate
 * confidence intervals on PFD_avg.
 *
 * This is an L8 Advanced Topic: stochastic reliability analysis.
 *
 * Key uncertain parameters:
 *   - λ_du: failure rate uncertainty from field data (typically log-normal)
 *   - β: CCF factor uncertainty (beta distribution bounded [0,1])
 *   - TI: proof test interval (uniform from schedule variation)
 *   - PTC: proof test coverage (beta distribution)
 */

#include "iec61508_pfd.h"
#include "iec61508_common_cause.h"
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ── Random Number Generation (Simple LCG) ────────────────────────────────── */

/* LCG parameters from Numerical Recipes */
#define LCG_A 1664525
#define LCG_C 1013904223
#define LCG_M 4294967296U  /* 2^32 */

typedef struct {
    unsigned int state;
} lcg_state_t;

static void lcg_seed(lcg_state_t *rng, unsigned int seed)
{
    if (rng) rng->state = seed;
}

static double lcg_uniform(lcg_state_t *rng)
{
    if (!rng) return 0.5;
    rng->state = (LCG_A * rng->state + LCG_C) % LCG_M;
    return (double)rng->state / (double)LCG_M;
}

/* Box-Muller transform: generate normal random variable */
static double box_muller_normal(lcg_state_t *rng, double mean, double stddev)
{
    double u1 = lcg_uniform(rng);
    double u2 = lcg_uniform(rng);

    /* Avoid log(0) */
    if (u1 <= 0.0) u1 = 1.0e-10;
    if (u1 >= 1.0) u1 = 1.0 - 1.0e-10;

    double z = sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
    return mean + stddev * z;
}

/* ── Monte Carlo Configuration ────────────────────────────────────────────── */

typedef struct {
    iec61508_pfd_input_t pfd_base;     /* Base (nominal) parameters */
    int    n_iterations;               /* Number of Monte Carlo trials */
    double lambda_du_stddev_factor;    /* λ uncertainty: stddev = factor · λ_nominal */
    double beta_alpha;                 /* Beta distribution alpha (shape) */
    double beta_beta_param;            /* Beta distribution beta (shape) */
    double ti_uncertainty_fraction;    /* TI uncertainty as fraction of nominal */
    int    seed;                       /* Random seed */
} mc_config_t;

/* ── Monte Carlo Output ───────────────────────────────────────────────────── */

typedef struct {
    double pfd_mean;
    double pfd_median;
    double pfd_stddev;
    double pfd_5th_percentile;    /* 5% lower confidence bound */
    double pfd_95th_percentile;   /* 95% upper confidence bound */
    double pfd_min;
    double pfd_max;
    double sil_achieved_90pct;    /* SIL at 90% confidence */
} mc_output_t;

/* ── Monte Carlo Simulation ───────────────────────────────────────────────── */

/**
 * mc_uncertainty_run — Run Monte Carlo simulation for PFD uncertainty.
 *
 * For each iteration:
 *   1. Sample λ_du from log-normal distribution (failure rates are
 *      inherently positive and right-skewed)
 *   2. Sample β from beta distribution (bounded [0,1])
 *   3. Sample TI from uniform distribution
 *   4. Compute PFD_avg using the sampled parameters
 *   5. Record result for statistical analysis
 *
 * Complexity: O(N_iterations).
 */
int mc_uncertainty_run(const mc_config_t *config, mc_output_t *output)
{
    if (!config || !output) return -1;
    if (config->n_iterations < 100) return -1;
    if (config->n_iterations > 1000000) return -1;

    lcg_state_t rng;
    lcg_seed(&rng, (unsigned int)config->seed);

    /* Allocate results array */
    double *results = (double *)malloc(
        (size_t)config->n_iterations * sizeof(double));
    if (!results) return -1;

    double sum     = 0.0;
    double sum_sq  = 0.0;
    double min_val = 1.0e100;
    double max_val = 0.0;

    for (int i = 0; i < config->n_iterations; i++) {
        /* Sample λ_du from log-normal:
         * log(λ) ~ N(log(λ_nominal), σ_log)
         * σ_log = log(1 + CV) ≈ CV for small CV */
        double lambda_du_nominal = config->pfd_base.lambda_du;
        double cv = config->lambda_du_stddev_factor;
        double sigma_log = log(1.0 + cv);
        double mu_log = log(lambda_du_nominal) - 0.5 * sigma_log * sigma_log;
        double lambda_du_sample = exp(box_muller_normal(&rng, mu_log, sigma_log));

        /* Clamp λ_du to physically meaningful range */
        if (lambda_du_sample < 1.0e-10) lambda_du_sample = 1.0e-10;
        if (lambda_du_sample > 1.0e-4) lambda_du_sample = 1.0e-4;

        /* Sample β from beta-like distribution using normal approximation
         * β ~ Beta(α, β) approximated as:
         * mean = α/(α+β), variance = αβ/((α+β)²(α+β+1))
         * For simplicity, use a bounded normal approximation */
        double beta_alpha = config->beta_alpha;
        double beta_beta  = config->beta_beta_param;
        if (beta_alpha <= 0.0) beta_alpha = 1.0;
        if (beta_beta <= 0.0) beta_beta = 1.0;
        double alpha_sum = beta_alpha + beta_beta;
        double beta_mean = beta_alpha / alpha_sum;
        double beta_std  = sqrt(beta_alpha * beta_beta
                                / (alpha_sum * alpha_sum * (alpha_sum + 1.0)));

        double beta_sample = box_muller_normal(&rng, beta_mean, beta_std);
        if (beta_sample < 0.0) beta_sample = 0.0;
        if (beta_sample > 1.0) beta_sample = 1.0;

        /* Sample TI from uniform distribution */
        double ti_nominal = config->pfd_base.proof_test_interval;
        double ti_delta   = ti_nominal * config->ti_uncertainty_fraction;
        double ti_sample  = ti_nominal + (2.0 * lcg_uniform(&rng) - 1.0) * ti_delta;
        if (ti_sample < 720.0) ti_sample = 720.0;       /* Min 1 month */
        if (ti_sample > 87600.0) ti_sample = 87600.0;    /* Max 10 years */

        /* Compute PFD for this sample */
        iec61508_pfd_input_t sample_input = config->pfd_base;
        sample_input.lambda_du = lambda_du_sample;
        sample_input.proof_test_interval = ti_sample;
        sample_input.beta = beta_sample;

        iec61508_pfd_output_t sample_output;
        if (pfd_calculate(&sample_input, &sample_output) == 0) {
            results[i] = sample_output.pfd_avg;

            sum    += results[i];
            sum_sq += results[i] * results[i];

            if (results[i] < min_val) min_val = results[i];
            if (results[i] > max_val) max_val = results[i];
        } else {
            results[i] = 0.0;
        }
    }

    /* Compute statistics */
    int n = config->n_iterations;
    output->pfd_mean   = sum / (double)n;
    output->pfd_stddev = sqrt(sum_sq / (double)n - output->pfd_mean * output->pfd_mean);
    output->pfd_min    = min_val;
    output->pfd_max    = max_val;

    /* Sort for percentile computation */
    /* Simple bubble sort (N ≤ 1e6 but typically smaller) */
    /* Use insertion sort for efficiency on nearly-random data */
    for (int i = 1; i < n; i++) {
        double key = results[i];
        int j = i - 1;
        while (j >= 0 && results[j] > key) {
            results[j + 1] = results[j];
            j--;
        }
        results[j + 1] = key;
    }

    output->pfd_median           = results[n / 2];
    output->pfd_5th_percentile   = results[(int)(n * 0.05)];
    output->pfd_95th_percentile  = results[(int)(n * 0.95)];

    /* SIL at 90% confidence: what SIL does the 90th percentile achieve? */
    /* Use 95th percentile as conservative bound */
    output->sil_achieved_90pct = (double)sil_level_from_pfd(
        output->pfd_95th_percentile);

    free(results);
    return 0;
}

/* ── Confidence Interval Computation ──────────────────────────────────────── */

/**
 * mc_compute_confidence_interval — Compute confidence interval for PFD_mean.
 *
 * Uses Central Limit Theorem: PFD_mean ~ N(μ, σ²/N)
 * 90% CI: [mean - 1.645·σ/√N, mean + 1.645·σ/√N]
 *
 * Returns 1 if PFD of SIL target meets CI lower bound (conservative).
 *
 * Complexity: O(1).
 */
int mc_compute_confidence_interval(const mc_output_t *mc_out,
                                    int n_iterations,
                                    double sil_target_pfd,
                                    double *ci_lower, double *ci_upper)
{
    if (!mc_out || n_iterations <= 0) return 0;

    double std_err = mc_out->pfd_stddev / sqrt((double)n_iterations);
    *ci_lower = mc_out->pfd_mean - 1.645 * std_err;
    *ci_upper = mc_out->pfd_mean + 1.645 * std_err;

    /* Check if CI upper bound is below the SIL target */
    return (*ci_upper <= sil_target_pfd) ? 1 : 0;
}

/**
 * mc_init_config — Initialize Monte Carlo configuration with defaults.
 * Complexity: O(1).
 */
void mc_init_config(mc_config_t *config)
{
    if (!config) return;

    memset(config, 0, sizeof(*config));
    pfd_input_init(&config->pfd_base);
    config->n_iterations           = 10000;
    config->lambda_du_stddev_factor = 0.3;   /* 30% CV typical */
    config->beta_alpha             = 2.0;    /* Beta(2,18) gives mean=0.10 */
    config->beta_beta_param        = 18.0;
    config->ti_uncertainty_fraction = 0.1;   /* ±10% TI variation */
    config->seed                   = 42;
}