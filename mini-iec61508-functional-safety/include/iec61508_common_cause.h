/*
 * iec61508_common_cause.h — Common Cause Failure Modeling
 * Reference: IEC 61508-6:2010, Annex D
 *
 * Common Cause Failures (CCF) are failures of multiple channels due to a
 * shared cause, defeating redundancy. The beta factor model is the most
 * widely used method for quantifying CCF.
 *
 * Beta Factor Model:
 *   λ_independent = (1 - β) · λ
 *   λ_common_cause = β · λ
 *
 * Where β ∈ [0, 1] is the fraction of failures that affect all channels
 * simultaneously. Typical β values:
 *   1oo2: β = 0.02 (lower bound) to 0.10 (upper bound)
 *   2oo3: β = 0.02 to 0.05
 *
 * Scoring methodology per IEC 61508-6 Annex D using checklist of 37 factors
 * covering: separation, diversity, complexity, assessment, procedures,
 * competence, environmental control, and environmental testing.
 *
 * Alternative models:
 *   - Multiple Greek Letter (MGL) model
 *   - Alpha factor model
 *   - Binomial Failure Rate (BFR) model
 */

#ifndef IEC61508_COMMON_CAUSE_H
#define IEC61508_COMMON_CAUSE_H

#ifdef __cplusplus
extern "C" {
#endif

/* ── Beta Factor Checklist Categories ─────────────────────────────────────── */
typedef enum {
    CCF_SEPARATION_SEGREGATION   = 0,
    CCF_DIVERSITY_REDUNDANCY     = 1,
    CCF_COMPLEXITY_DESIGN        = 2,
    CCF_ASSESSMENT_ANALYSIS      = 3,
    CCF_PROCEDURES_HUMAN         = 4,
    CCF_COMPETENCE_TRAINING      = 5,
    CCF_ENVIRONMENTAL_CONTROL    = 6,
    CCF_ENVIRONMENTAL_TESTING    = 7
} iec61508_ccf_category_t;

/* ── CCF Checklist Item ───────────────────────────────────────────────────── */
typedef struct {
    iec61508_ccf_category_t category;
    int    item_number;       /* IEC 61508-6 Table D.1 item number */
    char   description[128];
    int    score;             /* Points assigned by assessor */
    int    max_score;         /* Maximum points possible */
    double weight;            /* Category weight (normalized) */
} iec61508_ccf_checklist_item_t;

/* ── CCF Assessment ──────────────────────────────────────────────────────── */
typedef struct {
    iec61508_ccf_checklist_item_t items[37];
    int    n_items;
    double total_score;
    double total_max;
    double beta_estimated;   /* Estimated beta factor */
    double beta_lower;       /* 70% confidence lower bound */
    double beta_upper;       /* 70% confidence upper bound */
} iec61508_ccf_assessment_t;

/* ── Multiple Greek Letter Parameters ─────────────────────────────────────── */
typedef struct {
    double beta;    /* Probability of common cause given a failure */
    double gamma;   /* Fraction of CCF that affect ≥ 2 channels */
    double delta;   /* Fraction of CCF that affect ≥ 3 channels */
    int    n_total; /* Total number of redundant channels */
} iec61508_mgl_params_t;

/* ── API ──────────────────────────────────────────────────────────────────── */

/**
 * ccf_beta_default — Return default beta factor for a voting architecture.
 * Conservative defaults per ISA-TR84.00.02:
 *   1oo2: 0.10, 2oo3: 0.05, 2oo4: 0.02
 * Complexity: O(1).
 */
double ccf_beta_default(int n_channels, int m_required);

/**
 * ccf_beta_from_score — Estimate beta factor from checklist score.
 * Formula: β = β_max - (β_max - β_min) · S / S_max
 *   β_max = 0.10 for 1oo2, 0.05 for 2oo3
 *   β_min = 0.005 (practical minimum)
 *   S = total checklist score, S_max = maximum possible score
 * Reference: IEC 61508-6:2010, D.5.4.
 * Complexity: O(1).
 */
double ccf_beta_from_score(double total_score, double max_score,
                           double beta_max);

/**
 * ccf_assessment_init — Initialize CCF assessment with all 37 checklist items.
 * Complexity: O(37) = O(1).
 */
void ccf_assessment_init(iec61508_ccf_assessment_t *assessment, int n_channels);

/**
 * ccf_assessment_score — Set score for a specific checklist item.
 * Complexity: O(1).
 */
void ccf_assessment_score(iec61508_ccf_assessment_t *assessment,
                          int item_index, int score);

/**
 * ccf_assessment_compute_beta — Compute estimated beta after scoring.
 * Complexity: O(N).
 */
double ccf_assessment_compute_beta(iec61508_ccf_assessment_t *assessment);

/**
 * ccf_partition_rate — Partition failure rate into independent and CCF parts.
 *   λ_I = (1 - β) · λ
 *   λ_C = β · λ
 * Complexity: O(1).
 */
void ccf_partition_rate(double lambda_total, double beta,
                        double *lambda_independent, double *lambda_common_cause);

/**
 * ccf_mgl_multiple_failure_probability — Compute probability of k out of N
 * failures using MGL model.
 * P(k of N fail by CCF) = β · γ(k) · P_single
 * where γ(2) = 1, γ(3) = γ, γ(4) = γ·δ, etc.
 * Complexity: O(1).
 */
double ccf_mgl_multiple_failure_probability(const iec61508_mgl_params_t *params,
                                            int k_failures, double p_single);

/**
 * ccf_alpha_factor — Alpha factor for k-specific common cause groups.
 * Probability that a CCF event involves exactly k channels:
 *   α_k = n_events(k) / Σ n_events(i)
 * Reference: NUREG/CR-5485.
 * Complexity: O(1).
 */
double ccf_alpha_factor(int k, int n_total, const double *alpha_values);

/**
 * ccf_sensitivity_analysis — Compute PFD sensitivity to beta variation.
 * Returns d(PFD)/d(beta) normalized: (PFD(β·1.1) - PFD(β·0.9)) / (0.2·β·PFD(β))
 * Used to determine if more rigorous CCF analysis is warranted.
 * Complexity: O(1).
 */
double ccf_sensitivity_analysis(double pfd_nominal, double beta,
                                double pfd_no_ccf);

#ifdef __cplusplus
}
#endif

#endif /* IEC61508_COMMON_CAUSE_H */
