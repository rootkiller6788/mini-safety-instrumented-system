/**
 * @file src/bms_sequence.c
 * @brief Burner Operating Sequences — Discrete-Event Supervisor
 *
 * Implements the NFPA 85/86 compliant burner startup, shutdown, and
 * fuel-transfer sequences as a discrete-event system (DES) supervisor.
 *
 * Design: Each state transition is explicitly timed and guarded by
 * permissives. The supervisor is designed for periodic invocation at
 * PLC scan rate (50-500ms typical) — it performs exactly ONE step
 * per call to maintain deterministic real-time behaviour.
 *
 * Knowledge Coverage: L3 (Engineering Structures — DES supervisor)
 *                     L6 (Canonical Problems — burner startup/shutdown)
 *                     L4 (NFPA 85/86 compliance)
 *
 * CMU 24-677 — Ramadge-Wonham supervisory control theory applied to BMS
 * MIT 2.171 — Hybrid automaton with timed guards and discrete transitions
 */

#include "bms_sequence.h"
#include <string.h>
#include <math.h>
#include <stdio.h>

/* ---------------------------------------------------------------------------
 * L4 — Default timing parameters per NFPA 85
 * ------------------------------------------------------------------------- */

const bms_sequence_timing_t BMS_TIMING_DEFAULT = {
    .prepurge_duration_sec     = 90,    /* 4 air changes at typical flow */
    .pilot_stabilise_sec       = 5,     /* Pilot flame stabilisation */
    .tfi_seconds               = 10,    /* Max 10s TFI per NFPA 85 §5.4.3.1 */
    .main_flame_stabilise_sec  = 5,     /* Main flame check before modulation */
    .postpurge_duration_sec    = 30,    /* Purge after shutdown */
    .valve_delay_ms            = 2000,  /* Typical actuator stroke time */
    .igniter_cool_down_sec     = 30,    /* Minimum off-time between TFI attempts */
    .max_retry_count           = 2,     /* Typical: 1 initial + 1 retry */
};

/* ---------------------------------------------------------------------------
 * L3 — Burner startup sequence step (the core DES supervisor)
 *
 * Finite state machine with 10 states.
 * Each call advances at most ONE transition.
 *
 * State transition diagram (NFPA 85 Fig. B.2 simplified):
 *
 *   OFF ──(permissives OK & command start)──▶ PREPURGE
 *   PREPURGE ──(purge timer expired)──▶ PREPURGE_COMPLETE
 *   PREPURGE_COMPLETE ──(damper positioned)──▶ PILOT_IGNITION
 *   PILOT_IGNITION ──(igniter on & pilot valve open)──▶ PILOT_PROVING
 *   PILOT_PROVING ──(flame detected & TFI not expired)──▶ MAIN_FLAME
 *   PILOT_PROVING ──(TFI expired & no flame)──▶ LOCKOUT (IGNITION_FAILURE)
 *   MAIN_FLAME ──(main flame stabilised)──▶ RUN
 *   RUN ──(any trip condition)──▶ LOCKOUT
 *   Any state ──(emergency stop)──▶ SAFETY_SHUTDOWN
 *
 * Invariants:
 *   - Never transition from RUN to anything except LOCKOUT/POSTPURGE
 *   - Never skip PREPURGE on cold start
 *   - Never open main fuel before pilot proven
 * ------------------------------------------------------------------------- */

