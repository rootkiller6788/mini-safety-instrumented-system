/**
 * @file demos/bms_timeline_demo.c
 * @brief BMS Timeline Visualization — Animated Burner Startup & Shutdown
 *
 * Demonstrates the complete burner lifecycle from cold start to shutdown
 * with visual timeline output. This is a didactic tool for understanding
 * BMS state transitions and safety timing constraints.
 *
 * Knowledge Coverage: L6 (Canonical Problems — full lifecycle)
 *                     L7 (Industrial Applications — operator training)
 *
 * This demo simulates 60 seconds of BMS operation with 1-second steps,
 * printing a visual timeline of state changes, flame signals, and
 * safety events. Suitable for operator training and engineering education.
 *
 * Usage:
 *   ./build/bms_timeline_demo
 */

#include "bms_core.h"
#include "bms_sequence.h"
#include "bms_safety.h"
#include "bms_diagnostics.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

/** Visual state indicator for the timeline display */
static const char* state_symbol(bms_state_t s) {
    switch (s) {
        case BMS_STATE_OFF:              return "⚫ OFF            ";
        case BMS_STATE_PREPURGE:         return "🌀 PREPURGE       ";
        case BMS_STATE_PREPURGE_COMPLETE:return "✅ PURGE DONE     ";
        case BMS_STATE_PILOT_IGNITION:   return "⚡ PILOT IGNITE   ";
        case BMS_STATE_PILOT_PROVING:    return "🔍 PILOT PROVING  ";
        case BMS_STATE_MAIN_FLAME:       return "🔥 MAIN FLAME     ";
        case BMS_STATE_RUN:              return "🟢 RUN            ";
        case BMS_STATE_POSTPURGE:        return "💨 POSTPURGE      ";
        case BMS_STATE_LOCKOUT:          return "🔴 LOCKOUT        ";
        case BMS_STATE_SAFETY_SHUTDOWN:  return "⛔ E-STOP         ";
        default:                         return "❓ UNKNOWN        ";
    }
}

/** Simulate flame signal development during ignition */
static double simulate_flame_signal(uint32_t step_in_state, bms_state_t state) {
    switch (state) {
        case BMS_STATE_PILOT_IGNITION:
            /* Spark begins — no flame yet */
            return 0.2 + 0.5 * ((double)step_in_state / 5.0);
        case BMS_STATE_PILOT_PROVING:
            /* Flame grows over first 2 seconds of proving */
            if (step_in_state < 2) return 1.5 + step_in_state * 2.0;
            if (step_in_state < 4) return 5.0 + (step_in_state - 2) * 3.0;
            return 10.0;  /* Fully established pilot flame (~10 µA UV scanner) */
        case BMS_STATE_MAIN_FLAME:
            /* Main flame stronger than pilot */
            return 12.0 + ((double)(step_in_state % 3)) * 0.5;
        case BMS_STATE_RUN:
            /* Normal running: 10-14 µA with slight flicker */
            return 10.0 + 2.0 * sin((double)step_in_state * 0.7) + 2.0;
        case BMS_STATE_OFF:
        case BMS_STATE_LOCKOUT:
        case BMS_STATE_SAFETY_SHUTDOWN:
            return 0.0;
        default:
            return 0.0;
    }
}

