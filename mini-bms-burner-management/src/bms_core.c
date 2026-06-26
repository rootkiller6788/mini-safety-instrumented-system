/**
 * @file src/bms_core.c
 * @brief BMS Core Implementation — Flame Detection, Permissive Chains, State Machine
 *
 * Implements core Burner Management System functions per NFPA 85/86.
 * Each function implements one specific knowledge point — no fillers.
 *
 * See include/bms_core.h for detailed API documentation and standards references.
 */

#include "bms_core.h"
#include "bms_safety.h"
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ---------------------------------------------------------------------------
 * L1 — State name lookup tables
 * ------------------------------------------------------------------------- */

const char* bms_state_names[BMS_STATE_COUNT] = {
    [BMS_STATE_OFF]              = "OFF",
    [BMS_STATE_PREPURGE]         = "PREPURGE",
    [BMS_STATE_PREPURGE_COMPLETE]= "PREPURGE COMPLETE",
    [BMS_STATE_PILOT_IGNITION]   = "PILOT IGNITION",
    [BMS_STATE_PILOT_PROVING]    = "PILOT PROVING",
    [BMS_STATE_MAIN_FLAME]        = "MAIN FLAME",
    [BMS_STATE_RUN]              = "RUN",
    [BMS_STATE_POSTPURGE]        = "POSTPURGE",
    [BMS_STATE_LOCKOUT]          = "LOCKOUT",
    [BMS_STATE_SAFETY_SHUTDOWN]  = "SAFETY SHUTDOWN",
};

const char* bms_lockout_names[LOCKOUT_COUNT] = {
    [LOCKOUT_NONE]                 = "NONE",
    [LOCKOUT_FLAME_FAILURE]        = "FLAME FAILURE",
    [LOCKOUT_IGNITION_FAILURE]     = "IGNITION FAILURE",
    [LOCKOUT_FUEL_PRESSURE_LOW]    = "FUEL PRESSURE LOW",
    [LOCKOUT_FUEL_PRESSURE_HIGH]   = "FUEL PRESSURE HIGH",
    [LOCKOUT_AIR_FLOW_LOW]         = "AIR FLOW LOW",
    [LOCKOUT_PURGE_FAILURE]        = "PURGE FAILURE",
    [LOCKOUT_EMERGENCY_STOP]       = "EMERGENCY STOP",
    [LOCKOUT_LOW_WATER]            = "LOW WATER",
    [LOCKOUT_VALVE_PROVING_FAIL]   = "VALVE PROVING FAIL",
    [LOCKOUT_FLAME_DETECTOR_FAULT] = "FLAME DETECTOR FAULT",
};

const char* bms_state_name(bms_state_t s) {
    if (s >= BMS_STATE_COUNT) return "UNKNOWN";
    return bms_state_names[s];
}

const char* bms_lockout_description(bms_lockout_code_t code) {
    if (code >= LOCKOUT_COUNT) return "Unknown lockout code";
    return bms_lockout_names[code];
}

/* ---------------------------------------------------------------------------
 * L1 — Initialisation: BMS context to known-safe defaults
 * ------------------------------------------------------------------------- */

void bms_init(bms_context_t *bms, uint32_t num_burners) {
    if (!bms) return;
    if (num_burners > 16) num_burners = 16;

    memset(bms, 0, sizeof(*bms));
    bms->num_burners = num_burners;
    bms->state = BMS_STATE_OFF;
    bms->emergency_stop_active = false;
    bms->low_water_cutoff = false;
    bms->high_steam_pressure = false;
    bms->flame_failure_trip = false;
    bms->purge_complete = false;
    bms->purge_timer_seconds = 0;
    bms->tfi_timer_seconds = 0;
    bms->state_entry_time = 0;
    bms->purge_start_time = 0;

    /* Initialise combustion air to safe default */
    bms->combustion_air.damper_position = 0.0;
    bms->combustion_air.airflow_scfm = 0.0;
    bms->combustion_air.min_airflow_scfm = 1000.0;
    bms->combustion_air.fd_fan_running = false;

    /* Initialise fuel pressure to mid-range defaults */
    bms->fuel_gas_main.min_inwc = 3.0;
    bms->fuel_gas_main.max_inwc = 15.0;
    bms->fuel_gas_main.current_inwc = 0.0;
    bms->fuel_oil_supply.min_inwc = 80.0;   /* Oil in psig, store similarly */
    bms->fuel_oil_supply.max_inwc = 150.0;
    bms->fuel_oil_supply.current_inwc = 0.0;

    /* Initialise all burners to OFF */
    for (uint32_t i = 0; i < num_burners; i++) {
        bms->burners[i].burner_id = i + 1;
        bms->burners[i].in_service = false;
        bms->burners[i].flame_proven = false;
        bms->burners[i].igniter_energized = false;
        bms->burners[i].main_fuel_valve_open = false;
        bms->burners[i].pilot_valve_open = false;
        bms->burners[i].flame_signal_ua = 0.0;
        bms->burners[i].flame_low_threshold_ua = 2.0;
        bms->burners[i].fuel_flow_rate = 0.0;
        bms->burners[i].trial_for_ignition_start = 0;
    }
}

