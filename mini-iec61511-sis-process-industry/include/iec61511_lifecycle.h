/*
 * iec61511_lifecycle.h ? SIS Safety Lifecycle per IEC 61511-1:2016
 * Reference: IEC 61511-1:2016, Clause 5-8, Figure 7
 *
 * The IEC 61511 SIS Safety Lifecycle defines the phases from initial
 * concept through decommissioning. It is a systematic approach to
 * ensure that SIS achieves and maintains the required functional safety.
 *
 * SIS Lifecycle Phases per IEC 61511-1 Figure 7:
 *   1. Hazard and Risk Assessment (HAZOP, HAZID)
 *   2. Allocation of Safety Functions to Protection Layers
 *   3. SIS Safety Requirements Specification (SRS)
 *   4. SIS Design and Engineering
 *   5. SIS Installation, Commissioning and Validation
 *   6. SIS Operation and Maintenance
 *   7. SIS Modification
 *   8. SIS Decommissioning
 *
 * Key management activities throughout lifecycle:
 *   - Functional Safety Assessment (FSA)
 *   - Functional Safety Audit
 *   - Verification
 *   - Management of Change (MOC)
 *   - Competency Management
 */

#ifndef IEC61511_LIFECYCLE_H
#define IEC61511_LIFECYCLE_H

#include "iec61511_sil.h"
#include <stdint.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ?? Lifecycle Phase Enumeration ???????????????????????????????????????????? */
typedef enum {
    IEC61511_PHASE_HAZARD_RISK_ASSESS    = 0,  /* HAZOP/HAZID */
    IEC61511_PHASE_PROTECTION_LAYERS     = 1,  /* LOPA / IPL allocation */
    IEC61511_PHASE_SAFETY_REQ_SPEC       = 2,  /* SRS development */
    IEC61511_PHASE_SIS_DESIGN            = 3,  /* SIS design & engineering */
    IEC61511_PHASE_SIS_INSTALL_COMM      = 4,  /* Installation & commissioning */
    IEC61511_PHASE_SIS_VALIDATION        = 5,  /* Validation / FAT / SAT */
    IEC61511_PHASE_OPERATION_MAINT       = 6,  /* Operation & maintenance */
    IEC61511_PHASE_MODIFICATION          = 7,  /* Modification per MOC */
    IEC61511_PHASE_DECOMMISSIONING       = 8   /* End of service life */
} iec61511_lifecycle_phase_t;

/* ?? Phase Status ?????????????????????????????????????????????????????????? */
typedef enum {
    IEC61511_PHASE_STATUS_NOT_STARTED = 0,
    IEC61511_PHASE_STATUS_IN_PROGRESS = 1,
    IEC61511_PHASE_STATUS_COMPLETE    = 2,
    IEC61511_PHASE_STATUS_OVERDUE     = 3,
    IEC61511_PHASE_STATUS_SUSPENDED   = 4
} iec61511_phase_status_t;

/* ?? Functional Safety Assessment (FSA) Stage ?????????????????????????????? */
typedef enum {
    IEC61511_FSA_STAGE_1 = 1,  /* After HRA & SRS */
    IEC61511_FSA_STAGE_2 = 2,  /* After SIS design, before installation */
    IEC61511_FSA_STAGE_3 = 3,  /* After installation & commissioning */
    IEC61511_FSA_STAGE_4 = 4,  /* During operation (periodic) */
    IEC61511_FSA_STAGE_5 = 5   /* Prior to modification */
} iec61511_fsa_stage_t;

/* ?? Competency Record ????????????????????????????????????????????????????? */
typedef struct {
    char    role[128];           /* Job role / responsibility */
    char    qualifications[256]; /* Education, training, certifications */
    int     years_experience;    /* Years in functional safety */
    int     fse_certified;       /* 1 = TUV FS Engineer or equivalent */
    time_t  last_training;       /* Date of last functional safety training */
    char    records_ref[256];    /* Reference to competency records */
} iec61511_competency_t;

/* ?? Lifecycle Phase Record ???????????????????????????????????????????????? */
typedef struct {
    iec61511_lifecycle_phase_t  phase;
    iec61511_phase_status_t     status;
    char                        responsible_party[128];
    time_t                      planned_start;
    time_t                      planned_completion;
    time_t                      actual_start;
    time_t                      actual_completion;
    int                         fsa_required;   /* FSA stage required at this phase */
    iec61511_fsa_stage_t        fsa_stage;
    int                         fsa_completed;
    char                        verification_ref[256]; /* V&V documentation ref */
    char                        deliverables[512];     /* List of deliverables */
    int                         signoff_required;
    int                         signoff_obtained;
} iec61511_lifecycle_phase_record_t;

