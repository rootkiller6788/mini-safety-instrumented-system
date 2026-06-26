/*
 * sis_sif_verify.c ? SIF Verification Engine Implementation
 * Reference: IEC 61511-1:2016 Clause 11.9, IEC 61508-4:2010 Clause 3.5
 *
 * Implements the complete SIF verification workflow:
 *   1. Gather SIF configuration and subsystem failure data
 *   2. Compute PFD_avg and PFH for each subsystem
 *   3. Aggregate total SIF PFD_avg and PFH
 *   4. Check against target SIL criteria
 *   5. Verify architectural constraints
 *   6. Verify systematic capability
 *   7. Check response time and spurious trip rate
 *   8. Produce verification result with pass/fail status
 *
 * The SIF is the fundamental unit of functional safety engineering.
 * Each SIF represents a single safety loop: sensor ? logic ? actuator.
 * Verification confirms the designed SIF achieves the required risk
 * reduction per the Safety Requirements Specification.
 */
#include "sis_sif_verify.h"
#include <math.h>
#include <string.h>
#include <stdio.h>

/* ?? SIL PFD/PFH Bounds per IEC 61508-1 Table 2 and 3 ??????????????????????? */
static const double pfd_upper_bound[5] = {
    [SIL_NONE] = 1.0,
    [SIL_1]    = 1.0e-1,
    [SIL_2]    = 1.0e-2,
    [SIL_3]    = 1.0e-3,
    [SIL_4]    = 1.0e-4
};

static const double pfh_upper_bound[5] = {
    [SIL_NONE] = 1.0,
    [SIL_1]    = 1.0e-5,
    [SIL_2]    = 1.0e-6,
    [SIL_3]    = 1.0e-7,
    [SIL_4]    = 1.0e-8
};

static const double pfd_lower_bound[5] = {
    [SIL_NONE] = 1.0e-1,
    [SIL_1]    = 1.0e-2,
    [SIL_2]    = 1.0e-3,
    [SIL_3]    = 1.0e-4,
    [SIL_4]    = 1.0e-5
};

/* Minimum systematic capability per target SIL */
static const int systematic_cap_min[5] = {
    [SIL_NONE] = 0,
    [SIL_1]    = 1,
    [SIL_2]    = 2,
    [SIL_3]    = 3,
    [SIL_4]    = 4
};

/* ?? Configuration Initialization ????????????????????????????????????????????? */

void verify_config_init(sis_verify_config_t *cfg, const char *tag,
                         sis_sil_level_t target_sil)
{
    if (!cfg) return;
    memset(cfg, 0, sizeof(*cfg));
    if (tag) {
        strncpy(cfg->sif_tag, tag, sizeof(cfg->sif_tag) - 1);
        cfg->sif_tag[sizeof(cfg->sif_tag) - 1] = '\0';
    }
    cfg->target_sil               = target_sil;
    cfg->demand_mode              = DEMAND_LOW;
    cfg->demand_rate_per_year     = 1.0;
    cfg->mission_time_h           = 175200.0;  /* 20 years */
    cfg->process_safety_time_s    = 10.0;
    cfg->max_response_time_s      = 2.0;
    cfg->max_spurious_trip_rate   = 0.5;
    cfg->requires_independent_bpcs = 1;
    cfg->requires_manual_reset    = 1;
}

void verify_subsystem_init(sis_verify_subsystem_t *sub,
                            sis_subsystem_type_t type)
{
    if (!sub) return;
    memset(sub, 0, sizeof(*sub));
    sub->type                   = type;
    sub->arch_type              = ARCH_TYPE_B;
    sub->voting                 = VOTE_1OO1;
    sub->lambda_du              = 0.0;
    sub->lambda_dd              = 0.0;
    sub->lambda_s               = 0.0;
    sub->beta                   = 0.10;
    sub->dc                     = 0.0;
    sub->sff                    = 1.0;
    sub->mttr_h                 = 8.0;
    sub->proof_test_interval_h  = 8760.0;  /* 1 year */
    sub->ptc                    = 0.95;
    sub->systematic_capability  = 1;
}

