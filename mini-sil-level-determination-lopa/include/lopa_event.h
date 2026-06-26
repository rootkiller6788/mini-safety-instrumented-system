/*
 * lopa_event.h ? Initiating Event & Consequence Analysis for LOPA
 * Reference: IEC 61511-3:2016 Annex F.2, CCPS LOPA Ch.3-4
 *
 * Initiating events (IEs) are the starting point of a LOPA scenario.
 * They represent failures, errors, or external events that, if unmitigated,
 * would lead to the undesired consequence.
 *
 * IE frequency estimation methods:
 *   a) Company-specific failure rate databases (preferred)
 *   b) Industry databases: OREDA, IEEE 500, CCPS CPQRA
 *   c) Fault tree analysis with component failure rates
 *   d) Expert judgment (last resort, must be documented)
 *
 * Consequence severity is assessed for each scenario consequence type,
 * considering: personnel safety, environment, asset, and reputation.
 */

#ifndef LOPA_EVENT_H
#define LOPA_EVENT_H

#include "lopa_common.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ?? Frequency Data Source ???????????????????????????????????????????????????? */
typedef enum {
    FREQ_SOURCE_COMPANY_DB     = 0,
    FREQ_SOURCE_OREDA          = 1,
    FREQ_SOURCE_IEEE_500       = 2,
    FREQ_SOURCE_CCPS_CPQRA     = 3,
    FREQ_SOURCE_EXPERT_JUDGMENT = 4,
    FREQ_SOURCE_FAULT_TREE     = 5,
    FREQ_SOURCE_LITERATURE     = 6
} lopa_freq_source_t;

/* ?? Initiating Event Structure ??????????????????????????????????????????????? */
typedef struct {
    int              event_id;
    lopa_ie_category_t category;
    char             name[LOPA_MAX_NAME_LEN];
    char             description[LOPA_MAX_DESC_LEN];
    double           frequency;
    double           freq_lower;
    double           freq_upper;
    lopa_freq_source_t source;
    int              is_credible;
    int              is_enabling_event;
    double           enabling_duration;
    double           enabling_probability;
    int              has_conditional_modifier;
    double           conditional_modifier_value;
    lopa_cm_category_t cm_category;
} lopa_ie_t;

/* ?? Consequence Structure ????????????????????????????????????????????????????? */
typedef struct {
    lopa_consequence_type_t type;
    lopa_severity_t          severity;
    char                     description[LOPA_MAX_DESC_LEN];
    double                   tolerable_frequency;
    double                   consequence_cost;
    double                   fatality_probability;
    double                   environmental_release_kg;
    int                      is_reversible;
    int                      has_offsite_impact;
} lopa_consequence_t;

/* ?? Conditional Modifier Structure ???????????????????????????????????????????? */
/*
 * Conditional modifiers (CMs) reduce the frequency of the consequence
 * given that all IPLs have failed. They account for the probability
 * that specific conditions exist at the time of the event.
 *
 * Key principle: CMs must be independent of both the initiating event
 * and all credited IPLs. They are multiplicative factors.
 */
typedef struct {
    lopa_cm_category_t category;
    double             probability;
    double             prob_lower;
    double             prob_upper;
    int                is_independent;
    int                is_credited;
    char               justification[LOPA_MAX_DESC_LEN];
} lopa_cm_t;

/**
 * ie_init ? Initialize an initiating event with safe defaults.
 * Sets frequency to 0.0 (will be flagged as not credible), all
 * modifiers to 1.0 (no modification).
 * Complexity: O(1).
 *
 * @param ie        Pointer to caller-allocated IE struct
 * @param category  IE category
 * @param name      Human-readable name
 */
void ie_init(lopa_ie_t *ie, lopa_ie_category_t category, const char *name);

/**
 * ie_set_frequency ? Set IE frequency with range validation.
 * Frequency must be ? 0. If > 1.0, interpreted as events per year
 * and accepted with a warning flag.
 * Complexity: O(1).
 *
 * @param ie        The initiating event
 * @param freq      Frequency [yr??]
 * @param lower     Lower bound (confidence interval)
 * @param upper     Upper bound (confidence interval)
 * @param source    Data source for traceability
 * @return          1 on success, 0 if frequency invalid (< 0)
 */
int ie_set_frequency(lopa_ie_t *ie, double freq, double lower, double upper,
                     lopa_freq_source_t source);

/**
 * ie_is_credible ? Determine if an initiating event is credible per
 * IEC 61511-3 criteria: frequency ? LOPA_MIN_CREDIBLE_FREQ.
 * Events below 1e-4 /yr may be screened out (but must be documented).
 * Complexity: O(1).
 *
 * @param ie  The initiating event
 * @return    1 if credible, 0 if below threshold
 */
int ie_is_credible(const lopa_ie_t *ie);

