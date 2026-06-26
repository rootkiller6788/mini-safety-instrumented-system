/**
 * @file src/bms_sil.c
 * @brief SIL Calculation Engine — IEC 61508-6 / IEC 61511 Quantitative Verification
 *
 * This module implements all quantitative SIL-related calculations.
 * Every formula is directly referenced to its source clause in IEC 61508/61511.
 *
 * The goal is NOT to implement a full reliability analysis suite (that requires
 * tools like exida SILStat or DNV Phast), but to implement the core equations
 * that every control/safety engineer must understand.
 *
 * Knowledge Coverage: L4 (IEC 61508/61511 quantitative methods)
 *                     L5 (PFDavg formulae, architectural constraints)
 *
 * CMU 24-677 — Reliability block diagram mathematics
 * Cambridge — Probabilistic risk assessment for safety cases
 * Stanford ENGR205 — Quantitative risk analysis for process industry
 */

#include "bms_sil.h"
#include <math.h>
#include <string.h>
#include <stdio.h>

/* ---------------------------------------------------------------------------
 * L4 — Safe Failure Fraction (SFF)
 *
 * SFF = (λ_s + λ_dd) / (λ_s + λ_dd + λ_du)
 *
 * This is the fraction of failures that are EITHER:
 *   - Safe (cause spurious trip), OR
 *   - Dangerous but detected (and thus repaired before a demand occurs)
 *
 * SFF determines architectural constraints per IEC 61508-2 Table 3.
 *
 * Example: A pressure transmitter with:
 *   λ_s = 500 FIT, λ_dd = 300 FIT, λ_du = 200 FIT
 *   SFF = (500+300)/(500+300+200) = 800/1000 = 0.80 = 80%
 *
 * → Type A device, SFF ≥ 60% but < 90%:
 *     HFT=0 → max SIL2, HFT=1 → max SIL3, HFT=2 → max SIL4
 *
 * Note: λ_s + λ_dd + λ_du = λ_total
 *       1 FIT = 1 failure per 10⁹ hours
 * ------------------------------------------------------------------------- */

double bms_calculate_sff(double lambda_s, double lambda_dd, double lambda_du) {
    if (lambda_s < 0.0 || lambda_dd < 0.0 || lambda_du < 0.0) return -1.0;

    double denominator = lambda_s + lambda_dd + lambda_du;
    if (denominator <= 0.0) return -1.0; /* No failures → SFF undefined */

    return (lambda_s + lambda_dd) / denominator;
}

/* ---------------------------------------------------------------------------
 * L5 — PFDavg for 1oo1 Architecture
 *
 * IEC 61508-6 Eq. B.1 (simplified):
 *   PFDavg_1oo1 = λ_du × TI / 2
 *
 * Derivation:
 *   In a 1oo1 architecture, a single DU failure renders the SIF unavailable
 *   until the next proof test. Assuming failures are uniformly distributed
 *   over the test interval TI, the mean down-time = TI / 2.
 *
 *   PFDavg = λ_du × (mean down-time) = λ_du × TI / 2
 *
 * Validity: λ_du × TI ≪ 1 (failure probability per interval is small).
 * For the process sector, this is almost always valid.
 *
 * Example: λ_du = 5 × 10⁻⁷ / hour, TI = 8760 hours (1 year)
 *   PFDavg = 5e-7 × 8760 / 2 = 2.19 × 10⁻³ → SIL 2
 * ------------------------------------------------------------------------- */

double bms_pfdavg_1oo1(double lambda_du, double ti_hours) {
    if (lambda_du < 0.0 || ti_hours <= 0.0) return -1.0;

    return lambda_du * ti_hours / 2.0;
}

