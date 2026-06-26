/*
 * iec61511_sil.c ? SIL Implementation per IEC 61511-1:2016
 * Reference: IEC 61511-1:2016, Clause 8 & 9, Tables 4-6
 *
 * Implements SIL level determination, validation, PFD/RRF conversions,
 * and architectural constraints per the IEC 61511 process industry standard.
 * IEC 61511 is the process-sector specific application of IEC 61508.
 *
 * Key differences from IEC 61508 mother standard:
 *   1. SIL 4 is strongly discouraged (IEC 61511-1 Note 5)
 *   2. Emphasizes inherently safer design to avoid SIL 4
 *   3. Process-industry-specific failure data sources (exida, OREDA)
 *   4. BPCS as a separate protection layer (not part of SIS)
 *   5. Specific requirements for field devices (sensors, valves)
 *
 * Architecture: All functions are O(1) complexity except as noted.
 * All boundary cases (zero, negative, NaN, DBL_MAX) are handled explicitly.
 */

#include "iec61511_sil.h"
#include <math.h>
#include <float.h>
#include <string.h>

/* ?? Internal: SIL Parameter Tables ?????????????????????????????????????????? */

/* PFD_avg upper bounds per IEC 61511-1 Table 4 (low demand mode) */
static const double sil_pfd_upper[5] = {
    [IEC61511_SIL_NONE] = 1.0,       /* PFD ? 1e-1 ? no SIL */
    [IEC61511_SIL_1]    = 1.0e-1,    /* PFD ? [1e-2, 1e-1) */
    [IEC61511_SIL_2]    = 1.0e-2,    /* PFD ? [1e-3, 1e-2) */
    [IEC61511_SIL_3]    = 1.0e-3,    /* PFD ? [1e-4, 1e-3) */
    [IEC61511_SIL_4]    = 1.0e-4     /* PFD ? [1e-5, 1e-4) */
};

static const double sil_pfd_lower[5] = {
    [IEC61511_SIL_NONE] = 1.0e-1,
    [IEC61511_SIL_1]    = 1.0e-2,
    [IEC61511_SIL_2]    = 1.0e-3,
    [IEC61511_SIL_3]    = 1.0e-4,
    [IEC61511_SIL_4]    = 1.0e-5
};

/* PFH upper bounds per IEC 61511-1 Table 5 (high demand mode) [h??] */
static const double sil_pfh_limit[5] = {
    [IEC61511_SIL_NONE] = DBL_MAX,
    [IEC61511_SIL_1]    = 1.0e-5,
    [IEC61511_SIL_2]    = 1.0e-6,
    [IEC61511_SIL_3]    = 1.0e-7,
    [IEC61511_SIL_4]    = 1.0e-8
};

/* Minimum RRF per SIL (RRF = 1 / PFD_upper) */
static const double sil_rrf_min[5] = {
    [IEC61511_SIL_NONE] = 1.0,
    [IEC61511_SIL_1]    = 1.0e1,
    [IEC61511_SIL_2]    = 1.0e2,
    [IEC61511_SIL_3]    = 1.0e3,
    [IEC61511_SIL_4]    = 1.0e4
};

/* ?? SIL Level Determination ???????????????????????????????????????????????? */

iec61511_sil_level_t iec61511_sil_from_pfd(double pfd_avg)
{
    /* Handle edge cases */
    if (pfd_avg != pfd_avg) {  /* NaN */
        return IEC61511_SIL_NONE;
    }
    if (pfd_avg <= 0.0) {
        /* PFD = 0: theoretically perfect (no failure possible),
         * but in practice this is unachievable. Return SIL_4 as
         * the most stringent level. */
        return IEC61511_SIL_4;
    }
    if (pfd_avg >= 1.0) {
        /* PFD ? 1 means system is always in failed state */
        return IEC61511_SIL_NONE;
    }

    /* Ordered SIL determination by PFD magnitude */
    if (pfd_avg < 1.0e-4) return IEC61511_SIL_4;
    if (pfd_avg < 1.0e-3) return IEC61511_SIL_3;
    if (pfd_avg < 1.0e-2) return IEC61511_SIL_2;
    if (pfd_avg < 1.0e-1) return IEC61511_SIL_1;
    return IEC61511_SIL_NONE;
}

iec61511_sil_level_t iec61511_sil_from_rrf(double rrf)
{
    /* RRF ? 1 means no meaningful risk reduction */
    if (rrf <= 1.0 || rrf != rrf) {
        return IEC61511_SIL_NONE;
    }
    /* Convert to PFD and delegate: PFD = 1/RRF */
    return iec61511_sil_from_pfd(1.0 / rrf);
}

