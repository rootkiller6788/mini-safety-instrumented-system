/*
 * lopa_bowtie.c -- Bow-Tie Model Integration with LOPA
 * Reference: CCPS "Bow Ties in Risk Management" (2018), IEC 31010
 */
#include "lopa_bowtie.h"
#include "lopa_scenario.h"
#include "lopa_risk.h"
#include <string.h>
#include <stdio.h>
#include <math.h>

void bowtie_model_init(bowtie_model_t *model, const char *top_event_name)
{
    if (!model) return;
    memset(model, 0, sizeof(bowtie_model_t));
    if (top_event_name) {
        strncpy(model->top_event_name, top_event_name, LOPA_MAX_NAME_LEN - 1);
        model->top_event_name[LOPA_MAX_NAME_LEN - 1] = '\0';
    }
    model->is_constructed = 0;
}

int bowtie_add_initiating_event(bowtie_model_t *model, const lopa_ie_t *ie)
{
    if (!model || !ie || model->n_initiating_events >= 10) return -1;
    memcpy(&model->initiating_events[model->n_initiating_events], ie, sizeof(lopa_ie_t));
    return model->n_initiating_events++;
}

int bowtie_add_preventive_barrier(bowtie_model_t *model, const lopa_ipl_t *ipl,
                                   const char *name)
{
    if (!model || !ipl || model->n_preventive_barriers >= 10) return -1;
    bowtie_barrier_t *b = &model->preventive_barriers[model->n_preventive_barriers];
    memset(b, 0, sizeof(*b));
    b->barrier_id = model->n_preventive_barriers;
    b->side = BARRIER_PREVENTIVE;
    b->status = BARRIER_STATUS_FULLY_FUNCTIONAL;
    if (name) {
        strncpy(b->name, name, LOPA_MAX_NAME_LEN - 1);
        b->name[LOPA_MAX_NAME_LEN - 1] = '\0';
    }
    memcpy(&b->ipl, ipl, sizeof(lopa_ipl_t));
    b->nominal_pfd = ipl->pfd;
    b->current_pfd = ipl->pfd;
    b->degradation_factor = 1.0;
    b->escalation_factor = 1.0;
    return model->n_preventive_barriers++;
}

int bowtie_add_mitigative_barrier(bowtie_model_t *model, const lopa_ipl_t *ipl,
                                   const char *name)
{
    if (!model || !ipl || model->n_mitigative_barriers >= 10) return -1;
    bowtie_barrier_t *b = &model->mitigative_barriers[model->n_mitigative_barriers];
    memset(b, 0, sizeof(*b));
    b->barrier_id = model->n_mitigative_barriers;
    b->side = BARRIER_MITIGATIVE;
    b->status = BARRIER_STATUS_FULLY_FUNCTIONAL;
    if (name) {
        strncpy(b->name, name, LOPA_MAX_NAME_LEN - 1);
        b->name[LOPA_MAX_NAME_LEN - 1] = '\0';
    }
    memcpy(&b->ipl, ipl, sizeof(lopa_ipl_t));
    b->nominal_pfd = ipl->pfd;
    b->current_pfd = ipl->pfd;
    b->degradation_factor = 1.0;
    return model->n_mitigative_barriers++;
}

int bowtie_add_consequence(bowtie_model_t *model, const lopa_consequence_t *cons)
{
    if (!model || !cons || model->n_consequences >= 5) return -1;
    memcpy(&model->consequences[model->n_consequences], cons, sizeof(lopa_consequence_t));
    return model->n_consequences++;
}

double bowtie_compute_top_event_frequency(const bowtie_model_t *model)
{
    if (!model) return 0.0;
    double total_freq = 0.0;
    for (int ie_idx = 0; ie_idx < model->n_initiating_events; ie_idx++) {
        double ie_freq = model->initiating_events[ie_idx].frequency;
        double red_factor = 1.0;
        for (int b_idx = 0; b_idx < model->n_preventive_barriers; b_idx++) {
            const bowtie_barrier_t *b = &model->preventive_barriers[b_idx];
            if (b->status == BARRIER_STATUS_BYPASSED ||
                b->status == BARRIER_STATUS_FAILED) {
                continue;
            }
            double pfd = b->current_pfd;
            if (b->status == BARRIER_STATUS_DEGRADED) {
                pfd = pfd * b->degradation_factor;
            }
            if (pfd < 0.0) pfd = 0.0;
            if (pfd > 1.0) pfd = 1.0;
            red_factor *= pfd;
        }
        total_freq += ie_freq * red_factor;
    }
    return total_freq;
}

