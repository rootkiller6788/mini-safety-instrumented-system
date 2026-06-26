/*
 * sis_prooftest.c ? Proof Test Core Implementation
 * Reference: IEC 61508-6:2010 Annex B.3, IEC 61511-1:2016 Clause 11.8
 *
 * Implements PFD_avg calculations for all voting architectures,
 * proof test interval inversion, coverage effectiveness models,
 * and proof test record/schedule management.
 *
 * Every function implements a distinct knowledge point from
 * functional safety engineering standards.
 */
#include "sis_prooftest_core.h"
#include <math.h>
#include <string.h>
#include <stdio.h>

/* ?? Internal constants ????????????????????????????????????????????????????? */
#define HOURS_PER_YEAR   8760.0
#define MAX_LIFETIME_H   (30.0 * HOURS_PER_YEAR)  /* 30 years */
#define MIN_INTERVAL_H   720.0                     /* 1 month minimum */
#define MAX_INTERVAL_H   (10.0 * HOURS_PER_YEAR)  /* 10 years maximum */

/* ?? PFD_avg Calculations ???????????????????????????????????????????????????? */

double prooftest_calc_pfd_1oo1(double lambda_du, double ti_h)
{
    /*
     * IEC 61508-6:2010, B.2.1
     * Single channel, no redundancy.
     * Assumes uniform failure distribution over [0, TI].
     * PFD_avg = integral_0^TI (??t) dt / TI = ??TI / 2
     */
    if (lambda_du <= 0.0 || ti_h <= 0.0) return 0.0;
    if (lambda_du != lambda_du || ti_h != ti_h) return -1.0;  /* NaN */
    return lambda_du * ti_h / 2.0;
}

double prooftest_calc_pfd_1oo2(double lambda_du, double ti_h, double beta)
{
    /*
     * IEC 61508-6:2010, B.2.2.2
     * 1oo2: Both channels must fail for loss of safety.
     * Independent term: probability of both failing ? (??TI)?/3
     * Common cause term: ??PFD_1oo1 (both fail simultaneously)
     * PFD = (1-?)?(??TI)?/3 + ????TI/2
     *
     * The 1/3 factor comes from the convolution of two
     * independent uniform failure distributions.
     */
    if (lambda_du <= 0.0 || ti_h <= 0.0) return 0.0;
    if (beta < 0.0) beta = 0.0;
    if (beta > 1.0) beta = 1.0;

    double q = lambda_du * ti_h;  /* Single channel demand probability */
    double independent = (1.0 - beta) * q * q / 3.0;
    double common_cause = beta * q / 2.0;
    return independent + common_cause;
}

double prooftest_calc_pfd_2oo3(double lambda_du, double ti_h, double beta)
{
    /*
     * IEC 61508-6:2010, B.2.4
     * 2oo3: Two of three must fail for loss of safety.
     * Independent: probability ?2 fail out of 3 = 3?q??(1-q) + q?
     *   ? 3?q? for small q
     * With convolution factor: 3?q? combined over TI ? 3?(q?)?(1/3?) 
     * Simplified: PFD_independent = (??TI)?
     * Common cause: ????TI/2
     * PFD = (1-?)?(??TI)? + ????TI/2
     *
     * Note: The exact formula involves C(3,2)?q? averaging.
     * The simplified formula is conservative for q < 0.1.
     */
    if (lambda_du <= 0.0 || ti_h <= 0.0) return 0.0;
    if (beta < 0.0) beta = 0.0;
    if (beta > 1.0) beta = 1.0;

    double q = lambda_du * ti_h;
    double independent = (1.0 - beta) * q * q;
    double common_cause = beta * q / 2.0;
    return independent + common_cause;
}

double prooftest_calc_pfd_1oo3(double lambda_du, double ti_h, double beta)
{
    /*
     * 1oo3: All three must fail for loss of safety.
     * Independent: P(all three fail) ? (??TI)? (convolution over TI)
     * With integration: (??TI)? / 4
     * Common cause: ????TI/2
     *
     * The 1/4 factor: ??^TI (?t)? dt / TI = (?TI)? / 4
     * Extremely high safety integrity.
     */
    if (lambda_du <= 0.0 || ti_h <= 0.0) return 0.0;
    if (beta < 0.0) beta = 0.0;
    if (beta > 1.0) beta = 1.0;

    double q = lambda_du * ti_h;
    double independent = (1.0 - beta) * q * q * q / 4.0;
    double common_cause = beta * q / 2.0;
    return independent + common_cause;
}