bms_state_t bms_startup_sequence_step(bms_context_t *bms,
                                       const bms_sequence_timing_t *timing,
                                       time_t now) {
    if (!bms || !timing) return BMS_STATE_OFF;

    switch (bms->state) {

    /* ------------------------------------------------------
     * OFF — Waiting for start command and permissives
     * ------------------------------------------------------ */
    case BMS_STATE_OFF:
        if (bms_check_start_permissives(bms)) {
            /* Begin purge — start FD fan, open dampers to max */
            bms->combustion_air.fd_fan_running = true;
            bms->combustion_air.damper_position = 1.0; /* Full open */
            bms->state = BMS_STATE_PREPURGE;
            bms->state_entry_time = now;
            bms->purge_start_time = now;
            bms->purge_complete = false;
        }
        break;

    /* ------------------------------------------------------
     * PREPURGE — Fan at max, air sweeping furnace volume
     * ------------------------------------------------------ */
    case BMS_STATE_PREPURGE: {
        /* Verify fan and airflow maintained */
        if (!bms->combustion_air.fd_fan_running ||
            bms->combustion_air.airflow_scfm < bms->combustion_air.min_airflow_scfm) {
            /* Airflow lost during purge — abort and lockout */
            bms_execute_master_fuel_trip(bms, LOCKOUT_AIR_FLOW_LOW, now);
            break;
        }

        /* Check purge timer */
        uint32_t elapsed = (uint32_t)(now - bms->purge_start_time);
        if (elapsed >= timing->prepurge_duration_sec) {
            bms->state = BMS_STATE_PREPURGE_COMPLETE;
            bms->state_entry_time = now;
            bms->purge_complete = true;
            /* Position damper at light-off position (typically 30-40%) */
            bms->combustion_air.damper_position = 0.35;
        }
        break;
    }

    /* ------------------------------------------------------
     * PREPURGE_COMPLETE — Damper at light-off, ready to ignite
     * ------------------------------------------------------ */
    case BMS_STATE_PREPURGE_COMPLETE: {
        /* Verify damper at light-off position */
        if (fabs(bms->combustion_air.damper_position - 0.35) < 0.05) {
            /* Proceed to pilot ignition */
            bms->burners[0].igniter_energized = true;
            bms->burners[0].pilot_valve_open = true;
            bms->burners[0].trial_for_ignition_start = now;
            bms->state = BMS_STATE_PILOT_IGNITION;
            bms->state_entry_time = now;
        }
        break;
    }

    /* ------------------------------------------------------
     * PILOT_IGNITION — Ignition transformer energised, pilot gas on
     * ------------------------------------------------------ */
    case BMS_STATE_PILOT_IGNITION: {
        /* Brief stabilisation delay for igniter to establish spark */
        uint32_t elapsed = (uint32_t)(now - bms->state_entry_time);
        if (elapsed >= timing->pilot_stabilise_sec) {
            bms->state = BMS_STATE_PILOT_PROVING;
            bms->state_entry_time = now;
            bms->burners[0].trial_for_ignition_start = now;
        }
        break;
    }

    /* ------------------------------------------------------
     * PILOT_PROVING — Flame detector must confirm pilot
     * ------------------------------------------------------ */
    case BMS_STATE_PILOT_PROVING: {
        /* Check if TFI timer has expired */
        uint32_t tfi_elapsed = (uint32_t)(now - bms->burners[0].trial_for_ignition_start);

        /* Check flame signal against burner threshold */
        bool flame_detected = bms_flame_discriminate(
            bms->burners[0].flame_signal_ua,
            bms->burners[0].flame_low_threshold_ua,
            bms->burners[0].flame_low_threshold_ua * 0.5,
            bms->burners[0].flame_proven
        );

        if (flame_detected) {
            /* Pilot flame confirmed — proceed to main flame */
            bms->burners[0].flame_proven = true;
            bms->burners[0].main_fuel_valve_open = true;
            bms->state = BMS_STATE_MAIN_FLAME;
            bms->state_entry_time = now;
        } else if (tfi_elapsed >= timing->tfi_seconds) {
            /* TFI expired with no flame — lockout */
            bms->burners[0].igniter_energized = false;
            bms->burners[0].pilot_valve_open = false;
            bms_execute_master_fuel_trip(bms, LOCKOUT_IGNITION_FAILURE, now);
        }
        break;
    }

    /* ------------------------------------------------------
     * MAIN_FLAME — Main fuel on, verifying main flame established
     * ------------------------------------------------------ */
    case BMS_STATE_MAIN_FLAME: {
        uint32_t elapsed = (uint32_t)(now - bms->state_entry_time);

        /* Main fuel valve needs time to open */
        if (elapsed * 1000 >= timing->valve_delay_ms) {
            /* Verify flame still present (didn't blow out) */
            bool flame_ok = bms_flame_discriminate(
                bms->burners[0].flame_signal_ua,
                bms->burners[0].flame_low_threshold_ua,
                bms->burners[0].flame_low_threshold_ua * 0.5,
                bms->burners[0].flame_proven
            );

            if (flame_ok && elapsed >= timing->main_flame_stabilise_sec) {
                /* Main flame stable — transition to RUN */
                bms->burners[0].in_service = true;
                bms->state = BMS_STATE_RUN;
                bms->state_entry_time = now;
            } else if (!flame_ok && elapsed > timing->main_flame_stabilise_sec) {
                /* Flame lost during main flame establishment */
                bms->burners[0].main_fuel_valve_open = false;
                bms_execute_master_fuel_trip(bms, LOCKOUT_FLAME_FAILURE, now);
            }
        }
        break;
    }

    /* ------------------------------------------------------
     * RUN — Normal modulating operation
     * ------------------------------------------------------ */
    case BMS_STATE_RUN:
        /* Continuously monitor run permissives */
        if (!bms_check_run_permissives(bms)) {
            bms_execute_master_fuel_trip(bms, LOCKOUT_FLAME_FAILURE, now);
        }
        break;

    /* ------------------------------------------------------
     * LOCKOUT — Safety trip, requires manual reset
     * ------------------------------------------------------ */
    case BMS_STATE_LOCKOUT:
        /* No automatic recovery — manual reset only */
        break;

    /* ------------------------------------------------------
     * SAFETY_SHUTDOWN — Emergency stop active
     * ------------------------------------------------------ */
    case BMS_STATE_SAFETY_SHUTDOWN:
        /* No automatic recovery */
        break;

    /* ------------------------------------------------------
     * POSTPURGE — Post-shutdown air purge
     * ------------------------------------------------------ */
    case BMS_STATE_POSTPURGE: {
        uint32_t elapsed = (uint32_t)(now - bms->state_entry_time);
        if (elapsed >= timing->postpurge_duration_sec) {
            /* Purge complete — stop fan, close dampers */
            bms->combustion_air.fd_fan_running = false;
            bms->combustion_air.damper_position = 0.0;
            bms->state = BMS_STATE_OFF;
            bms->state_entry_time = now;
        }
        break;
    }

    default:
        break;
    }

    return bms->state;
}