/* ---------------------------------------------------------------------------
 * L5 — PFDavg for 1oo2 Architecture with CCF
 *
 * IEC 61508-6 Eq. B.3 + B.7:
 *   PFDavg_1oo2 = ((1−β) × λ_du × TI)² / 3 + β × λ_du × TI / 2
 *
 * Breakdown:
 *   First term: independent failures. Both channels must fail independently
 *               for the SIF to be unavailable. For 1oo2, this is the probability
 *               that the second channel fails while the first is already down.
 *
 *               Mean downtime for the first failure = TI / 3 (because the second
 *               failure terminates the "first-failed" interval before the proof test).
 *
 *   Second term: common-cause failures (CCF). With probability β, a single event
 *                fails both channels simultaneously. This behaves like a 1oo1 system
 *                with a reduced failure rate β×λ_du.
 *
 * Typical β values:
 *   - Diverse hardware + diverse software: β ≈ 0.01 (1%)
 *   - Identical hardware, separate installation: β ≈ 0.05 (5%)
 *   - Same cabinet, shared power supply: β ≈ 0.10 (10%)
 *
 * Example: λ_du = 5e-7/h, TI = 8760h, β = 0.05
 *   Independent: ((0.95×5e-7×8760)²)/3 = (4.16e-3)²/3 = 5.77e-6
 *   CCF:         0.05×5e-7×8760/2 = 1.10e-4
 *   Total PFDavg ≈ 1.16e-4 → SIL 3
 *   (Improvement from SIL 2 to SIL 3 by adding a second channel)
 * ------------------------------------------------------------------------- */

double bms_pfdavg_1oo2(double lambda_du, double ti_hours, double beta) {
    if (lambda_du < 0.0 || ti_hours <= 0.0) return -1.0;
    if (beta < 0.0 || beta > 1.0) return -1.0;

    double independent = (1.0 - beta) * lambda_du * ti_hours;
    double ind_sq_term = (independent * independent) / 3.0;

    double ccf_term = beta * lambda_du * ti_hours / 2.0;

    return ind_sq_term + ccf_term;
}

/* ---------------------------------------------------------------------------
 * L5 — PFDavg for 2oo3 Architecture with CCF
 *
 * IEC 61508-6 Eq. B.4 + B.7 (simplified for process sector):
 *   PFDavg_2oo3 = (1−β)² × (λ_du × TI)² + β × λ_du × TI / 2
 *
 * A 2oo3 architecture requires 2 out of 3 channels to agree for the
 * safety function to be available. This tolerates:
 *   - One safe failure (spurious trip of one channel → system continues)
 *   - One dangerous failure (still have 2-of-3 to trip on demand)
 *
 * Advantages over 1oo2:
 *   - Better safety AND better availability (fewer spurious trips)
 *   - Can detect and isolate one faulty channel
 *
 * Disadvantages:
 *   - Three channels = higher cost
 *   - More complex maintenance
 *   - Voting logic required
 *
 * For BMS applications: 2oo3 is typical for high-consequence hazard scenarios
 * (e.g., large fired heater in a refinery with personnel proximity).
 * ------------------------------------------------------------------------- */

double bms_pfdavg_2oo3(double lambda_du, double ti_hours, double beta) {
    if (lambda_du < 0.0 || ti_hours <= 0.0) return -1.0;
    if (beta < 0.0 || beta > 1.0) return -1.0;

    double independent = (1.0 - beta) * lambda_du * ti_hours;
    /* For 2oo3, failure occurs when ≥2 channels have DU failures.
     * Probability ≈ 3 × P_two_failures (three ways to choose the two failed) */
    double ind_term = 3.0 * independent * independent;

    /* CCF: β×λ_du behaves like a 1oo1 channel (single-cause kills the train) */
    double ccf_term = beta * lambda_du * ti_hours / 2.0;

    return ind_term + ccf_term;
}

/* ---------------------------------------------------------------------------
 * L5 — PFDavg for 2oo2 Architecture
 *
 * 2oo2 means BOTH channels must agree the process is safe for the SIF
 * to NOT trip. If EITHER channel demands trip → safety action.
 *
 * This architecture is WORSE for safety than 1oo1 because a single DU
 * failure prevents the trip. It provides good spurious trip protection.
 *
 *   PFDavg_2oo2 = λ_du × TI  (roughly 2× worse than 1oo1)
 *
 * Used only when spurious trip is the dominant concern (e.g., compressor
 * anti-surge) and safety is adequately provided by other means.
 *
 * NOT suitable as the sole safety protection for BMS.
 * ------------------------------------------------------------------------- */

