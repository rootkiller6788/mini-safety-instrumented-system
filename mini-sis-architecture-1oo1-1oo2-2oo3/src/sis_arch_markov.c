/*
 * sis_arch_markov.c -- Markov Model for SIS Voting Architectures
 * Domain: SIS Reliability Analysis
 * Reference: IEC 61508-6:2010 Annex B.4, Rausand & Hoyland (2004) Ch.8
 * Knowledge: L5 Continuous-time Markov chains (CTMC),
 *            L5 Steady-state and transient solutions,
 *            L4 IEC 61508 Markov PFD verification
 */
#include "sis_arch_markov.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

MarkovModel *markov_create(int n_states)
{
    if (n_states <= 0) return NULL;
    MarkovModel *m = (MarkovModel *)calloc(1, sizeof(MarkovModel));
    if (!m) return NULL;
    m->n_states = n_states;
    m->Q = (double **)calloc(n_states, sizeof(double *));
    m->P = (double **)calloc(n_states, sizeof(double *));
    if (!m->Q || !m->P) { markov_free(m); return NULL; }
    for (int i = 0; i < n_states; i++) {
        m->Q[i] = (double *)calloc(n_states, sizeof(double));
        m->P[i] = (double *)calloc(n_states, sizeof(double));
        if (!m->Q[i] || !m->P[i]) { markov_free(m); return NULL; }
    }
    return m;
}
void markov_free(MarkovModel *m)
{
    if (!m) return;
    if (m->Q) {
        for (int i = 0; i < m->n_states; i++) free(m->Q[i]);
        free(m->Q);
    }
    if (m->P) {
        for (int i = 0; i < m->n_states; i++) free(m->P[i]);
        free(m->P);
    }
    free(m);
}
void markov_set_rate(MarkovModel *m, int from, int to, double rate)
{
    if (!m || from < 0 || to < 0 || from >= m->n_states || to >= m->n_states) return;
    if (from == to) return;
    m->Q[from][to] = rate;
}
void markov_build_generator(MarkovModel *m)
{
    if (!m) return;
    int n = m->n_states;
    for (int i = 0; i < n; i++) {
        double row_sum = 0.0;
        for (int j = 0; j < n; j++) {
            if (i != j) row_sum += m->Q[i][j];
        }
        m->Q[i][i] = -row_sum;
    }
    m->computed = true;
}

void markov_solve_steady_state(MarkovModel *m, double *pi_out)
{
    if (!m || !pi_out || !m->computed) return;
    int n = m->n_states;
    /* Solve pi * Q = 0, sum(pi) = 1
     * Replace last row of Q^T with ones, solve linear system */
    double **A = (double **)calloc(n, sizeof(double *));
    double *b = (double *)calloc(n, sizeof(double));
    if (!A || !b) { if (A) free(A); if (b) free(b); return; }
    for (int i = 0; i < n; i++) {
        A[i] = (double *)calloc(n, sizeof(double));
        if (!A[i]) {
            for (int j = 0; j < i; j++) free(A[j]);
            free(A); free(b); return;
        }
    }
    /* Build A = Q^T with last row replaced by 1s */
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            A[i][j] = m->Q[j][i];
    for (int j = 0; j < n; j++)
        A[n-1][j] = 1.0;
    for (int i = 0; i < n; i++)
        b[i] = 0.0;
    b[n-1] = 1.0;
    /* Gaussian elimination */
    for (int col = 0; col < n; col++) {
        int pivot = col;
        for (int row = col + 1; row < n; row++)
            if (fabs(A[row][col]) > fabs(A[pivot][col])) pivot = row;
        if (fabs(A[pivot][col]) < 1e-15) continue;
        if (pivot != col) {
            double *tmp = A[col]; A[col] = A[pivot]; A[pivot] = tmp;
            double tb = b[col]; b[col] = b[pivot]; b[pivot] = tb;
        }
        for (int row = col + 1; row < n; row++) {
            double factor = A[row][col] / A[col][col];
            for (int j = col; j < n; j++)
                A[row][j] -= factor * A[col][j];
            b[row] -= factor * b[col];
        }
    }
    /* Back substitution */
    for (int i = n - 1; i >= 0; i--) {
        pi_out[i] = b[i];
        for (int j = i + 1; j < n; j++)
            pi_out[i] -= A[i][j] * pi_out[j];
        if (fabs(A[i][i]) > 1e-15)
            pi_out[i] /= A[i][i];
        else
            pi_out[i] = 0.0;
    }
    for (int i = 0; i < n; i++) free(A[i]);
    free(A); free(b);
}

