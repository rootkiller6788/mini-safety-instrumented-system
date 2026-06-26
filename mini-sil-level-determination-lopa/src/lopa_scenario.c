/*
 * lopa_scenario.c ? LOPA Scenario Assessment Implementation
 * Reference: IEC 61511-3:2016 Annex F.3-F.5, CCPS LOPA Ch.7-8
 *
 * This is the core LOPA engine. It implements:
 *   1. Scenario construction (IE + IPLs + CMs + Consequence)
 *   2. Mitigated Event Likelihood (MEL) computation
 *   3. Required RRF calculation
 *   4. SIL determination per IEC 61511-1 Table 2
 *   5. Scenario validation
 *   6. Full LOPA study management
 *
 * The central equation:  MEL = IE_freq ? ? PFD_i ? ? CM_j
 */
#include "lopa_scenario.h"
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <float.h>

/* ?? LOPA Scenario Functions ?????????????????????????????????????????????????? */

void lopa_scenario_init(lopa_scenario_t *scn, int id, const char *name)
{
    if (!scn) return;
    memset(scn, 0, sizeof(lopa_scenario_t));
    scn->scenario_id = id;
    if (name) {
        strncpy(scn->name, name, LOPA_MAX_NAME_LEN - 1);
        scn->name[LOPA_MAX_NAME_LEN - 1] = '\0';
    }
    scn->tolerable_frequency = LOPA_DEFAULT_TOLERABLE_FATALITY;
    scn->required_rrf = 0.0;
    scn->required_sil = LOPA_SIL_NONE;
    scn->result = LOPA_RESULT_DATA_INSUFFICIENT;
    scn->is_complete = 0;
    scn->is_validated = 0;
    ie_init(&scn->initiating_event, IE_GENERIC_FAILURE, "unset");
    consequence_init(&scn->consequence, CONSEQUENCE_SAFETY, SEVERITY_MODERATE);
    scn->n_ipls = 0;
    scn->n_conditional_modifiers = 0;
    scn->mitigated_event_likelihood = 0.0;
}

void lopa_scenario_set_ie(lopa_scenario_t *scn, const lopa_ie_t *ie)
{
    if (!scn || !ie) return;
    memcpy(&scn->initiating_event, ie, sizeof(lopa_ie_t));
}

void lopa_scenario_set_consequence(lopa_scenario_t *scn,
                                    const lopa_consequence_t *cons)
{
    if (!scn || !cons) return;
    memcpy(&scn->consequence, cons, sizeof(lopa_consequence_t));
    scn->consequence_type = cons->type;
    scn->tolerable_frequency = cons->tolerable_frequency;
}

int lopa_scenario_add_ipl(lopa_scenario_t *scn, const lopa_ipl_t *ipl)
{
    if (!scn || !ipl) return -1;
    if (scn->n_ipls >= LOPA_MAX_IPLS) return -1;
    memcpy(&scn->ipls[scn->n_ipls], ipl, sizeof(lopa_ipl_t));
    scn->ipls[scn->n_ipls].is_credited = 1;
    return scn->n_ipls++;
}

int lopa_scenario_add_cm(lopa_scenario_t *scn, const lopa_cm_t *cm)
{
    if (!scn || !cm) return -1;
    if (scn->n_conditional_modifiers >= 6) return -1;
    memcpy(&scn->conditional_modifiers[scn->n_conditional_modifiers],
           cm, sizeof(lopa_cm_t));
    return scn->n_conditional_modifiers++;
}

double lopa_scenario_calculate_mel(const lopa_scenario_t *scn)
{
    if (!scn) return 0.0;

    double ie_freq = ie_compute_modified_frequency(&scn->initiating_event);
    if (ie_freq <= 0.0) return 0.0;

    double pfd_product = 1.0;
    for (int i = 0; i < scn->n_ipls; i++) {
        if (scn->ipls[i].is_credited) {
            double pfd = scn->ipls[i].pfd;
            if (pfd < 0.0) pfd = 0.0;
            if (pfd > 1.0) pfd = 1.0;
            pfd_product *= pfd;
        }
    }

    double cm_product = 1.0;
    for (int i = 0; i < scn->n_conditional_modifiers; i++) {
        if (scn->conditional_modifiers[i].is_credited) {
            double p = scn->conditional_modifiers[i].probability;
            if (p < 0.0) p = 0.0;
            if (p > 1.0) p = 1.0;
            cm_product *= p;
        }
    }

    double mel = ie_freq * pfd_product * cm_product;
    if (mel < 0.0) mel = 0.0;
    return mel;
}