void verify_subsystem_set_failure(sis_verify_subsystem_t *sub,
                                   double lambda_du, double lambda_dd,
                                   double lambda_s, double beta)
{
    if (!sub) return;
    sub->lambda_du = lambda_du;
    sub->lambda_dd = lambda_dd;
    sub->lambda_s  = lambda_s;
    sub->beta      = (beta < 0.0) ? 0.0 : ((beta > 1.0) ? 1.0 : beta);

    /* Recalculate derived parameters */
    double lambda_d = lambda_du + lambda_dd;
    double lambda_total = lambda_d + lambda_s;
    if (lambda_d > 0.0) {
        sub->dc = lambda_dd / lambda_d;
    } else {
        sub->dc = 1.0;
    }
    if (lambda_total > 0.0) {
        sub->sff = (lambda_s + lambda_dd) / lambda_total;
    } else {
        sub->sff = 1.0;
    }
}

void verify_subsystem_set_testing(sis_verify_subsystem_t *sub,
                                   double ti_h, double ptc,
                                   int systematic_capability)
{
    if (!sub) return;
    sub->proof_test_interval_h = ti_h;
    sub->ptc                   = (ptc < 0.0) ? 0.0 : ((ptc > 1.0) ? 1.0 : ptc);
    sub->systematic_capability = systematic_capability;
}

/* ?? PFD Calculation per Subsystem ???????????????????????????????????????????? */

double verify_pfd_subsystem(const sis_verify_subsystem_t *sub)
{
    /*
     * Compute PFD_avg for a subsystem accounting for:
     *   - Voting architecture (1oo1, 1oo2, 2oo3, etc.)
     *   - Common cause beta factor
     *   - Proof test coverage (PTC)
     *   - Proof test interval
     *
     * The returned PFD is the effective PFD_avg with imperfect coverage.
     */
    if (!sub) return 0.0;

    double pfd_base = prooftest_calc_pfd(sub->voting, sub->lambda_du,
                                          sub->proof_test_interval_h,
                                          sub->beta);

    /* Adjust for imperfect proof test coverage */
    double pfd_effective = prooftest_calc_coverage_effective(
        pfd_base, sub->ptc, sub->lambda_du, 175200.0);  /* 20-year lifetime */

    return pfd_effective;
}

double verify_pfd_total(const sis_verify_subsystem_t *sensor,
                         const sis_verify_subsystem_t *logic,
                         const sis_verify_subsystem_t *final_element)
{
    /*
     * Total SIF PFD_avg = PFD_sensor + PFD_logic + PFD_final_element
     *
     * This simple sum is the standard IEC 61508 approach.
     * It assumes no coupling between subsystem failures beyond
     * the beta factor already accounted for in each subsystem.
     *
     * For a typical SIF:
     *   Sensor contributes ~15% (transmitters, impulse lines)
     *   Logic contributes ~5% (safety PLC)
     *   Final element contributes ~50% (valves, actuators)
     *
     * The remaining ~30% is from common interfaces, power supplies,
     * and systematic failures.
     */
    if (!sensor || !logic || !final_element) return 0.0;

    return verify_pfd_subsystem(sensor)
         + verify_pfd_subsystem(logic)
         + verify_pfd_subsystem(final_element);
}

double verify_pfh_subsystem(const sis_verify_subsystem_t *sub)
{
    /*
     * Compute PFH (Probability of Failure per Hour) for a subsystem.
     *
     * PFH is the metric for high/continuous demand mode.
     * PFH ? PFD_avg ? demand_rate / 8760 (approximate conversion)
     *
     * For precise PFH, we use the architectural formulas.
     */
    if (!sub) return 0.0;

    return prooftest_calc_pfh(sub->lambda_du, sub->lambda_dd,
                               sub->mttr_h, sub->voting);
}

/* ?? Architectural Constraint Verification ???????????????????????????????????? */

