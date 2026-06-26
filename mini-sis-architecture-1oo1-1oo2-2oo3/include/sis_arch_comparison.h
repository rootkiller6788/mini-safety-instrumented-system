#ifndef SIS_ARCH_COMPARISON_H
#define SIS_ARCH_COMPARISON_H
#include "sis_arch_voting.h"
#include "sis_arch_pfd.h"
typedef enum { COST_HARDWARE=0,COST_INSTALLATION=1,COST_ENGINEERING=2,COST_PROOF_TEST=3,
    COST_MAINTENANCE=4,COST_SPURIOUS_TRIP=5,COST_DOWNTIME=6,COST_NUM } CostComponent;
typedef struct { double costs[COST_NUM]; double lifecycle_years; double interest_rate;
    double inflation_rate; double proof_test_interval_hours; double spurious_trip_rate;
    double spurious_trip_cost_per_event; double downtime_cost_per_hour;
    double n_proof_tests_per_year; } LifecycleCostParams;
typedef struct { double capex; double opex_per_year; double total_lifecycle_cost;
    double npv_total; double annualized_cost; double cost_per_rrf_unit; } LifecycleCostResult;
typedef struct { double pfd_safety; double str_operational; double availability;
    double lifecycle_cost; double engineering_complexity; double maintenance_burden;
    double installation_footprint; double diagnostic_effectiveness; double proof_test_burden; } ArchitectureMetrics;
typedef struct { const VotingTopology *topology; ArchitectureMetrics metrics;
    int rank_safety; int rank_operational; int rank_cost; int rank_overall; } ScoredArchitecture;
double lifecycle_cost_compute(const LifecycleCostParams *p);
LifecycleCostResult lifecycle_cost_full(const LifecycleCostParams *p);
ArchitectureMetrics compute_architecture_metrics(const PFDParams *pfd, const LifecycleCostParams *cost);
void architecture_multi_criteria_decision(ScoredArchitecture *a, int n, double ws, double wo, double wc);
int architecture_select_optimal(const PFDParams *p, int n, SIL_Level t, double cpt);
double compute_architecture_efficiency(const VotingTopology *t, double pfdavg, double cost);
double compute_sil_headroom(const PFDResult *r);
#endif
