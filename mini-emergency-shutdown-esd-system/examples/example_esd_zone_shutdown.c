/**
 * @file examples/example_esd_zone_shutdown.c
 * @brief Canonical Problem L6 — High-Pressure ESD on Separator Vessel
 *
 * Scenario: A 3-phase production separator at an offshore platform
 * experiences high pressure. The ESD system must:
 *   1. Detect high pressure via 2oo3 voting on pressure transmitters
 *   2. Initiate Level 1 Process Shutdown with 500ms delay
 *   3. Close ESDV on inlet, close ESDV on gas outlet, close ESDV on oil outlet
 *   4. Open blowdown valve (BDV) to flare
 *   5. Confirm all valves in safe position
 *   6. Record trip event for regulatory audit
 *
 * This example demonstrates:
 *   - ESD zone configuration (L1)
 *   - Sensor registration with 2oo3 voting (L3)
 *   - Cause-effect matrix setup (L2)
 *   - Shutdown execution and DETT (L2)
 *   - Post-trip reset workflow (L2)
 *
 * Reference: API RP 14C §A.2 — Separator Safety Analysis
 *            NORSOK S-001 §6.3 — Process Shutdown
 */

#include "esd_core.h"
#include "esd_safety.h"
#include "esd_voting.h"
#include <stdio.h>
#include <assert.h>

