/*
 * iec61511_markov.h ? Markov Reliability Models for SIS
 * Reference: IEC 61508-6:2010 Annex B; IEC 61511-1:2016 Annex B
 *
 * Markov models provide time-dependent reliability analysis for SIS.
 * Unlike simplified equations (which assume steady state), Markov
 * models capture transient behavior and complex repair strategies.
 *
 * This implements the multi-phase Markov model for:
 *   1oo1, 1oo2, 2oo3 architectures
 *   With proof test effects modeled as periodic state resets
 *
 * State-space representation:
 *   For a 1oo1 system: 2 states (OK, DEAD)
 *   For a 1oo2 system: 3 states (OK, DEGRADED, DEAD)
 *   For a 2oo3 system: 4 states (OK, 1_FAILED, 2_FAILED, DEAD)
 *
 * Transition rate matrix Q defines state transitions:
 *   dP(t)/dt = P(t) ? Q
 *
 * PFD_avg over interval [0, TI]:
 *   PFD_avg = (1/TI) ? ???? P_dead(t) dt
 */

#ifndef IEC61511_MARKOV_H
#define IEC61511_MARKOV_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ?? Markov State ?????????????????????????????????????????????????????????? */
typedef struct {
    int     id;              /* State identifier (0 = fully OK) */
    char    name[32];        /* State name */
    int     is_absorbing;    /* 1 = absorbing state (failed-dangerous) */
    int     is_degraded;     /* 1 = degraded but still operational */
} iec61511_markov_state_t;

/* ?? Markov Model ?????????????????????????????????????????????????????????? */
typedef struct {
    int                     n_states;       /* Number of states */
    iec61511_markov_state_t *states;         /* Array of states [n_states] */
    double                  **q_matrix;      /* Transition rate matrix [n?n] */
    double                  *p_initial;      /* Initial state probabilities [n] */
    double                  *p_current;      /* Current state probabilities [n] */
    double                  *p_cumulative;   /* Cumulative time in each state */
    double                  time_current;    /* Current model time [h] */
    double                  ti;              /* Proof test interval [h] */
    int                     absorbing_state; /* Index of absorbing (DEAD) state */
} iec61511_markov_model_t;

/* ?? Markov Result ????????????????????????????????????????????????????????? */
typedef struct {
    double  pfd_avg;        /* Average PFD over interval */
    double  pfd_avg_ss;     /* Steady-state PFD (no proof test) */
    double  pfd_at_ti;      /* PFD at end of proof test interval */
    double  mttf_dangerous; /* Mean time to dangerous failure */
    double  availability;   /* Steady-state availability */
    int     converged;      /* 1 if solution converged */
    int     iterations;     /* Number of iterations to converge */
} iec61511_markov_result_t;

/* ?? Markov Model Construction ????????????????????????????????????????????? */

/**
 * iec61511_markov_create ? Allocate and initialize a Markov model.
 * Uses dynamic allocation; caller must free with iec61511_markov_free.
 * Complexity: O(n?) where n = number of states.
 * @param n_states  Number of states
 * @param ti        Proof test interval [h] (0 for steady-state only)
 * @return          Initialized model, or NULL on allocation failure
 */
iec61511_markov_model_t *iec61511_markov_create(int n_states, double ti);

/**
 * iec61511_markov_set_state ? Configure a state by index.
 * Complexity: O(1).
 * @param model        Markov model
 * @param idx          State index
 * @param name         State name
 * @param is_absorbing Is this an absorbing (terminal) state?
 * @param is_degraded  Is this a degraded operating state?
 */
void iec61511_markov_set_state(iec61511_markov_model_t *model, int idx,
                               const char *name, int is_absorbing,
                               int is_degraded);

/**
 * iec61511_markov_set_rate ? Set transition rate from state i to state j.
 * Note: diagonal elements (i=j) are computed automatically.
 * Complexity: O(1).
 * @param model  Markov model
 * @param from   Source state index
 * @param to     Destination state index
 * @param rate   Transition rate [h??]
 */
void iec61511_markov_set_rate(iec61511_markov_model_t *model,
                              int from, int to, double rate);

/**
 * iec61511_markov_set_initial ? Set initial state probability vector.
 * For new systems: p[0] = 1.0 (fully operational).
 * Complexity: O(n).
 * @param model       Markov model
 * @param state_idx   Initial state index
 */