double prooftest_calc_pfd_2oo2(double lambda_du, double ti_h, double beta)
{
    /*
     * IEC 61508-6:2010, B.2.3
     * 2oo2: Either channel fails causes loss of safety.
     * Used for high availability (not safety) - both needed online.
     * Independent: 2???TI (either can fail), averaged over TI ? ??TI
     * Actually: F(t) = 1 - (1-?t)? = 2?t - (?t)?
     * PFD_avg = ??^TI (2?t) dt / TI = 2???TI/2 = ??TI (1st order)
     * More precisely: ??^TI F(t) dt / TI
     *   = [??TI - (??TI)?/3]  but for q<<1, ? ??TI
     * With beta: ????TI/2 + (1-?)?[??TI - (??TI)?/3]
     * Simplified: ? (1-?)???TI + ????TI/2
     */
    if (lambda_du <= 0.0 || ti_h <= 0.0) return 0.0;
    if (beta < 0.0) beta = 0.0;
    if (beta > 1.0) beta = 1.0;

    double q = lambda_du * ti_h;
    /* Exact integration: ??^TI (1 - (1-?t)?) dt / TI */
    double exact = q - q * q / 3.0;
    double independent = (1.0 - beta) * exact;
    double common_cause = beta * q / 2.0;
    return independent + common_cause;
}

double prooftest_calc_pfd_2oo4(double lambda_du, double ti_h, double beta)
{
    /*
     * 2oo4: Four channels, need ?2 to fail for loss of safety.
     * Independent: probability ?2 fail out of 4
     *   = C(4,2)?q??(1-q)? + C(4,3)?q??(1-q) + q?
     *   ? 6?q? for small q
     * Averaged over TI: ? 6?(??TI)?/5 (convolution factor)
     * PFD = (1-?)?6?(??TI)?/5 + ????TI/2
     *
     * Used for high-reliability with maintenance flexibility.
     * Allows one channel offline for maintenance without degrading
     * to dangerous failure mode (still 2oo3 effectively).
     */
    if (lambda_du <= 0.0 || ti_h <= 0.0) return 0.0;
    if (beta < 0.0) beta = 0.0;
    if (beta > 1.0) beta = 1.0;

    double q = lambda_du * ti_h;
    /* C(4,2)=6, convolution integration yields /5 */
    double independent = (1.0 - beta) * 6.0 * q * q / 5.0;
    double common_cause = beta * q / 2.0;
    return independent + common_cause;
}

double prooftest_calc_pfd(sis_voting_arch_t arch, double lambda_du,
                          double ti_h, double beta)
{
    /*
     * Generic PFD_avg dispatch by voting architecture.
     * Each architecture has distinct safety properties:
     *   - MooN where M < N: safety-oriented (fail-safe)
     *   - MooN where M = N: availability-oriented
     *   - MooN where M > N/2 + 1: balanced
     */
    switch (arch) {
        case VOTE_1OO1: return prooftest_calc_pfd_1oo1(lambda_du, ti_h);
        case VOTE_1OO2: return prooftest_calc_pfd_1oo2(lambda_du, ti_h, beta);
        case VOTE_2OO2: return prooftest_calc_pfd_2oo2(lambda_du, ti_h, beta);
        case VOTE_2OO3: return prooftest_calc_pfd_2oo3(lambda_du, ti_h, beta);
        case VOTE_1OO3: return prooftest_calc_pfd_1oo3(lambda_du, ti_h, beta);
        case VOTE_2OO4: return prooftest_calc_pfd_2oo4(lambda_du, ti_h, beta);
        default:        return -1.0;
    }
}

/* ?? Proof Test Interval Inversion ???????????????????????????????????????????? */