double bms_pfdavg_2oo2(double lambda_du, double ti_hours) {
    if (lambda_du < 0.0 || ti_hours <= 0.0) return -1.0;

    /* Both channels must fail DU → system fails dangerous.
     * Approximate: PFDavg ≈ 2 × λ_du × TI/2 = λ_du × TI
     * More precisely: PFDavg = λ_du × TI  (no benefit from redundancy) */
    return lambda_du * ti_hours;
}

/* ---------------------------------------------------------------------------
 * L5 — General PFDavg Dispatcher
 *
 * Routes to the correct calculation based on voting architecture.
 * Populates rel->pf_avg and rel->rrf.
 * ------------------------------------------------------------------------- */

int bms_pfdavg_calculate(bms_sif_reliability_t *rel) {
    if (!rel) return -1;
    if (rel->num_channels < 1 || rel->num_channels > 3) return -1;

    double lambda_du = rel->channel[0].lambda_du;
    double ti = rel->channel[0].proof_test_interval_hours;

    if (lambda_du < 0.0 || ti <= 0.0) return -1;

    double pf_avg = -1.0;

    switch (rel->architecture) {
        case HFT_1oo1:
            pf_avg = bms_pfdavg_1oo1(lambda_du, ti);
            break;
        case HFT_1oo2:
            pf_avg = bms_pfdavg_1oo2(lambda_du, ti, rel->beta);
            break;
        case HFT_2oo2:
            pf_avg = bms_pfdavg_2oo2(lambda_du, ti);
            break;
        case HFT_2oo3:
            pf_avg = bms_pfdavg_2oo3(lambda_du, ti, rel->beta);
            break;
        case HFT_1oo3: {
            /* 1oo3: any one channel trips → trip action.
             * Extremely safe (low PFDavg), poor availability (high STR).
             * PFDavg ≈ ((1−β)×λ_du×TI)³ / 4 + β×λ_du×TI/2 */
            double ind = (1.0 - rel->beta) * lambda_du * ti;
            pf_avg = (ind * ind * ind) / 4.0 + rel->beta * lambda_du * ti / 2.0;
            break;
        }
        default:
            return -1;
    }

    rel->pf_avg = pf_avg;
    rel->rrf = (pf_avg > 0.0) ? (1.0 / pf_avg) : -1.0;
    rel->achieved_sil = bms_sil_from_pfdavg(pf_avg);

    return 0;
}

/* ---------------------------------------------------------------------------
 * L5 — Probability of Failure Safe (Spurious Trip Rate)
 *
 * PFSavg_1oo1 ≈ λ_s × MTTR
 *
 * Spurious trips cause production loss but are "safe" failures.
 * For process plants, spurious trip cost can be $100k-$1M per event.
 *
 * For redundant architectures, PFSavg is lower because multiple
 * channels must fail "safe" simultaneously to cause a trip.
 * ------------------------------------------------------------------------- */

double bms_pfsavg_calculate(const bms_sif_reliability_t *rel) {
    if (!rel) return -1.0;
    if (rel->num_channels < 1 || rel->num_channels > 3) return -1.0;

    double lambda_s = rel->channel[0].lambda_s;
    double mttr = rel->channel[0].mttr_hours;

    if (lambda_s < 0.0 || mttr <= 0.0) return -1.0;

    switch (rel->architecture) {
        case HFT_1oo1:
        case HFT_2oo2:
            /* Any safe failure → trip */
            return lambda_s * mttr;

        case HFT_1oo2: {
            /* Both must fail safe near-simultaneously */
            double ind = 2.0 * lambda_s * lambda_s * mttr;
            double ccf = rel->beta * lambda_s * mttr;
            return ind + ccf;
        }

        case HFT_2oo3: {
            /* ≥2-of-3 safe failures → spurious trip */
            double ind = 6.0 * lambda_s * lambda_s * mttr;
            double ccf = rel->beta * lambda_s * mttr;
            return ind + ccf;
        }

        case HFT_1oo3: {
            /* Any safe failure → trip (worst availability) */
            return 3.0 * lambda_s * mttr;
        }

        default:
            return -1.0;
    }
}

