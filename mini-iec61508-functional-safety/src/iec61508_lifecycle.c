/*
 * iec61508_lifecycle.c — Safety Lifecycle Implementation
 * Reference: IEC 61508-1:2010, Clause 7 (Overall Safety Lifecycle)
 *
 * Implements the full 16-phase safety lifecycle management,
 * hazard assessment and risk reduction determination, and
 * lifecycle audit trail generation.
 *
 * The safety lifecycle is THE central concept of IEC 61508.
 * It ensures that safety is managed systematically from concept
 * through decommissioning, not just at the design stage.
 */

#include "iec61508_lifecycle.h"
#include "iec61508_sil.h"
#include <string.h>
#include <stdio.h>

/* ── Phase Descriptor Table ───────────────────────────────────────────────── */

static const char *phase_names[] = {
    "Concept",
    "Overall Scope Definition",
    "Hazard and Risk Analysis",
    "Overall Safety Requirements",
    "Safety Requirements Allocation",
    "Operation and Maintenance Planning",
    "Safety Validation Planning",
    "Installation and Commissioning Planning",
    "E/E/PE Safety Requirements Specification",
    "E/E/PE Safety-Related Systems Realisation",
    "Other Risk Reduction Measures Realisation",
    "Overall Installation and Commissioning",
    "Overall Safety Validation",
    "Overall Operation, Maintenance and Repair",
    "Overall Modification and Retrofit",
    "Decommissioning or Disposal"
};

/* Which phases require independent functional safety assessment (FSA) */
static const int fsa_required[] = {
    0,  /* 1: Concept */
    0,  /* 2: Scope */
    1,  /* 3: H&RA — first FSA checkpoint */
    0,  /* 4: Safety Reqs */
    0,  /* 5: Allocation */
    0,  /* 6: Op Planning */
    0,  /* 7: Validation Planning */
    0,  /* 8: Commissioning Planning */
    1,  /* 9: SRS — second FSA checkpoint */
    0,  /* 10: Realisation */
    0,  /* 11: Other Risk Reduction */
    0,  /* 12: Installation */
    1,  /* 13: Safety Validation — third FSA checkpoint */
    0,  /* 14: Operation */
    1,  /* 15: Modification — FSA required after changes */
    0   /* 16: Decommissioning */
};

/* ── Lifecycle Initialization ─────────────────────────────────────────────── */

void lifecycle_init(iec61508_lifecycle_t *lc, const char *project_name)
{
    if (!lc) return;

    memset(lc, 0, sizeof(*lc));
    if (project_name) {
        strncpy(lc->project_name, project_name, sizeof(lc->project_name) - 1);
        lc->project_name[sizeof(lc->project_name) - 1] = '\0';
    }
    lc->overall_sil_target = 0;

    /* Initialize all 16 phases */
    for (int i = 0; i < 16; i++) {
        lc->phases[i].phase_id = (iec61508_lifecycle_phase_t)(i + 1);
        strncpy(lc->phases[i].name, phase_names[i], sizeof(lc->phases[i].name) - 1);
        lc->phases[i].name[sizeof(lc->phases[i].name) - 1] = '\0';
        lc->phases[i].status = STATUS_PENDING;
        lc->phases[i].requires_independent_review = fsa_required[i];
        lc->phases[i].functional_safety_assessment_required = fsa_required[i];
        lc->phases[i].revision_number = 0;
    }

    lc->current_phase = LC_CONCEPT;
    lc->lifecycle_started = 0;
    lc->lifecycle_completed = 0;
}

/* ── Lifecycle Phase Management ───────────────────────────────────────────── */

int lifecycle_next_phase(iec61508_lifecycle_t *lc)
{
    if (!lc) return -1;
    if (lc->current_phase >= LC_DECOMMISSIONING) return -1;

    /* Must complete current phase before advancing */
    iec61508_phase_t *current = lifecycle_get_phase(lc, lc->current_phase);
    if (current && current->status != STATUS_COMPLETE &&
        current->status != STATUS_VERIFIED) {
        return -1;
    }

    lc->current_phase = (iec61508_lifecycle_phase_t)((int)lc->current_phase + 1);
    return 0;
}

void lifecycle_complete_phase(iec61508_lifecycle_t *lc,
                              iec61508_lifecycle_phase_t phase)
{
    if (!lc) return;

    iec61508_phase_t *p = lifecycle_get_phase(lc, phase);
    if (!p) return;

    /* Can only complete a phase if it's pending or in progress */
    if (p->status == STATUS_PENDING || p->status == STATUS_IN_PROGRESS) {
        p->status = STATUS_COMPLETE;
    }
}

void lifecycle_verify_phase(iec61508_lifecycle_t *lc,
                            iec61508_lifecycle_phase_t phase)
{
    if (!lc) return;

    iec61508_phase_t *p = lifecycle_get_phase(lc, phase);
    if (!p) return;

    /* Verification requires completion first */
    if (p->status == STATUS_COMPLETE) {
        p->status = STATUS_VERIFIED;
    }
}

