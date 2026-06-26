/*
 * iec61508_markov.c — Markov Model for Safety Integrity Analysis
 * Reference: IEC 61508-6:2010, Annex B.4
 *
 * Implements Markov chain construction, rate matrix assembly, steady-state
 * solution via Gaussian elimination, and PFD/PFH computation.
 *
 * The Markov approach provides a rigorous alternative to simplified PFD
 * formulas, handling repair transitions, multiple failure modes, and
 * proof test effects that simplified formulas cannot capture.
 *
 * Core mathematics:
 *   π·Q = 0,  Σπ_i = 1
 *   where Q is the infinitesimal generator (rate) matrix,
 *   Q[i][j] for i≠j is transition rate from i to j,
 *   Q[i][i] = -Σ_{j≠i} Q[i][j]
 *
 * Solution method: Transform π·Q = 0 to A·π = b via:
 *   Replace last row of Q^T with [1,1,...,1] and b = [0,0,...,0,1]
 *   Then solve A·π = b using Gaussian elimination.
 */

#include "iec61508_markov.h"
#include <string.h>
#include <stdio.h>
#include <math.h>

/* ── Markov Model Initialization ──────────────────────────────────────────── */

void markov_model_init(iec61508_markov_model_t *model)
{
    if (!model) return;

    memset(model, 0, sizeof(*model));
    model->solved = 0;
}

int markov_add_state(iec61508_markov_model_t *model,
                     const char *name, int is_safe, int is_absorbing)
{
    if (!model || model->n_states >= IEC61508_MARKOV_MAX_STATES) return -1;

    iec61508_markov_state_t *s = &model->states[model->n_states];
    s->state_id    = model->n_states;
    s->is_safe     = is_safe;
    s->is_absorbing = is_absorbing;
    s->probability = 0.0;

    if (name) {
        strncpy(s->name, name, sizeof(s->name) - 1);
        s->name[sizeof(s->name) - 1] = '\0';
    }

    model->n_states++;
    return s->state_id;
}

int markov_add_transition(iec61508_markov_model_t *model,
                          int from, int to, double rate, const char *label)
{
    if (!model || model->n_transitions >= IEC61508_MARKOV_MAX_STATES * 4) return -1;
    if (from < 0 || from >= model->n_states) return -1;
    if (to < 0 || to >= model->n_states) return -1;
    if (rate < 0.0) return -1;  /* Rates must be non-negative */
    if (from == to) return -1;  /* Self-transitions handled in rate matrix */

    iec61508_markov_transition_t *t = &model->transitions[model->n_transitions];
    t->from_state = from;
    t->to_state   = to;
    t->rate       = rate;
    if (label) {
        strncpy(t->label, label, sizeof(t->label) - 1);
        t->label[sizeof(t->label) - 1] = '\0';
    }

    model->n_transitions++;
    return 0;
}

/* ── Rate Matrix Construction ─────────────────────────────────────────────── */

void markov_build_rate_matrix(iec61508_markov_model_t *model)
{
    if (!model) return;

    int n = model->n_states;

    /* Initialize all entries to zero */
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            model->rate_matrix[i][j] = 0.0;
        }
    }

    /* Populate off-diagonal entries from transitions */
    for (int t = 0; t < model->n_transitions; t++) {
        int i = model->transitions[t].from_state;
        int j = model->transitions[t].to_state;
        model->rate_matrix[i][j] += model->transitions[t].rate;
    }

    /* Set diagonal entries: Q[i][i] = -sum of outgoing rates */
    for (int i = 0; i < n; i++) {
        double sum_out = 0.0;
        for (int j = 0; j < n; j++) {
            if (i != j) sum_out += model->rate_matrix[i][j];
        }
        model->rate_matrix[i][i] = -sum_out;
    }
}

/* ── Steady-State Solver (Gaussian Elimination with Partial Pivoting) ─────── */