iec61511_sil_level_t iec61511_sil_from_pfh(double pfh)
{
    if (pfh != pfh || pfh <= 0.0) {
        return IEC61511_SIL_4;  /* Zero failure rate = maximum safety */
    }
    if (pfh < 1.0e-8) return IEC61511_SIL_4;
    if (pfh < 1.0e-7) return IEC61511_SIL_3;
    if (pfh < 1.0e-6) return IEC61511_SIL_2;
    if (pfh < 1.0e-5) return IEC61511_SIL_1;
    return IEC61511_SIL_NONE;
}

/* ?? SIL Validation ?????????????????????????????????????????????????????????? */

int iec61511_sil_validate_pfd(iec61511_sil_level_t target, double achieved)
{
    if (target == IEC61511_SIL_NONE) {
        /* No SIL requirement ? always compliant */
        return 1;
    }
    if (achieved <= 0.0) {
        return 1;  /* Zero failure rate always passes */
    }
    if (achieved != achieved) {
        return 0;  /* NaN: cannot validate */
    }
    /* PFD_avg must be strictly less than the upper bound */
    return (achieved < sil_pfd_upper[target]) ? 1 : 0;
}

int iec61511_sil_validate_pfh(iec61511_sil_level_t target, double achieved)
{
    if (target == IEC61511_SIL_NONE) return 1;
    if (achieved <= 0.0) return 1;
    if (achieved != achieved) return 0;

    return (achieved < sil_pfh_limit[target]) ? 1 : 0;
}

/* ?? SIL Parameter Table ????????????????????????????????????????????????????? */

void iec61511_sil_get_table(iec61511_sil_level_t level,
                            iec61511_sil_table_t *table)
{
    if (!table) return;
    memset(table, 0, sizeof(*table));

    table->level = level;

    if (level == IEC61511_SIL_NONE) {
        table->pfd_lower = 1.0e-1;
        table->pfd_upper = 1.0;
        table->rrf_min   = 1.0;
        table->rrf_max   = 1.0e1;
        table->pfh_limit = DBL_MAX;
        return;
    }

    table->pfd_lower = sil_pfd_lower[level];
    table->pfd_upper = sil_pfd_upper[level];
    table->rrf_min   = sil_rrf_min[level];
    table->rrf_max   = 1.0 / sil_pfd_lower[level];  /* RRF = 1/PFD_lower */
    table->pfh_limit = sil_pfh_limit[level];

    /* ?? Architectural Constraints per IEC 61508-2 Tables 2 & 3 ??
     * Minimum HFT by SIL, Subsystem Type, and SFF band.
     * Type A: simple devices (well-known failure modes)
     * Type B: complex devices (microprocessors, smart instruments)
     *
     * Format: HFT required at SFF < 60%, 60-90%, 90-99%, ? 99%
     * -1 means "not achievable at this SIL"
     */
    switch (level) {
        case IEC61511_SIL_1:
            /* Type A: SIL 1 is achievable with HFT 0 at all SFF bands */
            table->type_a_hft_sff_lt60   = 0;
            table->type_a_hft_sff_60_90  = 0;
            table->type_a_hft_sff_90_99  = 0;
            table->type_a_hft_sff_ge99   = 0;
            /* Type B: SIL 1 requires HFT 1 if SFF < 60% */
            table->type_b_hft_sff_lt60   = 1;
            table->type_b_hft_sff_60_90  = 0;
            table->type_b_hft_sff_90_99  = 0;
            table->type_b_hft_sff_ge99   = 0;
            break;

        case IEC61511_SIL_2:
            table->type_a_hft_sff_lt60   = 1;
            table->type_a_hft_sff_60_90  = 1;
            table->type_a_hft_sff_90_99  = 0;
            table->type_a_hft_sff_ge99   = 0;
            table->type_b_hft_sff_lt60   = 1;
            table->type_b_hft_sff_60_90  = 1;
            table->type_b_hft_sff_90_99  = 1;
            table->type_b_hft_sff_ge99   = 1;
            break;

        case IEC61511_SIL_3:
            table->type_a_hft_sff_lt60   = 2;
            table->type_a_hft_sff_60_90  = 1;
            table->type_a_hft_sff_90_99  = 1;
            table->type_a_hft_sff_ge99   = 0;
            table->type_b_hft_sff_lt60   = 2;
            table->type_b_hft_sff_60_90  = 2;
            table->type_b_hft_sff_90_99  = 1;
            table->type_b_hft_sff_ge99   = 1;
            break;

        case IEC61511_SIL_4:
            table->type_a_hft_sff_lt60   = 3;
            table->type_a_hft_sff_60_90  = 3;
            table->type_a_hft_sff_90_99  = 2;
            table->type_a_hft_sff_ge99   = 1;
            /* Type B SIL 4: not achievable per IEC 61508-2 */
            table->type_b_hft_sff_lt60   = -1;
            table->type_b_hft_sff_60_90  = -1;
            table->type_b_hft_sff_90_99  = -1;
            table->type_b_hft_sff_ge99   = -1;
            break;

        default:
            break;
    }
}

