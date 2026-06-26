/*
 * iec61508_common_cause.c — Common Cause Failure Analysis
 * Reference: IEC 61508-6:2010, Annex D
 *
 * Implements the beta factor model, checklist-based scoring methodology,
 * Multiple Greek Letter (MGL) model, alpha factor method, and
 * sensitivity analysis for PFD to beta variation.
 *
 * The checklist methodology (37 items across 8 categories) is the
 * standardized approach for estimating beta factors when field data
 * is unavailable. Each item is scored on a qualitative scale, and
 * the total score maps to a beta estimate.
 *
 * Categories (IEC 61508-6, Table D.1):
 *   1. Separation / Segregation (5 items)
 *   2. Diversity / Redundancy (4 items)
 *   3. Complexity / Design / Application (7 items)
 *   4. Assessment / Analysis / Feedback (3 items)
 *   5. Procedures / Human Interface (6 items)
 *   6. Competence / Training (5 items)
 *   7. Environmental Control (4 items)
 *   8. Environmental Testing (3 items)
 */

#include "iec61508_common_cause.h"
#include "iec61508_voting.h"
#include <string.h>
#include <stdio.h>
#include <math.h>

/* ── Checklist Item Descriptions ──────────────────────────────────────────── */

typedef struct {
    int    item_number;
    iec61508_ccf_category_t category;
    char   description[128];
    int    max_score;
} ccf_item_def_t;

static const ccf_item_def_t ccf_checklist[] = {
    /* Category 1: Separation / Segregation */
    { 1, CCF_SEPARATION_SEGREGATION, "Are signal cables separated at all positions?", 10 },
    { 2, CCF_SEPARATION_SEGREGATION, "Are all cable ducts/trays adequately protected?", 5 },
    { 3, CCF_SEPARATION_SEGREGATION, "Are redundant channels in separate cabinets?", 15 },
    { 4, CCF_SEPARATION_SEGREGATION, "Are redundant channels on separate PCBs?", 10 },
    { 5, CCF_SEPARATION_SEGREGATION, "Separation of internal power supplies?", 5 },

    /* Category 2: Diversity / Redundancy */
    { 6, CCF_DIVERSITY_REDUNDANCY, "Diverse technologies used for redundant channels?", 10 },
    { 7, CCF_DIVERSITY_REDUNDANCY, "Diverse equipment manufacturers used?", 5 },
    { 8, CCF_DIVERSITY_REDUNDANCY, "Diverse design architectures used?", 10 },
    { 9, CCF_DIVERSITY_REDUNDANCY, "Diverse functional principles used?", 5 },

    /* Category 3: Complexity / Design */
    {10, CCF_COMPLEXITY_DESIGN, "Design for cross-connection between channels prevented?", 5 },
    {11, CCF_COMPLEXITY_DESIGN, "Use of components with well-defined failure modes?", 15 },
    {12, CCF_COMPLEXITY_DESIGN, "Protection against over-voltage/over-pressure?", 10 },
    {13, CCF_COMPLEXITY_DESIGN, "Hardware diagnostic tests continuous?", 15 },
    {14, CCF_COMPLEXITY_DESIGN, "Configuration management procedures in place?", 8 },
    {15, CCF_COMPLEXITY_DESIGN, "Design documentation adequate?", 8 },
    {16, CCF_COMPLEXITY_DESIGN, "Failures identified by FMEA/FTA?", 10 },

    /* Category 4: Assessment / Analysis */
    {17, CCF_ASSESSMENT_ANALYSIS, "Results of FMEA fed back to design?", 10 },
    {18, CCF_ASSESSMENT_ANALYSIS, "Field failure data analyzed systematically?", 10 },
    {19, CCF_ASSESSMENT_ANALYSIS, "Common cause failures considered in FMEA?", 10 },

    /* Category 5: Procedures / Human Interface */
    {20, CCF_PROCEDURES_HUMAN, "Maintenance procedures documented and followed?", 10 },
    {21, CCF_PROCEDURES_HUMAN, "Are all maintenance overrides logged?", 5 },
    {22, CCF_PROCEDURES_HUMAN, "Are redundant channels maintained independently?", 10 },
    {23, CCF_PROCEDURES_HUMAN, "Environmental conditions documented?", 5 },
    {24, CCF_PROCEDURES_HUMAN, "Is human error rate considered in design?", 10 },
    {25, CCF_PROCEDURES_HUMAN, "Are operating procedures unambiguous?", 8 },

    /* Category 6: Competence / Training */
    {26, CCF_COMPETENCE_TRAINING, "Designers trained in functional safety?", 10 },
    {27, CCF_COMPETENCE_TRAINING, "Maintenance staff trained on redundant system?", 10 },
    {28, CCF_COMPETENCE_TRAINING, "Competence management system in place?", 8 },
    {29, CCF_COMPETENCE_TRAINING, "Independent competence assessment?", 5 },
    {30, CCF_COMPETENCE_TRAINING, "Regular retraining program?", 8 },

    /* Category 7: Environmental Control */
    {31, CCF_ENVIRONMENTAL_CONTROL, "Environmental stress screening performed?", 10 },
    {32, CCF_ENVIRONMENTAL_CONTROL, "Temperature/humidity controlled?", 10 },
    {33, CCF_ENVIRONMENTAL_CONTROL, "EMC/EMI protection adequate?", 15 },
    {34, CCF_ENVIRONMENTAL_CONTROL, "Vibration/shock protection adequate?", 10 },

    /* Category 8: Environmental Testing */
    {35, CCF_ENVIRONMENTAL_TESTING, "Is environmental testing at limits performed?", 10 },
    {36, CCF_ENVIRONMENTAL_TESTING, "Burn-in testing performed on all channels?", 10 },
    {37, CCF_ENVIRONMENTAL_TESTING, "Periodic environmental surveillance testing?", 10 }
};

