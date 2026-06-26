/*
 * fgs_risk.h ? FGS Quantitative Risk Assessment and Risk Reduction
 * Reference: IEC 61511-3:2016 (Guidance for Risk Assessment)
 *            ISA TR 84.00.07:2018 Annex B (Risk Assessment for FGS)
 *            CCPS Layer of Protection Analysis (LOPA), AIChE 2001
 *            HSE UK Offshore Fire & Explosion Strategy
 *
 * Fire and Gas Systems are classified as "protection layers" in LOPA.
 * Unlike standard SIS (which typically prevent a single specific hazard),
 * FGS often mitigate consequences after loss of containment has occurred.
 *
 * Risk concepts in FGS:
 *   - Risk reduction factor (RRF) for FGS = how much the system reduces
 *     the probability of fatality or major asset damage
 *   - FGS effectiveness = detection probability ? mitigation probability
 *   - FGS acts as both a prevention layer (gas detection ? isolation)
 *     and a mitigation layer (fire detection ? suppression)
 */

#ifndef FGS_RISK_H
#define FGS_RISK_H

#include "fgs_detector.h"
#include "fgs_system.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ?? Risk Scenario ????????????????????????????????????????????????????????? */
typedef struct {
    int         scenario_id;
    char        name[64];
    fgs_hazard_type_t hazard_type;
    double      initiator_frequency;      /* Initiating event frequency [yr??] */
    double      consequence_fatality;      /* Potential fatalities without protection */
    double      consequence_cost;         /* Financial consequence [$] */
    double      tolerable_frequency;       /* Corporate risk criteria [yr??] */
    double      required_rrf;             /* Required risk reduction */
} fgs_risk_scenario_t;

/* ?? Protection Layer ?????????????????????????????????????????????????????? */
typedef struct {
    char        name[32];
    double      pfd;                      /* Probability of Failure on Demand */
    int         is_independent;           /* Must be independent of initiator */
    int         is_auditable;             /* Can be audited/tested */
    int         is_specific;              /* Designed for this specific hazard */
    double      conditional_modifier;     /* Conditional probability of success */
} fgs_protection_layer_t;

/* ?? FGS Risk Reduction Result ????????????????????????????????????????????? */
typedef struct {
    double      unmitigated_frequency;     /* Frequency before any IPLs [yr??] */
    double      mitigated_frequency;       /* Frequency after all IPLs [yr??] */
    double      fgs_rrf;                  /* RRF provided by FGS alone */
    double      fgs_pfd;                  /* PFD of FGS */
    double      total_rrf;                /* Combined RRF from all IPLs */
    int         risk_acceptable;          /* 1 if mitigated freq ? tolerable */
    double      risk_gap;                 /* Log reduction still needed */
    double      fgs_effectiveness;        /* Combined detection ? mitigation prob. */
} fgs_risk_result_t;

/* ?? Event Tree Node ???????????????????????????????????????????????????????? */
typedef struct {
    int         branch_id;
    char        label[32];
    double      probability;              /* Branch probability [0-1] */
    double      consequence_fatalities;
    double      consequence_cost;
    int         is_end_state;
} fgs_event_tree_node_t;

/* ??? Risk API ?????????????????????????????????????????????????????????????? */

/**
 * risk_scenario_init ? Initialize a risk scenario for LOPA analysis.
 * Complexity: O(1).
 *
 * @param scenario      Risk scenario (caller-allocated)
 * @param name          Scenario name
 * @param hazard        Hazard type
 * @param init_freq     Initiating event frequency [yr??]
 * @param conseq_fatal  Consequence in fatalities (unmitigated)
 * @param conseq_cost   Consequence in $ (unmitigated)
 * @param tolerable_freq Corporate tolerable frequency [yr??]
 */
void risk_scenario_init(fgs_risk_scenario_t *scenario, const char *name,
                         fgs_hazard_type_t hazard, double init_freq,
                         double conseq_fatal, double conseq_cost,
                         double tolerable_freq);

/**
 * risk_calculate_required_rrf ? Compute required RRF from scenario.
 *   RRF_required = initiator_freq / tolerable_freq
 * Complexity: O(1).
 *
 * @param scenario  Risk scenario
 * @return          Required RRF (must be ? 1)
 */
double risk_calculate_required_rrf(const fgs_risk_scenario_t *scenario);

/**
 * risk_lopa_evaluate ? Evaluate FGS as a protection layer in LOPA.
 * Computes mitigated frequency given all independent protection layers.
 *   f_mitigated = f_initiator ? PFD_FGS ? ? PFD_other_IPLs
 * Complexity: O(N_layers).
 *
 * @param scenario      Risk scenario
 * @param fgs_sys       FGS system (for PFD)
 * @param other_ipls    Array of other protection layers
 * @param n_other_ipls  Number of other IPLs
 * @param result_out    Risk result (caller-allocated)
 */
void risk_lopa_evaluate(const fgs_risk_scenario_t *scenario,
                         const fgs_system_t *fgs_sys,
                         const fgs_protection_layer_t *other_ipls,
                         int n_other_ipls,
                         fgs_risk_result_t *result_out);

