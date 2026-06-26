/*
 * iec61508_sil.h — Safety Integrity Level (SIL) Definitions
 * Reference: IEC 61508-1:2010, Clause 7.6
 *
 * SIL defines the relative risk reduction provided by a Safety Instrumented
 * Function (SIF). Four levels (SIL 1–4) map to required Risk Reduction Factor
 * (RRF) and Probability of Failure on Demand (PFD_avg) ranges.
 *
 * Key formulas:
 *   RRF = 1 / PFD_avg
 *   SIL = floor(-log10(PFD_avg))  for low demand mode
 *   PFH = failure rate per hour for high demand / continuous mode
 *
 * Table 2, IEC 61508-1:
 *   SIL 4: PFD ∈ [1e-5, 1e-4), RRF ∈ (10000, 100000]
 *   SIL 3: PFD ∈ [1e-4, 1e-3), RRF ∈ (1000,  10000]
 *   SIL 2: PFD ∈ [1e-3, 1e-2), RRF ∈ (100,   1000]
 *   SIL 1: PFD ∈ [1e-2, 1e-1), RRF ∈ (10,    100]
 */

#ifndef IEC61508_SIL_H
#define IEC61508_SIL_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ── SIL Level Enumeration ───────────────────────────────────────────────── */
typedef enum {
    SIL_NONE = 0,
    SIL_1    = 1,
    SIL_2    = 2,
    SIL_3    = 3,
    SIL_4    = 4
} iec61508_sil_level_t;

/* ── Demand Mode ─────────────────────────────────────────────────────────── */
typedef enum {
    DEMAND_MODE_LOW,       /* demand ≤ 1/year, ≤ 2× proof test freq */
    DEMAND_MODE_HIGH,      /* demand > 1/year or > 2× proof test freq */
    DEMAND_MODE_CONTINUOUS /* safety function always active */
} iec61508_demand_mode_t;

/* ── SIL Parameter Structure ─────────────────────────────────────────────── */
typedef struct {
    iec61508_sil_level_t   level;
    iec61508_demand_mode_t demand_mode;
    double                  pfd_avg;
    double                  pfd_lower;
    double                  pfd_upper;
    double                  rrf;
    double                  pfh;
    double                  pfh_upper;
    int                     architectural_constraints_subsystem_type;
    int                     hft_min;
    double                  sff_min;
} iec61508_sil_params_t;

/* ── SIL to RRF Mappings ─────────────────────────────────────────────────── */

/**
 * sil_level_from_pfd — Determine SIL level from PFD_avg value.
 * Complexity: O(1). Source: IEC 61508-1:2010 Table 2.
 *
 * @param  pfd_avg  Probability of Failure on Demand (average)
 * @return          SIL level (SIL_NONE if PFD_avg >= 1e-1)
 */
iec61508_sil_level_t sil_level_from_pfd(double pfd_avg);

/**
 * sil_level_from_rrf — Determine SIL level from Risk Reduction Factor.
 * Complexity: O(1).
 *
 * @param  rrf  Risk Reduction Factor (RRF ≥ 1)
 * @return      Corresponding SIL level
 */
iec61508_sil_level_t sil_level_from_rrf(double rrf);

/**
 * sil_validate_pfd — Check if PFD_avg meets SIL target.
 * Complexity: O(1).
 *
 * @param  target   Desired SIL level
 * @param  pfd_avg  Achieved PFD_avg
 * @return          1 if compliant, 0 if not
 */
int sil_validate_pfd(iec61508_sil_level_t target, double pfd_avg);

/**
 * sil_validate_pfh — Check if PFH meets SIL target for high/continuous demand.
 * Complexity: O(1).
 *
 * @param  target  Desired SIL level
 * @param  pfh     Achieved PFH [h⁻¹]
 * @return         1 if compliant, 0 if not
 */
int sil_validate_pfh(iec61508_sil_level_t target, double pfh);

/**
 * sil_get_params — Fill SIL parameters structure for a given SIL level.
 * Complexity: O(1).
 *
 * @param  level        Target SIL level
 * @param  demand_mode  Low / High / Continuous demand mode
 * @param  params_out   Output parameter structure (caller-allocated)
 */
void sil_get_params(iec61508_sil_level_t level,
                    iec61508_demand_mode_t demand_mode,
                    iec61508_sil_params_t *params_out);

/**
 * sil_rrf_from_pfd — Compute Risk Reduction Factor from PFD_avg.
 *   RRF = 1 / PFD_avg
 * Complexity: O(1).
 *
 * @param  pfd_avg  Average PFD
 * @return          RRF value
 */
double sil_rrf_from_pfd(double pfd_avg);

/**
 * sil_pfd_from_rrf — Compute required PFD_avg from target RRF.
 *   PFD_avg = 1 / RRF
 * Complexity: O(1).
 *
 * @param  rrf  Required Risk Reduction Factor
 * @return      PFD_avg upper bound
 */
double sil_pfd_from_rrf(double rrf);

/**
 * sil_pfh_bound — Get the maximum allowable PFH for a SIL level.
 * IEC 61508-1 Table 3.
 * Complexity: O(1).
 *
 * @param  level  SIL level
 * @return        Maximum PFH [h⁻¹]
 */
double sil_pfh_bound(iec61508_sil_level_t level);

/**
 * sil_is_demand_mode_valid — Validate that the demand mode and SIL combination
 * is sensible per IEC 61508.
 * Complexity: O(1).
 */
int sil_is_demand_mode_valid(iec61508_sil_level_t level,
                             iec61508_demand_mode_t mode);

#ifdef __cplusplus
}
#endif

#endif /* IEC61508_SIL_H */
