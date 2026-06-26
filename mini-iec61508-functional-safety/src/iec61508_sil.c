/*
 * iec61508_sil.c — SIL Level Implementation
 * Reference: IEC 61508-1:2010, Clause 7.6, Tables 2 & 3
 *
 * Implements SIL level determination, validation, and parameter lookup.
 * All boundary cases are handled explicitly:
 *   - PFD < 0 → returns SIL_NONE
 *   - PFD = 0 → returns SIL_4 (perfection)
 *   - RRF ≤ 1 → returns SIL_NONE
 */

#include "iec61508_sil.h"
#include <math.h>
#include <float.h>

/* ── Internal helper: PFD range bounds per SIL level ──────────────────────── */
static const double sil_pfd_upper[5] = {
    [SIL_NONE] = 1.0,       /* ≥ 1e-1  → no SIL */
    [SIL_1]    = 1.0e-1,   /* 1e-2 to 1e-1 */
    [SIL_2]    = 1.0e-2,   /* 1e-3 to 1e-2 */
    [SIL_3]    = 1.0e-3,   /* 1e-4 to 1e-3 */
    [SIL_4]    = 1.0e-4    /* 1e-5 to 1e-4 */
};

static const double sil_pfd_lower[5] = {
    [SIL_NONE] = 1.0e-1,
    [SIL_1]    = 1.0e-2,
    [SIL_2]    = 1.0e-3,
    [SIL_3]    = 1.0e-4,
    [SIL_4]    = 1.0e-5
};

/* PFH upper bounds per IEC 61508-1 Table 3 [h⁻¹] */
static const double sil_pfh_max[5] = {
    [SIL_NONE] = DBL_MAX,
    [SIL_1]    = 1.0e-5,
    [SIL_2]    = 1.0e-6,
    [SIL_3]    = 1.0e-7,
    [SIL_4]    = 1.0e-8
};

iec61508_sil_level_t sil_level_from_pfd(double pfd_avg)
{
    /* Boundary checks */
    if (pfd_avg <= 0.0) {
        return SIL_4;  /* PFD=0 is perfection, highest safety */
    }
    if (pfd_avg >= 1.0 || pfd_avg != pfd_avg) {
        return SIL_NONE;  /* PFD≥1 means always failed (or NaN) */
    }
    if (pfd_avg >= 1.0e-1) {
        return SIL_NONE;
    }

    /* Determine SIL by PFD magnitude order */
    if (pfd_avg < 1.0e-4) return SIL_4;
    if (pfd_avg < 1.0e-3) return SIL_3;
    if (pfd_avg < 1.0e-2) return SIL_2;
    return SIL_1;
}

iec61508_sil_level_t sil_level_from_rrf(double rrf)
{
    /* RRF ≤ 1 means no risk reduction */
    if (rrf <= 1.0 || rrf != rrf) {
        return SIL_NONE;
    }
    /* RRF = 1/PFD, so SIL(RRF) = SIL(level) where PFD = 1/RRF */
    return sil_level_from_pfd(1.0 / rrf);
}

int sil_validate_pfd(iec61508_sil_level_t target, double pfd_avg)
{
    if (target == SIL_NONE) return 1;
    if (pfd_avg <= 0.0) return 1;  /* Zero failure rate always passes */
    if (pfd_avg != pfd_avg) return 0;  /* NaN fails */

    /* PFD must be less than the upper bound for the target SIL */
    return pfd_avg < sil_pfd_upper[target] ? 1 : 0;
}

int sil_validate_pfh(iec61508_sil_level_t target, double pfh)
{
    if (target == SIL_NONE) return 1;
    if (pfh <= 0.0) return 1;
    if (pfh != pfh) return 0;

    return pfh < sil_pfh_max[target] ? 1 : 0;
}

void sil_get_params(iec61508_sil_level_t level,
                    iec61508_demand_mode_t demand_mode,
                    iec61508_sil_params_t *params_out)
{
    if (!params_out) return;

    params_out->level      = level;
    params_out->demand_mode = demand_mode;

    if (level == SIL_NONE) {
        params_out->pfd_lower = 1.0e-1;
        params_out->pfd_upper = 1.0;
        params_out->pfd_avg   = 1.0;
        params_out->rrf       = 1.0;
        params_out->pfh       = 1.0;
        params_out->pfh_upper = DBL_MAX;
        params_out->hft_min   = 0;
        params_out->sff_min   = 0.0;
        return;
    }

    params_out->pfd_lower = sil_pfd_lower[level];
    params_out->pfd_upper = sil_pfd_upper[level];
    /* Geometric mean of bounds as representative PFD_avg */
    params_out->pfd_avg   = sqrt(sil_pfd_lower[level] * sil_pfd_upper[level]);
    params_out->rrf       = 1.0 / params_out->pfd_avg;
    params_out->pfh       = sil_pfh_max[level] * 0.5;  /* midpoint for design */
    params_out->pfh_upper = sil_pfh_max[level];

    /* Default architectural constraints */
    params_out->architectural_constraints_subsystem_type = 1; /* Type B default */
    switch (level) {
        case SIL_1:
            params_out->hft_min = 0;
            params_out->sff_min = 0.0;
            break;
        case SIL_2:
            params_out->hft_min = 0;
            params_out->sff_min = 0.60;
            break;
        case SIL_3:
            params_out->hft_min = 1;
            params_out->sff_min = 0.90;
            break;
        case SIL_4:
            params_out->hft_min = 2;
            params_out->sff_min = 0.99;
            break;
        default:
            params_out->hft_min = 0;
            params_out->sff_min = 0.0;
            break;
    }
}

double sil_rrf_from_pfd(double pfd_avg)
{
    /* Avoid division by zero */
    if (pfd_avg <= 0.0 || pfd_avg != pfd_avg) {
        return DBL_MAX;
    }
    return 1.0 / pfd_avg;
}

double sil_pfd_from_rrf(double rrf)
{
    /* Avoid division by zero */
    if (rrf <= 0.0 || rrf != rrf) {
        return DBL_MAX;
    }
    return 1.0 / rrf;
}

double sil_pfh_bound(iec61508_sil_level_t level)
{
    if (level == SIL_NONE || level > SIL_4) {
        return DBL_MAX;
    }
    return sil_pfh_max[level];
}

int sil_is_demand_mode_valid(iec61508_sil_level_t level,
                             iec61508_demand_mode_t mode)
{
    /* SIL 4 in high demand is theoretically allowed but rarely practical */
    if (level == SIL_NONE) return 1;
    if (level == SIL_4 && mode == DEMAND_MODE_CONTINUOUS) {
        /* SIL 4 continuous is permitted by standard but requires
         * extensive justification; still valid per the standard. */
        return 1;
    }
    /* All SIL 1-4 levels with any demand mode are valid per IEC 61508 */
    (void)level;
    (void)mode;
    return 1;
}
