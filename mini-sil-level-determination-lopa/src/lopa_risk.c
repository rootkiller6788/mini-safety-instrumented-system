/*
 * lopa_risk.c ? Risk Matrix & Tolerable Risk Criteria Implementation
 * Reference: IEC 61511-3:2016 Annex D, CCPS LOPA App.A, API RP 752/753
 *
 * Implements CCPS-aligned 5x5 risk matrix, ALARP cost-benefit analysis,
 * likelihood-to-frequency mapping, and risk acceptance criteria.
 */
#include "lopa_risk.h"
#include <string.h>
#include <math.h>
#include <stdio.h>

/* ?? Default 5x5 Risk Matrix (CCPS-aligned) ??????????????????????????????????? */
/*
 *   Likelihood ? 1         2         3         4         5
 * Severity ?     ExtrUnl   VeryUnl   Unlikely  Possible  Likely+
 *
 * Negligible:    ACC       ACC       ACC       ACC       ACC
 * Minor:         ACC       ACC       ACC       ALARP     UNDES
 * Moderate:      ACC       ALARP     ALARP     UNDES     INTOL
 * Major:         ALARP     ALARP     UNDES     INTOL     INTOL
 * Catastrophic:  ALARP     UNDES     INTOL     INTOL     INTOL
 */
static const lopa_risk_rank_t default_5x5_matrix[5][5] = {
    { RISK_ACCEPTABLE,  RISK_ACCEPTABLE,  RISK_ACCEPTABLE,  RISK_ACCEPTABLE,       RISK_ACCEPTABLE },
    { RISK_ACCEPTABLE,  RISK_ACCEPTABLE,  RISK_ACCEPTABLE,  RISK_TOLERABLE_ALARP,  RISK_UNDESIRABLE },
    { RISK_ACCEPTABLE,  RISK_TOLERABLE_ALARP, RISK_TOLERABLE_ALARP, RISK_UNDESIRABLE, RISK_INTOLERABLE },
    { RISK_TOLERABLE_ALARP, RISK_TOLERABLE_ALARP, RISK_UNDESIRABLE, RISK_INTOLERABLE, RISK_INTOLERABLE },
    { RISK_TOLERABLE_ALARP, RISK_UNDESIRABLE, RISK_INTOLERABLE, RISK_INTOLERABLE, RISK_INTOLERABLE }
};

/* ?? Likelihood bounds [yr??] ???????????????????????????????????????????????? */
static const double default_likelihood_bounds[6] = {
    1.0e-5,   /* Upper bound for Extremely Unlikely */
    1.0e-4,   /* Upper bound for Very Unlikely */
    1.0e-3,   /* Upper bound for Unlikely */
    1.0e-2,   /* Upper bound for Possible */
    1.0e-1,   /* Upper bound for Likely */
    1e10      /* Upper bound for Frequent (effectively unbound) */
};

