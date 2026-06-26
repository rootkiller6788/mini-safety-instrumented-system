/*
 * lopa_bowtie.h — Bow-Tie Barrier Model for LOPA
 * Reference: CCPS "Bow Ties in Risk Management" (2018), IEC 31010
 */
#ifndef LOPA_BOWTIE_H
#define LOPA_BOWTIE_H

#include "lopa_common.h"
#include "lopa_ipl.h"
#include "lopa_event.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BARRIER_PREVENTIVE = 0,
    BARRIER_MITIGATIVE = 1
} bowtie_barrier_side_t;

typedef enum {
    BARRIER_STATUS_FULLY_FUNCTIONAL = 0,
    BARRIER_STATUS_DEGRADED = 1,
    BARRIER_STATUS_FAILED = 2,
    BARRIER_STATUS_BYPASSED = 3,
    BARRIER_STATUS_UNDER_MAINTENANCE = 4
} bowtie_barrier_status_t;

typedef struct {
    int barrier_id;
    bowtie_barrier_side_t side;
    bowtie_barrier_status_t status;
    char name[LOPA_MAX_NAME_LEN];
    lopa_ipl_t ipl;
    double degradation_factor;
    double current_pfd;
    double nominal_pfd;
    int has_escalation_factor;
    double escalation_factor;
} bowtie_barrier_t;

typedef struct {
    char top_event_name[LOPA_MAX_NAME_LEN];
    double top_event_frequency;
    int n_preventive_barriers;
    bowtie_barrier_t preventive_barriers[10];
    int n_mitigative_barriers;
    bowtie_barrier_t mitigative_barriers[10];
    int n_consequences;
    lopa_consequence_t consequences[5];
    int n_initiating_events;
    lopa_ie_t initiating_events[10];
    int is_constructed;
} bowtie_model_t;

void bowtie_model_init(bowtie_model_t *model, const char *top_event_name);
int bowtie_add_initiating_event(bowtie_model_t *model, const lopa_ie_t *ie);
int bowtie_add_preventive_barrier(bowtie_model_t *model, const lopa_ipl_t *ipl,
                                   const char *name);
int bowtie_add_mitigative_barrier(bowtie_model_t *model, const lopa_ipl_t *ipl,
                                   const char *name);
int bowtie_add_consequence(bowtie_model_t *model, const lopa_consequence_t *cons);
double bowtie_compute_top_event_frequency(const bowtie_model_t *model);
double bowtie_compute_consequence_frequency(const bowtie_model_t *model,
                                             int cons_index);
double bowtie_compute_cumulative_risk(const bowtie_model_t *model);
void bowtie_barrier_degrade(bowtie_barrier_t *barrier, double degradation_factor);
void bowtie_barrier_bypass(bowtie_barrier_t *barrier);
void bowtie_barrier_restore(bowtie_barrier_t *barrier);
int bowtie_identify_weakest_barrier(const bowtie_model_t *model,
                                     bowtie_barrier_t **barrier_out);
void bowtie_print_report(const bowtie_model_t *model);

#ifdef __cplusplus
}
#endif

#endif /* LOPA_BOWTIE_H */