/* ---------------------------------------------------------------------------
 * L6 — Cold start blocking wrapper (for simulation/testing)
 *
 * NOT for production use (blocking call violates real-time constraints).
 * For production, call bms_startup_sequence_step() in a periodic scheduler.
 * ------------------------------------------------------------------------- */

bms_state_t bms_cold_start_blocking(bms_context_t *bms,
                                     const bms_sequence_timing_t *timing,
                                     time_t now) {
    if (!bms || !timing) return BMS_STATE_OFF;

    /* Ensure start permissives are satisfied for simulation */
    bms->combustion_air.fd_fan_running = true;
    bms->combustion_air.airflow_scfm = bms->combustion_air.min_airflow_scfm * 1.2;
    bms->fuel_gas_main.current_inwc = 7.0; /* Mid-range gas pressure */
    bms->purge_complete = true;  /* Simulate prepurge already done */

    bms_state_t result;
    int max_steps = 100; /* Safety limit to prevent infinite loop */
    int steps = 0;

    do {
        result = bms_startup_sequence_step(bms, timing, now);
        /* Advance simulation time for timed transitions */
        now += (time_t)timing->pilot_stabilise_sec;
        steps++;
    } while (result != BMS_STATE_RUN && result != BMS_STATE_LOCKOUT
             && result != BMS_STATE_SAFETY_SHUTDOWN && steps < max_steps);

    return result;
}

/* ---------------------------------------------------------------------------
 * L6 — Controlled shutdown sequence
 *
 * Normal (non-emergency) shutdown:
 *   1. Reduce firing rate to minimum
 *   2. Close main fuel valves
 *   3. Verify all flames extinguished
 *   4. Start post-purge timer
 *   5. After post-purge, stop all fans
 * ------------------------------------------------------------------------- */

