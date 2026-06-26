/*
 * lopa_event.c ? Initiating Event & Consequence Implementation
 * Reference: IEC 61511-3:2016 Annex F.2, CCPS LOPA Ch.3-4
 *
 * Implements IE frequency estimation, credibility screening,
 * consequence severity assignment, and conditional modifier management.
 */
#include "lopa_event.h"
#include "lopa_common.h"
#include <string.h>
#include <math.h>

/* ?? Typical IE frequencies from industry data (CCPS CPQRA, OREDA) ???????????? */
/*
 * These are representative generic failure frequencies per year.
 * Site-specific data should be used when available.
 * Source: CCPS "Guidelines for Initiating Events and IPLs in LOPA" (2014).
 */
static const struct {
    lopa_ie_category_t cat;
    const char *description;
    double typical_freq;
    double freq_lower;
    double freq_upper;
} ie_freq_library[] = {
    { IE_GENERIC_FAILURE,      "Generic equipment failure",              5.0e-2,  1.0e-2,  1.0e-1 },
    { IE_CONTROL_LOOP_FAILURE, "BPCS control loop failure",              1.0e-1,  1.0e-2,  1.0e0  },
    { IE_HUMAN_ERROR,          "Operator error (routine operation)",      1.0e-1,  1.0e-2,  1.0e0  },
    { IE_EXTERNAL_EVENT,       "Loss of power (grid failure)",            1.0e-1,  1.0e-2,  1.0e0  },
    { IE_PROCESS_UPSET,        "Loss of cooling water",                  1.0e-1,  5.0e-2,  2.0e-1 },
    { IE_UTILITY_FAILURE,      "Instrument air failure",                 5.0e-2,  1.0e-2,  1.0e-1 },
    { IE_ISOLATION_FAILURE,    "Block valve leak-through",               1.0e-2,  1.0e-3,  5.0e-2 },
    { IE_OTHER,                "Other initiating event",                 1.0e-2,  1.0e-4,  1.0e-1 }
};
#define IE_LIB_SIZE (sizeof(ie_freq_library) / sizeof(ie_freq_library[0]))

void ie_init(lopa_ie_t *ie, lopa_ie_category_t category, const char *name)
{
    if (!ie) return;
    memset(ie, 0, sizeof(lopa_ie_t));
    ie->category = category;
    if (name) {
        strncpy(ie->name, name, LOPA_MAX_NAME_LEN - 1);
        ie->name[LOPA_MAX_NAME_LEN - 1] = '\0';
    }
    ie->frequency = 0.0;
    ie->freq_lower = 0.0;
    ie->freq_upper = 0.0;
    ie->source = FREQ_SOURCE_COMPANY_DB;
    ie->is_credible = 0;
    ie->is_enabling_event = 0;
    ie->enabling_duration = 0.0;
    ie->enabling_probability = 1.0;
    ie->has_conditional_modifier = 0;
    ie->conditional_modifier_value = 1.0;
    ie->cm_category = CM_OCCUPANCY;
    ie->event_id = (int)category;
}

int ie_set_frequency(lopa_ie_t *ie, double freq, double lower, double upper,
                     lopa_freq_source_t source)
{
    if (!ie) return 0;
    if (freq < 0.0 || freq != freq) return 0;
    ie->frequency = freq;
    ie->freq_lower = (lower >= 0.0 && lower <= freq) ? lower : freq * 0.3;
    ie->freq_upper = (upper >= freq) ? upper : freq * 3.0;
    ie->source = source;
    ie->is_credible = (freq >= LOPA_MIN_CREDIBLE_FREQ) ? 1 : 0;
    return 1;
}

int ie_is_credible(const lopa_ie_t *ie)
{
    if (!ie) return 0;
    return (ie->frequency >= LOPA_MIN_CREDIBLE_FREQ) ? 1 : 0;
}

int ie_set_enabling_condition(lopa_ie_t *ie, double duration_hours,
                               const char *description)
{
    if (!ie) return 0;
    if (duration_hours < 0.0 || duration_hours > 8760.0) return 0;
    ie->is_enabling_event = 1;
    ie->enabling_duration = duration_hours;
    ie->enabling_probability = duration_hours / 8760.0;
    if (ie->enabling_probability > 1.0) ie->enabling_probability = 1.0;
    if (description) {
        strncpy(ie->description, description, LOPA_MAX_DESC_LEN - 1);
        ie->description[LOPA_MAX_DESC_LEN - 1] = '\0';
    }
    return 1;
}

double ie_compute_modified_frequency(const lopa_ie_t *ie)
{
    if (!ie) return 0.0;
    if (ie->frequency <= 0.0) return 0.0;
    double mod_prob = 1.0;
    if (ie->is_enabling_event) {
        mod_prob *= ie->enabling_probability;
    }
    if (ie->has_conditional_modifier) {
        mod_prob *= ie->conditional_modifier_value;
    }
    double result = ie->frequency * mod_prob;
    if (result < 0.0) result = 0.0;
    return result;
}

void consequence_init(lopa_consequence_t *c, lopa_consequence_type_t type,
                      lopa_severity_t sev)
{
    if (!c) return;
    memset(c, 0, sizeof(lopa_consequence_t));
    c->type = type;
    c->severity = sev;
    c->tolerable_frequency = consequence_get_default_tolerable_frequency(sev);
    c->consequence_cost = 0.0;
    c->fatality_probability = 0.0;
    c->environmental_release_kg = 0.0;
    c->is_reversible = 0;
    c->has_offsite_impact = 0;
}

