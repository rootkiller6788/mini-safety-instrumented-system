/*
 * fgs_risk.c ? FGS Quantitative Risk Assessment
 * Reference: IEC 61511-3:2016, ISA TR 84.00.07:2018 Annex B
 *
 * Implements LOPA evaluation, FGS effectiveness, SIL-to-RRF mapping,
 * cost-benefit analysis, event tree analysis, ALARP assessment,
 * FGS credit factor, and consequence modeling.
 * Each function teaches an independent knowledge point in
 * process safety risk assessment.
 */
#include "fgs_risk.h"
#include <math.h>
#include <string.h>
#include <stdio.h>

/* ?? Scenario Init ?????????????????????????????????????????????????????????? */

void risk_scenario_init(fgs_risk_scenario_t *scenario, const char *name,
                         fgs_hazard_type_t hazard, double init_freq,
                         double conseq_fatal, double conseq_cost,
                         double tolerable_freq)
{
    if (!scenario) return;
    memset(scenario, 0, sizeof(fgs_risk_scenario_t));
    scenario->scenario_id = 0;
    if (name) strncpy(scenario->name, name, sizeof(scenario->name) - 1);
    scenario->hazard_type = hazard;
    scenario->initiator_frequency = init_freq;
    scenario->consequence_fatality = conseq_fatal;
    scenario->consequence_cost = conseq_cost;
    scenario->tolerable_frequency = tolerable_freq;
    scenario->required_rrf = 0.0;
}

/* ?? Required RRF ??????????????????????????????????????????????????????????? */

double risk_calculate_required_rrf(const fgs_risk_scenario_t *scenario)
{
    if (!scenario) return 0.0;
    if (scenario->tolerable_frequency <= 0.0) return INFINITY;
    if (scenario->initiator_frequency <= 0.0) return 0.0;

    return scenario->initiator_frequency / scenario->tolerable_frequency;
}

/* ?? LOPA Evaluation ???????????????????????????????????????????????????????? */

void risk_lopa_evaluate(const fgs_risk_scenario_t *scenario,
                         const fgs_system_t *fgs_sys,
                         const fgs_protection_layer_t *other_ipls,
                         int n_other_ipls,
                         fgs_risk_result_t *result_out)
{
    if (!scenario || !fgs_sys || !result_out) return;
    memset(result_out, 0, sizeof(fgs_risk_result_t));

    /* Unmitigated frequency */
    result_out->unmitigated_frequency = scenario->initiator_frequency;

    /* FGS PFD */
    result_out->fgs_pfd = fgs_sys->performance.pfd_avg_total;

    /* Combined PFD of all other IPLs */
    double pfd_other_ipls = 1.0;
    for (int i = 0; i < n_other_ipls; i++) {
        if (other_ipls[i].is_independent) {
            pfd_other_ipls *= other_ipls[i].pfd;
        }
    }

    /* Mitigated frequency */
    double f_mitigated = scenario->initiator_frequency *
                         result_out->fgs_pfd * pfd_other_ipls;

    result_out->mitigated_frequency = f_mitigated;

    /* FGS RRF */
    if (result_out->fgs_pfd > 0.0) {
        result_out->fgs_rrf = 1.0 / result_out->fgs_pfd;
    } else {
        result_out->fgs_rrf = INFINITY;
    }

    /* Total RRF */
    if (f_mitigated > 0.0) {
        result_out->total_rrf = scenario->initiator_frequency / f_mitigated;
    } else {
        result_out->total_rrf = INFINITY;
    }

    /* Risk acceptance */
    result_out->risk_acceptable =
        (f_mitigated <= scenario->tolerable_frequency) ? 1 : 0;

    /* Risk gap in orders of magnitude */
    if (f_mitigated > 0.0 && scenario->tolerable_frequency > 0.0) {
        result_out->risk_gap = log10(f_mitigated / scenario->tolerable_frequency);
    } else {
        result_out->risk_gap = 0.0;
    }

    /* FGS effectiveness */
    result_out->fgs_effectiveness = 1.0 - result_out->fgs_pfd;
}

/* ?? FGS Effectiveness ????????????????????????????????????????????????????? */

double risk_fgs_effectiveness(double coverage, double supp_success)
{
    if (coverage < 0.0) coverage = 0.0;
    if (coverage > 1.0) coverage = 1.0;
    if (supp_success < 0.0) supp_success = 0.0;
    if (supp_success > 1.0) supp_success = 1.0;

    /* FGS effectiveness = detection ? mitigation */
    return coverage * supp_success;
}

/* ?? SIL from RRF ??????????????????????????????????????????????????????????? */

int risk_sil_from_rrf(double rrf)
{
    if (rrf < 10.0)       return 0; /* SIL a (not rated) */
    if (rrf < 100.0)      return 1;
    if (rrf < 1000.0)     return 2;
    if (rrf < 10000.0)    return 3;
    return 4;
}

/* ?? Cost-Benefit Analysis ?????????????????????????????????????????????????? */