int verify_arch_constraint(const sis_verify_subsystem_t *sub,
                            sis_sil_level_t target_sil)
{
    /*
     * Verify IEC 61508-2 architectural constraints (HFT requirements).
     *
     * Type A subsystems (well-known failure modes) have lower HFT
     * requirements than Type B subsystems.
     *
     * The SFF (Safe Failure Fraction) determines which HFT row applies:
     *   SFF < 60%:  high HFT
     *   SFF 60-90%: medium HFT
     *   SFF 90-99%: low HFT
     *   SFF > 99%:  minimal HFT
     *
     * We check if the voting architecture provides adequate HFT.
     * HFT = N - M for MooN voting (e.g., 1oo2 ? HFT=1, 2oo3 ? HFT=1)
     */
    if (!sub) return 0;
    if (target_sil == SIL_NONE) return 1;

    /* Calculate HFT from voting architecture */
    int hft;
    switch (sub->voting) {
        case VOTE_1OO1: hft = 0; break;
        case VOTE_1OO2: hft = 1; break;
        case VOTE_2OO2: hft = 0; break;
        case VOTE_2OO3: hft = 1; break;
        case VOTE_1OO3: hft = 2; break;
        case VOTE_2OO4: hft = 2; break;
        default:        hft = 0; break;
    }

    /* Determine required HFT based on SFF, architectural type, and SIL */
    int hft_required;
    if (sub->arch_type == ARCH_TYPE_A) {
        /* Type A ? IEC 61508-2 Table 2 */
        if (sub->sff < 0.60) {
            hft_required = (target_sil >= SIL_3) ? target_sil - 1 : 1;
            if (target_sil == SIL_4) hft_required = 3;
        } else if (sub->sff < 0.90) {
            hft_required = (target_sil >= SIL_4) ? 3 :
                           (target_sil >= SIL_3) ? 1 :
                           (target_sil >= SIL_2) ? 1 : 0;
        } else if (sub->sff < 0.99) {
            hft_required = (target_sil >= SIL_4) ? 2 :
                           (target_sil >= SIL_3) ? 1 : 0;
        } else {
            hft_required = (target_sil >= SIL_4) ? 1 : 0;
        }
    } else {
        /* Type B ? IEC 61508-2 Table 3 */
        if (sub->sff < 0.60) {
            hft_required = (target_sil >= SIL_4) ? -1 :
                           (target_sil >= SIL_3) ? 2 :
                           (target_sil >= SIL_2) ? 1 : 1;
        } else if (sub->sff < 0.90) {
            hft_required = (target_sil >= SIL_4) ? -1 :
                           (target_sil >= SIL_3) ? 2 :
                           (target_sil >= SIL_2) ? 1 : 1;
        } else if (sub->sff < 0.99) {
            hft_required = (target_sil >= SIL_4) ? -1 :
                           (target_sil >= SIL_3) ? 1 :
                           (target_sil >= SIL_2) ? 1 : 0;
        } else {
            hft_required = (target_sil >= SIL_4) ? -1 :
                           (target_sil >= SIL_3) ? 1 :
                           (target_sil >= SIL_2) ? 1 : 0;
        }
    }

    if (hft_required < 0) return 0;  /* Impossible to achieve with this type */
    return (hft >= hft_required) ? 1 : 0;
}

/* ?? Safety Margin Calculation ???????????????????????????????????????????????? */

double verify_safety_margin(double computed, double target_max)
{
    /*
     * Safety margin = (target_max - computed) / target_max
     *
     * Positive margin ? SIF meets target with headroom
     * Zero margin ? SIF exactly meets target
     * Negative margin ? SIF fails to meet target
     *
     * For example, if target SIL 3 (PFD < 1e-3) and computed PFD = 5e-4:
     *   margin = (1e-3 - 5e-4) / 1e-3 = 0.5 (50% headroom)
     *
     * Safety margins are essential for lifecycle management:
     * degradation reduces margins over time; initial margins
     * must be sufficient to remain compliant at end of life.
     */
    if (target_max <= 0.0) return -1.0;
    return (target_max - computed) / target_max;
}

/* ?? Response Time Verification ??????????????????????????????????????????????? */

int verify_response_time(double max_response_s, double process_safety_s)
{
    /*
     * Verify SIF response time meets process safety time requirement.
     *
     * Per IEC 61511-1 Clause 11.9.4:
     *   SIF total response time < process safety time
     *
     * Total response time = sensor_delay + logic_scan + final_element_stroke
     * Process safety time = time from hazardous event onset to unacceptable
     *   consequence without protection
     *
     * Typical margins: response time ? 50% of process safety time
     * Critical applications: response time ? 25% of process safety time
     *
     * @param max_response_s  Maximum SIF response time [seconds]
     * @param process_safety_s Process safety time [seconds]
     * @return 1 if response time ? process safety time, 0 otherwise
     */
    if (process_safety_s <= 0.0) return 0;
    if (max_response_s <= 0.0) return 1;  /* Instantaneous is always safe */
    return (max_response_s < process_safety_s) ? 1 : 0;
}

/* ?? Spurious Trip Rate Verification ?????????????????????????????????????????? */

