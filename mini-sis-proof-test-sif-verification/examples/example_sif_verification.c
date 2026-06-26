/*
 * example_sif_verification.c ? SIF Verification Example
 *
 * Demonstrates complete SIF verification for a tank overfill
 * protection system.
 *
 * Scenario: Atmospheric Storage Tank Overfill Protection
 *   - Tank stores gasoline (highly hazardous)
 *   - Overfill could cause major fire/explosion
 *   - LOPA analysis requires SIL 2 SIF
 *   - SIF: Level transmitter ? Safety PLC ? Inlet shutdown valve
 */
#include <stdio.h>
#include <string.h>
#include "sis_sif_verify.h"
#include "sis_verification_report.h"

int main(void) {
    printf("\n=============================================================\n");
    printf(" SIF Verification ? Tank Overfill Protection\n");
    printf("=============================================================\n\n");

    /* Step 1: Define SIF configuration */
    printf("--- Step 1: SIF Configuration ---\n");
    sis_verify_config_t cfg;
    verify_config_init(&cfg, "SIF-TK-001", SIL_2);
    cfg.demand_mode = DEMAND_LOW;
    cfg.demand_rate_per_year = 0.1;  /* 1 demand per 10 years */
    cfg.process_safety_time_s = 30.0;
    cfg.max_response_time_s = 5.0;
    printf("  SIF Tag: %s\n", cfg.sif_tag);
    printf("  Target SIL: %d\n", cfg.target_sil);
    printf("  Demand rate: %.1f/year\n", cfg.demand_rate_per_year);
    printf("  Process safety time: %.0f s\n", cfg.process_safety_time_s);

    /* Step 2: Define subsystems */
    printf("\n--- Step 2: Subsystem Definitions ---\n");

    sis_verify_subsystem_t sensor, logic, final_elem;
    verify_subsystem_init(&sensor, SUBSYS_SENSOR);
    verify_subsystem_init(&logic, SUBSYS_LOGIC_SOLVER);
    verify_subsystem_init(&final_elem, SUBSYS_FINAL_ELEMENT);

    /* Sensor: 1oo2 radar level transmitters */
    sensor.voting = VOTE_1OO2;
    sensor.arch_type = ARCH_TYPE_B;
    verify_subsystem_set_failure(&sensor, 1.5e-7, 1.0e-7, 5.0e-8, 0.05);
    verify_subsystem_set_testing(&sensor, 8760.0, 0.95, 2);
    printf("  Sensor: 1oo2 radar transmitters\n");
    printf("    lambda_du = %.2e, lambda_dd = %.2e, lambda_s = %.2e\n",
           sensor.lambda_du, sensor.lambda_dd, sensor.lambda_s);
    printf("    DC = %.2f, SFF = %.2f\n", sensor.dc, sensor.sff);

    /* Logic: 1oo1 safety PLC */
    logic.voting = VOTE_1OO1;
    logic.arch_type = ARCH_TYPE_B;
    verify_subsystem_set_failure(&logic, 2.0e-8, 5.0e-7, 2.0e-8, 0.02);
    verify_subsystem_set_testing(&logic, 8760.0, 0.99, 3);
    printf("  Logic: 1oo1 safety PLC\n");
    printf("    lambda_du = %.2e, DC = %.2f\n", logic.lambda_du, logic.dc);

    /* Final element: 1oo1 ESD ball valve */
    final_elem.voting = VOTE_1OO1;
    final_elem.arch_type = ARCH_TYPE_A;
    verify_subsystem_set_failure(&final_elem, 5.0e-7, 2.0e-7, 1.0e-7, 0.10);
    verify_subsystem_set_testing(&final_elem, 8760.0, 0.80, 2);
    printf("  Final: 1oo1 ESD ball valve\n");
    printf("    lambda_du = %.2e, PTC = %.0f%%\n",
           final_elem.lambda_du, final_elem.ptc * 100.0);

    /* Step 3: Compute PFD per subsystem */
    printf("\n--- Step 3: PFD_avg per Subsystem ---\n");
    printf("  Sensor PFD_avg:       %.2e\n", verify_pfd_subsystem(&sensor));
    printf("  Logic solver PFD_avg: %.2e\n", verify_pfd_subsystem(&logic));
    printf("  Final element PFD_avg: %.2e\n", verify_pfd_subsystem(&final_elem));
    printf("  Total SIF PFD_avg:    %.2e\n",
           verify_pfd_total(&sensor, &logic, &final_elem));

    /* Step 4: Execute verification */
    printf("\n--- Step 4: Verification Execution ---\n");
    sis_verify_subsystem_t sensor_arr[3] = {sensor, sensor, sensor};
    sis_verify_subsystem_t final_arr[3] = {final_elem, final_elem, final_elem};

    sis_verify_result_t result;
    int pass = verify_sif_execute(&cfg, sensor_arr, &logic, final_arr, &result);

    printf("  Overall status: %s\n", verify_status_string(result.overall_status));
    printf("  Criteria passed: %d/%d\n", result.n_criteria_pass, result.n_criteria_total);
    printf("  Achieved SIL: %d\n", result.achieved_sil);
    printf("  RRF: %.0f\n", result.rrf_computed);
    printf("  Safety margin (PFD): %.1f%%\n", result.safety_margin_pfd * 100.0);
    printf("  PFD criterion:     %s\n", result.pfd_criterion_pass ? "PASS" : "FAIL");
    printf("  Architecture:      %s\n", result.arch_criterion_pass ? "PASS" : "FAIL");
    printf("  Systematic cap:    %s\n", result.syscap_criterion_pass ? "PASS" : "FAIL");
    printf("  Response time:     %s\n", result.response_time_pass ? "PASS" : "FAIL");

    /* Step 5: Generate verification report */
    printf("\n--- Step 5: Verification Report ---\n");
    sis_verification_report_t report;
    verif_report_init(&report, "SIF-TK-001", "Tank Farm Overfill Protection");
    verif_report_set_result(&report, &result);
    verif_report_set_config(&report, &cfg);
    verif_report_set_subsystems(&report, &sensor, &logic, &final_elem);
    verif_report_generate_automatic(&report);
    verif_report_approve(&report, "Process Safety Engineer");

    printf("  Report ID: %s\n", report.report_id);
    printf("  Compliance index: %.0f%%\n",
           verif_report_sil_compliance_index(&report));
    printf("  Report approved: %s\n",
           report.report_approved ? "YES" : "NO (pending review)");
    printf("  Status: %s\n",
           pass ? "SIF VERIFIED ? Ready for Service" : "SIF FAILS ? Corrective Action Required");

    printf("\n=============================================================\n");
    printf(" Verification complete.\n");
    printf("=============================================================\n\n");
    return 0;
}