double risk_cost_benefit_analysis(double rrf_without_fgs,
                                    double rrf_with_fgs,
                                    double initiator_freq,
                                    double consequence_cost,
                                    double system_life,
                                    double capex, double annual_opex)
{
    if (rrf_without_fgs <= 0.0 || rrf_with_fgs <= 0.0) return 0.0;

    /* Risk reduction benefit:
     * Annual risk reduction = initiator_freq ? cost ? (1/RRF_without - 1/RRF_with)
     */
    double annual_risk_before = initiator_freq * consequence_cost / rrf_without_fgs;
    double annual_risk_after = initiator_freq * consequence_cost / rrf_with_fgs;
    double annual_benefit = annual_risk_before - annual_risk_after;

    if (annual_benefit < 0.0) annual_benefit = 0.0;

    /* Total life benefit */
    double total_benefit = annual_benefit * system_life;

    /* Total cost */
    double total_cost = capex + annual_opex * system_life;

    if (total_cost <= 0.0) return INFINITY;
    return total_benefit / total_cost;
}

/* ?? Event Tree ?????????????????????????????????????????????????????????????? */

void risk_event_tree(const fgs_event_tree_node_t *nodes, int n_nodes,
                      double *total_fatalities, double *total_cost)
{
    if (!total_fatalities || !total_cost) return;
    *total_fatalities = 0.0;
    *total_cost = 0.0;

    /* Simple traversal: sum branch probability ? consequence for end states */
    if (!nodes) return;

    for (int i = 0; i < n_nodes; i++) {
        if (nodes[i].is_end_state) {
            *total_fatalities += nodes[i].probability * nodes[i].consequence_fatalities;
            *total_cost += nodes[i].probability * nodes[i].consequence_cost;
        }
    }
}

/* ?? ALARP Assessment ???????????????????????????????????????????????????????? */

int risk_alarp_assessment(double individual_risk_per_year,
                            double broadly_acceptable,
                            double tolerable_limit)
{
    /* UK HSE Framework:
     * Region I (Broadly Acceptable): risk < broadly_acceptable ? accept
     * Region II (ALARP/Tolerable): broadly_acceptable ? risk ? tolerable_limit
     *   ? must demonstrate risk is ALARP
     * Region III (Intolerable): risk > tolerable_limit ? must reduce
     */
    if (individual_risk_per_year < broadly_acceptable) {
        return 0; /* Broadly Acceptable */
    }
    if (individual_risk_per_year <= tolerable_limit) {
        return 1; /* ALARP region */
    }
    return 2; /* Intolerable */
}

/* ?? FGS Credit Factor (ISA TR 84.00.07) ???????????????????????????????????? */

double risk_fgs_credit_factor(double coverage, int voting_m_req,
                                double supp_effectiveness,
                                double mgmt_factor)
{
    /* ISA TR 84.00.07 FGS credit factor:
     * CF = base_credit ? coverage_factor ? voting_factor ?
     *      suppression_factor ? mgmt_factor
     *
     * Typical base_credit for FGS: 1-10 (RRF contribution)
     */

    /* Base credit */
    double base = 3.0; /* Moderate FGS RRF */

    /* Coverage penalty */
    double c_factor = coverage;
    if (c_factor < 0.3) c_factor = 0.3; /* Minimum if any coverage exists */

    /* Voting factor: more votes required = higher confidence, lower credit
     * (fewer detectors triggering ? less detection certainty) */
    double v_factor = 1.0;
    if (voting_m_req > 1) {
        v_factor = 1.0 / (double)voting_m_req;
    }

    /* Suppression effectiveness */
    double s_factor = supp_effectiveness;
    if (s_factor < 0.3) s_factor = 0.3;

    /* Management system factor */
    double m_factor = mgmt_factor;
    if (m_factor < 0.5) m_factor = 0.5;
    if (m_factor > 1.0) m_factor = 1.0;

    double credit = base * c_factor * v_factor * s_factor * m_factor;
    if (credit < 1.0) credit = 1.0;
    if (credit > 10.0) credit = 10.0;

    return credit;
}

/* ?? Consequence Modeling ???????????????????????????????????????????????????? */

void risk_consequence_modeling(const fgs_risk_scenario_t *scenario,
                                 double fgs_effectiveness,
                                 double *fatalities_out, double *cost_out)
{
    if (!scenario) return;

    /* Simplified consequence modeling:
     * Residual consequence = base_consequence ? (1 - FGS_effectiveness)
     *
     * FGS effectiveness reduces but does not eliminate consequences.
     * Pool fire example: FGS reduces fire duration ? fewer fatalities.
     * Gas cloud example: FGS reduces cloud size ? smaller explosion.
     */
    double base_fatal = scenario->consequence_fatality;
    double base_cost = scenario->consequence_cost;

    double residual_factor = 1.0 - fgs_effectiveness;
    if (residual_factor < 0.0) residual_factor = 0.0;
    if (residual_factor > 1.0) residual_factor = 1.0;

    if (fatalities_out) *fatalities_out = base_fatal * residual_factor;
    if (cost_out) *cost_out = base_cost * residual_factor;
}