void lopa_scenario_calculate_mel_uncertainty(const lopa_scenario_t *scn,
                                              double *mel_lower,
                                              double *mel_upper,
                                              double *mel_central)
{
    if (!scn) {
        if (mel_lower)  *mel_lower = 0.0;
        if (mel_upper)  *mel_upper = 0.0;
        if (mel_central) *mel_central = 0.0;
        return;
    }

    double ie_low = scn->initiating_event.freq_lower;
    double ie_up  = scn->initiating_event.freq_upper;
    double ie_mid = scn->initiating_event.frequency;

    if (ie_mid <= 0.0) {
        if (mel_lower) *mel_lower = 0.0;
        if (mel_upper) *mel_upper = 0.0;
        if (mel_central) *mel_central = 0.0;
        return;
    }

    double pfd_low = 1.0, pfd_up = 1.0, pfd_mid = 1.0;
    for (int i = 0; i < scn->n_ipls; i++) {
        if (scn->ipls[i].is_credited) {
            double p = scn->ipls[i].pfd;
            double pl = scn->ipls[i].pfd_lower;
            double pu = scn->ipls[i].pfd_upper;
            if (pl <= 0.0) pl = p * 0.5;
            if (pu <= 0.0) pu = p * 2.0;
            if (pu > 1.0) pu = 1.0;
            pfd_low  *= pl;
            pfd_up   *= pu;
            pfd_mid  *= p;
        }
    }

    double cm_low = 1.0, cm_up = 1.0, cm_mid = 1.0;
    for (int i = 0; i < scn->n_conditional_modifiers; i++) {
        if (scn->conditional_modifiers[i].is_credited) {
            double p = scn->conditional_modifiers[i].probability;
            double pl = scn->conditional_modifiers[i].prob_lower;
            double pu = scn->conditional_modifiers[i].prob_upper;
            if (pl <= 0.0) pl = p * 0.5;
            if (pu <= 0.0) pu = p * 2.0;
            if (pu > 1.0) pu = 1.0;
            cm_low  *= pl;
            cm_up   *= pu;
            cm_mid  *= p;
        }
    }

    if (mel_lower)  *mel_lower  = ie_low * pfd_low * cm_low;
    if (mel_upper)  *mel_upper  = ie_up  * pfd_up  * cm_up;
    if (mel_central) *mel_central = ie_mid * pfd_mid * cm_mid;
}

lopa_sil_level_t lopa_rrf_to_sil(double rrf)
{
    if (rrf <= 0.0 || rrf != rrf) return LOPA_SIL_NONE;
    if (rrf <= 10.0)    return LOPA_SIL_NONE;
    if (rrf <= 100.0)   return LOPA_SIL_1;
    if (rrf <= 1000.0)  return LOPA_SIL_2;
    if (rrf <= 10000.0) return LOPA_SIL_3;
    if (rrf <= 100000.0) return LOPA_SIL_4;
    return LOPA_SIL_BEYOND;
}

double lopa_sil_to_pfd_target(lopa_sil_level_t sil)
{
    switch (sil) {
        case LOPA_SIL_1:      return 1.0e-1;
        case LOPA_SIL_2:      return 1.0e-2;
        case LOPA_SIL_3:      return 1.0e-3;
        case LOPA_SIL_4:      return 1.0e-4;
        case LOPA_SIL_BEYOND: return 1.0e-5;
        default:              return 1.0;
    }
}

void lopa_scenario_determine_sil(lopa_scenario_t *scn)
{
    if (!scn) return;

    double mel = lopa_scenario_calculate_mel(scn);
    scn->mitigated_event_likelihood = mel;

    double tol_freq = scn->tolerable_frequency;
    if (scn->consequence.tolerable_frequency > 0.0) {
        tol_freq = scn->consequence.tolerable_frequency;
    }

    if (tol_freq <= 0.0) {
        scn->required_rrf = 1e12;
        scn->required_sil = LOPA_SIL_BEYOND;
        scn->result = LOPA_RESULT_INHERENTLY_SAFER;
        scn->is_complete = 1;
        return;
    }

    double rrf = lopa_safe_divide(mel, tol_freq, DBL_MAX);
    scn->required_rrf = rrf;

    if (rrf <= 1.0) {
        scn->required_sil = LOPA_SIL_NONE;
        scn->result = LOPA_RESULT_NO_SIF_NEEDED;
    } else {
        scn->required_sil = lopa_rrf_to_sil(rrf);
        if (scn->required_sil == LOPA_SIL_BEYOND) {
            scn->result = LOPA_RESULT_INHERENTLY_SAFER;
        } else if (scn->required_sil >= LOPA_SIL_1 &&
                   scn->required_sil <= LOPA_SIL_4) {
            switch (scn->required_sil) {
                case LOPA_SIL_1:
                    scn->result = LOPA_RESULT_SIF_NEEDED_SIL1; break;
                case LOPA_SIL_2:
                    scn->result = LOPA_RESULT_SIF_NEEDED_SIL2; break;
                case LOPA_SIL_3:
                    scn->result = LOPA_RESULT_SIF_NEEDED_SIL3; break;
                case LOPA_SIL_4:
                    scn->result = LOPA_RESULT_SIF_NEEDED_SIL4; break;
                default: break;
            }
        } else {
            scn->result = LOPA_RESULT_NO_SIF_NEEDED;
        }
    }

    scn->residual_risk = mel;
    scn->is_complete = 1;
}

