#ifndef SIS_ARCH_COMMON_CAUSE_H
#define SIS_ARCH_COMMON_CAUSE_H
#include "sis_arch_voting.h"

typedef enum {
    BETA_DIRECT_ESTIMATE = 0,
    BETA_IEC_61508_CHECKLIST = 1,
    BETA_MGL_METHOD = 2,
    BETA_COUPLING_ANALYSIS = 3
} BetaEstimationMethod;

typedef struct {
    double beta;
    double beta_uncertainty;
    BetaEstimationMethod method;
    int checklist_score;
    double coupling_similarity;
    double coupling_separation;
    double coupling_complexity;
    double coupling_procedure;
    double coupling_training;
    double coupling_environment;
    double coupling_testing;
    double coupling_maintenance;
} BetaEstimate;

typedef struct {
    double temperature_similarity;
    double vibration_similarity;
    double humidity_similarity;
    double emi_similarity;
    double contamination_similarity;
    double supplier_diversity;
    double technology_diversity;
    double age_diversity;
    double maintenance_diversity;
    double physical_separation_m;
    double electrical_isolation;
    double procedural_diversity;
} CouplingFactors;

double beta_from_checklist(int score);
double beta_from_coupling_factors(const CouplingFactors *cf);
double beta_upper_bound_confidence(double beta, int n_events, double confidence);
double beta_lower_bound_confidence(double beta, int n_events, double confidence);
double beta_weighted_average(const BetaEstimate *estimates, int n_estimates);
int iec61508_checklist_score(int physical_separation, int diversity_technology,
                              int diversity_design, int diversity_procedure,
                              int environmental_control, int training_quality,
                              int maintenance_quality, int testing_coverage);
BetaEstimate beta_estimate_comprehensive(const CouplingFactors *cf,
                                          int checklist_score,
                                          double observed_beta, int n_observations);
double compute_beta_effective(double beta_raw, double diagnostic_coverage, int n_channels);
#endif
