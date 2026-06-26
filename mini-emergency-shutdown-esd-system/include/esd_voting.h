/**
 * @file include/esd_voting.h
 * @brief ESD Voting Architectures — MooN Voting, CCF, PFDavg Calculation
 *
 * Reference Standards:
 *   - IEC 61508-6:2010 Annex B — PFDavg equations for MooN architectures
 *   - IEC 61511-1:2016 Annex F — Architectural constraints
 *   - ISA-TR84.00.02 — SIL Verification of Safety Instrumented Functions
 *   - OLF 070 — Norwegian Oil & Gas guidelines for SIS
 *
 * Knowledge Coverage: L3 (Structures), L4 (Laws), L5 (Algorithms)
 *
 * Voting architectures form the mathematical backbone of SIS reliability.
 * M-out-of-N (MooN) voting balances safety (trip on demand) against
 * availability (spurious trip avoidance).
 *
 * Key architectures:
 *   1oo1 — Single channel, no fault tolerance (HFT=0)
 *   1oo2 — Dual channel, trip on ANY ONE trip (HFT=1, max safety)
 *   2oo2 — Dual channel, trip only when BOTH trip (HFT=0, max availability)
 *   2oo3 — Triple channel, trip on TWO of THREE (HFT=1, balanced)
 *   2oo4 — Quad channel, trip on TWO of FOUR (HFT=2, high integrity)
 *
 * MIT 2.171 — Probabilistic reliability models for safety systems
 * Stanford EE392 — Bayesian analysis of voting architectures
 * CMU 24-677 — Markov reliability for redundant safety channels
 * Georgia Tech ECE 6550 — Nonlinear reliability optimisation
 * Purdue ME 575 — Industrial SIL verification methodology
 */

#ifndef ESD_VOTING_H
#define ESD_VOTING_H

#include <stdint.h>
#include <stdbool.h>
#include <math.h>

/* ===========================================================================
 * L1 — Voting Architecture Enumeration
 * =========================================================================== */

typedef enum {
    ESD_VOTING_1oo1 = 0,
    ESD_VOTING_1oo2 = 1,
    ESD_VOTING_2oo2 = 2,
    ESD_VOTING_2oo3 = 3,
    ESD_VOTING_2oo4 = 4,
    ESD_VOTING_3oo4 = 5,
    ESD_VOTING_COUNT = 6
} esd_voting_architecture_t;

extern const char* esd_voting_architecture_names[ESD_VOTING_COUNT];

/* ===========================================================================
 * L1 — SIL Level Definition (IEC 61508-1 Table 2)
 *
 * SIL is determined by required RRF = 1/PFDavg.
 *
 * SIL  PFDavg Range         RRF Range        HFT (Type A)
 * ---  ------------         ---------        ------------
 * 1    >= 10^-2 to < 10^-1  10 to 100        0
 * 2    >= 10^-3 to < 10^-2  100 to 1000      1
 * 3    >= 10^-4 to < 10^-3  1000 to 10000    1
 * 4    >= 10^-5 to < 10^-4  10000 to 100000  2
 * =========================================================================== */

typedef enum {
    ESD_SIL_NONE     = 0,
    ESD_SIL_1        = 1,
    ESD_SIL_2        = 2,
    ESD_SIL_3        = 3,
    ESD_SIL_4        = 4
} esd_sil_level_t;

/** SIL verification result structure */
typedef struct {
    double pfdavg;            /**< Calculated PFDavg */
    double rrf;               /**< Risk Reduction Factor = 1/PFDavg */
    double str;               /**< Spurious Trip Rate (trips/year) */
    double mttf_spurious;     /**< Mean Time To Fail Spurious (years) */
    double sff;               /**< Safe Failure Fraction */
    int    hft;               /**< Hardware Fault Tolerance */
    esd_sil_level_t achieved_sil;
    bool   arch_constraint_ok; /**< Does architecture meet HFT req? */
    bool   pfdavg_ok;          /**< Does PFDavg meet SIL target? */
    bool   sff_ok;             /**< Does SFF meet architectural constraints? */
} esd_sil_verification_t;

/* ===========================================================================
 * L1 — PFDavg Calculation Parameters (per IEC 61508-6)
 *
 * PFDavg for low-demand mode:
 *
 *   1oo1:  PFDavg = lambda_du * TI / 2
 *
 *   1oo2:  PFDavg = ((1-beta)*lambda_du*TI)^2 / 3 + beta*lambda_du*TI/2
 *
 *   2oo3:  PFDavg = 3*((1-beta)*lambda_du*TI)^2 + beta*lambda_du*TI/2
 *
 *   2oo4:  PFDavg = 4*((1-beta)*lambda_du*TI)^3 + beta*lambda_du*TI/2
 *
 *   1oo2D: PFDavg uses diagnostic coverage (DC) to reduce beta.
 *
 * where:
 *   lambda_du = dangerous undetected failure rate (per hour)
 *   TI = proof test interval (hours)
 *   beta = common cause failure factor (0.0 to 0.20 typical)
 *   MTTR = mean time to restoration (8 hours typical)
 * =========================================================================== */

