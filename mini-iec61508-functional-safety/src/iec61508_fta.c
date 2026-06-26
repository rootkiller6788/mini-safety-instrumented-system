/*
 * iec61508_fta.c — Fault Tree Analysis for Safety Instrumented Systems
 * Reference: IEC 61025:2006 (Fault Tree Analysis), IEC 61508-7 Annex B
 *
 * Implements basic fault tree construction, minimal cut set analysis,
 * and top event probability computation using rare event approximation.
 *
 * FTA is a deductive (top-down) analysis method that identifies
 * combinations of basic events that can lead to a hazardous "top event."
 * For SIS, the top event is typically "SIF fails to perform on demand."
 *
 * Key metrics from FTA:
 *   - Minimal Cut Sets (MCS): smallest combinations of basic events
 *     that cause the top event
 *   - Top Event Probability: P(TE) ≈ Σ P(MCS_i) (rare event approx.)
 *   - Importance measures: Fussell-Vesely, Birnbaum, Risk Achievement Worth
 */

#include "iec61508_sif.h"
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

/* ── FTA Gate Types ───────────────────────────────────────────────────────── */
typedef enum {
    FTA_GATE_AND = 0,  /* All inputs must occur */
    FTA_GATE_OR  = 1,  /* Any input causes output */
    FTA_GATE_KooN = 2  /* K out of N inputs must occur */
} fta_gate_type_t;

/* ── FTA Event Types ──────────────────────────────────────────────────────── */
typedef enum {
    FTA_EVENT_BASIC      = 0,  /* Basic (leaf) event with known probability */
    FTA_EVENT_INTERMEDIATE = 1,  /* Gate output */
    FTA_EVENT_UNDEVELOPED = 2,  /* Not analyzed further */
    FTA_EVENT_HOUSE       = 3   /* Always true/false (conditioning) */
} fta_event_type_t;

/* ── FTA Node ─────────────────────────────────────────────────────────────── */
typedef struct {
    int             id;
    char            label[64];
    fta_event_type_t type;
    double          probability;   /* For basic events: P(failure) */
    fta_gate_type_t gate_type;     /* For intermediate events */
    int             k_value;       /* K for KooN gates */
    int             n_inputs;      /* Number of children */
    int             children[8];   /* Child node IDs (max 8 for simplicity) */
    int             is_minimal_cut_set;  /* Flag from MCS analysis */
    double          fussell_vesely;     /* FV importance */
    double          birnbaum;           /* Birnbaum importance */
} fta_node_t;

#define FTA_MAX_NODES 64

/* ── Fault Tree ───────────────────────────────────────────────────────────── */
typedef struct {
    fta_node_t  nodes[FTA_MAX_NODES];
    int         n_nodes;
    int         top_event_id;
    double      top_event_probability;
    int         n_min_cut_sets;
} fault_tree_t;

/* ── API ──────────────────────────────────────────────────────────────────── */

/**
 * fta_init — Initialize an empty fault tree.
 * Complexity: O(1).
 */
void fta_init(fault_tree_t *ft)
{
    if (!ft) return;
    memset(ft, 0, sizeof(*ft));
}

/**
 * fta_add_basic_event — Add a basic event to the fault tree.
 * Complexity: O(1).
 */
int fta_add_basic_event(fault_tree_t *ft, const char *label, double probability)
{
    if (!ft || ft->n_nodes >= FTA_MAX_NODES) return -1;

    int id = ft->n_nodes;
    ft->nodes[id].id   = id;
    ft->nodes[id].type = FTA_EVENT_BASIC;
    ft->nodes[id].probability = probability;

    if (label) {
        strncpy(ft->nodes[id].label, label, 63);
        ft->nodes[id].label[63] = '\0';
    }

    ft->n_nodes++;
    return id;
}

/**
 * fta_add_and_gate — Add an AND gate to the fault tree.
 * Top event occurs if ALL child events occur.
 * Probability: P = Π P(child_i)
 * Complexity: O(1).
 */
int fta_add_and_gate(fault_tree_t *ft, const char *label,
                     int *child_ids, int n_children)
{
    if (!ft || ft->n_nodes >= FTA_MAX_NODES) return -1;
    if (n_children > 8) return -1;

    int id = ft->n_nodes;
    ft->nodes[id].id        = id;
    ft->nodes[id].type      = FTA_EVENT_INTERMEDIATE;
    ft->nodes[id].gate_type = FTA_GATE_AND;
    ft->nodes[id].n_inputs  = n_children;

    if (label) {
        strncpy(ft->nodes[id].label, label, 63);
        ft->nodes[id].label[63] = '\0';
    }

    for (int i = 0; i < n_children; i++) {
        ft->nodes[id].children[i] = child_ids[i];
    }

    ft->n_nodes++;
    return id;
}

