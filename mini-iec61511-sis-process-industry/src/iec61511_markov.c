/*
 * iec61511_markov.c ? Markov Reliability Models for SIS
 * Reference: IEC 61508-6:2010 Annex B; IEC 61511-1:2016 Annex B
 *
 * Implements discrete-state continuous-time Markov chain (CTMC)
 * reliability models for safety instrumented systems. Supports:
 *   - Steady-state solution via Gauss-Seidel iteration
 *   - Transient solution via Runge-Kutta 4th order
 *   - PFD_avg computation from cumulative state probabilities
 *   - Pre-built models for 1oo1, 1oo2, 2oo3, 2oo4 architectures
 *
 * State-space representation:
 *   dP(t)/dt = P(t) ? Q
 *   where Q is the transition rate matrix (infinitesimal generator)
 *   ?_j Q[i][j] = 0 for all i (conservation of probability)
 *
 * PFD_avg = (1/TI) ???? P_dead(t) dt
 */

#include "iec61511_markov.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <float.h>

/* ?? Internal: Matrix operations ?????????????????????????????????????????????? */

static void matrix_multiply_vector(double **q, double *v, double *out, int n)
{
    for (int i = 0; i < n; i++) {
        out[i] = 0.0;
        for (int j = 0; j < n; j++) {
            out[i] += v[j] * q[j][i];  /* Note: P ? Q, row-vector convention */
        }
    }
}

static void normalize_vector(double *v, int n)
{
    double sum = 0.0;
    for (int i = 0; i < n; i++) {
        if (v[i] < 0.0) v[i] = 0.0;  /* Probabilities must be non-negative */
        sum += v[i];
    }
    if (sum > 0.0) {
        for (int i = 0; i < n; i++) {
            v[i] /= sum;
        }
    }
}

/* ?? Model Lifecycle ?????????????????????????????????????????????????????????? */

iec61511_markov_model_t *iec61511_markov_create(int n_states, double ti)
{
    if (n_states <= 0 || n_states > 100) return NULL;

    iec61511_markov_model_t *model = calloc(1, sizeof(*model));
    if (!model) return NULL;

    model->n_states = n_states;
    model->ti       = ti;

    /* Allocate states array */
    model->states = calloc((size_t)n_states, sizeof(iec61511_markov_state_t));
    if (!model->states) {
        free(model);
        return NULL;
    }

    /* Allocate Q matrix */
    model->q_matrix = calloc((size_t)n_states, sizeof(double*));
    if (!model->q_matrix) {
        free(model->states);
        free(model);
        return NULL;
    }
    for (int i = 0; i < n_states; i++) {
        model->q_matrix[i] = calloc((size_t)n_states, sizeof(double));
        if (!model->q_matrix[i]) {
            for (int j = 0; j < i; j++) free(model->q_matrix[j]);
            free(model->q_matrix);
            free(model->states);
            free(model);
            return NULL;
        }
    }

    /* Allocate probability vectors */
    model->p_initial    = calloc((size_t)n_states, sizeof(double));
    model->p_current    = calloc((size_t)n_states, sizeof(double));
    model->p_cumulative = calloc((size_t)n_states, sizeof(double));

    if (!model->p_initial || !model->p_current || !model->p_cumulative) {
        iec61511_markov_free(model);
        return NULL;
    }

    return model;
}

void iec61511_markov_set_state(iec61511_markov_model_t *model, int idx,
                               const char *name, int is_absorbing,
                               int is_degraded)
{
    if (!model || idx < 0 || idx >= model->n_states) return;

    model->states[idx].id           = idx;
    model->states[idx].is_absorbing = is_absorbing;
    model->states[idx].is_degraded  = is_degraded;

    if (name) {
        strncpy(model->states[idx].name, name,
                sizeof(model->states[idx].name) - 1);
    }

    if (is_absorbing) {
        model->absorbing_state = idx;
    }
}

void iec61511_markov_set_rate(iec61511_markov_model_t *model,
                              int from, int to, double rate)
{
    if (!model) return;
    if (from < 0 || from >= model->n_states) return;
    if (to < 0 || to >= model->n_states) return;
    if (from == to) return;  /* Diagonal computed automatically */
    if (rate < 0.0 || rate != rate) return;

    model->q_matrix[from][to] = rate;
}

