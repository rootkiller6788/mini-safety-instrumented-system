/*
 * example_sil_verification.c — End-to-End SIL Verification Example
 *
 * Demonstrates a complete SIL verification workflow for a process industry
 * SIF: high-pressure separator overpressure protection (SIL 2 target).
 *
 * This is a canonical L6 problem: given sensor, logic solver, and final
 * element specifications, verify that the SIF achieves SIL 2.
 */

#include "iec61508_sil.h"
#include "iec61508_sif.h"
#include "iec61508_voting.h"
#include "iec61508_pfd.h"
#include "iec61508_diagnostics.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

int main(void)
{
    printf("==============================================================\n");
    printf("  SIL Verification Example: HP Separator Overpressure SIF\n");
    printf("  Target: SIL 2  |  Demand Mode: Low (1/year)\n");
    printf("==============================================================\n\n");

    /* ── System Definition ──────────────────────────────────────────────── */
    iec61508_sif_t sif;
    sif_init(&sif);

    strncpy(sif.tag, "SIF-PSHH-101", sizeof(sif.tag) - 1);
    strncpy(sif.description, "HP Separator Overpressure Protection",
            sizeof(sif.description) - 1);
    sif.target_sil  = SIL_2;
    sif.demand_mode = DEMAND_MODE_LOW;
    sif.demand_rate = 1.0;  /* 1 demand per year */

    /* ── Sensor Subsystem: 1oo2 Pressure Transmitters ──────────────────── */
    printf("--- Sensor Subsystem ---\n");
    sif.sensor.type      = SUBSYS_SENSOR;
    sif.sensor.arch_type = ARCH_TYPE_B;  /* Smart transmitters */
    sif.sensor.mttr      = 8.0;
    sif.sensor.proof_test_interval = 8760.0;  /* 1 year */

    /* Failure rates (typical for smart pressure transmitter) */
    sif.sensor.lambda_du = 5.0e-7;  /* 500 FIT */
    sif.sensor.lambda_dd = 2.5e-6;  /* 2500 FIT */
    sif.sensor.lambda_su = 1.0e-6;
    sif.sensor.lambda_sd = 1.0e-6;
    sif.sensor.beta      = 0.05;    /* 5% CCF for diverse sensors */

    /* Compute SFF and DC */
    sif.sensor.sff = sif_calculate_sff(&sif.sensor);
    sif.sensor.dc  = sif_calculate_dc(&sif.sensor);

    printf("  Lambda_DU  = %.2e h^-1\n", sif.sensor.lambda_du);
    printf("  Lambda_DD  = %.2e h^-1\n", sif.sensor.lambda_dd);
    printf("  DC         = %.1f%%\n", sif.sensor.dc * 100.0);
    printf("  SFF        = %.1f%%\n", sif.sensor.sff * 100.0);

    /* PFD_avg for 1oo2 sensors */
    iec61508_pfd_input_t pfd_in;
    pfd_input_init(&pfd_in);
    pfd_in.lambda_du = sif.sensor.lambda_du;
    pfd_in.beta      = sif.sensor.beta;
    pfd_in.proof_test_interval = sif.sensor.proof_test_interval;
    pfd_in.voting    = VOTE_1oo2;

    iec61508_pfd_output_t pfd_out;
    pfd_calculate(&pfd_in, &pfd_out);
    sif.sensor.pfd_avg = pfd_out.pfd_avg;

    printf("  PFD_avg    = %.2e\n", sif.sensor.pfd_avg);
    printf("  RRF        = %.0f\n\n", pfd_out.rrf);

    /* ── Logic Solver: 1oo1 Safety PLC ─────────────────────────────────── */
    printf("--- Logic Solver Subsystem ---\n");
    sif.logic_solver.type      = SUBSYS_LOGIC_SOLVER;
    sif.logic_solver.arch_type = ARCH_TYPE_B;
    sif.logic_solver.mttr      = 8.0;
    sif.logic_solver.proof_test_interval = 8760.0;

    /* Failure rates for SIL 3 capable safety PLC */
    sif.logic_solver.lambda_du = 5.0e-8;   /* 50 FIT - very reliable */
    sif.logic_solver.lambda_dd = 1.0e-6;
    sif.logic_solver.lambda_su = 5.0e-7;
    sif.logic_solver.lambda_sd = 5.0e-7;
    sif.logic_solver.beta      = 0.0;  /* Single channel */

    sif.logic_solver.sff = sif_calculate_sff(&sif.logic_solver);
    sif.logic_solver.dc  = sif_calculate_dc(&sif.logic_solver);

    printf("  Lambda_DU  = %.2e h^-1\n", sif.logic_solver.lambda_du);
    printf("  DC         = %.1f%%\n", sif.logic_solver.dc * 100.0);
    printf("  SFF        = %.1f%%\n", sif.logic_solver.sff * 100.0);

    /* PFD_avg for 1oo1 logic solver */
    pfd_in.lambda_du = sif.logic_solver.lambda_du;
    pfd_in.beta      = 0.0;
    pfd_in.voting    = VOTE_1oo1;
    pfd_calculate(&pfd_in, &pfd_out);
    sif.logic_solver.pfd_avg = pfd_out.pfd_avg;

    printf("  PFD_avg    = %.2e\n", sif.logic_solver.pfd_avg);
    printf("  RRF        = %.0f\n\n", pfd_out.rrf);

    /* ── Final Element: 1oo2 Shutdown Valves ────────────────────────────── */
    printf("--- Final Element Subsystem ---\n");
    sif.final_element.type      = SUBSYS_FINAL_ELEMENT;
    sif.final_element.arch_type = ARCH_TYPE_A;  /* Valves, well-known modes */
    sif.final_element.mttr      = 12.0;
    sif.final_element.proof_test_interval = 8760.0;

    /* Failure rates for ball valve with actuator */
    sif.final_element.lambda_du = 1.0e-6;  /* 1000 FIT */
    sif.final_element.lambda_dd = 5.0e-7;
    sif.final_element.lambda_su = 5.0e-7;
    sif.final_element.lambda_sd = 5.0e-7;
    sif.final_element.beta      = 0.10;  /* 10% CCF for valves */

    sif.final_element.sff = sif_calculate_sff(&sif.final_element);
    sif.final_element.dc  = sif_calculate_dc(&sif.final_element);

    printf("  Lambda_DU  = %.2e h^-1\n", sif.final_element.lambda_du);
    printf("  DC         = %.1f%%\n", sif.final_element.dc * 100.0);
    printf("  SFF        = %.1f%%\n", sif.final_element.sff * 100.0);

    /* PFD_avg for 1oo2 final elements */
    pfd_in.lambda_du = sif.final_element.lambda_du;
    pfd_in.beta      = sif.final_element.beta;
    pfd_in.voting    = VOTE_1oo2;
    pfd_calculate(&pfd_in, &pfd_out);
    sif.final_element.pfd_avg = pfd_out.pfd_avg;

    printf("  PFD_avg    = %.2e\n", sif.final_element.pfd_avg);
    printf("  RRF        = %.0f\n\n", pfd_out.rrf);

    /* ── Total SIF PFD_avg ──────────────────────────────────────────────── */
    sif.total_pfd_avg = sif.sensor.pfd_avg
                      + sif.logic_solver.pfd_avg
                      + sif.final_element.pfd_avg;

    double total_rrf = 1.0 / sif.total_pfd_avg;

    printf("==============================================================\n");
    printf("  SIF VERIFICATION RESULTS\n");
    printf("==============================================================\n");
    printf("  Sensor PFD_avg:      %.2e  (%.1f%%)\n",
           sif.sensor.pfd_avg,
           sif.sensor.pfd_avg / sif.total_pfd_avg * 100.0);
    printf("  Logic Solver PFD_avg: %.2e  (%.1f%%)\n",
           sif.logic_solver.pfd_avg,
           sif.logic_solver.pfd_avg / sif.total_pfd_avg * 100.0);
    printf("  Final Element PFD_avg: %.2e  (%.1f%%)\n",
           sif.final_element.pfd_avg,
           sif.final_element.pfd_avg / sif.total_pfd_avg * 100.0);
    printf("  ─────────────────────────────────────────\n");
    printf("  Total PFD_avg:       %.2e\n", sif.total_pfd_avg);
    printf("  Total RRF:           %.0f\n", total_rrf);
    printf("\n");

    /* SIL verification */
    iec61508_sil_level_t achieved_sil = sil_level_from_pfd(sif.total_pfd_avg);
    printf("  Target SIL:          %d\n", sif.target_sil);
    printf("  Achieved SIL:        %d\n", achieved_sil);

    int pfd_ok = sil_validate_pfd(sif.target_sil, sif.total_pfd_avg);
    printf("  PFD compliant:       %s\n", pfd_ok ? "YES ✓" : "NO ✗");

    int arch_ok = sif_validate_arch_constraints(&sif);
    printf("  Arch constraints:    %s\n", arch_ok ? "YES ✓" : "NO ✗");

    printf("\n");
    if (pfd_ok && arch_ok && achieved_sil >= sif.target_sil) {
        printf("  RESULT: SIF MEETS SIL %d REQUIREMENT ✓\n", sif.target_sil);
    } else {
        printf("  RESULT: SIF DOES NOT MEET SIL %d REQUIREMENT ✗\n", sif.target_sil);
    }

    return 0;
}