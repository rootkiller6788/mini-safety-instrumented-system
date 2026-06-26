/*
 * iec61511_sil.h ? Safety Integrity Level (SIL) per IEC 61511-1:2016
 * Reference: IEC 61511-1:2016, Clause 8 & 9
 *
 * IEC 61511 is the process-industry sector standard derived from
 * IEC 61508. It defines SIL 1-4 for Safety Instrumented Functions
 * (SIFs) in the process industry.
 *
 * Key tables from IEC 61511-1:
 *   Table 4: SIL for low demand mode (PFD_avg ranges)
 *   Table 5: SIL for high demand / continuous mode (PFH ranges)
 *
 * Distinction from IEC 61508:
 *   IEC 61511 SIL 4 is achievable but rarely used (process industry
 *   typically uses SIL 1-3). SIL 4 is usually avoided by inherently
 *   safer design (ISD).
 *
 * Core formulas:
 *   PFD_avg = lambda_DU * TI / 2          (simplified 1oo1)
 *   RRF     = 1 / PFD_avg
 *   SIL is determined by order-of-magnitude bands
 */

#ifndef IEC61511_SIL_H
#define IEC61511_SIL_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ?? SIL Level Enumeration ????????????????????????????????????????????????? */
typedef enum {
    IEC61511_SIL_NONE = 0,
    IEC61511_SIL_1    = 1,
    IEC61511_SIL_2    = 2,
    IEC61511_SIL_3    = 3,
    IEC61511_SIL_4    = 4
} iec61511_sil_level_t;

/* ?? Demand Mode per IEC 61511-1 Clause 3.2.25/3.2.39 ?????????????????????? */
typedef enum {
    IEC61511_DEMAND_LOW,        /* Demand frequency ? 1/year */
    IEC61511_DEMAND_HIGH,       /* Demand frequency > 1/year */
    IEC61511_DEMAND_CONTINUOUS  /* Safety function always active */
} iec61511_demand_mode_t;

/* ?? Subsystem Type for Architectural Constraints ?????????????????????????? */
typedef enum {
    IEC61511_TYPE_A,  /* Simple: failure modes well-known, behavior predictable */
    IEC61511_TYPE_B   /* Complex: microprocessors, programmable logic */
} iec61511_subsystem_type_t;

/* ?? PFD / PFH Range Bounds Structure ?????????????????????????????????????? */
typedef struct {
    iec61511_sil_level_t level;
    double                pfd_lower;    /* Lower bound of PFD_avg range */
    double                pfd_upper;    /* Upper bound of PFD_avg range */
    double                rrf_min;      /* Minimum Risk Reduction Factor */
    double                rrf_max;      /* Maximum Risk Reduction Factor */
    double                pfh_limit;    /* Max PFH [h??] for high/continuous */
    /* Architectural constraints for Type A subsystems (IEC 61511-1 Table 6) */
    int                   type_a_hft_sff_lt60;
    int                   type_a_hft_sff_60_90;
    int                   type_a_hft_sff_90_99;
    int                   type_a_hft_sff_ge99;
    /* Architectural constraints for Type B subsystems */
    int                   type_b_hft_sff_lt60;
    int                   type_b_hft_sff_60_90;
    int                   type_b_hft_sff_90_99;
    int                   type_b_hft_sff_ge99;
} iec61511_sil_table_t;

/* ?? System-Level SIL Target ??????????????????????????????????????????????? */
typedef struct {
    iec61511_sil_level_t target_sil;
    iec61511_demand_mode_t demand_mode;
    double total_pfd_required;   /* Required system PFD_avg (upper bound) */
    double total_rrf_required;   /* Required system Risk Reduction Factor */
    /* Allocation to subsystems (fractional budget) */
    double sensor_budget;        /* Fraction of PFD allocated to sensors */
    double logic_solver_budget;  /* Fraction allocated to logic solver */
    double final_element_budget; /* Fraction allocated to final elements */
} iec61511_sil_target_t;

/* ?? SIL Level Determination ??????????????????????????????????????????????? */

/**
 * iec61511_sil_from_pfd ? Determine SIL from PFD_avg per IEC 61511-1 Table 4.
 * Complexity: O(1).
 * @param pfd_avg  Average Probability of Failure on Demand
 * @return         SIL level (SIL_NONE if PFD_avg >= 1e-1)
 */
iec61511_sil_level_t iec61511_sil_from_pfd(double pfd_avg);

/**
 * iec61511_sil_from_rrf ? Determine SIL from Risk Reduction Factor.
 * Complexity: O(1).
 * @param rrf  Risk Reduction Factor (number of times risk is reduced)
 * @return     SIL level
 */
iec61511_sil_level_t iec61511_sil_from_rrf(double rrf);