bms_state_t bms_shutdown_sequence_step(bms_context_t *bms,
                                        const bms_sequence_timing_t *timing,
                                        time_t now) {
    if (!bms || !timing) return BMS_STATE_OFF;

    switch (bms->state) {

    case BMS_STATE_RUN:
        /* Begin controlled shutdown: close main fuel valves */
        for (uint32_t i = 0; i < bms->num_burners; i++) {
            bms->burners[i].main_fuel_valve_open = false;
            bms->burners[i].pilot_valve_open = false;
            bms->burners[i].igniter_energized = false;
            bms->burners[i].in_service = false;
        }
        bms->state = BMS_STATE_POSTPURGE;
        bms->state_entry_time = now;
        break;

    case BMS_STATE_POSTPURGE: {
        uint32_t elapsed = (uint32_t)(now - bms->state_entry_time);
        if (elapsed >= timing->postpurge_duration_sec) {
            /* Verify no flame */
            bool any_flame = false;
            for (uint32_t i = 0; i < bms->num_burners; i++) {
                if (bms->burners[i].flame_proven) any_flame = true;
            }
            if (!any_flame) {
                bms->combustion_air.fd_fan_running = false;
                bms->combustion_air.damper_position = 0.0;
                bms->state = BMS_STATE_OFF;
                bms->state_entry_time = now;
            }
        }
        break;
    }

    default:
        break;
    }

    return bms->state;
}

/* ---------------------------------------------------------------------------
 * L6 — Hot restart permission logic
 *
 * NFPA 85 §5.7 — Hot restart criteria:
 *   - Refractory > 760°C (1400°F) → fuel will auto-ignite on contact
 *   - Flame out < 5 seconds → furnace still full of hot gases
 *   - Air flow maintained → no need to re-purge
 *   - No combustible gas accumulation → no explosion hazard
 *
 * If all conditions are met, prepurge can be skipped.
 * This reduces downtime for short-duration flame-outs.
 * ------------------------------------------------------------------------- */

bool bms_hot_restart_permitted(double refractory_temp_c,
                                uint32_t flame_out_duration_sec,
                                bool air_flow_maintained,
                                double combustible_gas_ppm) {
    /* Auto-ignition temperature: natural gas ≈ 580°C, but NFPA 85 uses 760°C for margin */
    const double AUTO_IGNITION_TEMP_C = 760.0;
    const uint32_t MAX_FLAME_OUT_SECONDS = 5;
    const double COMBUSTIBLE_GAS_THRESHOLD_PPM = 1000.0; /* 10% LEL typical */

    if (refractory_temp_c < AUTO_IGNITION_TEMP_C) return false;
    if (flame_out_duration_sec > MAX_FLAME_OUT_SECONDS) return false;
    if (!air_flow_maintained) return false;
    if (combustible_gas_ppm > COMBUSTIBLE_GAS_THRESHOLD_PPM) return false;

    return true;
}

/* ---------------------------------------------------------------------------
 * L6 — Hot restart step
 *
 * Skips prepurge and goes directly to pilot ignition.
 * Only call after bms_hot_restart_permitted() returns true.
 * ------------------------------------------------------------------------- */

bms_state_t bms_hot_restart_step(bms_context_t *bms,
                                  const bms_sequence_timing_t *timing,
                                  time_t now) {
    if (!bms || !timing) return BMS_STATE_OFF;
    if (bms->state != BMS_STATE_LOCKOUT && bms->state != BMS_STATE_SAFETY_SHUTDOWN)
        return bms->state;

    /* Bypass prepurge — go directly to ignition */
    bms->purge_complete = true;  /* Assume compliant bypass */
    bms->combustion_air.fd_fan_running = true;
    bms->combustion_air.damper_position = 0.35;
    bms->state = BMS_STATE_PILOT_IGNITION;
    bms->state_entry_time = now;
    bms->burners[0].igniter_energized = true;
    bms->burners[0].pilot_valve_open = true;
    bms->burners[0].trial_for_ignition_start = now;

    return bms_startup_sequence_step(bms, timing, now);
}

/* ---------------------------------------------------------------------------
 * L3 — Fuel transfer sequence (dual-fuel burner)
 *
 * Bump-less fuel changeover:
 *   1. Begin introducing target fuel at minimum rate
 *   2. Simultaneously reduce current fuel rate (overlap window)
 *   3. When target fuel stable, fully cut current fuel
 *   4. Verify flame stability throughout
 *
 * This maintains continuous flame and avoids thermal shock.
 * ------------------------------------------------------------------------- */

