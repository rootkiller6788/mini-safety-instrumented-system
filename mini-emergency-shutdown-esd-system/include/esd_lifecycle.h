/**
 * @file include/esd_lifecycle.h
 * @brief ESD Safety Lifecycle — IEC 61511-1 Phases, SIF Design, Verification
 *
 * Reference Standards:
 *   - IEC 61511-1:2016 Clause 5 — Management of Functional Safety
 *   - IEC 61511-1:2016 Clause 6 — Safety Lifecycle Requirements
 *   - IEC 61511-1:2016 Clause 7 — Verification
 *   - IEC 61511-1:2016 Clause 8 — Process Hazard and Risk Assessment
 *   - IEC 61511-1:2016 Clause 9 — Allocation of Safety Functions
 *   - IEC 61511-1:2016 Clause 10 — SIS Safety Requirements Specification
 *   - IEC 61511-1:2016 Clause 11 — SIS Design and Engineering
 *   - IEC 61511-1:2016 Clause 12 — FAT/SAT/Installation/Commissioning
 *   - IEC 61511-1:2016 Clause 13 — SIS Safety Validation
 *   - IEC 61511-1:2016 Clause 14 — SIS Operation and Maintenance
 *   - IEC 61511-1:2016 Clause 15 — SIS Modification
 *   - IEC 61511-1:2016 Clause 16 — SIS Decommissioning
 *
 * Knowledge Coverage: L2 (Core Concepts), L4 (Laws/Standards), L7 (Applications)
 *
 * The safety lifecycle is the backbone of functional safety management.
 * It ensures a systematic, documented approach from hazard identification
 * through operation to decommissioning.
 *
 * Stanford ENGR205 — Process safety lifecycle management
 * CMU 24-677 — Safety requirements engineering
 * Georgia Tech ECE 6550 — Verification and validation methodology
 * Purdue ME 575 — Industrial safety lifecycle implementation
 * RWTH Aachen — IEC 61511 lifecycle compliance engineering
 * Tsinghua — 过程安全生命周期管理
 */

#ifndef ESD_LIFECYCLE_H
#define ESD_LIFECYCLE_H

#include "esd_core.h"
#include "esd_voting.h"
#include <stdint.h>
#include <stdbool.h>
#include <time.h>

/* ===========================================================================
 * L1 — Safety Lifecycle Phases (IEC 61511-1 Figure 6)
 * =========================================================================== */

typedef enum {
    ESD_LC_PHASE_HAZARD_RISK_ASSESS = 0,
    ESD_LC_PHASE_ALLOCATION         = 1,
    ESD_LC_PHASE_SRS                = 2,  /**< Safety Requirements Specification */
    ESD_LC_PHASE_DESIGN             = 3,
    ESD_LC_PHASE_FAT                = 4,  /**< Factory Acceptance Test */
    ESD_LC_PHASE_INSTALLATION       = 5,
    ESD_LC_PHASE_SAT                = 6,  /**< Site Acceptance Test */
    ESD_LC_PHASE_VALIDATION         = 7,
    ESD_LC_PHASE_OPERATION          = 8,
    ESD_LC_PHASE_MODIFICATION       = 9,
    ESD_LC_PHASE_DECOMMISSIONING    = 10,
    ESD_LC_PHASE_COUNT              = 11
} esd_lifecycle_phase_t;

extern const char* esd_lifecycle_phase_names[ESD_LC_PHASE_COUNT];

/* ===========================================================================
 * L1 — Safety Requirement Specification (SRS) Entry
 *
 * The SRS is the foundation document for SIS design.
 * Each SIF must have a complete SRS entry per IEC 61511-1 Clause 10.
 * =========================================================================== */

