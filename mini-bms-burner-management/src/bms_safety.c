/**
 * @file src/bms_safety.c
 * @brief BMS Safety Functions — Shutdown Logic, Trip Recording, Safe State Enforcement
 *
 * Implements the safety-instrumented functions that protect the furnace/boiler
 * from hazardous conditions. All trip functions follow the De-Energise-To-Trip
 * (DETT) philosophy required by NFPA 85 and IEC 61511.
 *
 * Knowledge Coverage: L4 (IEC 61508/61511 safety lifecycle)
 *                     L2 (Safety shutdown concepts)
 *                     L6 (Canonical safety problems)
 */

#include "bms_safety.h"
#include <string.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

/* ---------------------------------------------------------------------------
 * L4 — Master Fuel Trip (MFT)
 *
 * De-energises ALL fuel valves (main + pilot), de-energises all ignition
 * transformers, and transitions the BMS state machine to LOCKOUT.
 *
 * DETT philosophy:
 *   - Relays energised = valves OPEN
 *   - Loss of electrical power = valves spring-close = SAFE state
 *   - Trip command removes power from relay coils
 *
 * NFPA 85 §5.6: The MFT relay circuit must be hardwired (not solely software).
 * This software function models the logic that drives the hardwired relays.
 * ------------------------------------------------------------------------- */

void bms_execute_master_fuel_trip(bms_context_t *bms, bms_lockout_code_t reason,
                                   time_t now) {
    if (!bms) return;

    /* Close all main and pilot fuel valves on all burners */
    for (uint32_t i = 0; i < bms->num_burners; i++) {
        bms->burners[i].main_fuel_valve_open = false;
        bms->burners[i].pilot_valve_open = false;
        bms->burners[i].igniter_energized = false;
        bms->burners[i].flame_proven = false;
    }

    /* Transition state */
    bms->state = BMS_STATE_LOCKOUT;
    bms->state_entry_time = now;

    /* Set trip flag per reason */
    switch (reason) {
        case LOCKOUT_FLAME_FAILURE:
            bms->flame_failure_trip = true;
            break;
        case LOCKOUT_EMERGENCY_STOP:
            bms->emergency_stop_active = true;
            break;
        case LOCKOUT_LOW_WATER:
            bms->low_water_cutoff = true;
            break;
        default:
            break;
    }
}

/* ---------------------------------------------------------------------------
 * L2 — Emergency Shutdown (ESD)
 *
 * Fastest path to safe state. Beyond MFT, ESD also:
 *   - Commands fuel isolation valves closed (upstream of burner skid)
 *   - May initiate fire suppression (not modelled here)
 *   - Broadcasts trip to DCS/SCADA
 *
 * ESD is triggered by:
 *   - Operator E-Stop pushbutton (hardwired)
 *   - Fire system interlock
 *   - Gas detection system
 *   - Seismic sensor
 *   - Manual call point
 * ------------------------------------------------------------------------- */

void bms_emergency_shutdown(bms_context_t *bms, time_t now) {
    if (!bms) return;

    /* Master fuel trip (valves + ignition) */
    bms_execute_master_fuel_trip(bms, LOCKOUT_EMERGENCY_STOP, now);

    /* Stop forced draft fan (remove combustion air) */
    bms->combustion_air.fd_fan_running = false;

    /* Close damper to minimise chimney effect */
    bms->combustion_air.damper_position = 0.0;

    /* State transition to SAFETY_SHUTDOWN */
    bms->state = BMS_STATE_SAFETY_SHUTDOWN;
    bms->state_entry_time = now;
    bms->emergency_stop_active = true;
}

/* ---------------------------------------------------------------------------
 * L4 — Manual Reset after Lockout (NFPA 85 §5.6.1)
 *
 * Safety lockout requires deliberate, manual operator action.
 * Reset is only accepted when ALL trip conditions are clear.
 * ------------------------------------------------------------------------- */