/**
 * iec61511_sil_from_pfh ? Determine SIL from PFH per IEC 61511-1 Table 5.
 * Complexity: O(1).
 * @param pfh  Probability of Failure per Hour [h??]
 * @return     SIL level
 */
iec61511_sil_level_t iec61511_sil_from_pfh(double pfh);

/* ?? SIL Validation ???????????????????????????????????????????????????????? */

/**
 * iec61511_sil_validate_pfd ? Verify PFD_avg meets SIL target.
 * Complexity: O(1).
 * @param target   Target SIL level
 * @param achieved Achieved PFD_avg
 * @return         1 if compliant, 0 otherwise
 */
int iec61511_sil_validate_pfd(iec61511_sil_level_t target, double achieved);

/**
 * iec61511_sil_validate_pfh ? Verify PFH meets SIL target.
 * Complexity: O(1).
 * @param target   Target SIL level
 * @param achieved Achieved PFH [h??]
 * @return         1 if compliant, 0 otherwise
 */
int iec61511_sil_validate_pfh(iec61511_sil_level_t target, double achieved);

/* ?? SIL Parameter Table ??????????????????????????????????????????????????? */

/**
 * iec61511_sil_get_table ? Fill SIL parameter table for a given level.
 * Source: IEC 61511-1:2016, Tables 4-6.
 * Complexity: O(1).
 * @param level    SIL level
 * @param table    Output table (caller-allocated)
 */
void iec61511_sil_get_table(iec61511_sil_level_t level,
                            iec61511_sil_table_t *table);

/**
 * iec61511_sil_get_hft ? Get minimum Hardware Fault Tolerance from
 * architectural constraints table.
 * IEC 61511-1 Clause 11.4, referencing IEC 61508-2 Tables 2 & 3.
 * Complexity: O(1).
 * @param level        SIL level
 * @param sff          Safe Failure Fraction [0, 1]
 * @param subsystem    Type A or Type B
 * @param hft_out      Output: minimum required HFT (negative = not achievable)
 * @return             1 if achievable at this SFF and SIL, 0 otherwise
 */
int iec61511_sil_get_hft(iec61511_sil_level_t level, double sff,
                         iec61511_subsystem_type_t subsystem,
                         int *hft_out);

/* ?? PFD/RRF Conversions ??????????????????????????????????????????????????? */

/**
 * iec61511_pfd_to_rrf ? Convert PFD_avg to Risk Reduction Factor.
 *   RRF = 1 / PFD_avg
 * Complexity: O(1). Handles edge cases (zero, negative, NaN).
 * @param pfd  PFD_avg value
 * @return     RRF (DBL_MAX if PFD ? 0)
 */
double iec61511_pfd_to_rrf(double pfd);

/**
 * iec61511_rrf_to_pfd ? Convert RRF to required PFD_avg upper bound.
 *   PFD = 1 / RRF
 * Complexity: O(1).
 * @param rrf  Risk Reduction Factor
 * @return     Required PFD_avg (DBL_MAX if RRF ? 0)
 */
double iec61511_rrf_to_pfd(double rrf);

/**
 * iec61511_pfh_limit ? Get PFH upper limit for a SIL level.
 * Source: IEC 61511-1 Table 5.
 * Complexity: O(1).
 * @param level  SIL level
 * @return       Max PFH [h??]
 */
double iec61511_pfh_limit(iec61511_sil_level_t level);

/**
 * iec61511_sil_allocate_budget ? Allocate PFD budget across SIS subsystems.
 * Typical allocation (IEC 61511-1 Annex B):
 *   Sensors: 35%, Logic Solver: 15%, Final Elements: 50%
 * Complexity: O(1).
 * @param target      Desired SIL target with allocation fractions
 * @param sensor_pfd  Output: max PFD_avg for sensor subsystem
 * @param ls_pfd      Output: max PFD_avg for logic solver
 * @param fe_pfd      Output: max PFD_avg for final elements
 */
void iec61511_sil_allocate_budget(const iec61511_sil_target_t *target,
                                  double *sensor_pfd, double *ls_pfd,
                                  double *fe_pfd);

/**
 * iec61511_sil_is_achievable ? Check if target SIL is achievable in the
 * process industry context (SIL 4 is discouraged per IEC 61511).
 * Complexity: O(1).
 * @param level          Target SIL
 * @param strictly_iec   If 1, SIL 4 returns 0 (discouraged by IEC 61511-1 Note 5)
 * @return               1 if achievable, 0 otherwise
 */
int iec61511_sil_is_achievable(iec61511_sil_level_t level,
                               int strictly_iec);

#ifdef __cplusplus
}
#endif

#endif /* IEC61511_SIL_H */