/* ---------------------------------------------------------------------------
 * L4 — SIL from PFDavg (IEC 61508-1 Table 2)
 *
 * Mapping table:
 *   SIL 4: 10⁻⁵ ≤ PFDavg < 10⁻⁴    RRF ≥ 10,000
 *   SIL 3: 10⁻⁴ ≤ PFDavg < 10⁻³    RRF ≥ 1,000
 *   SIL 2: 10⁻³ ≤ PFDavg < 10⁻²    RRF ≥ 100
 *   SIL 1: 10⁻² ≤ PFDavg < 10⁻¹    RRF ≥ 10
 *   None:  PFDavg ≥ 10⁻¹
 *
 * Note: For low-demand mode only. High-demand/continuous mode
 * uses PFH (Probability of Failure per Hour) instead.
 * ------------------------------------------------------------------------- */

bms_sil_level_t bms_sil_from_pfdavg(double pf_avg) {
    if (pf_avg < 1e-5) return SIL_4;
    if (pf_avg < 1e-4) return SIL_3;
    if (pf_avg < 1e-3) return SIL_2;
    if (pf_avg < 1e-2) return SIL_1;
    return SIL_NONE;
}

/* ---------------------------------------------------------------------------
 * L4 — Maximum SIL by HFT and SFF (IEC 61508-2 Table 3)
 *
 * Architectural constraints for Type A devices.
 *
 * Type A = "simple" devices with well-known failure modes:
 *   - Pressure switches, level switches, relays, solenoids
 *   - Failure modes can be completely defined
 *   - Behaviour under fault conditions can be completely determined
 *   - Sufficient field failure data exists
 *
 * Type B = complex devices (microprocessor-based):
 *   - PLC safety modules, smart transmitters, intelligent valve positioners
 *   - Not all failure modes known
 *   - Stricter constraints: typically 1 SIL level lower than Type A
 *
 * This function implements Type A constraints.
 * ------------------------------------------------------------------------- */

bms_sil_level_t bms_max_sil_by_hft(double sff, int hft) {
    if (sff < 0.0 || sff > 1.0) return SIL_NONE;
    if (hft < 0 || hft > 2) return SIL_NONE;

    if (sff < 0.60) {
        /* SFF < 60%: poor diagnostics */
        if (hft == 0) return SIL_1;
        if (hft == 1) return SIL_2;
        if (hft == 2) return SIL_3;
    } else if (sff < 0.90) {
        /* 60% ≤ SFF < 90%: moderate diagnostics */
        if (hft == 0) return SIL_2;
        if (hft == 1) return SIL_3;
        if (hft == 2) return SIL_4;
    } else {
        /* SFF ≥ 90%: excellent diagnostics */
        if (hft == 0) return SIL_3;
        if (hft == 1) return SIL_4;
        if (hft == 2) return SIL_4;
    }

    return SIL_NONE;
}

/* ---------------------------------------------------------------------------
 * L5 — Partial Stroke Test (PST) Improvement
 *
 * PST increases effective diagnostic coverage by detecting a fraction
 * of DU failures without a full proof test.
 *
 * λ_du_effective = λ_du × (1 − PST_coverage)
 *
 * Then compute % reduction in PFDavg vs. no PST.
 *
 * Typical PST coverage values:
 *   - Pneumatic actuator + mechanical PST: 30-50%
 *   - Electric actuator with position feedback: 50-70%
 *   - Sophisticated multi-parameter PST: up to 90%
 *
 * Example: λ_du = 5e-7, TI = 8760h, 1oo1
 *   Without PST: PFDavg = 5e-7 × 8760/2 = 2.19e-3
 *   With 60% PST: λ_du = 2e-7, PFDavg = 8.76e-4 → 60% improvement
 * ------------------------------------------------------------------------- */

