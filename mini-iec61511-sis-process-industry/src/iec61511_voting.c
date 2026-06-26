/*
 * iec61511_voting.c ? Voting Architecture Analysis
 * Reference: IEC 61508-2:2010 Clause 7.4.4; IEC 61511-1:2016 Clause 11.4
 *
 * Implements voting architecture analysis including SFF computation,
 * PFD_avg for various MoON architectures, spurious trip rate estimation,
 * and architectural constraint verification per IEC 61508-2 Tables 2 & 3.
 */

#include "iec61511_voting.h"
#include "iec61511_sil.h"
#include "iec61511_pfdavg.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <math.h>

/* ?? Voting String Parser ???????????????????????????????????????????????????? */

int iec61511_voting_parse(const char *str, iec61511_voting_arch_t *arch)
{
    if (!str || !arch) return 0;

    memset(arch, 0, sizeof(*arch));

    /* Parse format: "MooN" or "MooND" (D for diagnostic)
     * e.g., "1oo1", "1oo2", "2oo3", "2oo4", "1oo2D", "1oo2d" */
    const char *p = str;
    int m = 0, n = 0;
    int has_d = 0;

    /* Read M */
    while (*p && isdigit((unsigned char)*p)) {
        m = m * 10 + (*p - '0');
        p++;
    }
    if (m == 0) return 0;

    /* Expect "oo" */
    if (*p != 'o' && *p != 'O') return 0;
    p++;
    if (*p != 'o' && *p != 'O') return 0;
    p++;

    /* Read N */
    while (*p && isdigit((unsigned char)*p)) {
        n = n * 10 + (*p - '0');
        p++;
    }
    if (n == 0) return 0;

    /* Optional D suffix */
    if (*p == 'D' || *p == 'd') {
        has_d = 1;
        p++;
    }

    /* Should be at end of string */
    if (*p != '\0') return 0;

    arch->m = m;
    arch->n = n;
    arch->hft = n - m;
    arch->has_diagnostics = has_d;

    return iec61511_voting_validate(arch);
}

int iec61511_voting_validate(const iec61511_voting_arch_t *arch)
{
    if (!arch) return 0;
    if (arch->m < 1 || arch->m > arch->n) return 0;
    if (arch->n < 1) return 0;
    if (arch->hft != arch->n - arch->m) return 0;
    return 1;
}