void iec61511_markov_set_initial(iec61511_markov_model_t *model,
                                 int state_idx)
{
    if (!model || state_idx < 0 || state_idx >= model->n_states) return;

    memset(model->p_initial, 0, (size_t)model->n_states * sizeof(double));
    model->p_initial[state_idx] = 1.0;
    memcpy(model->p_current, model->p_initial,
           (size_t)model->n_states * sizeof(double));
    memset(model->p_cumulative, 0,
           (size_t)model->n_states * sizeof(double));
    model->time_current = 0.0;
}

/* ?? Pre-built Architecture Models ???????????????????????????????????????????? */

void iec61511_markov_build_1oo1(iec61511_markov_model_t *model,
                                double lambda_du)
{
    if (!model || model->n_states != 2) return;

    iec61511_markov_set_state(model, 0, "OK", 0, 0);
    iec61511_markov_set_state(model, 1, "FAIL_D", 1, 0);

    /* OK ? FAIL_D with rate ?_DU */
    iec61511_markov_set_rate(model, 0, 1, lambda_du);

    /* FAIL_D is absorbing: no repair (DU failures undetected until proof test) */
    iec61511_markov_set_initial(model, 0);
}

void iec61511_markov_build_1oo2(iec61511_markov_model_t *model,
                                double lambda_du, double beta)
{
    if (!model || model->n_states != 3) return;
    if (beta < 0.0) beta = 0.0;
    if (beta > 1.0) beta = 1.0;

    iec61511_markov_set_state(model, 0, "OK", 0, 0);
    iec61511_markov_set_state(model, 1, "DEGRADED", 0, 1);
    iec61511_markov_set_state(model, 2, "FAIL_D", 1, 0);

    /* Independent failure rates: 2 ? (1-?) ? ?_DU for first failure
     * (either channel can fail), then (1-?) ? ?_DU for second */
    double lambda_ind = lambda_du * (1.0 - beta);
    double lambda_ccf = lambda_du * beta;

    /* OK ? DEGRADED: one channel fails independently */
    iec61511_markov_set_rate(model, 0, 1, 2.0 * lambda_ind);
    /* OK ? FAIL_D: CCF causes both channels to fail simultaneously */
    iec61511_markov_set_rate(model, 0, 2, lambda_ccf);
    /* DEGRADED ? FAIL_D: second channel fails */
    iec61511_markov_set_rate(model, 1, 2, lambda_ind);

    iec61511_markov_set_initial(model, 0);
}

void iec61511_markov_build_2oo3(iec61511_markov_model_t *model,
                                double lambda_du, double beta)
{
    if (!model || model->n_states != 4) return;
    if (beta < 0.0) beta = 0.0;
    if (beta > 1.0) beta = 1.0;

    iec61511_markov_set_state(model, 0, "OK", 0, 0);
    iec61511_markov_set_state(model, 1, "1_FAILED", 0, 1);
    iec61511_markov_set_state(model, 2, "2_FAILED", 0, 1);
    iec61511_markov_set_state(model, 3, "FAIL_D", 1, 0);

    double lambda_ind = lambda_du * (1.0 - beta);
    double lambda_ccf = lambda_du * beta;

    /* OK ? 1_FAILED: any of 3 channels fails independently */
    iec61511_markov_set_rate(model, 0, 1, 3.0 * lambda_ind);
    /* OK ? FAIL_D: CCF (all 3 fail) */
    iec61511_markov_set_rate(model, 0, 3, lambda_ccf);
    /* 1_FAILED ? 2_FAILED: any of 2 remaining channels fails */
    iec61511_markov_set_rate(model, 1, 2, 2.0 * lambda_ind);
    /* 1_FAILED ? FAIL_D: CCF of remaining 2 */
    iec61511_markov_set_rate(model, 1, 3, lambda_ccf);
    /* 2_FAILED ? FAIL_D: last remaining channel fails */
    iec61511_markov_set_rate(model, 2, 3, lambda_ind);
    /* 2_FAILED ? FAIL_D: CCF */
    iec61511_markov_set_rate(model, 2, 3, lambda_ccf);

    iec61511_markov_set_initial(model, 0);
}