void risk_matrix_init(lopa_risk_matrix_t *matrix, lopa_matrix_size_t size)
{
    if (!matrix) return;
    memset(matrix, 0, sizeof(lopa_risk_matrix_t));
    matrix->size = size;
    switch (size) {
        case MATRIX_5X5:
            matrix->n_severity = 5;
            matrix->n_likelihood = 5;
            for (int s = 0; s < 5; s++)
                for (int l = 0; l < 5; l++)
                    matrix->matrix[s][l] = default_5x5_matrix[s][l];
            matrix->tolerable_fatality_rate = 1.0e-5;
            matrix->tolerable_environmental_rate = 1.0e-4;
            break;
        case MATRIX_6X6:
            matrix->n_severity = 6;
            matrix->n_likelihood = 6;
            for (int s = 0; s < 6; s++)
                for (int l = 0; l < 6; l++)
                    matrix->matrix[s][l] = (s + l <= 2) ? RISK_ACCEPTABLE :
                                           (s + l <= 5) ? RISK_TOLERABLE_ALARP :
                                           (s + l <= 7) ? RISK_UNDESIRABLE :
                                           RISK_INTOLERABLE;
            matrix->tolerable_fatality_rate = 1.0e-5;
            matrix->tolerable_environmental_rate = 1.0e-4;
            break;
        case MATRIX_7X5:
        default:
            matrix->n_severity = 7;
            matrix->n_likelihood = 5;
            for (int s = 0; s < 7; s++)
                for (int l = 0; l < 5; l++)
                    matrix->matrix[s][l] = (s + l <= 3) ? RISK_ACCEPTABLE :
                                           (s + l <= 6) ? RISK_TOLERABLE_ALARP :
                                           (s + l <= 8) ? RISK_UNDESIRABLE :
                                           RISK_INTOLERABLE;
            matrix->tolerable_fatality_rate = 1.0e-5;
            matrix->tolerable_environmental_rate = 1.0e-4;
            break;
    }
    memcpy(matrix->likelihood_bounds, default_likelihood_bounds,
           sizeof(default_likelihood_bounds));
    matrix->alarp_factor = 3.0;
    matrix->disproportionality_factor = 6.0;
    matrix->is_calibrated = 1;
}

lopa_risk_rank_t risk_matrix_get_rank(const lopa_risk_matrix_t *matrix,
                                       lopa_severity_t severity,
                                       lopa_likelihood_t likelihood)
{
    if (!matrix) return RISK_INTOLERABLE;
    int s = (int)severity;
    int l = (int)likelihood;
    if (s < 0) s = 0;
    if (l < 0) l = 0;
    if (s >= matrix->n_severity) s = matrix->n_severity - 1;
    if (l >= matrix->n_likelihood) l = matrix->n_likelihood - 1;
    return matrix->matrix[s][l];
}

lopa_likelihood_t risk_likelihood_from_frequency(const lopa_risk_matrix_t *matrix,
                                                  double freq)
{
    if (!matrix) return LIKELIHOOD_FREQUENT;
    if (freq <= 0.0 || freq != freq) return LIKELIHOOD_EXTREMELY_UNLIKELY;
    for (int i = 0; i < matrix->n_likelihood - 1; i++) {
        if (freq <= matrix->likelihood_bounds[i]) {
            return (lopa_likelihood_t)i;
        }
    }
    return (lopa_likelihood_t)(matrix->n_likelihood - 1);
}

double risk_frequency_from_likelihood(const lopa_risk_matrix_t *matrix,
                                      lopa_likelihood_t likelihood)
{
    if (!matrix) return 1.0;
    int idx = (int)likelihood;
    if (idx < 0) idx = 0;
    if (idx >= matrix->n_likelihood) idx = matrix->n_likelihood - 1;
    if (idx == 0) return 3.16e-6;
    double lo = (idx == 0) ? 0.0 : matrix->likelihood_bounds[idx - 1];
    double hi = matrix->likelihood_bounds[idx];
    return sqrt(lo * hi);
}

void risk_matrix_set_tolerable_criteria(lopa_risk_matrix_t *matrix,
                                         double tolerable_fatality,
                                         double tolerable_env,
                                         double alarp_factor)
{
    if (!matrix) return;
    matrix->tolerable_fatality_rate = tolerable_fatality;
    matrix->tolerable_environmental_rate = tolerable_env;
    matrix->alarp_factor = alarp_factor;
}

int risk_is_tolerable(const lopa_risk_matrix_t *matrix,
                      lopa_severity_t sev, double freq)
{
    if (!matrix) return 0;
    lopa_likelihood_t lik = risk_likelihood_from_frequency(matrix, freq);
    lopa_risk_rank_t rank = risk_matrix_get_rank(matrix, sev, lik);
    return (rank == RISK_ACCEPTABLE || rank == RISK_TOLERABLE_ALARP) ? 1 : 0;
}

