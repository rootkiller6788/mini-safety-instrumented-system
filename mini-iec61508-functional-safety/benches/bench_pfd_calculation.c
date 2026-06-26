/*
 * bench_pfd_calculation.c — PFD Calculation Performance Benchmark
 *
 * Benchmarks the key computational paths in SIL verification:
 *   1. PFD_avg calculation throughput (all architectures)
 *   2. Markov steady-state solve throughput
 *   3. Fault tree probability computation throughput
 *   4. Monte Carlo simulation throughput
 *
 * Measures operations per second on the host platform.
 * Uses clock() for portability; results are platform-dependent.
 */

#include "iec61508_sil.h"
#include "iec61508_sif.h"
#include "iec61508_voting.h"
#include "iec61508_pfd.h"
#include "iec61508_markov.h"
#include "iec61508_diagnostics.h"
#include "iec61508_common_cause.h"
#include <stdio.h>
#include <time.h>

#define BENCH_ITERATIONS 100000
#define MC_ITERATIONS    1000

static double elapsed_sec(clock_t start, clock_t end)
{
    return ((double)(end - start)) / CLOCKS_PER_SEC;
}

/* ── Benchmark 1: PFD_avg calculation throughput ────────────────────────────── */

static void bench_pfd_throughput(void)
{
    iec61508_pfd_input_t in;
    iec61508_pfd_output_t out;
    iec61508_voting_arch_t archs[] = {
        VOTE_1oo1, VOTE_1oo2, VOTE_2oo2, VOTE_2oo3, VOTE_1oo3, VOTE_2oo4
    };
    const char *arch_names[] = {"1oo1","1oo2","2oo2","2oo3","1oo3","2oo4"};

    printf("\n  --- PFD_avg Calculation Throughput (%d iterations each) ---\n",
           BENCH_ITERATIONS);

    for (int a = 0; a < 6; a++) {
        pfd_input_init(&in);
        in.lambda_du = 1.0e-6;
        in.proof_test_interval = 8760.0;
        in.beta = 0.10;
        in.voting = archs[a];

        clock_t start = clock();
        for (int i = 0; i < BENCH_ITERATIONS; i++) {
            pfd_calculate(&in, &out);
        }
        clock_t end = clock();

        double sec = elapsed_sec(start, end);
        double ops_per_sec = (double)BENCH_ITERATIONS / sec;
        printf("  %-4s PFD calc: %10.0f ops/s  (%.3f s total, PFD=%.2e)\n",
               arch_names[a], ops_per_sec, sec, out.pfd_avg);
    }
}

/* ── Benchmark 2: Markov steady-state solver ────────────────────────────────── */

static void bench_markov_solver(void)
{
    printf("\n  --- Markov Steady-State Solver Throughput (%d iterations) ---\n",
           BENCH_ITERATIONS / 10);

    /* 1oo1 model: 4 states, fastest */
    {
        iec61508_markov_model_t model;
        clock_t start = clock();
        for (int i = 0; i < BENCH_ITERATIONS / 10; i++) {
            markov_build_1oo1(&model, 1.0e-6, 5.0e-6, 1.0e-6, 8.0);
            markov_build_rate_matrix(&model);
            markov_solve_steady_state(&model);
            markov_compute_pfd(&model);
        }
        clock_t end = clock();
        double sec = elapsed_sec(start, end);
        printf("  1oo1 Markov (4 states): %8.0f ops/s\n",
               (double)(BENCH_ITERATIONS / 10) / sec);
    }

    /* 1oo2 model: 6 states */
    {
        iec61508_markov_model_t model;
        clock_t start = clock();
        for (int i = 0; i < BENCH_ITERATIONS / 10; i++) {
            markov_build_1oo2(&model, 1.0e-6, 5.0e-6, 1.0e-6, 0.10, 8.0);
            markov_build_rate_matrix(&model);
            markov_solve_steady_state(&model);
            markov_compute_pfd(&model);
        }
        clock_t end = clock();
        double sec = elapsed_sec(start, end);
        printf("  1oo2 Markov (6 states): %8.0f ops/s\n",
               (double)(BENCH_ITERATIONS / 10) / sec);
    }

    /* 2oo3 model: 6 states */
    {
        iec61508_markov_model_t model;
        clock_t start = clock();
        for (int i = 0; i < BENCH_ITERATIONS / 10; i++) {
            markov_build_2oo3(&model, 1.0e-6, 5.0e-6, 1.0e-6, 0.05, 8.0);
            markov_build_rate_matrix(&model);
            markov_solve_steady_state(&model);
            markov_compute_pfd(&model);
        }
        clock_t end = clock();
        double sec = elapsed_sec(start, end);
        printf("  2oo3 Markov (6 states): %8.0f ops/s\n",
               (double)(BENCH_ITERATIONS / 10) / sec);
    }
}

