/*
 * iec61511_hazard.c ? Process Hazard Analysis Implementation
 * Reference: IEC 61511-1:2016 Clause 8; IEC 61511-3:2016 Clause 5
 *
 * Implements process hazard analysis (PHA) supporting HAZOP methodology
 * for SIL determination in process industry safety systems.
 */

#include "iec61511_hazard.h"
#include "iec61511_lopa.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ?? PHA Initialization ???????????????????????????????????????????????????????? */

void iec61511_hazard_init(iec61511_hazard_analysis_t *ha,
                          const char *facility, const char *pnd)
{
    if (!ha) return;
    memset(ha, 0, sizeof(*ha));

    if (facility) {
        strncpy(ha->facility, facility, sizeof(ha->facility) - 1);
    }
    if (pnd) {
        strncpy(ha->pnd_number, pnd, sizeof(ha->pnd_number) - 1);
    }
}

int iec61511_hazard_add_node(iec61511_hazard_analysis_t *ha,
                             const char *node)
{
    if (!ha || !node) return -1;
    if (ha->num_nodes >= 10) return -1;

    strncpy(ha->node_list[ha->num_nodes], node, 63);
    ha->node_list[ha->num_nodes][63] = '\0';

    return ha->num_nodes++;
}

int iec61511_hazard_add_deviation(iec61511_hazard_analysis_t *ha,
                                  const iec61511_hazard_deviation_t *dev)
{
    if (!ha || !dev) return -1;

    /* Check capacity and reallocate */
    if (ha->num_deviations >= ha->capacity_deviations) {
        int new_cap = (ha->capacity_deviations == 0)
                     ? 8 : ha->capacity_deviations * 2;
        iec61511_hazard_deviation_t *new_arr = realloc(
            ha->deviations,
            (size_t)new_cap * sizeof(iec61511_hazard_deviation_t));
        if (!new_arr) return -1;

        ha->deviations = new_arr;
        ha->capacity_deviations = new_cap;
    }

    ha->deviations[ha->num_deviations] = *dev;
    return ha->num_deviations++;
}

iec61511_risk_category_t iec61511_hazard_risk_category(
    iec61511_likelihood_t likelihood,
    iec61511_severity_level_t severity)
{
    /* 5?5 Risk Matrix common in process industry
     *
     *          Severity ?
     * Like?    Negl(1) Minor(2) Mod(3) Major(4) Catast(5)
     * Rare(1)      L       L       M       M        H
     * Unlike(2)    L       L       M       H        H
     * Possib(3)    L       M       M       H        I
     * Likely(4)    M       M       H       I        I
     * Freqnt(5)    M       H       H       I        I
     *
     * L = Low (accept), M = Medium (ALARP), H = High (reduce),
     * I = Intolerable (must eliminate)
     */
    int risk_score = (int)likelihood * (int)severity;

    if (risk_score <= 4) {
        return IEC61511_RISK_LOW;
    } else if (risk_score <= 8) {
        return IEC61511_RISK_MEDIUM;

    } else if (risk_score <= 15) {
        return IEC61511_RISK_HIGH;
    } else {
        return IEC61511_RISK_INTOLERABLE;
    }
}

void iec61511_hazard_evaluate(iec61511_hazard_deviation_t *dev)
{
    if (!dev) return;

    /* Determine inherent risk category (no safeguards) */
    dev->risk_category = iec61511_hazard_risk_category(
        dev->likelihood, dev->severity);

    /* Assess residual risk after existing safeguards (IPLs) */
    dev->residual_severity   = dev->severity;  /* Severity unchanged */
    /* Likelihood reduced by existing IPLs:
     * Each effective IPL reduces likelihood by one level (approx).
     * Very rough heuristic ? real LOPA uses quantitative PFDs. */
    int eff_ipls = dev->num_existing_ipls;
    if (eff_ipls > 4) eff_ipls = 4;  /* Max 4-level reduction */
    int res_lik = (int)dev->likelihood - eff_ipls;
    if (res_lik < 1) res_lik = 1;  /* Floor at Rare */

    dev->residual_likelihood = (iec61511_likelihood_t)res_lik;
    dev->residual_risk = iec61511_hazard_risk_category(
        dev->residual_likelihood, dev->residual_severity);

    /* Determine if a SIF is needed:
     * SIF required if residual risk is HIGH or INTOLERABLE.
     * For MEDIUM risk, ALARP demonstration may require SIF. */
    if (dev->residual_risk == IEC61511_RISK_INTOLERABLE) {
        dev->sif_required  = 1;
        dev->required_sil  = IEC61511_SIL_3;
        snprintf(dev->sif_recommendation, sizeof(dev->sif_recommendation),
                 "SIF required. Recommend SIL 3 with 2oo3 voting.");
    } else if (dev->residual_risk == IEC61511_RISK_HIGH) {
        dev->sif_required  = 1;
        dev->required_sil  = IEC61511_SIL_2;
        snprintf(dev->sif_recommendation, sizeof(dev->sif_recommendation),
                 "SIF required. Recommend SIL 2 with 1oo2 voting.");
    } else if (dev->residual_risk == IEC61511_RISK_MEDIUM) {
        /* ALARP: may need SIF depending on cost/benefit */
        dev->sif_required  = 0;
        dev->required_sil  = IEC61511_SIL_1;
        snprintf(dev->sif_recommendation, sizeof(dev->sif_recommendation),
                 "ALARP region. Consider SIL 1 SIF or enhanced BPCS alarm.");
    } else {
        /* RISK_LOW: acceptable */
        dev->sif_required  = 0;
        dev->required_sil  = IEC61511_SIL_NONE;
        snprintf(dev->sif_recommendation, sizeof(dev->sif_recommendation),
                 "Risk acceptable. No SIF required.");
    }
}

int iec61511_hazard_count_sif_required(const iec61511_hazard_analysis_t *ha)
{
    if (!ha) return 0;

    int count = 0;
    for (int i = 0; i < ha->num_deviations; i++) {
        if (ha->deviations[i].sif_required) {
            count++;
        }
    }
    return count;
}

void iec61511_hazard_free(iec61511_hazard_analysis_t *ha)
{
    if (!ha) return;
    free(ha->deviations);
    ha->deviations = NULL;
    ha->num_deviations = 0;
    ha->capacity_deviations = 0;
}