/**
 * risk_fgs_effectiveness ? Calculate combined FGS effectiveness.
 *   E = P_detection ? P_mitigation_given_detection
 * P_detection from coverage analysis.
 * P_mitigation from suppression system probability of success.
 * Complexity: O(1).
 *
 * @param coverage        Mean coverage probability [0-1]
 * @param supp_success    Suppression success probability [0-1]
 * @return                Combined effectiveness [0-1]
 */
double risk_fgs_effectiveness(double coverage, double supp_success);

/**
 * risk_sil_from_rrf ? Map required RRF to SIL level per IEC 61511.
 *   SIL 1: RRF 10-100
 *   SIL 2: RRF 100-1000
 *   SIL 3: RRF 1000-10000
 *   SIL 4: RRF >10000
 * Complexity: O(1).
 *
 * @param rrf   Required Risk Reduction Factor
 * @return      SIL level (1-4), or 0 if RRF < 10 (SIL a not considered)
 */
int risk_sil_from_rrf(double rrf);

/**
 * risk_cost_benefit_analysis ? Perform cost-benefit analysis (CBA)
 * for FGS investment.
 *   Benefit = ? Risk Reduction ? Consequence Cost ? System Lifetime
 *   Cost = Capital Cost + Maintenance + Proof Test Cost
 *   CBA Ratio = Benefit / Cost
 * If CBA ratio > 1, FGS is economically justified.
 * Complexity: O(1).
 *
 * @param rrf_without_fgs       RRF without FGS (other layers only)
 * @param rrf_with_fgs          RRF with FGS
 * @param initiator_freq        Initiator frequency [yr??]
 * @param consequence_cost      Cost of consequence [$]
 * @param system_life           System lifetime [yr]
 * @param capex                 Capital expenditure for FGS [$]
 * @param annual_opex           Annual operating cost [$]
 * @return                      Benefit/Cost ratio
 */
double risk_cost_benefit_analysis(double rrf_without_fgs,
                                    double rrf_with_fgs,
                                    double initiator_freq,
                                    double consequence_cost,
                                    double system_life,
                                    double capex, double annual_opex);

/**
 * risk_event_tree ? Compute probability of outcomes using a simple
 * event tree analysis for FGS failure propagation.
 * Each node in the tree represents a success/failure branch.
 * Complexity: O(N_nodes).
 *
 * @param nodes         Event tree nodes (ordered by traversal)
 * @param n_nodes       Number of nodes
 * @param total_fatalities  Output: total expected fatalities
 * @param total_cost    Output: total expected cost
 */
void risk_event_tree(const fgs_event_tree_node_t *nodes, int n_nodes,
                      double *total_fatalities, double *total_cost);

/**
 * risk_alarp_assessment ? Assess if risk is As Low As Reasonably
 * Practicable (ALARP) per UK HSE framework.
 *
 * ALARP region: Tolerable ? risk ? Broadly Acceptable
 *   If risk is in ALARP region, additional risk reduction measures
 *   must be demonstrated to be "grossly disproportionate" to forego.
 *
 * Complexity: O(1).
 *
 * @param individual_risk_per_year Individual risk [yr??]
 * @param broadly_acceptable       Broadly acceptable level (e.g., 1e-6)
 * @param tolerable_limit          Maximum tolerable (e.g., 1e-3 worker)
 * @return                          0=Broadly Acceptable, 1=ALARP,
 *                                  2=Intolerable
 */
int risk_alarp_assessment(double individual_risk_per_year,
                            double broadly_acceptable,
                            double tolerable_limit);

/**
 * risk_fgs_credit_factor ? Calculate the "credit" taken for FGS in
 * LOPA per ISA TR 84.00.07.
 *
 * FGS credit factor = f(detection_coverage, voting,
 *                        suppression_effectiveness, management_system)
 * Typical credit: 0.3-0.9 (i.e., RRF contribution 3-10).
 *
 * Complexity: O(1).
 *
 * @param coverage            Detection coverage [0-1]
 * @param voting_m_req        M in MooN
 * @param supp_effectiveness  Suppression effectiveness [0-1]
 * @param mgmt_factor         Management system factor [0-1]
 * @return                    FGS credit factor (RRF contribution)
 */
double risk_fgs_credit_factor(double coverage, int voting_m_req,
                                double supp_effectiveness,
                                double mgmt_factor);

/**
 * risk_consequence_modeling ? Simple consequence modeling for fire/gas.
 * Returns predicted consequences given scenario and FGS effectiveness.
 *
 * For pool fire: consequence = f(pool_area, flame_radiation, exposure_time)
 * For gas cloud: consequence = f(cloud_mass, prob_ignition, explosion_yield)
 * Complexity: O(1).
 *
 * @param scenario          Risk scenario
 * @param fgs_effectiveness FGS detection ? mitigation probability
 * @param fatalities_out    Predicted fatalities
 * @param cost_out          Predicted cost [$]
 */
void risk_consequence_modeling(const fgs_risk_scenario_t *scenario,
                                 double fgs_effectiveness,
                                 double *fatalities_out, double *cost_out);

#ifdef __cplusplus
}
#endif

#endif /* FGS_RISK_H */