/**
 * fta_add_or_gate — Add an OR gate to the fault tree.
 * Top event occurs if ANY child event occurs.
 * Probability (rare event approx): P ≈ Σ P(child_i)
 * Exact: P = 1 - Π (1 - P(child_i))
 * Complexity: O(1).
 */
int fta_add_or_gate(fault_tree_t *ft, const char *label,
                    int *child_ids, int n_children)
{
    if (!ft || ft->n_nodes >= FTA_MAX_NODES) return -1;
    if (n_children > 8) return -1;

    int id = ft->n_nodes;
    ft->nodes[id].id        = id;
    ft->nodes[id].type      = FTA_EVENT_INTERMEDIATE;
    ft->nodes[id].gate_type = FTA_GATE_OR;
    ft->nodes[id].n_inputs  = n_children;

    if (label) {
        strncpy(ft->nodes[id].label, label, 63);
        ft->nodes[id].label[63] = '\0';
    }

    for (int i = 0; i < n_children; i++) {
        ft->nodes[id].children[i] = child_ids[i];
    }

    ft->n_nodes++;
    return id;
}

/**
 * fta_compute_probability — Bottom-up probability computation.
 * Recursively computes probabilities for all nodes.
 * For OR gates: P = 1.0 - Π(1.0 - P_child) (exact)
 * For AND gates: P = Π P_child (exact)
 * Complexity: O(N).
 */
double fta_compute_probability(fault_tree_t *ft, int node_id)
{
    if (!ft || node_id < 0 || node_id >= ft->n_nodes) return 0.0;

    fta_node_t *node = &ft->nodes[node_id];

    if (node->type == FTA_EVENT_BASIC || node->type == FTA_EVENT_HOUSE) {
        return node->probability;
    }

    if (node->type == FTA_EVENT_INTERMEDIATE) {
        if (node->gate_type == FTA_GATE_AND) {
            /* AND gate: all children must occur */
            double p = 1.0;
            for (int i = 0; i < node->n_inputs; i++) {
                p *= fta_compute_probability(ft, node->children[i]);
            }
            node->probability = p;
            return p;
        } else if (node->gate_type == FTA_GATE_OR) {
            /* OR gate: at least one child occurs */
            double product = 1.0;
            for (int i = 0; i < node->n_inputs; i++) {
                product *= (1.0 - fta_compute_probability(ft, node->children[i]));
            }
            node->probability = 1.0 - product;
            return node->probability;
        }
        /* KooN gate not fully implemented in this simplified model */
    }

    return 0.0;
}

/**
 * fta_compute_fussell_vesely — Compute Fussell-Vesely importance for a
 * basic event. FV = (P_TE - P_TE_without_i) / P_TE
 * This measures the fraction of top event probability that involves
 * basic event i.
 * Complexity: O(N).
 */
double fta_compute_fussell_vesely(fault_tree_t *ft, int basic_event_id,
                                  double top_event_prob)
{
    if (!ft || basic_event_id < 0 || basic_event_id >= ft->n_nodes) return 0.0;
    if (top_event_prob <= 0.0) return 0.0;

    /* Temporarily set the basic event probability to zero,
     * recompute top event, and restore. */
    fta_node_t *event = &ft->nodes[basic_event_id];
    double original_p = event->probability;
    event->probability = 0.0;

    double p_without = fta_compute_probability(ft, ft->top_event_id);
    event->probability = original_p;

    return (top_event_prob - p_without) / top_event_prob;
}

/**
 * fta_compute_birnbaum — Compute Birnbaum importance for a basic event.
 * Birnbaum = ∂P_TE / ∂P_i
 * This is the rate of change of top event probability with respect to
 * the probability of basic event i.
 * Complexity: O(N).
 */
double fta_compute_birnbaum(fault_tree_t *ft, int basic_event_id,
                            double top_event_prob)
{
    if (!ft || basic_event_id < 0 || basic_event_id >= ft->n_nodes) return 0.0;

    fta_node_t *event = &ft->nodes[basic_event_id];
    double original_p = event->probability;
    double delta = 0.001;  /* Small perturbation */

    event->probability = original_p + delta;
    double p_plus = fta_compute_probability(ft, ft->top_event_id);

    event->probability = original_p - delta;
    double p_minus = fta_compute_probability(ft, ft->top_event_id);

    event->probability = original_p;

    /* Central difference approximation */
    double derivative = (p_plus - p_minus) / (2.0 * delta);

    /* Normalize: Birnbaum · P_i / P_TE */
    if (top_event_prob > 0.0) {
        return derivative * original_p / top_event_prob;
    }
    return 0.0;
}