double bms_pst_improvement(double lambda_du, double ti_hours,
                            double pst_coverage,
                            bms_voting_architecture_t architecture,
                            double beta) {
    if (lambda_du < 0.0 || ti_hours <= 0.0) return -1.0;
    if (pst_coverage < 0.0 || pst_coverage > 1.0) return -1.0;

    double lambda_du_pst = lambda_du * (1.0 - pst_coverage);

    double pf_avg_without_pst = 0.0;
    double pf_avg_with_pst = 0.0;

    switch (architecture) {
        case HFT_1oo1:
            pf_avg_without_pst = bms_pfdavg_1oo1(lambda_du, ti_hours);
            pf_avg_with_pst    = bms_pfdavg_1oo1(lambda_du_pst, ti_hours);
            break;
        case HFT_1oo2:
            pf_avg_without_pst = bms_pfdavg_1oo2(lambda_du, ti_hours, beta);
            pf_avg_with_pst    = bms_pfdavg_1oo2(lambda_du_pst, ti_hours, beta);
            break;
        case HFT_2oo3:
            pf_avg_without_pst = bms_pfdavg_2oo3(lambda_du, ti_hours, beta);
            pf_avg_with_pst    = bms_pfdavg_2oo3(lambda_du_pst, ti_hours, beta);
            break;
        default:
            pf_avg_without_pst = bms_pfdavg_1oo1(lambda_du, ti_hours);
            pf_avg_with_pst    = bms_pfdavg_1oo1(lambda_du_pst, ti_hours);
            break;
    }

    if (pf_avg_without_pst <= 0.0) return -1.0;

    double reduction = pf_avg_without_pst - pf_avg_with_pst;
    return 100.0 * reduction / pf_avg_without_pst;
}

/* ---------------------------------------------------------------------------
 * L5 — Spurious Trip Rate Calculation
 *
 * Computes STR for the given architecture, accounting for
 * CCF contributions.
 * ------------------------------------------------------------------------- */

double bms_spurious_trip_rate(const bms_sif_reliability_t *rel) {
    if (!rel) return -1.0;
    if (rel->num_channels < 1 || rel->num_channels > 3) return -1.0;

    double lambda_s = rel->channel[0].lambda_s;
    double mttr = rel->channel[0].mttr_hours;
    double beta = rel->beta;

    if (lambda_s < 0.0 || mttr <= 0.0) return -1.0;

    switch (rel->architecture) {
        case HFT_1oo1:
        case HFT_2oo2:
            return lambda_s;
        case HFT_1oo2:
            return 2.0 * lambda_s * lambda_s * mttr + beta * lambda_s;
        case HFT_2oo3:
            return 6.0 * lambda_s * lambda_s * mttr + beta * lambda_s;
        case HFT_1oo3:
            return 3.0 * lambda_s;
        default:
            return -1.0;
    }
}

/* ---------------------------------------------------------------------------
 * L5 — Required Diagnostic Coverage
 *
 * Given a target PFDavg and device failure characteristics,
 * what DC is necessary to achieve the target?
 *
 * From PFDavg = (1−DC) × λ_du × TI / 2:
 *   DC = 1 − (2 × PFDavg_target) / (λ_du × TI)
 *
 * If required DC > 1.0: target is unachievable with this device
 *   → need better device (lower λ_du) OR shorter TI.
 * ------------------------------------------------------------------------- */

double bms_required_diagnostic_coverage(double target_pf_avg,
                                         double lambda_du, double ti_hours) {
    if (target_pf_avg <= 0.0 || lambda_du <= 0.0 || ti_hours <= 0.0) {
        return -1.0;
    }

    double required_dc = 1.0 - (2.0 * target_pf_avg) / (lambda_du * ti_hours);

    if (required_dc < 0.0) return 0.0;   /* Target easily met even with DC=0 */
    if (required_dc > 1.0) return 1.0;   /* Target unachievable */

    return required_dc;
}