/* ── Benchmark 3: Diagnostic Coverage lookup ────────────────────────────────── */

static void bench_diagnostics_lookup(void)
{
    printf("\n  --- Diagnostic Coverage & SFF Throughput (%d iterations) ---\n",
           BENCH_ITERATIONS);

    /* DC computation */
    clock_t start = clock();
    double dc_sum = 0.0;
    for (int i = 0; i < BENCH_ITERATIONS; i++) {
        double lambda_dd = (double)(i % 100) * 1.0e-7;
        double lambda_du = (double)((i + 50) % 100) * 1.0e-7;
        dc_sum += diag_compute_dc(lambda_dd, lambda_du);
    }
    clock_t end = clock();
    double sec = elapsed_sec(start, end);
    printf("  DC computation: %10.0f ops/s  (check sum: %.1f)\n",
           (double)BENCH_ITERATIONS / sec, dc_sum);

    /* HFT lookup */
    start = clock();
    int hft_sum = 0;
    for (int i = 0; i < BENCH_ITERATIONS; i++) {
        hft_sum += diag_lookup_hft((iec61508_sil_level_t)((i % 4) + 1),
                                    (i % 2) ? ARCH_TYPE_B : ARCH_TYPE_A,
                                    0.5 + (double)(i % 5) * 0.1);
    }
    end = clock();
    sec = elapsed_sec(start, end);
    printf("  HFT table lookup: %8.0f ops/s  (check sum: %d)\n",
           (double)BENCH_ITERATIONS / sec, hft_sum);
}

/* ── Benchmark 4: CCF Assessment ────────────────────────────────────────────── */

static void bench_ccf_assessment(void)
{
    printf("\n  --- CCF Assessment Throughput (%d iterations) ---\n",
           BENCH_ITERATIONS / 100);

    iec61508_ccf_assessment_t assessment;
    ccf_assessment_init(&assessment, 2);

    /* Score all 37 items with varying values */
    for (int i = 0; i < 37; i++) {
        ccf_assessment_score(&assessment, i, i % 11);
    }

    clock_t start = clock();
    double beta_sum = 0.0;
    for (int i = 0; i < BENCH_ITERATIONS / 100; i++) {
        beta_sum += ccf_assessment_compute_beta(&assessment);
    }
    clock_t end = clock();
    double sec = elapsed_sec(start, end);
    printf("  CCF beta computation (37 items): %8.0f ops/s  (beta=%.4f)\n",
           (double)(BENCH_ITERATIONS / 100) / sec,
           assessment.beta_estimated);
    (void)beta_sum;
}

/* ── Main ───────────────────────────────────────────────────────────────────── */

int main(void)
{
    printf("\n");
    printf("  ================================================================\n");
    printf("    IEC 61508 Functional Safety — Performance Benchmarks\n");
    printf("    Compiler: gcc -O2, Iterations: %d\n", BENCH_ITERATIONS);
    printf("  ================================================================\n");

    bench_pfd_throughput();
    bench_markov_solver();
    bench_diagnostics_lookup();
    bench_ccf_assessment();

    printf("\n  --- Benchmark Complete ---\n\n");
    return 0;
}
