#ifndef SIS_ARCH_MARKOV_H
#define SIS_ARCH_MARKOV_H
#include "sis_arch_voting.h"
typedef struct { int n_states; double **Q; double **P; bool computed; } MarkovModel;
typedef struct { int state_fault_free; int state_degraded_1; int state_degraded_2;
    int state_failed_dangerous; int state_failed_safe; int n_states;
    double p_fault_free; double p_degraded_1; double p_degraded_2;
    double p_failed_dangerous; double p_failed_safe; } Markov1oo2States;
typedef struct { int state_ok; int state_1_du; int state_2_du; int state_1_safe;
    int state_2_safe; int state_ccf_du; int state_failed; int n_states;
    double p_ok; double p_1_du; double p_2_du; double p_1_safe;
    double p_2_safe; double p_ccf_du; double p_failed; } Markov2oo3States;
MarkovModel *markov_create(int n_states);
void markov_free(MarkovModel *m);
void markov_set_rate(MarkovModel *m, int from, int to, double rate);
void markov_build_generator(MarkovModel *m);
void markov_solve_steady_state(MarkovModel *m, double *pi_out);
void markov_transient(MarkovModel *m, double t, double *pi0, double *pi_t_out);
double markov_pfd_from_probs(const double *pi, int n, const int *failed, int nf);
double markov_str_from_probs(const double *pi, const double *safe_rates, int n);
double markov_pfd_1oo2(double ldu, double ldd, double beta, double mud, double t1);
double markov_pfd_2oo3(double ldu, double ldd, double beta, double mud, double t1);
double markov_str_1oo2(double ls, double ldu, double beta, double mus);
double markov_str_2oo3(double ls, double ldu, double beta, double mus, double mttr);
MarkovModel *markov_build_1oo1(double ldu, double ldd, double mud, double pr);
MarkovModel *markov_build_1oo2_model(double ldu, double ldd, double ls, double beta, double mud, double mus, double pr);
MarkovModel *markov_build_2oo3_model(double ldu, double ldd, double ls, double beta, double mud, double mus, double pr);
int markov_verify_model(const MarkovModel *m, double tol);
void markov_print_transition_matrix(const MarkovModel *m);
#endif