/**
 * ie_set_enabling_condition ? Attach an enabling condition to an IE.
 * Enabling conditions are necessary preconditions for the event to
 * occur (e.g., "reactor in operation", "maintenance mode").
 * Duration in hours/year is converted to probability = duration/8760.
 * Complexity: O(1).
 *
 * @param ie                The initiating event
 * @param duration_hours    Duration per year [h/yr]
 * @param description       Description of enabling condition
 * @return                  1 on success
 */
int ie_set_enabling_condition(lopa_ie_t *ie, double duration_hours,
                               const char *description);

/**
 * ie_compute_modified_frequency ? After applying enabling conditions
 * and conditional modifiers, compute the effective initiating event
 * frequency for the LOPA calculation:
 *   IE_eff = IE_freq ? enabling_probability ? conditional_modifier
 * Complexity: O(1).
 */
double ie_compute_modified_frequency(const lopa_ie_t *ie);

/**
 * consequence_init ? Initialize a consequence structure.
 * Complexity: O(1).
 *
 * @param c     Pointer to caller-allocated consequence struct
 * @param type  Consequence type (safety, environmental, etc.)
 * @param sev   Severity level
 */
void consequence_init(lopa_consequence_t *c, lopa_consequence_type_t type,
                      lopa_severity_t sev);

/**
 * consequence_set_tolerable_frequency ? Set the tolerable frequency
 * for this consequence type based on company risk criteria.
 *
 * Typical values (per CCPS):
 *   Catastrophic (multi-fatality): 1e-6 /yr
 *   Major (single fatality):       1e-5 /yr
 *   Moderate (LTI):                 1e-4 /yr
 *   Minor (first aid):              1e-3 /yr
 * Complexity: O(1).
 */
void consequence_set_tolerable_frequency(lopa_consequence_t *c, double freq);

/**
 * consequence_get_default_tolerable_frequency ? Return the typical
 * tolerable frequency for a given severity level per CCPS guidelines.
 * Complexity: O(1).
 *
 * @param sev  Severity level
 * @return     Default tolerable frequency [yr??]
 */
double consequence_get_default_tolerable_frequency(lopa_severity_t sev);

/**
 * cm_init ? Initialize a conditional modifier.
 * Complexity: O(1).
 *
 * @param cm        Pointer to caller-allocated CM struct
 * @param category  CM category (occupancy, ignition, etc.)
 * @param prob      Probability [0, 1]
 */
void cm_init(lopa_cm_t *cm, lopa_cm_category_t category, double prob);

/**
 * cm_get_default_probability ? Return default conditional modifier
 * probability for common scenarios. Based on CCPS LOPA Table 6.1.
 *
 *   Occupancy (continuous):              1.0
 *   Occupancy (remote/unattended):        0.1
 *   Ignition (continuous release):        0.5-1.0
 *   Ignition (localized release, no source): 0.1-0.3
 *   Fatality (vapor cloud explosion):     0.5
 *   Fatality (toxic release outdoor):     0.1
 *   Fatality (fire):                       0.7
 *
 * Complexity: O(1).
 *
 * @param category  CM category
 * @param scenario_prob Lower/upper bounds (must provide both or NULL)
 * @return     Default probability for generic conditions
 */
double cm_get_default_probability(lopa_cm_category_t category,
                                   double *lower, double *upper);

/**
 * cm_is_valid ? Check if a conditional modifier is valid:
 *   - Probability in [0, 1]
 *   - Independent from IE and IPLs
 *   - Justification provided
 * Complexity: O(1).
 */
int cm_is_valid(const lopa_cm_t *cm);

/**
 * cm_compute_aggregate ? Multiply all conditional modifier probabilities.
 * Used for scenarios with multiple conditional modifiers.
 * Complexity: O(N).
 *
 * @param cms     Array of CM pointers
 * @param n_cms   Number of CMs
 * @return        Product of probabilities
 */
double cm_compute_aggregate(const lopa_cm_t *const *cms, int n_cms);

/**
 * ie_category_name ? Return string name for an IE category.
 * Complexity: O(1).
 */
const char *ie_category_name(lopa_ie_category_t cat);

/**
 * severity_name ? Return string name for severity level.
 * Complexity: O(1).
 */
const char *severity_name(lopa_severity_t sev);

/**
 * cm_category_name ? Return string name for CM category.
 * Complexity: O(1).
 */
const char *cm_category_name(lopa_cm_category_t cat);

/**
 * ie_get_typical_frequency — Look up typical IE frequency from
 * industry database (CCPS CPQRA / OREDA).
 * Complexity: O(1).
 */
double ie_get_typical_frequency(lopa_ie_category_t cat,
                                 double *lower, double *upper);

#ifdef __cplusplus
}
#endif

#endif /* LOPA_EVENT_H */
