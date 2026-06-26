/*
 * iec61508_sif.c — Safety Instrumented Function Implementation
 * Reference: IEC 61508-4:2010, Clause 3.5
 *
 * Implements SIF lifecycle, subsystem management, failure rate aggregation,
 * and compliance verification against IEC 61508 architectural constraints.
 */

#include "iec61508_sif.h"
#include <string.h>
#include <stdio.h>
#include <math.h>

/* ── SIF Initialization ──────────────────────────────────────────────────── */

void sif_init(iec61508_sif_t *sif)
{
    if (!sif) return;

    memset(sif, 0, sizeof(*sif));
    sif->target_sil  = SIL_1;
    sif->demand_mode = DEMAND_MODE_LOW;
    sif->demand_rate = 1.0;  /* 1 demand per year default */

    sif_init_subsystem(&sif->sensor, SUBSYS_SENSOR);
    sif_init_subsystem(&sif->logic_solver, SUBSYS_LOGIC_SOLVER);
    sif_init_subsystem(&sif->final_element, SUBSYS_FINAL_ELEMENT);
}

void sif_init_subsystem(iec61508_subsystem_t *sub, iec61508_subsystem_type_t type)
{
    if (!sub) return;

    memset(sub, 0, sizeof(*sub));
    sub->type               = type;
    sub->arch_type          = ARCH_TYPE_B;
    sub->lambda_du          = 0.0;
    sub->lambda_dd          = 0.0;
    sub->lambda_su          = 0.0;
    sub->lambda_sd          = 0.0;
    sub->dc                 = 0.0;
    sub->sff                = 1.0;
    sub->beta               = 0.10;
    sub->mttr               = 8.0;   /* 8 hours MTTR default */
    sub->proof_test_interval = 8760.0; /* 1 year = 8760 hours */
    sub->pfd_avg            = 0.0;
}

/* ── Failure Rate Calculations ────────────────────────────────────────────── */

double sif_calculate_lambda_total(const iec61508_subsystem_t *sub)
{
    if (!sub) return 0.0;

    return sub->lambda_du + sub->lambda_dd +
           sub->lambda_su + sub->lambda_sd;
}

double sif_calculate_sff(const iec61508_subsystem_t *sub)
{
    if (!sub) return 1.0;

    double lambda_total = sif_calculate_lambda_total(sub);

    /* If no failures, SFF is perfect (1.0) */
    if (lambda_total <= 0.0) return 1.0;

    /* SFF = safe_and_detected / total */
    double safe_and_detected = sub->lambda_sd + sub->lambda_su + sub->lambda_dd;
    return safe_and_detected / lambda_total;
}

double sif_calculate_dc(const iec61508_subsystem_t *sub)
{
    if (!sub) return 0.0;

    double lambda_d = sub->lambda_dd + sub->lambda_du;

    /* If no dangerous failures, DC is perfect (1.0) */
    if (lambda_d <= 0.0) return 1.0;

    /* DC = lambda_dd / (lambda_dd + lambda_du) */
    return sub->lambda_dd / lambda_d;
}

/* ── Architectural Constraints ────────────────────────────────────────────── */

int sif_hft_required(iec61508_sil_level_t sil, iec61508_arch_type_t arch_type,
                     double sff)
{
    if (sil == SIL_NONE || sil > SIL_4) return 0;

    if (arch_type == ARCH_TYPE_A) {
        /* Table 2: Type A subsystems (well-known failure modes) */
        if (sff < 0.60) {
            return (int)sil - 1;
        } else if (sff < 0.90) {
            if (sil >= SIL_4) return 3;
            if (sil >= SIL_3) return 1;
            if (sil >= SIL_2) return 1;
            return 0;
        } else if (sff < 0.99) {
            if (sil >= SIL_4) return 2;
            if (sil >= SIL_3) return 1;
            return 0;
        } else {
            if (sil >= SIL_4) return 1;
            return 0;
        }
    } else {
        /* Table 3: Type B subsystems */
        if (sff < 0.60) {
            if (sil >= SIL_4) return -1;
            return (int)sil - 1;
        } else if (sff < 0.90) {
            if (sil >= SIL_4) return -1;
            if (sil >= SIL_3) return 2;
            if (sil >= SIL_2) return 1;
            return 1;
        } else if (sff < 0.99) {
            if (sil >= SIL_4) return -1;
            if (sil >= SIL_3) return 1;
            if (sil >= SIL_2) return 1;
            return 0;
        } else {
            if (sil >= SIL_4) return -1;
            if (sil >= SIL_3) return 1;
            if (sil >= SIL_2) return 1;
            return 0;
        }
    }
}

int sif_validate_arch_constraints(const iec61508_sif_t *sif)
{
    if (!sif) return 0;

    int hft_req = sif_hft_required(sif->target_sil,
                                    sif->sensor.arch_type,
                                    sif->sensor.sff);
    if (hft_req < 0) return 0;

    hft_req = sif_hft_required(sif->target_sil,
                                sif->logic_solver.arch_type,
                                sif->logic_solver.sff);
    if (hft_req < 0) return 0;

    hft_req = sif_hft_required(sif->target_sil,
                                sif->final_element.arch_type,
                                sif->final_element.sff);
    if (hft_req < 0) return 0;

    return 1;
}

iec61508_demand_mode_t sif_demand_rate_to_mode(double demand_rate_per_year)
{
    if (demand_rate_per_year <= 0.0) return DEMAND_MODE_LOW;
    if (demand_rate_per_year <= 1.0) return DEMAND_MODE_LOW;
    return DEMAND_MODE_HIGH;
}

void sif_set_subsystem_failure_rates(iec61508_subsystem_t *sub,
                                     double lambda_total,
                                     double dc,
                                     double sff)
{
    if (!sub) return;

    if (dc < 0.0) dc = 0.0;
    if (dc > 1.0) dc = 1.0;
    if (sff < 0.0) sff = 0.0;
    if (sff > 1.0) sff = 1.0;

    double lambda_s = sff * lambda_total;
    double lambda_d = (1.0 - sff) * lambda_total;

    sub->lambda_sd = 0.5 * lambda_s;
    sub->lambda_su = 0.5 * lambda_s;
    sub->lambda_dd = dc * lambda_d;
    sub->lambda_du = (1.0 - dc) * lambda_d;
    sub->dc = dc;
    sub->sff = sff;
}

int sif_verify_compliance(const iec61508_sif_t *sif)
{
    if (!sif) return 0;

    if (sif->demand_mode == DEMAND_MODE_LOW) {
        if (!sil_validate_pfd(sif->target_sil, sif->total_pfd_avg)) {
            return 0;
        }
    }

    if (sif->demand_mode == DEMAND_MODE_HIGH ||
        sif->demand_mode == DEMAND_MODE_CONTINUOUS) {
        if (!sil_validate_pfh(sif->target_sil, sif->total_pfh)) {
            return 0;
        }
    }

    if (!sif_validate_arch_constraints(sif)) {
        return 0;
    }

    return 1;
}

void sif_init_srs(iec61508_srs_t *srs, const char *tag)
{
    if (!srs) return;

    memset(srs, 0, sizeof(*srs));
    if (tag) {
        strncpy(srs->sif_tag, tag, sizeof(srs->sif_tag) - 1);
        srs->sif_tag[sizeof(srs->sif_tag) - 1] = '\0';
    }
    srs->response_time_max_s    = 1.0;
    srs->process_safety_time_s  = 10.0;
    srs->requires_manual_reset  = 1;
    srs->bypass_inhibit_enabled = 0;
}