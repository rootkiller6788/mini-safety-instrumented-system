/*
 * iec61511_lifecycle.c ? SIS Safety Lifecycle Implementation
 * Reference: IEC 61511-1:2016, Clause 5-8, Figure 7
 *
 * Manages the complete SIS safety lifecycle from hazard assessment
 * through decommissioning. Tracks phases, FSA stages, competency
 * records, and compliance per the IEC 61511 process industry standard.
 */

#include "iec61511_lifecycle.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <time.h>

/* ?? Phase name lookup ???????????????????????????????????????????????????????? */

static const char *phase_names[] = {
    [IEC61511_PHASE_HAZARD_RISK_ASSESS]  = "Hazard & Risk Assessment",
    [IEC61511_PHASE_PROTECTION_LAYERS]   = "Allocation to Protection Layers",
    [IEC61511_PHASE_SAFETY_REQ_SPEC]     = "Safety Requirements Specification",
    [IEC61511_PHASE_SIS_DESIGN]          = "SIS Design & Engineering",
    [IEC61511_PHASE_SIS_INSTALL_COMM]    = "Installation & Commissioning",
    [IEC61511_PHASE_SIS_VALIDATION]      = "SIS Validation (FAT/SAT)",
    [IEC61511_PHASE_OPERATION_MAINT]     = "Operation & Maintenance",
    [IEC61511_PHASE_MODIFICATION]        = "Modification (MOC)",
    [IEC61511_PHASE_DECOMMISSIONING]     = "Decommissioning"
};

static const char *status_names[] = {
    [IEC61511_PHASE_STATUS_NOT_STARTED] = "Not Started",
    [IEC61511_PHASE_STATUS_IN_PROGRESS] = "In Progress",
    [IEC61511_PHASE_STATUS_COMPLETE]    = "Complete",
    [IEC61511_PHASE_STATUS_OVERDUE]     = "OVERDUE",
    [IEC61511_PHASE_STATUS_SUSPENDED]   = "Suspended"
};

