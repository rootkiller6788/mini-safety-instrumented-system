/*
 * example_voting_analysis.c — Voting Architecture Comparison Example
 *
 * Compares PFD_avg and spurious trip rates for different voting
 * architectures (1oo1, 1oo2, 2oo2, 2oo3) with the same failure
 * rate parameters, demonstrating the safety vs. availability tradeoff.
 *
 * This is a canonical L6 problem: selecting the optimal voting
 * architecture for a given SIL target and availability requirement.
 */

#include "iec61508_voting.h"
#include "iec61508_pfd.h"
#include "iec61508_diagnostics.h"
#include <stdio.h>
#include <math.h>

int main(void)
{
    printf("==============================================================\n");
    printf("  Voting Architecture Comparison: Safety vs. Availability\n");
    printf("==============================================================\n\n");

    /* Common parameters */
    double lambda_du = 5.0e-7;   /* 500 FIT - typical field device */
    double lambda_dd = 2.5e-6;   /* 2500 FIT */
    double lambda_s  = 1.0e-6;   /* Safe failure rate */
    double ti        = 8760.0;   /* 1 year proof test interval */
    double mttr      = 8.0;      /* 8 hour MTTR */
    double beta_dual = 0.10;     /* Beta for dual channel */
    double beta_triple = 0.05;   /* Beta for triple channel */

    printf("Parameters:\n");
    printf("  Lambda_DU = %.1e h^-1\n", lambda_du);
    printf("  Lambda_DD = %.1e h^-1\n", lambda_dd);
    printf("  Lambda_S  = %.1e h^-1\n", lambda_s);
    printf("  TI        = %.0f h (%.0f years)\n", ti, ti/8760.0);
    printf("  MTTR      = %.0f h\n\n", mttr);

    printf("%-8s %-14s %-14s %-14s %-10s %-10s\n",
           "Arch", "PFD_avg", "RRF", "STR [yr^-1]", "SIL", "HFT");
    printf("──────────────────────────────────────────────────────────────────\n");

    /* 1oo1 */
    double pfd_1oo1 = pfd_calculate_1oo1(lambda_du, ti);
    double str_1oo1 = pfd_str_calculate(lambda_s, mttr, VOTE_1oo1) * 8760.0;
    printf("%-8s %-14.2e %-14.0f %-14.4f %-10d %-10d\n",
           "1oo1", pfd_1oo1, 1.0/pfd_1oo1, str_1oo1,
           sil_level_from_pfd(pfd_1oo1), 0);

    /* 1oo2 */
    double pfd_1oo2 = pfd_calculate_1oo2(lambda_du, ti, beta_dual);
    double str_1oo2 = pfd_str_calculate(lambda_s, mttr, VOTE_1oo2) * 8760.0;
    printf("%-8s %-14.2e %-14.0f %-14.4f %-10d %-10d\n",
           "1oo2", pfd_1oo2, 1.0/pfd_1oo2, str_1oo2,
           sil_level_from_pfd(pfd_1oo2), 1);

    /* 2oo2 */
    double pfd_2oo2 = pfd_calculate_2oo2(lambda_du, ti, beta_dual);
    double str_2oo2 = pfd_str_calculate(lambda_s, mttr, VOTE_2oo2) * 8760.0;
    printf("%-8s %-14.2e %-14.0f %-14.4f %-10d %-10d\n",
           "2oo2", pfd_2oo2, 1.0/pfd_2oo2, str_2oo2,
           sil_level_from_pfd(pfd_2oo2), 0);

    /* 2oo3 */
    double pfd_2oo3 = pfd_calculate_2oo3(lambda_du, ti, beta_triple);
    double str_2oo3 = pfd_str_calculate(lambda_s, mttr, VOTE_2oo3) * 8760.0;
    printf("%-8s %-14.2e %-14.0f %-14.4f %-10d %-10d\n",
           "2oo3", pfd_2oo3, 1.0/pfd_2oo3, str_2oo3,
           sil_level_from_pfd(pfd_2oo3), 1);

    /* 1oo3 */
    double pfd_1oo3 = pfd_calculate_1oo3(lambda_du, ti, beta_triple);
    double str_1oo3 = pfd_str_calculate(lambda_s, mttr, VOTE_1oo3) * 8760.0;
    printf("%-8s %-14.2e %-14.0f %-14.4f %-10d %-10d\n",
           "1oo3", pfd_1oo3, 1.0/pfd_1oo3, str_1oo3,
           sil_level_from_pfd(pfd_1oo3), 2);

    printf("\n");
    printf("Analysis:\n");
    printf("  1oo1: Simplex. No fault tolerance. Baseline.\n");
    printf("  1oo2: Best safety (lowest PFD). High spurious trip rate.\n");
    printf("        Best for SIL 2/3 where safety is paramount.\n");
    printf("  2oo2: Best availability (low STR). Highest PFD.\n");
    printf("        Suitable only where spurious trips are very costly.\n");
    printf("  2oo3: Balanced. Good PFD and moderate STR.\n");
    printf("        Standard for SIL 3 in process industry.\n");
    printf("  1oo3: Very high safety. Highest spurious trip rate.\n");
    printf("        Rarely used due to cost and availability impact.\n");

    /* Architectural constraints check */
    printf("\nArchitectural Constraints (IEC 61508-2):\n");
    printf("  Sensor SFF = %.1f%%\n",
           diag_compute_sff(lambda_s, lambda_s, lambda_dd, lambda_du) * 100.0);

    double sff = diag_compute_sff(lambda_s, lambda_s, lambda_dd, lambda_du);
    printf("  Type B, SFF=%.1f%%, SIL 2 requires HFT=", sff*100.0);
    printf("%d\n", diag_lookup_hft(SIL_2, ARCH_TYPE_B, sff));

    printf("  Type B, SFF=%.1f%%, SIL 3 requires HFT=", sff*100.0);
    printf("%d\n", diag_lookup_hft(SIL_3, ARCH_TYPE_B, sff));

    return 0;
}