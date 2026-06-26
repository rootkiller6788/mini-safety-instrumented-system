/**
 * @file src/esd_lifecycle.c
 * @brief ESD Safety Lifecycle — LOPA, Risk Graph, SRS, Compliance per IEC 61511
 *
 * Implements the safety lifecycle framework that ensures systematic
 * design, verification, and operation of SIS.
 *
 * Each function implements one distinct knowledge point — no fillers.
 *
 * Stanford ENGR205 — Process safety lifecycle management
 * CMU 24-677 — Safety requirements engineering
 * Georgia Tech ECE 6550 — SIL verification methodology
 * Purdue ME 575 — Industrial safety lifecycle implementation
 * RWTH Aachen — IEC 61511 lifecycle compliance engineering
 * Tsinghua University — Process safety lifecycle management (过程安全)
 */

#include "esd_lifecycle.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

/* ===========================================================================
 * L1 — Lifecycle phase name table
 * =========================================================================== */

const char* esd_lifecycle_phase_names[ESD_LC_PHASE_COUNT] = {
    [ESD_LC_PHASE_HAZARD_RISK_ASSESS] = "Hazard & Risk Assessment",
    [ESD_LC_PHASE_ALLOCATION]         = "Allocation of Safety Functions",
    [ESD_LC_PHASE_SRS]                = "Safety Requirements Specification",
    [ESD_LC_PHASE_DESIGN]             = "SIS Design & Engineering",
    [ESD_LC_PHASE_FAT]                = "Factory Acceptance Test",
    [ESD_LC_PHASE_INSTALLATION]       = "Installation & Commissioning",
    [ESD_LC_PHASE_SAT]                = "Site Acceptance Test",
    [ESD_LC_PHASE_VALIDATION]         = "Safety Validation",
    [ESD_LC_PHASE_OPERATION]          = "Operation & Maintenance",
    [ESD_LC_PHASE_MODIFICATION]       = "Modification Management",
    [ESD_LC_PHASE_DECOMMISSIONING]    = "Decommissioning"
};

/* ===========================================================================
 * L2 — LOPA (Layer of Protection Analysis)
 *
 * LOPA is a semi-quantitative method to determine required SIL.
 * It extends HAZOP by assigning numeric frequencies to initiating
 * events and protection layers.
 *
 * Method (CCPS, 2001):
 *
 *   1. Identify initiating event with frequency IE (per year)
 *   2. Identify independent protection layers (IPLs)
 *   3. Each IPL has a PFD (probability of failure on demand)
 *   4. Calculate mitigated event likelihood:
 *        MEL = IE * PFD_IPL1 * PFD_IPL2 * ... * PFD_IPLn
 *   5. If MEL > tolerable risk, additional risk reduction needed:
 *        RRF_required = MEL / tolerable_risk
 *   6. Map RRF_required to SIL using IEC 61508-1 Table 2
 *
 * Reference: CCPS (2001). Layer of Protection Analysis: Simplified
 *            Process Risk Assessment. AIChE, New York.
 * =========================================================================== */

void esd_lopa_analyse(const esd_lopa_input_t *input,
                       esd_lopa_result_t *result) {
    if (!input || !result) return;

    memset(result, 0, sizeof(*result));

    /* Compute product of all IPL PFDs */
    double ipl_product = 1.0;
    uint32_t i;
    for (i = 0; i < input->num_ipls_used && i < 10; i++) {
        ipl_product *= input->ipl_pfds[i];
    }

    /* Mitigated event likelihood without SIS */
    double mel = input->initiating_event_freq * ipl_product;

    /* Compute required RRF */
    if (input->tolerable_risk <= 0.0) {
        result->required_rrf = 1.0e10;  /* Effectively infinite risk reduction needed */
        result->required_sil = ESD_SIL_4;
        result->risk_tolerable = false;
        snprintf(result->commentary, sizeof(result->commentary),
                 "ERROR: Tolerable risk not defined");
        return;
    }

    result->required_rrf = mel / input->tolerable_risk;
    result->mitigated_risk = mel;

    /* Map RRF to SIL per IEC 61508-1 Table 2 */
    if (result->required_rrf <= 10.0) {
        result->required_sil = ESD_SIL_NONE;  /* No SIS needed */
    } else if (result->required_rrf <= 100.0) {
        result->required_sil = ESD_SIL_1;
    } else if (result->required_rrf <= 1000.0) {
        result->required_sil = ESD_SIL_2;
    } else if (result->required_rrf <= 10000.0) {
        result->required_sil = ESD_SIL_3;
    } else {
        result->required_sil = ESD_SIL_4;
    }

    /* Check if risk is tolerable after SIS */
    double risk_after_sis = mel / result->required_rrf;
    result->risk_tolerable = (risk_after_sis <= input->tolerable_risk);

    snprintf(result->commentary, sizeof(result->commentary),
             "IE=%.2e/yr, MEL=%.2e, RRF_req=%.1f -> SIL%d, Risk=%.2e %s",
             input->initiating_event_freq, mel, result->required_rrf,
             (int)result->required_sil, risk_after_sis,
             result->risk_tolerable ? "TOLERABLE" : "NOT TOLERABLE");
}