/* ---------------------------------------------------------------------------
 * L5 — Safety Lifecycle Cost
 *
 * Total cost of ownership for a SIF over its design life.
 * Guides architectural decisions by balancing:
 *   - Higher SIL = more hardware = higher CAPEX
 *   - Higher SIL = fewer demands = lower OPEX (fewer accidents)
 *   - Spurious trips = production loss
 *
 * Optimum is where marginal cost of increased safety = marginal
 * benefit of reduced risk. (ALARP principle — As Low As Reasonably Practicable)
 * ------------------------------------------------------------------------- */

double bms_safety_lifecycle_cost(double initial_per_channel,
                                  uint32_t num_channels,
                                  double annual_maintenance,
                                  double lifetime_years,
                                  double proof_test_cost,
                                  double ti_years,
                                  double spurious_trip_cost,
                                  double str_per_hour) {
    if (lifetime_years <= 0.0 || ti_years <= 0.0) return -1.0;
    if (num_channels == 0) return -1.0;

    double capex = initial_per_channel * (double)num_channels;

    double maintenance_total = annual_maintenance * (double)num_channels * lifetime_years;

    double num_proof_tests = lifetime_years / ti_years;
    double proof_test_total = proof_test_cost * (double)num_channels * num_proof_tests;

    double lifetime_hours = lifetime_years * 8760.0;
    double expected_spurious_trips = str_per_hour * lifetime_hours;
    double spurious_total = spurious_trip_cost * expected_spurious_trips;

    return capex + maintenance_total + proof_test_total + spurious_total;
}

/* ---------------------------------------------------------------------------
 * L4 — SIF Compliance Verification
 *
 * Comprehensive check that a SIF meets all three SIL criteria:
 *   (a) PFDavg ≤ target maximum for claimed SIL (quantitative)
 *   (b) HFT ≥ minimum for claimed SIL (architectural constraint)
 *   (c) SFF ≥ minimum for the HFT level
 * ------------------------------------------------------------------------- */

bool bms_verify_sif_compliance(const bms_sif_reliability_t *rel,
                                bms_sil_level_t target) {
    if (!rel) return false;

    /* (a) Quantitative: PFDavg must satisfy target SIL */
    if (rel->pf_avg <= 0.0) return false;
    bms_sil_level_t achieved = bms_sil_from_pfdavg(rel->pf_avg);
    if (bms_sil_to_int(achieved) < bms_sil_to_int(target)) {
        return false; /* PFDavg doesn't meet target SIL */
    }

    /* (b) & (c) Architectural constraints */
    /* Compute SFF from channel data */
    double lambda_s  = rel->channel[0].lambda_s;
    double lambda_dd = rel->channel[0].lambda_dd;
    double lambda_du = rel->channel[0].lambda_du;
    double sff = bms_calculate_sff(lambda_s, lambda_dd, lambda_du);

    if (sff < 0.0) return false;

    /* Determine HFT from architecture */
    int hft = 0;
    switch (rel->architecture) {
        case HFT_1oo1: hft = 0; break;
        case HFT_1oo2: hft = 1; break;
        case HFT_2oo2: hft = 0; break; /* 2oo2 has HFT=0 for safety */
        case HFT_2oo3: hft = 1; break;
        case HFT_1oo3: hft = 2; break;
        default: hft = 0; break;
    }

    bms_sil_level_t max_by_hft = bms_max_sil_by_hft(sff, hft);
    if (bms_sil_to_int(max_by_hft) < bms_sil_to_int(target)) {
        return false; /* Architecture cannot support target SIL */
    }

    return true;
}

