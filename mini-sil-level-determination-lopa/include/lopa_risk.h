/*
 * lopa_risk.h ? Risk Criteria, Risk Matrix, and Tolerable Risk for LOPA
 * Reference: IEC 61511-3:2016 Annex D, CCPS LOPA App.A, API RP 752/753
 *
 * LOPA requires a defined tolerable risk criterion to determine whether
 * additional risk reduction (SIF) is needed. This module provides:
 *
 *   1. Risk matrix construction (5?5, 6?6, 7?5 ? company-configurable)
 *   2. Tolerable frequency per severity category
 *   3. ALARP region determination
 *   4. Risk ranking and prioritization
 *   5. Cost-benefit analysis for ALARP demonstration
 *
 * Key concept: The risk matrix maps consequence severity vs. likelihood
 * to a risk rank. Each cell has an associated required action:
 *   - Intolerable: Must reduce risk regardless of cost
 *   - ALARP: Reduce risk unless cost is grossly disproportionate
 *   - Broadly Acceptable: No further action needed
 */

#ifndef LOPA_RISK_H
#define LOPA_RISK_H

#include "lopa_common.h"
#include "lopa_event.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ?? Risk Rank ????????????????????????????????????????????????????????????????? */
typedef enum {
    RISK_ACCEPTABLE         = 0,  /* No action required */
    RISK_TOLERABLE_ALARP    = 1,  /* Reduce if cost-effective */
    RISK_UNDESIRABLE        = 2,  /* Must reduce or justify */
    RISK_INTOLERABLE        = 3   /* Must reduce regardless of cost */
} lopa_risk_rank_t;

/* ?? Risk Matrix Dimensions ???????????????????????????????????????????????????? */
typedef enum {
    MATRIX_5X5 = 0,  /* 5 severity ? 5 likelihood */
    MATRIX_6X6 = 1,  /* 6 severity ? 6 likelihood */
    MATRIX_7X5 = 2   /* 7 severity ? 5 likelihood (API RP 752) */
} lopa_matrix_size_t;

/* ?? Likelihood Category ?????????????????????????????????????????????????????? */
/*
 * Likelihood is typically binned by orders of magnitude.
 * These align with typical company risk matrices.
 */
typedef enum {
    LIKELIHOOD_EXTREMELY_UNLIKELY = 0,  /* < 1e-5 /yr */
    LIKELIHOOD_VERY_UNLIKELY      = 1,  /* 1e-5 to 1e-4 /yr */
    LIKELIHOOD_UNLIKELY           = 2,  /* 1e-4 to 1e-3 /yr */
    LIKELIHOOD_POSSIBLE           = 3,  /* 1e-3 to 1e-2 /yr */
    LIKELIHOOD_LIKELY             = 4,  /* 1e-2 to 1e-1 /yr */
    LIKELIHOOD_FREQUENT           = 5   /* ? 1e-1 /yr */
} lopa_likelihood_t;

/* ?? Risk Matrix Configuration ?????????????????????????????????????????????????? */
/*
 * A configurable risk matrix that maps (severity, likelihood) ? risk rank.
 * Each company may have its own calibrated matrix.
 */
typedef struct {
    lopa_matrix_size_t size;
    int                n_severity;
    int                n_likelihood;
    lopa_risk_rank_t   matrix[7][6];
    double             likelihood_bounds[7];
    double             tolerable_fatality_rate;
    double             tolerable_environmental_rate;
    double             alarp_factor;
    double             disproportionality_factor;
    int                is_calibrated;
    char               calibration_reference[LOPA_MAX_DESC_LEN];
} lopa_risk_matrix_t;

/* ?? ALARP Evaluation ?????????????????????????????????????????????????????????? */
/*
 * ALARP (As Low As Reasonably Practicable) evaluation determines whether
 * the cost of additional risk reduction is justified relative to the
 * safety benefit.
 *
 * CBAF = Cost / (Benefit ? Disproportionality_Factor)
 *
 * Where:
 *   Cost     = lifecycle cost of the additional IPL/SIF
 *   Benefit  = (MEL_current - MEL_target) ? Consequence_Cost ? Facility_Lifetime
 *   Disproportionality_Factor: 1 for broadly acceptable, up to 10 for high risk
 */
typedef struct {
    double implementation_cost;
    double annual_maintenance_cost;
    double consequence_cost_per_event;
    double mel_before;
    double mel_after;
    double facility_lifetime;
    int    is_grossly_disproportionate;
    double cbaf_ratio;
    double benefit_cost_ratio;
} lopa_alarp_eval_t;

/* ?? Risk Criteria Functions ?????????????????????????????????????????????????? */

/**
 * risk_matrix_init ? Initialize a standard 5?5 risk matrix with default
 * CCPS-aligned risk ranking.
 *
 * Default matrix layout (severity rows ? likelihood columns):
 *   Intolerable:       catastrophic ? all, major ? likely+
 *   Undesirable:       major ? possible, moderate ? likely+
 *   Tolerable (ALARP): moderate ? unlikely+, minor ? possible+
 *   Acceptable:        negligible ? all, minor ? unlikely-
 *
 * Complexity: O(n_sev ? n_lik).
 *
 * @param matrix  Pointer to caller-allocated matrix struct
 * @param size    Matrix dimensions (5?5, 6?6, 7?5)
 */
void risk_matrix_init(lopa_risk_matrix_t *matrix, lopa_matrix_size_t size);

