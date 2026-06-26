/*
 * iec61508_lifecycle.h — Safety Lifecycle Management
 * Reference: IEC 61508-1:2010, Clause 7 (Overall Safety Lifecycle)
 *
 * The IEC 61508 safety lifecycle defines 16 phases covering the entire
 * lifecycle of an E/E/PE safety-related system from concept through
 * decommissioning. Each phase has defined inputs, activities, and outputs.
 *
 * Phases (IEC 61508-1 Figure 2):
 *  1. Concept
 *  2. Overall scope definition
 *  3. Hazard and risk analysis
 *  4. Overall safety requirements
 *  5. Overall safety requirements allocation
 *  6. Overall operation and maintenance planning
 *  7. Overall safety validation planning
 *  8. Overall installation and commissioning planning
 *  9. E/E/PE safety requirements specification
 * 10. E/E/PE safety-related systems — realisation
 * 11. Other risk reduction measures — realisation
 * 12. Overall installation and commissioning
 * 13. Overall safety validation
 * 14. Overall operation, maintenance and repair
 * 15. Overall modification and retrofit
 * 16. Decommissioning or disposal
 *
 * V-model: Phases 9-10 form a V with verification activities.
 */

#ifndef IEC61508_LIFECYCLE_H
#define IEC61508_LIFECYCLE_H

#include "iec61508_sil.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ── Lifecycle Phase Enumeration ──────────────────────────────────────────── */
typedef enum {
    LC_CONCEPT                            = 1,
    LC_SCOPE_DEFINITION                   = 2,
    LC_HAZARD_RISK_ANALYSIS               = 3,
    LC_OVERALL_SAFETY_REQUIREMENTS        = 4,
    LC_SAFETY_REQUIREMENTS_ALLOCATION     = 5,
    LC_OPERATION_MAINTENANCE_PLANNING     = 6,
    LC_SAFETY_VALIDATION_PLANNING         = 7,
    LC_INSTALLATION_COMMISSIONING_PLANNING = 8,
    LC_E_E_PE_SAFETY_REQUIREMENTS         = 9,
    LC_E_E_PE_REALISATION                 = 10,
    LC_OTHER_RISK_REDUCTION_REALISATION   = 11,
    LC_INSTALLATION_COMMISSIONING         = 12,
    LC_SAFETY_VALIDATION                  = 13,
    LC_OPERATION_MAINTENANCE_REPAIR       = 14,
    LC_MODIFICATION_RETROFIT              = 15,
    LC_DECOMMISSIONING                    = 16
} iec61508_lifecycle_phase_t;

/* ── Phase Status ─────────────────────────────────────────────────────────── */
typedef enum {
    STATUS_PENDING    = 0,
    STATUS_IN_PROGRESS = 1,
    STATUS_COMPLETE   = 2,
    STATUS_VERIFIED   = 3,  /* Independently verified */
    STATUS_REJECTED   = 4
} iec61508_phase_status_t;

/* ── Lifecycle Phase Descriptor ───────────────────────────────────────────── */
typedef struct {
    iec61508_lifecycle_phase_t phase_id;
    char                       name[64];
    char                       description[256];
    iec61508_phase_status_t    status;
    int                        requires_independent_review;
    int                        functional_safety_assessment_required;
    int                        revision_number;
} iec61508_phase_t;

/* ── Safety Lifecycle Context ─────────────────────────────────────────────── */
typedef struct {
    char    project_name[128];
    char    euc_description[256];  /* Equipment Under Control description */
    iec61508_phase_t phases[16];
    int      current_phase;
    int      overall_sil_target;
    int      lifecycle_started;
    int      lifecycle_completed;
    char     functional_safety_assessment_report[256];
} iec61508_lifecycle_t;

/* ── Hazard and Risk Assessment ───────────────────────────────────────────── */
typedef struct {
    char     hazard_id[32];
    char     description[256];
    double   severity;         /* 1-4: minor, serious, major, catastrophic */
    double   likelihood;       /* Frequency of hazardous event [year⁻¹] */
    double   risk_no_protection;    /* Risk without SIS */
    double   tolerable_risk;        /* Tolerable risk target */
    double   required_risk_reduction; /* Risk reduction needed = risk / tolerable */
    iec61508_sil_level_t required_sil; /* Derived required SIL */
    int      alarp_demonstrated;  /* As Low As Reasonably Practicable */
} iec61508_hazard_t;

/* ── API ──────────────────────────────────────────────────────────────────── */

/**
 * lifecycle_init — Initialize safety lifecycle context.
 * Complexity: O(1).
 */
void lifecycle_init(iec61508_lifecycle_t *lc, const char *project_name);

/**
 * lifecycle_next_phase — Advance to the next lifecycle phase.
 * Validates that current phase is complete before advancing.
 * Complexity: O(1).
 *
 * @return 0 on success, -1 if current phase incomplete
 */
int lifecycle_next_phase(iec61508_lifecycle_t *lc);

/**
 * lifecycle_complete_phase — Mark a specific phase as complete.
 * Complexity: O(1).
 */
void lifecycle_complete_phase(iec61508_lifecycle_t *lc,
                              iec61508_lifecycle_phase_t phase);

/**
 * lifecycle_verify_phase — Mark a phase as independently verified.
 * Complexity: O(1).
 */
void lifecycle_verify_phase(iec61508_lifecycle_t *lc,
                            iec61508_lifecycle_phase_t phase);

/**
 * lifecycle_get_phase — Get pointer to phase descriptor.
 * Complexity: O(1).
 */
iec61508_phase_t *lifecycle_get_phase(iec61508_lifecycle_t *lc,
                                       iec61508_lifecycle_phase_t phase);

/**
 * lifecycle_is_phase_complete — Check if a specific phase is complete.
 * Complexity: O(1).
 */
int lifecycle_is_phase_complete(const iec61508_lifecycle_t *lc,
                                iec61508_lifecycle_phase_t phase);

/**
 * lifecycle_requires_fsa — Check if current phase requires
 * Functional Safety Assessment.
 * Complexity: O(1).
 */
int lifecycle_requires_fsa(const iec61508_lifecycle_t *lc,
                           iec61508_lifecycle_phase_t phase);

/**
 * hazard_init — Initialize a hazard record.
 * Complexity: O(1).
 */
void hazard_init(iec61508_hazard_t *h, const char *id, const char *desc);

/**
 * hazard_calculate_required_risk_reduction — Compute required RRF from
 * unprotected risk and tolerable risk.
 *   RRF = risk_no_protection / tolerable_risk
 * Complexity: O(1).
 */
double hazard_calculate_required_risk_reduction(const iec61508_hazard_t *h);

/**
 * hazard_determine_sil — Determine SIL from risk reduction requirement.
 * Wraps sil_level_from_rrf.
 * Complexity: O(1).
 */
iec61508_sil_level_t hazard_determine_sil(const iec61508_hazard_t *h);

/**
 * lifecycle_audit_trail — Generate a summary of completed phases
 * for safety audit documentation.
 * Complexity: O(N) where N = 16 phases.
 */
void lifecycle_audit_trail(const iec61508_lifecycle_t *lc,
                           char *buffer, size_t buffer_size);

#ifdef __cplusplus
}
#endif

#endif /* IEC61508_LIFECYCLE_H */
