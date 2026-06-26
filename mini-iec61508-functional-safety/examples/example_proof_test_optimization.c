/*
 * example_proof_test_optimization.c — Proof Test Interval Optimization Example
 *
 * Demonstrates cost-optimal proof test interval calculation and
 * the impact of proof test coverage on SIF integrity.
 *
 * L6 Canonical Problem: optimizing maintenance strategy for a SIL 2
 * burner management system (BMS) in a refinery.
 * L7 Industrial Application: real process industry data.
 */

#include "iec61508_pfd.h"
#include "iec61508_common_cause.h"
#include <stdio.h>
#include <math.h>

/* Proof test cost model and optimization — local to example */
typedef struct {
    double cost_per_test;
    double cost_per_hour_downtime;
    double test_duration_h;
    double demand_cost_avg;
    double pfd_no_sis;
    double sis_installation_cost;
} proof_test_cost_t;

typedef struct {
    double optimal_ti_h;
    double pfd_avg_at_optimal;
    double annual_cost_min;
    double annual_cost_no_test;
    double safety_benefit;
} proof_test_opt_t;

static void optimize_cost(const proof_test_cost_t *c, double lambda_du,
                          double demand_rate, proof_test_opt_t *opt)
{
    double cost_per_event = c->cost_per_test
                          + c->cost_per_hour_downtime * c->test_duration_h;

    double A = cost_per_event * 8760.0;
    double B = c->demand_cost_avg * demand_rate * lambda_du;

    if (B <= 0.0) {
        opt->optimal_ti_h = 876000.0;
        opt->pfd_avg_at_optimal = 0.0;
    } else {
        opt->optimal_ti_h = sqrt(2.0 * A / B);
    }

    if (opt->optimal_ti_h < 720.0)  opt->optimal_ti_h = 720.0;
    if (opt->optimal_ti_h > 87600.0) opt->optimal_ti_h = 87600.0;

    opt->pfd_avg_at_optimal = lambda_du * opt->optimal_ti_h / 2.0;

    double n_tests = 8760.0 / opt->optimal_ti_h;
    double annual_test_cost = n_tests * cost_per_event;
    double annual_risk = demand_rate * opt->pfd_avg_at_optimal * c->demand_cost_avg;
    opt->annual_cost_min = annual_test_cost + annual_risk;

    double pfd_10yr = lambda_du * 87600.0 / 2.0;
    opt->annual_cost_no_test = demand_rate * pfd_10yr * c->demand_cost_avg;

    opt->safety_benefit = opt->annual_cost_no_test - opt->annual_cost_min;
    if (opt->safety_benefit < 0.0) opt->safety_benefit = 0.0;
}

int main(void)
{
    printf("==============================================================\n");
    printf("  Proof Test Optimization: Burner Management System (SIL 2)\n");
    printf("==============================================================\n\n");

    /* ── Equipment data ────────────────────────────────────────────────── */
    /* Burner management system with flame scanners and fuel gas valves */
    double lambda_du_sensor     = 2.0e-6;  /* Flame scanner DU rate */
    double lambda_du_logic      = 1.0e-7;  /* BMS logic solver */
    double lambda_du_valve      = 5.0e-7;  /* Fuel gas shutdown valve */
    double lambda_du_total      = lambda_du_sensor + lambda_du_logic + lambda_du_valve;

    double demand_rate = 1.0;  /* 1 demand/year */

    printf("SIF Description: BMS main flame failure trip\n");
    printf("Target SIL: 2\n");
    printf("Total Lambda_DU = %.2e h^-1\n\n", lambda_du_total);

    /* ── Cost data (refinery economics) ─────────────────────────────────── */
    proof_test_cost_t cost = {
        .cost_per_test         = 5000.0,   /* $5,000 per proof test */
        .cost_per_hour_downtime = 50000.0,  /* $50,000/hr production loss */
        .test_duration_h       = 4.0,       /* 4 hours shutdown */
        .demand_cost_avg       = 5000000.0, /* $5M average explosion/fire cost */
        .pfd_no_sis            = 0.01,
        .sis_installation_cost = 100000.0
    };

    proof_test_opt_t opt;
    optimize_cost(&cost, lambda_du_total, demand_rate, &opt);

    printf("─── Cost-Optimal Proof Test Strategy ───\n");
    printf("  Optimal TI:           %.0f h (%.1f months)\n",
           opt.optimal_ti_h, opt.optimal_ti_h / 730.0);
    printf("  PFD_avg at optimum:   %.2e\n", opt.pfd_avg_at_optimal);
    printf("  Achievable SIL:       %d\n", sil_level_from_pfd(opt.pfd_avg_at_optimal));
    printf("  Annual test cost:     $%.0f\n", 8760.0/opt.optimal_ti_h *
           (cost.cost_per_test + cost.cost_per_hour_downtime * cost.test_duration_h));
    printf("  Annual risk cost:     $%.0f\n",
           demand_rate * opt.pfd_avg_at_optimal * cost.demand_cost_avg);
    printf("  Total annual cost:    $%.0f\n", opt.annual_cost_min);
    printf("  Safety benefit:       $%.0f/year\n\n", opt.safety_benefit);

    /* ── Imperfect proof test coverage ──────────────────────────────────── */
    printf("─── Imperfect Proof Test Coverage ───\n");

    double ptc_values[] = {1.00, 0.95, 0.90, 0.80, 0.70};
    double lifetime = 175200.0;  /* 20 years */

    printf("  %-10s %-14s %-14s %-10s\n", "PTC", "PFD_avg", "Effective", "SIL");
    printf("  ──────────────────────────────────────────────────\n");

    for (int i = 0; i < 5; i++) {
        double pfd_nominal = pfd_calculate_1oo1(lambda_du_total, opt.optimal_ti_h);
        double pfd_eff = pfd_calculate_with_imperfect_proof_test(
            pfd_nominal, ptc_values[i], lambda_du_total, lifetime);

        printf("  %5.0f%%    %-14.2e %-14.2e %-10d\n",
               ptc_values[i] * 100.0, pfd_nominal, pfd_eff,
               sil_level_from_pfd(pfd_eff));
    }

    printf("\nNote: PTC < 100%% means \"aging\" failures accumulate\n");
    printf("      over equipment lifetime, increasing effective PFD.\n");
    printf("      At PTC=70%% (poor proof test), SIL drops from 2 to 1.\n");

    /* ── CCF Impact ─────────────────────────────────────────────────────── */
    printf("\n─── Common Cause Failure Impact ───\n");

    double betas[] = {0.02, 0.05, 0.10, 0.20};
    printf("  %-10s %-14s %-14s %-10s\n", "Beta", "PFD_1oo2", "PFD_2oo3", "Safe?");
    printf("  ──────────────────────────────────────────────────\n");

    for (int i = 0; i < 4; i++) {
        double pfd1 = pfd_calculate_1oo2(lambda_du_total, opt.optimal_ti_h, betas[i]);
        double pfd2 = pfd_calculate_2oo3(lambda_du_total, opt.optimal_ti_h, betas[i]);

        int sil_ok = (sil_level_from_pfd(pfd1) >= SIL_2) ? 1 : 0;
        printf("  %5.2f    %-14.2e %-14.2e %-10s\n",
               betas[i], pfd1, pfd2, sil_ok ? "YES" : "NO");
    }

    printf("\nNote: At beta=0.20, even 1oo2 cannot achieve SIL 2.\n");
    printf("      CCF dominates PFD at SIL 2+ — must control beta.\n");

    return 0;
}