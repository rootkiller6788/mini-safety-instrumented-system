/*
 * iec61511_pfdavg.h ? PFD_avg Calculation for IEC 61511
 * Reference: IEC 61511-1:2016 Annex B; IEC 61508-6:2010
 *
 * This module implements PFD_avg (Average Probability of Failure on Demand)
 * calculations for various SIS architectures used in the process industry.
 * The simplified equations from IEC 61508-6 Annex B are used, with extensions
 * for proof test coverage and partial stroke testing common in IEC 61511.
 *
 * Core formulas (simplified, ?_DU * TI << 1):
 *
 *   Channel PFD_avg:
 *     PFD_avg_1oo1 = ?_DU * TI / 2
 *     PFD_avg_1oo2 = ((?_DU * TI)^2) / 3 + ? * ?_DU * TI / 2
 *     PFD_avg_2oo2 = ?_DU * TI
 *     PFD_avg_2oo3 = (?_DU * TI)^2 + ? * ?_DU * TI / 2
 *
 *   With proof test coverage PTC and diagnostic coverage DC:
 *     ?_DU_eff = ?_DU * (1 - PTC) + ?_DD * (1 - DC) / 2  ? contribution
 *     (The exact formulation depends on whether un-revealed failures
 *      are detected at proof test or only during a demand.)
 *
 *   Common Cause Failure (CCF) via beta factor:
 *     ?_CCF = ? * ? (common cause portion)
 *     ?_IND = (1 - ?) * ? (independent portion)
 */

#ifndef IEC61511_PFDAVG_H
#define IEC61511_PFDAVG_H

#include "iec61511_sif.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ?? PFD Result Structure ?????????????????????????????????????????????????? */
typedef struct {
    double pfd_independent;   /* PFD from independent failures */
    double pfd_common_cause;  /* PFD from common cause failures */
    double pfd_total;         /* Total PFD = independent + CCF */
    double pfd_dd;            /* PFD component from DD failures */
    double pfd_du;            /* PFD component from DU failures */
    double spurious_trip_rate; /* STR [h??] from safe failures */
} iec61511_pfd_result_t;

/* ?? PFD Calculation Functions ????????????????????????????????????????????? */

/**
 * iec61511_pfd_1oo1 ? PFD_avg for 1oo1 architecture.
 *   PFD = ?_DU * TI / 2
 * Complexity: O(1).
 * @param lambda_du   Dangerous undetected failure rate [h??]
 * @param ti          Proof test interval [h]
 * @param result      Output PFD breakdown
 */
void iec61511_pfd_1oo1(double lambda_du, int ti,
                       iec61511_pfd_result_t *result);

/**
 * iec61511_pfd_1oo2 ? PFD_avg for 1oo2 architecture (with CCF).
 *   PFD = ((?_DU * TI)^2) / 3 + ? * ?_DU * TI / 2
 *   Assumes identical channels.
 * Complexity: O(1).
 * @param lambda_du   DU failure rate per channel [h??]
 * @param ti          Proof test interval [h]
 * @param beta        Common cause beta factor [0, 1]
 * @param result      Output PFD breakdown
 */
void iec61511_pfd_1oo2(double lambda_du, int ti, double beta,
                       iec61511_pfd_result_t *result);

/**
 * iec61511_pfd_2oo2 ? PFD_avg for 2oo2 architecture.
 *   PFD = ?_DU * TI
 *   (Both channels must fail, more conservative than 1oo1)
 * Complexity: O(1).
 * @param lambda_du   DU failure rate per channel [h??]
 * @param ti          Proof test interval [h]
 * @param beta        CCF beta factor [0, 1]
 * @param result      Output PFD breakdown
 */
void iec61511_pfd_2oo2(double lambda_du, int ti, double beta,
                       iec61511_pfd_result_t *result);

/**
 * iec61511_pfd_2oo3 ? PFD_avg for 2oo3 architecture (with CCF).
 *   PFD = (?_DU * TI)^2 + ? * ?_DU * TI / 2
 * Complexity: O(1).
 * @param lambda_du   DU failure rate per channel [h??]
 * @param ti          Proof test interval [h]
 * @param beta        CCF beta factor [0, 1]
 * @param result      Output PFD breakdown
 */
void iec61511_pfd_2oo3(double lambda_du, int ti, double beta,
                       iec61511_pfd_result_t *result);