bool bms_manual_reset(bms_context_t *bms) {
    if (!bms) return false;
    if (bms->state != BMS_STATE_LOCKOUT && bms->state != BMS_STATE_SAFETY_SHUTDOWN)
        return false;

    /* All trip sources must be cleared */
    if (bms->emergency_stop_active) return false;
    if (bms->flame_failure_trip) return false;
    if (bms->low_water_cutoff) return false;
    if (bms->high_steam_pressure) return false;

    /* Fuel pressure must be within range */
    if (bms->fuel_gas_main.current_inwc < bms->fuel_gas_main.min_inwc ||
        bms->fuel_gas_main.current_inwc > bms->fuel_gas_main.max_inwc)
        return false;

    /* All flame detectors must show no flame */
    for (uint32_t i = 0; i < bms->num_burners; i++) {
        if (bms->burners[i].flame_proven) return false;
    }

    /* Clear internal trip flags */
    bms->flame_failure_trip = false;
    bms->emergency_stop_active = false;
    bms->high_steam_pressure = false;

    /* Reset state to OFF — ready for next start sequence */
    bms->state = BMS_STATE_OFF;
    bms->purge_complete = false;
    bms->state_entry_time = 0;
    bms->purge_start_time = 0;

    return true;
}

/* ---------------------------------------------------------------------------
 * L5 — Valve Proving (Leak Detection)
 *
 * Two-block-and-bleed arrangement (NFPA 85 §4.6.4):
 *   - Block valve 1 (upstream)
 *   - Block valve 2 (downstream)
 *   - Vent valve between them (normally open when both closed)
 *
 * Test procedure:
 *   1. Close both block valves, open vent → depressurise
 *   2. Close vent valve
 *   3. Open upstream block valve briefly to pressurise inter-valve space
 *   4. Close upstream valve, monitor pressure
 *   5. If pressure decays faster than max_leak_rate → test fails
 *
 * Leak rate = |P_final − P_initial| / test_duration
 * ------------------------------------------------------------------------- */

bool bms_valve_proving_test(double pressure_initial, double pressure_final,
                             uint32_t test_duration_sec,
                             double max_leak_rate_psig_per_min) {
    if (test_duration_sec == 0 || max_leak_rate_psig_per_min < 0.0) {
        return false;
    }

    double pressure_decay = fabs(pressure_initial - pressure_final);
    double duration_minutes = (double)test_duration_sec / 60.0;
    double leak_rate = pressure_decay / duration_minutes;

    return (leak_rate <= max_leak_rate_psig_per_min);
}

/* ---------------------------------------------------------------------------
 * L6 — Safe State Verification
 *
 * For a BMS, the safe state is:
 *   - ALL fuel valves CLOSED (main + pilot)
 *   - ALL ignition sources DE-ENERGISED
 *   - No flame detected (verification that valves actually closed)
 *
 * This function checks whether the current BMS state is safe.
 * It is used:
 *   (a) by the safety logic to confirm post-trip safety
 *   (b) by the operator HMI for permissive-to-reset indication
 * ------------------------------------------------------------------------- */

bool bms_verify_safe_state(const bms_context_t *bms) {
    if (!bms) return false;

    /* All burners: valves closed, no flame */
    for (uint32_t i = 0; i < bms->num_burners; i++) {
        if (bms->burners[i].main_fuel_valve_open) return false;
        if (bms->burners[i].pilot_valve_open) return false;
        if (bms->burners[i].igniter_energized) return false;
        if (bms->burners[i].flame_proven) return false;
    }

    /* Damper can be in any position — no safety impact on fuel containment */
    return true;
}

/* ---------------------------------------------------------------------------
 * L4 — Safety Availability (SA)
 *
 * SA = 1 − PFDavg
 * Measures the fraction of time the safety function is available to act.
 * IEC 61508-4 §3.6.22.
 * ------------------------------------------------------------------------- */

double bms_safety_availability(double pf_avg) {
    if (pf_avg < 0.0 || pf_avg > 1.0) return -1.0;
    return 1.0 - pf_avg;
}