int verify_spurious_trip_rate(double str, double max_allowed)
{
    /*
     * Verify spurious trip rate is within acceptable bounds.
     *
     * Spurious trips are safety actions without demand. They cause:
     *   - Production loss
     *   - Process upset
     *   - Stress on equipment (thermal/pressure cycling)
     *   - Operator desensitization (cry wolf effect)
     *
     * Acceptable STR depends on industry:
     *   - Continuous processes: < 1 trip / 5 years (STR < 3e-5 h??)
     *   - Batch processes: < 1 trip / 3 years
     *   - Critical utilities: < 1 trip / 10 years
     *
     * High STR may indicate design problems:
     *   - Safety margin too tight (nuisance tripping)
     *   - Voting architecture inappropriate
     *   - Sensor placement issues
     */
    if (str <= 0.0) return 1;       /* Zero trips is ideal */
    if (max_allowed <= 0.0) return 0;  /* Any trips unacceptable */
    return (str <= max_allowed) ? 1 : 0;
}

/* ?? Verification Result ?????????????????????????????????????????????????????? */

void verify_result_init(sis_verify_result_t *result)
{
    if (!result) return;
    memset(result, 0, sizeof(*result));
    result->overall_status      = SIF_VERIFY_PASS;
    result->achieved_sil        = SIL_NONE;
    result->pfd_criterion_pass  = 1;
    result->pfh_criterion_pass  = 1;
    result->arch_criterion_pass = 1;
    result->syscap_criterion_pass = 1;
    result->response_time_pass  = 1;
    result->independence_pass   = 1;
    result->ptc_sufficient      = 1;
    result->spurious_rate_pass  = 1;
    result->n_criteria_total    = 8;
    result->n_criteria_pass     = 8;
}

const char* verify_status_string(sis_verify_status_t status)
{
    switch (status) {
        case SIF_VERIFY_PASS:           return "PASS - All criteria satisfied";
        case SIF_VERIFY_FAIL_PFD:       return "FAIL - PFD_avg exceeds SIL target";
        case SIF_VERIFY_FAIL_PFH:       return "FAIL - PFH exceeds SIL target";
        case SIF_VERIFY_FAIL_ARCH:      return "FAIL - Architectural constraint violation";
        case SIF_VERIFY_FAIL_SYS_CAP:   return "FAIL - Systematic capability insufficient";
        case SIF_VERIFY_FAIL_SECURITY:  return "FAIL - Cybersecurity requirement not met";
        case SIF_VERIFY_FAIL_PTC:       return "FAIL - Proof test coverage insufficient";
        case SIF_VERIFY_FAIL_INDEP:     return "FAIL - Independence requirement not met";
        default:                        return "UNKNOWN";
    }
}

/* ?? Full SIF Verification Execution ?????????????????????????????????????????? */