int main(void) {
    printf("=== ESD Zone Shutdown — Separator High Pressure ===\n\n");

    /* Initialise ESD system with one zone */
    esd_system_t esd;
    esd_init(&esd, 1);

    esd_zone_t *zone = &esd.zones[0];
    esd_zone_init(zone, 0, "SEPARATOR V-100", 2, 2.0);

    /* ---- Register Sensors (2oo3 voting) ---- */
    printf("Registering pressure transmitters (2oo3 voting)...\n");
    esd_register_sensor(zone, ESD_SENSOR_PRESSURE_TRANSMITTER,
                         "PT-1001A", 1500.0, true, false, 20.0, 1);
    esd_register_sensor(zone, ESD_SENSOR_PRESSURE_TRANSMITTER,
                         "PT-1001B", 1500.0, true, false, 20.0, 1);
    esd_register_sensor(zone, ESD_SENSOR_PRESSURE_TRANSMITTER,
                         "PT-1001C", 1500.0, true, false, 20.0, 1);
    printf("  3 pressure transmitters registered (voting group 1)\n");

    /* ---- Register Final Elements (DETT: de-energize to close) ---- */
    printf("\nRegistering final elements...\n");
    esd_register_element(zone, ESD_ELEMENT_ESDV,
                          "ESDV-1001 (Inlet)", 8.0,
                          1e-7, 5e-8, 2e-8);
    esd_register_element(zone, ESD_ELEMENT_ESDV,
                          "ESDV-1002 (Gas Out)", 6.0,
                          1e-7, 5e-8, 2e-8);
    esd_register_element(zone, ESD_ELEMENT_ESDV,
                          "ESDV-1003 (Oil Out)", 6.0,
                          1e-7, 5e-8, 2e-8);
    esd_register_element(zone, ESD_ELEMENT_BDV,
                          "BDV-1001 (Flare)", 4.0,
                          1e-7, 5e-8, 2e-8);
    printf("  4 final elements registered (3x ESDV + 1x BDV)\n");

    /* Energize all elements (normal operation) */
    {
        uint32_t i;
        for (i = 0; i < zone->num_elements; i++) {
            zone->elements[i].energized = true;
            zone->elements[i].closed_position = false;
        }
    }
    printf("  All elements energised — normal operation\n");

    /* ---- Register Cause-Effect Pairs ---- */
    printf("\nRegistering cause-effect pairs...\n");

    /* C&E #1: High pressure -> close inlet ESDV + gas outlet + oil outlet */
    uint32_t hp_sensors[3] = {1, 2, 3};
    uint32_t hp_elements[3] = {1, 2, 3};
    esd_register_cause_effect(zone, ESD_CAUSE_TRIP_2oo3,
                               hp_sensors, 3,
                               ESD_LEVEL_1_PROCESS, 500.0,
                               ESD_ACTION_CLOSE_VALVE,
                               hp_elements, 3,
                               true, "Separator high pressure — isolate");
    printf("  C&E #1: 2oo3 PT high -> close inlet/gas/oil ESDV (500ms delay)\n");

    /* C&E #2: High pressure -> open BDV to flare */
    uint32_t bdv_elements[1] = {4};
    esd_register_cause_effect(zone, ESD_CAUSE_TRIP_2oo3,
                               hp_sensors, 3,
                               ESD_LEVEL_1_PROCESS, 1000.0,
                               ESD_ACTION_OPEN_VALVE,
                               bdv_elements, 1,
                               true, "Separator high pressure — blow down");
    printf("  C&E #2: 2oo3 PT high -> open BDV to flare (1000ms delay)\n");

    /* C&E #3: Manual ESD pushbutton -> all valves safe */
    uint32_t manual_sensors[1] = {0};  /* External trigger */
    uint32_t all_elements[4] = {1, 2, 3, 4};
    esd_register_cause_effect(zone, ESD_CAUSE_TRIP_MANUAL,
                               manual_sensors, 1,
                               ESD_LEVEL_0_EMERGENCY, 0.0,
                               ESD_ACTION_DE_ENERGIZE,
                               all_elements, 4,
                               true, "Manual ESD pushbutton — emergency");
    printf("  C&E #3: Manual ESD -> all valves de-energize (immediate)\n");

    /* ---- Scenario 1: Normal Operation ---- */
    printf("\n--- Scenario 1: Normal Operation ---\n");
    printf("  Pressure: PT-1001A=1420, PT-1001B=1430, PT-1001C=1410 psi\n");
    esd_sensor_update(&zone->sensors[0], 1420.0);
    esd_sensor_update(&zone->sensors[1], 1430.0);
    esd_sensor_update(&zone->sensors[2], 1410.0);

    uint32_t active = esd_evaluate_zone(zone);
    printf("  Active causes: %u\n", active);
    assert(active == 0);
    printf("  Status: NORMAL — no trips\n");

    /* ---- Scenario 2: High Pressure Detected (2oo3) ---- */
    printf("\n--- Scenario 2: High Pressure Event ---\n");
    printf("  Pressure rising: PT-1001A=1520, PT-1001B=1530 (>1500 psi SP)\n");

    esd_sensor_update(&zone->sensors[0], 1520.0);  /* In trip */
    esd_sensor_update(&zone->sensors[1], 1530.0);  /* In trip */
    esd_sensor_update(&zone->sensors[2], 1480.0);  /* Not in trip */

    printf("  PT-1001A: %.1f -> %s\n", zone->sensors[0].process_value,
           zone->sensors[0].in_trip ? "TRIP" : "OK");
    printf("  PT-1001B: %.1f -> %s\n", zone->sensors[1].process_value,
           zone->sensors[1].in_trip ? "TRIP" : "OK");
    printf("  PT-1001C: %.1f -> %s\n", zone->sensors[2].process_value,
           zone->sensors[2].in_trip ? "TRIP" : "OK");

    /* Evaluate zone — 2oo3 voting: 2 of 3 in trip = confirmed */
    active = esd_evaluate_zone(zone);
    printf("  Active causes: %u (2oo3 confirmed)\n", active);
    assert(active >= 1);

    /* Execute Level 1 Process Shutdown */
    uint32_t tripped = esd_execute_zone_shutdown(zone, ESD_LEVEL_1_PROCESS);
    printf("  Elements tripped: %u\n", tripped);
    printf("  Zone state: SHUTDOWN ACTIVE (Level 1 — Process Shutdown)\n");

    /* Check final element states */
    {
        uint32_t i;
        for (i = 0; i < zone->num_elements; i++) {
            printf("  %s: %s\n", zone->elements[i].tag_name,
                   zone->elements[i].energized ? "ENERGISED (unsafe!)" :
                   "DE-ENERGISED (safe)");
        }
    }

    /* ---- Scenario 3: Post-Trip Reset ---- */
    printf("\n--- Scenario 3: Post-Trip Reset ---\n");

    /* Clear the cause (pressure returns to normal after shutdown) */
    esd_sensor_update(&zone->sensors[0], 200.0);
    esd_sensor_update(&zone->sensors[1], 210.0);
    esd_sensor_update(&zone->sensors[2], 195.0);
    printf("  Pressure normalized after shutdown\n");

    /* Clear active flags on C&E pairs (simulate trip delay clearing) */
    {
        uint32_t i;
        for (i = 0; i < zone->num_ce_pairs; i++) {
            zone->ce_pairs[i].active = false;
        }
    }

    /* Check if safe to reset */
    if (esd_zone_safe_to_reset(zone)) {
        printf("  Pre-conditions met — attempting reset...\n");
        if (esd_zone_reset(zone)) {
            printf("  Reset SUCCESSFUL — zone returned to NORMAL\n");
        }
    } else {
        printf("  Reset BLOCKED — active causes still present\n");
    }

    /* Final system state */
    printf("\n=== Final System State ===\n");
    printf("  System state: %s\n", esd_system_state_name(esd.state));
    printf("  Zone state: %s\n",
           zone->shutdown_active ? "SHUTDOWN" : "NORMAL");
    printf("  Total trip events: %u\n", esd.total_trip_events);

    printf("\n=== ESD Zone Shutdown Example Complete ===\n");
    return 0;
}