int iec61511_sil_get_hft(iec61511_sil_level_t level, double sff,
                         iec61511_subsystem_type_t subsystem,
                         int *hft_out)
{
    iec61511_sil_table_t table;
    int hft = 0;

    if (!hft_out) return 0;
    *hft_out = -1;

    if (level == IEC61511_SIL_NONE) {
        *hft_out = 0;
        return 1;
    }

    iec61511_sil_get_table(level, &table);

    /* Choose HFT based on SFF band */
    if (sff < 0.0) sff = 0.0;
    if (sff > 1.0) sff = 1.0;

    if (sff < 0.60) {
        hft = (subsystem == IEC61511_TYPE_A)
            ? table.type_a_hft_sff_lt60
            : table.type_b_hft_sff_lt60;
    } else if (sff < 0.90) {
        hft = (subsystem == IEC61511_TYPE_A)
            ? table.type_a_hft_sff_60_90
            : table.type_b_hft_sff_60_90;
    } else if (sff < 0.99) {
        hft = (subsystem == IEC61511_TYPE_A)
            ? table.type_a_hft_sff_90_99
            : table.type_b_hft_sff_90_99;
    } else {
        hft = (subsystem == IEC61511_TYPE_A)
            ? table.type_a_hft_sff_ge99
            : table.type_b_hft_sff_ge99;
    }

    if (hft < 0) {
        return 0;  /* Not achievable */
    }
    *hft_out = hft;
    return 1;
}

/* ?? PFD/RRF Conversions ????????????????????????????????????????????????????? */

double iec61511_pfd_to_rrf(double pfd)
{
    if (pfd <= 0.0 || pfd != pfd) {
        return DBL_MAX;  /* Infinite risk reduction for zero PFD / error case */
    }
    if (pfd >= 1.0) {
        return 1.0;  /* PFD=1 ? no risk reduction */
    }
    return 1.0 / pfd;
}

double iec61511_rrf_to_pfd(double rrf)
{
    if (rrf <= 0.0 || rrf != rrf) {
        return DBL_MAX;
    }
    return 1.0 / rrf;
}

double iec61511_pfh_limit(iec61511_sil_level_t level)
{
    if (level > IEC61511_SIL_4) {
        return DBL_MAX;
    }
    return sil_pfh_limit[level];
}

/* ?? PFD Budget Allocation ???????????????????????????????????????????????????? */

void iec61511_sil_allocate_budget(const iec61511_sil_target_t *target,
                                  double *sensor_pfd, double *ls_pfd,
                                  double *fe_pfd)
{
    if (!target || !sensor_pfd || !ls_pfd || !fe_pfd) return;

    double total = target->total_pfd_required;

    /* If no target SIL, no budget allocation needed */
    if (target->target_sil == IEC61511_SIL_NONE) {
        *sensor_pfd = DBL_MAX;
        *ls_pfd     = DBL_MAX;
        *fe_pfd     = DBL_MAX;
        return;
    }

    /* Default allocation ratios if not set:
     * Sensors: 35% ? field instruments have highest failure rates
     * Logic Solver: 15% ? safety PLCs are highly reliable
     * Final Elements: 50% ? valves/actuators are dominant contributors */
    double s_frac = (target->sensor_budget > 0.0) ? target->sensor_budget : 0.35;
    double l_frac = (target->logic_solver_budget > 0.0) ? target->logic_solver_budget : 0.15;
    double f_frac = (target->final_element_budget > 0.0) ? target->final_element_budget : 0.50;

    /* Normalize fractions to sum to 1.0 */
    double sum = s_frac + l_frac + f_frac;
    if (sum <= 0.0) {
        s_frac = 0.35; l_frac = 0.15; f_frac = 0.50;
        sum = 1.0;
    }

    *sensor_pfd = total * (s_frac / sum);
    *ls_pfd     = total * (l_frac / sum);
    *fe_pfd     = total * (f_frac / sum);
}

int iec61511_sil_is_achievable(iec61511_sil_level_t level, int strictly_iec)
{
    if (level == IEC61511_SIL_NONE) return 1;
    if (level > IEC61511_SIL_4) return 0;

    /* Per IEC 61511-1 Clause 9.2.4 Note 5:
     * "It is generally not recommended to apply SIL 4 requirements
     *  in the process industry." ? inherently safer design should
     *  be used instead. */
    if (strictly_iec && level == IEC61511_SIL_4) {
        return 0;
    }

    return 1;
}