typedef struct {
    double lambda_du;         /**< Dangerous undetected failure rate (/hr) */
    double lambda_dd;         /**< Dangerous detected failure rate (/hr) */
    double lambda_s;          /**< Safe failure rate (/hr) */
    double ti_hours;          /**< Proof test interval (hours) */
    double beta;              /**< Common cause beta factor (0.0-1.0) */
    double beta_d;            /**< Beta for detectable failures */
    double mttr_hours;        /**< Mean time to restoration (hours) */
    double dc;                /**< Diagnostic coverage (0.0-1.0) */
    esd_voting_architecture_t architecture;
} esd_pfdavg_params_t;

/* ===========================================================================
 * L4 — PFDavg Theorem Implementations
 * =========================================================================== */

/**
 * Compute PFDavg for 1oo1 architecture.
 *
 * Theorem (IEC 61508-6 Eq. B.1):
 *   PFDavg_1oo1 = lambda_du * TI / 2
 *
 * Valid when lambda_du * TI << 1 (low-demand assumption).
 * Complexity: O(1)
 *
 * @param lambda_du  Dangerous undetected failure rate (/hr)
 * @param ti_hours   Proof test interval (hours)
 * @return PFDavg (dimensionless, probability)
 */
double esd_pfdavg_1oo1(double lambda_du, double ti_hours);

/**
 * Compute PFDavg for 1oo2 architecture with common cause.
 *
 * Theorem (IEC 61508-6 Eq. B.3 + B.7):
 *   PFDavg_1oo2 = ((1-beta)*lambda_du*TI)^2 / 3 + beta*lambda_du*TI/2
 *
 * First term: independent failures (both must fail).
 * Second term: common cause failures (beta fraction).
 * Complexity: O(1)
 */
double esd_pfdavg_1oo2(double lambda_du, double ti_hours, double beta);

/**
 * Compute PFDavg for 2oo2 architecture.
 *
 * Theorem (IEC 61508-6 Eq. B.2):
 *   PFDavg_2oo2 = 2 * lambda_du * TI / 2 = lambda_du * TI
 *
 * Both channels must trip for safety action — doubles PFDavg vs 1oo1.
 * Complexity: O(1)
 */
double esd_pfdavg_2oo2(double lambda_du, double ti_hours);

/**
 * Compute PFDavg for 2oo3 architecture with common cause.
 *
 * Theorem (IEC 61508-6 Eq. B.4 + B.7):
 *   PFDavg_2oo3 = 3*((1-beta)*lambda_du*TI)^2 + beta*lambda_du*TI/2
 *
 * Any 2 of 3 must agree for trip.
 * Complexity: O(1)
 */
double esd_pfdavg_2oo3(double lambda_du, double ti_hours, double beta);

/**
 * Compute PFDavg for 2oo4 architecture with common cause.
 *
 * Theorem (IEC 61508-6):
 *   PFDavg_2oo4 = 4*((1-beta)*lambda_du*TI)^3 + beta*lambda_du*TI/2
 *
 * HFT=2, highest integrity architecture.
 * Complexity: O(1)
 */
double esd_pfdavg_2oo4(double lambda_du, double ti_hours, double beta);

/**
 * Compute PFDavg for 1oo2D architecture (with diagnostics).
 *
 * Theorem (IEC 61508-6 Eq. B.5):
 *   PFDavg_1oo2D accounts for diagnostic coverage reducing CCF.
 *   beta_eff = beta * (1 - DC)^2
 *   Then use 1oo2 formula with beta_eff.
 *
 * Complexity: O(1)
 */
double esd_pfdavg_1oo2d(double lambda_du, double ti_hours,
                         double beta, double dc);

/**
 * Generic PFDavg dispatcher — calls correct architecture-specific function.
 * Complexity: O(1)
 */
double esd_pfdavg_compute(const esd_pfdavg_params_t *params);

/* ===========================================================================
 * L4 — Safe Failure Fraction (IEC 61508-2 section 7.4.3)
 *
 * Theorem:
 *   SFF = (lambda_s + lambda_dd) / (lambda_s + lambda_dd + lambda_du)
 *       = 1 - lambda_du / lambda_total
 *
 * SFF determines architectural constraints (HFT requirements):
 *   SFF < 60%  -> HFT requirement increases
 *   SFF 60-90% -> Type A: HFT=1 for SIL2, HFT=2 for SIL3
 *   SFF 90-99% -> Type A: HFT=0 for SIL2, HFT=1 for SIL3
 *   SFF >= 99% -> Type A: HFT=0 for SIL3
 *
 * Complexity: O(1)
 * =========================================================================== */

double esd_sff_compute(double lambda_s, double lambda_dd, double lambda_du);

/* ===========================================================================
 * L4 — Architectural Constraints (IEC 61508-2 Table 3)
 *
 * Determines the maximum SIL achievable for a given HFT and SFF.
 * Returns true if the architecture supports the required SIL.
 * =========================================================================== */

