/*
 * lopa_risk_graph.h ? Risk Graph Method for SIL Determination
 * Reference: IEC 61511-3:2016 Annex D, IEC 61508-5 Annex D
 *
 * The Risk Graph is a qualitative alternative to LOPA for SIL
 * determination, suitable for lower-complexity scenarios. It uses
 * four parameters to arrive at a required SIL:
 *
 *   C = Consequence parameter (CA, CB, CC, CD)
 *   F = Frequency and exposure time (FA, FB)
 *   P = Possibility of avoiding the hazardous event (PA, PB)
 *   W = Probability of the unwanted occurrence (W1, W2, W3)
 *
 * The method traverses the risk graph from left to right, with each
 * parameter branching to different paths, arriving at one of:
 *   ? (no safety requirement)
 *   a (no special safety requirements)
 *   b (a single SIF is not sufficient)
 *   1, 2, 3, 4 (SIL 1 through SIL 4)
 *
 * This module implements both the standard IEC 61511-3 risk graph
 * and the calibrated risk graph with numerical parameterization.
 */

#ifndef LOPA_RISK_GRAPH_H
#define LOPA_RISK_GRAPH_H

#include "lopa_common.h"
#include "lopa_event.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ?? Risk Graph Parameters ????????????????????????????????????????????????????? */

typedef enum {
    RG_C_CA = 0,  /* Minor injury */
    RG_C_CB = 1,  /* Serious injury, permanent disability (single) */
    RG_C_CC = 2,  /* Single fatality */
    RG_C_CD = 3   /* Multiple fatalities */
} rg_consequence_t;

typedef enum {
    RG_F_FA = 0,  /* Rare to more often exposure */
    RG_F_FB = 1   /* Frequent to permanent exposure */
} rg_exposure_t;

typedef enum {
    RG_P_PA = 0,  /* Possible under certain conditions */
    RG_P_PB = 1   /* Almost impossible */
} rg_avoidance_t;

typedef enum {
    RG_W_W1 = 0,  /* Very slight probability */
    RG_W_W2 = 1,  /* Slight probability */
    RG_W_W3 = 2   /* Relatively high probability */
} rg_demand_rate_t;

/* ?? Risk Graph Result ???????????????????????????????????????????????????????? */
/*
 * Per IEC 61511-3 Annex D, the risk graph yields:
 *   ?    : No safety requirement
 *   a    : No special safety requirements
 *   b    : A single SIF is insufficient (two or more SIFs needed)
 *   SIL1-4: Required SIL level
 *
 * ROUTE_B means the user should split the scenario into multiple SIFs
 * or consider inherently safer design.
 */
typedef enum {
    RG_NONE        = -1,
    RG_A           = 0,
    RG_SIL1        = 1,
    RG_SIL2        = 2,
    RG_SIL3        = 3,
    RG_SIL4        = 4,
    RG_ROUTE_B     = 5
} rg_result_t;

/* ?? Calibrated Risk Graph ???????????????????????????????????????????????????? */
/*
 * IEC 61511-3 Annex D also permits calibration of the risk graph
 * parameters to align with the company's tolerable risk criteria.
 *
 * Each parameter node is assigned a numerical range, enabling
 * semi-quantitative risk graph usage. The calibrated graph maps:
 *
 *   (C, F, P, W) ? Required RRF ? SIL
 *
 * This bridges qualitative risk graphs and quantitative LOPA.
 */
typedef struct {
    int     is_calibrated;
    double  ca_severity_weight;
    double  cb_severity_weight;
    double  cc_severity_weight;
    double  cd_severity_weight;
    double  fa_exposure_factor;
    double  fb_exposure_factor;
    double  pa_avoidance_factor;
    double  pb_avoidance_factor;
    double  w1_demand_lower;
    double  w1_demand_upper;
    double  w2_demand_lower;
    double  w2_demand_upper;
    double  w3_demand_lower;
    double  w3_demand_upper;
    double  tolerable_fatality_rate;
    double  sil1_rrf_boundary;
    double  sil2_rrf_boundary;
    double  sil3_rrf_boundary;
    double  sil4_rrf_boundary;
} rg_calibration_t;

/**
 * rg_traverse ? Execute the standard IEC 61511-3 risk graph traversal.
 *
 * The standard risk graph is traversed as a decision tree:
 *
 *   C ? F ? P ? W ? Result
 *
 * Each parameter selects a path, and the final node determines the
 * safety requirement.
 *
 * Reference: IEC 61511-3:2016 Figure D.1 (Risk graph for personnel safety).
 *
 * Complexity: O(1).
 *
 * @param C  Consequence parameter
 * @param F  Frequency and exposure time
 * @param P  Possibility of avoiding the hazard
 * @param W  Demand rate / probability of occurrence
 * @return   Risk graph result
 */
