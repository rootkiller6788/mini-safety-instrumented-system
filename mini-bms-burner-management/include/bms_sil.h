/**
 * @file include/bms_sil.h
 * @brief Safety Integrity Level (SIL) Computations — IEC 61508/61511
 *
 * This module implements quantitative SIL verification calculations.
 * Every function corresponds to a specific clause or equation in the standards.
 *
 * Reference Standards:
 *   - IEC 61508-6:2010 Annex B — Example methods for PFDavg calculation
 *   - IEC 61511-1:2016 §11.9 — Proof testing
 *   - ISA-TR84.00.02 — SIL Verification (simplified equations, partial-stroke)
 *
 * Knowledge Coverage: L4 (Engineering Laws), L5 (Algorithms/Methods)
 *
 * CMU 24-677 — Reliability block diagram analysis for safety functions
 * Stanford ENGR205 — Quantitative risk assessment for process safety
 * Cambridge — Safety case validation with formal reliability mathematics
 */

#ifndef BMS_SIL_H
#define BMS_SIL_H

#include "bms_core.h"
#include "bms_safety.h"
#include <stdint.h>
#include <stdbool.h>

/* ---------------------------------------------------------------------------
 * L4 — IEC 61508-6: PFDavg Calculation Models
 * ------------------------------------------------------------------------- */

/** Reliability parameters for a single channel */
typedef struct {
    double lambda_du;           /**< Dangerous undetected failure rate (per hour) */
    double lambda_dd;           /**< Dangerous detected failure rate (per hour) */
    double lambda_s;            /**< Safe failure rate (per hour) */
    double diagnostic_coverage; /**< DC = λ_dd / (λ_dd + λ_du) */
    double mttr_hours;          /**< Mean Time To Restoration (after detected fault) */
    double proof_test_interval_hours; /**< TI */
} bms_channel_reliability_t;

/** Full SIF reliability model */
typedef struct {
    bms_channel_reliability_t   channel[3];  /**< Up to 3 channels */
    bms_voting_architecture_t   architecture;
    uint32_t                    num_channels;
    double                      beta;        /**< Common-cause failure factor */
    double                      beta_d;      /**< CCF factor for diagnostic */
    double                      pf_avg;       /**< Computed PFDavg */
    double                      pfs_avg;      /**< Probability of failure safe (spurious trip) */
    double                      rrf;          /**< Risk reduction factor */
    bms_sil_level_t             achieved_sil; /**< SIL level achieved */
} bms_sif_reliability_t;

/* ---------------------------------------------------------------------------
 * L5 — Core Calculation Functions
 * ------------------------------------------------------------------------- */

/**
 * @brief  Calculate Safe Failure Fraction (SFF) per IEC 61508-2 §7.4.3.
 *
 *         SFF = (Σλ_s + Σλ_dd) / (Σλ_s + Σλ_dd + Σλ_du)
 *             = 1 − (Σλ_du / Σλ_total)
 *
 *         SFF determines the maximum SIL a channel can claim for a given HFT.
 *         (IEC 61508-2 Table 3)
 *
 * @param lambda_s    Sum of safe failure rates
 * @param lambda_dd   Sum of dangerous detected failure rates
 * @param lambda_du   Sum of dangerous undetected failure rates
 * @return SFF ∈ [0, 1], or -1 on invalid inputs
 */
double bms_calculate_sff(double lambda_s, double lambda_dd, double lambda_du);

/**
 * @brief  Calculate PFDavg for 1oo1 architecture.
 *         Simplified model: PFDavg_1oo1 = λ_du × TI / 2
 *         (IEC 61508-6 Eq. B.1)
 *
 *         Valid when: λ_du × TI ≪ 1  (typical for process sector)
 *
 * @param lambda_du   Dangerous undetected failure rate (per hour)
 * @param ti_hours    Proof test interval (hours)
 * @return PFDavg
 */
double bms_pfdavg_1oo1(double lambda_du, double ti_hours);

/**
 * @brief  Calculate PFDavg for 1oo2 architecture with CCF.
 *         PFDavg_1oo2 = ( (1−β)×λ_du×TI )² / 3 + β×λ_du×TI / 2
 *         (IEC 61508-6 Eq. B.3 + B.7)
 *
 *         The first term is independent failures, second term is CCF contribution.
 *
 * @param lambda_du   Per-channel dangerous undetected failure rate
 * @param ti_hours    Proof test interval
 * @param beta        Common cause failure factor β
 * @return PFDavg
 */