void iec61511_markov_build_2oo4(iec61511_markov_model_t *model,
                                double lambda_du, double beta)
{
    if (!model || model->n_states != 5) return;
    if (beta < 0.0) beta = 0.0;
    if (beta > 1.0) beta = 1.0;

    iec61511_markov_set_state(model, 0, "OK", 0, 0);
    iec61511_markov_set_state(model, 1, "1_FAILED", 0, 1);
    iec61511_markov_set_state(model, 2, "2_FAILED", 0, 1);
    iec61511_markov_set_state(model, 3, "3_FAILED", 0, 1);
    iec61511_markov_set_state(model, 4, "FAIL_D", 1, 0);

    double lambda_ind = lambda_du * (1.0 - beta);
    double lambda_ccf = lambda_du * beta;

    /* OK ? 1_FAILED: 4 independent paths */
    iec61511_markov_set_rate(model, 0, 1, 4.0 * lambda_ind);
    /* OK ? FAIL_D: CCF */
    iec61511_markov_set_rate(model, 0, 4, lambda_ccf);
    /* 1_FAILED ? 2_FAILED: 3 remaining paths */
    iec61511_markov_set_rate(model, 1, 2, 3.0 * lambda_ind);
    /* 2_FAILED ? 3_FAILED: 2 remaining paths */
    iec61511_markov_set_rate(model, 2, 3, 2.0 * lambda_ind);
    /* 3_FAILED ? FAIL_D: last channel */
    iec61511_markov_set_rate(model, 3, 4, lambda_ind);

    iec61511_markov_set_initial(model, 0);
}

/* ?? Steady-State Solution (Gauss-Seidel) ????????????????????????????????????? */

int iec61511_markov_solve_steady_state(iec61511_markov_model_t *model,
                                       double tol, int max_iter)
{
    if (!model) return 0;
    if (tol <= 0.0) tol = 1e-12;

    int n = model->n_states;
    int iter;

    /* Build diagonal entries: Q[i][i] = -?_{j?i} Q[i][j] */
    for (int i = 0; i < n; i++) {
        double sum = 0.0;
        for (int j = 0; j < n; j++) {
            if (i != j) sum += model->q_matrix[i][j];
        }
        model->q_matrix[i][i] = -sum;
    }

    /* Initialize with uniform distribution */
    for (int i = 0; i < n; i++) {
        model->p_current[i] = 1.0 / (double)n;
    }

    /* Gauss-Seidel iteration for steady state ?Q = 0, ?? = 1
     * We solve: ?(j) = [?_{i?j} ?(i)?Q[i][j]] / [-Q[j][j]]
     * with normalization after each sweep. */
    for (iter = 0; iter < max_iter; iter++) {
        double *p_old = malloc((size_t)n * sizeof(double));
        if (!p_old) return 0;
        memcpy(p_old, model->p_current, (size_t)n * sizeof(double));

        for (int j = 0; j < n; j++) {
            double sum = 0.0;
            for (int i = 0; i < n; i++) {
                if (i != j) {
                    sum += model->p_current[i] * model->q_matrix[i][j];
                }
            }
            if (fabs(model->q_matrix[j][j]) > 1e-15) {
                model->p_current[j] = -sum / model->q_matrix[j][j];
            }
            if (model->p_current[j] < 0.0) model->p_current[j] = 0.0;
        }

        normalize_vector(model->p_current, n);

        /* Check convergence */
        double max_diff = 0.0;
        for (int i = 0; i < n; i++) {
            double diff = fabs(model->p_current[i] - p_old[i]);
            if (diff > max_diff) max_diff = diff;
        }

        free(p_old);

        if (max_diff < tol) {
            return 1;  /* Converged */
        }
    }

    return 0;  /* Max iterations exceeded */
}

/* ?? Transient Solution (RK4) ????????????????????????????????????????????????? */