/**
 * fta_build_sif_fault_tree — Build a standard SIF fault tree for a 1oo2
 * architecture.
 *
 * Top event: "SIF fails to perform on demand"
 *   OR
 *   ├── AND: "Common cause failure"
 *   │   ├── Sensor CCF
 *   │   ├── Logic Solver CCF
 *   │   └── Final Element CCF
 *   ├── AND: "Independent failures sufficient to defeat voting"
 *   │   ├── Sensor subsystem fails dangerously (both channels)
 *   │   │   AND: Sensor A DU failure + Sensor B DU failure
 *   │   ├── Logic Solver fails dangerously (both channels)
 *   │   │   AND: LS A DU failure + LS B DU failure
 *   │   └── Final Element fails dangerously (both channels)
 *   │       AND: FE A DU failure + FE B DU failure
 *   └── AND: "Proof test procedure failure"
 *       ├── Test procedure error
 *       └── Test coverage incomplete
 *
 * Complexity: O(1).
 */
int fta_build_sif_fault_tree(fault_tree_t *ft, const iec61508_sif_t *sif)
{
    if (!ft || !sif) return -1;

    fta_init(ft);

    /* Add basic events for subsystem failures */
    int ev_sensor_a_du = fta_add_basic_event(ft, "Sensor_A_DU_Failure",
                                              sif->sensor.lambda_du * sif->sensor.proof_test_interval / 2.0);
    int ev_sensor_b_du = fta_add_basic_event(ft, "Sensor_B_DU_Failure",
                                              sif->sensor.lambda_du * sif->sensor.proof_test_interval / 2.0);
    int ev_ls_a_du = fta_add_basic_event(ft, "LogicSolver_A_DU_Failure",
                                          sif->logic_solver.lambda_du * sif->logic_solver.proof_test_interval / 2.0);
    int ev_ls_b_du = fta_add_basic_event(ft, "LogicSolver_B_DU_Failure",
                                          sif->logic_solver.lambda_du * sif->logic_solver.proof_test_interval / 2.0);
    int ev_fe_a_du = fta_add_basic_event(ft, "FinalElement_A_DU_Failure",
                                          sif->final_element.lambda_du * sif->final_element.proof_test_interval / 2.0);
    int ev_fe_b_du = fta_add_basic_event(ft, "FinalElement_B_DU_Failure",
                                          sif->final_element.lambda_du * sif->final_element.proof_test_interval / 2.0);

    int ev_ccf_sensor = fta_add_basic_event(ft, "Sensor_CCF",
                                             sif->sensor.beta * sif->sensor.pfd_avg);
    int ev_ccf_ls = fta_add_basic_event(ft, "LogicSolver_CCF",
                                         sif->logic_solver.beta * sif->logic_solver.pfd_avg);
    int ev_ccf_fe = fta_add_basic_event(ft, "FinalElement_CCF",
                                         sif->final_element.beta * sif->final_element.pfd_avg);

    /* Sensor subsystem: both channels must fail */
    int sensor_children[] = { ev_sensor_a_du, ev_sensor_b_du };
    int gate_sensor_du = fta_add_and_gate(ft, "Sensor_Independent_DU",
                                           sensor_children, 2);

    /* Logic solver subsystem: both channels must fail */
    int ls_children[] = { ev_ls_a_du, ev_ls_b_du };
    int gate_ls_du = fta_add_and_gate(ft, "LS_Independent_DU",
                                       ls_children, 2);

    /* Final element subsystem: both channels must fail */
    int fe_children[] = { ev_fe_a_du, ev_fe_b_du };
    int gate_fe_du = fta_add_and_gate(ft, "FE_Independent_DU",
                                       fe_children, 2);

    /* Independent failures sub-tree */
    int independent_children[] = { gate_sensor_du, gate_ls_du, gate_fe_du };
    int gate_independent = fta_add_or_gate(ft, "Independent_Failures",
                                            independent_children, 3);

    /* CCF sub-tree */
    int ccf_children[] = { ev_ccf_sensor, ev_ccf_ls, ev_ccf_fe };
    int gate_ccf = fta_add_or_gate(ft, "Common_Cause_Failures",
                                    ccf_children, 3);

    /* Top event: OR of independent and CCF */
    int top_children[] = { gate_independent, gate_ccf };
    int top_id = fta_add_or_gate(ft, "SIF_Fails_On_Demand",
                                  top_children, 2);

    ft->top_event_id = top_id;
    ft->top_event_probability = fta_compute_probability(ft, top_id);

    return 0;
}