#define CCF_N_ITEMS (sizeof(ccf_checklist) / sizeof(ccf_checklist[0]))

/* ── Default Beta Values ──────────────────────────────────────────────────── */

double ccf_beta_default(int n_channels, int m_required)
{
    (void)m_required;  /* CCF beta primarily depends on channel count */

    if (n_channels <= 1) return 0.0;
    if (n_channels == 2) return 0.10;  /* 1oo2, 2oo2: 10% CCF default */
    if (n_channels == 3) return 0.05;  /* 1oo3, 2oo3: 5% CCF default */
    return 0.02;                      /* 2oo4 or higher: 2% CCF default */
}

/* ── Beta Factor Estimation from Checklist ────────────────────────────────── */

double ccf_beta_from_score(double total_score, double max_score,
                           double beta_max)
{
    /* Formula: β = β_max · (1 - S/S_max) + β_min · S/S_max
     * Equivalently: β = β_max - (β_max - β_min) · S / S_max
     *
     * A perfect score (S=S_max) gives β_min.
     * A zero score gives β_max.
     */

    double beta_min = 0.005;  /* Practical minimum for β */

    if (max_score <= 0.0) return beta_max;
    if (total_score <= 0.0) return beta_max;

    double ratio = total_score / max_score;
    if (ratio > 1.0) ratio = 1.0;

    return beta_max - (beta_max - beta_min) * ratio;
}

/* ── CCF Assessment ───────────────────────────────────────────────────────── */

void ccf_assessment_init(iec61508_ccf_assessment_t *assessment, int n_channels)
{
    if (!assessment) return;

    memset(assessment, 0, sizeof(*assessment));
    assessment->n_items = CCF_N_ITEMS;

    for (int i = 0; i < (int)CCF_N_ITEMS; i++) {
        assessment->items[i].category    = ccf_checklist[i].category;
        assessment->items[i].item_number = ccf_checklist[i].item_number;
        strncpy(assessment->items[i].description,
                ccf_checklist[i].description, 127);
        assessment->items[i].max_score   = ccf_checklist[i].max_score;
        assessment->items[i].score       = 0;
        assessment->items[i].weight      = 0.0;
        assessment->total_max           += ccf_checklist[i].max_score;
    }

    assessment->beta_estimated = ccf_beta_default(n_channels, 1);
    assessment->beta_lower     = assessment->beta_estimated * 0.5;
    assessment->beta_upper     = assessment->beta_estimated * 1.5;
}