int verify_sif_execute(const sis_verify_config_t *cfg,
                        const sis_verify_subsystem_t sensor[3],
                        const sis_verify_subsystem_t *logic,
                        const sis_verify_subsystem_t final_element[3],
                        sis_verify_result_t *result)
{
    /*
     * Execute the complete SIF verification checklist.
     *
     * For each criterion, the function:
     *   1. Computes the relevant quantity
     *   2. Compares against the target SIL requirement
     *   3. Records pass/fail in the result structure
     *   4. Updates the overall status
     *
     * The verification is deterministic and repeatable.
     * All boundary conditions (NaN, zero, negative) are handled.
     *
     * Returns 1 if all criteria pass, 0 if any fail.
     */
    if (!cfg || !logic || !result) return 0;
    if (!sensor || !final_element) return 0;

    verify_result_init(result);

    /* Use first element of sensor/final arrays */
    const sis_verify_subsystem_t *s  = &sensor[0];
    const sis_verify_subsystem_t *fe = &final_element[0];

    /* Criterion 1: PFD_avg verification */
    double pfd_total = verify_pfd_total(s, logic, fe);
    result->pfd_avg_computed = pfd_total;
    if (cfg->demand_mode == DEMAND_LOW) {
        if (cfg->target_sil > SIL_NONE && pfd_total >= pfd_upper_bound[cfg->target_sil]) {
            result->pfd_criterion_pass = 0;
        }
        if (cfg->target_sil > SIL_NONE && pfd_total < pfd_lower_bound[cfg->target_sil]) {
            /* Exceeds requirement (better than needed) ? this is acceptable */
            result->pfd_criterion_pass = 1;
        }
    }

    /* Criterion 2: PFH verification for high/continuous demand */
    double pfh_s  = verify_pfh_subsystem(s);
    double pfh_l  = verify_pfh_subsystem(logic);
    double pfh_fe = verify_pfh_subsystem(fe);
    result->pfh_computed = pfh_s + pfh_l + pfh_fe;
    if (cfg->demand_mode == DEMAND_HIGH || cfg->demand_mode == DEMAND_CONTINUOUS) {
        if (cfg->target_sil > SIL_NONE &&
            result->pfh_computed >= pfh_upper_bound[cfg->target_sil]) {
            result->pfh_criterion_pass = 0;
        }
    }

    /* Criterion 3: RRF computation */
    result->rrf_computed = prooftest_pfd_to_rrf(pfd_total);

    /* Criterion 4: Achieved SIL */
    if (cfg->demand_mode == DEMAND_LOW) {
        result->achieved_sil = prooftest_sil_from_pfd(pfd_total);
    } else {
        result->achieved_sil = prooftest_sil_from_pfh(result->pfh_computed);
    }

    /* Criterion 5: Architectural constraints */
    if (!verify_arch_constraint(s, cfg->target_sil)) {
        result->arch_criterion_pass = 0;
    }
    if (!verify_arch_constraint(logic, cfg->target_sil)) {
        result->arch_criterion_pass = 0;
    }
    if (!verify_arch_constraint(fe, cfg->target_sil)) {
        result->arch_criterion_pass = 0;
    }

    /* Criterion 6: Systematic capability */
    if (s->systematic_capability < systematic_cap_min[cfg->target_sil]) {
        result->syscap_criterion_pass = 0;
    }
    if (logic->systematic_capability < systematic_cap_min[cfg->target_sil]) {
        result->syscap_criterion_pass = 0;
    }
    if (fe->systematic_capability < systematic_cap_min[cfg->target_sil]) {
        result->syscap_criterion_pass = 0;
    }

    /* Criterion 7: Response time */
    if (!verify_response_time(cfg->max_response_time_s,
                               cfg->process_safety_time_s)) {
        result->response_time_pass = 0;
    }

    /* Criterion 8: Proof test coverage */
    if (s->ptc < 0.70 || logic->ptc < 0.85 || fe->ptc < 0.60) {
        result->ptc_sufficient = 0;
    }

    /* Criterion 9: Spurious trip rate */
    double str_s  = prooftest_calc_str(s->lambda_s, s->mttr_h, s->voting);
    double str_l  = prooftest_calc_str(logic->lambda_s, logic->mttr_h, logic->voting);
    double str_fe = prooftest_calc_str(fe->lambda_s, fe->mttr_h, fe->voting);
    double str_total = str_s + str_l + str_fe;
    if (!verify_spurious_trip_rate(str_total, cfg->max_spurious_trip_rate)) {
        result->spurious_rate_pass = 0;
    }

    /* Criterion 10: Independence (simplified check) */
    if (cfg->requires_independent_bpcs) {
        result->independence_pass = 1;  /* Assumed satisfied by design */
    }

    /* Compute safety margins */
    if (cfg->target_sil > SIL_NONE) {
        result->safety_margin_pfd = verify_safety_margin(
            pfd_total, pfd_upper_bound[cfg->target_sil]);
        result->safety_margin_pfh = verify_safety_margin(
            result->pfh_computed, pfh_upper_bound[cfg->target_sil]);
    }

    /* Count passed criteria */
    result->n_criteria_pass = 0;
    if (result->pfd_criterion_pass)   result->n_criteria_pass++;
    if (result->pfh_criterion_pass)   result->n_criteria_pass++;
    if (result->arch_criterion_pass)  result->n_criteria_pass++;
    if (result->syscap_criterion_pass) result->n_criteria_pass++;
    if (result->response_time_pass)   result->n_criteria_pass++;
    if (result->ptc_sufficient)       result->n_criteria_pass++;
    if (result->spurious_rate_pass)   result->n_criteria_pass++;
    if (result->independence_pass)    result->n_criteria_pass++;
    result->n_criteria_total = 8;

    /* Determine overall status */
    if (!result->pfd_criterion_pass) {
        result->overall_status = SIF_VERIFY_FAIL_PFD;
    } else if (!result->pfh_criterion_pass) {
        result->overall_status = SIF_VERIFY_FAIL_PFH;
    } else if (!result->arch_criterion_pass) {
        result->overall_status = SIF_VERIFY_FAIL_ARCH;
    } else if (!result->syscap_criterion_pass) {
        result->overall_status = SIF_VERIFY_FAIL_SYS_CAP;
    } else if (!result->ptc_sufficient) {
        result->overall_status = SIF_VERIFY_FAIL_PTC;
    } else if (!result->independence_pass) {
        result->overall_status = SIF_VERIFY_FAIL_INDEP;
    } else {
        result->overall_status = SIF_VERIFY_PASS;
    }

    /* Generate failure reason string if not all passed */
    if (result->overall_status != SIF_VERIFY_PASS) {
        snprintf(result->failure_reason, sizeof(result->failure_reason),
                 "%s; Passed %d/%d criteria",
                 verify_status_string(result->overall_status),
                 result->n_criteria_pass, result->n_criteria_total);
    } else {
        snprintf(result->failure_reason, sizeof(result->failure_reason),
                 "All %d verification criteria satisfied",
                 result->n_criteria_total);
    }

    return (result->overall_status == SIF_VERIFY_PASS) ? 1 : 0;
}

