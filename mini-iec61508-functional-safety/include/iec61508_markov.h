/*
 * iec61508_markov.h — Markov Model for Safety Integrity Analysis
 * Reference: IEC 61508-6:2010, Annex B (Markov approach)
 *
 * Markov models provide a rigorous framework for analyzing the reliability
 * and safety of SIF architectures. Unlike simplified formulas, Markov models
 * can handle:
 *   - Multiple failure modes (safe/dangerous, detected/undetected)
 *   - Repair transitions (MTTR effects)
 *   - Common cause failures (beta factor)
 *   - Proof test effects (periodic restoration)
 *   - Diagnostic test intervals
 *
 * State transitions are governed by failure rates λ and repair rates μ = 1/MTTR.
 *
 * Example: 1oo2 Markov model states
 *   S0: Both channels OK
 *   S1: One channel failed safe (spurious trip risk)
 *   S2: One channel failed dangerous detected (under repair)
 *   S3: One channel failed dangerous undetected (latent)
 *   S4: Both channels failed (loss of safety — absorbing for PFD)
 */

#ifndef IEC61508_MARKOV_H
#define IEC61508_MARKOV_H

#include "iec61508_pfd.h"

#ifdef __cplusplus
extern "C" {
#endif

#define IEC61508_MARKOV_MAX_STATES 32

/* ── Markov State ─────────────────────────────────────────────────────────── */
typedef struct {
    int     state_id;
    char    name[64];
    int     is_safe;            /* 1 if state is safe (EUC in safe state) */
    int     is_absorbing;       /* 1 if absorbing state */
    double  probability;        /* Steady-state or transient probability */
} iec61508_markov_state_t;

/* ── Transition ───────────────────────────────────────────────────────────── */
typedef struct {
    int     from_state;
    int     to_state;
    double  rate;               /* Transition rate [h⁻¹] (λ or μ) */
    char    label[32];          /* e.g., "λ_du", "μ_0", "β·λ_du" */
} iec61508_markov_transition_t;

/* ── Markov Model ─────────────────────────────────────────────────────────── */
typedef struct {
    iec61508_markov_state_t     states[IEC61508_MARKOV_MAX_STATES];
    iec61508_markov_transition_t transitions[IEC61508_MARKOV_MAX_STATES * 4];
    int     n_states;
    int     n_transitions;
    double  rate_matrix[IEC61508_MARKOV_MAX_STATES][IEC61508_MARKOV_MAX_STATES];
    double  steady_state[IEC61508_MARKOV_MAX_STATES];
    int     solved;
} iec61508_markov_model_t;

/* ── API ──────────────────────────────────────────────────────────────────── */

/**
 * markov_model_init — Initialize empty Markov model.
 * Complexity: O(1).
 */
void markov_model_init(iec61508_markov_model_t *model);

/**
 * markov_add_state — Add a state to the Markov model.
 * Complexity: O(1).
 *
 * @return state_id on success, -1 if model full
 */
int markov_add_state(iec61508_markov_model_t *model,
                     const char *name, int is_safe, int is_absorbing);

/**
 * markov_add_transition — Add a transition between states.
 * Complexity: O(1).
 *
 * @return 0 on success, -1 on error
 */
int markov_add_transition(iec61508_markov_model_t *model,
                          int from, int to, double rate, const char *label);

/**
 * markov_build_rate_matrix — Construct the Q-matrix (transition rate matrix).
 * Diagonal entries Q[i][i] = -sum(Q[i][j]) for j ≠ i.
 * Complexity: O(n²).
 */
void markov_build_rate_matrix(iec61508_markov_model_t *model);

/**
 * markov_solve_steady_state — Solve for steady-state probabilities πQ = 0.
 * Uses Gaussian elimination with normalization Σπ_i = 1.
 * For small state spaces (≤32 states), this is exact.
 * Complexity: O(n³) for Gaussian elimination.
 *
 * @return 0 on success, -1 if singular or no solution
 */
int markov_solve_steady_state(iec61508_markov_model_t *model);

/**
 * markov_compute_pfd — Compute PFD_avg from steady-state probabilities.
 * PFD_avg = sum of probabilities of all states where safety is lost.
 *   PFD = Σ p_i  for all i where !states[i].is_safe
 * Complexity: O(n).
 */
double markov_compute_pfd(const iec61508_markov_model_t *model);

/**
 * markov_compute_pfh — Compute PFH from steady-state probabilities.
 * PFH is the rate of entering the hazardous state per hour.
 * Complexity: O(n).
 */
double markov_compute_pfh(const iec61508_markov_model_t *model);

/**
 * markov_build_1oo1 — Build Markov model for 1oo1 architecture.
 * States: OK → Fail_Safe, OK → Fail_Dangerous_Detected,
 *         OK → Fail_Dangerous_Undetected
 * Complexity: O(1).
 */
void markov_build_1oo1(iec61508_markov_model_t *model,
                       double lambda_s, double lambda_dd, double lambda_du,
                       double mttr);

/**
 * markov_build_1oo2 — Build Markov model for 1oo2 architecture.
 * Includes common cause (beta factor) transitions.
 * States: both OK; one failed safe/detected/undetected; both failed (absorbing).
 * Complexity: O(1).
 */
void markov_build_1oo2(iec61508_markov_model_t *model,
                       double lambda_s, double lambda_dd, double lambda_du,
                       double beta, double mttr);

/**
 * markov_build_2oo3 — Build Markov model for 2oo3 architecture.
 * Complexity: O(1).
 */
void markov_build_2oo3(iec61508_markov_model_t *model,
                       double lambda_s, double lambda_dd, double lambda_du,
                       double beta, double mttr);

/**
 * markov_apply_proof_test — Reset probabilities after a proof test.
 * All undetected dangerous failures are revealed and repaired.
 * Complexity: O(n).
 */
void markov_apply_proof_test(iec61508_markov_model_t *model);

/**
 * markov_validate — Check model consistency (rates non-negative,
 * no orphan states, rate matrix rows sum to zero).
 * Complexity: O(n²).
 *
 * @return 1 if valid, 0 if errors found
 */
int markov_validate(const iec61508_markov_model_t *model);

#ifdef __cplusplus
}
#endif

#endif /* IEC61508_MARKOV_H */