double bms_pfdavg_1oo2(double lambda_du, double ti_hours, double beta);

/**
 * @brief  Calculate PFDavg for 2oo3 architecture with CCF.
 *         PFDavg_2oo3 = (1−β)² × (λ_du×TI)² + β×λ_du×TI/2
 *         (IEC 61508-6 Eq. B.4 + B.7 simplified)
 *
 * @param lambda_du   Per-channel dangerous undetected failure rate
 * @param ti_hours    Proof test interval
 * @param beta        Common cause failure factor
 * @return PFDavg
 */
double bms_pfdavg_2oo3(double lambda_du, double ti_hours, double beta);

/**
 * @brief  Calculate PFDavg for 2oo2 architecture.
 *         2oo2 = both must fail to trip safely, but one failure causes
 *         dangerous failure (system does NOT trip when it should).
 *         PFDavg_2oo2 ≈ 2 × λ_du × TI  (worse than 1oo1 — susceptible to single failure)
 *
 *         Used for spurious trip protection, NOT for safety.
 *
 * @param lambda_du   Per-channel undetected failure rate
 * @param ti_hours    Proof test interval
 * @return PFDavg
 */
double bms_pfdavg_2oo2(double lambda_du, double ti_hours);

/**
 * @brief  General PFDavg calculation — dispatches to architecture-specific formula.
 *
 * @param rel  Reliability model with all parameters populated
 * @return 0 on success (pf_avg field populated), -1 on error
 */
int bms_pfdavg_calculate(bms_sif_reliability_t *rel);

/**
 * @brief  Compute PFSavg — Probability of Failure Safe (spurious trip rate).
 *         PFSavg_1oo1 = λ_s × MTTR / (1 + λ_s × MTTR)  ≈ λ_s × MTTR
 *
 *         For 2oo3: PFSavg ≈ 6 × (λ_s × MTTR)² + β × λ_s × MTTR
 *
 * @param rel  Reliability model (lambda_s, MTTR populated)
 * @return PFSavg, or -1 on error
 */
double bms_pfsavg_calculate(const bms_sif_reliability_t *rel);

/**
 * @brief  Determine achieved SIL from computed PFDavg per IEC 61508-1 Table 2.
 *
 * @param pf_avg  Computed average probability of failure on demand
 * @return Achieved SIL level
 */
bms_sil_level_t bms_sil_from_pfdavg(double pf_avg);

/**
 * @brief  Determine maximum allowable SIL for given HFT and SFF
 *         per IEC 61508-2 Table 3 (Type A device).
 *
 *         Type A threshold SFF < 60%:
 *           HFT=0 → SIL1, HFT=1 → SIL2, HFT=2 → SIL3
 *         60% ≤ SFF < 90%:
 *           HFT=0 → SIL2, HFT=1 → SIL3, HFT=2 → SIL4
 *         90% ≤ SFF < 99%:
 *           HFT=0 → SIL3, HFT=1 → SIL4, HFT=2 → SIL4
 *         SFF ≥ 99%:
 *           HFT=0 → SIL3, HFT=1 → SIL4, HFT=2 → SIL4
 *
 * @param sff  Safe failure fraction ∈ [0, 1]
 * @param hft  Hardware fault tolerance (0, 1, or 2)
 * @return Maximum SIL achievable, or SIL_NONE on invalid input
 */
bms_sil_level_t bms_max_sil_by_hft(double sff, int hft);

/**
 * @brief  Calculate the RRF improvement from adding partial-stroke testing.
 *         PST reduces λ_du effective by the PST coverage factor:
 *         λ_du_PST = λ_du × (1 − PST_coverage)
 *         Then compute % improvement in PFDavg.
 *
 * @param lambda_du       Original undetected failure rate
 * @param ti_hours        Proof test interval
 * @param pst_coverage    Fraction of failures detectable by PST (0.3–0.7 typical)
 * @param architecture    Voting architecture
 * @param beta            CCF factor (for 1oo2/2oo3)
 * @return Percentage reduction in PFDavg from PST
 */
double bms_pst_improvement(double lambda_du, double ti_hours, double pst_coverage,
                            bms_voting_architecture_t architecture, double beta);

