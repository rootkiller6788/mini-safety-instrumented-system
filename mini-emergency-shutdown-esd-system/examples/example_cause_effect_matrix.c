/**
 * @file examples/example_cause_effect_matrix.c
 * @brief Canonical Problem L6 — C&E Matrix Design and Validation
 *
 * Demonstrates the complete workflow for designing and validating
 * a Cause & Effect matrix for an ESD system:
 *   1. Define sensors and final elements
 *   2. Create C&E pairs for all identified hazards
 *   3. Validate completeness (no orphans)
 *   4. Detect conflicting C&E rules
 *   5. Visualize the C&E matrix as text table
 *
 * Reference: ISA-84.00.01 Annex F — C&E Matrix Examples
 *            IEC 61511-1 Clause 10 — SRS Documentation
 *            API RP 14C §4 — Safety Analysis Checklist
 */

#include "esd_core.h"
#include "esd_safety.h"
#include <stdio.h>
#include <string.h>

static void print_ce_matrix(const esd_zone_t *zone) {
    printf("\n=== Cause & Effect Matrix ===\n");
    printf("%-6s %-50s %-10s %-15s %-10s\n",
           "ID", "CAUSE (Description)", "TYPE", "LEVEL", "EFFECTS");

    uint32_t i;
    for (i = 0; i < zone->num_ce_pairs; i++) {
        const esd_cause_effect_pair_t *ce = &zone->ce_pairs[i];
        const char *cause_type_str;
        switch (ce->cause_type) {
            case ESD_CAUSE_TRIP_SINGLE:  cause_type_str = "1oo1"; break;
            case ESD_CAUSE_TRIP_1oo2:    cause_type_str = "1oo2"; break;
            case ESD_CAUSE_TRIP_2oo3:    cause_type_str = "2oo3"; break;
            case ESD_CAUSE_TRIP_2oo4:    cause_type_str = "2oo4"; break;
            case ESD_CAUSE_TRIP_MANUAL:  cause_type_str = "MANUAL"; break;
            case ESD_CAUSE_TRIP_FIRE_GAS: cause_type_str = "F&G"; break;
            default: cause_type_str = "?"; break;
        }

        printf("C&E-%02u %-50s %-10s %-15s %u elem(s)\n",
               ce->pair_id, ce->description, cause_type_str,
               esd_level_name_str(ce->level), ce->num_elements);

        /* Show sensors in this cause */
        {
            uint32_t j;
            printf("       Sensors: [");
            for (j = 0; j < ce->num_sensors; j++) {
                uint32_t sid = ce->sensor_ids[j];
                if (sid > 0 && sid <= zone->num_sensors) {
                    printf("%s", zone->sensors[sid-1].tag_name);
                }
                if (j < ce->num_sensors - 1) printf(", ");
            }
            printf("]\n");
        }

        /* Show elements in this effect */
        {
            uint32_t j;
            printf("       Effects: [");
            for (j = 0; j < ce->num_elements; j++) {
                uint32_t eid = ce->element_ids[j];
                if (eid > 0 && eid <= zone->num_elements) {
                    printf("%s", zone->elements[eid-1].tag_name);
                }
                if (j < ce->num_elements - 1) printf(", ");
            }
            printf("]\n");
        }

        printf("       Delay: %.0f ms, Reset: %s, Trip count: %u\n",
               ce->trip_delay_ms,
               ce->requires_reset ? "MANUAL" : "AUTO",
               ce->trip_count);
    }
    printf("=== End C&E Matrix (%u pairs) ===\n\n", zone->num_ce_pairs);
}