double prooftest_interval_from_pfd(double lambda_du, double pfd_target,
                                    sis_voting_arch_t arch, double beta)
{
    /*
     * Invert the PFD formula to find the required proof test interval.
     *
     * For 1oo1: TI = 2 ? PFD_target / ?_du
     *
     * For redundant architectures, the inversion is more complex
     * because PFD is quadratic (or cubic) in TI. We use analytical
     * formulas where possible and numerical approximation otherwise.
     *
     * This is used during SIF design to determine the maximum
     * proof test interval that still satisfies the SIL target.
     */
    if (lambda_du <= 0.0 || pfd_target <= 0.0) {
        return MAX_INTERVAL_H;  /* No failures, no testing needed */
    }

    double ti;
    switch (arch) {
        case VOTE_1OO1:
            /* TI = 2?PFD / ?, simple inversion */
            ti = 2.0 * pfd_target / lambda_du;
            break;

        case VOTE_2OO2:
            /* Solve: (1-?)?(??TI - (??TI)?/3) + ????TI/2 = PFD
             * For small ??TI: ? (1-?+?/2)???TI = (1-?/2)???TI
             * TI = PFD / [(1-?/2)??] */
            ti = pfd_target / ((1.0 - beta / 2.0) * lambda_du);
            break;

        case VOTE_1OO2:
            /* Solve: (1-?)?(??TI)?/3 + ????TI/2 = PFD
             * Quadratic in TI. For small ?, the square term dominates. */
            {
                double a = (1.0 - beta) * lambda_du * lambda_du / 3.0;
                double b = beta * lambda_du / 2.0;
                double c = -pfd_target;
                /* Quadratic: a?TI? + b?TI + c = 0 */
                double disc = b * b - 4.0 * a * c;
                if (disc < 0.0) disc = 0.0;
                ti = (-b + sqrt(disc)) / (2.0 * a);
            }
            break;

        case VOTE_2OO3:
            /* Solve: (1-?)?(??TI)? + ????TI/2 = PFD */
            {
                double a = (1.0 - beta) * lambda_du * lambda_du;
                double b = beta * lambda_du / 2.0;
                double c = -pfd_target;
                double disc = b * b - 4.0 * a * c;
                if (disc < 0.0) disc = 0.0;
                ti = (-b + sqrt(disc)) / (2.0 * a);
            }
            break;

        case VOTE_1OO3:
            /* Solve: (1-?)?(??TI)?/4 + ????TI/2 = PFD
             * Cubic equation. Use iterative Newton-Raphson. */
            {
                ti = 2.0 * pfd_target / lambda_du;  /* Initial guess */
                for (int iter = 0; iter < 20; iter++) {
                    double q = lambda_du * ti;
                    double f = (1.0 - beta) * q * q * q / 4.0
                             + beta * q / 2.0 - pfd_target;
                    double df = (1.0 - beta) * 3.0 * q * q * lambda_du / 4.0
                              + beta * lambda_du / 2.0;
                    if (fabs(df) < 1e-20) break;
                    double ti_new = ti - f / df;
                    if (fabs(ti_new - ti) < 1e-6) { ti = ti_new; break; }
                    ti = ti_new;
                    if (ti < 0.0) { ti = MIN_INTERVAL_H; break; }
                }
            }
            break;

        case VOTE_2OO4:
            /* Solve: (1-?)?C(4,2)?(??TI)?/5 + ????TI/2 = PFD */
            {
                double a = (1.0 - beta) * 6.0 * lambda_du * lambda_du / 5.0;
                double b = beta * lambda_du / 2.0;
                double c = -pfd_target;
                double disc = b * b - 4.0 * a * c;
                if (disc < 0.0) disc = 0.0;
                ti = (-b + sqrt(disc)) / (2.0 * a);
            }
            break;

        default:
            ti = MAX_INTERVAL_H;
            break;
    }

    /* Clamp to practical limits */
    if (ti < MIN_INTERVAL_H)  ti = MIN_INTERVAL_H;
    if (ti > MAX_INTERVAL_H)  ti = MAX_INTERVAL_H;

    return ti;
}

/* ?? Proof Test Record Management ????????????????????????????????????????????? */

