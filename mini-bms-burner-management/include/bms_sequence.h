/**
 * @file include/bms_sequence.h
 * @brief Burner Operating Sequences — NFPA 85/86 Compliant State Progression
 *
 * This module implements the formal burner sequence as a discrete-event
 * supervisor (Ramadge-Wonham framework). Each state transition is guarded
 * by safety permissives and timed constraints.
 *
 * References:
 *   - NFPA 85 §4.6 — Pre-firing purge / ignition / firing sequence
 *   - NFPA 86 §8 — Safety control equipment & sequencing
 *   - IEC 61511 — Functional safety lifecycle for SIS
 *
 * Knowledge Coverage: L3 (Engineering Structures), L4 (Standards), L6 (Canonical Problems)
 *
 * CMU 24-677 — Discrete-event systems applied to burner safety logic
 * MIT 6.302 — Hybrid automaton model of burner startup
 * RWTH Aachen — PLC sequence programming patterns for BMS
 */

#ifndef BMS_SEQUENCE_H
#define BMS_SEQUENCE_H

#include "bms_core.h"
#include "bms_safety.h"
#include <time.h>
#include <stdint.h>
#include <stdbool.h>

/* ---------------------------------------------------------------------------
 * L3 — Engineering Structure: Sequence step timing (NFPA 85 Tables)
 * ------------------------------------------------------------------------- */

/** Timing parameters for burner sequencing */
typedef struct {
    uint32_t prepurge_duration_sec;       /**< Minimum purge time (typically 60-300s) */
    uint32_t pilot_stabilise_sec;         /**< Time to allow pilot flame to stabilise */
    uint32_t tfi_seconds;                 /**< Trial-for-ignition max duration */
    uint32_t main_flame_stabilise_sec;    /**< Post-ignition stabilisation before modulation */
    uint32_t postpurge_duration_sec;      /**< Purge after normal shutdown */
    uint32_t valve_delay_ms;              /**< Actuator travel time for fuel valves */
    uint32_t igniter_cool_down_sec;       /**< Minimum off-time between TFI attempts */
    uint32_t max_retry_count;             /**< Maximum ignition retry attempts */
} bms_sequence_timing_t;

/** Default safe timing per NFPA 85 guidelines */
extern const bms_sequence_timing_t BMS_TIMING_DEFAULT;

/* ---------------------------------------------------------------------------
 * L6 — Canonical Problem #1: Full burner cold-start sequence
 * ------------------------------------------------------------------------- */

/**
 * @brief  Execute one step of the burner startup sequence.
 *         This is the core discrete-event supervisor — call it periodically
 *         (typically at PLC scan rate, 50-500 ms).
 *
 * Sequence (NFPA 85 §4.6):
 *   1. OFF → check permissives
 *   2. PREPURGE → start FD fan, open dampers, purge timer
 *   3. PREPURGE COMPLETE → damper to light-off position
 *   4. PILOT IGNITION → energise ignition transformer, open pilot gas valve
 *   5. PILOT PROVING → verify flame within TFI
 *   6. MAIN FLAME → open main fuel valves, verify main flame
 *   7. RUN → normal modulating control
 *
 * @param bms       Master BMS context
 * @param timing    Timing parameters
 * @param now       Current wall-clock time
 * @return New BMS state after this step
 */
bms_state_t bms_startup_sequence_step(bms_context_t *bms,
                                       const bms_sequence_timing_t *timing,
                                       time_t now);

/**
 * @brief  Execute a complete cold-start from OFF to RUN.
 *         Convenience wrapper that loops bms_startup_sequence_step() until
 *         RUN or LOCKOUT is reached.
 *
 *         This is NOT the correct way to run in production (blocking).
 *         Use bms_startup_sequence_step() in a periodic scheduler for
 *         real-time operation. This function exists for simulation/testing.
 *
 * @param bms       Initialised BMS in OFF state with permissives satisfied
 * @param timing    Sequence timing parameters
 * @param now       Start time
 * @return Final state (BMS_STATE_RUN on success, BMS_STATE_LOCKOUT on failure)
 */
bms_state_t bms_cold_start_blocking(bms_context_t *bms,
                                     const bms_sequence_timing_t *timing,
                                     time_t now);

/* ---------------------------------------------------------------------------
 * L6 — Canonical Problem #2: Controlled shutdown sequence
 * ------------------------------------------------------------------------- */

/**
 * @brief  Execute one step of the normal (non-emergency) shutdown sequence.
 *         Removes heat load gradually, then post-purges the furnace.
 *         NFPA 85 §5.5 — Normal shutdown procedure.
 *
 * Sequence:
 *   1. RUN → begin fuel ramp-down
 *   2. Close main fuel valves
 *   3. Verify flame out on all burners
 *   4. POSTPURGE → run FD fan for purge duration
 *   5. Stop all fans → OFF
 *
 * @param bms       BMS context
 * @param timing    Timing parameters
 * @param now       Current time
 * @return New state
 */