void ccf_assessment_score(iec61508_ccf_assessment_t *assessment,
                          int item_index, int score)
{
    if (!assessment || item_index < 0 || item_index >= (int)CCF_N_ITEMS) return;

    /* Clamp score to valid range */
    if (score < 0) score = 0;
    if (score > assessment->items[item_index].max_score) {
        score = assessment->items[item_index].max_score;
    }

    /* Update total: subtract old score, add new score */
    assessment->total_score += (score - assessment->items[item_index].score);
    assessment->items[item_index].score = score;
}

double ccf_assessment_compute_beta(iec61508_ccf_assessment_t *assessment)
{
    if (!assessment) return 0.10;

    /* Determine beta_max from the number of channels.
     * Default to 0.10 for typical 1oo2 assessment. */
    double beta_max = 0.10;

    assessment->beta_estimated = ccf_beta_from_score(
        assessment->total_score, assessment->total_max, beta_max);
    assessment->beta_lower = assessment->beta_estimated * 0.7;
    assessment->beta_upper = assessment->beta_estimated * 1.3;

    return assessment->beta_estimated;
}

/* ── Rate Partitioning ────────────────────────────────────────────────────── */

void ccf_partition_rate(double lambda_total, double beta,
                        double *lambda_independent, double *lambda_common_cause)
{
    if (beta < 0.0) beta = 0.0;
    if (beta > 1.0) beta = 1.0;

    if (lambda_independent) {
        *lambda_independent = (1.0 - beta) * lambda_total;
    }
    if (lambda_common_cause) {
        *lambda_common_cause = beta * lambda_total;
    }
}

/* ── MGL Model ────────────────────────────────────────────────────────────── */

double ccf_mgl_multiple_failure_probability(const iec61508_mgl_params_t *params,
                                            int k_failures, double p_single)
{
    if (!params || k_failures < 1) return 0.0;

    /* MGL model: P(k of N fail by CCF)
     * = β · ρ_k · p_single
     *
     * where:
     *   ρ_1 = 1 (single failure, trivially)
     *   ρ_2 = 1 (any CCF affects ≥2 by definition)
     *   ρ_3 = γ  (fraction affecting ≥3)
     *   ρ_4 = γ · δ  (fraction affecting ≥4)
     *   etc.
     */

    double rho = 1.0;
    for (int i = 3; i <= k_failures; i++) {
        if (i == 3) {
            rho *= params->gamma;
        } else {
            rho *= params->delta;
        }
        if (rho < 1.0e-10) break;  /* Negligible */
    }

    return params->beta * rho * p_single;
}

/* ── Alpha Factor Model ───────────────────────────────────────────────────── */

double ccf_alpha_factor(int k, int n_total, const double *alpha_values)
{
    if (!alpha_values || k < 1 || k > n_total) return 0.0;

    /* Alpha factor α_k is the probability that, given a common cause
     * failure event, exactly k of N channels fail. The total probability
     * of component failure from CCF is:
     *
     * Q_CCF = Σ_{k=1}^N α_k · Q_t
     *
     * where Q_t is the total component failure probability.
     */

    return alpha_values[k - 1];
}

/* ── Sensitivity Analysis ─────────────────────────────────────────────────── */

double ccf_sensitivity_analysis(double pfd_nominal, double beta,
                                double pfd_no_ccf)
{
    /* Compute sensitivity: how much does PFD change per 1% change in beta?
     * Sensitivity = (PFD(β·1.01) - PFD(β·0.99)) / (0.02·β·PFD_nominal)
     *
     * Simplified: using the linear decomposition
     *   PFD(β) ≈ PFD_no_ccf + β · PFD_ccf_per_beta
     *   PFD_ccf_per_beta = (PFD_nominal - PFD_no_ccf) / β
     *   Sensitivity = PFD_ccf_per_beta * β / PFD_nominal
     *              = (PFD_nominal - PFD_no_ccf) / PFD_nominal
     */

    if (pfd_nominal <= 0.0) return 0.0;
    if (beta <= 0.0) return 0.0;

    double ccf_contribution = pfd_nominal - pfd_no_ccf;
    if (ccf_contribution < 0.0) ccf_contribution = 0.0;

    return ccf_contribution / pfd_nominal;
}