int markov_solve_steady_state(iec61508_markov_model_t *model)
{
    if (!model || model->n_states < 1) return -1;

    int n = model->n_states;

    /* Build augmented matrix: first build Q^T, replace last row with 1's */
    double a[IEC61508_MARKOV_MAX_STATES][IEC61508_MARKOV_MAX_STATES + 1];
    memset(a, 0, sizeof(a));

    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            a[i][j] = model->rate_matrix[j][i];  /* Transpose of Q */
        }
        a[i][n] = 0.0; /* b[i] = 0 */
    }

    /* Replace last equation with Σπ_i = 1 */
    for (int j = 0; j < n; j++) {
        a[n - 1][j] = 1.0;
    }
    a[n - 1][n] = 1.0;

    /* Gaussian elimination with partial pivoting */
    for (int col = 0; col < n; col++) {
        /* Find pivot (largest absolute value in current column) */
        int max_row = col;
        double max_val = fabs(a[col][col]);
        for (int row = col + 1; row < n; row++) {
            double abs_val = fabs(a[row][col]);
            if (abs_val > max_val) {
                max_val = abs_val;
                max_row = row;
            }
        }

        /* If pivot is zero, matrix is singular */
        if (max_val < 1.0e-15) {
            return -1;
        }

        /* Swap rows if needed */
        if (max_row != col) {
            for (int j = 0; j <= n; j++) {
                double tmp = a[col][j];
                a[col][j] = a[max_row][j];
                a[max_row][j] = tmp;
            }
        }

        /* Eliminate below */
        for (int row = col + 1; row < n; row++) {
            double factor = a[row][col] / a[col][col];
            for (int j = col; j <= n; j++) {
                a[row][j] -= factor * a[col][j];
            }
        }
    }

    /* Back substitution */
    for (int i = n - 1; i >= 0; i--) {
        double sum = a[i][n];
        for (int j = i + 1; j < n; j++) {
            sum -= a[i][j] * a[j][n];
        }
        a[i][n] = sum / a[i][i];
    }

    /* Copy results to steady_state */
    for (int i = 0; i < n; i++) {
        model->steady_state[i] = a[i][n];
    }

    model->solved = 1;
    return 0;
}

/* ── PFD and PFH from Steady State ────────────────────────────────────────── */

double markov_compute_pfd(const iec61508_markov_model_t *model)
{
    if (!model || !model->solved) return 0.0;

    double pfd = 0.0;
    for (int i = 0; i < model->n_states; i++) {
        /* States that are NOT safe contribute to PFD */
        if (!model->states[i].is_safe) {
            pfd += model->steady_state[i];
        }
    }

    return pfd;
}

double markov_compute_pfh(const iec61508_markov_model_t *model)
{
    if (!model || !model->solved) return 0.0;

    /* PFH is the rate at which the system enters unsafe states.
     * PFH = Σ_{i safe} π_i · Σ_{j unsafe} Q[i][j]
     *
     * i.e., sum of steady-state probabilities of safe states
     * times the sum of transition rates from those states to
     * any unsafe state.
     */
    double pfh = 0.0;
    for (int i = 0; i < model->n_states; i++) {
        if (model->states[i].is_safe) {
            double rate_to_unsafe = 0.0;
            for (int j = 0; j < model->n_states; j++) {
                if (i != j && !model->states[j].is_safe) {
                    rate_to_unsafe += model->rate_matrix[i][j];
                }
            }
            pfh += model->steady_state[i] * rate_to_unsafe;
        }
    }

    return pfh;
}

/* ── Pre-built Architecture Models ────────────────────────────────────────── */

void markov_build_1oo1(iec61508_markov_model_t *model,
                       double lambda_s, double lambda_dd, double lambda_du,
                       double mttr)
{
    if (!model) return;

    markov_model_init(model);

    /* 1oo1 states:
     * S0: OK (safe)
     * S1: Fail Safe (safe - spurious trip)
     * S2: Fail Dangerous Detected (safe - under repair, μ = 1/MTTR)
     * S3: Fail Dangerous Undetected (unsafe - system dead)
     */
    markov_add_state(model, "OK", 1, 0);
    markov_add_state(model, "Fail_Safe", 1, 0);
    markov_add_state(model, "Fail_DD", 1, 0);
    markov_add_state(model, "Fail_DU", 0, 0);

    double mu = (mttr > 0.0) ? (1.0 / mttr) : 1.0e6;
    double mu_pt = 1.0 / 8760.0;  /* Proof test repair rate (1/year → 1/8760 h⁻¹) */

    /* Transitions */
    markov_add_transition(model, 0, 1, lambda_s, "lambda_s");
    markov_add_transition(model, 0, 2, lambda_dd, "lambda_dd");
    markov_add_transition(model, 0, 3, lambda_du, "lambda_du");
    markov_add_transition(model, 1, 0, mu, "mu_s");       /* Safe repair */
    markov_add_transition(model, 2, 0, mu, "mu_0");       /* DD repair */
    markov_add_transition(model, 3, 0, mu_pt, "mu_pt");   /* Proof test reveals DU */
}

