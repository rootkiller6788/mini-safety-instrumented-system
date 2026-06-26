/*
 * sis_prooftest_coverage.h ? Proof Test Coverage Analysis
 * Reference: IEC 61508-6:2010 B.3.3, ISA-TR84.00.02-2015 Part 3
 *
 * Proof Test Coverage (PTC) is the fraction of dangerous undetected
 * failures that are revealed by a proof test. PTC < 100% means some
 * failures persist across tests, accumulating over the SIF lifetime.
 *
 * PTC depends on:
 *   - Test procedure thoroughness
 *   - Access to components (online vs offline)
 *   - Technician skill and training
 *   - Test equipment accuracy
 *   - Component design (testability)
 *
 * The effective PFD_avg with imperfect coverage:
 *   PFD_avg = PTC * lambda_du * TI / 2
 *           + (1-PTC) * lambda_du * T_lifetime / 2
 *
 * Where T_lifetime is the equipment lifetime (typically 15-20 years).
 * The (1-PTC) term represents unrevealed failures that accumulate
 * over the entire mission life.
 */
#ifndef SIS_PROOFTEST_COVERAGE_H
#define SIS_PROOFTEST_COVERAGE_H

#include "sis_prooftest_core.h"
#include "sis_sif_verify.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Component-level coverage factors */
typedef struct {
    char    component_name[64];
    double  inherent_coverage;
    double  accessibility_factor;
    double  test_equipment_factor;
    double  technician_skill_factor;
    double  component_testability;
    double  calculated_ptc;
} sis_ptc_component_t;

/* Coverage model for a subsystem */
#define PTC_MAX_COMPONENTS 32
typedef struct {
    sis_subsystem_type_t     subsystem_type;
    int                      n_components;
    sis_ptc_component_t      components[PTC_MAX_COMPONENTS];
    double                   weighted_ptc;
    double                   uncertainty_ptc;
    double                   lower_confidence_ptc;
    double                   upper_confidence_ptc;
} sis_ptc_subsystem_t;

/* Sensitivity analysis */
typedef struct {
    double    lambda_du_sensitivity;
    double    ti_sensitivity;
    double    ptc_sensitivity;
    double    lifetime_sensitivity;
    double    most_influential_parameter;
    int       parameter_index;
} sis_ptc_sensitivity_t;

/* Coverage verification */
typedef struct {
    double    pfd_with_perfect_coverage;
    double    pfd_with_actual_coverage;
    double    pfd_increase_percent;
    double    sil_margin_before;
    double    sil_margin_after;
    int       sil_still_achieved;
    double    required_ptc_minimum;
} sis_ptc_verification_t;

/* API */
void   ptc_component_init(sis_ptc_component_t *comp, const char *name);
void   ptc_component_set_factors(sis_ptc_component_t *comp,
                                  double inherent, double access,
                                  double equip, double skill);
double ptc_component_calculate(sis_ptc_component_t *comp);
void   ptc_subsystem_init(sis_ptc_subsystem_t *sub,
                            sis_subsystem_type_t type);
int    ptc_subsystem_add_component(sis_ptc_subsystem_t *sub,
                                    const sis_ptc_component_t *comp);
double ptc_subsystem_weighted(sis_ptc_subsystem_t *sub,
                                const double *failure_weights);
double ptc_subsystem_uncertainty(sis_ptc_subsystem_t *sub,
                                   double confidence_level);
double ptc_effective_pfd(double lambda_du, double ti_h, double ptc,
                           double lifetime_h);
double ptc_minimum_required(double lambda_du, double ti_h,
                               double pfd_target, double lifetime_h);
void   ptc_sensitivity_analyze(sis_ptc_sensitivity_t *sens,
                                 double lambda_du, double ti_h,
                                 double ptc, double lifetime_h,
                                 double delta_percent);
void   ptc_verify_coverage(const sis_verify_subsystem_t *sub,
                             sis_ptc_verification_t *verif);
double ptc_overall_system(const sis_ptc_subsystem_t *sensor,
                            const sis_ptc_subsystem_t *logic,
                            const sis_ptc_subsystem_t *final);
void   ptc_sensitivity_init(sis_ptc_sensitivity_t *sens);
void   ptc_verification_init(sis_ptc_verification_t *verif);

#ifdef __cplusplus
}
#endif

#endif /* SIS_PROOFTEST_COVERAGE_H */
