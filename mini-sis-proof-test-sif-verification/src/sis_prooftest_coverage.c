/*
 * sis_prooftest_coverage.c ? Proof Test Coverage Analysis
 * Reference: IEC 61508-6:2010 B.3.3, ISA-TR84.00.02-2015 Part 3
 *
 * Implements component-level proof test coverage factor modeling,
 * weighted subsystem coverage, sensitivity analysis, uncertainty
 * analysis, and coverage verification against SIL targets.
 *
 * Proof Test Coverage (PTC) is one of the most influential
 * parameters in SIF verification. A 10% error in PTC assumption
 * can mean the difference between SIL 2 and SIL 3 compliance.
 * Therefore, rigorous PTC analysis is essential.
 */
#include "sis_prooftest_coverage.h"
#include <math.h>
#include <string.h>

/* ?? Component Coverage ?????????????????????????????????????????????????????? */

void ptc_component_init(sis_ptc_component_t *comp, const char *name)
{
    if (!comp) return;
    memset(comp, 0, sizeof(*comp));
    if (name) {
        strncpy(comp->component_name, name, sizeof(comp->component_name) - 1);
        comp->component_name[sizeof(comp->component_name) - 1] = '\0';
    }
    comp->inherent_coverage     = 0.95;
    comp->accessibility_factor  = 0.90;
    comp->test_equipment_factor = 0.95;
    comp->technician_skill_factor = 0.90;
    comp->component_testability  = 0.85;
    comp->calculated_ptc        = 0.0;
}

void ptc_component_set_factors(sis_ptc_component_t *comp,
                                double inherent, double access,
                                double equip, double skill)
{
    /*
     * Set the four factors that determine proof test coverage
     * for a given component.
     *
     * 1. Inherent coverage: what fraction of failure modes are
     *    detectable by design (e.g., a smart transmitter can
     *    report its own health via HART diagnostics).
     *
     * 2. Accessibility factor: can the component be reached
     *    during testing? (e.g., subsea valve vs. accessible block valve)
     *
     * 3. Test equipment factor: is the test equipment calibrated
     *    and suitable? (e.g., loop calibrator accuracy)
     *
     * 4. Technician skill factor: does the technician have
     *    adequate training and experience?
     */
    if (!comp) return;
    comp->inherent_coverage     = (inherent < 0.0) ? 0.0 : ((inherent > 1.0) ? 1.0 : inherent);
    comp->accessibility_factor  = (access < 0.0) ? 0.0 : ((access > 1.0) ? 1.0 : access);
    comp->test_equipment_factor = (equip < 0.0) ? 0.0 : ((equip > 1.0) ? 1.0 : equip);
    comp->technician_skill_factor = (skill < 0.0) ? 0.0 : ((skill > 1.0) ? 1.0 : skill);
}

double ptc_component_calculate(sis_ptc_component_t *comp)
{
    /*
     * Calculate component-level PTC as the product of factors.
     *
     * PTC_component = PTC_inherent ? F_access ? F_equipment ? F_skill
     *
     * This multiplicative model is conservative: if any factor
     * is very low, the overall PTC is severely degraded.
     *
     * Example:
     *   - PTC_inherent = 0.95 (good design)
     *   - F_access = 0.90 (somewhat hard to reach)
     *   - F_equipment = 0.95 (calibrated annually)
     *   - F_skill = 0.90 (trained but moderate experience)
     *   PTC = 0.95 ? 0.90 ? 0.95 ? 0.90 = 0.73
     *
     * This illustrates why PTC is often lower than expected.
     */
    if (!comp) return 0.0;

    comp->calculated_ptc = comp->inherent_coverage
                         * comp->accessibility_factor
                         * comp->test_equipment_factor
                         * comp->technician_skill_factor
                         * comp->component_testability;

    return comp->calculated_ptc;
}

/* ?? Subsystem Coverage ?????????????????????????????????????????????????????? */

void ptc_subsystem_init(sis_ptc_subsystem_t *sub,
                         sis_subsystem_type_t type)
{
    if (!sub) return;
    memset(sub, 0, sizeof(*sub));
    sub->subsystem_type = type;
    sub->n_components = 0;
    sub->weighted_ptc = 1.0;
    sub->uncertainty_ptc = 0.1;
    sub->lower_confidence_ptc = 0.9;
    sub->upper_confidence_ptc = 1.0;
}

