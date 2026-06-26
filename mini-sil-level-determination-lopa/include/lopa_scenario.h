/*
 * lopa_scenario.h ? LOPA Scenario Definition & Assessment
 * Reference: IEC 61511-3:2016 Annex F.3-F.5, CCPS LOPA Ch.7-8
 *
 * A LOPA scenario is a complete description of a single cause-consequence
 * pair, including:
 *   - Initiating event (what starts the sequence)
 *   - Consequence (what harm results if no protection)
 *   - Independent Protection Layers (what stands between IE and consequence)
 *   - Conditional modifiers (what reduces likelihood given all IPLs fail)
 *   - Gap analysis (is residual risk tolerable? If not, what SIL is needed?)
 *
 * The fundamental LOPA equation:
 *
 *   MEL = IE_freq ? PFD_IPL? ? PFD_IPL? ? ... ? PFD_IPL? ? CM? ? CM? ? ...
 *
 *   Required RRF = MEL / Tolerable_Frequency
 *   Target SIL   = ceil(-log??(PFD_target)) or lookup from IEC 61511-1 Table 2
 *
 * where:
 *   MEL  = Mitigated Event Likelihood [yr??]
 *   IE   = Initiating Event frequency [yr??]
 *   PFD  = Probability of Failure on Demand per IPL
 *   CM   = Conditional Modifier probability
 *   RRF  = Risk Reduction Factor required from SIF
 */

#ifndef LOPA_SCENARIO_H
#define LOPA_SCENARIO_H

#include "lopa_common.h"
#include "lopa_ipl.h"
#include "lopa_event.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ?? LOPA Scenario Structure ??????????????????????????????????????????????????? */
typedef struct {
    int              scenario_id;
    char             name[LOPA_MAX_NAME_LEN];
    char             description[LOPA_MAX_DESC_LEN];
    char             node_tag[LOPA_MAX_NAME_LEN];
    char             hazop_reference[LOPA_MAX_NAME_LEN];
    lopa_ie_t        initiating_event;
    lopa_consequence_t consequence;
    lopa_consequence_type_t consequence_type;
    int              n_ipls;
    lopa_ipl_t       ipls[LOPA_MAX_IPLS];
    int              n_conditional_modifiers;
    lopa_cm_t        conditional_modifiers[6];
    double           mitigated_event_likelihood;
    double           tolerable_frequency;
    double           required_rrf;
    lopa_sil_level_t required_sil;
    lopa_result_t    result;
    double           residual_risk;
    int              is_complete;
    int              is_validated;
    struct {
        int          has_enabling_condition;
        int          has_common_cause_concern;
        double       demand_rate_category;
        int          is_safeguard_credited;
        int          n_independent_ipls;
        int          n_diverse_ipl_types;
    } analysis;
} lopa_scenario_t;

/* ?? LOPA Study Structure ??????????????????????????????????????????????????????? */
/*
 * A LOPA study aggregates multiple scenarios from a single HAZOP or
 * hazard identification study. This represents the full LOPA report
 * for a process unit or facility.
 */
typedef struct {
    char             study_title[LOPA_MAX_NAME_LEN];
    char             facility_name[LOPA_MAX_NAME_LEN];
    char             process_unit[LOPA_MAX_NAME_LEN];
    int              n_scenarios;
    lopa_scenario_t  scenarios[LOPA_MAX_SCENARIOS];
    double           company_tolerable_fatality;
    double           company_tolerable_environmental;
    double           company_tolerable_asset;
    int              is_company_criteria_set;
    int              revision_number;
    char             team_members[LOPA_MAX_DESC_LEN];
    char             date[32];
} lopa_study_t;

/* ?? LOPA Scenario API ???????????????????????????????????????????????????????? */

/**
 * lopa_scenario_init ? Initialize a LOPA scenario with zero values.
 * All frequencies = 0, all PFDs = 1 (no credit). Must be populated
 * before use.
 * Complexity: O(LOPA_MAX_IPLS) for zeroing.
 *
 * @param scn    Pointer to caller-allocated scenario
 * @param id     Unique scenario identifier
 * @param name   Scenario name (e.g., "Reactor overpressure due to cooling loss")
 */
void lopa_scenario_init(lopa_scenario_t *scn, int id, const char *name);

