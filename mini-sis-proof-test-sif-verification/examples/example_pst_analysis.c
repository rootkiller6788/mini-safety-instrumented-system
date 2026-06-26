/*
 * example_pst_analysis.c ? Partial Stroke Testing Analysis
 *
 * Demonstrates:
 *   1. PST configuration for emergency shutdown valves
 *   2. Diagnostic coverage calculation based on travel percentage
 *   3. Effective PFD reduction through PST
 *   4. Full proof test interval extension with PST
 *   5. Trend analysis for predictive maintenance
 *
 * Scenario: Offshore platform ESD valve
 *   - High-pressure gas line shutdown valve
 *   - Current full proof test interval: 1 year
 *   - Exploring monthly PST to extend interval to 2+ years
 */
#include <stdio.h>
#include <string.h>
#include "sis_pst_partial_stroke.h"
#include "sis_prooftest_core.h"

int main(void) {
    printf("\n=========================================================================\n");
    printf(" Partial Stroke Testing Analysis ? Offshore Platform ESD Valve\n");
    printf("=========================================================================\n\n");

    /* Step 1: PST Configuration */
    printf("--- Step 1: PST Configuration ---\n");
    sis_pst_config_t pst_cfg;
    pst_config_init(&pst_cfg, "ESDV-1001");
    pst_cfg.pst_travel_percent = 15.0;
    pst_cfg.pst_interval_h = 720.0;  /* Monthly PST */
    printf("  Valve tag: %s\n", pst_cfg.valve_tag);
    printf("  PST travel: %.0f%%\n", pst_cfg.pst_travel_percent);
    printf("  PST interval: %.0f hours (%.1f days)\n",
           pst_cfg.pst_interval_h, pst_cfg.pst_interval_h / 24.0);
    printf("  Config valid: %s\n", pst_validate_config(&pst_cfg) ? "YES" : "NO");

    /* Step 2: PST Diagnostic Coverage */
    printf("\n--- Step 2: Diagnostic Coverage vs Travel ---\n");
    double travels[] = {5.0, 10.0, 15.0, 20.0, 25.0, 30.0};
    const char *travel_labels[] = {"5%", "10%", "15%", "20%", "25%", "30%"};
    for (int i = 0; i < 6; i++) {
        double dc = pst_calc_diagnostic_coverage(travels[i], 3.0, 12.0);
        printf("  Travel %s: DC = %.1f%%\n", travel_labels[i], dc * 100.0);
    }
    double dc_achieved = pst_calc_diagnostic_coverage(15.0, 3.0, 12.0);
    printf("\n  Selected: 15%% travel, DC = %.1f%%\n", dc_achieved * 100.0);

    /* Step 3: Effective PFD Reduction */
    printf("\n--- Step 3: PFD Reduction with PST ---\n");
    double lambda_du = 5.0e-7;
    double ti_full = 8760.0;
    double beta = 0.10;

    double pfd_no_pst = prooftest_calc_pfd_1oo1(lambda_du, ti_full);
    double pfd_with_pst = pst_calc_effective_pfd(lambda_du, ti_full,
                                                   720.0, dc_achieved,
                                                   beta, VOTE_1OO1);

    printf("  PFD without PST:       %.2e\n", pfd_no_pst);
    printf("  PFD with monthly PST:  %.2e\n", pfd_with_pst);
    printf("  PFD reduction:         %.1f%%\n",
           (1.0 - pfd_with_pst / pfd_no_pst) * 100.0);

    /* Step 4: Full Test Interval Extension */
    printf("\n--- Step 4: Full Proof Test Interval Extension ---\n");
    double pfd_target = 2.0e-3;  /* SIL 2 target */
    double equiv_ti = pst_calc_equivalent_ti(pfd_target, lambda_du,
                                              dc_achieved, 720.0);
    printf("  PFD target (SIL 2):  %.1e\n", pfd_target);
    printf("  Base TI (no PST):    %.0f hours (%.1f years)\n",
           2.0 * pfd_target / lambda_du,
           (2.0 * pfd_target / lambda_du) / 8760.0);
    printf("  Extended TI (PST):   %.0f hours (%.1f years)\n",
           equiv_ti, equiv_ti / 8760.0);

    /* Step 5: Full PST Analysis */
    printf("\n--- Step 5: Complete PST Analysis ---\n");
    sis_pst_analysis_t analysis;
    pst_analyze(&analysis, lambda_du, ti_full, 720.0, dc_achieved, beta, VOTE_1OO1);
    printf("  Effective PFD without PST:  %.2e\n", analysis.effective_pfd_without_pst);
    printf("  Effective PFD with PST:     %.2e\n", analysis.effective_pfd_with_pst);
    printf("  PFD reduction:              %.1f%%\n", analysis.pfd_reduction_percent);
    printf("  PST detection probability:  %.1f%%\n",
           analysis.pst_detection_probability * 100.0);
    printf("  Mean time to detect failure: %.0f hours\n",
           analysis.mean_time_to_detect_h);
    printf("  Economically justified:     %s\n",
           analysis.pst_economically_justified ? "YES" : "NO");

    /* Step 6: PST Trend Monitoring */
    printf("\n--- Step 6: PST Trend Monitoring (Simulated) ---\n");
    sis_pst_trend_t trend;
    pst_trend_init(&trend);

    /* Simulate monthly PST data over 2 years */
    sis_pst_trend_point_t pt;
    for (int m = 0; m < 24; m++) {
        pt.timestamp_h = m * 720.0;
        pt.breakaway_pressure_bar = 3.0 + 0.01 * m;  /* Gradually increasing */
        pt.stroke_time_s = 2.5 + 0.005 * m;           /* Slowly increasing */
        pt.hysteresis_percent = 5.0;
        pt.anomaly_detected = (m > 20) ? 1 : 0;
        pst_trend_add_point(&trend, &pt);
    }

    pst_trend_analyze(&trend);
    printf("  Points collected: %d\n", trend.n_points);
    printf("  Breakaway pressure slope: %.2e bar/h\n", trend.breakaway_slope);
    printf("  Stroke time slope: %.2e s/h\n", trend.stroke_time_slope);
    printf("  Degradation detected: %s\n",
           trend.degradation_detected ? "YES ? maintenance recommended" : "NO");
    printf("  Estimated remaining life: %.0f hours\n",
           trend.remaining_life_estimate_h);

    /* Step 7: Cost-Benefit */
    printf("\n--- Step 7: Cost-Benefit Analysis ---\n");
    double annual_full_test_cost = 100000.0;
    double annual_pst_cost = 5000.0;
    double cost_per_failure = 100000000.0;  /* Offshore platform event */
    double demand_rate = 0.1;

    double net_benefit = pst_cost_benefit(annual_full_test_cost,
                                            annual_pst_cost,
                                            analysis.pfd_reduction_percent / 100.0
                                                * analysis.effective_pfd_without_pst,
                                            cost_per_failure,
                                            demand_rate);
    printf("  Annual full test cost: $%.0f\n", annual_full_test_cost);
    printf("  Annual PST cost: $%.0f\n", annual_pst_cost);
    printf("  Net benefit of PST: $%.0f\n", net_benefit);
    printf("  Recommendation: %s PST\n",
           net_benefit > 0.0 ? "ADOPT" : "REJECT");

    printf("\n=========================================================================\n");
    printf(" PST Analysis complete.\n");
    printf("=========================================================================\n\n");
    return 0;
}