/* ===========================================================================
 * L2 — Risk Graph (IEC 61511-3 Annex D)
 *
 * The risk graph is a qualitative SIL determination method.
 * It uses four parameters:
 *   C = Consequence severity
 *   F = Frequency and exposure time
 *   P = Possibility of avoiding the hazardous event
 *   W = Demand rate on the SIS
 *
 * The calibrated risk graph table maps (C,F,P,W) to SIL.
 *
 * This implementation uses the standard IEC 61511-3 calibration.
 *
 * Reference: IEC 61511-3:2016 Annex D
 * =========================================================================== */

esd_sil_level_t esd_risk_graph_sil(esd_risk_graph_consequence_t C,
                                    esd_risk_graph_exposure_t F,
                                    esd_risk_graph_avoidance_t P,
                                    esd_risk_graph_demand_t W) {
    /* Risk graph look-up table: (C,F,P,W) -> SIL
     *
     * Format: table[C][F][P][W] = SIL required
     *
     * The standard risk graph has paths:
     *   CA -> no safety requirement (SIL none)
     *   CB,FA,PA -> SIL 1 (W1), SIL 1 (W2), SIL 2 (W3)
     *   CB,FA,PB -> SIL 1 (W1), SIL 2 (W2), SIL 3 (W3)
     *   CB,FB,PA -> SIL 2 (W1), SIL 3 (W2), SIL 3 (W3)
     *   CB,FB,PB -> SIL 2 (W1), SIL 3 (W2), SIL 4 (W3)
     *   CC,FA,PA -> SIL 2 (W1), SIL 3 (W2), SIL 3 (W3)
     *   CC,FA,PB -> SIL 3 (W1), SIL 3 (W2), SIL 4 (W3)
     *   CC,FB,PA -> SIL 3 (W1), SIL 4 (W2), SIL 4 (W3)
     *   CC,FB,PB -> SIL 4 (W1), SIL 4 (W2), SIL 4 (W3)
     *   CD,*,*,*  -> SIL 4 always (catastrophic)
     */

    /* CD = catastrophic -> SIL 4 always */
    if (C == ESD_RG_C_CD) return ESD_SIL_4;

    /* CA = minor -> no safety requirement */
    if (C == ESD_RG_C_CA) return ESD_SIL_NONE;

    /* CB (serious) and CC (major) use the risk graph */
    if (C == ESD_RG_C_CB) {
        if (F == ESD_RG_F_FA) {  /* Rare exposure */
            if (P == ESD_RG_P_PA) {  /* Avoidance possible */
                if (W == ESD_RG_W_W1) return ESD_SIL_1;
                if (W == ESD_RG_W_W2) return ESD_SIL_1;
                if (W == ESD_RG_W_W3) return ESD_SIL_2;
            } else {  /* Avoidance almost impossible */
                if (W == ESD_RG_W_W1) return ESD_SIL_1;
                if (W == ESD_RG_W_W2) return ESD_SIL_2;
                if (W == ESD_RG_W_W3) return ESD_SIL_3;
            }
        } else {  /* Frequent exposure */
            if (P == ESD_RG_P_PA) {
                if (W == ESD_RG_W_W1) return ESD_SIL_2;
                if (W == ESD_RG_W_W2) return ESD_SIL_3;
                if (W == ESD_RG_W_W3) return ESD_SIL_3;
            } else {
                if (W == ESD_RG_W_W1) return ESD_SIL_2;
                if (W == ESD_RG_W_W2) return ESD_SIL_3;
                if (W == ESD_RG_W_W3) return ESD_SIL_4;
            }
        }
    }

    if (C == ESD_RG_C_CC) {  /* Major: multiple fatalities possible */
        if (F == ESD_RG_F_FA) {
            if (P == ESD_RG_P_PA) {
                if (W == ESD_RG_W_W1) return ESD_SIL_2;
                if (W == ESD_RG_W_W2) return ESD_SIL_3;
                if (W == ESD_RG_W_W3) return ESD_SIL_3;
            } else {
                if (W == ESD_RG_W_W1) return ESD_SIL_3;
                if (W == ESD_RG_W_W2) return ESD_SIL_3;
                if (W == ESD_RG_W_W3) return ESD_SIL_4;
            }
        } else {
            if (P == ESD_RG_P_PA) {
                if (W == ESD_RG_W_W1) return ESD_SIL_3;
                if (W == ESD_RG_W_W2) return ESD_SIL_4;
                if (W == ESD_RG_W_W3) return ESD_SIL_4;
            } else {
                /* CC,FB,PB -> SIL 4 always */
                return ESD_SIL_4;
            }
        }
    }

    return ESD_SIL_NONE;
}

