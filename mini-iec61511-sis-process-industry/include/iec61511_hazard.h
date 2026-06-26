/*
 * iec61511_hazard.h ? Process Hazard Analysis for SIS
 * Reference: IEC 61511-1:2016, Clause 8; IEC 61511-3:2016 Clause 5
 *
 * Process Hazard Analysis (PHA) is the foundation of SIS design.
 * Methods include HAZOP (Hazard and Operability Study), What-If,
 * Checklist, FMEA, and Fault Tree Analysis.
 *
 * This module models:
 *   HAZOP Nodes and Deviations
 *   Hazard consequence classification
 *   Risk ranking per process industry practice
 *   Mapping from PHA findings to SIF requirements
 *
 * Risk Matrix: 5?5 matrix common in process industry
 *   Likelihood: 1 (Rare) to 5 (Frequent)
 *   Severity:   1 (Negligible) to 5 (Catastrophic)
 *   Risk = Likelihood ? Severity
 */

#ifndef IEC61511_HAZARD_H
#define IEC61511_HAZARD_H

#include "iec61511_sil.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ?? HAZOP Guide Word ??????????????????????????????????????????????????????? */
typedef enum {
    IEC61511_GUIDE_NO,          /* NO flow / NO level */
    IEC61511_GUIDE_MORE,        /* MORE flow / MORE pressure */
    IEC61511_GUIDE_LESS,        /* LESS flow / LESS level */
    IEC61511_GUIDE_REVERSE,     /* REVERSE flow */
    IEC61511_GUIDE_AS_WELL_AS,  /* Composition / contamination */
    IEC61511_GUIDE_PART_OF,     /* Change in component concentration */
    IEC61511_GUIDE_OTHER_THAN    /* Unusual operation */
} iec61511_guide_word_t;

/* ?? Risk Likelihood Level ????????????????????????????????????????????????? */
typedef enum {
    IEC61511_LIKELIHOOD_RARE       = 1,  /* < 1 per 1000 years */
    IEC61511_LIKELIHOOD_UNLIKELY   = 2,  /* 1 per 100-1000 years */
    IEC61511_LIKELIHOOD_POSSIBLE   = 3,  /* 1 per 10-100 years */
    IEC61511_LIKELIHOOD_LIKELY     = 4,  /* 1 per 1-10 years */
    IEC61511_LIKELIHOOD_FREQUENT   = 5   /* > 1 per year */
} iec61511_likelihood_t;

/* ?? Risk Severity Level ??????????????????????????????????????????????????? */
typedef enum {
    IEC61511_SEVERITY_LEVEL_NEGLIGIBLE    = 1,  /* Minor injury, no lost time */
    IEC61511_SEVERITY_LEVEL_MINOR         = 2,  /* Medical treatment, minor release */
    IEC61511_SEVERITY_LEVEL_MODERATE      = 3,  /* Lost time injury, confined release */
    IEC61511_SEVERITY_LEVEL_MAJOR         = 4,  /* Major injury, significant release */
    IEC61511_SEVERITY_LEVEL_CATASTROPHIC  = 5   /* Fatality, major offsite release */
} iec61511_severity_level_t;

/* ?? Risk Category ????????????????????????????????????????????????????????? */
typedef enum {
    IEC61511_RISK_LOW,          /* Acceptable, no action */
    IEC61511_RISK_MEDIUM,       /* ALARP (As Low As Reasonably Practicable) */
    IEC61511_RISK_HIGH,         /* Requires risk reduction */
    IEC61511_RISK_INTOLERABLE   /* Unacceptable under any circumstances */
} iec61511_risk_category_t;

