/*
 * lopa_risk_graph.c ? Risk Graph Method Implementation
 * Reference: IEC 61511-3:2016 Annex D, IEC 61508-5 Annex D
 *
 * Implements the standard IEC 61511-3 qualitative risk graph,
 * calibrated semi-quantitative risk graph, and calibration/validation.
 *
 * The risk graph decision tree (simplified standard graph for personnel):
 *
 *   C_A ? F_A ? P_A ? W1 ? a
 *                    ? W2 ? 1
 *                    ? W3 ? 2
 *              ? P_B ? W1 ? 1
 *                    ? W2 ? 2
 *                    ? W3 ? 3
 *        ? F_B ? P_A ? W1 ? 2
 *                    ? W2 ? 3
 *                    ? W3 ? 4
 *              ? P_B ? W1 ? 3
 *                    ? W2 ? 4
 *                    ? W3 ? b
 *
 *   C_B ? F_A ? P_A ? W1 ? 1
 *                    ? W2 ? 2
 *                    ? W3 ? 3
 *              ? P_B ? W1 ? 2
 *                    ? W2 ? 3
 *                    ? W3 ? 4
 *        ? F_B ? P_A ? W1 ? 3
 *                    ? W2 ? 4
 *                    ? W3 ? b
 *              ? P_B ? W1 ? 4
 *                    ? W2 ? b
 *                    ? W3 ? b
 *
 *   C_C ? F_A ? P_A ? W1 ? 2
 *                    ? W2 ? 3
 *                    ? W3 ? 4
 *              ? P_B ? W1 ? 3
 *                    ? W2 ? 4
 *                    ? W3 ? b
 *        ? F_B ? P_A ? W1 ? 4
 *                    ? W2 ? b
 *                    ? W3 ? b
 *              ? P_B ? W1 ? b
 *                    ? [all W ? b]
 *
 *   C_D ? [all paths ? b] (single SIF insufficient)
 */
#include "lopa_risk_graph.h"
#include <string.h>
#include <math.h>

/*
 * Standard risk graph lookup table.
 * Indexed by [C][F][P][W].
 * Returns 0-4 = SIL 1-4, 5 = RG_A ("a"), 6 = RG_ROUTE_B ("b").
 * -1 = RG_NONE ("?").
 */
static const int rg_table[4][2][2][3] = {
    /* C = CA */
    { /* F = FA */
        { /* P = PA */ { 5, 1, 2 },    /* W1, W2, W3 */
          /* P = PB */ { 1, 2, 3 } },
        { /* F = FB */ { 2, 3, 4 },    /* W1, W2, W3 */
          /* P = PB */ { 3, 4, 6 } }
    },
    /* C = CB */
    { /* F = FA */
        { /* P = PA */ { 1, 2, 3 },
          /* P = PB */ { 2, 3, 4 } },
        { /* F = FB */ { 3, 4, 6 },
          /* P = PB */ { 4, 6, 6 } }
    },
    /* C = CC */
    { /* F = FA */
        { /* P = PA */ { 2, 3, 4 },
          /* P = PB */ { 3, 4, 6 } },
        { /* F = FB */ { 4, 6, 6 },
          /* P = PB */ { 6, 6, 6 } }
    },
    /* C = CD */
    { /* F = FA */
        { /* P = PA */ { 6, 6, 6 },
          /* P = PB */ { 6, 6, 6 } },
        { /* F = FB */ { 6, 6, 6 },
          /* P = PB */ { 6, 6, 6 } }
    }
};

rg_result_t rg_traverse(rg_consequence_t C, rg_exposure_t F,
                        rg_avoidance_t P, rg_demand_rate_t W)
{
    if (C > RG_C_CD || F > RG_F_FB || P > RG_P_PB || W > RG_W_W3) {
        return RG_NONE;
    }
    int raw = rg_table[(int)C][(int)F][(int)P][(int)W];
    if (raw == 5) return RG_A;
    if (raw == 6) return RG_ROUTE_B;
    if (raw >= 1 && raw <= 4) return (rg_result_t)(raw);
    return RG_NONE;
}

void rg_calibration_init_default(rg_calibration_t *calib)
{
    if (!calib) return;
    memset(calib, 0, sizeof(rg_calibration_t));
    calib->is_calibrated = 1;
    calib->ca_severity_weight = 0.01;
    calib->cb_severity_weight = 0.1;
    calib->cc_severity_weight = 1.0;
    calib->cd_severity_weight = 10.0;
    calib->fa_exposure_factor = 0.1;
    calib->fb_exposure_factor = 1.0;
    calib->pa_avoidance_factor = 0.1;
    calib->pb_avoidance_factor = 0.9;
    calib->w1_demand_lower = 1.0e-4;
    calib->w1_demand_upper = 1.0e-3;
    calib->w2_demand_lower = 1.0e-3;
    calib->w2_demand_upper = 1.0e-2;
    calib->w3_demand_lower = 1.0e-2;
    calib->w3_demand_upper = 1.0e-1;
    calib->tolerable_fatality_rate = 1.0e-5;
    calib->sil1_rrf_boundary = 10.0;
    calib->sil2_rrf_boundary = 100.0;
    calib->sil3_rrf_boundary = 1000.0;
    calib->sil4_rrf_boundary = 10000.0;
}