/* ---------------------------------------------------------------------------
 * L5 — Common Cause Failure (CCF) Scoring
 *
 * IEC 61508-6 Annex D provides a checklist-based method for estimating β.
 * Each question is scored 0 (best) to 10 (worst). Total score X maps to:
 *   X < 35: β ≈ 0.5%
 *   35 ≤ X < 65: β ≈ 1%
 *   65 ≤ X < 85: β ≈ 2%
 *   85 ≤ X < 100: β ≈ 5%
 *   X ≥ 100: β ≈ 10%
 *
 * This function interpolates β from a CCF score.
 * ------------------------------------------------------------------------- */

double bms_ccf_beta_from_score(double ccf_score) {
    if (ccf_score < 0.0) return -1.0;

    if (ccf_score < 35.0) return 0.005;
    if (ccf_score < 65.0) return 0.01;
    if (ccf_score < 85.0) return 0.02;
    if (ccf_score < 100.0) return 0.05;
    return 0.10;
}

/* ---------------------------------------------------------------------------
 * L5 — Lambda (failure rate) Unit Conversion
 *
 * Safety data comes in various units. This function converts between them.
 *
 * Units:
 *   1 FIT = 1 failure per 10⁹ hours
 *   1 FPMH = 1 failure per 10⁶ hours
 *   1 FPY = 1 failure per year (8760 hours)
 *
 * Conversion:
 *   lambda_per_hour = value_in_fit × 1e-9
 *   lambda_per_hour = value_in_fpmh × 1e-6
 *   lambda_per_hour = value_in_fpy / 8760.0
 * ------------------------------------------------------------------------- */

double bms_lambda_fit_to_per_hour(double fit_value) {
    if (fit_value < 0.0) return -1.0;
    return fit_value * 1e-9;
}

double bms_lambda_per_hour_to_fit(double lambda_per_hour) {
    if (lambda_per_hour < 0.0) return -1.0;
    return lambda_per_hour * 1e9;
}

double bms_lambda_fpy_to_per_hour(double failures_per_year) {
    if (failures_per_year < 0.0) return -1.0;
    return failures_per_year / 8760.0;
}

/* ---------------------------------------------------------------------------
 * L4 — Hardware Fault Tolerance (HFT) Determination
 *
 * Per IEC 61511-1 §11.4.4, the minimum HFT for a given SIL is:
 *
 *   SIL 1: minimum HFT = 0 (single channel acceptable)
 *   SIL 2: minimum HFT = 0 (single channel with diagnostics)
 *   SIL 3: minimum HFT = 1 (dual channel required)
 *   SIL 4: minimum HFT = 2 (triple channel required)
 *
 * However, for Type B devices or low SFF, the required HFT increases.
 *
 * This function returns the minimum HFT for a given SIL target
 * based on IEC 61511-1 Table 6.
 * ------------------------------------------------------------------------- */

int bms_minimum_hft_for_sil(bms_sil_level_t target_sil) {
    switch (target_sil) {
        case SIL_NONE: return 0;
        case SIL_1:    return 0;
        case SIL_2:    return 0;
        case SIL_3:    return 1;
        case SIL_4:    return 2;
        default:       return -1;
    }
}

/* ---------------------------------------------------------------------------
 * L5 — System-Level PFDavg (multiple SIFs in series)
 *
 * For a safety function composed of multiple subsystems in series
 * (sensor → logic solver → final element), PFDavg is approximately
 * the sum of individual PFDavg values (rare-event approximation):
 *
 *   PFDavg_system ≈ PFDavg_sensor + PFDavg_logic + PFDavg_final_element
 *
 * This is conservative because it assumes independence and
 * ignores the very small intersection terms (P₁×P₂).
 *
 * For a BMS: sensor (flame detector) + logic (BMS controller) + final (fuel valves)
 * ------------------------------------------------------------------------- */

double bms_system_pfdavg_series(const double pf_avg_subsystems[], uint32_t count) {
    if (!pf_avg_subsystems || count == 0) return -1.0;

    double total = 0.0;
    for (uint32_t i = 0; i < count; i++) {
        if (pf_avg_subsystems[i] < 0.0) return -1.0;
        total += pf_avg_subsystems[i];
    }
    return total;
}