void markov_transient(MarkovModel *m, double t, double *pi0, double *pi_t_out)
{
    if (!m || !pi0 || !pi_t_out || !m->computed || t < 0.0) return;
    int n = m->n_states;
    /* pi(t) = pi(0) * exp(Q*t)
     * Approximate using matrix exponential via scaling and squaring */
    /* Simple approach: Euler approximation for small time steps */
    /* For exactness, use Pade approximation; here use Euler with 1000 steps */
    double *current = (double *)calloc(n, sizeof(double));
    double *next = (double *)calloc(n, sizeof(double));
    if (!current || !next) { free(current); free(next); return; }
    for (int i = 0; i < n; i++) current[i] = pi0[i];
    int steps = 1000;
    double dt = t / (double)steps;
    for (int s = 0; s < steps; s++) {
        for (int i = 0; i < n; i++) {
            double dpi = 0.0;
            for (int j = 0; j < n; j++)
                dpi += current[j] * m->Q[j][i];
            next[i] = current[i] + dpi * dt;
        }
        double *tmp = current; current = next; next = tmp;
    }
    for (int i = 0; i < n; i++) pi_t_out[i] = current[i];
    free(current); free(next);
}
double markov_pfd_from_probs(const double *pi, int n, const int *failed, int nf)
{
    if (!pi || !failed || n <= 0 || nf <= 0) return -1.0;
    double pfd = 0.0;
    for (int i = 0; i < nf; i++) {
        int idx = failed[i];
        if (idx >= 0 && idx < n) pfd += pi[idx];
    }
    return pfd;
}
double markov_str_from_probs(const double *pi, const double *safe_rates, int n)
{
    if (!pi || !safe_rates || n <= 0) return -1.0;
    double str = 0.0;
    for (int i = 0; i < n; i++)
        str += pi[i] * safe_rates[i];
    return str;
}

MarkovModel *markov_build_1oo2_model(double ldu, double ldd, double ls,
    double beta, double mud, double mus, double pr_unused)
{
    /* 5 states: 0=bothOK, 1=1DU, 2=1DD, 3=1Safe, 4=BothFailed */
    int ns = 5;
    MarkovModel *m = markov_create(ns);
    if (!m) return NULL;
    double ldu_ind = (1.0 - beta) * ldu;
    double ldd_ind = (1.0 - beta) * ldd;
    double ls_ind = (1.0 - beta) * ls;
    double ldu_cc = beta * ldu;
    markov_set_rate(m, 0, 1, 2.0 * ldu_ind);
    markov_set_rate(m, 0, 2, 2.0 * ldd_ind);
    markov_set_rate(m, 0, 3, 2.0 * ls_ind);
    markov_set_rate(m, 0, 4, ldu_cc);
    markov_set_rate(m, 1, 2, ldd_ind);
    markov_set_rate(m, 1, 3, ls_ind);
    markov_set_rate(m, 1, 4, ldu_ind);
    markov_set_rate(m, 2, 1, mud);
    markov_set_rate(m, 2, 3, ls_ind);
    markov_set_rate(m, 3, 1, mus);
    markov_set_rate(m, 3, 2, mus);
    markov_build_generator(m);
    return m;
}
MarkovModel *markov_build_2oo3_model(double ldu, double ldd, double ls,
    double beta, double mud, double mus, double pr_unused)
{
    int ns = 7;
    MarkovModel *m = markov_create(ns);
    if (!m) return NULL;
    double li = (1.0 - beta);
    markov_set_rate(m, 0, 1, 3.0 * li * ldu);
    markov_set_rate(m, 0, 2, 3.0 * li * ldd);
    markov_set_rate(m, 0, 3, 3.0 * li * ls);
    markov_set_rate(m, 0, 6, beta * ldu);
    markov_set_rate(m, 1, 5, 2.0 * li * ldu);
    markov_set_rate(m, 1, 2, 2.0 * li * ldd);
    markov_set_rate(m, 1, 3, 2.0 * li * ls);
    markov_set_rate(m, 2, 1, mud);
    markov_set_rate(m, 3, 1, mus);
    markov_set_rate(m, 5, 6, li * ldu);
    markov_build_generator(m);
    return m;
}
double markov_pfd_1oo2(double ldu, double ldd, double beta, double mud, double t1)
{
    MarkovModel *m = markov_build_1oo2_model(ldu, ldd, 0.0, beta, mud, 0.0, 1.0/t1);
    if (!m) return -1.0;
    double pi[8] = {1.0, 0, 0, 0, 0, 0, 0, 0};
    double pi_t[8] = {0};
    markov_transient(m, t1, pi, pi_t);
    int failed[] = {4};
    double pfd = markov_pfd_from_probs(pi_t, m->n_states, failed, 1);
    /* Approximate average: (pfd at t1) / 2 for near-linear */
    pfd = (0.0 + pfd) / 2.0;
    markov_free(m);
    return pfd;
}
double markov_pfd_2oo3(double ldu, double ldd, double beta, double mud, double t1)
{
    MarkovModel *m = markov_build_2oo3_model(ldu, ldd, 0.0, beta, mud, 0.0, 1.0/t1);
    if (!m) return -1.0;
    double pi[8] = {1.0, 0, 0, 0, 0, 0, 0, 0};
    double pi_t[8] = {0};
    markov_transient(m, t1, pi, pi_t);
    int failed[] = {5, 6};
    double pfd = markov_pfd_from_probs(pi_t, m->n_states, failed, 2);
    pfd = pfd / 2.0;
    markov_free(m);
    return pfd;
}