iec61508_phase_t *lifecycle_get_phase(iec61508_lifecycle_t *lc,
                                       iec61508_lifecycle_phase_t phase)
{
    if (!lc) return NULL;
    if (phase < LC_CONCEPT || phase > LC_DECOMMISSIONING) return NULL;

    return &lc->phases[phase - 1];
}

int lifecycle_is_phase_complete(const iec61508_lifecycle_t *lc,
                                iec61508_lifecycle_phase_t phase)
{
    if (!lc) return 0;

    if (phase < LC_CONCEPT || phase > LC_DECOMMISSIONING) return 0;
    const iec61508_phase_t *p = &lc->phases[phase - 1];

    return (p->status == STATUS_COMPLETE || p->status == STATUS_VERIFIED) ? 1 : 0;
}

int lifecycle_requires_fsa(const iec61508_lifecycle_t *lc,
                           iec61508_lifecycle_phase_t phase)
{
    if (!lc) return 0;
    if (phase < LC_CONCEPT || phase > LC_DECOMMISSIONING) return 0;

    return fsa_required[phase - 1];
}

/* ── Hazard Assessment ────────────────────────────────────────────────────── */

void hazard_init(iec61508_hazard_t *h, const char *id, const char *desc)
{
    if (!h) return;

    memset(h, 0, sizeof(*h));
    if (id) {
        strncpy(h->hazard_id, id, sizeof(h->hazard_id) - 1);
        h->hazard_id[sizeof(h->hazard_id) - 1] = '\0';
    }
    if (desc) {
        strncpy(h->description, desc, sizeof(h->description) - 1);
        h->description[sizeof(h->description) - 1] = '\0';
    }

    h->severity              = 1.0;  /* Default: minor */
    h->likelihood            = 0.01; /* 1 per 100 years default */
    h->risk_no_protection    = 1.0;
    h->tolerable_risk        = 1.0e-4; /* Default tolerable risk target */
    h->required_risk_reduction = 1.0;
    h->required_sil          = SIL_NONE;
    h->alarp_demonstrated    = 0;
}

double hazard_calculate_required_risk_reduction(const iec61508_hazard_t *h)
{
    if (!h) return 1.0;

    /* RRF = unprotected_risk / tolerable_risk */
    if (h->tolerable_risk <= 0.0) return 1.0e10; /* Zero tolerance → infinite reduction */

    double reduction = h->risk_no_protection / h->tolerable_risk;

    /* Cap reasonable values */
    if (reduction < 1.0) reduction = 1.0;
    if (reduction > 1.0e10) reduction = 1.0e10;

    return reduction;
}

iec61508_sil_level_t hazard_determine_sil(const iec61508_hazard_t *h)
{
    if (!h) return SIL_NONE;

    double rrf = hazard_calculate_required_risk_reduction(h);
    return sil_level_from_rrf(rrf);
}

/* ── Audit Trail ──────────────────────────────────────────────────────────── */

void lifecycle_audit_trail(const iec61508_lifecycle_t *lc,
                           char *buffer, size_t buffer_size)
{
    if (!lc || !buffer || buffer_size == 0) return;

    int offset = 0;
    int written;

    written = snprintf(buffer + offset, buffer_size - offset,
                       "=== Safety Lifecycle Audit Trail ===\n");
    if (written < 0 || (size_t)written >= buffer_size - offset) return;
    offset += written;

    written = snprintf(buffer + offset, buffer_size - offset,
                       "Project: %s\n", lc->project_name);
    if (written < 0 || (size_t)written >= buffer_size - offset) return;
    offset += written;

    written = snprintf(buffer + offset, buffer_size - offset,
                       "Current Phase: %d\n", (int)lc->current_phase);
    if (written < 0 || (size_t)written >= buffer_size - offset) return;
    offset += written;

    written = snprintf(buffer + offset, buffer_size - offset,
                       "%-3s %-50s %-12s %-8s\n",
                       "#", "Phase Name", "Status", "FSA Req");
    if (written < 0 || (size_t)written >= buffer_size - offset) return;
    offset += written;

    for (int i = 0; i < 16; i++) {
        const char *status_str;
        switch (lc->phases[i].status) {
            case STATUS_PENDING:     status_str = "PENDING";     break;
            case STATUS_IN_PROGRESS: status_str = "IN PROGRESS"; break;
            case STATUS_COMPLETE:    status_str = "COMPLETE";    break;
            case STATUS_VERIFIED:    status_str = "VERIFIED";    break;
            case STATUS_REJECTED:    status_str = "REJECTED";    break;
            default:                 status_str = "UNKNOWN";     break;
        }

        written = snprintf(buffer + offset, buffer_size - offset,
                           "%2d  %-50s %-12s %-8s\n",
                           i + 1,
                           lc->phases[i].name,
                           status_str,
                           fsa_required[i] ? "YES" : "NO");
        if (written < 0 || (size_t)written >= buffer_size - offset) return;
        offset += written;
    }
}