/**
 * risk_matrix_get_rank ? Look up the risk rank for a specific
 * (severity, likelihood) pair from the risk matrix.
 * Complexity: O(1).
 *
 * @param matrix     The calibrated risk matrix
 * @param severity   Severity level
 * @param likelihood Likelihood category
 * @return           Risk rank for this cell
 */
lopa_risk_rank_t risk_matrix_get_rank(const lopa_risk_matrix_t *matrix,
                                       lopa_severity_t severity,
                                       lopa_likelihood_t likelihood);

/**
 * risk_likelihood_from_frequency ? Map an event frequency [yr??] to
 * a likelihood category using the matrix's likelihood bounds.
 * Complexity: O(1).
 *
 * @param matrix   The risk matrix (provides bounds)
 * @param freq     Event frequency [yr??]
 * @return         Likelihood category
 */
lopa_likelihood_t risk_likelihood_from_frequency(const lopa_risk_matrix_t *matrix,
                                                  double freq);

/**
 * risk_frequency_from_likelihood ? Return the representative frequency
 * (geometric mean of bounds) for a likelihood category.
 * Complexity: O(1).
 *
 * @param matrix      The risk matrix
 * @param likelihood  Likelihood category
 * @return            Representative frequency [yr??]
 */
double risk_frequency_from_likelihood(const lopa_risk_matrix_t *matrix,
                                      lopa_likelihood_t likelihood);

/**
 * risk_matrix_set_tolerable_criteria ? Programmatically set the tolerable
 * risk criteria for the matrix.
 * Complexity: O(1).
 *
 * @param matrix              The risk matrix
 * @param tolerable_fatality  Tolerable fatality rate [yr??]
 * @param tolerable_env       Tolerable environmental release rate [yr??]
 * @param alarp_factor        ALARP factor for cost-effectiveness analysis
 */
void risk_matrix_set_tolerable_criteria(lopa_risk_matrix_t *matrix,
                                         double tolerable_fatality,
                                         double tolerable_env,
                                         double alarp_factor);

/**
 * risk_is_tolerable ? Determine if a given (severity, frequency) combination
 * is tolerable per the risk matrix criteria.
 *
 * Algorithm:
 *   1. Map frequency to likelihood category
 *   2. Look up risk rank
 *   3. Tolerable if rank = ACCEPTABLE or TOLERABLE_ALARP
 *
 * Complexity: O(1).
 *
 * @param matrix   The risk matrix
 * @param sev      Consequence severity
 * @param freq     Mitigated event frequency [yr??]
 * @return         1 if tolerable, 0 if risk reduction required
 */
int risk_is_tolerable(const lopa_risk_matrix_t *matrix,
                      lopa_severity_t sev, double freq);

/**
 * risk_calculate_required_rrf ? Determine the Risk Reduction Factor
 * required to bring a given frequency down to the tolerable level.
 *
 * RRF = current_frequency / tolerable_frequency
 *
 * If tolerable_frequency = 0: returns large value (>= 1e10).
 * Complexity: O(1).
 *
 * @param matrix         The risk matrix
 * @param sev            Consequence severity
 * @param current_freq   Current (mitigated) event frequency [yr??]
 * @return               Required RRF
 */
double risk_calculate_required_rrf(const lopa_risk_matrix_t *matrix,
                                    lopa_severity_t sev, double current_freq);

/**
 * risk_get_tolerable_frequency ? Get the tolerable frequency for a given
 * consequence type and severity from the matrix calibration.
 * Complexity: O(1).
 *
 * @param matrix  The risk matrix
 * @param type    Consequence type
 * @param sev     Severity level
 * @return        Tolerable frequency [yr??]
 */
double risk_get_tolerable_frequency(const lopa_risk_matrix_t *matrix,
                                     lopa_consequence_type_t type,
                                     lopa_severity_t sev);

/* ?? ALARP Functions ?????????????????????????????????????????????????????????? */

/**
 * alarp_evaluate ? Perform ALARP cost-benefit evaluation for an
 * additional IPL or SIF.
 *
 * Formula:
 *   Total Cost = Implementation + (Annual_Maintenance ? Facility_Lifetime)
 *   Benefit = (MEL_before - MEL_after) ? Consequence_Cost ? Facility_Lifetime
 *   CBAF = Total_Cost / (Benefit ? Disproportionality_Factor)
 *
 * If CBAF > 1: cost is grossly disproportionate ? risk is ALARP.
 * If CBAF ? 1: cost is justified ? implement the measure.
 *
 * Reference: HSE (UK) "Principles and guidelines to assist HSE in its
 * judgements that duty-holders have reduced risk as low as reasonably
 * practicable."
 *
 * Complexity: O(1).
 *
 * @param eval  Pointer to populated evaluation struct (modified in-place)
 */
void alarp_evaluate(lopa_alarp_eval_t *eval);

/**
 * alarp_is_justified ? Quick check: is the additional safety measure
 * justified per ALARP principles?
 * Returns 1 if CBAF ? 1 (justified), 0 if grossly disproportionate.
 * Complexity: O(1).
 *
 * @param eval  Evaluated ALARP struct
 * @return      1 if justified, 0 if excessive cost
 */
int alarp_is_justified(const lopa_alarp_eval_t *eval);

/**
 * risk_rank_name ? Return string for risk rank.
 * Complexity: O(1).
 */
const char *risk_rank_name(lopa_risk_rank_t rank);

/**
 * likelihood_name ? Return string for likelihood category.
 * Complexity: O(1).
 */
const char *likelihood_name(lopa_likelihood_t lik);

#ifdef __cplusplus
}
#endif

#endif /* LOPA_RISK_H */