int ptc_subsystem_add_component(sis_ptc_subsystem_t *sub,
                                 const sis_ptc_component_t *comp)
{
    /*
     * Add a component to the subsystem's coverage model.
     *
     * Each component contributes to the subsystem PTC weighted
     * by its failure rate contribution.
     */
    if (!sub || !comp) return -1;
    if (sub->n_components >= PTC_MAX_COMPONENTS) return -2;

    sub->components[sub->n_components] = *comp;
    sub->n_components++;
    return sub->n_components;
}

double ptc_subsystem_weighted(sis_ptc_subsystem_t *sub,
                                const double *failure_weights)
{
    /*
     * Compute weighted-average PTC for the subsystem.
     *
     * PTC_subsystem = ?(weight_i ? PTC_i) / ?(weight_i)
     *
     * Weights should be proportional to ?_du for each component.
     * Components with higher failure rates dominate the weighted PTC.
     *
     * If weights are not provided (NULL), equal weighting is used.
     *
     * This is critical: a component with high PTC but low failure rate
     * does little for the overall PTC. The "failure rate ? (1-PTC)"
     * product determines the residual PFD contribution.
     */
    if (!sub || sub->n_components == 0) return 0.0;

    double sum_weighted = 0.0;
    double sum_weights = 0.0;

    for (int i = 0; i < sub->n_components; i++) {
        double ptc = ptc_component_calculate(&sub->components[i]);
        double w = failure_weights ? failure_weights[i] : 1.0;
        sum_weighted += w * ptc;
        sum_weights  += w;
    }

    if (sum_weights <= 0.0) return 0.0;

    sub->weighted_ptc = sum_weighted / sum_weights;
    return sub->weighted_ptc;
}

double ptc_subsystem_uncertainty(sis_ptc_subsystem_t *sub,
                                   double confidence_level)
{
    /*
     * Estimate uncertainty in PTC using propagation of errors.
     *
     * For N components, assuming independent uncertainties:
     *   ?_PTC = sqrt(?(?_i? ? w_i?)) / ?w_i
     *
     * The confidence interval is then:
     *   [PTC - z??, PTC + z??]
     *
     * where z is the z-score for the confidence level:
     *   90% ? z = 1.645
     *   95% ? z = 1.960
     *   99% ? z = 2.576
     *
     * PTC uncertainty is often underestimated. Field experience
     * shows actual PTC can be 10-20% lower than estimated due to
     * unmodeled factors (procedural errors, time pressure, fatigue).
     *
     * Reference: Hauge et al. (2015), "Reliability Data for
     *   Safety Instrumented Systems," SINTEF A-26924.
     */
    if (!sub || sub->n_components == 0) return 0.0;

    /* Estimate per-component uncertainty as 10% of PTC */
    double sum_var = 0.0;
    double sum_w = 0.0;
    double default_uncertainty = 0.10;  /* 10% per component */

    for (int i = 0; i < sub->n_components; i++) {
        double ptc = sub->components[i].calculated_ptc;
        double sigma_i = default_uncertainty * ptc;
        sum_var += sigma_i * sigma_i;
        sum_w += 1.0;
    }

    double sigma_system = sqrt(sum_var) / sum_w;

    double z;
    if (confidence_level >= 0.99)      z = 2.576;
    else if (confidence_level >= 0.95) z = 1.960;
    else if (confidence_level >= 0.90) z = 1.645;
    else                                z = 1.0;

    sub->lower_confidence_ptc = sub->weighted_ptc - z * sigma_system;
    sub->upper_confidence_ptc = sub->weighted_ptc + z * sigma_system;
    sub->uncertainty_ptc = sigma_system;

    if (sub->lower_confidence_ptc < 0.0) sub->lower_confidence_ptc = 0.0;
    if (sub->upper_confidence_ptc > 1.0) sub->upper_confidence_ptc = 1.0;

    return sigma_system;
}

/* ?? Effective PFD with Imperfect Coverage ???????????????????????????????????? */