rg_result_t rg_traverse(rg_consequence_t C, rg_exposure_t F,
                        rg_avoidance_t P, rg_demand_rate_t W);

/**
 * rg_traverse_calibrated ? Execute a calibrated (semi-quantitative)
 * risk graph with numerical factors.
 *
 * Formula:
 *   RRF_required = C_weight ? F_factor / (P_factor ? W_range_midpoint)
 *                 / tolerable_fatality_rate
 *
 *   SIL = f(RRF_required) per calibrated boundaries.
 *
 * This produces more precise and company-specific results than the
 * uncalibrated risk graph, while retaining simplicity.
 *
 * Complexity: O(1).
 *
 * @param calib   Calibration parameters
 * @param C       Consequence parameter
 * @param F       Exposure parameter
 * @param P       Avoidance parameter
 * @param W       Demand rate parameter
 * @return        Required SIL level
 */
lopa_sil_level_t rg_traverse_calibrated(const rg_calibration_t *calib,
                                         rg_consequence_t C, rg_exposure_t F,
                                         rg_avoidance_t P, rg_demand_rate_t W);

/**
 * rg_calibration_init_default ? Initialize a risk graph calibration
 * with IEC 61511-3 Annex D default factors.
 *
 * The default calibration maps the standard qualitative graph to
 * representative numerical values that produce the same SIL outcomes
 * as the published risk graph.
 *
 * Complexity: O(1).
 *
 * @param calib  Pointer to caller-allocated calibration struct
 */
void rg_calibration_init_default(rg_calibration_t *calib);

/**
 * rg_calibrate_to_tolerable_risk ? Adjust risk graph calibration
 * factors to align with a company's tolerable risk criteria.
 *
 * This enables the risk graph to produce results consistent with
 * LOPA and QRA for the same scenarios, ensuring a unified risk
 * acceptance framework.
 *
 * Complexity: O(1).
 *
 * @param calib                Calibration to adjust
 * @param tolerable_fatality   Company tolerable fatality rate [yr??]
 * @param sil1_boundary        RRF threshold for SIL 1
 * @param sil2_boundary        RRF threshold for SIL 2
 * @param sil3_boundary        RRF threshold for SIL 3
 * @param sil4_boundary        RRF threshold for SIL 4
 */
void rg_calibrate_to_tolerable_risk(rg_calibration_t *calib,
                                     double tolerable_fatality,
                                     double sil1_boundary,
                                     double sil2_boundary,
                                     double sil3_boundary,
                                     double sil4_boundary);

/**
 * rg_compare_with_lopa ? Compare the SIL result from the risk graph
 * with the result from a full LOPA. Returns the difference in SIL
 * levels (0 = agreement, positive = risk graph more conservative).
 *
 * This is a key validation: risk graphs should not be less conservative
 * than LOPA for the same scenario.
 *
 * Complexity: O(1).
 *
 * @param rg_sil    SIL from risk graph
 * @param lopa_sil  SIL from LOPA
 * @return          Difference (rg_sil - lopa_sil)
 */
int rg_compare_with_lopa(lopa_sil_level_t rg_sil, lopa_sil_level_t lopa_sil);

/**
 * rg_validate_consistency ? Check that a risk graph calibration
 * produces internally consistent results across all parameter
 * combinations (6?2?2?3 = 72 combinations).
 *
 * A valid calibration must be monotonic:
 *   - Higher C ? same or higher SIL (never lower)
 *   - Higher F ? same or higher SIL
 *   - More difficult P ? same or lower SIL
 *   - Higher W ? same or higher SIL
 *
 * Complexity: O(C?F?P?W) = O(72) = O(1).
 *
 * @param calib  The calibration to validate
 * @return       1 if consistent, 0 if monotonicity violated
 */
int rg_validate_consistency(const rg_calibration_t *calib);

/* ?? String Conversion ???????????????????????????????????????????????????????? */

/**
 * rg_result_to_sil ? Convert a risk graph result to SIL level.
 * RG_NONE and RG_A ? SIL_NONE. RG_ROUTE_B ? SIL_BEYOND.
 * Complexity: O(1).
 */
lopa_sil_level_t rg_result_to_sil(rg_result_t result);

/**
 * rg_result_name ? Return human-readable name for a risk graph result.
 * Complexity: O(1).
 */
const char *rg_result_name(rg_result_t result);

/**
 * rg_consequence_name ? Return string for consequence parameter.
 * Complexity: O(1).
 */
const char *rg_consequence_name(rg_consequence_t c);

#ifdef __cplusplus
}
#endif

#endif /* LOPA_RISK_GRAPH_H */