/**
 * lopa_scenario_set_ie ? Set the initiating event for this scenario.
 * Copies IE data into the scenario.
 * Complexity: O(1) for struct copy.
 *
 * @param scn  Scenario
 * @param ie   Fully initialized initiating event
 */
void lopa_scenario_set_ie(lopa_scenario_t *scn, const lopa_ie_t *ie);

/**
 * lopa_scenario_set_consequence ? Set the consequence for this scenario.
 * Complexity: O(1) for struct copy.
 *
 * @param scn   Scenario
 * @param cons  Fully initialized consequence
 */
void lopa_scenario_set_consequence(lopa_scenario_t *scn,
                                    const lopa_consequence_t *cons);

/**
 * lopa_scenario_add_ipl ? Add an IPL to the scenario's protection layers.
 * Returns the index of the added IPL, or -1 if the scenario is full.
 * Automatically validates IPL independence from the IE.
 * Complexity: O(1).
 *
 * @param scn  Scenario
 * @param ipl  Fully initialized IPL
 * @return     IPL index, or -1 on failure
 */
int lopa_scenario_add_ipl(lopa_scenario_t *scn, const lopa_ipl_t *ipl);

/**
 * lopa_scenario_add_cm ? Add a conditional modifier to the scenario.
 * Returns the index, or -1 if full.
 * Complexity: O(1).
 *
 * @param scn  Scenario
 * @param cm   Fully initialized conditional modifier
 * @return     CM index, or -1 on failure
 */
int lopa_scenario_add_cm(lopa_scenario_t *scn, const lopa_cm_t *cm);

/**
 * lopa_scenario_calculate_mel ? Compute the Mitigated Event Likelihood.
 *
 * Formula: MEL = IE_freq ? (? PFD_ipl_i) ? (? CM_j)
 *
 * This is the central LOPA computation. The result determines whether
 * additional risk reduction (SIF) is needed.
 *
 * Handles edge cases:
 *   - IE_freq ? 0 ? MEL = 0
 *   - No IPLs ? all PFDs implicitly 1.0
 *   - Any PFD > 1.0 ? clamped to 1.0
 *   - Any CM > 1.0 ? clamped to 1.0
 *
 * Complexity: O(N_ipl + N_cm).
 *
 * @param scn  The scenario (read-only)
 * @return     Mitigated Event Likelihood [yr??]
 */
double lopa_scenario_calculate_mel(const lopa_scenario_t *scn);

/**
 * lopa_scenario_calculate_mel_uncertainty ? Compute MEL with upper/lower bounds
 * using the IE and PFD confidence intervals.
 * Uses interval arithmetic: bound multiplication.
 * Complexity: O(N).
 *
 * @param scn          Scenario
 * @param mel_lower    Output: lower-bound MEL
 * @param mel_upper    Output: upper-bound MEL
 * @param mel_central  Output: central-estimate MEL
 */
void lopa_scenario_calculate_mel_uncertainty(const lopa_scenario_t *scn,
                                              double *mel_lower,
                                              double *mel_upper,
                                              double *mel_central);

/**
 * lopa_scenario_determine_sil ? Determine the required SIL for the SIF
 * gap in this scenario.
 *
 * Algorithm:
 *   1. Compute MEL (mitigated by non-SIF IPLs only)
 *   2. Compute required RRF = MEL / tolerable_frequency
 *   3. If RRF ? 1: no SIF needed
 *   4. Map RRF to SIL per IEC 61511-1 Table 2:
 *        RRF ? (10, 100]     ? SIL 1
 *        RRF ? (100, 1000]   ? SIL 2
 *        RRF ? (1000, 10000] ? SIL 3
 *        RRF > 10000         ? SIL 4 or redesign
 *
 * Edge cases:
 *   - tolerable_frequency ? 0 ? returns LOPA_SIL_BEYOND (redesign)
 *   - MEL ? 0 ? returns LOPA_SIL_NONE (no risk)
 *
 * Complexity: O(N_ipl + N_cm).
 *
 * @param scn  The scenario
 */
void lopa_scenario_determine_sil(lopa_scenario_t *scn);