double markov_str_1oo2(double ls, double ldu, double beta, double mus)
{
    MarkovModel *m = markov_build_1oo2_model(ldu, 0.0, ls, beta, 0.0, mus, 0.0);
    if (!m) return -1.0;
    double pi_ss[8] = {0};
    markov_solve_steady_state(m, pi_ss);
    double safe_rates[8] = {0, ls, ls, 2.0*ls, 0, 0, 0, 0};
    double str = markov_str_from_probs(pi_ss, safe_rates, m->n_states);
    markov_free(m);
    return str;
}
double markov_str_2oo3(double ls, double ldu, double beta, double mus, double mttr_unused)
{
    MarkovModel *m = markov_build_2oo3_model(ldu, 0.0, ls, beta, 0.0, mus, 0.0);
    if (!m) return -1.0;
    double pi_ss[8] = {0};
    markov_solve_steady_state(m, pi_ss);
    double safe_rates[8] = {0, 2.0*ls, 2.0*ls, 3.0*ls, 0, ls, 0, 0};
    double str = markov_str_from_probs(pi_ss, safe_rates, m->n_states);
    markov_free(m);
    return str;
}
MarkovModel *markov_build_1oo1(double ldu, double ldd, double mud, double pr)
{
    int ns = 3;
    MarkovModel *m = markov_create(ns);
    if (!m) return NULL;
    markov_set_rate(m, 0, 1, ldu);
    markov_set_rate(m, 0, 2, ldd);
    markov_set_rate(m, 2, 0, mud);
    markov_set_rate(m, 1, 0, pr);
    markov_build_generator(m);
    return m;
}
int markov_verify_model(const MarkovModel *m, double tol)
{
    if (!m || !m->computed) return 0;
    int n = m->n_states;
    for (int i = 0; i < n; i++) {
        double row_sum = 0.0;
        for (int j = 0; j < n; j++)
            row_sum += m->Q[i][j];
        if (fabs(row_sum) > tol) return 0;
    }
    return 1;
}
void markov_print_transition_matrix(const MarkovModel *m)
{
    if (!m) return;
    printf("Q matrix (%dx%d):\n", m->n_states, m->n_states);
    for (int i = 0; i < m->n_states; i++) {
        for (int j = 0; j < m->n_states; j++)
            printf("%10.3e ", m->Q[i][j]);
        printf("\n");
    }
}
