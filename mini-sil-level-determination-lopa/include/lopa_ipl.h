/*
 * lopa_ipl.h ? Independent Protection Layer (IPL) Definitions
 * Reference: IEC 61511-3:2016 Annex F, CCPS LOPA Book Ch.5-6
 *
 * An IPL is a device, system, or action capable of preventing a scenario
 * from proceeding to its undesired consequence. Per CCPS/ISA-84.00.01,
 * each credited IPL must satisfy seven core attributes:
 *
 *   A1. Independence    ? from initiating event and other IPLs
 *   A2. Functionality   ? must detect + respond to the hazardous condition
 *   A3. Integrity       ? PFD must be quantifiable and auditable
 *   A4. Reliability     ? demonstrated performance under design conditions
 *   A5. Auditability    ? proof testing and performance history available
 *   A6. Access Security ? protected against unauthorized bypass/change
 *   A7. Management of Change ? documented change control process
 *
 *   Common "non-IPLs" that should NOT be credited (IEC 61511-3 F.3.2):
 *     - Training and certification alone (no hardware detection)
 *     - Procedures without hardware enforcement
 *     - Normal testing and inspection (may find, does not prevent)
 *     - Fire brigade response (mitigates, does not prevent)
 */

#ifndef LOPA_IPL_H
#define LOPA_IPL_H

#include "lopa_common.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ?? IPL Core Structure ??????????????????????????????????????????????????????? */
typedef struct {
    int               ipl_id;
    lopa_ipl_type_t   type;
    char              name[LOPA_MAX_NAME_LEN];
    char              description[LOPA_MAX_DESC_LEN];
    double            pfd;
    double            pfd_lower;
    double            pfd_upper;
    lopa_ipl_effectiveness_t effectiveness;
    int               is_independent;
    int               is_specific;
    int               is_auditable;
    int               is_accessible;
    int               is_moc_managed;
    double            proof_test_interval;
    double            spurious_trip_rate;
    double            demand_rate;
    int               is_credited;
    int               is_common_cause_excluded;
    int               diversity_group;
    double            conditional_modifier;
    lopa_cm_category_t cm_category;
} lopa_ipl_t;

/* ?? IPL Validation Result ???????????????????????????????????????????????????? */
typedef struct {
    int   all_independent;
    int   all_specific;
    int   all_auditable;
    int   all_accessible;
    int   all_moc_managed;
    int   common_cause_detected;
    int   diversity_violation;
    int   total_ipls_valid;
    int   total_ipls_rejected;
    char  rejection_reason[LOPA_MAX_DESC_LEN];
} lopa_ipl_validation_t;

/* ?? Default PFD Lookup Table ?????????????????????????????????????????????????? */
/*
 * IEC 61511-3 Annex F provides default PFD values for common IPLs
 * when site-specific data is unavailable.
 */
typedef struct {
    lopa_ipl_type_t type;
    double          pfd_min;
    double          pfd_max;
    double          pfd_typical;
    int             requires_independent_verification;
    int             max_creditable_in_series;
    int             is_always_independent;
} lopa_ipl_default_t;

/**
 * ipl_init ? Initialize an IPL with safe defaults.
 * Sets PFD=1.0 (no credit), all attributes to "not validated".
 * Complexity: O(1).
 *
 * @param ipl     Pointer to caller-allocated IPL struct
 * @param type    Type of protection layer
 * @param name    Human-readable name (truncated to LOPA_MAX_NAME_LEN-1)
 */
void ipl_init(lopa_ipl_t *ipl, lopa_ipl_type_t type, const char *name);

/**
 * ipl_get_default_pfd ? Look up typical PFD range for an IPL type.
 * Returns typical PFD value. lower/upper bounds written if pointers non-NULL.
 * Source: IEC 61511-3 Table F.1 and CCPS LOPA Table 5.1.
 * Complexity: O(1).
 *
 * @param type        IPL type
 * @param pfd_lower   Output: lower PFD bound (may be NULL)
 * @param pfd_upper   Output: upper PFD bound (may be NULL)
 * @return            Typical PFD value
 */
double ipl_get_default_pfd(lopa_ipl_type_t type, double *pfd_lower, double *pfd_upper);

/**
 * ipl_validate_independence ? Check if an IPL is independent from a given
 * initiating event category. Different IE categories have different
 * common-cause potentials with IPL types.
 *
 * Example: A BPCS control loop is NOT independent from IE_CONTROL_LOOP_FAILURE
 * (they share the same controller hardware).
 * Complexity: O(1).
 *
 * @param ipl         The IPL to check
 * @param ie_category The initiating event category
 * @return            1 if independent, 0 if not
 */
int ipl_validate_independence(const lopa_ipl_t *ipl, lopa_ie_category_t ie_category);