int main(void) {
    printf("\n");
    printf("╔══════════════════════════════════════════════════════════════╗\n");
    printf("║  BMS BURNER MANAGEMENT — TIMELINE DEMONSTRATION            ║\n");
    printf("║  NFPA 85 Cold Start → RUN → Controlled Shutdown            ║\n");
    printf("╠══════════════════════════════════════════════════════════════╣\n");
    printf("║  Each step = 1 second simulation time                      ║\n");
    printf("║  Total: 60 seconds covering full burner lifecycle          ║\n");
    printf("╚══════════════════════════════════════════════════════════════╝\n");
    printf("\n");

    /* Initialise BMS with 2 burners */
    bms_context_t bms;
    bms_init(&bms, 2);

    /* Set up realistic combustion air */
    bms.combustion_air.fd_fan_running = false;
    bms.combustion_air.airflow_scfm = 0.0;
    bms.combustion_air.min_airflow_scfm = 800.0;
    bms.combustion_air.damper_position = 0.0;

    /* Set fuel gas pressure to normal operating range */
    bms.fuel_gas_main.min_inwc = 3.0;
    bms.fuel_gas_main.max_inwc = 15.0;
    bms.fuel_gas_main.current_inwc = 7.0;

    /* Configure burner flame thresholds */
    bms.burners[0].flame_low_threshold_ua = 2.0;
    bms.burners[1].flame_low_threshold_ua = 2.0;

    const bms_sequence_timing_t *timing = &BMS_TIMING_DEFAULT;
    time_t now = 0;
    bms_state_t prev_state = BMS_STATE_OFF;

    printf("  TIME | STATE                | FLAME          | VALVES | EVENT\n");
    printf("  -----+----------------------+----------------+--------+----------------------------\n");

    /* Phase 1: Cold Start (0–40 seconds) */
    uint32_t step = 0;
    uint32_t step_in_state = 0;

    for (step = 0; step < 60; step++) {
        bms_state_t current = bms.state;

        /* Update flame signal simulation */
        bms.burners[0].flame_signal_ua = simulate_flame_signal(step_in_state, current);
        bms.burners[1].flame_signal_ua = bms.burners[0].flame_signal_ua;

        /* Run one state machine step */
        bms_state_t new_state = bms_startup_sequence_step(&bms, timing, now);

        /* Track time in state for flame simulation */
        if (new_state != current) {
            step_in_state = 0;
        } else {
            step_in_state++;
        }

        /* Determine flame symbol */
        const char *flame_icon = "⚪";
        if (bms.burners[0].flame_proven)                       flame_icon = "🔥";
        else if (bms.burners[0].flame_signal_ua > 2.0)         flame_icon = "✨";
        else if (bms.burners[0].flame_signal_ua > 0.5)         flame_icon = "💫";
        else if (bms.burners[0].igniter_energized)             flame_icon = "⚡";

        /* Determine valve status */
        const char *valve_icon = "";
        if (bms.burners[0].main_fuel_valve_open && bms.burners[0].pilot_valve_open)
            valve_icon = "M+P";
        else if (bms.burners[0].pilot_valve_open)
            valve_icon = " PILOT";
        else if (bms.burners[0].main_fuel_valve_open)
            valve_icon = "MAIN";
        else
            valve_icon = "CLOSED";

        /* Detect state change for event annotation */
        const char *event = "";
        if (new_state != prev_state) {
            switch (new_state) {
                case BMS_STATE_PREPURGE: event = "▶ Cold start initiated"; break;
                case BMS_STATE_PREPURGE_COMPLETE: event = "▶ Purge complete"; break;
                case BMS_STATE_PILOT_IGNITION: event = "▶ Ignition spark ON"; break;
                case BMS_STATE_PILOT_PROVING: event = "▶ Checking for flame..."; break;
                case BMS_STATE_MAIN_FLAME: event = "▶ Main fuel valve OPEN"; break;
                case BMS_STATE_RUN: event = "✅ RUN — Normal operation"; break;
                case BMS_STATE_LOCKOUT: event = "⛔ SAFETY TRIP"; break;
                case BMS_STATE_SAFETY_SHUTDOWN: event = "⛔ EMERGENCY SHUTDOWN"; break;
                default: break;
            }
            prev_state = new_state;
        }

        printf("  %4d | %s | %s %4.1fµA | %6s | %s\n",
               step, state_symbol(new_state), flame_icon,
               bms.burners[0].flame_signal_ua, valve_icon, event);

        /* After reaching RUN at step ~12, run for a while, then trigger shutdown */
        if (new_state == BMS_STATE_RUN && step >= 45) {
            printf("  %4d | %s | %s %4.1fµA | %6s | ◀ Operator initiates shutdown\n",
                   step, state_symbol(new_state), flame_icon,
                   bms.burners[0].flame_signal_ua, valve_icon);
            bms_state_t sd = bms_shutdown_sequence_step(&bms, timing, now);
            (void)sd;
        }

        now += 1;
    }

    printf("\n");
    printf("  ══════════════════════════════════════════════════════════════\n");
    printf("  FINAL STATE: %s\n", bms_state_name(bms.state));
    printf("  Safe state verified: %s\n",
           bms_verify_safe_state(&bms) ? "✅ YES" : "❌ NO");
    printf("\n");

    /* --------------------------------------------------------------------------
     * Phase 2: Demonstrating key safety diagnostics
     * -------------------------------------------------------------------------- */
    printf("  ╔══════════════════════════════════════════════════════════════╗\n");
    printf("  ║  DIAGNOSTIC SUMMARY                                        ║\n");
    printf("  ╠══════════════════════════════════════════════════════════════╣\n");

    /* Sensor validation */
    bool sensors_ok = bms_validate_sensors(&bms);
    printf("  ║  Sensor validation:   %s                              ║\n",
           sensors_ok ? "✅ PASS" : "❌ FAIL");

    /* Flame discrimination test */
    bool flame = bms_flame_discriminate(10.0, 2.0, 1.0, false);
    printf("  ║  Flame discriminant (10µA):  %s                           ║\n",
           flame ? "🔥 FLAME ON" : "⚫ FLAME OFF");

    /* Hysteresis test */
    bool flame_hyst = bms_flame_discriminate(1.5, 2.0, 1.0, true);
    printf("  ║  Hysteresis hold (1.5µA):    %s                         ║\n",
           flame_hyst ? "🔥 MAINTAINED" : "⚫ DROPPED");

    /* Redundancy plausibility */
    bool plaus = bms_redundancy_plausibility_check(
        bms.burners[0].flame_signal_ua,
        bms.burners[1].flame_signal_ua,
        1.5);
    printf("  ║  Burner1-Burner2 agree:  %s                             ║\n",
           plaus ? "✅ YES" : "❌ NO");

    /* Frozen signal check */
    double history[8] = {10.1, 10.2, 10.1, 10.3, 10.0, 10.2, 10.1, 10.3};
    bool frozen = bms_detect_frozen_signal(history, 8, 0.1);
    printf("  ║  Signal frozen (low noise):   %s                        ║\n",
           frozen ? "❄ YES (detected)" : "🔄 NO (healthy variation)");

    /* Hot restart permission */
    bool hot_ok = bms_hot_restart_permitted(800.0, 3, true, 200.0);
    printf("  ║  Hot restart eligible:    %s                             ║\n",
           hot_ok ? "✅ YES" : "❌ NO");

    /* CUSUM state monitoring */
    double cusum_s = 0.0;
    double cusum_target = 10.0;
    for (int i = 0; i < 8; i++) {
        bms_cusum_change_detect(history[i], cusum_target, 0.5, &cusum_s, 2.0);
    }
    printf("  ║  CUSUM state (after 8 samples): %6.3f                     ║\n", cusum_s);

    /* Valve proving check */
    bool valve_ok = bms_valve_proving_test(30.0, 29.5, 300, 0.1);
    printf("  ║  Valve proving test:      %s                             ║\n",
           valve_ok ? "✅ PASS" : "❌ FAIL");

    printf("  ╚══════════════════════════════════════════════════════════════╝\n");

    /* --------------------------------------------------------------------------
     * Phase 3: Emergency shutdown demonstration
     * -------------------------------------------------------------------------- */
    printf("\n");
    printf("  ╔══════════════════════════════════════════════════════════════╗\n");
    printf("  ║  EMERGENCY SHUTDOWN TEST (LWCO TRIP)                       ║\n");
    printf("  ╠══════════════════════════════════════════════════════════════╣\n");

    /* Re-initialise for ESD test */
    bms_init(&bms, 1);
    bms.combustion_air.fd_fan_running = true;
    bms.combustion_air.airflow_scfm = 1000.0;
    bms.combustion_air.min_airflow_scfm = 800.0;
    bms.state = BMS_STATE_RUN;
    bms.burners[0].in_service = true;
    bms.burners[0].flame_proven = true;
    bms.burners[0].main_fuel_valve_open = true;
    bms.burners[0].flame_signal_ua = 12.0;

    printf("  ║  Pre-trip:  state=%s  flame=%s  valves=%s        ║\n",
           bms_state_name(bms.state),
           bms.burners[0].flame_proven ? "ON" : "OFF",
           bms.burners[0].main_fuel_valve_open ? "OPEN" : "CLOSED");

    /* Trip low water cutoff */
    bms.low_water_cutoff = true;
    bms_check_run_permissives(&bms);  /* This would trigger MFT */
    bms_execute_master_fuel_trip(&bms, LOCKOUT_LOW_WATER, now + 1);

    printf("  ║  Post-trip: state=%s  flame=%s  valves=%s          ║\n",
           bms_state_name(bms.state),
           bms.burners[0].flame_proven ? "ON" : "OFF",
           bms.burners[0].main_fuel_valve_open ? "OPEN" : "CLOSED");
    printf("  ║  Safe state: %s                                            ║\n",
           bms_verify_safe_state(&bms) ? "✅ ACHIEVED" : "❌ NOT SAFE");
    printf("  ╚══════════════════════════════════════════════════════════════╝\n");
    printf("\n");

    return 0;
}