typedef enum {
    ESD_DEVICE_TYPE_A = 0,  /**< Simple devices (relays, valves) */
    ESD_DEVICE_TYPE_B = 1   /**< Complex devices (microprocessors) */
} esd_device_type_t;

bool esd_architectural_constraint_check(int hft, double sff,
                                         esd_sil_level_t sil_target,
                                         esd_device_type_t device_type);

/* ===========================================================================
 * L5 — MooN Voting Logic (sensor trip evaluation)
 *
 * For sensor voting groups, determines if the group should trip
 * based on M-out-of-N logic.
 * =========================================================================== */

/**
 * Evaluate MooN voting for a group of binary trip states.
 *
 * @param trip_states  Array of bool (true = in trip)
 * @param n            Total number of channels
 * @param m            Required number to confirm trip
 * @return true if at least m of n channels are in trip
 *
 * Complexity: O(n) linear scan of trip states
 */
bool esd_voting_moon_evaluate(const bool *trip_states, uint32_t n, uint32_t m);

/**
 * Determine required M value for a given voting architecture.
 * Returns 0 if architecture is invalid.
 */
uint32_t esd_voting_required_m(esd_voting_architecture_t arch);

/**
 * Get HFT (Hardware Fault Tolerance) for voting architecture.
 */
int esd_voting_hft(esd_voting_architecture_t arch);

/* ===========================================================================
 * L5 — Spurious Trip Rate Calculation
 *
 * Spurious trips (nuisance trips) are caused by safe failures.
 * They reduce production availability without improving safety.
 *
 * STR_1oo1 = lambda_s (trips per hour)
 * STR_1oo2 = 2 * lambda_s  (worse — any one safe failure trips)
 * STR_2oo3 = 6 * lambda_s^2 * MTTR (much better)
 *
 * Complexity: O(1)
 * =========================================================================== */

/**
 * Compute spurious trip rate for given parameters.
 *
 * @param lambda_s   Safe failure rate (/hr)
 * @param arch       Voting architecture
 * @param mttr_hours Mean time to restoration (hours)
 * @return Spurious trip rate (trips per hour)
 */
double esd_str_compute(double lambda_s, esd_voting_architecture_t arch,
                       double mttr_hours);

/* ===========================================================================
 * L5 — SIL Verification (full analysis)
 *
 * Combines PFDavg, SFF, architectural constraints, and STR
 * into a complete SIL verification report.
 * =========================================================================== */

/**
 * Perform complete SIL verification for a SIF.
 *
 * @param params      PFDavg calculation parameters
 * @param sil_target  Required SIL level
 * @param dev_type    Type A or Type B device
 * @param result      Output: populated verification result
 *
 * Complexity: O(1)
 */
void esd_sil_verify(const esd_pfdavg_params_t *params,
                     esd_sil_level_t sil_target,
                     esd_device_type_t dev_type,
                     esd_sil_verification_t *result);

/**
 * Compute overall PFDavg for a complete SIF.
 * PFDavg_SIF = PFDavg_sensor + PFDavg_logic + PFDavg_final_element
 *
 * Per IEC 61508-6, subsystem PFDavg values sum to give SIF PFDavg.
 *
 * @param pfd_sensor         PFDavg of sensor subsystem
 * @param pfd_logic_solver   PFDavg of logic solver
 * @param pfd_final_element  PFDavg of final element subsystem
 * @return Total SIF PFDavg
 *
 * Complexity: O(1)
 */
double esd_sif_pfdavg_total(double pfd_sensor, double pfd_logic_solver,
                             double pfd_final_element);

/**
 * Compute minimum proof test interval to achieve target PFDavg.
 *
 * Rearranges PFDavg = lambda_du * TI / 2 to solve for TI:
 *   TI_max = 2 * PFDavg_target / lambda_du
 *
 * @param lambda_du       Dangerous undetected failure rate (/hr)
 * @param pfdavg_target   Target PFDavg
 * @return Maximum allowed proof test interval (hours)
 *
 * Complexity: O(1)
 */
double esd_max_proof_test_interval(double lambda_du, double pfdavg_target);

/**
 * Compute PFDavg for a given proof test interval with imperfect tests.
 *
 * Theorem (IEC 61508-6 Eq. B.6):
 *   PFDavg = lambda_du * TI * PTC / 2 + lambda_du * LT * (1-PTC) / 2
 *
 * where PTC = Proof Test Coverage (fraction of failures detectable by test).
 *       LT  = lifetime (between major turnarounds).
 *
 * @param lambda_du  Dangerous undetected failure rate (/hr)
 * @param ti_hours   Proof test interval (hours)
 * @param ptc        Proof test coverage (0.0-1.0)
 * @param lt_hours   Equipment lifetime / turnaround interval (hours)
 * @return PFDavg with imperfect proof test coverage
 *
 * Complexity: O(1)
 */
double esd_pfdavg_with_ptc(double lambda_du, double ti_hours,
                            double ptc, double lt_hours);

#endif /* ESD_VOTING_H */