bms_state_t bms_shutdown_sequence_step(bms_context_t *bms,
                                        const bms_sequence_timing_t *timing,
                                        time_t now);

/* ---------------------------------------------------------------------------
 * L6 — Canonical Problem #3: Hot restart (after short outage)
 * ------------------------------------------------------------------------- */

/**
 * @brief  Determine if a hot restart is permitted, avoiding full prepurge.
 *         NFPA 85 §5.7 allows bypassing prepurge if:
 *           - Furnace refractory temperature still above auto-ignition (≈760°C / 1400°F)
 *           - Loss of flame was < 5 seconds
 *           - Air flow never stopped
 *           - No explosion hazard detected (combustible gas monitor clear)
 *
 * @param refractory_temp_c      Refractory temperature in °C
 * @param flame_out_duration_sec Duration since flame loss
 * @param air_flow_maintained    true if FD fan never stopped
 * @param combustible_gas_ppm    Combustible gas reading (0 = clear)
 * @return true if hot restart is permitted
 */
bool bms_hot_restart_permitted(double refractory_temp_c, uint32_t flame_out_duration_sec,
                                bool air_flow_maintained, double combustible_gas_ppm);

/**
 * @brief  Execute hot restart — skips prepurge, goes directly to pilot ignition.
 *
 * @param bms       BMS context (must be in LOCKOUT or SAFETY_SHUTDOWN)
 * @param timing    Timing parameters
 * @param now       Current time
 * @return New state after one step
 */
bms_state_t bms_hot_restart_step(bms_context_t *bms,
                                  const bms_sequence_timing_t *timing,
                                  time_t now);

/* ---------------------------------------------------------------------------
 * L3 — Engineering Structure: Fuel transfer control (dual-fuel burners)
 * ------------------------------------------------------------------------- */

/** Fuel type enumeration */
typedef enum {
    FUEL_GAS = 0,      /**< Natural gas / LPG */
    FUEL_LIGHT_OIL,    /**< No. 2 fuel oil / diesel */
    FUEL_HEAVY_OIL,    /**< No. 6 residual oil */
    FUEL_COUNT
} bms_fuel_type_t;

/** Fuel transfer state */
typedef struct {
    bms_fuel_type_t current_fuel;
    bms_fuel_type_t target_fuel;
    bool            transfer_in_progress;
    uint32_t        transfer_step;       /**< Current sub-step in transfer sequence */
    time_t          transfer_start_time;
} bms_fuel_transfer_t;

/**
 * @brief  Execute one step of fuel transfer (gas → oil or oil → gas).
 *         Bump-less transfer with temporary dual-fuel overlap window.
 *
 * @param bms       BMS context (must be in RUN state)
 * @param xfer      Transfer state
 * @param now       Current time
 * @return true when transfer is complete
 */
bool bms_fuel_transfer_step(bms_context_t *bms, bms_fuel_transfer_t *xfer, time_t now);

/* ---------------------------------------------------------------------------
 * L3 — Engineering Structure: Purge timer management
 * ------------------------------------------------------------------------- */

/**
 * @brief  Calculate required purge duration based on furnace volume & airflow.
 *         NFPA 85 requires ≥4 air changes.
 *         T_purge = (4 × V_furnace) / Q_air  [seconds]
 *
 * @param furnace_volume_ft3   Furnace internal volume (cubic feet)
 * @param purge_airflow_scfm   Purge airflow rate (standard cubic feet per minute)
 * @return Purge duration in seconds
 */
double bms_calculate_purge_duration(double furnace_volume_ft3, double purge_airflow_scfm);

/**
 * @brief  Verify purge timer has elapsed and airflow was maintained throughout.
 *
 * @param bms     BMS context
 * @param timing  Timing parameters
 * @param now     Current time
 * @return true if purge is satisfactorily complete
 */
bool bms_purge_is_complete(const bms_context_t *bms,
                           const bms_sequence_timing_t *timing, time_t now);

/**
 * @brief  Check if Trial-for-Ignition timer has expired.
 *         If expired without flame proven → lockout.
 *
 * @param bms     BMS context
 * @param timing  Timing parameters
 * @param now     Current time
 * @return true if TFI expired with no flame
 */
bool bms_tfi_expired(const bms_context_t *bms,
                     const bms_sequence_timing_t *timing, time_t now);

/**
 * @brief  Return estimated time remaining for current sequence step (seconds).
 *         Used to drive HMI countdown displays.
 *
 * @param bms     BMS context
 * @param timing  Timing parameters
 * @param now     Current time
 * @return Seconds remaining, or 0.0 if no timed step is active
 */
double bms_step_time_remaining(const bms_context_t *bms,
                                const bms_sequence_timing_t *timing, time_t now);

#endif /* BMS_SEQUENCE_H */
