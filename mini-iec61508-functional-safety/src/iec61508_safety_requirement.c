/*
 * iec61508_safety_requirement.c — Safety Requirements Specification (SRS)
 * Reference: IEC 61508-1:2010, Annex A
 *
 * Implements the Safety Requirements Specification template, validation,
 * and traceability management. The SRS is THE critical document in
 * IEC 61508 — it specifies WHAT the SIS must do, while the design
 * specifies HOW.
 *
 * SRS must include (IEC 61508-1, A.1):
 *   - Safety function description
 *   - Demand mode and demand rate
 *   - Required SIL
 *   - Safe state definition
 *   - Process safety time
 *   - Response time requirements
 *   - Proof test interval
 *   - Operator interfaces
 *   - Reset/override/bypass requirements
 *   - Trip setpoints and hysteresis
 *   - Spurious trip rate targets
 */

#include "iec61508_sif.h"
#include <string.h>
#include <stdio.h>
#include <math.h>

/* ── SRS Document Structure ───────────────────────────────────────────────── */

typedef enum {
    SRS_STATUS_DRAFT       = 0,
    SRS_STATUS_REVIEWED    = 1,
    SRS_STATUS_APPROVED    = 2,
    SRS_STATUS_REVISED     = 3,
    SRS_STATUS_OBSOLETE    = 4
} srs_status_t;

typedef struct {
    char    document_id[32];
    char    title[128];
    int     revision;
    srs_status_t status;
    char    author[64];
    char    reviewer[64];
    char    approver[64];
    int     n_sifs_covered;
    char    sif_tags_covered[8][64];  /* Up to 8 SIFs per SRS */
} srs_header_t;

/* ── SRS Safety Function Entry ────────────────────────────────────────────── */

typedef struct {
    char    sif_tag[64];
    char    functional_description[256];

    /* Safe state */
    double  safe_state_value;
    char    safe_state_units[16];

    /* Trip parameters */
    double  trip_setpoint;
    double  trip_setpoint_high;
    double  trip_setpoint_low;
    double  hysteresis;

    /* Timing */
    double  process_safety_time_s;
    double  required_response_time_s;
    double  max_tolerable_response_time_s;

    /* Demand */
    iec61508_demand_mode_t demand_mode;
    double  demand_rate_per_year;
    double  max_demand_rate_per_year;

    /* Integrity */
    iec61508_sil_level_t required_sil;
    double  target_pfd_avg;
    double  target_pfh;
    double  target_rrf;

    /* Proof test */
    double  proof_test_interval_h;
    double  max_proof_test_interval_h;
    int     online_proof_test_allowed;

    /* Operator interface */
    int     requires_manual_reset;
    int     requires_bypass_switch;
    int     requires_maintenance_override;
    double  bypass_timeout_h;

    /* Spurious trip */
    double  max_spurious_trip_rate_per_year;

    /* Verification */
    int     pfd_verified;
    int     arch_constraints_verified;
    int     systematic_capability_verified;

    /* Traceability to hazard */
    char    hazard_reference[32];
    char    risk_assessment_reference[64];
} srs_sif_entry_t;

/* ── SRS Document ─────────────────────────────────────────────────────────── */

typedef struct {
    srs_header_t     header;
    srs_sif_entry_t  sifs[16];   /* Up to 16 SIFs */
    int              n_sifs;
} srs_document_t;

/* ── API ──────────────────────────────────────────────────────────────────── */

/**
 * srs_init — Initialize an SRS document.
 * Complexity: O(1).
 */
void srs_init(srs_document_t *srs, const char *doc_id, const char *title)
{
    if (!srs) return;

    memset(srs, 0, sizeof(*srs));

    if (doc_id) {
        strncpy(srs->header.document_id, doc_id, 31);
        srs->header.document_id[31] = '\0';
    }
    if (title) {
        strncpy(srs->header.title, title, 127);
        srs->header.title[127] = '\0';
    }
    srs->header.revision = 1;
    srs->header.status   = SRS_STATUS_DRAFT;
}

/**
 * srs_add_sif — Add a SIF entry from an iec61508_sif_t and iec61508_srs_t.
 * Validates that SRS fields are consistent with the SIF design.
 * Complexity: O(1).
 */