/* ?? Complete SIS Lifecycle Record ????????????????????????????????????????? */
typedef struct {
    char                        project_name[128];
    char                        facility[128];
    char                        sis_identifier[64];
    iec61511_lifecycle_phase_record_t  phases[9];   /* One per lifecycle phase */
    iec61511_competency_t       *competency_records;
    int                         num_competency_records;
    int                         audit_count; /* Number of FS audits performed */
    time_t                      last_audit;
    int                         moc_count;   /* Number of Management of Change */
    char                        documentation_ref[256];
    /* Compliance metrics */
    int                         phases_overdue;
    int                         fsas_overdue;
    int                         total_open_findings;
    int                         total_closed_findings;
} iec61511_lifecycle_t;

/* ?? Lifecycle Management Functions ???????????????????????????????????????? */

/**
 * iec61511_lifecycle_init ? Initialize a SIS lifecycle record.
 * All phases set to NOT_STARTED. All dates set to 0.
 * Complexity: O(1).
 * @param lc       Lifecycle record
 * @param project  Project identifier
 * @param sis_id   SIS identifier
 */
void iec61511_lifecycle_init(iec61511_lifecycle_t *lc,
                             const char *project, const char *sis_id);

/**
 * iec61511_lifecycle_phase_start ? Start a lifecycle phase.
 * Sets status to IN_PROGRESS, records actual start time.
 * Complexity: O(1).
 * @param lc     Lifecycle record
 * @param phase  Phase to start
 * @return       1 if started successfully, 0 if phase is invalid state
 */
int iec61511_lifecycle_phase_start(iec61511_lifecycle_t *lc,
                                   iec61511_lifecycle_phase_t phase);

/**
 * iec61511_lifecycle_phase_complete ? Complete a lifecycle phase.
 * Sets IN_PROGRESS ? COMPLETE, records actual completion time.
 * Complexity: O(1).
 * @param lc     Lifecycle record
 * @param phase  Phase to complete
 * @return       1 if completed, 0 if not in progress
 */
int iec61511_lifecycle_phase_complete(iec61511_lifecycle_t *lc,
                                      iec61511_lifecycle_phase_t phase);

/**
 * iec61511_lifecycle_validate ? Validate lifecycle phase ordering.
 * Ensures phases are completed in the correct sequence per IEC 61511.
 * Complexity: O(n) where n = 9 phases.
 * @param lc     Lifecycle record
 * @return       1 if phase ordering is valid, 0 if violations found
 */
int iec61511_lifecycle_validate(const iec61511_lifecycle_t *lc);

/**
 * iec61511_lifecycle_get_next_phase ? Determine the next phase to execute.
 * Complexity: O(n).
 * @param lc     Lifecycle record
 * @return       Next phase, or DECOMMISSIONING if all complete
 */
iec61511_lifecycle_phase_t iec61511_lifecycle_get_next_phase(
    const iec61511_lifecycle_t *lc);

/**
 * iec61511_lifecycle_fsa_due ? Check if a Functional Safety Assessment
 * is due based on lifecycle progress.
 * Per IEC 61511-1 Clause 5.2.6, FSA stages 1-5 are required.
 * Complexity: O(1).
 * @param lc     Lifecycle record
 * @return       FSA stage number due next, 0 if none due
 */
int iec61511_lifecycle_fsa_due(const iec61511_lifecycle_t *lc);

/**
 * iec61511_lifecycle_compliance_summary ? Print compliance summary
 * including phase statuses, overdue items, and FSA status.
 * Complexity: O(n).
 * @param lc     Lifecycle record
 */
void iec61511_lifecycle_compliance_summary(const iec61511_lifecycle_t *lc);

/**
 * iec61511_lifecycle_add_competency ? Add a competency record.
 * Complexity: O(1) amortized (realloc).
 * @param lc     Lifecycle record
 * @param comp   Competency record to add (copied)
 * @return       Index of new record, -1 on error
 */
int iec61511_lifecycle_add_competency(iec61511_lifecycle_t *lc,
                                      const iec61511_competency_t *comp);

/**
 * iec61511_lifecycle_free ? Free dynamically allocated resources in
 * lifecycle record.
 * Complexity: O(1).
 * @param lc     Lifecycle record
 */
void iec61511_lifecycle_free(iec61511_lifecycle_t *lc);

#ifdef __cplusplus
}
#endif

#endif /* IEC61511_LIFECYCLE_H */