void iec61511_voting_analyze(const iec61511_voting_arch_t *arch,
                              iec61511_voting_result_t *result)
{
    if (!arch || !result) return;
    memset(result, 0, sizeof(*result));

    /* Safe Failure Fraction */
    double total = arch->lambda_s + arch->lambda_dd + arch->lambda_du;
    if (total > 0.0) {
        result->sff = (arch->lambda_s + arch->lambda_dd) / total;
    } else {
        result->sff = 1.0;  /* No failures ? perfect SFF */
    }

    /* Cap SFF at 1.0 */
    if (result->sff > 1.0) result->sff = 1.0;

    /* Compute PFD_avg based on voting architecture */
    iec61511_pfd_result_t pfd_res;
    memset(&pfd_res, 0, sizeof(pfd_res));

    if (arch->m == 1 && arch->n == 1) {
        iec61511_pfd_1oo1(arch->lambda_du, arch->ti, &pfd_res);
    } else if (arch->m == 1 && arch->n == 2) {
        if (arch->has_diagnostics) {
            iec61511_pfd_1oo2d(arch->lambda_du, arch->lambda_dd,
                               arch->ti, arch->mttr,
                               arch->beta, arch->beta_d, &pfd_res);
        } else {
            iec61511_pfd_1oo2(arch->lambda_du, arch->ti, arch->beta, &pfd_res);
        }
    } else if (arch->m == 2 && arch->n == 2) {
        iec61511_pfd_2oo2(arch->lambda_du, arch->ti, arch->beta, &pfd_res);
    } else if (arch->m == 2 && arch->n == 3) {
        iec61511_pfd_2oo3(arch->lambda_du, arch->ti, arch->beta, &pfd_res);
    } else if (arch->m == 2 && arch->n == 4) {
        iec61511_pfd_2oo4(arch->lambda_du, arch->ti, arch->beta, &pfd_res);
    }

    result->pfd_avg = pfd_res.pfd_total;

    /* Risk Reduction Factor */
    result->rrf = (pfd_res.pfd_total > 0.0)
                 ? 1.0 / pfd_res.pfd_total
                 : 1.0e10;

    /* Spurious Trip Rate [per year]
     *   STR_hourly = M ? ?_S  (simplified: any safe failure trips)
     *   STR_yearly = STR_hourly ? 8760 h/year */
    double str_hourly = 0.0;
    if (arch->m == 1 && arch->n > 1) {
        /* 1ooN: any channel safe failure ? spurious trip */
        str_hourly = (double)arch->n * arch->lambda_s;
    } else if (arch->m == 2 && arch->n == 3) {
        /* 2oo3: need 2 out of 3 safe failures simultaneously
         *   STR ? 6 ? ?_S  (IEC 61508-6 simplified) */
        str_hourly = 6.0 * arch->lambda_s;
    } else if (arch->m == 2 && arch->n == 4) {
        str_hourly = 12.0 * arch->lambda_s;
    } else {
        str_hourly = (double)arch->m * arch->lambda_s;
    }
    result->str_per_year = str_hourly * 8760.0;

    /* Mean Time To Fail Spurious [years] */
    result->mttfs = (str_hourly > 0.0) ? (1.0 / str_hourly) / 8760.0 : 1.0e10;

    /* Mean Time To Fail Dangerous [years]
     *   MTTFD = 1 / (?_DU_total) in years
     *   ?_DU_total = n ? ?_DU for m=n, otherwise reduced by voting */
    double lambda_du_total = (arch->m == arch->n)
                            ? (double)arch->n * arch->lambda_du
                            : arch->lambda_du;  /* Simplified */
    result->mttfd = (lambda_du_total > 0.0)
                   ? (1.0 / lambda_du_total) / 8760.0
                   : 1.0e10;

    /* Architectural constraints */
    result->hft_achieved = arch->hft;
    int hft_req = 0;
    int ok = iec61511_sil_get_hft(IEC61511_SIL_3, result->sff,
                                  IEC61511_TYPE_B, &hft_req);
    result->hft_required = hft_req;
    result->arch_constraint_ok = (ok && arch->hft >= hft_req) ? 1 : 0;

    /* Maximum SIL based on SFF and HFT */
    if (result->arch_constraint_ok && ok) {
        if (arch->hft >= 2 && result->sff >= 0.99) {
            result->max_sil_sff = IEC61511_SIL_3;
        } else if (arch->hft >= 1 && result->sff >= 0.90) {
            result->max_sil_sff = IEC61511_SIL_2;
        } else if (arch->hft >= 0) {
            result->max_sil_sff = IEC61511_SIL_1;
        } else {
            result->max_sil_sff = IEC61511_SIL_NONE;
        }
    } else {
        result->max_sil_sff = IEC61511_SIL_NONE;
    }
}

int iec61511_voting_compare(const iec61511_voting_arch_t *arch_a,
                            const iec61511_voting_arch_t *arch_b,
                            iec61511_sil_level_t target)
{
    if (!arch_a || !arch_b) return 0;

    iec61511_voting_result_t res_a, res_b;
    iec61511_voting_analyze(arch_a, &res_a);
    iec61511_voting_analyze(arch_b, &res_b);

    /* Criterion 1: SIL compliance */
    int a_ok = iec61511_sil_validate_pfd(target, res_a.pfd_avg);
    int b_ok = iec61511_sil_validate_pfd(target, res_b.pfd_avg);

    if (a_ok && !b_ok) return -1;  /* A preferred */
    if (!a_ok && b_ok) return 1;   /* B preferred */

    /* Criterion 2: Lower spurious trip rate */
    if (res_a.str_per_year < res_b.str_per_year) return -1;
    if (res_b.str_per_year < res_a.str_per_year) return 1;

    /* Criterion 3: Lower cost (fewer channels) */
    if (arch_a->n < arch_b->n) return -1;
    if (arch_b->n < arch_a->n) return 1;

    return 0;  /* Equivalent */
}

double iec61511_voting_sff(double lambda_s, double lambda_dd,
                           double lambda_du)
{
    double safe = lambda_s + lambda_dd;
    double total = lambda_s + lambda_dd + lambda_du;

    if (total <= 0.0 || total != total) return 1.0;
    if (safe < 0.0) safe = 0.0;

    double sff = safe / total;
    if (sff > 1.0) sff = 1.0;
    return sff;
}

double iec61511_voting_diagnostic_coverage(double lambda_dd,
                                           double lambda_du)
{
    double total_d = lambda_dd + lambda_du;

    if (total_d <= 0.0 || total_d != total_d) return 0.0;
    if (lambda_dd < 0.0) lambda_dd = 0.0;

    double dc = lambda_dd / total_d;
    if (dc > 1.0) dc = 1.0;
    return dc;
}
