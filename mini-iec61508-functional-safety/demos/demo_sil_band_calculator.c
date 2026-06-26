/*
 * demo_sil_band_calculator.c ¡ª SIL Band Visualization and Interactive Analysis
 *
 * Interactive demonstration of IEC 61508 SIL verification. Takes user-defined
 * SIF parameters and produces a visual SIL band chart showing PFD_avg position
 * relative to IEC 61508-1 Table 2 boundaries.
 *
 * Demonstrates end-to-end SIL verification workflow:
 *   1. Configure a SIF with failure rates and voting architecture
 *   2. Compute PFD_avg for each subsystem
 *   3. Aggregate to total SIF PFD_avg
 *   4. Display SIL band position and compliance status
 *   5. Show architectural constraint verification
 */

#include "iec61508_sil.h"
#include "iec61508_sif.h"
#include "iec61508_voting.h"
#include "iec61508_pfd.h"
#include "iec61508_diagnostics.h"
#include <stdio.h>
#include <math.h>
#include <string.h>

static void print_pfd_bar(double pfd_avg, const char *label)
{
    int width = 60;
    double log_pfd = (pfd_avg > 0.0) ? -log10(pfd_avg) : 10.0;
    int pos = (int)(log_pfd * 12.0);
    if (pos < 0) pos = 0;
    if (pos > width) pos = width;

    int sil1 = 12, sil2 = 24, sil3 = 36, sil4 = 48;

    printf("  %-25s |", label);
    for (int i = 0; i <= width; i++) {
        if (i == pos)      printf("#");
        else if (i == sil1 || i == sil2 || i == sil3 || i == sil4) printf("|");
        else               printf(".");
    }
    printf("|  PFD=%.1e", pfd_avg);

    iec61508_sil_level_t sil = sil_level_from_pfd(pfd_avg);
    printf("  -> SIL %d
", (int)sil);
}

static void print_sil_header(void)
{
    printf("
  %-25s  SIL1[1e-1..1e-2]  SIL2[1e-2..1e-3]  SIL3[1e-3..1e-4]  SIL4[<1e-4]
", "");
    printf("  %-25s ", "");
    printf(" |");
    for (int i = 0; i <= 60; i++) {
        if (i == 12 || i == 24 || i == 36 || i == 48) printf("|");
        else printf(".");
    }
    printf("|
");
}

static void print_arch_comparison(void)
{
    printf("
  === Voting Architecture Trade-off: PFD_avg vs Spurious Trip Rate ===
");
    printf("  %-6s | %-12s | %-12s | %-12s | %-14s
",
           "Arch", "PFD_avg", "RRF", "STR [1/yr]", "Achievable SIL");
    printf("  ------+--------------+--------------+--------------+----------------
");

    double lam = 5.0e-7, ti = 8760.0;
    iec61508_voting_arch_t arr[] = {VOTE_1oo1, VOTE_1oo2, VOTE_2oo2, VOTE_2oo3, VOTE_1oo3, VOTE_2oo4};
    const char *names[] = {"1oo1","1oo2","2oo2","2oo3","1oo3","2oo4"};
    double betas[] = {0.0, 0.10, 0.10, 0.05, 0.05, 0.02};

    for (int i = 0; i < 6; i++) {
        iec61508_pfd_input_t in;
        iec61508_pfd_output_t out;
        pfd_input_init(&in);
        in.lambda_du = lam;
        in.proof_test_interval = ti;
        in.beta = betas[i];
        in.voting = arr[i];

        if (pfd_calculate(&in, &out) == 0) {
            iec61508_sil_level_t sil = sil_level_from_pfd(out.pfd_avg);
            printf("  %-6s | %-12.2e | %-12.0f | %-12.4f | SIL %-9d
",
                   names[i], out.pfd_avg, out.rrf, out.str * 8760.0, (int)sil);
        }
    }
}

int main(void)
{
    printf("
");
    printf("  ================================================================
");
    printf("    IEC 61508 Functional Safety -- SIL Band Calculator Demo
");
    printf("    Reference: IEC 61508-1:2010 Table 2
");
    printf("  ================================================================
");

    printf("
  --- 1. SIL Band Visualization ---
");
    print_sil_header();
    print_pfd_bar(5.0e-2, "SIF-101: Separator Hi-Hi");
    print_pfd_bar(5.0e-3, "SIF-102: Reactor Over-temp");
    print_pfd_bar(5.0e-4, "SIF-103: Furnace Flameout");
    print_pfd_bar(5.0e-5, "SIF-104: Critical Quench");
    print_pfd_bar(1.5e-1, "SIF-105: Utility (No SIL)");

    print_arch_comparison();

    printf("
  --- 2. End-to-End SIL 2 Verification: HP Separator ---
");

    iec61508_sif_t sif;
    sif_init(&sif);
    strncpy(sif.tag, "SIF-201", sizeof(sif.tag) - 1);
    sif.target_sil = SIL_2;
    sif.demand_mode = DEMAND_MODE_LOW;

    sif.sensor.lambda_du = 5.0e-7;
    sif.sensor.beta = 0.10;
    sif.sensor.arch_type = ARCH_TYPE_A;
    sif.sensor.sff = 0.85;

    sif.logic_solver.lambda_du = 5.0e-8;
    sif.logic_solver.arch_type = ARCH_TYPE_A;
    sif.logic_solver.sff = 0.99;
    sif.logic_solver.beta = 0.0;

    sif.final_element.lambda_du = 1.0e-6;
    sif.final_element.beta = 0.10;
    sif.final_element.arch_type = ARCH_TYPE_A;
    sif.final_element.sff = 0.75;

    iec61508_pfd_input_t pfd_in;
    iec61508_pfd_output_t pfd_out;

    pfd_input_init(&pfd_in);
    pfd_in.lambda_du = sif.sensor.lambda_du;
    pfd_in.beta = sif.sensor.beta;
    pfd_in.voting = VOTE_1oo2;
    pfd_calculate(&pfd_in, &pfd_out);
    sif.sensor.pfd_avg = pfd_out.pfd_avg;

    pfd_in.lambda_du = sif.logic_solver.lambda_du;
    pfd_in.beta = 0.0;
    pfd_in.voting = VOTE_1oo1;
    pfd_calculate(&pfd_in, &pfd_out);
    sif.logic_solver.pfd_avg = pfd_out.pfd_avg;

    pfd_in.lambda_du = sif.final_element.lambda_du;
    pfd_in.beta = sif.final_element.beta;
    pfd_in.voting = VOTE_1oo2;
    pfd_calculate(&pfd_in, &pfd_out);
    sif.final_element.pfd_avg = pfd_out.pfd_avg;

    sif.total_pfd_avg = sif.sensor.pfd_avg + sif.logic_solver.pfd_avg +
                        sif.final_element.pfd_avg;

    printf("  SIF: %s
", sif.tag);
    printf("  Target SIL: %d
", (int)sif.target_sil);
    printf("  Sensor (1oo2):       PFD = %.2e
", sif.sensor.pfd_avg);
    printf("  Logic Solver (1oo1): PFD = %.2e
", sif.logic_solver.pfd_avg);
    printf("  Final Element (1oo2): PFD = %.2e
", sif.final_element.pfd_avg);
    printf("  Total PFD_avg:       %.2e
", sif.total_pfd_avg);

    iec61508_sil_level_t achieved = sil_level_from_pfd(sif.total_pfd_avg);
    printf("  Achieved SIL:        %d
", (int)achieved);
    printf("  SIL 2 Compliant?     %s
",
           sil_validate_pfd(SIL_2, sif.total_pfd_avg) ? "YES" : "NO");

    printf("
  --- 3. Architectural Constraints Verification ---
");
    int v = diag_validate_coverage(SIL_2, ARCH_TYPE_A, 1, sif.sensor.sff);
    printf("  Sensor HFT=1, SFF=%.0f%%: %s
", sif.sensor.sff * 100.0,
           v ? "PASS (SIL 2 achievable)" : "FAIL");
    v = diag_validate_coverage(SIL_2, ARCH_TYPE_A, 0, sif.logic_solver.sff);
    printf("  Logic Solver HFT=0, SFF=%.0f%%: %s
", sif.logic_solver.sff * 100.0,
           v ? "PASS (SIL 2 achievable)" : "FAIL");
    v = diag_validate_coverage(SIL_2, ARCH_TYPE_A, 1, sif.final_element.sff);
    printf("  Final Element HFT=1, SFF=%.0f%%: %s
", sif.final_element.sff * 100.0,
           v ? "PASS (SIL 2 achievable)" : "FAIL");

    printf("
  --- Demo Complete ---

");
    return 0;
}