double risk_calculate_required_rrf(const lopa_risk_matrix_t *matrix,
                                    lopa_severity_t sev, double current_freq)
{
    if (!matrix) return 1.0;
    double tol = risk_get_tolerable_frequency(matrix, CONSEQUENCE_SAFETY, sev);
    if (tol <= 0.0) return 1e10;
    return lopa_safe_divide(current_freq, tol, 1e10);
}

double risk_get_tolerable_frequency(const lopa_risk_matrix_t *matrix,
                                     lopa_consequence_type_t type,
                                     lopa_severity_t sev)
{
    if (!matrix) return 1.0e-5;
    double base = 1.0e-5;
    switch (type) {
        case CONSEQUENCE_SAFETY:
            base = matrix->tolerable_fatality_rate;
            break;
        case CONSEQUENCE_ENVIRONMENTAL:
            base = matrix->tolerable_environmental_rate;
            break;
        case CONSEQUENCE_ASSET:
            base = matrix->tolerable_fatality_rate * 10.0;
            break;
        case CONSEQUENCE_PRODUCTION:
        case CONSEQUENCE_REPUTATION:
            base = matrix->tolerable_fatality_rate * 100.0;
            break;
        default:
            base = matrix->tolerable_fatality_rate;
    }
    int sev_int = (int)sev;
    double factor = pow(10.0, (double)sev_int);
    double result = base / factor;
    if (result < 1.0e-10) result = 1.0e-10;
    return result;
}

/* ?? ALARP Evaluation ???????????????????????????????????????????????????????? */

void alarp_evaluate(lopa_alarp_eval_t *eval)
{
    if (!eval) return;
    if (eval->facility_lifetime <= 0.0) eval->facility_lifetime = 20.0;

    double total_cost = eval->implementation_cost +
                        eval->annual_maintenance_cost * eval->facility_lifetime;
    double mel_reduction = eval->mel_before - eval->mel_after;
    if (mel_reduction < 0.0) mel_reduction = 0.0;

    double benefit = mel_reduction * eval->consequence_cost_per_event *
                     eval->facility_lifetime;
    double dispro_factor = 6.0;

    if (benefit <= 0.0) {
        eval->is_grossly_disproportionate = 1;
        eval->cbaf_ratio = 1e10;
        eval->benefit_cost_ratio = 0.0;
    } else {
        eval->cbaf_ratio = total_cost / (benefit * dispro_factor);
        eval->benefit_cost_ratio = benefit / total_cost;
        eval->is_grossly_disproportionate = (eval->cbaf_ratio > 1.0) ? 1 : 0;
    }
}

int alarp_is_justified(const lopa_alarp_eval_t *eval)
{
    if (!eval) return 0;
    return (eval->is_grossly_disproportionate) ? 0 : 1;
}

/* ?? String Utilities ???????????????????????????????????????????????????????? */

const char *risk_rank_name(lopa_risk_rank_t rank)
{
    switch (rank) {
        case RISK_ACCEPTABLE:      return "Acceptable";
        case RISK_TOLERABLE_ALARP: return "Tolerable (ALARP)";
        case RISK_UNDESIRABLE:     return "Undesirable";
        case RISK_INTOLERABLE:     return "Intolerable";
        default:                   return "Unknown";
    }
}

const char *likelihood_name(lopa_likelihood_t lik)
{
    switch (lik) {
        case LIKELIHOOD_EXTREMELY_UNLIKELY: return "Extremely Unlikely";
        case LIKELIHOOD_VERY_UNLIKELY:      return "Very Unlikely";
        case LIKELIHOOD_UNLIKELY:           return "Unlikely";
        case LIKELIHOOD_POSSIBLE:           return "Possible";
        case LIKELIHOOD_LIKELY:             return "Likely";
        case LIKELIHOOD_FREQUENT:           return "Frequent";
        default:                            return "Unknown";
    }
}