void prooftest_record_init(sis_prooftest_record_t *rec, const char *sif_tag)
{
    if (!rec) return;
    memset(rec, 0, sizeof(*rec));
    if (sif_tag) {
        strncpy(rec->sif_tag, sif_tag, sizeof(rec->sif_tag) - 1);
        rec->sif_tag[sizeof(rec->sif_tag) - 1] = '\0';
    }
    rec->test_type = PROOFTEST_FULL;
    rec->result    = PT_RESULT_PASS;
    /* Generate simple record ID from SIF tag + counter */
    snprintf(rec->record_id, sizeof(rec->record_id), "PT-%s-0001", sif_tag ? sif_tag : "UNK");
}

void prooftest_schedule_init(sis_prooftest_schedule_t *sched,
                              const char *sif_tag, double interval_h)
{
    if (!sched) return;
    memset(sched, 0, sizeof(*sched));
    if (sif_tag) {
        strncpy(sched->sif_tag, sif_tag, sizeof(sched->sif_tag) - 1);
        sched->sif_tag[sizeof(sched->sif_tag) - 1] = '\0';
    }
    sched->base_interval_h   = interval_h;
    sched->strategy          = PT_STRATEGY_FIXED;
    sched->next_test_type    = PROOFTEST_FULL;
    sched->utilization_factor = 1.0;
    sched->n_channels        = 1;
    sched->channel_id        = 0;
    sched->next_test_due_h   = interval_h;  /* Due at first interval */
}

void prooftest_schedule_update(sis_prooftest_schedule_t *sched,
                                double test_date_h, double test_duration_h)
{
    if (!sched) return;
    (void)test_duration_h;  /* Duration affects availability tracking */

    sched->last_test_date_h = test_date_h;
    sched->overdue = 0;

    /* Calculate next test due date based on strategy */
    switch (sched->strategy) {
        case PT_STRATEGY_FIXED:
            /* Calendar-based: next test at last + interval */
            sched->next_test_due_h = test_date_h + sched->base_interval_h;
            break;

        case PT_STRATEGY_OPERATING_HRS:
            /* Operating-hours based: extend interval by utilization */
            sched->next_test_due_h = test_date_h
                + sched->base_interval_h / sched->utilization_factor;
            break;

        case PT_STRATEGY_STAGGERED:
            /* Staggered: offset per channel */
            {
                double offset = prooftest_calc_stagger_offset(
                    sched->base_interval_h, sched->n_channels,
                    sched->channel_id);
                sched->next_test_due_h = test_date_h + sched->base_interval_h;
                /* Adjust for next staggered window */
                sched->next_test_due_h += offset;
            }
            break;

        case PT_STRATEGY_CONDITION:
        case PT_STRATEGY_ECONOMIC_OPT:
            /* These require external optimization; default to fixed */
            sched->next_test_due_h = test_date_h + sched->base_interval_h;
            break;
    }
}

int prooftest_is_overdue(const sis_prooftest_schedule_t *sched,
                          double current_time_h)
{
    if (!sched) return 0;
    return (current_time_h > sched->next_test_due_h) ? 1 : 0;
}

/* ?? Staggered Testing Offset ????????????????????????????????????????????????? */

double prooftest_calc_stagger_offset(double base_ti_h, int n_channels,
                                      int channel_id)
{
    /*
     * Staggered proof test offset calculation.
     *
     * For redundant architectures, proof testing all channels
     * simultaneously defeats redundancy during testing. Staggered
     * testing spaces channel tests apart so at most one channel
     * is offline at any moment.
     *
     * Offset strategy:
     *   offset_i = (i ? TI) / n_channels
     *
     * For 1oo2: channel 0 at t=0, channel 1 at t=TI/2
     * For 2oo3: channel 0 at t=0, 1 at TI/3, 2 at 2?TI/3
     *
     * This preserves at minimum (n-1)oo(n) protection during any test.
     */
    if (n_channels <= 1 || channel_id < 0 || channel_id >= n_channels) {
        return 0.0;
    }
    return (double)channel_id * base_ti_h / (double)n_channels;
}

/* ?? Proof Test Coverage Effectiveness ???????????????????????????????????????? */