int lopa_scenario_validate(lopa_scenario_t *scn)
{
    if (!scn) return 0;
    int valid = 1;

    if (scn->initiating_event.frequency <= 0.0) {
        valid = 0;
    }
    if (!ie_is_credible(&scn->initiating_event)) {
        valid = 0;
    }

    lopa_ipl_validation_t ipl_report;
    /* Build array of pointers to IPL structs */
    const lopa_ipl_t *ipl_ptrs[LOPA_MAX_IPLS];
    for (int i = 0; i < scn->n_ipls; i++) {
        ipl_ptrs[i] = &scn->ipls[i];
    }
    int valid_ipls = ipl_validate_set(
        ipl_ptrs,
        scn->n_ipls,
        scn->initiating_event.category,
        &ipl_report);
    scn->analysis.n_independent_ipls = valid_ipls;
    if (valid_ipls == 0 && scn->n_ipls > 0) {
        valid = 0;
    }

    if (scn->n_conditional_modifiers > 0) {
        int cm_ok = 1;
        for (int i = 0; i < scn->n_conditional_modifiers; i++) {
            if (!cm_is_valid(&scn->conditional_modifiers[i])) {
                cm_ok = 0;
                break;
            }
        }
        if (!cm_ok) valid = 0;
    }

    scn->is_validated = (valid) ? 1 : 0;
    return valid;
}

void lopa_scenario_print_report(const lopa_scenario_t *scn)
{
    if (!scn) { printf("NULL scenario\n"); return; }
    printf("============================================================\n");
    printf("  LOPA SCENARIO REPORT\n");
    printf("============================================================\n");
    printf("Scenario ID:   %d\n", scn->scenario_id);
    printf("Name:          %s\n", scn->name);
    printf("IE Category:   %s\n", ie_category_name(scn->initiating_event.category));
    printf("IE Frequency:  %.2e / yr\n", scn->initiating_event.frequency);
    printf("Consequence:   %s (%s)\n",
           severity_name(scn->consequence.severity),
           scn->consequence.description);
    printf("Tolerable F:   %.2e / yr\n", scn->tolerable_frequency);
    printf("------------------------------------------------------------\n");
    printf("IPLs (%d credited):\n", scn->n_ipls);
    for (int i = 0; i < scn->n_ipls; i++) {
        if (scn->ipls[i].is_credited) {
            printf("  [%d] %-30s PFD=%.2e\n",
                   i + 1, ipl_get_type_name(scn->ipls[i].type),
                   scn->ipls[i].pfd);
        }
    }
    printf("------------------------------------------------------------\n");
    if (scn->n_conditional_modifiers > 0) {
        printf("Conditional Modifiers:\n");
        for (int i = 0; i < scn->n_conditional_modifiers; i++) {
            printf("  %-30s %.2f\n",
                   cm_category_name(scn->conditional_modifiers[i].category),
                   scn->conditional_modifiers[i].probability);
        }
    }
    printf("------------------------------------------------------------\n");
    printf("MEL:           %.2e / yr\n", scn->mitigated_event_likelihood);
    printf("Required RRF:  %.1f\n", scn->required_rrf);
    printf("Required SIL:  %s\n", lopa_scenario_get_sil_name(scn->required_sil));
    printf("Result:        %s\n", lopa_result_name(scn->result));
    printf("============================================================\n");
}

/* ?? LOPA Study Functions ???????????????????????????????????????????????????? */

