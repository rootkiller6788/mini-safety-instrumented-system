/**
 * @file examples/example_burner_startup.c
 * @brief End-to-end example: Complete BMS burner startup sequence
 *
 * Demonstrates the full NFPA 85 startup sequence from OFF to RUN state.
 * Uses the periodic sequence step function (production-realistic pattern).
 *
 * This is a canonical L6 problem (boiler/furnace light-off sequence).
 *
 * Compile: make
 * Run:     ./build/example_burner_startup
 */

#include "bms_core.h"
#include "bms_safety.h"
#include "bms_sequence.h"
#include <stdio.h>
#include <time.h>

int main(void) {
    printf("========================================\n");
    printf("  BMS Burner Cold-Start Sequence Demo\n");
    printf("  NFPA 85 / IEC 61511 Compliant\n");
    printf("========================================\n\n");

    /* Initialise BMS with one burner */
    bms_context_t bms;
    bms_init(&bms, 1);
    time_t now = time(NULL);

    printf("Initial state: %s\n", bms_state_name(bms.state));

    /* Set up permissives to simulate a "ready-to-start" condition */
    bms.combustion_air.fd_fan_running = true;
    bms.combustion_air.airflow_scfm = 2000.0;  /* Above minimum */
    bms.combustion_air.min_airflow_scfm = 1000.0;
    bms.fuel_gas_main.current_inwc = 7.0;       /* Mid-range gas pressure */
    bms.fuel_gas_main.min_inwc = 3.0;
    bms.fuel_gas_main.max_inwc = 15.0;

    printf("Setting permissives...\n");
    printf("  FD Fan:        %s\n", bms.combustion_air.fd_fan_running ? "RUNNING" : "OFF");
    printf("  Airflow:       %.0f SCFM (min %.0f)\n",
           bms.combustion_air.airflow_scfm, bms.combustion_air.min_airflow_scfm);
    printf("  Gas Pressure:  %.1f inWC (%.1f – %.1f)\n",
           bms.fuel_gas_main.current_inwc,
           bms.fuel_gas_main.min_inwc,
           bms.fuel_gas_main.max_inwc);

    /* Check start permissives */
    bool perms = bms_check_start_permissives(&bms);
    printf("  Start Permissives: %s\n", perms ? "ALL MET" : "NOT MET");
    printf("\n");

    if (!perms) {
        printf("Cannot start — permissives not satisfied.\n");
        printf("Please resolve and retry.\n");
        return 1;
    }

    /* Execute startup sequence step by step (simulating PLC scan) */
    const bms_sequence_timing_t timing = BMS_TIMING_DEFAULT;
    bms_state_t state;
    int step_count = 0;

    printf("Executing startup sequence...\n\n");

    do {
        state = bms_startup_sequence_step(&bms, &timing, now);

        /* Simulate process feedback for timed states */
        if (state == BMS_STATE_PREPURGE) {
            /* Purge in progress — simulate time passing */
            now += (time_t)timing.prepurge_duration_sec;
        }
        if (state == BMS_STATE_PILOT_IGNITION) {
            now += (time_t)timing.pilot_stabilise_sec;
        }
        if (state == BMS_STATE_PILOT_PROVING) {
            /* Simulate flame detected */
            bms.burners[0].flame_signal_ua = 6.0;  /* Above 2.0µA threshold */
            now += 2;  /* Short delay for flame detection */
        }
        if (state == BMS_STATE_MAIN_FLAME) {
            now += (time_t)(timing.valve_delay_ms / 1000);
            now += (time_t)timing.main_flame_stabilise_sec;
        }

        step_count++;
        printf("  Step %2d: %-20s", step_count, bms_state_name(state));

        if (state == BMS_STATE_LOCKOUT) {
            printf(" [LOCKOUT — startup failed]\n");
            break;
        }
        if (state == BMS_STATE_RUN) {
            printf(" [RUN — burners online]\n");
        } else {
            printf("\n");
        }

    } while (state != BMS_STATE_RUN && state != BMS_STATE_LOCKOUT
             && state != BMS_STATE_SAFETY_SHUTDOWN && step_count < 50);

    printf("\n========================================\n");
    if (state == BMS_STATE_RUN) {
        printf("  BMS STARTUP SUCCESSFUL\n");
        printf("  Burner 1: IN SERVICE, flame proven\n");
        printf("  State: %s\n", bms_state_name(state));
    } else {
        printf("  BMS STARTUP FAILED\n");
        printf("  Final state: %s\n", bms_state_name(state));
    }
    printf("========================================\n");

    return (state == BMS_STATE_RUN) ? 0 : 1;
}