lopa_sil_level_t rg_traverse_calibrated(const rg_calibration_t *calib,
                                         rg_consequence_t C, rg_exposure_t F,
                                         rg_avoidance_t P, rg_demand_rate_t W)
{
    if (!calib || !calib->is_calibrated) {
        rg_result_t raw = rg_traverse(C, F, P, W);
        return rg_result_to_sil(raw);
    }

    double c_weight = 1.0;
    switch (C) {
        case RG_C_CA: c_weight = calib->ca_severity_weight; break;
        case RG_C_CB: c_weight = calib->cb_severity_weight; break;
        case RG_C_CC: c_weight = calib->cc_severity_weight; break;
        case RG_C_CD: c_weight = calib->cd_severity_weight; break;
    }

    double f_factor = (F == RG_F_FA) ? calib->fa_exposure_factor
                                     : calib->fb_exposure_factor;
    double p_factor = (P == RG_P_PA) ? calib->pa_avoidance_factor
                                     : calib->pb_avoidance_factor;

    double w_mid = 1.0e-2;
    switch (W) {
        case RG_W_W1:
            w_mid = sqrt(calib->w1_demand_lower * calib->w1_demand_upper);
            break;
        case RG_W_W2:
            w_mid = sqrt(calib->w2_demand_lower * calib->w2_demand_upper);
            break;
        case RG_W_W3:
            w_mid = sqrt(calib->w3_demand_lower * calib->w3_demand_upper);
            break;
    }

    double denominator = p_factor * calib->tolerable_fatality_rate;
    if (denominator <= 0.0) denominator = 1.0e-10;

    double rrf = c_weight * f_factor * w_mid / denominator;

    if (rrf <= calib->sil1_rrf_boundary)  return LOPA_SIL_NONE;
    if (rrf <= calib->sil2_rrf_boundary)  return LOPA_SIL_1;
    if (rrf <= calib->sil3_rrf_boundary)  return LOPA_SIL_2;
    if (rrf <= calib->sil4_rrf_boundary)  return LOPA_SIL_3;
    return LOPA_SIL_BEYOND;
}

void rg_calibrate_to_tolerable_risk(rg_calibration_t *calib,
                                     double tolerable_fatality,
                                     double sil1_boundary,
                                     double sil2_boundary,
                                     double sil3_boundary,
                                     double sil4_boundary)
{
    if (!calib) return;
    calib->tolerable_fatality_rate = tolerable_fatality;
    calib->sil1_rrf_boundary = sil1_boundary;
    calib->sil2_rrf_boundary = sil2_boundary;
    calib->sil3_rrf_boundary = sil3_boundary;
    calib->sil4_rrf_boundary = sil4_boundary;
    calib->is_calibrated = 1;
}

int rg_compare_with_lopa(lopa_sil_level_t rg_sil, lopa_sil_level_t lopa_sil)
{
    return (int)rg_sil - (int)lopa_sil;
}

int rg_validate_consistency(const rg_calibration_t *calib)
{
    if (!calib) return 0;
    int consistent = 1;
    rg_consequence_t c_vals[] = { RG_C_CA, RG_C_CB, RG_C_CC, RG_C_CD };
    rg_exposure_t f_vals[] = { RG_F_FA, RG_F_FB };
    rg_avoidance_t p_vals[] = { RG_P_PA, RG_P_PB };
    rg_demand_rate_t w_vals[] = { RG_W_W1, RG_W_W2, RG_W_W3 };

    int n_c = 4, n_f = 2, n_p = 2, n_w = 3;

    for (int ci = 0; ci < n_c; ci++) {
        for (int fi = 0; fi < n_f; fi++) {
            for (int pi = 0; pi < n_p; pi++) {
                for (int wi = 0; wi < n_w; wi++) {
                    int sil = (int)rg_traverse_calibrated(calib,
                        c_vals[ci], f_vals[fi], p_vals[pi], w_vals[wi]);

                    if (wi > 0) {
                        int sil_prev = (int)rg_traverse_calibrated(calib,
                            c_vals[ci], f_vals[fi], p_vals[pi], w_vals[wi-1]);
                        if (sil < sil_prev) { consistent = 0; break; }
                    }
                    if (fi > 0) {
                        int sil_prev = (int)rg_traverse_calibrated(calib,
                            c_vals[ci], f_vals[fi-1], p_vals[pi], w_vals[wi]);
                        if (sil < sil_prev) { consistent = 0; break; }
                    }
                    if (ci > 0) {
                        int sil_prev = (int)rg_traverse_calibrated(calib,
                            c_vals[ci-1], f_vals[fi], p_vals[pi], w_vals[wi]);
                        if (sil < sil_prev) { consistent = 0; break; }
                    }
                }
                if (!consistent) break;
            }
            if (!consistent) break;
        }
        if (!consistent) break;
    }
    return consistent;
}

lopa_sil_level_t rg_result_to_sil(rg_result_t result)
{
    switch (result) {
        case RG_NONE:    return LOPA_SIL_NONE;
        case RG_A:       return LOPA_SIL_NONE;
        case RG_SIL1:    return LOPA_SIL_1;
        case RG_SIL2:    return LOPA_SIL_2;
        case RG_SIL3:    return LOPA_SIL_3;
        case RG_SIL4:    return LOPA_SIL_4;
        case RG_ROUTE_B: return LOPA_SIL_BEYOND;
        default:         return LOPA_SIL_NONE;
    }
}

const char *rg_result_name(rg_result_t result)
{
    switch (result) {
        case RG_NONE:    return "No Requirement";
        case RG_A:       return "a (no special)";
        case RG_SIL1:    return "SIL 1";
        case RG_SIL2:    return "SIL 2";
        case RG_SIL3:    return "SIL 3";
        case RG_SIL4:    return "SIL 4";
        case RG_ROUTE_B: return "b (multi-SIF)";
        default:         return "?";
    }
}

const char *rg_consequence_name(rg_consequence_t c)
{
    switch (c) {
        case RG_C_CA: return "CA (Minor)";
        case RG_C_CB: return "CB (Serious)";
        case RG_C_CC: return "CC (Fatality)";
        case RG_C_CD: return "CD (Multi-Fatality)";
        default:      return "?";
    }
}
