/**
 * @file include/bms_safety.h
 * @brief BMS Safety Shutdown Logic — IEC 61511 Safety Instrumented Functions
 *
 * Reference Standards:
 *   - IEC 61511-1:2016 — SIS for the Process Industry Sector
 *   - IEC 61508-2:2010 — Requirements for E/E/PE safety-related systems
 *   - NFPA 85 §5 — Combustion safeguards
 *   - ISA-TR84.00.02 — Safety Integrity Level (SIL) Verification
 *
 * Knowledge Coverage: L4 (Engineering Laws), L2 (Core Concepts)
 *
 * Stanford EE392 — Safety instrumented system architecture design patterns
 * Georgia Tech ECE6550 — Safety-critical system state enforcement
 */

#ifndef BMS_SAFETY_H
#define BMS_SAFETY_H

#include "bms_core.h"
#include <stdint.h>
#include <stdbool.h>

/* ---------------------------------------------------------------------------
 * L4 — IEC 61508/61511 Safety Integrity Levels
 * ------------------------------------------------------------------------- */

/** Safety Integrity Level per IEC 61508-1 Table 2 */
typedef enum {
    SIL_NONE = 0,    /**< No special safety requirements */
    SIL_1,           /**< PFDavg ∈ [10⁻², 10⁻¹); RRF ≥ 10   */
    SIL_2,           /**< PFDavg ∈ [10⁻³, 10⁻²); RRF ≥ 100  */
    SIL_3,           /**< PFDavg ∈ [10⁻⁴, 10⁻³); RRF ≥ 1000 */
    SIL_4            /**< PFDavg ∈ [10⁻⁵, 10⁻⁴); RRF ≥ 10000 (rare in process sector) */
} bms_sil_level_t;

/** Safety Instrumented Function (SIF) — IEC 61511-1 §3.2.68 */
typedef struct {
    uint32_t        sif_id;           /**< SIF tag per plant safety requirements spec */
    const char*     description;      /**< Functional description */
    bms_sil_level_t target_sil;       /**< Required SIL from risk assessment */
    double          pf_avg;           /**< Average probability of failure on demand */
    double          rrf;              /**< Risk reduction factor = 1/PFDavg */
    uint32_t        proof_test_interval_hours; /**< TI — proof test interval */
    double          mttf_spurious;    /**< Mean time to spurious trip (hours) */
    bool            bypassed;         /**< Maintenance bypass active */
    bool            tripped;          /**< SIF has demanded the safety action */
    time_t          last_proof_test;  /**< Last successful proof test timestamp */
} bms_sif_t;

/* ---------------------------------------------------------------------------
 * L4 — Hardware Fault Tolerance (HFT) Architecture Types
 * ------------------------------------------------------------------------- */

/** Voting architecture — IEC 61508-2 Table 3 */
typedef enum {
    HFT_1oo1 = 0,     /**< Single channel — HFT=0, SIL1-2 */
    HFT_1oo2,         /**< Dual channel voted 1-out-of-2 — HFT=1, SIL2-3 */
    HFT_2oo2,         /**< Dual channel voted 2-out-of-2 (coincidence) */
    HFT_2oo3,         /**< Triple modular redundant — HFT=1, SIL3 */
    HFT_1oo3,         /**< Triple channel voted 1-out-of-3 */
    HFT_COUNT
} bms_voting_architecture_t;

/** Voting architecture descriptor with diagnostic capability */
typedef struct {
    bms_voting_architecture_t architecture;
    uint32_t   num_channels;         /**< Total parallel channels */
    uint32_t   required_to_trip;     /**< Channels needed to initiate trip (MooN → M) */
    double     beta_factor;          /**< Common-cause failure factor β ∈ [0.01, 0.10] */
    double     beta_d;               /**< Diagnostic CCF factor (typically 0.5β) */
    double     diagnostic_coverage;  /**< DC — fraction of failures detected by diagnostics */
} bms_hft_config_t;

/** Safety demand state tracking */
typedef struct {
    bms_lockout_code_t trip_source;     /**< Root cause of demand */
    time_t             trip_time;       /**< Timestamp when trip was initiated */
    time_t             reset_time;      /**< Timestamp of operator reset (after lockout cleared) */
    bool               manual_reset_required; /**< NFPA 85 §5.6.1 — manual reset for all trips */
    uint32_t           trip_counter;    /**< Cumulative trip count for this source */
} bms_trip_record_t;

/* ---------------------------------------------------------------------------
 * L2 — Core Concepts: Safety shutdown with proof-checking
 * ------------------------------------------------------------------------- */

/**
 * @brief  Execute master fuel trip (MFT) — de-energise all main & pilot fuel valves.
 *         This is the primary safety action for a BMS.
 *         NFPA 85 §5.6 — Master Fuel Trip relay circuit.
 *
 * @param bms         BMS context (all burner valves will be commanded closed)
 * @param reason      Trip source for logging and annunciation
 * @param now         Wall-clock time of trip event
 *
 * Implements the de-energise-to-trip (DTT) philosophy:
 *   - Relays energised to hold valves OPEN
 *   - Loss of power (or trip command) = valves spring-close
 *   - This is fail-safe — power loss = safe state
 */