int main(void) {
    printf("=== C&E Matrix Design & Validation ===\n\n");

    /* ---- Setup: Gas Compression Train ESD ---- */
    esd_zone_t zone;
    esd_zone_init(&zone, 0, "GAS COMPRESSION K-200", 2, 3.0);

    printf("Zone: %s (SIL %u, max response %.1f s)\n\n",
           zone.zone_name, zone.sil_target, zone.max_response_time_s);

    /* Register sensors */
    printf("--- Sensors ---\n");
    esd_register_sensor(&zone, ESD_SENSOR_PRESSURE_TRANSMITTER,
                         "PT-2001A", 2500.0, true, false, 50.0, 1);
    esd_register_sensor(&zone, ESD_SENSOR_PRESSURE_TRANSMITTER,
                         "PT-2001B", 2500.0, true, false, 50.0, 1);
    esd_register_sensor(&zone, ESD_SENSOR_PRESSURE_TRANSMITTER,
                         "PT-2001C", 2500.0, true, false, 50.0, 1);
    esd_register_sensor(&zone, ESD_SENSOR_TEMPERATURE_ELEMENT,
                         "TT-2002A", 180.0, true, false, 5.0, 2);
    esd_register_sensor(&zone, ESD_SENSOR_TEMPERATURE_ELEMENT,
                         "TT-2002B", 180.0, true, false, 5.0, 2);
    esd_register_sensor(&zone, ESD_SENSOR_VIBRATION_PROBE,
                         "VT-2003A", 12.5, true, false, 1.0, 3);
    esd_register_sensor(&zone, ESD_SENSOR_VIBRATION_PROBE,
                         "VT-2003B", 12.5, true, false, 1.0, 3);
    esd_register_sensor(&zone, ESD_SENSOR_GAS_DETECTOR,
                         "GD-2004A", 20.0, true, false, 2.0, 4);
    esd_register_sensor(&zone, ESD_SENSOR_GAS_DETECTOR,
                         "GD-2004B", 20.0, true, false, 2.0, 4);
    esd_register_sensor(&zone, ESD_SENSOR_MANUAL_CALL_POINT,
                         "MCP-2005", 0.0, false, false, 0.0, 0);

    {
        uint32_t i;
        for (i = 0; i < zone.num_sensors; i++) {
            printf("  [%u] %-12s type=%u group=%u SP=%.1f\n",
                   zone.sensors[i].tag_id, zone.sensors[i].tag_name,
                   zone.sensors[i].type, zone.sensors[i].voting_group,
                   zone.sensors[i].trip_setpoint);
        }
    }

    /* Register final elements */
    printf("\n--- Final Elements ---\n");
    esd_register_element(&zone, ESD_ELEMENT_ESDV,
                          "ESDV-2001 (Suction)", 8.0,
                          1e-7, 5e-8, 2e-8);
    esd_register_element(&zone, ESD_ELEMENT_ESDV,
                          "ESDV-2002 (Discharge)", 8.0,
                          1e-7, 5e-8, 2e-8);
    esd_register_element(&zone, ESD_ELEMENT_BDV,
                          "BDV-2003 (Recycle)", 4.0,
                          1e-7, 5e-8, 2e-8);
    esd_register_element(&zone, ESD_ELEMENT_MOTOR_STOP,
                          "MTR-2004 (Comp Motor)", 2.0,
                          1e-7, 5e-8, 2e-8);
    esd_register_element(&zone, ESD_ELEMENT_DELUGE_VALVE,
                          "DEL-2005 (Fire Water)", 3.0,
                          1e-7, 5e-8, 2e-8);

    {
        uint32_t i;
        for (i = 0; i < zone.num_elements; i++) {
            printf("  [%u] %-25s type=%u stroke=%.1fs\n",
                   zone.elements[i].tag_id, zone.elements[i].tag_name,
                   zone.elements[i].type, zone.elements[i].stroke_time_s);
        }
    }

    /* ---- Define C&E Matrix ---- */
    printf("\n--- Cause & Effect Pairs ---\n");

    /* C&E #1: Discharge pressure high (2oo3) -> L1 shutdown */
    {
        uint32_t sensors[3] = {1, 2, 3};
        uint32_t elements[4] = {1, 2, 3, 4};
        esd_register_cause_effect(&zone, ESD_CAUSE_TRIP_2oo3,
                                   sensors, 3, ESD_LEVEL_1_PROCESS, 500.0,
                                   ESD_ACTION_DE_ENERGIZE, elements, 4,
                                   true, "Discharge pressure high 2oo3");
        printf("  C&E #1 defined\n");
    }

    /* C&E #2: Discharge temperature high (1oo2) -> L1 shutdown */
    {
        uint32_t sensors[2] = {4, 5};
        uint32_t elements[2] = {1, 2};
        esd_register_cause_effect(&zone, ESD_CAUSE_TRIP_1oo2,
                                   sensors, 2, ESD_LEVEL_1_PROCESS, 1000.0,
                                   ESD_ACTION_CLOSE_VALVE, elements, 2,
                                   true, "Discharge temp high 1oo2");
        printf("  C&E #2 defined\n");
    }

    /* C&E #3: High vibration (1oo2) -> L2 unit shutdown */
    {
        uint32_t sensors[2] = {6, 7};
        uint32_t elements[1] = {4};
        esd_register_cause_effect(&zone, ESD_CAUSE_TRIP_1oo2,
                                   sensors, 2, ESD_LEVEL_2_UNIT, 2000.0,
                                   ESD_ACTION_STOP_MOTOR, elements, 1,
                                   true, "High vibration 1oo2");
        printf("  C&E #3 defined\n");
    }

    /* C&E #4: Gas detected (1oo2) -> L0 emergency shutdown */
    {
        uint32_t sensors[2] = {8, 9};
        uint32_t elements[5] = {1, 2, 3, 4, 5};
        esd_register_cause_effect(&zone, ESD_CAUSE_TRIP_1oo2,
                                   sensors, 2, ESD_LEVEL_0_EMERGENCY, 0.0,
                                   ESD_ACTION_DE_ENERGIZE, elements, 5,
                                   true, "Gas detection confirmed 1oo2");
        printf("  C&E #4 defined\n");
    }

    /* C&E #5: Manual ESD pushbutton -> L0 emergency */
    {
        uint32_t sensors[1] = {10};
        uint32_t elements[5] = {1, 2, 3, 4, 5};
        esd_register_cause_effect(&zone, ESD_CAUSE_TRIP_MANUAL,
                                   sensors, 1, ESD_LEVEL_0_EMERGENCY, 0.0,
                                   ESD_ACTION_DE_ENERGIZE, elements, 5,
                                   true, "Manual ESD pushbutton");
        printf("  C&E #5 defined\n");
    }

    printf("  Total: %u cause-effect pairs\n", zone.num_ce_pairs);

    /* ---- Print C&E Matrix ---- */
    print_ce_matrix(&zone);

    /* ---- Validate C&E Matrix ---- */
    printf("--- C&E Matrix Validation ---\n");

    /* Completeness check */
    uint32_t orphan_s, orphan_e;
    bool complete = esd_ce_completeness_check(&zone, &orphan_s, &orphan_e);
    printf("  Completeness: %s\n", complete ? "PASS" : "FAIL");
    if (!complete) {
        printf("    Orphan sensors: %u\n", orphan_s);
        printf("    Orphan elements: %u\n", orphan_e);
    }

    /* Conflict detection */
    uint32_t conflicts[20];
    uint32_t num_conflicts = esd_ce_conflict_detect(&zone, conflicts, 20);
    printf("  Conflicts detected: %u\n", num_conflicts);
    if (num_conflicts > 0) {
        uint32_t i;
        for (i = 0; i < num_conflicts; i++) {
            printf("    Conflict at C&E pair %u\n", conflicts[i]);
        }
    }

    /* Determinant trip level */
    printf("  Determinant trip level test: ");
    /* Simulate active C&E pairs */
    zone.ce_pairs[2].active = true;  /* L2 vibration */
    zone.ce_pairs[4].active = true;  /* L0 manual ESD */
    esd_shutdown_level_t worst = esd_determinant_trip_level(&zone);
    printf("Active L2 + L0 -> dominant level: %s\n",
           esd_level_name_str(worst));

    printf("\n=== C&E Matrix Design Example Complete ===\n");
    return 0;
}