void markov_build_1oo2(iec61508_markov_model_t *model,
                       double lambda_s, double lambda_dd, double lambda_du,
                       double beta, double mttr)
{
    if (!model) return;

    markov_model_init(model);

    /* 1oo2 states:
     * S0: Both OK (safe)
     * S1: One fail safe (safe)
     * S2: One fail DD (safe - under repair)
     * S3: One fail DU (safe - latent but the other channel still works)
     * S4: Both fail — system fails dangerously (unsafe)
     * S5: Both fail by common cause (unsafe)
     */
    double mu = (mttr > 0.0) ? (1.0 / mttr) : 1.0e6;

    /* Independent rates */
    double lambda_i_s  = (1.0 - beta) * lambda_s;
    double lambda_i_dd = (1.0 - beta) * lambda_dd;
    double lambda_i_du = (1.0 - beta) * lambda_du;

    /* Common cause rate: only DU CCF matters for PFD */
    double lambda_c_du = beta * lambda_du;

    markov_add_state(model, "Both_OK", 1, 0);
    markov_add_state(model, "One_Fail_S", 1, 0);
    markov_add_state(model, "One_Fail_DD", 1, 0);
    markov_add_state(model, "One_Fail_DU", 1, 0);
    markov_add_state(model, "Both_Fail_Dangerous", 0, 1);
    markov_add_state(model, "CCF_Dangerous", 0, 1);

    /* From S0: Both OK */
    markov_add_transition(model, 0, 1, 2.0 * lambda_i_s, "2·(1-β)·λ_s");  /* Either channel fails safe */
    markov_add_transition(model, 0, 2, 2.0 * lambda_i_dd, "2·(1-β)·λ_dd"); /* Either channel fails DD */
    markov_add_transition(model, 0, 3, 2.0 * lambda_i_du, "2·(1-β)·λ_du"); /* Either channel fails DU */
    markov_add_transition(model, 0, 5, lambda_c_du, "β·λ_du");             /* CCF */

    /* From S1: One fail safe → second channel failure */
    markov_add_transition(model, 1, 0, mu, "μ");  /* Repair of safe channel */
    markov_add_transition(model, 1, 4, lambda_i_dd + lambda_i_du, "λ_d");  /* Second channel fails dangerous */

    /* From S2: One fail DD → repair or second channel failure */
    markov_add_transition(model, 2, 0, mu, "μ");  /* Repair of DD channel */
    markov_add_transition(model, 2, 4, lambda_i_du, "λ_du");  /* Second channel fails DU */

    /* From S3: One fail DU → second channel failure (one DU already latent) */
    markov_add_transition(model, 3, 4, lambda_i_dd + lambda_i_du, "λ_d");  /* Second fails */

    /* Repair from failed states (discovered by demand/proof test) */
    markov_add_transition(model, 4, 0, mu, "μ_repair");   /* Both failed → full repair */
    markov_add_transition(model, 5, 0, mu, "μ_repair");   /* CCF → full repair */
}