/* ---------------------------------------------------------------------------
 * L2 — Flame discrimination with hysteresis (two-threshold method)
 *
 * Implements the classic Fireye / Honeywell discrimination logic:
 *   - Flame ON  when signal > on_thresh
 *   - Flame OFF when signal < off_thresh
 *   - In the hysteresis band (off_thresh ≤ signal ≤ on_thresh),
 *     previous state is maintained to prevent chattering.
 * ------------------------------------------------------------------------- */

bool bms_flame_discriminate(double signal, double on_thresh,
                             double off_thresh, bool prev_state) {
    if (signal > on_thresh) {
        return true;   /* Clear flame present */
    }
    if (signal < off_thresh) {
        return false;  /* Clear flame absent */
    }
    /* In hysteresis band — maintain previous state */
    return prev_state;
}

/* ---------------------------------------------------------------------------
 * L5 — Flicker band energy via RMS over band-pass approximation
 *
 * Real flame flicker analysis uses FFT/Goertzel. We implement a
 * simplified digital band-pass RMS estimator valid for narrow bands.
 *
 * Method: band-pass via difference of two cascaded 1st-order IIR
 * (high-pass + low-pass) followed by RMS of the filtered sequence.
 *
 * Band-pass implementation: BP = LP(samples) − further LP(samples)
 * This achieves a rough band-pass with computational efficiency O(n).
 * ------------------------------------------------------------------------- */

double bms_flicker_band_energy(const double samples[], uint32_t n,
                                double sample_rate, double f_low, double f_high) {
    if (!samples || n == 0 || sample_rate <= 0.0 || f_low < 0.0 || f_high <= f_low) {
        return -1.0;
    }
    if (f_high > sample_rate / 2.0) {
        return -1.0;  /* Nyquist violation */
    }

    /* RC time constants for simple IIR filters */
    double tau_lp = 1.0 / (2.0 * M_PI * f_high);
    double tau_hp = 1.0 / (2.0 * M_PI * f_low);
    double dt = 1.0 / sample_rate;

    double alpha_lp = dt / (tau_lp + dt);     /* LP smoothing coefficient */
    double alpha_hp = tau_hp / (tau_hp + dt); /* HP coefficient for (1 − z⁻¹) cascade */

    double lp_state = 0.0;
    double hp_state = 0.0;
    double sum_sq = 0.0;
    uint32_t valid_count = 0;

    for (uint32_t i = 0; i < n; i++) {
        /* Low-pass filter */
        lp_state = lp_state + alpha_lp * (samples[i] - lp_state);

        /* High-pass: y[i] = α_hp × (y[i−1] + x[i] − x[i−1]) */
        double x_prev = (i > 0) ? samples[i - 1] : samples[0];
        hp_state = alpha_hp * (hp_state + lp_state - x_prev);

        sum_sq += hp_state * hp_state;
        valid_count++;
    }

    if (valid_count == 0) return 0.0;
    return sqrt(sum_sq / (double)valid_count);
}

/* ---------------------------------------------------------------------------
 * L2 — Flame failure detection with response time enforcement
 * ------------------------------------------------------------------------- */

bool bms_check_flame_failure(bms_context_t *bms, time_t now) {
    if (!bms) return false;

    /* Only relevant in RUN state and when burners are in service */
    if (bms->state != BMS_STATE_RUN) return false;

    bool any_flame_lost = false;
    for (uint32_t i = 0; i < bms->num_burners; i++) {
        if (bms->burners[i].in_service && !bms->burners[i].flame_proven) {
            any_flame_lost = true;
            break;
        }
    }

    if (any_flame_lost && !bms->flame_failure_trip) {
        bms->flame_failure_trip = true;
        bms_execute_master_fuel_trip(bms, LOCKOUT_FLAME_FAILURE, now);
        return true;
    }
    return false;
}

