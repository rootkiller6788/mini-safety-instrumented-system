#ifndef SIS_ARCH_SPURIOUS_TRIP_H
#define SIS_ARCH_SPURIOUS_TRIP_H
#include "sis_arch_voting.h"
typedef enum { STR_FORMULA_SIMPLIFIED = 0, STR_FORMULA_IEC_FULL = 1, STR_FORMULA_MARKOV = 2 } STRFormulaType;
typedef struct {
    double str; double mttfs; double str_contrib_common_cause;
    double str_contrib_independent; double availability_loss_due_to_str;
    double annual_spurious_trips; double mean_downtime_per_trip_hours;
} STRResult;
typedef struct {
    double lambda_s; double lambda_du; double lambda_dd; double beta;
    double mttr_hours; double t1_hours; double restart_time_hours;
    double production_loss_per_hour; int n_channels; int m_threshold;
} STRParams;
double str_1oo1(double lambda_s);
double str_1oo2(double lambda_s, double beta);
double str_2oo2(double lambda_s);
double str_2oo3(double lambda_s, double beta, double mttr_hours);
double str_2oo4(double lambda_s, double beta, double mttr_hours);
double str_3oo4(double lambda_s, double beta, double mttr_hours);
double str_moon_general(const STRParams *params);
STRResult str_calculate_full(const STRParams *params, STRFormulaType formula);
double str_cost_annual(const STRParams *params, double cost_per_trip);
double str_optimal_architecture_for_availability(double ls, double ldu, double beta,
    double mttr, double target_avail, const VotingTopology **candidates, int n);
double availability_impact_of_str(double str, double restart_hours);
double compute_str_reduction_from_diagnostics(double str_base, double dc, double pti);
#endif