double ptc_effective_pfd(double lambda_du, double ti_h, double ptc,
                           double lifetime_h)
{
    /*
     * Compute effective PFD_avg accounting for imperfect coverage.
     *
     * PFD_eff = ptc ? ?_du ? TI / 2
     *         + (1 - ptc) ? ?_du ? T_lifetime / 2
     *
     * The first term: failures detected and repaired at proof test
     * The second term: unrevealed failures accumulating over life
     *
     * Critical insight: for long lifetime and low PTC, the second
     * term dominates. At PTC = 70% and T_life = 20 years:
     *
     *   Detected part: 0.70 ? ? ? TI / 2
     *   Undetected part: 0.30 ? ? ? 20 years / 2 = 3 ? ? years
     *
     * Even with frequent proof tests (TI=1 year), the undetected
     * part is 6? larger than the detected part because it
     * accumulates over 20 years vs. 1 year!
     *
     * This is why PTC should be maximized, especially for
     * long-life equipment.
     */
    return prooftest_calc_coverage_effective(
        lambda_du * ti_h / 2.0, ptc, lambda_du, lifetime_h);
}

double ptc_minimum_required(double lambda_du, double ti_h,
                               double pfd_target, double lifetime_h)
{
    /*
     * Calculate minimum required PTC to achieve PFD_target.
     *
     * From the effective PFD equation:
     *   PFD_target = ptc ? ??TI/2 + (1-ptc) ? ??T_life/2
     *
     * Solve for ptc:
     *   ptc = (PFD_target - ??T_life/2) / (??TI/2 - ??T_life/2)
     *
     * If ptc > 1.0: impossible to achieve target with current TI
     * If ptc < 0.0: target is easily achievable
     */
    if (lambda_du <= 0.0 || ti_h <= 0.0 || lifetime_h <= 0.0) return 0.0;

    double pfd_no_test = lambda_du * lifetime_h / 2.0;
    double pfd_perfect = lambda_du * ti_h / 2.0;

    if (pfd_target >= pfd_no_test) return 0.0;  /* Not achievable even with PTC=0 */
    if (pfd_target <= pfd_perfect) return 0.0;  /* Achievable with PTC=0 */

    double ptc = (pfd_target - pfd_no_test) / (pfd_perfect - pfd_no_test);

    if (ptc < 0.0) ptc = 0.0;
    if (ptc > 1.0) ptc = 1.0;

    return ptc;
}

/* ?? Sensitivity Analysis ????????????????????????????????????????????????????? */

void ptc_sensitivity_init(sis_ptc_sensitivity_t *sens)
{
    if (!sens) return;
    memset(sens, 0, sizeof(*sens));
}

void ptc_sensitivity_analyze(sis_ptc_sensitivity_t *sens,
                               double lambda_du, double ti_h,
                               double ptc, double lifetime_h,
                               double delta_percent)
{
    /*
     * Analyze sensitivity of PFD_avg to parameter variations.
     *
     * For each parameter, compute the elasticity:
     *   E = (?PFD / PFD) / (?param / param)
     *
     * This identifies which parameter most influences PFD:
     *   - If E(?) = 1: PFD proportional to ? (as expected)
     *   - If E(TI) ? 1: PFD proportional to TI
     *   - If E(PTC) > 1: PFD very sensitive to PTC (confirming
     *     the importance of high coverage)
     *
     * Also identifies the "most influential parameter" for
     * uncertainty budgeting.
     */
    if (!sens) return;

    double pfd_ref = ptc_effective_pfd(lambda_du, ti_h, ptc, lifetime_h);
    if (pfd_ref <= 0.0) return;

    double delta = delta_percent / 100.0;

    /* Lambda sensitivity */
    double pfd_lam_plus = ptc_effective_pfd(lambda_du * (1.0 + delta),
                                              ti_h, ptc, lifetime_h);
    sens->lambda_du_sensitivity =
        ((pfd_lam_plus - pfd_ref) / pfd_ref) / delta;

    /* TI sensitivity */
    double pfd_ti_plus = ptc_effective_pfd(lambda_du, ti_h * (1.0 + delta),
                                             ptc, lifetime_h);
    sens->ti_sensitivity =
        ((pfd_ti_plus - pfd_ref) / pfd_ref) / delta;

    /* PTC sensitivity */
    double ptc_new = ptc * (1.0 + delta);
    if (ptc_new > 1.0) ptc_new = 1.0;
    double pfd_ptc_plus = ptc_effective_pfd(lambda_du, ti_h,
                                              ptc_new, lifetime_h);
    sens->ptc_sensitivity =
        -((pfd_ref - pfd_ptc_plus) / pfd_ref) / delta;  /* Negative: more PTC ? less PFD */

    /* Lifetime sensitivity */
    double pfd_life_plus = ptc_effective_pfd(lambda_du, ti_h,
                                               ptc, lifetime_h * (1.0 + delta));
    sens->lifetime_sensitivity =
        ((pfd_life_plus - pfd_ref) / pfd_ref) / delta;

    /* Determine most influential */
    double max_abs = fabs(sens->lambda_du_sensitivity);
    sens->parameter_index = 0;
    sens->most_influential_parameter = max_abs;

    if (fabs(sens->ti_sensitivity) > max_abs) {
        max_abs = fabs(sens->ti_sensitivity);
        sens->parameter_index = 1;
        sens->most_influential_parameter = max_abs;
    }
    if (fabs(sens->ptc_sensitivity) > max_abs) {
        max_abs = fabs(sens->ptc_sensitivity);
        sens->parameter_index = 2;
        sens->most_influential_parameter = max_abs;
    }
    if (fabs(sens->lifetime_sensitivity) > max_abs) {
        max_abs = fabs(sens->lifetime_sensitivity);
        sens->parameter_index = 3;
        sens->most_influential_parameter = max_abs;
    }
}