int iec61511_markov_solve_transient(iec61511_markov_model_t *model,
                                    double t_end, double dt)
{
    if (!model || t_end <= 0.0 || dt <= 0.0) return 0;
    if (dt > t_end) dt = t_end;

    int n = model->n_states;
    int steps = 0;

    /* Build Q matrix diagonal */
    for (int i = 0; i < n; i++) {
        double sum = 0.0;
        for (int j = 0; j < n; j++) {
            if (i != j) sum += model->q_matrix[i][j];
        }
        model->q_matrix[i][i] = -sum;
    }

    /* RK4 integration:
     *   dP/dt = P ? Q
     *   k1 = P(t) ? Q
     *   k2 = (P(t) + dt/2 ? k1) ? Q
     *   k3 = (P(t) + dt/2 ? k2) ? Q
     *   k4 = (P(t) + dt ? k3) ? Q
     *   P(t+dt) = P(t) + dt/6 ? (k1 + 2k2 + 2k3 + k4)
     */
    double *k1 = malloc((size_t)n * sizeof(double));
    double *k2 = malloc((size_t)n * sizeof(double));
    double *k3 = malloc((size_t)n * sizeof(double));
    double *k4 = malloc((size_t)n * sizeof(double));
    double *temp = malloc((size_t)n * sizeof(double));

    if (!k1 || !k2 || !k3 || !k4 || !temp) {
        free(k1); free(k2); free(k3); free(k4); free(temp);
        return 0;
    }

    double t = 0.0;
    while (t < t_end - 1e-12) {
        if (t + dt > t_end) dt = t_end - t;

        /* k1 = P_current ? Q */
        matrix_multiply_vector(model->q_matrix, model->p_current, k1, n);

        /* k2 */
        for (int i = 0; i < n; i++)
            temp[i] = model->p_current[i] + 0.5 * dt * k1[i];
        matrix_multiply_vector(model->q_matrix, temp, k2, n);

        /* k3 */
        for (int i = 0; i < n; i++)
            temp[i] = model->p_current[i] + 0.5 * dt * k2[i];
        matrix_multiply_vector(model->q_matrix, temp, k3, n);

        /* k4 */
        for (int i = 0; i < n; i++)
            temp[i] = model->p_current[i] + dt * k3[i];
        matrix_multiply_vector(model->q_matrix, temp, k4, n);

        /* Update */
        for (int i = 0; i < n; i++) {
            double dp = dt / 6.0 * (k1[i] + 2.0*k2[i] + 2.0*k3[i] + k4[i]);
            model->p_current[i] += dp;
            /* Accumulate time-weighted probability for PFD_avg */
            model->p_cumulative[i] += model->p_current[i] * dt;
        }

        normalize_vector(model->p_current, n);

        t += dt;
        model->time_current = t;
        steps++;
    }

    free(k1); free(k2); free(k3); free(k4); free(temp);
    return steps;
}

/* ?? PFD Computation ?????????????????????????????????????????????????????????? */

void iec61511_markov_compute_pfd(const iec61511_markov_model_t *model,
                                 iec61511_markov_result_t *result)
{
    if (!model || !result) return;
    memset(result, 0, sizeof(*result));

    int abs_state = model->absorbing_state;
    if (abs_state < 0 || abs_state >= model->n_states) {
        result->pfd_avg = model->p_current[model->n_states - 1];
        result->pfd_at_ti = result->pfd_avg;
        return;
    }

    /* PFD at end of interval = probability of being in absorbing state */
    result->pfd_at_ti = model->p_current[abs_state];

    /* PFD_avg = cumulative time in absorbing state / total time */
    if (model->time_current > 0.0) {
        result->pfd_avg = model->p_cumulative[abs_state]
                        / model->time_current;
    } else {
        result->pfd_avg = 0.0;
    }

    /* Steady-state PFD (from current probabilities) */
    result->pfd_avg_ss = model->p_current[abs_state];

    /* Availability = 1 - P_dead */
    result->availability = 1.0 - model->p_current[abs_state];

    /* Mean Time To Dangerous Failure (approximate from steady state) */
    if (result->pfd_avg_ss > 0.0 && model->ti > 0.0) {
        /* Very rough: MTTFD ? TI / PFD_avg_ss */
        result->mttf_dangerous = model->ti / result->pfd_avg_ss;
    }

    result->converged = 1;
    result->iterations = 0;  /* Set by solve function */
}

void iec61511_markov_reset(iec61511_markov_model_t *model)
{
    if (!model) return;
    memcpy(model->p_current, model->p_initial,
           (size_t)model->n_states * sizeof(double));
    memset(model->p_cumulative, 0,
           (size_t)model->n_states * sizeof(double));
    model->time_current = 0.0;
}

void iec61511_markov_free(iec61511_markov_model_t *model)
{
    if (!model) return;

    if (model->q_matrix) {
        for (int i = 0; i < model->n_states; i++) {
            free(model->q_matrix[i]);
        }
        free(model->q_matrix);
    }

    free(model->states);
    free(model->p_initial);
    free(model->p_current);
    free(model->p_cumulative);
    free(model);
}