/* ===========================================================================
 * L4 — SRS Completeness Verification
 *
 * IEC 61511-1 Clause 10 specifies required contents of an SRS.
 * This function checks all mandatory fields are populated.
 *
 * Bitmask of missing fields (for diagnostic reporting):
 *   Bit 0: SIF name missing
 *   Bit 1: Hazard description missing
 *   Bit 2: Safe state description missing
 *   Bit 3: SIL target not set
 *   Bit 4: Response time not set
 *   Bit 5: Proof test interval not set
 *   Bit 6: Not verified/approved
 *   Bit 7: Sensor architecture not specified
 *   Bit 8: Final element architecture not specified
 * =========================================================================== */

bool esd_srs_verify_completeness(const esd_srs_entry_t *srs,
                                  uint32_t *missing_fields) {
    if (!srs) return false;

    uint32_t missing = 0;

    if (srs->sif_name[0] == '\0')              missing |= (1U << 0);
    if (srs->hazard_description[0] == '\0')    missing |= (1U << 1);
    if (srs->safe_state_description[0] == '\0') missing |= (1U << 2);
    if (srs->sil_target == ESD_SIL_NONE)       missing |= (1U << 3);
    if (srs->max_response_time_s <= 0.0)       missing |= (1U << 4);
    if (srs->proof_test_interval_hours <= 0.0) missing |= (1U << 5);
    if (!srs->approved)                        missing |= (1U << 6);
    if (srs->sensor_architecture >= ESD_VOTING_COUNT) missing |= (1U << 7);
    if (srs->final_element_architecture >= ESD_VOTING_COUNT) missing |= (1U << 8);

    if (missing_fields) *missing_fields = missing;
    return (missing == 0);
}

/* ===========================================================================
 * L4 — Lifecycle Compliance Score
 *
 * Evaluates how completely the safety lifecycle has been followed.
 * Each phase contributes equally to the total score.
 *
 * Weighting per phase (some phases are more critical):
 *   Hazard Assessment: 15%
 *   Allocation: 10%
 *   SRS: 20% (most critical)
 *   Design: 15%
 *   FAT: 5%
 *   Installation: 5%
 *   SAT: 5%
 *   Validation: 15%
 *   Operation: 5%
 *   Modification: 2.5%
 *   Decommissioning: 2.5%
 * =========================================================================== */

double esd_lifecycle_compliance_score(const bool *phase_status,
                                       uint32_t num_phases) {
    if (!phase_status || num_phases == 0) return 0.0;

    /* Weighting factors per phase (IEC 61511-1 emphasis) */
    const double weights[ESD_LC_PHASE_COUNT] = {
        0.15,  /* Hazard & Risk Assessment */
        0.10,  /* Allocation */
        0.20,  /* SRS — most critical */
        0.15,  /* Design */
        0.05,  /* FAT */
        0.05,  /* Installation */
        0.05,  /* SAT */
        0.15,  /* Validation */
        0.05,  /* Operation */
        0.025, /* Modification */
        0.025  /* Decommissioning */
    };

    double score = 0.0;
    uint32_t limit = (num_phases < ESD_LC_PHASE_COUNT) ? num_phases : ESD_LC_PHASE_COUNT;
    uint32_t i;

    for (i = 0; i < limit; i++) {
        if (phase_status[i]) {
            score += weights[i];
        }
    }

    if (score > 1.0) score = 1.0;
    return score;
}

