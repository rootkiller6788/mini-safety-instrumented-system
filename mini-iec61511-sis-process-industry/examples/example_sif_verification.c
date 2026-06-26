/*
 * example_sif_verification.c — SIF Verification Example
 * Reference: IEC 61511-1:2016 Clause 10
 *
 * Demonstrates end-to-end SIF verification for a high-pressure
 * protection system on a refinery hydrotreater reactor.
 *   SIF Tag: PSH-100A/B/C
 *   Application: Overpressure protection
 *   Architecture: 2oo3 pressure transmitters, SIL 3 logic solver,
 *                 1oo2 ESDV valves with Partial Stroke Testing
 *
 * This example shows:
 *   1. SIF definition with realistic process industry parameters
 *   2. Subsystem PFD_avg computation
 *   3. SIL target verification
 *   4. Architectural constraints check
 *   5. PFD budget allocation across subsystems
 */

#include <stdio.h>
#include <math.h>
#include "iec61511_sil.h"
#include "iec61511_sif.h"
#include "iec61511_pfdavg.h"

int main(void)
{
    printf("=========================================================\n");
    printf("  SIF Verification — High Pressure Protection System\n");
    printf("  Hydrotreater Reactor R-201\n");
    printf("=========================================================\n\n");

    /* Step 1: Define the SIF */
    iec61511_sif_t sif;
    iec61511_sif_init(&sif, "PSH-100",
                      IEC61511_SIL_3,
                      IEC61511_DEMAND_LOW);

    printf("Step 1: SIF Definition\n");
    printf("  Tag:          %s\n", sif.tag);
    printf("  Target SIL:   %d\n", (int)sif.target_sil);
    printf("  Demand mode:  Low (<=1/year)\n\n");

    /* Step 2: Configure Subsystems */
    iec61511_sif_set_sensor_defaults(&sif.sensor, "2oo3");
    sif.sensor.lambda_du_per_sensor = 5.0e-7;
    sif.sensor.lambda_dd_per_sensor = 3.0e-7;
    sif.sensor.proof_test_interval  = 8760;
    sif.sensor.beta                 = 0.02;
    sif.sensor.proof_test_coverage  = 0.95;

    printf("Step 2: Subsystem Configuration\n");
    printf("  Sensors:      2oo3, lambda_DU=5.0e-7 h-1\n");
    printf("                TI=8760h, beta=0.02, PTC=0.95\n");

    iec61511_sif_set_ls_defaults(&sif.logic_solver, 3);
    printf("  Logic Solver: SIL 3 certified safety PLC\n");

    iec61511_sif_set_fe_defaults(&sif.final_element, "1oo2");
    sif.final_element.lambda_du_per_element = 2.0e-6;
    sif.final_element.beta                  = 0.05;
    printf("  Final Elem:   1oo2 ESDV with PST, lambda_DU=2.0e-6 h-1\n\n");

    /* Step 3: Budget Allocation */
    iec61511_sil_target_t target;
    target.target_sil = IEC61511_SIL_3;
    target.demand_mode = IEC61511_DEMAND_LOW;
    target.total_pfd_required = 1.0e-4;
    target.sensor_budget        = 0.35;
    target.logic_solver_budget  = 0.15;
    target.final_element_budget = 0.50;

    double budget_s, budget_ls, budget_fe;
    iec61511_sil_allocate_budget(&target, &budget_s, &budget_ls, &budget_fe);

    printf("Step 3: PFD Budget Allocation\n");
    printf("  Sensor budget:       %.2e\n", budget_s);
    printf("  Logic solver budget: %.2e\n", budget_ls);
    printf("  Final element budget: %.2e\n\n", budget_fe);

    /* Step 4: Verify SIF */
    iec61511_verify_sif(&sif);

    printf("Step 4: SIF Verification Results\n");
    printf("---------------------------------------------------------\n");
    printf("  Sensor PFD:         %.3e\n", sif.pfd_sensor);
    printf("  Logic Solver PFD:   %.3e\n", sif.pfd_ls);
    printf("  Final Element PFD:  %.3e\n", sif.pfd_fe);
    printf("  TOTAL PFD_avg:      %.3e\n", sif.pfd_total);
    printf("\n");
    printf("  Achieved RRF:       %.0f\n", sif.rrf_achieved);
    printf("  SIL Target:         %d\n", (int)sif.target_sil);
    printf("  SIL Verified:       %s\n", sif.sil_verified ? "PASS" : "FAIL");
    printf("  Arch Constraints:   %s\n", sif.arch_ok ? "PASS" : "FAIL");
    printf("---------------------------------------------------------\n\n");

    /* Step 5: Architecture Comparison */
    printf("Step 5: Architecture Comparison\n");
    printf("  2oo3 sensors + 1oo2 ESDV: PFD = %.2e\n", sif.pfd_total);
    printf("  SIL 3 requires PFD < 1.0e-3\n");
    printf("  Margin: %.1fx below limit\n",
           1.0e-3 / (sif.pfd_total + 1e-30));

    printf("\n=========================================================\n");
    if (sif.sil_verified && sif.arch_ok) {
        printf("  SIF PSH-100: VERIFIED for SIL 3\n");
    } else {
        printf("  SIF PSH-100: NOT VERIFIED - redesign required\n");
    }
    printf("=========================================================\n");

    return 0;
}