double prooftest_calc_coverage_effective(double pfd_base, double ptc,
                                          double lambda_du, double lifetime_h)
{
    /*
     * Adjust PFD_avg for imperfect proof test coverage.
     * Reference: IEC 61508-6:2010, B.3.3.
     *
     * When PTC < 100%, some dangerous failures survive proof tests
     * and accumulate over the equipment lifetime:
     *
     *   PFD_eff = PTC ? PFD_base + (1-PTC) ? ?_du ? T_life / 2
     *
     * The PTC term covers failures detected and repaired.
     * The (1-PTC) term covers unrevealed failures accumulating through
     * the entire mission life (not just one test interval).
     *
     * This is a critical consideration: even with frequent proof tests,
     * low PTC means the SIF never truly returns to "as-new" condition.
     */
    if (ptc < 0.0) ptc = 0.0;
    if (ptc > 1.0) ptc = 1.0;
    if (lambda_du <= 0.0) return pfd_base;

    double detected_part = ptc * pfd_base;
    double undetected_part = (1.0 - ptc) * lambda_du * lifetime_h / 2.0;
    return detected_part + undetected_part;
}

double prooftest_coverage_degradation(double ptc_initial,
                                       double degradation_rate,
                                       double time_since_proof_h)
{
    /*
     * Model proof test coverage degradation over time.
     *
     * Coverage degrades because:
     *   - Test equipment drifts out of calibration
     *   - Technician skills fade (procedural drift)
     *   - Component aging makes faults harder to detect
     *   - Documentation becomes outdated
     *
     * Model: PTC(t) = PTC_0 ? exp(-k ? t)
     *
     * This exponential decay model is conservative - it assumes
     * coverage continuously worsens without bound. In practice,
     * periodic retraining and recalibration arrest the degradation.
     *
     * For critical SIFs (SIL 3/4), coverage should be re-validated
     * periodically through comprehensive audits.
     */
    if (ptc_initial <= 0.0 || degradation_rate <= 0.0) return ptc_initial;
    if (time_since_proof_h <= 0.0) return ptc_initial;

    return ptc_initial * exp(-degradation_rate * time_since_proof_h);
}

/* ?? PFH Calculation ?????????????????????????????????????????????????????????? */

double prooftest_calc_pfh(double lambda_du, double lambda_dd,
                           double mttr_h, sis_voting_arch_t arch)
{
    /*
     * PFH (Probability of Failure per Hour) for high/continuous demand mode.
     * Reference: IEC 61508-6:2010, Annex B.
     *
     * For 1oo1: PFH ? ?_du (dangerous undetected, as DD failures are repaired)
     *   More precisely: PFH = ?_du + ?_dd ? (?_du ? MTTR)  (second-order)
     *
     * For 1oo2: PFH ? 2?(1-?)??_du??MTTR / (1 + ?_du?MTTR) + ???_du
     *
     * PFH differs from PFD_avg because:
     *   - It's a rate (per hour), not a probability at demand
     *   - It accounts for repair time (MTTR) effects
     *   - It's used for high/continuous demand mode SIFs
     */
    if (lambda_du <= 0.0) return 0.0;

    switch (arch) {
        case VOTE_1OO1:
            return lambda_du + lambda_dd * lambda_du * mttr_h;

        case VOTE_1OO2: {
            double common_cause = 0.10 * lambda_du;  /* Default beta for PFH */
            double independent = 2.0 * lambda_du * lambda_du * mttr_h
                               / (1.0 + lambda_du * mttr_h);
            return independent + common_cause;
        }

        case VOTE_2OO3:
            return 6.0 * lambda_du * lambda_du * mttr_h + 0.10 * lambda_du;

        case VOTE_2OO2:
            return 2.0 * lambda_du;  /* Either channel failure loses safety */

        case VOTE_1OO3:
            return 3.0 * lambda_du * lambda_du * lambda_du * mttr_h * mttr_h
                 + 0.10 * lambda_du;

        case VOTE_2OO4:
            return 24.0 * lambda_du * lambda_du * mttr_h + 0.10 * lambda_du;

        default:
            return lambda_du;
    }
}

/* ?? SIL Classification from PFD / PFH ???????????????????????????????????????? */