void lopa_study_init(lopa_study_t *study, const char *title,
                     const char *facility, const char *unit)
{
    if (!study) return;
    memset(study, 0, sizeof(lopa_study_t));
    if (title) {
        strncpy(study->study_title, title, LOPA_MAX_NAME_LEN - 1);
        study->study_title[LOPA_MAX_NAME_LEN - 1] = '\0';
    }
    if (facility) {
        strncpy(study->facility_name, facility, LOPA_MAX_NAME_LEN - 1);
        study->facility_name[LOPA_MAX_NAME_LEN - 1] = '\0';
    }
    if (unit) {
        strncpy(study->process_unit, unit, LOPA_MAX_NAME_LEN - 1);
        study->process_unit[LOPA_MAX_NAME_LEN - 1] = '\0';
    }
    study->n_scenarios = 0;
    study->company_tolerable_fatality = LOPA_DEFAULT_TOLERABLE_FATALITY;
    study->revision_number = 1;
    study->is_company_criteria_set = 0;
}

int lopa_study_add_scenario(lopa_study_t *study, const lopa_scenario_t *scn)
{
    if (!study || !scn) return -1;
    if (study->n_scenarios >= LOPA_MAX_SCENARIOS) return -1;
    memcpy(&study->scenarios[study->n_scenarios], scn, sizeof(lopa_scenario_t));
    return study->n_scenarios++;
}

int lopa_study_run_all(lopa_study_t *study)
{
    if (!study) return 0;
    int processed = 0;
    for (int i = 0; i < study->n_scenarios; i++) {
        lopa_scenario_validate(&study->scenarios[i]);
        lopa_scenario_determine_sil(&study->scenarios[i]);
        processed++;
    }
    return processed;
}

void lopa_study_summary(const lopa_study_t *study)
{
    if (!study) return;
    printf("============================================================\n");
    printf("  LOPA STUDY SUMMARY\n");
    printf("============================================================\n");
    printf("Title:     %s\n", study->study_title);
    printf("Facility:  %s\n", study->facility_name);
    printf("Unit:      %s\n", study->process_unit);
    printf("Scenarios: %d\n", study->n_scenarios);
    printf("------------------------------------------------------------\n");
    printf(" %-3s %-35s %-8s %s\n", "ID", "Scenario", "SIL", "Result");
    printf("------------------------------------------------------------\n");
    for (int i = 0; i < study->n_scenarios; i++) {
        const lopa_scenario_t *s = &study->scenarios[i];
        printf(" %-3d %-35s %-8s %s\n",
               s->scenario_id,
               s->name,
               lopa_scenario_get_sil_name(s->required_sil),
               lopa_result_name(s->result));
    }
    printf("============================================================\n");
}

void lopa_study_count_by_sil(const lopa_study_t *study, int counts[6])
{
    if (!study || !counts) return;
    for (int i = 0; i < 6; i++) counts[i] = 0;
    for (int i = 0; i < study->n_scenarios; i++) {
        lopa_sil_level_t sil = study->scenarios[i].required_sil;
        if (sil <= LOPA_SIL_BEYOND) {
            counts[(int)sil]++;
        }
    }
}

lopa_sil_level_t lopa_study_max_sil(const lopa_study_t *study)
{
    if (!study || study->n_scenarios == 0) return LOPA_SIL_NONE;
    lopa_sil_level_t max_sil = LOPA_SIL_NONE;
    for (int i = 0; i < study->n_scenarios; i++) {
        if (study->scenarios[i].required_sil > max_sil) {
            max_sil = study->scenarios[i].required_sil;
        }
    }
    return max_sil;
}

const char *lopa_scenario_get_sil_name(lopa_sil_level_t sil)
{
    switch (sil) {
        case LOPA_SIL_NONE:   return "None";
        case LOPA_SIL_1:      return "SIL 1";
        case LOPA_SIL_2:      return "SIL 2";
        case LOPA_SIL_3:      return "SIL 3";
        case LOPA_SIL_4:      return "SIL 4";
        case LOPA_SIL_BEYOND: return "Beyond";
        default:              return "?";
    }
}

const char *lopa_result_name(lopa_result_t result)
{
    switch (result) {
        case LOPA_RESULT_NO_SIF_NEEDED:     return "No SIF Needed";
        case LOPA_RESULT_SIF_NEEDED_SIL1:   return "SIF SIL1";
        case LOPA_RESULT_SIF_NEEDED_SIL2:   return "SIF SIL2";
        case LOPA_RESULT_SIF_NEEDED_SIL3:   return "SIF SIL3";
        case LOPA_RESULT_SIF_NEEDED_SIL4:   return "SIF SIL4";
        case LOPA_RESULT_INHERENTLY_SAFER:  return "Redesign";
        case LOPA_RESULT_DATA_INSUFFICIENT: return "Data Insufficient";
        default:                            return "Unknown";
    }
}