double bowtie_compute_consequence_frequency(const bowtie_model_t *model,
                                             int cons_index)
{
    if (!model || cons_index < 0 || cons_index >= model->n_consequences)
        return 0.0;
    double te_freq = bowtie_compute_top_event_frequency(model);
    double red_factor = 1.0;
    for (int b_idx = 0; b_idx < model->n_mitigative_barriers; b_idx++) {
        const bowtie_barrier_t *b = &model->mitigative_barriers[b_idx];
        if (b->status == BARRIER_STATUS_BYPASSED ||
            b->status == BARRIER_STATUS_FAILED) {
            continue;
        }
        double pfd = b->current_pfd;
        if (b->status == BARRIER_STATUS_DEGRADED) {
            pfd = pfd * b->degradation_factor;
        }
        if (pfd < 0.0) pfd = 0.0;
        if (pfd > 1.0) pfd = 1.0;
        red_factor *= pfd;
    }
    return te_freq * red_factor;
}

void bowtie_barrier_degrade(bowtie_barrier_t *barrier, double degradation_factor)
{
    if (!barrier) return;
    if (degradation_factor < 1.0) degradation_factor = 1.0;
    barrier->status = BARRIER_STATUS_DEGRADED;
    barrier->degradation_factor = degradation_factor;
    barrier->current_pfd = barrier->nominal_pfd * degradation_factor;
    if (barrier->current_pfd > 1.0) {
        barrier->current_pfd = 1.0;
        barrier->status = BARRIER_STATUS_FAILED;
    }
}

void bowtie_barrier_bypass(bowtie_barrier_t *barrier)
{
    if (!barrier) return;
    barrier->status = BARRIER_STATUS_BYPASSED;
    barrier->current_pfd = 1.0;
}

void bowtie_barrier_restore(bowtie_barrier_t *barrier)
{
    if (!barrier) return;
    barrier->status = BARRIER_STATUS_FULLY_FUNCTIONAL;
    barrier->current_pfd = barrier->nominal_pfd;
    barrier->degradation_factor = 1.0;
}

double bowtie_compute_cumulative_risk(const bowtie_model_t *model)
{
    if (!model) return 0.0;
    double total_risk = 0.0;
    for (int i = 0; i < model->n_consequences; i++) {
        double freq = bowtie_compute_consequence_frequency(model, i);
        double cost = model->consequences[i].consequence_cost;
        if (cost <= 0.0) cost = 1e6;
        total_risk += freq * cost;
    }
    return total_risk;
}

int bowtie_identify_weakest_barrier(const bowtie_model_t *model,
                                     bowtie_barrier_t **barrier_out)
{
    if (!model || !barrier_out) return -1;
    double worst_pfd = -1.0;
    bowtie_barrier_t *worst = NULL;
    int side = -1;
    for (int i = 0; i < model->n_preventive_barriers; i++) {
        bowtie_barrier_t *b = &model->preventive_barriers[i];
        if (b->current_pfd > worst_pfd) {
            worst_pfd = b->current_pfd;
            worst = b;
            side = 0;
        }
    }
    for (int i = 0; i < model->n_mitigative_barriers; i++) {
        bowtie_barrier_t *b = &model->mitigative_barriers[i];
        if (b->current_pfd > worst_pfd) {
            worst_pfd = b->current_pfd;
            worst = b;
            side = 1;
        }
    }
    *barrier_out = worst;
    return side;
}

void bowtie_print_report(const bowtie_model_t *model)
{
    if (!model) { printf("NULL model\n"); return; }
    printf("============================================================\n");
    printf("  BOW-TIE ANALYSIS REPORT\n");
    printf("============================================================\n");
    printf("Top Event: %s\n", model->top_event_name);
    printf("Top Event Frequency: %.2e / yr\n",
           bowtie_compute_top_event_frequency(model));
    printf("\nPREVENTIVE BARRIERS (%d):\n", model->n_preventive_barriers);
    for (int i = 0; i < model->n_preventive_barriers; i++) {
        bowtie_barrier_t *b = &model->preventive_barriers[i];
        printf("  [%d] %-25s PFD=%.2e Status=%d\n",
               i, b->name, b->current_pfd, b->status);
    }
    printf("\nMITIGATIVE BARRIERS (%d):\n", model->n_mitigative_barriers);
    for (int i = 0; i < model->n_mitigative_barriers; i++) {
        bowtie_barrier_t *b = &model->mitigative_barriers[i];
        printf("  [%d] %-25s PFD=%.2e Status=%d\n",
               i, b->name, b->current_pfd, b->status);
    }
    printf("\nCONSEQUENCES:\n");
    for (int i = 0; i < model->n_consequences; i++) {
        printf("  [%d] %-30s Freq=%.2e/yr Cost=%.0f\n",
               i, severity_name(model->consequences[i].severity),
               bowtie_compute_consequence_frequency(model, i),
               model->consequences[i].consequence_cost);
    }
    printf("Cumulative Risk: %.0f / yr\n",
           bowtie_compute_cumulative_risk(model));
    printf("============================================================\n");
}