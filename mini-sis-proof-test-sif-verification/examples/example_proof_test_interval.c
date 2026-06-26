/*
 * example_proof_test_interval.c ? Proof Test Interval Determination
 *
 * Demonstrates:
 *   1. Computing PFD_avg for different architectures
 *   2. Finding required proof test interval for target SIL
 *   3. Economic optimization of proof test interval
 *   4. Staggered testing configuration
 *
 * Scenario: Refinery Hydrocracker High Pressure Protection SIF
 *   - Target SIL 2 (RRF 100-1000)
 *   - Sensor: pressure transmitter, lambda_du = 2e-7
 *   - Logic: safety PLC, lambda_du = 5e-8
 *   - Final element: ESD valve, lambda_du = 5e-7
 *   - Beta factor: 10%
 *   - Demand rate: 1 per year
 */
#include <stdio.h>
#include <math.h>
#include "sis_prooftest_core.h"
#include "sis_prooftest_optimize.h"

int main(void) {
    printf("\n========================================================\n");
    printf(" Proof Test Interval Determination ? Hydrocracker HIPPS\n");
    printf("========================================================\n\n");

    /* Architecture comparison */
    double lambda = 5.0e-7;  /* Typical final element DU rate */
    double ti = 8760.0;      /* 1 year */
    double beta = 0.10;

    printf("--- PFD_avg for Various Architectures (lambda_du=%.1e, TI=%d years) ---\n\n",
           lambda, (int)(ti/8760));

    printf("  1oo1 : %.2e  (RRF = %.0f)\n",
           prooftest_calc_pfd_1oo1(lambda, ti),
           prooftest_pfd_to_rrf(prooftest_calc_pfd_1oo1(lambda, ti)));
    printf("  1oo2 : %.2e  (RRF = %.0f)\n",
           prooftest_calc_pfd_1oo2(lambda, ti, beta),
           prooftest_pfd_to_rrf(prooftest_calc_pfd_1oo2(lambda, ti, beta)));
    printf("  2oo3 : %.2e  (RRF = %.0f)\n",
           prooftest_calc_pfd_2oo3(lambda, ti, beta),
           prooftest_pfd_to_rrf(prooftest_calc_pfd_2oo3(lambda, ti, beta)));
    printf("  1oo3 : %.2e  (RRF = %.0f)\n",
           prooftest_calc_pfd_1oo3(lambda, ti, beta),
           prooftest_pfd_to_rrf(prooftest_calc_pfd_1oo3(lambda, ti, beta)));
    printf("  2oo2 : %.2e  (RRF = %.0f)\n",
           prooftest_calc_pfd_2oo2(lambda, ti, beta),
           prooftest_pfd_to_rrf(prooftest_calc_pfd_2oo2(lambda, ti, beta)));

    printf("\n--- Required Proof Test Intervals for SIL Targets ---\n\n");
    double sil4_pfd = 5.0e-5;
    double sil3_pfd = 5.0e-4;
    double sil2_pfd = 5.0e-3;
    /* SIL 1 PFD reserved for future example expansion */
    (void)(5.0e-2);

    printf("  SIL 4 (PFD=%.1e): TI = %.0f hrs = %.1f months\n",
           sil4_pfd,
           prooftest_interval_from_pfd(lambda, sil4_pfd, VOTE_1OO1, 0.0),
           prooftest_interval_from_pfd(lambda, sil4_pfd, VOTE_1OO1, 0.0) / 730.0);
    printf("  SIL 3 (PFD=%.1e): TI = %.0f hrs = %.1f months\n",
           sil3_pfd,
           prooftest_interval_from_pfd(lambda, sil3_pfd, VOTE_1OO1, 0.0),
           prooftest_interval_from_pfd(lambda, sil3_pfd, VOTE_1OO1, 0.0) / 730.0);
    printf("  SIL 2 (PFD=%.1e): TI = %.0f hrs = %.1f months\n",
           sil2_pfd,
           prooftest_interval_from_pfd(lambda, sil2_pfd, VOTE_1OO1, 0.0),
           prooftest_interval_from_pfd(lambda, sil2_pfd, VOTE_1OO1, 0.0) / 730.0);

    printf("\n--- Economic Optimization of Proof Test Interval ---\n\n");
    sis_pt_cost_model_t cost;
    pt_cost_model_init(&cost);
    cost.cost_per_test_usd = 8000.0;
    cost.downtime_cost_per_hour = 15000.0;
    cost.test_duration_h = 6.0;
    cost.cost_per_dangerous_failure = 50000000.0;

    sis_pt_optimize_result_t opt;
    pt_optimize_economic(&cost, lambda, 1.0, VOTE_1OO1, 0.0, SIL_2, &opt);

    printf("  Cost per test event: $%.0f\n", cost.cost_per_test_usd + cost.downtime_cost_per_hour * cost.test_duration_h);
    printf("  Optimal TI: %.0f hours (%.1f months)\n", opt.optimal_ti_h, opt.optimal_ti_h / 730.0);
    printf("  PFD at optimum: %.2e\n", opt.pfd_at_optimal);
    printf("  Annual test cost: $%.0f\n", opt.annual_cost_usd);
    printf("  Annual risk cost: $%.0f\n", opt.annual_risk_usd);

    printf("\n--- Staggered Testing (2oo3, 3 channels) ---\n\n");
    printf("  Base TI: %.0f hours\n", ti);
    printf("  Channel 0 offset: %.0f hours\n", prooftest_calc_stagger_offset(ti, 3, 0));
    printf("  Channel 1 offset: %.0f hours\n", prooftest_calc_stagger_offset(ti, 3, 1));
    printf("  Channel 2 offset: %.0f hours\n", prooftest_calc_stagger_offset(ti, 3, 2));

    printf("\n========================================================\n");
    printf(" Analysis complete.\n");
    printf("========================================================\n\n");
    return 0;
}