/**
 * lopa_scenario_validate ? Perform completeness and quality check on
 * a LOPA scenario.
 *
 * Checks:
 *   1. IE frequency is credible (> 0 and > LOPA_MIN_CREDIBLE_FREQ or documented)
 *   2. Consequence severity is defined (not default 0)
 *   3. Tolerable frequency is set
 *   4. All credited IPLs pass seven-attribute check
 *   5. IPLs are independent from IE
 *   6. No common cause between IPLs
 *   7. Conditional modifiers are valid
 *   8. Result is consistent (no internal contradictions)
 *
 * Complexity: O(N_ipl?) for pairwise independence check.
 *
 * @param scn  Scenario (sets is_validated = 1 on success)
 * @return     1 if valid, 0 if issues found
 */
int lopa_scenario_validate(lopa_scenario_t *scn);

/**
 * lopa_scenario_print_report ? Print a formatted LOPA scenario report
 * to stdout. Displays all inputs, intermediate values, and the final
 * SIL determination result.
 * Complexity: O(N_ipl + N_cm).
 *
 * @param scn  The scenario to report
 */
void lopa_scenario_print_report(const lopa_scenario_t *scn);

/* ?? LOPA Study API ?????????????????????????????????????????????????????????? */

/**
 * lopa_study_init ? Initialize a LOPA study with title and facility info.
 * Sets all scenarios to empty.
 * Complexity: O(LOPA_MAX_SCENARIOS).
 *
 * @param study      Pointer to caller-allocated study
 * @param title      Study title
 * @param facility   Facility name
 * @param unit       Process unit name
 */
void lopa_study_init(lopa_study_t *study, const char *title,
                     const char *facility, const char *unit);

/**
 * lopa_study_add_scenario ? Add a scenario to the study.
 * Returns scenario index, or -1 if study is full.
 * Complexity: O(1).
 *
 * @param study  The LOPA study
 * @param scn    The scenario (copied into study)
 * @return       Scenario index in study array
 */
int lopa_study_add_scenario(lopa_study_t *study, const lopa_scenario_t *scn);

/**
 * lopa_study_run_all ? Execute LOPA calculation for all scenarios in the study.
 * For each scenario: validate, compute MEL, determine SIL.
 * Complexity: O(N_scenarios ? N_ipl?).
 *
 * @param study  The LOPA study (scenarios updated in-place)
 * @return       Number of scenarios successfully processed
 */
int lopa_study_run_all(lopa_study_t *study);

/**
 * lopa_study_summary ? Print a summary table of all scenarios with their
 * required SIL levels.
 * Complexity: O(N_scenarios).
 *
 * @param study  The LOPA study
 */
void lopa_study_summary(const lopa_study_t *study);

/**
 * lopa_study_count_by_sil ? Count scenarios by required SIL level.
 * Complexity: O(N_scenarios).
 *
 * @param study      The LOPA study
 * @param counts[6]  Output: counts for SIL_NONE through SIL_BEYOND
 */
void lopa_study_count_by_sil(const lopa_study_t *study, int counts[6]);

/**
 * lopa_study_max_sil ? Find the highest SIL required across all scenarios.
 * Complexity: O(N_scenarios).
 *
 * @param study  The LOPA study
 * @return       Highest SIL level
 */
lopa_sil_level_t lopa_study_max_sil(const lopa_study_t *study);

/**
 * lopa_scenario_get_sil_name ? Return human-readable SIL string.
 * Complexity: O(1).
 */
const char *lopa_scenario_get_sil_name(lopa_sil_level_t sil);

/**
 * lopa_result_name ? Return human-readable result string.
 * Complexity: O(1).
 */
const char *lopa_result_name(lopa_result_t result);

/**
 * lopa_rrf_to_sil ? Convert an RRF value to SIL level.
 * Per IEC 61511-1 Table 2:
 *   RRF ? 10         ? SIL_NONE
 *   RRF ? (10, 100]  ? SIL_1
 *   RRF ? (100,1000] ? SIL_2
 *   RRF ? (1e3,1e4]  ? SIL_3
 *   RRF ? (1e4,1e5]  ? SIL_4
 *   RRF > 1e5        ? SIL_BEYOND
 * Complexity: O(1).
 */
lopa_sil_level_t lopa_rrf_to_sil(double rrf);

/**
 * lopa_sil_to_pfd_target ? Convert SIL to target PFD upper bound.
 * Complexity: O(1).
 */
double lopa_sil_to_pfd_target(lopa_sil_level_t sil);

#ifdef __cplusplus
}
#endif

#endif /* LOPA_SCENARIO_H */