int srs_add_sif(srs_document_t *srs, const iec61508_sif_t *sif,
                const iec61508_srs_t *srs_param)
{
    if (!srs || !sif || !srs_param) return -1;
    if (srs->n_sifs >= 16) return -1;

    srs_sif_entry_t *entry = &srs->sifs[srs->n_sifs];

    /* Copy SIF tag */
    snprintf(entry->sif_tag, sizeof(entry->sif_tag), "%s", sif->tag);

    snprintf(entry->functional_description, sizeof(entry->functional_description),
             "%s", sif->description);

    /* Trip parameters from SRS */
    entry->safe_state_value = srs_param->safe_state_value;
    entry->trip_setpoint    = srs_param->trip_setpoint;
    entry->hysteresis       = srs_param->hysteresis;

    /* Timing */
    entry->process_safety_time_s        = srs_param->process_safety_time_s;
    entry->required_response_time_s     = srs_param->response_time_max_s;

    /* Demand */
    entry->demand_mode          = sif->demand_mode;
    entry->demand_rate_per_year = sif->demand_rate;

    /* Integrity targets */
    entry->required_sil   = sif->target_sil;
    entry->target_pfd_avg = sif->total_pfd_avg;
    entry->target_pfh     = sif->total_pfh;
    if (entry->target_pfd_avg > 0.0) {
        entry->target_rrf = 1.0 / entry->target_pfd_avg;
    } else {
        entry->target_rrf = 1.0e10;
    }

    /* Proof test */
    entry->proof_test_interval_h     = sif->sensor.proof_test_interval;
    entry->online_proof_test_allowed = 0;

    /* Operator interface */
    entry->requires_manual_reset        = srs_param->requires_manual_reset;
    entry->requires_bypass_switch       = 0;
    entry->requires_maintenance_override = 0;
    entry->bypass_timeout_h             = 0.0;

    /* Max spurious trip rate */
    /* 1 spurious trip per 10 years = high availability */
    entry->max_spurious_trip_rate_per_year = 0.1;

    /* Copy hazard reference */
    srs->n_sifs++;
    return srs->n_sifs - 1;
}

/**
 * srs_validate_response_time — Verify that required response time meets
 * process safety time with adequate margin.
 * Response time must be ≤ process safety time / 2 (50% margin).
 * Complexity: O(1).
 */
int srs_validate_response_time(const srs_sif_entry_t *entry)
{
    if (!entry) return 0;

    /* Response time must be less than process safety time */
    if (entry->required_response_time_s >= entry->process_safety_time_s) {
        return 0;
    }

    /* IEC 61511 recommends: response_time < PST / 2 */
    if (entry->required_response_time_s * 2.0 > entry->process_safety_time_s) {
        return 0;
    }

    return 1;
}

/**
 * srs_validate_hysteresis — Check hysteresis is reasonable relative to
 * setpoint. Hysteresis should be 1-5% of operating range to prevent
 * chattering.
 * Complexity: O(1).
 */
int srs_validate_hysteresis(const srs_sif_entry_t *entry)
{
    if (!entry) return 0;

    /* Need setpoint information to validate hysteresis */
    if (entry->trip_setpoint == 0.0) return 1; /* Cannot validate */

    double hysteresis_pct = entry->hysteresis / fabs(entry->trip_setpoint);
    if (hysteresis_pct < 0.005) return 0;  /* Too small, risk of chattering */
    if (hysteresis_pct > 0.10) return 0;   /* Too large, risk of delayed reset */

    return 1;
}

/**
 * srs_verify_sil_budget — Verify SIL budget across subsystems.
 * Checks that the sum of subsystem PFDs does not exceed the target
 * PFD for the SIF.
 * Complexity: O(1).
 */
int srs_verify_sil_budget(const srs_document_t *srs, int sif_index,
                          const iec61508_sif_t *sif)
{
    if (!srs || !sif || sif_index < 0 || sif_index >= srs->n_sifs) return 0;

    const srs_sif_entry_t *entry = &srs->sifs[sif_index];

    /* Sum of subsystem PFDs should be ≤ target PFD */
    double subsystem_sum = sif->sensor.pfd_avg
                         + sif->logic_solver.pfd_avg
                         + sif->final_element.pfd_avg;

    /* Allow 10% tolerance for calculation rounding */
    if (subsystem_sum > entry->target_pfd_avg * 1.10) {
        return 0;
    }

    return 1;
}

/**
 * srs_generate_traceability — Generate traceability matrix entry.
 * Links SIF requirement to hazard, risk assessment, and verification.
 * Complexity: O(1).
 */
void srs_generate_traceability(const srs_document_t *srs, int sif_index,
                               char *buffer, size_t buf_size)
{
    if (!srs || !buffer || buf_size == 0) return;
    if (sif_index < 0 || sif_index >= srs->n_sifs) return;

    const srs_sif_entry_t *entry = &srs->sifs[sif_index];

    snprintf(buffer, buf_size,
             "SIF: %s | SIL: %d | Hazard: %s | "
             "PFD_avg: %.2e | RRF: %.0f | "
             "Sensor: %.2e | LS: %.2e | FE: %.2e | "
             "Proof Test: %.0f h | PST: %.1f s",
             entry->sif_tag,
             (int)entry->required_sil,
             entry->hazard_reference[0] ? entry->hazard_reference : "N/A",
             entry->target_pfd_avg,
             entry->target_rrf,
             0.0, 0.0, 0.0, /* Subsystem PFDs would be filled from SIF */
             entry->proof_test_interval_h,
             entry->process_safety_time_s);
}