/**
 * @brief  Calculate spurious trip rate (STR) for different architectures.
 *         Spurious trips are safety-availability concerns:
 *           STR_1oo1 = λ_s  (all safe failures cause trip)
 *           STR_1oo2 = 2 × λ_s × (λ_s × MTTR)  (both must fail safe near-simultaneously)
 *           STR_2oo3 = 6 × λ_s² × MTTR + β × λ_s
 *
 * @param rel  Reliability model
 * @return Spurious trip rate per hour
 */
double bms_spurious_trip_rate(const bms_sif_reliability_t *rel);

/**
 * @brief  Calculate required diagnostic coverage to achieve target PFDavg.
 *         Starting from PFDavg ≈ (1−DC) × λ_du × TI / 2, solve for DC:
 *         DC ≥ 1 − (2 × PFDavg_target) / (λ_du × TI)
 *
 * @param target_pf_avg   Target PFDavg
 * @param lambda_du       Total dangerous failure rate (per hour)
 * @param ti_hours        Proof test interval (hours)
 * @return Required DC ∈ [0, 1]
 */
double bms_required_diagnostic_coverage(double target_pf_avg,
                                         double lambda_du, double ti_hours);

/**
 * @brief  Compute total cost of safety lifecycle for a SIF.
 *         Total = (initial cost per channel × n_channels)
 *               + (annual maintenance × lifetime_years)
 *               + (proof test cost × lifetime_years / TI_years)
 *               + (spurious trip cost × STR × lifetime_hours)
 *
 * @param initial_per_channel    Hardware + engineering cost per channel
 * @param num_channels           Number of channels
 * @param annual_maintenance     Annual maintenance cost
 * @param lifetime_years         System lifetime
 * @param proof_test_cost        Cost per proof test
 * @param ti_years               Proof test interval in years
 * @param spurious_trip_cost     Cost per spurious trip
 * @param str_per_hour           Spurious trip rate
 * @return Total lifecycle cost
 */
double bms_safety_lifecycle_cost(double initial_per_channel, uint32_t num_channels,
                                  double annual_maintenance, double lifetime_years,
                                  double proof_test_cost, double ti_years,
                                  double spurious_trip_cost, double str_per_hour);

/**
 * @brief  Verify that a SIF meets all SIL requirement constraints.
 *         Checks: (a) PFDavg ≤ target, (b) HFT ≥ minimum, (c) SFF ≥ threshold.
 *
 * @param rel     Computed SIF reliability
 * @param target  Required SIL level
 * @return true if all constraints satisfied
 */
bool bms_verify_sif_compliance(const bms_sif_reliability_t *rel, bms_sil_level_t target);

/**
 * @brief  Estimate beta factor from CCF score per IEC 61508-6 Annex D.
 *
 * @param ccf_score  Score from CCF checklist (0-100+)
 * @return Beta factor ∈ [0.005, 0.10], or -1 on error
 */
double bms_ccf_beta_from_score(double ccf_score);

/**
 * @brief  Convert failure rate from FIT to per-hour.
 *         1 FIT = 1 failure per 10⁹ hours.
 *
 * @param fit_value  Failure rate in FIT
 * @return Failure rate per hour, or -1 on error
 */
double bms_lambda_fit_to_per_hour(double fit_value);

/**
 * @brief  Convert failure rate from per-hour to FIT.
 *
 * @param lambda_per_hour  Failure rate per hour
 * @return Failure rate in FIT, or -1 on error
 */
double bms_lambda_per_hour_to_fit(double lambda_per_hour);

/**
 * @brief  Convert failures-per-year to failures-per-hour.
 *
 * @param failures_per_year  Failures per year
 * @return Failure rate per hour, or -1 on error
 */
double bms_lambda_fpy_to_per_hour(double failures_per_year);

/**
 * @brief  Determine minimum HFT for a given SIL per IEC 61511-1 Table 6.
 *
 * @param target_sil  Target SIL level
 * @return Minimum HFT (0, 1, or 2), or -1 on error
 */
int bms_minimum_hft_for_sil(bms_sil_level_t target_sil);

/**
 * @brief  Compute system-level PFDavg for multiple subsystems in series.
 *         PFDavg_system ≈ Σ PFDavg_subsystem[i]
 *
 * @param pf_avg_subsystems  Array of subsystem PFDavg values
 * @param count              Number of subsystems
 * @return System PFDavg, or -1 on error
 */
double bms_system_pfdavg_series(const double pf_avg_subsystems[], uint32_t count);

#endif /* BMS_SIL_H */
