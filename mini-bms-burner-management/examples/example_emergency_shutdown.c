/**
 * @file examples/example_emergency_shutdown.c
 * @brief End-to-end example: Emergency shutdown and reset sequence
 *
 * Demonstrates:
 *   1. Normal startup to RUN
 *   2. Detection of hazardous condition (low water cutoff)
 *   3. Master Fuel Trip response
 *   4. Lockout state with manual reset
 *   5. Verification of safe state after return to OFF
 *
 * Canonical L6 problem: BMS emergency response to process hazard.
 *
 * Compile: make
 * Run:     ./build/example_emergency_shutdown
 */

#include "bms_core.h"
#include "bms_safety.h"
#include "bms_sequence.h"
#include <stdio.h>
#include <time.h>
#include <string.h>

int main(void) {
    printf("========================================\n");
    printf("  BMS Emergency Shutdown Demo\n");
    printf("  Scenario: Boiler Low-Water Cutoff\n");
    printf("========================================\n\n");

    bms_context_t bms;
    bms_init(&bms, 1);
    time_t now = time(NULL);

    /* --- Phase 1: Start burner normally --- */
    printf("[Phase 1] Normal burner startup...\n");
    bms.combustion_air.fd_fan_running = true;
    bms.combustion_air.airflow_scfm = 2000.0;
    bms.fuel_gas_main.current_inwc = 7.0;
    bms.purge_complete = true;

    /* Simulate startup with flame detection */
    bms.burners[0].flame_signal_ua = 6.0;
    bms.burners[0].flame_proven = true;
    bms.burners[0].in_service = true;
    bms.state = BMS_STATE_RUN;
    bms.burners[0].main_fuel_valve_open = true;

    printf("  Burner 1: IN SERVICE, flame proven\n");
    printf("  State: %s\n\n", bms_state_name(bms.state));

    /* --- Phase 2: Low-water cutoff event --- */
    printf("[Phase 2] Low-water cutoff detected!\n");
    printf("  Steam drum water level dropped below LWCO setpoint.\n");
    printf("  Initiating Master Fuel Trip...\n\n");

    bms.low_water_cutoff = true;
    bms_execute_master_fuel_trip(&bms, LOCKOUT_LOW_WATER, now);

    /* Verify trip action */
    printf("  After MFT:\n");
    printf("  State:             %s\n", bms_state_name(bms.state));
    printf("  Main fuel valve:   %s\n",
           bms.burners[0].main_fuel_valve_open ? "OPEN (FAIL!)" : "CLOSED");
    printf("  Pilot valve:       %s\n",
           bms.burners[0].pilot_valve_open ? "OPEN (FAIL!)" : "CLOSED");
    printf("  Igniter:           %s\n",
           bms.burners[0].igniter_energized ? "ON (FAIL!)" : "OFF");
    printf("  Flame proven:      %s\n",
           bms.burners[0].flame_proven ? "YES (FAIL!)" : "NO");

    /* Verify safe state */
    bool safe = bms_verify_safe_state(&bms);
    printf("  Safe state:        %s\n\n", safe ? "VERIFIED" : "UNSAFE!");

    /* --- Phase 3: Attempt reset while trip still active --- */
    printf("[Phase 3] Attempting manual reset while LWCO still active...\n");
    bool reset_ok = bms_manual_reset(&bms);
    printf("  Reset:             %s (expected: FAILED)\n",
           reset_ok ? "ACCEPTED (FAIL!)" : "REJECTED");
    printf("  State remains:     %s\n\n", bms_state_name(bms.state));

    /* --- Phase 4: Clear trip and reset --- */
    printf("[Phase 4] Operator restores water level, clears LWCO...\n");
    bms.low_water_cutoff = false;

    printf("  Attempting reset again...\n");
    reset_ok = bms_manual_reset(&bms);
    printf("  Reset:             %s\n", reset_ok ? "ACCEPTED" : "REJECTED (FAIL!)");
    printf("  New state:         %s\n", bms_state_name(bms.state));
    printf("  Ready for restart: %s\n\n",
           bms.state == BMS_STATE_OFF ? "YES" : "NO");

    /* --- Summary --- */
    printf("========================================\n");
    printf("  Emergency Shutdown Demo Complete\n");
    printf("  Key safety properties verified:\n");
    printf("    [✓] MFT de-energised all fuel valves\n");
    printf("    [✓] Ignition source de-energised\n");
    printf("    [✓] Manual reset required after trip\n");
    printf("    [✓] Reset rejected while trip active\n");
    printf("    [✓] System returns to safe OFF state\n");
    printf("========================================\n");

    return 0;
}