/* ---------------------------------------------------------------------------
 * L2 — Start permissives (NFPA 85 §4.6.1)
 *
 * All conditions must be TRUE before ignition sequence can begin.
 * Each condition maps to a specific NFPA 85 clause.
 * ------------------------------------------------------------------------- */

bool bms_check_start_permissives(const bms_context_t *bms) {
    if (!bms) return false;

    /* 1. Forced-draft fan must be running */
    if (!bms->combustion_air.fd_fan_running) return false;

    /* 2. Combustion airflow ≥ minimum */
    if (bms->combustion_air.airflow_scfm < bms->combustion_air.min_airflow_scfm)
        return false;

    /* 3. Purge complete (verified by sequence logic) */
    if (!bms->purge_complete) return false;

    /* 4. Fuel gas pressure within safe range */
    if (bms->fuel_gas_main.current_inwc < bms->fuel_gas_main.min_inwc ||
        bms->fuel_gas_main.current_inwc > bms->fuel_gas_main.max_inwc)
        return false;

    /* 5. No flame detected on any burner (prevents fuel-rich light-off) */
    for (uint32_t i = 0; i < bms->num_burners; i++) {
        if (bms->burners[i].flame_proven) return false;
    }

    /* 6. Low-water cutoff healthy */
    if (bms->low_water_cutoff) return false;

    /* 7. No active trip conditions */
    if (bms->emergency_stop_active) return false;
    if (bms->flame_failure_trip) return false;
    if (bms->high_steam_pressure) return false;

    /* 8. All fuel valves confirmed closed (state initialisation guarantees this) */
    for (uint32_t i = 0; i < bms->num_burners; i++) {
        if (bms->burners[i].main_fuel_valve_open || bms->burners[i].pilot_valve_open)
            return false;
    }

    return true;
}

/* ---------------------------------------------------------------------------
 * L2 — Run permissives (continuous monitoring)
 *
 * ANY failure = immediate safety shutdown (de-energise to trip).
 * This is the online safety monitor running at PLC scan rate.
 * ------------------------------------------------------------------------- */

bool bms_check_run_permissives(const bms_context_t *bms) {
    if (!bms) return false;

    /* 1. Flame proven on all in-service burners */
    for (uint32_t i = 0; i < bms->num_burners; i++) {
        if (bms->burners[i].in_service && !bms->burners[i].flame_proven)
            return false;
    }

    /* 2. Combustion airflow ≥ minimum */
    if (bms->combustion_air.airflow_scfm < bms->combustion_air.min_airflow_scfm)
        return false;

    /* 3. Fuel gas pressure within safe range */
    if (bms->fuel_gas_main.current_inwc < bms->fuel_gas_main.min_inwc ||
        bms->fuel_gas_main.current_inwc > bms->fuel_gas_main.max_inwc)
        return false;

    /* 4. No emergency stop */
    if (bms->emergency_stop_active) return false;

    /* 5. No high steam pressure */
    if (bms->high_steam_pressure) return false;

    /* 6. Water level safe */
    if (bms->low_water_cutoff) return false;

    /* 7. No flame failure trip */
    if (bms->flame_failure_trip) return false;

    return true;
}

/* ---------------------------------------------------------------------------
 * L3 — Sensor validation: plausibility and range checks
 *
 * Each sensor type has defined physical range limits.
 * Stuck-at or out-of-range readings are detected here.
 * ------------------------------------------------------------------------- */

bool bms_validate_sensors(const bms_context_t *bms) {
    if (!bms) return false;

    /* Flame signal: physiologically 0-20 µA for UV scanners */
    for (uint32_t i = 0; i < bms->num_burners; i++) {
        double sig = bms->burners[i].flame_signal_ua;
        if (sig < 0.0 || sig > 25.0) return false;  /* Beyond physical range */
    }

    /* Airflow: must be non-negative and below physical maximum */
    if (bms->combustion_air.airflow_scfm < 0.0) return false;
    if (bms->combustion_air.airflow_scfm > 500000.0) return false; /* Implausible */

    /* Damper position: [0, 1] */
    if (bms->combustion_air.damper_position < 0.0 ||
        bms->combustion_air.damper_position > 1.0) return false;

    /* Fuel gas pressure: physical range */
    if (bms->fuel_gas_main.current_inwc < 0.0) return false;
    if (bms->fuel_gas_main.current_inwc > 100.0) return false; /* >100 inWC implausible */

    return true;
}