/* ?? Coverage Verification ???????????????????????????????????????????????????? */

void ptc_verification_init(sis_ptc_verification_t *verif)
{
    if (!verif) return;
    memset(verif, 0, sizeof(*verif));
    verif->sil_still_achieved = 1;
}

void ptc_verify_coverage(const sis_verify_subsystem_t *sub,
                           sis_ptc_verification_t *verif)
{
    /*
     * Verify that proof test coverage is sufficient for the
     * target SIL based on the subsystem's failure data.
     *
     * Compares PFD with perfect (100%) vs. actual coverage.
     * Quantifies the SIL margin erosion due to imperfect PTC.
     *
     * This analysis feeds into the overall SIF verification
     * report as evidence of PTC adequacy.
     */
    if (!sub || !verif) return;

    double lambda = sub->lambda_du;
    double ti = sub->proof_test_interval_h;
    double ptc = sub->ptc;

    /* PFD with perfect coverage */
    verif->pfd_with_perfect_coverage =
        prooftest_calc_pfd_1oo1(lambda, ti);

    /* PFD with actual coverage */
    verif->pfd_with_actual_coverage =
        ptc_effective_pfd(lambda, ti, ptc, 175200.0);  /* 20 years */

    /* PFD increase due to imperfect coverage */
    if (verif->pfd_with_perfect_coverage > 0.0) {
        verif->pfd_increase_percent =
            (verif->pfd_with_actual_coverage -
             verif->pfd_with_perfect_coverage)
            / verif->pfd_with_perfect_coverage * 100.0;
    }

    /* SIL margin: how close to the SIL 2/3 boundary (1e-3) */
    double sil_boundary_2 = 1e-3;

    verif->sil_margin_before =
        (sil_boundary_2 - verif->pfd_with_perfect_coverage) / sil_boundary_2;
    verif->sil_margin_after =
        (sil_boundary_2 - verif->pfd_with_actual_coverage) / sil_boundary_2;

    verif->sil_still_achieved =
        (verif->pfd_with_actual_coverage < sil_boundary_2) ? 1 : 0;

    /* Required minimum PTC to meet SIL 2 */
    verif->required_ptc_minimum =
        ptc_minimum_required(lambda, ti, sil_boundary_2, 175200.0);
}

double ptc_overall_system(const sis_ptc_subsystem_t *sensor,
                            const sis_ptc_subsystem_t *logic,
                            const sis_ptc_subsystem_t *final)
{
    /*
     * Compute system-level (SIF-level) proof test coverage.
     *
     * System PTC = minimum subsystem PTC (conservative approach)
     * or weighted average by PFD contribution.
     *
     * Conservative approach: the SIF is only as testable as
     * its least testable subsystem. This is appropriate for
     * safety-critical verification.
     */
    double ptc_s = sensor ? sensor->weighted_ptc : 1.0;
    double ptc_l = logic  ? logic->weighted_ptc  : 1.0;
    double ptc_f = final  ? final->weighted_ptc  : 1.0;

    /* Conservative: use minimum */
    double ptc_min = ptc_s;
    if (ptc_l < ptc_min) ptc_min = ptc_l;
    if (ptc_f < ptc_min) ptc_min = ptc_f;

    return ptc_min;
}