void markov_build_2oo3(iec61508_markov_model_t *model,
                       double lambda_s, double lambda_dd, double lambda_du,
                       double beta, double mttr)
{
    if (!model) return;

    markov_model_init(model);

    /* 2oo3 states — 3-channel TMR with 2-out-of-3 voting:
     * S0: All 3 OK (safe)
     * S1: 1 channel fail safe — 2 healthy remain (safe)
     * S2: 1 channel fail DD — 2 healthy remain (safe, under repair)
     * S3: 1 channel fail DU — 2 healthy remain (safe, latent)
     * S4: 2 channels fail — system fails dangerously (unsafe)
     * S5: CCF causes ≥2 channels to fail (unsafe)
     */
    double mu = (mttr > 0.0) ? (1.0 / mttr) : 1.0e6;

    double lambda_ind = (1.0 - beta);

    markov_add_state(model, "All_OK", 1, 0);
    markov_add_state(model, "1_Fail_S", 1, 0);
    markov_add_state(model, "1_Fail_DD", 1, 0);
    markov_add_state(model, "1_Fail_DU", 1, 0);
    markov_add_state(model, "2_Fail_Dangerous", 0, 1);
    markov_add_state(model, "CCF_Dangerous", 0, 1);

    /* From S0: any of 3 channels fails */
    markov_add_transition(model, 0, 1, 3.0 * lambda_ind * lambda_s, "3·(1-β)·λ_s");
    markov_add_transition(model, 0, 2, 3.0 * lambda_ind * lambda_dd, "3·(1-β)·λ_dd");
    markov_add_transition(model, 0, 3, 3.0 * lambda_ind * lambda_du, "3·(1-β)·λ_du");
    markov_add_transition(model, 0, 5, beta * lambda_du, "β·λ_du");

    /* From S1 (1 safe failed): repair or second failure */
    markov_add_transition(model, 1, 0, mu, "μ");
    markov_add_transition(model, 1, 4, 2.0 * lambda_ind * (lambda_dd + lambda_du), "2·(1-β)·λ_d");

    /* From S2 (1 DD failed): repair or second failure */
    markov_add_transition(model, 2, 0, mu, "μ");
    markov_add_transition(model, 2, 4, 2.0 * lambda_ind * lambda_du, "2·(1-β)·λ_du");

    /* From S3 (1 DU latent): second failure → loss */
    markov_add_transition(model, 3, 4, 2.0 * lambda_ind * (lambda_dd + lambda_du), "2·(1-β)·λ_d");

    /* Repair from failed states (discovered by demand/proof test) */
    markov_add_transition(model, 4, 0, mu, "μ_repair");   /* 2 failed → full repair */
    markov_add_transition(model, 5, 0, mu, "μ_repair");   /* CCF → full repair */
}

/* ── Proof Test Effect ───────────────────────────────────────────────────── */

void markov_apply_proof_test(iec61508_markov_model_t *model)
{
    if (!model || !model->solved) return;

    /* After a proof test, all undetected dangerous failures are revealed
     * and repaired. In the Markov model, this means:
     *   - All probability in states representing undetected dangerous
     *     failures is moved to the "fully OK" state (state 0).
     *   - States with only detected failures are unaffected (already under repair).
     */

    double recovered_prob = 0.0;

    for (int i = 0; i < model->n_states; i++) {
        /* States that are not safe AND not absorbing represent
         * degraded but not yet failed states with undetected failures */
        if (!model->states[i].is_safe && !model->states[i].is_absorbing) {
            /* Check if this state has a transition path from OK
             * via undetected dangerous failures */
            recovered_prob += model->steady_state[i];
            model->steady_state[i] = 0.0;
        }
    }

    /* Add recovered probability back to the fully OK state (state 0) */
    if (model->n_states > 0 && model->states[0].is_safe) {
        model->steady_state[0] += recovered_prob;
    }
}

/* ── Model Validation ─────────────────────────────────────────────────────── */

int markov_validate(const iec61508_markov_model_t *model)
{
    if (!model) return 0;
    if (model->n_states < 1) return 0;
    if (model->n_states > IEC61508_MARKOV_MAX_STATES) return 0;

    /* Check that every transition references valid states */
    for (int t = 0; t < model->n_transitions; t++) {
        if (model->transitions[t].from_state >= model->n_states ||
            model->transitions[t].to_state >= model->n_states) {
            return 0;
        }
        if (model->transitions[t].rate < 0.0) return 0;
    }

    /* Check that rate matrix rows sum to zero (within tolerance) */
    double tol = 1.0e-10;
    for (int i = 0; i < model->n_states; i++) {
        double row_sum = 0.0;
        for (int j = 0; j < model->n_states; j++) {
            row_sum += model->rate_matrix[i][j];
        }
        if (fabs(row_sum) > tol) return 0;
    }

    return 1;
}