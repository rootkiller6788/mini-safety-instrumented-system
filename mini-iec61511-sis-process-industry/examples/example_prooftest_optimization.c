/*
 * example_prooftest_optimization.c — Proof Test Optimization
 * Reference: IEC 61511-1:2016 Annex B
 *
 * Demonstrates optimization of proof test interval and partial stroke
 * testing for final element ESDV valves.
 *
 * Trade-off:
 *   Shorter TI → lower PFD_avg (safer) but higher lifecycle cost
 *   Longer TI → higher PFD_avg (less safe) but lower cost
 *   PST can reduce PFD without full shutdown
 */

#include <stdio.h>
#include <math.h>
#include "iec61511_sif.h"
#include "iec61511_pfdavg.h"

int main(void)
{
    printf("=========================================================\n");
    printf("  Proof Test Optimization for ESDV Valves\n");
    printf("=========================================================\n\n");

    iec61511_final_element_subsystem_t fe;
    iec61511_sif_set_fe_defaults(&fe, "1oo1");
    fe.lambda_du_per_element = 3.0e-6;
    fe.lambda_dd_per_element = 1.5e-6;
    fe.proof_test_coverage   = 0.90;
    fe.pst_coverage          = 0.60;
    fe.pst_interval          = 720;

    printf("FE: 1oo1 ESDV, lambda_DU=3.0e-6 h-1\n");
    printf("PTC=90%%, PST coverage=60%%\n\n");

    /* Evaluate PFD at different TI values */
    int tis[] = {2190, 4380, 6570, 8760, 17520, 35040};
    int n_tis = sizeof(tis) / sizeof(tis[0]);

    printf("  TI[h]    TI[mo]   PFD_no_PST     PFD_with_PST    SIL\n");
    printf("  ------   ------   ----------     ------------    ---\n");

    for (int i = 0; i < n_tis; i++) {
        fe.proof_test_interval = tis[i];

        fe.partial_stroke_testing = 0;
        iec61511_pfd_result_t res_no_pst;
        iec61511_pfd_fe_subsystem(&fe, &res_no_pst);

        fe.partial_stroke_testing = 1;
        iec61511_pfd_result_t res_pst;
        iec61511_pfd_fe_subsystem(&fe, &res_pst);

        iec61511_sil_level_t sil_no = iec61511_sil_from_pfd(res_no_pst.pfd_total);
        iec61511_sil_level_t sil_ps = iec61511_sil_from_pfd(res_pst.pfd_total);

        printf("  %6d   %4d     %.2e        %.2e          SIL%d / SIL%d\n",
               tis[i], tis[i] / 730,
               res_no_pst.pfd_total, res_pst.pfd_total,
               (int)sil_no, (int)sil_ps);
    }

    /* Cost analysis */
    printf("\n  Cost Analysis (10-year lifecycle):\n");
    printf("  Strategy             TI      Tests   PSTs   Cost\n");
    printf("  --------             --      -----   ----   ----\n");

    double cost_test = 50000.0;
    double cost_pst  = 2000.0;
    int combos[4][2] = {{8760, 0}, {8760, 720}, {17520, 720}, {35040, 720}};

    for (int i = 0; i < 4; i++) {
        int ti      = combos[i][0];
        int pst_int = combos[i][1];
        fe.proof_test_interval = ti;
        fe.pst_interval        = pst_int;
        fe.partial_stroke_testing = (pst_int > 0);

        iec61511_pfd_result_t res;
        iec61511_pfd_fe_subsystem(&fe, &res);

        int n_tests = 87600 / ti;
        int n_psts  = (pst_int > 0) ? 87600 / pst_int : 0;
        double total_cost = n_tests * cost_test + n_psts * cost_pst;
        iec61511_sil_level_t sil = iec61511_sil_from_pfd(res.pfd_total);

        printf("  %-20s %4dh %4dh  %3d   %3d  $%.0f  PFD=%.2e SIL%d\n",
               (pst_int > 0) ? "Annual+PST" : "Annual only",
               ti, pst_int, n_tests, n_psts, total_cost,
               res.pfd_total, (int)sil);
    }

    printf("\n=========================================================\n");
    printf("  Recommendation: 1-year TI + monthly PST for optimal\n");
    printf("  balance of safety integrity and lifecycle cost.\n");
    printf("=========================================================\n");

    return 0;
}