/* ---------------------------------------------------------------------------
 * L5 — Maximum Proof Test Interval
 *
 * Derived from IEC 61508-6 Eq. B.2:
 *   PFDavg ≈ λ_du × TI / 2   (valid when λ_du × TI ≪ 1)
 *   ⇒  TI_max = 2 × PFDavg_target / λ_du
 *
 * This gives the maximum interval between proof tests that still
 * maintains PFDavg ≤ target.
 * ------------------------------------------------------------------------- */

double bms_max_proof_test_interval(double pf_avg_target, double lambda_du) {
    if (pf_avg_target <= 0.0 || lambda_du <= 0.0) return -1.0;
    if (pf_avg_target >= 1.0) return -1.0;

    return 2.0 * pf_avg_target / lambda_du;
}

/* ---------------------------------------------------------------------------
 * L4 — SIL to integer conversion
 * ------------------------------------------------------------------------- */

int bms_sil_to_int(bms_sil_level_t sil) {
    switch (sil) {
        case SIL_NONE: return 0;
        case SIL_1:    return 1;
        case SIL_2:    return 2;
        case SIL_3:    return 3;
        case SIL_4:    return 4;
        default:       return -1;
    }
}

/* ---------------------------------------------------------------------------
 * L4 — SIL level to PFDavg range verification
 *
 * Per IEC 61508-1 Table 2:
 *   SIL 4: 10⁻⁵ ≤ PFDavg < 10⁻⁴
 *   SIL 3: 10⁻⁴ ≤ PFDavg < 10⁻³
 *   SIL 2: 10⁻³ ≤ PFDavg < 10⁻²
 *   SIL 1: 10⁻² ≤ PFDavg < 10⁻¹
 *
 * This function checks whether a computed PFDavg actually satisfies
 * a given SIL level target. Returns the SIL level actually achieved.
 * ------------------------------------------------------------------------- */

bms_sil_level_t bms_compute_achieved_sil(double pf_avg) {
    if (pf_avg < 1e-5) return SIL_4;
    if (pf_avg < 1e-4) return SIL_3;
    if (pf_avg < 1e-3) return SIL_2;
    if (pf_avg < 1e-2) return SIL_1;
    return SIL_NONE;
}

/* ---------------------------------------------------------------------------
 * L5 — Risk Reduction Factor (RRF)
 *
 * RRF = 1 / PFDavg
 * The factor by which risk is reduced by the SIF.
 * IEC 61511-1 §3.2.57.
 *
 * Example:
 *   Process demand: 1 fatality / year without protection
 *   Target tolerable: 10⁻⁴ fatalities / year
 *   Required RRF = 1 / 10⁻⁴ = 10,000 → SIL 4
 * ------------------------------------------------------------------------- */

double bms_calculate_rrf(double pf_avg) {
    if (pf_avg <= 0.0 || pf_avg > 1.0) return -1.0;
    return 1.0 / pf_avg;
}

/* ---------------------------------------------------------------------------
 * L5 — Mean Time To Failure Spurious (MTTFspurious)
 *
 * MTTF_spurious = 1 / STR   where STR = spurious trip rate
 * A spurious trip is a safe failure that causes an unnecessary
 * process shutdown. Important for life-cycle cost and availability.
 *
 * For 1oo1: STR ≈ λ_s (all safe failures cause trip)
 * For 1oo2: STR ≈ 2 × λ_s × (λ_s × MTTR) (need near-simultaneous safe failures)
 * ------------------------------------------------------------------------- */

double bms_mttf_spurious_1oo1(double lambda_s) {
    if (lambda_s <= 0.0) return -1.0;
    return 1.0 / lambda_s;
}

double bms_mttf_spurious_1oo2(double lambda_s, double mttr_hours) {
    if (lambda_s <= 0.0 || mttr_hours <= 0.0) return -1.0;
    double str = 2.0 * lambda_s * lambda_s * mttr_hours;
    if (str <= 0.0) return -1.0;
    return 1.0 / str;
}