void iec61511_markov_set_initial(iec61511_markov_model_t *model,
                                 int state_idx);

/**
 * iec61511_markov_build_1oo1 ? Build Markov model for 1oo1 architecture.
 * 2 states: OK ? DEAD (?_DU transition).
 * Complexity: O(1).
 * @param model      Pre-allocated model (n_states = 2)
 * @param lambda_du  DU failure rate [h??]
 */
void iec61511_markov_build_1oo1(iec61511_markov_model_t *model,
                                double lambda_du);

/**
 * iec61511_markov_build_1oo2 ? Build Markov model for 1oo2 architecture.
 * 3 states: OK, 1_FAILED, 2_FAILED (DEAD).
 * Includes CCF beta factor.
 * Complexity: O(1).
 * @param model      Pre-allocated model (n_states = 3)
 * @param lambda_du  DU failure rate per channel [h??]
 * @param beta       CCF beta factor [0, 1]
 */
void iec61511_markov_build_1oo2(iec61511_markov_model_t *model,
                                double lambda_du, double beta);

/**
 * iec61511_markov_build_2oo3 ? Build Markov model for 2oo3 architecture.
 * 4 states: OK, 1_FAILED, 2_FAILED, 3_FAILED (DEAD).
 * Includes CCF beta factor.
 * Complexity: O(1).
 * @param model      Pre-allocated model (n_states = 4)
 * @param lambda_du  DU failure rate per channel [h??]
 * @param beta       CCF beta factor [0, 1]
 */
void iec61511_markov_build_2oo3(iec61511_markov_model_t *model,
                                double lambda_du, double beta);

/**
 * iec61511_markov_build_2oo4 ? Build Markov model for 2oo4 architecture.
 * 5 states: OK, 1_FAILED, 2_FAILED, 3_FAILED, 4_FAILED (DEAD).
 * Complexity: O(1).
 * @param model      Pre-allocated model (n_states = 5)
 * @param lambda_du  DU failure rate per channel [h??]
 * @param beta       CCF beta factor [0, 1]
 */
void iec61511_markov_build_2oo4(iec61511_markov_model_t *model,
                                double lambda_du, double beta);

/* ?? Markov Solution ??????????????????????????????????????????????????????? */

/**
 * iec61511_markov_solve_steady_state ? Solve for steady-state probabilities.
 * Uses Gauss-Seidel iteration on the Q matrix.
 * Complexity: O(k?n?) where k = iterations until convergence.
 * @param model     Markov model
 * @param tol       Convergence tolerance
 * @param max_iter  Maximum iterations
 * @return          1 if converged, 0 if max iterations exceeded
 */
int iec61511_markov_solve_steady_state(iec61511_markov_model_t *model,
                                       double tol, int max_iter);

/**
 * iec61511_markov_solve_transient ? Solve transient probabilities to time t
 * using Runge-Kutta 4th order integration.
 * Complexity: O(k?n?) where k = t/dt.
 * @param model     Markov model
 * @param t_end     End time [h]
 * @param dt        Time step [h]
 * @return          Number of steps completed
 */
int iec61511_markov_solve_transient(iec61511_markov_model_t *model,
                                    double t_end, double dt);

/**
 * iec61511_markov_compute_pfd ? Compute PFD_avg from Markov model results.
 * Uses cumulative state probabilities accumulated during transient solution.
 * PFD_avg = cumulative_in_absorbing / total_time.
 * Complexity: O(1).
 * @param model   Markov model (after solving)
 * @param result  Output Markov results
 */
void iec61511_markov_compute_pfd(const iec61511_markov_model_t *model,
                                 iec61511_markov_result_t *result);

/**
 * iec61511_markov_reset ? Reset model to initial state (simulates proof test).
 * Complexity: O(n).
 * @param model   Markov model
 */
void iec61511_markov_reset(iec61511_markov_model_t *model);

/**
 * iec61511_markov_free ? Free all dynamically allocated resources.
 * Complexity: O(n).
 * @param model   Markov model (may be NULL)
 */
void iec61511_markov_free(iec61511_markov_model_t *model);

#ifdef __cplusplus
}
#endif

#endif /* IEC61511_MARKOV_H */