/**
 * iec61511_pfd_2oo4 ? PFD_avg for 2oo4 architecture.
 *   PFD = (?_DU * TI)^3 + ? * ?_DU * TI / 2
 * Complexity: O(1).
 * @param lambda_du   DU failure rate per channel [h??]
 * @param ti          Proof test interval [h]
 * @param beta        CCF beta factor [0, 1]
 * @param result      Output PFD breakdown
 */
void iec61511_pfd_2oo4(double lambda_du, int ti, double beta,
                       iec61511_pfd_result_t *result);

/**
 * iec61511_pfd_1oo2d ? PFD_avg for 1oo2 architecture with diagnostics.
 *   Includes DD failures effect on spurious trips.
 * Complexity: O(1).
 * @param lambda_du   DU failure rate per channel [h??]
 * @param lambda_dd   DD failure rate per channel [h??]
 * @param ti          Proof test interval [h]
 * @param mttr        Mean time to repair [h]
 * @param beta        CCF beta factor [0, 1]
 * @param beta_d      Diagnostic CCF beta factor [0, 1]
 * @param result      Output PFD breakdown
 */
void iec61511_pfd_1oo2d(double lambda_du, double lambda_dd, int ti,
                        double mttr, double beta, double beta_d,
                        iec61511_pfd_result_t *result);

/**
 * iec61511_pfd_with_proof_test_coverage ? Apply proof test coverage
 * factor to adjust effective DU failure rate.
 *   ?_DU_eff = ?_DU * (1 - PTC)
 * Complexity: O(1).
 * @param lambda_du   Nominal DU failure rate [h??]
 * @param ptc         Proof test coverage [0, 1]
 * @return            Effective DU failure rate
 */
double iec61511_pfd_apply_ptc(double lambda_du, double ptc);

/**
 * iec61511_pfd_with_partial_stroke ? Apply partial stroke test credit
 * to effective DU failure rate.
 *   ?_DU_eff = ?_DU * (1 - PST_coverage)
 *   Typically PST_coverage ? 0.50-0.70 for valves.
 * Complexity: O(1).
 * @param lambda_du    Nominal DU failure rate [h??]
 * @param pst_coverage Partial stroke test coverage [0, 1]
 * @return             Effective DU failure rate
 */
double iec61511_pfd_apply_pst(double lambda_du, double pst_coverage);

/**
 * iec61511_pfd_total_sif ? Compute total SIF PFD_avg from all subsystems.
 *   PFD_total = PFD_sensor + PFD_logic_solver + PFD_final_element
 * Complexity: O(1).
 * @param sif    SIF with populated subsystem PFD values
 * @return       Total SIF PFD_avg
 */
double iec61511_pfd_total_sif(const iec61511_sif_t *sif);

/**
 * iec61511_pfd_sensor_subsystem ? Compute sensor subsystem PFD_avg
 * based on voting architecture and parameters.
 * Complexity: O(1).
 * @param sensor  Sensor subsystem definition
 * @param result  Output PFD breakdown
 */
void iec61511_pfd_sensor_subsystem(const iec61511_sensor_subsystem_t *sensor,
                                   iec61511_pfd_result_t *result);

/**
 * iec61511_pfd_fe_subsystem ? Compute final element subsystem PFD_avg.
 * Supports partial stroke testing (PST) for valves.
 * Complexity: O(1).
 * @param fe     Final element subsystem definition
 * @param result Output PFD breakdown
 */
void iec61511_pfd_fe_subsystem(const iec61511_final_element_subsystem_t *fe,
                               iec61511_pfd_result_t *result);

/**
 * iec61511_pfd_ls_subsystem ? Compute logic solver subsystem PFD_avg.
 * Complexity: O(1).
 * @param ls     Logic solver subsystem
 * @param result Output PFD breakdown
 */
void iec61511_pfd_ls_subsystem(const iec61511_logic_solver_subsystem_t *ls,
                               iec61511_pfd_result_t *result);

/**
 * iec61511_verify_sif ? Full SIF verification: compute subsystem PFDs,
 * check SIL target compliance, verify architectural constraints.
 * Complexity: O(1).
 * @param sif    SIF with input parameters ? results filled in
 */
void iec61511_verify_sif(iec61511_sif_t *sif);

#ifdef __cplusplus
}
#endif

#endif /* IEC61511_PFDAVG_H */
