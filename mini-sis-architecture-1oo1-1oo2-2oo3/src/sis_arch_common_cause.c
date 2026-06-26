/*
 * sis_arch_common_cause.c ? Common Cause Failure (CCF) Modeling
 *
 * Domain: SIS Common Cause Failure Analysis
 * Reference: IEC 61508-6:2010 Annex D ? Beta factor estimation
 *             NUREG/CR-5485 ? Common Cause Failure Database
 *             Mosleh et al. (1998) "Guidelines on CCF Analysis"
 *
 * Knowledge Coverage:
 *   L1: Beta factor definition and interpretation
 *   L2: IEC 61508 checklist method for beta estimation
 *   L4: Beta factor model integration with PFD formulas
 *   L5: Coupling factor analysis method
 *   L5: Uncertainty quantification for beta estimates
 *   L8: Advanced beta estimation from operational data
 *
 * Course Alignment:
 *   MIT 6.302 ? Reliability models for redundant systems
 *   Stanford ENGR205 ? Common cause and dependent failures
 *   CMU 24-677 ? CCF in fault-tolerant architectures
 */

#include "sis_arch_common_cause.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/*===========================================================================
 * L1: Beta Factor Basics
 *
 * The beta factor model assumes a fraction beta of failures affect all
 * channels simultaneously (common cause). The remaining (1-beta) are
 * independent.
 *
 * Typical beta ranges (from IEC 61508-6 Table D.1):
 *   Pressure transmitters:    beta ? 0.02 - 0.05
 *   Logic solvers (diverse):  beta ? 0.005 - 0.02
 *   Actuators (same type):    beta ? 0.03 - 0.10
 *   Sensors (identical):      beta ? 0.02 - 0.10
 *===========================================================================*/

/*===========================================================================
 * L4: IEC 61508 Checklist Method
 *===========================================================================*/

/**
 * Compute beta factor from IEC 61508-6 checklist score.
 *
 * The checklist in IEC 61508-6 Annex D rates the degree of coupling
 * between redundant channels. Each category is scored, and the total
 * score maps to a beta estimate.
 *
 * Score ranges and corresponding beta (IEC 61508-6 Table D.1):
 *   Score   Beta
 *   0-15    0.5%  (excellent diversity, very low coupling)
 *   16-35   1.0%
 *   36-50   2.0%
 *   51-65   5.0%
 *   66-80   10.0%
 *   81-100  20.0% (poor diversity, highly coupled)
 */
double beta_from_checklist(int score)
{
    if (score < 0) return 0.005;    /* 0.5% minimum */
    if (score <= 15) return 0.005;
    if (score <= 35) return 0.01;
    if (score <= 50) return 0.02;
    if (score <= 65) return 0.05;
    if (score <= 80) return 0.10;
    return 0.20;  /* 20% maximum for worst coupling */
}

/**
 * Compute IEC 61508-6 checklist score from individual categories.
 *
 * The checklist evaluates 8 categories, each scored 0-10 (or similar).
 * Lower scores = better diversity / less coupling.
 *
 * Categories (from IEC 61508-6 Annex D):
 *   1. Physical separation (0=complete separation, 10=same cabinet)
 *   2. Technology diversity (0=diverse, 10=identical)
 *   3. Design diversity (0=diverse, 10=identical)
 *   4. Procedural diversity (0=diverse, 10=identical)
 *   5. Environmental control (0=well controlled, 10=poor)
 *   6. Training quality (0=excellent, 10=poor)
 *   7. Maintenance quality (0=excellent, 10=poor)
 *   8. Testing coverage (0=complete, 10=minimal)
 *
 * Each category contributes equally to the total score (max 10 per item).
 * Total max = 80 (or scaled to 100).
 */
int iec61508_checklist_score(int physical_separation,
                              int diversity_technology,
                              int diversity_design,
                              int diversity_procedure,
                              int environmental_control,
                              int training_quality,
                              int maintenance_quality,
                              int testing_coverage)
{
    /* Clamp each input to [0, 10] */
    if (physical_separation   < 0) physical_separation   = 0;
    if (diversity_technology  < 0) diversity_technology  = 0;
    if (diversity_design      < 0) diversity_design      = 0;
    if (diversity_procedure   < 0) diversity_procedure   = 0;
    if (environmental_control < 0) environmental_control = 0;
    if (training_quality      < 0) training_quality      = 0;
    if (maintenance_quality   < 0) maintenance_quality   = 0;
    if (testing_coverage      < 0) testing_coverage      = 0;

    if (physical_separation   > 10) physical_separation   = 10;
    if (diversity_technology  > 10) diversity_technology  = 10;
    if (diversity_design      > 10) diversity_design      = 10;
    if (diversity_procedure   > 10) diversity_procedure   = 10;
    if (environmental_control > 10) environmental_control = 10;
    if (training_quality      > 10) training_quality      = 10;
    if (maintenance_quality   > 10) maintenance_quality   = 10;
    if (testing_coverage      > 10) testing_coverage      = 10;

    int raw_score = physical_separation + diversity_technology +
                    diversity_design + diversity_procedure +
                    environmental_control + training_quality +
                    maintenance_quality + testing_coverage;

    /* Scale to 0-100 range */
    return raw_score * 100 / 80;
}