typedef struct {
    uint32_t    sif_id;
    char        sif_name[64];
    char        hazard_description[120];
    char        safe_state_description[120];

    /** SIL target from risk assessment (LOPA or risk graph) */
    esd_sil_level_t sil_target;

    /** Demand mode: low-demand (<1/year) or high-demand/continuous */
    bool        is_low_demand;

    /** Maximum allowable response time (seconds) */
    double      max_response_time_s;

    /** Process safety time: time from hazard to unacceptable consequence */
    double      process_safety_time_s;

    /** Required Risk Reduction Factor (RRF) */
    double      required_rrf;

    /** Target PFDavg */
    double      target_pfdavg;

    /** Trip setpoint and rationale */
    double      trip_setpoint;
    char        trip_setpoint_unit[16];
    char        trip_setpoint_rationale[80];

    /** Sensor subsystem architecture */
    esd_voting_architecture_t sensor_architecture;

    /** Logic solver architecture */
    esd_voting_architecture_t logic_architecture;

    /** Final element subsystem architecture */
    esd_voting_architecture_t final_element_architecture;

    /** Proof test interval (hours) */
    double      proof_test_interval_hours;

    /** Required spurious trip rate (trips/year, max) */
    double      max_spurious_trip_rate;

    /** Reset strategy */
    esd_reset_mode_t reset_mode;

    /** Override/bypass maximum duration (hours) */
    double      max_bypass_duration_hours;

    /** SRS verified by (engineer name) */
    char        verified_by[32];
    time_t      verification_date;

    /** Status */
    bool        approved;
    bool        implemented;
    bool        validated;
} esd_srs_entry_t;

/* ===========================================================================
 * L2 — Risk Assessment: LOPA (Layer of Protection Analysis)
 *
 * LOPA determines the required SIL by evaluating:
 *   1. Initiating event frequency (IE)
 *   2. Independent protection layers (IPL) that reduce risk
 *   3. Tolerable risk target
 *
 * Required RRF = IE * PFD_IPL1 * PFD_IPL2 * ... / Tolerable_Risk
 * Required SIL = lookup from RRF table.
 *
 * Reference: CCPS LOPA Handbook (2001)
 * =========================================================================== */

typedef struct {
    double initiating_event_freq;  /**< Initiating event frequency (per year) */
    double tolerable_risk;         /**< Tolerable risk frequency (per year) */
    uint32_t num_ipls;
    double ipl_pfds[10];           /**< PFD of each independent protection layer */
    uint32_t num_ipls_used;
} esd_lopa_input_t;

typedef struct {
    double required_rrf;
    esd_sil_level_t required_sil;
    double mitigated_risk;
    bool   risk_tolerable;
    char   commentary[200];
} esd_lopa_result_t;

/**
 * Perform LOPA to determine required RRF and SIL.
 *
 * Theorem (CCPS LOPA):
 *   RRF_required = (IE * product(PFD_ipl_i)) / tolerable_risk
 *
 * @param input   LOPA input parameters
 * @param result  Output: LOPA results
 *
 * Complexity: O(n) where n = number of IPLs
 */
void esd_lopa_analyse(const esd_lopa_input_t *input,
                       esd_lopa_result_t *result);

/* ===========================================================================
 * L2 — Risk Graph (IEC 61511-3 Annex D)
 *
 * Qualitative SIL determination based on:
 *   C = Consequence (CA=minor, CB=serious, CC=major, CD=catastrophic)
 *   F = Frequency/exposure (FA=rare, FB=frequent)
 *   P = Possibility of avoidance (PA=possible, PB=almost impossible)
 *   W = Demand rate (W1=very low, W2=low, W3=high)
 *
 * Parameters map to SIL via a calibrated risk graph table.
 * =========================================================================== */

typedef enum {
    ESD_RG_C_CA = 0,  /**< Minor injury */
    ESD_RG_C_CB = 1,  /**< Serious injury, one fatality possible */
    ESD_RG_C_CC = 2,  /**< Multiple fatalities */
    ESD_RG_C_CD = 3   /**< Catastrophic, many fatalities */
} esd_risk_graph_consequence_t;

typedef enum {
    ESD_RG_F_FA = 0,  /**< Rare to more often exposure */
    ESD_RG_F_FB = 1   /**< Frequent to permanent exposure */
} esd_risk_graph_exposure_t;