void iec61511_lifecycle_init(iec61511_lifecycle_t *lc,
                             const char *project, const char *sis_id)
{
    if (!lc) return;
    memset(lc, 0, sizeof(*lc));

    if (project) {
        strncpy(lc->project_name, project, sizeof(lc->project_name) - 1);
    }
    if (sis_id) {
        strncpy(lc->sis_identifier, sis_id, sizeof(lc->sis_identifier) - 1);
    }

    /* Initialize all 9 lifecycle phases */
    for (int i = 0; i < 9; i++) {
        lc->phases[i].phase  = (iec61511_lifecycle_phase_t)i;
        lc->phases[i].status = IEC61511_PHASE_STATUS_NOT_STARTED;
        switch (i) {
            case IEC61511_PHASE_HAZARD_RISK_ASSESS:
                strncpy(lc->phases[i].responsible_party,
                        "Process Safety Team", 127);
                lc->phases[i].fsa_required = 1;
                lc->phases[i].fsa_stage    = IEC61511_FSA_STAGE_1;
                strncpy(lc->phases[i].deliverables,
                        "HAZOP Report, Risk Matrix, LOPA Worksheets", 511);
                break;
            case IEC61511_PHASE_PROTECTION_LAYERS:
                strncpy(lc->phases[i].responsible_party,
                        "Process Safety Team", 127);
                lc->phases[i].fsa_required = 1;
                lc->phases[i].fsa_stage    = IEC61511_FSA_STAGE_1;
                strncpy(lc->phases[i].deliverables,
                        "LOPA Report, IPL Specification", 511);
                break;
            case IEC61511_PHASE_SAFETY_REQ_SPEC:
                strncpy(lc->phases[i].responsible_party,
                        "SIS Engineer", 127);
                lc->phases[i].fsa_required = 1;
                lc->phases[i].fsa_stage    = IEC61511_FSA_STAGE_1;
                strncpy(lc->phases[i].deliverables,
                        "Safety Requirements Specification (SRS)", 511);
                break;
            case IEC61511_PHASE_SIS_DESIGN:
                strncpy(lc->phases[i].responsible_party,
                        "SIS Engineer / I&C Engineer", 127);
                lc->phases[i].fsa_required = 1;
                lc->phases[i].fsa_stage    = IEC61511_FSA_STAGE_2;
                strncpy(lc->phases[i].deliverables,
                        "SIS Design Documents, SIF P&IDs, C&E Matrix", 511);
                break;
            case IEC61511_PHASE_SIS_INSTALL_COMM:
                strncpy(lc->phases[i].responsible_party,
                        "Construction / Commissioning Team", 127);
                lc->phases[i].fsa_required = 1;
                lc->phases[i].fsa_stage    = IEC61511_FSA_STAGE_3;
                strncpy(lc->phases[i].deliverables,
                        "Installation Records, Loop Check Certificates", 511);
                break;
            case IEC61511_PHASE_SIS_VALIDATION:
                strncpy(lc->phases[i].responsible_party,
                        "SIS Engineer / Independent Reviewer", 127);
                lc->phases[i].fsa_required = 1;
                lc->phases[i].fsa_stage    = IEC61511_FSA_STAGE_3;
                strncpy(lc->phases[i].deliverables,
                        "FAT/SAT Reports, Validation Plan & Certificate", 511);
                break;
            case IEC61511_PHASE_OPERATION_MAINT:
                strncpy(lc->phases[i].responsible_party,
                        "Operations & Maintenance Team", 127);
                lc->phases[i].fsa_required = 1;
                lc->phases[i].fsa_stage    = IEC61511_FSA_STAGE_4;
                strncpy(lc->phases[i].deliverables,
                        "O&M Manuals, Proof Test Records, Bypass Logs", 511);
                break;
            case IEC61511_PHASE_MODIFICATION:
                strncpy(lc->phases[i].responsible_party,
                        "SIS Engineer (MOC)", 127);
                lc->phases[i].fsa_required = 1;
                lc->phases[i].fsa_stage    = IEC61511_FSA_STAGE_5;
                strncpy(lc->phases[i].deliverables,
                        "MOC Documentation, Impact Analysis", 511);
                break;
            case IEC61511_PHASE_DECOMMISSIONING:
                strncpy(lc->phases[i].responsible_party,
                        "Project / Operations Manager", 127);
                lc->phases[i].fsa_required = 0;
                strncpy(lc->phases[i].deliverables,
                        "Decommissioning Plan, Asset Disposal Records", 511);
                break;
        }
        lc->phases[i].signoff_required = 1;
    }

    /* Set project start time */
    time_t now = time(NULL);
    lc->phases[IEC61511_PHASE_HAZARD_RISK_ASSESS].planned_start = now;
}

int iec61511_lifecycle_phase_start(iec61511_lifecycle_t *lc,
                                   iec61511_lifecycle_phase_t phase)
{
    if (!lc) return 0;
    if (phase > IEC61511_PHASE_DECOMMISSIONING) return 0;

    iec61511_lifecycle_phase_record_t *p = &lc->phases[phase];

    /* Can only start if not already started */
    if (p->status == IEC61511_PHASE_STATUS_IN_PROGRESS ||
        p->status == IEC61511_PHASE_STATUS_COMPLETE) {
        return 0;
    }

    p->status       = IEC61511_PHASE_STATUS_IN_PROGRESS;
    p->actual_start = time(NULL);

    /* Check if starting late (planned_completion has passed) */
    if (p->planned_completion > 0 &&
        p->actual_start > p->planned_completion) {
        p->status = IEC61511_PHASE_STATUS_OVERDUE;
        lc->phases_overdue++;
    }

    return 1;
}

int iec61511_lifecycle_phase_complete(iec61511_lifecycle_t *lc,
                                      iec61511_lifecycle_phase_t phase)
{
    if (!lc) return 0;
    if (phase > IEC61511_PHASE_DECOMMISSIONING) return 0;

    iec61511_lifecycle_phase_record_t *p = &lc->phases[phase];

    if (p->status != IEC61511_PHASE_STATUS_IN_PROGRESS &&
        p->status != IEC61511_PHASE_STATUS_OVERDUE) {
        return 0;
    }

    p->status            = IEC61511_PHASE_STATUS_COMPLETE;
    p->actual_completion = time(NULL);

    return 1;
}