sis_sil_level_t prooftest_sil_from_pfd(double pfd_avg)
{
    /*
     * Map PFD_avg to SIL level per IEC 61508-1:2010 Table 2.
     *
     * SIL 4: 1e-5 ? PFD < 1e-4  (RRF 10000-100000)
     * SIL 3: 1e-4 ? PFD < 1e-3  (RRF 1000-10000)
     * SIL 2: 1e-3 ? PFD < 1e-2  (RRF 100-1000)
     * SIL 1: 1e-2 ? PFD < 1e-1  (RRF 10-100)
     */
    if (pfd_avg <= 1e-5) return SIL_4;
    if (pfd_avg < 1e-4) return SIL_3;
    if (pfd_avg < 1e-3) return SIL_2;
    if (pfd_avg < 1e-2) return SIL_1;
    return SIL_NONE;
}

sis_sil_level_t prooftest_sil_from_pfh(double pfh)
{
    /*
     * Map PFH to SIL level per IEC 61508-1:2010 Table 3.
     *
     * SIL 4: PFH < 1e-9
     * SIL 3: PFH < 1e-8 to 1e-7
     * SIL 2: PFH < 1e-7 to 1e-6
     * SIL 1: PFH < 1e-6 to 1e-5
     */
    if (pfh <= 1e-9) return SIL_4;
    if (pfh < 1e-8) return SIL_3;
    if (pfh < 1e-7) return SIL_2;
    if (pfh < 1e-6) return SIL_1;
    return SIL_NONE;
}

int prooftest_validate_pfd(sis_sil_level_t sil, double pfd_avg)
{
    /*
     * Verify PFD_avg meets the IEC 61508-1 Table 2 requirements
     * for the target SIL level.
     */
    switch (sil) {
        case SIL_4: return (pfd_avg < 1e-4 && pfd_avg >= 1e-5);
        case SIL_3: return (pfd_avg < 1e-3 && pfd_avg >= 1e-4);
        case SIL_2: return (pfd_avg < 1e-2 && pfd_avg >= 1e-3);
        case SIL_1: return (pfd_avg < 1e-1 && pfd_avg >= 1e-2);
        default:    return 1;  /* SIL NONE: always passes */
    }
}

int prooftest_validate_pfh(sis_sil_level_t sil, double pfh)
{
    /*
     * Verify PFH meets IEC 61508-1 Table 3 requirements.
     */
    switch (sil) {
        case SIL_4: return (pfh < 1e-8);
        case SIL_3: return (pfh < 1e-7);
        case SIL_2: return (pfh < 1e-6);
        case SIL_1: return (pfh < 1e-5);
        default:    return 1;
    }
}

/* ?? Spurious Trip Rate ??????????????????????????????????????????????????????? */

double prooftest_calc_str(double lambda_s, double mttr_h,
                           sis_voting_arch_t arch)
{
    /*
     * Spurious Trip Rate (STR) calculation.
     *
     * STR is the frequency of false trips - the SIF activates when
     * no demand exists. This causes unnecessary production loss.
     *
     * Reference: ISA-TR84.00.02-2015, Part 2.
     *
     * 1oo1: STR = ?_s (any safe failure causes trip)
     * 1oo2: STR = 2??_s (either channel causes trip)
     * 2oo2: STR ? 2??_s??MTTR  (both must fail safe simultaneously)
     * 2oo3: STR = 6??_s??MTTR  (?2 of 3 must fail safe)
     *
     * There's a fundamental trade-off between safety (PFD_avg)
     * and availability (STR): architectures that improve PFD
     * (1oo2, 2oo3) typically increase spurious trip rates.
     */
    if (lambda_s <= 0.0) return 0.0;

    switch (arch) {
        case VOTE_1OO1:
            return lambda_s;

        case VOTE_1OO2:
            return 2.0 * lambda_s;

        case VOTE_2OO2:
            if (mttr_h <= 0.0) return 0.0;
            return 2.0 * lambda_s * lambda_s * mttr_h
                 / (1.0 + lambda_s * mttr_h);

        case VOTE_2OO3:
            if (mttr_h <= 0.0) return 0.0;
            return 6.0 * lambda_s * lambda_s * mttr_h;

        case VOTE_1OO3:
            return 3.0 * lambda_s;

        case VOTE_2OO4:
            if (mttr_h <= 0.0) return 0.0;
            return 24.0 * lambda_s * lambda_s * mttr_h;

        default:
            return lambda_s;
    }
}