/**
 * ipl_validate_all_attributes ? Run full seven-attribute check on an IPL.
 * Updates IPL's internal validation flags (is_independent, etc.).
 * Returns 1 if all seven attributes pass, 0 otherwise.
 * Complexity: O(1).
 *
 * @param ipl  The IPL (modified in-place)
 * @return     1 if fully compliant, 0 if any attribute fails
 */
int ipl_validate_all_attributes(lopa_ipl_t *ipl);

/**
 * ipl_set_pfd ? Set the PFD for an IPL with range checking.
 * Rejects PFD outside [0, 1]. Also updates the effectiveness category.
 * Complexity: O(1).
 *
 * @param ipl  The IPL to modify
 * @param pfd  PFD value to assign
 * @return     1 on success, 0 if PFD out of range
 */
int ipl_set_pfd(lopa_ipl_t *ipl, double pfd);

/**
 * ipl_compute_aggregate_pfd ? Compute the compound PFD of multiple IPLs.
 * IPLs in series (all must fail for the hazard): PFD_compound = ? PFD_i
 * IPLs in parallel (any can prevent): same formula (each is a layer).
 *
 * Per CCPS LOPA, PFD of each IPL are treated as independent probabilities
 * (no common cause), so the mitigated event likelihood is:
 *   MEL = IE_freq ? ? PFD_i ? ? CM_j
 *
 * Complexity: O(N) where N = number of IPLs.
 *
 * @param ipls    Array of IPL pointers
 * @param n_ipls  Number of IPLs in the array
 * @return        Aggregate PFD = ? PFD_i, clamped to [0, 1]
 */
double ipl_compute_aggregate_pfd(const lopa_ipl_t *const *ipls, int n_ipls);

/**
 * ipl_is_redundant ? Check if two IPLs are functionally redundant.
 * Two IPLs are redundant if they protect the same scenario with the same
 * mechanism (same type) and share common failure modes.
 * Redundant IPLs should only be credited once.
 * Complexity: O(1).
 *
 * @param a  First IPL
 * @param b  Second IPL
 * @return   1 if redundant, 0 if distinct protection
 */
int ipl_is_redundant(const lopa_ipl_t *a, const lopa_ipl_t *b);

/**
 * ipl_check_diversity ? Verify that credited IPLs include adequate
 * diversity (different types / technologies). Per CCPS, at least 2
 * different IPL types should be present for high-consequence scenarios.
 * Complexity: O(N).
 *
 * @param ipls    Array of IPL pointers
 * @param n_ipls  Number of IPLs
 * @return        1 if diversity adequate, 0 if all same type
 */
int ipl_check_diversity(const lopa_ipl_t *const *ipls, int n_ipls);

/**
 * ipl_sort_by_pfd ? Sort IPL array by PFD (descending, worst first).
 * Insertion sort; O(N^2) but N ? LOPA_MAX_IPLS = 20, so effectively O(1).
 *
 * @param ipls    Array of IPL pointers (sorted in-place)
 * @param n_ipls  Number of IPLs
 */
void ipl_sort_by_pfd(lopa_ipl_t **ipls, int n_ipls);

/**
 * ipl_validate_set ? Validate entire set of IPLs in a scenario.
 * Checks: independence, specificity, auditability, diversity, absence
 * of common cause, and fills a validation report struct.
 * Complexity: O(N^2) for pairwise checks.
 *
 * @param ipls       Array of IPL pointers
 * @param n_ipls     Number of IPLs
 * @param ie_cat     Initiating event category for independence checks
 * @param report     Output validation report
 * @return           Total number of valid IPLs
 */
int ipl_validate_set(const lopa_ipl_t *const *ipls, int n_ipls,
                     lopa_ie_category_t ie_cat, lopa_ipl_validation_t *report);

/**
 * ipl_count_credited ? Count how many IPLs are currently credited
 * (is_credited == 1) in an array.
 * Complexity: O(N).
 *
 * @param ipls    Array of IPL pointers
 * @param n_ipls  Number of IPLs
 * @return        Count of credited IPLs
 */
int ipl_count_credited(const lopa_ipl_t *const *ipls, int n_ipls);

/**
 * ipl_effectiveness_from_pfd ? Map a PFD value to effectiveness category.
 * Complexity: O(1).
 */
lopa_ipl_effectiveness_t ipl_effectiveness_from_pfd(double pfd);

/**
 * ipl_get_type_name ? Return human-readable name for an IPL type.
 * Returns string literal; caller must not free.
 * Complexity: O(1).
 */
const char *ipl_get_type_name(lopa_ipl_type_t type);

#ifdef __cplusplus
}
#endif

#endif /* LOPA_IPL_H */