/*===========================================================================
 * L5: Coupling Factor Analysis
 *===========================================================================*/

/**
 * Compute beta from detailed coupling factors.
 *
 * This method uses a more granular approach than the checklist,
 * evaluating specific coupling factors for environment, technology,
 * and operational conditions.
 *
 * The coupling score is a weighted average of individual factors,
 * then mapped to a beta range via exponential relationship:
 *
 *   Coupling_Score ? [0, 1]  (0 = totally diverse, 1 = identical)
 *   beta = beta_min + (beta_max - beta_min) * Coupling_Score^2
 *
 * The quadratic relationship reflects that beta increases
 * faster as coupling approaches 1.
 */
double beta_from_coupling_factors(const CouplingFactors *cf)
{
    if (cf == NULL) return 0.05;  /* default conservative estimate */

    /* Compute average coupling score (higher = more coupled = more CCF) */
    double coupling_score = (
        cf->temperature_similarity +
        cf->vibration_similarity +
        cf->humidity_similarity +
        cf->emi_similarity +
        cf->contamination_similarity
    ) / 5.0;

    /* Diversity factors reduce coupling (1 - diversity = coupling) */
    double diversity_factor = (
        (1.0 - cf->supplier_diversity) +
        (1.0 - cf->technology_diversity) +
        (1.0 - cf->age_diversity) +
        (1.0 - cf->maintenance_diversity)
    ) / 4.0;

    /* Separation and isolation */
    double separation_factor = 1.0;
    if (cf->physical_separation_m > 1.0) {
        separation_factor = exp(-cf->physical_separation_m / 5.0);
    }
    double isolation_factor = 1.0 - cf->electrical_isolation;
    double procedure_factor = 1.0 - cf->procedural_diversity;

    /* Composite coupling score */
    double composite = 0.3 * coupling_score +
                       0.3 * diversity_factor +
                       0.15 * separation_factor +
                       0.15 * isolation_factor +
                       0.10 * procedure_factor;

    /* Map composite [0,1] to beta [0.005, 0.20] */
    double beta_min = 0.005;
    double beta_max = 0.20;
    return beta_min + (beta_max - beta_min) * composite * composite;
}

/*===========================================================================
 * L5: Uncertainty Quantification for Beta
 *===========================================================================*/

/**
 * Compute upper confidence bound for beta from observed events.
 *
 * Using the Wilson score interval for binomial proportions:
 *   beta_upper = (beta_hat + z^2/(2n) + z*sqrt(beta_hat*(1-beta_hat)/n + z^2/(4n^2)))
 *              / (1 + z^2/n)
 *
 * where beta_hat is the observed proportion of CCF events among all failures,
 * n is the total number of failure events observed.
 *
 * @param beta        Observed beta (from data)
 * @param n_events    Total number of failure events observed
 * @param confidence  Confidence level (e.g., 0.95 for 95%)
 * @return            Upper confidence bound on beta
 */
double beta_upper_bound_confidence(double beta, int n_events, double confidence)
{
    if (n_events <= 0 || beta < 0.0 || beta > 1.0 || confidence < 0.0 || confidence > 1.0) {
        return beta;  /* no data ? return point estimate */
    }

    /* z-score for given confidence (two-sided) */
    /* Use standard normal approximation: z for one-sided upper bound */
    double z;
    if (confidence >= 0.99)      z = 2.326;
    else if (confidence >= 0.975) z = 1.960;
    else if (confidence >= 0.95)  z = 1.645;
    else if (confidence >= 0.90)  z = 1.282;
    else if (confidence >= 0.80)  z = 0.842;
    else                          z = 0.675;

    double n = (double)n_events;
    double z2 = z * z;

    /* Wilson score interval upper bound */
    double numerator = beta + z2 / (2.0 * n) +
                       z * sqrt(beta * (1.0 - beta) / n + z2 / (4.0 * n * n));
    double denominator = 1.0 + z2 / n;

    double upper = numerator / denominator;
    if (upper > 1.0) upper = 1.0;
    if (upper < beta) upper = beta;  /* bound must be >= estimate */
    return upper;
}

/**
 * Compute lower confidence bound for beta.
 */
double beta_lower_bound_confidence(double beta, int n_events, double confidence)
{
    if (n_events <= 0 || beta < 0.0 || beta > 1.0 || confidence < 0.0 || confidence > 1.0) {
        return beta;
    }

    double z;
    if (confidence >= 0.99)      z = 2.326;
    else if (confidence >= 0.975) z = 1.960;
    else if (confidence >= 0.95)  z = 1.645;
    else if (confidence >= 0.90)  z = 1.282;
    else if (confidence >= 0.80)  z = 0.842;
    else                          z = 0.675;

    double n = (double)n_events;
    double z2 = z * z;

    /* Wilson score interval lower bound */
    double numerator = beta + z2 / (2.0 * n) -
                       z * sqrt(beta * (1.0 - beta) / n + z2 / (4.0 * n * n));
    double denominator = 1.0 + z2 / n;

    double lower = numerator / denominator;
    if (lower < 0.0) lower = 0.0;
    if (lower > beta) lower = beta;
    return lower;
}