void consequence_set_tolerable_frequency(lopa_consequence_t *c, double freq)
{
    if (!c) return;
    if (freq < 0.0 || freq != freq) return;
    c->tolerable_frequency = freq;
}

double consequence_get_default_tolerable_frequency(lopa_severity_t sev)
{
    switch (sev) {
        case SEVERITY_NEGLIGIBLE:   return 1.0e-3;
        case SEVERITY_MINOR:        return 1.0e-4;
        case SEVERITY_MODERATE:     return 1.0e-5;
        case SEVERITY_MAJOR:        return 1.0e-5;
        case SEVERITY_CATASTROPHIC: return 1.0e-6;
        default:                    return 1.0e-5;
    }
}

void cm_init(lopa_cm_t *cm, lopa_cm_category_t category, double prob)
{
    if (!cm) return;
    memset(cm, 0, sizeof(lopa_cm_t));
    cm->category = category;
    if (prob < 0.0) prob = 0.0;
    if (prob > 1.0) prob = 1.0;
    cm->probability = prob;
    cm->prob_lower = prob * 0.5;
    cm->prob_upper = prob * 2.0;
    if (cm->prob_upper > 1.0) cm->prob_upper = 1.0;
    cm->is_independent = 0;
    cm->is_credited = 1;
}

double cm_get_default_probability(lopa_cm_category_t category,
                                   double *lower, double *upper)
{
    switch (category) {
        case CM_OCCUPANCY:
            if (lower) *lower = 0.1;
            if (upper) *upper = 1.0;
            return 1.0;
        case CM_IGNITION:
            if (lower) *lower = 0.1;
            if (upper) *upper = 0.7;
            return 0.3;
        case CM_FATALITY:
            if (lower) *lower = 0.1;
            if (upper) *upper = 0.7;
            return 0.5;
        case CM_ESCAPE_EVACUATION:
            if (lower) *lower = 0.01;
            if (upper) *upper = 0.5;
            return 0.1;
        case CM_DETECTION:
            if (lower) *lower = 0.05;
            if (upper) *upper = 0.5;
            return 0.2;
        case CM_CONTAINMENT:
            if (lower) *lower = 0.01;
            if (upper) *upper = 0.5;
            return 0.1;
        default:
            if (lower) *lower = 0.0;
            if (upper) *upper = 1.0;
            return 1.0;
    }
}

int cm_is_valid(const lopa_cm_t *cm)
{
    if (!cm) return 0;
    if (cm->probability < 0.0 || cm->probability > 1.0) return 0;
    if (cm->probability != cm->probability) return 0;
    if (!cm->is_independent) return 0;
    return 1;
}

double cm_compute_aggregate(const lopa_cm_t *const *cms, int n_cms)
{
    double product = 1.0;
    for (int i = 0; i < n_cms; i++) {
        if (cms[i] && cms[i]->is_credited) {
            double p = cms[i]->probability;
            if (p < 0.0) p = 0.0;
            if (p > 1.0) p = 1.0;
            product *= p;
        }
    }
    return product;
}

const char *ie_category_name(lopa_ie_category_t cat)
{
    switch (cat) {
        case IE_GENERIC_FAILURE:      return "Generic Equipment Failure";
        case IE_CONTROL_LOOP_FAILURE: return "BPCS Control Loop Failure";
        case IE_HUMAN_ERROR:          return "Human Error";
        case IE_EXTERNAL_EVENT:       return "External Event";
        case IE_PROCESS_UPSET:        return "Process Upset";
        case IE_UTILITY_FAILURE:      return "Utility Failure";
        case IE_ISOLATION_FAILURE:    return "Isolation Failure";
        case IE_OTHER:                return "Other";
        default:                      return "Unknown";
    }
}

const char *severity_name(lopa_severity_t sev)
{
    switch (sev) {
        case SEVERITY_NEGLIGIBLE:   return "Negligible";
        case SEVERITY_MINOR:        return "Minor";
        case SEVERITY_MODERATE:     return "Moderate";
        case SEVERITY_MAJOR:        return "Major";
        case SEVERITY_CATASTROPHIC: return "Catastrophic";
        default:                    return "Unknown";
    }
}

const char *cm_category_name(lopa_cm_category_t cat)
{
    switch (cat) {
        case CM_OCCUPANCY:          return "Occupancy";
        case CM_IGNITION:           return "Ignition Probability";
        case CM_FATALITY:           return "Fatality Probability";
        case CM_ESCAPE_EVACUATION:  return "Escape/Evacuation Failure";
        case CM_DETECTION:          return "Detection Failure";
        case CM_CONTAINMENT:        return "Containment Failure";
        default:                    return "Unknown";
    }
}

double ie_get_typical_frequency(lopa_ie_category_t cat,
                                 double *lower, double *upper)
{
    for (size_t i = 0; i < IE_LIB_SIZE; i++) {
        if (ie_freq_library[i].cat == cat) {
            if (lower) *lower = ie_freq_library[i].freq_lower;
            if (upper) *upper = ie_freq_library[i].freq_upper;
            return ie_freq_library[i].typical_freq;
        }
    }
    if (lower) *lower = 1.0e-4;
    if (upper) *upper = 1.0;
    return 0.01;
}
