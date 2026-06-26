/**
 * sis_arch_pfd.h ¡ª PFD/PFDavg Calculation for MooN Architectures
 */
#ifndef SIS_ARCH_PFD_H
#define SIS_ARCH_PFD_H

#include "sis_arch_voting.h"

/* Demand mode */
typedef enum {
    DEMAND_MODE_LOW        = 0,
    DEMAND_MODE_HIGH       = 1,
    DEMAND_MODE_CONTINUOUS = 2
} DemandMode;

typedef struct {
    double pfdavg;
    double pfh;
    double rrf;
    SIL_Level achieved_sil;
    double str;
    bool sil_met;
} PFDResult;

typedef struct {
    double lambda_du;
    double lambda_dd;
    double lambda_s;
    double beta;
    double t1_hours;
    double mttr_hours;
    double mtbf_hours;
    int n_channels;
    int m_threshold;
} PFDParams;

/* IEC 61508-6 Standard PFDavg Formulas */
double pfd_1oo1(double lambda_du, double t1_hours);
double pfd_1oo2(double lambda_du, double t1_hours, double beta);
double pfd_2oo2(double lambda_du, double t1_hours);
double pfd_2oo3(double lambda_du, double t1_hours, double beta);
double pfd_2oo4(double lambda_du, double t1_hours, double beta);
double pfd_3oo4(double lambda_du, double t1_hours, double beta);
double pfh_1oo1(double lambda_du);
double pfh_1oo2(double lambda_du, double t1_hours, double beta);
double pfh_2oo3(double lambda_du, double t1_hours, double beta);
double pfh_2oo2(double lambda_du);
double pfd_moon_general(const PFDParams *params);
double pfh_moon_general(const PFDParams *params);
PFDResult pfd_calculate_full(const PFDParams *params, SIL_Level target_sil, DemandMode dm);
double pfd_1oo1_imperfect_test(double lambda_du, double t1_hours, double ptc, double t_life);
double pfd_1oo1_time_varying(double lambda_du, double t_hours);
void pfd_1oo2_markov_probs(double lambda_du, double t_hours, double probs_out[3]);
double pfd_1oo2_steady_state(double lambda_du, double mttr_hours, double beta);
double pfd_moon_internal(int m, int n, double lambda_du, double t1, double beta);
double pfd_optimal_proof_test_interval(double lambda_du, double cost_test, double cost_failure);

#endif /* SIS_ARCH_PFD_H */