/*===========================================================================
 * L5: Weighted Beta Estimation from Multiple Sources
 *===========================================================================*/

/**
 * Compute weighted average beta from multiple estimates.
 *
 * Weights are inversely proportional to uncertainty:
 *   weight_i = 1 / uncertainty_i^2
 *
 * This gives more weight to estimates with lower uncertainty.
 */
double beta_weighted_average(const BetaEstimate *estimates, int n_estimates)
{
    if (estimates == NULL || n_estimates <= 0) return 0.05;

    double numerator = 0.0;
    double denominator = 0.0;

    for (int i = 0; i < n_estimates; i++) {
        double uncertainty = estimates[i].beta_uncertainty;
        if (uncertainty <= 0.0) uncertainty = 0.01; /* default uncertainty */
        double weight = 1.0 / (uncertainty * uncertainty);
        numerator += weight * estimates[i].beta;
        denominator += weight;
    }

    if (denominator <= 0.0) return 0.05;
    return numerator / denominator;
}

/*===========================================================================
 * L5: Comprehensive Beta Estimation
 *===========================================================================*/

/**
 * Compute a comprehensive beta estimate combining multiple methods.
 *
 * This blends:
 *   1. Coupling factor analysis (a priori engineering judgment)
 *   2. IEC 61508 checklist (standardized industry method)
 *   3. Operational data (observed CCF events, if available)
 *
 * The blending uses a Bayesian-inspired weighting where operational data
 * dominates when many events are observed, and engineering judgment
 * dominates when few or no events are available.
 */
BetaEstimate beta_estimate_comprehensive(const CouplingFactors *cf,
                                          int checklist_score,
                                          double observed_beta,
                                          int n_observations)
{
    BetaEstimate result;
    memset(&result, 0, sizeof(result));

    double beta_coupling = (cf != NULL) ? beta_from_coupling_factors(cf) : 0.05;
    double beta_checklist = beta_from_checklist(checklist_score);

    /* Weight for operational data: asymptotically approaches 1 */
    double w_data = (double)n_observations / ((double)n_observations + 10.0);  /* 10 = prior strength */

    /* Blended estimate */
    double beta_prior = 0.5 * beta_coupling + 0.5 * beta_checklist;
    result.beta = w_data * observed_beta + (1.0 - w_data) * beta_prior;

    /* Uncertainty decreases with more data */
    if (n_observations > 0) {
        result.beta_uncertainty = 1.0 / sqrt((double)n_observations);
    } else {
        result.beta_uncertainty = 0.10;  /* high uncertainty without data */
    }

    result.method = (n_observations > 5) ? BETA_DIRECT_ESTIMATE : BETA_COUPLING_ANALYSIS;
    result.checklist_score = checklist_score;

    if (cf != NULL) {
        result.coupling_similarity = cf->temperature_similarity;
        result.coupling_separation = cf->physical_separation_m;
        result.coupling_complexity = cf->technology_diversity;
        result.coupling_procedure = cf->procedural_diversity;
        result.coupling_environment = 0.5;  /* default */
        result.coupling_testing = 0.5;  /* default */
    }

    return result;
}

/*===========================================================================
 * L8: Effective Beta with Diagnostics
 *===========================================================================*/

/**
 * Compute effective beta after accounting for diagnostic coverage.
 *
 * Diagnostics can detect some common cause failures, reducing the
 * effective beta. If a common cause failure is detected, it can be
 * repaired immediately rather than accumulating until the proof test.
 *
 *   beta_effective = beta * (1 - DC_ccf)
 *
 * where DC_ccf is the diagnostic coverage specifically for CCF events.
 * In practice, DC_ccf is often lower than single-channel DC because
 * CCFs tend to affect diagnostic circuitry as well.
 */
double compute_beta_effective(double beta_raw, double diagnostic_coverage, int n_channels)
{
    if (beta_raw < 0.0 || beta_raw > 1.0) return -1.0;
    if (diagnostic_coverage < 0.0 || diagnostic_coverage > 1.0) return -1.0;

    /* CCF diagnostic coverage is degraded for larger N */
    /* Single-channel DC = DC; multi-channel CCF DC ? DC / sqrt(N) */
    double dc_ccf = diagnostic_coverage;
    if (n_channels > 1) {
        dc_ccf = diagnostic_coverage / sqrt((double)n_channels);
        if (dc_ccf > 1.0) dc_ccf = 1.0;
    }

    return beta_raw * (1.0 - dc_ccf);
}