/* ?? Cost Model for Single Proof Test ????????????????????????????????????????? */

double prooftest_single_test_cost(double labor_rate_per_h,
                                   double test_duration_h,
                                   double downtime_cost_per_h,
                                   double parts_cost)
{
    /*
     * Compute total cost of a single proof test event.
     *
     * Total = labor_cost + downtime_cost + parts_cost
     *
     * Labor: technician hours ? rate (including preparation and reporting)
     * Downtime: production loss while unit is offline for testing
     * Parts: replacement components, calibration gas, test equipment rental
     *
     * For a typical refinery SIF, a full proof test can cost $10K-$100K+
     * including production losses.
     */
    if (labor_rate_per_h < 0.0) labor_rate_per_h = 0.0;
    if (test_duration_h < 0.0) test_duration_h = 0.0;
    if (downtime_cost_per_h < 0.0) downtime_cost_per_h = 0.0;
    if (parts_cost < 0.0) parts_cost = 0.0;

    return labor_rate_per_h * test_duration_h
         + downtime_cost_per_h * test_duration_h
         + parts_cost;
}

/* ?? PFD to RRF conversion ???????????????????????????????????????????????????? */

double prooftest_pfd_to_rrf(double pfd_avg)
{
    /*
     * Risk Reduction Factor from PFD_avg.
     *
     * RRF = 1 / PFD_avg
     *
     * RRF represents how much the SIS reduces the risk of
     * the hazardous event. For example:
     *   PFD_avg = 1e-3 ? RRF = 1000
     * The SIS reduces the likelihood of the hazardous event
     * by a factor of 1000 compared to no protection.
     *
     * Boundaries:
     *   PFD ? 0  : RRF ? ? (perfect safety, practically unattainable)
     *   PFD ? 1  : RRF ? 1 (no risk reduction)
     *   PFD = 1  : RRF = 1 (SIF always failed)
     */
    if (pfd_avg <= 0.0) return 1e10;  /* Effectively infinite */
    if (pfd_avg >= 1.0) return 1.0;
    return 1.0 / pfd_avg;
}

double prooftest_rrf_to_pfd(double rrf)
{
    /*
     * Inverse: PFD = 1 / RRF.
     */
    if (rrf <= 1.0) return 1.0;    /* No risk reduction */
    if (rrf != rrf) return 1.0;     /* NaN */
    return 1.0 / rrf;
}

/* ?? Proof Test Coverage Assessment ??????????????????????????????????????????? */

void prooftest_coverage_init(sis_prooftest_coverage_t *cov)
{
    if (!cov) return;
    memset(cov, 0, sizeof(*cov));
    cov->ptc_sensor        = 0.95;
    cov->ptc_logic_solver  = 0.99;
    cov->ptc_final_element = 0.80;
    cov->ptc_overall       = 0.90;
    cov->pst_dc            = 0.0;
    cov->pst_interval_h    = 0.0;
    cov->degradation_rate  = 0.0;
    cov->time_since_proof  = 0.0;
}

double prooftest_coverage_overall(const sis_prooftest_coverage_t *cov)
{
    /*
     * Compute weighted overall proof test coverage.
     *
     * Weighted by typical contribution to total PFD:
     *   Sensor: ~15% of PFD
     *   Logic:  ~5% of PFD
     *   Final element: ~50% of PFD
     *
     * PTC_overall = ?(w_i ? PTC_i) / ? w_i
     *
     * The final element dominates because valves have more
     * mechanical failure modes and lower inherent coverage.
     *
     * Reference: OREDA / PDS data handbooks.
     */
    if (!cov) return 0.0;

    double w_sensor   = 0.15;
    double w_logic    = 0.05;
    double w_final    = 0.50;
    double w_other    = 0.30;

    return (w_sensor * cov->ptc_sensor
          + w_logic  * cov->ptc_logic_solver
          + w_final  * cov->ptc_final_element
          + w_other  * cov->ptc_overall)
         / (w_sensor + w_logic + w_final + w_other);
}