typedef enum {
    ESD_RG_P_PA = 0,  /**< Avoidance possible under some conditions */
    ESD_RG_P_PB = 1   /**< Avoidance almost impossible */
} esd_risk_graph_avoidance_t;

typedef enum {
    ESD_RG_W_W1 = 0,  /**< Very low demand rate */
    ESD_RG_W_W2 = 1,  /**< Low demand rate */
    ESD_RG_W_W3 = 2   /**< High demand rate */
} esd_risk_graph_demand_t;

/**
 * Determine SIL using the IEC 61511-3 Risk Graph method.
 *
 * @param C  Consequence parameter
 * @param F  Frequency/exposure parameter
 * @param P  Possibility of avoidance parameter
 * @param W  Demand rate parameter
 * @return Required SIL level
 *
 * Complexity: O(1) — table lookup
 */
esd_sil_level_t esd_risk_graph_sil(esd_risk_graph_consequence_t C,
                                    esd_risk_graph_exposure_t F,
                                    esd_risk_graph_avoidance_t P,
                                    esd_risk_graph_demand_t W);

/* ===========================================================================
 * L4 — SIS Safety Lifecycle Audit Functions
 * =========================================================================== */

/**
 * Verify that an SRS entry is complete per IEC 61511-1 Clause 10.
 *
 * @param srs  SRS entry to verify
 * @param missing_fields  Output: bitmask of missing required fields
 * @return true if SRS is complete
 *
 * Complexity: O(1) — field-by-field check
 */
bool esd_srs_verify_completeness(const esd_srs_entry_t *srs,
                                  uint32_t *missing_fields);

/**
 * Compute lifecycle compliance score (0.0-1.0).
 *
 * Evaluates completion of each lifecycle phase and weights
 * by criticality.
 *
 * @param phase_status Array of bool: phases completed
 * @param num_phases   Number of phases
 * @return Compliance score (0.0-1.0)
 *
 * Complexity: O(n) where n = num_phases
 */
double esd_lifecycle_compliance_score(const bool *phase_status,
                                       uint32_t num_phases);

/**
 * Determine minimum documentation required for a lifecycle phase.
 *
 * @param phase  Lifecycle phase
 * @return Number of required documents
 *
 * Complexity: O(1)
 */
uint32_t esd_lifecycle_required_documents(esd_lifecycle_phase_t phase);

/**
 * Verify that proof test interval achieves target PFDavg.
 *
 * Compares: lambda_du * TI / 2 <= PFDavg_target (for 1oo1).
 * For other architectures, uses full PFDavg formula.
 *
 * @param params         PFDavg parameters (architecture, lambda_du, etc.)
 * @param target_pfdavg  Target PFDavg from SRS
 * @return true if TI is acceptable
 *
 * Complexity: O(1)
 */
bool esd_verify_ti_adequacy(const esd_pfdavg_params_t *params,
                             double target_pfdavg);

/**
 * Compute safety lifecycle cost estimate.
 *
 * Includes:
 *   - Design and engineering (fixed)
 *   - Hardware cost per channel
 *   - Installation and commissioning
 *   - Operation and maintenance (per year)
 *   - Proof testing (per test * tests over lifetime)
 *   - Spurious trip cost (probability * cost per trip)
 *
 * @param num_channels        Number of redundant channels
 * @param lifetime_years      Expected system lifetime
 * @param ti_hours            Proof test interval
 * @param cost_per_proof_test Cost per proof test (labour + parts)
 * @param str_per_year        Spurious trip rate
 * @param cost_per_spurious   Cost per spurious trip event
 * @param engineering_cost    Fixed design/engineering cost
 * @param hardware_cost_per_channel Hardware cost per channel
 * @return Total lifecycle cost in arbitrary cost units
 *
 * Complexity: O(1)
 */
double esd_lifecycle_cost_estimate(uint32_t num_channels,
                                    double lifetime_years,
                                    double ti_hours,
                                    double cost_per_proof_test,
                                    double str_per_year,
                                    double cost_per_spurious,
                                    double engineering_cost,
                                    double hardware_cost_per_channel);

#endif /* ESD_LIFECYCLE_H */