void bms_execute_master_fuel_trip(bms_context_t *bms, bms_lockout_code_t reason, time_t now);

/**
 * @brief  Execute emergency shutdown — fastest possible path to safe state.
 *         Different from MFT: ESD also shuts down fuel skid, closes isolation valves,
 *         and may initiate fire suppression.
 *
 * @param bms     BMS context
 * @param now     Wall-clock time
 */
void bms_emergency_shutdown(bms_context_t *bms, time_t now);

/**
 * @brief  Attempt manual reset after lockout.
 *         All trip conditions must be cleared before reset is accepted.
 *         NFPA 85 §5.6.1 — Requires deliberate manual action.
 *
 * @param bms  BMS context
 * @return true if reset successful (all permissives clear)
 */
bool bms_manual_reset(bms_context_t *bms);

/* ---------------------------------------------------------------------------
 * L5 — Algorithms: Valve proving (leak detection)
 * ------------------------------------------------------------------------- */

/**
 * @brief  Execute valve proving sequence for fuel safety shutoff valves.
 *         Two-block-and-bleed configuration per NFPA 85 §4.6.4.
 *         Algorithm: pressurise inter-valve volume, close inlet, monitor pressure decay.
 *
 * @param pressure_initial    Initial inter-valve pressure (psig)
 * @param pressure_final      Final pressure after test duration
 * @param test_duration_sec   Observation period
 * @param max_leak_rate_psig_per_min  Allowable leak rate
 * @return true if valves pass (leak rate ≤ max allowable)
 */
bool bms_valve_proving_test(double pressure_initial, double pressure_final,
                             uint32_t test_duration_sec, double max_leak_rate_psig_per_min);

/* ---------------------------------------------------------------------------
 * L6 — Canonical problems: Safe state determination
 * ------------------------------------------------------------------------- */

/**
 * @brief  Determine and enforce the safe state for each actuator.
 *         For BMS, the safe state is: ALL fuel valves CLOSED, ignition DE-ENERGISED.
 *         This function checks whether the current state is consistent with
 *         the defined safe state and initiates corrective action if not.
 *
 * @param bms  BMS context
 * @return true if system is in safe state
 */
bool bms_verify_safe_state(const bms_context_t *bms);

/**
 * @brief  Compute Safety Availability (SA) = 1 − PFDavg.
 *         Per IEC 61508-6 Annex B.
 *
 * @param pf_avg  Average probability of failure on demand
 * @return Safety Availability (value in [0, 1])
 */
double bms_safety_availability(double pf_avg);

/**
 * @brief  Compute required proof test interval to maintain target PFDavg.
 *         Based on IEC 61508-6 Eq. B.2 simplified model:
 *         PFDavg ≈ λ_du × TI / 2  ⇒  TI ≤ 2 × PFDavg_target / λ_du
 *         where λ_du = dangerous undetected failure rate per hour.
 *
 * @param pf_avg_target  Target average probability of failure on demand
 * @param lambda_du      Dangerous undetected failure rate (per hour)
 * @return Maximum proof test interval in hours, or -1 on invalid input
 */
double bms_max_proof_test_interval(double pf_avg_target, double lambda_du);

/**
 * @brief  Strip all qualifiers and return raw SIL integer for comparison.
 *         Used in interlock logic where minimum SIL requirement must be enforced.
 *
 * @param sil  SIL level
 * @return integer value (0-4)
 */
int bms_sil_to_int(bms_sil_level_t sil);

/**
 * @brief  Compute achieved SIL from a PFDavg value per IEC 61508-1 Table 2.
 *
 * @param pf_avg  Probability of failure on demand
 * @return SIL level (SIL_NONE if ≥ 1e-2)
 */
bms_sil_level_t bms_compute_achieved_sil(double pf_avg);

/**
 * @brief  Calculate Risk Reduction Factor (RRF = 1 / PFDavg).
 *
 * @param pf_avg  Average probability of failure on demand
 * @return RRF value, or -1 on error
 */
double bms_calculate_rrf(double pf_avg);

/**
 * @brief  Calculate MTTF_spurious for 1oo1 architecture.
 *
 * @param lambda_s  Safe failure rate (per hour)
 * @return MTTF_spurious in hours, or -1 on error
 */
double bms_mttf_spurious_1oo1(double lambda_s);

/**
 * @brief  Calculate MTTF_spurious for 1oo2 architecture.
 *
 * @param lambda_s     Safe failure rate per channel (per hour)
 * @param mttr_hours   Mean time to restoration (hours)
 * @return MTTF_spurious in hours, or -1 on error
 */
double bms_mttf_spurious_1oo2(double lambda_s, double mttr_hours);

#endif /* BMS_SAFETY_H */