/* ?? Hazard Deviations (HAZOP scenario) ???????????????????????????????????? */
typedef struct {
    char                        node[64];        /* P&ID node reference */
    char                        parameter[64];   /* Flow, Pressure, Level, Temperature, etc. */
    iec61511_guide_word_t       guide_word;
    char                        cause[256];      /* Possible cause */
    char                        consequence[256]; /* Consequence without safeguards */
    iec61511_likelihood_t       likelihood;
    iec61511_severity_level_t   severity;
    iec61511_risk_category_t    risk_category;
    /* IPLs reducing risk (existing safeguards) */
    int                         num_existing_ipls;
    char                        existing_ipls[8][128];
    /* Residual risk after existing safeguards */
    iec61511_likelihood_t       residual_likelihood;
    iec61511_severity_level_t   residual_severity;
    iec61511_risk_category_t    residual_risk;
    /* Does this hazard require a SIF? */
    int                         sif_required;
    iec61511_sil_level_t        required_sil;
    char                        sif_recommendation[256];
} iec61511_hazard_deviation_t;

/* ?? Process Hazard Analysis Record ???????????????????????????????????????? */
typedef struct {
    char                        facility[128];    /* Facility / unit name */
    char                        pnd_number[64];    /* P&ID drawing number */
    char                        team_leader[64];
    char                        node_list[10][64]; /* HAZOP nodes */
    int                         num_nodes;
    iec61511_hazard_deviation_t *deviations;
    int                         num_deviations;
    int                         capacity_deviations;
} iec61511_hazard_analysis_t;

/* ?? Hazard Analysis Functions ????????????????????????????????????????????? */

/**
 * iec61511_hazard_init ? Initialize a PHA record.
 * Complexity: O(1).
 * @param ha       Hazard analysis record
 * @param facility Facility name
 * @param pnd      P&ID drawing number
 */
void iec61511_hazard_init(iec61511_hazard_analysis_t *ha,
                          const char *facility, const char *pnd);

/**
 * iec61511_hazard_add_node ? Add a HAZOP node.
 * Complexity: O(1).
 * @param ha       Hazard analysis record
 * @param node     Node name/reference
 * @return         Index of added node, -1 if no capacity
 */
int iec61511_hazard_add_node(iec61511_hazard_analysis_t *ha,
                             const char *node);

/**
 * iec61511_hazard_add_deviation ? Add a hazard deviation to the analysis.
 * Complexity: O(1) amortized (may realloc).
 * @param ha       Hazard analysis record
 * @param dev      Deviation (copied into record)
 * @return         Index of added deviation, -1 on error
 */
int iec61511_hazard_add_deviation(iec61511_hazard_analysis_t *ha,
                                  const iec61511_hazard_deviation_t *dev);

/**
 * iec61511_hazard_risk_category ? Determine risk category from
 * likelihood and severity per 5?5 risk matrix.
 * Complexity: O(1).
 * @param likelihood  Risk likelihood
 * @param severity    Risk severity level
 * @return            Risk category
 */
iec61511_risk_category_t iec61511_hazard_risk_category(
    iec61511_likelihood_t likelihood,
    iec61511_severity_level_t severity);

/**
 * iec61511_hazard_evaluate ? Evaluate a deviation: assess risk,
 * determine if SIF is needed, recommend SIL.
 * Complexity: O(n_ipls) for the deviation.
 * @param dev      Deviation to evaluate (updated in-place)
 */
void iec61511_hazard_evaluate(iec61511_hazard_deviation_t *dev);

/**
 * iec61511_hazard_count_sif_required ? Count number of deviations
 * that require a SIF.
 * Complexity: O(n_deviations).
 * @param ha       Hazard analysis record
 * @return         Count of SIF-requiring deviations
 */
int iec61511_hazard_count_sif_required(const iec61511_hazard_analysis_t *ha);

/**
 * iec61511_hazard_free ? Free dynamically allocated resources.
 * Complexity: O(1).
 * @param ha       Hazard analysis record
 */
void iec61511_hazard_free(iec61511_hazard_analysis_t *ha);

#ifdef __cplusplus
}
#endif

#endif /* IEC61511_HAZARD_H */