int iec61511_lifecycle_validate(const iec61511_lifecycle_t *lc)
{
    if (!lc) return 0;

    int violations = 0;

    /* Check phase ordering: phases should be completed/started in order.
     * However, IEC 61511 allows some overlap between design and validation,
     * and modifications occur during operation. */
    for (int i = 0; i < 7; i++) {
        /* Skip O&M?Modification boundary: modifications happen during operation */
        if (i == IEC61511_PHASE_OPERATION_MAINT) continue;

        if (lc->phases[i].status != IEC61511_PHASE_STATUS_COMPLETE) {
            iec61511_phase_status_t next_status = lc->phases[i+1].status;
            if (next_status == IEC61511_PHASE_STATUS_IN_PROGRESS ||
                next_status == IEC61511_PHASE_STATUS_COMPLETE) {
                violations++;
            }
        }
    }

    /* Check FSA completion: complete phases with FSA requirement should
     * have FSA completed */
    for (int i = 0; i < 9; i++) {
        if (lc->phases[i].fsa_required &&
            lc->phases[i].status == IEC61511_PHASE_STATUS_COMPLETE &&
            !lc->phases[i].fsa_completed) {
            violations++;
        }
    }

    return (violations == 0) ? 1 : 0;
}

iec61511_lifecycle_phase_t iec61511_lifecycle_get_next_phase(
    const iec61511_lifecycle_t *lc)
{
    if (!lc) return IEC61511_PHASE_DECOMMISSIONING;

    for (int i = 0; i < 9; i++) {
        if (lc->phases[i].status == IEC61511_PHASE_STATUS_NOT_STARTED) {
            return (iec61511_lifecycle_phase_t)i;
        }
    }

    return IEC61511_PHASE_DECOMMISSIONING;
}

int iec61511_lifecycle_fsa_due(const iec61511_lifecycle_t *lc)
{
    if (!lc) return 0;

    for (int i = 0; i < 9; i++) {
        if (lc->phases[i].fsa_required &&
            !lc->phases[i].fsa_completed &&
            lc->phases[i].status == IEC61511_PHASE_STATUS_COMPLETE) {
            return (int)lc->phases[i].fsa_stage;
        }
    }

    return 0;
}

void iec61511_lifecycle_compliance_summary(const iec61511_lifecycle_t *lc)
{
    if (!lc) return;

    printf("=========================================================\n");
    printf("  SIS Lifecycle Compliance Summary\n");
    printf("  Project: %-40s\n", lc->project_name);
    printf("  SIS ID:  %-40s\n", lc->sis_identifier);
    printf("=========================================================\n");
    printf("  Phases Overdue:  %d\n", lc->phases_overdue);
    printf("  FSAs Overdue:    %d\n", lc->fsas_overdue);
    printf("  Open Findings:   %d\n", lc->total_open_findings);
    printf("  Closed Findings: %d\n", lc->total_closed_findings);
    printf("  MOC Count:       %d\n", lc->moc_count);
    printf("  Audit Count:     %d\n", lc->audit_count);
    printf("---------------------------------------------------------\n");

    for (int i = 0; i < 9; i++) {
        const iec61511_lifecycle_phase_record_t *p = &lc->phases[i];
        printf("  [%d] %-38s | Status: %-13s",
               i, phase_names[i], status_names[p->status]);
        if (p->fsa_required) {
            printf(" | FSA%d:", p->fsa_stage);
            printf("%s", p->fsa_completed ? "Done" : "Open");
        }
        printf("\n");
    }
    printf("=========================================================\n");
}

int iec61511_lifecycle_add_competency(iec61511_lifecycle_t *lc,
                                      const iec61511_competency_t *comp)
{
    if (!lc || !comp) return -1;

    int new_count = lc->num_competency_records + 1;
    iec61511_competency_t *new_recs = realloc(
        lc->competency_records,
        (size_t)new_count * sizeof(iec61511_competency_t));
    if (!new_recs) return -1;

    lc->competency_records = new_recs;
    lc->competency_records[lc->num_competency_records] = *comp;
    lc->num_competency_records = new_count;

    return lc->num_competency_records - 1;
}

void iec61511_lifecycle_free(iec61511_lifecycle_t *lc)
{
    if (!lc) return;
    free(lc->competency_records);
    lc->competency_records = NULL;
    lc->num_competency_records = 0;
}