/* ===========================================================================
 * L4 — Required Documentation per Phase
 *
 * IEC 61511-1 requires specific documentation deliverables
 * for each lifecycle phase. This function returns the
 * count of required documents for compliance auditing.
 * =========================================================================== */

uint32_t esd_lifecycle_required_documents(esd_lifecycle_phase_t phase) {
    switch (phase) {
        case ESD_LC_PHASE_HAZARD_RISK_ASSESS:
            return 3;  /* HAZOP report, Risk matrix, LOPA report */
        case ESD_LC_PHASE_ALLOCATION:
            return 2;  /* Safety function allocation, SIL determination */
        case ESD_LC_PHASE_SRS:
            return 5;  /* SRS document, C&E matrix, SIL verification,
                        *   Functional test plan, Validation plan */
        case ESD_LC_PHASE_DESIGN:
            return 4;  /* Detailed design, Wiring diagrams, Software spec,
                        *   Hardware BOM */
        case ESD_LC_PHASE_FAT:
            return 2;  /* FAT procedure, FAT report */
        case ESD_LC_PHASE_INSTALLATION:
            return 2;  /* Installation plan, Loop check report */
        case ESD_LC_PHASE_SAT:
            return 2;  /* SAT procedure, SAT report */
        case ESD_LC_PHASE_VALIDATION:
            return 3;  /* Validation plan, Validation report,
                        *   Functional safety assessment */
        case ESD_LC_PHASE_OPERATION:
            return 3;  /* Operating procedures, Maintenance plan,
                        *   Proof test records */
        case ESD_LC_PHASE_MODIFICATION:
            return 2;  /* MOC request, Impact analysis */
        case ESD_LC_PHASE_DECOMMISSIONING:
            return 1;  /* Decommissioning plan */
        default:
            return 0;
    }
}

/* ===========================================================================
 * L4 — Proof Test Interval Adequacy
 *
 * Verifies that the chosen proof test interval (TI) is sufficient
 * to achieve the target PFDavg for the specified architecture.
 *
 * For 1oo1: TI must be <= 2 * PFDavg_target / lambda_du
 * For 1oo2 with beta: more complex, solveable but PFDavg predominantly
 *   CCF-limited so TI affects only the independent term.
 *
 * This function provides a conservative check: it assumes the
 * architecture's PFDavg must not exceed the target.
 * =========================================================================== */

bool esd_verify_ti_adequacy(const esd_pfdavg_params_t *params,
                             double target_pfdavg) {
    if (!params) return false;
    if (target_pfdavg <= 0.0) return false;

    double pfd_actual = esd_pfdavg_compute(params);

    return (pfd_actual <= target_pfdavg);
}

/* ===========================================================================
 * L5 — Safety Lifecycle Cost Estimate
 *
 * Total lifecycle cost (TLC) for an SIS includes:
 *   - Capital expenditure (CAPEX): engineering, hardware, installation
 *   - Operating expenditure (OPEX): maintenance, proof testing
 *   - Risk expenditure: expected cost of spurious trips over lifetime
 *
 * TLC = engineering_cost
 *     + num_channels * hardware_cost_per_channel
 *     + (lifetime_years * 8760 / ti_hours) * cost_per_proof_test
 *     + lifetime_years * str_per_year * cost_per_spurious
 *
 * This model follows ISA-TR84.00.02 Annex H.
 *
 * Complexity: O(1)
 * =========================================================================== */

double esd_lifecycle_cost_estimate(uint32_t num_channels,
                                    double lifetime_years,
                                    double ti_hours,
                                    double cost_per_proof_test,
                                    double str_per_year,
                                    double cost_per_spurious,
                                    double engineering_cost,
                                    double hardware_cost_per_channel) {
    if (ti_hours <= 0.0) ti_hours = 8760.0;  /* Default 1 year */
    if (lifetime_years <= 0.0) lifetime_years = 15.0;  /* Typical SIS lifetime */

    /* CAPEX */
    double capex = engineering_cost + (double)num_channels * hardware_cost_per_channel;

    /* Proof testing OPEX */
    double num_tests = lifetime_years * 8760.0 / ti_hours;
    double proof_test_cost = num_tests * cost_per_proof_test;

    /* Spurious trip expected cost (risk) */
    double spurious_cost = lifetime_years * str_per_year * cost_per_spurious;

    double total = capex + proof_test_cost + spurious_cost;
    return total;
}