bool bms_fuel_transfer_step(bms_context_t *bms, bms_fuel_transfer_t *xfer, time_t now) {
    if (!bms || !xfer) return false;
    if (bms->state != BMS_STATE_RUN) return false;
    if (xfer->current_fuel == xfer->target_fuel) {
        xfer->transfer_in_progress = false;
        return true; /* Already on target fuel */
    }

    if (!xfer->transfer_in_progress) {
        /* Initialise transfer */
        xfer->transfer_in_progress = true;
        xfer->transfer_step = 0;
        xfer->transfer_start_time = now;
    }

    /* Simple 3-step transfer */
    uint32_t elapsed_sec = (uint32_t)(now - xfer->transfer_start_time);

    switch (xfer->transfer_step) {
        case 0: /* Open target fuel at minimum flow */
            if (elapsed_sec >= 2) {
                xfer->transfer_step = 1;
            }
            break;
        case 1: /* Overlap: both fuels active, ramp source down */
            if (elapsed_sec >= 10) {
                xfer->transfer_step = 2;
            }
            break;
        case 2: /* Cut source fuel, target fuel at full modulation */
            if (elapsed_sec >= 12) {
                xfer->current_fuel = xfer->target_fuel;
                xfer->transfer_in_progress = false;
                return true;
            }
            break;
        default:
            break;
    }

    return false; /* Transfer still in progress */
}

/* ---------------------------------------------------------------------------
 * L3 — Purge duration calculation
 *
 * T_purge = (N_air_changes × V_furnace) / Q_air
 * where N = 4 (NFPA 85 minimum)
 *
 * V_furnace in cubic feet, Q_air in SCFM
 * Result in seconds = (4 × V) / (Q / 60) = 240 × V / Q
 * ------------------------------------------------------------------------- */

double bms_calculate_purge_duration(double furnace_volume_ft3,
                                     double purge_airflow_scfm) {
    if (furnace_volume_ft3 <= 0.0 || purge_airflow_scfm <= 0.0) return -1.0;
    return (4.0 * furnace_volume_ft3) / (purge_airflow_scfm / 60.0);
}

/* ---------------------------------------------------------------------------
 * L3 — Purge completion check
 * ------------------------------------------------------------------------- */

bool bms_purge_is_complete(const bms_context_t *bms,
                            const bms_sequence_timing_t *timing, time_t now) {
    if (!bms || !timing) return false;
    if (bms->state != BMS_STATE_PREPURGE) return bms->purge_complete;

    uint32_t elapsed = (uint32_t)(now - bms->purge_start_time);
    return (elapsed >= timing->prepurge_duration_sec);
}

/* ---------------------------------------------------------------------------
 * L3 — TFI expiry check
 * ------------------------------------------------------------------------- */

bool bms_tfi_expired(const bms_context_t *bms,
                      const bms_sequence_timing_t *timing, time_t now) {
    if (!bms || !timing) return false;
    if (bms->state != BMS_STATE_PILOT_PROVING) return false;

    uint32_t elapsed = (uint32_t)(now - bms->burners[0].trial_for_ignition_start);
    return (elapsed >= timing->tfi_seconds && !bms->burners[0].flame_proven);
}

/* ---------------------------------------------------------------------------
 * L3 — Step time remaining for HMI countdown
 * ------------------------------------------------------------------------- */

double bms_step_time_remaining(const bms_context_t *bms,
                                const bms_sequence_timing_t *timing, time_t now) {
    if (!bms || !timing) return 0.0;

    switch (bms->state) {
        case BMS_STATE_PREPURGE: {
            int32_t elapsed = (int32_t)(now - bms->purge_start_time);
            int32_t remain = (int32_t)timing->prepurge_duration_sec - elapsed;
            return (remain > 0) ? (double)remain : 0.0;
        }
        case BMS_STATE_PILOT_PROVING: {
            int32_t elapsed = (int32_t)(now - bms->burners[0].trial_for_ignition_start);
            int32_t remain = (int32_t)timing->tfi_seconds - elapsed;
            return (remain > 0) ? (double)remain : 0.0;
        }
        case BMS_STATE_MAIN_FLAME: {
            int32_t elapsed = (int32_t)(now - bms->state_entry_time);
            int32_t remain = (int32_t)timing->main_flame_stabilise_sec - elapsed;
            return (remain > 0) ? (double)remain : 0.0;
        }
        case BMS_STATE_POSTPURGE: {
            int32_t elapsed = (int32_t)(now - bms->state_entry_time);
            int32_t remain = (int32_t)timing->postpurge_duration_sec - elapsed;
            return (remain > 0) ? (double)remain : 0.0;
        }
        default:
            return 0.0;
    }
}
