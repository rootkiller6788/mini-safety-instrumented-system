/*
 * iec61511_lopa.c ? Layer of Protection Analysis Implementation
 * Reference: IEC 61511-1:2016 Clause 8; IEC 61511-3:2016 Annex A
 *
 * Implements LOPA (Layer of Protection Analysis) for determining
 * required SIL levels in process industry applications.
 *
 * Core LOPA Equation:
 *   f_mitigated = f_initiating ? ? PFD_IPL_i ? P_conditional
 *
 * Where:
 *   f_mitigated ? f_tolerable ? risk is ALARP
 *   Otherwise ? SIF with required PFD = f_tolerable / f_unmitigated
 *              is needed to close the gap.
 */

#include "iec61511_lopa.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* ?? Initialization ???????????????????????????????????????????????????????????? */

void iec61511_lopa_init(iec61511_lopa_t *lopa,
                        const char *hazop, const char *node)
{
    if (!lopa) return;
    memset(lopa, 0, sizeof(*lopa));

    if (hazop) {
        strncpy(lopa->hazop_id, hazop, sizeof(lopa->hazop_id) - 1);
    }
    if (node) {
        strncpy(lopa->node, node, sizeof(lopa->node) - 1);
    }
}

int iec61511_lopa_add_scenario(iec61511_lopa_t *lopa,
                               const char *desc,
                               iec61511_severity_t sev)
{
    if (!lopa) return -1;

    /* Check capacity and reallocate if needed */
    if (lopa->num_scenarios >= lopa->capacity_scenarios) {
        int new_cap = (lopa->capacity_scenarios == 0)
                     ? 4 : lopa->capacity_scenarios * 2;
        iec61511_lopa_scenario_t *new_arr = realloc(
            lopa->scenarios,
            (size_t)new_cap * sizeof(iec61511_lopa_scenario_t));
        if (!new_arr) return -1;

        lopa->scenarios = new_arr;
        lopa->capacity_scenarios = new_cap;
    }

    iec61511_lopa_scenario_t *s = &lopa->scenarios[lopa->num_scenarios];
    memset(s, 0, sizeof(*s));

    if (desc) {
        strncpy(s->description, desc, sizeof(s->description) - 1);
    }
    s->severity = sev;

    /* Set default tolerable frequency based on severity */
    s->tolerable_frequency = iec61511_lopa_tolerable_freq(sev);

    /* Sensible defaults for conditional modifiers */
    s->prob_person_present = 0.5;  /* 50% occupancy */
    s->prob_ignition       = 0.3;  /* 30% ignition probability */
    s->prob_fatality       = 0.5;  /* 50% fatality given exposure */

    s->num_ipls = 0;
    s->ipls     = NULL;

    return lopa->num_scenarios++;
}

int iec61511_lopa_add_ipl(iec61511_lopa_scenario_t *scenario,
                          iec61511_ipl_type_t type,
                          double pfd, const char *desc)
{
    if (!scenario) return 0;
    if (pfd <= 0.0 || pfd > 1.0 || pfd != pfd) return 0;

    int new_count = scenario->num_ipls + 1;
    iec61511_ipl_t *new_ipls = realloc(
        scenario->ipls, (size_t)new_count * sizeof(iec61511_ipl_t));
    if (!new_ipls) return 0;

    scenario->ipls = new_ipls;
    iec61511_ipl_t *ipl = &scenario->ipls[scenario->num_ipls];

    memset(ipl, 0, sizeof(*ipl));
    ipl->type = type;
    ipl->pfd  = pfd;
    ipl->is_independent = 1;
    ipl->is_auditable   = 1;

    if (desc) {
        strncpy(ipl->description, desc, sizeof(ipl->description) - 1);
    }

    scenario->num_ipls = new_count;
    return 1;
}

/* ?? LOPA Computation ?????????????????????????????????????????????????????????? */

void iec61511_lopa_compute(iec61511_lopa_scenario_t *scenario)
{
    if (!scenario) return;

    double f_init = scenario->init_event_frequency;
    double p_cond = scenario->prob_person_present
                  * scenario->prob_ignition
                  * scenario->prob_fatality;

    /* Unmitigated risk (no protection layers) */
    scenario->unmitigated_risk = f_init * p_cond;

    /* Mitigated risk: product of all IPL PFDs reduces the risk */
    double ipl_product = 1.0;
    for (int i = 0; i < scenario->num_ipls; i++) {
        if (scenario->ipls[i].is_independent) {
            ipl_product *= scenario->ipls[i].pfd;
        }
    }

    scenario->mitigated_risk = f_init * p_cond * ipl_product;
    double f_tol = scenario->tolerable_frequency;

    /* If mitigated risk still exceeds tolerable, a SIF is needed */
    if (f_tol > 0.0 && scenario->mitigated_risk > f_tol) {
        double denominator = f_init * p_cond * ipl_product;
        if (denominator > 0.0) {
            scenario->required_sif_pfd = f_tol / denominator;
        } else {
            scenario->required_sif_pfd = 0.0;
        }
    } else {
        scenario->required_sif_pfd = 1.0;  /* No SIF needed */
    }

    /* Determine SIL from required PFD */
    scenario->required_sil = iec61511_sil_from_pfd(
        scenario->required_sif_pfd);

    /* Risk reduction gap */
    scenario->risk_reduction_gap = (scenario->mitigated_risk > f_tol)
        ? scenario->mitigated_risk - f_tol
        : 0.0;
}

double iec61511_lopa_tolerable_freq(iec61511_severity_t severity)
{
    switch (severity) {
        case IEC61511_SEVERITY_NEGLIGIBLE:
            return 1.0e-2;
        case IEC61511_SEVERITY_MINOR:
            return 1.0e-3;
        case IEC61511_SEVERITY_SERIOUS:
            return 1.0e-4;
        case IEC61511_SEVERITY_SEVERE:
            return 1.0e-5;
        case IEC61511_SEVERITY_CATASTROPHIC:
            return 1.0e-6;
        default:
            return 1.0e-4;
    }
}

int iec61511_lopa_risk_is_tolerable(const iec61511_lopa_scenario_t *scenario)
{
    if (!scenario) return 0;
    return (scenario->mitigated_risk <= scenario->tolerable_frequency) ? 1 : 0;
}

void iec61511_lopa_free(iec61511_lopa_t *lopa)
{
    if (!lopa) return;

    for (int i = 0; i < lopa->num_scenarios; i++) {
        free(lopa->scenarios[i].ipls);
        lopa->scenarios[i].ipls = NULL;
    }
    free(lopa->scenarios);
    lopa->scenarios = NULL;
    lopa->num_scenarios = 0;
    lopa->capacity_scenarios = 0;
}