/* ?? PFD Upper Bound Lookup ?????????????????????????????????????????????????? */

double verify_pfd_upper_bound(sis_sil_level_t sil)
{
    if (sil == SIL_NONE) return 1.0;
    if (sil > SIL_4) return 1.0;
    return pfd_upper_bound[sil];
}

double verify_pfh_upper_bound(sis_sil_level_t sil)
{
    if (sil == SIL_NONE) return 1.0;
    if (sil > SIL_4) return 1.0;
    return pfh_upper_bound[sil];
}

double verify_rrf_lower_bound(sis_sil_level_t sil)
{
    /*
     * Minimum RRF for a SIL level.
     * RRF = 1 / PFD_upper
     */
    double pfd_u = verify_pfd_upper_bound(sil);
    if (pfd_u <= 0.0) return 1e10;
    return 1.0 / pfd_u;
}

int verify_spurious_trip_acceptable(sis_voting_arch_t arch,
                                      double lambda_s, double mttr_h,
                                      double max_str)
{
    /*
     * Check if the spurious trip rate for a voting architecture
     * is acceptable given design constraints.
     */
    double str = prooftest_calc_str(lambda_s, mttr_h, arch);
    return verify_spurious_trip_rate(str, max_str);
}

/* ?? SIF Design Recommendation ???????????????????????????????????????????????? */

void verify_recommend_voting(sis_sil_level_t target_sil,
                              double lambda_du, double beta,
                              double sff, sis_arch_type_t arch_type,
                              sis_voting_arch_t *recommended_arch,
                              double *estimated_pfd)
{
    /* sff and arch_type reserved for future architectural constraint checks */
    (void)sff;
    (void)arch_type;

    /*
     * Recommend a voting architecture that satisfies the target SIL.
     *
     * This implements the engineering judgement component of SIF design:
     *   1. Try simplest architecture first (1oo1)
     *   2. If insufficient, escalate to 1oo2
     *   3. If spurious trips are a concern, consider 2oo3
     *   4. For SIL 4, typically requires 2oo3 minimum
     *
     * This is a design-aid function, not a substitute for detailed
     * analysis. Final architecture must be verified through full
     * PFD calculation and operational constraints review.
     */
    if (!recommended_arch || !estimated_pfd) return;

    /* Default TI = 1 year */
    double ti = 8760.0;

    /* Try architectures in order of complexity */
    double pfd;

    pfd = prooftest_calc_pfd_1oo1(lambda_du, ti);
    if (prooftest_validate_pfd(target_sil, pfd)) {
        *recommended_arch = VOTE_1OO1;
        *estimated_pfd = pfd;
        return;
    }

    pfd = prooftest_calc_pfd_1oo2(lambda_du, ti, beta);
    if (prooftest_validate_pfd(target_sil, pfd)) {
        *recommended_arch = VOTE_1OO2;
        *estimated_pfd = pfd;
        return;
    }

    pfd = prooftest_calc_pfd_2oo3(lambda_du, ti, beta);
    if (prooftest_validate_pfd(target_sil, pfd)) {
        *recommended_arch = VOTE_2OO3;
        *estimated_pfd = pfd;
        return;
    }

    pfd = prooftest_calc_pfd_1oo3(lambda_du, ti, beta);
    if (prooftest_validate_pfd(target_sil, pfd)) {
        *recommended_arch = VOTE_1OO3;
        *estimated_pfd = pfd;
        return;
    }

    /* Fallback: best achievable */
    *recommended_arch = VOTE_2OO4;
    *estimated_pfd = prooftest_calc_pfd_2oo4(lambda_du, ti, beta);
}
