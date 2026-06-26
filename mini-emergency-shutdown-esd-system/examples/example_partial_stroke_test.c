/**
 * @file examples/example_partial_stroke_test.c
 * @brief Canonical Problem L6 — Partial Stroke Test Analysis & SIL Verification
 *
 * Demonstrates the complete PST workflow:
 *   1. Configure PST parameters for an ESD valve
 *   2. Execute PST and evaluate results
 *   3. Estimate PST coverage (PTC) for different valve types
 *   4. Compute effective PFDavg with imperfect proof tests
 *   5. Verify SIL target is maintained
 *
 * Also demonstrates:
 *   - SIL verification with diagnostic coverage (L5)
 *   - Bayesian fault probability update after PST (L8)
 *   - Remaining useful life estimation from PST trends (L8)
 *
 * Reference: ISA-TR96.05.01 — Partial Stroke Testing
 *            IEC 61508-6 Annex B — PFDavg with PTC
 *            ISA-TR84.00.02 — SIL Verification
 */

#include "esd_core.h"
#include "esd_voting.h"
#include "esd_diagnostics.h"
#include <stdio.h>
#include <math.h>
#include <string.h>

int main(void) {
    printf("=== Partial Stroke Test Analysis & SIL Verification ===\n\n");

    /* ---- Setup: ESD Valve for PST ---- */
    esd_final_element_t esdv;
    memset(&esdv, 0, sizeof(esdv));
    esdv.tag_id = 1;
    snprintf(esdv.tag_name, sizeof(esdv.tag_name), "ESDV-3001");
    esdv.type = ESD_ELEMENT_ESDV;
    esdv.stroke_time_s = 10.0;
    esdv.lambda_du = 1e-7;   /* 1 dangerous undetected failure per 1,141 years */
    esdv.lambda_dd = 5e-8;
    esdv.lambda_s = 2e-8;
    esdv.beta_factor = 0.05;
    esdv.energized = true;

    printf("ESD Valve: %s\n", esdv.tag_name);
    printf("  Full stroke time: %.1f s\n", esdv.stroke_time_s);
    printf("  lambda_du: %.1e /hr\n", esdv.lambda_du);
    printf("  lambda_dd: %.1e /hr\n", esdv.lambda_dd);
    printf("  lambda_s:  %.1e /hr\n\n", esdv.lambda_s);

    /* ---- PST Configuration ---- */
    esd_pst_config_t pst_config = {
        .stroke_pct = 0.15,              /* 15% partial stroke */
        .breakout_time_ms = 500.0,       /* 500ms max breakout */
        .stroke_time_ms = 1500.0,        /* 1.5s max to complete 15% stroke */
        .return_time_ms = 1200.0,        /* 1.2s max return */
        .min_breakout_pressure_bar = 3.0, /* 3 bar instrument air */
        .pst_interval_hours = 2160.0,    /* Every 3 months (90 days) */
        .ptc = 0.70                      /* 70% PT coverage for ball valve */
    };

    printf("PST Configuration:\n");
    printf("  Stroke: %.0f%%\n", pst_config.stroke_pct * 100.0);
    printf("  Interval: %.0f hours (%.0f days)\n",
           pst_config.pst_interval_hours, pst_config.pst_interval_hours / 24.0);
    printf("  Breakout limit: %.0f ms\n", pst_config.breakout_time_ms);
    printf("  Stroke limit: %.0f ms\n", pst_config.stroke_time_ms);
    printf("  Return limit: %.0f ms\n\n", pst_config.return_time_ms);

    /* ---- Execute PST ---- */
    printf("--- PST Execution ---\n");
    esd_diagnostic_result_t result;

    bool pst_ok = esd_pst_execute(&esdv, &pst_config, &result);
    printf("  PST Result: %s\n", pst_ok ? "PASSED" : "FAILED");
    printf("  Measured: %.1f ms (limit: %.1f ms)\n",
           result.measured_value, result.expected_value);
    printf("  Notes: %s\n\n", result.notes);

    /* ---- PST Coverage Estimation by Valve Type ---- */
    printf("--- PST Coverage by Valve Type (at 15%% stroke) ---\n");
    {
        esd_final_element_type_t types[] = {
            ESD_ELEMENT_ESDV, ESD_ELEMENT_BDV, ESD_ELEMENT_SDV,
            ESD_ELEMENT_MOTOR_STOP, ESD_ELEMENT_CIRCUIT_BREAKER,
            ESD_ELEMENT_DELUGE_VALVE, ESD_ELEMENT_HIPPS_VALVE,
            ESD_ELEMENT_VENT_VALVE
        };
        const char *type_names[] = {
            "ESDV (Ball/Gate)", "BDV (Blowdown)", "SDV (Shutdown)",
            "Motor Stop", "Circuit Breaker", "Deluge Valve",
            "HIPPS Valve", "Vent Valve"
        };
        uint32_t nt = sizeof(types) / sizeof(types[0]);
        uint32_t i;
        for (i = 0; i < nt; i++) {
            double ptc = esd_pst_coverage_estimate(types[i], 0.15);
            printf("  %-20s: PTC = %.1f%%\n", type_names[i], ptc * 100.0);
        }
    }
    printf("  (PTC = Proof Test Coverage — fraction of DU failures detectable by PST)\n\n");

    /* ---- Effective PFDavg with Imperfect Proof Tests ---- */
    printf("--- Effective PFDavg with Imperfect Tests ---\n");

    double pfd_perfect = esd_pfdavg_1oo1(1e-7, 8760.0);
    double pfd_with_ptc = esd_pfdavg_with_ptc(1e-7, 8760.0, 0.90, 87600.0);

    printf("  PFDavg (perfect proof test): %.2e\n", pfd_perfect);
    printf("  PFDavg (90%% PTC, 10yr turnaround): %.2e\n", pfd_with_ptc);
    printf("  Degradation factor: %.1fx\n", pfd_with_ptc / pfd_perfect);
    printf("  (PTC < 100%% means some failures persist until turnaround)\n\n");

    /* ---- SIL Verification with PTC ---- */
    printf("--- SIL Verification ---\n");

    esd_pfdavg_params_t params = {
        .lambda_du = 1e-7,
        .lambda_dd = 5e-8,
        .lambda_s = 2e-8,
        .ti_hours = 8760.0,
        .beta = 0.05,
        .beta_d = 0.02,
        .mttr_hours = 8.0,
        .dc = 0.90,
        .architecture = ESD_VOTING_1oo1
    };

    esd_sil_verification_t verif;
    esd_sil_verify(&params, ESD_SIL_2, ESD_DEVICE_TYPE_A, &verif);

    printf("  Architecture: 1oo1\n");
    printf("  PFDavg: %.2e\n", verif.pfdavg);
    printf("  RRF: %.0f\n", verif.rrf);
    printf("  Achieved SIL: %d\n", (int)verif.achieved_sil);
    printf("  Target SIL 2: PFDavg %s\n", verif.pfdavg_ok ? "OK" : "FAIL");
    printf("  Arch constraint: %s\n", verif.arch_constraint_ok ? "OK" : "FAIL");
    printf("  SFF: %.1f%%\n", verif.sff * 100.0);
    printf("  STR: %.2e trips/hr (MTTFspurious: %.0f years)\n",
           verif.str, verif.mttf_spurious / 8760.0);

    /* ---- Bayesian Update after PST ---- */
    printf("\n--- Bayesian Fault Probability Update ---\n");

    double prior_fault = 0.001;  /* 0.1% prior belief of fault */
    double sensitivity = 0.90;   /* PST is 90% sensitive */
    double specificity = 0.95;   /* PST is 95% specific */

    printf("  Prior P(fault): %.3f%%\n", prior_fault * 100.0);
    printf("  PST sensitivity: %.0f%%\n", sensitivity * 100.0);
    printf("  PST specificity: %.0f%%\n", specificity * 100.0);

    double posterior_fault = esd_bayesian_fault_update(
        prior_fault, sensitivity, specificity);
    printf("  Posterior P(fault | PST+): %.3f%%\n",
           posterior_fault * 100.0);

    /* After 3 consecutive passed tests */
    double p = prior_fault;
    int k;
    for (k = 0; k < 3; k++) {
        p = esd_bayesian_fault_update(p, sensitivity, specificity);
    }
    printf("  After 3 consecutive passed PSTs: P(fault) = %.6f%%\n",
           p * 100.0);

    /* ---- Remaining Useful Life ---- */
    printf("\n--- Remaining Useful Life Estimation ---\n");

    /* Simulated PST breakout time trend (increasing = degrading) */
    double breakout_times[] = {200.0, 210.0, 225.0, 245.0, 270.0};
    double test_numbers[] = {1.0, 2.0, 3.0, 4.0, 5.0};
    double drift_rate = esd_detect_drift(test_numbers, breakout_times, 5);
    printf("  Breakout time drift rate: %.1f ms/test\n", drift_rate);

    double current_breakout = breakout_times[4];
    double failure_threshold = pst_config.breakout_time_ms; /* 500 ms */
    double rul = esd_remaining_useful_life(current_breakout, drift_rate,
                                            failure_threshold);
    printf("  Current breakout: %.0f ms (limit: %.0f ms)\n",
           current_breakout, failure_threshold);
    printf("  Estimated remaining PSTs before failure: %.0f\n", rul);
    printf("  Estimated remaining time: %.0f days\n",
           rul * pst_config.pst_interval_hours / 24.0);

    /* ---- Diagnostic Coverage from PST ---- */
    printf("\n--- Diagnostic Coverage ---\n");
    double dc = esd_diagnostic_coverage(0.90, 1e-7, 2160.0);
    printf("  DC from PST (90%% sensitivity, 90-day interval): %.4f%%\n",
           dc * 100.0);

    double dc_annual = esd_diagnostic_coverage(0.90, 1e-7, 8760.0);
    printf("  DC from annual proof test only: %.4f%%\n",
           dc_annual * 100.0);
    printf("  Improvement from PST: %.1fx\n", dc / dc_annual);

    printf("\n=== PST Analysis Example Complete ===\n");
    return 0;
}
